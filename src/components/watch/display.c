#include "esp_attr.h"
#include "display.h"
#include "board.h"
#include "i2c_bus.h"
#include "xl9555.h"
#include "pmode.h"
#include "power.h"
#include "app_events.h"
#include "esp_log.h"
#include "esp_check.h"
#include <string.h>
#include <stdlib.h>
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_sleep.h"
#include "driver/spi_master.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "freertos/queue.h"
static const char *TAG = "display";
#define STRIP 16
#define NB 4
static spi_device_handle_t dev; static i2c_master_dev_handle_t tp; static uint16_t *strip[NB]; static SemaphoreHandle_t te_sem;
static bool on, tp_asleep, te_ok; static int64_t slp_us;
static void cmd(uint8_t r, const void *d, size_t n)
{
    spi_transaction_t t = { .cmd = 0x02, .addr = (uint32_t)r << 8, .length = n * 8, .flags = n ? SPI_TRANS_USE_TXDATA : 0 };
    if (n > 4) return;
    if (n) memcpy(t.tx_data, d, n);
    ESP_ERROR_CHECK_WITHOUT_ABORT(spi_device_polling_transmit(dev, &t));
}
static void cmd1(uint8_t r, uint8_t v) { cmd(r, &v, 1); }
void display_panel_brightness(uint8_t l) { if (dev) cmd1(0x51, l); }
bool display_is_on(void) { return on; }
static void IRAM_ATTR te_isr(void *a) { BaseType_t hp = pdFALSE; xSemaphoreGiveFromISR(te_sem, &hp); if (hp) portYIELD_FROM_ISR(); }
static void wait_te(void) { xSemaphoreTake(te_sem, 0); gpio_intr_enable(BOARD_LCD_TE); xSemaphoreTake(te_sem, pdMS_TO_TICKS(20)); gpio_intr_disable(BOARD_LCD_TE); }
static TaskHandle_t helper; static SemaphoreHandle_t helped; static void (*help_f)(int); static int help_a;
static void helper_task(void *a) { for (;;) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); help_f(help_a); xSemaphoreGive(helped); } }
void display_both(void (*f)(int), int a, int b)
{
    if (!helper) { f(a); f(b); return; }
    help_f = f; help_a = b; xTaskNotifyGive(helper); f(a); xSemaphoreTake(helped, portMAX_DELAY);
}
static display_fill_t job_fill;
static void one_strip(int y)
{
    if (y >= BOARD_LCD_H) return;
    int n = BOARD_LCD_H - y < STRIP ? BOARD_LCD_H - y : STRIP; uint32_t *p = (uint32_t *)strip[y / STRIP % NB]; job_fill((uint16_t *)p, y, n);
    for (int i = BOARD_LCD_W * n / 2; i--; p++) *p = (*p & 0x00FF00FF) << 8 | (*p >> 8 & 0x00FF00FF);
}
static int us_fill, us_swap, us_te, us_wait;
void display_times(int *f, int *s, int *t, int *w) { *f = us_fill; *s = us_swap; *t = us_te; *w = us_wait; }
#define T() esp_timer_get_time()
static void send(display_fill_t fill, bool sync)
{
    int64_t q; us_fill = us_swap = us_te = us_wait = 0;
    static spi_transaction_ext_t tr[NB]; spi_transaction_t *done; int busy = 0;
    int x1 = BOARD_LCD_GAP_X, x2 = x1 + BOARD_LCD_W - 1, y1 = BOARD_LCD_GAP_Y, y2 = y1 + BOARD_LCD_H - 1;
    uint8_t c[4] = { x1 >> 8, x1, x2 >> 8, x2 }, r[4] = { y1 >> 8, y1, y2 >> 8, y2 };
    cmd(0x2A, c, 4); cmd(0x2B, r, 4);
    if (spi_device_acquire_bus(dev, portMAX_DELAY) != ESP_OK) return;
    job_fill = fill;
    for (int y = 0; y < BOARD_LCD_H; y += 2 * STRIP) {
        while (busy > NB - 2) { q = T(); spi_device_get_trans_result(dev, &done, portMAX_DELAY); busy--; us_wait += T() - q; }
        q = T(); display_both(one_strip, y, y + STRIP); us_fill += T() - q;
        q = T(); if (!y && sync && te_ok) wait_te(); us_te += T() - q;
        for (int v = y; v <= y + STRIP && v < BOARD_LCD_H; v += STRIP) {
            int k = v / STRIP % NB, n = BOARD_LCD_H - v < STRIP ? BOARD_LCD_H - v : STRIP;
            tr[k] = (spi_transaction_ext_t){ .base = { .flags = SPI_TRANS_MODE_QIO | (v + n < BOARD_LCD_H ? SPI_TRANS_CS_KEEP_ACTIVE : 0), .length = (size_t)BOARD_LCD_W * n * 16, .tx_buffer = strip[k] } };
            if (!v) { tr[k].base.cmd = 0x32; tr[k].base.addr = 0x2C00; tr[k].command_bits = 8; tr[k].address_bits = 24; }
            tr[k].base.flags |= SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
            if (spi_device_queue_trans(dev, &tr[k].base, portMAX_DELAY) == ESP_OK) busy++;
        }
    }
    q = T(); while (busy) { spi_device_get_trans_result(dev, &done, portMAX_DELAY); busy--; }
    us_wait += T() - q; spi_device_release_bus(dev);
}
uint16_t *display_scratch(int i) { return strip[i]; }
void display_send(display_fill_t f, bool sync) { if (on) send(f, sync); }
static void tp_cmd(uint16_t r) { uint8_t b[2] = { r >> 8, r }; i2c_master_transmit(tp, b, 2, 50); }
static void tp_reset(void) { xl9555_output(XIO_TOUCH_RST, false); vTaskDelay(pdMS_TO_TICKS(10)); xl9555_output(XIO_TOUCH_RST, true); vTaskDelay(pdMS_TO_TICKS(40)); tp_asleep = false; }
static int tp_read(int *x, int *y)
{
    uint8_t reg[2] = { 0xD0, 0 }, b[12], ack[3] = { 0xD0, 0, 0xAB };
    if (!tp || i2c_master_transmit_receive(tp, reg, 2, b, sizeof b, 50) != ESP_OK) return -1;
    bool odd = b[6] != 0xAB || b[0] == 0xAB || !b[0], no = !odd && ((b[5] & 0x7F) < 1 || (b[5] & 0x7F) > 2 || (b[0] & 15) != 6);
    if (odd) return -1;
    i2c_master_transmit(tp, ack, 3, 50);
    if (no) return 0;
    *x = b[1] << 4 | b[3] >> 4; *y = b[2] << 4 | (b[3] & 15);
    return *x < BOARD_LCD_W && *y < BOARD_LCD_H;
}
#define LIFT_US 30000
#define LIFT_RIM_US 115000
static bool at_rim(int x, int y) { return x <= 30 || x >= 380 || y <= 30 || y >= 462; }
static QueueHandle_t tq; static TaskHandle_t reader;
bool display_touch_next(display_touch_t *t) { return tq && xQueueReceive(tq, t, 0) == pdTRUE; }
static void reader_task(void *arg)
{
    bool down = false, rim = false; int x = 0, y = 0, fx = 0, fy = 0; int64_t last = 0;
    for (;;) {
        if (!on) { down = false; ulTaskNotifyTake(pdTRUE, portMAX_DELAY); continue; }
        int px, py, r = tp_read(&px, &py); int64_t now = esp_timer_get_time(); display_touch_t t = { .ms = now / 1000 };
        if (r == 1) {
            bool first = !down; if (first) { fx = px; fy = py; rim = at_rim(px, py); } else if (abs(px - fx) > 20 || abs(py - fy) > 20) rim = false; down = true; last = now; x = px; y = py; t.down = true; t.x = x; t.y = y; xQueueSend(tq, &t, 0);
            if (first) { app_event_t e = { .type = EV_APP, .a = 2 }; app_post(&e); }
        } else if (down && (r == 0 || now - last > (rim ? LIFT_RIM_US : LIFT_US))) {
            down = false; t.ms = (last + LIFT_US) / 1000; if (t.ms > now / 1000) t.ms = now / 1000; t.x = x; t.y = y; xQueueSend(tq, &t, pdMS_TO_TICKS(50));
        }
        vTaskDelay(down || now - last < 5000000 ? 1 : 2);
    }
}
static void IRAM_ATTR tp_isr(void *a) { gpio_intr_disable(BOARD_TOUCH_INT); BaseType_t hp = pdFALSE; app_event_t e = { .type = EV_TOUCH_INT }; app_post_from_isr(&e, &hp); if (hp) portYIELD_FROM_ISR(); }
static struct { bool on, down, real; int taps, phantom; int64_t t0, d, u, seen; } tap; static int need = 1;
void display_tap_mode(int n) { need = n < 2 ? 1 : 2; }
bool display_tap_begin(void) { if (on || tap.on) return false; int ph = tap.phantom; memset(&tap, 0, sizeof tap); tap.phantom = ph; tap.on = tap.down = true; tap.t0 = tap.d = tap.seen = esp_timer_get_time(); return true; }
int display_tap_poll(void)
{
    if (!tap.on) return -1;
    int64_t now = esp_timer_get_time(); int x, y, k = tp_read(&x, &y); if (k == 1) { tap.real = true; tap.seen = now; }
    bool d = k == 1 || (k < 0 && tap.down && now - tap.seen < LIFT_US);
    if (d && !tap.down) { if (tap.taps && now - tap.u > 450000) tap.taps = 0; tap.d = now; }
    else if (!d && tap.down) { if (tap.real && tap.seen - tap.d <= 350000) { tap.taps++; tap.u = now; } else tap.taps = 0; }
    tap.down = d;
    int r = tap.taps >= need ? 1 : (now - tap.t0 > (need == 1 ? 500000 : 1200000) && !d) || now - tap.t0 > 3600000 ? -1 : 0;
    if (r) { tap.on = false; tap.phantom = r == 1 || tap.real || gpio_get_level(BOARD_TOUCH_INT) ? 0 : tap.phantom + 1;
        ESP_LOGI(TAG, "touch while asleep: %s", r == 1 ? "wake" : tap.real ? "held too long, ignored" : "no finger");
        if (!on && pmode_tap_wake() && tap.phantom < 3) gpio_intr_enable(BOARD_TOUCH_INT); }
    return r;
}
esp_err_t display_init(void)
{
    xl9555_output(XIO_DISP_EN, false); vTaskDelay(pdMS_TO_TICKS(300)); xl9555_output(XIO_DISP_EN, true); vTaskDelay(pdMS_TO_TICKS(50));
    gpio_config_t g = { .pin_bit_mask = 1ULL << BOARD_LCD_RST, .mode = GPIO_MODE_OUTPUT }; gpio_config(&g);
    gpio_set_level(BOARD_LCD_RST, 1); vTaskDelay(pdMS_TO_TICKS(10)); gpio_set_level(BOARD_LCD_RST, 0); vTaskDelay(pdMS_TO_TICKS(20)); gpio_set_level(BOARD_LCD_RST, 1); vTaskDelay(pdMS_TO_TICKS(150));
    spi_bus_config_t bus = { .data0_io_num = BOARD_LCD_D0, .data1_io_num = BOARD_LCD_D1, .sclk_io_num = BOARD_LCD_SCLK, .data2_io_num = BOARD_LCD_D2, .data3_io_num = BOARD_LCD_D3, .max_transfer_sz = BOARD_LCD_W * STRIP * 2 + 16, .flags = SPICOMMON_BUSFLAG_QUAD };
    ESP_RETURN_ON_FALSE(spi_bus_initialize(BOARD_LCD_HOST, &bus, SPI_DMA_CH_AUTO) == ESP_OK, ESP_FAIL, TAG, "spi");
    spi_device_interface_config_t c = { .command_bits = 8, .address_bits = 24, .mode = 0, .clock_speed_hz = BOARD_LCD_PCLK_HZ, .spics_io_num = BOARD_LCD_CS, .queue_size = NB, .flags = SPI_DEVICE_HALFDUPLEX };
    ESP_RETURN_ON_FALSE(spi_bus_add_device(BOARD_LCD_HOST, &c, &dev) == ESP_OK, ESP_FAIL, TAG, "panel"); int khz = 0; spi_device_get_actual_freq(dev, &khz); ESP_LOGI(TAG, "panel link %d kHz", khz);
    const gpio_num_t keep[] = { BOARD_LCD_CS, BOARD_LCD_SCLK, BOARD_LCD_D0, BOARD_LCD_D1, BOARD_LCD_D2, BOARD_LCD_D3, BOARD_LCD_RST, BOARD_LCD_TE };
    for (size_t i = 0; i < sizeof keep / sizeof *keep; i++) gpio_sleep_sel_dis(keep[i]);
    for (int k = 0; k < 2; k++) { cmd1(0xFE, 0); cmd1(0xC4, 0x80); cmd1(0x3A, 0x55); cmd1(0x35, 0); cmd1(0x53, 0x20); cmd1(0x63, 0xFF); cmd1(0x51, 0); cmd(0x11, NULL, 0); vTaskDelay(pdMS_TO_TICKS(120)); cmd(0x29, NULL, 0); vTaskDelay(pdMS_TO_TICKS(20)); }
    for (int i = 0; i < NB; i++) { strip[i] = heap_caps_aligned_alloc(4, BOARD_LCD_W * STRIP * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL); if (!strip[i]) return ESP_ERR_NO_MEM; }
    helped = xSemaphoreCreateBinary(); if (!helped || xTaskCreatePinnedToCore(helper_task, "draw", 6144, NULL, 5, &helper, 0) != pdPASS) helper = NULL;
    te_sem = xSemaphoreCreateBinary(); gpio_config_t te = { .pin_bit_mask = 1ULL << BOARD_LCD_TE, .mode = GPIO_MODE_INPUT, .intr_type = GPIO_INTR_POSEDGE };
    gpio_config(&te); gpio_isr_handler_add(BOARD_LCD_TE, te_isr, NULL); gpio_intr_disable(BOARD_LCD_TE);
    tp_reset(); if (i2c_bus_add(BOARD_CST9217_ADDR, 0, &tp) != ESP_OK) { tp = NULL; ESP_LOGE(TAG, "no touch controller"); }
    gpio_config_t ti = { .pin_bit_mask = 1ULL << BOARD_TOUCH_INT, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_LOW_LEVEL };
    gpio_config(&ti); gpio_intr_disable(BOARD_TOUCH_INT); gpio_isr_handler_add(BOARD_TOUCH_INT, tp_isr, NULL); gpio_wakeup_enable(BOARD_TOUCH_INT, GPIO_INTR_LOW_LEVEL);
    tq = xQueueCreate(64, sizeof(display_touch_t)); if (!tq || xTaskCreatePinnedToCore(reader_task, "touch", 3072, NULL, 7, &reader, 1) != pdPASS) return ESP_ERR_NO_MEM;
    cmd(0x28, NULL, 0); cmd(0x10, NULL, 0); slp_us = esp_timer_get_time();
    return ESP_OK;
}
static void te_check(void)
{
    static bool done; if (done) return;
    done = true; int up = 0, l = 1; int64_t t = esp_timer_get_time();
    while (esp_timer_get_time() - t < 40000) { int v = gpio_get_level(BOARD_LCD_TE); up += v && !l; l = v; }
    te_ok = up > 0; ESP_LOGI(TAG, "panel refresh pulse: %s", te_ok ? "yes" : "none, sending without it");
}
void display_touch_rest(bool rest)
{
    if (on || !tp) return;
    gpio_intr_disable(BOARD_TOUCH_INT); tap.on = false; tp_reset();
    if (rest) { tp_cmd(0xD101); tp_cmd(0xD105); tp_asleep = true; } else gpio_intr_enable(BOARD_TOUCH_INT);
}
void display_wake(display_fill_t fill, uint8_t level)
{
    if (on) return;
    power_screen_segment(true); gpio_intr_disable(BOARD_TOUCH_INT); tap.on = false; tap.phantom = 0;
    int64_t s = esp_timer_get_time() - slp_us; if (s < 125000) vTaskDelay(pdMS_TO_TICKS((125000 - s) / 1000 + 10));
    int64_t t = esp_timer_get_time(); cmd(0x11, NULL, 0); if (tp_asleep) tp_reset();
    send(fill, false);
    s = esp_timer_get_time() - t; if (s < 120000) vTaskDelay(pdMS_TO_TICKS((120000 - s) / 1000 + 10));
    cmd(0x29, NULL, 0); display_panel_brightness(level); te_check(); xQueueReset(tq); on = true; if (reader) xTaskNotifyGive(reader);
}
void display_sleep(void)
{
    if (!on) return;
    display_panel_brightness(0); cmd(0x28, NULL, 0); cmd(0x10, NULL, 0); slp_us = esp_timer_get_time(); on = false; power_screen_segment(false);
    if (pmode_tap_wake()) gpio_intr_enable(BOARD_TOUCH_INT); else if (tp) { tp_cmd(0xD101); tp_cmd(0xD105); tp_asleep = true; }
}
