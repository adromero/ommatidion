#include "link.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_events.h"
#include "ble.h"
#include "mesh.h"
#include "power.h"
#include "talk.h"
#include "ui.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define ASK_WAIT_US 30000000
#define FETCH_QUIET_MS 20000

static const char *TAG = "link";
EXT_RAM_BSS_ATTR static talk_in_t in;
EXT_RAM_BSS_ATTR static ui_weather_t weather, fresh_weather;
EXT_RAM_BSS_ATTR static ui_event_t events[EVENTS_MAX], fresh_events[EVENTS_MAX];
static int event_n;
static SemaphoreHandle_t lock, arrived;
static TaskHandle_t task;
static volatile bool up, met;
static volatile uint32_t wanted;
static struct { int state, error; int64_t since, got; } ask[2];
static struct { bool open; uint8_t id; char *to; int most, n, size, status, error; } fetch;
static uint8_t ids;
EXT_RAM_BSS_ATTR static char set_text[1600], say_text[240], out_text[TALK_MOST];
EXT_RAM_BSS_ATTR static radio_conf_t set_conf;
static volatile bool looking;
static volatile int phone_v;

enum { DO_HELLO = 1, DO_WEATHER = 2, DO_DAYS = 4, DO_RADIO = 8, DO_POSTS = 16 };

static void take(void) { xSemaphoreTake(lock, portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }
static void tell(void) { app_post_simple(EV_LINK, 0); }

static bool send(uint8_t kind, uint8_t id, const char *text)
{
    uint8_t b[244];
    int n = (int)strlen(text), at = 0, most = ble_link_room();
    if (most > (int)sizeof b) most = sizeof b;
    if (most < 20) return false;
    do {
        int was = at, k = talk_put(b, most, kind, id, text, n, &at), go = 0;
        while (!ble_link_send(b, k)) {
            if (!up || ++go > 100) return false;
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        if (at == was) break;
    } while (at < n);
    return true;
}

static void run(void *arg)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        take();
        uint32_t w = wanted;
        wanted = 0;
        give();
        if (!up) continue;
        if (w & DO_HELLO) {
            char t[48];
            snprintf(t, sizeof t, "%d\t%s\t%d", TALK_VERSION, esp_app_get_description()->version, power_percent());
            send(TALK_HELLO, 0, t);
        }
        if (w & DO_WEATHER) send(TALK_ASK_WEATHER, 0, "");
        if (w & DO_DAYS) send(TALK_ASK_DAYS, 0, "");
        if (w & DO_RADIO && mesh_report(out_text, sizeof out_text)) send(TALK_RADIO, 0, out_text);
        if (w & DO_POSTS) { mesh_posts(out_text, sizeof out_text); send(TALK_POSTS, 0, out_text); }
    }
}

static void want(uint32_t w)
{
    take();
    wanted |= w;
    give();
    if (task) xTaskNotifyGive(task);
}

void link_up(bool on)
{
    if (up == on) return;
    up = on;
    met = looking = false;
    ESP_LOGI(TAG, "phone app %s", on ? "here" : "gone");
    take();
    in.open = false;
    if (!on) {
        for (int i = 0; i < 2; i++) ask[i].state = L_IDLE;
        if (fetch.open) { fetch.open = false; fetch.error = LINK_NONE; xSemaphoreGive(arrived); }
    }
    give();
    if (on) want(DO_HELLO);
    tell();
}

static void body(const talk_piece_t *p)
{
    if (!fetch.open || p->id != fetch.id) return;
    const uint8_t *b = p->load;
    int n = p->n;
    if (p->flags & TALK_FIRST) {
        if (n < 6) return;
        fetch.status = b[0] | b[1] << 8;
        uint32_t size = b[2] | b[3] << 8 | b[4] << 16 | (uint32_t)b[5] << 24;
        fetch.size = size > (uint32_t)fetch.most ? -1 : (int)size;
        fetch.n = 0;
        b += 6;
        n -= 6;
    }
    if (fetch.size < 0 || n > fetch.size - fetch.n) { fetch.open = false; fetch.error = LINK_REFUSED; xSemaphoreGive(arrived); return; }
    memcpy(fetch.to + fetch.n, b, n);
    fetch.n += n;
    if (p->flags & TALK_LAST) { fetch.open = false; fetch.error = fetch.n == fetch.size ? LINK_OK : LINK_REFUSED; }
    xSemaphoreGive(arrived);
}

static void done(int i, int error)
{
    ask[i].state = L_IDLE;
    ask[i].error = error;
    if (!error) ask[i].got = esp_timer_get_time();
}

