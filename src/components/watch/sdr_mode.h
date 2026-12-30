#pragma once
#include <stdbool.h>

#define SDR_DUMP_START 0x3fcd0000u
#define SDR_DUMP_END   0x3fce0000u

void sdr_mode_boot(void);
bool sdr_mode_active(void);
void sdr_mode_reboot(bool sdr, int app_idx);
