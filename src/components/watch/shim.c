#include "pmode.h"
#include "sdr_mode.h"
#include "settings.h"
bool sdr_mode_active(void) { return false; }
static bool saver(void) { return settings_get()->pmode == PMODE_ECO; }
bool pmode_wrist_wake(void) { return settings_get()->wrist_wake && !saver(); }
bool pmode_tap_wake(void) { return settings_get()->tap_wake && !saver(); }
bool pmode_ble_allowed(void) { return true; }
uint8_t pmode_brightness(uint8_t l) { return saver() && l > 70 ? 70 : l; }