void link_piece(const uint8_t *b, int n)
{
    talk_piece_t p;
    if (!talk_piece(b, n, &p)) return;
    bool news = false;
    take();
    if (p.kind == TALK_BODY) body(&p);
    else if (talk_add(&in, &p)) {
        news = true;
        if (in.kind == TALK_HI) { met = true; phone_v = atoi(in.text); }
        if (in.kind == TALK_LOOK) looking = in.text[0] == '1';
        if (in.kind == TALK_SET && in.n < (int)sizeof set_text) memcpy(set_text, in.text, in.n + 1);
        if (in.kind == TALK_SAY && in.n < (int)sizeof say_text) memcpy(say_text, in.text, in.n + 1);
        if (in.kind == TALK_WEATHER) {
            bool ok = talk_weather(in.text, &fresh_weather);
            if (ok) weather = fresh_weather;
            done(0, ok ? 0 : L_BAD);
        }
        if (in.kind == TALK_DAYS) {
            event_n = talk_days(in.text, fresh_events, EVENTS_MAX);
            memcpy(events, fresh_events, sizeof events);
            done(1, 0);
        }
        if (in.kind == TALK_NO && in.n == 2) {
            int why = (uint8_t)in.text[1];
            if (in.text[0] == TALK_ASK_WEATHER) done(0, why);
            if (in.text[0] == TALK_ASK_DAYS) done(1, why);
            if (in.text[0] == TALK_FETCH && fetch.open && in.id == fetch.id) { fetch.open = false; fetch.error = LINK_REFUSED; xSemaphoreGive(arrived); }
        }
    }
    give();
    if (news && in.kind == TALK_LOOK && looking) want(DO_RADIO | DO_POSTS);
    if (news) tell();
}

void link_radio(void) { if (looking) want(DO_RADIO | DO_POSTS); }

void link_work(void)
{
    static char say[sizeof say_text];
    bool on = M.set.radio, set = false, good = false;
    take();
    if (set_text[0]) { set = true; good = radio_read(set_text, &set_conf, &on); set_text[0] = 0; }
    strcpy(say, say_text);
    say_text[0] = 0;
    give();
    if (set) {
        ESP_LOGI(TAG, "radio settings from the phone: %s", good ? "taken" : "refused");
        if (good) { mesh_conf(&set_conf); if (on != M.set.radio) ui_action(UA_RADIO, on); }
        want(DO_RADIO | DO_POSTS);
    }
    if (say[0] >= '0' && say[0] < '0' + RADIO_CHANS && say[1] == '\t' && say[2]) mesh_say(say[0] - '0', say + 2);
}

bool link_ready(void) { return up && met; }
bool link_maps(void) { return link_ready() && phone_v >= 2; }

void link_ask(int what)
{
    int i = what == L_DAYS;
    if (!link_ready()) return;
    take();
    bool go = ask[i].state == L_IDLE;
    if (go) { ask[i].state = L_ASKING; ask[i].error = 0; ask[i].since = esp_timer_get_time(); }
    give();
    if (go) want(DO_HELLO | (i ? DO_DAYS : DO_WEATHER));
    tell();
}

void link_sync(void)
{
    int64_t now = esp_timer_get_time();
    take();
    for (int i = 0; i < 2; i++) if (ask[i].state == L_ASKING && now - ask[i].since > ASK_WAIT_US) done(i, L_LATE);
    M.app.up = link_ready();
    for (int i = 0; i < 2; i++) {
        M.app.ask[i].state = ask[i].state;
        M.app.ask[i].error = ask[i].error;
        M.app.ask[i].age_min = ask[i].got ? (int)((now - ask[i].got) / 60000000) : -1;
    }
    ui_weather = weather;
    memcpy(ui_events, events, sizeof events);
    ui_event_n = event_n;
    give();
    ble_link_fast(M.app.ask[0].state == L_ASKING || M.app.ask[1].state == L_ASKING, 1);
}

int link_fetch(const char *url, char *to, int most, int *n, void (*moved)(int))
{
    if (!link_ready()) return LINK_NONE;
    take();
    if (!++ids) ids = 1;
    xSemaphoreTake(arrived, 0);
    fetch.id = ids;
    fetch.to = to;
    fetch.most = most;
    fetch.n = fetch.size = fetch.status = 0;
    fetch.error = LINK_SLOW;
    fetch.open = true;
    give();
    ble_link_fast(true, 2);
    bool open = send(TALK_FETCH, ids, url);
    while (open && xSemaphoreTake(arrived, pdMS_TO_TICKS(FETCH_QUIET_MS)) == pdTRUE) {
        take();
        open = fetch.open;
        int percent = fetch.size > 0 ? (int)((int64_t)fetch.n * 100 / fetch.size) : 0;
        give();
        if (moved) moved(percent);
    }
    ble_link_fast(false, 2);
    take();
    fetch.open = false;
    *n = fetch.n;
    int e = fetch.error, status = fetch.status;
    give();
    ESP_LOGI(TAG, "fetch: %d bytes, status %d, result %d", *n, status, e);
    return e ? e : status == 200 ? LINK_OK : LINK_REFUSED;
}

void link_begin(void)
{
    lock = xSemaphoreCreateMutex();
    arrived = xSemaphoreCreateBinary();
    assert(lock && arrived);
    xTaskCreatePinnedToCoreWithCaps(run, "link", 4096, NULL, 4, &task, 0, MALLOC_CAP_SPIRAM);
    assert(task);
}
