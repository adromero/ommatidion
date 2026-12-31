#include "motion.h"
#include "raise.h"
#include <string.h>
#include <time.h>
#include "bhy2.h"
#include "bhy2_parse.h"
#include "board.h"
#include "i2c_bus.h"
#include "axp2101.h"
#include "settings.h"
#include "pmode.h"
#include "wclock.h"
#include "app_events.h"
#include "ble.h"
#include "nvs.h"
#include "esp_log.h"
#include "esp_attr.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_sleep.h"
#include "esp_rom_sys.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "motion";

extern const uint8_t bhi_fw_start[] asm("_binary_BHI260AP_fw_start");
extern const uint8_t bhi_fw_end[]   asm("_binary_BHI260AP_fw_end");

#define SAVE_PERIOD_US (15LL * 60 * 1000000)
#define READ_CACHE_US  (2LL * 1000000)
#define I2C_FAST_HZ    1000000
#define RW_LEN         240
#define REST_AFTER_MS  600000
#define REST_HZ        3.0f
#define REST_POLL_MS   1000

static i2c_master_dev_handle_t s_i2c;
static struct bhy2_dev s_dev;
static bool s_booted;
static bool s_steps, s_wrist;
static bool s_isr;
static volatile bool s_gesture_seen, s_moved;
static const uint8_t HINTS[] = { BHY2_SENSOR_ID_WRIST_TILT_GESTURE, BHY2_SENSOR_ID_WAKE_GESTURE, BHY2_SENSOR_ID_GLANCE_GESTURE };
static bool s_hint[sizeof HINTS], s_any;
static raise_t s_raise; static bool s_dark, s_watch, s_hinted; static int64_t s_w0, s_wlast, s_wmove; static int s_wn;
static bool s_rest; static float s_rx, s_ry, s_rz;
EXT_RAM_BSS_ATTR static uint8_t s_fifo[2048];

static uint32_t s_day;
static uint32_t s_base;
static uint32_t s_hist[MOTION_HIST_DAYS];
static uint32_t s_saved = UINT32_MAX;
static int64_t  s_save_us;
static uint32_t s_cache; static int64_t s_cache_us = -1;
static uint32_t s_sensor;
static bool s_zero_pending;
static uint32_t s_sensor_zero;

static bool s_raw;
static struct bhy2_data_xyz s_acc;
static bool s_acc_new;

static int8_t bus_read(uint8_t reg, uint8_t *d, uint32_t len, void *p)
{
    return i2c_master_transmit_receive(s_i2c, &reg, 1, d, len, 200) == ESP_OK ? 0 : -1;
}

static int8_t bus_write(uint8_t reg, const uint8_t *d, uint32_t len, void *p)
{
    i2c_master_transmit_multi_buffer_info_t b[2] = {
        { .write_buffer = &reg, .buffer_size = 1 },
        { .write_buffer = (uint8_t *)d, .buffer_size = len },
    };
    return i2c_master_multi_buffer_transmit(s_i2c, b, 2, 200) == ESP_OK ? 0 : -1;
}

static void bus_delay(uint32_t us, void *p)
{
    if (us >= 1000) vTaskDelay(pdMS_TO_TICKS((us + 999) / 1000));
    else esp_rom_delay_us(us);
}

