static int tap_i=-1,tap_dup; static uint8_t new_uid[10]; static int new_n,new_what; static char new_app[17]; static uint32_t tap_was; static uint64_t added;
static int spot=-1; static bool spot_gps,spot_lost; static uint64_t spot_t;
static int find_kind,find_i; static uint32_t drop_id; static int drop_to=-1; static ui_trip_t trip;
enum { F_TAP,F_PEER,F_DROP };
static const char*const TW[]={"OPEN AN APP","START A TIMER","LOG THE TIME","SAVE THIS SPOT","SHOW A NOTE","PLAY OR PAUSE","QUIET ON, OFF"};
static uint32_t stamp(void){ int y=M.year-(M.mon<3),m=M.mon<3?M.mon+9:M.mon-3; return M.time_ok?(uint32_t)((y-2000)*365+(y/4-500)-(y/100-20)+(y/400-5)+(m*153+2)/5+M.day)*1440+M.hh*60+M.mm:0; }
static const char *since(uint32_t t){ uint32_t n=stamp(); int d=(int)(n/1440)-(int)(t/1440); const char*c=clk(t/60%24,t%60); return !t?"NO TIME":d<=0?c:d==1?fm("YESTERDAY %s",c):fm("%d DAYS AGO",d); }
static int tap_find(const uint8_t*u,int n){ for(int i=0;i<ui_tap_n;i++)if(ui_taps[i].n==n&&!memcmp(ui_taps[i].uid,u,(size_t)n))return i; return -1; }
static ui_tap_t *tap(void){ return tap_i>=0&&tap_i<ui_tap_n?&ui_taps[tap_i]:0; }
static float way(int32_t la,int32_t lo,float*turn){ double a=(la*1e-7-M.gps.lat)*111195,o=(lo*1e-7-M.gps.lon); o=(o>180?o-360:o<-180?o+360:o)*111195*cos(M.gps.lat*M_PI/180); if(turn){ *turn=(float)atan2(o,a); if(*turn<0)*turn+=6.2831853f; } return (float)hypot(a,o); }
static const char *compass(float t){ static const char*const N[]={"NORTH","NORTHEAST","EAST","SOUTHEAST","SOUTH","SOUTHWEST","WEST","NORTHWEST"}; return N[(int)(t/.7853982f+.5f)&7]; }
static ui_drop_t *drop(void){ for(int i=0;i<ui_drop_n;i++)if(ui_drops[i].id==drop_id)return &ui_drops[i]; return 0; }
static int hush_ch(int from){ for(int i=from+1;i<M.radio.chans;i++)if(!M.radio.chan[i].open)return i; return -1; }
static int card_app(const char*id){ for(int i=0;i<ui_item_count;i++)if(ui_items[i].here&&!strcmp(ui_items[i].id,id))return i; return -1; }
static const char *app_name(const ui_tap_t*t){ if(!t->arg)return t->app; int k=card_app(t->app); return k<0?"NOT ON THE CARD":ui_items[k].name; }
static const char *tap_title(const ui_tap_t*t){ return t->what==TA_APP?app_name(t):t->what==TA_TIMER?fm("%d MINUTES",t->arg):t->what>=TA_MUSIC?TW[t->what%TA_KINDS]:t->name; }
static const char *tap_side(const ui_tap_t*t){ return t->what==TA_APP?"OPEN":t->what==TA_TIMER?"TIMER":t->what==TA_LOG?t->at[0]&&t->at[0]/1440==stamp()/1440?clk(t->at[0]/60%24,t->at[0]%60):"LOG":t->what==TA_SPOT?"SPOT":t->what==TA_NOTE?"NOTE":""; }
static void s_taps(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_TAPS],first=o/62; bool on=M.set.taps;
    if(!ui_tap_n)wrap(44,112,24,44,M.tap_bad?"THE TAG READER DOES NOT ANSWER.":on?"HOLD AN NFC STICKER TO THE WATCH TO SET IT UP.":"TURN IT ON TO ADD STICKERS.",326,0,4,M.tap_bad?C_R:C_P);
    for(int i=first;i<ui_tap_n&&i<first+5;i++){ int y=92+i*62-o; const ui_tap_t*t=&ui_taps[i]; if(y>=70&&y<=336)row(y,62,tap_title(t),tap_side(t),t->what==TA_LOG?C_G:t->what==TA_SPOT||t->what==TA_NOTE?C_B:C_A,false,Z_TAP,i); }
    if(ui_tap_n&&ui_tap_n<4&&on)gfx_text(205,346,20,"HOLD A NEW ONE TO ADD IT",AC,C_HINT);
    gfx_rect(0,0,SW,84,C_BG); head("TAP TO DO",on?fm("%d OF %d",ui_tap_n,TAPS_MAX):"OFF",C_A); gfx_rect(0,384,SW,118,C_BG); one(on?"TURN OFF":"TURN ON",Z_TOGGLE,T_TAPS,on?C_R:C_G); }
