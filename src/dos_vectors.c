/* Original DOS hook table for independently implemented returning services. */
#include "dos_vectors.h"
extern const unsigned char dos_default_stubs[];
static unsigned default_target(unsigned selector)
{
    return (unsigned)dos_default_stubs+4U*(selector&255U);
}
void dos_vectors_initialize(void)
{
    unsigned i;
    for(i=0;i<FUMAN_DOS_VECTOR_COUNT;++i)
        *(volatile unsigned *)(FUMAN_DOS_VECTORS+4U*i)=default_target(0xff00U+i);
}
int dos_vector_get(unsigned selector)
{
    unsigned address=dos_vector_address(selector);
    return address ? (int)*(volatile unsigned *)address : -1;
}
int dos_vector_set(unsigned selector,unsigned value)
{
    unsigned address=dos_vector_address(selector),previous;
    if(!address) return -1;
    previous=*(volatile unsigned *)address;
    *(volatile unsigned *)address=value;
    return (int)previous;
}
unsigned dos_hook_target(unsigned selector)
{
    unsigned address=dos_vector_address(selector),target;
    if(!address) return ~0U;
    target=*(volatile unsigned *)address;
    return target==default_target(selector) ? ~0U : target;
}
