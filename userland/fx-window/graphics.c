/* SPDX-License-Identifier: MIT
 * Original clipped pixel compositor. No ROM code or font data embedded. */
#include "graphics.h"
#include <stdlib.h>
#include <string.h>
static unsigned char *shadow;
static volatile uint16_t *vram;
static int cx,cy,cw,ch,dirty;
/* Half-open dirty span per row: two uint16 arrays cost exactly 2 KiB. */
static uint16_t row_left[FXG_HEIGHT],row_right[FXG_HEIGHT];
static uint16_t dirty_top,dirty_bottom;
static uint16_t glyph_lut[16];
static uint32_t present_lut[256];
static unsigned glyph_fg,glyph_bg,glyph_lut_valid;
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
 int row;
 if(!dirty){dirty_top=(uint16_t)y;dirty_bottom=(uint16_t)(y+h);}
 else{if(dirty_top>y)dirty_top=(uint16_t)y;if(dirty_bottom<y+h)dirty_bottom=(uint16_t)(y+h);}
 for(row=y;row<y+h;++row){
  if(row_left[row]>x)row_left[row]=(uint16_t)x;
  if(row_right[row]<x+w)row_right[row]=(uint16_t)(x+w);
 }
 dirty=1;
}
static void glyph_colors(unsigned fg,unsigned bg)
{
 unsigned n;
 fg&=15U;bg&=15U;
 if(glyph_lut_valid&&glyph_fg==fg&&glyph_bg==bg)return;
 for(n=0;n<16;++n)
  glyph_lut[n]=(uint16_t)(((n&8U?fg:bg)<<12)|((n&4U?fg:bg)<<8)|
                          ((n&2U?fg:bg)<<4)|(n&1U?fg:bg));
 glyph_fg=fg;glyph_bg=bg;glyph_lut_valid=1;
}
/* An eight-pixel glyph row occupies four packed bytes. Native 68000 MOVE.L
 * needs only even byte alignment, but x/2 can be odd even when pixel X is even.
 * Keep unaligned and odd-pixel edges on the byte-store path. */
static void glyph_whole(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg)
{
 unsigned row,n,bytes=width>>3;int odd=x&1;
 unsigned char *line=shadow+(unsigned)y*(FXG_WIDTH/2)+(unsigned)x/2;
 int aligned=!odd&&!((uintptr_t)line&1U);
 glyph_colors(fg,bg);
 if(aligned){
  for(row=0;row<height;++row,line+=FXG_WIDTH/2){
   unsigned char *out=line;
   for(n=0;n<bytes;++n,out+=4){
    unsigned code=*bits++;
    uint32_t value=((uint32_t)glyph_lut[code>>4]<<16)|glyph_lut[code&15U];
#if defined(__m68k__)
    __asm__ volatile("move.l %1,(%0)"::"a"(out),"d"(value):"cc","memory");
#else
    out[0]=(unsigned char)(value>>24);out[1]=(unsigned char)(value>>16);
    out[2]=(unsigned char)(value>>8);out[3]=(unsigned char)value;
#endif
   }
  }
  return;
 }
 for(row=0;row<height;++row,line+=FXG_WIDTH/2){
  unsigned char *out=line;
  for(n=0;n<bytes;++n,out+=4){
   unsigned code=*bits++;uint16_t hi=glyph_lut[code>>4],lo=glyph_lut[code&15U];
   if(!odd){
    out[0]=(unsigned char)(hi>>8);out[1]=(unsigned char)hi;
    out[2]=(unsigned char)(lo>>8);out[3]=(unsigned char)lo;
   }else{
    out[0]=(unsigned char)((out[0]&240U)|(hi>>12));
    out[1]=(unsigned char)(hi>>4);
    out[2]=(unsigned char)((hi<<4)|(lo>>12));
    out[3]=(unsigned char)(lo>>4);
    out[4]=(unsigned char)((lo<<4)|(out[4]&15U));
   }
  }
 }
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
 for(unsigned n=0;n<256;++n)present_lut[n]=((uint32_t)(n>>4)<<16)|(n&15U);
 vram=target;fxg_clip(0,0,FXG_WIDTH,FXG_HEIGHT);
 for(unsigned y=0;y<FXG_HEIGHT;++y){row_left[y]=0;row_right[y]=FXG_WIDTH;}
 dirty_top=0;dirty_bottom=FXG_HEIGHT;dirty=1;glyph_lut_valid=0;return 0;
}
void fxg_close(void){free(shadow);shadow=0;vram=0;dirty=0;}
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
 if((width==8||width==16)&&x==left&&y==top&&w==(int)width&&h==(int)height){
  glyph_whole(x,y,bits,width,height,fg,bg);damage(x,y,w,h);return;
 }
 for(yy=y;yy<y+h;++yy)for(xx=x;xx<x+w;++xx){
  unsigned col=(unsigned)(xx-left),row=(unsigned)(yy-top);
  pixel(xx,yy,(bits[row*((width+7U)>>3)+(col>>3)]&(128U>>(col&7U)))?fg:bg);
 }
 damage(x,y,w,h);
}
/* GVRAM is word-addressed. A 68000 long access requires only even byte
 * alignment, including odd pixel X. Host builds retain standard volatile
 * uint16 accesses; no uint32 pointer cast/alignment or aliasing assumption. */
