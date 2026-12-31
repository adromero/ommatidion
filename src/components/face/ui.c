#include "ui.h"
#include "name.h"
#include "run.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
ui_model_t M; const uint16_t *ui_city,*ui_map;
static uint64_t now; static bool dirty=true;
static int cur,stack[8],sp; static int tgt=-1,dirx,diry; static bool tgt_back; static float off,vel; static int settle;
static uint32_t note_id; static float scroll[S_COUNT]; static float wheel,wheel_v; static int wheel_goal=-1,wheel_last;
typedef struct { int16_t x,y,w,h; int act; int32_t arg; } zone_t;
typedef struct { uint16_t*fb; int s,n; uint32_t g,use; zone_t z[40]; } slot_t;
static slot_t sl[6],*cs=sl,*ts; static __thread slot_t *rs; static int nsl; static uint32_t gen=1,uses; static zone_t press; static bool pressed,repaint; static uint64_t quiet_t;
enum { Z_GO=100,Z_BACK,Z_NOTE,Z_WHEEL,Z_SLIDE_LIGHT,Z_SLIDE_BUZZ,Z_SLIDE_VOL,Z_TOGGLE,Z_SLEEPSEC,Z_TIMER_SET,Z_TIMER_RUN,Z_TIMER_STOP,Z_TIMER_AGAIN,Z_SW_RUN,Z_SW_LAP,Z_SW_RESET,Z_KEY,Z_CALL,Z_ALLCLEAR,Z_FORGET,Z_NET,Z_KSET,Z_KEYIN,Z_KDEL,Z_KJOIN,Z_RUN,Z_ITEM,Z_APPKEY,Z_APPTOUCH,Z_POST,Z_PICK,Z_WNEXT,Z_EVENT,Z_CHAN,Z_SAY,Z_SAYTO,Z_TAP,Z_PICKED,Z_PICKAPP,Z_PICKMIN,Z_TYPED,Z_TAPDROP,Z_TAPDO,Z_TAPUNDO,Z_FIND,Z_PEER,Z_SHARECH,Z_SHARE,Z_TRIPCLEAR,Z_DROP,Z_DROPTO,Z_DROPDEL,Z_LEAVE,Z_SHELF };
enum { T_QUIET,T_SAVER,T_PHONE,T_RAISE,T_GLASS,T_H24,T_TOUCH,T_TAPS };
static void zone(int x,int y,int w,int h,int act,int32_t arg){ if(rs&&rs->n<40) rs->z[rs->n++]=(zone_t){x,y,w,h,act,arg}; }
static int64_t t_end=-1; static int32_t t_left=0,t_len=600000; static bool t_run;
static int64_t w_start; static int32_t w_acc; static bool w_run; static int32_t laps[3]; static int nlap; static int32_t lap_mark;
static int32_t w_now(void){ return w_acc+(w_run?(int32_t)(now-w_start):0); }
static int32_t t_now(void){ return t_run?(int32_t)(t_end-(int64_t)now):t_left; }
int64_t ui_deadline(void){ return t_run?t_end:-1; }
static double c_a; static char c_in[14]="0",c_op; static bool c_new=true;
static __thread char tb[8][48]; static __thread int ti; static const char *fm(const char*f,...) __attribute__((format(printf,1,2)));
#include <stdarg.h>
static const char *fm(const char*f,...){ char*b=tb[ti++&7]; va_list v; va_start(v,f); vsnprintf(b,48,f,v); va_end(v); return b; }
static void mid(int y,int h,const char*s,rgb_t c){ gfx_text(205,y,h,s,AC,c); }
static void head(const char*t,const char*r,rgb_t c){ gfx_text(44,42,24,t,AL,c); if(r)gfx_text(366,43,22,r,AR,C_P); gfx_line(30,80,380,80,2.4f,c); }
static void row(int y,int rh,const char*t,const char*v,rgb_t c,bool on,int act,int32_t arg){
    if(on)gfx_rect(0,y,SW,rh-4,c);
    int vw=v&&*v?gfx_text_w(v,22):0; gfx_text_fit(40,y+(rh-28)/2,24,t,AL,on?C_INK:c,318-vw); if(vw)gfx_text(370,y+(rh-26)/2,22,v,AR,on?C_INK:C_P); if(act)zone(0,y,SW,rh,act,arg); }
static void two(const char*a,int aa,int32_t ar,rgb_t ca,const char*b,int ba,int32_t br,rgb_t cb){ gfx_text(110,418,25,a,AC,ca); zone(0,384,205,118,aa,ar); gfx_rect(207,392,203,76,cb); gfx_text(300,418,25,b,AC,C_INK); zone(205,384,205,118,ba,br); }
static void one(const char*a,int act,int32_t ar,rgb_t c){ gfx_rect(0,394,SW,74,c); mid(419,25,a,C_INK); zone(0,386,SW,116,act,ar); }
static void slide(int y,int pct,rgb_t c,int act){ gfx_rect(44,y,322,24,C_DK); gfx_rect(44,y,322*pct/100,24,c); if(act)zone(30,y-20,350,64,act,0); }
static const char *clk(int hh,int mm){ if(M.set.h24)return fm("%02d%02d",hh,mm); int h=hh%12; return fm("%d:%02d",h?h:12,mm); }
static const char *WD[]={"SUN","MON","TUE","WED","THU","FRI","SAT"};
static const char *ms(int32_t t,bool tenth){ if(t<0)t=0; int s=t/1000; if(s>=3600)return fm("%d:%02d:%02d",s/3600,s/60%60,s%60); return tenth?fm("%02d:%02d.%d",s/60,s%60,(int)(t/100%10)):fm("%02d:%02d",s/60,s%60); }
static rgb_t kindc(int k){ return k==N_MISSED?C_R:k==N_MAIL?C_B:k==N_DATE?C_A:C_G; }
static ui_note_t *find(uint32_t id){ for(int i=0;i<M.notes;i++)if(M.note[i].id==id)return &M.note[i]; return 0; }
static int wrap(int x,int y,int h,int lh,const char*s,int maxw,int skip,int maxl,rgb_t c){
    char ln[48]; int n=0; while(*s==' ')s++;
    while(*s){ int k=0,lastsp=-1; while(s[k]&&k<46){ ln[k]=s[k]; ln[k+1]=0; if(s[k]==' ')lastsp=k; if(gfx_text_w(ln,h)>maxw)break; k++; }
        int cut=s[k]&&s[k]!=' '?(lastsp>0?lastsp:k):k; if(cut<1)cut=1; ln[cut]=0; if(n>=skip&&n<skip+maxl)gfx_text(x,y+(n-skip)*lh,h,ln,AL,c); n++; s+=cut; while(*s==' ')s++; }
    return n; }
static const struct { const char*n; int s; rgb_t c; } APP[]={{"MESSAGES",S_NOTES,C_B},{"MUSIC",S_MUSIC,C_B},{"TIMER",S_TIMER,C_A},{"WEATHER",S_WEATHER,C_B},{"CALENDAR",S_DAYS,C_A},{"STOPWATCH",S_WATCH,C_A},{"STEPS",S_STEPS,C_G},{"TAP TO DO",S_TAPS,C_A},{"MAP",S_MAP,C_A},{"RADIO",S_RADIO,C_R},{"PACK",S_PACK,C_G},{"TRIPWIRE",S_WIRE,C_R},{"DEAD DROP",S_DROPS,C_B},{"GPS",S_GPS,C_G},{"CALCULATOR",S_CALC,C_G},{"TORCH",S_TORCH,C_A},{"GET APPS",S_SHOP,C_B},{"SETTINGS",S_SETTINGS,C_G},{"SCREEN TEST",S_TEST,C_R}};
#define NBASE ((int)(sizeof APP/sizeof*APP))
#define NTAIL 3
#ifdef ESP_PLATFORM
#include "esp_attr.h"
EXT_RAM_BSS_ATTR
#endif
ui_item_t ui_items[ITEMS_MAX]; int ui_item_count;
#ifdef ESP_PLATFORM
EXT_RAM_BSS_ATTR
#endif
ui_post_t ui_posts[POSTS_MAX]; int ui_post_n,ui_peer_n;
#ifdef ESP_PLATFORM
EXT_RAM_BSS_ATTR
#endif
ui_peer_t ui_peers[PEERS_MAX];
#ifdef ESP_PLATFORM
EXT_RAM_BSS_ATTR
#endif
ui_weather_t ui_weather; int ui_event_n;
#ifdef ESP_PLATFORM
EXT_RAM_BSS_ATTR
#endif
ui_event_t ui_events[EVENTS_MAX];
#ifdef ESP_PLATFORM
EXT_RAM_BSS_ATTR
#endif
ui_tap_t ui_taps[TAPS_MAX]; int ui_tap_n,ui_trip_n,ui_drop_n;
#ifdef ESP_PLATFORM
EXT_RAM_BSS_ATTR
#endif
ui_trip_t ui_trips[TRIPS_MAX];
#ifdef ESP_PLATFORM
EXT_RAM_BSS_ATTR
#endif
ui_drop_t ui_drops[DROPS_MAX];
 static const rgb_t RC[]={C_BG,C_P,C_G,C_B,C_R,C_A,C_D,C_DK};
typedef struct { const char*n; int s,arg; rgb_t c; } entry_t;
static int nhere(void){ int n=0; for(int i=0;i<ui_item_count;i++)n+=ui_items[i].here; return n; }
static int napp(void){ return NBASE+nhere(); }
static entry_t app_at(int i){ int h=nhere(),a=NBASE-NTAIL; if(i<a||i>=a+h){ int k=i<a?i:i-h; k=k<0?0:k>=NBASE?NBASE-1:k; return (entry_t){APP[k].n,APP[k].s,0,APP[k].c}; } i-=a; for(int k=0;k<ui_item_count;k++)if(ui_items[k].here&&!i--)return (entry_t){ui_items[k].name,S_APP,k,RC[ui_items[k].color&7]}; return (entry_t){APP[0].n,APP[0].s,0,APP[0].c}; }
#define NAPP nap
static void s_face(void){
    if(ui_city)gfx_image(ui_city); else gfx_clear();
    if(M.time_ok){ mid(86,92,clk(M.hh,M.mm),C_P); mid(206,24,fm("%s %d   %d%%",WD[M.wday%7],M.day,M.batt),M.batt<=15?C_R:C_P); }
    else { mid(110,44,"SET TIME",C_P); mid(206,24,"PAIR YOUR PHONE",C_A); }
    if(M.gps.on)mid(48,20,M.gps.walking?"WALK":"GPS ON",C_G);
    if(M.notes)mid(440,22,fm("%d WAITING",M.notes),C_A); else if(M.radio.fresh){ mid(440,22,fm("%d BY RADIO",M.radio.fresh),C_R); zone(60,420,290,82,Z_GO,S_RADIO); return; } else if(M.phone!=P_READY)mid(440,20,"NO PHONE",C_HINT);
    zone(60,420,290,82,Z_GO,S_NOTES); }
static void s_notes(void){
    gfx_clear(); gfx_ghost();
    if(!M.notes){ gfx_line(60,236,350,236,3,C_G); mid(176,30,"NOTHING NEW",C_P); mid(268,22,M.phone==P_READY?"PHONE JOINED":"NO PHONE",C_G); return; }
    int o=(int)scroll[S_NOTES],first=o/62; for(int i=first;i<M.notes&&i<first+5;i++){ int y=92+i*62-o; ui_note_t*n=&M.note[i]; if(y>=70&&y<=336)row(y,62,n->from[0]?n->from:n->app,n->hh>=0?clk(n->hh,n->mm):"",kindc(n->kind),i==first+(o%62>31),Z_NOTE,(int32_t)n->id); }
    gfx_rect(0,0,SW,84,C_BG); head("WAITING",fm("%d",M.notes),C_G); gfx_rect(0,384,SW,118,C_BG); one("CLEAR ALL",Z_ALLCLEAR,0,C_G); }
