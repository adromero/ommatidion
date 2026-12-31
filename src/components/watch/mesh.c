#include "mesh.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "app_events.h"
#include "core.h"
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
#include "mbedtls/md.h"
#include "nvs.h"

#define SEEN 64
#define TRIES 3
#define HOPS 3
#define NAME_EVERY_S (3 * 3600)

typedef struct { uint32_t id, from, mark; char who[33], text[WIRE_TEXT + 1]; time_t at; bool mine, direct, fresh; uint8_t net, chan, state, tries, hops; int64_t due; } post_t;
typedef struct { uint32_t node; char name[40], tag[8]; int64_t heard; double lat, lon; bool place; uint8_t net, hops; float snr; } peer_t;
typedef struct { uint32_t to, id; uint8_t chan; } receipt_t;

static const char *TAG = "mesh";
static SemaphoreHandle_t lock;
static TaskHandle_t task;
static volatile bool want;
static int state;
static uint32_t me;
EXT_RAM_BSS_ATTR static radio_conf_t conf, asked;
static volatile bool changed;
static struct { uint8_t key[32]; int n; uint8_t hash; } chans[RADIO_CHANS];
static int chan_n, net;
EXT_RAM_BSS_ATTR static post_t posts[POSTS_MAX];
EXT_RAM_BSS_ATTR static peer_t peers[PEERS_MAX];
static int post_n, peer_n, heard, broken;
static struct { uint32_t from, id; } seen[SEEN];
static int seen_at;
static int64_t named_at;
static receipt_t receipt;
static lora_packet_t packet;

static void take(void) { xSemaphoreTake(lock, portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }
static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static void tell(int what) { app_post_simple(EV_MESH_ALERT, what); }

static void crypt(int c, uint8_t *b, int n, uint32_t id, uint32_t from)
{
    uint8_t nonce[16], block[16];
    size_t at = 0;
    mbedtls_aes_context aes;
    if (!chans[c].n) return;
    wire_nonce(nonce, id, from);
    mbedtls_aes_init(&aes);
    mbedtls_aes_setkey_enc(&aes, chans[c].key, chans[c].n * 8);
    mbedtls_aes_crypt_ctr(&aes, n, &at, nonce, block, b, b);
    mbedtls_aes_free(&aes);
}

static void blocks(int c, uint8_t *b, int n, int mode)
{
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    if (mode == MBEDTLS_AES_ENCRYPT) mbedtls_aes_setkey_enc(&aes, chans[c].key, 128);
    else mbedtls_aes_setkey_dec(&aes, chans[c].key, 128);
    for (int i = 0; i + 16 <= n; i += 16) mbedtls_aes_crypt_ecb(&aes, mode, b + i, b + i);
    mbedtls_aes_free(&aes);
}

static bool seal(int c, const uint8_t *b, int n, uint8_t out[2])
{
    uint8_t h[32];
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), chans[c].key, 32, b, n, h)) return false;
    memcpy(out, h, 2);
    return true;
}

static int moved_to(const radio_conf_t *a, const radio_conf_t *b, int k, int i)
{
    if (i >= a->n[k]) return 255;
    for (int j = 0; j < b->n[k]; j++) if (!memcmp(&a->chan[k][i], &b->chan[k][j], sizeof b->chan[k][j])) return j;
    return 255;
}

static void apply(void)
{
    net = conf.net;
    chan_n = conf.n[net];
    for (int i = 0; i < chan_n; i++) {
        uint8_t h[32];
        chans[i].n = radio_key(&conf, i, chans[i].key);
        if (net == NET_TASTIC) chans[i].hash = wire_channel(radio_chan_name(&conf, net, i), chans[i].key, chans[i].n);
        else if (!mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), chans[i].key, chans[i].n, h)) chans[i].hash = h[0];
    }
}

static bool repeat(uint32_t from, uint32_t id)
{
    for (int i = 0; i < SEEN; i++) if (seen[i].id == id && seen[i].from == from) return true;
    seen[seen_at].from = from;
    seen[seen_at].id = id;
    seen_at = (seen_at + 1) % SEEN;
    return false;
}

static peer_t *peer(int on, uint32_t node, bool make)
{
    int old = 0;
    for (int i = 0; i < peer_n; i++) {
        if (peers[i].node == node && peers[i].net == on) return &peers[i];
        if (peers[i].heard < peers[old].heard) old = i;
    }
    if (!make) return NULL;
    peer_t *p = &peers[peer_n < PEERS_MAX ? peer_n++ : old];
    memset(p, 0, sizeof *p);
    p->node = node;
    p->net = (uint8_t)on;
    return p;
}

