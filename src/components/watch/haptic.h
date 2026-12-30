#pragma once
#include <stdbool.h>
#include "esp_err.h"

esp_err_t haptic_init(void);
void      haptic_set(bool on);
void      haptic_level(int pct);
