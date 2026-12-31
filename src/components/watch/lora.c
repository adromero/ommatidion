#include "lora.h"
#include <string.h>
#include "board.h"
#include "bus.h"
#include "xl9555.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

enum { STANDBY = 0x80, SLEEP = 0x84, SET_RX = 0x82, SET_TX = 0x83, REGULATOR = 0x96, CALIBRATE = 0x89, IMAGE = 0x98, PA = 0x95,
       WRITE_REG = 0x0D, READ_REG = 0x1D, WRITE_BUF = 0x0E, READ_BUF = 0x1E, IRQ_SETUP = 0x08, IRQ_GET = 0x12, IRQ_CLEAR = 0x02,
       RF_SWITCH = 0x9D, TCXO = 0x97, FREQ = 0x86, PACKET_TYPE = 0x8A, TX_PARAMS = 0x8E, MODULATION = 0x8B, PACKET = 0x8C,
       BUF_BASE = 0x8F, RX_WHERE = 0x13, RX_HOW = 0x14, RSSI_NOW = 0x15, STATUS = 0xC0, ERRORS_CLEAR = 0x07, CAD = 0xC5, CAD_PARAMS = 0x88 };
enum { TX_DONE = 1, RX_DONE = 2, PREAMBLE_SEEN = 4, HEADER_OK = 16, HEADER_BAD = 32, CRC_BAD = 64, CAD_DONE = 128, CAD_YES = 256, TIMED_OUT = 512 };

static const char *TAG = "lora";
static const gpio_num_t PINS[] = { BOARD_LORA_RST, BOARD_LORA_BUSY, BOARD_LORA_IRQ };
static spi_device_handle_t dev;
static TaskHandle_t owner;
static radio_setup_t set;
static uint32_t symbol_us;
static bool slow;
static WORD_ALIGNED_ATTR DMA_ATTR uint8_t out[264], in[264];

static bool idle(int ms)
{
    int64_t end = esp_timer_get_time() + ms * 1000LL, soon = esp_timer_get_time() + 500;
    while (gpio_get_level(BOARD_LORA_BUSY)) {
        int64_t t = esp_timer_get_time();
        if (t > end) return false;
        if (t > soon) vTaskDelay(1); else esp_rom_delay_us(5);
    }
    return true;
}

static bool xfer(int n)
{
    if (!idle(60)) { ESP_LOGW(TAG, "chip stays busy"); return false; }
    spi_transaction_t t = { .length = (size_t)n * 8, .tx_buffer = out, .rx_buffer = in };
    return spi_device_polling_transmit(dev, &t) == ESP_OK;
}

static bool cmd(int op, const uint8_t *a, int n)
{
    out[0] = (uint8_t)op;
    if (n) memcpy(out + 1, a, n);
    return xfer(n + 1);
}
#define CMD(op, ...) cmd(op, (const uint8_t[]){ __VA_ARGS__ }, sizeof (const uint8_t[]){ __VA_ARGS__ })

static bool ask(int op, uint8_t *r, int n)
{
    memset(out, 0, n + 2);
    out[0] = (uint8_t)op;
    memset(r, 0, n);
    if (!xfer(n + 2)) return false;
    memcpy(r, in + 2, n);
    return true;
}

static int reg_get(int a)
{
    memset(out, 0, 5);
    out[0] = READ_REG; out[1] = a >> 8; out[2] = a & 255;
    return xfer(5) ? in[4] : 0;
}
static void reg_put(int a, int v) { CMD(WRITE_REG, a >> 8, a & 255, v); }
static int irq(void) { uint8_t v[2]; ask(IRQ_GET, v, 2); return v[0] << 8 | v[1]; }
static void irq_clear(int m) { CMD(IRQ_CLEAR, m >> 8, m & 255); }
static int mode(void) { out[0] = STATUS; out[1] = 0; return xfer(2) ? in[1] >> 4 & 7 : 0; }
static void packet(int n) { CMD(PACKET, set.preamble >> 8, set.preamble & 255, 0, n, 1, 0); }

static void IRAM_ATTR isr(void *arg)
{
    BaseType_t hp = pdFALSE;
    gpio_intr_disable(BOARD_LORA_IRQ);
    if (owner) vTaskNotifyGiveFromISR(owner, &hp);
    if (hp) portYIELD_FROM_ISR();
}

static void receive(void)
{
    packet(255);
    irq_clear(0xFFFF);
    CMD(SET_RX, 0xFF, 0xFF, 0xFF);
    gpio_intr_enable(BOARD_LORA_IRQ);
}