static void s_pick(void){ lst("NEW STICKER",0,C_A); for(int i=0;i<TA_KINDS;i++)row(86+i*55,55,TW[i],i<5?">":0,i<2?C_A:i<5?C_B:C_G,false,Z_PICKED,i); }
static void s_tapapp(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_TAPAPP],first=o/62,n=napp(); for(int i=first;i<n&&i<first+7;i++){ int y=92+i*62-o; if(y<70||y>410)continue; entry_t e=app_at(i); row(y,62,e.n,0,e.c,false,Z_PICKAPP,i); } gfx_rect(0,0,SW,84,C_BG); head("OPEN WHICH?",0,C_A); }
static void s_tapmin(void){ lst("HOW LONG?",0,C_A); static const int N[]={1,3,5,10,15,20,30,45,60}; for(int i=0;i<9;i++){ int x=i%3*137,y=92+i/3*110; gfx_rect(x,y,134,106,C_DK); gfx_text(x+67,y+20,40,fm("%d",N[i]),AC,C_P); gfx_text(x+67,y+70,20,"MIN",AC,C_G); zone(x,y,137,110,Z_PICKMIN,N[i]); } }
static const char *new_word(void){ return new_what==TA_NOTE?"WRITE THE NOTE":new_what==TA_SPOT?"NAME THIS SPOT":"WHAT TO LOG"; }
static void s_tapone(void){ gfx_clear(); gfx_ghost(); const ui_tap_t*t=tap(); if(!t){ mid(236,28,"GONE",C_P); return; } head("STICKER",0,C_A); mid(98,22,TW[t->what%TA_KINDS],C_G);
    if(t->what==TA_NOTE)wrap(44,146,24,42,t->name,326,0,5,C_P); else gfx_text_fit(205,142,32,tap_title(t),AC,C_P,330);
    if(t->what==TA_LOG)for(int i=0;i<4;i++)gfx_text(205,204+i*40,24,t->at[i]?since(t->at[i]):i?"":"NOT YET",AC,i?C_HINT:C_P);
    if(t->what==TA_SPOT){ mid(214,24,t->at[0]?since(t->at[0]):"NO SPOT YET",C_P); if(t->at[0]){ gfx_rect(105,286,200,64,C_B); mid(306,25,"FIND IT",C_INK); zone(95,276,220,84,Z_FIND,F_TAP); } }
    two("REMOVE",Z_TAPDROP,0,C_R,t->what==TA_SPOT?"SAVE":"DO IT",Z_TAPDO,0,C_G); }
