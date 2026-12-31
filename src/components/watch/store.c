#include "store.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app_events.h"
#include "card.h"
#include "gps.h"
#include "link.h"
#include "maps.h"
#include "net.h"
#include "power.h"
#include "run.h"
#include "web.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"

#ifndef APPS_BASE
#define APPS_BASE "https://raw.githubusercontent.com/adromero/ommatidion/main/apps/"
#endif
#define HOME CARD_ROOT "/ommatidion"
#define APPS HOME "/apps"
#define DATA HOME "/data"
#define WALKS HOME "/walks"
#define MOST 65536
#define INDEX_MOST 32768

enum { DO_SCAN, DO_LOOK, DO_GET, DO_DROP, DO_OPEN, DO_WALK, DO_MAP };
enum { E_NONE, E_NO_WIFI, E_NO_ANSWER, E_BAD_COPY, E_NO_CARD, E_FULL, E_CARD };
typedef struct { int what; char id[17]; } order_t;

static const char *TAG = "store";
static QueueHandle_t orders;
static SemaphoreHandle_t lock;
EXT_RAM_BSS_ATTR static ui_item_t items[ITEMS_MAX];
EXT_RAM_BSS_ATTR static uint8_t hashes[ITEMS_MAX][32];
EXT_RAM_BSS_ATTR static char data[RUN_DATA], pending[RUN_DATA];
static int count, state, error, percent;
static bool have_card;
static char data_id[17];
static int64_t save_at;
static char *source;
static int source_n;
static const char *open_error;
static volatile bool map_due;

