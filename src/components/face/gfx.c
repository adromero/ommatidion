#include "gfx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#include "esp_heap_caps.h"
#define FAR EXT_RAM_BSS_ATTR
#define BIGALLOC(n) heap_caps_malloc(n, MALLOC_CAP_SPIRAM)
#else
#define FAR
#define BIGALLOC(n) malloc(n)
#endif
static __thread uint16_t *fb; static bool old_glass = true; static __thread int cy0=0,cy1=SH,sy0=0,sy1=SH; static __thread bool hush;
void gfx_clip(int y0,int y1){ cy0=y0<sy0?sy0:y0; cy1=y1>sy1?sy1:y1; }
void gfx_strip(uint16_t *b,int y0,int n,bool first){ fb=b-y0*SW; sy0=cy0=y0; sy1=cy1=y0+n; hush=!first; }
void (*gfx_text_hook)(int,int,int,int,const char*);
void gfx_target(uint16_t *f){ fb = f; sy0=cy0=0; sy1=cy1=SH; hush=false; }
void gfx_old_glass(bool on){ old_glass = on; }
static inline uint16_t pack(rgb_t c){ return ((c>>8)&0xF800)|((c>>5)&0x07E0)|((c>>3)&0x1F); }
static inline void blend(int x,int y,rgb_t c,int a){
    if((unsigned)x>=SW||y<cy0||y>=cy1||a<=0) return;
    uint16_t *p=&fb[y*SW+x];
    if(a>=255){ *p=pack(c); return; }
    uint32_t d=*p; int r=(d>>8)&0xF8,g=(d>>3)&0xFC,b=(d<<3)&0xF8;
    r+=(((int)(c>>16&255)-r)*a)>>8; g+=(((int)(c>>8&255)-g)*a)>>8; b+=(((int)(c&255)-b)*a)>>8;
    *p=(uint16_t)((r&0xF8)<<8|(g&0xFC)<<3|b>>3);
}
void gfx_rect(int x,int y,int w,int h,rgb_t c){
    if(x<0){w+=x;x=0;} if(y<cy0){h+=y-cy0;y=cy0;} if(x+w>SW)w=SW-x; if(y+h>cy1)h=cy1-y;
    uint16_t v=pack(c); for(int j=0;j<h;j++){ uint16_t*p=&fb[(y+j)*SW+x]; for(int i=0;i<w;i++)p[i]=v; }
}
void gfx_clear(void){ gfx_rect(0,0,SW,SH,C_BG); }
void gfx_image(const uint16_t *img){ memcpy(fb+cy0*SW,img+cy0*SW,(size_t)(cy1-cy0)*SW*2); }
void gfx_shade(int x,int y,int w,int h,rgb_t c,int a){ for(int j=y<cy0?cy0:y;j<y+h&&j<cy1;j++)for(int i=x;i<x+w;i++)blend(i,j,c,a); }
static inline float segd(float px,float py,float x0,float y0,float x1,float y1){
    float dx=x1-x0,dy=y1-y0,l=dx*dx+dy*dy,t=l>0?((px-x0)*dx+(py-y0)*dy)/l:0; t=t<0?0:t>1?1:t;
    dx=px-x0-t*dx; dy=py-y0-t*dy; return sqrtf(dx*dx+dy*dy);
}
void gfx_line(float x0,float y0,float x1,float y1,float w,rgb_t c){
    float r=w/2+1; int ax=(int)(fminf(x0,x1)-r),bx=(int)(fmaxf(x0,x1)+r+1),ay=(int)(fminf(y0,y1)-r),by=(int)(fmaxf(y0,y1)+r+1);
    if(ax<0)ax=0; if(ay<cy0)ay=cy0; if(bx>=SW)bx=SW-1; if(by>=cy1)by=cy1-1;
    float dy=y1-y0,dx=x1-x0;
    for(int y=ay;y<=by;y++){
        int lx=ax,hx=bx;
        if(fabsf(dy)>1){
            float k=dx/dy,m=r*sqrtf(1+k*k)+1,ya=y-r,yb=y+r,xa=x0+(ya-y0)*k,xb=x0+(yb-y0)*k;
            int l=(int)(fminf(xa,xb)-m),h=(int)(fmaxf(xa,xb)+m); if(l>lx)lx=l; if(h<hx)hx=h;
        }
        for(int x=lx;x<=hx;x++){ float a=w/2-segd(x,y,x0,y0,x1,y1)+.5f; if(a>0)blend(x,y,c,a>=1?255:(int)(a*255)); }
    }
}
void gfx_disc(float cx,float cy,float r,rgb_t c){ for(int y=(int)(cy-r-1)<cy0?cy0:(int)(cy-r-1);y<=cy+r+1&&y<cy1;y++)for(int x=(int)(cx-r-1);x<=cx+r+1;x++){ float a=r-hypotf(x-cx,y-cy)+.5f; if(a>0)blend(x,y,c,a>=1?255:(int)(a*255)); } }
void gfx_ring(float cx,float cy,float r,float w,float part,rgb_t c){
    float o=r+w/2+1,in=r-w/2-1;
    for(int y=(int)(cy-o)<cy0?cy0:(int)(cy-o);y<=cy+o&&y<cy1;y++)for(int x=(int)(cx-o);x<=cx+o;x++){
        float dx=x-cx,dy=y-cy,d2=dx*dx+dy*dy; if(d2>o*o||(in>0&&d2<in*in))continue;
        if(part<1){ float t=atan2f(dx,-dy)/6.2831853f; if(t<0)t+=1; if(t>part)continue; }
        float a=w/2-fabsf(sqrtf(d2)-r)+.5f; if(a>0)blend(x,y,c,a>=1?255:(int)(a*255));
    }
}
void gfx_tri(float x0,float y0,float x1,float y1,float x2,float y2,rgb_t c){
    int ay=(int)fminf(y0,fminf(y1,y2)),by=(int)fmaxf(y0,fmaxf(y1,y2)),ax=(int)fminf(x0,fminf(x1,x2)),bx=(int)fmaxf(x0,fmaxf(x1,x2));
    if(ay<cy0)ay=cy0; if(by>=cy1)by=cy1-1;
    for(int y=ay;y<=by;y++)for(int x=ax;x<=bx;x++){ float a=(x1-x0)*(y-y0)-(y1-y0)*(x-x0),b=(x2-x1)*(y-y1)-(y2-y1)*(x-x1),d=(x0-x2)*(y-y2)-(y0-y2)*(x-x2); if((a>=0&&b>=0&&d>=0)||(a<=0&&b<=0&&d<=0))blend(x,y,c,255); }
}
static const char *GL(char c){ switch(c){
case 'A':return"06 01 10 30 41 46;03 43";case 'B':return"03 33 42 41 30 00 06 36 45 44 33";case 'C':return"41 30 10 01 05 16 36 45";case 'D':return"00 30 41 45 36 06 00";
case 'E':return"40 00 06 46;03 33";case 'F':return"40 00 06;03 33";case 'G':return"41 30 10 01 05 16 36 45 43 23";case 'H':return"00 06;40 46;03 43";case 'I':return"00 06";
case 'J':return"40 45 36 16 05 04";case 'K':return"00 06;40 03 46";case 'L':return"00 06 46";case 'M':return"06 00 23 40 46";case 'N':return"06 00 46 40";case 'O':case '0':return"10 30 41 45 36 16 05 01 10";
case 'P':return"06 00 30 41 42 33 03";case 'Q':return"10 30 41 45 36 16 05 01 10;24 46";case 'R':return"06 00 30 41 42 33 03;23 46";case 'S':return"41 30 10 01 02 13 33 44 45 36 16 05";case 'T':return"00 40;20 26";
case 'U':return"00 05 16 36 45 40";case 'V':return"00 26 40";case 'W':return"00 16 23 36 40";case 'X':return"00 46;40 06";case 'Y':return"00 23 40;23 26";case 'Z':return"00 40 06 46";
case '1':return"02 20 26";case '2':return"01 10 30 41 42 06 46";case '3':return"01 10 30 41 42 33 13;33 44 45 36 16 05";case '4':return"36 30 04 44";case '5':return"40 00 03 33 44 45 36 16 05";
case '6':return"41 30 10 01 05 16 36 45 44 33 03";case '7':return"00 40 16";case '8':return"10 30 41 42 33 13 02 01 10;13 04 05 16 36 45 44 33";case '9':return"05 16 36 45 41 30 10 01 02 13 43";
case '-':return"03 33";case '.':return"06 06";case ',':return"05 06";case ':':return"02 02;05 05";case ';':return"02 02;05 06";case '?':return"01 10 30 41 42 23 24;26 26";case '!':return"00 04;06 06";case '/':return"06 40";
case '%':return"00 10 11 01 00;35 45 46 36 35;40 06";case '+':return"03 43;21 25";case '\'':return"00 01";case '"':return"00 01;20 21";case '(':return"20 11 15 26";case ')':return"00 11 15 06";case '=':return"02 42;04 44";
case '*':return"03 43;21 25;11 35;31 15";case '_':return"06 46";case '#':return"10 16;30 36;02 42;04 44";case '&':return"46 11 10 20 21 04 05 16 26 44";case '@':return"33 32 22 13 14 24 33 43 41 30 10 01 05 16 36";
case '$':return"41 30 10 01 02 13 33 44 45 36 16 05;20 26";case '<':return"30 03 36";case '>':return"00 33 06";case '\x7f':return"01 41 45 05 01";
case 'a':return"02 32 43 46;44 14 05 16 46";case 'b':return"00 06 36 45 43 32 02";case 'c':return"42 12 03 05 16 46";case 'd':return"40 46 16 05 03 12 42";case 'e':return"04 44 43 32 12 03 05 16 46";case 'f':return"30 20 11 16;02 32";case 'g':return"46 16 05 03 12 42 47 17";case 'h':return"00 06;02 32 43 46";case 'i':return"02 06;00 00";case 'j':return"22 26 17 07;20 20";case 'k':return"00 06;32 04 36";case 'l':return"00 05 16";case 'm':return"06 02 12 23 26;23 32 43 46";case 'n':return"02 06;02 32 43 46";case 'o':return"12 32 43 45 36 16 05 03 12";case 'p':return"07 02 32 43 45 36 06";case 'q':return"47 42 12 03 05 16 46";case 'r':return"02 06;03 12 32";case 's':return"42 12 03 14 34 45 36 06";case 't':return"10 15 26 36;02 32";case 'u':return"02 05 16 46;42 46";case 'v':return"02 26 42";case 'w':return"02 16 23 36 42";case 'x':return"02 46;42 06";case 'y':return"02 05 16 46;42 47 17";case 'z':return"02 42 06 46";
case '[':return"20 00 06 26";case ']':return"00 20 26 06";case '{':return"30 21 22 13 24 25 36";case '}':return"00 11 12 23 14 15 06";case '|':return"00 07";case '~':return"04 13 34 43";case '^':return"02 20 42";case '`':return"00 11";case '\\':return"00 46";case '\x01':return"10 30 41 45 36 16 05 01 10;14 32";case '\x02':return"05 06 46 45"; } return 0; }
static float gw(char c){ switch(c){case ' ':return 2.4f;case 'I':case '.':case ':':case ',':case ';':case '!':case '\'':case 'i':case '|':return 0;case 'l':case '`':return 1;case 'j':case '[':case ']':return 2;case 'f':case 'k':case 'r':case 't':case '{':case '}':return 3;case '1':case '"':case '(':case ')':return 2;case '-':case '<':case '>':return 3;} return 4; }
#define XS .78f
static float spc(int h){ return h>=60?2.1f:1.75f; }
int gfx_text_w(const char *s,int h){ float w=0,sp=spc(h); if(!*s)return 0; for(;*s;s++)w+=gw(*s)*XS+sp; return (int)((w-sp)*h/6+.5f); }
static float weight(int h,bool ink){ return ink?(h*.075f+1.9f):fmaxf(2.7f,h>=60?h*.072f:h*.098f); }
typedef struct { uint32_t key; uint16_t w,h; uint8_t pad,*a; } glyph_t;
#define NG 1024
FAR static glyph_t cache[NG];
static char making;
static const glyph_t *make(char c,int h,bool ink);
static const glyph_t *glyph(char c,int h,bool ink){
    uint32_t key=(uint8_t)c|(uint32_t)h<<8|(uint32_t)ink<<20|1u<<24,i=(key*2654435761u)>>22; for(int n=0;n<NG;n++,i=(i+1)%NG){ uint32_t k=__atomic_load_n(&cache[i].key,__ATOMIC_ACQUIRE); if(k==key)return &cache[i]; if(!k)break; }
    while(__atomic_test_and_set(&making,__ATOMIC_ACQUIRE)){} const glyph_t*g=make(c,h,ink); __atomic_clear(&making,__ATOMIC_RELEASE); return g; }
