#include "maps.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_events.h"
#include "gps.h"
#include "link.h"
#include "map.h"
#include "store.h"
#include "ui.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define CACHE 40
#define CACHE_BYTES 1500000
#define KNOWN 512
#define WANTS 80
#define TRAIL 1500
#define TRAIL_M 12
#define TRAIL_GAP_US 40000000
#define RETRY_US 20000000

enum { K_NONE, K_CARD, K_MISSING, K_LOST };
typedef struct { map_tile_t t; uint8_t *own; uint32_t used; } kept_t;
typedef struct { uint64_t key; uint8_t state; } known_t;
typedef struct { int16_t z; int32_t x, y; bool load; float far; } want_t;

static const char *TAG = "maps";
static const float ZOOM[] = { 1.5f, 3, 6, 12, 25, 50 };
static SemaphoreHandle_t quick, slow;
static TaskHandle_t task;
static uint16_t *page[2];
static int back;
EXT_RAM_BSS_ATTR static kept_t kept[CACHE];
EXT_RAM_BSS_ATTR static known_t known[KNOWN];
EXT_RAM_BSS_ATTR static want_t wants[WANTS];
EXT_RAM_BSS_ATTR static map_spot_t trail[TRAIL], trail_copy[TRAIL];
EXT_RAM_BSS_ATTR static map_tile_t shown[CACHE];
static int known_at, trail_n, want_n;
static uint32_t uses;
static map_spot_t at, drawn_at, asked_at;
static float heading = -1, drawn_turn;
static int zoom = 1, source, left, trouble;
static bool north, is_open, redraw, ask_phone, tried_card, card_ok;
static char road[41];
static int64_t moved_us, trail_us, retry_us, asked_us;
static map_spot_t saved;

enum { FROM_NONE, FROM_CARD, FROM_PHONE, FROM_GPS };

static void in(SemaphoreHandle_t s) { xSemaphoreTake(s, portMAX_DELAY); }
static void out(SemaphoreHandle_t s) { xSemaphoreGive(s); }
static uint64_t key_of(int z, int x, int y) { return (uint64_t)z << 40 | (uint64_t)x << 20 | (uint32_t)y; }
static float apart(map_spot_t a, map_spot_t b) { return hypotf((float)(a.x - b.x), (float)(a.y - b.y)) * map_meters(a); }
static map_view_t view(void) { return map_view(at, ZOOM[zoom], north || heading < 0 ? 0 : heading, !north && heading >= 0); }

static void draw(void)
{
    in(quick);
    map_view_t v = view();
    int n = trail_n;
    memcpy(trail_copy, trail, n * sizeof *trail);
    redraw = false;
    bool have = source != FROM_NONE;
    float turn = heading;
    int z = zoom < 3 ? MAP_NEAR : MAP_WIDE;
    out(quick);
    if (!have) return;
    char name[41] = "";
    in(slow);
    int k = 0, first = 0;
    for (int i = 0; i < CACHE; i++) if (kept[i].own && kept[i].t.z == z) shown[k++] = kept[i].t;
    first = k;
    for (int i = 0; i < CACHE; i++) if (kept[i].own && kept[i].t.z == MAP_NEAR) shown[k < CACHE ? k++ : k - 1] = kept[i].t;
    map_draw(page[back], &v, shown, first, trail_copy, n);
    map_road(v.at, turn, shown + first, k - first, name, sizeof name);
    out(slow);
    in(quick);
    ui_map = page[back];
    back ^= 1;
    drawn_at = v.at;
    drawn_turn = v.turn;
    strlcpy(road, name, sizeof road);
    out(quick);
    app_post_simple(EV_MAP, 0);
}

static void run(void *arg)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (!is_open || !page[1]) continue;
        int64_t t = esp_timer_get_time();
        draw();
        static int slowest;
        int ms = (int)((esp_timer_get_time() - t) / 1000);
        if (ms > slowest) { slowest = ms; ESP_LOGI(TAG, "drawing took %d ms, %u bytes of stack left", ms, (unsigned)uxTaskGetStackHighWaterMark(NULL)); }
        vTaskDelay(pdMS_TO_TICKS(60));
    }
}

static void show(void) { redraw = true; if (task) xTaskNotifyGive(task); }

static int recall(uint64_t key)
{
    for (int i = 0; i < KNOWN; i++) if (known[i].key == key) return known[i].state;
    return K_NONE;
}

static void learn(uint64_t key, int state)
{
    for (int i = 0; i < KNOWN; i++) if (known[i].key == key) { known[i].state = state; return; }
    known[known_at] = (known_t){ key, state };
    known_at = (known_at + 1) % KNOWN;
}

static kept_t *find(int z, int x, int y)
{
    for (int i = 0; i < CACHE; i++) if (kept[i].own && kept[i].t.z == z && kept[i].t.x == x && kept[i].t.y == y) return &kept[i];
    return NULL;
}

