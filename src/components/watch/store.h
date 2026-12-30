#pragma once
#include "ui.h"
void store_begin(void);
void store_look(void);
void store_get(const char *id);
void store_drop(const char *id);
void store_open(const char *id);
void store_save(const char *data);
void store_sync(void);
void store_walk(void);
void store_opened(void);
void store_exec(void (*f)(void *), void *arg);
