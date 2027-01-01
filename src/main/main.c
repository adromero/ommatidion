#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_app_desc.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "driver/gpio.h"
#include "hal/usb_serial_jtag_ll.h"
#include "soc/rtc_cntl_reg.h"
#include "ui.h"
#include "board.h"
#include "display.h"
#include "i2c_bus.h"
#include "axp2101.h"
#include "power.h"
#include "haptic.h"
#include "wclock.h"
#include "motion.h"
#include "settings.h"
#include "ble.h"
#include "ancs.h"
#include "notif_store.h"
#include "media.h"
#include "pmode.h"
#include "app_events.h"
#include "diary.h"
#include "net.h"
#include "update.h"
#include "store.h"
#include "run.h"
#include "bus.h"
#include "gps.h"
#include "mesh.h"
#include "maps.h"
#include "link.h"
#include "nfc.h"
static const char *TAG = "main";
static QueueHandle_t q; static bool tapping, swallow, btn, btn_long; static int64_t btn_t, woke; static int64_t restart_at, last_use, buzz_at, buzz_until; static uint32_t call_uid;
extern const uint8_t city[] asm("_binary_city_bin_start");
bool app_post(const app_event_t *e) { return q && xQueueSend(q, e, 0) == pdTRUE; }
bool app_post_from_isr(const app_event_t *e, BaseType_t *hp) { return q && xQueueSendFromISR(q, e, hp) == pdTRUE; }
static int64_t ms(void) { return esp_timer_get_time() / 1000; }
static void buzz(const uint16_t *p) { if (M.set.buzz) power_vibrate(p); }
static const uint16_t B_TICK[] = { 14, 0 };

static uint8_t level(void) { return pmode_brightness((uint8_t)(8 + M.set.light * 247 / 100)); }
static void apply(void)
{
    settings_t *s = settings_get();
    s->brightness = 8 + M.set.light * 247 / 100; s->vibrate = M.set.buzz > 0; s->ble_enabled = M.set.phone_on; s->wrist_wake = M.set.raise; s->dnd = M.set.quiet; s->pmode = M.set.saver ? PMODE_ECO : PMODE_NORMAL; s->tap_wake = M.set.touch > 0; display_tap_mode(M.set.touch);
    if (M.set.buzz) haptic_level(M.set.buzz);
    if (display_is_on()) display_panel_brightness(ui_screen() == S_TORCH ? 255 : level());
}
static void save(void) { nvs_handle_t h; if (nvs_open("face", NVS_READWRITE, &h) == ESP_OK) { nvs_set_blob(h, "set", &M.set, sizeof M.set); nvs_commit(h); nvs_close(h); } }
static void load(void)
{
    M.set = (ui_set_t){ .light = 60, .buzz = 80, .sleep_s = 15, .raise = true, .glass = true, .h24 = true, .phone_on = true, .touch = 1, .taps = true };
    nvs_handle_t h; ui_set_t t = M.set; size_t n = sizeof t;
    if (nvs_open("face", NVS_READONLY, &h) == ESP_OK) { if (nvs_get_blob(h, "set", &t, &n) == ESP_OK && n >= 9 && t.touch < 3 && t.light >= 4 && t.light <= 100 && t.buzz <= 100 && t.sleep_s >= 5) M.set = t; nvs_close(h); }
}

