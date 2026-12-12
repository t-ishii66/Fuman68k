/* Original named RAM regions. No vendor record layout is used.
   Our fixed 32-byte header keeps the public data-capacity profile: a 24-bit
   next-slot index, name/lock flags, data length, opaque lock ID, position,
   lock length, and twelve name bytes. Span is derived from data length. */
#ifndef FUMAN_COMMON_CORE_H
#define FUMAN_COMMON_CORE_H
#define COMMON_NAME_LIMIT 12U
#define COMMON_HEADER 32U
#define COMMON_LOCKED 16U
struct common_state { unsigned char *pool; unsigned bytes, head; };
static unsigned common_round(unsigned n) { return (n+15U)&~15U; }
static unsigned common_get(const unsigned char *p)
{ return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3]; }
static void common_put(unsigned char *p,unsigned n)
{ p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n; }
static unsigned common_next(const unsigned char *p)
{
    unsigned slot=((unsigned)p[0]<<16)|((unsigned)p[1]<<8)|p[2];
    return slot ? ((slot-1U)<<4)+1U : 0;
}
static void common_set_next(unsigned char *p,unsigned node)
{
    unsigned slot=node ? ((node-1U)>>4)+1U : 0;
    p[0]=slot>>16;p[1]=slot>>8;p[2]=slot;
}
static unsigned common_span(const unsigned char *p)
{ return COMMON_HEADER+common_round(common_get(p+4)); }
/* A temporary rounded length describes an allocation while it is moved.
   The caller restores its exact logical length before returning. */
