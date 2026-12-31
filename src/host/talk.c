#include "talk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad;
void ui_action(int a, int32_t v) { (void)a; (void)v; }
#define OK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)
int main(int c, char **v)
{
    static talk_in_t in;
    static ui_weather_t w;
    static ui_event_t e[EVENTS_MAX];
    static char l[1200];
    talk_piece_t p;
    int seen = 0, got = 0, body = 0;
    FILE *f = fopen(v[1], "r");
    while (f && fgets(l, sizeof l, f)) {
        uint8_t b[600];
        int n = 0;
        unsigned x;
        while (sscanf(l + 2 * n, "%2x", &x) == 1) b[n++] = x;
        OK(talk_piece(b, n, &p));
        if (p.kind == TALK_BODY) { if (p.flags & TALK_FIRST) { OK(p.id == 7 && p.load[0] == 200 && p.load[2] + 256 * p.load[3] == 1000); body -= 6; } body += p.n; continue; }
        if (!talk_add(&in, &p)) continue;
        seen++;
        if (in.kind == TALK_HI) got |= 1;
        if (in.kind == TALK_WEATHER) {
            got |= 2;
            OK(talk_weather(in.text, &w) && w.hh == 14 && w.mm == 27 && w.temp == -3 && w.feels == -10 && w.code == 73 && w.wind == 12 && w.damp == 81 && !w.metric && w.hours == 12 && w.days == 6);
            OK(!strcmp(w.place, "HARBOR CITY") || !strcmp(w.place, "Harbor City"));
            OK(w.hour[9].hh == 0 && w.hour[9].temp == 21 && w.hour[9].rain == 81 && w.day[5].wday == 5 && w.day[5].low == -5);
        }
        if (in.kind == TALK_DAYS) {
            got |= 4;
            OK(talk_days(in.text, e, EVENTS_MAX) == 2 && e[0].mon == 12 && e[0].day == 29 && e[0].wday == 2 && e[0].from == 900 && e[0].to == 960 && e[1].from == -1 && !e[1].where[0]);
            OK(strstr(e[0].what, "SE") || strstr(e[0].what, "se"));
        }
        if (in.kind == TALK_NO) { got |= 8; OK(in.text[0] == TALK_ASK_DAYS && in.text[1] == TALK_NOT_ALLOWED); }
    }
    OK(seen == 4 && got == 15 && body == 1000);
    for (int n = 0; n < 700; n += 7) {
        char t[701];
        memset(t, 'x', 700);
        t[n] = 0;
        int at = 0;
        bool whole = false;
        do {
            uint8_t b[20];
            int k = talk_put(b, 20, TALK_FETCH, 3, t, n, &at);
            OK(k <= 20 && talk_piece(b, k, &p));
            whole = talk_add(&in, &p);
        } while (at < n);
        OK(whole && in.n == n && !strcmp(in.text, t));
    }
    srand(4);
    for (int i = 0; i < 300000; i++) {
        uint8_t b[64];
        int n = rand() % 64;
        for (int k = 0; k < n; k++) b[k] = rand() % 4 ? "NHDE\t\n0123456789-CF"[rand() % 19] : rand();
        if (n > 2) { b[0] = 2 + rand() % 2; b[1] = 0; b[2] = rand() % 4; }
        if (talk_piece(b, n, &p) && talk_add(&in, &p)) { char t[TALK_MOST + 1]; memcpy(t, in.text, in.n + 1); talk_weather(t, &w); OK(w.hours <= HOURS_MAX && w.days <= DAYS_MAX); int k = talk_days(in.text, e, EVENTS_MAX); OK(k <= EVENTS_MAX); }
    }
    printf("talk problems: %d\n", bad);
    return bad != 0;
}
