#include "update.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_events.h"
#include "net.h"
#include "power.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "nvs.h"

#ifndef UPDATE_BASE
#define UPDATE_BASE "https://github.com/adromero/ommatidion/releases/latest/download/"
#endif
#define SLOT_A "ommati"
#define SLOT_B "ommatib"
#define CHUNK 4096

static const char *TAG = "update";
static update_info_t info;
static volatile bool busy;
static bool install;
static int want_size;
static uint8_t want_hash[32];

static void set(int state, int error)
{
    info.error = error;
    info.state = state;
    app_post_simple(EV_OTA, 0);
}

static const char *sibling(void)
{
    const char *me = esp_ota_get_running_partition()->label;
    return !strcmp(me, SLOT_A) ? SLOT_B : !strcmp(me, SLOT_B) ? SLOT_A : NULL;
}

static const esp_partition_t *spare(void)
{
    const char *s = sibling();
    return s ? esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, s) : NULL;
}

static void put_text(nvs_handle_t h, const char *key, const char *value)
{
    char was[40];
    size_t n = sizeof was;
    if (nvs_get_str(h, key, was, &n) == ESP_OK && !strcmp(was, value)) return;
    if (nvs_set_str(h, key, value) == ESP_OK) nvs_commit(h);
}

static void tell_launcher(void)
{
    const char *me = esp_ota_get_running_partition()->label, *other = sibling();
    nvs_handle_t h;
    if (!other) return;
    if (nvs_open("l_apps", NVS_READWRITE, &h) == ESP_OK) {
        put_text(h, me, "Ommatidion");
        if (spare()) put_text(h, other, "Ommatidion spare");
        nvs_close(h);
    }
    if (nvs_open("l_bonds", NVS_READWRITE, &h) == ESP_OK) {
        char owner[20] = "";
        size_t n = sizeof owner;
        if (nvs_get_str(h, "owner", owner, &n) == ESP_OK && !strcmp(owner, other)) put_text(h, "owner", me);
        nvs_close(h);
    }
}

void update_boot(void)
{
    const esp_partition_t *me = esp_ota_get_running_partition(), *bad = esp_ota_get_last_invalid_partition();
    esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
    esp_ota_get_state_partition(me, &st);
    info.went_back = bad && sibling() && !strcmp(bad->label, sibling());
    ESP_LOGI(TAG, "running from %s, state %d%s", me->label, (int)st, info.went_back ? ", the last update did not start" : "");
    tell_launcher();
}

void update_healthy(void)
{
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "new version kept");
    }
}

static long number(const char *v)
{
    unsigned a, b, c;
    if (sscanf(v, "%u.%u.%u", &a, &b, &c) != 3 || a > 255 || b > 255 || c > 255) return -1;
    return (long)(a << 16 | b << 8 | c);
}

static esp_http_client_handle_t fetch(const char *name, int64_t *size, int *status)
{
    char url[160];
    snprintf(url, sizeof url, "%s%s", UPDATE_BASE, name);
    esp_http_client_config_t cfg = { .url = url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 15000,
                                     .buffer_size = 4096, .buffer_size_tx = 2048, .user_agent = "ommatidion" };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    *status = 0;
    for (int hop = 0; c && hop < 5; hop++) {
        if (esp_http_client_open(c, 0) != ESP_OK) break;
        *size = esp_http_client_fetch_headers(c);
        *status = esp_http_client_get_status_code(c);
        if (*status == 200) return c;
        if (*status < 300 || *status >= 400 || esp_http_client_set_redirection(c) != ESP_OK) break;
        esp_http_client_close(c);
    }
    if (c) esp_http_client_cleanup(c);
    return NULL;
}

static int fill(esp_http_client_handle_t c, char *to, int n)
{
    int k = 0;
    while (k < n) {
        int r = esp_http_client_read(c, to + k, n - k);
        if (r < 0) return -1;
        if (!r) break;
        k += r;
    }
    return k;
}

