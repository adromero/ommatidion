#pragma once
#include <stdbool.h>
#include <stdint.h>
#define MAP_MOST 65536
#define MAP_WIDE 11
#define MAP_NEAR 14
#define MAP_KINDS 8
typedef struct { const uint8_t *b; int n, z, x, y, from[MAP_KINDS + 1]; } map_tile_t;
typedef struct { double x, y; } map_spot_t;
typedef struct { map_spot_t at; float scale, turn; int cx, cy; } map_view_t;
bool map_check(map_tile_t *t);
map_spot_t map_spot(double lat, double lon);
void map_place(map_spot_t s, double *lat, double *lon);
float map_meters(map_spot_t s);
map_view_t map_view(map_spot_t at, float m_per_px, float turn, bool ahead);
bool map_touches(const map_view_t *v, int z, int x, int y);
void map_draw(uint16_t *to, const map_view_t *v, const map_tile_t *t, int n, const map_spot_t *trail, int trail_n);
bool map_road(map_spot_t at, float heading, const map_tile_t *t, int n, char *name, int most);