static void s_tapped(void){ gfx_clear(); gfx_ghost(); const ui_tap_t*t=tap(); if(!t){ mid(236,28,"GONE",C_P); return; } rgb_t c=C_G; const char*h="DONE",*u=0;
    switch(t->what){
    case TA_LOG: h=tap_dup?"AGAIN":"LOGGED"; c=tap_dup?C_A:C_G; u=since(t->at[0]); break;
    case TA_SPOT: if(spot==tap_i){ h="LOOKING"; c=C_A; u="STAY OUT IN THE OPEN"; } else if(spot_lost){ h="NO GPS"; c=C_R; u="NOTHING SAVED"; } else { h="SAVED"; u=since(t->at[0]); } break;
    case TA_NOTE: gfx_line(30,60,380,60,2.4f,C_B); wrap(40,90,28,48,t->name,334,0,6,C_P); one("OK",Z_BACK,0,C_B); return;
    case TA_MUSIC: h=M.phone==P_READY?"MUSIC":"NO PHONE"; c=M.phone==P_READY?C_B:C_R; u=M.phone==P_READY?"PLAY OR PAUSE":0; break;
    case TA_QUIET: h=M.set.quiet?"QUIET":"NOT QUIET"; c=C_B; u=M.set.quiet?"TEXTS STAY SILENT":"TEXTS BUZZ AGAIN"; break; default: h="NOT HERE"; c=C_R; u="GET THE APP AGAIN"; }
    gfx_rect(0,0,SW,190,c); gfx_text_fit(205,96,44,h,AC,C_INK,330); if(t->what<TA_MUSIC)gfx_text_fit(205,216,32,tap_title(t),AC,C_P,330); if(u)gfx_text_fit(205,276,24,u,AC,c,340);
    if(t->what==TA_LOG&&tap_dup&&tap_was)gfx_text_fit(205,324,22,fm("ALREADY TODAY %s",clk(tap_was/60%24,tap_was%60)),AC,C_P,340);
    if(t->what==TA_LOG)two("UNDO",Z_TAPUNDO,0,C_R,"OK",Z_BACK,0,c); else one("OK",Z_BACK,0,c); }
static const char *target(int32_t*la,int32_t*lo,const char**old){ *old=0;
    if(find_kind==F_TAP){ const ui_tap_t*t=tap(); if(!t||!t->at[0])return 0; *la=t->lat; *lo=t->lon; *old=since(t->at[0]); return t->name; }
    if(find_kind==F_DROP){ const ui_drop_t*d=drop(); if(!d)return 0; *la=d->lat; *lo=d->lon; return d->mine?"YOUR NOTE":fm("FROM %s",d->who); }
    for(int i=0;i<ui_peer_n;i++)if(ui_peers[i].node==(uint32_t)find_i&&ui_peers[i].place){ const ui_peer_t*p=&ui_peers[i]; *la=p->lat; *lo=p->lon; *old=p->spot_min<1?"JUST NOW":fm("%d MIN AGO",p->spot_min); return p->name; } return 0; }
static void s_find(void){ gfx_clear(); gfx_ghost(); int32_t la=0,lo=0; const char*old,*n=target(&la,&lo,&old); if(!n){ mid(236,28,"GONE",C_P); return; } gfx_text_fit(205,36,24,n,AC,C_B,280);
    if(!M.gps.on){ mid(180,28,"GPS IS OFF",C_P); if(old)mid(232,22,old,C_HINT); one("TURN GPS ON",UA_GPS,1,C_G); return; } if(!M.gps.fix){ mid(190,28,"LOOKING FOR GPS",C_A); mid(240,22,"IT NEEDS OPEN SKY",C_HINT); if(old)mid(290,22,old,C_HINT); return; }
    float t,m=way(la,lo,&t); bool aim=M.gps.course>=0&&M.gps.kmh>2.2f; float a=aim?t-M.gps.course*.0174533f:t,c=cosf(a),s=sinf(a); rgb_t k=m<20?C_G:C_A;
    gfx_ring(205,206,118,4,1,C_D); if(!aim){ gfx_rect(188,76,34,28,C_BG); mid(78,24,"N",C_HINT); }
    if(m<20)gfx_disc(205,206,40,k); else { float P[4][2]={{0,-88},{56,64},{0,30},{-56,64}},q[4][2]; for(int j=0;j<4;j++){ q[j][0]=205+P[j][0]*c-P[j][1]*s; q[j][1]=206+P[j][0]*s+P[j][1]*c; } gfx_tri(q[0][0],q[0][1],q[1][0],q[1][1],q[2][0],q[2][1],k); gfx_tri(q[0][0],q[0][1],q[2][0],q[2][1],q[3][0],q[3][1],k); }
    mid(340,44,m<20?"HERE":far_text(m),C_P); mid(396,22,m<20?"LOOK AROUND":compass(t),k); gfx_text_fit(205,430,20,aim?old?old:"":"WALK TO AIM IT",AC,C_HINT,260); }
