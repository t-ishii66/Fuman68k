/* Original CTTY/open-state policy, derived from own public DUP0 probes.
 * Included after file_handle. Other handle arrays retain the old policy. */
#ifndef FUMAN_FILE_CTTY_CORE_H
#define FUMAN_FILE_CTTY_CORE_H
#define FILE_CTTY_BORROWED 128U
struct file_ctty_state {
    struct file_handle *handles;
    struct file_handle retained[FILE_DESCRIPTOR_COUNT + 1];
    unsigned hidden[FILE_DESCRIPTOR_COUNT + 1];
    unsigned char live[FILE_DESCRIPTOR_COUNT + 1];
    unsigned char defaults[FILE_FIRST_HANDLE];
};
extern struct file_ctty_state *file_ctty_active;
static inline struct file_ctty_state *file_ctty_context(struct file_handle *h)
{ return file_ctty_active && file_ctty_active->handles == h ? file_ctty_active : 0; }
static inline int file_ctty_borrowed(const struct file_handle *h)
{ return (h->owner & FILE_CTTY_BORROWED) != 0; }
static inline unsigned file_ctty_id(const struct file_handle *h)
{ return file_ctty_borrowed(h) ? h->owner & 127U : h->used; }
static inline void file_ctty_copy(struct file_handle *out, const struct file_handle *in)
{
    out->size=in->size;out->position=in->position;out->first=in->first;
    out->used=in->used;out->owner=in->owner;out->stamp=in->stamp;
}
static inline struct file_handle *file_ctty_find(struct file_handle *h, unsigned id)
{
    struct file_ctty_state *c=file_ctty_context(h);unsigned i;
    if (!c || !id || id>FILE_DESCRIPTOR_COUNT) return 0;
    for (i=0;i<FILE_DESCRIPTOR_COUNT;++i)
        if (h[i].used==id && h[i].owner==i) return h+i;
    return c->live[id] ? c->retained+id : 0;
}
static inline int file_ctty_identity_available(struct file_handle *h, unsigned id)
{
    struct file_ctty_state *c=file_ctty_context(h);unsigned i;
    if (c && c->hidden[id]) return 0;
    for(i=0;i<FILE_DESCRIPTOR_COUNT;++i)
        if(h[i].used==id && (!c || !file_ctty_borrowed(h+i))) return 0;
    return 1;
}
static inline void file_ctty_identity_opened(struct file_handle *h,unsigned id)
{
    struct file_ctty_state *c=file_ctty_context(h);
    if(c && id>FILE_FIRST_HANDLE && id<=FILE_DESCRIPTOR_COUNT) c->live[id]=0;
}
/* A snapshot is supplied because the former owner may be replaced in place. */
static inline void file_ctty_rehome(struct file_handle *h, unsigned id,
    const struct file_handle *value)
{
    struct file_ctty_state *c=file_ctty_context(h);unsigned i,owner=FILE_DESCRIPTOR_COUNT;
    for(i=0;i<FILE_DESCRIPTOR_COUNT;++i)
        if(h[i].used==id && !file_ctty_borrowed(h+i)){owner=i;break;}
    file_ctty_copy(c->retained+id,value);
    c->live[id]=(unsigned char)(id<=FILE_FIRST_HANDLE || c->hidden[id]!=0);
    if(owner==FILE_DESCRIPTOR_COUNT) return;
    file_ctty_copy(h+owner,value);h[owner].owner=(unsigned char)owner;
    for(i=0;i<FILE_DESCRIPTOR_COUNT;++i)
        if(h[i].used==id && !file_ctty_borrowed(h+i))h[i].owner=(unsigned char)owner;
}
static inline int file_ctty_release(struct file_handle *h, unsigned index,
    const struct file_handle *value)
{
    struct file_ctty_state *c=file_ctty_context(h);struct file_handle saved;unsigned id=value->used,i;
    file_ctty_copy(&saved,value);
    if(file_ctty_borrowed(h+index) && id>FILE_FIRST_HANDLE) {
        if(c->hidden[id]) --c->hidden[id];
        else {
            /* Consume a real reference without freeing its descriptor. That
             * descriptor can remain bound to a dead, later reusable FCB. */
            for(i=0;i<FILE_DESCRIPTOR_COUNT;++i)
                if(h[i].used==id && h[i].owner==i) break;
            if(i==FILE_DESCRIPTOR_COUNT) return -6;
            h[i].owner=(unsigned char)(FILE_CTTY_BORROWED|id);
        }
    }
    h[index].used=0;
    file_ctty_rehome(h,id,&saved);
    return 0;
}
static inline void file_ctty_bind(struct file_handle *h,unsigned target,unsigned id)
{
    struct file_handle *f=file_ctty_find(h,id);struct file_handle saved;unsigned i;
    if(f)file_ctty_copy(&saved,f);
    if(id==target+1 && f) {
        file_ctty_copy(h+target,&saved);h[target].owner=(unsigned char)target;
        for(i=0;i<FILE_DESCRIPTOR_COUNT;++i)
            if(h[i].used==id && !file_ctty_borrowed(h+i))h[i].owner=(unsigned char)target;
    } else {
        if(f)file_ctty_copy(h+target,&saved);
        else {h[target].size=h[target].position=h[target].stamp=0;h[target].first=0;}
        /* Closed reference FCB17/18 has no storage in our smaller table.
         * Preserve a bounded metadata ID and encode its real ID in owner. */
        h[target].used=(unsigned char)(id<=FILE_DESCRIPTOR_COUNT?id:target+1);
        h[target].owner=(unsigned char)(FILE_CTTY_BORROWED|id);
    }
}
static inline int file_ctty_dup0(struct file_handle *h,unsigned source,unsigned target)
{
    struct file_ctty_state *c=file_ctty_context(h);struct file_handle *f,saved;unsigned id,previous;
    source&=65535U;target&=65535U;
    if(!c || source>=19 || target>=FILE_FIRST_HANDLE) return -4;
    id=h[target].used;f=file_ctty_find(h,file_ctty_id(h+target));
    if(h[target].used && !file_ctty_borrowed(h+target) && f) {
        if(id>FILE_FIRST_HANDLE && c->hidden[id]==~0U) return -4;
        file_ctty_copy(&saved,f);
        if(id>FILE_FIRST_HANDLE)++c->hidden[id];
        h[target].used=0;file_ctty_rehome(h,id,&saved);
    } else h[target].used=0;
    previous=c->defaults[target]-1U;c->defaults[target]=(unsigned char)(source+1);
    file_ctty_bind(h,target,source+1);return (int)previous;
}
static inline void file_ctty_initialize(struct file_ctty_state *c,struct file_handle *h)
{
    unsigned i;c->handles=h;
    for(i=0;i<=FILE_DESCRIPTOR_COUNT;++i){c->hidden[i]=0;c->live[i]=0;}
    for(i=0;i<FILE_FIRST_HANDLE;++i){c->defaults[i]=(unsigned char)(i+1);file_ctty_copy(c->retained+i+1,h+i);c->live[i+1]=1;}
    file_ctty_active=c;
}
static inline void file_ctty_alias(struct file_handle *h,unsigned slot,const struct file_handle *f)
{
    unsigned i,id=f->used;struct file_handle saved;file_ctty_copy(&saved,f);
    for(i=0;i<FILE_DESCRIPTOR_COUNT;++i)if(f==h+i)break;
    if(i<FILE_DESCRIPTOR_COUNT){h[slot].used=(unsigned char)id;h[slot].owner=(unsigned char)i;}
    else {file_ctty_copy(h+slot,&saved);h[slot].owner=(unsigned char)slot;}
}
static inline int file_ctty_dead_binding(struct file_handle *h,unsigned index)
{
    if(!file_ctty_context(h) || index<FILE_FIRST_HANDLE || index>=FILE_DESCRIPTOR_COUNT ||
       !h[index].used || !file_ctty_borrowed(h+index) || file_ctty_find(h,file_ctty_id(h+index))) return 0;
    return 1;
}
#endif
