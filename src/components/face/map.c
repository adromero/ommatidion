#include "map.h"
#include <math.h>
#include <string.h>
#include "gfx.h"
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define FAR EXT_RAM_BSS_ATTR
#else
#define FAR
#endif

#define CROSS 64
#define FAR_OFF 1048576
#define EARTH 40075016.7

enum { WATER, RIVER, RAIL, STREET, MAIN, PRIMARY, MOTORWAY, NAME };
typedef struct { const uint8_t *p, *end; bool bad; } read_t;
typedef struct { float ox, oy, a, b; int cx, cy; } fit_t;

static const rgb_t COLOR[] = { 0x10303c, 0x1b4a5c, 0x4a4438, 0x2f5a48, 0x5d9a78, 0xa8792f, 0xe8a33d };
static const float WIDTH[] = { 0, 3, 1.6f, 2, 3.2f, 4, 5.5f };
FAR static int16_t cross[SH][CROSS];
FAR static uint8_t crosses[SH];
static uint16_t *sheet;

static uint32_t number(read_t *r)
{
    uint32_t v = 0;
    for (int s = 0; s < 35; s += 7) {
        if (r->p >= r->end) break;
        uint8_t c = *r->p++;
        v |= (uint32_t)(c & 127) << (s & 31);
        if (!(c & 128)) return v;
    }
    r->bad = true;
    return 0;
}

static int32_t delta(read_t *r) { uint32_t v = number(r); return (int32_t)(v >> 1) ^ -(int32_t)(v & 1); }

static void step(read_t *r, int32_t *x, int32_t *y)
{
    *x = (int32_t)((uint32_t)*x + (uint32_t)delta(r));
    *y = (int32_t)((uint32_t)*y + (uint32_t)delta(r));
}

bool map_check(map_tile_t *t)
{
    if (t->n < 3 || memcmp(t->b, "OM\1", 3)) return false;
    read_t r = { t->b + 3, t->b + t->n, false };
    int kind = -1;
    while (r.p < r.end) {
        int k = *r.p, at = (int)(r.p - t->b);
        r.p++;
        if (k > NAME || k < kind) return false;
        while (kind < k) t->from[++kind] = at;
        if (k == NAME) {
            if (r.p >= r.end) return false;
            int n = *r.p++;
            if (n > r.end - r.p) return false;
            r.p += n;
        }
        for (uint32_t parts = number(&r); parts && !r.bad; parts--) {
            int32_t x = 0, y = 0;
            for (uint32_t n = number(&r); n && !r.bad; n--) {
                step(&r, &x, &y);
                if (x < -FAR_OFF || x > FAR_OFF || y < -FAR_OFF || y > FAR_OFF) return false;
            }
        }
        if (r.bad) return false;
    }
    while (kind < MAP_KINDS) t->from[++kind] = t->n;
    return true;
}

map_spot_t map_spot(double lat, double lon)
{
    double s = sin(fmax(-85, fmin(85, lat)) * M_PI / 180);
    return (map_spot_t){ (lon + 180) / 360, .5 - log((1 + s) / (1 - s)) / (4 * M_PI) };
}

void map_place(map_spot_t s, double *lat, double *lon)
{
    *lat = atan(sinh(M_PI * (1 - 2 * s.y))) * 180 / M_PI;
    *lon = s.x * 360 - 180;
}

float map_meters(map_spot_t s) { return (float)(EARTH / cosh(M_PI * (1 - 2 * s.y))); }

map_view_t map_view(map_spot_t at, float m_per_px, float turn, bool ahead)
{
    return (map_view_t){ at, map_meters(at) / m_per_px, turn, SW / 2, ahead ? 330 : SH / 2 };
}

bool map_touches(const map_view_t *v, int z, int x, int y)
{
    float side = v->scale / (float)(1 << z);
    float dx = (float)(x - v->at.x * (1 << z)) * side, dy = (float)(y - v->at.y * (1 << z)) * side;
    float c = cosf(v->turn), s = sinf(v->turn), x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int i = 0; i < 4; i++) {
        float px = dx + (i & 1 ? side : 0), py = dy + (i & 2 ? side : 0), qx = v->cx + px * c + py * s, qy = v->cy - px * s + py * c;
        x0 = fminf(x0, qx); x1 = fmaxf(x1, qx); y0 = fminf(y0, qy); y1 = fmaxf(y1, qy);
    }
    return x1 >= 0 && x0 < SW && y1 >= 0 && y0 < SH;
}