static void vram_copy(volatile uint16_t *out,const volatile uint16_t *in,unsigned pixels)
{
#if defined(__m68k__)
 unsigned pairs=pixels/2;
 while(pairs>=8){
  __asm__ volatile("move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                   "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                   "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                   "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+"
                   :"+&a"(out),"+&a"(in)::"cc","memory");
  pairs-=8;
 }
 while(pairs--){
  __asm__ volatile("move.l (%1)+,(%0)+":"+&a"(out),"+&a"(in)::"cc","memory");
 }
 if(pixels&1U)*out=*in;
#else
 while(pixels--)*out++=*in++;
#endif
}
/* Reverse word/long copy is needed when a same-row destination overlaps
 * to the right. As with forward copies, 68000 word alignment is sufficient. */
static void vram_copy_reverse(volatile uint16_t *out,const volatile uint16_t *in,unsigned pixels)
{
 out+=pixels;in+=pixels;
#if defined(__m68k__)
 if(pixels&1U){*--out=*--in;--pixels;}
 unsigned pairs=pixels/2;
 while(pairs>=8){
  __asm__ volatile("move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                   "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                   "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                   "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)"
                   :"+&a"(out),"+&a"(in)::"cc","memory");
  pairs-=8;
 }
 while(pairs--)
  __asm__ volatile("move.l -(%1),-(%0)":"+&a"(out),"+&a"(in)::"cc","memory");
#else
 while(pixels--)*--out=*--in;
#endif
}
static int rect_inside(int x,int y,int w,int h)
{return w>0&&h>0&&x>=0&&y>=0&&x<FXG_WIDTH&&y<FXG_HEIGHT&&w<=FXG_WIDTH-x&&h<=FXG_HEIGHT-y;}
/* Copy packed pixels without disturbing either edge's neighboring nibble.
 * A different nibble phase needs one row snapshot, then grouped nibble realignment;
 * the common same-phase case stays on the library's optimized memmove path. */
