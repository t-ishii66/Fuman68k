/* SPDX-License-Identifier: MIT */
#ifndef FX_WINDOW_IME_H
#define FX_WINDOW_IME_H
#include "../canna/compose.h"
#define FXIME_TERMINALS 2
#define FXIME_BYTES 2049
/* Serialized GUI-owned contexts. No IRQ calls and no resident FEP globals. */
struct fxime_engine {
 int (*begin)(int,const uint16_t *,unsigned);
 int (*next)(int);
 int (*render)(int,unsigned clauses,unsigned char *,unsigned);
 void (*end)(int);
};
struct fxime_state {
 struct fcan_compose compose;
 int context,enabled,converting;
};
struct fxime {
 struct fxime_state terminal[FXIME_TERMINALS];
 const struct fxime_engine *engine;
 int owns_engine;
};
struct fxime_result {
 unsigned char commit[FXIME_BYTES];
 unsigned bytes;
};
/* Optional backend: define FXIME_WITH_CANNA=1 and link existing Canna package.
 * home contains the canna/ dictionary directory; open failure leaves ASCII mode.
 * With no backend, keys (including Ctrl+Space) pass through unchanged. */
int fxime_open(struct fxime *,const char *home);
void fxime_close(struct fxime *);
/* Injectable backend for independent tests; contexts are borrowed. */
void fxime_initialize(struct fxime *,const struct fxime_engine *,int,int);
/* key is decoded byte/control code, Ctrl+Space = 0. Return 1 consumed,
 * 0 pass original key to terminal, negative failure (composition retained).
 * Deliver result.commit[0..bytes) to that terminal only; no trailing CR added. */
int fxime_key(struct fxime *,unsigned terminal,unsigned key,struct fxime_result *);
/* Shift-JIS preedit plus pending ASCII, NUL terminated. Negative if too small. */
int fxime_preedit(const struct fxime *,unsigned terminal,unsigned char *,unsigned);
int fxime_enabled(const struct fxime *,unsigned terminal);
#endif
