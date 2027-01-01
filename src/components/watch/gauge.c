#include "gauge.h"

#define FULL_MV 4190
#define LIFT_MV 70
#define SMOOTH_MS 600000.0f

static const struct { short mv, pct; } CURVE[] = {
    { 3300, 0 }, { 3610, 5 }, { 3690, 10 }, { 3710, 15 }, { 3730, 20 }, { 3750, 25 }, { 3770, 30 }, { 3790, 35 }, { 3800, 40 }, { 3820, 45 }, { 3840, 50 },
    { 3850, 55 }, { 3870, 60 }, { 3910, 65 }, { 3950, 70 }, { 3980, 75 }, { 4020, 80 }, { 4080, 85 }, { 4110, 90 }, { 4150, 95 }, { 4175, 100 },
};
#define POINTS (int)(sizeof CURVE / sizeof *CURVE)

static float rest(float mv)
{
    if (mv <= CURVE[0].mv) return 0;
    for (int i = 1; i < POINTS; i++) if (mv < CURVE[i].mv)
        return CURVE[i - 1].pct + (mv - CURVE[i - 1].mv) * (CURVE[i].pct - CURVE[i - 1].pct) / (CURVE[i].mv - CURVE[i - 1].mv);
    return 100;
}

int gauge_rest(int mv) { return (int)(rest((float)mv) + 0.5f); }

int gauge_step(gauge_t *g, int64_t ms, int mv, bool cable, bool charging, bool done)
{
    if (mv < 2500 || mv > 4500) return g->set ? (int)(g->pct + 0.5f) : -1;
    float d = (float)(ms - g->last);
    g->last = ms;
    if (!g->set) {
        g->set = true;
        g->mv = (float)mv;
        g->pct = rest((float)(mv - (charging ? LIFT_MV : 0)));
    } else if (cable) {
        if (charging && g->pct < 99) {
            float up = d * BATTERY_CHARGE_MA / (BATTERY_CAPACITY_MAH * 36000.0f);
            g->pct += mv < FULL_MV ? up : up / 3;
            if (g->pct > 99) g->pct = 99;
        }
    } else {
        if (g->cable) g->mv = (float)mv;
        g->mv += (mv - g->mv) * d / (d + SMOOTH_MS);
        float to = rest(g->mv), most = d / 60000;
        if (to < g->pct) g->pct -= g->pct - to < most ? g->pct - to : most;
        else if (to > g->pct + 8) g->pct += most < to - g->pct ? most : to - g->pct;
    }
    if (cable && done) g->pct = 100;
    g->cable = cable;
    return (int)(g->pct + 0.5f);
}
