/* SPDX-License-Identifier: MIT
 * Original clipped pixel compositor. No ROM code or font data embedded. */
#include "graphics.h"
#include <stdlib.h>
#include <string.h>
static unsigned char *shadow;
static volatile uint16_t *vram;
static int cx,cy,cw,ch,dx,dy,dw,dh;
static int bounds(int *x,int *y,int *w,int *h)
{
 if(*w<=0||*h<=0||*x>=FXG_WIDTH||*y>=FXG_HEIGHT)return 0;
 if(*x<0){if(*x<=-*w)return 0;*w+=*x;*x=0;}
 if(*y<0){if(*y<=-*h)return 0;*h+=*y;*y=0;}
 if(*w>FXG_WIDTH-*x)*w=FXG_WIDTH-*x;
 if(*h>FXG_HEIGHT-*y)*h=FXG_HEIGHT-*y;
 return 1;
}
static int clipped(int *x,int *y,int *w,int *h)
{
 int r,b;
 if(!shadow||!bounds(x,y,w,h))return 0;
 r=*x+*w;b=*y+*h;
 if(*x<cx)*x=cx;
 if(*y<cy)*y=cy;
 if(r>cx+cw)r=cx+cw;
 if(b>cy+ch)b=cy+ch;
 *w=r-*x;*h=b-*y;return *w>0&&*h>0;
}
static void damage(int x,int y,int w,int h)
{
 int r=x+w,b=y+h;
 if(!dw){dx=x;dy=y;dw=w;dh=h;return;}
 if(r<dx+dw)r=dx+dw;
 if(b<dy+dh)b=dy+dh;
 if(x<dx)dx=x;
 if(y<dy)dy=y;
 dw=r-dx;dh=b-dy;
}
static void pixel(int x,int y,unsigned color)
{
 unsigned p=(unsigned)y*FXG_WIDTH+(unsigned)x;
 unsigned char *b=shadow+(p>>1);color&=15U;
 *b=(unsigned char)((p&1U)?((*b&240U)|color):((*b&15U)|(color<<4)));
}
int fxg_open(volatile uint16_t *target)
{
 if(shadow||!target)return -1;
 shadow=calloc(FXG_WIDTH*FXG_HEIGHT/2,1);
 if(!shadow)return -1;
 vram=target;fxg_clip(0,0,FXG_WIDTH,FXG_HEIGHT);dx=dy=0;dw=FXG_WIDTH;dh=FXG_HEIGHT;return 0;
}
void fxg_close(void){free(shadow);shadow=0;vram=0;dw=dh=0;}
void fxg_clip(int x,int y,int w,int h)
{
 if(!bounds(&x,&y,&w,&h)){cx=cy=cw=ch=0;return;}
 cx=x;cy=y;cw=w;ch=h;
}
void fxg_fill(int x,int y,int w,int h,unsigned color)
{
 int yy;unsigned byte;
 if(!clipped(&x,&y,&w,&h))return;
 color&=15U;byte=color*17U;
 for(yy=y;yy<y+h;++yy){
  unsigned char *out=shadow+(unsigned)yy*(FXG_WIDTH/2)+(unsigned)x/2;
  unsigned count=(unsigned)w;
  if(x&1){*out=(unsigned char)((*out&240U)|color);++out;--count;}
  memset(out,(int)byte,count/2);out+=count/2;
  if(count&1U)*out=(unsigned char)((*out&15U)|(color<<4));
 }
 damage(x,y,w,h);
}
void fxg_bitmap(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg)
{
 int xx,yy,left=x,top=y,w=(int)width,h=(int)height;
 if(!bits||width>16||height>16||!clipped(&x,&y,&w,&h))return;
 for(yy=y;yy<y+h;++yy)for(xx=x;xx<x+w;++xx){
  unsigned col=(unsigned)(xx-left),row=(unsigned)(yy-top);
  pixel(xx,yy,(bits[row*((width+7U)>>3)+(col>>3)]&(128U>>(col&7U)))?fg:bg);
 }
 damage(x,y,w,h);
}
void fxg_present(void)
{
 int y;
 if(!shadow||!dw)return;
 for(y=dy;y<dy+dh;++y){
  const unsigned char *in=shadow+(unsigned)y*(FXG_WIDTH/2)+(unsigned)dx/2;
  volatile uint16_t *out=vram+(unsigned)y*FXG_WIDTH+(unsigned)dx;
  unsigned count=(unsigned)dw,byte;
  if(dx&1){*out++=(uint16_t)(*in++&15U);--count;}
  while(count>=2U){byte=*in++;*out++=(uint16_t)(byte>>4);*out++=(uint16_t)(byte&15U);count-=2U;}
  if(count)*out=(uint16_t)(*in>>4);
 }
 dw=dh=0;
}