static void common_set_span(unsigned char *p,unsigned span)
{ common_put(p+4,span-COMMON_HEADER); }
static unsigned common_fold(unsigned c) { return c>='a'&&c<='z' ? c-32 : c; }
/* Public byte grouping includes 80 and FD-FF; it is not strict SJIS validity. */
static unsigned common_lead(unsigned c) { return (c>=0x80&&c<=0x9f)||c>=0xe0; }
static void common_init(struct common_state *s,unsigned char *pool,unsigned bytes)
{
    unsigned i;s->pool=pool;s->bytes=bytes;s->head=0;
    for(i=0;i<bytes;++i)pool[i]=0;
}
static int common_valid(const struct common_state *s)
{
    unsigned node=s->head,previous_end=0,count=0;
    if(!s->bytes)return !node;
    if(!s->pool)return 0;
    while(node){
        unsigned off=node-1,span,length,name,next,i;
        const unsigned char *p;
        if((off&15U)||off<previous_end||off>s->bytes||s->bytes-off<COMMON_HEADER||
           ++count>s->bytes/COMMON_HEADER)return 0;
        p=s->pool+off;length=common_get(p+4);name=p[3]&15U;next=common_next(p);
        if((p[3]&224U)||name>COMMON_NAME_LIMIT||length>s->bytes-off-COMMON_HEADER||
           length>~0U-47U)return 0;
        span=common_span(p);
        if(span>s->bytes-off||(next&&next-1<off+span))return 0;
        for(i=0;i<name;++i)if(!p[20+i])return 0;
        for(;i<COMMON_NAME_LIMIT;++i)if(p[20+i])return 0;
        if(!(p[3]&COMMON_LOCKED)&&(common_get(p+8)||common_get(p+12)||common_get(p+16)))return 0;
        previous_end=off+span;node=next;
    }
    return 1;
}
static unsigned common_find(const struct common_state *s,const unsigned char *name,
                            unsigned length,unsigned *previous)
{
    unsigned node=s->head,prev=0;
    while(node){
        unsigned off=node-1,i;
        if((s->pool[off+3]&15U)==length){
            for(i=0;i<length&&s->pool[off+20+i]==name[i];++i){}
            if(i==length){*previous=prev;return node;}
        }
        prev=node;node=common_next(s->pool+off);
    }
    *previous=prev;return 0;
}
static int common_gap(const struct common_state *s,unsigned span,unsigned except,unsigned *offset)
{
    unsigned node=s->head,start=0;
    while(node){
        unsigned off=node-1,next=common_next(s->pool+off);
        if(node!=except){
            if(off-start>=span){*offset=start;return 0;}
            start=off+common_span(s->pool+off);
        }
        node=next;
    }
    if(span>s->bytes-start)return -8;
    *offset=start;return 0;
}
static void common_unlink(struct common_state *s,unsigned node,unsigned previous)
{
    unsigned next=common_next(s->pool+node-1);
    if(previous)common_set_next(s->pool+previous-1,next);else s->head=next;
}
static void common_insert(struct common_state *s,unsigned offset)
{
    unsigned node=s->head,previous=0;
    while(node&&node-1<offset){previous=node;node=common_next(s->pool+node-1);}
    common_set_next(s->pool+offset,node);
    if(previous)common_set_next(s->pool+previous-1,offset+1);else s->head=offset+1;
}
static void common_move(unsigned char *pool,unsigned to,unsigned from,unsigned bytes)
{
    unsigned i;
    if(to<from)for(i=0;i<bytes;++i)pool[to+i]=pool[from+i];
    else if(to>from)for(i=bytes;i;--i)pool[to+i-1]=pool[from+i-1];
}
static unsigned common_used(const struct common_state *s)
{
    unsigned node=s->head,bytes=0;
    while(node){bytes+=common_span(s->pool+node-1);node=common_next(s->pool+node-1);}
    return bytes;
}
static void common_pack(struct common_state *s)
{
    unsigned node=s->head,offset=0,previous=0,i;s->head=0;
    while(node){
        unsigned old=node-1,next=common_next(s->pool+old),span=common_span(s->pool+old);
        common_move(s->pool,offset,old,span);common_set_next(s->pool+offset,0);
        if(previous)common_set_next(s->pool+previous-1,offset+1);else s->head=offset+1;
        previous=offset+1;offset+=span;node=next;
    }
    for(i=offset;i<s->bytes;++i)s->pool[i]=0;
}
static void common_expand_packed(struct common_state *s,unsigned off,unsigned span,unsigned used)
{
    unsigned old=common_span(s->pool+off),delta=span-old;
    unsigned next=common_next(s->pool+off),node,i;
    common_move(s->pool,off+span,off+old,used-off-old);
    common_set_next(s->pool+off,next ? next+delta : 0);node=next ? next+delta : 0;
    while(node){
        next=common_next(s->pool+node-1);
        common_set_next(s->pool+node-1,next ? next+delta : 0);node=next ? next+delta : 0;
    }
    for(i=old;i<span;++i)s->pool[off+i]=0;
    common_set_span(s->pool+off,span);
}
/* Zero-length requests still test their starting position. Subtractions avoid
   overflow when the public lock position/length describes a future range. */
