#pragma once
#include <stdbool.h>
#include <stdint.h>

#define RADIO_CHANS 8
#define RADIO_NAME 33
#define RADIO_KHZ_LOW 902000
#define RADIO_KHZ_HIGH 928000

enum { NET_TASTIC, NET_CORE };

typedef struct { char name[RADIO_NAME]; uint8_t n, key[32]; } radio_chan_t;
typedef struct {
    uint8_t version, net, preset, slot;
    uint32_t khz;
    uint16_t bw;
    uint8_t sf, cr;
    char name[25];
    uint8_t n[2];
    radio_chan_t chan[2][RADIO_CHANS];
} radio_conf_t;
typedef struct { uint32_t hz; uint16_t bw, preamble, sync; uint8_t sf, cr; int8_t dbm; } radio_setup_t;

void        radio_default(radio_conf_t *c, uint32_t node);
bool        radio_good(const radio_conf_t *c);
void        radio_setup(const radio_conf_t *c, radio_setup_t *s);
int         radio_slots(const radio_conf_t *c);
int         radio_slot(const radio_conf_t *c);
const char *radio_chan_name(const radio_conf_t *c, int net, int i);
int         radio_key(const radio_conf_t *c, int i, uint8_t key[32]);
bool        radio_open(const radio_conf_t *c, int net, int i);
int         radio_text(const radio_conf_t *c, bool on, char *b, int most);
bool        radio_read(char *text, radio_conf_t *c, bool *on);
