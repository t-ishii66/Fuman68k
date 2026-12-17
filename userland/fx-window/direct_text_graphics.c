/* SPDX-License-Identifier: MIT
 * Original direct 16-color text-VRAM compositor. Mathematical font masks are
 * generated locally; no ROM fonts or code from other window systems included.
 * R21/R23 simultaneous-plane writes are scoped to each drawing API call. */
#include "graphics.h"
#include <stdlib.h>
#include <string.h>
#if !defined(__m68k__)
#include <assert.h>
#endif
#define PLANES 4U
#define PLANE_WORDS (0x20000U/2U)
#define ROW_WORDS (128U/2U)
#define VISIBLE_WORDS (FXG_WIDTH/16U)
#define CRTC_SA 0x0100U
#define CRTC_MEN 0x0200U
#define CRTC_AP_SHIFT 4U
typedef char fx_direct_width_must_fit[(FXG_WIDTH==768&&FXG_HEIGHT==512)?1:-1];
static volatile uint16_t *vram;
static int cx,cy,cw,ch;
static uint32_t phase_lut[16][256];
#if defined(__m68k__)
#define CRTC_CONTROL (*(volatile uint16_t *)0xe8002aUL)
#define CRTC_MASK (*(volatile uint16_t *)0xe8002eUL)
#else
static uint16_t control_register,mask_register;
#define CRTC_CONTROL control_register
#define CRTC_MASK mask_register
/* Host-only observability for the independent hardware/register oracle. */
unsigned fxg_direct_test_control(void){return control_register;}
unsigned fxg_direct_test_mask(void){return mask_register;}
#endif
static void normal_access(void){CRTC_CONTROL=0;CRTC_MASK=0;}
static void select_planes(unsigned planes,unsigned keep)
{CRTC_MASK=(uint16_t)keep;CRTC_CONTROL=(uint16_t)(CRTC_SA|CRTC_MEN|(planes<<CRTC_AP_SHIFT));}
static void selected_word(unsigned offset,uint16_t value)
{
#if defined(__m68k__)
 vram[offset]=value;
#else
 assert((control_register&(CRTC_SA|CRTC_MEN))==(CRTC_SA|CRTC_MEN));
 unsigned planes=(control_register>>CRTC_AP_SHIFT)&15U;
 for(unsigned plane=0;plane<PLANES;++plane)if(planes&(1U<<plane)){
  volatile uint16_t *out=vram+plane*PLANE_WORDS+offset;
  *out=(uint16_t)((*out&mask_register)|(value&~mask_register));
 }
#endif
}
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
 if(!vram||!bounds(x,y,w,h))return 0;
 right=*x+*w;bottom=*y+*h;
 if(*x<cx)*x=cx;
 if(*y<cy)*y=cy;
 if(right>cx+cw)right=cx+cw;
 if(bottom>cy+ch)bottom=cy+ch;
 *w=right-*x;*h=bottom-*y;return *w>0&&*h>0;
}
static int inside(int x,int y,int w,int h)
{return w>0&&h>0&&x>=0&&y>=0&&x<FXG_WIDTH&&y<FXG_HEIGHT&&w<=FXG_WIDTH-x&&h<=FXG_HEIGHT-y;}
static void selected_fill(unsigned offset,unsigned words,uint16_t value)
{
#if defined(__m68k__)
 volatile uint16_t *out=vram+offset;uint32_t pair=((uint32_t)value<<16)|value;
 while(words>=16){
  __asm__ volatile("move.l %1,(%0)+\n\tmove.l %1,(%0)+\n\t"
                   "move.l %1,(%0)+\n\tmove.l %1,(%0)+\n\t"
                   "move.l %1,(%0)+\n\tmove.l %1,(%0)+\n\t"
                   "move.l %1,(%0)+\n\tmove.l %1,(%0)+"
                   :"+a"(out):"d"(pair):"cc","memory");words-=16;
 }
 while(words--)*out++=value;
#else
 while(words--)selected_word(offset++,value);
#endif
}
static void fill_group(unsigned planes,int x,int y,int w,int h,uint16_t value)
{
 unsigned first=(unsigned)x/16,last=(unsigned)(x+w-1)/16;
 unsigned left=65535U>>((unsigned)x&15U),right=(65535U<<(15U-((unsigned)(x+w-1)&15U)))&65535U;
 if(!planes)return;
 if(first==last){
  select_planes(planes,~(left&right));
  for(int row=y;row<y+h;++row)selected_word((unsigned)row*ROW_WORDS+first,value);
 }else{
  if(left!=65535U){select_planes(planes,~left);for(int row=y;row<y+h;++row)selected_word((unsigned)row*ROW_WORDS+first,value);++first;}
  if(right!=65535U){select_planes(planes,~right);for(int row=y;row<y+h;++row)selected_word((unsigned)row*ROW_WORDS+last,value);--last;}
  if(first<=last){select_planes(planes,0);for(int row=y;row<y+h;++row)selected_fill((unsigned)row*ROW_WORDS+first,last-first+1,value);}
 }
}
int fxg_open(volatile uint16_t *target)
{
 normal_access();if(vram||!target)return -1;
 for(unsigned phase=0;phase<16;++phase)for(unsigned code=0;code<256;++code)phase_lut[phase][code]=(uint32_t)code<<(24U-phase);
 /* Bind without touching display contents. The platform must save the
  * existing text planes before CRT mode setup and the first full-scene paint. */
 vram=target;cx=cy=0;cw=FXG_WIDTH;ch=FXG_HEIGHT;
 normal_access();return 0;
}
void fxg_close(void){normal_access();vram=0;}
void fxg_clip(int x,int y,int w,int h)
{
 normal_access();if(!bounds(&x,&y,&w,&h)){cx=cy=cw=ch=0;return;}cx=x;cy=y;cw=w;ch=h;
}
void fxg_fill(int x,int y,int w,int h,unsigned color)
{
 normal_access();if(!clipped(&x,&y,&w,&h))return;
 fill_group(color&15U,x,y,w,h,65535U);fill_group((~color)&15U,x,y,w,h,0);normal_access();
}
#define ROWS16(OP) OP(0);OP(1);OP(2);OP(3);OP(4);OP(5);OP(6);OP(7);OP(8);OP(9);OP(10);OP(11);OP(12);OP(13);OP(14);OP(15)
#if defined(__m68k__)
#define GLYPH_COPY(n) out[(n)*ROW_WORDS]=patterns[n]
#define GLYPH_INVERT(n) out[(n)*ROW_WORDS]=(uint16_t)~patterns[n]
#define GLYPH_CONSTANT(n) out[(n)*ROW_WORDS]=constant
#else
#define GLYPH_COPY(n) selected_word(offset+(n)*ROW_WORDS,patterns[n])
#define GLYPH_INVERT(n) selected_word(offset+(n)*ROW_WORDS,(uint16_t)~patterns[n])
#define GLYPH_CONSTANT(n) selected_word(offset+(n)*ROW_WORDS,constant)
#endif
static void glyph_column(unsigned planes,unsigned keep,unsigned offset,const uint16_t *patterns,unsigned height,unsigned mode)
{
 if(!planes)return;
 uint16_t constant=mode==2?65535U:0U;
 select_planes(planes,keep);
#if defined(__m68k__)
 volatile uint16_t *out=vram+offset;
#endif
 if(height==16){
  if(mode==0){ROWS16(GLYPH_COPY);}else if(mode==1){ROWS16(GLYPH_INVERT);}else{ROWS16(GLYPH_CONSTANT);}
 }else if(mode==0){for(unsigned row=0;row<height;++row){GLYPH_COPY(row);}}
 else if(mode==1){for(unsigned row=0;row<height;++row){GLYPH_INVERT(row);}}
 else{for(unsigned row=0;row<height;++row){GLYPH_CONSTANT(row);}}
}
#undef ROWS16
#undef GLYPH_COPY
#undef GLYPH_INVERT
#undef GLYPH_CONSTANT
void fxg_bitmap(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg)
{
 int left=x,top=y,w=(int)width,h=(int)height;uint16_t first_pattern[16],second_pattern[16];
 normal_access();if(!bits||width>16||height>16||!clipped(&x,&y,&w,&h))return;
 unsigned first=(unsigned)x/16,last=(unsigned)(x+w-1)/16,phase=(unsigned)x&15U,skip=(unsigned)(x-left);
 unsigned lmask=65535U>>phase,rmask=(65535U<<(15U-((unsigned)(x+w-1)&15U)))&65535U;
 unsigned bytes=(width+7U)/8U;
 for(int row=0;row<h;++row){
  const unsigned char *in=bits+(unsigned)(y-top+row)*bytes;
  uint16_t raw=(uint16_t)((unsigned)in[0]<<8);if(bytes==2)raw|=in[1];raw=(uint16_t)(raw<<skip);
  uint32_t pattern=phase_lut[phase][raw>>8]|(phase_lut[phase][raw&255U]>>8);
  first_pattern[row]=(uint16_t)(pattern>>16);second_pattern[row]=(uint16_t)pattern;
 }
 unsigned groups[4]={fg&~bg&15U,~fg&bg&15U,fg&bg&15U,~(fg|bg)&15U};
 for(unsigned mode=0;mode<4;++mode){
  if(first==last)glyph_column(groups[mode],~(lmask&rmask),(unsigned)y*ROW_WORDS+first,first_pattern,(unsigned)h,mode);
  else{
   glyph_column(groups[mode],~lmask,(unsigned)y*ROW_WORDS+first,first_pattern,(unsigned)h,mode);
   glyph_column(groups[mode],~rmask,(unsigned)y*ROW_WORDS+last,second_pattern,(unsigned)h,mode);
  }
 }
 normal_access();
}
void fxg_present(void){normal_access();}
/* With SA/MEN disabled, all source/destination accesses address one plane.
 * Equal phases can move physical words directly. A snapshot is only needed
 * for different phases, so horizontal overlap cannot consume modified bits. */
