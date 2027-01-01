#pragma once
#include <stdbool.h>
#include <stdint.h>
#define BATTERY_CAPACITY_MAH 1100
#define BATTERY_CHARGE_MA 400
typedef struct { float mv, pct; int64_t last; bool cable, set; } gauge_t;
int gauge_rest(int mv);
int gauge_step(gauge_t *g, int64_t ms, int mv, bool cable, bool charging, bool done);
