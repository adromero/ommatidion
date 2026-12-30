#pragma once
#include <stdint.h>
#include <stdbool.h>

enum {
    MEDIA_CMD_PLAY = 0, MEDIA_CMD_PAUSE = 1, MEDIA_CMD_TOGGLE = 2,
    MEDIA_CMD_NEXT = 3, MEDIA_CMD_PREV = 4,
    MEDIA_CMD_VOL_UP = 5, MEDIA_CMD_VOL_DOWN = 6,
};

enum { MEDIA_PAUSED = 0, MEDIA_PLAYING = 1, MEDIA_REWINDING = 2, MEDIA_FFWD = 3 };

#define MEDIA_TXT_MAX 96

typedef struct {
    bool     available;
    char     player[40];
    char     title[MEDIA_TXT_MAX];
    char     artist[MEDIA_TXT_MAX];
    char     album[MEDIA_TXT_MAX];
    int      state;
    float    rate;
    float    elapsed_s;
    int64_t  elapsed_at_us;
    float    duration_s;
    float    volume;
    int64_t  played_at_us;
    uint16_t cmds;
    uint32_t seq;
} media_info_t;

void media_get(media_info_t *out);
void media_command(uint8_t cmd);

void media_set_volume(float v);
float media_volume_target(void);
float media_position_s(const media_info_t *m);
