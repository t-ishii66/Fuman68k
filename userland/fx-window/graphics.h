/* SPDX-License-Identifier: MIT */
#ifndef FX_GRAPHICS_H
#define FX_GRAPHICS_H
#include <stdint.h>
#include "display.h"
#define FXG_WIDTH FX_SCREEN_WIDTH
#define FXG_HEIGHT FX_SCREEN_HEIGHT
/* Pixel-addressed 16-color display. Target is the GVRAM page or first TVRAM
 * plane according to display.h; storage and presentation are backend-specific. */
int fxg_open(volatile uint16_t *target);
void fxg_close(void);
void fxg_clip(int x,int y,int width,int height);
void fxg_fill(int x,int y,int width,int height,unsigned color);
/* Row-major MSB-first bits. Whole 8/16-pixel glyphs use word expansion;
 * partially clipped glyphs retain exact pixel semantics. */
void fxg_bitmap(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg);
/* Shift a fully visible/current-clip-contained rectangle, committing directly
 * to the display and any backend shadow. Caller owns the source rectangle
 * and hides the mouse; applications writing display memory are unsupported.
 * Pending dirty pixels are presented first to synchronize the source.
 * dy<0 scrolls up, dy>0 down. Exposed rows remain unchanged for caller repaint;
 * retained destinations are already presented, not marked dirty again.
 * 1 copied, 0 invalid/no-op (does not flush pending changes on rejection). */
int fxg_scroll(int x,int y,int width,int height,int dy);
/* Copy a fully screen-contained source rectangle to a fully screen/clip-
 * contained destination. Overlap and different pixel alignments are safe.
 * Caller owns the visible source plane, has erased overlays and hides mouse.
 * Pending pixels are presented first; display and any shadow are committed,
 * with no retained dirty span. 0 invalid/same-coordinate (no flush), 1 copied. */
int fxg_copy(int sx,int sy,int width,int height,int dx,int dy);
/* Toggle a temporary one-pixel outer frame directly on screen (color XOR15).
 * Shadow and current clipping are unchanged; valid rectangles must fit wholly
 * in the screen. Pending normal pixels are presented before a valid toggle.
 * Caller hides the mouse and toggles the frame off before normal drawing.
 * 1 toggled, 0 rejected without flushing pending updates. */
int fxg_outline(int x,int y,int width,int height);
/* Present pending updates; a direct backend has no queued transfer. */
void fxg_present(void);
#endif
