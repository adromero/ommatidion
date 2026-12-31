#include "wire.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct { const uint8_t *p, *end; int field, type; uint64_t v; const uint8_t *b; int n; bool bad; } reader_t;
typedef struct { uint8_t *b; int n, most; } writer_t;

static uint32_t le32(const uint8_t *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }
static void put32(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = v >> (8 * i) & 255; }

static uint64_t varint(reader_t *r)
{
    uint64_t v = 0;
    for (int s = 0; s < 64; s += 7) {
        if (r->p >= r->end) break;
        uint8_t c = *r->p++;
        v |= (uint64_t)(c & 127) << s;
        if (!(c & 128)) return v;
    }
    r->bad = true;
    return 0;
}

static bool next(reader_t *r)
{
    if (r->bad || r->p >= r->end) return false;
    uint64_t k = varint(r);
    r->field = (int)(k >> 3 & 0xFFFFFF);
    r->type = k & 7;
    r->v = 0;
    r->b = NULL;
    r->n = 0;
    int left = (int)(r->end - r->p), w = r->type == 5 ? 4 : r->type == 1 ? 8 : 0;
    if (r->bad || !r->field) { r->bad = true; return false; }
    if (r->type == 0) r->v = varint(r);
    else if (w && left >= w) { r->v = le32(r->p); r->p += w; }
    else if (r->type == 2) {
        uint64_t n = varint(r);
        if (r->bad || n > (uint64_t)(r->end - r->p)) { r->bad = true; return false; }
        r->b = r->p;
        r->n = (int)n;
        r->p += n;
    } else r->bad = true;
    return !r->bad;
}

static void byte(writer_t *w, int v) { if (w->n < w->most) w->b[w->n] = (uint8_t)v; w->n++; }
static void number(writer_t *w, uint64_t v) { while (v > 127) { byte(w, (int)(v & 127) | 128); v >>= 7; } byte(w, (int)v); }
static void put_n(writer_t *w, int f, uint64_t v) { number(w, (uint64_t)f << 3); number(w, v); }
static void put_b(writer_t *w, int f, const void *b, int n) { number(w, (uint64_t)f << 3 | 2); number(w, n); for (int i = 0; i < n; i++) byte(w, ((const uint8_t *)b)[i]); }
static void put_f(writer_t *w, int f, uint32_t v) { number(w, (uint64_t)f << 3 | 5); for (int i = 0; i < 4; i++) byte(w, v >> (8 * i) & 255); }
static int size(const writer_t *w) { return w->n <= w->most ? w->n : 0; }

static void copy(char *d, int most, const reader_t *r)
{
    int n = r->n < most - 1 ? r->n : most - 1, k = 0;
    for (int i = 0; i < n && r->b[i]; i++) d[k++] = (char)r->b[i];
    d[k] = 0;
}

bool wire_head_get(const uint8_t *b, int n, wire_head_t *h)
{
    if (n < WIRE_HEAD) return false;
    *h = (wire_head_t){ .to = le32(b), .from = le32(b + 4), .id = le32(b + 8), .hop = b[12] & 7, .ack = b[12] >> 3 & 1, .net = b[12] >> 4 & 1, .start = b[12] >> 5, .chan = b[13], .next = b[14], .relay = b[15] };
    return h->from && h->from != WIRE_ALL;
}

void wire_head_put(uint8_t *b, const wire_head_t *h)
{
    put32(b, h->to);
    put32(b + 4, h->from);
    put32(b + 8, h->id);
    b[12] = (uint8_t)((h->hop & 7) | h->ack << 3 | h->net << 4 | h->start << 5);
    b[13] = h->chan;
    b[14] = h->next;
    b[15] = h->relay;
}

void wire_nonce(uint8_t b[16], uint32_t id, uint32_t from)
{
    memset(b, 0, 16);
    put32(b, id);
    put32(b + 8, from);
}

uint8_t wire_channel(const char *name, const uint8_t *key, int n)
{
    uint8_t x = 0;
    while (*name) x ^= (uint8_t)*name++;
    for (int i = 0; i < n; i++) x ^= key[i];
    return x;
}

