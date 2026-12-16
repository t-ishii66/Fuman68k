/* Original Fuman68k strict streaming character codecs, MIT. */
#ifndef FUMAN_KCONV_CODEC_H
#define FUMAN_KCONV_CODEC_H
#include <stdint.h>
enum kc_encoding { KC_SJIS, KC_EUC, KC_UTF8 };
/* Build the BMP reverse map once. 0208 precedes 0212 on duplicates.
 * ASCII backslash/tilde retain U+005C/U+007E, without lossy yen/overline aliases. */
void kc_init(void);
/* 1: one scalar consumed, 0: incomplete valid prefix, -1: invalid sequence.
 * On 0/-1 neither *used nor *cp changes. Bytes after this scalar are untouched.
 * An incomplete prefix at end of file is a caller error. No BOM handling here. */
int kc_decode(enum kc_encoding,const unsigned char *,unsigned available,
              unsigned *used,uint32_t *cp);
/* Return 1..4 bytes or -1 invalid/unrepresentable; failure leaves out unchanged.
 * SJIS means JIS0201 ASCII/kana plus JIS0208, without CP932 extensions.
 * EUC-JP additionally supports JIS0212. ASCII NUL/CR/LF are ordinary scalars. */
int kc_encode(enum kc_encoding,uint32_t cp,unsigned char out[4]);
#endif
