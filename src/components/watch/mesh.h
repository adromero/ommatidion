#pragma once
#include <stdbool.h>
#include <stdint.h>
void mesh_begin(void);
void mesh_set(bool on);
void mesh_say(const char *text);
void mesh_sync(void);
void mesh_seen(void);
