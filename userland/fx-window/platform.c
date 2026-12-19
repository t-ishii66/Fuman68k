/* SPDX-License-Identifier: MIT
 * Physical display and IOCS input access for the FX owner task group. */
#include "platform.h"
#include "grayscale.h"
#include "graphics.h"
#include <stdlib.h>
#include <string.h>
#include <x68k/iocs.h>
/* The console entry profile is 768x512 even for the legacy 512-wide GUI. */
struct fxp_bitmap { unsigned short width,height; unsigned char data[768*512/8]; };
#if FX_TVRAM
#define FXP_SAVE_PLANES 4U
#define FXP_VIDEO_BASE 0xe00000UL
#else
#define FXP_SAVE_PLANES 2U
#define FXP_VIDEO_BASE 0xc00000UL
#endif
static unsigned char ascii_bits[256][16],ascii_valid[256];
struct cached_glyph { unsigned code;unsigned char bits[32]; };
static struct cached_glyph wide_cache[32];
static unsigned wide_next;
static int drawing_mouse;
#ifdef FX_PROFILE
volatile uint16_t fxp_probe;
volatile uint32_t fxp_counts[5];
#endif
static int mouse_visible(void)
{
 int16_t state;FXP_MARK(5);state=(int16_t)_iocs_ms_stat();FXP_MARK(1005);
 return state!=0;
}
static void mouse_hide(void)
{FXP_MARK(6);_iocs_ms_curof();FXP_MARK(1006);}
static void mouse_show(void)
{FXP_MARK(7);_iocs_ms_curon();FXP_MARK(1007);}
static uint32_t mouse_position(void)
{uint32_t p;FXP_MARK(3);p=(uint32_t)_iocs_ms_curgt();FXP_MARK(1003);return p;}
/* B_CONSOL's D1 return is an offset X/8+Y*128, not packed X/Y.
 * The SDK returns D2 only, so query both documented registers directly. */
