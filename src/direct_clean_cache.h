/* Own full-volume clean cache. Dirty ownership remains with sector_writeback.
 * Only validity is initialized: reserved data RAM need not be cleared. */
#ifndef FUMAN_DIRECT_CLEAN_CACHE_H
#define FUMAN_DIRECT_CLEAN_CACHE_H
#include "copy_forward.h"
#define DIRECT_CLEAN_SECTORS 1232UL
#define DIRECT_CLEAN_BYTES (DIRECT_CLEAN_SECTORS*1024UL)
struct direct_clean_cache {
    unsigned char *bytes;
    unsigned char valid[(DIRECT_CLEAN_SECTORS+7)/8];
};
static inline void direct_clean_cache_reset(struct direct_clean_cache *c)
{ unsigned i;for(i=0;i<sizeof(c->valid);++i)c->valid[i]=0; }
static inline void direct_clean_cache_init(struct direct_clean_cache *c,unsigned char *bytes)
{ c->bytes=bytes;direct_clean_cache_reset(c); }
static inline int direct_clean_cache_has(const struct direct_clean_cache *c,unsigned long lba)
{ return c->bytes && lba<DIRECT_CLEAN_SECTORS && (c->valid[lba>>3]&(1U<<(lba&7))); }
static inline void direct_clean_cache_copy(unsigned char *out,const unsigned char *in)
{ fuman_copy_forward(out,in,1024); }
static inline void direct_clean_cache_cohere(struct direct_clean_cache *c,unsigned long lba,
    unsigned long count,const unsigned char *bytes)
{
    unsigned long i;
    if(!c->bytes || !bytes || lba>=DIRECT_CLEAN_SECTORS || count>DIRECT_CLEAN_SECTORS-lba)return;
    for(i=0;i<count;++i) {
        direct_clean_cache_copy(c->bytes+(lba+i)*1024UL,bytes+i*1024UL);
        c->valid[(lba+i)>>3]|=(unsigned char)(1U<<((lba+i)&7));
    }
}
static inline int direct_clean_cache_read_ahead_staged(struct direct_clean_cache *c,unsigned long lba,
    unsigned long count,unsigned char *out,
    int (*physical_read)(unsigned long,unsigned long,unsigned char *),int bulk_enabled,
    unsigned char *staging)
{
    unsigned long i=0,n;int status;
    if(!out || !count || lba>=DIRECT_CLEAN_SECTORS || count>DIRECT_CLEAN_SECTORS-lba)return -13;
    if(!c->bytes)return physical_read(lba,count,out);
    if(count==1 && bulk_enabled && !direct_clean_cache_has(c,lba)) {
        n=8-(lba&7);
        if(n>DIRECT_CLEAN_SECTORS-lba)n=DIRECT_CLEAN_SECTORS-lba;
        /* The provider may partially overwrite its destination on error.
         * Remove every target tag before exposing reserved payload to it. */
        for(i=0;i<n;++i)c->valid[(lba+i)>>3]&=(unsigned char)~(1U<<((lba+i)&7));
        status=physical_read(lba,n,staging ? staging : c->bytes+lba*1024UL);
        if(status) {
            direct_clean_cache_reset(c);
            if(n==1)return status;
            /* A fresh provider call retains its forced media checks. */
            status=physical_read(lba,1,staging ? staging : c->bytes+lba*1024UL);
            if(status)return status;
            n=1;
        }
        if(staging)direct_clean_cache_cohere(c,lba,n,staging);
        else for(i=0;i<n;++i)c->valid[(lba+i)>>3]|=(unsigned char)(1U<<((lba+i)&7));
        direct_clean_cache_copy(out,c->bytes+lba*1024UL);
        return 0;
    }
    while(i<count) {
        if(direct_clean_cache_has(c,lba+i)) {
            direct_clean_cache_copy(out+i*1024UL,c->bytes+(lba+i)*1024UL);++i;
        } else {
            n=1;
            while(i+n<count && !direct_clean_cache_has(c,lba+i+n))++n;
            status=physical_read(lba+i,n,out+i*1024UL);
            if(status) {direct_clean_cache_reset(c);return status;}
            direct_clean_cache_cohere(c,lba+i,n,out+i*1024UL);i+=n;
        }
    }
    return 0;
}
/* Retain the direct variant for its immutable standalone regression callers. */
static inline int direct_clean_cache_read_ahead(struct direct_clean_cache *c,unsigned long lba,
    unsigned long count,unsigned char *out,
    int (*physical_read)(unsigned long,unsigned long,unsigned char *),int bulk_enabled)
{ return direct_clean_cache_read_ahead_staged(c,lba,count,out,physical_read,bulk_enabled,0); }
static inline int direct_clean_cache_read(struct direct_clean_cache *c,unsigned long lba,
    unsigned long count,unsigned char *out,
    int (*physical_read)(unsigned long,unsigned long,unsigned char *))
{ return direct_clean_cache_read_ahead(c,lba,count,out,physical_read,0); }
#endif