static void shadow_copy_row(int sx,int sy,int w,int dx,int dy)
{
 unsigned char *out=shadow+(unsigned)dy*(FXG_WIDTH/2)+(unsigned)dx/2;
 const unsigned char *in=shadow+(unsigned)sy*(FXG_WIDTH/2)+(unsigned)sx/2;
 unsigned bytes=((unsigned)(sx&1)+(unsigned)w+1U)/2U;
 if(!((sx^dx)&1)){
  unsigned high=(dx&1)?out[0]&240U:0U,low=((dx+w)&1)?out[bytes-1]&15U:0U;
  memmove(out,in,bytes);
  if(dx&1)out[0]=(unsigned char)((out[0]&15U)|high);
  if((dx+w)&1)out[bytes-1]=(unsigned char)((out[bytes-1]&240U)|low);
 }else{
  uint32_t saved_words[FXG_WIDTH/8+1] __attribute__((aligned(4)));
  unsigned char *saved=(unsigned char *)saved_words;unsigned at=(unsigned)sx&1U,count=(unsigned)w;
  memcpy(saved,in,bytes);
  if(dx&1){
   unsigned color=(saved[at/2]>>(at&1U?0:4))&15U;
   *out=(unsigned char)((*out&240U)|color);++out;++at;--count;
  }
  /* Different source/destination parity and the optional left peel always
   * leave the source one nibble into the aligned row snapshot. Four output
   * bytes are a source long shifted by four, plus the next source nibble. */
  in=saved;
  while(count>=8){
   uint32_t value;
#if defined(__m68k__)
   __asm__("move.l (%1),%0\n\tlsl.l #4,%0":"=&d"(value):"a"(in):"cc","memory");
#else
   value=((uint32_t)in[0]<<28)|((uint32_t)in[1]<<20)|((uint32_t)in[2]<<12)|((uint32_t)in[3]<<4);
#endif
   value|=in[4]>>4;
#if defined(__m68k__)
   if(!((uintptr_t)out&1U))__asm__ volatile("move.l %1,(%0)"::"a"(out),"d"(value):"cc","memory");
   else
#endif
   {out[0]=(unsigned char)(value>>24);out[1]=(unsigned char)(value>>16);out[2]=(unsigned char)(value>>8);out[3]=(unsigned char)value;}
   in+=4;out+=4;count-=8;
  }
  for(unsigned n=0;n<count/2;++n){*out++=(unsigned char)((in[0]<<4)|(in[1]>>4));++in;}
  if(count&1U)*out=(unsigned char)((*out&15U)|((*in&15U)<<4));
 }
}
int fxg_copy(int sx,int sy,int w,int h,int dx,int dy)
{
 int row,first,last,step;
 if(!shadow||!rect_inside(sx,sy,w,h)||!rect_inside(dx,dy,w,h)||(sx==dx&&sy==dy))return 0;
 if(dx<cx||dy<cy||w>cx+cw-dx||h>cy+ch-dy)return 0;
 fxg_present();
 if(dy>sy){first=h-1;last=-1;step=-1;}else{first=0;last=h;step=1;}
 for(row=first;row!=last;row+=step)shadow_copy_row(sx,sy+row,w,dx,dy+row);
 for(row=first;row!=last;row+=step){
  volatile uint16_t *out=vram+(unsigned)(dy+row)*FXG_WIDTH+(unsigned)dx;
  const volatile uint16_t *in=vram+(unsigned)(sy+row)*FXG_WIDTH+(unsigned)sx;
  if(sy==dy&&dx>sx&&dx<sx+w)vram_copy_reverse(out,in,(unsigned)w);
  else vram_copy(out,in,(unsigned)w);
 }
 return 1;
}
int fxg_scroll(int x,int y,int w,int h,int dy)
{
 int row,start,finish,step;
 unsigned bytes,left_edge,right_edge;
 if(!shadow||w<=0||h<=0||dy==0||x<0||y<0||x>=FXG_WIDTH||y>=FXG_HEIGHT||
    w>FXG_WIDTH-x||h>FXG_HEIGHT-y)return 0;
 /* Reject partial clipping: independently composited/occluded windows must
  * fall back to repainting rather than copying unrelated shadow pixels. */
 if(x<cx||y<cy||w>cx+cw-x||h>cy+ch-y||dy<=-h||dy>=h)return 0;
 /* Restore any pending glyph/cursor/status pixels before copying hardware
  * source pixels. Caller owns the visible GVRAM plane and hides the mouse. */
 fxg_present();
 left_edge=(unsigned)x&1U;right_edge=(unsigned)(x+w)&1U;
 bytes=((unsigned)(x&1)+(unsigned)w+1U)/2U;
 if(dy<0){start=y;finish=y+h+dy;step=1;}
 else{start=y+h-1;finish=y+dy-1;step=-1;}
 for(row=start;row!=finish;row+=step){
  unsigned char *out=shadow+(unsigned)row*(FXG_WIDTH/2)+(unsigned)x/2;
  const unsigned char *in=shadow+(unsigned)(row-dy)*(FXG_WIDTH/2)+(unsigned)x/2;
  unsigned high=left_edge?out[0]&240U:0U,low=right_edge?out[bytes-1]&15U:0U;
  memmove(out,in,bytes);
  if(left_edge)out[0]=(unsigned char)((out[0]&15U)|high);
  if(right_edge)out[bytes-1]=(unsigned char)((out[bytes-1]&240U)|low);
 }
 for(row=start;row!=finish;row+=step)
  vram_copy(vram+(unsigned)row*FXG_WIDTH+(unsigned)x,
            vram+(unsigned)(row-dy)*FXG_WIDTH+(unsigned)x,(unsigned)w);
 /* Retained pixels are already committed to both shadow and GVRAM. Only
  * subsequent caller repaint of the exposed band should mark new damage. */
 return 1;
}
/* A temporary rubber-band is deliberately not part of the shadow. Its owner
 * must toggle it off before another normal compositor update. Ignore clipping:
 * an outline is accepted only as a complete screen-contained rectangle. */
