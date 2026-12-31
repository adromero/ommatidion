#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "ui.h"

#define TALK_VERSION 1
#define TALK_MOST 6144
#define TALK_HEAD 3

enum { TALK_HI = 0x01, TALK_WEATHER = 0x02, TALK_DAYS = 0x03, TALK_BODY = 0x04, TALK_NO = 0x05, TALK_LOOK = 0x06, TALK_SET = 0x07, TALK_SAY = 0x08,
       TALK_HELLO = 0x41, TALK_ASK_WEATHER = 0x42, TALK_ASK_DAYS = 0x43, TALK_FETCH = 0x44, TALK_RADIO = 0x45, TALK_POSTS = 0x46 };
enum { TALK_FIRST = 1, TALK_LAST = 2 };
enum { TALK_NOT_ALLOWED = 1, TALK_NO_INTERNET, TALK_TOO_BIG, TALK_NO_PLACE };

typedef struct { uint8_t kind, id, flags; const uint8_t *load; int n; } talk_piece_t;
typedef struct { uint8_t kind, id; bool open; int n; char text[TALK_MOST + 1]; } talk_in_t;

bool talk_piece(const uint8_t *b, int n, talk_piece_t *out);
bool talk_add(talk_in_t *in, const talk_piece_t *p);
int  talk_put(uint8_t *b, int most, uint8_t kind, uint8_t id, const char *text, int n, int *at);
bool talk_weather(char *text, ui_weather_t *out);
int  talk_days(char *text, ui_event_t *out, int most);
