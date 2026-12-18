/* SPDX-License-Identifier: MIT
 * Original 16-color text-VRAM compositor. Hardware layout is supplied by the
 * platform; no ROM fonts, application code or graphics-engine code included. */
#include "graphics.h"
#include <stdlib.h>
#include <string.h>
#define PLANES 4U
#define ROW_BYTES (FXG_WIDTH/8U)
#define PLANE_BYTES (ROW_BYTES*FXG_HEIGHT)
#define TARGET_PLANE_WORDS (0x20000U/2U)
#define TARGET_ROW_WORDS (128U/2U)
typedef char fx_text_width_must_fit[(FXG_WIDTH==768&&FXG_HEIGHT==512)?1:-1];
static unsigned char *shadow;
static volatile uint16_t *vram;
/* Generated phase masks only: no font data or color-dependent expansion. */
static unsigned char shift_lut[8][256][2];
static int cx,cy,cw,ch,dirty;
static uint16_t row_left[FXG_HEIGHT],row_right[FXG_HEIGHT],dirty_top,dirty_bottom;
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
 int right,bottom;
 if(!shadow||!bounds(x,y,w,h))return 0;
 right=*x+*w;bottom=*y+*h;
 if(*x<cx)*x=cx;
 if(*y<cy)*y=cy;
 if(right>cx+cw)right=cx+cw;
 if(bottom>cy+ch)bottom=cy+ch;
 *w=right-*x;*h=bottom-*y;return *w>0&&*h>0;
}
static int inside(int x,int y,int w,int h)
{return w>0&&h>0&&x>=0&&y>=0&&x<FXG_WIDTH&&y<FXG_HEIGHT&&w<=FXG_WIDTH-x&&h<=FXG_HEIGHT-y;}
static void damage(int x,int y,int w,int h)
{
 if(!dirty){dirty_top=(uint16_t)y;dirty_bottom=(uint16_t)(y+h);}
 else{if(dirty_top>y)dirty_top=(uint16_t)y;if(dirty_bottom<y+h)dirty_bottom=(uint16_t)(y+h);}
 for(int row=y;row<y+h;++row){
  if(row_left[row]>x)row_left[row]=(uint16_t)x;
  if(row_right[row]<x+w)row_right[row]=(uint16_t)(x+w);
 }
 dirty=1;
}
int fxg_open(volatile uint16_t *target)
{
 if(shadow||!target)return -1;
 shadow=calloc(PLANES*PLANE_BYTES,1);if(!shadow)return -1;
 for(unsigned phase=0;phase<8;++phase)for(unsigned code=0;code<256;++code){
  shift_lut[phase][code][0]=(unsigned char)(code>>phase);
  shift_lut[phase][code][1]=(unsigned char)(code<<(8U-phase));
 }
 vram=target;fxg_clip(0,0,FXG_WIDTH,FXG_HEIGHT);
 for(unsigned y=0;y<FXG_HEIGHT;++y){row_left[y]=0;row_right[y]=FXG_WIDTH;}
 dirty_top=0;dirty_bottom=FXG_HEIGHT;dirty=1;return 0;
}
void fxg_close(void){free(shadow);shadow=0;vram=0;dirty=0;}
void fxg_clip(int x,int y,int w,int h)
{
 if(!bounds(&x,&y,&w,&h)){cx=cy=cw=ch=0;return;}
 cx=x;cy=y;cw=w;ch=h;
}
/* Half-open masks preserve the two bytes' neighboring pixels. Aligned runs
 * go straight to memset; an eight-pixel cell is one byte per plane/scanline. */
