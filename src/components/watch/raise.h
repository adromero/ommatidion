#pragma once
#include <stdbool.h>
#include <math.h>
typedef struct { float rx, ry, rz, px, py, pz; bool ref, prev; int still; } raise_t;
static inline bool raise_step(raise_t *r, int x, int y, int z, int dt, bool hint)
{
    float n = sqrtf((float)x * x + (float)y * y + (float)z * z); if (n < 500 || n > 1700) { r->still = 0; return false; }
    float a = x / n, b = y / n, c = z / n;
    float d = r->prev ? sqrtf((a - r->px) * (a - r->px) + (b - r->py) * (b - r->py) + (c - r->pz) * (c - r->pz)) : 1;
    r->still = d < .1f && n > 870 && n < 1180 ? r->still + dt : 0; r->px = a; r->py = b; r->pz = c; r->prev = true;
    if (!r->ref || c < .45f) { r->rx = a; r->ry = b; r->rz = c; r->ref = true; return false; }
    bool turned = a * r->rx + b * r->ry + c * r->rz < .87f;
    return c > .7f && turned && r->still >= (hint ? 200 : 280);
}
