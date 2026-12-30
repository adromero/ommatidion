#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define MC_FRAME_MAX 176
static inline void mc_ble_link(bool up) { (void)up; }
static inline bool mc_ble_rx(const uint8_t *b, size_t n) { (void)b; (void)n; return false; }
