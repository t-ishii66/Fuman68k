/* SPDX-License-Identifier: MIT */
#ifndef FX_PLATFORM_H
#define FX_PLATFORM_H
#include <stdint.h>
#include "display.h"
#ifdef FX_PROFILE
extern volatile uint16_t fxp_probe;
extern volatile uint32_t fxp_counts[5];
#define FXP_MARK(id) (fxp_probe=(uint16_t)(id))
#define FXP_COUNT(n,amount) (fxp_counts[(n)]+=(uint32_t)(amount))
#else
#define FXP_MARK(id) ((void)0)
#define FXP_COUNT(n,amount) ((void)0)
#endif
#define FXP_WIDTH FX_SCREEN_WIDTH
#define FXP_HEIGHT FX_SCREEN_HEIGHT
#define FXP_COLS (FXP_WIDTH/FXP_CELL_WIDTH)
#define FXP_ROWS 32
#define FXP_CELL_WIDTH 8
#define FXP_CELL_HEIGHT 16
struct fxp_platform {
 void *saved_text;
 int saved_mode;
 uint32_t saved_cursor,console_origin,console_size;
 unsigned saved_color;
 int graph_palette[16],text_palette[16];
 uint32_t saved_mouse;
 int mouse_visible,opened;
};
struct fxp_mouse { int x,y; uint16_t buttons; };
/* Console entry profile: CRT modes16/20/24 with default mouse bounds. Restores
 * visible 768x512 text (all four planes with FX_TVRAM, otherwise planes0/1),
 * mode, palettes and mouse position/visibility. The TVRAM backend uses CRT16
 * text-only display without changing GVRAM or graphics palettes. This is not
 * restoration of arbitrary graphics environments or custom mouse patterns. */
int fxp_open(struct fxp_platform *);
void fxp_close(struct fxp_platform *);
/* Nonblocking raw IOCS key (scan code in high byte), -1 when no key. */
int fxp_key(void);
void fxp_mouse(struct fxp_mouse *);
/* IOCS button bits: left=0x8000, right=0x0080. */
#define FXP_MOUSE_LEFT 0x8000U
#define FXP_MOUSE_RIGHT 0x0080U
/* Text is a NUL-terminated Shift-JIS string, width is occupied cell count.
 * Attributes use IOCS colors 0..3, +4 emphasis, +8 reverse. */
void fxp_putrun(unsigned x,unsigned y,unsigned width,unsigned attr,const char *text);
void fxp_clip(int x,int y,int width,int height);
void fxp_fill(int x,int y,int width,int height,unsigned color);
void fxp_glyph(int x,int y,uint16_t glyph,unsigned fg,unsigned bg,int wide);
void fxp_glyph_pair(int x,int y,unsigned first,unsigned second,unsigned fg,unsigned bg);
void fxp_present(void);
/* Move the retained pixels of a fully clipped client vertically. The caller
 * redraws its exposed rows. Negative dy scrolls up; zero means fallback. */
int fxp_scroll(int x,int y,int width,int height,int dy);
/* Copy a visible source to a screen/current-clip-contained destination.
 * Caller owns source, erases overlays and brackets with begin/end_draw. */
int fxp_copy(int sx,int sy,int width,int height,int dx,int dy);
/* Temporary screen-contained drag frame. Caller brackets toggles with
 * begin/end_draw and erases before running the normal compositor. */
int fxp_outline(int x,int y,int width,int height);
void fxp_begin_draw(void);
void fxp_end_draw(void);
#endif