static bool tastic(const char*t,rgb_t c){ if(M.radio.state==RS_ON&&!M.radio.net)return true; head(t,0,c); mid(130,28,M.radio.net&&M.radio.state==RS_ON?"NEEDS MESHTASTIC":M.radio.state==RS_STARTING?"STARTING":"RADIO IS OFF",C_P); if(M.radio.state!=RS_STARTING)one("USE MESHTASTIC",UA_RADIO,2,C_R); return false; }
static int pack_n(void){ int n=0; for(int i=0;i<ui_peer_n;i++)n+=ui_peers[i].pack; return n; }
static void s_pack(void){ gfx_clear(); gfx_ghost(); if(!tastic("PACK",C_G)){ wrap(44,190,22,38,"FRIENDS ON YOUR PRIVATE RADIO CHANNEL, WITH NO CELL SIGNAL.",330,0,4,C_HINT); return; } int o=(int)scroll[S_PACK],first=o/62,k=0,n=pack_n(); bool on=M.radio.share_min>0;
    if(!n){ mid(124,28,"NO ONE YET",C_P); wrap(44,186,22,38,hush_ch(-1)<0?"MAKE A PRIVATE CHANNEL IN THE PHONE APP AND GIVE IT TO YOUR FRIENDS.":"FRIENDS SHOW UP HERE WHEN THEIR RADIO SENDS ON YOUR PRIVATE CHANNEL.",330,0,5,C_HINT); }
    for(int i=0;i<ui_peer_n;i++){ const ui_peer_t*p=&ui_peers[i]; if(!p->pack)continue; int y=92+k*62-o; if(k++<first||y<70||y>336)continue; row(y,62,p->name,p->place&&p->far_m>=0?far_text(p->far_m):p->place?"SPOT":p->ago_min<1?"NOW":p->ago_min<60?fm("%d MIN",p->ago_min):fm("%d H",p->ago_min/60),p->ago_min<20?C_G:C_HINT,false,p->place?Z_PEER:0,(int32_t)p->node); }
    gfx_rect(0,0,SW,84,C_BG); head("PACK",on?fm("SHARING %d MIN",M.radio.share_min):fm("%d",n),C_G); gfx_rect(0,384,SW,118,C_BG); if(on)one("STOP SHARING",UA_SHARE,-1,C_R); else if(hush_ch(-1)>=0)one("SHARE MY SPOT",Z_GO,S_SHARE,C_G); }
