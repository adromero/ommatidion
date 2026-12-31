#include "tag.h"
#include <string.h>

bool tag_read(const tag_port_t *p, tag_t *t)
{
    static const uint8_t LEVEL[] = { 0x93, 0x95, 0x97 };
    uint8_t r[8], s[7];
    memset(t, 0, sizeof *t);
    if (p->wake(r, sizeof r) != 2) return false;
    for (int i = 0; i < 3; i++) {
        s[0] = LEVEL[i];
        s[1] = 0x20;
        if (p->frame(s, 2, r, sizeof r, false) != 5 || (r[0] ^ r[1] ^ r[2] ^ r[3]) != r[4]) return false;
        s[1] = 0x70;
        memcpy(s + 2, r, 5);
        bool more = r[0] == 0x88 && i < 2;
        uint8_t k = more ? 1 : 0;
        memcpy(t->uid + t->n, r + k, 4 - k);
        t->n += 4 - k;
        if (p->frame(s, 7, r, sizeof r, true) < 1) return false;
        if (!(r[0] & 4) != !more) return false;
        if (!more) {
            t->passing = t->n == 4 && t->uid[0] == 0x08;
            return true;
        }
    }
    return false;
}