static void s_note(void){
    gfx_clear(); gfx_ghost(); ui_note_t*n=find(note_id); if(!n){ mid(236,28,"CLEARED",C_P); return; }
    gfx_text_fit(48,48,28,n->from[0]?n->from:n->app,AL,C_P,n->hh>=0?216:310); if(n->hh>=0)gfx_text(362,51,22,clk(n->hh,n->mm),AR,kindc(n->kind));
    int skip=(int)(scroll[S_NOTE]/44),L=wrap(40,104,24,44,n->text,334,skip,6,C_P); int mx=(L-6)*44; if(mx<0)mx=0; if(scroll[S_NOTE]>mx)scroll[S_NOTE]=mx;
    if(L>skip+6)gfx_tri(195,372,215,372,205,382,C_A);
    if(n->live&&n->can_yes&&n->yes[0]){ two(gfx_text_w(n->yes,25)<180?n->yes:"OK",UA_YES,(int32_t)n->id,C_A,"CLEAR",UA_CLEAR,(int32_t)n->id,C_G); } else two("LATER",Z_BACK,0,C_G,"CLEAR",UA_CLEAR,(int32_t)n->id,C_G); }
static rgb_t mix(rgb_t a,rgb_t b,float f){ int t=(int)(f*256),o=0; if(t<0)t=0; if(t>256)t=256; for(int k=0;k<24;k+=8){ int p=a>>k&255,q=b>>k&255; o|=(p+((q-p)*t>>8))<<k; } return (rgb_t)o; }
#define STEP 72.f
static const char *sky(int c){ return c==0?"CLEAR":c==1?"FAIR":c==2?"CLOUDS":c==3?"OVERCAST":c<=48?"FOG":c<=57?"DRIZZLE":c<=67?"RAIN":c<=77?"SNOW":c<=82?"SHOWERS":c<=86?"SNOW":"STORM"; }
static rgb_t skyc(int c){ return c<=1?C_A:c<=48?C_P:c>=95?C_R:C_B; }
static bool today(const ui_event_t*e){ return e->day==M.day&&e->mon==M.mon; }
static bool past(const ui_event_t*e){ return e->mon==M.mon?e->day<M.day:(M.mon-e->mon+12)%12==1; }
static bool over(const ui_event_t*e){ return past(e)||(today(e)&&e->from>=0&&(e->to>e->from?e->to:e->from+1)<=M.hh*60+M.mm); }
static int next_event(void){ for(int i=0;i<ui_event_n;i++)if(ui_events[i].from>=0&&!over(&ui_events[i]))return i; return -1; }
static const char *when(const ui_event_t*e){ const char*t=e->from<0?"ALL DAY":clk(e->from/60,e->from%60); return today(e)?t:e->from<0?WD[e->wday%7]:fm("%s %s",WD[e->wday%7],t); }
static const char *next_text(void){ int i=next_event(); return i<0?"NOTHING NEXT":fm("NEXT %s",when(&ui_events[i])); }
static void s_apps(void){ int nap=napp();
    gfx_clear(); gfx_ghost(); int sel=(int)lroundf(wheel); if(sel<0)sel=0; if(sel>=NAPP)sel=NAPP-1;
    float f=wheel-floorf(wheel); int lo=(int)floorf(wheel),hi=lo+1; lo=lo<0?0:lo>=NAPP?NAPP-1:lo; hi=hi<0?0:hi>=NAPP?NAPP-1:hi; f=f*f*(3-2*f);
    gfx_rect(0,162,SW,142,mix(app_at(lo).c,app_at(hi).c,f));
    for(int i=0;i<NAPP;i++){ float d=i-wheel,a=fabsf(d); if(a>3.3f)continue; int cy=(int)(233+(d<0?-1:1)*(a<1?101*a:101+58*(a-1))-(a<.5f?19*(1-2*a):0)+.5f),y=cy-15,x=(int)(a<1?54+12*a:66+26*(a-1)); if(y<34||y>450)continue;
        rgb_t c=a>2.5f?C_D:mix(C_G,C_D,a<1.6f?0:(a-1.6f)*.7f);
        if(y+30>162&&y<304){ gfx_clip(162,304); gfx_text(x,y,30,app_at(i).n,AL,C_INK); if(y<162){ gfx_clip(0,162); gfx_text(x,y,30,app_at(i).n,AL,c); } if(y+30>304){ gfx_clip(304,SH); gfx_text(x,y,30,app_at(i).n,AL,c); } gfx_clip(0,SH); } else gfx_text(x,y,30,app_at(i).n,AL,c);
        if(i!=sel)zone(0,cy-29,SW,58,Z_WHEEL,i); }
    if(fabsf(sel-wheel)<.2f){ const char*sub="";
    switch(app_at(sel).s){ case S_NOTES:sub=M.notes?fm("%d WAITING",M.notes):"NONE WAITING";break; case S_MUSIC:sub=M.media.playing?"PLAYING":M.media.on?"PAUSED":"NO PLAYER";break; case S_TIMER:sub=t_run?ms(t_now(),false):"READY";break; case S_WATCH:sub=w_now()?ms(w_now(),false):"READY";break; case S_MAP:sub=M.gps.on?"GPS IS ON":"STARTS GPS";break; case S_STEPS:sub=M.steps<0?"NO SENSOR":fm("%d TODAY",M.steps);break; case S_TEST:sub="CORNERS, SIZE";break; case S_SHOP:sub="FROM GITHUB";break; case S_TAPS:sub=!M.set.taps?"OFF":ui_tap_n?fm("%d STICKERS",ui_tap_n):"NFC STICKERS";break; case S_PACK:sub=M.radio.share_min>0?"SHARING":"FRIENDS BY RADIO";break; case S_WIRE:sub=ui_trip_n?fm("%d TRIPPED",ui_trip_n):"RADIO SENSORS";break; case S_DROPS:sub=ui_drop_n?fm("%d NOTES",ui_drop_n):"NOTES AT PLACES";break; case S_RADIO:sub=M.radio.fresh?fm("%d NEW",M.radio.fresh):M.radio.state==RS_ON?"LISTENING":"OFF";break; case S_GPS:sub=M.gps.walking?"RECORDING":!M.gps.on?"OFF":M.gps.fix?"FOUND":"LOOKING";break; case S_WEATHER:sub=M.app.ask[L_WEATHER].age_min>=0?fm("%d  %s",ui_weather.temp,sky(ui_weather.code)):"FROM YOUR PHONE";break; case S_DAYS:sub=M.app.ask[L_DAYS].age_min>=0?next_text():"FROM YOUR PHONE";break; default:sub="OPEN"; }
    gfx_text(54,254,24,sub,AL,C_INK); } entry_t e=app_at(sel); if(e.s==S_APP)zone(0,162,SW,142,Z_RUN,e.arg); else zone(0,162,SW,142,Z_GO,e.s); }
static void tile(int n,const char*t,bool on,rgb_t c,int act,int32_t arg){ int x=n%2?207:0,y=66+n/2*86; if(on)gfx_rect(x,y,203,82,c); else gfx_line(x+(n%2?0:30),y+81,x+(n%2?173:203),y+81,2.6f,c); gfx_text(n%2?232:44,y+28,26,t,AL,on?C_INK:c); zone(x,y,203,84,act,arg); }
static void s_control(void){ gfx_clear(); gfx_ghost();
    tile(0,"PHONE",M.set.phone_on,C_G,Z_TOGGLE,T_PHONE); tile(1,"QUIET",M.set.quiet,C_B,Z_TOGGLE,T_QUIET); tile(2,"TORCH",false,C_A,Z_GO,S_TORCH); tile(3,"SAVER",M.set.saver,C_G,Z_TOGGLE,T_SAVER); tile(4,"MUSIC",M.media.playing,C_B,Z_GO,S_MUSIC); tile(5,"SETUP",false,C_P,Z_GO,S_SETTINGS);
    gfx_text(44,346,22,"LIGHT",AL,C_P); gfx_text(366,346,22,fm("%d%%",M.batt),AR,M.batt<=15?C_R:C_G); slide(388,M.set.light,C_A,Z_SLIDE_LIGHT); }
static void s_music(void){ gfx_clear(); gfx_ghost(); head(M.media.playing?"PLAYING":"PAUSED",0,C_B);
    if(!M.media.on){ gfx_clear(); mid(180,28,"NO MUSIC",C_P); mid(240,22,M.phone==P_READY?"START IT ON PHONE":"NO PHONE",C_B); return; }
    gfx_text_fit(205,114,28,M.media.title,AC,C_P,340); gfx_text_fit(205,164,22,M.media.artist,AC,C_G,340);
    int p=M.media.len>0?(int)(M.media.pos*100/M.media.len):0; if(p>100)p=100; gfx_rect(44,216,322,14,C_DK); gfx_rect(44,216,322*p/100,14,C_B); gfx_text(44,246,20,ms((int32_t)(M.media.pos*1000),false),AL,C_P); if(M.media.len>0)gfx_text(366,246,20,ms((int32_t)(M.media.len*1000),false),AR,C_P);
    if(M.media.playing){ gfx_rect(182,306,16,68,C_P); gfx_rect(212,306,16,68,C_P); } else gfx_tri(182,304,182,376,240,340,C_P);
    gfx_tri(106,310,106,370,64,340,C_B); gfx_rect(54,310,5,60,C_B); gfx_tri(304,310,304,370,346,340,C_B); gfx_rect(351,310,5,60,C_B);
    zone(0,290,140,100,UA_MEDIA,4); zone(140,290,130,100,UA_MEDIA,2); zone(270,290,140,100,UA_MEDIA,3);
    if(M.media.vol>=0){ gfx_text(66,428,20,"SOUND",AL,C_G); gfx_rect(170,428,170,20,C_DK); gfx_rect(170,428,(int)(170*M.media.vol),20,C_G); zone(150,404,220,80,Z_SLIDE_VOL,0); } }
static const int TSET[]={1,3,5,10,15,30};
static void s_timer(void){ gfx_clear(); gfx_ghost(); int32_t l=t_now();
    if(l>0){ gfx_ring(205,205,150,10,1,C_D); gfx_ring(205,205,150,10,(float)l/t_len,C_A); const char*s=ms(l+999,false); mid(l>=3600000?184:174,l>=3600000?40:56,s,C_P); two(t_run?"PAUSE":"GO",Z_TIMER_RUN,0,C_A,"STOP",Z_TIMER_STOP,0,C_R); return; }
    head("TIMER",0,C_A); for(int i=0;i<6;i++){ int x=i%3*137,y=98+i/3*136; bool on=t_len==TSET[i]*60000; if(on)gfx_rect(x,y,134,130,C_A); gfx_text(x+67,y+30,40,fm("%d",TSET[i]),AC,on?C_INK:C_P); gfx_text(x+67,y+90,20,"MIN",AC,on?C_INK:C_G); zone(x,y,137,136,Z_TIMER_SET,TSET[i]); }
    one("START",Z_TIMER_AGAIN,0,C_G); }
static void s_timeup(void){ gfx_clear(); gfx_ghost(); gfx_rect(0,0,SW,250,C_R); mid(74,60,"00:00",C_INK); mid(174,26,"TIME IS UP",C_INK); mid(310,24,fm("%d MINUTES",(int)(t_len/60000)),C_P); two("AGAIN",Z_TIMER_AGAIN,0,C_G,"STOP",Z_TIMER_STOP,0,C_R); }
static void s_watch(void){ gfx_clear(); gfx_ghost(); mid(54,24,"STOPWATCH",C_A); mid(108,w_now()>=3600000?48:60,ms(w_now(),true),C_P); gfx_line(40,200,370,200,2,C_D);
    for(int i=0;i<3&&i<nlap;i++){ gfx_text(48,222+i*50,24,fm("LAP %d",nlap-i),AL,C_G); gfx_text(362,222+i*50,24,ms(laps[i],true),AR,C_P); }
    if(w_run)two("LAP",Z_SW_LAP,0,C_G,"STOP",Z_SW_RUN,0,C_R); else two("RESET",Z_SW_RESET,0,C_A,"GO",Z_SW_RUN,0,C_G); }
