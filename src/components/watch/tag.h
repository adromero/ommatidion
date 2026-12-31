#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint8_t uid[10]; int n; bool passing; } tag_t;
typedef struct {
    int (*wake)(uint8_t *out, int most);
    int (*frame)(const uint8_t *in, int n, uint8_t *out, int most, bool check);
} tag_port_t;
bool tag_read(const tag_port_t *p, tag_t *t);
