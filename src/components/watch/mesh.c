#include "mesh.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "app_events.h"
#include "gps.h"
#include "lora.h"
#include "ui.h"
#include "wclock.h"
#include "wire.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mbedtls/aes.h"
#include "nvs.h"

#define SEEN 64
#define TRIES 3
#define HOPS 3
#define NAME_EVERY_S (3 * 3600)

typedef struct { uint32_t id, from; char text[WIRE_TEXT + 1]; time_t at; bool mine, direct; uint8_t state, tries, hops; int64_t due; } post_t;
typedef struct { uint32_t node; char name[40], tag[8]; int64_t heard; double lat, lon; bool place; uint8_t hops; float snr; } peer_t;
typedef struct { uint32_t to, id; } receipt_t;

static const char *TAG = "mesh";
static const uint8_t KEY[16] = { 0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01 };
static SemaphoreHandle_t lock;
static TaskHandle_t task;
static volatile bool want;
static int state;
static uint32_t me;
static uint8_t channel;
static mbedtls_aes_context aes;
EXT_RAM_BSS_ATTR static post_t posts[POSTS_MAX];
EXT_RAM_BSS_ATTR static peer_t peers[PEERS_MAX];
static int post_n, peer_n, fresh, heard, broken;
static struct { uint32_t from, id; } seen[SEEN];
static int seen_at;
static int64_t named_at;
static receipt_t receipt;
static lora_packet_t packet;

