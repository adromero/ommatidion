#include "tag.h"
#include <stdio.h>
#include <string.h>

static uint8_t id[10], flip;
static int size, level, bad, away;

static int wake(uint8_t *o, int most) { level = 0; if (away) return -1; o[0] = 0x44; o[1] = 0; return 2; }

static int frame(const uint8_t *b, int n, uint8_t *o, int most, bool check)
{
    int last = size == 4 ? 0 : size == 7 ? 1 : 2;
    uint8_t p[5];
    if (b[0] != 0x93 + 2 * level) return -1;
    if (level < last) { p[0] = 0x88; memcpy(p + 1, id + 3 * level, 3); } else memcpy(p, id + 3 * level, 4);
    p[4] = p[0] ^ p[1] ^ p[2] ^ p[3];
    if (n == 2 && b[1] == 0x20 && !check) { memcpy(o, p, 5); o[2] ^= flip; return 5; }
    if (n != 7 || b[1] != 0x70 || !check || memcmp(b + 2, p, 5)) { puts("wrong select"); bad++; return -1; }
    o[0] = level < last ? 4 : 0;
    level++;
    return 1;
}

int main(void)
{
    static const tag_port_t P = { wake, frame };
    tag_t t;
    for (size = 4; size <= 10; size += 3) {
        for (int i = 0; i < 10; i++) id[i] = (uint8_t)(4 + 17 * i);
        if (!tag_read(&P, &t) || t.n != size || memcmp(t.uid, id, size) || t.passing) { printf("size %d\n", size); bad++; }
        flip = 1;
        if (tag_read(&P, &t)) { puts("took a damaged number"); bad++; }
        flip = 0;
    }
    size = 4;
    id[0] = 8;
    if (!tag_read(&P, &t) || !t.passing) { puts("passing"); bad++; }
    away = 1;
    if (tag_read(&P, &t)) { puts("nothing there"); bad++; }
    printf("tag problems: %d\n", bad);
    return bad != 0;
}
