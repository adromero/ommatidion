#include "wire.h"
#include "nmea.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad;
#define OK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static void say(nmea_t *p, const char *body) { char b[128]; unsigned c = 0; for (const char *s = body; *s; s++) c ^= (uint8_t)*s; int n = snprintf(b, sizeof b, "$%s*%02X\r\n", body, c); nmea_feed(p, (uint8_t *)b, n); }
int main(void)
{
    static const uint8_t KEY[16] = { 0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01 };
    OK(wire_channel("LongFast", KEY, 16) == 8);
    uint8_t b[256], c[256];
    wire_head_t h = { .to = WIRE_ALL, .from = 0x12345678, .id = 0xA1B2C3D4, .hop = 3, .start = 3, .chan = 8, .ack = true, .relay = 0x78 }, g;
    wire_head_put(b, &h);
    static const uint8_t WANT[16] = { 255, 255, 255, 255, 0x78, 0x56, 0x34, 0x12, 0xD4, 0xC3, 0xB2, 0xA1, 0x6B, 8, 0, 0x78 };
    OK(!memcmp(b, WANT, 16));
    OK(wire_head_get(b, 16, &g) && g.from == h.from && g.id == h.id && g.hop == 3 && g.start == 3 && g.ack && !g.net && !wire_head_get(b, 15, &g));
    wire_data_t d;
    int n = wire_data_put(b, sizeof b, PORT_TEXT, "hi", 2, 7);
    static const uint8_t DATA[] = { 8, 1, 18, 2, 'h', 'i', 0x35, 7, 0, 0, 0, 0x48, 0 };
    OK(n == sizeof DATA && !memcmp(b, DATA, n));
    OK(wire_data_get(b, n, &d) && d.port == 1 && d.n == 2 && d.request == 7);
    OK(wire_data_put(b, 5, PORT_TEXT, "hello", 5, 0) == 0);
    wire_name_t u;
    n = wire_name_put(b, sizeof b, 0xABCD, "Ommatidion abcd", "abcd");
    OK(n > 0 && wire_name_get(b, n, &u) && !strcmp(u.name, "Ommatidion abcd") && !strcmp(u.tag, "abcd"));
    double lat, lon;
    int32_t a = 418823100, o = -876234500;
    b[0] = 0x0D; memcpy(b + 1, &a, 4); b[5] = 0x15; memcpy(b + 6, &o, 4);
    OK(wire_place_get(b, 10, &lat, &lon) && fabs(lat - 41.88231) < 1e-6 && fabs(lon + 87.62345) < 1e-6 && !wire_place_get(b, 9, &lat, &lon));
    srand(3);
    for (int i = 0; i < 2000000; i++) {
        n = rand() % 60;
        uint8_t *q = malloc(n + 1);
        for (int k = 0; k < n; k++) q[k] = rand() % 3 ? rand() % 40 : rand();
        if (wire_data_get(q, n, &d) && d.load) { OK(d.load >= q && d.load + d.n <= q + n); wire_name_get(d.load, d.n, &u); wire_place_get(d.load, d.n, &lat, &lon); }
        wire_name_get(q, n, &u);
        wire_place_get(q, n, &lat, &lon);
        free(q);
    }
    (void)c;
    static nmea_t p;
    nmea_init(&p);
    say(&p, "GNRMC,183015.00,A,4152.93860,N,08737.40700,W,2.700,84.4,301226,,,A,V");
    say(&p, "GNGGA,183015.00,4152.93860,N,08737.40700,W,1,11,0.92,182.4,M,-33.9,M,,");
    say(&p, "GNGSA,A,3,02,05,12,25,,,,,,,,,1.70,0.92,1.40,1");
    say(&p, "GPGSV,1,1,04,02,45,120,38,05,60,200,41,12,20,300,29,25,70,030,44,1");
    OK(p.st.epochs == 1 && p.st.sats_used == 11 && fabs(p.st.lat - 41.882310) < 1e-6 && fabs(p.st.lon + 87.623450) < 1e-6 && fabs(p.st.alt_m - 182.4) < .1 && fabs(p.st.hdop - .92) < .01 && p.st.nsat == 4 && p.st.utc == 1798655415);
    say(&p, "GNRMC,183016.00,V,,,,,,,301226,,,N,V");
    OK(p.st.fix == 3 && p.st.epochs == 2);
    say(&p, "GNGGA,183016.00,,,,,0,00,99.99,,,,,,");
    OK(p.st.fix == 0);
    for (int i = 0; i < 3000000; i++) { uint8_t x = rand() % 5 ? "$GNPRMCSVA,0123456789.*\r\n"[rand() % 25] : rand(); nmea_feed(&p, &x, 1); }
    {
        uint8_t b[140];
        double a, o;
        wire_drop_t d = { .lat = -33.8567844, .lon = 151.2152967, .text = "Under the bench" }, r;
        int n = wire_place_put(b, sizeof b, 41.8840001, -87.6320002, 1798700000);
        if (n < 15 || !wire_place_get(b, n, &a, &o) || fabs(a - 41.8840001) > 1e-7 || fabs(o + 87.6320002) > 1e-7) { puts("place put"); bad++; }
        n = wire_drop_put(b, sizeof b, &d);
        if (!wire_drop_get(b, n, &r) || strcmp(r.text, d.text) || fabs(r.lat - d.lat) > 1e-7 || fabs(r.lon - d.lon) > 1e-7) { puts("drop"); bad++; }
        for (int k = 0; k < n; k++) if (wire_drop_get(b, k < 12 ? k : 0, &r)) { puts("short drop"); bad++; }
        b[12] = 0;
        if (wire_drop_get(b, n, &r)) { puts("odd drop"); bad++; }
        for (int k = 0; k < 200000; k++) { int m = rand() % 130; for (int j = 0; j < m; j++) b[j] = (uint8_t)rand(); if (k & 1) memcpy(b, "OD\1", 3); wire_drop_get(b, m, &r); }
    }
    printf("wire problems: %d\n", bad);
    return bad != 0;
}