static void fill_row(unsigned char *row,unsigned x,unsigned w,unsigned byte)
{
 unsigned first=x/8,last=(x+w-1)/8;
 unsigned left=255U>>(x&7U),right=(255U<<(7U-((x+w-1)&7U)))&255U;
 if(first==last){unsigned mask=left&right;row[first]=(unsigned char)((row[first]&~mask)|(byte&mask));return;}
 row[first]=(unsigned char)((row[first]&~left)|(byte&left));
 if(last>first+1)memset(row+first+1,(int)byte,last-first-1);
 row[last]=(unsigned char)((row[last]&~right)|(byte&right));
}
void fxg_fill(int x,int y,int w,int h,unsigned color)
{
 if(!clipped(&x,&y,&w,&h))return;
 for(unsigned plane=0;plane<PLANES;++plane){
  unsigned byte=color&(1U<<plane)?255U:0U;
  unsigned char *line=shadow+plane*PLANE_BYTES+(unsigned)y*ROW_BYTES;
  if(!((x|w)&7)){
   for(int row=0;row<h;++row,line+=ROW_BYTES)memset(line+(unsigned)x/8,(int)byte,(unsigned)w/8);
  }else for(int row=0;row<h;++row,line+=ROW_BYTES)fill_row(line,(unsigned)x,(unsigned)w,byte);
 }
 damage(x,y,w,h);
}
static void pixel(int x,int y,unsigned color)
{
 unsigned offset=(unsigned)y*ROW_BYTES+(unsigned)x/8,mask=128U>>((unsigned)x&7U);
 for(unsigned plane=0;plane<PLANES;++plane){
  unsigned char *p=shadow+plane*PLANE_BYTES+offset;
  if(color&(1U<<plane))*p=(unsigned char)(*p|mask);else *p=(unsigned char)(*p&~mask);
 }
}
/* Sixteen scanlines are the normal glyph height. Keep width/color choices
 * out of that loop, and unroll the fixed-height path without font expansion. */
#define EACH16(OP) OP(0);OP(1);OP(2);OP(3);OP(4);OP(5);OP(6);OP(7);OP(8);OP(9);OP(10);OP(11);OP(12);OP(13);OP(14);OP(15)
#define COPY8(n) out[(n)*ROW_BYTES]=in[n]
#define INVERT8(n) out[(n)*ROW_BYTES]=(unsigned char)~in[n]
#define CONSTANT8(n) out[(n)*ROW_BYTES]=(unsigned char)base
#define COPY16(n) out[(n)*ROW_BYTES]=in[(n)*2];out[(n)*ROW_BYTES+1]=in[(n)*2+1]
#define INVERT16(n) out[(n)*ROW_BYTES]=(unsigned char)~in[(n)*2];out[(n)*ROW_BYTES+1]=(unsigned char)~in[(n)*2+1]
#define CONSTANT16(n) out[(n)*ROW_BYTES]=(unsigned char)base;out[(n)*ROW_BYTES+1]=(unsigned char)base
static void aligned_glyph8(unsigned char *out,const unsigned char *in,unsigned height,unsigned mode,unsigned base)
{
 if(height==16){
  if(mode==0){EACH16(COPY8);}else if(mode==1){EACH16(INVERT8);}else{EACH16(CONSTANT8);}
 }else{
  if(mode==0){for(unsigned row=0;row<height;++row){COPY8(row);}}
  else if(mode==1){for(unsigned row=0;row<height;++row){INVERT8(row);}}
  else{for(unsigned row=0;row<height;++row){CONSTANT8(row);}}
 }
}
static void aligned_glyph16(unsigned char *out,const unsigned char *in,unsigned height,unsigned mode,unsigned base)
{
 if(height==16){
  if(mode==0){EACH16(COPY16);}else if(mode==1){EACH16(INVERT16);}else{EACH16(CONSTANT16);}
 }else{
  if(mode==0){for(unsigned row=0;row<height;++row){COPY16(row);}}
  else if(mode==1){for(unsigned row=0;row<height;++row){INVERT16(row);}}
  else{for(unsigned row=0;row<height;++row){CONSTANT16(row);}}
 }
}
#undef EACH16
#undef COPY8
#undef INVERT8
#undef CONSTANT8
#undef COPY16
#undef INVERT16
#undef CONSTANT16
static void whole_glyph(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg)
{
 unsigned bytes=width/8,phase=(unsigned)x&7U;
 unsigned char *line=shadow+(unsigned)y*ROW_BYTES+(unsigned)x/8;
 for(unsigned plane=0;plane<PLANES;++plane,line+=PLANE_BYTES){
  unsigned f=fg&(1U<<plane),b=bg&(1U<<plane),mode=f==b?2U:f?0U:1U,base=b?255U:0U;
  if(!phase){
   if(bytes==1)aligned_glyph8(line,bits,height,mode,base);
   else aligned_glyph16(line,bits,height,mode,base);
  }else{
   unsigned left=255U>>phase,right=(255U<<(8U-phase))&255U;
   unsigned char *out=line;const unsigned char *in=bits;const unsigned char (*lut)[2]=shift_lut[phase];
   if(mode==2){
    if(bytes==1)for(unsigned row=0;row<height;++row,out+=ROW_BYTES){
     out[0]=(unsigned char)((out[0]&~left)|(base&left));out[1]=(unsigned char)((out[1]&~right)|(base&right));
    }else for(unsigned row=0;row<height;++row,out+=ROW_BYTES){
     out[0]=(unsigned char)((out[0]&~left)|(base&left));out[1]=(unsigned char)base;out[2]=(unsigned char)((out[2]&~right)|(base&right));
    }
   }else if(bytes==1){
    for(unsigned row=0;row<height;++row,out+=ROW_BYTES,++in){
     const unsigned char *mask=lut[*in];
     out[0]=(unsigned char)((out[0]&~left)|((mask[0]^base)&left));
     out[1]=(unsigned char)((out[1]&~right)|((mask[1]^base)&right));
    }
   }else for(unsigned row=0;row<height;++row,out+=ROW_BYTES,in+=2){
    const unsigned char *a=lut[in[0]],*bmask=lut[in[1]];
    out[0]=(unsigned char)((out[0]&~left)|((a[0]^base)&left));
    out[1]=(unsigned char)((a[1]|bmask[0])^base);
    out[2]=(unsigned char)((out[2]&~right)|((bmask[1]^base)&right));
   }
  }
 }
}
void fxg_bitmap(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg)
{
 int left=x,top=y,w=(int)width,h=(int)height;
 if(!bits||width>16||height>16||!clipped(&x,&y,&w,&h))return;
 if((width==8||width==16)&&x==left&&y==top&&w==(int)width&&h==(int)height)
  whole_glyph(x,y,bits,width,height,fg,bg);
 else for(int row=y;row<y+h;++row)for(int col=x;col<x+w;++col){
  unsigned xx=(unsigned)(col-left),yy=(unsigned)(row-top);
  pixel(col,row,bits[yy*((width+7U)/8U)+xx/8]&(128U>>(xx&7U))?fg:bg);
 }
 damage(x,y,w,h);
}
/* Copy complete big-endian planar words from authoritative RAM. The native
 * path has no per-pixel expansion and touches only the 768 visible bits. */
