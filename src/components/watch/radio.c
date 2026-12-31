#include "radio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERSION 1

typedef struct { const char *name; uint16_t bw; uint8_t sf, cr; } preset_t;
static const preset_t PRESET[] = {
    [0] = { "LongFast", 2500, 11, 5 }, [1] = { "LongSlow", 1250, 12, 8 }, [3] = { "MediumSlow", 2500, 10, 5 }, [4] = { "MediumFast", 2500, 9, 5 },
    [5] = { "ShortSlow", 2500, 8, 5 }, [6] = { "ShortFast", 2500, 7, 5 }, [7] = { "LongMod", 1250, 11, 8 }, [8] = { "ShortTurbo", 5000, 7, 5 },
    [9] = { "LongTurbo", 5000, 11, 8 }, [16] = { "MediumTurbo", 5000, 9, 5 },
};
#define PRESETS ((int)(sizeof PRESET / sizeof *PRESET))

static const uint8_t OPEN_KEY[16] = { 0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01 };
static const uint8_t CORE_KEY[16] = { 0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd, 0xea, 0x6a, 0xc9, 0xe5, 0xed, 0xba, 0xa1, 0x15, 0xcd, 0x72 };

static const preset_t *preset(const radio_conf_t *c) { return c->preset < PRESETS && PRESET[c->preset].name ? &PRESET[c->preset] : &PRESET[0]; }

void radio_default(radio_conf_t *c, uint32_t node)
{
    memset(c, 0, sizeof *c);
    c->version = VERSION;
    c->khz = 910525;
    c->bw = 625;
    c->sf = 7;
    c->cr = 5;
    snprintf(c->name, sizeof c->name, "Ommatidion %04x", (unsigned)(node & 0xFFFF));
    c->n[NET_TASTIC] = c->n[NET_CORE] = 1;
    c->chan[NET_TASTIC][0].n = 1;
    c->chan[NET_TASTIC][0].key[0] = 1;
    radio_chan_t *p = &c->chan[NET_CORE][0];
    strcpy(p->name, "Public");
    p->n = 16;
    memcpy(p->key, CORE_KEY, 16);
}

static bool ends(const char *s, int most) { return memchr(s, 0, most) != NULL; }

bool radio_good(const radio_conf_t *c)
{
    if (c->version != VERSION || c->net > 1 || c->preset >= PRESETS || !PRESET[c->preset].name || c->slot > radio_slots(c)) return false;
    if (c->bw != 625 && c->bw != 1250 && c->bw != 2500 && c->bw != 5000) return false;
    if (c->khz < RADIO_KHZ_LOW + c->bw / 20 || c->khz > RADIO_KHZ_HIGH - c->bw / 20 || c->khz > RADIO_KHZ_HIGH) return false;
    if (c->sf < 7 || c->sf > 12 || c->cr < 5 || c->cr > 8 || !ends(c->name, sizeof c->name) || !c->name[0]) return false;
    for (int k = 0; k < 2; k++) {
        if (c->n[k] < 1 || c->n[k] > RADIO_CHANS) return false;
        for (int i = 0; i < c->n[k]; i++) {
            const radio_chan_t *p = &c->chan[k][i];
            if (!ends(p->name, sizeof p->name)) return false;
            if (k == NET_CORE ? !p->name[0] || (p->n != 16 && p->n != 32) : p->n != 0 && p->n != 1 && p->n != 16 && p->n != 32) return false;
            if (k == NET_TASTIC && strlen(p->name) > 11) return false;
        }
    }
    return true;
}

int radio_slots(const radio_conf_t *c) { return 260000 / preset(c)->bw; }

int radio_slot(const radio_conf_t *c)
{
    uint32_t h = 5381;
    if (c->slot && c->slot <= radio_slots(c)) return c->slot;
    for (const char *s = radio_chan_name(c, NET_TASTIC, 0); *s; s++) h = h * 33 + (uint8_t)*s;
    return (int)(h % (uint32_t)radio_slots(c)) + 1;
}

void radio_setup(const radio_conf_t *c, radio_setup_t *s)
{
    if (c->net == NET_CORE) {
        *s = (radio_setup_t){ .hz = c->khz * 1000, .bw = c->bw, .preamble = c->sf <= 8 ? 32 : 16, .sync = 0x1424, .sf = c->sf, .cr = c->cr, .dbm = 22 };
        return;
    }
    const preset_t *p = preset(c);
    *s = (radio_setup_t){ .hz = RADIO_KHZ_LOW * 1000u + p->bw * 50u + (uint32_t)(radio_slot(c) - 1) * p->bw * 100u, .bw = p->bw, .preamble = 16, .sync = 0x24B4, .sf = p->sf, .cr = p->cr, .dbm = 22 };
}