int fxg_outline(int x,int y,int w,int h)
{
 int row,col;
 if(!shadow||w<=0||h<=0||x<0||y<0||x>=FXG_WIDTH||y>=FXG_HEIGHT||
    w>FXG_WIDTH-x||h>FXG_HEIGHT-y)return 0;
 fxg_present();
 for(col=x;col<x+w;++col){
  vram[(unsigned)y*FXG_WIDTH+(unsigned)col]^=15U;
  if(h>1)vram[(unsigned)(y+h-1)*FXG_WIDTH+(unsigned)col]^=15U;
 }
 for(row=y+1;row<y+h-1;++row){
  vram[(unsigned)row*FXG_WIDTH+(unsigned)x]^=15U;
  if(w>1)vram[(unsigned)row*FXG_WIDTH+(unsigned)(x+w-1)]^=15U;
 }
 return 1;
}
/* A numeric pair becomes two adjacent GVRAM words on big-endian 68000.
 * MOVE.L requires only word alignment; host targets keep uint16 accesses. */
static inline void present_pair(volatile uint16_t **target,unsigned code)
{
 uint32_t pair=present_lut[code];
#if defined(__m68k__)
 volatile uint16_t *out=*target;
 __asm__ volatile("move.l %1,(%0)+":"+a"(out):"d"(pair):"cc","memory");
 *target=out;
#else
 volatile uint16_t *out=*target;
 *out++=(uint16_t)(pair>>16);*out++=(uint16_t)pair;*target=out;
#endif
}
void fxg_present(void)
{
 unsigned y;
 if(!shadow||!dirty)return;
 for(y=dirty_top;y<dirty_bottom;++y){
  unsigned left=row_left[y],right=row_right[y],count;
  const unsigned char *in;volatile uint16_t *out;
  if(left>=right)continue;
  in=shadow+y*(FXG_WIDTH/2)+left/2;out=vram+y*FXG_WIDTH+left;count=right-left;
  if(left&1U){*out++=(uint16_t)(*in++&15U);--count;}
  while(count>=8U){
   present_pair(&out,*in++);present_pair(&out,*in++);
   present_pair(&out,*in++);present_pair(&out,*in++);count-=8U;
  }
  while(count>=2U){present_pair(&out,*in++);count-=2U;}
  if(count)*out=(uint16_t)(*in>>4);
  row_left[y]=FXG_WIDTH;row_right[y]=0;
 }
 dirty=0;
}