static void upload_words(volatile uint16_t *out,const unsigned char *in,unsigned words)
{
#if defined(__m68k__)
 while(words>=8){
  __asm__ volatile("move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                   "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+"
                   :"+&a"(out),"+&a"(in)::"cc","memory");
  words-=8;
 }
 while(words--){
  __asm__ volatile("move.w (%1)+,(%0)+":"+&a"(out),"+&a"(in)::"cc","memory");
 }
#else
 while(words--){*out++=(uint16_t)(((unsigned)in[0]<<8)|in[1]);in+=2;}
#endif
}
void fxg_present(void)
{
 if(!shadow||!dirty)return;
 for(unsigned y=dirty_top;y<dirty_bottom;++y){
  unsigned left=row_left[y],right=row_right[y];
  if(left>=right)continue;
  for(unsigned plane=0;plane<PLANES;++plane){
   unsigned first=left/16,last=(right-1)/16;
   unsigned lmask=65535U>>(left&15U),rmask=(65535U<<(15U-((right-1)&15U)))&65535U;
   const unsigned char *in=shadow+plane*PLANE_BYTES+y*ROW_BYTES+first*2;
   volatile uint16_t *out=vram+plane*TARGET_PLANE_WORDS+y*TARGET_ROW_WORDS+first;
   if(first==last){unsigned mask=lmask&rmask,value=((unsigned)in[0]<<8)|in[1];*out=(uint16_t)((*out&~mask)|(value&mask));}
   else{
    unsigned words=last-first+1;
    if(lmask!=65535U){unsigned value=((unsigned)in[0]<<8)|in[1];*out=(uint16_t)((*out&~lmask)|(value&lmask));++out;in+=2;--words;}
    if(rmask!=65535U)--words;
    upload_words(out,in,words);out+=words;in+=words*2;
    if(rmask!=65535U){unsigned value=((unsigned)in[0]<<8)|in[1];*out=(uint16_t)((*out&~rmask)|(value&rmask));}
   }
  }
  row_left[y]=FXG_WIDTH;row_right[y]=0;
 }
 dirty=0;
}
/* Same-phase bitblits are plain byte memmoves. Native rows are short and
 * frequently only byte-aligned: unroll both byte and even-address long paths. */
