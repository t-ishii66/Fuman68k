/* SPDX-License-Identifier: MIT
 * Own mock glyph bits and heap VRAM sink; no SDK/ROM data required. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include "../userland/fx-window/graphics.h"
static void legacy(void){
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

/* Independent unpacked-pixel oracle: no lookup tables or nibble arithmetic. */
static uint8_t reference[512U*512U];
static uint32_t rng=0x1397abcdU;
static unsigned random_value(void){rng=rng*1664525U+1013904223U;return rng;}
static void verify(const uint16_t *sink)
{
 for(unsigned i=0;i<512U*512U;++i)assert(sink[i+1]==reference[i]);
 assert(sink[0]==0x1234&&sink[512U*512U+1U]==0xabcd);
}
static void glyph_reference(void)
{
 uint16_t *sink=malloc((512U*512U+2U)*sizeof *sink);assert(sink);
 sink[0]=0x1234;sink[512U*512U+1U]=0xabcd;
 assert(fxg_open(sink+1)==0);fxg_fill(0,0,512,512,3);fxg_present();
 /* All font byte values and all foreground/background pairs, for both
  * widths and four X residues. x=20 uses aligned long stores; x=22
  * is an odd SHADOW byte address, while x=21/23 preserve nibble edges. */
 for(unsigned fg=0;fg<16;++fg)for(unsigned bg=0;bg<16;++bg)
  for(unsigned code=0;code<256;++code)for(unsigned wide=0;wide<2;++wide)
   for(unsigned residue=0;residue<4;++residue){
    unsigned x=20+residue,width=wide?16U:8U;
    unsigned char bits[2]={(unsigned char)code,(unsigned char)(code^0xa5U)};
    fxg_fill(20,29,24,3,3);fxg_bitmap((int)x,30,bits,width,1,fg,bg);fxg_present();
    for(unsigned yy=29;yy<32;++yy)for(unsigned xx=20;xx<44;++xx){
     unsigned expected=3;
     if(yy==30&&xx>=x&&xx<x+width){unsigned c=xx-x;expected=(bits[c/8]&(128U>>(c%8)))?fg:bg;}
     assert(sink[1+yy*512+xx]==expected);
    }
   }
 fxg_fill(0,0,512,512,3);fxg_present();memset(reference,3,sizeof reference);
 /* Deterministic arbitrary clip/width/height/position/color coverage. */
 for(unsigned batch=0;batch<5;++batch){
  for(unsigned n=0;n<100;++n){
   unsigned char bits[32];for(unsigned i=0;i<sizeof bits;++i)bits[i]=(unsigned char)random_value();
   int x=(int)(random_value()%528)-8,y=(int)(random_value()%528)-8;
   unsigned w=1+random_value()%16,h=1+random_value()%16,fg=random_value()%32,bg=random_value()%32;
   int clipx=x+(int)(random_value()%11)-5,clipy=y+(int)(random_value()%11)-5;
   int clipw=(int)w+(int)(random_value()%11),cliph=(int)h+(int)(random_value()%11);
   fxg_clip(clipx,clipy,clipw,cliph);fxg_bitmap(x,y,bits,w,h,fg,bg);
   for(unsigned row=0;row<h;++row)for(unsigned col=0;col<w;++col){
    int xx=x+(int)col,yy=y+(int)row;
    if(xx>=0&&yy>=0&&xx<512&&yy<512&&xx>=clipx&&xx<clipx+clipw&&yy>=clipy&&yy<clipy+cliph)
     {unsigned color=(bits[row*((w+7)/8)+col/8]&(128U>>(col%8)))?fg:bg;
      reference[(unsigned)yy*512+(unsigned)xx]=(uint8_t)(color&15U);}
   }
  }
  fxg_present();verify(sink);
 }
 /* Widely separated dirty rows must not write clean intermediate rows. */
 fxg_clip(0,0,512,512);fxg_fill(0,0,512,512,3);fxg_present();
 for(unsigned x=0;x<512;++x)sink[1+200*512+x]=0xface;
 fxg_fill(1,0,2,1,7);fxg_fill(509,511,2,1,9);fxg_present();
 for(unsigned x=0;x<512;++x)assert(sink[1+200*512+x]==0xface);
 assert(sink[1]==3&&sink[2]==7&&sink[3]==7&&sink[4]==3);
 assert(sink[1+511*512+508]==3&&sink[1+511*512+509]==9&&sink[1+511*512+510]==9&&sink[1+511*512+511]==3);
 assert(sink[0]==0x1234&&sink[512U*512U+1U]==0xabcd);
 /* Both odd-X whole glyph edges preserve outside neighbors and canaries. */
 unsigned char edge[32];memset(edge,0xa5,sizeof edge);
 fxg_bitmap(503,496,edge,8,16,31,18);fxg_bitmap(495,0,edge,16,16,30,17);fxg_present();
 assert(sink[1+496*512+511]==3&&sink[0]==0x1234&&sink[512U*512U+1U]==0xabcd);
 fxg_close();free(sink);
 puts("PASS LUT every byte/color/width/parity, independent random clipping, odd-edge canaries and sparse dirty rows");
}


