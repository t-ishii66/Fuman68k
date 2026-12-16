/* SPDX-License-Identifier: MIT */
#ifndef FX_DRAW_H
#define FX_DRAW_H
#include "platform.h"
#include "terminal.h"
#include "window.h"
struct fxd_cell { uint16_t glyph; uint8_t attr,wide; };
struct fxd_display {
 struct fxd_cell previous[FXP_COLS*FXP_ROWS];
 struct fxd_cell next[FXP_COLS*FXP_ROWS];
 uint8_t valid;
};
void fxd_initialize(struct fxd_display *);
void fxd_invalidate(struct fxd_display *);
/* Recompose bounded cell state, emitting only changed physical row runs.
 * Returns the number of IOCS runs. Does not acknowledge model damage. */
unsigned fxd_render(struct fxd_display *,const struct fxw_manager *,const struct fx_system *);
/* Compose exactly 96 cells, preserving complete SJIS pairs. mode -1 hides IME. */
void fxd_status_line(char out[FXP_COLS*2+1],const char *status,const unsigned char *preedit,int mode);
#endif