static void take(void) { xSemaphoreTake(lock, portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }
static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static void tell(int what) { app_post_simple(EV_MESH_ALERT, what); }

static void crypt(uint8_t *b, int n, uint32_t id, uint32_t from)
{
    uint8_t nonce[16], block[16];
    size_t at = 0;
    wire_nonce(nonce, id, from);
    mbedtls_aes_crypt_ctr(&aes, n, &at, nonce, block, b, b);
}

static bool repeat(uint32_t from, uint32_t id)
{
    for (int i = 0; i < SEEN; i++) if (seen[i].id == id && seen[i].from == from) return true;
    seen[seen_at].from = from;
    seen[seen_at].id = id;
    seen_at = (seen_at + 1) % SEEN;
    return false;
}

static peer_t *peer(uint32_t node, bool make)
{
    int old = 0;
    for (int i = 0; i < peer_n; i++) {
        if (peers[i].node == node) return &peers[i];
        if (peers[i].heard < peers[old].heard) old = i;
    }
    if (!make) return NULL;
    peer_t *p = &peers[peer_n < PEERS_MAX ? peer_n++ : old];
    memset(p, 0, sizeof *p);
    p->node = node;
    return p;
}

static post_t *new_post(void)
{
    if (post_n < POSTS_MAX) post_n++;
    memmove(posts + 1, posts, (post_n - 1) * sizeof *posts);
    memset(posts, 0, sizeof *posts);
    posts->at = time(NULL);
    return posts;
}

static bool transmit(uint32_t to, uint32_t id, bool ack, uint8_t *body, int n)
{
    static uint8_t b[256];
    if (n <= 0 || n > 239) return false;
    for (int i = 0; i < 8; i++) {
        if (!lora_busy()) break;
        vTaskDelay(pdMS_TO_TICKS(80 + esp_random() % 400));
    }
    wire_head_put(b, &(wire_head_t){ .to = to, .from = me, .id = id, .hop = HOPS, .start = HOPS, .chan = channel, .ack = ack, .relay = me & 255 });
    memcpy(b + WIRE_HEAD, body, n);
    crypt(b + WIRE_HEAD, n, id, me);
    return lora_send(b, WIRE_HEAD + n);
}

static uint32_t new_id(void) { uint32_t v = esp_random(); return v ? v : 1; }

static void hear(const lora_packet_t *p)
{
    static uint8_t body[256];
    wire_head_t h;
    wire_data_t d;
    if (!wire_head_get(p->b, p->n, &h)) return;
    if (h.from == me) {
        take();
        bool mine = false;
        for (int i = 0; i < post_n; i++) if (posts[i].mine && posts[i].id == h.id) { mine = true; posts[i].state = PS_HEARD; }
        give();
        if (mine) { ESP_LOGI(TAG, "a neighbor passed our text on"); tell(0); }
        return;
    }
    if (repeat(h.from, h.id)) return;
    int n = p->n - WIRE_HEAD, hops = h.start >= h.hop ? h.start - h.hop : 0;
    bool ok = false, text = false;
    if (h.chan == channel && n > 0) {
        memcpy(body, p->b + WIRE_HEAD, n);
        crypt(body, n, h.id, h.from);
        ok = wire_data_get(body, n, &d);
    }
    take();
    heard++;
    peer_t *r = peer(h.from, true);
    r->heard = now_ms();
    r->hops = (uint8_t)hops;
    r->snr = p->snr;
    if (ok && d.port == PORT_NAME) {
        wire_name_t u;
        if (wire_name_get(d.load, d.n, &u)) { strcpy(r->name, u.name); strcpy(r->tag, u.tag); }
    }
    if (ok && d.port == PORT_PLACE) {
        double a, o;
        if (wire_place_get(d.load, d.n, &a, &o)) { r->lat = a; r->lon = o; r->place = true; }
    }
    if (ok && d.port == PORT_TEXT && !d.emoji && d.n > 0 && (h.to == WIRE_ALL || h.to == me)) {
        post_t *t = new_post();
        int k = d.n < WIRE_TEXT ? d.n : WIRE_TEXT;
        memcpy(t->text, d.load, k);
        t->from = h.from;
        t->id = h.id;
        t->hops = (uint8_t)hops;
        t->direct = h.to == me;
        fresh++;
        text = true;
        if (t->direct && h.ack) receipt = (receipt_t){ h.from, h.id };
    }
    give();
    ESP_LOGI(TAG, "heard %d bytes, %d dBm, %.1f dB, %d hops, %s %d", p->n, p->rssi, p->snr, hops, ok ? "kind" : "other channel", ok ? (int)d.port : h.chan);
    tell(text);
}

static void announce(void)
{
    uint8_t u[96], b[128];
    char name[24], tag[5];
    if (named_at && now_ms() - named_at < NAME_EVERY_S * 1000LL) return;
    snprintf(tag, sizeof tag, "%04x", (unsigned)(me & 0xFFFF));
    snprintf(name, sizeof name, "Ommatidion %s", tag);
    int n = wire_name_put(u, sizeof u, me, name, tag);
    if (transmit(WIRE_ALL, new_id(), false, b, wire_data_put(b, sizeof b, PORT_NAME, u, n, 0))) named_at = now_ms();
}

static int outgoing(void)
{
    static uint8_t b[256];
    static char text[WIRE_TEXT + 1];
    int64_t t = now_ms();
    int wait = 30000, k = -1;
    uint32_t id = 0;
    if (receipt.to) {
        static const uint8_t OK[] = { 0x18, 0 };
        uint8_t a[24];
        receipt_t r = receipt;
        receipt.to = 0;
        transmit(r.to, new_id(), false, a, wire_data_put(a, sizeof a, PORT_ROUTE, OK, 2, r.id));
    }
    take();
    for (int i = post_n - 1; i >= 0; i--) {
        post_t *p = &posts[i];
        if (!p->mine || p->state == PS_HEARD || p->state == PS_ALONE) continue;
        if (p->due > t) { if (p->due - t < wait) wait = (int)(p->due - t); continue; }
        if (p->tries >= TRIES) { p->state = PS_ALONE; tell(0); continue; }
        if (k < 0) { k = i; id = p->id; strcpy(text, p->text); }
    }
    give();
    if (k < 0) return wait;
    announce();
    bool ok = transmit(WIRE_ALL, id, true, b, wire_data_put(b, sizeof b, PORT_TEXT, text, (int)strlen(text), 0));
    take();
    for (int i = 0; i < post_n; i++) if (posts[i].mine && posts[i].id == id && posts[i].state != PS_HEARD) {
        posts[i].tries++;
        posts[i].state = ok ? PS_SENT : PS_WAITING;
        posts[i].due = now_ms() + 6000 + esp_random() % 3000;
    }
    give();
    tell(0);
    return 10;
}

static void run(void *arg)
{
    bool open = false;
    int64_t beat = 0;
    for (;;) {
        if (!want) {
            if (open) { lora_close(); open = false; ESP_LOGI(TAG, "off, %u bytes of stack left", (unsigned)uxTaskGetStackHighWaterMark(NULL)); }
            if (state != RS_FAILED) state = RS_OFF;
            tell(0);
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        if (!open) {
            state = RS_STARTING;
            tell(0);
            open = lora_open();
            state = open ? RS_ON : RS_FAILED;
            if (!open) want = false;
            tell(0);
            beat = now_ms();
            continue;
        }
        int wait = outgoing();
        int r = lora_wait(wait, &packet);
        if (r > 0) hear(&packet);
        if (r < 0) broken++;
        if (now_ms() - beat > 60000) {
            beat = now_ms();
            bool ok = lora_alive();
            ESP_LOGI(TAG, "%s, %d heard, %d broken, %d radios, noise %d dBm", ok ? "listening" : "chip lost, starting again", heard, broken, peer_n, lora_noise());
            if (!ok) { lora_close(); open = false; }
        }
    }
}

void mesh_begin(void)
{
    nvs_handle_t h;
    if (nvs_open("mesh", NVS_READWRITE, &h) == ESP_OK) {
        if (nvs_get_u32(h, "me", &me) != ESP_OK || !me) {
            do me = esp_random(); while (me < 256 || me == WIRE_ALL);
            nvs_set_u32(h, "me", me);
            nvs_commit(h);
        }
        nvs_close(h);
    }
    while (me < 256 || me == WIRE_ALL) me = esp_random();
    channel = wire_channel("LongFast", KEY, sizeof KEY);
    mbedtls_aes_init(&aes);
    mbedtls_aes_setkey_enc(&aes, KEY, 128);
    lock = xSemaphoreCreateMutex();
    assert(lock);
    xTaskCreatePinnedToCoreWithCaps(run, "mesh", 6144, NULL, 6, &task, 0, MALLOC_CAP_SPIRAM);
    assert(task);
}

void mesh_set(bool on)
{
    if (on && state == RS_FAILED) state = RS_OFF;
    want = on;
    xTaskNotifyGive(task);
}

void mesh_say(const char *text)
{
    if (!text[0]) return;
    take();
    post_t *p = new_post();
    strlcpy(p->text, text, sizeof p->text);
    p->mine = true;
    p->from = me;
    p->id = new_id();
    p->state = PS_WAITING;
    give();
    xTaskNotifyGive(task);
    tell(0);
}

void mesh_seen(void) { take(); fresh = 0; give(); M.radio.fresh = 0; }

static void call(const peer_t *p, uint32_t node, char *out, int n)
{
    if (p && p->name[0]) gfx_plain(out, n, p->name);
    else if (p && p->tag[0]) gfx_plain(out, n, p->tag);
    else out[0] = 0;
    if (!out[0]) snprintf(out, n, "RADIO %04X", (unsigned)(node & 0xFFFF));
}

void mesh_sync(void)
{
    gps_info_t g;
    int64_t t = now_ms();
    gps_get(&g);
    take();
    M.radio.state = state;
    M.radio.fresh = fresh;
    M.radio.heard = heard;
    ui_post_n = post_n;
    for (int i = 0; i < post_n; i++) {
        const post_t *p = &posts[i];
        ui_post_t *u = &ui_posts[i];
        time_t at = p->at + (time_t)wclock_tz_offset_min() * 60;
        struct tm tm;
        gmtime_r(&at, &tm);
        u->id = p->id;
        u->mine = p->mine;
        u->direct = p->direct;
        u->state = p->state;
        u->hops = p->hops;
        u->hh = wclock_time_valid() ? tm.tm_hour : -1;
        u->mm = tm.tm_min;
        gfx_plain(u->text, sizeof u->text, p->text);
        if (p->mine) strcpy(u->from, "YOU"); else call(peer(p->from, false), p->from, u->from, sizeof u->from);
    }
    static uint8_t order[PEERS_MAX];
    for (int i = 0; i < peer_n; i++) {
        int k = i;
        while (k && peers[order[k - 1]].heard < peers[i].heard) { order[k] = order[k - 1]; k--; }
        order[k] = (uint8_t)i;
    }
    ui_peer_n = peer_n;
    for (int i = 0; i < peer_n; i++) {
        const peer_t *p = &peers[order[i]];
        ui_peer_t *u = &ui_peers[i];
        call(p, p->node, u->name, sizeof u->name);
        u->hops = p->hops;
        u->ago_min = (int)((t - p->heard) / 60000);
        u->far_m = p->place && g.fix ? gps_distance(g.lat, g.lon, p->lat, p->lon) : -1;
    }
    give();
    ui_dirty();
}