static void s_steps(void){ gfx_clear(); gfx_ghost(); if(M.steps<0){ mid(220,28,"NO SENSOR",C_R); return; } gfx_ring(205,214,152,14,1,C_D); float p=M.goal?(float)M.steps/M.goal:0; if(p>0)gfx_ring(205,214,152,14,p>1?1:p,C_G); mid(158,M.steps>99999?40:52,fm("%d",M.steps),C_P); mid(236,22,"STEPS",C_G); mid(396,22,fm("GOAL %d",M.goal),C_P); }
static void s_torch(void){ gfx_rect(0,0,SW,SH,0xfffdf2); mid(214,40,"TORCH",C_INK); mid(300,22,"TAP FOR OFF",C_INK); zone(0,0,SW,SH,Z_BACK,0); }
static void s_calc(void){ gfx_clear(); gfx_ghost(); int h=gfx_text_w(c_in,40)<310?40:26; gfx_text(362,40,h,c_in,AR,C_P); if(c_op){ char o[2]={c_op,0}; gfx_text(50,50,22,o,AL,C_A); } gfx_rect(308,100,102,384,0x3a2b18);
    static const char K[]="789/456X123-C0.+"; for(int i=0;i<16;i++){ char s[2]={K[i],0}; int X[]={62,154,246,346}; gfx_text(X[i%4],126+i/4*82,32,s,AC,i%4==3?C_A:K[i]=='C'?C_R:C_P); zone(i%4*103,104+i/4*82,103,82,Z_KEY,K[i]); }
    mid(452,24,"=",C_G); zone(100,430,210,72,Z_KEY,'='); }
static void lst(const char*t,const char*r,rgb_t c){ gfx_clear(); gfx_ghost(); head(t,r,c); }
static void s_settings(void){ lst("SETTINGS",0,C_G); static const struct{const char*n;int s;rgb_t c;}L[]={{"DISPLAY",S_DISPLAY,C_A},{"ALERTS",S_ALERTS,C_G},{"PHONE",S_PHONE,C_B},{"WI-FI",S_WIFI,C_B},{"POWER",S_POWER,C_R},{"UPDATE",S_UPDATE,C_B},{"ABOUT",S_ABOUT,C_P}}; for(int i=0;i<7;i++)row(88+i*54,54,L[i].n,">",L[i].c,false,Z_GO,L[i].s); }
static const char *oo(bool b){ return b?"ON":"OFF"; }
static void s_display(void){ static const char*W[]={"OFF","1 TAP","2 TAPS"}; lst("DISPLAY",0,C_A); gfx_text(40,96,22,"LIGHT",AL,C_G); slide(130,M.set.light,C_A,Z_SLIDE_LIGHT); row(164,54,"SLEEP AFTER",fm("%d S",M.set.sleep_s),C_G,false,Z_SLEEPSEC,0); row(218,54,"TOUCH WAKE",W[M.set.touch%3],C_G,false,Z_TOGGLE,T_TOUCH); row(272,54,"RAISE TO WAKE",oo(M.set.raise),C_G,false,Z_TOGGLE,T_RAISE); row(326,54,"24 HOUR",oo(M.set.h24),C_G,false,Z_TOGGLE,T_H24); row(380,54,"OLD GLASS",oo(M.set.glass),C_A,false,Z_TOGGLE,T_GLASS); }
static void s_alerts(void){ lst("ALERTS",0,C_G); gfx_text(40,110,22,"BUZZ",AL,C_G); slide(148,M.set.buzz,C_A,Z_SLIDE_BUZZ); row(216,72,"QUIET",oo(M.set.quiet),C_B,false,Z_TOGGLE,T_QUIET); wrap(40,316,22,42,"QUIET HOLDS TEXTS. CALLS STILL BUZZ.",334,0,3,C_HINT); }
static void s_phone(void){ static const char*P[]={"OFF","WAITING","JOINING","JOINED"}; lst("PHONE",P[M.phone&3],C_B); row(98,72,"LINK",oo(M.set.phone_on),C_B,false,Z_TOGGLE,T_PHONE); row(170,72,"FORGET PHONE",">",C_R,false,Z_FORGET,0); wrap(40,262,22,42,M.phone==P_READY?M.app.up?"THE PHONE APP IS JOINED TOO.":"FOR WEATHER AND CALENDAR, OPEN THE PHONE APP.":M.phone==P_JOINING?"IPHONE: TAP I BY " OS_NAME ", THEN SHARE NOTIFICATIONS.":"ON IPHONE: OPEN BLUETOOTH, CHOOSE " OS_NAME ".",334,0,3,C_P); one("PAIR",UA_PAIR,0,C_B); }
static void s_power(void){ lst("POWER",fm("%d%%",M.batt),C_G); row(100,78,"SLEEP",0,C_G,false,UA_SLEEP,0); row(178,78,"RESTART",0,C_A,false,UA_RESTART,0); row(256,78,"POWER OFF",0,C_R,false,UA_OFF,0); mid(380,22,M.charging?"CHARGING":M.usb?"PLUGGED IN":"ON BATTERY",C_P); }
static void s_about(void){ gfx_clear(); gfx_ghost(); mid(52,34,OS_NAME,C_P); gfx_line(60,112,350,112,2.6f,C_G); const char*L[][2]={{"VERSION",M.version},{"UP TIME",fm("%d H %d M",(int)(M.up_min/60),(int)(M.up_min%60))},{"FREE MEMORY",fm("%d KB",(int)M.heap_kb)},{"SPEED",M.fps?fm("%d FPS",M.fps):"-"}}; for(int i=0;i<4;i++)row(132+i*62,62,L[i][0],L[i][1],C_G,false,0,0); mid(410,20,"THANKS TO ARMSEB,",C_HINT); mid(440,20,"LILYGO, OPENSTREETMAP",C_HINT); }
static int tx=-1,ty; static void s_test(void){ gfx_rect(0,0,SW,SH,0); static const struct{int in,r;rgb_t c;}Q[]={{0,84,C_R},{7,77,C_G},{4,96,C_B},{12,100,C_A}};
    for(int q=0;q<4;q++){ int i=Q[q].in,r=Q[q].r; rgb_t c=Q[q].c; gfx_line(i+r,i+1,SW-1-i-r,i+1,2,c);gfx_line(i+r,SH-2-i,SW-1-i-r,SH-2-i,2,c);gfx_line(i+1,i+r,i+1,SH-1-i-r,2,c);gfx_line(SW-2-i,i+r,SW-2-i,SH-1-i-r,2,c);
        for(int k=0;k<4;k++){ float cx=k&1?SW-1-i-r:i+r,cy=k&2?SH-1-i-r:i+r; float px=0,py=0; for(int a=0;a<=12;a++){ float t=a*1.5708f/12,x=cx+(k&1?1:-1)*(r-1)*cosf(t),y=cy+(k&2?1:-1)*(r-1)*sinf(t); if(a)gfx_line(px,py,x,y,2,c); px=x;py=y; } } }
    mid(96,20,"SIZE 20: READ ME",C_P); mid(136,22,"SIZE 22: READ ME",C_P); mid(180,24,"SIZE 24: READ ME",C_P); mid(228,28,"SIZE 28: OK?",C_P);
    gfx_rect(65,290,70,40,C_R);gfx_rect(135,290,70,40,C_A);gfx_rect(205,290,70,40,C_G);gfx_rect(275,290,70,40,C_B); mid(356,20,tx<0?"TOUCH ANYWHERE":fm("X %d  Y %d",tx,ty),C_P); mid(396,20,"SWIPE RIGHT: BACK",C_HINT); if(tx>=0)gfx_ring(tx,ty,18,3,1,C_P); }
static void s_call(void){ gfx_clear(); gfx_ghost(); mid(70,24,"CALLING",C_G); gfx_text_fit(205,150,gfx_text_w(M.caller,40)<330?40:28,M.caller,AC,C_P,340); static const int8_t H[]={8,14,30,12,40,22,52,18,36,60,28,44,16,34,10,24,8}; for(int i=0;i<17;i++)gfx_line(77+i*16,280-H[i]/2,77+i*16,280+H[i]/2,3,C_A);
    if(M.call_no){ gfx_rect(0,372,203,96,C_R); gfx_text(112,407,25,"REFUSE",AC,C_INK); zone(0,360,205,142,Z_CALL,0); } if(M.call_yes){ gfx_rect(207,372,203,96,C_G); gfx_text(298,407,25,"ANSWER",AC,C_INK); zone(205,360,205,142,Z_CALL,1); } }
static void s_passkey(void){ gfx_clear(); gfx_ghost(); mid(70,24,"TYPE ON PHONE",C_G); mid(180,52,fm("%03d %03d",(int)(M.passkey/1000),(int)(M.passkey%1000)),C_P); mid(290,22,"KEEP PHONES CLOSE",C_HINT); one("CLOSE",Z_BACK,0,C_R); }
static char net_id[33],net_name[34],k_buf[161]; static int k_set=-1;
const char *ui_net_id(void){ return net_id; } const char *ui_net_key(void){ return k_buf; } const char *ui_say_text(void){ return k_buf; }
static const char *const KS[12]={"abcABC","defDEF","ghiGHI","jklJKL","mnoMNO","pqrsPQRS","tuvTUV","wxyzWXYZ","1234567890",".-_!?,:;'\"/\\","@#$%&*+=()<>","[]{}|~^` "};
static const char *const KN[12]={"ABC","DEF","GHI","JKL","MNO","PQRS","TUV","WXYZ","123",".-_?!","@#$%","[ ]{ }"};
static ui_ap_t *ap_find(const char*id){ for(int i=0;i<M.net.n;i++)if(!strcmp(M.net.ap[i].id,id))return &M.net.ap[i]; return 0; }
static bool net_here(const char*id){ return id[0]&&!strcmp(M.net.id,id); }
static const char *net_word(const ui_ap_t*a){ if(net_here(a->id)){ if(M.net.state==W_UP)return "JOINED"; if(M.net.state==W_JOINING)return "JOINING"; if(M.net.error==1)return "WRONG KEY"; if(M.net.error)return "NO LUCK"; } return a->saved?"SAVED":a->lock?"LOCK":"OPEN"; }
static void s_wifi(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_WIFI],first=o/62;
    if(!M.net.n){ mid(210,26,M.net.error==4?"NO MEMORY":M.net.state==W_IDLE||M.net.state==W_UP?"NONE FOUND":"LOOKING",M.net.error==4?C_R:C_P); }
    for(int i=first;i<M.net.n&&i<first+5;i++){ int y=92+i*62-o; const ui_ap_t*a=&M.net.ap[i]; if(y>=70&&y<=336)row(y,62,a->name,net_word(a),C_B,net_here(a->id)&&M.net.state>=W_JOINING,Z_NET,i); }
    gfx_rect(0,0,SW,84,C_BG); head("WI-FI",M.net.state==W_UP?"ON":M.net.state==W_JOINING?"JOINING":M.net.state==W_IDLE?"":"LOOKING",C_B); gfx_rect(0,384,SW,118,C_BG); one("LOOK AGAIN",UA_NET_SCAN,0,C_B); }
static const char *shown(const char*s){ static __thread char o[66]; int k=0; for(;*s&&k<65;s++)o[k++]=*s=='0'?1:*s==' '?2:*s; o[k]=0; return o; }
static const char *new_word(void); static void keys(int say){ gfx_clear(); gfx_ghost(); gfx_text_fit(205,38,22,say==1?"YOUR TEXT":say==2?new_word():say?"NOTE TO LEAVE":net_name,AC,C_B,270);
    gfx_rect(44,74,322,52,C_DK); int kl=(int)strlen(k_buf); const char*t=shown(k_buf+(kl>60?kl-60:0)); while(*t&&gfx_text_w(t,26)>280)t++; if(*t)gfx_text(56,86,26,t,AL,C_P); int x=56+(*t?gfx_text_w(t,26)+8:0); gfx_rect(x,84,12,32,C_A);
    if(!*k_buf)gfx_text(84,90,20,say?"PICK LETTERS":"PASSWORD",AL,C_HINT);
    if(k_set<0){ for(int i=0;i<12;i++){ int kx=i%3*137,y=134+i/3*62; gfx_rect(kx,y,134,58,C_DK); gfx_text(kx+67,y+18,22,say&&i==11?"SPACE":KN[i],AC,i<8?C_P:C_A); if(say&&i==11)zone(kx,y,137,62,Z_KEYIN,' '); else zone(kx,y,137,62,Z_KSET,i); }
        two("DELETE",Z_KDEL,0,C_R,say?"NEXT":"JOIN",say>1?Z_TYPED:say?Z_WNEXT:Z_KJOIN,0,C_B); return; }
    const char*s=KS[k_set]; int n=(int)strlen(s),c=k_set<8?n/2:k_set==8?5:n>9?4:3,rows=(n+c-1)/c,h=248/rows; if(h>124)h=124;
    for(int i=0;i<n;i++){ int kx=i%c*SW/c,kw=SW/c,y=134+i/c*h; char b[2]={s[i],0}; gfx_rect(kx,y,kw-3,h-4,C_DK); gfx_text(kx+kw/2,y+h/2-17,32,shown(b),AC,C_P); zone(kx,y,kw,h,Z_KEYIN,s[i]); }
    two("DELETE",Z_KDEL,0,C_R,"BACK",Z_KSET,-1,C_G); }