static int common_intersects(unsigned start,unsigned length,unsigned position,unsigned bytes)
{
    if(!length)return 0;
    if(position>=start)return position-start<length;
    return bytes>start-position;
}
static int common_restricted(const unsigned char *p,unsigned process_header,unsigned position,unsigned bytes)
{
    unsigned id=common_get(p+8),body=process_header ? process_header+16U : 0;
    if(!(p[3]&COMMON_LOCKED)||!id||id==body)return 0;
    return common_intersects(common_get(p+12),common_get(p+16),position,bytes);
}
static int common_process_call(struct common_state *s,unsigned process_header,unsigned mode,
                              const char *name,unsigned position,unsigned char *buffer,unsigned bytes)
{
    unsigned n=0,previous=0,node,off=0,old_span=0,old_length=0;
    /* Only [0,n) is consumed; newly allocated record padding is zeroed below. */
    unsigned length,span,target,i,trail=0;unsigned char canonical[COMMON_NAME_LIMIT];
    mode&=65535U;
    if(mode>5)return -14;
    if(!s->bytes)return mode==2 ? (position ? -14 : -8) : -1;
    if(!common_valid(s)||!name)return -14;
    while(n<COMMON_NAME_LIMIT&&name[n]){
        unsigned c=(unsigned char)name[n];canonical[n]=trail ? c : common_fold(c);
        trail=!trail&&common_lead(c);++n;
    }
    node=common_find(s,canonical,n,&previous);
    if(node){off=node-1;old_span=common_span(s->pool+off);old_length=common_get(s->pool+off+4);}
    if(mode==0)return node ? (int)old_length : -2;
    if(mode==3||mode==4){
        unsigned char *p;
        if(!node)return -2;
        /* Positive mode4 unlock remains a separate unresolved public profile. */
        if(mode==4)return -14;
        p=s->pool+off;if(p[3]&COMMON_LOCKED)return -14;
        common_put(p+8,(unsigned)(unsigned long)buffer);common_put(p+12,position);common_put(p+16,bytes);
        p[3]|=COMMON_LOCKED;return 0;
    }
    if(mode==5){
        const unsigned char *p;
        if(!node)return -2;
        p=s->pool+off;
        if((p[3]&COMMON_LOCKED)&&common_get(p+8)&&common_get(p+8)!=process_header)return -14;
        common_unlink(s,node,previous);for(i=0;i<old_span;++i)s->pool[off+i]=0;
        return 0;
    }
    if(!node&&mode==1)return -2;
    if(position>old_length)return -14;
    /* Permission uses the original request, before EOF clamping/truncation. */
    if(node&&common_restricted(s->pool+off,process_header,position,bytes))return -14;
    if(mode==1){
        if(bytes>old_length-position)bytes=old_length-position;
        for(i=0;i<bytes;++i)buffer[i]=s->pool[off+COMMON_HEADER+position+i];
        return (int)bytes;
    }
    if(position>s->bytes||bytes>s->bytes-position)return -8;
    length=bytes ? (position+bytes>old_length ? position+bytes : old_length) : position;
    if(s->bytes<COMMON_HEADER||length>~0U-47U||common_round(length)>s->bytes-COMMON_HEADER)return -8;
    span=COMMON_HEADER+common_round(length);target=off;
    if(!node||span>old_span){
        int status=common_gap(s,span,node,&target);
        if(status){
            unsigned used=common_used(s);
            if(span>s->bytes-(used-old_span))return -8;
            common_pack(s);
            if(node){
                node=common_find(s,canonical,n,&previous);off=node-1;
                common_expand_packed(s,off,span,used);target=off;
            }else if(common_gap(s,span,0,&target))return -8;
        }
        if(node&&target!=off){
            common_unlink(s,node,previous);common_move(s->pool,target,off,old_span);
            for(i=off;i<off+old_span;++i)if(i<target||i>=target+span)s->pool[i]=0;
            common_set_span(s->pool+target,span);common_insert(s,target);
        }else if(!node){
            for(i=0;i<span;++i)s->pool[target+i]=0;
            for(i=0;i<n;++i)s->pool[target+20+i]=canonical[i];
            s->pool[target+3]=(unsigned char)n;common_set_span(s->pool+target,span);common_insert(s,target);
        }
    }
    if(node&&target==off&&span<old_span)for(i=span;i<old_span;++i)s->pool[off+i]=0;
    if(!bytes&&node)for(i=length;i<old_length&&COMMON_HEADER+i<span;++i)s->pool[target+COMMON_HEADER+i]=0;
    for(i=0;i<bytes;++i)s->pool[target+COMMON_HEADER+position+i]=buffer[i];
    common_put(s->pool+target+4,length);return (int)bytes;
}
static int common_call(struct common_state *s,unsigned mode,const char *name,
                       unsigned position,unsigned char *buffer,unsigned bytes)
{ return common_process_call(s,0,mode,name,position,buffer,bytes); }
#endif
