#pragma once
#include <stdbool.h>
#include "esp_err.h"

esp_err_t xl9555_init(void);
esp_err_t xl9555_output(int pin, bool level);
bool      xl9555_input(int pin);
esp_err_t xl9555_read(int pin, bool *level);
