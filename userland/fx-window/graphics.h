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
void fxg_bitmap(int x,int y,const unsigned char *bits,unsigned width,unsigned height,unsigned fg,unsigned bg);
void fxg_present(void);
#endif