static bool keep(int z, int x, int y, const char *b, int n)
{
    map_tile_t t = { .n = n, .z = z, .x = x, .y = y };
    uint8_t *own = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    if (!own) return false;
    memcpy(own, b, n);
    t.b = own;
    if (!map_check(&t)) { free(own); return false; }
    in(slow);
    int to = -1, bytes = n;
    for (int i = 0; i < CACHE; i++) if (kept[i].own) bytes += kept[i].t.n; else to = i;
    while (to < 0 || bytes > CACHE_BYTES) {
        int old = -1;
        for (int i = 0; i < CACHE; i++) if (kept[i].own && (old < 0 || kept[i].used < kept[old].used)) old = i;
        if (old < 0) break;
        bytes -= kept[old].t.n;
        free(kept[old].own);
        kept[old].own = NULL;
        to = old;
    }
    kept[to] = (kept_t){ t, own, ++uses };
    out(slow);
    return true;
}

static void want(int z, int x, int y, bool load, map_spot_t c)
{
    int side = 1 << z;
    if (x < 0 || y < 0 || x >= side || y >= side || want_n >= WANTS) return;
    for (int i = 0; i < want_n; i++) if (wants[i].z == z && wants[i].x == x && wants[i].y == y) return;
    float dx = (float)(x + .5 - c.x * side), dy = (float)(y + .5 - c.y * side);
    wants[want_n++] = (want_t){ z, x, y, load, dx * dx + dy * dy + (load ? 0 : 1000) + (z == MAP_WIDE && !load ? 3 : 0) };
}

static int nearer(const void *a, const void *b)
{
    float d = ((const want_t *)a)->far - ((const want_t *)b)->far;
    return d < 0 ? -1 : d > 0;
}

static void plan(const map_view_t *v, int z)
{
    want_n = 0;
    int cx = (int)(v->at.x * (1 << z)), cy = (int)(v->at.y * (1 << z));
    int nx = (int)(v->at.x * (1 << MAP_NEAR)), ny = (int)(v->at.y * (1 << MAP_NEAR));
    want(MAP_NEAR, nx, ny, true, v->at);
    for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) if (map_touches(v, z, cx + dx, cy + dy)) want(z, cx + dx, cy + dy, true, v->at);
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) want(MAP_NEAR, nx + dx, ny + dy, false, v->at);
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) want(MAP_WIDE, (nx >> 3) + dx, (ny >> 3) + dy, false, v->at);
    qsort(wants, want_n, sizeof *wants, nearer);
}

static void name_file(const want_t *w, char *path, int most) { snprintf(path, most, "%s/%d/%d/%d.map", STORE_MAPS, w->z, (int)w->x, (int)w->y); }

static void place(double lat, double lon, int from)
{
    in(quick);
    if (source < from) { at = map_spot(lat, lon); source = from; }
    out(quick);
    show();
}

static void first_place(void)
{
    if (!tried_card && source == FROM_NONE) {
        tried_card = true;
        int n;
        bool missing;
        double lat, lon;
        char *b = store_card() ? store_read(STORE_MAPS "/last.txt", 64, &n, &missing) : NULL;
        if (b && sscanf(b, "%lf %lf", &lat, &lon) == 2 && fabs(lat) <= 85 && fabs(lon) <= 180) { place(lat, lon, FROM_CARD); saved = at; }
        free(b);
    }
    if (ask_phone && source < FROM_PHONE && link_maps()) {
        ask_phone = false;
        char b[64];
        int n;
        double lat, lon;
        if (link_fetch("here:", b, sizeof b - 1, &n, NULL) == LINK_OK) {
            b[n] = 0;
            if (sscanf(b, "%lf %lf", &lat, &lon) == 2 && fabs(lat) <= 85 && fabs(lon) <= 180) place(lat, lon, FROM_PHONE);
        }
    }
}

static void save_place(void)
{
    in(quick);
    map_spot_t s = at;
    bool due = source >= FROM_PHONE && (saved.x == 0 || apart(s, saved) > 400);
    out(quick);
    if (!due || !card_ok) return;
    double lat, lon;
    char b[48];
    map_place(s, &lat, &lon);
    int n = snprintf(b, sizeof b, "%.5f %.5f\n", lat, lon);
    saved = s;
    store_write(STORE_MAPS "/last.txt", b, n);
}