static void move_bytes(unsigned char *out,const unsigned char *in,unsigned bytes)
{
#if defined(__m68k__)
 if(out==in||!bytes)return;
 if((uintptr_t)out>(uintptr_t)in&&(uintptr_t)out-(uintptr_t)in<bytes){
  out+=bytes;in+=bytes;
  if(((uintptr_t)out&1U)&&((uintptr_t)in&1U)){*--out=*--in;--bytes;}
  if(!(((uintptr_t)out|(uintptr_t)in)&1U)){
   while(bytes>=32){
    __asm__ volatile("move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                     "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                     "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                     "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)"
                     :"+&a"(out),"+&a"(in)::"cc","memory");bytes-=32;
   }
   while(bytes>=4){__asm__ volatile("move.l -(%1),-(%0)":"+&a"(out),"+&a"(in)::"cc","memory");bytes-=4;}
  }
  while(bytes>=8){
   __asm__ volatile("move.b -(%1),-(%0)\n\tmove.b -(%1),-(%0)\n\t"
                    "move.b -(%1),-(%0)\n\tmove.b -(%1),-(%0)\n\t"
                    "move.b -(%1),-(%0)\n\tmove.b -(%1),-(%0)\n\t"
                    "move.b -(%1),-(%0)\n\tmove.b -(%1),-(%0)"
                    :"+&a"(out),"+&a"(in)::"cc","memory");bytes-=8;
  }
  while(bytes--)*--out=*--in;
 }else{
  if(((uintptr_t)out&1U)&&((uintptr_t)in&1U)){*out++=*in++;--bytes;}
  if(!(((uintptr_t)out|(uintptr_t)in)&1U)){
   while(bytes>=32){
    __asm__ volatile("move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                     "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                     "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                     "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+"
                     :"+&a"(out),"+&a"(in)::"cc","memory");bytes-=32;
   }
   while(bytes>=4){__asm__ volatile("move.l (%1)+,(%0)+":"+&a"(out),"+&a"(in)::"cc","memory");bytes-=4;}
  }
  while(bytes>=8){
   __asm__ volatile("move.b (%1)+,(%0)+\n\tmove.b (%1)+,(%0)+\n\t"
                    "move.b (%1)+,(%0)+\n\tmove.b (%1)+,(%0)+\n\t"
                    "move.b (%1)+,(%0)+\n\tmove.b (%1)+,(%0)+\n\t"
                    "move.b (%1)+,(%0)+\n\tmove.b (%1)+,(%0)+"
                    :"+&a"(out),"+&a"(in)::"cc","memory");bytes-=8;
  }
  while(bytes--)*out++=*in++;
 }
#else
 memmove(out,in,bytes);
#endif
}
/* Snapshot only when bit phases differ. The first/last destination bytes keep
 * their outside pixels; whole-byte interiors use memmove or byte realignment. */
