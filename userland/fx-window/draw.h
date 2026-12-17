/* SPDX-License-Identifier: MIT */
#ifndef FX_DRAW_H
#define FX_DRAW_H
#include "terminal.h"
#include "window.h"
#include "layout.h"
#define FXD_STATUS_CELLS (FXL_SCREEN_WIDTH/FXL_CELL_WIDTH)
struct fxd_display {
 struct fxw_rect damage;
 char status[FXD_STATUS_CELLS*2+1];
 unsigned calls;
 unsigned char valid;
};
void fxd_initialize(struct fxd_display *);
void fxd_invalidate(struct fxd_display *);
/* All damage coordinates are screen pixels. Rectangles are screen-clipped. */
void fxd_damage(struct fxd_display *,const struct fxw_rect *);
void fxd_terminal_damage(struct fxd_display *,const struct fxw_manager *,fx_handle,const struct fx_damage *);
/* Copies bounded Shift-JIS; changes invalidate only the 20-pixel status bar.
 * mode=-1 hides the IME indicator, 0=off, 1=on. */
void fxd_status(struct fxd_display *,const char *status,const unsigned char *preedit,int mode);
/* Repaint only damage in z order. Does not acknowledge model damage.
 * Returns the number of intersecting fill/glyph primitives; clean means zero. */
unsigned fxd_render(struct fxd_display *,const struct fxw_manager *,const struct fx_system *);
#endif
