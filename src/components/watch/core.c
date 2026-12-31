#include "core.h"
#include <stdio.h>
#include <string.h>

static uint32_t le32(const uint8_t *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }

bool core_frame(const uint8_t *b, int n, core_frame_t *f)
{
    if (n < 2 || b[0] >> 6) return false;
    int route = b[0] & 3, i = 1 + (route == 0 || route == 3 ? 4 : 0);
    if (i >= n) return false;
    int count = b[i] & 63, size = (b[i] >> 6) + 1;
    i++;
    if (size == 4 || count * size > 64) return false;
    i += count * size;
    if (i >= n || n - i > CORE_LOAD) return false;
    *f = (core_frame_t){ .kind = b[0] >> 2 & 15, .hops = (uint8_t)count, .load = b + i, .n = n - i };
    return true;
}

uint32_t core_mark(const core_frame_t *f)
{
    uint32_t h = (2166136261u ^ f->kind) * 16777619u;
    for (int i = 0; i < f->n; i++) h = (h ^ f->load[i]) * 16777619u;
    return h ? h : 1;
}

bool core_advert(const core_frame_t *f, core_advert_t *a)
{
    const uint8_t *b = f->load + 100;
    int n = f->n - 100, i = 1;
    memset(a, 0, sizeof *a);
    if (f->kind != CORE_ADVERT || n < 1) return false;
    if (n > 32) n = 32;
    a->node = le32(f->load);
    a->type = b[0] & 15;
    if (b[0] & 0x10) {
        if (n < i + 8) return false;
        a->lat = (int32_t)le32(b + i) * 1e-6;
        a->lon = (int32_t)le32(b + i + 4) * 1e-6;
        a->place = (a->lat != 0 || a->lon != 0) && a->lat >= -90 && a->lat <= 90 && a->lon >= -180 && a->lon <= 180;
        i += 8;
    }
    if (b[0] & 0x20) i += 2;
    if (b[0] & 0x40) i += 2;
    if (b[0] & 0x80) for (int k = 0; i < n && k < 32 && b[i]; ) a->name[k++] = (char)b[i++];
    return i <= n;
}

int core_text_put(uint8_t *b, uint32_t at, const char *who, const char *text)
{
    char t[CORE_TEXT + 1];
    for (int i = 0; i < 4; i++) b[i] = at >> (8 * i) & 255;
    b[4] = 0;
    int n = snprintf(t, sizeof t, "%s: %s", who, text);
    if (n > CORE_TEXT) {
        n = CORE_TEXT;
        while (n && ((uint8_t)t[n - 1] & 0xC0) == 0x80) n--;
        if (n && (uint8_t)t[n - 1] >= 0xC0) n--;
    }
    memcpy(b + 5, t, n);
    n += 5;
    while (n & 15) b[n++] = 0;
    return n;
}

bool core_text_get(uint8_t *b, int n, core_text_t *t)
{
    if (n < 6 || b[4] >> 2) return false;
    b[n] = 0;
    t->at = le32(b);
    t->who[0] = 0;
    t->text = (char *)b + 5;
    const char *c = strstr(t->text, ": ");
    int k = c ? (int)(c - t->text) : 0;
    if (k > 0 && k < (int)sizeof t->who) {
        memcpy(t->who, t->text, k);
        t->who[k] = 0;
        t->text = c + 2;
    }
    return t->text[0] != 0;
}
