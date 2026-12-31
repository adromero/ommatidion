#include "talk.h"
#include <stdlib.h>
#include <string.h>

bool talk_piece(const uint8_t *b, int n, talk_piece_t *out)
{
    if (n < TALK_HEAD) return false;
    *out = (talk_piece_t){ b[0], b[1], b[2], b + TALK_HEAD, n - TALK_HEAD };
    return true;
}

bool talk_add(talk_in_t *in, const talk_piece_t *p)
{
    if (p->flags & TALK_FIRST) {
        in->kind = p->kind;
        in->id = p->id;
        in->open = true;
        in->n = 0;
    }
    if (!in->open || in->kind != p->kind || in->id != p->id || p->n > TALK_MOST - in->n) {
        in->open = false;
        return false;
    }
    memcpy(in->text + in->n, p->load, p->n);
    in->n += p->n;
    in->text[in->n] = 0;
    if (!(p->flags & TALK_LAST)) return false;
    in->open = false;
    return true;
}

int talk_put(uint8_t *b, int most, uint8_t kind, uint8_t id, const char *text, int n, int *at)
{
    int k = n - *at;
    if (k > most - TALK_HEAD) k = most - TALK_HEAD;
    b[0] = kind;
    b[1] = id;
    b[2] = (*at ? 0 : TALK_FIRST) | (*at + k == n ? TALK_LAST : 0);
    memcpy(b + TALK_HEAD, text + *at, k);
    *at += k;
    return k + TALK_HEAD;
}

static char *next_line(char **s)
{
    char *l = *s;
    if (!l || !*l) return NULL;
    char *e = strchr(l, '\n');
    if (e) *e++ = 0;
    *s = e;
    return l;
}

static int split(char *l, char *f[], int most)
{
    int n = 0;
    while (l && n < most) {
        f[n++] = l;
        l = strchr(l, '\t');
        if (l) *l++ = 0;
    }
    return n;
}

static bool num(const char *s, int lo, int hi, int *out)
{
    char *e;
    long v = strtol(s, &e, 10);
    if (e == s || *e || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}

bool talk_weather(char *text, ui_weather_t *w)
{
    char *f[10];
    bool have = false;
    memset(w, 0, sizeof *w);
    for (char *l; (l = next_line(&text));) {
        int n = split(l, f, 10), v[8];
        if (!strcmp(f[0], "N") && n >= 9) {
            if (!num(f[1], 0, 2359, &v[0]) || v[0] % 100 > 59 || !num(f[3], -150, 200, &v[1]) || !num(f[4], -150, 200, &v[2]) ||
                !num(f[5], 0, 99, &v[3]) || !num(f[6], 0, 400, &v[4]) || !num(f[7], 0, 100, &v[5])) return false;
            w->hh = v[0] / 100;
            w->mm = v[0] % 100;
            gfx_plain(w->place, sizeof w->place, f[2]);
            w->temp = v[1];
            w->feels = v[2];
            w->code = v[3];
            w->wind = v[4];
            w->damp = v[5];
            w->metric = f[8][0] == 'C';
            have = true;
        }
        if (!strcmp(f[0], "H") && n >= 5 && w->hours < HOURS_MAX) {
            if (!num(f[1], 0, 23, &v[0]) || !num(f[2], -150, 200, &v[1]) || !num(f[3], 0, 99, &v[2]) || !num(f[4], 0, 100, &v[3])) return false;
            w->hour[w->hours++] = (ui_hour_t){ v[0], v[1], v[2], v[3] };
        }
        if (!strcmp(f[0], "D") && n >= 6 && w->days < DAYS_MAX) {
            if (!num(f[1], 0, 6, &v[0]) || !num(f[2], -150, 200, &v[1]) || !num(f[3], -150, 200, &v[2]) || !num(f[4], 0, 99, &v[3]) || !num(f[5], 0, 100, &v[4])) return false;
            w->day[w->days++] = (ui_day_t){ v[0], v[1], v[2], v[3], v[4] };
        }
    }
    return have;
}

int talk_days(char *text, ui_event_t *e, int most)
{
    char *f[8];
    int k = 0;
    for (char *l; k < most && (l = next_line(&text));) {
        int n = split(l, f, 8), v[5];
        if (strcmp(f[0], "E") || n < 8) continue;
        if (!num(f[1], 1, 12, &v[0]) || !num(f[2], 1, 31, &v[1]) || !num(f[3], 0, 6, &v[2]) || !num(f[4], -1, 1439, &v[3]) || !num(f[5], -1, 1440, &v[4])) continue;
        e[k] = (ui_event_t){ .mon = v[0], .day = v[1], .wday = v[2], .from = v[3], .to = v[4] };
        gfx_plain(e[k].what, sizeof e[k].what, f[6]);
        gfx_plain(e[k].where, sizeof e[k].where, f[7]);
        k++;
    }
    return k;
}
