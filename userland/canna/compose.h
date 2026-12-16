/* Original Fuman68k kana preedit model, MIT. No DOS or Canna engine calls. */
#ifndef FUMAN_CANNA_COMPOSE_H
#define FUMAN_CANNA_COMPOSE_H
#include "text.h"
#define FCAN_COMPOSE_PENDING 8
struct fcan_compose {
    /* Read-only to callers. Both arrays are always NUL-terminated. */
    uint16_t kana[FCAN_READING_MAX];
    size_t length;
    char pending[FCAN_COMPOSE_PENDING];
};
void fcan_compose_init(struct fcan_compose *);
void fcan_compose_clear(struct fcan_compose *);
/* ASCII key, BS(8/127), ESC(27). 0 success, -1 unsupported, -2 full.
 * On error the entire state is unchanged. BS removes pending ASCII first,
 * otherwise exactly one completed kana code unit, including small kana. */
int fcan_compose_feed(struct fcan_compose *,unsigned key);
/* Resolve terminal n/nn to ん. Other incomplete prefixes fail unchanged. */
int fcan_compose_finish(struct fcan_compose *);
int fcan_compose_empty(const struct fcan_compose *);
#endif