static fit_t fit(const map_view_t *v, const map_tile_t *t)
{
    double n = (double)(1 << t->z) * 4096;
    float k = (float)(v->scale / n);
    return (fit_t){ (float)(t->x * 4096.0 - v->at.x * n), (float)(t->y * 4096.0 - v->at.y * n), k * cosf(v->turn), k * sinf(v->turn), v->cx, v->cy };
}

static void put(const fit_t *f, int32_t x, int32_t y, float *px, float *py)
{
    float dx = f->ox + x, dy = f->oy + y;
    *px = f->cx + dx * f->a + dy * f->b;
    *py = f->cy - dx * f->b + dy * f->a;
}

static bool seen(float x0, float y0, float x1, float y1)
{
    return !((x0 < -8 && x1 < -8) || (x0 > SW + 8 && x1 > SW + 8) || (y0 < -8 && y1 < -8) || (y0 > SH + 8 && y1 > SH + 8));
}

static inline void mix(uint16_t *p, uint32_t c, int a)
{
    uint32_t d = *p, q = (d | d << 16) & 0x07E0F81F;
    q = (q + (((c - q) * (uint32_t)a) >> 5)) & 0x07E0F81F;
    *p = (uint16_t)(q | q >> 16);
}

static void stroke(float x0, float y0, float x1, float y1, float w, rgb_t color)
{
    uint16_t solid = (uint16_t)((color >> 8 & 0xF800) | (color >> 5 & 0x07E0) | (color >> 3 & 0x1F));
    uint32_t c = (solid | (uint32_t)solid << 16) & 0x07E0F81F;
    bool steep = fabsf(y1 - y0) > fabsf(x1 - x0);
    float a = steep ? y0 : x0, b = steep ? y1 : x1, m = steep ? x0 : y0, k = steep ? x1 : y1;
    if (a > b) { float t = a; a = b; b = t; t = m; m = k; k = t; }
    float slope = b - a > 1e-3f ? (k - m) / (b - a) : 0, high = w / 2 * sqrtf(1 + slope * slope), end = w * .35f;
    int from = (int)ceilf(a - end), to = (int)floorf(b + end), along = steep ? SH : SW, across = steep ? SW : SH;
    int next = steep ? 1 : SW;
    if (from < 0) from = 0;
    if (to >= along) to = along - 1;
    m += (from - a) * slope + .5f;
    for (int i = from; i <= to; i++, m += slope) {
        float lo = m - high, hi = m + high;
        int p = (int)floorf(lo), q = (int)floorf(hi);
        if (q < 0 || p >= across) continue;
        uint16_t *at = steep ? sheet + i * SW + p : sheet + p * SW + i;
        if (p == q) { if (p >= 0) mix(at, c, (int)((hi - lo) * 32)); continue; }
        if (p >= 0) mix(at, c, (int)((p + 1 - lo) * 32));
        at += next;
        for (int j = p + 1; j < q; j++, at += next) if (j >= 0 && j < across) *at = solid;
        if (q < across) mix(at, c, (int)((hi - q) * 32));
    }
}

static void segment(float x0, float y0, float x1, float y1, float w, rgb_t c)
{
    if (!seen(x0, y0, x1, y1)) return;
    float dx = x1 - x0, dy = y1 - y0, a = 0, b = 1;
    const float p[] = { -dx, dx, -dy, dy }, q[] = { x0 + 8, SW + 8 - x0, y0 + 8, SH + 8 - y0 };
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0) continue;
        float t = q[i] / p[i];
        if (p[i] < 0) { if (t > a) a = t; } else if (t < b) b = t;
    }
    if (a < b) stroke(x0 + a * dx, y0 + a * dy, x0 + b * dx, y0 + b * dy, w, c);
}

