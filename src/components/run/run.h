#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RUN_API 1
#define RUN_OPS 160
#define RUN_TEXT 3072
#define RUN_DATA 4096

enum { OP_BOX, OP_LINE, OP_RING, OP_DISC, OP_TEXT, OP_KEY };
typedef struct { uint8_t op, color, align; int16_t x, y, w, h; float a, b; uint16_t text; int16_t id; } run_op_t;
typedef struct { run_op_t op[RUN_OPS]; char text[RUN_TEXT]; int ops, used; } run_list_t;
enum { RC_BG, RC_WHITE, RC_GREEN, RC_BLUE, RC_RED, RC_AMBER, RC_DIM, RC_DARK };

typedef struct {
    void *(*alloc)(void *p, size_t n);
    void (*release)(void *p);
    int64_t (*now_us)(void);
    uint32_t (*random)(void);
    void (*buzz)(void);
    void (*clock)(int *h, int *m, int *s, int *battery);
} run_port_t;

void run_init(const run_port_t *port);
bool run_open(const char *source, size_t n);
void run_close(void);
bool run_draw(void);
bool run_press(int id);
bool run_touch(int x, int y);
bool run_tick(void);
int run_every(void);
const char *run_error(void);
const run_list_t *run_list(void);
size_t run_peak(void);
void run_data_set(const char *text);
const char *run_data(void);
bool run_data_changed(void);

typedef struct { char id[17], name[21], about[65]; char author[40]; int version, api, color, kind; } run_info_t;
enum { RUN_TOOLS, RUN_MONEY, RUN_FITNESS, RUN_GAMES, RUN_TRAVEL, RUN_RADIO, RUN_OTHER, RUN_KINDS };
extern const char *const run_kinds[RUN_KINDS];
int run_kind(const char *name);
bool run_info(const char *source, size_t n, run_info_t *out);
int run_color(const char *name);
