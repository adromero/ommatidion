#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "host/ble_hs.h"

#include "ancs_types.h"

extern QueueHandle_t g_notif_queue;

void ancs_module_init(void);

void ancs_on_connect(uint16_t conn);
void ancs_on_encrypted(uint16_t conn);
void ancs_on_disconnect(void);
void ancs_on_notify_rx(uint16_t conn, uint16_t attr, struct os_mbuf *om);
void ancs_host_init(void);
void ancs_host_deinit(void);

bool ancs_ready(void);
void ancs_request_action(uint32_t uid, uint8_t action);
