/* SPDX-License-Identifier: MIT */
#ifndef FX_GRAPHICS_H
#define FX_GRAPHICS_H
#include <stdint.h>
#define FXG_WIDTH 512
#define FXG_HEIGHT 512
/* Own packed 4-bit shadow; target is the documented 16-color GVRAM page. */
int fxg_open(volatile uint16_t *target);
void fxg_close(void);
void fxg_clip(int x,int y,int width,int height);
void fxg_fill(int x,int y,int width,int height,unsigned color);
/* Row-major MSB-first bits. Whole 8/16-pixel glyphs use packed expansion;
 * partially clipped glyphs retain exact pixel semantics. */
void fxg_bitmap(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg);
/* Shift a fully visible/current-clip-contained rectangle, committing directly
 * to shadow AND GVRAM. Caller owns this plane/source rectangle and hides the
 * mouse; applications writing GVRAM outside this backend are unsupported.
 * Pending dirty pixels are presented first to synchronize source VRAM/shadow.
 * dy<0 scrolls up, dy>0 down. Exposed rows remain unchanged for caller repaint;
 * retained destinations are already presented, not marked dirty again.
 * 1 copied, 0 invalid/no-op (does not flush pending changes on rejection). */
int fxg_scroll(int x,int y,int width,int height,int dy);
/* Copy a fully screen-contained source rectangle to a fully screen/clip-
 * contained destination. Overlap and different packed-nibble phases are safe.
 * Caller owns the visible source plane, has erased overlays and hides mouse.
 * Pending pixels are presented first; both shadow and GVRAM are committed,
 * with no retained dirty span. 0 invalid/same-coordinate (no flush), 1 copied. */
int fxg_copy(int sx,int sy,int width,int height,int dx,int dy);
/* Toggle a temporary one-pixel outer frame directly in GVRAM (low4bits XOR15).
 * Shadow and current clipping are unchanged; valid rectangles must fit wholly
 * in the screen. Pending normal pixels are presented before a valid toggle.
 * Caller hides the mouse and toggles the frame off before normal drawing.
 * 1 toggled, 0 rejected without flushing pending updates. */
int fxg_outline(int x,int y,int width,int height);
/* Transfer only the dirty half-open span of each row; clean rows untouched. */
void fxg_present(void);
#endif
