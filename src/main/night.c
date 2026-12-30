#ifdef NIGHT_TEST
#include "night.h"
#include "display.h"
#include "motion.h"
#include "power.h"
#include "axp2101.h"
#include "settings.h"
#include "ble.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#ifdef NIGHT_FAST
#define STILL 5000
#define PHASE 14000
#define EVERY 5000
#define CABLE 1
#else
#define STILL 600000
#define PHASE 4800000
#define EVERY 300000
#define CABLE 0
#endif
enum { ALL, NO_TOUCH, NO_MOTION, NO_PHONE, ALL_AGAIN, DONE };
EXT_RAM_BSS_ATTR static struct { int t; uint16_t mv, itvl; uint8_t pct, phase, ble, lat; float sleep, wakes; } row[180]; static int rn;
static int phase = ALL, lev; static bool running, s_tap, s_wrist, s_steps, s_phone;
static void level(int l)
{
    settings_t *s = settings_get(); if (l == lev) return;
    if (!lev) { s_tap = s->tap_wake; s_wrist = s->wrist_wake; s_steps = s->step_count; s_phone = ble_running(); }
    if (l < lev) {
        if (lev >= 3 && s_phone) ble_start();
        if (lev >= 2 && l < 2) { s->wrist_wake = s_wrist; s->step_count = s_steps; motion_apply(); if (!display_is_on()) motion_raise_arm(); }
        if (l < 1) { s->tap_wake = s_tap; if (s_tap) display_touch_rest(false); }
    } else {
        if (lev < 1) { s->tap_wake = false; display_touch_rest(true); }
        if (lev < 2 && l >= 2) { motion_raise_stop(); s->wrist_wake = s->step_count = false; motion_apply(); }
        if (l >= 3) ble_stop();
    }
    ESP_LOGI("night", "parts off: %d -> %d", lev, l); lev = l;
}
static void put(int64_t now)
{
    if (rn >= (int)(sizeof row / sizeof *row)) return;
    int mv = 0; for (int i = 0; i < 4; i++) { mv += axp_batt_mv(); vTaskDelay(pdMS_TO_TICKS(30)); }
    static int64_t t0, sl0; static uint32_t n0; int64_t sl; uint32_t n; power_sleep_total(&sl, &n); ble_info_t b; ble_get_info(&b); double d = (double)(now - t0);
    row[rn].t = (int)(now / 1000); row[rn].mv = (mv + 2) / 4; row[rn].pct = power_percent(); row[rn].phase = running ? phase : 9; row[rn].ble = b.state; row[rn].itvl = b.itvl_x125; row[rn].lat = b.latency;
    row[rn].sleep = (float)((sl - sl0) / 10.0 / d); row[rn].wakes = (float)((n - n0) * 60000.0 / d); rn++; t0 = now; sl0 = sl; n0 = n;
}
void night_tick(int64_t now)
{
    static int64_t last, in, said; bool ok = (CABLE || !power_vbus()) && !display_is_on();
    if (!ok) { if (running) { put(now); running = false; } level(0); }
    else if (!running && phase < DONE && motion_still_ms() > STILL) { running = true; last = now; level(phase == ALL_AGAIN ? 0 : phase); power_update(); put(now); }
    else if (running) {
        in += now - last; last = now;
        if (in >= PHASE) { power_update(); put(now); in = 0; if (++phase == DONE) running = false; level(phase >= ALL_AGAIN ? 0 : phase); if (running) put(now); }
    }
    static int64_t p; if (ok && now - p >= EVERY && (running || phase == DONE || !power_vbus())) { p = now; put(now); }
    if (power_vbus() && !display_is_on() && rn && now - said > 20000) { said = now; for (int i = 0; i < rn; i++) ESP_LOGI("night", "row %d t %d mv %d pct %d phase %d ble %d itvl %d lat %d sleep %.1f wakes %.0f", i, row[i].t, row[i].mv, row[i].pct, row[i].phase, row[i].ble, row[i].itvl, row[i].lat, row[i].sleep, row[i].wakes); }
}
#endif
