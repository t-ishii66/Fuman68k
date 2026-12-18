/* SPDX-License-Identifier: MIT
 * Single-owner bounded window model. No graphics, kernel or IPC operations. */
#ifndef FX_WINDOW_H
#define FX_WINDOW_H
#include <stdint.h>
#define FXW_MAX_WINDOWS 8U
#define FXW_TITLE_BYTES 32U
#define FXW_MAX_EXTENT 32767
#define FXW_OK 0
#define FXW_INVALID (-1)
typedef uint32_t fxw_handle;
struct fxw_rect { int32_t x,y,w,h; };
struct fxw_window {
 struct fxw_rect rect;
 uint32_t client;
 char title[FXW_TITLE_BYTES];
 uint16_t generation;
 uint8_t active,minimized,retired;
};
struct fxw_manager {
 struct fxw_window windows[FXW_MAX_WINDOWS];
 uint8_t z[FXW_MAX_WINDOWS],count;
 int32_t width,height;
 fxw_handle focus;
 struct fxw_rect damage;
};
/* Positive extents only. Coordinates and extents are clipped to the screen. */
int fxw_initialize(struct fxw_manager *,int32_t width,int32_t height);
int fxw_clip(const struct fxw_manager *,struct fxw_rect *);
fxw_handle fxw_open(struct fxw_manager *,struct fxw_rect,const char *title,uint32_t client);
const struct fxw_window *fxw_view(const struct fxw_manager *,fxw_handle);
int fxw_close(struct fxw_manager *,fxw_handle);
/* Focus raises a visible window. A minimized window must first be restored. */
int fxw_focus(struct fxw_manager *,fxw_handle);
int fxw_move(struct fxw_manager *,fxw_handle,int32_t x,int32_t y);
int fxw_minimize(struct fxw_manager *,fxw_handle);
int fxw_restore(struct fxw_manager *,fxw_handle);
int fxw_title(struct fxw_manager *,fxw_handle,const char *);
fxw_handle fxw_hit(const struct fxw_manager *,int32_t x,int32_t y);
/* 1 returns and acknowledges screen-clipped union; 0 means clean. */
int fxw_take_damage(struct fxw_manager *,struct fxw_rect *);
/* Return visible handles bottom-to-top, at most capacity, without changing z. */
unsigned fxw_order(const struct fxw_manager *,fxw_handle *,unsigned capacity);
#endif
