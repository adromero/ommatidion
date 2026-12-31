#pragma once
#include "gfx.h"
enum { S_FACE,S_NOTES,S_NOTE,S_APPS,S_CONTROL,S_MUSIC,S_TIMER,S_TIMEUP,S_WATCH,S_STEPS,S_TORCH,S_CALC,S_SETTINGS,S_DISPLAY,S_ALERTS,S_PHONE,S_POWER,S_ABOUT,S_TEST,S_CALL,S_PASSKEY,S_WIFI,S_KEYS,S_NET,S_UPDATE,S_SHOP,S_ITEM,S_APP,S_GPS,S_RADIO,S_POST,S_PEERS,S_SAY,S_WRITE,S_TELL,S_WEATHER,S_HOURS,S_DAYS,S_EVENT,S_CHANS,S_MAP,S_TAPS,S_PICK,S_TAPAPP,S_TAPMIN,S_TAPNAME,S_TAPONE,S_TAPPED,S_TAPNO,S_FIND,S_PACK,S_SHARE,S_WIRE,S_TRIP,S_DROPS,S_DROP,S_DROPNEW,S_DROPTO,S_SHELF,S_COUNT };
enum { UA_SETTINGS,UA_BUZZ,UA_TICK,UA_CLEAR,UA_CLEAR_ALL,UA_YES,UA_NO,UA_MEDIA,UA_VOLUME,UA_PAIR,UA_FORGET,UA_SLEEP,UA_RESTART,UA_OFF,UA_ALARM_STOP,UA_NET_SCAN,UA_NET_JOIN,UA_NET_FORGET,UA_UPDATE_CHECK,UA_UPDATE_GO,UA_SHOP_LOOK,UA_SHOP_GET,UA_SHOP_DROP,UA_APP_OPEN,UA_GPS,UA_WALK,UA_RADIO,UA_SAY,UA_READ,UA_ASK,UA_MAP,UA_TAPS_SAVE,UA_DROPS_SAVE,UA_NUDGE,UA_SHARE,UA_DROP_SEND };
enum { N_TEXT,N_MISSED,N_MAIL,N_DATE,N_OTHER };
enum { P_OFF,P_WAIT,P_JOINING,P_READY };
typedef struct { uint32_t id; char from[40],text[220],app[24]; uint8_t kind; int8_t hh,mm; bool live,can_clear,can_yes; char yes[20]; } ui_note_t;
typedef struct { uint8_t light,buzz,sleep_s; bool raise,glass,h24,quiet,saver,phone_on; uint8_t touch; bool radio,taps; } ui_set_t;
enum { W_OFF,W_LOOKING,W_IDLE,W_JOINING,W_UP };
enum { U_IDLE,U_CHECKING,U_CURRENT,U_FOUND,U_LOADING,U_READY,U_FAILED };
typedef struct { char id[33],name[34]; uint8_t bars; bool lock,saved; } ui_ap_t;
enum { H_IDLE,H_LOOKING,H_GETTING };
typedef struct { char id[17],name[21],about[65],author[40]; uint8_t color,kind; bool here; int version,latest; uint32_t size; } ui_item_t;
#define ITEMS_MAX 120
enum { RS_OFF,RS_STARTING,RS_ON,RS_FAILED };
enum { PS_WAITING,PS_SENT,PS_HEARD,PS_ALONE };
#define POSTS_MAX 40
#define CHANS_MAX 8
#define PEERS_MAX 40
typedef struct { uint32_t id; char from[40],text[204]; int8_t hh,mm; uint8_t state,hops,chan; bool mine,direct,fresh; } ui_post_t;
typedef struct { char name[34]; bool open; int fresh; } ui_chan_t;
typedef struct { char name[40]; uint8_t hops; int ago_min; float far_m; uint32_t node; int32_t lat,lon; int spot_min; bool place,pack; } ui_peer_t;
enum { TA_APP,TA_TIMER,TA_LOG,TA_SPOT,TA_NOTE,TA_MUSIC,TA_QUIET,TA_KINDS };
#define TAPS_MAX 16
#define TRIPS_MAX 8
#define DROPS_MAX 10
#define DROP_TEXT 100
typedef struct { uint8_t uid[10],n,what,arg; char app[17],name[61]; uint32_t at[4]; int32_t lat,lon; } ui_tap_t;
typedef struct { char name[40],text[61]; uint32_t at; } ui_trip_t;
typedef struct { uint32_t id,at; int32_t lat,lon; bool mine,sent,open,away,fresh; char who[24],text[DROP_TEXT+1]; } ui_drop_t;
extern ui_tap_t ui_taps[TAPS_MAX]; extern ui_trip_t ui_trips[TRIPS_MAX]; extern ui_drop_t ui_drops[DROPS_MAX]; extern int ui_tap_n,ui_trip_n,ui_drop_n;
extern ui_post_t ui_posts[POSTS_MAX]; extern ui_peer_t ui_peers[PEERS_MAX]; extern int ui_post_n,ui_peer_n;
enum { L_WEATHER,L_DAYS };
enum { L_IDLE,L_ASKING };
enum { L_FINE,L_NOT_ALLOWED,L_NO_NET,L_TOO_BIG,L_NO_PLACE,L_BAD,L_LATE };
#define HOURS_MAX 12
#define DAYS_MAX 6
#define EVENTS_MAX 24
typedef struct { uint8_t hh; int16_t temp; uint8_t code,rain; } ui_hour_t;
typedef struct { uint8_t wday; int16_t high,low; uint8_t code,rain; } ui_day_t;
typedef struct { int8_t hh,mm; char place[32]; int16_t temp,feels; uint8_t code,damp; int16_t wind; bool metric; int hours,days; ui_hour_t hour[HOURS_MAX]; ui_day_t day[DAYS_MAX]; } ui_weather_t;
typedef struct { uint8_t mon,day,wday; int16_t from,to; char what[64],where[64]; } ui_event_t;
extern ui_weather_t ui_weather; extern ui_event_t ui_events[EVENTS_MAX]; extern int ui_event_n;
#define APS_MAX 16
#define NOTES_MAX 20
typedef struct {
    int year,mon,day,wday,hh,mm; bool time_ok; int batt; bool charging,usb; int phone; int steps,goal;
    ui_note_t note[NOTES_MAX]; int notes;
    struct { bool on,playing; char title[64],artist[64],player[24]; float pos,len,vol; } media;
    char caller[40]; uint32_t call_id; bool call_yes,call_no; uint32_t passkey; char version[16]; int fps; uint32_t up_min; uint32_t heap_kb;
    struct { int state,error; char id[33]; ui_ap_t ap[APS_MAX]; int n; } net;
    struct { int state,error,percent; char version[16]; bool went_back; } upd;
    struct { int state,error,percent; bool card; } shop;
    struct { bool on,seen,fix,walking; double lat,lon; float alt_m,kmh,hdop,walk_m,course; int used,view,on_s,walk_s,saved; uint8_t snr[12]; } gps;
    struct { int state,fresh,heard,net,room,chans,share_min; ui_chan_t chan[CHANS_MAX]; } radio;
    struct { bool up; struct { int state,error,age_min; } ask[2]; } app;
    struct { bool ready,north,fix,ahead; int have,left,trouble,zoom; float heading; char road[42]; } map;
    bool tap_bad;
    ui_set_t set;
} ui_model_t;
extern ui_model_t M;
extern void ui_action(int act,int32_t arg);
extern void (*ui_both)(void (*f)(int),int a,int b);
extern const uint16_t *ui_city,*ui_map;
void ui_init(uint16_t *const*pictures,int n,uint16_t *rows_a,uint16_t *rows_b);
void ui_touch(bool down,int x,int y);
void ui_touch_at(uint64_t ms,bool down,int x,int y);
void ui_touch_cancel(void);
const char *ui_net_id(void);
const char *ui_net_key(void);
const char *ui_say_text(void);
int  ui_wants_net(void);
extern ui_item_t ui_items[ITEMS_MAX]; extern int ui_item_count;
extern void (*ui_exec)(void (*f)(void *),void *arg);
void ui_app_loaded(const char *source,int n,const char *data,const char *error);
bool ui_app_open(void);
void ui_tapped(const uint8_t *uid,int n,bool passing);
bool ui_wants_tap(void);
bool ui_place_tick(uint64_t ms,uint32_t *wait);
void ui_trip_in(const char *name,const char *text);
bool ui_drop_in(uint32_t id,const char *who,int32_t lat,int32_t lon,const char *text);
bool ui_tick(uint64_t ms);
void ui_rows(uint16_t *dst,int y0,int n);
void ui_dirty(void);
void ui_go(int screen); void ui_home(void); void ui_open_note(uint32_t id);
int  ui_screen(void); bool ui_moving(void); bool ui_preparing(void);
bool ui_stay_on(void);
int64_t ui_deadline(void);
