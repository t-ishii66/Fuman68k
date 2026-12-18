/* SPDX-License-Identifier: MIT */
#ifndef FX_GRAYSCALE_H
#define FX_GRAYSCALE_H
#include <stdint.h>
/* X68000 GRBI: G at 15..11, R at 10..6, B at 5..1. Keep I zero.
 * Sixteen evenly distributed gray values, with exact black/white endpoints. */
static inline uint16_t fxgray_palette(unsigned level)
{
 unsigned component=((level&15U)*31U+7U)/15U;
 return (uint16_t)((component<<11)|(component<<6)|(component<<1));
}
#endif