static void s_keys(void){ keys(0); } static void s_write(void){ keys(1); } static void s_tapname(void){ keys(2); } static void s_dropnew(void){ keys(3); }
static void s_net(void){ gfx_clear(); gfx_ghost(); const ui_ap_t*a=ap_find(net_id); head("NETWORK",0,C_B); gfx_text_fit(205,130,30,net_name,AC,C_P,340);
    bool up=net_here(net_id)&&M.net.state==W_UP; mid(200,24,a?net_word(a):"NOT HERE",up?C_G:C_A); if(a){ for(int i=0;i<4;i++)gfx_rect(149+i*30,320-i*18,20,18+i*18,i<a->bars?C_B:C_D); }
    if(up)one("FORGET",UA_NET_FORGET,0,C_R); else two("FORGET",UA_NET_FORGET,0,C_R,"JOIN",UA_NET_JOIN,0,C_B); }
static void s_update(void){ static const char*const E[]={"","NO WI-FI","NO ANSWER","NOTHING THERE","TOO BIG","BAD COPY","LOW BATTERY","NO ROOM","LINE WAS CUT"};
    gfx_clear(); gfx_ghost(); int s=M.upd.state; if(s!=U_LOADING&&s!=U_READY)head("UPDATE",0,C_B);
    if(s==U_LOADING||s==U_READY){ mid(80,26,s==U_READY?"STARTING":"INSTALLING",C_B); int p=s==U_READY?100:M.upd.percent; mid(158,64,fm("%d%%",p),C_P); gfx_rect(44,270,322,34,C_DK); gfx_rect(44,270,322*p/100,34,C_B); mid(346,22,"KEEP IT CLOSE",C_A); return; }
    if(s==U_FOUND){ mid(120,24,"NEW VERSION",C_G); mid(168,48,M.upd.version,C_P); mid(254,22,fm("YOU HAVE %s",M.version),C_P); mid(300,22,M.batt<20&&!M.usb?"CHARGE IT FIRST":"KEEP IT CHARGED",C_A); two("LATER",Z_BACK,0,C_G,"INSTALL",UA_UPDATE_GO,0,C_B); return; }
    mid(130,48,M.version,C_P); mid(210,22,"INSTALLED",C_G);
    if(s==U_CHECKING){ mid(290,24,"LOOKING",C_A); return; }
    if(s==U_CURRENT)mid(290,24,"UP TO DATE",C_G); else if(s==U_FAILED)mid(290,24,E[M.upd.error<9?M.upd.error:0],C_R); else if(M.upd.went_back){ mid(280,22,"LAST UPDATE FAILED.",C_R); mid(318,22,"OLD ONE IS BACK.",C_P); }
    one("LOOK FOR ONE",UA_UPDATE_CHECK,0,C_B); }
static int item; static ui_item_t *it(void){ return item>=0&&item<ui_item_count?&ui_items[item]:0; }
static const char*const SE[]={"","NO WI-FI","NO ANSWER","BAD COPY","NO CARD","CARD FULL","CARD ERROR"};
static const char *shop_word(void){ return !M.shop.card?"NO CARD":M.shop.state==H_LOOKING?"LOOKING":M.shop.state==H_GETTING?fm("%d%%",M.shop.percent):M.shop.error?SE[M.shop.error<7?M.shop.error:6]:""; }
enum { SH_ALL=-1,SH_NEWER=-2,SH_HERE=-3 }; static int shelf=SH_ALL;
static bool on_shelf(const ui_item_t*a,int k){ return k==SH_ALL||(k==SH_HERE&&a->here)||(k==SH_NEWER&&a->here&&a->latest>a->version)||(k>=0&&a->kind==k); }
static int shelf_n(int k){ int n=0; for(int i=0;i<ui_item_count;i++)n+=on_shelf(&ui_items[i],k); return n; }
static int shelf_at(int i){ static const int8_t O[]={SH_NEWER,SH_ALL,SH_HERE,0,1,2,3,4,5,6}; for(int k=0;k<10;k++)if(shelf_n(O[k])&&!i--)return O[k]; return -9; }
static int shelves(void){ int n=0; while(n<10&&shelf_at(n)!=-9)n++; return n; }
static const char *shelf_name(int k){ return k==SH_ALL?"ALL":k==SH_HERE?"ON THE WATCH":k==SH_NEWER?"UPDATES":run_kinds[k%RUN_KINDS]; }
static void s_shop(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_SHOP],first=o/62,n=shelves();
    if(!M.shop.card){ mid(180,30,"NO CARD",C_R); mid(236,22,"APPS LIVE ON AN",C_P); mid(276,22,"SD CARD.",C_P); } else if(!ui_item_count)mid(210,26,M.shop.state==H_LOOKING?"LOOKING":"NONE YET",C_P);
    else for(int i=first;i<n&&i<first+5;i++){ int y=92+i*62-o,k=shelf_at(i); if(y>=70&&y<=336)row(y,62,shelf_name(k),fm("%d",shelf_n(k)),k==SH_NEWER?C_A:k<0?C_B:C_G,false,Z_SHELF,k); }
    gfx_rect(0,0,SW,84,C_BG); head("APPS",ui_item_count||M.shop.card?shop_word():0,C_B); gfx_rect(0,384,SW,118,C_BG); one("LOOK AGAIN",UA_SHOP_LOOK,0,C_B); }
static void s_shelf(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_SHELF],first=o/62,j=0; if(!shelf_n(shelf))mid(210,26,"NONE LEFT",C_P);
    for(int i=0;i<ui_item_count;i++){ const ui_item_t*a=&ui_items[i]; if(!on_shelf(a,shelf))continue; int y=92+j*62-o; if(j++<first||y<70||y>440)continue; row(y,62,a->name,!a->here?"GET":a->latest>a->version?"NEWER":"HERE",RC[a->color&7],false,Z_ITEM,i); }
    gfx_rect(0,0,SW,84,C_BG); head(shelf_name(shelf),fm("%d",shelf_n(shelf)),C_B); }
static void s_item(void){ gfx_clear(); gfx_ghost(); const ui_item_t*a=it(); if(!a){ mid(236,28,"GONE",C_P); return; } rgb_t c=RC[a->color&7]; head("APP",a->latest>0||a->here?fm("V%d",a->here?a->version:a->latest):0,c); gfx_text_fit(205,96,36,a->name,AC,C_P,330); if(a->author[0])gfx_text_fit(205,142,20,fm("BY %s",a->author),AC,C_HINT,330);
    wrap(44,176,22,38,a->about,326,0,3,c); const char*w=shop_word(); if(*w)mid(312,24,w,M.shop.error||!M.shop.card?C_R:C_A);
    if(M.shop.state==H_GETTING){ gfx_rect(44,350,322,18,C_DK); gfx_rect(44,350,322*M.shop.percent/100,18,C_B); return; }
    if(!a->here)one("GET",UA_SHOP_GET,item,C_B); else if(a->latest>a->version)two("REMOVE",UA_SHOP_DROP,item,C_R,"UPDATE",UA_SHOP_GET,item,C_B); else two("REMOVE",UA_SHOP_DROP,item,C_R,"OPEN",Z_RUN,item,C_G); }
enum { R_NONE,R_LOADING,R_ON,R_BAD }; static int r_state; static char r_name[21],r_err[48]; static uint64_t r_beat;
void (*ui_exec)(void(*)(void*),void*); typedef struct { int what,a,b; const char*s; } job_t; enum { J_OPEN,J_CLOSE,J_PRESS,J_TOUCH,J_TICK,J_DRAW };
static void job(void*p){ job_t*j=p; switch(j->what){ case J_OPEN:run_open(j->s,(size_t)j->a);break; case J_CLOSE:run_close();break; case J_PRESS:run_press(j->a);break; case J_TOUCH:run_touch(j->a,j->b);break; case J_TICK:run_tick();break; default:run_draw(); } }
static void app_do(int what,int a,int b,const char*s){ job_t j={what,a,b,s}; if(ui_exec)ui_exec(job,&j); else job(&j); r_beat=now; dirty=true; gen++; }
bool ui_app_open(void){ return r_state==R_ON; }
void ui_app_loaded(const char*s,int n,const char*data,const char*e){ if(r_state!=R_LOADING)return; if(!s){ r_state=R_BAD; snprintf(r_err,sizeof r_err,"%s",e?e:"CANNOT READ IT"); dirty=true; gen++; return; } r_state=R_ON; run_data_set(data); app_do(J_OPEN,n,0,s); }
static void app_stop(void){ if(r_state==R_ON)app_do(J_CLOSE,0,0,0); r_state=R_NONE; }
static void s_app(void){ gfx_clear(); gfx_ghost(); const char*e=r_state==R_ON?run_error():""; const run_list_t*l=r_state==R_ON?run_list():0;
    if(r_state==R_BAD||*e){ head(r_name,0,C_R); mid(120,28,r_state==R_BAD?"CANNOT OPEN":"APP STOPPED",C_R); static __thread char up[120]; gfx_plain(up,sizeof up,r_state==R_BAD?r_err:e); wrap(44,186,22,38,up,326,0,4,C_P); one("CLOSE",Z_BACK,0,C_R); return; }
    if(!l||r_state!=R_ON){ mid(220,28,"OPENING",C_P); return; }
    zone(0,0,SW,SH,Z_APPTOUCH,0);
    for(int i=0;i<l->ops;i++){ const run_op_t*o=&l->op[i]; rgb_t c=RC[o->color&7]; const char*t=l->text+o->text;
        switch(o->op){ case OP_BOX:gfx_rect(o->x,o->y,o->w,o->h,c);break; case OP_LINE:gfx_line(o->x,o->y,o->w,o->h,o->a<1?1:o->a>40?40:o->a,c);break; case OP_DISC:if(o->a>0)gfx_disc(o->x,o->y,o->a,c);break; case OP_RING:if(o->w>0&&o->a>0)gfx_ring(o->x,o->y,o->w,o->a,o->b,c);break;
        case OP_TEXT:gfx_text_fit(o->x,o->y,o->h,t,o->align,c,390);break; case OP_KEY:gfx_rect(o->x,o->y,o->w,o->h,c); gfx_text_fit(o->x+o->w/2,o->y+o->h/2-14,26,t,AC,o->color==RC_BG||o->color==RC_DARK||o->color==RC_DIM?C_P:C_INK,o->w-12); zone(o->x,o->y,o->w,o->h,Z_APPKEY,o->id);break; } } }
