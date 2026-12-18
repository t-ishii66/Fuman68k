/* SPDX-License-Identifier: MIT
 * Single-owner outline drag state; no graphics or hardware operations. */
#ifndef FX_DRAG_H
#define FX_DRAG_H
#include "window.h"
struct fxdrag_state {
 int active;
 fxw_handle window;
 struct fxw_rect preview;
 int32_t offset_x,offset_y;
};
/* Begin on the focused, visible window's title (excluding its buttons).
 * Every operation returns 1 on success, 0 for invalid/cancelled/inactive.
 * Motion changes only preview, never window geometry, focus or damage.
 * A stale/minimized window or changed focus cancels an active drag. */
int fxdrag_begin(struct fxdrag_state *,const struct fxw_manager *,fxw_handle,int32_t mouse_x,int32_t mouse_y);
int fxdrag_motion(struct fxdrag_state *,const struct fxw_manager *,int32_t mouse_x,int32_t mouse_y);
/* A valid commit calls fxw_move exactly once, even for an unchanged position.
 * Cancel/no active drag returns 0. Always clears active, retaining preview and
 * window so the caller can erase an outline without retaining another copy. */
int fxdrag_finish(struct fxdrag_state *,struct fxw_manager *,int commit);
#endif
