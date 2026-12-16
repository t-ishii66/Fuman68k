/* SPDX-License-Identifier: MIT */
#ifndef FX_PLATFORM_H
#define FX_PLATFORM_H
#include <stdint.h>
#define FXP_COLS 96
#define FXP_ROWS 32
#define FXP_CELL_WIDTH 8
#define FXP_CELL_HEIGHT 16
struct fxp_platform {
 void *saved_text;
 uint32_t saved_mouse;
 int mouse_visible,opened;
};
struct fxp_mouse { int x,y; uint16_t buttons; };
/* Uses the existing 768x512 text display, without changing CRT mode, palette,
 * console bounds or mouse limits. Returns -1 on unsupported mode/allocation. */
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
void fxp_begin_draw(void);
void fxp_end_draw(void);
#endif
