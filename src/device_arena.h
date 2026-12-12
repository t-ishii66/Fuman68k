/* Own bottom-up resident driver layout, paired with top-down workspaces.
 * INIT +14 is OUTPUT used-end, not an invented available-memory input. */
#ifndef FUMAN_DEVICE_ARENA_H
#define FUMAN_DEVICE_ARENA_H
#include <stdint.h>
#define DEVICE_ARENA_MIN_APP 0x10000UL
#define DEVICE_ARENA_STACK 0x2000UL
#define DEVICE_ARENA_ATTACH 0x14000UL
static inline int device_arena_floor(uint32_t low,uint32_t *floor)
{
    if(!floor||low>0xffffffffUL-DEVICE_ARENA_MIN_APP-DEVICE_ARENA_STACK)return -8;
    *floor=low+DEVICE_ARENA_MIN_APP+DEVICE_ARENA_STACK;return 0;
}
static inline int device_arena_admit(uint32_t low,uint32_t top,uint32_t required,
    uint32_t *base,uint32_t *capacity)
{
    uint32_t b,limit;
    if(!base||!capacity||!required||low>0xfffffff0UL||top>0x1000000UL)return -8;
    b=(low+15U)&~15U;
    if(top<DEVICE_ARENA_MIN_APP+DEVICE_ARENA_STACK+DEVICE_ARENA_ATTACH)return -8;
    limit=(top-DEVICE_ARENA_MIN_APP-DEVICE_ARENA_STACK-DEVICE_ARENA_ATTACH)&~15U;
    if(b>limit||required>limit-b)return -8;
    *base=b;*capacity=limit-b;return 0;
}
static inline int device_arena_finish(uint32_t base,uint32_t capacity,
    uint32_t declared,uint32_t returned_end,int success,uint32_t *next)
{
    uint32_t end;
    if(!next||(base&15U)||!declared||declared>capacity||
       base>0x1000000UL||capacity>0x1000000UL-base)return -13;
    if(success) {
        if(returned_end<=base||returned_end-base>capacity)return -13;
        end=returned_end;
    } else {
        end=base+declared;
        if(returned_end>base && returned_end-base<=capacity && returned_end>end)end=returned_end;
    }
    if(end>0xfffffff0UL)return -13;
    end=(end+15U)&~15U;
    if(end-base>capacity)return -13;
    *next=end;return 0;
}
#endif