static post_t *new_post(void)
{
    if (post_n < POSTS_MAX) post_n++;
    memmove(posts + 1, posts, (post_n - 1) * sizeof *posts);
    memset(posts, 0, sizeof *posts);
    posts->at = time(NULL);
    posts->net = (uint8_t)net;
    return posts;
}

static void quiet(void)
{
    for (int i = 0; i < 8; i++) {
        if (!lora_busy()) break;
        vTaskDelay(pdMS_TO_TICKS(80 + esp_random() % 400));
    }
}

static bool transmit(int c, uint32_t to, uint32_t id, bool ack, uint8_t *body, int n)
{
    static uint8_t b[256];
    if (n <= 0 || n > 239) return false;
    quiet();
    wire_head_put(b, &(wire_head_t){ .to = to, .from = me, .id = id, .hop = HOPS, .start = HOPS, .chan = chans[c].hash, .ack = ack, .relay = me & 255 });
    memcpy(b + WIRE_HEAD, body, n);
    crypt(c, b + WIRE_HEAD, n, id, me);
    return lora_send(b, WIRE_HEAD + n);
}

static bool transmit_core(int c, uint32_t at, const char *text, uint32_t *mark)
{
    static uint8_t b[256];
    core_frame_t f;
    b[0] = CORE_GROUP_TEXT << 2 | 1;
    b[1] = 0;
    b[2] = chans[c].hash;
    int n = core_text_put(b + 5, at, conf.name, text);
    blocks(c, b + 5, n, MBEDTLS_AES_ENCRYPT);
    if (!seal(c, b + 5, n, b + 3) || !core_frame(b, n + 5, &f)) return false;
    *mark = core_mark(&f);
    repeat(CORE_GROUP_TEXT, *mark);
    quiet();
    return lora_send(b, n + 5);
}

static uint32_t new_id(void) { uint32_t v = esp_random(); return v ? v : 1; }

static bool echo(uint32_t id, uint32_t mark)
{
    bool mine = false;
    take();
    for (int i = 0; i < post_n; i++) if (posts[i].mine && (id ? posts[i].id == id : posts[i].mark == mark)) { mine = true; posts[i].state = PS_HEARD; }
    give();
    if (mine) { ESP_LOGI(TAG, "a neighbor passed our text on"); tell(0); }
    return mine;
}

static void hear_core(const lora_packet_t *p)
{
    static uint8_t body[256];
    core_frame_t f;
    core_advert_t a;
    core_text_t t;
    bool text = false;
    if (!core_frame(p->b, p->n, &f)) return;
    uint32_t mark = core_mark(&f);
    if (echo(0, mark) || repeat(f.kind, mark)) return;
    int c = -1, n = f.n - 3;
    if (f.kind == CORE_GROUP_TEXT && n >= 16 && !(n & 15)) for (int i = 0; i < chan_n && c < 0; i++) {
        uint8_t m[2];
        if (chans[i].hash != f.load[0] || !seal(i, f.load + 3, n, m) || memcmp(m, f.load + 1, 2)) continue;
        memcpy(body, f.load + 3, n);
        blocks(i, body, n, MBEDTLS_AES_DECRYPT);
        if (core_text_get(body, n, &t)) c = i;
    }
    take();
    heard++;
    if (core_advert(&f, &a)) {
        peer_t *r = peer(NET_CORE, a.node, true);
        r->heard = now_ms();
        r->hops = f.hops;
        r->snr = p->snr;
        r->place = a.place;
        r->lat = a.lat;
        r->lon = a.lon;
        if (a.name[0]) strcpy(r->name, a.name);
    }
    if (c >= 0) {
        post_t *q = new_post();
        strlcpy(q->text, t.text, sizeof q->text);
        strcpy(q->who, t.who);
        q->id = mark;
        q->chan = (uint8_t)c;
        q->hops = f.hops;
        q->fresh = text = true;
    }
    give();
    ESP_LOGI(TAG, "heard %d bytes, %d dBm, %.1f dB, %d hops, kind %d%s", p->n, p->rssi, p->snr, f.hops, f.kind, c >= 0 ? ", our channel" : "");
    tell(text);
}

