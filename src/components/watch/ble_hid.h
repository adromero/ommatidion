#pragma once
#include <stdbool.h>
#include <stdint.h>

#define HID_NAME "T-Watch Souris"

enum { HID_BTN_LEFT = 1, HID_BTN_RIGHT = 2, HID_BTN_MIDDLE = 4 };

enum {
    HID_KEY_B = 0x05, HID_KEY_ENTER = 0x28, HID_KEY_ESC = 0x29, HID_KEY_SPACE = 0x2C,
    HID_KEY_F5 = 0x3E, HID_KEY_HOME = 0x4A, HID_KEY_PGUP = 0x4B, HID_KEY_END = 0x4D, HID_KEY_PGDN = 0x4E,
    HID_KEY_RIGHT = 0x4F, HID_KEY_LEFT = 0x50, HID_KEY_DOWN = 0x51, HID_KEY_UP = 0x52,
};
enum {
    HID_CC_PLAY = 0xCD, HID_CC_NEXT = 0xB5, HID_CC_PREV = 0xB6, HID_CC_STOP = 0xB7,
    HID_CC_MUTE = 0xE2, HID_CC_VOL_UP = 0xE9, HID_CC_VOL_DOWN = 0xEA,
};

bool hid_ready(void);
bool hid_connected(void);
bool hid_mouse(uint8_t buttons, int dx, int dy, int wheel);
bool hid_key(uint8_t mod, uint8_t key);
bool hid_consumer(uint16_t usage);

struct ble_gatt_svc_def;
const struct ble_gatt_svc_def *hid_svcs(void);
void hid_on_connect(uint16_t conn);
void hid_on_encrypted(void);
void hid_on_disconnect(void);
void hid_on_subscribe(uint16_t attr, bool notify);
