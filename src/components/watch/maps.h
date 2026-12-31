#pragma once
#include <stdbool.h>
void maps_begin(void);
void maps_tick(bool open);
void maps_key(int what);
void maps_fix(double lat, double lon, float hdop);
bool maps_moving(void);
bool maps_work(void);
