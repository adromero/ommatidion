#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "gfx.h"
#include "map.h"

static int bad;
#define OK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static uint16_t pic[SW * SH + 512];

static map_tile_t load(const char *path, int z, int x, int y)
{
    map_tile_t t = { .z = z, .x = x, .y = y };
    FILE *f = fopen(path, "rb");
    if (!f) { printf("no %s\n", path); bad++; return t; }
    uint8_t *b = malloc(MAP_MOST);
    t.n = (int)fread(b, 1, MAP_MOST, f);
    fclose(f);
    t.b = b;
    OK(map_check(&t));
    return t;
}

static void shot(const char *dir, const char *name)
{
    char p[300];
    snprintf(p, sizeof p, "%s/%s.raw", dir, name);
    FILE *f = fopen(p, "wb");
    if (f) { fwrite(pic, 2, SW * SH, f); fclose(f); }
}

int main(int c, char **v)
{
    map_tile_t t[24];
    int n = 0;
    double lat, lon;
    char name[48], p[300];
    for (int i = 0; i < 256; i++) pic[SW * SH + i] = 0xBEEF;
    snprintf(p, sizeof p, "%s/town-14.map", v[1]);
    t[n++] = load(p, 14, 4203, 6089);
    snprintf(p, sizeof p, "%s/town-11.map", v[1]);
    t[n++] = load(p, 11, 525, 761);
    map_spot_t s = map_spot(41.8840, -87.6320);
    map_place(s, &lat, &lon);
    OK(fabs(lat - 41.8840) < 1e-9 && fabs(lon + 87.6320) < 1e-9);
    OK((int)(s.x * 16384) == 4203 && (int)(s.y * 16384) == 6089);
    OK(fabsf(map_meters(s) / 40075016.7f - cosf(41.8840f * (float)M_PI / 180)) < 1e-4f);
    OK(map_road(map_spot(41.88578, -87.6309), -1, t, 1, name, sizeof name));
    OK(!map_road(map_spot(41.8840, -87.55), -1, t, 1, name, sizeof name));
    map_view_t w = map_view(s, 3, 0, false);
    OK(map_touches(&w, 14, 4203, 6089) && !map_touches(&w, 14, 4205, 6089) && !map_touches(&w, 14, 4203, 6092));
    map_draw(pic, &w, t, 1, NULL, 0);
    int lit = 0;
    for (int i = 0; i < SW * SH; i++) lit += pic[i] != pic[0];
    OK(lit > 8000 && lit < SW * SH * 3 / 4);

    uint8_t *junk = malloc(4096);
    srand(5);
    int passed = 0;
    for (int i = 0; i < 300000; i++) {
        int k = 3 + rand() % 200, from = i & 1 && t[0].n > 400 ? rand() % (t[0].n - 300) : 0;
        if (i & 1) { memcpy(junk, t[0].b + from, k); junk[3 + rand() % k] = (uint8_t)rand(); } else for (int j = 0; j < k; j++) junk[j] = (uint8_t)rand();
        memcpy(junk, "OM\1", 3);
        if (k > 4 && !(i & 1)) junk[3] = (uint8_t)(rand() % 8);
        uint8_t *own = malloc(k);
        memcpy(own, junk, k);
        map_tile_t j = { own, k, 14, 4203, 6089 };
        if (map_check(&j)) {
            passed++;
            if (passed % 8 == 0) { map_view_t q = map_view(s, 1.5f, i * .1f, i & 2); map_draw(pic, &q, &j, 1, &s, 1); map_road(s, 0, &j, 1, name, sizeof name); }
        }
        free(own);
    }
    OK(passed > 100);
    for (int i = 0; i < 256; i++) OK(pic[SW * SH + i] == 0xBEEF);
    printf("map problems: %d\n", bad);

    for (int i = 3; i + 3 < c + 0; i += 4) t[n++] = load(v[i], atoi(v[i + 1]), atoi(v[i + 2]), atoi(v[i + 3]));
    if (c > 3) {
        static const float M[] = { 1.5f, 3, 6, 12, 25, 50 };
        for (int k = 0; k < 6; k++) {
            map_tile_t use[24];
            int m = 0;
            for (int i = 0; i < n; i++) if (t[i].z == (k < 3 ? 14 : 11)) use[m++] = t[i];
            map_view_t q = map_view(s, M[k], k == 1 ? .8f : 0, k == 1);
            clock_t a = clock();
            map_draw(pic, &q, use, m, NULL, 0);
            snprintf(p, sizeof p, "map-%d", k);
            shot(v[2], p);
            printf("zoom %d: %d ms, road %s\n", k, (int)((clock() - a) * 1000 / CLOCKS_PER_SEC), map_road(s, -1, use, m, name, sizeof name) ? name : "-");
        }
    }
    return bad != 0;
}
