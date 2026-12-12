/* PSP selection changes allocation ownership, not the enclosing arena/list. */
#ifndef FUMAN_MEMORY_OWNER_H
#define FUMAN_MEMORY_OWNER_H
#include "memory_core.h"
/* Only live, full-size PSP blocks may supply a parent for EXIT. */
static mm_u32 mm_process_parent(const struct memory_arena *m,mm_u32 process)
{
    mm_u32 p,parent;
    if(!mm_valid(m) || process==m->base || process<m->base || process>m->end-256) return 0;
    p=mm_find(m,process+16);
    if(!p || mm_read(m,p+8)-p<256) return 0;
    parent=mm_read(m,p+4);
    if(parent==process || parent<m->base || parent>m->end-256) return 0;
    p=mm_find(m,parent+16);
    if(!p || mm_read(m,p+8)-p<256) return 0;
    return parent;
}
static mm_u32 mm_alloc_owned(struct memory_arena *m,mm_u32 size,unsigned mode,mm_u32 owner)
{
    mm_u32 result=mm_alloc_mode(m,size,mode);
    if((int)result>0)mm_write(m,result-12,owner);
    return result;
}
static mm_u32 mm_free_owned(struct memory_arena *m,mm_u32 data,mm_u32 owner)
{
    mm_u32 p,next;
    if(data)return mm_free(m,data);
    if(!mm_valid(m))return (mm_u32)-7;
    p=mm_read(m,m->base+12);
    while(p) {
        next=mm_read(m,p+12);
        if(mm_read(m,p+4)==owner) {
            mm_u32 status=mm_free(m,p+16);
            if(status)return status;
        }
        p=next;
    }
    return 0;
}
static mm_u32 mm_resize_owned(struct memory_arena *m,mm_u32 data,mm_u32 size,mm_u32 owner)
{
    if(data==owner+16 && size<240)return (mm_u32)-9;
    return mm_resize(m,data,size);
}
#endif
