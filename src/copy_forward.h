/* Own bounded forward copy, shared by clean cache and filesystem READ.
 * Retains ascending byte-copy overlap semantics and supports odd pointers. */
#ifndef FUMAN_COPY_FORWARD_H
#define FUMAN_COPY_FORWARD_H
#include <stdint.h>
#include <limits.h>
typedef unsigned int fuman_copy_alias32 __attribute__((__may_alias__,__aligned__(2)));
typedef char fuman_copy_alias32_width[(sizeof(fuman_copy_alias32)*CHAR_BIT==32)?1:-1];
static inline void fuman_copy_forward(unsigned char *to,const unsigned char *from,
    unsigned long bytes)
{
    /* MC68000 long accesses require even addresses. The alias type records
     * that reduced alignment for host sanitizers too. A forward overlap of
     * two bytes must retain byte ordering instead of reading four at once. */
    if((((uintptr_t)to^(uintptr_t)from)&1U)==0 &&
       !((uintptr_t)to>(uintptr_t)from && (uintptr_t)to-(uintptr_t)from<4U)) {
        while(bytes && ((uintptr_t)to&1U)) {*to++=*from++;--bytes;}
        /* Keep each read/store in ascending order, including forward overlap.
         * Amortize pointer/count/branch work over eight longwords on 68000. */
        while(bytes>=32) {
            fuman_copy_alias32 *d=(fuman_copy_alias32 *)to;
            const fuman_copy_alias32 *s=(const fuman_copy_alias32 *)from;
            d[0]=s[0];d[1]=s[1];d[2]=s[2];d[3]=s[3];
            d[4]=s[4];d[5]=s[5];d[6]=s[6];d[7]=s[7];
            to+=32;from+=32;bytes-=32;
        }
        while(bytes>=4) {
            *(fuman_copy_alias32 *)to=*(const fuman_copy_alias32 *)from;
            to+=4;from+=4;bytes-=4;
        }
    }
    while(bytes) {*to++=*from++;--bytes;}
}
#endif
