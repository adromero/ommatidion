#include "nfc.h"
#include <string.h>
#include "app_events.h"
#include "board.h"
#include "bus.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"

enum { IO1 = 0x00, IO2, CONTROL, MODE, BITS, TYPE_A, AUX = 0x0A, RX1, IRQ = 0x1A, FIFO_N = 0x1E, TX_N = 0x22, DRIVER = 0x28, REGULATOR = 0x2C, STATUS = 0x31, IDENTITY = 0x3F, B = 0x40 };
enum { RESET = 0xC1, STOP = 0xC2, SEND_CRC = 0xC4, SEND = 0xC5, WAKE_ALL = 0xC7, GAIN = 0xD5, REGULATE = 0xD6, FIFO_PUT = 0x80, FIFO_GET = 0x9F, SPACE_B = 0xFB };
enum { READY = 0x80, RX_ON = 0x40, TX_ON = 0x08 };
enum { IRQ_RX_END = 0x10, IRQ_TX_END = 0x08, IRQ_CLASH = 0x04 };

#define PERIOD_MS 330
#define HOLD_MS 2500

static const char *TAG = "nfc";
static spi_device_handle_t dev;
static TaskHandle_t task;
static volatile bool want;
static bool broken;
static tag_t found, last;
static int64_t last_at;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static bool fresh;
static WORD_ALIGNED_ATTR DMA_ATTR uint8_t out[40], in[40];

static bool xfer(int n)
{
    spi_transaction_t t = { .length = (size_t)n * 8, .tx_buffer = out, .rx_buffer = in };
    return spi_device_polling_transmit(dev, &t) == ESP_OK;
}

static void cmd(int c) { out[0] = (uint8_t)c; xfer(1); }

static void put(int r, int v)
{
    int k = 0;
    if (r & B) out[k++] = SPACE_B;
    out[k++] = (uint8_t)(r & 0x3F);
    out[k++] = (uint8_t)v;
    xfer(k);
}

static bool get(int r, uint8_t *b, int n)
{
    memset(out, 0, n + 1);
    out[0] = (uint8_t)(r | 0x40);
    if (!xfer(n + 1)) return false;
    memcpy(b, in + 1, n);
    return true;
}

static int one(int r) { uint8_t v = 0; return get(r, &v, 1) ? v : -1; }

static int answer(uint8_t *to, int most)
{
    uint8_t q[4], n[2];
    int seen = 0, bad = 0;
    int64_t end = esp_timer_get_time() + 6000;
    do {
        esp_rom_delay_us(150);
        if (!get(IRQ, q, 4)) return -1;
        seen |= q[0];
        bad |= q[2] & 0xF0;
    } while (!(seen & (IRQ_RX_END | IRQ_CLASH)) && esp_timer_get_time() < end);
    if (!(seen & IRQ_RX_END) || (seen & IRQ_CLASH) || bad) return -1;
    if (!get(FIFO_N, n, 2)) return -1;
    int k = n[0] | (n[1] & 0xC0) << 2;
    if (k < 1 || k > most || (n[1] & 0x0E)) return -1;
    memset(out, 0, k + 1);
    out[0] = FIFO_GET;
    if (!xfer(k + 1)) return -1;
    memcpy(to, in + 1, k);
    return k;
}

static void ready(bool check, bool first)
{
    uint8_t q[4];
    cmd(STOP);
    cmd(GAIN);
    put(AUX, check ? 0 : 0x80);
    put(TYPE_A, first ? 1 : 0);
    put(B | 0x0C, first ? 0x11 : 0x51);
    get(IRQ, q, 4);
}

static int wake(uint8_t *to, int most)
{
    ready(false, true);
    put(TX_N + 1, 0);
    cmd(WAKE_ALL);
    return answer(to, most);
}

static int frame(const uint8_t *b, int n, uint8_t *to, int most, bool check)
{
    ready(check, !check);
    put(TX_N, n >> 5);
    put(TX_N + 1, n << 3 & 0xFF);
    out[0] = FIFO_PUT;
    memcpy(out + 1, b, n);
    xfer(n + 1);
    cmd(check ? SEND_CRC : SEND);
    int k = answer(to, most);
    return check && k > 2 ? k - 2 : k;
}

