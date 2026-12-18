/* SPDX-License-Identifier: MIT */
#include "../userland/fx-window/clipboard.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void)
{
 struct fx_system s;struct fxclip c={0};fx_initialize(&s);
 fx_handle h=fx_open(&s,8,3);assert(h);
 const unsigned char text[]={'a','b','c',' ',' ','\r','\n',0x93,0xfa,'X'};
 assert(fx_write(&s,h,text,sizeof text)==FX_OK);
 const struct fx_terminal *t=fx_view(&s,h);
 assert(fxclip_copy(&c,t,0,0,2,1)==FX_OK);
 const unsigned char expected[]={'a','b','c','\r',0x93,0xfa,'X'};
 assert(c.length==sizeof expected&&!memcmp(c.bytes,expected,sizeof expected));
 assert(fxclip_copy(&c,t,2,1,0,0)==FX_OK&&!memcmp(c.bytes,expected,sizeof expected));
 assert(fxclip_copy(&c,t,1,1,1,1)==FX_OK&&c.length==2&&c.bytes[0]==0x93&&c.bytes[1]==0xfa);
 assert(fxclip_copy(&c,t,0,1,0,1)==FX_OK&&c.length==2);
 assert(fxclip_copy(&c,t,8,0,0,0)==FX_INVALID&&c.length==2);
 assert(fxclip_copy(&c,t,3,0,7,0)==FX_OK&&!c.length);
 assert(fxclip_copy(&c,t,0,2,7,2)==FX_OK&&!c.length);
 assert(fxclip_copy(&c,0,0,0,0,0)==FX_INVALID);
 assert(fxclip_copy(0,t,0,0,0,0)==FX_INVALID);
 h=fx_open(&s,FX_MAX_COLS,FX_MAX_ROWS);assert(h);
 unsigned char row[FX_MAX_COLS];memset(row,'Z',sizeof row);
 for(unsigned y=0;y<FX_MAX_ROWS;++y){assert(fx_write(&s,h,row,sizeof row)==FX_OK);if(y+1<FX_MAX_ROWS)assert(fx_write(&s,h,(const unsigned char *)"\r\n",2)==FX_OK);}
 t=fx_view(&s,h);assert(fxclip_copy(&c,t,0,0,FX_MAX_COLS-1,FX_MAX_ROWS-1)==FX_OK);
 assert(c.length==FX_MAX_COLS*FX_MAX_ROWS+FX_MAX_ROWS-1&&c.length<=sizeof c.bytes);
 puts("PASS clipboard: reverse selection, SJIS boundaries, trimming, invalid preservation, full screen capacity");
 return 0;
}