static int share_ch=-1; static void s_share(void){ gfx_clear(); gfx_ghost(); head("SHARE MY SPOT",0,C_G); if(share_ch<0||share_ch>=M.radio.chans||M.radio.chan[share_ch].open){ mid(200,24,"NO PRIVATE CHANNEL",C_R); return; } mid(100,20,"EVERYONE ON",C_G); gfx_text_fit(205,132,32,ch_name(share_ch),AC,C_P,330); int y=184; if(hush_ch(share_ch)>=0||hush_ch(-1)!=share_ch){ mid(182,22,"CHANGE CHANNEL",C_B); zone(0,92,SW,124,Z_SHARECH,0); y=226; } wrap(44,y,22,36,"CAN SEE WHERE YOU ARE FOR 4 HOURS. IT KEEPS GPS ON, WHICH USES BATTERY.",326,0,4,C_HINT); two("BACK",Z_BACK,0,C_A,"SHARE",Z_SHARE,0,C_G); }
static void s_wire(void){ gfx_clear(); gfx_ghost(); if(!tastic("TRIPWIRE",C_R)){ wrap(44,190,22,38,"BUZZES WHEN A RADIO SENSOR ON A GATE, SHED OR MAILBOX TRIPS.",330,0,4,C_HINT); return; } head("TRIPWIRE",M.set.quiet?"QUIET":"ARMED",C_R);
    if(!ui_trip_n){ mid(116,28,"NOTHING TRIPPED",C_P); wrap(44,180,22,38,hush_ch(-1)<0?"MAKE A PRIVATE CHANNEL IN THE PHONE APP FIRST, FOR YOUR SENSORS.":"LISTENING FOR MESHTASTIC SENSORS ON YOUR PRIVATE CHANNELS.",330,0,5,C_HINT); return; }
    for(int i=0;i<ui_trip_n&&i<4;i++){ const ui_trip_t*t=&ui_trips[i]; int y=92+i*72; gfx_text_fit(40,y,24,t->text[0]?t->text:"TRIPPED",AL,i?C_HINT:C_P,330); gfx_text_fit(40,y+32,20,t->name,AL,C_R,180); gfx_text_fit(370,y+32,20,since(t->at),AR,C_A,146); } one("CLEAR",Z_TRIPCLEAR,0,C_R); }
static void s_trip(void){ gfx_clear(); gfx_ghost(); gfx_rect(0,0,SW,200,C_R); mid(98,48,"TRIPPED",C_INK); gfx_text_fit(205,224,30,trip.name,AC,C_P,330); int n=wrap(44,274,24,38,trip.text,326,0,2,C_A); (void)n; mid(352,22,since(trip.at),C_HINT); one("OK",Z_BACK,0,C_R); }
static void s_drops(void){ gfx_clear(); gfx_ghost(); int o=(int)scroll[S_DROPS],first=o/62; if(!ui_drop_n)wrap(44,112,22,40,"LEAVE A NOTE AT A PLACE. IT OPENS ONLY WHEN YOU, OR A FRIEND, GET THERE WITH GPS ON.",330,0,5,C_HINT);
    for(int i=first;i<ui_drop_n&&i<first+5;i++){ int y=92+i*62-o; const ui_drop_t*d=&ui_drops[i]; if(y>=70&&y<=336)row(y,62,d->mine?d->text:d->who,d->open?"OPEN":M.gps.on&&M.gps.fix?far_text(way(d->lat,d->lon,0)):d->mine&&d->sent?"SENT":"LOCKED",d->open?C_G:C_B,d->fresh,Z_DROP,(int32_t)d->id); }
    gfx_rect(0,0,SW,84,C_BG); head("DEAD DROP",fm("%d",ui_drop_n),C_B); gfx_rect(0,384,SW,118,C_BG); if(ui_drop_n<DROPS_MAX)one("LEAVE ONE HERE",Z_GO,S_DROPNEW,C_B); else one("FULL",0,0,C_D); }
static void s_drop(void){ gfx_clear(); gfx_ghost(); const ui_drop_t*d=drop(); if(!d){ mid(236,28,"GONE",C_P); return; } bool see=d->open||d->mine; head("NOTE",d->at?since(d->at):0,C_B); if(!d->mine)gfx_text_fit(205,98,22,fm("FROM %s",d->who),AC,C_G,330);
    if(see)wrap(44,d->mine?102:130,22,32,d->text,326,0,6,C_P); else { mid(150,40,"LOCKED",C_A); mid(216,22,"GO THERE TO READ IT",C_P); }
    if(!d->open)mid(334,24,M.gps.on&&M.gps.fix?far_text(way(d->lat,d->lon,0)):M.gps.on?"LOOKING FOR GPS":"GPS IS OFF",C_B); else mid(334,22,"FOUND",C_G);
    two("REMOVE",Z_DROPDEL,0,C_R,"FIND",Z_FIND,F_DROP,C_B); }