static int bw_code(void) { return set.bw >= 5000 ? 6 : set.bw >= 2500 ? 5 : set.bw >= 1250 ? 4 : 3; }

static bool setup(void)
{
    static const uint8_t PEAK[] = { 22, 22, 23, 24, 25, 28 };
    gpio_set_level(BOARD_LORA_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(3));
    gpio_set_level(BOARD_LORA_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(12));
    if (!idle(100)) return false;
    int m = 0;
    for (int i = 0; i < 4 && m != 2; i++) {
        CMD(STANDBY, 0);
        m = mode();
        if (m != 2) vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (m != 2) return false;
    CMD(REGULATOR, 1);
    CMD(TCXO, 2, 0, 1, 0x40);
    CMD(CALIBRATE, 0x7F);
    idle(60);
    CMD(ERRORS_CLEAR, 0, 0);
    CMD(RF_SWITCH, 1);
    reg_put(0x08D8, reg_get(0x08D8) | 0x1E);
    CMD(PACKET_TYPE, 1);
    CMD(IMAGE, 0xE1, 0xE9);
    uint32_t f = (uint32_t)(((uint64_t)set.hz << 25) / 32000000ULL);
    CMD(FREQ, f >> 24, f >> 16 & 255, f >> 8 & 255, f & 255);
    CMD(PA, 4, 7, 0, 1);
    reg_put(0x08E7, 0x38);
    CMD(TX_PARAMS, (uint8_t)set.dbm, 4);
    CMD(MODULATION, set.sf, bw_code(), set.cr - 4, slow);
    CMD(CAD_PARAMS, 2, PEAK[set.sf - 7], 10, 0, 0, 0, 0);
    packet(255);
    reg_put(0x0736, reg_get(0x0736) | 4);
    reg_put(0x0740, set.sync >> 8);
    reg_put(0x0741, set.sync & 255);
    reg_put(0x0889, set.bw >= 5000 ? reg_get(0x0889) & ~4 : reg_get(0x0889) | 4);
    reg_put(0x08AC, 0x96);
    CMD(BUF_BASE, 0, 0);
    int all = TX_DONE | RX_DONE | PREAMBLE_SEEN | HEADER_OK | HEADER_BAD | CRC_BAD | CAD_DONE | CAD_YES | TIMED_OUT, line = all & ~(PREAMBLE_SEEN | HEADER_OK);
    CMD(IRQ_SETUP, all >> 8, all & 255, line >> 8, line & 255, 0, 0, 0, 0);
    return reg_get(0x0740) == set.sync >> 8 && reg_get(0x0741) == (set.sync & 255) && reg_get(0x08AC) == 0x96;
}

void lora_close(void)
{
    gpio_isr_handler_remove(BOARD_LORA_IRQ);
    gpio_wakeup_disable(BOARD_LORA_IRQ);
    if (dev) {
        CMD(STANDBY, 0);
        CMD(SLEEP, 0);
        spi_bus_remove_device(dev);
        dev = NULL;
    }
    xl9555_output(XIO_LORA_RF_SW, false);
    for (int i = 0; i < 3; i++) pin_free(PINS[i]);
    pin_high(BOARD_LORA_CS);
    bus_put();
}

bool lora_open(const radio_setup_t *s)
{
    set = *s;
    symbol_us = (uint32_t)((10000ULL << set.sf) / set.bw);
    slow = symbol_us >= 16000;
    owner = xTaskGetCurrentTaskHandle();
    if (!bus_get()) return false;
    xl9555_output(XIO_LORA_RF_SW, true);
    pin_high(BOARD_LORA_RST);
    gpio_config_t b = { .pin_bit_mask = 1ULL << BOARD_LORA_BUSY, .mode = GPIO_MODE_INPUT };
    gpio_config_t q = { .pin_bit_mask = 1ULL << BOARD_LORA_IRQ, .mode = GPIO_MODE_INPUT, .pull_down_en = GPIO_PULLDOWN_ENABLE, .intr_type = GPIO_INTR_HIGH_LEVEL };
    gpio_config(&b);
    gpio_config(&q);
    gpio_intr_disable(BOARD_LORA_IRQ);
    gpio_sleep_sel_dis(BOARD_LORA_BUSY);
    gpio_sleep_sel_dis(BOARD_LORA_IRQ);
    spi_device_interface_config_t c = { .mode = 0, .clock_speed_hz = BOARD_LORA_SPI_HZ, .spics_io_num = BOARD_LORA_CS, .queue_size = 1 };
    bool ok = spi_bus_add_device(BOARD_SPI_HOST, &c, &dev) == ESP_OK;
    if (ok) gpio_sleep_sel_dis(BOARD_LORA_CS);
    for (int i = 0; ok && i < 3; i++) if ((ok = setup())) break; else ok = i < 2;
    if (!ok) {
        ESP_LOGE(TAG, "no answer, mode %d", dev ? mode() : -1);
        lora_close();
        return false;
    }
    gpio_isr_handler_add(BOARD_LORA_IRQ, isr, NULL);
    gpio_wakeup_enable(BOARD_LORA_IRQ, GPIO_INTR_HIGH_LEVEL);
    receive();
    ESP_LOGI(TAG, "listening on %u kHz, SF%d, BW %u, CR 4/%d, mode %d", (unsigned)(set.hz / 1000), set.sf, set.bw / 10, set.cr, mode());
    return true;
}

void lora_poke(void) { if (owner) xTaskNotifyGive(owner); }

int lora_wait(int ms, lora_packet_t *p)
{
    if (!gpio_get_level(BOARD_LORA_IRQ)) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(ms));
    if (!gpio_get_level(BOARD_LORA_IRQ)) { gpio_intr_enable(BOARD_LORA_IRQ); return 0; }
    int q = irq(), r = 0;
    if (q & (CRC_BAD | HEADER_BAD)) r = -1;
    else if (q & RX_DONE) {
        uint8_t w[2], h[3];
        ask(RX_WHERE, w, 2);
        ask(RX_HOW, h, 3);
        memset(out, 0, sizeof out);
        out[0] = READ_BUF;
        out[1] = w[1];
        if (w[0] && xfer(w[0] + 3)) {
            p->n = w[0];
            p->rssi = -h[0] / 2;
            p->snr = (int8_t)h[1] / 4.f;
            memcpy(p->b, in + 3, p->n);
            r = 1;
        }
    }
    irq_clear(q);
    gpio_intr_enable(BOARD_LORA_IRQ);
    return r;
}