static const char *far_text(float m){ float mi=m/1609.344f; return mi<.19f?fm("%d FT",(int)(m*3.28084f)):mi<10?fm("%.2f MI",mi):fm("%.0f MI",mi); }
static void s_gps(void){ gfx_clear(); gfx_ghost(); bool w=M.gps.walking; head(w?"WALK":"GPS",!M.gps.on?"OFF":M.gps.fix?(M.gps.hdop<2?"GOOD":"WEAK"):"LOOKING",C_G);
    if(!M.gps.on){ mid(118,30,"GPS IS OFF",C_P); if(M.gps.walk_s>0){ mid(178,22,"LAST WALK",C_G); mid(216,34,far_text(M.gps.walk_m),C_P); mid(272,24,ms(M.gps.walk_s*1000,false),C_P); mid(320,22,M.gps.saved==1?"SAVED ON THE CARD":M.gps.saved==2?"NOT SAVED: NO CARD":"",M.gps.saved==2?C_R:C_G); } else wrap(44,190,22,40,"IT NEEDS OPEN SKY. THE FIRST TIME CAN TAKE A FEW MINUTES.",330,0,4,C_HINT); one("TURN ON",UA_GPS,1,C_G); return; }
    if(w){ mid(98,50,far_text(M.gps.walk_m),C_P); mid(166,26,ms(M.gps.walk_s*1000,false),C_A); }
    if(!M.gps.fix){ int y=w?214:104; mid(y,26,M.gps.seen?fm("%d SATELLITES",M.gps.view):M.gps.on_s>8?"NO ANSWER":"STARTING",C_P); if(!w)mid(y+42,22,fm("FOR %s",ms(M.gps.on_s*1000,false)),C_G); int b=w?360:350; for(int i=0;i<12;i++){ int h=M.gps.snr[i]*2; if(h>104)h=104; gfx_rect(53+i*26,b-h-3,18,h+3,M.gps.snr[i]>=30?C_G:h?C_A:C_D); } }
    else { int y=w?216:104,h=w?24:32,g=w?38:52; mid(y,h,fm("%.5f %c",fabs(M.gps.lat),M.gps.lat<0?'S':'N'),C_P); mid(y+g,h,fm("%.5f %c",fabs(M.gps.lon),M.gps.lon<0?'W':'E'),C_P); y+=2*g+(w?4:16);
        gfx_text(48,y,22,"SPEED",AL,C_G); gfx_text(362,y,22,fm("%.1f MPH",M.gps.kmh<1?0:M.gps.kmh/1.609344f),AR,C_P); gfx_text(48,y+38,22,"HEIGHT",AL,C_G); gfx_text(362,y+38,22,isnan(M.gps.alt_m)?"-":fm("%d FT",(int)lroundf(M.gps.alt_m*3.28084f)),AR,C_P); if(!w){ gfx_text(48,y+76,22,"SATELLITES",AL,C_G); gfx_text(362,y+76,22,fm("%d",M.gps.used),AR,C_P); } }
    if(w)one("END WALK",UA_WALK,0,C_R); else two("TURN OFF",UA_GPS,0,C_R,"WALK",UA_WALK,1,C_G); }
static void map_key(int x,int y,const char*t,int v){ gfx_rect(x,y,62,62,C_DK); gfx_text(x+31,y+17,28,t,AC,C_G); zone(x-8,y-6,78,74,UA_MAP,v); }
static void s_map(void){ static const char*const T[]={"","NO PHONE","UPDATE PHONE APP","NO ANSWER"}; bool on=M.map.have&&ui_map;
    if(on)gfx_image(ui_map); else { gfx_clear(); gfx_ghost(); mid(150,28,"MAP",C_A); mid(208,22,!M.map.ready&&M.map.have?"NO MEMORY":M.gps.on?"LOOKING FOR YOU":"STARTING",C_P); wrap(44,262,22,40,M.app.up?"GO OUTSIDE, OR WAIT FOR THE PHONE.":"OPEN THE PHONE APP TO GET MAPS.",330,0,3,C_HINT); return; }
    float cy=M.map.ahead?330:SH/2,h=M.map.ahead||M.map.heading<0?0:M.map.heading,c=cosf(h),s=sinf(h); rgb_t k=M.map.fix?C_P:C_HINT;
    if(M.map.heading<0||!M.map.fix){ gfx_disc(205,cy,13,C_BG); if(M.map.fix)gfx_disc(205,cy,9,k); else gfx_ring(205,cy,9,3,1,k); }
    else for(int i=0;i<2;i++){ float r=i?1:1.35f,o=i?0:1; float P[4][2]={{0,-19*r-o},{13*r,14*r+o},{0,7*r},{-13*r,14*r+o}}; float q[4][2]; for(int j=0;j<4;j++){ q[j][0]=205+P[j][0]*c-P[j][1]*s; q[j][1]=cy+P[j][0]*s+P[j][1]*c; } rgb_t f=i?k:C_BG; gfx_tri(q[0][0],q[0][1],q[1][0],q[1][1],q[2][0],q[2][1],f); gfx_tri(q[0][0],q[0][1],q[2][0],q[2][1],q[3][0],q[3][1],f); }
    if(M.map.road[0]){ int z=gfx_text_w(M.map.road,24)>240?20:24,w=gfx_text_w(M.map.road,z); if(w>240)w=240; gfx_rect(205-w/2-12,26,w+24,44,C_BG); gfx_text_fit(205,48-z/2,z,M.map.road,AC,C_P,240); }
    const char*t=M.map.left&&M.map.trouble?T[M.map.trouble&3]:M.map.left?fm("LOADING %d",M.map.left):!M.map.fix?"LOOKING FOR GPS":0;
    if(t){ int w=gfx_text_w(t,20); gfx_rect(205-w/2-10,78,w+20,34,C_BG); mid(85,20,t,M.map.trouble&&M.map.left?C_R:C_A); }
    if(M.map.fix){ const char*v=fm("%d",M.gps.kmh<2?0:(int)lroundf(M.gps.kmh/1.609344f)); int w=gfx_text_w(v,44),u=gfx_text_w("MPH",20),l=205-(w+u+10)/2; gfx_rect(l-14,418,w+u+38,62,C_BG); gfx_text(l,427,44,v,AL,C_P); gfx_text(l+w+10,450,20,"MPH",AL,C_G); }
    map_key(338,176,"+",1); map_key(338,254,"-",2); map_key(10,254,M.map.north?"N":"UP",3); }
static uint32_t post_id; static ui_post_t *post(void){ for(int i=0;i<ui_post_n;i++)if(ui_posts[i].id==post_id)return &ui_posts[i]; return 0; }
static int ch_sel=-1,say_to; static bool mine_ch(const ui_post_t*p){ return ch_sel<0||p->chan==ch_sel; } static int shown_n(void){ int n=0; for(int i=0;i<ui_post_n;i++)n+=mine_ch(&ui_posts[i]); return n; }
static const char *ch_name(int i){ return i>=0&&i<M.radio.chans?M.radio.chan[i].name:"ALL CHANNELS"; } static const char *mesh_word(void){ return M.radio.net?"MESHCORE":"MESHTASTIC"; }
static const char*const PW[]={"SENDING","SENT","HEARD","NO ONE NEAR"};
static void s_radio(void){ gfx_clear(); gfx_ghost(); int st=M.radio.state; if(ch_sel>=M.radio.chans)ch_sel=-1;
    if(st!=RS_ON&&st!=RS_STARTING){ head("RADIO",0,C_R); mid(104,30,st==RS_FAILED?"NO ANSWER":"RADIO IS OFF",st==RS_FAILED?C_R:C_P); wrap(44,158,22,38,"TEXT RADIOS NEARBY. NO PHONE OR WI-FI.",330,0,3,C_HINT); mid(254,20,"TURN ON WITH",C_G); row(286,58,"MESHTASTIC",M.radio.net==0?"LAST USED":"",C_R,false,UA_RADIO,2); row(344,58,"MESHCORE",M.radio.net==1?"LAST USED":"",C_B,false,UA_RADIO,3); return; }
    int o=(int)scroll[S_RADIO],first=o/62,k=0,n=shown_n(); if(!n){ mid(196,30,st==RS_ON?"LISTENING":"STARTING",C_P); mid(256,22,fm("%d RADIOS HEARD",ui_peer_n),C_G); mid(296,22,"NO TEXTS YET",C_HINT); }
    for(int i=0;i<ui_post_n;i++){ const ui_post_t*p=&ui_posts[i]; if(!mine_ch(p))continue; int y=148+(k++)*62-o; if(k<=first||y>384)continue; if(y>=130&&y<=336)row(y,62,p->mine?p->text:p->from,p->mine?PW[p->state&3]:p->hh>=0?clk(p->hh,p->mm):"",p->mine?C_G:p->direct?C_A:C_R,p->fresh,Z_POST,(int32_t)p->id); }
    gfx_rect(0,0,SW,146,C_BG); head(mesh_word(),fm("%d",n),C_R); row(88,54,ch_name(ch_sel),">",C_B,false,Z_GO,S_CHANS); gfx_rect(0,384,SW,118,C_BG); two("NEARBY",Z_GO,S_PEERS,C_B,"SEND",Z_SAY,ch_sel<0?0:ch_sel,C_R); }
static void s_chans(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_CHANS],first=o/62,n=M.radio.chans; for(int i=first;i<=n&&i<first+5;i++){ int y=92+i*62-o,c=i-1; if(y<70||y>336)continue; int f=c<0?M.radio.fresh:M.radio.chan[c].fresh; row(y,62,ch_name(c),f?fm("%d NEW",f):c<0?"":M.radio.chan[c].open?"OPEN":"PRIVATE",c<0?C_P:M.radio.chan[c].open?C_R:C_G,c==ch_sel,Z_CHAN,c); }
    if(n<3)wrap(44,n<2?250:306,20,34,"ADD CHANNELS IN THE PHONE APP.",330,0,2,C_HINT); gfx_rect(0,0,SW,84,C_BG); head("CHANNELS",0,C_R); gfx_rect(0,384,SW,118,C_BG); one(M.radio.net?"USE MESHTASTIC":"USE MESHCORE",UA_RADIO,M.radio.net?2:3,C_B); }
static void s_post(void){ gfx_clear(); gfx_ghost(); const ui_post_t*p=post(); if(!p){ mid(236,28,"GONE",C_P); return; } gfx_text_fit(48,48,28,p->from,AL,C_P,p->hh>=0?216:310); if(p->hh>=0)gfx_text(362,51,22,clk(p->hh,p->mm),AR,C_R);
    int skip=(int)(scroll[S_POST]/44),L=wrap(40,104,24,44,p->text,334,skip,5,C_P); int mx=(L-5)*44; if(mx<0)mx=0; if(scroll[S_POST]>mx)scroll[S_POST]=mx; if(L>skip+5)gfx_tri(195,324,215,324,205,334,C_A);
    mid(338,22,p->mine?p->state==PS_HEARD?"PASSED ON BY OTHERS":p->state==PS_ALONE?"NO ONE PASSED IT ON":PW[p->state&3]:p->direct?"ONLY TO YOU":p->hops?fm("%d HOP%s AWAY",p->hops,p->hops>1?"S":""):"HEARD DIRECTLY",C_G); if(M.radio.chans>1)gfx_text(205,366,20,ch_name(p->chan),AC,C_B); two("LATER",Z_BACK,0,C_G,p->mine?"SEND":"ANSWER",Z_SAY,p->chan,C_R); }
static void s_peers(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_PEERS],first=o/62; if(!ui_peer_n)mid(210,26,"NONE HEARD YET",C_P);
    for(int i=first;i<ui_peer_n&&i<first+5;i++){ int y=92+i*62-o; const ui_peer_t*p=&ui_peers[i]; if(y>=70&&y<=336)row(y,62,p->name,p->far_m>=0?far_text(p->far_m):p->ago_min<1?"NOW":p->ago_min<60?fm("%d MIN",p->ago_min):fm("%d H",p->ago_min/60),p->hops?C_B:C_G,false,0,0); }
    gfx_rect(0,0,SW,84,C_BG); head("NEARBY",fm("%d",ui_peer_n),C_B); gfx_rect(0,384,SW,118,C_BG); one("RADIO OFF",UA_RADIO,0,C_R); }
static const char*const QUICK[]={"Hello out there","Anyone out there?","Can you hear me?","On my way","Yes","Thank you"};
static void s_say(void){ lst("SEND",0,C_R); row(88,54,"TYPE IT",">",C_A,false,Z_GO,S_WRITE); for(int i=0;i<6;i++)row(142+i*54,54,QUICK[i],0,C_P,false,Z_PICK,i); }
static void s_tell(void){ gfx_clear(); gfx_ghost(); if(say_to>=M.radio.chans)say_to=0; bool open=M.radio.chan[say_to].open; gfx_text_fit(44,42,24,fm("TO %s",ch_name(say_to)),AL,C_R,322); gfx_line(30,80,380,80,2.4f,C_R); wrap(40,102,24,40,k_buf,334,0,5,C_P); mid(316,20,open?"ANYONE NEAR CAN READ IT":"PRIVATE CHANNEL",open?C_A:C_G); if(M.radio.chans>1){ mid(352,22,"CHANGE CHANNEL",C_B); zone(0,306,SW,78,Z_SAYTO,0); } two("BACK",Z_BACK,0,C_G,"SEND",UA_SAY,0,C_R); }
static const char*const LE[]={"","PHONE SAYS NO","NO INTERNET","TOO BIG","NO LOCATION","NO ANSWER","NO ANSWER"};
static bool from_phone(int i,const char*t,rgb_t c){ int e=M.app.ask[i].error; bool busy=M.app.ask[i].state==L_ASKING; if(M.app.ask[i].age_min>=0)return true; head(t,0,c);
    if(!M.app.up){ mid(130,28,M.phone==P_READY?"NO PHONE APP":"NO PHONE",C_R); wrap(44,196,22,40,"THIS COMES FROM THE " OS_NAME " APP. OPEN IT ON YOUR PHONE ONCE.",330,0,4,C_P); return false; }
    mid(150,28,busy?"ASKING":e?LE[e<7?e:6]:"READY",e?C_R:C_P); if(e==L_NOT_ALLOWED||e==L_NO_PLACE)wrap(44,216,22,40,"ALLOW IT IN THE PHONE APP, THEN ASK AGAIN.",330,0,3,C_P); one("ASK AGAIN",UA_ASK,i,c); return false; }
