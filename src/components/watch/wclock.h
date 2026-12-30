#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include "esp_err.h"

esp_err_t wclock_init(void);
bool      wclock_time_valid(void);
void      wclock_resync(void);
void      wclock_set_utc(time_t utc);
int32_t   wclock_tz_offset_min(void);
void      wclock_set_tz_offset_min(int32_t off);
void      wclock_local_tm(struct tm *out);
