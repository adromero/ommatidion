#pragma once
#include <stdbool.h>
#include "driver/gpio.h"
void bus_begin(void);
bool bus_get(void);
void bus_put(void);
void pin_high(gpio_num_t pin);
void pin_free(gpio_num_t pin);
