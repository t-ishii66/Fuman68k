/* SPDX-License-Identifier: MIT */
#ifndef FX_CLIPBOARD_H
#define FX_CLIPBOARD_H
#include "terminal.h"
#define FXCLIP_BYTES (FX_MAX_COLS*FX_MAX_ROWS*2+FX_MAX_ROWS)
struct fxclip { unsigned length; unsigned char bytes[FXCLIP_BYTES]; };
/* Inclusive screen-cell endpoints, in reading order or reversed. The old
 * clipboard survives invalid arguments. CR separates selected terminal rows. */
int fxclip_copy(struct fxclip *,const struct fx_terminal *,unsigned,unsigned,unsigned,unsigned);
#endif
