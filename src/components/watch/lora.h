#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "radio.h"
typedef struct { int n, rssi; float snr; uint8_t b[256]; } lora_packet_t;
bool lora_open(const radio_setup_t *s);
void lora_close(void);
int  lora_wait(int ms, lora_packet_t *p);
bool lora_busy(void);
bool lora_send(const uint8_t *b, int n);
bool lora_alive(void);
int  lora_noise(void);
int  lora_air_ms(int n);
void lora_poke(void);