static void console_bounds(struct fxp_platform *p)
{
 register uint32_t call __asm__("d0")=0x2e;
 register uint32_t origin __asm__("d1")=UINT32_MAX;
 register uint32_t size __asm__("d2")=UINT32_MAX;
 __asm__ volatile("trap #15":"+d"(call),"+d"(origin),"+d"(size)::"a0","a1","cc","memory");
 p->console_origin=origin;p->console_size=size;
}
int fxp_open(struct fxp_platform *p)
{
 int mode;unsigned i;struct fxp_bitmap *bitmap;
 if(!p)return -1;
 memset(p,0,sizeof(*p));mode=_iocs_crtmod(-1);
 if(mode!=16&&mode!=20&&mode!=24)return -1;
 bitmap=malloc(FXP_SAVE_PLANES*sizeof(*bitmap));if(!bitmap)return -1;
 if(fxg_open((volatile uint16_t *)FXP_VIDEO_BASE)<0){free(bitmap);return -1;}
 p->saved_mode=mode;p->saved_text=bitmap;
 p->saved_cursor=(uint32_t)_iocs_b_locate(-1,-1);
 p->saved_color=(unsigned)(uint8_t)_iocs_b_color(-1)&15U;
 p->mouse_visible=mouse_visible();p->saved_mouse=mouse_position();mouse_hide();
 _iocs_b_curoff();console_bounds(p);
 for(i=0;i<16;++i){
#if !FX_TVRAM
  p->graph_palette[i]=_iocs_gpalet((int)i,-1);
#endif
  p->text_palette[i]=_iocs_tpalet2((int)i,-1);
 }
 for(i=0;i<FXP_SAVE_PLANES;++i){
  bitmap[i].width=768;bitmap[i].height=512;_iocs_tcolor(1U<<i);
  FXP_MARK(9);_iocs_textget(0,0,(struct iocs_fntbuf *)(bitmap+i));FXP_MARK(1009);
 }
 _iocs_tcolor(0);
#if FX_TVRAM
 /* Ordinary CRTMOD16 initializes text/palette and hides graphics/sprites.
  * VPAGE selects only graphics pages, not text planes. Do not re-enable
  * graphics or clear GVRAM in this backend. */
 _iocs_crtmod(16);_iocs_b_curoff();
#else
 _iocs_crtmod(4);_iocs_g_clr_on();_iocs_b_curoff();
 /* Mode4 has four 16-color pages: show only our C00000 page at origin. */
 (void)_iocs_apage(0);(void)_iocs_home(0,0,0);(void)_iocs_vpage(1);
 for(i=0;i<16;++i)(void)_iocs_gpalet((int)i,fxgray_palette(i));
#endif
 _iocs_ms_init();_iocs_ms_limit(0,0,FXP_WIDTH-1,FXP_HEIGHT-1);
 _iocs_ms_curst(FXP_WIDTH/2,FXP_HEIGHT/2);
#if FX_TVRAM
 for(i=0;i<16;++i)(void)_iocs_tpalet2((int)i,fxgray_palette(i));
#endif
 memset(ascii_valid,0,sizeof ascii_valid);memset(wide_cache,0,sizeof wide_cache);wide_next=0;
 p->opened=1;mouse_show();return 0;
}
void fxp_close(struct fxp_platform *p)
{
 unsigned i;struct fxp_bitmap *bitmap;
 if(!p||!p->opened)return;
 bitmap=p->saved_text;mouse_hide();_iocs_crtmod(p->saved_mode);_iocs_b_curoff();
#if !FX_TVRAM
 for(i=0;i<16;++i){(void)_iocs_gpalet((int)i,p->graph_palette[i]);(void)_iocs_tpalet2((int)i,p->text_palette[i]);}
#endif
 for(i=0;i<FXP_SAVE_PLANES;++i){_iocs_tcolor(1U<<i);
  FXP_MARK(10);_iocs_textput(0,0,(const struct iocs_fntbuf *)(bitmap+i));FXP_MARK(1010);
 }
 _iocs_tcolor(0);
 (void)_iocs_b_consol((int)((p->console_origin&127U)*8U),(int)(p->console_origin>>7),
     (int)(p->console_size>>16),(int)(p->console_size&65535U));
 (void)_iocs_b_color((int)p->saved_color);
 (void)_iocs_b_locate((int)(p->saved_cursor>>16),(int)(p->saved_cursor&65535U));
 _iocs_ms_init();_iocs_ms_limit(0,0,767,511);
 _iocs_ms_curst((int)(p->saved_mouse>>16),(int)(p->saved_mouse&65535U));
#if FX_TVRAM
 /* Restore all 16 independently after input initialization as well. */
 for(i=0;i<16;++i)(void)_iocs_tpalet2((int)i,p->text_palette[i]);
#endif
 if(p->mouse_visible)mouse_show();
 _iocs_b_curon();fxg_close();free(bitmap);memset(p,0,sizeof(*p));
}
int fxp_key(void)
{
 int status,key;
 FXP_MARK(1);status=_iocs_b_keysns();FXP_MARK(1001);
 if(!status)return -1;
 FXP_MARK(2);key=_iocs_b_keyinp();FXP_MARK(1002);
 return key&65535;
}
void fxp_mouse(struct fxp_mouse *m)
{
 uint32_t position=mouse_position();
 if(!m) return;
 m->x=(int)((position>>16)&65535U);
 m->y=(int)(position&65535U);
 if(m->x>=FXP_WIDTH)m->x=FXP_WIDTH-1;
 if(m->y>=FXP_HEIGHT)m->y=FXP_HEIGHT-1;
 FXP_MARK(4);m->buttons=(uint16_t)_iocs_ms_getdt();FXP_MARK(1004);
}
void fxp_clip(int x,int y,int w,int h){fxg_clip(x,y,w,h);}
void fxp_fill(int x,int y,int w,int h,unsigned color){fxg_fill(x,y,w,h,color);}
void fxp_present(void){fxg_present();}
int fxp_scroll(int x,int y,int width,int height,int dy)
{return fxg_scroll(x,y,width,height,dy);}
int fxp_copy(int sx,int sy,int width,int height,int dx,int dy)
{return fxg_copy(sx,sy,width,height,dx,dy);}
int fxp_outline(int x,int y,int width,int height)
{return fxg_outline(x,y,width,height);}
void fxp_glyph(int x,int y,uint16_t glyph,unsigned fg,unsigned bg,int wide)
{
 struct iocs_fntbuf font;const unsigned char *bits;unsigned i,slot;
 if(!wide&&glyph==32U){fxg_fill(x,y,8,16,bg);return;}
 if(!wide){
  unsigned c=glyph&255U;
  if(!ascii_valid[c]){
   memset(&font,0,sizeof font);(void)_iocs_fntget(8,(int)c,&font);
   if(font.xl!=8||font.yl!=16){fxg_fill(x,y,8,16,bg);return;}
   memcpy(ascii_bits[c],font.buffer,16);ascii_valid[c]=1;
  }
  bits=ascii_bits[c];
 }else{
  for(i=0;i<32;++i)if(wide_cache[i].code==glyph)break;
  if(i==32){
   memset(&font,0,sizeof font);(void)_iocs_fntget(8,(int)glyph,&font);
   if(font.xl!=16||font.yl!=16){fxg_fill(x,y,16,16,bg);return;}
   slot=wide_next++&31U;wide_cache[slot].code=glyph;
   memcpy(wide_cache[slot].bits,font.buffer,32);i=slot;
  }
  bits=wide_cache[i].bits;
 }
 /* ANSI normal white remains readable against a black terminal. */
 if(fg==7U&&bg==0U)fg=15U;
 fxg_bitmap(x,y,bits,wide?16U:8U,16,fg,bg);
}
void fxp_glyph_pair(int x,int y,unsigned first,unsigned second,unsigned fg,unsigned bg)
{
 unsigned char bits[32];
 if(first>255||second>255||!ascii_valid[first]||!ascii_valid[second]){
  fxp_glyph(x,y,(uint16_t)first,fg,bg,0);
  fxp_glyph(x+8,y,(uint16_t)second,fg,bg,0);return;
 }
 for(unsigned row=0;row<16;++row){bits[row*2]=ascii_bits[first][row];bits[row*2+1]=ascii_bits[second][row];}
 if(fg==7U&&bg==0U)fg=15U;
 fxg_bitmap(x,y,bits,16,16,fg,bg);
}
void fxp_putrun(unsigned x,unsigned y,unsigned width,unsigned attr,const char *text)
{
 unsigned i=0,fg=attr&3U,bg=0;
 if(attr&8U){bg=fg;fg=0;}
 if(!text||x>=FXP_COLS||y>=FXP_ROWS)return;
 if(width>FXP_COLS-x)width=FXP_COLS-x;
 while(i<width&&*text){
  unsigned c=(unsigned char)*text++,wide=(c>=0x81U&&c<=0x9fU)||(c>=0xe0U&&c<=0xfcU);
  if(wide){if(!*text||i+2>width)break;c=(c<<8)|(unsigned char)*text++;}
  fxp_glyph((int)(x+i)*8,(int)y*16,(uint16_t)c,fg,bg,(int)wide);i+=wide?2U:1U;
 }
}
void fxp_begin_draw(void)
{
 drawing_mouse=mouse_visible();
 if(drawing_mouse) mouse_hide();
}
void fxp_end_draw(void)
{
 fxg_present();
 if(drawing_mouse) mouse_show();
 drawing_mouse=0;
}
