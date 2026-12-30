#include "net.h"
#include <string.h>
#include "app_events.h"
#include "ble.h"
#include "power.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"

#define JOIN_MS   15000
#define LINGER_MS 15000
#define RETRY_MS  20000

enum { GOT_IP = 1, LOST = 2, READY = 4 };
enum { DO_SCAN = 1, DO_JOIN = 2, DO_LEAVE = 4 };

typedef struct { char ssid[33], key[65]; } saved_t;

static const char *TAG = "net";
static SemaphoreHandle_t lock;
static EventGroupHandle_t bits;
static TaskHandle_t task;
static volatile uint32_t holders, wanted;
static volatile int reason;
static net_info_t info;
static net_ap_t aps[NET_LIST];
static int ap_count;
static saved_t saved[NET_SAVED];
static saved_t request;
static bool radio, fresh;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static void take(void) { xSemaphoreTake(lock, portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }

static void set(int state, int error, const char *ssid)
{
    take();
    info.state = state;
    info.error = error;
    if (ssid) strlcpy(info.ssid, ssid, sizeof info.ssid);
    give();
    app_post_simple(EV_WIFI, 0);
}

static void store(void)
{
    nvs_handle_t h;
    if (nvs_open("omnet", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "saved", saved, sizeof saved);
    nvs_commit(h);
    nvs_close(h);
}

static void restore(void)
{
    nvs_handle_t h;
    size_t n = sizeof saved;
    if (nvs_open("omnet", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "saved", saved, &n) != ESP_OK || n != sizeof saved) memset(saved, 0, sizeof saved);
    nvs_close(h);
}

static int find_saved(const char *ssid)
{
    for (int i = 0; i < NET_SAVED; i++) if (saved[i].ssid[0] && !strcmp(saved[i].ssid, ssid)) return i;
    return -1;
}

static void remember(const saved_t *s)
{
    take();
    int at = find_saved(s->ssid);
    if (at < 0) at = NET_SAVED - 1;
    saved_t copy = *s;
    memmove(&saved[1], &saved[0], at * sizeof *saved);
    saved[0] = copy;
    give();
    store();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        reason = ((wifi_event_sta_disconnected_t *)data)->reason;
        xEventGroupClearBits(bits, GOT_IP);
        xEventGroupSetBits(bits, LOST);
        xTaskNotifyGive(task);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(bits, GOT_IP);
    }
}

static bool radio_on(void)
{
    static bool once;
    if (radio) return true;
    if (!once) {
        ESP_ERROR_CHECK(esp_netif_init());
        esp_err_t e = esp_event_loop_create_default();
        if (e != ESP_ERR_INVALID_STATE) ESP_ERROR_CHECK(e);
        esp_netif_create_default_wifi_sta();
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL);
        once = true;
    }
    power_hold_nosleep(true);
    wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT();
    c.nvs_enable = 0;
    esp_err_t e = esp_wifi_init(&c);
    if (e == ESP_OK) {
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        esp_wifi_set_mode(WIFI_MODE_STA);
        esp_wifi_set_country_code("US", true);
        e = esp_wifi_start();
    }
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "start failed: %s", esp_err_to_name(e));
        esp_wifi_deinit();
        power_hold_nosleep(false);
        return false;
    }
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    ble_wifi_coex(true);
    radio = fresh = true;
    ESP_LOGI(TAG, "on, %u KB internal free", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    return true;
}

static void radio_off(void)
{
    if (!radio) return;
    esp_wifi_disconnect();
    esp_wifi_stop();
    esp_wifi_deinit();
    ble_wifi_coex(false);
    power_hold_nosleep(false);
    xEventGroupClearBits(bits, GOT_IP | LOST);
    radio = false;
    set(NET_OFF, NET_OK, "");
    ESP_LOGI(TAG, "off");
}