static void normal_move(volatile uint16_t *out,const volatile uint16_t *in,unsigned words)
{
 if((uintptr_t)out>(uintptr_t)in&&(uintptr_t)out-(uintptr_t)in<words*2U){
  out+=words;in+=words;
#if defined(__m68k__)
  while(words>=16){
   __asm__ volatile("move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                    "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                    "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)\n\t"
                    "move.l -(%1),-(%0)\n\tmove.l -(%1),-(%0)"
                    :"+&a"(out),"+&a"(in)::"cc","memory");words-=16;
  }
  while(words>=2){__asm__ volatile("move.l -(%1),-(%0)":"+&a"(out),"+&a"(in)::"cc","memory");words-=2;}
#endif
  while(words--)*--out=*--in;
 }else{
#if defined(__m68k__)
  while(words>=16){
   __asm__ volatile("move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                    "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                    "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                    "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+"
                    :"+&a"(out),"+&a"(in)::"cc","memory");words-=16;
  }
  while(words>=2){__asm__ volatile("move.l (%1)+,(%0)+":"+&a"(out),"+&a"(in)::"cc","memory");words-=2;}
#endif
  while(words--)*out++=*in++;
 }
}
static void normal_download(uint16_t *out,const volatile uint16_t *in,unsigned words)
{
#if defined(__m68k__)
 while(words>=8){
  __asm__ volatile("move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+\n\t"
                   "move.l (%1)+,(%0)+\n\tmove.l (%1)+,(%0)+"
                   :"+&a"(out),"+&a"(in)::"cc","memory");words-=8;
 }
#endif
 while(words--)*out++=*in++;
}
static unsigned shifted_word(const uint16_t *source,int bit)
{
 if(bit<0)return source[0]>>(unsigned)-bit;
 unsigned at=(unsigned)bit/16,shift=(unsigned)bit&15U;
 if(!shift)return source[at];
 return ((unsigned)source[at]<<shift)|(source[at+1]>>(16U-shift));
}
static void copy_row(unsigned plane,int sx,int sy,int w,int dx,int dy)
{
 unsigned first_source=(unsigned)sx/16,source_phase=(unsigned)sx&15U;
 const volatile uint16_t *in=vram+plane*PLANE_WORDS+(unsigned)sy*ROW_WORDS+first_source;
 unsigned first=(unsigned)dx/16,last=(unsigned)(dx+w-1)/16,phase=(unsigned)dx&15U;
 unsigned left=65535U>>phase,right=(65535U<<(15U-((unsigned)(dx+w-1)&15U)))&65535U;
 volatile uint16_t *out=vram+plane*PLANE_WORDS+(unsigned)dy*ROW_WORDS+first;
 unsigned words=last-first+1;
 if(source_phase==phase){
  if(first==last){unsigned mask=left&right,value=*in;*out=(uint16_t)((*out&~mask)|(value&mask));return;}
  unsigned skip=left!=65535U?1U:0U,tail=right!=65535U?1U:0U;
  if(sy==dy&&dx>sx&&dx<sx+w){
   if(tail){unsigned n=words-1,value=in[n];out[n]=(uint16_t)((out[n]&~right)|(value&right));}
   normal_move(out+skip,in+skip,words-skip-tail);
   if(skip){unsigned value=*in;*out=(uint16_t)((*out&~left)|(value&left));}
  }else{
   if(skip){unsigned value=*in;*out=(uint16_t)((*out&~left)|(value&left));}
   normal_move(out+skip,in+skip,words-skip-tail);
   if(tail){unsigned n=words-1,value=in[n];out[n]=(uint16_t)((out[n]&~right)|(value&right));}
  }
 }else{
  uint16_t saved[VISIBLE_WORDS+2] __attribute__((aligned(4)));
  unsigned source_words=(source_phase+(unsigned)w+15U)/16U;
  normal_download(saved,in,source_words);saved[source_words]=saved[source_words+1]=0;
  int bit=(int)source_phase-(int)phase;
  if(first==last){unsigned mask=left&right,value=shifted_word(saved,bit);*out=(uint16_t)((*out&~mask)|(value&mask));return;}
  if(left!=65535U){unsigned value=shifted_word(saved,bit);*out=(uint16_t)((*out&~left)|(value&left));++out;bit+=16;--words;}
  if(right!=65535U)--words;
  const uint16_t *source=saved+(unsigned)bit/16;
  unsigned shift=(unsigned)bit&15U,back=16U-shift;
  /* Two output words share one source long and one carry word. Using a WORD
   * right shift avoids the 17..31-bit long shifts of a naive long bitblit. */
#if defined(__m68k__)
#define SHIFT_PAIR "move.l (%1)+,%2\n\tmove.w (%1),%3\n\t" \
                   "lsl.l %4,%2\n\tlsr.w %5,%3\n\tor.w %3,%2\n\tmove.l %2,(%0)+\n\t"
  while(words>=8){
   uint32_t value;uint16_t carry;
   __asm__ volatile(SHIFT_PAIR SHIFT_PAIR SHIFT_PAIR SHIFT_PAIR
                    :"+&a"(out),"+&a"(source),"=&d"(value),"=&d"(carry)
                    :"d"(shift),"d"(back):"cc","memory");words-=8;
  }
#undef SHIFT_PAIR
#endif
  while(words>=2){
#if defined(__m68k__)
   uint32_t value;uint16_t carry;
   __asm__ volatile("move.l (%1)+,%2\n\tmove.w (%1),%3\n\t"
                    "lsl.l %4,%2\n\tlsr.w %5,%3\n\tor.w %3,%2\n\tmove.l %2,(%0)+"
                    :"+&a"(out),"+&a"(source),"=&d"(value),"=&d"(carry)
                    :"d"(shift),"d"(back):"cc","memory");
#else
   uint32_t value=(((uint32_t)source[0]<<16)|source[1])<<shift;
   value|=source[2]>>back;*out++=(uint16_t)(value>>16);*out++=(uint16_t)value;source+=2;
#endif
   words-=2;
  }
  if(words){*out++=(uint16_t)(((unsigned)source[0]<<shift)|(source[1]>>back));++source;}
  if(right!=65535U){unsigned value=((unsigned)source[0]<<shift)|(source[1]>>back);*out=(uint16_t)((*out&~right)|(value&right));}
 }
}
int fxg_copy(int sx,int sy,int w,int h,int dx,int dy)
{
 int first,last,step;normal_access();
 if(!vram||!inside(sx,sy,w,h)||!inside(dx,dy,w,h)||(sx==dx&&sy==dy))return 0;
 if(dx<cx||dy<cy||w>cx+cw-dx||h>cy+ch-dy)return 0;
 if(dy>sy){first=h-1;last=-1;step=-1;}else{first=0;last=h;step=1;}
 for(unsigned plane=0;plane<PLANES;++plane)for(int row=first;row!=last;row+=step)copy_row(plane,sx,sy+row,w,dx,dy+row);
 normal_access();return 1;
}
int fxg_scroll(int x,int y,int w,int h,int dy)
{
 normal_access();if(!vram||!inside(x,y,w,h)||!dy||dy<=-h||dy>=h||x<cx||y<cy||w>cx+cw-x||h>cy+ch-y)return 0;
 if(dy<0)return fxg_copy(x,y-dy,w,h+dy,x,y);
 return fxg_copy(x,y,w,h-dy,x,y+dy);
}
static void xor_line(unsigned plane,unsigned y,unsigned x,unsigned w)
{
 unsigned first=x/16,last=(x+w-1)/16,left=65535U>>(x&15U),right=(65535U<<(15U-((x+w-1)&15U)))&65535U;
 volatile uint16_t *out=vram+plane*PLANE_WORDS+y*ROW_WORDS+first;
 if(first==last){*out^=(uint16_t)(left&right);return;}
 *out++^=(uint16_t)left;
 for(unsigned word=first+1;word<last;++word)*out++^=65535U;
 *out^=(uint16_t)right;
}
int fxg_outline(int x,int y,int w,int h)
{
 normal_access();if(!vram||!inside(x,y,w,h))return 0;
 for(unsigned plane=0;plane<PLANES;++plane){
  xor_line(plane,(unsigned)y,(unsigned)x,(unsigned)w);
  if(h>1)xor_line(plane,(unsigned)(y+h-1),(unsigned)x,(unsigned)w);
  for(int row=y+1;row<y+h-1;++row){
   volatile uint16_t *line=vram+plane*PLANE_WORDS+(unsigned)row*ROW_WORDS;
   line[(unsigned)x/16]^=(uint16_t)(32768U>>((unsigned)x&15U));
   if(w>1)line[(unsigned)(x+w-1)/16]^=(uint16_t)(32768U>>((unsigned)(x+w-1)&15U));
  }
 }
 normal_access();return 1;
}
