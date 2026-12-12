/* Original persistent MCB operations. No guest code/metadata is imported. */
#ifndef FUMAN_RESIDENT_CORE_H
#define FUMAN_RESIDENT_CORE_H
#include "memory_owner.h"
/* A kernel-owned anchor reserves everything below the application floor.
 * Unlike an application's PSP, this node survives all root invocations. */
static int resident_begin(struct memory_arena *m, unsigned char *bytes,
                         mm_u32 anchor, mm_u32 floor, mm_u32 end)
{
    if ((anchor|floor|end)&15U || floor < anchor ||
        floor-anchor < 256 || end < floor || end-floor < 256) return -7;
    mm_begin(m,bytes,anchor,end);
    mm_write(m,anchor+8,floor);
    return 0;
}
/* Split an EXEC frame from its child's PSP before running the child. Both
 * remain ordinary nodes; later releasing the frame cannot release the PSP. */
static int resident_split(struct memory_arena *m,mm_u32 frame,
                          mm_u32 prefix,mm_u32 *process)
{
    mm_u32 p,end,next,child;
    if(!mm_valid(m))return -7;
    p=mm_find(m,frame);
    if(!p || p==m->base || !prefix || (prefix&15U))return -9;
    end=mm_read(m,p+8);next=mm_read(m,p+12);
    if(prefix>end-frame || end-frame-prefix<256)return -9;
    child=frame+prefix;
    mm_write(m,child,p);mm_write(m,child+4,mm_read(m,p+4));
    mm_write(m,child+8,end);mm_write(m,child+12,next);
    mm_write(m,p+8,child);mm_write(m,p+12,child);
    if(next)mm_write(m,next,child);
    *process=child;
    return 0;
}
/* Public size probes show modulo-32-bit rounding and no error for a
 * request larger than RAM. Reserve at most this process's existing extent:
 * neither a later MCB nor physical memory may be overwritten by KEEPPR. */
static int resident_prepare(const struct memory_arena *m,mm_u32 process,
                            mm_u32 requested,mm_u32 *effective)
{
    mm_u32 p,span,maximum;
    if(!mm_valid(m))return -7;
    p=mm_find(m,process+16U);
    if(!p || p==m->base || mm_read(m,p+8)-p<256U)return -9;
    maximum=(mm_read(m,p+8)-p)&~15U;
    span=(requested+271U)&~15U;
    if(span<256U)span=256U;
    if(span>maximum)span=maximum;
    *effective=span-256U;
    return 0;
}
/* keep_bytes excludes the complete 256-byte PSP. Only measured valid sizes
 * are implemented here: an invalid extent leaves every link untouched. */
static int resident_finish(struct memory_arena *m,mm_u32 process,
                           int keep,mm_u32 keep_bytes)
{
    mm_u32 p,next,end;
    if(!mm_valid(m))return -7;
    p=mm_find(m,process+16U);
    if(!p || p==m->base || mm_read(m,p+8)-p<256U)return -9;
    if(keep) {
        if(keep_bytes>0xffffffffU-271U ||
           process>0xffffffffU-256U-keep_bytes)return -9;
        end=process+256U+keep_bytes;
        if(end>0xfffffff0U)return -9;
        end=(end+15U)&~15U;
        if(end>mm_read(m,p+8))return -9;
        mm_write(m,p+8,end);
        /* Self ownership protects the resident PSP when its former parent
         * subsequently exits. Extra blocks keep their resident owner. */
        mm_write(m,p+4,process);
        return 0;
    }
    p=mm_read(m,m->base+12);
    while(p) {
        next=mm_read(m,p+12);
        if(p!=process && mm_read(m,p+4)==process) {
            mm_u32 status=mm_free(m,p+16);
            if(status)return (int)status;
        }
        p=next;
    }
    return (int)mm_free(m,process+16);
}
#endif
