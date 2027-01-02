#include "diary.h"
#include <stddef.h>
#include <string.h>
#include <time.h>
#include "axp2101.h"
#include "ble.h"
#include "display.h"
#include "motion.h"
#include "power.h"
#include "ui.h"
#include "wclock.h"
#include "nvs.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_system.h"

#define ROWS_MAX 600
#define EVERY_MS 300000
#define SAY_MS 60000
#define PAGE 24
#define PAGES 8
#define SAVE_ROWS 6
#define SPARE 60

enum { SCREEN, RADIO, GPS, REST, PHONE, KINDS };
typedef struct { uint16_t mv, wakes, s[KINDS]; uint8_t pct, sleep, day, hh, mm, boot, why, off; } row_t;
typedef struct { uint16_t mv, when; uint8_t pct, sleep, wakes, s[KINDS], why, off; } small_t;
typedef struct { uint32_t number; small_t row[PAGE]; } page_t;
EXT_RAM_BSS_ATTR static row_t rows[ROWS_MAX];
static page_t page;
static int n, page_n, unsaved;
static bool booted = true;
static int64_t used[KINDS], last, start, said, slept0;
static uint32_t woke0;
static bool out;

static void name(char *s, uint32_t number) { s[0] = 'd'; s[1] = (char)('a' + number % PAGES); s[2] = 0; }

static void save(void)
{
    nvs_handle_t h;
    char k[3];
    nvs_stats_t room;
    if (nvs_get_stats(NULL, &room) != ESP_OK || room.available_entries < SPARE) { ESP_LOGW("diary", "no room to save"); return; }
    if (!unsaved || nvs_open("diary", NVS_READWRITE, &h) != ESP_OK) return;
    name(k, page.number);
    esp_err_t e = nvs_set_blob(h, k, &page, offsetof(page_t, row) + page_n * sizeof(small_t));
    if (e == ESP_OK) e = nvs_commit(h);
    if (e != ESP_OK) ESP_LOGW("diary", "not saved: %x", e);
    nvs_close(h);
    unsaved = 0;
}

static uint8_t top(int v) { return (uint8_t)(v > 255 ? 255 : v); }

static small_t pack(const row_t *r)
{
    small_t p = { .mv = r->mv, .when = (uint16_t)(r->day << 11 | (r->hh * 60 + r->mm)), .pct = r->pct, .sleep = (uint8_t)(r->sleep | r->boot << 7), .wakes = top(r->wakes / 8), .why = r->why, .off = r->off };
    for (int i = 0; i < KINDS; i++) p.s[i] = top(r->s[i] / 2);
    return p;
}

static row_t unpack(const small_t *p)
{
    int m = p->when & 2047;
    row_t r = { .mv = p->mv, .day = (uint8_t)(p->when >> 11), .hh = (uint8_t)(m / 60), .mm = (uint8_t)(m % 60), .pct = p->pct, .sleep = p->sleep & 127, .boot = p->sleep >> 7, .wakes = (uint16_t)(p->wakes * 8), .why = p->why, .off = p->off };
    for (int i = 0; i < KINDS; i++) r.s[i] = (uint16_t)(p->s[i] * 2);
    return r;
}

static void keep(const row_t *r)
{
    if (page_n == PAGE) { page_n = 0; page.number++; }
    page.row[page_n++] = pack(r);
    if (++unsaved >= SAVE_ROWS || page_n == PAGE) save();
}

void diary_begin(void)
{
    nvs_handle_t h;
    uint32_t newest = 0;
    char k[3];
    ESP_LOGI("diary", "start reason %d, power chip on %02x off %02x", esp_reset_reason(), axp_reg(0x20), axp_reg(0x21));
    if (nvs_open("diary", NVS_READWRITE, &h) != ESP_OK) return;
    size_t old = 0;
    if (nvs_get_blob(h, "pa", NULL, &old) == ESP_OK && nvs_erase_all(h) == ESP_OK) nvs_commit(h);
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < PAGES; i++) {
        uint32_t number = pass ? newest + 1 + i : i;
        size_t size = sizeof page;
        name(k, number);
        if (nvs_get_blob(h, k, &page, &size) != ESP_OK || size < sizeof page.number + sizeof(small_t) || page.number % PAGES != number % PAGES) continue;
        if (!pass) { if (page.number > newest) newest = page.number; continue; }
        if (page.number + PAGES <= newest) continue;
        int m = (int)((size - offsetof(page_t, row)) / sizeof(small_t));
        for (int j = 0; j < m && n < ROWS_MAX; j++) rows[n++] = unpack(&page.row[j]);
    }
    nvs_close(h);
    nvs_stats_t room;
    if (nvs_get_stats(NULL, &room) == ESP_OK) ESP_LOGI("diary", "%d rows kept, %u of %u storage entries free", n, (unsigned)room.available_entries, (unsigned)room.total_entries);
    page = (page_t){ .number = n ? newest + 1 : 0 };
}

static void restart(int64_t now)
{
    memset(used, 0, sizeof used);
    start = now;
    power_sleep_total(&slept0, &woke0);
}

static void put(int64_t now)
{
    int64_t slept, d = now - start;
    uint32_t woke;
    if (d < 1000) return;
    if (n == ROWS_MAX) memmove(rows, rows + 1, --n * sizeof *rows);
    power_sleep_total(&slept, &woke);
    struct tm c;
    wclock_local_tm(&c);
    row_t *r = &rows[n++];
    *r = (row_t){ .day = (uint8_t)c.tm_mday, .boot = booted, .mv = (uint16_t)axp_batt_mv(), .pct = (uint8_t)power_percent(), .hh = (uint8_t)c.tm_hour, .mm = (uint8_t)c.tm_min,
                  .sleep = (uint8_t)((slept - slept0) / 10 / d), .wakes = (uint16_t)((woke - woke0) * 60000LL / d) };
    for (int i = 0; i < KINDS; i++) r->s[i] = (uint16_t)((used[i] + 500) / 1000);
    if (booted) { r->why = (uint8_t)esp_reset_reason(); r->off = axp_reg(0x21); }
    booted = false;
    keep(r);
    restart(now);
}

void diary_tick(int64_t now)
{
    bool cable = power_vbus();
    bool on[KINDS] = { display_is_on(), M.radio.state == RS_ON, M.gps.on, motion_resting(), M.phone == P_READY };
    if (last && out) for (int i = 0; i < KINDS; i++) if (on[i]) used[i] += now - last;
    last = now;
    if (!cable && !out) { out = true; restart(now); }
    if (out && (cable || now - start >= EVERY_MS)) put(now);
    if (cable && out) { out = false; save(); }
    if (!cable || display_is_on() || !n || now - said < SAY_MS) return;
    said = now;
    for (int i = 0; i < n; i++) {
        const row_t *r = &rows[i];
        ESP_LOGI("diary", "row %d day %d%s %d/%02x at %02d%02d mv %d pct %d screen %d radio %d gps %d rest %d phone %d sleep %d wakes %d", i, r->day, r->boot ? " started" : "", r->why, r->off, r->hh, r->mm, r->mv, r->pct,
                 r->s[SCREEN], r->s[RADIO], r->s[GPS], r->s[REST], r->s[PHONE], r->sleep, r->wakes);
    }
}