static void keep(const char *name, const void *b, size_t one, int n)
{
    nvs_handle_t h; if (nvs_open("near", NVS_READWRITE, &h) != ESP_OK) return;
    esp_err_t e = n ? nvs_set_blob(h, name, b, one * n) : nvs_erase_key(h, name); if (e == ESP_OK) e = nvs_commit(h); if (e != ESP_OK && n) ESP_LOGE(TAG, "%s not saved: %x", name, e); nvs_close(h);
}
static int kept(const char *name, void *b, size_t one, int most)
{
    nvs_handle_t h; size_t n = one * most; if (nvs_open("near", NVS_READONLY, &h) != ESP_OK) return 0;
    esp_err_t e = nvs_get_blob(h, name, b, &n); nvs_close(h); return e == ESP_OK && n % one == 0 ? (int)(n / one) : 0;
}
static void load_near(void)
{
    ui_tap_n = kept("taps", ui_taps, sizeof *ui_taps, TAPS_MAX); ui_drop_n = kept("drops", ui_drops, sizeof *ui_drops, DROPS_MAX);
    for (int i = 0; i < ui_tap_n; i++) { ui_taps[i].app[16] = ui_taps[i].name[60] = 0; if (ui_taps[i].what >= TA_KINDS || ui_taps[i].n > 10) ui_tap_n = i; }
    for (int i = 0; i < ui_drop_n; i++) ui_drops[i].who[23] = ui_drops[i].text[DROP_TEXT] = 0;
}
static uint32_t place_wait = 60000;
static void look_near(void);
static int two(const char *s) { return s[0] >= '0' && s[0] <= '9' && s[1] >= '0' && s[1] <= '9' ? (s[0] - '0') * 10 + s[1] - '0' : -1; }
static void sync_notes(void)
{
    int k = 0;
    for (int i = 0; i < ns_count() && k < NOTES_MAX; i++) {
        notif_entry_t *e = ns_get(i); if (!e || e->n.category == ANCS_CAT_INCOMING_CALL) continue;
        ui_note_t *n = &M.note[k++]; n->id = e->hash;
        gfx_plain(n->from, sizeof n->from, e->n.title); gfx_plain(n->text, sizeof n->text, e->n.message); gfx_plain(n->app, sizeof n->app, e->n.app_name); gfx_plain(n->yes, sizeof n->yes, e->n.pos_label);
        n->hh = n->mm = -1; if (strlen(e->n.date) >= 13) { n->hh = two(e->n.date + 9); n->mm = two(e->n.date + 11); if (n->mm < 0) n->hh = -1; }
        n->kind = e->n.category == ANCS_CAT_MISSED_CALL || e->n.category == ANCS_CAT_VOICEMAIL ? N_MISSED : e->n.category == ANCS_CAT_EMAIL ? N_MAIL : e->n.category == ANCS_CAT_SCHEDULE ? N_DATE : e->n.category == ANCS_CAT_SOCIAL ? N_TEXT : N_OTHER;
        n->live = e->uid_valid; n->can_clear = e->n.flags & ANCS_FLAG_NEGATIVE; n->can_yes = e->n.flags & ANCS_FLAG_POSITIVE;
    }
    M.notes = k; ui_dirty();
}
static void sync_media(void)
{
    static media_info_t m; media_get(&m); M.media.on = m.available && (m.title[0] || m.player[0]); M.media.playing = m.state == MEDIA_PLAYING;
    gfx_plain(M.media.title, sizeof M.media.title, m.title[0] ? m.title : m.player); gfx_plain(M.media.artist, sizeof M.media.artist, m.artist); M.media.len = m.duration_s; M.media.pos = media_position_s(&m);
    float v = media_volume_target(); M.media.vol = v >= 0 ? v : m.volume;
}
static void sync_net(void)
{
    net_info_t n; net_ap_t a[NET_LIST]; update_info_t u; net_get(&n); update_get(&u); int k = net_list(a, NET_LIST);
    M.net.state = n.state == NET_OFF ? W_OFF : n.state == NET_LOOKING ? W_LOOKING : n.state == NET_IDLE ? W_IDLE : n.state == NET_JOINING ? W_JOINING : W_UP;
    M.net.error = n.error; strlcpy(M.net.id, n.ssid, sizeof M.net.id); M.net.n = k < APS_MAX ? k : APS_MAX;
    for (int i = 0; i < M.net.n; i++) { ui_ap_t *t = &M.net.ap[i]; strlcpy(t->id, a[i].ssid, sizeof t->id); gfx_plain(t->name, sizeof t->name, a[i].ssid); t->bars = a[i].rssi > -58 ? 4 : a[i].rssi > -68 ? 3 : a[i].rssi > -78 ? 2 : 1; t->lock = a[i].lock; t->saved = a[i].saved; }
    M.upd.state = u.state; M.upd.error = u.error; M.upd.percent = u.percent; M.upd.went_back = u.went_back; strlcpy(M.upd.version, u.version, sizeof M.upd.version); ui_dirty();
}
static void sync_gps(void)
{
    gps_info_t g; gps_get(&g); if (g.on != M.gps.on || g.walking != M.gps.walking) ui_dirty();
    M.gps.on = g.on; M.gps.seen = g.seen; M.gps.fix = g.fix; M.gps.walking = g.walking; M.gps.lat = g.lat; M.gps.lon = g.lon; M.gps.alt_m = g.alt_m; M.gps.kmh = g.kmh; M.gps.course = g.course; M.gps.hdop = g.hdop; M.gps.used = g.used; M.gps.view = g.view; M.gps.on_s = g.on_s; memcpy(M.gps.snr, g.snr, sizeof g.snr);
    if (g.on || g.walking) { M.gps.walk_m = g.walk_m; M.gps.walk_s = g.walk_s; } bool map = ui_screen() == S_MAP && display_is_on(); gps_look(display_is_on() && (map || ui_screen() == S_GPS || ui_screen() == S_FIND || ui_screen() == S_DROPTO)); int s = ui_screen(); if (map || s == S_GPS || s == S_FIND || s == S_DROP || s == S_DROPS || s == S_DROPTO) ui_dirty(); maps_tick(map); look_near();
}
static void sync_slow(void)
{
    struct tm t; wclock_local_tm(&t); bool ok = wclock_time_valid(); int st = motion_ok() ? (int)motion_steps_today() : -1, b = power_percent(); if (b < 0) b = 0;
    if (t.tm_min != M.mm || t.tm_hour != M.hh || t.tm_mday != M.day || ok != M.time_ok || b != M.batt || power_charging() != M.charging || power_vbus() != M.usb || (st != M.steps && ui_screen() == S_STEPS)) ui_dirty();
    M.year = t.tm_year + 1900; M.mon = t.tm_mon + 1; M.day = t.tm_mday; M.wday = t.tm_wday; M.hh = t.tm_hour; M.mm = t.tm_min; M.time_ok = ok; M.batt = b; M.charging = power_charging(); M.usb = power_vbus(); M.steps = st;
    sync_gps(); link_sync(); M.up_min = (uint32_t)(esp_timer_get_time() / 60000000); M.heap_kb = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024;
}

