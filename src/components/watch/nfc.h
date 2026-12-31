#pragma once
#include <stdbool.h>
#include "tag.h"
void nfc_begin(void);
void nfc_look(bool on);
bool nfc_got(tag_t *t);
bool nfc_broken(void);
