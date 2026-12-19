/* SPDX-License-Identifier: MIT */
#ifndef FX_DRAW_H
#define FX_DRAW_H
#include "terminal.h"
#include "window.h"
#include "layout.h"
#define FXD_STATUS_CELLS (FXL_SCREEN_WIDTH/FXL_CELL_WIDTH)
#define FXD_DAMAGE_LIMIT 16U
struct fxd_display {
 struct fxw_rect damage[FXD_DAMAGE_LIMIT];
 unsigned damage_count;
 fx_handle browser_terminal;
 char status[FXD_STATUS_CELLS*2+1];
 unsigned calls;
 unsigned char valid,cache_valid,pending;
 fxw_handle cache_window,cache_focus;
 fx_handle cache_terminal;
 struct fxw_rect cache_client,pending_client,scroll_rect;
 struct fx_cell cache[FX_MAX_COLS*FX_MAX_ROWS];
 unsigned cache_cols,cache_rows,cache_x,cache_y,cache_cursor;
 int scroll_dy;
};
void fxd_initialize(struct fxd_display *);
void fxd_invalidate(struct fxd_display *);
void fxd_browser(struct fxd_display *,fx_handle);
void fxd_browser_window(struct fxd_display *,const struct fxw_manager *,fx_handle);
/* All damage coordinates are screen pixels. Up to 16 separate clipped regions;
 * overflow conservatively repaints the screen. Model/exposure damage is kept. */
void fxd_damage(struct fxd_display *,const struct fxw_rect *);
void fxd_terminal_damage(struct fxd_display *,const struct fxw_manager *,fx_handle,const struct fx_damage *);
/* Copies bounded Shift-JIS; changes invalidate only the 20-pixel status bar.
 * mode=-1 hides the IME indicator, 0=off, 1=on. */
void fxd_status(struct fxd_display *,const char *status,const unsigned char *preedit,int mode);
/* Move once with the ordinary FXW_OK/FXW_INVALID result. A clean, unchanged,
 * fully visible focused top window may reuse its rendered pixels. Otherwise
 * ordinary model damage is retained. Caller must erase temporary outlines
 * before calling, then collect model damage and render queued exposure damage.
 * The compositor is not run here. */
int fxd_move_window(struct fxd_display *,struct fxw_manager *,const struct fx_system *,fxw_handle,int32_t x,int32_t y);
/* Repaint only damage in z order. Does not acknowledge model damage.
 * Returns the number of intersecting fill/glyph primitives; clean means zero. */
unsigned fxd_render(struct fxd_display *,const struct fxw_manager *,const struct fx_system *);
#endif