bool wire_data_get(const uint8_t *b, int n, wire_data_t *d)
{
    reader_t r = { .p = b, .end = b + n };
    memset(d, 0, sizeof *d);
    while (next(&r)) switch (r.field << 3 | r.type) {
        case 1 << 3: d->port = (uint32_t)r.v; break;
        case 2 << 3 | 2: d->load = r.b; d->n = r.n; break;
        case 6 << 3 | 5: d->request = (uint32_t)r.v; break;
        case 7 << 3 | 5: d->reply = (uint32_t)r.v; break;
        case 8 << 3 | 5: d->emoji = (uint32_t)r.v; break;
    }
    return !r.bad && d->port > 0 && d->port < 512;
}

int wire_data_put(uint8_t *b, int most, int port, const void *load, int n, uint32_t request)
{
    writer_t w = { b, 0, most };
    put_n(&w, 1, port);
    put_b(&w, 2, load, n);
    if (request) put_f(&w, 6, request);
    put_n(&w, 9, 0);
    return size(&w);
}

bool wire_name_get(const uint8_t *b, int n, wire_name_t *u)
{
    reader_t r = { .p = b, .end = b + n };
    memset(u, 0, sizeof *u);
    while (next(&r)) {
        if (r.type != 2) continue;
        if (r.field == 2) copy(u->name, sizeof u->name, &r);
        if (r.field == 3) copy(u->tag, sizeof u->tag, &r);
    }
    return !r.bad && (u->name[0] || u->tag[0]);
}

int wire_name_put(uint8_t *b, int most, uint32_t node, const char *name, const char *tag)
{
    writer_t w = { b, 0, most };
    char id[12];
    snprintf(id, sizeof id, "!%08lx", (unsigned long)node);
    put_b(&w, 1, id, (int)strlen(id));
    put_b(&w, 2, name, (int)strlen(name));
    put_b(&w, 3, tag, (int)strlen(tag));
    put_n(&w, 5, 114);
    put_n(&w, 7, 1);
    put_n(&w, 9, 1);
    return size(&w);
}

bool wire_place_get(const uint8_t *b, int n, double *lat, double *lon)
{
    reader_t r = { .p = b, .end = b + n };
    int32_t a = 0, o = 0;
    int got = 0;
    while (next(&r)) {
        if (r.type != 5) continue;
        if (r.field == 1) { a = (int32_t)r.v; got |= 1; }
        if (r.field == 2) { o = (int32_t)r.v; got |= 2; }
    }
    *lat = a * 1e-7;
    *lon = o * 1e-7;
    return !r.bad && got == 3 && (a || o) && *lat >= -90 && *lat <= 90 && *lon >= -180 && *lon <= 180;
}

int wire_place_put(uint8_t *b, int most, double lat, double lon, uint32_t at)
{
    writer_t w = { b, 0, most };
    put_f(&w, 1, (uint32_t)(int32_t)lround(lat * 1e7));
    put_f(&w, 2, (uint32_t)(int32_t)lround(lon * 1e7));
    if (at) put_f(&w, 4, at);
    put_n(&w, 23, 32);
    return size(&w);
}

bool wire_drop_get(const uint8_t *b, int n, wire_drop_t *d)
{
    memset(d, 0, sizeof *d);
    if (n < 12 || n > 11 + WIRE_DROP || memcmp(b, "OD\1", 3)) return false;
    d->lat = (int32_t)le32(b + 3) * 1e-7;
    d->lon = (int32_t)le32(b + 7) * 1e-7;
    memcpy(d->text, b + 11, n - 11);
    return fabs(d->lat) <= 90 && fabs(d->lon) <= 180 && strlen(d->text) == (size_t)(n - 11);
}

int wire_drop_put(uint8_t *b, int most, const wire_drop_t *d)
{
    int n = (int)strnlen(d->text, WIRE_DROP);
    if (!n || n + 11 > most) return 0;
    memcpy(b, "OD\1", 3);
    put32(b + 3, (uint32_t)(int32_t)lround(d->lat * 1e7));
    put32(b + 7, (uint32_t)(int32_t)lround(d->lon * 1e7));
    memcpy(b + 11, d->text, n);
    return n + 11;
}
