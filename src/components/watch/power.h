#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

typedef struct {
    int   vbat_mv;
    int   vbus_mv;
    bool  vbus;
    bool  charging;
    bool  charge_done;
    int   percent;
    float temp_c;
    uint32_t since_s;
    int   pct_start;
    float avg_ma;
    float screen_pct;

    bool  sleep_known;
    float sleep_pct;
    float wakes_per_min;
    bool  last_off_known;
    uint32_t last_off_s;
    float last_off_sleep_pct;
    float last_off_wakes_per_min;
} power_telemetry_t;

esp_err_t power_init(void);

void power_hold_active(bool hold);
void power_hold_nosleep(bool hold);

void power_set_measure(bool on);
bool power_measure(void);

void power_measure_locks(char *out, size_t n);
void power_set_cpu_max(int mhz);
void power_hold_cpu_floor(bool hold);

uint32_t power_handle_irq(void);
void power_update(void);
int  power_percent(void);
bool power_vbus(void);
void power_sleep_total(int64_t *us, uint32_t *n);
bool power_charging(void);
void power_get_telemetry(power_telemetry_t *t);

void power_screen_segment(bool on);

enum { POWER_HIST_RUNNING = 0, POWER_HIST_CHARGED = 1, POWER_HIST_EMPTY = 2, POWER_HIST_REBOOT = 3 };
typedef struct {
    uint32_t since_s;
    uint16_t vbat_mv;
    uint8_t  pct_start, pct_end;
    uint8_t  screen_pct;
    uint8_t  end;
} power_hist_t;
bool     power_last_discharge(power_hist_t *out);

void power_backlight(uint8_t level);

void power_vibrate(const uint16_t *pattern);
extern const uint16_t VIB_NOTIF[];
extern const uint16_t VIB_CALL[];
extern const uint16_t VIB_MESH[];
extern const uint16_t VIB_SHORT[];