static void copy_row(unsigned char *out,unsigned dx,const unsigned char *in,unsigned sx,unsigned w)
{
 unsigned first=dx/8,last=(dx+w-1)/8,left=255U>>(dx&7U),right=(255U<<(7U-((dx+w-1)&7U)))&255U;
 out+=first;in+=sx/8;
 if(!((sx^dx)&7U)){
  unsigned a=*out&~left,b=out[last-first]&~right;
  move_bytes(out,in,last-first+1);
  if(first==last){unsigned mask=left&right;*out=(unsigned char)((*out&mask)|(a|b));}
  else{*out=(unsigned char)((*out&left)|a);out[last-first]=(unsigned char)((out[last-first]&right)|b);}
 }else{
  uint32_t saved_words[ROW_BYTES/4+2] __attribute__((aligned(4)));
  unsigned char *saved=(unsigned char *)saved_words;unsigned source=(sx&7U),count=w;
  unsigned bytes=(source+w+7)/8;
  /* Only bytes beyond the snapshotted interval need zero padding. Group
   * reads are aligned and can include at most the next word of that pad. */
  saved_words[bytes/4]=0;saved_words[bytes/4+1]=0;
  memcpy(saved,in,bytes);
  if(dx&7U){
   unsigned n=8U-(dx&7U),raw=(unsigned)saved[0]<<8;
   if(n>count)n=count;
   if(source+n>8)raw|=saved[1];
   unsigned value=(raw>>(8U-source))>>(dx&7U),mask=(255U>>(dx&7U))&(255U<<(8U-(dx&7U)-n));
   *out=(unsigned char)((*out&~mask)|(value&mask));++out;source+=n;count-=n;
  }
  in=saved;
  while(count>=32){
   uint32_t first_word;unsigned carry;
#if defined(__m68k__)
   first_word=*(const uint32_t *)in;carry=((unsigned)in[4]<<8)|in[5];
#else
   first_word=((uint32_t)in[0]<<24)|((uint32_t)in[1]<<16)|((uint32_t)in[2]<<8)|in[3];
   carry=((unsigned)in[4]<<8)|in[5];
#endif
   /* Different bit phases plus the left peel give source offsets 1..14.
    * A 16-bit carry avoids a slow 18..31-bit right shift on MC68000. */
   uint32_t value=(first_word<<source)|(carry>>(16U-source));
#if defined(__m68k__)
   if(!((uintptr_t)out&1U))__asm__ volatile("move.l %1,(%0)"::"a"(out),"d"(value):"cc","memory");
   else
#endif
   {out[0]=(unsigned char)(value>>24);out[1]=(unsigned char)(value>>16);out[2]=(unsigned char)(value>>8);out[3]=(unsigned char)value;}
   in+=4;out+=4;count-=32;
  }
  in+=source/8;source&=7U;
  if(source){for(unsigned n=0;n<count/8;++n)*out++=(unsigned char)((in[n]<<source)|(in[n+1]>>(8U-source)));in+=count/8;}
  else{memcpy(out,in,count/8);out+=count/8;in+=count/8;}
  if(count&7U){
   unsigned raw=(unsigned)*in<<8,n=count&7U,mask=(255U<<(8U-n))&255U;
   if(source+n>8)raw|=in[1];
   unsigned value=raw>>(8U-source);*out=(unsigned char)((*out&~mask)|(value&mask));
  }
 }
}
int fxg_copy(int sx,int sy,int w,int h,int dx,int dy)
{
 int first,last,step;
 if(!shadow||!inside(sx,sy,w,h)||!inside(dx,dy,w,h)||(sx==dx&&sy==dy))return 0;
 if(dx<cx||dy<cy||w>cx+cw-dx||h>cy+ch-dy)return 0;
 fxg_present();
 if(dy>sy){first=h-1;last=-1;step=-1;}else{first=0;last=h;step=1;}
 for(unsigned plane=0;plane<PLANES;++plane)for(int row=first;row!=last;row+=step){
  unsigned char *base=shadow+plane*PLANE_BYTES;
  copy_row(base+(unsigned)(dy+row)*ROW_BYTES,(unsigned)dx,base+(unsigned)(sy+row)*ROW_BYTES,(unsigned)sx,(unsigned)w);
 }
 damage(dx,dy,w,h);fxg_present();return 1;
}
int fxg_scroll(int x,int y,int w,int h,int dy)
{
 if(!shadow||!inside(x,y,w,h)||!dy||dy<=-h||dy>=h||x<cx||y<cy||w>cx+cw-x||h>cy+ch-y)return 0;
 if(dy<0)return fxg_copy(x,y-dy,w,h+dy,x,y);
 return fxg_copy(x,y,w,h-dy,x,y+dy);
}
static void xor_line(unsigned plane,unsigned y,unsigned x,unsigned w)
{
 unsigned first=x/16,last=(x+w-1)/16,left=65535U>>(x&15U),right=(65535U<<(15U-((x+w-1)&15U)))&65535U;
 volatile uint16_t *out=vram+plane*TARGET_PLANE_WORDS+y*TARGET_ROW_WORDS+first;
 if(first==last){*out^=(uint16_t)(left&right);return;}
 *out++^=(uint16_t)left;
 for(unsigned n=first+1;n<last;++n)*out++^=65535U;
 *out^=(uint16_t)right;
}
int fxg_outline(int x,int y,int w,int h)
{
 if(!shadow||!inside(x,y,w,h))return 0;
 fxg_present();
 for(unsigned plane=0;plane<PLANES;++plane){
  xor_line(plane,(unsigned)y,(unsigned)x,(unsigned)w);
  if(h>1)xor_line(plane,(unsigned)(y+h-1),(unsigned)x,(unsigned)w);
  for(int row=y+1;row<y+h-1;++row){
   volatile uint16_t *line=vram+plane*TARGET_PLANE_WORDS+(unsigned)row*TARGET_ROW_WORDS;
   line[(unsigned)x/16]^=(uint16_t)(32768U>>((unsigned)x&15U));
   if(w>1)line[(unsigned)(x+w-1)/16]^=(uint16_t)(32768U>>((unsigned)(x+w-1)&15U));
  }
 }
 return 1;
}
