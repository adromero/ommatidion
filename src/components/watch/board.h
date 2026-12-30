#pragma once

#include "driver/gpio.h"

#define BOARD_LCD_HOST          SPI2_HOST
#define BOARD_LCD_CS            GPIO_NUM_41
#define BOARD_LCD_SCLK          GPIO_NUM_40
#define BOARD_LCD_D0            GPIO_NUM_38
#define BOARD_LCD_D1            GPIO_NUM_39
#define BOARD_LCD_D2            GPIO_NUM_42
#define BOARD_LCD_D3            GPIO_NUM_45
#define BOARD_LCD_RST           GPIO_NUM_37
#define BOARD_LCD_TE            GPIO_NUM_6
#define BOARD_LCD_W             410
#define BOARD_LCD_H             502
#define BOARD_LCD_GAP_X         22
#define BOARD_LCD_GAP_Y         0
#define BOARD_LCD_PCLK_HZ       (80 * 1000 * 1000)

#define BOARD_LCD_CORNER_R      84

#define BOARD_LCD_VIS_T         6
#define BOARD_LCD_VIS_B         2
#define BOARD_LCD_VIS_X         4
#define BOARD_LCD_VIS_R         100
#define BOARD_SAFE_INSET_X      25
#define BOARD_SAFE_INSET_Y      30

#define BOARD_I2C_SDA           GPIO_NUM_3
#define BOARD_I2C_SCL           GPIO_NUM_2
#define BOARD_I2C_HZ            400000

#define BOARD_CST9217_ADDR      0x1A
#define BOARD_XL9555_ADDR       0x20
#define BOARD_BHI260_ADDR       0x28
#define BOARD_AXP2101_ADDR      0x34
#define BOARD_PCF85063_ADDR     0x51
#define BOARD_DRV2605_ADDR      0x5A

#define BOARD_RTC_INT           GPIO_NUM_1
#define BOARD_NFC_INT           GPIO_NUM_5
#define BOARD_PMU_INT           GPIO_NUM_7
#define BOARD_SENSOR_INT        GPIO_NUM_8
#define BOARD_TOUCH_INT         GPIO_NUM_12
#define BOARD_LORA_IRQ          GPIO_NUM_14
#define BOARD_BOOT_BTN          GPIO_NUM_0

#define XIO_DRV_EN              6
#define XIO_DISP_EN             7
#define XIO_TOUCH_RST           8
#define XIO_SD_DET              10
#define XIO_LORA_RF_SW          11

#define BOARD_SPI_HOST          SPI3_HOST
#define BOARD_SPI_MOSI          GPIO_NUM_34
#define BOARD_SPI_MISO          GPIO_NUM_33
#define BOARD_SPI_SCK           GPIO_NUM_35
#define BOARD_SD_CS             GPIO_NUM_21
#define BOARD_NFC_CS            GPIO_NUM_4
#define BOARD_LORA_CS           GPIO_NUM_36
#define BOARD_LORA_RST          GPIO_NUM_47
#define BOARD_LORA_BUSY         GPIO_NUM_48

#define BOARD_LORA_TCXO_MV      1800
#define BOARD_LORA_DIO2_RF_SW   1
#define BOARD_LORA_SPI_HZ       (8 * 1000 * 1000)

#define BOARD_I2S_BCLK          GPIO_NUM_9
#define BOARD_I2S_WCLK          GPIO_NUM_10
#define BOARD_I2S_DOUT          GPIO_NUM_11
#define BOARD_MIC_CLK           GPIO_NUM_17
#define BOARD_MIC_DAT           GPIO_NUM_18

#define BOARD_GPS_TX            GPIO_NUM_43
#define BOARD_GPS_RX            GPIO_NUM_44
#define BOARD_GPS_PPS           GPIO_NUM_13

#define POWER_CPU_MAX_MHZ       240
#define POWER_CPU_MIN_MHZ       40
#define POWER_CPU_FLOOR_MHZ     80

#define BATTERY_CAPACITY_MAH    1100
#define BATTERY_CHARGE_MA       400
