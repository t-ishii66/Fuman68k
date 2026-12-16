/* Original Fuman68k Japanese-input adapter, MIT. */
#ifndef FUMAN_CANNA_TEXT_H
#define FUMAN_CANNA_TEXT_H
#include <stddef.h>
#include <stdint.h>
#define FCAN_READING_MAX 256
/* Return length, -1 for unsupported input, -2 for insufficient capacity.
 * Output is unchanged on error. Reading/result code units use Canna's EUC form. */
int fcan_romaji(const char *,uint16_t *,size_t);
int fcan_sjis(const uint16_t *,size_t,unsigned char *,size_t);
#endif