const char *radio_chan_name(const radio_conf_t *c, int net, int i)
{
    const char *s = c->chan[net][i].name;
    return s[0] || net == NET_CORE ? s : preset(c)->name;
}

int radio_key(const radio_conf_t *c, int i, uint8_t key[32])
{
    const radio_chan_t *p = &c->chan[c->net][i];
    if (c->net == NET_TASTIC && !p->n && i) p = &c->chan[NET_TASTIC][0];
    memset(key, 0, 32);
    if (p->n == 1) {
        if (!p->key[0]) return 0;
        memcpy(key, OPEN_KEY, 16);
        key[15] = (uint8_t)(key[15] + p->key[0] - 1);
        return 16;
    }
    memcpy(key, p->key, p->n);
    return p->n;
}

bool radio_open(const radio_conf_t *c, int net, int i)
{
    const radio_chan_t *p = &c->chan[net][i];
    if (net == NET_CORE) return p->name[0] == '#' || !memcmp(p->key, CORE_KEY, 16);
    if (!p->n && i) p = &c->chan[net][0];
    return p->n <= 1 || (p->n == 16 && !memcmp(p->key, OPEN_KEY, 15));
}

int radio_text(const radio_conf_t *c, bool on, char *b, int most)
{
    int n = snprintf(b, most, "R\t%d\t%d\t%d\t%d\t%u\t%u\t%d\t%d\t%s\n", c->net, on, c->preset, c->slot, (unsigned)c->khz, c->bw, c->sf, c->cr, c->name);
    for (int k = 0; k < 2; k++) for (int i = 0; i < c->n[k] && n < most; i++) {
        const radio_chan_t *p = &c->chan[k][i];
        n += snprintf(b + n, most - n, "C\t%d\t%s\t", k, p->name);
        for (int j = 0; j < p->n && n < most; j++) n += snprintf(b + n, most - n, "%02x", p->key[j]);
        if (n < most) n += snprintf(b + n, most - n, "\n");
    }
    return n < most ? n : 0;
}

static int cut(char *l, char *f[], int most)
{
    int n = 0;
    while (l && n < most) {
        f[n++] = l;
        l = strchr(l, '\t');
        if (l) *l++ = 0;
    }
    return n;
}

static bool num(const char *s, long lo, long hi, long *v)
{
    char *e;
    *v = strtol(s, &e, 10);
    return e != s && !*e && *v >= lo && *v <= hi;
}

static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static bool copy(char *d, int most, const char *s)
{
    if ((int)strlen(s) >= most) return false;
    for (const char *p = s; *p; p++) if ((uint8_t)*p < 32) return false;
    strcpy(d, s);
    return true;
}

bool radio_read(char *text, radio_conf_t *c, bool *on)
{
    char *f[10];
    bool have = false;
    memset(c, 0, sizeof *c);
    c->version = VERSION;
    for (char *l = text, *next; l && *l; l = next) {
        next = strchr(l, '\n');
        if (next) *next++ = 0;
        int n = cut(l, f, 10);
        long v[8];
        if (!strcmp(f[0], "R")) {
            static const long HI[8] = { 1, 1, 255, 255, RADIO_KHZ_HIGH, 5000, 12, 8 };
            if (have || n < 10) return false;
            for (int i = 0; i < 8; i++) if (!num(f[i + 1], 0, HI[i], &v[i])) return false;
            c->net = (uint8_t)v[0];
            *on = v[1];
            c->preset = (uint8_t)v[2];
            c->slot = (uint8_t)v[3];
            c->khz = (uint32_t)v[4];
            c->bw = (uint16_t)v[5];
            c->sf = (uint8_t)v[6];
            c->cr = (uint8_t)v[7];
            if (!copy(c->name, sizeof c->name, f[9])) return false;
            have = true;
        }
        if (!strcmp(f[0], "C")) {
            if (n < 4 || !num(f[1], 0, 1, &v[0]) || c->n[v[0]] >= RADIO_CHANS) return false;
            radio_chan_t *p = &c->chan[v[0]][c->n[v[0]]++];
            size_t k = strlen(f[3]);
            if (!copy(p->name, sizeof p->name, f[2]) || k > 64 || k & 1) return false;
            for (size_t i = 0; i < k; i += 2) {
                int a = hex(f[3][i]), b = hex(f[3][i + 1]);
                if (a < 0 || b < 0) return false;
                p->key[i / 2] = (uint8_t)(a << 4 | b);
            }
            p->n = (uint8_t)(k / 2);
        }
    }
    return have && radio_good(c);
}
