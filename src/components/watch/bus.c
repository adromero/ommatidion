#include "bus.h"
#include "axp2101.h"
#include "board.h"
#include "driver/spi_common.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const gpio_num_t CS[] = { BOARD_SD_CS, BOARD_NFC_CS, BOARD_LORA_CS };
static const gpio_num_t WIRE[] = { BOARD_SPI_MOSI, BOARD_SPI_MISO, BOARD_SPI_SCK };
static const axp_rail_t RAIL[] = { AXP_RAIL_LORA, AXP_RAIL_NFC, AXP_RAIL_SD };
static SemaphoreHandle_t lock;
static int users;

void pin_high(gpio_num_t pin)
{
    gpio_config_t c = { .pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
    gpio_set_level(pin, 1);
    gpio_config(&c);
    gpio_set_level(pin, 1);
    gpio_sleep_sel_dis(pin);
}

void pin_free(gpio_num_t pin)
{
    gpio_reset_pin(pin);
    gpio_set_pull_mode(pin, GPIO_FLOATING);
    gpio_set_direction(pin, GPIO_MODE_DISABLE);
    gpio_sleep_sel_en(pin);
}

static void down(void)
{
    spi_bus_free(BOARD_SPI_HOST);
    for (int i = 0; i < 3; i++) pin_free(WIRE[i]);
    for (int i = 0; i < 3; i++) pin_free(CS[i]);
    for (int i = 0; i < 3; i++) axp_rail(RAIL[i], false);
}

static bool up(void)
{
    for (int i = 0; i < 3; i++) axp_rail(RAIL[i], true);
    for (int i = 0; i < 3; i++) pin_high(CS[i]);
    spi_bus_config_t bus = { .mosi_io_num = BOARD_SPI_MOSI, .miso_io_num = BOARD_SPI_MISO, .sclk_io_num = BOARD_SPI_SCK,
                             .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096, .isr_cpu_id = ESP_INTR_CPU_AFFINITY_1 };
    esp_err_t e = spi_bus_initialize(BOARD_SPI_HOST, &bus, SPI_DMA_CH_AUTO);
    if (e != ESP_OK) {
        ESP_LOGW("bus", "not started: %s", esp_err_to_name(e));
        down();
        return false;
    }
    for (int i = 0; i < 3; i++) gpio_sleep_sel_dis(WIRE[i]);
    gpio_set_pull_mode(BOARD_SPI_MISO, GPIO_PULLUP_ONLY);
    gpio_set_drive_capability(BOARD_SPI_SCK, GPIO_DRIVE_CAP_3);
    gpio_set_drive_capability(BOARD_SPI_MOSI, GPIO_DRIVE_CAP_3);
    vTaskDelay(pdMS_TO_TICKS(50));
    return true;
}

void bus_begin(void)
{
    lock = xSemaphoreCreateMutex();
    assert(lock);
}

bool bus_get(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = users || up();
    if (ok) users++;
    xSemaphoreGive(lock);
    return ok;
}

void bus_put(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    if (users && !--users) down();
    xSemaphoreGive(lock);
}