static const char *asked(int i,const char*ok){ int e=M.app.ask[i].error; return M.app.ask[i].state==L_ASKING?"ASKING":e?LE[e<7?e:6]:ok; }
static void s_weather(void){ gfx_clear(); gfx_ghost(); if(!from_phone(L_WEATHER,"WEATHER",C_B))return; const ui_weather_t*w=&ui_weather;
    const char*r=clk(w->hh,w->mm); gfx_text_fit(48,42,24,w->place[0]?w->place:"WEATHER",AL,C_B,310-gfx_text_w(r,22)); gfx_text(366,43,22,r,AR,C_P); gfx_line(30,80,380,80,2.4f,C_B);
    gfx_text(44,100,64,fm("%d",w->temp),AL,C_P); int x=60+gfx_text_w(fm("%d",w->temp),64); gfx_text_fit(x<176?176:x,100,26,sky(w->code),AL,skyc(w->code),366-(x<176?176:x)); gfx_text_fit(x<176?176:x,142,22,fm("FEELS %d",w->feels),AL,C_G,366-(x<176?176:x));
    int k=-1; for(int i=0;i<w->hours;i++)if(w->hour[i].rain>=40){ k=i; break; } const char*st=asked(L_WEATHER,k<0?fm("WIND %d %s",w->wind,w->metric?"KM/H":"MPH"):fm("%s %d%% AT %s",(w->hour[k].code>=71&&w->hour[k].code<=77)||w->hour[k].code==85||w->hour[k].code==86?"SNOW":"RAIN",w->hour[k].rain,clk(w->hour[k].hh,0))); mid(190,22,st,k<0?C_G:C_A);
    for(int i=0;i<3&&i<w->days;i++){ const ui_day_t*d=&w->day[i]; int y=234+i*46; gfx_text(44,y,24,WD[d->wday%7],AL,C_G); gfx_text_fit(116,y,22,sky(d->code),AL,skyc(d->code),140); gfx_text(310,y,24,fm("%d",d->high),AR,C_P); gfx_text(366,y,24,fm("%d",d->low),AR,C_HINT); }
    two("HOURS",Z_GO,S_HOURS,C_G,"REFRESH",UA_ASK,L_WEATHER,C_B); }
static void s_hours(void){ gfx_clear(); gfx_ghost(); const ui_weather_t*w=&ui_weather; int o=(int)scroll[S_HOURS],first=o/62; if(!w->hours)mid(210,26,"NOTHING YET",C_P);
    for(int i=first;i<w->hours&&i<first+7;i++){ int y=92+i*62-o; const ui_hour_t*h=&w->hour[i]; if(y<70||y>410)continue; gfx_text(44,y+17,24,clk(h->hh,0),AL,C_G); gfx_text_fit(136,y+18,22,h->rain>=20?fm("%s %d%%",h->code>=95?"STORM":(h->code>=71&&h->code<=77)||h->code>=85?"SNOW":"RAIN",h->rain):sky(h->code),AL,skyc(h->code),168); gfx_text(362,y+17,24,fm("%d",h->temp),AR,C_P); }
    gfx_rect(0,0,SW,84,C_BG); head("HOURS",w->metric?"C":"F",C_B); }
static int event_i;
static void s_days(void){ gfx_clear(); gfx_ghost(); if(!from_phone(L_DAYS,"CALENDAR",C_A))return; int o=(int)scroll[S_DAYS],first=o/62,nx=next_event(); if(!ui_event_n){ mid(180,28,"NOTHING PLANNED",C_P); mid(236,22,"FOR 7 DAYS",C_G); }
    for(int i=first;i<ui_event_n&&i<first+5;i++){ int y=92+i*62-o; const ui_event_t*e=&ui_events[i]; if(y>=70&&y<=336)row(y,62,e->what[0]?e->what:"BUSY",when(e),over(e)?C_HINT:today(e)?C_A:C_B,i==nx,Z_EVENT,i); }
    gfx_rect(0,0,SW,84,C_BG); head("CALENDAR",M.app.ask[L_DAYS].state==L_ASKING?"ASKING":M.app.ask[L_DAYS].error?"FAILED":fm("%s %d",WD[M.wday%7],M.day),C_A); gfx_rect(0,384,SW,118,C_BG); one("REFRESH",UA_ASK,L_DAYS,C_A); }
static void s_event(void){ gfx_clear(); gfx_ghost(); if(event_i>=ui_event_n){ mid(236,28,"GONE",C_P); return; } const ui_event_t*e=&ui_events[event_i]; rgb_t c=today(e)?C_A:C_B; head(today(e)?"TODAY":fm("%s %d",WD[e->wday%7],e->day),0,c);
    if(e->from<0)mid(108,34,"ALL DAY",c); else mid(108,34,e->to>e->from?fm("%s - %s",clk(e->from/60,e->from%60),clk(e->to/60%24,e->to%60)):clk(e->from/60,e->from%60),c); int n=wrap(44,172,26,42,e->what[0]?e->what:"BUSY",326,0,3,C_P); if(n>3)n=3; wrap(44,184+n*42,22,36,e->where,326,0,n>2?1:2,C_G); one("BACK",Z_BACK,0,C_G); }
static bool urgent(int s); static void finish(void);
#include "near.h"
static void (*const DRAW[S_COUNT])(void)={s_face,s_notes,s_note,s_apps,s_control,s_music,s_timer,s_timeup,s_watch,s_steps,s_torch,s_calc,s_settings,s_display,s_alerts,s_phone,s_power,s_about,s_test,s_call,s_passkey,s_wifi,s_keys,s_net,s_update,s_shop,s_item,s_app,s_gps,s_radio,s_post,s_peers,s_say,s_write,s_tell,s_weather,s_hours,s_days,s_event,s_chans,s_map,s_taps,s_pick,s_tapapp,s_tapmin,s_tapname,s_tapone,s_tapped,s_tapno,s_find,s_pack,s_share,s_wire,s_trip,s_drops,s_drop,s_dropnew,s_dropto,s_shelf};
#define ROWS 16
static uint16_t *work[2]; static slot_t *pb; static int ps;
static void serial(void(*f)(int),int a,int b){ f(a); f(b); }
void (*ui_both)(void(*)(int),int,int)=serial; static bool direct,stale; static slot_t *ah; static int ah_s,ah_y; static uint32_t ah_g;
static void strip(uint16_t*d,int s,int y,int n,slot_t*z){ rs=z; gfx_strip(d,y,n,z!=0); gfx_old_glass(M.set.glass); DRAW[s](); if(M.set.glass&&s!=S_TORCH&&s!=S_TEST)gfx_glass(); rs=0; }
static void part(slot_t*b,int s,int y){ int n=SH-y<ROWS?SH-y:ROWS; if(!y)b->n=0; uint16_t*w=work[y/ROWS&1]; strip(w,s,y,n,y?0:b); memcpy(b->fb+y*SW,w,(size_t)n*SW*2); }
static void pair(int y){ if(y<SH)part(pb,ps,y); }
static void render(slot_t*b,int s){ if(b==ah)ah=0; float k=scroll[s]; part(b,s,0); int y=k==scroll[s]?ROWS:0; pb=b; ps=s; for(;y<SH;y+=2*ROWS)ui_both(pair,y,y+ROWS); b->s=s; b->g=gen; b->use=++uses; if(b==cs)direct=stale=false; }
static bool live(int s){ return s==S_NOTE||s==S_MUSIC||s==S_TIMER||s==S_TIMEUP||s==S_WATCH||s==S_STEPS||s==S_ABOUT||s==S_TEST||s==S_CALL||s==S_PASSKEY||s==S_APP||s==S_GPS||s==S_POST||s==S_WEATHER||s==S_DAYS||s==S_MAP||(s>=S_TAPS&&s<S_COUNT)||(s==S_APPS&&(t_run||w_run)); }
static slot_t *ready(int s){ if(!live(s))for(int i=0;i<nsl;i++)if(&sl[i]!=cs&&sl[i].s==s&&sl[i].g==gen)return &sl[i]; return 0; }
static slot_t *draw_ahead(int s){ slot_t*b=ready(s); if(b){ b->use=++uses; return b; }
    for(int i=0;i<nsl;i++){ slot_t*q=&sl[i]; if(q==cs||q==ts)continue; if(!b||(q->g!=gen&&b->g==gen)||((q->g!=gen)==(b->g!=gen)&&q->use<b->use))b=q; }
    if(ah&&ah_s==s&&ah_g==gen){ b=ah; ah=0; for(;ah_y<SH;ah_y+=ROWS)part(b,s,ah_y); b->s=s; b->g=gen; b->use=++uses; return b; }
    render(b,s); return b; }
static bool ahead_step(void){ if(ah&&(ah_g!=gen||ah==cs)){ ah=0; } if(!ah)return false; for(int i=0;i<3&&ah_y<SH;i++,ah_y+=ROWS)part(ah,ah_s,ah_y); if(ah_y>=SH){ ah->s=ah_s; ah->g=gen; ah->use=++uses; ah=0; } return true; }
static void ahead_start(int s){ slot_t*b=0; for(int i=0;i<nsl;i++){ slot_t*q=&sl[i]; if(q==cs)continue; if(!b||(q->g!=gen&&b->g==gen)||((q->g!=gen)==(b->g!=gen)&&q->use<b->use))b=q; } b->s=-1; b->g=0; ah=b; ah_s=s; ah_y=0; ah_g=gen; }
void ui_init(uint16_t*const*p,int n,uint16_t*a,uint16_t*b){ work[0]=a; work[1]=b; nsl=n>6?6:n; for(int i=0;i<nsl;i++){ sl[i].fb=p[i]; sl[i].s=-1; sl[i].g=0; } cs=sl; ts=0; cur=S_FACE;sp=0;dirty=true; gfx_strip(work[0],0,ROWS,false); gfx_glass(); }
void ui_dirty(void){ dirty=true; gen++; }
int ui_screen(void){ return tgt>=0&&settle==1?tgt:cur; }
bool ui_moving(void);
int ui_wants_net(void){ return cur==S_WIFI||cur==S_KEYS||cur==S_NET?1:cur==S_UPDATE||cur==S_SHOP||cur==S_SHELF||cur==S_ITEM?2:0; }
bool ui_stay_on(void){ return cur==S_TORCH||cur==S_CALL||cur==S_TIMEUP||cur==S_PASSKEY||cur==S_TEST||cur==S_KEYS||cur==S_WRITE||cur==S_TAPS||cur==S_TAPNAME||cur==S_DROPNEW||cur==S_FIND||cur==S_TRIP||(cur==S_UPDATE&&M.upd.state==U_LOADING)||((cur==S_SHOP||cur==S_ITEM)&&M.shop.state==H_GETTING); }
static bool urgent(int s){ return s==S_CALL||s==S_TIMEUP||s==S_PASSKEY; }
static void finish(void){ if(tgt<0)return; if(settle==1){ if(ts)cs=ts; if(tgt==S_FACE)sp=0; else if(tgt_back){ if(sp)sp--; } else if(!urgent(cur)&&cur!=S_CONTROL){ if(sp<8)stack[sp++]=cur; } cur=tgt; } ts=0; tgt=-1; off=0; repaint=true; if(cs->s!=cur||cs->g!=gen)dirty=true; }
static void enter(int s){ if((s==S_NOTES||s==S_NOTE||s==S_WIFI||s==S_SHOP||s==S_RADIO||s==S_POST||s==S_PEERS||s==S_HOURS||s==S_DAYS||s==S_CHANS||s==S_TAPS||s==S_TAPAPP||s==S_PACK||s==S_DROPS)&&scroll[s]!=0){ scroll[s]=0; gen++; } if(s==S_TEST)tx=-1; if(s==S_WRITE||s==S_TAPNAME||s==S_DROPNEW){ k_buf[0]=0; k_set=-1; gen++; } if(s==S_SHARE)share_ch=hush_ch(-1); if(s==S_SHOP)ui_action(UA_SHOP_LOOK,0); if(s==S_WEATHER||s==S_DAYS){ int i=s==S_DAYS,a=M.app.ask[i].age_min; if(a<0||a>=(i?2:20))ui_action(UA_ASK,i); } }
static float off0; static int held;
static void begin(int s,int dx,int dy,bool back){ off0=0; held=0; if(tgt>=0){settle=1;finish();} if(!back)enter(s); if(stale||direct)render(cs,cur); dirx=dx;diry=dy;tgt_back=back;off=0;settle=0; ts=draw_ahead(s); tgt=s; }
static int back_to(void){ return sp?stack[sp-1]:S_FACE; }
static void jump(int s,bool back){ if(s==cur&&tgt<0)return; if(!back)enter(s); tgt=s;tgt_back=back;settle=1;finish(); }
void ui_go(int s){ if(tgt>=0){settle=1;finish();} jump(s,false); }
void ui_home(void){ if(tgt>=0){settle=-1;finish();} cur=S_FACE; sp=0; wheel=0; wheel_goal=-1; dirty=true; gen++; }
void ui_open_note(uint32_t id){ note_id=id; ui_go(S_NOTE); scroll[S_NOTE]=0; dirty=true; }
static void go_slide(int s){ if(cur==S_FACE&&s==S_NOTES)begin(s,0,-1,false); else begin(s,-1,0,false);
    settle=1; vel=0; }