static void take(void) { xSemaphoreTake(lock, portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }
static void tell(void) { app_post_simple(EV_SD, 0); }

static bool good_id(const char *s)
{
    size_t n = strlen(s);
    if (!n || n > 16) return false;
    for (size_t i = 0; i < n; i++) if (!islower((unsigned char)s[i]) && !isdigit((unsigned char)s[i])) return false;
    return true;
}

static int find(const char *id)
{
    for (int i = 0; i < count; i++) if (!strcmp(items[i].id, id)) return i;
    return -1;
}

static bool open_card(void)
{
    have_card = card_open();
    if (!have_card) return false;
    mkdir(HOME, 0777);
    mkdir(APPS, 0777);
    mkdir(DATA, 0777);
    return true;
}

static bool again(int go)
{
    ESP_LOGW(TAG, "card trouble, try %d", go + 1);
    card_close();
    return go < 2 && open_card();
}

static char *read_file(const char *path, int most, int *n, bool *missing)
{
    char *b = heap_caps_malloc(most + 1, MALLOC_CAP_SPIRAM);
    *missing = false;
    for (int go = 0; b; go++) {
        errno = 0;
        FILE *f = fopen(path, "rb");
        if (!f && errno == ENOENT) { *missing = true; break; }
        if (f) {
            *n = (int)fread(b, 1, most, f);
            bool ok = !ferror(f);
            fclose(f);
            if (ok) { b[*n] = 0; return b; }
        }
        if (!again(go)) break;
    }
    free(b);
    return NULL;
}

static int write_once(const char *path, const char *b, int n)
{
    static const char TMP[] = HOME "/new.tmp";
    FILE *f = fopen(TMP, "wb");
    if (!f) return errno == ENOSPC ? E_FULL : E_CARD;
    bool ok = (int)fwrite(b, 1, n, f) == n;
    int e = errno;
    ok &= fclose(f) == 0;
    if (ok) {
        ok = !unlink(path) || errno == ENOENT;
        ok = ok && rename(TMP, path) == 0;
        e = errno;
    }
    return ok ? E_NONE : e == ENOSPC ? E_FULL : E_CARD;
}

static int write_file(const char *path, const char *b, int n)
{
    int e = E_CARD;
    for (int go = 0; go < 3; go++) {
        e = write_once(path, b, n);
        if (e != E_CARD || !again(go)) break;
    }
    return e;
}

bool store_card(void) { return open_card(); }
char *store_read(const char *path, int most, int *n, bool *missing) { return read_file(path, most, n, missing); }
bool store_write(const char *path, const char *b, int n) { return write_file(path, b, n) == E_NONE; }

bool store_has(const char *path)
{
    struct stat s;
    return !stat(path, &s) && s.st_size > 2;
}

bool store_folder(int z, int x)
{
    char p[64];
    mkdir(STORE_MAPS, 0777);
    snprintf(p, sizeof p, STORE_MAPS "/%d", z);
    mkdir(p, 0777);
    snprintf(p, sizeof p, STORE_MAPS "/%d/%d", z, x);
    return !mkdir(p, 0777) || errno == EEXIST;
}

static void write_data(void)
{
    char path[64], id[17];
    take();
    bool due = save_at != 0;
    save_at = 0;
    strlcpy(id, data_id, sizeof id);
    strlcpy(pending, data, sizeof pending);
    give();
    if (!due || !id[0] || !open_card()) return;
    snprintf(path, sizeof path, DATA "/%s.txt", id);
    int e = write_file(path, pending, (int)strlen(pending));
    if (e) ESP_LOGW(TAG, "saving failed: %d", e);
}

static int by_name(const void *a, const void *b) { return strcmp(((const ui_item_t *)a)->name, ((const ui_item_t *)b)->name); }

static void scan(void)
{
    ui_item_t *list = heap_caps_calloc(ITEMS_MAX, sizeof *list, MALLOC_CAP_SPIRAM);
    if (!list) return;
    int n = 0;
    DIR *d = open_card() ? opendir(APPS) : NULL;
    struct dirent *e;
    while (d && n < ITEMS_MAX && (e = readdir(d))) {
        char id[24], path[64], top[640];
        size_t k = strlen(e->d_name);
        if (k < 5 || k > 20 || strcasecmp(e->d_name + k - 4, ".lua")) continue;
        for (size_t i = 0; i < k - 4; i++) id[i] = tolower((unsigned char)e->d_name[i]);
        id[k - 4] = 0;
        if (!good_id(id)) continue;
        snprintf(path, sizeof path, APPS "/%s.lua", id);
        FILE *f = fopen(path, "rb");
        if (!f) f = fopen(path, "rb");
        if (!f) continue;
        size_t got = fread(top, 1, sizeof top, f);
        fclose(f);
        run_info_t o;
        if (!run_info(top, got, &o)) continue;
        ui_item_t *a = &list[n++];
        strlcpy(a->id, id, sizeof a->id);
        strlcpy(a->name, o.name, sizeof a->name);
        strlcpy(a->about, o.about, sizeof a->about);
        strlcpy(a->author, o.author, sizeof a->author);
        a->color = o.color;
        a->kind = o.kind;
        a->version = o.version;
        a->here = true;
    }
    if (d) closedir(d);
    qsort(list, n, sizeof *list, by_name);
    take();
    memcpy(items, list, ITEMS_MAX * sizeof *list);
    count = n;
    give();
    free(list);
    ESP_LOGI(TAG, "card %s, %d apps", have_card ? "ok" : "missing", n);
}

static void moved(int p) { percent = p; if (state == H_GETTING) tell(); }

static int bring(const char *name, char *b, int most, int *n)
{
    char url[160];
    int64_t size;
    int status;
    snprintf(url, sizeof url, "%s%s", APPS_BASE, name);
    if (link_fetch(url, b, most, n, moved) == LINK_OK) { b[*n] = 0; return E_NONE; }
    net_hold(NET_FOR_STORE, true);
    if (!net_wait_up(20000)) return E_NO_WIFI;
    esp_http_client_handle_t c = web_open(url, &size, &status);
    if (!c) return E_NO_ANSWER;
    *n = 0;
    while (*n < most) {
        int want = most - *n < 2048 ? most - *n : 2048, r = web_read(c, b + *n, want);
        if (r < 0) { esp_http_client_cleanup(c); return E_NO_ANSWER; }
        *n += r;
        if (size > 0) percent = (int)(*n * 100 / size);
        if (state == H_GETTING) tell();
        if (r < want) break;
    }
    bool whole = esp_http_client_is_complete_data_received(c);
    esp_http_client_cleanup(c);
    b[*n] = 0;
    return whole ? E_NONE : E_NO_ANSWER;
}

static void take_line(char *line)
{
    ui_item_t a = { 0 };
    char hex[65], color[8], kind[12];
    uint8_t hash[32];
    int api, at = 0;
    unsigned size;
    if (sscanf(line, "%16s %d %d %u %64s %7s %11s %n", a.id, &a.latest, &api, &size, hex, color, kind, &at) != 7 || !at) return;
    char *bar = strchr(line + at, '|'), *by = bar ? strchr(bar + 1, '|') : NULL;
    if (!good_id(a.id) || api > RUN_API || size > MOST || strlen(hex) != 64 || !by || a.latest < 1) return;
    for (int i = 0; i < 32; i++) {
        unsigned b;
        if (sscanf(hex + 2 * i, "%2x", &b) != 1) return;
        hash[i] = (uint8_t)b;
    }
    *bar = *by = 0;
    take();
    int i = find(a.id);
    if (i < 0 && count < ITEMS_MAX) {
        i = count++;
        int c = run_color(color);
        a.color = c < 0 ? RC_GREEN : c;
        strlcpy(a.name, line + at, sizeof a.name);
        strlcpy(a.about, bar + 1, sizeof a.about);
        items[i] = a;
    }
    if (i >= 0) {
        items[i].latest = a.latest;
        items[i].kind = run_kind(kind);
        strlcpy(items[i].author, by + 1, sizeof items[i].author);
        items[i].size = size;
        memcpy(hashes[i], hash, 32);
    }
    give();
}

static int look(void)
{
    char *b = heap_caps_malloc(INDEX_MOST + 1, MALLOC_CAP_SPIRAM), *save = NULL;
    int n, e = b ? bring("list.txt", b, INDEX_MOST, &n) : E_NO_ANSWER;
    if (!e) for (char *l = strtok_r(b, "\r\n", &save); l; l = strtok_r(NULL, "\r\n", &save)) take_line(l);
    free(b);
    return e;
}

static int get(const char *id)
{
    char name[24], path[64];
    uint8_t want[32], hash[32];
    int n = 0, e;
    take();
    int i = find(id);
    unsigned size = i >= 0 ? items[i].size : 0;
    if (i >= 0) memcpy(want, hashes[i], 32);
    give();
    if (!size) return E_NO_ANSWER;
    if (!open_card()) return E_NO_CARD;
    char *b = heap_caps_malloc(MOST + 1, MALLOC_CAP_SPIRAM);
    if (!b) return E_NO_ANSWER;
    snprintf(name, sizeof name, "%s.lua", id);
    e = bring(name, b, MOST, &n);
    if (!e) {
        mbedtls_sha256((uint8_t *)b, n, hash, 0);
        if (n != (int)size || memcmp(hash, want, 32)) e = E_BAD_COPY;
    }
    snprintf(path, sizeof path, APPS "/%s", name);
    if (!e) e = write_file(path, b, n);
    run_info_t o;
    if (!e && !run_info(b, n, &o)) e = E_BAD_COPY;
    if (!e) {
        take();
        i = find(id);
        if (i >= 0) {
            items[i].here = true;
            items[i].version = o.version;
            strlcpy(items[i].name, o.name, sizeof items[i].name);
            strlcpy(items[i].about, o.about, sizeof items[i].about);
        }
        give();
    }
    free(b);
    return e;
}

static int drop(const char *id)
{
    char path[64];
    if (!open_card()) return E_NO_CARD;
    snprintf(path, sizeof path, APPS "/%s.lua", id);
    if (unlink(path)) return E_CARD;
    take();
    int i = find(id);
    if (i >= 0 && items[i].latest) items[i].here = false;
    else if (i >= 0) {
        count--;
        memmove(&items[i], &items[i + 1], (count - i) * sizeof *items);
        memmove(&hashes[i], &hashes[i + 1], (count - i) * sizeof *hashes);
    }
    give();
    return E_NONE;
}

static void open_app(const char *id)
{
    char path[64], *old;
    int n = 0, m = 0;
    char *s = NULL, *d = NULL;
    bool ok = open_card(), missing;
    if (ok) {
        snprintf(path, sizeof path, APPS "/%s.lua", id);
        s = read_file(path, MOST, &n, &missing);
        snprintf(path, sizeof path, DATA "/%s.txt", id);
        d = read_file(path, RUN_DATA - 1, &m, &missing);
        if (!d && !missing) {
            free(s);
            s = NULL;
        }
    }
    take();
    old = source;
    source = s;
    source_n = n;
    open_error = ok ? "CARD TROUBLE. TRY AGAIN." : "NO CARD";
    strlcpy(data_id, id, sizeof data_id);
    strlcpy(data, d ? d : "", sizeof data);
    save_at = 0;
    give();
    free(old);
    free(d);
    app_post_simple(EV_SD, 1);
}

static bool walk_once(const char *path, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<gpx version=\"1.1\" creator=\"Ommatidion\" xmlns=\"http://www.topografix.com/GPX/1/1\"><trk><trkseg>\n", f);
    gps_point_t p;
    for (int i = 0; i < n && gps_point(i, &p); i++) {
        struct tm t;
        time_t at = p.t;
        gmtime_r(&at, &t);
        fprintf(f, "<trkpt lat=\"%.6f\" lon=\"%.6f\">", p.lat, p.lon);
        if (!isnan(p.alt)) fprintf(f, "<ele>%.1f</ele>", p.alt);
        if (t.tm_year > 120) fprintf(f, "<time>%04d-%02d-%02dT%02d:%02d:%02dZ</time>", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
        fputs("</trkpt>\n", f);
    }
    fputs("</trkseg></trk></gpx>\n", f);
    bool ok = !ferror(f);
    return fclose(f) == 0 && ok;
}

static void save_walk(void)
{
    int n = gps_points();
    gps_point_t p;
    M.gps.saved = 0;
    if (n < 2 || !gps_point(0, &p)) return;
    char path[64];
    struct tm t;
    time_t at = p.t;
    gmtime_r(&at, &t);
    strftime(path, sizeof path, WALKS "/%Y%m%d-%H%M%S.gpx", &t);
    bool ok = open_card();
    if (ok) mkdir(WALKS, 0777);
    for (int go = 0; ok && !walk_once(path, n); go++) ok = again(go);
    M.gps.saved = ok ? 1 : 2;
    ESP_LOGI(TAG, "walk of %d points %s", n, ok ? "saved" : "NOT saved");
}

static void run_store(void *arg)
{
    order_t o;
    int64_t used = 0;
    for (;;) {
        bool got = xQueueReceive(orders, &o, used || save_at ? pdMS_TO_TICKS(500) : portMAX_DELAY) == pdTRUE;
        int64_t now = esp_timer_get_time();
        if (save_at && (now > save_at || (got && o.what == DO_OPEN))) { write_data(); used = esp_timer_get_time(); }
        if (!got) {
            if (used && now - used > 3000000) { card_close(); used = 0; }
            continue;
        }
        power_hold_nosleep(true);
        if (o.what == DO_MAP) {
            map_due = false;
            if (maps_work()) store_map();
            power_hold_nosleep(false);
            used = esp_timer_get_time();
            continue;
        }
        error = E_NONE;
        if (o.what == DO_SCAN) scan();
        if (o.what == DO_LOOK) {
            state = H_LOOKING;
            tell();
            scan();
            tell();
            error = have_card ? look() : E_NONE;
        }
        if (o.what == DO_GET) {
            percent = 0;
            state = H_GETTING;
            tell();
            error = get(o.id);
        }
        if (o.what == DO_DROP) error = drop(o.id);
        if (o.what == DO_OPEN) open_app(o.id);
        if (o.what == DO_WALK) save_walk();
        if (o.what == DO_LOOK || o.what == DO_GET) {
            net_hold(NET_FOR_STORE, false);
            ESP_LOGI(TAG, "%s done, error %d, %d listed, %u bytes of stack left", o.what == DO_GET ? "get" : "look", error, count, (unsigned)uxTaskGetStackHighWaterMark(NULL));
        }
        state = H_IDLE;
        power_hold_nosleep(false);
        tell();
        used = esp_timer_get_time();
    }
}

static void ask(int what, const char *id)
{
    order_t o = { .what = what };
    if (id) strlcpy(o.id, id, sizeof o.id);
    xQueueSend(orders, &o, 0);
}

void store_look(void) { if (state == H_IDLE) ask(DO_LOOK, NULL); }
void store_get(const char *id) { if (state == H_IDLE) ask(DO_GET, id); }
void store_drop(const char *id) { ask(DO_DROP, id); }
void store_open(const char *id) { ask(DO_OPEN, id); }

void store_map(void)
{
    if (map_due) return;
    map_due = true;
    ask(DO_MAP, NULL);
}

void store_walk(void) { ask(DO_WALK, NULL); }

void store_save(const char *text)
{
    take();
    strlcpy(data, text, sizeof data);
    if (!save_at) save_at = esp_timer_get_time() + 2000000;
    give();
    ask(-1, NULL);
}

void store_sync(void)
{
    take();
    memcpy(ui_items, items, sizeof items);
    ui_item_count = count;
    give();
    M.shop.card = have_card;
    M.shop.state = state;
    M.shop.error = error;
    M.shop.percent = percent > 100 ? 100 : percent;
    ui_dirty();
}

void store_opened(void)
{
    take();
    char *s = source;
    source = NULL;
    give();
    ui_app_loaded(s, source_n, data, open_error);
    free(s);
}

static TaskHandle_t lua;
static SemaphoreHandle_t done;
static void (*job)(void *);
static void *job_arg;

static void run_lua(void *arg)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        job(job_arg);
        xSemaphoreGive(done);
    }
}

