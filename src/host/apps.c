#include <stdlib.h>
static unsigned dice_at=5;
static int even_rand(void){ dice_at=dice_at*1103515245u+12345u; return (int)(dice_at>>16&0x7fff); }
#define rand even_rand
#define srand(n) (dice_at=(unsigned)(n))
#define main sim_main
#include "sim.c"
#undef main
static char src[65536]; static char kept[RUN_DATA];
static int shots;
static bool start(const char*code,int n,const char*data){ ui_home(); run(5); ui_go(S_APPS); run(5); ui_item_count=1; ui_items[0].here=true; ui_go(S_ITEM); acts[UA_APP_OPEN]=0; run(40);
  tap(300,430); if(acts[UA_APP_OPEN]!=1||ui_screen()!=S_APP){ printf("%s: did not open from its page (screen %d)\n",nm,ui_screen()); bad++; ui_home(); return false; } ui_app_loaded(code,n,data,0); run(3); return !run_error()[0]; }
static char shown[65536]; static int shown_n; static char told[4096];
static void seen(int x,int y,int w,int h,const char*s){ hook(x,y,w,h,s); int n=(int)strlen(s); if(chk&&shown_n+n+3<(int)sizeof shown){ shown[shown_n++]='\n'; memcpy(shown+shown_n,s,n); shown_n+=n; shown[shown_n]='\n'; shown[shown_n+1]=0; } }
static void look(void){ nq=0; shown_n=0; shown[0]=0; chk=true; ui_dirty(); run(1); chk=false; const run_list_t*l=run_list(); if(!l||run_error()[0]||ui_screen()!=S_APP)return;
  for(int i=0;i<l->ops;i++){ if(l->op[i].op!=OP_TEXT&&l->op[i].op!=OP_KEY)continue; const char*t=l->text+l->op[i].text; char q[80]; snprintf(q,80,"\n%s\n",t); if(!*t||strstr(shown,q)||strstr(told,q))continue; printf("%s: SHORTENED \"%s\"\n",nm,t); bad++; if(strlen(told)+strlen(q)<sizeof told)strcat(told,q); } }
