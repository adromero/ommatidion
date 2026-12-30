#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

typedef enum {
    AXP_RAIL_SD = 0,
    AXP_RAIL_DISPLAY,
    AXP_RAIL_LORA,
    AXP_RAIL_SENSOR,
    AXP_RAIL_GPS,
    AXP_RAIL_SPEAKER,
    AXP_RAIL_NFC,
    AXP_RAIL_COUNT,
} axp_rail_t;

#define AXP_IRQ_SOC_WARN2       (1u << 7)
#define AXP_IRQ_SOC_WARN1       (1u << 6)
#define AXP_IRQ_PEK_LONG        (1u << 10)
#define AXP_IRQ_PEK_SHORT       (1u << 11)
#define AXP_IRQ_VBUS_REMOVED    (1u << 14)
#define AXP_IRQ_VBUS_CONNECT    (1u << 15)
#define AXP_IRQ_CHG_START       (1u << 19)
#define AXP_IRQ_CHG_DONE        (1u << 20)

esp_err_t axp_init(void);
esp_err_t axp_rail(axp_rail_t rail, bool on);
bool      axp_rail_is_on(axp_rail_t rail);
esp_err_t axp_irq_enable(uint32_t mask);
uint32_t  axp_irq_read_and_clear(void);
bool      axp_vbus_present(void);
bool      axp_is_charging(void);
bool      axp_charge_done(void);
void      axp_vindpm_low(bool low);
void      axp_charge_enable(bool on);
int       axp_batt_mv(void);
int       axp_vbus_mv(void);
int       axp_vsys_mv(void);
int       axp_percent(void);
float     axp_die_temp_c(void);
uint8_t   axp_reg(uint8_t reg);
void      axp_power_off(void);