static uint32_t today_key(void)
{
    if (!wclock_time_valid()) return 0;
    struct tm t;
    wclock_local_tm(&t);
    return (uint32_t)((t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday);
}

static void load(void)
{
    nvs_handle_t h;
    if (nvs_open("motion", NVS_READONLY, &h) != ESP_OK) return;
    nvs_get_u32(h, "day", &s_day);
    nvs_get_u32(h, "today", &s_base);
    if (s_base > 200000u) {
        ESP_LOGW(TAG, "today's total makes no sense (%lu), set to zero", (unsigned long)s_base);
        s_base = 0;
    }
    size_t n = sizeof s_hist;
    nvs_get_blob(h, "hist", s_hist, &n);
    nvs_close(h);
    s_saved = s_base;
}

static int s_bad;
static void fifo_poll(void)
{
    if (!s_booted) return;
    int8_t e = bhy2_get_and_process_fifo(s_fifo, sizeof s_fifo, &s_dev);
    if (!e) { s_bad = 0; return; }
    if (++s_bad == 1 || s_bad % 100 == 0) ESP_LOGW(TAG, "sensor read failed (%d), %d in a row", e, s_bad);
}

static uint32_t sensor_steps(void)
{
    if (!s_steps) return 0;
    fifo_poll();
    return s_sensor >= s_sensor_zero ? s_sensor - s_sensor_zero : 0;
}

static void sensor_zero(void)
{
    fifo_poll();
    s_sensor_zero = s_sensor;
    s_zero_pending = s_sensor == 0;
}

static void save(void)
{
    uint32_t total = s_base + sensor_steps();
    nvs_handle_t h;
    if (nvs_open("motion", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u32(h, "day", s_day);
    nvs_set_u32(h, "today", total);
    nvs_set_blob(h, "hist", s_hist, sizeof s_hist);
    nvs_commit(h);
    nvs_close(h);
    s_saved = total;
    s_save_us = esp_timer_get_time();
}

static void shutdown_save(void)
{
    if (s_steps && s_base + sensor_steps() != s_saved) save();
}

static void rollover(uint32_t today)
{
    if (s_day == today) return;
    if (s_day == 0) { s_day = today; return; }
    uint32_t total = s_base + sensor_steps();
    struct tm a = { .tm_year = (int)(s_day / 10000) - 1900, .tm_mon = (int)(s_day / 100 % 100) - 1,
                    .tm_mday = (int)(s_day % 100), .tm_hour = 12 };
    struct tm b = { .tm_year = (int)(today / 10000) - 1900, .tm_mon = (int)(today / 100 % 100) - 1,
                    .tm_mday = (int)(today % 100), .tm_hour = 12 };
    long days = (long)((mktime(&b) - mktime(&a)) / 86400);
    if (days < 1) days = 1;
    for (int k = 0; k < days && k < MOTION_HIST_DAYS; k++) {
        memmove(&s_hist[1], &s_hist[0], (MOTION_HIST_DAYS - 1) * sizeof s_hist[0]);
        s_hist[0] = k == 0 ? total : 0;
    }
    if (days >= MOTION_HIST_DAYS + 1) memset(s_hist, 0, sizeof s_hist);
    if (s_steps) sensor_zero();
    s_base = 0;
    s_day = today;
    s_cache_us = -1;
    save();
    ESP_LOGI(TAG, "new day %lu (yesterday %lu steps)", (unsigned long)today, (unsigned long)s_hist[0]);
}

static void IRAM_ATTR bhi_isr(void *arg)
{
    gpio_intr_disable(BOARD_SENSOR_INT);
    BaseType_t hp = pdFALSE;
    app_event_t ev = { .type = EV_MOTION };
    app_post_from_isr(&ev, &hp);
    if (hp) portYIELD_FROM_ISR();
}

#define STEP_JUMP_MAX 20000u

static void on_steps(const struct bhy2_fifo_parse_data_info *info, void *ref)
{
    if (info->data_size < 5) return;
    uint32_t v = BHY2_LE2U32(info->data_ptr);
    if (s_zero_pending) {

        s_sensor = s_sensor_zero = v;
        s_zero_pending = false;
        return;
    }
    if (v < s_sensor) {
        s_base += s_sensor - s_sensor_zero;
        s_sensor_zero = 0;
    } else if (v - s_sensor > STEP_JUMP_MAX) {
        ESP_LOGW(TAG, "step counter makes no sense (%lu -> %lu), ignored",
                 (unsigned long)s_sensor, (unsigned long)v);
        return;
    }
    s_sensor = v;
}

static void on_gesture(const struct bhy2_fifo_parse_data_info *info, void *ref) { s_gesture_seen = true; }
static void on_moved(const struct bhy2_fifo_parse_data_info *info, void *ref) { s_moved = true; }

static void on_acc(const struct bhy2_fifo_parse_data_info *info, void *ref)
{
    if (info->data_size >= 7) { bhy2_parse_xyz(info->data_ptr, &s_acc); s_acc_new = true; }
}

static void isr_setup(bool on)
{
    if (on && !s_isr) {
        gpio_config_t io = { .pin_bit_mask = 1ULL << BOARD_SENSOR_INT, .mode = GPIO_MODE_INPUT,
                             .pull_down_en = GPIO_PULLDOWN_ENABLE, .intr_type = GPIO_INTR_HIGH_LEVEL };
        gpio_config(&io);
        gpio_isr_handler_add(BOARD_SENSOR_INT, bhi_isr, NULL);
        gpio_wakeup_enable(BOARD_SENSOR_INT, GPIO_INTR_HIGH_LEVEL);
        s_isr = true;
    } else if (!on && s_isr) {
        gpio_wakeup_disable(BOARD_SENSOR_INT);
        gpio_isr_handler_remove(BOARD_SENSOR_INT);
        gpio_intr_disable(BOARD_SENSOR_INT);
        gpio_reset_pin(BOARD_SENSOR_INT);
        gpio_set_direction(BOARD_SENSOR_INT, GPIO_MODE_DISABLE);
        s_isr = false;
    }
}

static void power_off(void)
{
    isr_setup(false);
    if (s_i2c) { i2c_master_bus_rm_device(s_i2c); s_i2c = NULL; }
    axp_rail(AXP_RAIL_SENSOR, false);
    s_booted = false;
    s_steps = s_wrist = false;
}

static bool boot(uint32_t load_hz)
{
    int64_t t0 = esp_timer_get_time();
    axp_rail(AXP_RAIL_SENSOR, true);
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!s_i2c && i2c_bus_add(BOARD_BHI260_ADDR, load_hz, &s_i2c) != ESP_OK) {
        s_i2c = NULL;
        ESP_LOGE(TAG, "BHI260AP missing");
        return false;
    }
    int8_t r = bhy2_init(BHY2_I2C_INTERFACE, bus_read, bus_write, bus_delay, RW_LEN, NULL, &s_dev);
    if (r == BHY2_OK) r = bhy2_soft_reset(&s_dev);
    uint8_t id = 0, st = 0;
    if (r == BHY2_OK) r = bhy2_get_product_id(&id, &s_dev);
    if (r != BHY2_OK || id != BHY2_PRODUCT_ID) {
        ESP_LOGE(TAG, "BHI260AP : id 0x%02x (err %d)", id, r);
        return false;
    }

    bhy2_set_host_interrupt_ctrl(BHY2_ICTL_DISABLE_STATUS_FIFO | BHY2_ICTL_DISABLE_DEBUG |
                                 BHY2_ICTL_DISABLE_FIFO_NW, &s_dev);
    bhy2_set_host_intf_ctrl(0, &s_dev);
    bhy2_get_boot_status(&st, &s_dev);
    if (!(st & BHY2_BST_HOST_INTERFACE_READY)) { ESP_LOGE(TAG, "host interface not ready"); return false; }
    r = bhy2_upload_firmware_to_ram(bhi_fw_start, (uint32_t)(bhi_fw_end - bhi_fw_start), &s_dev);
    if (r == BHY2_OK) r = bhy2_boot_from_ram(&s_dev);
    uint16_t kv = 0;
    if (r == BHY2_OK) r = bhy2_get_kernel_version(&kv, &s_dev);
    if (r != BHY2_OK || kv == 0) {
        ESP_LOGE(TAG, "BHI260AP firmware did not start (err %d)", r);
        ble_diag("BHI fw e%d", r);
        return false;
    }

    i2c_master_bus_rm_device(s_i2c); s_i2c = NULL;
    if (i2c_bus_add(BOARD_BHI260_ADDR, BOARD_I2C_HZ, &s_i2c) != ESP_OK) { s_i2c = NULL; ESP_LOGE(TAG, "sensor lost after loading"); return false; }
    bhy2_update_virtual_sensor_list(&s_dev);

    struct bhy2_orient_matrix m = { .c = { -1, 0, 0, 0, -1, 0, 0, 0, 1 } };
    bhy2_set_orientation_matrix(BHY2_PHYS_SENSOR_ID_ACCELEROMETER, m, &s_dev);
    bhy2_set_orientation_matrix(BHY2_PHYS_SENSOR_ID_GYROSCOPE, m, &s_dev);

    for (size_t i = 0; i < sizeof HINTS; i++)
        if ((s_hint[i] = bhy2_is_sensor_available(HINTS[i], &s_dev))) bhy2_register_fifo_parse_callback(HINTS[i], on_gesture, NULL, &s_dev);
    if ((s_any = bhy2_is_sensor_available(BHY2_SENSOR_ID_ANY_MOTION_LP_WU, &s_dev))) bhy2_register_fifo_parse_callback(BHY2_SENSOR_ID_ANY_MOTION_LP_WU, on_moved, NULL, &s_dev);
    bhy2_register_fifo_parse_callback(BHY2_SENSOR_ID_STC, on_steps, NULL, &s_dev);
    bhy2_register_fifo_parse_callback(BHY2_SENSOR_ID_ACC, on_acc, NULL, &s_dev);
    bhy2_get_and_process_fifo(s_fifo, sizeof s_fifo, &s_dev);
    s_sensor = s_sensor_zero = 0;
    ESP_LOGI(TAG, "BHI260AP ready in %d ms (kernel %u) gestures %d%d%d, any motion %d",
             (int)((esp_timer_get_time() - t0) / 1000), kv, s_hint[0], s_hint[1], s_hint[2], s_any);
    return true;
}

void motion_apply(void)
{
    settings_t *st = settings_get();
    bool steps = st->step_count, wrist = pmode_wrist_wake();

    if (s_steps && !steps) {
        s_base += sensor_steps();
        save();
    }
    if (!steps && !wrist && !s_raw) {
        if (s_booted || s_i2c) ESP_LOGI(TAG, "BHI260AP off");
        power_off();
        return;
    }
    if (!s_booted) {

        static bool again;
        for (int k = 0; k < 4 && !s_booted; k++) {
            if (k) { ESP_LOGW(TAG, "sensor start failed, try %d", k + 1); power_off(); vTaskDelay(pdMS_TO_TICKS(100)); }
            s_booted = boot(again ? BOARD_I2C_HZ : I2C_FAST_HZ); again = true;
        }
        if (!s_booted) { power_off(); return; }
    }
    if (steps && !s_steps) sensor_zero();
    bhy2_set_virt_sensor_cfg(BHY2_SENSOR_ID_STC, steps ? 1.0f : 0.0f, 0, &s_dev);
    s_steps = steps;
    s_wrist = wrist; if (!wrist) motion_raise_stop();
    s_cache_us = -1;
    s_gesture_seen = false;
    fifo_poll();
    isr_setup(s_wrist);
    if (s_wrist && s_dark) gpio_intr_enable(BOARD_SENSOR_INT); else if (s_isr) gpio_intr_disable(BOARD_SENSOR_INT);
    ESP_LOGI(TAG, "steps %s, wrist %s", steps ? "yes" : "no", s_wrist ? "yes" : "no");
}

esp_err_t motion_init(void)
{
    load();
    esp_register_shutdown_handler(shutdown_save);
    motion_apply();
    return (settings_get()->step_count || settings_get()->wrist_wake) && !s_booted ? ESP_FAIL : ESP_OK;
}

bool motion_on_irq(void)
{
    s_gesture_seen = s_moved = false;
    fifo_poll();
    if (s_isr && s_dark && !s_bad) gpio_intr_enable(BOARD_SENSOR_INT);
    return s_wrist && (s_gesture_seen || s_moved);
}

static void triggers(bool on)
{
    for (size_t i = 0; i < sizeof HINTS; i++) if (s_hint[i]) bhy2_set_virt_sensor_cfg(HINTS[i], on ? 1.0f : 0.0f, 0, &s_dev);
    if (s_any) { bhy2_set_virt_sensor_cfg(BHY2_SENSOR_ID_ANY_MOTION_LP_WU, 0.0f, 0, &s_dev); if (on) bhy2_set_virt_sensor_cfg(BHY2_SENSOR_ID_ANY_MOTION_LP_WU, 25.0f, 0, &s_dev); }
}
static void watch(bool on)
{
    if (on == s_watch) return;
    s_watch = on;
    if (on) { s_w0 = s_wmove = s_wlast = esp_timer_get_time(); s_wn = 0; s_acc_new = false; s_raise.prev = false; s_raise.still = 0; }
    bhy2_set_virt_sensor_cfg(BHY2_SENSOR_ID_ACC, on ? 50.0f : 0.0f, 0, &s_dev);
}
static void rest(bool on)
{
    if (on == s_rest) return;
    s_rest = on;
    triggers(!on);
    s_acc_new = false;
    s_raise.prev = false;
    s_raise.still = 0;
    s_rx = s_ry = s_rz = 0;
    bhy2_set_virt_sensor_cfg(BHY2_SENSOR_ID_ACC, on ? REST_HZ : 50.0f, 0, &s_dev);
    if (!on) s_wmove = s_wlast = esp_timer_get_time();
    ESP_LOGI(TAG, "%s", on ? "lying still, resting" : "moved, watching again");
}
static bool rest_moved(void)
{
    fifo_poll();
    if (s_bad) return s_bad == 1;
    if (!s_acc_new) return false;
    s_acc_new = false;
    float x = s_acc.x / 4096.f, y = s_acc.y / 4096.f, z = s_acc.z / 4096.f;
    if (s_rx == 0 && s_ry == 0 && s_rz == 0) { s_rx = x; s_ry = y; s_rz = z; return false; }
    x -= s_rx; y -= s_ry; z -= s_rz;
    return x * x + y * y + z * z > .06f * .06f;
}
void motion_rest(bool on) { if (s_dark && s_watch) rest(on); }
bool motion_resting(void) { return s_rest; }
bool motion_rest_due(void) { return s_dark && s_watch && !s_rest && motion_still_ms() > REST_AFTER_MS; }
void motion_raise_arm(void)
{
    if (!s_booted || !s_wrist || s_dark) return;
    s_dark = true; s_hinted = false; memset(&s_raise, 0, sizeof s_raise); triggers(true); watch(true); if (s_isr) gpio_intr_enable(BOARD_SENSOR_INT);
}
void motion_raise_stop(void)
{
    if (!s_dark) return;
    s_dark = false; s_rest = false; if (s_isr) gpio_intr_disable(BOARD_SENSOR_INT);
    watch(false); triggers(false);
}
int64_t motion_still_ms(void) { return s_dark && s_watch ? (esp_timer_get_time() - s_wmove) / 1000 : 0; }
bool motion_raise_watching(void) { return s_dark && s_watch; }
uint32_t motion_raise_ms(void) { return s_rest ? REST_POLL_MS : s_any || esp_timer_get_time() - s_wmove < 700000 ? 40 : 250; }
bool motion_raise_poll(void)
{
    if (!s_dark) return false;
    if (s_rest) { if (rest_moved()) rest(false); return false; }
    int64_t now = esp_timer_get_time();
    if (!s_watch) { s_hinted = s_gesture_seen; watch(true); return false; }
    s_gesture_seen = false; fifo_poll(); if (s_gesture_seen) s_hinted = true;
    if (s_acc_new) {
        s_acc_new = false; int dt = (int)((now - s_wlast) / 1000); s_wlast = now; s_wn++;
        bool up = raise_step(&s_raise, s_acc.x / 4, s_acc.y / 4, s_acc.z / 4, dt, s_hinted);
        if (!s_raise.still) s_wmove = now;
        if (up) { ESP_LOGI(TAG, "raise: wake after %d ms, %d readings, z %d%s", (int)((now - s_w0) / 1000), s_wn, s_acc.z / 4, s_hinted ? ", gesture" : ""); return true; }
    }
    if (s_any && now - s_wmove > 700000) {
        ESP_LOGI(TAG, "raise: no, %d ms, %d readings, z %d", (int)((now - s_w0) / 1000), s_wn, s_acc.z / 4);
        watch(false); s_hinted = false; triggers(true);
    }
    return false;
}

typedef struct { int samples, gap_ms, zmin, zmax, still; } conf_t;
static const conf_t CONF[2] = {
    { 3, 220, 785, 1000, 150 },
    { 2, 250, 640, 2048, 260 },
};

static int iabs(int v) { return v < 0 ? -v : v; }

bool motion_wrist_confirm(int sens)
{
    if (sens >= 2 || !s_booted) return true;
    const conf_t *c = &CONF[sens < 0 ? 0 : sens];
    if (!motion_accel_begin()) return true;
    vTaskDelay(pdMS_TO_TICKS(40));
    bool ok = true;
    int16_t px = 0, py = 0, pz = 0;
    for (int i = 0; i < c->samples && ok; i++) {
        if (i) vTaskDelay(pdMS_TO_TICKS(c->gap_ms));
        int16_t x, y, z;
        if (!motion_accel_read(&x, &y, &z)) break;
        int az = iabs(z);
        ok = az >= c->zmin && az <= c->zmax;
        if (ok && i && (iabs(x - px) > c->still || iabs(y - py) > c->still || iabs(z - pz) > c->still)) ok = false;
        ESP_LOGI(TAG, "gesture %s (x %d y %d z %d, sample %d)", ok ? "accepted" : "refused", x, y, z, i);
        px = x; py = y; pz = z;
    }
    motion_accel_end();
    return ok;
}

void motion_tick(void)
{
    if (!s_booted) return;
    uint32_t today = today_key();
    if (s_steps && today) rollover(today);
    if (s_steps && esp_timer_get_time() - s_save_us >= SAVE_PERIOD_US) {
        if (s_base + sensor_steps() != s_saved) save();
        else s_save_us = esp_timer_get_time();
    }
}

bool motion_ok(void) { return s_booted; }
bool motion_steps_on(void) { return s_steps; }

uint32_t motion_steps_today(void)
{
    int64_t now = esp_timer_get_time();
    if (s_cache_us >= 0 && now - s_cache_us < READ_CACHE_US) return s_cache;
    uint32_t today = today_key();
    if (s_steps && today) rollover(today);
    s_cache = s_base + sensor_steps();
    s_cache_us = now;
    return s_cache;
}

void motion_history(uint32_t h[MOTION_HIST_DAYS])
{
    uint32_t today = today_key();
    if (s_steps && today) rollover(today);
    memcpy(h, s_hist, sizeof s_hist);
}

bool motion_accel_begin(void)
{
    if (s_raw) return true;
    s_raw = true;
    if (!s_booted) motion_apply();
    if (!s_booted) { s_raw = false; return false; }
    s_acc_new = false;
    bhy2_set_virt_sensor_cfg(BHY2_SENSOR_ID_ACC, 100.0f, 0, &s_dev);
    return true;
}

bool motion_accel_read(int16_t *x, int16_t *y, int16_t *z)
{
    if (!s_raw || !s_booted) return false;
    fifo_poll();
    if (!s_acc_new) return false;
    *x = s_acc.x / 4;
    *y = s_acc.y / 4;
    *z = s_acc.z / 4;
    return true;
}

void motion_accel_end(void)
{
    if (!s_raw) return;
    s_raw = false;
    if (s_booted) bhy2_set_virt_sensor_cfg(BHY2_SENSOR_ID_ACC, 0.0f, 0, &s_dev);
    motion_apply();
}
