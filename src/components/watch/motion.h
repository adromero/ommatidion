#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define MOTION_HIST_DAYS 7

esp_err_t motion_init(void);
void      motion_apply(void);
bool      motion_on_irq(void);

bool      motion_wrist_confirm(int sens);

void      motion_raise_arm(void);
void      motion_raise_stop(void);
bool      motion_raise_watching(void);
bool      motion_raise_poll(void);
int64_t   motion_still_ms(void);
uint32_t  motion_raise_ms(void);
void      motion_tick(void);

bool      motion_ok(void);
bool      motion_steps_on(void);
uint32_t  motion_steps_today(void);
void      motion_history(uint32_t h[MOTION_HIST_DAYS]);

bool      motion_accel_begin(void);
bool      motion_accel_read(int16_t *x, int16_t *y, int16_t *z);
void      motion_accel_end(void);
void motion_rest(bool on);
bool motion_resting(void);
bool motion_rest_due(void);
