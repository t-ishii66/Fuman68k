/* SPDX-License-Identifier: MIT
 * Own mock glyph bits and heap VRAM sink; no SDK/ROM data required. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "../userland/fx-window/graphics.h"
int main(void){
 uint16_t *v=malloc((512U*512U+2U)*sizeof *v);assert(v);
 v[0]=0x1234;v[512U*512U+1U]=0xabcd;
 assert(!fxg_open(v+1));assert(fxg_open(v+1)<0);
 fxg_fill(0,0,512,512,3);fxg_present();
 for(unsigned i=0;i<512U*512U;++i)assert(v[i+1]==3);
 fxg_clip(10,10,5,5);fxg_fill(0,0,512,512,7);fxg_present();
 for(unsigned y=0;y<512;++y)for(unsigned x=0;x<512;++x)
  assert(v[1+y*512+x]==(x>=10&&x<15&&y>=10&&y<15?7:3));
 fxg_clip(0,0,512,512);unsigned char bits[16];for(unsigned i=0;i<16;++i)bits[i]=15;
 fxg_bitmap(-4,0,bits,8,16,9,2);fxg_present();
 for(unsigned y=0;y<16;++y)for(unsigned x=0;x<4;++x)assert(v[1+y*512+x]==9);
 /* A mock 16x16 wide glyph clipped through either half. */
 unsigned char wide[32];for(unsigned i=0;i<16;++i){wide[i*2]=0x80;wide[i*2+1]=1;}
 fxg_clip(21,20,14,16);fxg_bitmap(20,20,wide,16,16,15,4);fxg_present();
 for(unsigned y=20;y<36;++y){
  assert(v[1+y*512+20]==3&&v[1+y*512+35]==3);
  for(unsigned x=21;x<35;++x)assert(v[1+y*512+x]==4);
 }
 /* No damage means present must leave an external sink sentinel untouched. */
 v[1]=0xface;fxg_present();assert(v[1]==0xface);
 fxg_fill(INT_MIN,INT_MIN,INT_MAX,INT_MAX,15);fxg_fill(INT_MAX,0,INT_MAX,1,15);
 fxg_clip(INT_MIN,INT_MIN,INT_MAX,INT_MAX);fxg_fill(0,0,512,512,1);fxg_present();
 assert(v[0]==0x1234&&v[512U*512U+1U]==0xabcd);
 fxg_close();fxg_present();free(v);puts("PASS packed pixels, clipped fill/glyph, dirty blit, edge guards");
}