static void go_back(void){ if(cur==S_FACE)return; int b=back_to(); if(cur==S_CONTROL)begin(b,0,-1,true); else begin(b,1,0,true); settle=1; vel=0; }
static void timer_go(void){ t_left=t_len; t_end=(int64_t)now+t_left; t_run=true; }
static void key(char k){ size_t n=strlen(c_in); if((k>='0'&&k<='9')||k=='.'){ if(c_new){ strcpy(c_in,k=='.'?"0.":(char[]){k,0}); c_new=false; } else if(n<10&&!(k=='.'&&strchr(c_in,'.'))){ if(!strcmp(c_in,"0")&&k!='.')n=0; c_in[n]=k;c_in[n+1]=0; } }
    else if(k=='C'){ strcpy(c_in,"0"); c_op=0; c_new=true; c_a=0; }
    else { double v=atof(c_in); bool bad=false; if(c_op&&!c_new){ if(c_op=='+')v=c_a+v; else if(c_op=='-')v=c_a-v; else if(c_op=='X')v=c_a*v; else if(v==0)bad=true; else v=c_a/v; }
        if(bad||fabs(v)>999999999){ strcpy(c_in,"ERROR"); c_op=0; c_a=0; } else { char o[32]; snprintf(o,sizeof o,"%.6f",v); char*e=o+strlen(o)-1; while(*e=='0')*e--=0; if(*e=='.')*e=0; if(!strcmp(o,"-0"))strcpy(o,"0"); o[12]=0; strcpy(c_in,o); c_a=v; c_op=k=='='?0:k; } c_new=true; } }
static int hx,hy; static void app_run(int k,bool slide){ if(k<0||k>=ui_item_count)return; app_stop(); r_state=R_LOADING; memcpy(r_name,ui_items[k].name,sizeof r_name); if(slide)go_slide(S_APP); else ui_go(S_APP); ui_action(UA_APP_OPEN,k); }
static void act(zone_t z){ bool*t[]={&M.set.quiet,&M.set.saver,&M.set.phone_on,&M.set.raise,&M.set.glass,&M.set.h24,0,&M.set.taps}; dirty=true; gen++; if(near_act(z))return;
    switch(z.act){
    case Z_GO: go_slide(z.arg); break; case Z_BACK: go_back(); break;
    case Z_NOTE: note_id=(uint32_t)z.arg; go_slide(S_NOTE); break;
    case Z_WHEEL: wheel_goal=z.arg; break;
    case Z_TOGGLE: if(z.arg==T_TOUCH)M.set.touch=(M.set.touch+1)%3; else *t[z.arg]^=1; ui_action(UA_SETTINGS,z.arg); break;
    case Z_SLEEPSEC: M.set.sleep_s=M.set.sleep_s<10?15:M.set.sleep_s<20?30:M.set.sleep_s<40?60:8; ui_action(UA_SETTINGS,-1); break;
    case Z_TIMER_SET: t_len=z.arg*60000; break;
    case Z_TIMER_RUN: if(t_run){ t_left=t_now(); t_run=false; } else { t_end=(int64_t)now+t_left; t_run=true; } break;
    case Z_TIMER_AGAIN: ui_action(UA_ALARM_STOP,0); timer_go(); if(cur==S_TIMEUP)jump(S_TIMER,true); break;
    case Z_TIMER_STOP: ui_action(UA_ALARM_STOP,0); t_run=false; t_left=0; if(cur==S_TIMEUP)go_back(); break;
    case Z_SW_RUN: if(w_run){ w_acc=w_now(); w_run=false; } else { w_start=(int64_t)now; w_run=true; } break;
    case Z_SW_LAP: laps[2]=laps[1];laps[1]=laps[0];laps[0]=w_now()-lap_mark;lap_mark=w_now();nlap++; break;
    case Z_SW_RESET: w_acc=0;nlap=0;lap_mark=0; break;
    case Z_KEY: key((char)z.arg); break;
    case Z_ALLCLEAR: ui_action(UA_CLEAR_ALL,0); break;
    case Z_FORGET: ui_action(UA_FORGET,0); break;
    case Z_NET: { const ui_ap_t*a=&M.net.ap[z.arg]; if(z.arg>=M.net.n)break; strcpy(net_id,a->id); strcpy(net_name,a->name); k_buf[0]=0; k_set=-1;
        if(a->saved||(net_here(a->id)&&M.net.state==W_UP))go_slide(S_NET); else if(a->lock)go_slide(S_KEYS); else ui_action(UA_NET_JOIN,0); break; }
    case Z_SHELF: shelf=z.arg; scroll[S_SHELF]=0; go_slide(S_SHELF); break;
    case Z_ITEM: item=z.arg; M.shop.error=0; go_slide(S_ITEM); break;
    case Z_RUN: app_run(z.arg,true); break;
    case Z_APPKEY: if(r_state==R_ON)app_do(J_PRESS,z.arg,0,0); break;
    case Z_APPTOUCH: if(r_state==R_ON)app_do(J_TOUCH,hx,hy,0); break;
    case UA_SHOP_DROP: ui_action(UA_SHOP_DROP,z.arg); go_back(); break;
    case Z_POST: post_id=(uint32_t)z.arg; go_slide(S_POST); break;
    case Z_EVENT: event_i=z.arg; go_slide(S_EVENT); break;
    case Z_PICK: strcpy(k_buf,QUICK[z.arg]); go_slide(S_TELL); break;
    case Z_WNEXT: { const char*c=k_buf; while(*c==' ')c++; if(*c)go_slide(S_TELL); break; }
    case UA_SAY: if(M.radio.state==RS_ON)ui_action(UA_SAY,say_to); while(sp>1&&stack[sp-1]!=S_RADIO)sp--; go_back(); break;
    case UA_RADIO: if(z.arg>1)ch_sel=-1; ui_action(UA_RADIO,z.arg); if(cur==S_PEERS||cur==S_CHANS)go_back(); break;
    case Z_CHAN: ch_sel=z.arg; scroll[S_RADIO]=0; go_back(); break;
    case Z_SAY: say_to=z.arg; go_slide(S_SAY); break;
    case Z_SAYTO: say_to=(say_to+1)%(M.radio.chans?M.radio.chans:1); break;
    case Z_KSET: k_set=z.arg; break;
    case Z_KEYIN: { size_t n=strlen(k_buf); if(n<(cur==S_WRITE?(M.radio.room>20&&M.radio.room<160?M.radio.room:160):cur==S_TAPNAME?60:cur==S_DROPNEW?DROP_TEXT:63)){ k_buf[n]=(char)z.arg; k_buf[n+1]=0; } k_set=-1; break; }
    case Z_KDEL: { size_t n=strlen(k_buf); if(n)k_buf[n-1]=0; break; }
    case Z_KJOIN: if(strlen(k_buf)>=8){ ui_action(UA_NET_JOIN,0); go_back(); } break;
    case UA_NET_JOIN: k_buf[0]=0; ui_action(UA_NET_JOIN,0); go_back(); break;
    case UA_NET_FORGET: ui_action(UA_NET_FORGET,0); go_back(); break;
    case Z_CALL: ui_action(z.arg?UA_YES:UA_NO,(int32_t)M.call_id); go_back(); break;
    case UA_CLEAR: ui_action(UA_CLEAR,z.arg); go_back(); break;
    case UA_YES: ui_action(UA_YES,z.arg); go_back(); break;
    default: ui_action(z.act,z.arg); } }