static void s_dropto(void){ gfx_clear(); gfx_ghost(); head("LEAVE IT HERE",0,C_B); wrap(40,92,22,28,k_buf,334,0,6,C_P); bool r=M.radio.state==RS_ON&&!M.radio.net; if(drop_to>=0&&(!r||drop_to>=M.radio.chans||M.radio.chan[drop_to].open))drop_to=-1; gfx_text_fit(205,268,22,fm("FOR %s",drop_to<0?"ME":ch_name(drop_to)),AC,C_G,330); if(r&&hush_ch(-1)>=0){ mid(298,22,"CHANGE",C_B); zone(0,250,SW,80,Z_DROPTO,0); }
    bool ok=M.gps.on&&M.gps.fix&&M.gps.hdop<5; mid(346,22,ok?"GPS IS READY":M.gps.on?"LOOKING FOR GPS":"GPS IS OFF",ok?C_G:C_A); if(ok)two("BACK",Z_BACK,0,C_A,"LEAVE IT",Z_LEAVE,0,C_B); else if(!M.gps.on)one("TURN GPS ON",UA_GPS,1,C_G); else one("BACK",Z_BACK,0,C_A); }
static void tap_save(void){ ui_action(UA_TAPS_SAVE,0); } static void drop_save(void){ ui_action(UA_DROPS_SAVE,0); }
static void go_slide(int s); static void go_back(void); static void timer_go(void); static void app_run(int k,bool slide);
static void spot_begin(void){ spot=tap_i; spot_t=0; spot_lost=false; spot_gps=!M.gps.on; if(spot_gps)ui_action(UA_GPS,1); }
static void tap_do(void){ ui_tap_t*t=tap(); if(!t)return; tap_dup=0; tap_was=0; spot_lost=false;
    switch(t->what){
    case TA_APP: if(t->arg){ int k=card_app(t->app); if(k>=0){ app_run(k,false); return; } } else for(int i=0;i<NBASE;i++)if(!strcmp(APP[i].n,t->app)){ ui_go(APP[i].s); return; } break;
    case TA_TIMER: t_len=t->arg*60000; timer_go(); ui_go(S_TIMER); return;
    case TA_LOG: { uint32_t n=stamp(); tap_dup=t->at[0]&&n&&t->at[0]/1440==n/1440; tap_was=t->at[0]; memmove(t->at+1,t->at,3*sizeof*t->at); t->at[0]=n; tap_save(); break; }
    case TA_SPOT: spot_begin(); break; case TA_MUSIC: ui_action(UA_MEDIA,2); break; case TA_QUIET: M.set.quiet^=1; ui_action(UA_SETTINGS,-1); break; }
    ui_go(S_TAPPED); ui_dirty(); }
void ui_tapped(const uint8_t*u,int n,bool passing){ if(n<4||n>10||urgent(cur))return; int i=tap_find(u,n); if(tgt>=0){ settle=1; finish(); }
    if(i<0){ if(cur!=S_TAPS)return; ui_action(UA_NUDGE,0); if(passing||ui_tap_n>=TAPS_MAX){ tap_i=passing?-2:-3; ui_go(S_TAPNO); return; } memset(new_uid,0,sizeof new_uid); memcpy(new_uid,u,(size_t)n); new_n=n; ui_go(S_PICK); return; }
    if((cur!=S_TAPS&&cur!=S_FACE&&cur!=S_TAPPED)||(cur==S_TAPS&&added&&i==ui_tap_n-1&&(uint64_t)now-added<4000))return; ui_action(UA_NUDGE,0); tap_i=i; if(cur==S_TAPPED)ui_home(); tap_do(); }
