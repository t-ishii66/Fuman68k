/* Original Fuman68k Japanese-input adapter, MIT. */
#ifndef FUMAN_CANNA_TEXT_H
#define FUMAN_CANNA_TEXT_H
#include <stddef.h>
#include <stdint.h>
#define FCAN_READING_MAX 256
/* Return length, -1 for unsupported input, -2 for insufficient capacity.
 * Output is unchanged on error. Reading/result code units use Canna's EUC form. */
/* Shared spelling-table parser for streaming preedit. Return consumed ASCII
 * bytes, 0 for a valid incomplete prefix, -1 invalid. final resolves n/nn.
 * kana[2] is changed only on a positive return. Input must be NUL-terminated. */
int fcan_romaji_unit(const char *,int final,uint16_t kana[2]);
int fcan_romaji(const char *,uint16_t *,size_t);
int fcan_sjis(const uint16_t *,size_t,unsigned char *,size_t);
#endif