static bool dn; static uint64_t tn; static int ox,oy,lx,ly,axis; static uint64_t t0,tl; static float s0; static int slider,grab,low,light0; static bool caught; static uint64_t scrolled;
static void do_slide(int x){ int p=(x-44)*100/322; p=p<0?0:p>100?100:p; if(slider==Z_SLIDE_LIGHT)M.set.light=p<4?4:p; else if(slider==Z_SLIDE_BUZZ)M.set.buzz=p; else { float v=(x-170)/170.f; M.media.vol=v<0?0:v>1?1:v; } dirty=true; gen++; }
static bool prep; static float maxscroll(int s){ return s==S_NOTES&&M.notes>4?(M.notes-4)*62.f:s==S_WIFI&&M.net.n>4?(M.net.n-4)*62.f:s==S_SHOP&&shelves()>4?(shelves()-4)*62.f:s==S_SHELF&&shelf_n(shelf)>6?(shelf_n(shelf)-6)*62.f:s==S_RADIO&&shown_n()>3&&M.radio.state==RS_ON?shown_n()*62.f-236:s==S_CHANS&&M.radio.chans>3?(M.radio.chans-3)*62.f:s==S_PEERS&&ui_peer_n>4?(ui_peer_n-4)*62.f:s==S_HOURS&&ui_weather.hours>5?(ui_weather.hours-5)*62.f:s==S_DAYS&&ui_event_n>4&&M.app.ask[L_DAYS].age_min>=0?(ui_event_n-4)*62.f:s==S_NOTE||s==S_POST?2000.f:s==S_TAPS&&ui_tap_n>4?(ui_tap_n-4)*62.f:s==S_TAPAPP&&napp()>6?(napp()-6)*62.f:s==S_PACK&&pack_n()>4?(pack_n()-4)*62.f:s==S_DROPS&&ui_drop_n>4?(ui_drop_n-4)*62.f:0; }
static bool tray_ok(void){ if(cur!=S_APPS&&maxscroll(cur)<=0)return oy<96; return oy<76&&!caught&&s0<=.01f&&(!scrolled||(int64_t)(t0-scrolled)>900); }
static zone_t *hit(int x,int y){ for(int i=cs->n-1;i>=0;i--){ zone_t*z=&cs->z[i]; if(x>=z->x&&x<z->x+z->w&&y>=z->y&&y<z->y+z->h)return z; } return 0; }
static void unpress(void){ if(pressed){ pressed=false; repaint=true; } }
void ui_touch(bool d,int x,int y){ ui_touch_at(now,d,x,y); }
void ui_touch_cancel(void){ dn=false; if(held&&tgt>=0)settle=held; held=0; slider=0; unpress(); if(tgt>=0&&!settle)settle=-1; }
void ui_touch_at(uint64_t at,bool d,int x,int y){ int nap=napp(); tn=at; quiet_t=now;
    if(d&&!dn){ dn=true; ox=lx=x;oy=ly=y;t0=tl=tn;axis=0;vel=0;slider=0; if(tgt>=0&&settle){ held=settle; settle=0; off0=off; return; } if(tgt>=0){ settle=settle?settle:1; finish(); } if(dirty||stale||cs->s!=cur){ render(cs,cur); dirty=false; repaint=true; }
        s0=cur==S_APPS?wheel:scroll[cur]; caught=cur==S_APPS&&wheel_goal>=0&&fabsf(wheel_goal-wheel)>.12f; wheel_goal=-1; wheel_v=0; grab=0; low=y; light0=M.set.light; if(cur==S_TEST){tx=x;ty=y;dirty=true;}
        for(int i=cs->n-1;i>=0;i--){ zone_t*z=&cs->z[i]; if((z->act==Z_SLIDE_LIGHT||z->act==Z_SLIDE_BUZZ||z->act==Z_SLIDE_VOL)&&x>=z->x&&x<z->x+z->w&&y>=z->y&&y<z->y+z->h)slider=z->act; }
        zone_t*z=hit(x,y); if(z&&z->act!=Z_APPTOUCH&&!slider&&cur!=S_FACE&&cur!=S_TORCH){ press=*z; pressed=repaint=true; } return; }
    if(dn&&held){ int dx=x-ox,dy=y-oy,al=dirx?abs(dx):abs(dy),ac=dirx?abs(dy):abs(dx); bool gone=tgt<0;
        if(d&&!gone&&al<=11&&ac<=11)return;
        if(!d&&!gone&&(held==1?off:(dirx?SW:SH)-off)<(dirx?SW:SH)*.85f){ settle=held; held=0; off0=0; dn=false; return; }
        if(d&&!gone&&al>=ac){ held=0; axis=dirx?1:2; }
        else { if(!gone){ settle=held; finish(); } held=0; dn=false; uint64_t a=t0; ui_touch_at(a,true,ox,oy); tn=at; } }
    if(d){ int dx=x-ox,dy=y-oy; if(cur==S_TEST){tx=x;ty=y;dirty=true;}
        if(cur==S_CONTROL&&tgt<0&&axis){ if(y>low)low=y; if(low-y>(slider?70:14)&&(!slider||low-y>abs(x-ox))){ if(slider){ M.set.light=light0; ui_action(UA_SETTINGS,-1); dirty=true; gen++; } slider=0; axis=2; oy=low; dy=y-oy; begin(back_to(),0,-1,true); }
            else if(!slider&&abs(dx)>45&&abs(dx)>2*(low-y)){ axis=1; ox=lx; dx=x-ox; begin(back_to(),x>lx?1:-1,0,true); } }
        if(slider&&axis==1){ do_slide(x); return; }
        if(!axis&&(abs(dx)>11||abs(dy)>11)){ axis=abs(dx)>abs(dy)*(cur==S_APPS||cur==S_CONTROL?1.5f:1)?1:2; if(axis==2&&tgt<0)grab=dy; if(slider&&axis==1){ do_slide(x); return; } slider=0;
            if(!urgent(cur)){
            if(axis==1){ if(cur==S_FACE){ if(dx<0)begin(S_APPS,-1,0,false); } else if(dx>0&&cur!=S_CONTROL)begin(back_to(),1,0,true); }
            else if(cur==S_FACE){ if(dy<0)begin(S_NOTES,0,-1,false); else begin(S_CONTROL,0,1,false); }
            else if(cur==S_CONTROL){ if(dy<0)begin(back_to(),0,-1,true); }
            else if(dy>0&&tray_ok())begin(S_CONTROL,0,1,false);
            else if(cur==S_NOTES&&dy>0&&scroll[S_NOTES]<=0)begin(back_to(),0,1,true); } }
        float dt=(float)(int64_t)(tn-tl); if(dt>0){ float v=tgt>=0?((x-lx)*dirx+(y-ly)*diry)/dt:-(y-ly)/dt; vel=vel*.5f+v*.5f; tl=tn; }
        if(tgt>=0||abs(dx)>26||abs(dy)>26||(axis==2&&(cur==S_APPS||maxscroll(cur)>0)))unpress();
        if(tgt>=0){ float m=dirx?SW:SH; off=off0+(dirx?dx*dirx:dy*diry); if(off<0)off=0; if(off>m)off=m; }
        else if(axis==2){ if(cur==S_APPS){ wheel=s0-(dy-grab)/STEP; if(wheel<-.4f)wheel=-.4f; if(wheel>NAPP-.6f)wheel=NAPP-.6f; dirty=true; } else { float m=maxscroll(cur); if(m>0){ float v=s0-(dy-grab); scroll[cur]=v<0?0:v>m?m:v; dirty=true; } } }
        lx=x;ly=y; return; }
    if(!dn)return; dn=false; bool still=abs(lx-ox)<=26&&abs(ly-oy)<=26; unpress();
    if(!axis&&tgt<0&&!urgent(cur)&&((int64_t)(tn-t0)>=40||cur==S_CONTROL)&&(int64_t)(tn-t0)<900){ int to=-1,dx=0,dy=0; bool bk=false;
        if(oy>=464&&cur==S_CONTROL){ to=back_to(); dy=-1; bk=true; } else if(oy>=464&&cur==S_FACE){ to=S_NOTES; dy=-1; }
        else if(oy<=30&&cur!=S_CONTROL&&cur!=S_TORCH&&cur!=S_TEST&&tray_ok()){ to=S_CONTROL; dy=1; }
        else if(ox<=14&&cur!=S_FACE&&cur!=S_CONTROL&&cur!=S_TORCH&&cur!=S_TEST){ to=back_to(); dx=1; bk=true; } else if(ox>=380&&cur==S_FACE){ to=S_APPS; dx=-1; }
        if(to>=0){ slider=0; ui_action(UA_TICK,0); begin(to,dx,dy,bk); settle=1; return; } }
    if(slider){ if(!axis)do_slide(ox); ui_action(slider==Z_SLIDE_VOL?UA_VOLUME:UA_SETTINGS,slider==Z_SLIDE_VOL?(int)(M.media.vol*100):-1); slider=0; return; }
    if(tgt>=0&&off0>0){ settle=vel>.12f?1:vel<-.12f?-1:off>(dirx?SW:SH)*.5f?1:-1; off0=0; return; }
    if(tgt>=0&&cur!=S_FACE&&abs(lx-ox)<=18&&abs(ly-oy)<=18&&(int64_t)(tn-t0)<400){ settle=-1; finish(); }
    if(tgt>=0){ float span=dirx?SW:SH; bool easy=cur==S_CONTROL; settle=off>span*(easy?.12f:.28f)||vel>(easy?.12f:.25f)?1:-1; if(vel<-.3f)settle=-1; return; }
    if(axis==2&&cur==S_APPS){ wheel_v=fabsf(vel)<.05f?0:vel/STEP; float far=wheel_v*230; int g=(int)lroundf(wheel+(far>5?5:far<-5?-5:far)); wheel_goal=g<0?0:g>=NAPP?NAPP-1:g; scrolled=tn; return; }
    if(cur==S_APPS&&tgt<0&&(caught||wheel!=roundf(wheel))){ int g=(int)lroundf(wheel); wheel_goal=g<0?0:g>=NAPP?NAPP-1:g; scrolled=tn; return; }
    if(axis==2&&maxscroll(cur)>0){ scrolled=tn; return; }
    if(scrolled&&(int64_t)(t0-scrolled)<300)return;
    if(still&&(int64_t)(tn-t0)<900){ zone_t*h=hit(ox,oy); if((ox<14||ox>395)&&(int64_t)(tn-t0)<120)return;
        if(h&&h->act!=Z_SLIDE_LIGHT&&h->act!=Z_SLIDE_BUZZ&&h->act!=Z_SLIDE_VOL){ zone_t z=*h; hx=ox; hy=oy; if(z.act!=Z_APPTOUCH)ui_action(UA_TICK,0); act(z); } } }
bool ui_tick(uint64_t t){ int nap=napp(); float dt=now?(float)(t-now):0; if(dt>60)dt=60; now=t; bool show=false;
    if(t_run&&t_end<=(int64_t)now){ t_run=false;t_left=0; if(!urgent(cur))ui_go(S_TIMEUP); ui_action(UA_BUZZ,1); dirty=true; }
    if(wheel_goal>=0){ float d=wheel_goal-wheel; d=-d; float w=.0125f,j=wheel_v+w*d,e=expf(-w*dt); wheel=wheel_goal+(d+j*dt)*e; wheel_v=(wheel_v-j*w*dt)*e; if(wheel<-.4f)wheel=-.4f; if(wheel>NAPP-.6f)wheel=NAPP-.6f; if(fabsf(wheel-wheel_goal)<.012f&&fabsf(wheel_v)<.0006f){wheel=wheel_goal;wheel_goal=-1;wheel_v=0;} dirty=true; }
    int w=(int)lroundf(wheel); if(cur==S_APPS&&w!=wheel_last)ui_action(UA_TICK,0); wheel_last=w;
    if(r_state){ bool in=cur==S_APP||tgt==S_APP; for(int i=0;i<sp;i++)in|=stack[i]==S_APP; if(!in)app_stop(); else if(r_state==R_ON&&cur==S_APP&&tgt<0&&!dn){ int e=run_every(); if(e&&now-r_beat>=(uint64_t)e)app_do(J_TICK,0,0,0); } }
    static uint64_t beat; if((cur==S_TIMER&&t_run&&now-beat>=250)||(cur==S_WATCH&&w_run&&now-beat>=70)||(cur==S_MUSIC&&M.media.playing&&now-beat>=1000)){ beat=now;dirty=true; }
    static int was=-1; if(cur!=was&&tgt<0){ if(was==S_RADIO)ui_action(UA_READ,ch_sel); was=cur; }
    if(tgt>=0){ show=true; if(settle){ float span=dirx?SW:SH,g=settle==1?span:0; off+=(g-off)*(1-expf(-dt/42)); if(fabsf(g-off)<3)finish(); } }
    bool sliding=tgt<0&&((cur==S_APPS&&(wheel_goal>=0||(dn&&axis==2)))||(dn&&axis==2&&maxscroll(cur)>0)); if(!sliding&&stale)dirty=true;
    if(dirty&&tgt<0){ dirty=false; if(sliding)direct=stale=true; else render(cs,cur); show=true; }
    if(repaint){ repaint=false; show=true; }
    prep=false; if(show||dn)quiet_t=now; else if(now-quiet_t>60&&nsl>2&&ahead_step())prep=true; else if(now-quiet_t>60&&nsl>2&&!live(cur)){
        int w[]={S_APPS,S_NOTES,S_CONTROL}; if(cur!=S_FACE){ w[0]=back_to(); w[1]=cur==S_APPS?app_at(wheel_last).s:cur==S_CONTROL?S_SETTINGS:w[0]; w[2]=cur==S_CONTROL?w[0]:S_CONTROL; }
        for(int i=0;i<3&&i<nsl-1;i++)if(w[i]!=cur&&!live(w[i])&&!ready(w[i])){ ahead_start(w[i]); prep=true; break; }
        if(!prep&&gfx_warm())prep=true; }
    return show; }
bool ui_preparing(void){ return prep; }
void ui_rows(uint16_t*d,int y,int n){ if(tgt<0&&direct){ strip(d,cur,y,n,0); return; }
    const uint16_t*A=cs->fb,*B=ts?ts->fb:A; for(int j=0;j<n;j++,y++,d+=SW){ int o=(int)off; if(o<0)o=0; if(o>(dirx?SW:SH))o=dirx?SW:SH;
    if(tgt<0){ memcpy(d,A+y*SW,SW*2); if(pressed&&y>=press.y&&y<press.y+press.h){ int e=press.x+press.w; if(e>SW)e=SW; for(int x=press.x<0?0:press.x;x<e;x++)d[x]=d[x]-((d[x]>>3)&0x18E3)+0x18E3; } continue; }
    if(diry){ int e=diry>0?y-o:y+o; bool inA=e>=0&&e<SH; int b=diry>0?y+SH-o:y-(SH-o); memcpy(d,inA?A+e*SW:B+b*SW,SW*2); }
    else if(dirx<0){ memcpy(d,A+y*SW+o,(SW-o)*2); memcpy(d+SW-o,B+y*SW,o*2); } else { memcpy(d,B+y*SW+SW-o,o*2); memcpy(d+o,A+y*SW,(SW-o)*2); } } }
bool ui_moving(void){ return tgt>=0||wheel_goal>=0||(dn&&axis==2&&cur==S_APPS); }
