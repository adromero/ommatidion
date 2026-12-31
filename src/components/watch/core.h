#pragma once
#include <stdbool.h>
#include <stdint.h>

#define CORE_LOAD 184
#define CORE_TEXT 160

enum { CORE_ADVERT = 4, CORE_GROUP_TEXT = 5 };
typedef struct { uint8_t kind, hops; const uint8_t *load; int n; } core_frame_t;
typedef struct { uint32_t node; char name[33]; uint8_t type; bool place; double lat, lon; } core_advert_t;
typedef struct { uint32_t at; char who[33]; const char *text; } core_text_t;

bool     core_frame(const uint8_t *b, int n, core_frame_t *f);
uint32_t core_mark(const core_frame_t *f);
bool     core_advert(const core_frame_t *f, core_advert_t *a);
int      core_text_put(uint8_t *b, uint32_t at, const char *who, const char *text);
bool     core_text_get(uint8_t *b, int n, core_text_t *t);
