/* SPDX-License-Identifier: MIT
 * Common visible geometry. Both backends draw pixel-addressed GUI contents. */
#ifndef FX_DISPLAY_H
#define FX_DISPLAY_H
#ifndef FX_TVRAM
#define FX_TVRAM 1
#endif
#ifndef FX_TVRAM_DIRECT
#define FX_TVRAM_DIRECT FX_TVRAM
#endif
#if FX_TVRAM != 0 && FX_TVRAM != 1
#error FX_TVRAM must be 0 or 1
#endif
#if FX_TVRAM_DIRECT != 0 && FX_TVRAM_DIRECT != 1
#error FX_TVRAM_DIRECT must be 0 or 1
#endif
#if FX_TVRAM_DIRECT && !FX_TVRAM
#error FX_TVRAM_DIRECT requires FX_TVRAM
#endif
#define FX_SCREEN_HEIGHT 512
#if FX_TVRAM
#define FX_SCREEN_WIDTH 768
#else
#define FX_SCREEN_WIDTH 512
#endif
#endif
