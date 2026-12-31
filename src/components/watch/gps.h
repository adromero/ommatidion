#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
typedef struct {
    bool on, seen, fix, walking;
    double lat, lon;
    float alt_m, kmh, hdop, walk_m, course;
    int used, view, on_s, fix_age_s, first_s, walk_s;
    uint8_t snr[12];
} gps_info_t;
typedef struct { float lat, lon, alt; uint32_t t; } gps_point_t;
void gps_begin(void);
void gps_set(bool on);
void gps_look(bool looking);
void gps_get(gps_info_t *out);
void gps_walk(bool on);
int  gps_points(void);
bool gps_point(int i, gps_point_t *out);
float gps_distance(double la, double lo, double lb, double lp);