bool maps_work(void)
{
    if (!is_open) return false;
    first_place();
    if (source == FROM_NONE) return false;
    in(quick);
    map_view_t v = view();
    int z = zoom < 3 ? MAP_NEAR : MAP_WIDE;
    out(quick);
    plan(&v, z);
    int missing = 0;
    const want_t *next = NULL;
    char path[80], url[48];
    for (int i = 0; i < want_n; i++) {
        want_t *w = &wants[i];
        uint64_t key = key_of(w->z, w->x, w->y);
        kept_t *k = find(w->z, w->x, w->y);
        if (k) { k->used = ++uses; continue; }
        int st = recall(key);
        if (st == K_CARD && !w->load) continue;
        if (st == K_NONE || st == K_CARD) {
            card_ok = store_card();
            bool gone = true;
            int n = 0;
            name_file(w, path, sizeof path);
            if (card_ok && !w->load) gone = !store_has(path);
            char *b = card_ok && w->load ? store_read(path, MAP_MOST, &n, &gone) : NULL;
            bool good = b && keep(w->z, w->x, w->y, b, n);
            free(b);
            learn(key, good || (!w->load && !gone) ? K_CARD : K_MISSING);
            if (good) { show(); return true; }
            if (!gone && !w->load) continue;
        }
        if (!w->load && (st == K_LOST || !card_ok)) continue;
        missing++;
        if (!next) next = w;
    }
    left = missing;
    if (!next) { trouble = 0; save_place(); return false; }
    if (!link_ready()) { trouble = 1; return false; }
    if (!link_maps()) { trouble = 2; return false; }
    int64_t now = esp_timer_get_time();
    if (now < retry_us) return false;
    trouble = 0;
    char *b = heap_caps_malloc(MAP_MOST, MALLOC_CAP_SPIRAM);
    if (!b) return false;
    int n = 0;
    want_t w = *next;
    snprintf(url, sizeof url, "map:%d/%d/%d", w.z, (int)w.x, (int)w.y);
    int e = link_fetch(url, b, MAP_MOST, &n, NULL);
    map_tile_t t = { .b = (uint8_t *)b, .n = n, .z = w.z, .x = w.x, .y = w.y };
    bool good = e == LINK_OK && map_check(&t);
    if (good) {
        if (w.load) { keep(w.z, w.x, w.y, b, n); show(); }
        name_file(&w, path, sizeof path);
        bool put = store_card() && store_folder(w.z, w.x) && store_write(path, b, n);
        learn(key_of(w.z, w.x, w.y), put ? K_CARD : K_LOST);
        if (!put) ESP_LOGW(TAG, "square not saved");
        left--;
    } else {
        trouble = 3;
        retry_us = esp_timer_get_time() + RETRY_US;
    }
    free(b);
    return good;
}

void maps_fix(double lat, double lon, float hdop)
{
    if (hdop <= 0 || hdop > 4) return;
    map_spot_t s = map_spot(lat, lon);
    int64_t now = esp_timer_get_time();
    in(quick);
    float d = trail_n ? apart(s, trail[trail_n - 1]) : TRAIL_M;
    if (d >= TRAIL_M * (hdop > 1.5f ? hdop / 1.5f : 1)) {
        if (trail_n > TRAIL - 2) { trail_n -= TRAIL / 4; memmove(trail, trail + TRAIL / 4, trail_n * sizeof *trail); }
        if (trail_n && now - trail_us > TRAIL_GAP_US) trail[trail_n++] = (map_spot_t){ NAN, NAN };
        trail[trail_n++] = s;
    }
    trail_us = now;
    out(quick);
}

bool maps_moving(void) { return moved_us && esp_timer_get_time() - moved_us < 180000000; }

void maps_key(int what)
{
    in(quick);
    if (what == 1 && zoom > 0) zoom--;
    if (what == 2 && zoom < (int)(sizeof ZOOM / sizeof *ZOOM) - 1) zoom++;
    if (what == 3) north = !north;
    out(quick);
    asked_us = 0;
    show();
}

void maps_tick(bool open)
{
    int64_t now = esp_timer_get_time();
    if (!open) { is_open = false; return; }
    if (!is_open) {
        is_open = true;
        ask_phone = true;
        asked_us = 0;
        for (int i = 0; i < 2 && !page[i]; i++) page[i] = heap_caps_aligned_alloc(64, SW * SH * 2, MALLOC_CAP_SPIRAM);
        if (!page[1]) ESP_LOGE(TAG, "no memory for the map");
        else ESP_LOGI(TAG, "open, %u KB of outside memory left", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
        redraw = true;
    }
    gps_info_t g;
    gps_get(&g);
    in(quick);
    if (g.fix) {
        at = map_spot(g.lat, g.lon);
        source = FROM_GPS;
        if (g.kmh > 7) { moved_us = now; if (g.course >= 0) heading = g.course * (float)M_PI / 180; }
    }
    map_view_t v = view();
    bool turned = fabsf(remainderf(v.turn - drawn_turn, 2 * (float)M_PI)) > .035f;
    bool draw_it = source != FROM_NONE && (redraw || turned || apart(at, drawn_at) > ZOOM[zoom]);
    bool ask = !asked_us || apart(at, asked_at) > 60 || ((left || source < FROM_GPS) && now - asked_us > 3000000);
    if (ask) { asked_us = now; asked_at = at; }
    M.map.ready = page[1] != NULL;
    M.map.have = source;
    M.map.north = north;
    M.map.fix = g.fix;
    M.map.heading = heading;
    M.map.ahead = !north && heading >= 0;
    M.map.left = left;
    M.map.trouble = trouble;
    M.map.zoom = zoom;
    gfx_plain(M.map.road, sizeof M.map.road, road);
    out(quick);
    if (draw_it) xTaskNotifyGive(task);
    if (ask) store_map();
}

void maps_begin(void)
{
    quick = xSemaphoreCreateMutex();
    slow = xSemaphoreCreateMutex();
    assert(quick && slow);
    xTaskCreatePinnedToCoreWithCaps(run, "map", 6144, NULL, 2, &task, 0, MALLOC_CAP_SPIRAM);
    assert(task);
}