static void hear(const lora_packet_t *p)
{
    static uint8_t body[256];
    wire_head_t h;
    wire_data_t d;
    if (!wire_head_get(p->b, p->n, &h)) return;
    if (h.from == me) { echo(h.id, 0); return; }
    if (repeat(h.from, h.id)) return;
    int n = p->n - WIRE_HEAD, hops = h.start >= h.hop ? h.start - h.hop : 0;
    bool ok = false, text = false;
    int c = 0;
    for (int i = 0; i < chan_n && !ok && n > 0; i++) {
        if (h.chan != chans[i].hash) continue;
        memcpy(body, p->b + WIRE_HEAD, n);
        crypt(i, body, n, h.id, h.from);
        ok = wire_data_get(body, n, &d);
        c = i;
    }
    take();
    heard++;
    peer_t *r = peer(NET_TASTIC, h.from, true);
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
        t->chan = (uint8_t)c;
        t->fresh = true;
        text = true;
        if (t->direct && h.ack) receipt = (receipt_t){ h.from, h.id, (uint8_t)c };
    }
    give();
    ESP_LOGI(TAG, "heard %d bytes, %d dBm, %.1f dB, %d hops, %s %d", p->n, p->rssi, p->snr, hops, ok ? "kind" : "other channel", ok ? (int)d.port : h.chan);
    tell(text);
}

static void announce(void)
{
    uint8_t u[96], b[128];
    char tag[5];
    if (named_at && now_ms() - named_at < NAME_EVERY_S * 1000LL) return;
    snprintf(tag, sizeof tag, "%04x", (unsigned)(me & 0xFFFF));
    int n = wire_name_put(u, sizeof u, me, conf.name, tag);
    if (transmit(0, WIRE_ALL, new_id(), false, b, wire_data_put(b, sizeof b, PORT_NAME, u, n, 0))) named_at = now_ms();
}