static int until(int mask, int ms)
{
    int64_t end = esp_timer_get_time() + ms * 1000LL;
    int q = 0;
    while (!((q = irq()) & mask) && esp_timer_get_time() < end) vTaskDelay(pdMS_TO_TICKS(5) ? pdMS_TO_TICKS(5) : 1);
    return q;
}

bool lora_busy(void)
{
    int q = irq();
    if (q & (RX_DONE | HEADER_OK)) return true;
    if (q & PREAMBLE_SEEN) {
        irq_clear(PREAMBLE_SEEN);
        vTaskDelay(pdMS_TO_TICKS(set.preamble * symbol_us / 1000 + 60));
        if (irq() & (RX_DONE | HEADER_OK)) return true;
    }
    gpio_intr_disable(BOARD_LORA_IRQ);
    CMD(STANDBY, 0);
    irq_clear(0xFFFF);
    out[0] = CAD;
    xfer(1);
    q = until(CAD_DONE, 200);
    receive();
    ulTaskNotifyTake(pdTRUE, 0);
    return q & CAD_YES;
}

int lora_air_ms(int n)
{
    int bits = 8 * n - 4 * set.sf + 44, per = 4 * (set.sf - 2 * slow), k = bits > 0 ? (bits + per - 1) / per : 0;
    return (int)((set.preamble + 12.25f + k * set.cr) * symbol_us / 1000);
}

bool lora_send(const uint8_t *b, int n)
{
    gpio_intr_disable(BOARD_LORA_IRQ);
    CMD(STANDBY, 0);
    packet(n);
    out[0] = WRITE_BUF;
    out[1] = 0;
    memcpy(out + 2, b, n);
    bool ok = xfer(n + 2);
    irq_clear(0xFFFF);
    int64_t t = esp_timer_get_time();
    if (ok) {
        CMD(SET_TX, 0, 0, 0);
        ok = until(TX_DONE, lora_air_ms(n) + 500) & TX_DONE;
    }
    ESP_LOGI(TAG, "%s %d bytes, %d ms, expected %d", ok ? "sent" : "NOT sent", n, (int)((esp_timer_get_time() - t) / 1000), lora_air_ms(n));
    CMD(STANDBY, 0);
    receive();
    ulTaskNotifyTake(pdTRUE, 0);
    return ok;
}

bool lora_alive(void) { return mode() == 5 && reg_get(0x0741) == (set.sync & 255); }
int lora_noise(void) { uint8_t v; ask(RSSI_NOW, &v, 1); return -v / 2; }