static int do_check(void)
{
    char text[160], hex[65], ver[16];
    int64_t size;
    int status;
    esp_http_client_handle_t c = fetch("latest.txt", &size, &status);
    if (!c) return status == 404 ? UPD_NO_RELEASE : UPD_NO_SERVER;
    int n = fill(c, text, sizeof text - 1);
    esp_http_client_cleanup(c);
    if (n <= 0) return UPD_LINE_CUT;
    text[n] = 0;
    if (sscanf(text, "%15s %d %64s", ver, &want_size, hex) != 3 || strlen(hex) != 64 || number(ver) < 0) return UPD_NO_RELEASE;
    for (int i = 0; i < 32; i++) {
        unsigned b;
        if (sscanf(hex + 2 * i, "%2x", &b) != 1) return UPD_NO_RELEASE;
        want_hash[i] = (uint8_t)b;
    }
    strlcpy(info.version, ver, sizeof info.version);
    ESP_LOGI(TAG, "latest %s, here %s", ver, esp_app_get_description()->version);
    set(number(ver) > number(esp_app_get_description()->version) ? UPD_FOUND : UPD_CURRENT, 0);
    return 0;
}

static int copy(esp_http_client_handle_t c, esp_ota_handle_t ota, char *buf)
{
    uint8_t hash[32];
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    int done = 0, error = 0;
    while (done < want_size && !error) {
        int n = fill(c, buf, want_size - done < CHUNK ? want_size - done : CHUNK);
        if (n <= 0) error = UPD_LINE_CUT;
        else if (esp_ota_write(ota, buf, n) != ESP_OK) error = UPD_BROKEN;
        else {
            mbedtls_sha256_update(&sha, (uint8_t *)buf, n);
            done += n;
            int p = (int)((int64_t)done * 100 / want_size);
            if (p != info.percent) { info.percent = p; app_post_simple(EV_OTA, 0); }
        }
    }
    mbedtls_sha256_finish(&sha, hash);
    mbedtls_sha256_free(&sha);
    return error ? error : memcmp(hash, want_hash, 32) ? UPD_BROKEN : 0;
}

static int do_install(void)
{
    const esp_partition_t *to = spare();
    if (!to) return UPD_NO_SLOT;
    if (want_size <= 0 || want_size > (int)to->size) return UPD_TOO_BIG;
    if (!power_vbus() && power_percent() < 20) return UPD_LOW_BATTERY;
    int64_t size;
    int status;
    esp_http_client_handle_t c = fetch("ommatidion.bin", &size, &status);
    if (!c) return UPD_NO_SERVER;
    char *buf = heap_caps_malloc(CHUNK, MALLOC_CAP_INTERNAL);
    esp_ota_handle_t ota;
    int error = !buf || esp_ota_begin(to, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK ? UPD_BROKEN : 0;
    if (!error) {
        error = copy(c, ota, buf);
        if (error) esp_ota_abort(ota);
        else if (esp_ota_end(ota) != ESP_OK) error = UPD_BROKEN;
    }
    free(buf);
    esp_http_client_cleanup(c);
    esp_app_desc_t d;
    if (!error && (esp_ota_get_partition_description(to, &d) != ESP_OK || strcmp(d.project_name, esp_app_get_description()->project_name))) error = UPD_BROKEN;
    if (!error && esp_ota_set_boot_partition(to) != ESP_OK) error = UPD_BROKEN;
    if (!error) set(UPD_READY, 0);
    return error;
}

static void run(void *arg)
{
    net_hold(NET_FOR_UPDATE, true);
    power_hold_active(true);
    int error = net_wait_up(45000) ? install ? do_install() : do_check() : UPD_NO_NETWORK;
    power_hold_active(false);
    net_hold(NET_FOR_UPDATE, false);
    ESP_LOGI(TAG, "%s done, error %d, %u bytes of stack left", install ? "install" : "check", error, (unsigned)uxTaskGetStackHighWaterMark(NULL));
    busy = false;
    if (error) set(UPD_FAILED, error);
    vTaskDelete(NULL);
}

static void start(bool in)
{
    if (busy) return;
    busy = true;
    install = in;
    info.percent = 0;
    set(in ? UPD_LOADING : UPD_CHECKING, 0);
    if (xTaskCreate(run, "update", 8192, NULL, 4, NULL) != pdPASS) { busy = false; set(UPD_FAILED, UPD_BROKEN); }
}

void update_check(void) { start(false); }
void update_install(void) { if (info.state == UPD_FOUND) start(true); }
bool update_busy(void) { return busy; }
void update_get(update_info_t *out) { *out = info; }