static int outgoing(void)
{
    static uint8_t b[256];
    static char text[WIRE_TEXT + 1];
    int64_t t = now_ms();
    int wait = 30000, k = -1, c = 0;
    uint32_t id = 0, at = 0, mark = 0;
    if (receipt.to) {
        static const uint8_t OK[] = { 0x18, 0 };
        uint8_t a[24];
        receipt_t r = receipt;
        receipt.to = 0;
        if (r.chan < chan_n) transmit(r.chan, r.to, new_id(), false, a, wire_data_put(a, sizeof a, PORT_ROUTE, OK, 2, r.id));
    }
    take();
    for (int i = post_n - 1; i >= 0 && !changed; i--) {
        post_t *p = &posts[i];
        if (!p->mine || p->net != net || p->state == PS_HEARD || p->state == PS_ALONE) continue;
        if (p->due > t) { if (p->due - t < wait) wait = (int)(p->due - t); continue; }
        if (p->tries >= (net == NET_CORE ? 2 : TRIES) || p->chan >= chan_n) { p->state = PS_ALONE; tell(0); continue; }
        if (k < 0) { k = i; id = p->id; c = p->chan; at = (uint32_t)p->at; strcpy(text, p->text); }
    }
    give();
    if (changed) return 0;
    if (k < 0) return wait;
    bool ok;
    if (net == NET_CORE) ok = transmit_core(c, at, text, &mark);
    else { announce(); ok = transmit(c, WIRE_ALL, id, true, b, wire_data_put(b, sizeof b, PORT_TEXT, text, (int)strlen(text), 0)); }
    take();
    for (int i = 0; i < post_n; i++) if (posts[i].mine && posts[i].id == id && posts[i].state != PS_HEARD) {
        posts[i].tries++;
        posts[i].mark = mark;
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
        if (changed) {
            if (open) lora_close();
            open = false;
            take();
            changed = false;
            conf = asked;
            apply();
            named_at = 0;
            receipt.to = 0;
            give();
        }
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
            radio_setup_t s;
            radio_setup(&conf, &s);
            open = lora_open(&s);
            state = open ? RS_ON : RS_FAILED;
            if (!open) want = false;
            tell(0);
            beat = now_ms();
            continue;
        }
        int wait = outgoing();
        int r = lora_wait(wait, &packet);
        if (r > 0) { if (net == NET_CORE) hear_core(&packet); else hear(&packet); }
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
    size_t n = sizeof conf;
    if (nvs_open("mesh", NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_blob(h, "conf", &conf, &n) != ESP_OK || n != sizeof conf) conf.version = 0;
        nvs_close(h);
    }
    if (!radio_good(&conf)) radio_default(&conf, me);
    asked = conf;
    apply();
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

bool mesh_conf(const radio_conf_t *c)
{
    nvs_handle_t h;
    if (!radio_good(c)) return false;
    if (memcmp(c, &asked, sizeof *c)) {
        take();
        for (int i = 0; i < post_n; i++) {
            posts[i].chan = (uint8_t)moved_to(&asked, c, posts[i].net, posts[i].chan);
            if (posts[i].mine && posts[i].state != PS_HEARD) posts[i].state = PS_ALONE;
        }
        asked = *c;
        changed = true;
        give();
        if (nvs_open("mesh", NVS_READWRITE, &h) == ESP_OK) {
            if (nvs_set_blob(h, "conf", c, sizeof *c) != ESP_OK || nvs_commit(h) != ESP_OK) ESP_LOGE(TAG, "settings not saved");
            nvs_close(h);
        }
        if (state == RS_FAILED) state = RS_OFF;
        xTaskNotifyGive(task);
        lora_poke();
    }
    return true;
}

void mesh_net(int k)
{
    static radio_conf_t c;
    c = asked;
    c.net = (uint8_t)k;
    mesh_conf(&c);
}

void mesh_say(int chan, const char *text)
{
    if (!text[0] || chan < 0 || chan >= asked.n[asked.net]) return;
    take();
    post_t *p = new_post();
    strlcpy(p->text, text, sizeof p->text);
    p->mine = true;
    p->from = me;
    p->net = asked.net;
    p->chan = (uint8_t)chan;
    p->id = new_id();
    p->state = PS_WAITING;
    give();
    xTaskNotifyGive(task);
    tell(0);
}

void mesh_seen(int chan)
{
    take();
    for (int i = 0; i < post_n; i++) if (posts[i].net == asked.net && (chan < 0 || posts[i].chan == chan)) posts[i].fresh = false;
    give();
    mesh_sync();
}

int mesh_report(char *b, int most)
{
    radio_setup_t s;
    take();
    int n = radio_text(&asked, want, b, most);
    radio_setup(&asked, &s);
    if (n) n += snprintf(b + n, most - n, "S\t%d\t%d\t%d\t%u\n", state, heard, broken, (unsigned)(s.hz / 1000));
    give();
    return n < most ? n : 0;
}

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
    M.radio.fresh = 0;
    M.radio.heard = heard;
    M.radio.net = asked.net;
    M.radio.room = asked.net == NET_CORE ? CORE_TEXT - 2 - (int)strlen(asked.name) : CORE_TEXT;
    M.radio.chans = asked.n[asked.net];
    for (int i = 0; i < M.radio.chans; i++) {
        ui_chan_t *c = &M.radio.chan[i];
        gfx_plain(c->name, sizeof c->name, radio_chan_name(&asked, asked.net, i));
        c->open = radio_open(&asked, asked.net, i);
        c->fresh = 0;
    }
    ui_post_n = 0;
    for (int i = 0; i < post_n; i++) {
        const post_t *p = &posts[i];
        if (p->net != asked.net || p->chan >= M.radio.chans) continue;
        ui_post_t *u = &ui_posts[ui_post_n++];
        if (p->fresh) { M.radio.fresh++; M.radio.chan[p->chan].fresh++; }
        u->fresh = p->fresh;
        u->chan = p->chan;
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
        if (p->mine) strcpy(u->from, "YOU");
        else if (p->net == NET_CORE) gfx_plain(u->from, sizeof u->from, p->who[0] ? p->who : "UNKNOWN");
        else call(peer(NET_TASTIC, p->from, false), p->from, u->from, sizeof u->from);
    }
    static uint8_t order[PEERS_MAX];
    int m = 0;
    for (int i = 0; i < peer_n; i++) {
        if (peers[i].net != asked.net) continue;
        int k = m++;
        while (k && peers[order[k - 1]].heard < peers[i].heard) { order[k] = order[k - 1]; k--; }
        order[k] = (uint8_t)i;
    }
    ui_peer_n = m;
    for (int i = 0; i < m; i++) {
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

int mesh_posts(char *b, int most)
{
    int n = 0;
    b[0] = 0;
    take();
    for (int i = 0; i < post_n; i++) {
        const post_t *p = &posts[i];
        const peer_t *r = p->net == NET_TASTIC && !p->mine ? peer(NET_TASTIC, p->from, false) : NULL;
        char who[40], text[WIRE_TEXT + 1], line[320];
        if (p->net != asked.net || p->chan >= asked.n[asked.net]) continue;
        if (r && r->name[0]) strcpy(who, r->name);
        else if (p->net == NET_CORE || p->mine) strcpy(who, p->who);
        else snprintf(who, sizeof who, "Radio %04X", (unsigned)(p->from & 0xFFFF));
        strcpy(text, p->text);
        for (char *c = who; *c; c++) if ((uint8_t)*c < 32) *c = ' ';
        for (char *c = text; *c; c++) if ((uint8_t)*c < 32) *c = ' ';
        int k = snprintf(line, sizeof line, "P\t%08x\t%d\t%d\t%d\t%d\t%lld\t%s\t%s\n", (unsigned)p->id, p->mine, p->chan, p->state, p->hops, (long long)p->at, who, text);
        if (k >= (int)sizeof line || n + k >= most) break;
        memcpy(b + n, line, k + 1);
        n += k;
    }
    give();
    return n;
}