static bool setup(void)
{
    static const uint8_t SET[][2] = {
        { MODE, 0x08 }, { BITS, 0 }, { DRIVER, 0 }, { RX1, 0x08 }, { RX1 + 1, 0x2D }, { RX1 + 2, 0 }, { RX1 + 3, 0 },
        { B | 0x0D, 0 }, { B | 0x05, 0x40 }, { B | 0x28, 0x10 }, { B | 0x2A, 0x80 },
        { B | 0x30, 0x40 }, { B | 0x31, 0x03 }, { B | 0x32, 0x40 }, { B | 0x33, 0x03 },
        { 0x26, 0x82 }, { 0x27, 0x82 },
    };
    cmd(RESET);
    put(IO1, 0x07);
    put(IO2, 0xA4);
    int id = one(IDENTITY);
    if (id >> 3 != 5 && id >> 3 != 6) { ESP_LOGW(TAG, "no answer, identity %02x", id & 255); return false; }
    put(CONTROL, READY);
    for (int i = 0; i < 20 && !(one(STATUS) & 0x10); i++) vTaskDelay(pdMS_TO_TICKS(2) ? pdMS_TO_TICKS(2) : 1);
    if (!(one(STATUS) & 0x10)) { ESP_LOGW(TAG, "its clock does not start"); return false; }
    for (int i = 0; i < (int)(sizeof SET / sizeof *SET); i++) put(SET[i][0], SET[i][1]);
    put(REGULATOR, 0x80);
    put(REGULATOR, 0);
    cmd(REGULATE);
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_LOGI(TAG, "reader ready, identity %02x", id);
    return true;
}

static void close(void)
{
    if (dev) {
        put(CONTROL, 0);
        spi_bus_remove_device(dev);
        dev = NULL;
    }
    pin_high(BOARD_NFC_CS);
    bus_put();
}

static bool open(void)
{
    if (!bus_get()) return false;
    spi_device_interface_config_t c = { .mode = 1, .clock_speed_hz = 4000000, .spics_io_num = BOARD_NFC_CS, .queue_size = 1, .cs_ena_pretrans = 1, .cs_ena_posttrans = 1 };
    bool ok = spi_bus_add_device(BOARD_SPI_HOST, &c, &dev) == ESP_OK;
    if (ok) gpio_sleep_sel_dis(BOARD_NFC_CS);
    for (int i = 0; ok && i < 3; i++) if ((ok = setup())) break; else ok = i < 2;
    if (!ok) close();
    return ok;
}

static void run(void *arg)
{
    static const tag_port_t PORT = { wake, frame };
    for (;;) {
        if (!want) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); continue; }
        broken = !open();
        if (broken) { want = false; app_post_simple(EV_TAP, 0); continue; }
        while (want) {
            tag_t t;
            put(CONTROL, READY | RX_ON | TX_ON);
            vTaskDelay(pdMS_TO_TICKS(6));
            bool ok = tag_read(&PORT, &t) || tag_read(&PORT, &t);
            put(CONTROL, READY);
            int64_t now = esp_timer_get_time() / 1000;
            if (ok) {
                bool same = last.n == t.n && !memcmp(last.uid, t.uid, t.n) && now - last_at < HOLD_MS;
                last = t;
                last_at = now;
                if (!same) {
                    taskENTER_CRITICAL(&mux);
                    found = t;
                    fresh = true;
                    taskEXIT_CRITICAL(&mux);
                    ESP_LOGI(TAG, "a tag, %d byte number", t.n);
                    app_post_simple(EV_TAP, 1);
                }
            }
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(PERIOD_MS));
        }
        close();
        ESP_LOGI(TAG, "off, %u bytes of stack left", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    }
}

void nfc_begin(void)
{
    xTaskCreatePinnedToCoreWithCaps(run, "nfc", 4096, NULL, 4, &task, 0, MALLOC_CAP_SPIRAM);
    assert(task);
}

void nfc_look(bool on)
{
    if (on == want) return;
    want = on;
    xTaskNotifyGive(task);
}

bool nfc_got(tag_t *t)
{
    taskENTER_CRITICAL(&mux);
    bool f = fresh;
    *t = found;
    fresh = false;
    taskEXIT_CRITICAL(&mux);
    return f;
}

bool nfc_broken(void) { return broken; }