static void look(void)
{
    uint16_t n = 32;
    wifi_scan_config_t c = { 0 };
    wifi_ap_record_t *r = heap_caps_malloc(n * sizeof *r, MALLOC_CAP_SPIRAM);
    if (!r) return;
    if (esp_wifi_scan_start(&c, true) == ESP_OK && esp_wifi_scan_get_ap_records(&n, r) == ESP_OK) {
        take();
        ap_count = 0;
        for (int i = 0; i < n && ap_count < NET_LIST; i++) {
            const char *s = (const char *)r[i].ssid;
            bool seen = !s[0];
            for (int k = 0; k < ap_count; k++) seen |= !strcmp(aps[k].ssid, s);
            if (seen) continue;
            net_ap_t *a = &aps[ap_count++];
            strlcpy(a->ssid, s, sizeof a->ssid);
            a->rssi = r[i].rssi;
            a->lock = r[i].authmode != WIFI_AUTH_OPEN && r[i].authmode != WIFI_AUTH_OWE;
        }
        give();
    } else {
        esp_wifi_clear_ap_list();
    }
    free(r);
}

static bool attempt(const saved_t *s)
{
    set(NET_JOINING, NET_OK, s->ssid);
    wifi_config_t c = { 0 };
    memcpy(c.sta.ssid, s->ssid, strnlen(s->ssid, sizeof c.sta.ssid));
    memcpy(c.sta.password, s->key, strnlen(s->key, sizeof c.sta.password));
    c.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    c.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    c.sta.threshold.authmode = s->key[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    c.sta.pmf_cfg.capable = true;
    c.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_wifi_set_config(WIFI_IF_STA, &c);
    int why = 0;
    for (int go = 0; go < 2; go++) {
        xEventGroupClearBits(bits, GOT_IP | LOST);
        esp_wifi_connect();
        EventBits_t b = xEventGroupWaitBits(bits, GOT_IP | LOST, pdFALSE, pdFALSE, pdMS_TO_TICKS(JOIN_MS));
        if (b & GOT_IP) {
            set(NET_UP, NET_OK, s->ssid);
            ESP_LOGI(TAG, "joined");
            return true;
        }
        why = b & LOST ? reason : 0;
        if (!holders) break;
    }
    esp_wifi_disconnect();
    bool key = why == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || why == WIFI_REASON_AUTH_FAIL ||
               why == WIFI_REASON_HANDSHAKE_TIMEOUT || why == WIFI_REASON_MIC_FAILURE || why == WIFI_REASON_AUTH_EXPIRE;
    bool gone = why == WIFI_REASON_NO_AP_FOUND;
    ESP_LOGW(TAG, "not joined, reason %d", why);
    set(NET_IDLE, key ? NET_BAD_KEY : gone ? NET_NOT_FOUND : NET_FAILED, NULL);
    return false;
}

static void auto_join(void)
{
    if (fresh) {
        fresh = false;
        take();
        saved_t s = saved[0];
        give();
        if (s.ssid[0] && attempt(&s)) {
            if (holders & NET_FOR_SCREEN) __atomic_fetch_or(&wanted, DO_SCAN, __ATOMIC_ACQ_REL);
            return;
        }
        info.error = NET_OK;
    }
    set(NET_LOOKING, info.error, NULL);
    look();
    for (int i = 0; i < NET_SAVED && holders && !(wanted & DO_JOIN); i++) {
        take();
        saved_t s = saved[i];
        bool here = false;
        for (int k = 0; k < ap_count; k++) here |= !strcmp(aps[k].ssid, s.ssid);
        give();
        if (s.ssid[0] && here && attempt(&s)) return;
    }
    if (info.state != NET_IDLE) set(NET_IDLE, info.error, NULL);
}

static void run(void *arg)
{
    int64_t idle = 0, next = 0;
    restore();
    xEventGroupSetBits(bits, READY);
    for (;;) {
        ulTaskNotifyTake(pdTRUE, !radio && !holders ? portMAX_DELAY : pdMS_TO_TICKS(1000));
        int64_t now = now_ms();
        if (!holders) {
            if (!radio) continue;
            if (!idle) idle = now;
            if (now - idle >= LINGER_MS) { radio_off(); idle = next = 0; }
            continue;
        }
        idle = 0;
        if (!radio && !radio_on()) {
            set(NET_OFF, NET_NO_MEMORY, "");
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }
        uint32_t w = __atomic_exchange_n(&wanted, 0, __ATOMIC_ACQ_REL);
        if (w & DO_LEAVE) {
            esp_wifi_disconnect();
            xEventGroupClearBits(bits, GOT_IP | LOST);
            set(NET_IDLE, NET_OK, "");
            next = now + RETRY_MS;
        }
        if (w & DO_JOIN) {
            take();
            saved_t s = request;
            give();
            if (attempt(&s)) remember(&s);
            next = now_ms() + RETRY_MS;
            continue;
        }
        bool up = xEventGroupGetBits(bits) & GOT_IP;
        if (up) {
            if (w & DO_SCAN) { look(); app_post_simple(EV_WIFI, 0); }
            int r = 0;
            if (esp_wifi_sta_get_rssi(&r) == ESP_OK) info.rssi = r;
            if (info.state != NET_UP) set(NET_UP, NET_OK, NULL);
            next = 0;
        } else if ((w & DO_SCAN) || now >= next) {
            auto_join();
            next = now_ms() + RETRY_MS;
        }
    }
}

static void begin(void)
{
    if (task) return;
    lock = xSemaphoreCreateMutex();
    bits = xEventGroupCreate();
    assert(lock && bits);
    xTaskCreatePinnedToCore(run, "net", 4608, NULL, 4, &task, 0);
    assert(task);
    xEventGroupWaitBits(bits, READY, pdFALSE, pdFALSE, portMAX_DELAY);
}

static void ask(uint32_t what)
{
    __atomic_fetch_or(&wanted, what, __ATOMIC_ACQ_REL);
    xTaskNotifyGive(task);
}

void net_hold(uint32_t who, bool on)
{
    uint32_t was = on ? __atomic_fetch_or(&holders, who, __ATOMIC_ACQ_REL) : __atomic_fetch_and(&holders, ~who, __ATOMIC_ACQ_REL);
    if (on) begin();
    if (task && !(was & who) == on) xTaskNotifyGive(task);
}

void net_scan(void) { begin(); ask(DO_SCAN); }

void net_join(const char *ssid, const char *key)
{
    begin();
    take();
    memset(&request, 0, sizeof request);
    strlcpy(request.ssid, ssid, sizeof request.ssid);
    int at = find_saved(ssid);
    if (key && key[0]) strlcpy(request.key, key, sizeof request.key);
    else if (at >= 0) request = saved[at];
    give();
    ask(DO_JOIN);
}

void net_forget(const char *ssid)
{
    begin();
    take();
    int at = find_saved(ssid);
    if (at >= 0) {
        memmove(&saved[at], &saved[at + 1], (NET_SAVED - 1 - at) * sizeof *saved);
        memset(&saved[NET_SAVED - 1], 0, sizeof *saved);
    }
    bool here = !strcmp(info.ssid, ssid);
    give();
    if (at >= 0) store();
    if (here) ask(DO_LEAVE);
    app_post_simple(EV_WIFI, 0);
}

void net_get(net_info_t *out)
{
    if (!task) { memset(out, 0, sizeof *out); return; }
    take();
    *out = info;
    give();
}

int net_list(net_ap_t *out, int max)
{
    if (!task) return 0;
    take();
    int n = ap_count < max ? ap_count : max;
    memcpy(out, aps, n * sizeof *out);
    for (int i = 0; i < n; i++) out[i].saved = find_saved(out[i].ssid) >= 0;
    give();
    return n;
}

bool net_wait_up(int ms)
{
    begin();
    return xEventGroupWaitBits(bits, GOT_IP, pdFALSE, pdFALSE, pdMS_TO_TICKS(ms)) & GOT_IP;
}
