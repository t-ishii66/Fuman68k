/* Own single-sector write/verify engine. No filesystem policy is hidden here. */
#ifndef FUMAN_BLOCK_TRANSFER_H
#define FUMAN_BLOCK_TRANSFER_H
#include "block_write_status.h"
struct block_transfer_result {
    unsigned long attempted,written,verified;
    unsigned error;
};
struct block_transfer_ops {
    void *context;
    unsigned (*begin)(void *,unsigned,unsigned long,unsigned long);
    int (*check)(void *,unsigned);
    int (*write)(void *,unsigned,unsigned long,const unsigned char *);
    int (*read)(void *,unsigned,unsigned long,unsigned char *);
    void (*cohere)(void *,unsigned,unsigned long,const unsigned char *);
    void (*complete)(void *,unsigned,unsigned long,const struct block_transfer_result *);
};
static void block_transfer(unsigned unit,unsigned long first,unsigned long count,
    const unsigned char *source,unsigned char *scratch,unsigned verify,
    const struct block_transfer_ops *ops,struct block_transfer_result *result)
{
    unsigned long i,j;
    __UINTPTR_TYPE__ address=(__UINTPTR_TYPE__)source;
    result->attempted=result->written=result->verified=0;result->error=0;
    if(unit>=2) {result->error=1;return;}
    if(first>=1232UL || count>1232UL-first) {result->error=8;return;}
    if(!count) return;
    if(!source || address>(__UINTPTR_TYPE__)-1-count*1024UL ||
       !ops || !ops->begin || !ops->check || !ops->write ||
       !ops->cohere || !ops->complete) {result->error=8;return;}
    if(verify) {
        __UINTPTR_TYPE__ work=(__UINTPTR_TYPE__)scratch;
        if(!scratch || !ops->read || work>(__UINTPTR_TYPE__)-1-1024UL ||
           (work<address+count*1024UL && address<work+1024UL)) {
            result->error=8;return;
        }
    }
    result->error=ops->begin(ops->context,unit,first,count);
    if(result->error) return;
    for(i=0;i<count;++i) {
        const unsigned char *bytes=source+i*1024UL;
        int status;
        if(ops->check(ops->context,unit)) {result->error=2;break;}
        ++result->attempted;
        status=ops->write(ops->context,unit,first+i,bytes);
        if(status) {result->error=status==DISK_WRITE_PROTECTED ? 14U : 10U;break;}
        ++result->written;
        ops->cohere(ops->context,unit,first+i,bytes);
        if(!verify) continue;
        /* A write and its verification must belong to the same medium. */
        if(ops->check(ops->context,unit)) {result->error=2;break;}
        if(ops->read(ops->context,unit,first+i,scratch)) {result->error=11;break;}
        for(j=0;j<1024UL;++j) if(scratch[j]!=bytes[j]) break;
        if(j!=1024UL) {result->error=4;break;}
        ++result->verified;
    }
    /* Even a failed first physical write may have modified a sector prefix.
     * The owner must invalidate uncertain snapshots, never retry stale dirty
     * pages as though the operation had rolled back. */
    ops->complete(ops->context,unit,first,result);
}
#endif
