#pragma once
#include <stdbool.h>
#define CARD_ROOT "/sd"
bool card_present(void);
bool card_open(void);
void card_close(void);
