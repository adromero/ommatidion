#include "gps.h"
#include "maps.h"
#include <math.h>
#include <string.h>
#include "axp2101.h"
#include "board.h"
#include "bus.h"
#include "nmea.h"
#include "power.h"
#include "driver/uart.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define PORT UART_NUM_1
#define POINTS 12000
#define STEP_M 8.f

static const char *TAG = "gps";
static const int BAUD[] = { 38400, 9600, 115200 };
static SemaphoreHandle_t lock;
static TaskHandle_t task;
static volatile bool want, looking;
EXT_RAM_BSS_ATTR static nmea_t in;
EXT_RAM_BSS_ATTR static gps_info_t info;
static gps_point_t *points;
static int point_n;
static double last_lat, last_lon;
static int64_t on_at, fix_at, walk_at, step_at;
static bool have_last;

static void take(void) { xSemaphoreTake(lock, portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }
static int since(int64_t t, int64_t now) { return t ? (int)((now - t) / 1000000) : -1; }

float gps_distance(double la, double lo, double lb, double lp)
{
    double r = M_PI / 180, y = (lb - la) * r, x = (lp - lo) * r * cos((la + lb) / 2 * r);
    return (float)(6371000.0 * sqrt(x * x + y * y));
}

static void walk_step(int64_t now)
{
    const gnss_state_t *s = &in.st;
    if (!info.walking || s->hdop <= 0 || s->hdop > 4) return;
    float d = have_last ? gps_distance(last_lat, last_lon, s->lat, s->lon) : 0;
    float need = STEP_M * (s->hdop > 1.5f ? s->hdop / 1.5f : 1), gap = (now - step_at) / 1e6f;
    if (have_last && (d < need || d > 70 * (gap < 1 ? 1 : gap))) return;
    info.walk_m += d;
    last_lat = s->lat;
    last_lon = s->lon;
    step_at = now;
    have_last = true;
    if (points && point_n < POINTS) points[point_n++] = (gps_point_t){ (float)s->lat, (float)s->lon, s->alt_ok ? s->alt_m : NAN, (uint32_t)time(NULL) };
}

static void publish(int64_t now)
{
    const gnss_state_t *s = &in.st;
    take();
    info.seen = true;
    info.fix = s->fix >= 2;
    info.used = s->sats_used;
    info.view = s->nsat;
    memset(info.snr, 0, sizeof info.snr);
    for (int i = 0; i < s->nsat; i++) {
        uint8_t v = s->sat[i].snr;
        for (int k = 0; k < 12 && v; k++) if (v > info.snr[k]) { uint8_t t = info.snr[k]; info.snr[k] = v; v = t; }
    }
    if (info.fix) {
        if (!fix_at) {
            info.first_s = since(on_at, now);
            ESP_LOGI(TAG, "found after %d s with %d satellites", info.first_s, info.used);
        }
        fix_at = now;
        info.lat = s->lat;
        info.lon = s->lon;
        info.alt_m = s->alt_ok ? s->alt_m : NAN;
        info.kmh = s->speed_kmh;
        info.hdop = s->hdop;
        info.course = s->course_deg;
        maps_fix(s->lat, s->lon, s->hdop);
        walk_step(now);
    }
    give();
}

static bool open_port(void)
{
    const uart_config_t c = { .baud_rate = BAUD[0], .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                              .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_XTAL };
    if (axp_rail(AXP_RAIL_GPS, true) != ESP_OK) return false;
    if (uart_driver_install(PORT, 1024, 0, 0, NULL, 0) != ESP_OK) return false;
    uart_param_config(PORT, &c);
    uart_set_pin(PORT, BOARD_GPS_TX, BOARD_GPS_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    gpio_set_pull_mode(BOARD_GPS_RX, GPIO_PULLUP_ONLY);
    gpio_sleep_sel_dis(BOARD_GPS_TX);
    gpio_sleep_sel_dis(BOARD_GPS_RX);
    return true;
}

static void close_port(void)
{
    uart_driver_delete(PORT);
    pin_free(BOARD_GPS_TX);
    pin_free(BOARD_GPS_RX);
    axp_rail(AXP_RAIL_GPS, false);
}

static void listen(void)
{
    static uint8_t b[128];
    int rate = 0;
    uint32_t epoch = 0;
    bool due = false;
    int64_t probe = esp_timer_get_time(), beat = probe;
    nmea_init(&in);
    power_hold_nosleep(true);
    while (want) {
        int n = uart_read_bytes(PORT, b, sizeof b, pdMS_TO_TICKS(200));
        int64_t now = esp_timer_get_time();
        if (n > 0) nmea_feed(&in, b, n);
        if (in.st.epochs != epoch) {
            if (!epoch) ESP_LOGI(TAG, "answers at %d baud", BAUD[rate]);
            epoch = in.st.epochs;
            due = true;
        }
        bool fresh = due && n < (int)sizeof b;
        if (fresh) {
            due = false;
            publish(now);
        }
        if (!epoch && now - probe > 1600000) {
            rate = (rate + 1) % 3;
            uart_set_baudrate(PORT, BAUD[rate]);
            uart_flush_input(PORT);
            probe = now;
        }
        if (now - beat > 30000000) {
            beat = now;
            ESP_LOGI(TAG, "%d in view, %d used, best signal %d, fix %d", info.view, info.used, info.snr[0], in.st.fix);
        }
        if (fresh && !looking) {
            power_hold_nosleep(false);
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(info.walking ? 4000 : 15000));
            power_hold_nosleep(true);
            uart_flush_input(PORT);
        }
    }
    power_hold_nosleep(false);
}

static void run(void *arg)
{
    for (;;) {
        if (!want) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); continue; }
        take();
        bool walking = info.walking;
        memset(&info, 0, sizeof info);
        info.on = true;
        info.walking = walking;
        info.first_s = -1;
        on_at = esp_timer_get_time();
        fix_at = 0;
        give();
        if (open_port()) listen();
        else { ESP_LOGE(TAG, "did not start"); want = false; }
        close_port();
        take();
        info.on = info.fix = info.seen = false;
        give();
        ESP_LOGI(TAG, "off, %u bytes of stack left", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    }
}

