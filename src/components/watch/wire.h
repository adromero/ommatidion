#pragma once
#include <stdbool.h>
#include <stdint.h>
#define WIRE_ALL 0xFFFFFFFFu
#define WIRE_HEAD 16
#define WIRE_TEXT 200
#define WIRE_DROP 100
enum { PORT_TEXT = 1, PORT_PLACE = 3, PORT_NAME = 4, PORT_ROUTE = 5, PORT_SENSOR = 10, PORT_DROP = 256 };
typedef struct { double lat, lon; char text[WIRE_DROP + 1]; } wire_drop_t;
typedef struct { uint32_t to, from, id; uint8_t hop, start, chan, next, relay; bool ack, net; } wire_head_t;
typedef struct { uint32_t port, request, reply, emoji; const uint8_t *load; int n; } wire_data_t;
typedef struct { char name[40], tag[8]; } wire_name_t;
bool wire_head_get(const uint8_t *b, int n, wire_head_t *h);
void wire_head_put(uint8_t *b, const wire_head_t *h);
void wire_nonce(uint8_t b[16], uint32_t id, uint32_t from);
uint8_t wire_channel(const char *name, const uint8_t *key, int n);
bool wire_data_get(const uint8_t *b, int n, wire_data_t *d);
int  wire_data_put(uint8_t *b, int most, int port, const void *load, int n, uint32_t request);
bool wire_name_get(const uint8_t *b, int n, wire_name_t *u);
int  wire_name_put(uint8_t *b, int most, uint32_t node, const char *name, const char *tag);
int  wire_place_put(uint8_t *b, int most, double lat, double lon, uint32_t at);
bool wire_drop_get(const uint8_t *b, int n, wire_drop_t *d);
int  wire_drop_put(uint8_t *b, int most, const wire_drop_t *d);
bool wire_place_get(const uint8_t *b, int n, double *lat, double *lon);
