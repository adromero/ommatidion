#pragma once
#include <stdint.h>
#include <stdbool.h>
#define SW 410
#define SH 502
typedef uint32_t rgb_t;
enum { C_BG=0x050908, C_P=0xcfdccb, C_G=0x4f9a6d, C_B=0x3f74a6, C_R=0xc0412b, C_A=0xcc8e35, C_D=0x24403a, C_INK=0x050908, C_DK=0x13231f, C_HINT=0x5f8f73 };
enum { AL, AC, AR };
void gfx_target(uint16_t *fb);
void gfx_old_glass(bool on);
void gfx_clear(void);
void gfx_image(const uint16_t *img);
void gfx_rect(int x,int y,int w,int h,rgb_t c);
void gfx_shade(int x,int y,int w,int h,rgb_t c,int a);
void gfx_line(float x0,float y0,float x1,float y1,float w,rgb_t c);
void gfx_ring(float cx,float cy,float r,float w,float part,rgb_t c);
void gfx_disc(float cx,float cy,float r,rgb_t c);
void gfx_tri(float x0,float y0,float x1,float y1,float x2,float y2,rgb_t c);
int  gfx_text_w(const char *s,int h);
void gfx_text(int x,int y,int h,const char *s,int align,rgb_t c);
void gfx_text_fit(int x,int y,int h,const char *s,int align,rgb_t c,int maxw);
void gfx_glass(void); void gfx_clip(int y0,int y1); void gfx_strip(uint16_t *b,int y0,int n,bool first); bool gfx_warm(void);
void gfx_ghost(void);
void gfx_plain(char *dst,int n,const char *utf8);
extern void (*gfx_text_hook)(int x,int y,int w,int h,const char *s);
