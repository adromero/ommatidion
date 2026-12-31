#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

typedef enum {
    BLE_ST_OFF = 0,
    BLE_ST_ADVERTISING,
    BLE_ST_CONNECTED,
    BLE_ST_SECURED,
    BLE_ST_READY,
} ble_state_t;

typedef struct {
    ble_state_t state;
    uint16_t itvl_x125;
    uint16_t latency;
    uint16_t timeout_x10;
    int      bonds;
    uint8_t  addr[6];
    bool     adv_active;
} ble_info_t;

#define BLE_DIAG_LINES 16
void ble_diag(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int  ble_diag_dump(char *out, size_t len);
void ble_diag_boot(void);

esp_err_t ble_start(void);
void      ble_stop(void);
bool      ble_running(void);
void      ble_get_info(ble_info_t *out);
void      ble_set_battery(uint8_t pct);
void      ble_forget_all(void);
void      ble_pairing_mode(void);
void      ble_wifi_coex(bool wifi_on);
void      ble_set_hid_mode(bool on);
void      ble_set_ui_fast(bool on);
bool      ble_hid_mode(void);
uint8_t   ble_get_battery(void);

void      ble_link_fast(bool on, int who);
bool      ble_link_send(const uint8_t *buf, size_t len);
int       ble_link_room(void);

void      ble_internal_set_state(ble_state_t st);
void      ble_internal_ancs_ready(uint16_t conn);
