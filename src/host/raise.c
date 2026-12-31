#include <stdio.h>
#include <stdlib.h>
#include "raise.h"
static raise_t r; static int t, fired, bad; static unsigned sd=5; static int nz(int a){ sd=sd*1103515245+12345; return (int)(sd>>16)%(2*a+1)-a; }
static void to(float p0,float r0,float p1,float r1,int ms,int noise){ for(int k=0;k<ms;k+=40){ float u=(float)k/ms,p=(p0+(p1-p0)*u)*.01745f,q=(r0+(r1-r0)*u)*.01745f; t+=40; if(raise_step(&r,(int)(1024*sinf(q)*cosf(p))+nz(noise),(int)(1024*sinf(p))+nz(noise),(int)(1024*cosf(p)*cosf(q))+nz(noise),40,false)&&!fired)fired=t; } }
static void start(void){ r=(raise_t){0}; t=fired=0; }
static void want(const char*n,bool yes,int from,int lim){ bool ok=yes?fired&&fired-from<=lim:!fired; if(!ok)bad++; printf("%-44s %s %d ms\n",n,ok?"ok":"WRONG",fired?fired-from:0); }
int main(void){
  start(); to(-80,0,-80,0,400,15); int a=t; to(-80,0,-25,0,400,40); to(-25,0,-25,0,800,20); want("arm down, raise to look",true,a,760);
  start(); to(0,85,0,85,400,15); a=t; to(0,85,10,15,300,40); to(10,15,10,15,800,20); want("wrist on its side, turn to look",true,a,650);
  start(); to(-20,0,-20,0,300,15); to(-20,0,-80,0,400,40); to(-80,0,-80,0,300,15); a=t; to(-80,0,-20,0,400,40); to(-20,0,-20,0,800,20); want("look, lower, look again",true,a,760);
  start(); to(0,0,0,0,20000,12); want("flat on a table",false,0,0);
  start(); to(5,5,5,5,5000,60); want("typing",false,0,0);
  start(); for(int i=0;i<30;i++){ to(-85,0,-60,0,500,120); to(-60,0,-95,0,500,120); } want("walking, arms swinging",false,0,0);
  start(); for(int i=0;i<20;i++){ to(-80,0,-10,0,240,200); to(-10,0,-80,0,240,200); } want("running, arms bent and pumping",false,0,0);
  start(); to(0,180,0,180,2000,20); want("face down",false,0,0);
  start(); for(int i=0;i<20;i++){ to(-80,0,-15,0,300,60); to(-15,0,-15,0,160,40); to(-15,0,-80,0,300,60); } want("reaching out and straight back",false,0,0);
  start(); for(int i=0;i<20;i++){ to(-80,0,-15,0,300,60); to(-15,0,-15,0,900,150); to(-15,0,-80,0,300,60); } want("carrying, hand level but busy",false,0,0);
  start(); for(int i=0;i<10;i++){ to(-80,0,-50,0,300,40); to(-50,0,-50,0,900,20); to(-50,0,-80,0,300,40); } want("hand on hip or wheel, screen tilted away",false,0,0);
  start(); for(int i=0;i<10;i++){ to(0,0,0,24,300,20); to(0,24,0,24,700,15); to(0,24,0,0,300,20); } want("small turns while already level",false,0,0);
  printf("raise problems: %d\n",bad); return bad!=0; }
