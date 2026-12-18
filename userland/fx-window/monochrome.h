/* SPDX-License-Identifier: MIT */
#ifndef FX_MONOCHROME_H
#define FX_MONOCHROME_H
static inline unsigned fxmono_white(unsigned color)
{color&=15U;return color!=0&&color!=1&&color!=4;}
/* Preserve intentionally identical ink/paper; otherwise retain legibility
 * when two different ANSI colors collapse to the same monochrome value. */
static inline void fxmono_glyph(unsigned *fg,unsigned *bg)
{
 unsigned ink=fxmono_white(*fg),paper=fxmono_white(*bg);
 if((*fg&15U)!=(*bg&15U)&&ink==paper)ink=!paper;
 *fg=ink?15U:0U;*bg=paper?15U:0U;
}
#endif
