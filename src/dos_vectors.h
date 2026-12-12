#ifndef FUMAN_DOS_VECTORS_H
#define FUMAN_DOS_VECTORS_H
#include "layout.h"
/* Public global DOS table; FFF0..2 remain process-local return slots. */
static inline unsigned dos_vector_address(unsigned selector)
{
    return selector>=0xff00U && selector<=0xffffU &&
        (selector<0xfff0U || selector>0xfff2U) ?
        FUMAN_DOS_VECTORS+4U*(selector&255U) : 0;
}
void dos_vectors_initialize(void);
int dos_vector_get(unsigned selector);
int dos_vector_set(unsigned selector,unsigned value);
unsigned dos_hook_target(unsigned selector);
#endif