static void s_tapno(void){ gfx_clear(); gfx_ghost(); head("STICKER",0,C_R); mid(120,28,tap_i==-3?"NO ROOM":"NOT THIS ONE",C_R); wrap(44,180,22,40,tap_i==-3?"REMOVE A STICKER FIRST.":"IT GIVES A NEW NUMBER EVERY TIME, LIKE PHONES AND SOME CARDS DO. USE A PLAIN NFC STICKER.",330,0,5,C_P); one("OK",Z_BACK,0,C_A); }
bool ui_wants_tap(void){ return M.set.taps&&tgt<0&&(cur==S_TAPS||(ui_tap_n&&(cur==S_FACE||cur==S_TAPPED))); }
static void tap_add(int arg,const char*name){ if(ui_tap_n>=TAPS_MAX)return; ui_tap_t*t=&ui_taps[ui_tap_n]; memset(t,0,sizeof*t); memcpy(t->uid,new_uid,10); t->n=(uint8_t)new_n; t->what=(uint8_t)new_what; t->arg=(uint8_t)arg; strcpy(t->app,new_app); snprintf(t->name,sizeof t->name,"%s",name); tap_i=ui_tap_n++; added=(uint64_t)now; tap_save(); while(sp>0&&stack[sp-1]!=S_TAPS)sp--; ui_home(); wheel=0; ui_go(S_TAPS); }
bool ui_place_tick(uint64_t ms,uint32_t*wait){ bool good=M.gps.on&&M.gps.fix&&M.gps.hdop<5; *wait=60000; bool woke=false;
    if(spot>=0){ if(!spot_t)spot_t=ms; ui_tap_t*t=spot<ui_tap_n?&ui_taps[spot]:0; if(!t)spot=-1; else if(good){ t->lat=(int32_t)lround(M.gps.lat*1e7); t->lon=(int32_t)lround(M.gps.lon*1e7); t->at[0]=stamp(); if(!t->at[0])t->at[0]=1; spot=-1; tap_save(); ui_action(UA_NUDGE,1); ui_dirty(); if(spot_gps)ui_action(UA_GPS,0); } else if(ms-spot_t>300000||(!M.gps.on&&ms-spot_t>5000)){ spot=-1; spot_lost=true; ui_action(UA_NUDGE,1); ui_dirty(); if(spot_gps&&M.gps.on)ui_action(UA_GPS,0); } else *wait=2000; }
    if(good)for(int i=0;i<ui_drop_n;i++){ ui_drop_t*d=&ui_drops[i]; if(d->open||(d->mine&&d->sent))continue; float m=way(d->lat,d->lon,0); if(!d->away&&m>120){ d->away=true; drop_save(); } if(d->away&&m<45){ d->open=d->fresh=true; drop_save(); woke=true; drop_id=d->id; if(!urgent(cur))ui_go(S_DROP); ui_dirty(); break; } }
    if(good)for(int i=0;i<ui_drop_n;i++)if(!ui_drops[i].open&&*wait>15000)*wait=15000; return woke; }
void ui_trip_in(const char*name,const char*text){ memmove(ui_trips+1,ui_trips,(TRIPS_MAX-1)*sizeof*ui_trips); if(ui_trip_n<TRIPS_MAX)ui_trip_n++; ui_trip_t*t=&ui_trips[0]; memset(t,0,sizeof*t); gfx_plain(t->name,sizeof t->name,name); gfx_plain(t->text,sizeof t->text,text); t->at=stamp(); trip=*t; if(!urgent(cur)||cur==S_TRIP){ if(cur!=S_TRIP)ui_go(S_TRIP); } ui_dirty(); }
bool ui_drop_in(uint32_t id,const char*who,int32_t la,int32_t lo,const char*text){ for(int i=0;i<ui_drop_n;i++)if(ui_drops[i].id==id)return false; if(ui_drop_n>=DROPS_MAX){ int k=DROPS_MAX-1; while(k>=0&&!ui_drops[k].open)k--; if(k<0)return false; memmove(ui_drops+k,ui_drops+k+1,(size_t)(ui_drop_n-1-k)*sizeof*ui_drops); ui_drop_n--; }
    memmove(ui_drops+1,ui_drops,(size_t)ui_drop_n*sizeof*ui_drops); ui_drop_n++; ui_drop_t*d=&ui_drops[0]; memset(d,0,sizeof*d); d->id=id; d->lat=la; d->lon=lo; d->at=stamp(); d->away=d->fresh=true; gfx_plain(d->who,sizeof d->who,who); gfx_plain(d->text,sizeof d->text,text); drop_save(); ui_dirty(); return true; }
