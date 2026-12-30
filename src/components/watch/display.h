#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
typedef void (*display_fill_t)(uint16_t *px, int y0, int lines);
esp_err_t display_init(void);
void display_panel_brightness(uint8_t level);
void display_send(display_fill_t fill, bool sync);
void display_wake(display_fill_t fill, uint8_t level);
void display_sleep(void);
bool display_is_on(void);
typedef struct { bool down; int16_t x, y; int64_t ms; } display_touch_t;
bool display_touch_next(display_touch_t *t);
void display_touch_rest(bool rest);
void display_tap_mode(int taps);
bool display_tap_begin(void); int display_tap_poll(void);
void display_times(int *fill_us, int *swap_us, int *panel_us, int *wait_us);
uint16_t *display_scratch(int i);
void display_both(void (*f)(int), int a, int b);
