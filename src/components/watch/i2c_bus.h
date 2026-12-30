#pragma once
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

esp_err_t i2c_bus_init(void);
esp_err_t i2c_bus_add(uint8_t addr, uint32_t hz, i2c_master_dev_handle_t *out);

esp_err_t i2c_reg_read(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *buf, size_t len);
esp_err_t i2c_reg_write(i2c_master_dev_handle_t dev, uint8_t reg, const uint8_t *buf, size_t len);
esp_err_t i2c_reg_write8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val);
esp_err_t i2c_reg_read8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *val);
esp_err_t i2c_reg_update8(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t mask, uint8_t val);
