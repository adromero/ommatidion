#include <stdio.h>
#include <string.h>
#include "gauge.h"
static int bad;
static void want(const char *what, int got, int low, int high) { printf("%s: %d\n", what, got); if (got < low || got > high) { printf("WRONG, expected %d to %d\n", low, high); bad++; } }
int main(int c, char **v)
{
    for (int mv = 2900, p = 0; mv < 4300; mv++) { int q = gauge_rest(mv); if (q < p || q > 100) { printf("curve goes back at %d\n", mv); bad++; } p = q; }
    gauge_t g = { 0 };
    int64_t t = 0;
    int p = 0, was = 101, mv, rows = 0;
    FILE *f = fopen(v[1], "r");
    if (!f) { puts("no night"); return 1; }
    while (fscanf(f, "%d", &mv) == 1) {
        for (int i = 0; i < 5; i++) p = gauge_step(&g, t += 60000, mv, false, false, false);
        if (p > was) { puts("rises on battery"); bad++; }
        was = p;
        rows++;
    }
    fclose(f);
    want("after the real night", p, 68, 80);
    want("rows", rows, 150, 1000);
    for (int i = 0; i < 30; i++) p = gauge_step(&g, t += 10000, i & 1 ? 3965 : 3890, false, false, false);
    want("screen and radio pulling it down for 5 minutes", p, was - 3, was);
    int a = p;
    for (int i = 0; i < 60; i++) p = gauge_step(&g, t += 60000, 4150, true, true, false);
    want("an hour of charging", p, a + 20, 99);
    for (int i = 0; i < 300; i++) p = gauge_step(&g, t += 60000, 4200, true, true, false);
    want("charging, not finished", p, 99, 99);
    p = gauge_step(&g, t += 60000, 4200, true, false, true);
    want("charged", p, 100, 100);
    for (int i = 0; i < 60; i++) p = gauge_step(&g, t += 60000, 4178, false, false, false);
    want("an hour after unplugging", p, 98, 100);
    for (int i = 0; i < 3000; i++) p = gauge_step(&g, t += 60000, 4178 - i * 900 / 3000, false, false, false);
    want("run down", p, 0, 2);
    p = gauge_step(&g, t += 60000, 0, false, false, false);
    want("one failed reading", p, 0, 2);
    memset(&g, 0, sizeof g);
    want("first reading failed", gauge_step(&g, 1, 0, false, false, false), -1, -1);
    want("switched on at 3.84 V", gauge_step(&g, 2, 3840, false, false, false), 50, 50);
    memset(&g, 0, sizeof g);
    want("switched on while charging", gauge_step(&g, 2, 4035, true, true, false), 70, 80);
    printf("gauge problems: %d\n", bad);
    return bad;
}