static void edge(float x0, float y0, float x1, float y1)
{
    if (y0 > y1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    if (y1 <= 0 || y0 >= SH || y1 - y0 < 1e-3f) return;
    int a = (int)ceilf(fmaxf(y0, 0)), b = (int)ceilf(fminf(y1, SH));
    float k = (x1 - x0) / (y1 - y0);
    for (int y = a; y < b; y++) {
        float x = x0 + (y - y0) * k;
        if (crosses[y] < CROSS) cross[y][crosses[y]++] = (int16_t)(x < 0 ? 0 : x > SW ? SW : x + .5f);
    }
}

static void flood(rgb_t c)
{
    for (int y = 0; y < SH; y++) {
        int16_t *q = cross[y];
        int n = crosses[y];
        for (int i = 1; i < n; i++) {
            int16_t v = q[i];
            int j = i;
            for (; j && q[j - 1] > v; j--) q[j] = q[j - 1];
            q[j] = v;
        }
        for (int i = 0; i + 1 < n; i += 2) if (q[i + 1] > q[i]) gfx_rect(q[i], y, q[i + 1] - q[i], 1, c);
    }
}

static void layer(const map_view_t *v, const map_tile_t *t, int kind)
{
    fit_t f = fit(v, t);
    read_t r = { t->b + t->from[kind], t->b + t->from[kind + 1], false };
    while (r.p < r.end && !r.bad) {
        r.p++;
        if (kind == WATER) memset(crosses, 0, sizeof crosses);
        for (uint32_t parts = number(&r); parts && !r.bad; parts--) {
            int32_t x = 0, y = 0;
            float px = 0, py = 0, qx, qy;
            uint32_t n = number(&r);
            for (uint32_t i = 0; i < n && !r.bad; i++) {
                step(&r, &x, &y);
                put(&f, x, y, &qx, &qy);
                if (i && i + 1 < n && fabsf(qx - px) + fabsf(qy - py) < 1.5f) continue;
                if (i && kind == WATER) edge(px, py, qx, qy);
                else if (i) segment(px, py, qx, qy, WIDTH[kind] * (t->z == MAP_WIDE ? .65f : 1), COLOR[kind]);
                px = qx;
                py = qy;
            }
        }
        if (kind == WATER) flood(COLOR[WATER]);
    }
}

static void on_view(const map_view_t *v, map_spot_t s, float *x, float *y)
{
    float dx = (float)((s.x - v->at.x) * v->scale), dy = (float)((s.y - v->at.y) * v->scale), c = cosf(v->turn), k = sinf(v->turn);
    *x = v->cx + dx * c + dy * k;
    *y = v->cy - dx * k + dy * c;
}

void map_draw(uint16_t *to, const map_view_t *v, const map_tile_t *t, int n, const map_spot_t *trail, int trail_n)
{
    sheet = to;
    gfx_target(to);
    gfx_clear();
    for (int kind = WATER; kind < NAME; kind++) for (int i = 0; i < n; i++) if (map_touches(v, t[i].z, t[i].x, t[i].y)) layer(v, &t[i], kind);
    float px = 0, py = 0, x, y;
    bool on = false;
    for (int i = 0; i < trail_n; i++) {
        if (isnan(trail[i].x)) { on = false; continue; }
        on_view(v, trail[i], &x, &y);
        if (on) segment(px, py, x, y, 3, C_R);
        px = x;
        py = y;
        on = true;
    }
}

bool map_road(map_spot_t at, float heading, const map_tile_t *t, int n, char *name, int most)
{
    float best = 30, unit = map_meters(at), hx = sinf(heading), hy = -cosf(heading);
    bool found = false;
    for (int i = 0; i < n; i++) {
        double side = (double)(1 << t[i].z) * 4096;
        float ax = (float)(at.x * side - t[i].x * 4096.0), ay = (float)(at.y * side - t[i].y * 4096.0), m = (float)(unit / side);
        if (ax < -100 || ay < -100 || ax > 4196 || ay > 4196) continue;
        read_t r = { t[i].b + t[i].from[NAME], t[i].b + t[i].n, false };
        while (r.p < r.end && !r.bad) {
            r.p++;
            int k = *r.p++;
            const char *s = (const char *)r.p;
            r.p += k;
            for (uint32_t parts = number(&r); parts && !r.bad; parts--) {
                int32_t x = 0, y = 0, lx = 0, ly = 0;
                uint32_t c = number(&r);
                for (uint32_t j = 0; j < c && !r.bad; j++, lx = x, ly = y) {
                    step(&r, &x, &y);
                    if (!j) continue;
                    float dx = x - lx, dy = y - ly, l = dx * dx + dy * dy, u = l > 0 ? ((ax - lx) * dx + (ay - ly) * dy) / l : 0;
                    u = u < 0 ? 0 : u > 1 ? 1 : u;
                    float d = hypotf(ax - lx - u * dx, ay - ly - u * dy) * m;
                    if (heading >= 0 && l > 0) d += 20 * (1 - fabsf(dx * hx + dy * hy) / sqrtf(l));
                    if (d >= best) continue;
                    best = d;
                    int e = k < most - 1 ? k : most - 1;
                    memcpy(name, s, e);
                    name[e] = 0;
                    found = true;
                }
            }
        }
    }
    return found;
}