static void hostile(const char*name,const char*code,const char*want){ nm=name; ui_items[0]=(ui_item_t){.id="x",.name="TEST",.about="X",.here=true,.version=1,.color=2}; start(code,(int)strlen(code),""); for(int i=0;i<4;i++){ tap(205,200); run(20); } int64_t t=us(); look(); if(!strstr(run_error(),want)){ printf("%s: said '%s', expected '%s'\n",name,run_error(),want); bad++; } if(us()-t>3000000){ printf("%s: slow\n",name); bad++; } tap(205,430); run(60); if(ui_screen()==S_APP||run_list()){ printf("%s: did not close\n",name); bad++; } }
int main(int c,char**v){ run_init(&PORT); static uint16_t rows[2][SW*16]; uint16_t*pp[6]; for(int k=0;k<6;k++)pp[k]=pic[k]; data(); items(); ui_init(pp,6,rows[0],rows[1]); gfx_text_hook=seen; const char*seed=getenv("TAPS");
  for(int i=2;i<c;i++){ srand(seed?atoi(seed):5); kept[0]=0; FILE*f=fopen(v[i],"rb"); int n=(int)fread(src,1,sizeof src-1,f); fclose(f); src[n]=0; const char*b=strrchr(v[i],'/'); nm=b?b+1:v[i]; run_info_t o; if(!run_info(src,(size_t)n,&o)){ printf("%s: no header\n",nm); bad++; continue; }
    if(strlen(o.name)>14||o.api>RUN_API||!o.about[0]){ printf("%s: header not usable\n",nm); bad++; } ui_items[0]=(ui_item_t){.color=(uint8_t)o.color,.here=true,.version=1}; strcpy(ui_items[0].name,o.name); strcpy(ui_items[0].about,o.about);
    if(!start(src,n,"")){ printf("%s: %s\n",nm,run_error()); bad++; continue; } look(); char p[300]; snprintf(p,300,"%s/app%d.raw",v[1],shots++); save(p);
    int64_t worst=0; for(int k=0;k<500;k++){ int64_t t=us(); int x=20+rand()%370,y=60+rand()%400; tap(x,y); t=us()-t; if(t>worst)worst=t; if(ui_screen()!=S_APP)start(src,n,kept); look(); if(run_error()[0]){ printf("%s: %s\n",nm,run_error()); bad++; break; } if(run_data_changed())strcpy(kept,run_data()); if(k==40||k==200||k==499){ snprintf(p,300,"%s/app%d-%03d.raw",v[1],shots-1,k); save(p); } }
    printf("%s ok, most memory %u KB, saved '%s'\n",nm,(unsigned)(run_peak()/1024),run_data()); int calm=run_every(); (void)calm; swipe(40,250,330,255); if(ui_screen()==S_APP){ printf("%s: swipe back failed\n",nm); bad++; } }
  for(int i=2;i<c;i++){ const char*b=strrchr(v[i],'/'); b=b?b+1:v[i]; char p[300]; snprintf(p,300,"host/play/%s",b); FILE*f=fopen(p,"rb"); if(!f)continue; char*play=malloc(16384); int m=(int)fread(play,1,16384,f); fclose(f); f=fopen(v[i],"rb"); int n=(int)fread(src,1,sizeof src-1,f); fclose(f); nm=b;
    if(n+m+1>=(int)sizeof src){ printf("%s: too long to play\n",b); bad++; continue; } src[n++]='\n'; memcpy(src+n,play,m); n+=m; src[n]=0; free(play); run_info_t o; run_info(src,(size_t)n,&o); ui_items[0]=(ui_item_t){.color=(uint8_t)o.color,.here=true,.version=1}; strcpy(ui_items[0].name,o.name); strcpy(ui_items[0].about,o.about);
    if(!start(src,n,"")){ printf("%s: playing it: %s\n",b,run_error()); bad++; continue; } look(); snprintf(p,300,"%s/play%d.raw",v[1],i); save(p); printf("%s played\n",b); }
  hostile("endless loop","while true do end","too long"); hostile("endless draw","function draw() while true do end end","too long"); hostile("stubborn loop","while true do pcall(function() while true do end end) end","too long");
  hostile("eats memory","local t={} while true do t[#t+1]={1,2,3} end","memory"); hostile("holds memory","t={} pcall(function() while true do t[#t+1]={1,2,3} end end) function draw() text(1,1,20,('x'):rep(200000)) end","memory");
  hostile("recursion","local function r(n) return 1+r(n+1) end r(1)",""); hostile("odd error","error({})","unknown"); hostile("typo","functio draw() end","syntax"); hostile("nil call","function touch() zap() end","nil value"); hostile("too many","function draw() for i=1,500 do box(1,1,1,1) end end","too much"); hostile("no files","io.open('x')","nil value"); hostile("bytecode","\x1bLua","binary"); hostile("no load","load('x')","nil value"); hostile("wild numbers","function draw() box(0/0,1e30,-1e30,1/0) line(1/0,0,0,0,1e9) disc(200,200,1e9) ring(200,200,1e9,1e9,0/0) text(200,200,1e9,'A') error('fine') end","fine"); hostile("odd save","save('../x',1)","a-z"); hostile("huge save","for i=1,100 do save('k'..i,('x'):rep(300)) end","too much");
  nm="fields"; const char*q="save('a','1') save('ab','2') save('a','3') function draw() text(205,200,30,recall('a')..recall('ab')..recall('zz','d')..tostring(recall('q'))) end"; start(q,(int)strlen(q),"b=9\n"); run(3); if(!run_list()||strcmp(run_list()->text,"32DNIL")||strcmp(run_data(),"b=9\nab=2\na=3\n")){ printf("fields: '%s' '%s'\n",run_list()?run_list()->text:run_error(),run_data()); bad++; }
  ui_home(); run(60); if(run_list()){ puts("still open after going home"); bad++; } ui_items[0].here=true; ui_go(S_ITEM); run(3); tap(300,430); ui_app_loaded(0,0,0,"NO CARD"); nm="no card"; look(); tap(205,430); if(ui_screen()!=S_ITEM){ puts("no card screen stuck"); bad++; }
  printf("part apps problems: %d\n",bad); return bad!=0; }
