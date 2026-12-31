#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { LINK_OK, LINK_NONE, LINK_REFUSED, LINK_SLOW };

void link_begin(void);
void link_up(bool on);
void link_piece(const uint8_t *b, int n);
bool link_ready(void);
bool link_maps(void);
void link_ask(int kind);
void link_sync(void);
void link_work(void);
void link_radio(void);
int  link_fetch(const char *url, char *to, int most, int *n, void (*moved)(int percent));
