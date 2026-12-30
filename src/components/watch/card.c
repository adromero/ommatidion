#include "card.h"
#include "axp2101.h"
#include "board.h"
#include "xl9555.h"
#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdmmc_cmd.h"

#define SETTLE_MS 250

static const char *TAG = "card";
static sdmmc_card_t *card;

bool card_present(void)
{
    bool level = true;
    return xl9555_read(XIO_SD_DET, &level) == ESP_OK && !level;
}

static void hold_high(gpio_num_t pin)
{
    gpio_config_t c = { .pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
    gpio_set_level(pin, 1);
    gpio_config(&c);
    gpio_set_level(pin, 1);
    gpio_sleep_sel_dis(pin);
}

static void let_go(gpio_num_t pin)
{
    gpio_reset_pin(pin);
    gpio_set_pull_mode(pin, GPIO_FLOATING);
    gpio_set_direction(pin, GPIO_MODE_DISABLE);
    gpio_sleep_sel_en(pin);
}

static void power_down(void)
{
    static const gpio_num_t PINS[] = { BOARD_SPI_MOSI, BOARD_SPI_MISO, BOARD_SPI_SCK, BOARD_SD_CS, BOARD_NFC_CS, BOARD_LORA_CS };
    spi_bus_free(BOARD_SPI_HOST);
    for (int i = 0; i < 6; i++) let_go(PINS[i]);
    axp_rail(AXP_RAIL_SD, false);
    axp_rail(AXP_RAIL_NFC, false);
    axp_rail(AXP_RAIL_LORA, false);
}

static bool attempt(void)
{
    axp_rail(AXP_RAIL_LORA, true);
    axp_rail(AXP_RAIL_NFC, true);
    axp_rail(AXP_RAIL_SD, true);
    hold_high(BOARD_LORA_CS);
    hold_high(BOARD_NFC_CS);
    hold_high(BOARD_SD_CS);
    spi_bus_config_t bus = { .mosi_io_num = BOARD_SPI_MOSI, .miso_io_num = BOARD_SPI_MISO, .sclk_io_num = BOARD_SPI_SCK,
                             .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096 };
    esp_err_t e = spi_bus_initialize(BOARD_SPI_HOST, &bus, SPI_DMA_CH_AUTO);
    if (e == ESP_OK) {
        gpio_sleep_sel_dis(BOARD_SPI_MOSI);
        gpio_sleep_sel_dis(BOARD_SPI_MISO);
        gpio_sleep_sel_dis(BOARD_SPI_SCK);
        gpio_set_pull_mode(BOARD_SPI_MISO, GPIO_PULLUP_ONLY);
        gpio_set_drive_capability(BOARD_SPI_SCK, GPIO_DRIVE_CAP_3);
        gpio_set_drive_capability(BOARD_SPI_MOSI, GPIO_DRIVE_CAP_3);
        vTaskDelay(pdMS_TO_TICKS(50));
        sdmmc_host_t host = SDSPI_HOST_DEFAULT();
        host.slot = BOARD_SPI_HOST;
        host.max_freq_khz = 10000;
        sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
        slot.host_id = BOARD_SPI_HOST;
        slot.gpio_cs = BOARD_SD_CS;
        esp_vfs_fat_mount_config_t m = { .format_if_mount_failed = false, .max_files = 3, .allocation_unit_size = 16384 };
        e = esp_vfs_fat_sdspi_mount(CARD_ROOT, &host, &slot, &m, &card);
    }
    if (e == ESP_OK) return true;
    ESP_LOGW(TAG, "not opened: %s", esp_err_to_name(e));
    card = NULL;
    power_down();
    return false;
}

bool card_open(void)
{
    if (card) return true;
    int64_t t = esp_timer_get_time();
    for (int i = 0; i < 3 && card_present(); i++) {
        if (attempt()) {
            ESP_LOGI(TAG, "open in %d ms", (int)((esp_timer_get_time() - t) / 1000));
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(400));
    }
    return false;
}

void card_close(void)
{
    if (!card) return;
    sdmmc_get_status(card);
    esp_vfs_fat_sdcard_unmount(CARD_ROOT, card);
    card = NULL;
    hold_high(BOARD_SD_CS);
    vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));
    power_down();
}
