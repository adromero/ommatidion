#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "radio.h"
void mesh_begin(void);
void mesh_set(bool on);
void mesh_net(int net);
bool mesh_conf(const radio_conf_t *c);
void mesh_say(int chan, const char *text);
void mesh_sync(void);
void mesh_share(int chan);
void mesh_drop(int chan, uint32_t id, double lat, double lon, const char *text);
bool mesh_news(void);
void mesh_seen(int chan);
int  mesh_report(char *b, int most);
int  mesh_posts(char *b, int most);
