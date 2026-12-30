#include "card.h"
#include "board.h"
#include "bus.h"
#include "xl9555.h"
#include "driver/sdspi_host.h"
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

static bool attempt(void)
{
    if (!bus_get()) return false;
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = BOARD_SPI_HOST;
    host.max_freq_khz = 10000;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = BOARD_SPI_HOST;
    slot.gpio_cs = BOARD_SD_CS;
    esp_vfs_fat_mount_config_t m = { .format_if_mount_failed = false, .max_files = 3, .allocation_unit_size = 16384 };
    esp_err_t e = esp_vfs_fat_sdspi_mount(CARD_ROOT, &host, &slot, &m, &card);
    if (e == ESP_OK) return true;
    ESP_LOGW(TAG, "not opened: %s", esp_err_to_name(e));
    card = NULL;
    pin_high(BOARD_SD_CS);
    bus_put();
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
    pin_high(BOARD_SD_CS);
    vTaskDelay(pdMS_TO_TICKS(SETTLE_MS));
    bus_put();
}