static bool near_act(zone_t z){ ui_tap_t*t=tap(); switch(z.act){
    case Z_TAP: tap_i=z.arg; go_slide(S_TAPONE); break;
    case Z_PICKED: new_what=z.arg; new_app[0]=0; if(z.arg==TA_APP)go_slide(S_TAPAPP); else if(z.arg==TA_TIMER)go_slide(S_TAPMIN); else if(z.arg<TA_MUSIC)go_slide(S_TAPNAME); else tap_add(0,""); break;
    case Z_PICKAPP: { entry_t e=app_at(z.arg); if(e.s==S_APP)snprintf(new_app,sizeof new_app,"%s",ui_items[e.arg].id); else snprintf(new_app,sizeof new_app,"%s",e.n); tap_add(e.s==S_APP,""); break; }
    case Z_PICKMIN: tap_add(z.arg,""); break;
    case Z_TYPED: { const char*c=k_buf; while(*c==' ')c++; if(!*c)break; if(cur==S_DROPNEW)go_slide(S_DROPTO); else { char p[61]; gfx_plain(p,sizeof p,c); tap_add(0,p); } break; }
    case Z_TAPDROP: if(t){ int k=(int)(t-ui_taps); if(spot>=0){ if(spot_gps)ui_action(UA_GPS,0); spot=-1; } memmove(t,t+1,(size_t)(ui_tap_n-1-k)*sizeof*t); ui_tap_n--; tap_i=-1; tap_save(); } go_back(); break;
    case Z_TAPDO: tap_do(); break;
    case Z_TAPUNDO: if(t&&t->what==TA_LOG){ memmove(t->at,t->at+1,3*sizeof*t->at); t->at[3]=0; tap_save(); } go_back(); break;
    case Z_FIND: find_kind=z.arg; go_slide(S_FIND); break; case Z_PEER: find_kind=F_PEER; find_i=z.arg; go_slide(S_FIND); break;
    case Z_SHARECH: share_ch=hush_ch(share_ch); if(share_ch<0)share_ch=hush_ch(-1); break; case Z_SHARE: ui_action(UA_SHARE,share_ch); go_back(); break;
    case Z_TRIPCLEAR: ui_trip_n=0; break; case Z_DROP: { drop_id=(uint32_t)z.arg; ui_drop_t*d=drop(); if(d&&d->fresh){ d->fresh=false; drop_save(); } go_slide(S_DROP); break; }
    case Z_DROPTO: drop_to=hush_ch(drop_to); break;
    case Z_DROPDEL: { ui_drop_t*d=drop(); if(d){ memmove(d,d+1,(size_t)(ui_drop_n-1-(d-ui_drops))*sizeof*d); ui_drop_n--; drop_save(); } go_back(); break; }
    case Z_LEAVE: if(M.gps.fix&&ui_drop_n<DROPS_MAX){ static uint32_t seq; char p[121]; gfx_plain(p,sizeof p,k_buf); uint32_t id=(uint32_t)now*2654435761u+ ++seq; if(!id)id=1; ui_drop_in(id,"YOU",(int32_t)lround(M.gps.lat*1e7),(int32_t)lround(M.gps.lon*1e7),p); ui_drop_t*d=&ui_drops[0]; d->mine=true; d->away=d->fresh=false; d->sent=drop_to>=0; drop_save(); if(d->sent)ui_action(UA_DROP_SEND,drop_to); while(sp>1&&stack[sp-1]!=S_DROPS)sp--; } go_back(); break;
    default: return false; } return true; }
