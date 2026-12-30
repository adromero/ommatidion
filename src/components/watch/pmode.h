#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { PMODE_NORMAL = 0, PMODE_ECO = 1, PMODE_NIGHT = 2 } pmode_t;

void    pmode_init(void);
void    pmode_tick(void);
void    pmode_on_wake(void);
void    pmode_set(pmode_t m);
void    pmode_settings_changed(void);
pmode_t pmode_get(void);
bool    pmode_is_auto(void);

bool    pmode_tap_wake(void);
bool    pmode_wrist_wake(void);
bool    pmode_ble_allowed(void);
uint8_t pmode_brightness(uint8_t level);