void store_exec(void (*f)(void *), void *arg)
{
    job = f;
    job_arg = arg;
    xTaskNotifyGive(lua);
    xSemaphoreTake(done, portMAX_DELAY);
}

static void *mem(void *p, size_t n) { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
static void buzz(void) { app_post_simple(EV_SD, 2); }

static void read_clock(int *h, int *m, int *s, int *b)
{
    *h = M.hh;
    *m = M.mm;
    *s = (int)(time(NULL) % 60);
    *b = M.batt;
}

void store_begin(void)
{
    static const run_port_t PORT = { mem, heap_caps_free, esp_timer_get_time, esp_random, buzz, read_clock };
    lock = xSemaphoreCreateMutex();
    done = xSemaphoreCreateBinary();
    orders = xQueueCreate(6, sizeof(order_t));
    assert(lock && done && orders);
    run_init(&PORT);
    xTaskCreatePinnedToCoreWithCaps(run_lua, "lua", 20480, NULL, 5, &lua, 1, MALLOC_CAP_SPIRAM);
    xTaskCreatePinnedToCoreWithCaps(run_store, "store", 10240, NULL, 3, NULL, 0, MALLOC_CAP_SPIRAM);
    assert(lua);
    ui_exec = store_exec;
    ask(DO_SCAN, NULL);
}
