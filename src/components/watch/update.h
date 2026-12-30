#pragma once
#include <stdbool.h>

enum { UPD_IDLE, UPD_CHECKING, UPD_CURRENT, UPD_FOUND, UPD_LOADING, UPD_READY, UPD_FAILED };
enum { UPD_NO_NETWORK = 1, UPD_NO_SERVER, UPD_NO_RELEASE, UPD_TOO_BIG, UPD_BROKEN, UPD_LOW_BATTERY, UPD_NO_SLOT, UPD_LINE_CUT };

typedef struct { int state, percent, error; char version[16]; bool went_back; } update_info_t;

void update_boot(void);
void update_healthy(void);
void update_check(void);
void update_install(void);
bool update_busy(void);
void update_get(update_info_t *out);
