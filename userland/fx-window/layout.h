/* SPDX-License-Identifier: MIT
 * Pixel geometry shared by renderer and input. Rectangles are half-open.
 * No hardware calls, allocation, 64-bit arithmetic or mutable global state. */
#ifndef FX_LAYOUT_H
#define FX_LAYOUT_H
#include "window.h"
#include "display.h"
#define FXL_SCREEN_WIDTH FX_SCREEN_WIDTH
#define FXL_SCREEN_HEIGHT FX_SCREEN_HEIGHT
#define FXL_BORDER 2
#define FXL_TITLE_HEIGHT 20
#define FXL_BUTTON 16
#define FXL_STATUS_HEIGHT 20
#define FXL_CELL_WIDTH 8
#define FXL_CELL_HEIGHT 16
#define FXL_TERMINAL_COLS 60
#define FXL_TERMINAL_ROWS 24
#define FXL_TERMINAL_WIDTH (FXL_TERMINAL_COLS*FXL_CELL_WIDTH+2*FXL_BORDER)
#define FXL_TERMINAL_HEIGHT (FXL_TERMINAL_ROWS*FXL_CELL_HEIGHT+FXL_TITLE_HEIGHT+2*FXL_BORDER)
enum fxl_hit { FXL_NONE,FXL_CLIENT,FXL_TITLE,FXL_MINIMIZE,FXL_CLOSE,FXL_BORDER_HIT };
struct fxl_parts { struct fxw_rect outer,title,client,minimize,close; };
/* Bounds keep every endpoint representable on a 32-bit 68000. Off-screen
 * geometry is accepted in this bounded range; rendering must still clip it. */
static inline int fxl_valid(struct fxw_rect r)
{
 return r.x>=-FXW_MAX_EXTENT&&r.x<=FXW_MAX_EXTENT&&
  r.y>=-FXW_MAX_EXTENT&&r.y<=FXW_MAX_EXTENT&&
  r.w>0&&r.w<=FXW_MAX_EXTENT&&r.h>0&&r.h<=FXW_MAX_EXTENT;
}
static inline int fxl_contains(struct fxw_rect r,int32_t x,int32_t y)
{
 return r.x>=-65534&&r.x<=65534&&r.y>=-65534&&r.y<=65534&&
  r.w>0&&r.w<=FXW_MAX_EXTENT&&r.h>0&&r.h<=FXW_MAX_EXTENT&&
  x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;
}
/* Minimum width44 accommodates both buttons plus their margins. */
static inline int fxl_layout(struct fxw_rect outer,struct fxl_parts *out)
{
 struct fxl_parts p;
 if(!out)return 0;
 p.outer=p.title=p.client=p.minimize=p.close=(struct fxw_rect){0,0,0,0};
 if(!fxl_valid(outer)||outer.w<44||outer.h<=24){*out=p;return 0;}
 p.outer=outer;
 p.title=(struct fxw_rect){outer.x+2,outer.y+2,outer.w-4,20};
 p.client=(struct fxw_rect){outer.x+2,outer.y+22,outer.w-4,outer.h-24};
 p.close=(struct fxw_rect){outer.x+outer.w-20,outer.y+4,16,16};
 p.minimize=(struct fxw_rect){p.close.x-18,outer.y+4,16,16};
 *out=p;return 1;
}
static inline enum fxl_hit fxl_hit(struct fxw_rect outer,int32_t x,int32_t y)
{
 struct fxl_parts p;
 if(!fxl_layout(outer,&p)||!fxl_contains(p.outer,x,y))return FXL_NONE;
 if(fxl_contains(p.close,x,y))return FXL_CLOSE;
 if(fxl_contains(p.minimize,x,y))return FXL_MINIMIZE;
 if(fxl_contains(p.client,x,y))return FXL_CLIENT;
 if(fxl_contains(p.title,x,y))return FXL_TITLE;
 return FXL_BORDER_HIT;
}
static inline struct fxw_rect fxl_icon(void)
{return (struct fxw_rect){16,32,48,48};}
static inline struct fxw_rect fxl_files_icon(void)
{return (struct fxw_rect){104,32,48,48};}
static inline struct fxw_rect fxl_status(void)
{return (struct fxw_rect){0,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT,FXL_SCREEN_WIDTH,FXL_STATUS_HEIGHT};}
#endif
