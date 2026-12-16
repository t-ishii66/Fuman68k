/* SPDX-License-Identifier: MIT
 * The single physical-display/input owner. All font rendering stays in IOCS. */
#include "platform.h"
#include <stdlib.h>
#include <string.h>
#include <x68k/iocs.h>
struct fxp_bitmap { unsigned short width,height; unsigned char data[FXP_COLS*8*FXP_ROWS*16/4]; };
static int drawing_mouse;
int fxp_open(struct fxp_platform *p)
{
 int mode;
 struct fxp_bitmap *bitmap;
 if(!p) return -1;
 memset(p,0,sizeof(*p));
 mode=_iocs_crtmod(-1);
 if(mode!=16 && mode!=20 && mode!=24) return -1;
 bitmap=malloc(sizeof(*bitmap));
 if(!bitmap) return -1;
 p->mouse_visible=_iocs_ms_stat()!=0;
 p->saved_mouse=(uint32_t)_iocs_ms_curgt();
 _iocs_ms_curof();
 _iocs_b_curoff();
 bitmap->width=FXP_COLS*8;
 bitmap->height=FXP_ROWS*16;
 _iocs_textget(0,0,(struct iocs_fntbuf *)bitmap);
 p->saved_text=bitmap;
 p->opened=1;
 _iocs_ms_curon();
 return 0;
}
void fxp_close(struct fxp_platform *p)
{
 if(!p || !p->opened) return;
 _iocs_ms_curof();
 _iocs_textput(0,0,(const struct iocs_fntbuf *)p->saved_text);
 _iocs_ms_curst((int)(p->saved_mouse>>16),(int)(p->saved_mouse&65535U));
 if(p->mouse_visible) _iocs_ms_curon();
 _iocs_b_curon();
 free(p->saved_text);
 memset(p,0,sizeof(*p));
}
int fxp_key(void)
{
 if(!_iocs_b_keysns()) return -1;
 return _iocs_b_keyinp()&65535;
}
void fxp_mouse(struct fxp_mouse *m)
{
 uint32_t position=(uint32_t)_iocs_ms_curgt();
 if(!m) return;
 m->x=(int)((position>>16)&65535U)/8;
 m->y=(int)(position&65535U)/16;
 if(m->x>=FXP_COLS) m->x=FXP_COLS-1;
 if(m->y>=FXP_ROWS) m->y=FXP_ROWS-1;
 m->buttons=(uint16_t)_iocs_ms_getdt();
}
void fxp_putrun(unsigned x,unsigned y,unsigned width,unsigned attr,const char *text)
{
 if(x>=FXP_COLS || y>=FXP_ROWS || !width || !text) return;
 if(width>FXP_COLS-x) width=FXP_COLS-x;
 _iocs_b_putmes((int)(attr&15U),(int)x,(int)y,(int)width-1,text);
}
void fxp_begin_draw(void)
{
 drawing_mouse=_iocs_ms_stat()!=0;
 if(drawing_mouse) _iocs_ms_curof();
}
void fxp_end_draw(void)
{
 if(drawing_mouse) _iocs_ms_curon();
 drawing_mouse=0;
}
