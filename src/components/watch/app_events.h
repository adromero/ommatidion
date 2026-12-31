#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"

typedef enum {
    EV_AXP_IRQ = 1,
    EV_NOTIF,
    EV_NOTIF_REMOVED,
    EV_BLE_STATE,
    EV_PASSKEY,
    EV_PAIRING_DONE,
    EV_TIME_SYNC,
    EV_TOUCH_INT,
    EV_MEDIA,
    EV_OTA,
    EV_APP,
    EV_MOTION,
    EV_WIFI,
    EV_CALL,
    EV_MESH_ALERT,
    EV_SD,
    EV_LINK,
    EV_MAP,
    EV_TAP,
    EV_COUNT,
} app_ev_type_t;

typedef struct {
    app_ev_type_t type;
    int32_t a;
    int64_t t;
} app_event_t;

extern uint32_t g_wake_cnt[EV_COUNT];

bool app_post(const app_event_t *ev);
bool app_post_from_isr(const app_event_t *ev, BaseType_t *hp_woken);

bool app_call(void (*fn)(void *), void *arg, int timeout_ms);

static inline bool app_post_simple(app_ev_type_t type, int32_t a)
{
    app_event_t ev = { .type = type, .a = a, .t = 0 };
    return app_post(&ev);
}
