/* SPDX-License-Identifier: MIT
 * Single-owner terminal state; no kernel routing or physical display access. */
#ifndef FX_TERMINAL_H
#define FX_TERMINAL_H
#include <stdint.h>
#define FX_MAX_TERMINALS 4
#define FX_MAX_COLS 80
#define FX_MAX_ROWS 25
#define FX_INPUT_BYTES 256
#define FX_OK 0
#define FX_INVALID (-1)
#define FX_FULL (-2)
#define FX_WIDE_LEAD 1
#define FX_WIDE_TAIL 2
typedef uint32_t fx_handle;
struct fx_cell { uint16_t glyph; uint8_t color, wide; };
struct fx_damage { uint16_t x,y,w,h; };
struct fx_terminal {
 struct fx_cell cells[FX_MAX_COLS*FX_MAX_ROWS];
 uint8_t input[FX_INPUT_BYTES];
 uint16_t cols,rows,x,y,head,count;
 uint16_t params[4];
 uint8_t color,cursor,wrap,pending,escape,param_count,private_mode,bad;
 struct fx_damage damage;
};
struct fx_slot { uint16_t generation; uint8_t active,retired; struct fx_terminal terminal; };
struct fx_system { struct fx_slot slot[FX_MAX_TERMINALS]; fx_handle focus; };
void fx_initialize(struct fx_system *);
fx_handle fx_open(struct fx_system *,unsigned cols,unsigned rows);
int fx_close(struct fx_system *,fx_handle);
int fx_focus(struct fx_system *,fx_handle);
const struct fx_terminal *fx_view(const struct fx_system *,fx_handle);
int fx_write(struct fx_system *,fx_handle,const uint8_t *,unsigned length);
/* GUI-owned surfaces: no ANSI parsing or per-padding-character damage. */
/* Reset GUI stream/cursor state, preserving cells and queued input. */
int fx_surface_begin(struct fx_system *,fx_handle,unsigned color);
int fx_surface_clear(struct fx_system *,fx_handle,unsigned color);
int fx_surface_row(struct fx_system *,fx_handle,unsigned row,const uint8_t *,unsigned bytes,unsigned width,unsigned color);
/* Input is all-or-nothing. FX_FULL leaves the queue unchanged. */
int fx_input(struct fx_system *,fx_handle,const uint8_t *,unsigned length);
int fx_key(struct fx_system *,uint8_t);
int fx_read_input(struct fx_system *,fx_handle,uint8_t *,unsigned capacity);
/* 1=damage returned and acknowledged, 0=clean, FX_INVALID=stale handle. */
int fx_take_damage(struct fx_system *,fx_handle,struct fx_damage *);
#endif
