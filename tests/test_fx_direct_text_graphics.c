/* SPDX-License-Identifier: MIT
 * Independent unpacked-pixel and simultaneous-plane register oracle for the
 * direct text-VRAM backend.
 * Font patterns and framebuffer storage are original mock data, not ROM data. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "../userland/fx-window/graphics.h"
unsigned fxg_direct_test_control(void);
unsigned fxg_direct_test_mask(void);
static void registers_normal(void){assert(fxg_direct_test_control()==0&&fxg_direct_test_mask()==0);}
static int checked_open(volatile uint16_t *p){int result=fxg_open(p);registers_normal();return result;}
static void checked_close(void){fxg_close();registers_normal();}
static void checked_clip(int x,int y,int w,int h){fxg_clip(x,y,w,h);registers_normal();}
static void checked_fill(int x,int y,int w,int h,unsigned c){fxg_fill(x,y,w,h,c);registers_normal();}
static void checked_bitmap(int x,int y,const unsigned char *b,unsigned w,unsigned h,unsigned f,unsigned g){fxg_bitmap(x,y,b,w,h,f,g);registers_normal();}
static void checked_present(void){fxg_present();registers_normal();}
static int checked_copy(int sx,int sy,int w,int h,int dx,int dy){int result=fxg_copy(sx,sy,w,h,dx,dy);registers_normal();return result;}
static int checked_scroll(int x,int y,int w,int h,int dy){int result=fxg_scroll(x,y,w,h,dy);registers_normal();return result;}
static int checked_outline(int x,int y,int w,int h){int result=fxg_outline(x,y,w,h);registers_normal();return result;}
#define fxg_open checked_open
#define fxg_close checked_close
#define fxg_clip checked_clip
#define fxg_fill checked_fill
#define fxg_bitmap checked_bitmap
#define fxg_present checked_present
#define fxg_copy checked_copy
#define fxg_scroll checked_scroll
#define fxg_outline checked_outline
#define W FXG_WIDTH
#define H FXG_HEIGHT
#define PLANE_WORDS (0x20000U/2U)
#define ROW_WORDS 64U
#define TOTAL_WORDS (4U*PLANE_WORDS)
#define GUARD 0xa55aU
static uint8_t reference[W*H],before[W*H];
static uint32_t random_state=0x13af7481;
static unsigned random_value(void){random_state=random_state*1664525U+1013904223U;return random_state;}
static uint16_t *new_sink(void)
{
 uint16_t *sink=malloc((TOTAL_WORDS+2)*sizeof *sink);assert(sink);
 for(unsigned n=0;n<TOTAL_WORDS+2;++n)sink[n]=GUARD;
 /* Test fixtures choose their own initial visible pixels. Binding the direct
  * backend must preserve these pixels and all physical gaps/padding. */
 for(unsigned plane=0;plane<4;++plane)for(unsigned row=0;row<H;++row)
  for(unsigned word=0;word<W/16;++word)sink[1+plane*PLANE_WORDS+row*ROW_WORDS+word]=0;
 uint16_t *saved=malloc((TOTAL_WORDS+2)*sizeof *saved);assert(saved);
 memcpy(saved,sink,(TOTAL_WORDS+2)*sizeof *saved);
 assert(!fxg_open(sink+1));assert(fxg_open(sink+1)<0);
 assert(!memcmp(saved,sink,(TOTAL_WORDS+2)*sizeof *saved));free(saved);return sink;
}
static void open_preserves_display(void)
{
 uint16_t *sink=malloc((TOTAL_WORDS+2)*sizeof *sink),*saved=malloc((TOTAL_WORDS+2)*sizeof *saved);
 assert(sink&&saved);
 for(unsigned n=0;n<TOTAL_WORDS+2;++n)sink[n]=(uint16_t)(n*37U+0x1234U);
 sink[0]=sink[TOTAL_WORDS+1]=GUARD;
 memcpy(saved,sink,(TOTAL_WORDS+2)*sizeof *saved);
 assert(!fxg_open(sink+1));assert(!memcmp(saved,sink,(TOTAL_WORDS+2)*sizeof *saved));
 fxg_present();assert(!memcmp(saved,sink,(TOTAL_WORDS+2)*sizeof *saved));
 fxg_close();assert(!memcmp(saved,sink,(TOTAL_WORDS+2)*sizeof *saved));
 free(saved);free(sink);puts("PASS DIRECT open/present/close preserve existing nonzero display and padding");
}
static unsigned pixel_at(const uint16_t *sink,unsigned x,unsigned y)
{
 unsigned result=0,mask=32768U>>(x&15U);
 for(unsigned p=0;p<4;++p)if(sink[1+p*PLANE_WORDS+y*ROW_WORDS+x/16]&mask)result|=1U<<p;
 return result;
}
static void verify(const uint16_t *sink)
{
 assert(sink[0]==GUARD&&sink[TOTAL_WORDS+1]==GUARD);
 for(unsigned p=0;p<4;++p)for(unsigned row=0;row<1024;++row)for(unsigned word=0;word<ROW_WORDS;++word){
  unsigned expected=GUARD;
  if(row<H&&word<W/16){
   expected=0;
   for(unsigned n=0;n<16;++n)if(reference[row*W+word*16+n]&(1U<<p))expected|=32768U>>n;
  }
  assert(sink[1+p*PLANE_WORDS+row*ROW_WORDS+word]==expected);
 }
}
static void clean(uint16_t *sink,unsigned color)
{
 fxg_clip(0,0,W,H);fxg_fill(0,0,W,H,color);fxg_present();memset(reference,(int)(color&15U),sizeof reference);verify(sink);
}
static void glyph_cases(void)
{
 uint16_t *sink=new_sink();fxg_present();memset(reference,0,sizeof reference);verify(sink);
 clean(sink,3);
 /* All 256 row patterns, all 16x16 foreground/background choices, both glyph
  * widths and every bit phase, including aligned fast paths. */
 for(unsigned fg=0;fg<16;++fg)for(unsigned bg=0;bg<16;++bg)
  for(unsigned code=0;code<256;++code)for(unsigned wide=0;wide<2;++wide)
   for(unsigned phase=0;phase<16;++phase){
    unsigned char bits[2]={(unsigned char)code,(unsigned char)(code^0xa5U)};
    unsigned x=32+phase,width=wide?16U:8U;
    fxg_fill(16,30,48,1,3);fxg_bitmap((int)x,30,bits,width,1,fg,bg);fxg_present();
    for(unsigned xx=16;xx<64;++xx){
     unsigned color=3;
     if(xx>=x&&xx<x+width){unsigned bit=xx-x;color=bits[bit/8]&(128U>>(bit&7U))?fg:bg;}
     assert(pixel_at(sink,xx,30)==color);
    }
   }
 /* Exercise the fixed sixteen-row unroll in every color mode, glyph width
  * and bit phase, using a different original pattern on each scanline. */
 for(unsigned fg=0;fg<16;++fg)for(unsigned bg=0;bg<16;++bg)
  for(unsigned wide=0;wide<2;++wide)for(unsigned phase=0;phase<16;++phase){
   unsigned char bits[32];unsigned width=wide?16U:8U,bytes=width/8;
   for(unsigned row=0;row<16;++row)for(unsigned b=0;b<bytes;++b)bits[row*bytes+b]=(unsigned char)(row*17U+b*0xa5U+fg*3U+bg);
   unsigned x=32+phase;
   fxg_fill(16,80,48,16,3);fxg_bitmap((int)x,80,bits,width,16,fg,bg);fxg_present();
   for(unsigned row=0;row<16;++row)for(unsigned xx=16;xx<64;++xx){
    unsigned color=3;
    if(xx>=x&&xx<x+width){unsigned bit=xx-x;color=bits[row*bytes+bit/8]&(128U>>(bit&7U))?fg:bg;}
    assert(pixel_at(sink,xx,80+row)==color);
   }
  }
 clean(sink,3);
 /* Arbitrary positions, sizes, clipping and high color bits. */
 for(unsigned batch=0;batch<5;++batch){
  for(unsigned n=0;n<80;++n){
   unsigned char bits[32];for(unsigned b=0;b<32;++b)bits[b]=(unsigned char)random_value();
   int x=(int)(random_value()%(W+16))-8,y=(int)(random_value()%(H+16))-8;
   unsigned w=1+random_value()%16,h=1+random_value()%16,fg=random_value()%32,bg=random_value()%32;
   int cx=x+(int)(random_value()%11)-5,cy=y+(int)(random_value()%11)-5;
   int cw=(int)w+(int)(random_value()%11),ch=(int)h+(int)(random_value()%11);
   fxg_clip(cx,cy,cw,ch);fxg_bitmap(x,y,bits,w,h,fg,bg);
   for(unsigned row=0;row<h;++row)for(unsigned col=0;col<w;++col){
    int xx=x+(int)col,yy=y+(int)row;
    if(xx>=0&&yy>=0&&xx<W&&yy<H&&xx>=cx&&xx<cx+cw&&yy>=cy&&yy<cy+ch)
     reference[(unsigned)yy*W+(unsigned)xx]=(uint8_t)((bits[row*((w+7)/8)+col/8]&(128U>>(col&7U))?fg:bg)&15U);
   }
  }
  fxg_present();verify(sink);
 }
 /* Deliberately split a wide glyph through either side and screen edge. */
 for(unsigned phase=0;phase<16;++phase){
  unsigned char bits[32];for(unsigned b=0;b<32;++b)bits[b]=(unsigned char)(b*17U+phase);
  int x=W-20+(int)phase,y=H-12;
  fxg_clip(W-15,H-10,14,9);fxg_bitmap(x,y,bits,16,16,31,18);
  for(unsigned row=0;row<16;++row)for(unsigned col=0;col<16;++col){
   int xx=x+(int)col,yy=y+(int)row;
   if(xx>=W-15&&xx<W-1&&yy>=H-10&&yy<H-1)
    reference[(unsigned)yy*W+(unsigned)xx]=(uint8_t)((bits[row*2+col/8]&(128U>>(col&7U)))?15U:2U);
  }
  fxg_present();verify(sink);
 }
 fxg_close();free(sink);puts("PASS DIRECT TVRAM all glyph bits/colors/bit phases/widths, random clipping and wide edges");
}
static void fill_cases(void)
{
 uint16_t *sink=new_sink();clean(sink,0);
 for(unsigned color=0;color<32;++color)for(unsigned phase=0;phase<16;++phase){
  int x=16+(int)phase,y=(int)color*3,w=1+(int)(random_value()%65),h=2;
  fxg_fill(x,y,w,h,color);
  for(int row=y;row<y+h;++row)for(int col=x;col<x+w;++col)reference[(unsigned)row*W+(unsigned)col]=(uint8_t)(color&15U);
 }
 fxg_present();verify(sink);
 for(unsigned batch=0;batch<5;++batch){
  for(unsigned n=0;n<100;++n){
   int x=(int)(random_value()%(W+80))-40,y=(int)(random_value()%(H+80))-40;
   int w=(int)(random_value()%200),h=(int)(random_value()%100),color=(int)(random_value()%64);
   int cx=(int)(random_value()%W),cy=(int)(random_value()%H),cw=1+(int)(random_value()%W),ch=1+(int)(random_value()%H);
   fxg_clip(cx,cy,cw,ch);fxg_fill(x,y,w,h,(unsigned)color);
   for(int row=0;row<h;++row)for(int col=0;col<w;++col){
    int xx=x+col,yy=y+row;
    if(xx>=0&&yy>=0&&xx<W&&yy<H&&xx>=cx&&xx<cx+cw&&yy>=cy&&yy<cy+ch)
     reference[(unsigned)yy*W+(unsigned)xx]=(uint8_t)(color&15);
   }
  }
  fxg_present();verify(sink);
 }
 /* Dirty masks must preserve other physical pixels in their edge words. */
 clean(sink,0);unsigned word=1+100*ROW_WORDS+2;
 for(unsigned plane=0;plane<4;++plane)sink[word+plane*PLANE_WORDS]=65535;
 fxg_fill(35,100,1,1,0);fxg_present();
 for(unsigned plane=0;plane<4;++plane)assert(sink[word+plane*PLANE_WORDS]==(65535U^(32768U>>3)));
 clean(sink,0);
 /* Separate dirty rows never transfer the clean gap. */
 sink[1+200*ROW_WORDS]=0x1234;fxg_fill(1,0,1,1,7);fxg_fill(W-1,H-1,1,1,9);fxg_present();
 assert(sink[1+200*ROW_WORDS]==0x1234);sink[1+200*ROW_WORDS]=0;
 reference[1]=7;reference[(H-1)*W+W-1]=9;verify(sink);
 sink[1]=0xface;fxg_present();assert(sink[1]==0xface);sink[1]=16384;
 fxg_fill(INT_MIN,INT_MIN,INT_MAX,INT_MAX,15);fxg_fill(INT_MAX,0,INT_MAX,1,15);
 fxg_fill(0,0,-1,1,15);fxg_clip(INT_MIN,INT_MIN,INT_MAX,INT_MAX);fxg_fill(0,0,W,H,15);fxg_present();verify(sink);
 fxg_close();fxg_present();free(sink);puts("PASS DIRECT TVRAM fills, all palette bits, random clip, exact word edges, sparse rows, overflow and padding guards");
}
static void copy_expected(int sx,int sy,int w,int h,int dx,int dy)
{
 memcpy(before,reference,sizeof reference);
 for(int row=0;row<h;++row)for(int col=0;col<w;++col)
  reference[(unsigned)(dy+row)*W+(unsigned)(dx+col)]=before[(unsigned)(sy+row)*W+(unsigned)(sx+col)];
}
static void copy_cases(void)
{
 static const struct {int sx,sy,w,h,dx,dy;} fixed[]={
  {0,0,W,H-1,0,1},{0,1,W,H-1,0,0},{0,0,W-1,H,1,0},{1,0,W-1,H,0,0},
  {0,0,W-7,H-7,7,7},{7,7,W-7,H-7,0,0},{511,511,1,1,0,0},{0,0,1,1,W-1,H-1},
  {20,20,128,1,21,20},{21,20,128,1,20,20},{20,20,127,1,21,20},{21,20,127,1,20,20},
  {0,0,1,H,W-1,0},{W-1,0,1,H,0,0},{0,0,W,1,0,H-1},{0,H-1,W,1,0,0}
 };
 uint16_t *sink=new_sink();
 for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;x+=8){
  unsigned color=(x/8+3*y+y/16)&15U;fxg_fill((int)x,(int)y,8,1,color);
  for(unsigned n=0;n<8;++n)reference[y*W+x+n]=(uint8_t)color;
 }
 fxg_present();verify(sink);
 /* Every bit-phase pair, several lengths below/above a word and overlaps. */
 for(unsigned sx=0;sx<16;++sx)for(unsigned dx=0;dx<16;++dx)for(unsigned w=1;w<=35;++w){
  if(sx==dx)continue;
  copy_expected(16+(int)sx,50,(int)w,2,16+(int)dx,50);
  fxg_clip(0,0,W,H);assert(fxg_copy(16+(int)sx,50,(int)w,2,16+(int)dx,50));
  for(unsigned y=50;y<52;++y)for(unsigned x=0;x<80;++x)assert(pixel_at(sink,x,y)==reference[y*W+x]);
 }
 /* Same-phase direct word moves must retain masks and source ordering for
  * one-word and multiword overlaps in both horizontal directions. */
 static const unsigned same_widths[]={1,15,16,17,31,32,33,127,128,129};
 for(unsigned phase=0;phase<16;++phase)for(unsigned n=0;n<sizeof same_widths/sizeof same_widths[0];++n)
  for(int direction=-1;direction<=1;direction+=2){
   int sx=48+(int)phase,dx=sx+direction*16,w=(int)same_widths[n];
   copy_expected(sx,70,w,2,dx,70);fxg_clip(0,0,W,H);assert(fxg_copy(sx,70,w,2,dx,70));
   for(unsigned y=70;y<72;++y)for(unsigned x=0;x<224;++x)assert(pixel_at(sink,x,y)==reference[y*W+x]);
  }
 verify(sink);
 for(unsigned test=0;test<sizeof fixed/sizeof fixed[0]+120;++test){
  int sx,sy,w,h,dx,dy;
  if(test<sizeof fixed/sizeof fixed[0]){sx=fixed[test].sx;sy=fixed[test].sy;w=fixed[test].w;h=fixed[test].h;dx=fixed[test].dx;dy=fixed[test].dy;}
  else{
   w=1+(int)(random_value()%W);h=1+(int)(random_value()%H);
   sx=(int)(random_value()%(W+1U-(unsigned)w));sy=(int)(random_value()%(H+1U-(unsigned)h));
   dx=(int)(random_value()%(W+1U-(unsigned)w));dy=(int)(random_value()%(H+1U-(unsigned)h));
   if(sx==dx&&sy==dy)continue;
  }
  copy_expected(sx,sy,w,h,dx,dy);fxg_clip(dx,dy,w,h);assert(fxg_copy(sx,sy,w,h,dx,dy));verify(sink);
  unsigned at=1+(unsigned)dy*ROW_WORDS+(unsigned)dx/16;
  uint16_t saved=sink[at];sink[at]=0xface;fxg_present();assert(sink[at]==0xface);sink[at]=saved;
  if(test%13==0){
   fxg_clip(0,0,W,H);
   for(unsigned y=0;y<H;++y){fxg_fill(0,(int)y,1,1,reference[y*W]);fxg_fill(W-1,(int)y,1,1,reference[y*W+W-1]);}
   fxg_present();verify(sink);
  }
 }
 /* Vertical scroll leaves its exposed band unchanged. */
 for(unsigned phase=0;phase<16;++phase)for(int direction=-1;direction<=1;direction+=2){
  int x=16+(int)phase,y=30,w=200,h=100,dy=direction*(1+(int)phase);
  if(dy<0)copy_expected(x,y-dy,w,h+dy,x,y);else copy_expected(x,y,w,h-dy,x,y+dy);
  fxg_clip(x,y,w,h);assert(fxg_scroll(x,y,w,h,dy));verify(sink);
 }
 /* Source need not be inside the current clip. Pending changes flush first. */
 fxg_clip(0,0,W,H);fxg_fill(100,100,1,1,7);reference[100*W+100]=7;
 uint16_t old=sink[1+100*ROW_WORDS+100/16];
 assert(!fxg_copy(100,100,1,1,100,100));assert(!fxg_copy(-1,0,2,2,0,0));assert(!fxg_copy(0,0,2,2,-1,0));
 assert(!fxg_copy(0,0,0,2,1,1));assert(!fxg_copy(0,0,2,-1,1,1));assert(!fxg_copy(W-1,0,2,2,0,0));
 assert(!fxg_copy(0,0,2,2,0,H-1));assert(!fxg_copy(INT_MIN,0,INT_MAX,1,0,0));
 assert(!fxg_copy(0,0,INT_MAX,1,0,0));assert(!fxg_copy(0,0,1,INT_MAX,0,0));assert(!fxg_copy(0,0,1,1,INT_MAX,0));
 fxg_clip(111,110,1,2);assert(!fxg_copy(100,100,2,2,110,110));
 assert(!fxg_scroll(110,110,2,2,-1));assert(!fxg_scroll(111,110,1,2,INT_MIN));
 assert(sink[1+100*ROW_WORDS+100/16]==old);
 fxg_clip(110,110,2,2);copy_expected(100,100,2,2,110,110);assert(fxg_copy(100,100,2,2,110,110));verify(sink);
 assert(!fxg_scroll(110,110,2,2,0));assert(!fxg_scroll(110,110,2,2,2));assert(!fxg_scroll(110,110,2,2,-2));
 fxg_close();assert(!fxg_copy(0,0,1,1,1,1));assert(!fxg_scroll(0,0,2,2,1));free(sink);
 puts("PASS DIRECT TVRAM copy all bit phases/directions/overlap, random oracle, physical content retention, scroll exposure and reject/pending/clip");
}
static void outline_cases(void)
{
 static const struct {int x,y,w,h;} cases[]={
  {0,0,W,H},{20,20,480,384},{21,21,479,383},{W-1,H-1,1,1},
  {0,0,1,1},{20,20,1,17},{20,20,17,1},{20,20,2,2},{0,H-1,W,1},{W-1,0,1,H}
 };
 uint16_t *sink=new_sink();clean(sink,3);fxg_clip(100,100,2,2);
 for(unsigned n=0;n<sizeof cases/sizeof cases[0];++n){
  int x=cases[n].x,y=cases[n].y,w=cases[n].w,h=cases[n].h;unsigned changed=0;
  assert(fxg_outline(x,y,w,h));
  for(unsigned row=0;row<H;++row)for(unsigned col=0;col<W;++col){
   int edge=(int)col>=x&&(int)col<x+w&&(int)row>=y&&(int)row<y+h&&
    ((int)col==x||(int)col==x+w-1||(int)row==y||(int)row==y+h-1);
   assert(pixel_at(sink,col,row)==(3U^(edge?15U:0U)));changed+=(unsigned)edge;
  }
  assert(changed==(unsigned)(w==1?h:h==1?w:2*w+2*h-4));
  assert(fxg_outline(x,y,w,h));verify(sink);
 }
 fxg_clip(0,0,W,H);fxg_fill(100,100,1,1,7);reference[100*W+100]=7;
 uint16_t old=sink[1+100*ROW_WORDS+100/16];
 assert(!fxg_outline(-1,0,2,2));assert(!fxg_outline(0,-1,2,2));assert(!fxg_outline(0,0,0,2));
 assert(!fxg_outline(0,0,2,0));assert(!fxg_outline(W,0,1,1));assert(!fxg_outline(0,H,1,1));
 assert(!fxg_outline(W-1,0,2,1));assert(!fxg_outline(0,H-1,1,2));assert(!fxg_outline(INT_MIN,0,INT_MAX,1));
 assert(!fxg_outline(0,0,INT_MAX,1));assert(!fxg_outline(0,0,1,INT_MAX));assert(!fxg_outline(0,0,1,INT_MIN));
 assert(sink[1+100*ROW_WORDS+100/16]==old);
 assert(fxg_outline(100,100,2,2));assert(pixel_at(sink,100,100)==(7U^15U));
 assert(fxg_outline(100,100,2,2));verify(sink);
 clean(sink,3);fxg_close();assert(!fxg_outline(0,0,1,1));free(sink);
 puts("PASS DIRECT TVRAM XOR all-plane outline, exact/degenerate perimeter, twice restore, register cleanup and guards");
}
int main(void)
{
 assert(W==768&&H==512);assert(fxg_open(NULL)<0);
 open_preserves_display();glyph_cases();fill_cases();copy_cases();outline_cases();return 0;
}
