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
#define STORE_MAPS "/sd/ommatidion/maps"
void store_map(void);
bool store_card(void);
bool store_has(const char *path);
bool store_folder(int z, int x);
char *store_read(const char *path, int most, int *n, bool *missing);
bool store_write(const char *path, const char *b, int n);
void store_exec(void (*f)(void *), void *arg);