static uint8_t scroll_before[512U*512U];
static void scroll_reference(void)
{
 static const struct {int x,y,w,h,dy;} cases[]={
  {20,20,480,384,-16},{20,20,480,384,16},
  {21,21,479,383,-3},{21,21,479,383,17},
  {23,0,1,512,-1},{23,0,1,512,1},
  {0,0,512,512,-17},{0,0,512,512,17},
  {495,496,16,16,-1},{495,496,16,16,1},
  {503,496,8,16,-15},{503,496,8,16,15},
  {0,0,1,2,-1},{0,0,1,2,1},{511,510,1,2,-1},{511,510,1,2,1}
 };
 uint16_t *sink=malloc((512U*512U+2U)*sizeof *sink);assert(sink);
 sink[0]=0x1234;sink[512U*512U+1U]=0xabcd;assert(fxg_open(sink+1)==0);
 for(unsigned y=0;y<512;++y)for(unsigned x=0;x<512;x+=8){
  unsigned color=(x/8+3*y+y/16)&15U;fxg_fill((int)x,(int)y,8,1,color);
  for(unsigned n=0;n<8;++n)reference[y*512+x+n]=(uint8_t)color;
 }
 fxg_present();verify(sink);
 for(unsigned test=0;test<sizeof cases/sizeof cases[0];++test){
  int x=cases[test].x,y=cases[test].y,w=cases[test].w,h=cases[test].h,dy=cases[test].dy;
  int first=dy<0?y:y+dy,last=dy<0?y+h+dy:y+h;
  int expose=dy<0?y+h+dy:y;
  memcpy(scroll_before,reference,sizeof reference);
  for(int row=first;row<last;++row)for(int col=x;col<x+w;++col)
   reference[(unsigned)row*512+(unsigned)col]=scroll_before[(unsigned)(row-dy)*512+(unsigned)col];
  /* Source VRAM must match shadow within the rectangle. Only an unrelated
   * neighboring pixel may carry a canary before the direct hardware copy. */
  if(x)sink[1+(unsigned)first*512+(unsigned)x-1]=0xbeef;
  fxg_clip(0,0,512,512);assert(fxg_scroll(x,y,w,h,dy)==1);
  assert(sink[1+(unsigned)expose*512+(unsigned)x]==scroll_before[(unsigned)expose*512+(unsigned)x]);
  if(x)assert(sink[1+(unsigned)first*512+(unsigned)x-1]==0xbeef);
  if(x)sink[1+(unsigned)first*512+(unsigned)x-1]=reference[(unsigned)first*512+(unsigned)x-1];
  verify(sink); /* Scroll commits before another present call. */
  /* No retained or exposed rows should be uploaded again by present(). */
  sink[1+(unsigned)expose*512+(unsigned)x]=0xface;
  sink[1+(unsigned)first*512+(unsigned)x]=0xcafe;
  fxg_present();
  assert(sink[1+(unsigned)expose*512+(unsigned)x]==0xface);
  assert(sink[1+(unsigned)first*512+(unsigned)x]==0xcafe);
  sink[1+(unsigned)expose*512+(unsigned)x]=reference[(unsigned)expose*512+(unsigned)x];
  sink[1+(unsigned)first*512+(unsigned)x]=reference[(unsigned)first*512+(unsigned)x];
  verify(sink);
 }
 /* Pending source cursor/glyph pixels and unrelated status damage must be
  * flushed before hardware source-copy, not expanded after the copy. */
 fxg_clip(0,0,512,512);fxg_fill(21,23,3,3,14);fxg_fill(0,490,8,2,11);
 for(unsigned row=23;row<26;++row)for(unsigned col=21;col<24;++col)reference[row*512+col]=14;
 for(unsigned row=490;row<492;++row)for(unsigned col=0;col<8;++col)reference[row*512+col]=11;
 memcpy(scroll_before,reference,sizeof reference);
 for(unsigned row=21;row<403;++row)for(unsigned col=21;col<500;++col)
  reference[row*512+col]=scroll_before[(row+1)*512+col];
 assert(fxg_scroll(21,21,479,383,-1)==1);verify(sink);
 /* A rejected scroll must not unexpectedly present another pending update. */
 fxg_fill(100,100,1,1,7);assert(!fxg_scroll(100,100,20,20,0));
 assert(sink[1+100*512+100]==reference[100*512+100]);
 reference[100*512+100]=7;fxg_present();verify(sink);
 /* No-op, range/overflow and partial-clip rejection must publish no damage. */
 sink[1+100*512+100]=0xface;
 fxg_clip(0,0,512,512);
 assert(!fxg_scroll(100,100,20,20,0));assert(!fxg_scroll(100,100,20,20,20));
 assert(!fxg_scroll(100,100,20,20,-20));assert(!fxg_scroll(100,100,20,20,INT_MIN));
 assert(!fxg_scroll(INT_MIN,0,INT_MAX,2,1));assert(!fxg_scroll(0,0,INT_MAX,2,1));
 assert(!fxg_scroll(0,511,2,2,1));assert(!fxg_scroll(-1,0,3,3,1));
 fxg_clip(101,100,19,20);assert(!fxg_scroll(100,100,20,20,1));
 fxg_clip(100,101,20,19);assert(!fxg_scroll(100,100,20,20,-1));
 fxg_present();assert(sink[1+100*512+100]==0xface);
 sink[1+100*512+100]=reference[100*512+100];verify(sink);
 fxg_clip(21,21,479,383);memcpy(scroll_before,reference,sizeof reference);
 for(unsigned row=21;row<403;++row)for(unsigned col=21;col<500;++col)
  reference[row*512+col]=scroll_before[(row+1)*512+col];
 assert(fxg_scroll(21,21,479,383,-1)==1);fxg_present();verify(sink);
 fxg_close();assert(fxg_scroll(0,0,2,2,1)==0);free(sink);
 puts("PASS direct VRAM/RAM scroll, independent up/down/odd/overlap/clip, pending flush, no redundant present and edge sentinels");
}
static void present_pairs(void)
{
 uint16_t *sink=malloc((512U*512U+2U)*sizeof *sink);assert(sink);
 sink[0]=0x1234;sink[512U*512U+1U]=0xabcd;
 assert(!fxg_open(sink+1));fxg_present();
 /* Each byte value, both start parities, four-pair unroll and odd tails.
  * sink+1 deliberately gives only two-byte alignment for native stores. */
 for(unsigned code=0;code<256;++code)for(unsigned odd=0;odd<2;++odd){
  unsigned x=20+odd;
  fxg_fill(18,11,24,1,6);
  for(unsigned n=0;n<17;++n)fxg_fill((int)(x+n),11,1,1,n&1U?code&15U:code>>4);
  fxg_present();
  for(unsigned n=0;n<24;++n){unsigned xx=18+n,expected=6;
   if(xx>=x&&xx<x+17)expected=(xx-x)&1U?code&15U:code>>4;
   assert(sink[1+11*512+xx]==expected);
  }
 }
 assert(sink[0]==0x1234&&sink[512U*512U+1U]==0xabcd);
 fxg_close();free(sink);puts("PASS all 256 present pairs, odd edges/tails and word-aligned sink");
}
static void outline_reference(void)
{
 static const struct {int x,y,w,h;} cases[]={
  {20,20,480,384},{21,21,479,383},{0,0,512,512},{511,511,1,1},
  {0,0,1,1},{20,20,1,17},{20,20,17,1},{20,20,2,2},
  {0,511,512,1},{511,0,1,512}
 };
 uint16_t *sink=malloc((512U*512U+2U)*sizeof *sink);
 uint16_t *before=malloc(512U*512U*sizeof *before);assert(sink&&before);
 sink[0]=0x1234;sink[512U*512U+1U]=0xabcd;assert(!fxg_open(sink+1));
 fxg_present();
 /* Preserve even non-color bits in a target word; the overlay owns only the
  * low four bits. The current clip does not trim a screen-contained frame. */
 for(unsigned n=0;n<512U*512U;++n)sink[1+n]=(uint16_t)(n*37U+0x1234U);
 memcpy(before,sink+1,512U*512U*sizeof *before);fxg_clip(100,100,2,2);
 for(unsigned n=0;n<sizeof cases/sizeof cases[0];++n){
  int x=cases[n].x,y=cases[n].y,w=cases[n].w,h=cases[n].h;unsigned changed=0;
  assert(fxg_outline(x,y,w,h)==1);
  for(unsigned row=0;row<512;++row)for(unsigned col=0;col<512;++col){
   unsigned at=row*512+col;int edge=(int)col>=x&&(int)col<x+w&&(int)row>=y&&(int)row<y+h&&
    ((int)col==x||(int)col==x+w-1||(int)row==y||(int)row==y+h-1);
   assert(sink[1+at]==(uint16_t)(before[at]^(edge?15U:0U)));changed+=(unsigned)edge;
  }
  assert(changed==(unsigned)(w==1?h:h==1?w:2*w+2*h-4));
  assert(fxg_outline(x,y,w,h)==1);assert(!memcmp(before,sink+1,512U*512U*sizeof *before));
  assert(sink[0]==0x1234&&sink[512U*512U+1U]==0xabcd);
 }
 /* Invalid arguments must neither touch VRAM nor flush pending pixels. */
 fxg_clip(0,0,512,512);fxg_fill(0,0,512,512,3);fxg_present();
 fxg_fill(100,100,1,1,7);memcpy(before,sink+1,512U*512U*sizeof *before);
 assert(!fxg_outline(-1,0,2,2));assert(!fxg_outline(0,-1,2,2));
 assert(!fxg_outline(0,0,0,2));assert(!fxg_outline(0,0,2,0));
 assert(!fxg_outline(0,0,-1,2));assert(!fxg_outline(512,0,1,1));
 assert(!fxg_outline(0,512,1,1));assert(!fxg_outline(511,0,2,1));
 assert(!fxg_outline(0,511,1,2));assert(!fxg_outline(INT_MIN,0,INT_MAX,2));
 assert(!fxg_outline(0,INT_MIN,2,INT_MAX));assert(!fxg_outline(INT_MAX,0,1,1));
 assert(!fxg_outline(0,0,INT_MAX,2));assert(!fxg_outline(0,0,2,INT_MAX));
 assert(!memcmp(before,sink+1,512U*512U*sizeof *before));
 /* A valid frame first flushes pending drawing, including one of its edges. */
 assert(fxg_outline(100,100,2,2));assert(sink[1+100*512+100]==(7U^15U));
 assert(fxg_outline(100,100,2,2));assert(sink[1+100*512+100]==7U);
 /* Prove the overlay did not modify packed shadow: repaint only two pixels
  * on either side to upload the untouched shadow between them. */
 assert(fxg_outline(20,20,12,8));assert(sink[1+20*512+25]==(3U^15U));
 fxg_fill(19,20,1,1,3);fxg_fill(32,20,1,1,3);fxg_present();
 for(unsigned x=19;x<=32;++x)assert(sink[1+20*512+x]==3U);
 fxg_fill(0,0,512,512,3);fxg_present();
 assert(sink[0]==0x1234&&sink[512U*512U+1U]==0xabcd);
 fxg_close();assert(!fxg_outline(0,0,1,1));free(before);free(sink);
 puts("PASS temporary XOR outline, exact/degenerate perimeter, twice restore, invalid/pending flush and unchanged shadow");
}
static void copy_reference(void)
{
 static const struct {int sx,sy,w,h,dx,dy;} cases[]={
  {0,0,512,511,0,1},{0,1,512,511,0,0},
  {0,0,511,512,1,0},{1,0,511,512,0,0},
  {20,20,480,384,21,21},{21,21,479,383,20,20},
  {20,20,480,384,22,22},{22,22,479,383,20,20},
  {20,20,128,1,21,20},{21,20,128,1,20,20},
  {20,20,127,1,21,20},{21,20,127,1,20,20},
  {20,20,128,1,22,20},{22,20,128,1,20,20},
  {511,511,1,1,0,0},{0,0,1,1,511,511},
  {0,0,1,512,511,0},{511,0,1,512,0,0},
  {0,0,512,1,0,511},{0,511,512,1,0,0},
  {0,0,511,511,1,1},{1,1,511,511,0,0}
 };
 uint16_t *sink=malloc((512U*512U+2U)*sizeof *sink);assert(sink);
 sink[0]=0x1234;sink[512U*512U+1U]=0xabcd;assert(!fxg_open(sink+1));
 for(unsigned y=0;y<512;++y)for(unsigned x=0;x<512;x+=8){
  unsigned color=(x/8+3*y+y/16)&15U;fxg_fill((int)x,(int)y,8,1,color);
  for(unsigned n=0;n<8;++n)reference[y*512+x+n]=(uint8_t)color;
 }
 fxg_present();verify(sink);
 for(unsigned test=0;test<sizeof cases/sizeof cases[0]+250;++test){
  int sx,sy,w,h,dx,dy;
  if(test<sizeof cases/sizeof cases[0]){
   sx=cases[test].sx;sy=cases[test].sy;w=cases[test].w;h=cases[test].h;dx=cases[test].dx;dy=cases[test].dy;
  }else{
   w=1+(int)(random_value()%512);h=1+(int)(random_value()%512);
   sx=(int)(random_value()%(513U-(unsigned)w));sy=(int)(random_value()%(513U-(unsigned)h));
   dx=(int)(random_value()%(513U-(unsigned)w));dy=(int)(random_value()%(513U-(unsigned)h));
   if(sx==dx&&sy==dy)continue;
  }
  memcpy(scroll_before,reference,sizeof reference);
  for(int row=0;row<h;++row)for(int col=0;col<w;++col)
   reference[(unsigned)(dy+row)*512+(unsigned)(dx+col)]=scroll_before[(unsigned)(sy+row)*512+(unsigned)(sx+col)];
  fxg_clip(dx,dy,w,h);assert(fxg_copy(sx,sy,w,h,dx,dy)==1);verify(sink);
  /* Copied destinations are committed, not uploaded again on present. */
  sink[1+(unsigned)dy*512+(unsigned)dx]=0xface;fxg_present();
  assert(sink[1+(unsigned)dy*512+(unsigned)dx]==0xface);
  sink[1+(unsigned)dy*512+(unsigned)dx]=reference[(unsigned)dy*512+(unsigned)dx];
  if(test%17==0){
   /* Upload untouched shadow interiors by dirtying only the screen edges.
    * This independently verifies packed-copy results and nibble neighbors. */
   fxg_clip(0,0,512,512);
   for(unsigned row=0;row<512;++row){
    fxg_fill(0,(int)row,1,1,reference[row*512]);fxg_fill(511,(int)row,1,1,reference[row*512+511]);
   }
   fxg_present();verify(sink);
  }
 }
 fxg_clip(0,0,512,512);fxg_fill(100,100,1,1,7);
 /* Rejections must not flush the pending source change. */
 unsigned old=sink[1+100*512+100];
 assert(!fxg_copy(100,100,1,1,100,100));
 assert(!fxg_copy(-1,0,2,2,0,0));assert(!fxg_copy(0,-1,2,2,0,0));
 assert(!fxg_copy(0,0,2,2,-1,0));assert(!fxg_copy(0,0,2,2,0,-1));
 assert(!fxg_copy(0,0,0,2,1,1));assert(!fxg_copy(0,0,2,0,1,1));
 assert(!fxg_copy(511,0,2,2,0,0));assert(!fxg_copy(0,511,2,2,0,0));
 assert(!fxg_copy(0,0,2,2,511,0));assert(!fxg_copy(0,0,2,2,0,511));
 assert(!fxg_copy(INT_MIN,0,INT_MAX,2,0,0));assert(!fxg_copy(0,0,INT_MAX,2,0,0));
 assert(!fxg_copy(0,0,2,INT_MAX,0,0));assert(!fxg_copy(0,0,1,1,INT_MAX,0));
 assert(!fxg_copy(0,0,1,1,0,INT_MIN));
 fxg_clip(111,110,1,2);assert(!fxg_copy(100,100,2,2,110,110));
 fxg_clip(110,111,2,1);assert(!fxg_copy(100,100,2,2,110,110));
 assert(sink[1+100*512+100]==old);
 reference[100*512+100]=7;memcpy(scroll_before,reference,sizeof reference);
 /* Only destination containment matters: source lies outside this clip. */
 fxg_clip(110,110,2,2);assert(fxg_copy(100,100,2,2,110,110));
 for(unsigned row=0;row<2;++row)for(unsigned col=0;col<2;++col)
  reference[(110+row)*512+110+col]=scroll_before[(100+row)*512+100+col];
 verify(sink);fxg_present();verify(sink);
 fxg_close();assert(!fxg_copy(0,0,1,1,1,1));free(sink);
 puts("PASS general packed/VRAM copy, all directions/parities/overlap, randomized oracle, shadow reupload, clip/rejection/pending and guards");
}
int main(void){legacy();glyph_reference();scroll_reference();present_pairs();outline_reference();copy_reference();return 0;}
