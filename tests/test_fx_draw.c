/* SPDX-License-Identifier: MIT
 * Renderer regression with a checked IOCS run sink. */
#include "draw.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static unsigned calls,begins,ends;
void fxp_begin_draw(void){++begins;}
void fxp_end_draw(void){++ends;}
void fxp_putrun(unsigned x,unsigned y,unsigned w,unsigned a,const char *p){
 unsigned n=0; (void)a; assert(x+w<=96 && y<32);
 while(*p){unsigned char c=(unsigned char)*p++; ++n;
 if((c>=0x81 && c<=0x9f)||(c>=0xe0 && c<=0xfc)){
  unsigned char t=(unsigned char)*p++; assert(t>=0x40 && t!=0x7f && t<=0xfc); ++n;
 }} assert(n==w); ++calls;
}
int main(void){
 static struct fxd_display d; static struct fx_system s; struct fxw_manager m;
 fx_handle t; fxw_handle a,b; unsigned first;
 fx_initialize(&s); assert(!fxw_initialize(&m,96,32)); t=fx_open(&s,12,5);
 a=fxw_open(&m,(struct fxw_rect){15,2,18,8},"One",t); assert(a);
 assert(fx_write(&s,t,(const uint8_t *)"ABC\x82\xa0",5)==0);
 fxd_initialize(&d); first=fxd_render(&d,&m,&s); assert(first && calls==first);
 assert(fxd_render(&d,&m,&s)==0); assert(begins==1 && ends==1);
 b=fxw_open(&m,(struct fxw_rect){20,3,14,8},"Overlap",0); assert(b);
 assert(fxd_render(&d,&m,&s)); assert(!fxw_move(&m,b,19,3));
 assert(fxd_render(&d,&m,&s)); assert(!fxw_close(&m,b));
 assert(fxd_render(&d,&m,&s)); assert(!fxw_minimize(&m,a));
 assert(fxd_render(&d,&m,&s)); assert(!fxw_restore(&m,a));
 assert(fxd_render(&d,&m,&s)); assert(begins==ends);
 puts("renderer overlap, wide glyph clipping, dirty cache: PASS"); return 0;
}
