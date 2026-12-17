/* SPDX-License-Identifier: MIT
 * Checked pixel backend: bounds, clipped overlap, Shift-JIS and small damage. */
#include "draw.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static unsigned char pixels[512*512];
static int cx,cy,cw,ch;
static unsigned fills,glyphs,wide_glyphs,begins,ends;
void fxp_begin_draw(void){++begins;}
void fxp_end_draw(void){++ends;}
void fxp_clip(int x,int y,int w,int h)
{assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=512&&y+h<=512);cx=x;cy=y;cw=w;ch=h;}
static void put(int x,int y,unsigned color)
{
 assert(color<16);
 if(x>=cx&&y>=cy&&x<cx+cw&&y<cy+ch){assert(x>=0&&y>=0&&x<512&&y<512);pixels[y*512+x]=(unsigned char)color;}
}
void fxp_fill(int x,int y,int w,int h,unsigned color)
{
 int i,j;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=512&&y+h<=512);++fills;
 for(j=y;j<y+h;++j)for(i=x;i<x+w;++i)put(i,j,color);
}
void fxp_glyph(int x,int y,uint16_t code,unsigned fg,unsigned bg,int wide)
{
 int i,j,width=wide?16:8;assert(x>=0&&y>=0&&x+width<=512&&y+16<=512);
 assert(code<=255 || wide);++glyphs;if(wide)++wide_glyphs;
 for(j=0;j<16;++j)for(i=0;i<width;++i)put(x+i,y+j,code==' '?bg:((i+j)%2?fg:bg));
}
static void window_damage(struct fxd_display *d,struct fxw_manager *m)
{struct fxw_rect r;if(fxw_take_damage(m,&r)>0)fxd_damage(d,&r);}
int main(void)
{
 static struct fxd_display d;static struct fx_system s;
 struct fxw_manager m;fx_handle terminal;fxw_handle a,b;
 struct fx_damage td;struct fxl_parts p;unsigned count,before;unsigned char outside;
 const struct fxw_rect extreme={INT_MIN,INT_MIN,INT_MAX,INT_MAX};
 fx_initialize(&s);assert(!fxw_initialize(&m,512,512));terminal=fx_open(&s,60,24);assert(terminal);
 a=fxw_open(&m,(struct fxw_rect){14,96,484,408},"Pixel terminal",terminal);assert(a);
 assert(fxl_layout(fxw_view(&m,a)->rect,&p));
 assert(fx_write(&s,terminal,(const uint8_t *)"AB\x82\xa0",4)==0);
 {const char colored[]="\x1b[2;2H\x1b[44m \x1b[0m";
  assert(fx_write(&s,terminal,(const uint8_t *)colored,sizeof colored-1)==0);}
 fxd_initialize(&d);fxd_status(&d,"F2 new | F10 exit",(const unsigned char *)"",-1);
 window_damage(&d,&m);count=fxd_render(&d,&m,&s);assert(count&&wide_glyphs);
 /* An almost empty 1440-cell terminal must not issue 1440 glyph draws.
  * Its blank client pixels still need the correct cleared background. */
 assert(glyphs<160);
 assert(pixels[(p.client.y+10*16)*512+p.client.x+10*8]==0);
 assert(pixels[(p.client.y+16)*512+p.client.x+8]==4);
 assert(fxd_render(&d,&m,&s)==0);assert(begins==ends);
 /* Single-cell dirty repaint must not visit every terminal cell. */
 assert(fx_take_damage(&s,terminal,&td)>0);
 td=(struct fx_damage){1,0,1,1};fxd_terminal_damage(&d,&m,terminal,&td);
 outside=pixels[(p.client.y+40)*512+p.client.x+30];before=glyphs;
 assert(fxd_render(&d,&m,&s));assert(glyphs-before<=2);
 assert(pixels[(p.client.y+40)*512+p.client.x+30]==outside);
 /* Damage on the trailing half still paints the complete SJIS glyph clipped. */
 td=(struct fx_damage){3,0,1,1};before=wide_glyphs;fxd_terminal_damage(&d,&m,terminal,&td);
 assert(fxd_render(&d,&m,&s));assert(wide_glyphs==before+1);
 /* Top window occludes the lower client. Moving/closing repairs old pixels. */
 b=fxw_open(&m,(struct fxw_rect){18,118,80,80},"Top",0);assert(b);
 window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(pixels[118*512+18]==15);
 assert(!fxw_move(&m,b,24,140));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(!fxw_close(&m,b));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(!fxw_minimize(&m,a));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 assert(!fxw_restore(&m,a));window_damage(&d,&m);assert(fxd_render(&d,&m,&s));
 /* Invalid/extreme damage cannot overflow or reach outside the framebuffer. */
 fxd_damage(&d,&extreme);assert(fxd_render(&d,&m,&s)==0);
 {const struct fxw_rect tiny={511,511,INT_MAX,INT_MAX};fxd_damage(&d,&tiny);assert(fxd_render(&d,&m,&s));}
 before=glyphs;fxd_status(&d,"ready",(const unsigned char *)"\x82\xa0",1);
 assert(fxd_render(&d,&m,&s));assert(glyphs-before<=64);
 assert(fxd_render(&d,&m,&s)==0);assert(begins==ends&&fills&&glyphs);
 puts("PASS pixel renderer bounds/overlap/dirty clip/SJIS/status; one-cell damage <=2 glyphs");return 0;
}
