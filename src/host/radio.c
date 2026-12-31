#include "core.h"
#include "radio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad;
#define OK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static int unhex(const char *s, uint8_t *b) { int n = 0; unsigned x; while (sscanf(s + 2 * n, "%2x", &x) == 1) b[n++] = (uint8_t)x; return n; }
int main(int c, char **v)
{
    static radio_conf_t a, b;
    static char t[2000], l[1200];
    radio_setup_t s;
    uint8_t k[32];
    bool on = false;
    radio_default(&a, 0x1234ABCD);
    OK(radio_good(&a) && !strcmp(a.name, "Ommatidion abcd"));
    radio_setup(&a, &s);
    OK(s.hz == 906875000 && s.sf == 11 && s.bw == 2500 && s.cr == 5 && s.sync == 0x24B4 && s.preamble == 16);
    OK(radio_key(&a, 0, k) == 16 && k[15] == 1 && radio_open(&a, 0, 0) && radio_open(&a, 1, 0));
    static const struct { int preset; uint32_t khz; int slots; } P[] = { { 0, 906875, 104 }, { 1, 905312, 208 }, { 4, 913125, 104 }, { 6, 918875, 104 }, { 8, 926750, 52 } };
    for (int i = 0; i < 5; i++) { a.preset = P[i].preset; radio_setup(&a, &s); printf("preset %d: slot %d, %u Hz\n", a.preset, radio_slot(&a), (unsigned)s.hz); OK(s.hz / 1000 == P[i].khz && radio_slots(&a) == P[i].slots); }
    a.preset = 0;
    a.slot = 1;
    radio_setup(&a, &s);
    OK(s.hz == 902125000);
    a.slot = 104;
    radio_setup(&a, &s);
    OK(s.hz == 927875000);
    a.slot = 0;
    a.net = NET_CORE;
    radio_setup(&a, &s);
    OK(s.hz == 910525000 && s.sf == 7 && s.bw == 625 && s.sync == 0x1424 && s.preamble == 32);
    while (a.n[0] < RADIO_CHANS) { radio_chan_t *p = &a.chan[0][a.n[0]]; snprintf(p->name, 12, "Channel %d", a.n[0]); p->n = 32; for (int i = 0; i < 32; i++) p->key[i] = (uint8_t)(a.n[0] * 40 + i); a.n[0]++; }
    while (a.n[1] < RADIO_CHANS) { radio_chan_t *p = &a.chan[1][a.n[1]]; memset(p->name, 'n', 32); p->n = 32; memset(p->key, a.n[1], 32); a.n[1]++; }
    a.chan[0][3].n = 0;
    memset(a.chan[0][3].key, 0, 32);
    OK(radio_good(&a));
    int n = radio_text(&a, true, t, sizeof t);
    printf("longest settings: %d\n", n);
    OK(n > 0 && n < 1600 && !radio_text(&a, true, l, 200));
    OK(radio_read(t, &b, &on) && on && !memcmp(&a, &b, sizeof a));
    a.net = NET_TASTIC;
    OK(radio_key(&a, 3, k) == 16 && k[0] == 0xd4 && radio_open(&a, 0, 3) && !radio_open(&a, 0, 4) && radio_key(&a, 4, k) == 32 && k[0] == 160);
    static const char *NO[] = { "", "R\t0\t1\t0\t0\t910525\t625\t7\t5\tMe\n", "R\t0\t1\t2\t0\t910525\t625\t7\t5\tMe\nC\t0\t\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\n",
        "R\t1\t1\t0\t0\t869525\t625\t7\t5\tMe\nC\t0\t\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\n", "R\t1\t1\t0\t0\t928000\t625\t7\t5\tMe\nC\t0\t\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\n",
        "R\t0\t1\t0\t0\t910525\t625\t7\t5\tMe\nC\t0\tMuch too long\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\n", "R\t0\t1\t0\t0\t910525\t625\t7\t5\t\nC\t0\t\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\n",
        "R\t0\t1\t0\t0\t910525\t625\t7\t5\tMe\nC\t0\t\t01\nC\t1\tPublic\t8b33\n" };
    for (int i = 0; i < 8; i++) { strcpy(t, NO[i]); OK(!radio_read(t, &b, &on)); }
    strcpy(t, "R\t0\t1\t0\t0\t910525\t625\t7\t5\tMe\nC\t0\t\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\n");
    OK(radio_read(t, &b, &on));

    static const char SAME[] = "R\t1\t1\t4\t0\t910525\t625\t7\t5\tMara\nC\t0\t\t01\nC\t1\tPublic\t8b3387e9c5cdea6ac9e5edbaa115cd72\nC\t1\t#test\t9cd8fcf22a47333b591d96a2b848b73f\n";
    strcpy(t, SAME);
    OK(radio_read(t, &b, &on) && on && b.net == NET_CORE && b.n[1] == 2 && radio_open(&b, 1, 1) && radio_text(&b, on, t, sizeof t) && !strcmp(t, SAME));

    core_frame_t f;
    core_advert_t d;
    core_text_t x;
    int seen = 0;
    FILE *h = fopen(v[1], "r");
    while (h && fgets(l, sizeof l, h)) {
        uint8_t w[300], p[300], q[300];
        char *g[6] = { 0 };
        int m = 0;
        l[strcspn(l, "\r\n")] = 0;
        for (char *e = l; e && m < 6; ) { g[m++] = e; e = strchr(e, '\t'); if (e) *e++ = 0; }
        seen++;
        if (g[0][0] == 'A') {
            int z = unhex(g[1], w);
            OK(core_frame(w, z, &f) && f.kind == CORE_ADVERT && f.hops == 2 && core_advert(&f, &d) && !strcmp(d.name, "Ridge Relay") && d.type == 2 && d.place && fabs(d.lat - 41.88231) < 1e-5 && fabs(d.lon + 87.62345) < 1e-5 && d.node == 0x04030201);
            continue;
        }
        int pn = unhex(g[3], p), z = unhex(g[4], w);
        OK(core_frame(w, z, &f) && f.kind == CORE_GROUP_TEXT && f.n == pn + 3);
        char *text = strstr(g[5], ": ");
        *text = 0;
        text += 2;
        OK(core_text_put(q, (uint32_t)atol(g[2]), g[5], text) == pn && !memcmp(p, q, pn));
        OK(core_text_get(p, pn, &x) && x.at == (uint32_t)atol(g[2]) && !strcmp(x.who, g[5]) && !strcmp(x.text, text));
    }
    OK(seen == 3);
    uint8_t w[300];
    char big[400];
    memset(big, 'y', 399);
    big[399] = 0;
    OK(core_text_put(w, 1, "Me", big) == 176 && core_text_get(w, 176, &x) && strlen(x.text) == 156);
    for (int i = 0; i < 390; i += 3) memcpy(big + i, "\xe2\x82\xac", 3);
    big[390] = 0;
    n = core_text_put(w, 1, "Me", big);
    OK(core_text_get(w, n, &x) && strlen(x.text) % 3 == 0 && strlen(x.text) >= 150);
    srand(3);
    for (int i = 0; i < 2000000; i++) {
        uint8_t r[257];
        n = rand() % 256;
        for (int j = 0; j < n; j++) r[j] = (uint8_t)rand();
        if (i & 1) { r[0] = 0x11; r[1] = (uint8_t)(rand() % 3); }
        if (core_frame(r, n, &f)) { OK(f.n > 0 && f.n <= CORE_LOAD && f.load + f.n == r + n); core_mark(&f); if (core_advert(&f, &d)) OK(strlen(d.name) < 33); }
        if (n) core_text_get(r, n, &x);
    }
    printf("radio problems: %d\n", bad);
    return bad != 0;
}