static void wake(void)
{
    last_use = ms(); if (display_is_on()) return;
    motion_raise_stop(); power_hold_active(true); wclock_resync(); sync_slow(); sync_media(); ui_dirty(); ui_tick(ms()); display_wake(ui_rows, ui_screen() == S_TORCH ? 255 : level()); swallow = false; last_use = woke = ms();
}
static void sleep_now(void)
{
    if (!display_is_on()) return;
    display_sleep(); power_hold_active(false); int s = ui_screen(); ui_touch_cancel();
    if (s != S_TIMER && s != S_WATCH && s != S_MUSIC && s != S_MAP && s != S_FIND && s != S_TRIP) ui_home();
    motion_raise_arm();
}
static void look_near(void) { static bool in; if (in) return; in = true; if (ui_place_tick(ms(), &place_wait)) { if (!M.set.quiet) buzz(VIB_MESH); wake(); } in = false; }
static void end_call(void) { call_uid = 0; buzz_until = 0; if (ui_screen() == S_CALL) ui_home(); }

void ui_action(int a, int32_t v)
{
    notif_entry_t *e;
    switch (a) {
    case UA_SETTINGS: apply(); save(); if (v == 2) { if (M.set.phone_on) ble_start(); else ble_stop(); } if (v == 1 || v == 3) motion_apply(); break;
    case UA_TICK: buzz(B_TICK); break;
    case UA_NET_SCAN: net_scan(); break;
    case UA_NET_JOIN: net_join(ui_net_id(), ui_net_key()); break;
    case UA_NET_FORGET: net_forget(ui_net_id()); break;
    case UA_UPDATE_CHECK: update_check(); break;
    case UA_UPDATE_GO: update_install(); break;
    case UA_SHOP_LOOK: store_look(); break;
    case UA_SHOP_GET: store_get(ui_items[v].id); break;
    case UA_SHOP_DROP: store_drop(ui_items[v].id); break;
    case UA_APP_OPEN: store_open(ui_items[v].id); break;
    case UA_GPS: if (!v && M.radio.share_min) mesh_share(-1); gps_set(v); sync_gps(); break;
    case UA_WALK: gps_walk(v); sync_gps(); if (!v) { M.gps.saved = 0; store_walk(); gps_set(false); sync_gps(); } break;
    case UA_RADIO: if (v > 1) mesh_net(v - 2); M.set.radio = v > 0; save(); mesh_set(v > 0); mesh_sync(); break;
    case UA_SAY: mesh_say(v, ui_say_text()); break;
    case UA_READ: mesh_seen(v); break;
    case UA_ASK: link_ask(v); break;
    case UA_MAP: maps_key(v); sync_gps(); break;
    case UA_TAPS_SAVE: keep("taps", ui_taps, sizeof *ui_taps, ui_tap_n); break;
    case UA_DROPS_SAVE: keep("drops", ui_drops, sizeof *ui_drops, ui_drop_n); break;
    case UA_NUDGE: buzz(v ? VIB_NOTIF : VIB_SHORT); break;
    case UA_SHARE: if (v >= 0 && !M.gps.on) gps_set(true); mesh_share(v); break;
    case UA_DROP_SEND: mesh_drop(v, ui_drops[0].id, ui_drops[0].lat * 1e-7, ui_drops[0].lon * 1e-7, ui_drops[0].text); break;
    case UA_BUZZ: buzz(VIB_CALL); buzz_at = ms() + 1500; buzz_until = ms() + 60000; break;
    case UA_ALARM_STOP: buzz_until = 0; break;
    case UA_CLEAR: if ((e = ns_find_hash((uint32_t)v))) { if (e->uid_valid && (e->n.flags & ANCS_FLAG_NEGATIVE)) ancs_request_action(e->n.uid, 1); ns_remove_entry(e); } sync_notes(); break;
    case UA_CLEAR_ALL: for (int i = 0; i < ns_count(); i++) if ((e = ns_get(i)) && e->uid_valid && (e->n.flags & ANCS_FLAG_NEGATIVE) && e->n.category != ANCS_CAT_INCOMING_CALL) ancs_request_action(e->n.uid, 1); ns_clear(); sync_notes(); break;
    case UA_YES: case UA_NO: if (call_uid && (uint32_t)v == call_uid) { ancs_request_action(call_uid, a == UA_NO); call_uid = 0; buzz_until = 0; } else if ((e = ns_find_hash((uint32_t)v)) && e->uid_valid) ancs_request_action(e->n.uid, 0); break;
    case UA_MEDIA: media_command((uint8_t)v); break;
    case UA_VOLUME: media_set_volume(v / 100.f); break;
    case UA_PAIR: ble_pairing_mode(); break;
    case UA_FORGET: ble_forget_all(); break;
    case UA_SLEEP: sleep_now(); break;
    case UA_RESTART: display_sleep(); esp_restart(); break;
    case UA_OFF: display_sleep(); vTaskDelay(pdMS_TO_TICKS(100)); axp_power_off(); break;
    }
}
static void notes_in(void)
{
    static ancs_notif_t n; bool any = false;
    while (xQueueReceive(g_notif_queue, &n, 0) == pdTRUE) {
        bool alert = false; notif_entry_t *e = ns_add(&n, &alert); if (!e) continue; any = true;
        if (n.category == ANCS_CAT_INCOMING_CALL) {
            if (n.flags & ANCS_FLAG_PREEXISTING) continue;
            call_uid = M.call_id = n.uid; gfx_plain(M.caller, sizeof M.caller, n.title[0] ? n.title : "UNKNOWN"); M.call_yes = n.flags & ANCS_FLAG_POSITIVE; M.call_no = n.flags & ANCS_FLAG_NEGATIVE; sync_notes(); ui_go(S_CALL); wake(); ui_action(UA_BUZZ, 0); continue;
        }
        if (alert && !M.set.quiet && !(n.flags & ANCS_FLAG_SILENT)) { uint32_t id = e->hash; sync_notes(); buzz(VIB_NOTIF); if (!display_is_on()) { ui_open_note(id); wake(); } }
    }
    if (any) sync_notes();
}
static void IRAM_ATTR btn_isr(void *a) { gpio_intr_disable(BOARD_BOOT_BTN); BaseType_t hp = pdFALSE; app_event_t e = { .type = EV_APP, .a = 1 }; app_post_from_isr(&e, &hp); if (hp) portYIELD_FROM_ISR(); }
static void btn_init(void)
{
    gpio_config_t g = { .pin_bit_mask = 1ULL << BOARD_BOOT_BTN, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_LOW_LEVEL };
    gpio_config(&g); gpio_sleep_sel_dis(BOARD_BOOT_BTN); gpio_isr_handler_add(BOARD_BOOT_BTN, btn_isr, NULL); gpio_wakeup_enable(BOARD_BOOT_BTN, GPIO_INTR_LOW_LEVEL);
}
static void btn_poll(void)
{
    int64_t now = ms(); bool down = !gpio_get_level(BOARD_BOOT_BTN); int s = ui_screen(); bool ring = s == S_CALL || s == S_TIMEUP;
    if (down && !btn_long && now - btn_t > 550) { btn_long = true; if (ring) return; buzz(B_TICK); if (s == S_TORCH && display_is_on()) ui_home(); else ui_go(S_TORCH); wake(); last_use = now; }
    if (down) return;
    btn = false; gpio_intr_enable(BOARD_BOOT_BTN); if (btn_long || now - btn_t < 15) return;
    last_use = now; if (ring) { buzz_until = 0; return; }
    buzz(B_TICK); if (!display_is_on()) { wake(); return; }
    if (s == S_APPS || s == S_TORCH) ui_home(); else ui_go(S_APPS);
}
static void event(const app_event_t *e)
{
    switch (e->type) {
    case EV_AXP_IRQ: { uint32_t m = power_handle_irq();
        if (m & AXP_IRQ_PEK_SHORT) { if (!display_is_on()) wake(); else if (ui_screen() == S_FACE) sleep_now(); else { if (ui_screen() == S_CALL || ui_screen() == S_TIMEUP) buzz_until = 0; ui_home(); last_use = ms(); } }
        if (m & (AXP_IRQ_VBUS_CONNECT | AXP_IRQ_VBUS_REMOVED | AXP_IRQ_CHG_START | AXP_IRQ_CHG_DONE)) { power_update(); sync_slow(); if (m & (AXP_IRQ_VBUS_CONNECT | AXP_IRQ_VBUS_REMOVED)) { buzz(VIB_SHORT); wake(); } } break; }
    case EV_NOTIF: notes_in(); break;
    case EV_NOTIF_REMOVED: if ((uint32_t)e->a == call_uid || (uint32_t)e->a == M.call_id) end_call(); ns_remove_uid((uint32_t)e->a); sync_notes(); break;
    case EV_BLE_STATE: M.phone = e->a == BLE_ST_OFF ? P_OFF : e->a == BLE_ST_READY ? P_READY : e->a == BLE_ST_ADVERTISING ? P_WAIT : P_JOINING; if (e->a <= BLE_ST_ADVERTISING) { ns_invalidate_uids(); M.media.on = false; if (call_uid) end_call(); } sync_notes(); break;
    case EV_PASSKEY: M.passkey = (uint32_t)e->a; ui_go(S_PASSKEY); wake(); ui_dirty(); break;
    case EV_PAIRING_DONE: if (ui_screen() == S_PASSKEY) ui_go(S_PHONE); ui_dirty(); break;
    case EV_TIME_SYNC: { int32_t off = e->a != INT32_MIN ? e->a : wclock_tz_offset_min(); wclock_set_tz_offset_min(off); wclock_set_utc((time_t)(e->t - (int64_t)off * 60)); sync_slow(); ui_dirty(); break; }
    case EV_MEDIA: sync_media(); ui_dirty(); break;
    case EV_WIFI: sync_net(); break;
    case EV_SD: if (e->a == 2) { buzz(VIB_NOTIF); break; } if (e->a == 1) store_opened(); store_sync(); break;
    case EV_MAP: if (ui_screen() == S_MAP && display_is_on()) sync_gps(); break;
    case EV_LINK: link_work(); link_sync(); ui_dirty(); break;
    case EV_MESH_ALERT: mesh_sync(); if (e->a == 2) { if (mesh_news()) { if (!M.set.quiet) buzz(VIB_CALL); wake(); } } else if (e->a && !M.set.quiet) buzz(VIB_MESH); link_radio(); break;
    case EV_TAP: { tag_t t; if (!e->a) { M.tap_bad = nfc_broken(); ui_dirty(); break; } M.tap_bad = false; if (nfc_got(&t) && display_is_on()) { last_use = ms(); ui_tapped(t.uid, t.n, t.passing); } break; }
    case EV_OTA: { update_info_t u; update_get(&u); sync_net(); if (u.state == UPD_READY && !restart_at) { restart_at = ms() + 1500; wake(); } last_use = ms(); break; }
    case EV_APP: if (e->a == 1 && !btn) { btn = true; btn_long = false; btn_t = ms(); } break;
    case EV_TOUCH_INT: if (display_tap_begin()) tapping = true; break;
    case EV_MOTION: if (motion_on_irq() && !display_is_on() && !motion_raise_watching()) motion_raise_poll(); break;
    default: break;
    }
}
static void app(void *arg)
{
    ui_tick(ms()); wake();
    int64_t slow = 0, frames_t = 0; int frames = 0, draw = 0; bool turbo = true, d = false, settled = false;
    for (;;) {
        int64_t now = ms(); uint32_t wait = 60000;
        if (display_is_on()) {
            display_touch_t t; while (display_touch_next(&t)) {
                last_use = now;
                if (t.down && !d && t.ms - woke < 60) swallow = true;
                if (!swallow) ui_touch_at((uint64_t)t.ms, t.down, t.x, t.y); d = t.down; if (!d) swallow = false;
            }
            if (ui_screen() == S_MUSIC && M.media.playing) { static media_info_t m; media_get(&m); M.media.pos = media_position_s(&m); }
            static int scr = -1; if (ui_screen() != scr) { if (ui_screen() == S_TORCH || scr == S_TORCH) display_panel_brightness(ui_screen() == S_TORCH ? 255 : level()); scr = ui_screen(); ble_set_ui_fast(scr == S_MUSIC); if (scr == S_MAP) { if (!M.gps.on) gps_set(true); sync_gps(); } }
            bool pic = ui_tick(now); int dt = (int)(ms() - now); if (dt > draw) draw = dt; if (pic) { display_send(ui_rows, !ui_moving()); if (ui_moving()) { if (!frames++) frames_t = now; } }
            if (!ui_moving() && frames) { if (frames > 4 && now > frames_t) { M.fps = (int)(frames * 1000 / (now - frames_t)); ESP_LOGI(TAG, "swipe: %d pictures a second, slowest drawing %d ms", M.fps, draw); } frames = 0; draw = 0; }
            bool busy = d || ui_moving() || now - last_use < 6000; if (busy != turbo) { power_hold_active(busy); turbo = busy; }
            int s = ui_screen(); int64_t lim = s == S_MAP && maps_moving() ? INT32_MAX : s == S_TORCH || s == S_TEST || s == S_MAP ? 180000 : ui_stay_on() ? 60000 : (M.set.saver && M.set.sleep_s > 8 ? 8 : M.set.sleep_s) * 1000;
            if (now - last_use > lim) { sleep_now(); turbo = false; continue; }
            if (update_busy() && ui_screen() == S_UPDATE) last_use = now;
            wait = pic && ui_moving() ? 0 : d || ui_moving() || btn || ui_preparing() ? 1 : 25;
        } else {
            turbo = true; d = false;
            int64_t dl = ui_deadline(); if (dl >= 0) { if (dl <= now) { ui_tick(now); wake(); } else if (dl - now < wait) wait = (uint32_t)(dl - now); }
            if (tapping || btn) wait = 10; else if (motion_raise_watching() && wait > motion_raise_ms()) wait = motion_raise_ms();
        }
        if (buzz_until) { if (now > buzz_until || (ui_screen() != S_CALL && ui_screen() != S_TIMEUP)) buzz_until = 0; else if (now >= buzz_at) { buzz(VIB_CALL); buzz_at = now + 1800; } if (wait > 200 && buzz_until) wait = 200; }
        if (!settled && wait > 1000) wait = 1000; if (!display_is_on() && wait > place_wait) wait = place_wait;
        TickType_t tk = pdMS_TO_TICKS(wait); app_event_t e; if (xQueueReceive(q, &e, tk || !wait ? tk : 1) == pdTRUE) { int k = 0; do { event(&e); } while (++k < 8 && xQueueReceive(q, &e, 0) == pdTRUE); }
        diary_tick(ms());
        if (ui_app_open() && run_data_changed()) store_save(run_data());
        { static bool tags; bool w = display_is_on() && ui_wants_tap(); if (w != tags && !ui_moving()) { tags = w; nfc_look(w); } }
        if (btn) btn_poll();
        if (!display_is_on() && motion_raise_watching() && motion_raise_poll()) wake();
        { static bool resting; if (display_is_on()) resting = false; else { if (motion_rest_due() && !power_vbus() && !tapping) motion_rest(true); else if (power_vbus()) motion_rest(false); bool r = motion_resting(); if (r != resting) { resting = r; if (pmode_tap_wake()) display_touch_rest(r); } } }
        if (tapping) { int r = display_tap_poll(); if (r) tapping = false; if (r == 1) wake(); }
        { static int net; int w = display_is_on() ? ui_wants_net() : 0; if (w == 2 && ui_screen() != S_UPDATE && link_ready()) w = 0; if (w != net) { net = w; net_hold(NET_FOR_SCREEN, w == 1); net_hold(NET_FOR_SOON, w == 2); } }
        if (!settled && ms() > 12000) { settled = true; update_healthy(); }
        if (restart_at && ms() > restart_at) esp_restart();
        now = ms(); if (display_is_on()) { static int64_t c; if (now - c > 1000) { c = now; sync_slow(); } }
        if (!display_is_on() && place_wait < 60000) { static int64_t c; if (now - c >= place_wait) { c = now; sync_gps(); } }
        if (now - slow > (display_is_on() ? 10000 : 60000)) { slow = now; power_update(); motion_tick(); sync_gps(); link_sync(); wclock_resync(); ble_set_battery((uint8_t)power_percent()); }
    }
}
void app_main(void)
{
    if (REG_GET_BIT(RTC_CNTL_USB_CONF_REG, RTC_CNTL_SW_USB_PHY_SEL)) {
        REG_CLR_BIT(RTC_CNTL_USB_CONF_REG, RTC_CNTL_IO_MUX_RESET_DISABLE | RTC_CNTL_USB_RESET_DISABLE);
        usb_serial_jtag_ll_phy_enable_pad(false); usb_serial_jtag_ll_phy_enable_external(false); vTaskDelay(pdMS_TO_TICKS(50)); usb_serial_jtag_ll_phy_enable_pad(true);
    }
    esp_err_t e = nvs_flash_init(); if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { ESP_ERROR_CHECK(nvs_flash_erase()); e = nvs_flash_init(); } ESP_ERROR_CHECK(e);
    settings_load(); load(); M.goal = 10000; M.steps = -1; strlcpy(M.version, esp_app_get_description()->version, sizeof M.version); apply();
    q = xQueueCreate(24, sizeof(app_event_t)); assert(q);
    update_boot(); ble_diag_boot(); ESP_ERROR_CHECK(i2c_bus_init()); ESP_ERROR_CHECK(power_init()); if (wclock_init() != ESP_OK) ESP_LOGE(TAG, "clock chip missing");
    if (M.set.buzz) haptic_level(M.set.buzz);
    ancs_module_init(); ESP_ERROR_CHECK(display_init());
    size_t n = SW * SH * 2; uint16_t *p[6]; int k = 0; while (k < 6 && (p[k] = heap_caps_aligned_alloc(64, n, MALLOC_CAP_SPIRAM))) k++; assert(k >= 2); ui_city = (const uint16_t *)city; ui_both = display_both; ui_init(p, k, display_scratch(0), display_scratch(1)); btn_init(); bus_begin(); gps_begin(); mesh_begin(); maps_begin(); link_begin(); store_begin(); load_near(); diary_begin(); nfc_begin();
    power_update(); sync_slow(); if (M.set.phone_on) ble_start(); if (M.set.radio) mesh_set(true);
    ESP_LOGI(TAG, "ready, %u KB internal memory free", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    xTaskCreatePinnedToCore(app, "app", 10240, NULL, 5, NULL, 1);
}