static const glyph_t *make(char c,int h,bool ink){
    uint32_t key=(uint8_t)c|(uint32_t)h<<8|(uint32_t)ink<<20|1u<<24, i=(key*2654435761u)>>22; int probe=0;
    for(;cache[i].key&&cache[i].key!=key;i=(i+1)%NG) if(++probe>=NG) return 0;
    glyph_t *g=&cache[i]; if(g->key) return g;
    const char *s=GL(c); if(!s) return 0;
    float seg[64][4]; int n=0; float un=h/6.f,wt=weight(h,ink);
    while(*s&&n<60){
        float px[24],py[24]; int k=0; while(*s&&*s!=';'){ if(*s==' '){s++;continue;} px[k]=s[0]-'0'; py[k]=s[1]-'0'; k++; s+=2; } if(*s==';')s++;
        #define ADD(a,b,e,f) do{ if(n<64){ seg[n][0]=(a)*XS*un;seg[n][1]=(b)*un;seg[n][2]=(e)*XS*un;seg[n][3]=(f)*un;n++; } }while(0)
        for(int q=1;q<k;q++){ float a=px[q-1],b=py[q-1],e=px[q],f=py[q];
            if(fabsf(e-a)==1&&fabsf(f-b)==1&&h>=20){ bool hz=q>1?py[q-2]==b:q+1<k?px[q+1]==e:true; float cx=hz?e:a,cy=hz?b:f,lx=a,ly=b;
                for(int t=1;t<=3;t++){ float u=t/3.f,v=1-u,x=v*v*a+2*v*u*cx+u*u*e,y=v*v*b+2*v*u*cy+u*u*f; ADD(lx,ly,x,y); lx=x; ly=y; } }
            else ADD(a,b,e,f); } }
    int pad=(int)(wt/2+(ink?2:7)); int W=(int)(4*XS*un+2*pad+2),H=h+2*pad+2; uint8_t *a=BIGALLOC(W*H); if(!a) return 0; float inv[64]; for(int j=0;j<n;j++){ float vx=seg[j][2]-seg[j][0],vy=seg[j][3]-seg[j][1],l=vx*vx+vy*vy; inv[j]=l>0?1/l:0; }
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ float d=1e9f; for(int j=0;j<n;j++){ float ux=x-pad-seg[j][0],uy=y-pad-seg[j][1],vx=seg[j][2]-seg[j][0],vy=seg[j][3]-seg[j][1],t=(ux*vx+uy*vy)*inv[j]; t=t<0?0:t>1?1:t; ux-=t*vx; uy-=t*vy; t=ux*ux+uy*uy; if(t<d)d=t; } d=sqrtf(d);
        float e=d-wt/2,v=.5f-e; if(v>1)v=1; if(v<0)v=0; if(!ink&&e>0){ float q=.34f*expf(-e/2.8f); if(q>v)v=q; } a[y*W+x]=(uint8_t)(v*255); }
    g->w=W; g->h=H; g->pad=pad; g->a=a; __atomic_store_n(&g->key,key,__ATOMIC_RELEASE); return g;
}
static void stamp(const glyph_t *g,int ox,int oy,rgb_t c,bool edge){
    uint8_t row[160]; int w=g->w; if(w>150)return; int cr=c>>16&255,cg=c>>8&255,cb=c&255; uint16_t solid=pack(c);
    int j0=cy0-oy<0?0:cy0-oy,j1=cy1-oy<g->h?cy1-oy:g->h,x0=ox-1<0?-ox:-1,x1=ox+w+2>SW?SW-ox:w+2;
    for(int j=j0;j<j1;j++){ memset(row,0,3); memcpy(row+3,g->a+j*w,w); memset(row+3+w,0,4); const uint8_t *m=row+3; uint16_t *p=fb+(oy+j)*SW+ox;
        for(int i=x0;i<x1;i++){ int a=m[i],l=0,q=0; if(edge){ l=i>=2?m[i-2]:0; q=m[i+1]; if(l<3)l=0; if(q<3)q=0; } if(a<3){ a=0; if(!l&&!q)continue; }
            uint32_t d=p[i];
            if(l){ int t=(cb*(l*3/5))>>11; if(t>(int)(d&31))d=(d&0xFFE0)|(uint32_t)t; }
            if(a==255)d=solid; else if(a){ int r=(d>>8)&0xF8,G=(d>>3)&0xFC,B=(d<<3)&0xF8; r+=((cr-r)*a)>>8; G+=((cg-G)*a)>>8; B+=((cb-B)*a)>>8; d=(uint32_t)((r&0xF8)<<8|(G&0xFC)<<3|B>>3); }
            if(q){ int t=(cr*(q*3/5))>>11; if(t>(int)(d>>11))d=(d&0x07FF)|(uint32_t)t<<11; }
            p[i]=(uint16_t)d; } }
}
bool gfx_warm(void){ static int k; static const uint8_t H[]={24,22,30,20,28,26,25,25|128,24|128,30|128}; static const char L[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:-"; enum { N=sizeof L-1 };
    if(k>=N*(int)sizeof H)return false; uint8_t h=H[k/N]; glyph(L[k%N],h&127,h>>7); k++; return true; }
void gfx_text(int x,int y,int h,const char *s,int al,rgb_t c){
    int tw=gfx_text_w(s,h); float cx=al==AC?x-tw/2.f:al==AR?x-tw:x,sp=spc(h); bool ink=c==C_INK;
    if(gfx_text_hook&&*s&&!hush) gfx_text_hook((int)cx,y,tw,h,s);
    if(y+h+12<cy0||y-12>=cy1)return;
    for(;*s;s++){ const glyph_t *g=*s==' '?0:glyph(*s,h,ink);
        if(g)stamp(g,(int)(cx+.5f)-g->pad,y-g->pad,c,old_glass&&!ink);
        cx+=(gw(*s)*XS+sp)*h/6; }
}
void gfx_text_fit(int x,int y,int h,const char *s,int al,rgb_t c,int maxw){
    char b[100]; strncpy(b,s,95); b[95]=0; int n=(int)strlen(b);
    if(gfx_text_w(b,h)>maxw) while(n>1){ n--; while(n>1&&b[n-1]==' ')n--; b[n]='.';b[n+1]='.';b[n+2]=0; if(gfx_text_w(b,h)<=maxw)break; }
    gfx_text(x,y,h,b,al,c);
}
void gfx_ghost(void){
    static const char *t="1427"; float cx=205-gfx_text_w(t,92)/2.f; for(;*t;t++){ const glyph_t*g=glyph(*t,92,false); if(g)for(int j=cy0-86+g->pad>0?cy0-86+g->pad:0;j<g->h&&86-g->pad+j<cy1;j++)for(int i=0;i<g->w;i++)if(g->a[j*g->w+i]>9)blend((int)cx-g->pad+i,86-g->pad+j,0xb9c9a8,g->a[j*g->w+i]*26/255); cx+=(gw(*t)*XS+spc(92))*92/6; }
}
void gfx_glass(void){
    static uint8_t *m; enum { X0=225,Y0=310,W=SW-X0,H=SH-Y0 };
    if(!m&&(m=BIGALLOC(W*H)))for(int y=0;y<H;y++)for(int x=0;x<W;x++){ float fx=x+X0-372,fy=y+Y0-430,d=fx*fx/22500.f+fy*fy/14400.f; m[y*W+x]=d<1?(uint8_t)(70*(1-d)*(1-d)):0; }
    gfx_shade(0,295,SW,2,0x020404,95); if(m)for(int y=cy0>Y0?cy0-Y0:0;y<H&&y+Y0<cy1;y++)for(int x=0;x<W;x++)if(m[y*W+x])blend(x+X0,y+Y0,0x020404,m[y*W+x]); }
void gfx_plain(char *o,int n,const char *s){
    static const char lat[]="AAAAAAACEEEEIIIIDNOOOOOXOUUUUYTSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYTY"; int k=0; bool box=false;
    while(*s&&k<n-1){ uint8_t c=(uint8_t)*s; uint32_t u; int l=c<0x80?1:c>=0xF0?4:c>=0xE0?3:2; u=l==1?c:l==2?c&31:l==3?c&15:c&7; for(int i=1;i<l;i++){ if((s[i]&0xC0)!=0x80){l=i;break;} u=u<<6|(s[i]&63); } s+=l; char q=0;
        if(u>='a'&&u<='z')q=(char)(u-32); else if(u==' '||u=='\n'||u=='\t'||u==0xA0)q=' '; else if(u>32&&u<127)q=GL((char)u)?(char)u:u=='['||u=='{'?'(':u==']'||u=='}'?')':u=='|'?'/':u=='`'?'\'':'-';
        else if(u>=0xC0&&u<=0xFF)q=lat[u-0xC0]; else if(u==0x2018||u==0x2019)q='\''; else if(u==0x201C||u==0x201D)q='"'; else if(u==0x2013||u==0x2014)q='-'; else if(u==0x2026)q='.';
        else if((u>=0x200B&&u<=0x200F)||(u>=0xFE00&&u<=0xFE0F)||(u>=0x1F3FB&&u<=0x1F3FF)||(u>=0x300&&u<=0x36F)||(u>=0x2066&&u<=0x2069)||u==0xA1||u==0xBF||u<32)continue; else q='\x7f';
        if(q=='\x7f'&&box)continue; box=q=='\x7f'; if(q==' '&&k&&o[k-1]==' ')continue; o[k++]=q; } o[k]=0; }