void gps_begin(void)
{
    lock = xSemaphoreCreateMutex();
    assert(lock);
    xTaskCreatePinnedToCoreWithCaps(run, "gps", 5120, NULL, 4, &task, 0, MALLOC_CAP_SPIRAM);
    assert(task);
}

void gps_set(bool on) { want = on; xTaskNotifyGive(task); }

void gps_look(bool l)
{
    if (l == looking) return;
    looking = l;
    if (l) xTaskNotifyGive(task);
}

void gps_get(gps_info_t *o)
{
    int64_t now = esp_timer_get_time();
    take();
    *o = info;
    o->on = want;
    o->on_s = since(on_at, now);
    o->fix_age_s = since(fix_at, now);
    if (!want || o->fix_age_s > 20) o->fix = false;
    if (info.walking) o->walk_s = since(walk_at, now);
    give();
}

void gps_walk(bool on)
{
    take();
    if (on && !info.walking) {
        if (!points) points = heap_caps_malloc(POINTS * sizeof *points, MALLOC_CAP_SPIRAM);
        point_n = 0;
        info.walk_m = 0;
        have_last = false;
        walk_at = step_at = esp_timer_get_time();
    }
    if (!on && info.walking) info.walk_s = since(walk_at, esp_timer_get_time());
    info.walking = on;
    give();
    xTaskNotifyGive(task);
}

int gps_points(void) { return point_n; }

bool gps_point(int i, gps_point_t *o)
{
    take();
    bool ok = points && i < point_n;
    if (ok) *o = points[i];
    give();
    return ok;
}
