#include "diary.h"
#include <string.h>
#include <time.h>
#include "axp2101.h"
#include "ble.h"
#include "display.h"
#include "motion.h"
#include "power.h"
#include "ui.h"
#include "wclock.h"
#include "esp_attr.h"
#include "esp_log.h"

#define ROWS_MAX 600
#define EVERY_MS 300000
#define SAY_MS 60000

enum { SCREEN, RADIO, GPS, REST, PHONE, KINDS };
typedef struct { uint32_t t; uint16_t mv, wakes, s[KINDS]; uint8_t pct, sleep, hh, mm; } row_t;
EXT_RAM_BSS_ATTR static row_t rows[ROWS_MAX];
static int n;
static int64_t used[KINDS], last, start, said, slept0;
static uint32_t woke0;
static bool out;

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
    *r = (row_t){ .t = (uint32_t)(now / 1000), .mv = (uint16_t)axp_batt_mv(), .pct = (uint8_t)power_percent(), .hh = (uint8_t)c.tm_hour, .mm = (uint8_t)c.tm_min,
                  .sleep = (uint8_t)((slept - slept0) / 10 / d), .wakes = (uint16_t)((woke - woke0) * 60000LL / d) };
    for (int i = 0; i < KINDS; i++) r->s[i] = (uint16_t)((used[i] + 500) / 1000);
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
    if (cable) out = false;
    if (!cable || display_is_on() || !n || now - said < SAY_MS) return;
    said = now;
    for (int i = 0; i < n; i++) {
        const row_t *r = &rows[i];
        ESP_LOGI("diary", "row %d t %u at %02d%02d mv %d pct %d screen %d radio %d gps %d rest %d phone %d sleep %d wakes %d", i, (unsigned)r->t, r->hh, r->mm, r->mv, r->pct,
                 r->s[SCREEN], r->s[RADIO], r->s[GPS], r->s[REST], r->s[PHONE], r->sleep, r->wakes);
    }
}
