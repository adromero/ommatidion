#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GNSS_GPS = 0,
    GNSS_GALILEO,
    GNSS_GLONASS,
    GNSS_BEIDOU,
    GNSS_QZSS,
    GNSS_NAVIC,
    GNSS_SBAS,
    GNSS_SYS_N,
};

#define GNSS_SAT_MAX 64

typedef struct {
    uint8_t  sys;
    uint8_t  prn;
    int8_t   elev;
    uint16_t az;
    uint8_t  snr;
    bool     used;
    uint8_t  talker;
} gnss_sat_t;

typedef struct {
    uint8_t  fix;
    uint8_t  quality;
    double   lat, lon;
    float    alt_m;
    bool     alt_ok;
    float    speed_kmh;
    float    course_deg;
    float    hdop, pdop, vdop;
    uint8_t  sats_used;
    int64_t  utc;
    uint8_t  nsat;
    gnss_sat_t sat[GNSS_SAT_MAX];
    uint8_t  view[GNSS_SYS_N];
    uint8_t  used[GNSS_SYS_N];
    uint32_t sentences;
    uint32_t bad;
    uint32_t epochs;
} gnss_state_t;

typedef struct {
    gnss_state_t st;
    char     line[96];
    uint8_t  len;
    bool     in;
    bool     gsa_open;
    uint8_t  gsa_fix;
    uint8_t  nused, nused_new;
    struct { uint8_t sysid, prn; } used[48], used_new[48];
    struct {
        uint8_t total, next, n;
        gnss_sat_t s[24];
    } gsv[8];
} nmea_t;

void nmea_init(nmea_t *p);
int  nmea_feed(nmea_t *p, const uint8_t *buf, size_t n);
bool nmea_line(nmea_t *p, const char *line);
const char *gnss_sys_name(int sys);
int64_t gnss_days_from_civil(int y, unsigned m, unsigned d);
