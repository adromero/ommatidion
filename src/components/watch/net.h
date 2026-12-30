#pragma once
#include <stdbool.h>
#include <stdint.h>

#define NET_LIST 16
#define NET_SAVED 6

enum { NET_OFF, NET_LOOKING, NET_IDLE, NET_JOINING, NET_UP };
enum { NET_OK, NET_BAD_KEY, NET_NOT_FOUND, NET_FAILED, NET_NO_MEMORY };
enum { NET_FOR_SCREEN = 1, NET_FOR_UPDATE = 2, NET_FOR_STORE = 4, NET_FOR_SOON = 8 };

typedef struct { char ssid[33]; int8_t rssi; bool lock, saved; } net_ap_t;
typedef struct { int state, error, rssi; char ssid[33]; } net_info_t;

void net_hold(uint32_t who, bool on);
void net_scan(void);
void net_join(const char *ssid, const char *key);
void net_forget(const char *ssid);
void net_get(net_info_t *out);
int  net_list(net_ap_t *out, int max);
bool net_wait_up(int ms);
