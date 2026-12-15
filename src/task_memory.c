#include "task_memory.h"
/* Guest MCBs have four big-endian longs: previous, owner, end, next.
 * The first initial block starts at the supplied region, without a PSP-sized
 * synthetic anchor. Kernel-side head state permits that block to be freed. */
static struct task_memory_view managers[TASK_MEMORY_LIMIT];
static unsigned read32(const struct task_memory_view *m, unsigned address)
{
    const unsigned char *p=m->bytes+(address-m->start);
    return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3];
}
static void write32(struct task_memory_view *m,unsigned address,unsigned value)
{
    unsigned char *p=m->bytes+(address-m->start);
    p[0]=value>>24;p[1]=value>>16;p[2]=value>>8;p[3]=value;
}
static int valid(const struct task_memory_view *m)
{
    unsigned node,previous=0,previous_end;
    if(!m->active || !m->bytes || !m->start || (m->start&15U) ||
       m->end<m->start || m->end-m->start<16U)return 0;
    node=m->head;previous_end=m->start;
    while(node) {
        unsigned end,next;
        if((node&15U) || node<previous_end || node<m->start ||
           node>m->end-16U || read32(m,node)!=previous)return 0;
        end=read32(m,node+8U);next=read32(m,node+12U);
        if(end<node+16U || end>m->end ||
           (next && (next<end || next<=node)))return 0;
        previous=node;previous_end=end;node=next;
    }
    return 1;
}
static struct task_memory_view *manager(unsigned id)
{return id && id<TASK_MEMORY_LIMIT && managers[id].active?managers+id:0;}
static unsigned find(const struct task_memory_view *m,unsigned body)
{
    unsigned node=m->head;
    while(node){if(body==node+16U)return node;node=read32(m,node+12U);}
    return 0;
}
static void unlink_node(struct task_memory_view *m,unsigned node)
{
    unsigned previous=read32(m,node),next=read32(m,node+12U);
    if(previous)write32(m,previous+12U,next);else m->head=next;
    if(next)write32(m,next,previous);
}
void task_memory_reset(void)
{unsigned i;for(i=0;i<TASK_MEMORY_LIMIT;++i)managers[i].active=0;}
int task_memory_active(unsigned id)
{return manager(id)!=0;}
int task_memory_view(unsigned id,struct task_memory_view *view)
{
    struct task_memory_view *m=manager(id);
    if(!m || !valid(m))return -7;
    {
        volatile struct task_memory_view *out=view;
        out->bytes=m->bytes;out->start=m->start;out->end=m->end;
        out->head=m->head;out->active=m->active;
    }
    return 0;
}
unsigned task_memory_containing(unsigned address)
{
    unsigned i;
    for(i=1;i<TASK_MEMORY_LIMIT;++i)
        if(managers[i].active && address>=managers[i].start && address<=managers[i].end &&
           (address<managers[i].end || (valid(managers+i) && find(managers+i,address))))return i;
    return 0;
}
unsigned task_memory_create(unsigned id,unsigned char *bytes,unsigned start,
                            unsigned length,unsigned initial,unsigned owner)
{
    struct task_memory_view *m;
    unsigned i,end;
    if(!id || id>=TASK_MEMORY_LIMIT)return (unsigned)-1;
    if(!bytes || !start || (start&15U) || length<16U ||
       length>~0U-start || initial>length-16U)return (unsigned)-14;
    if(managers[id].active)return (unsigned)-9;
    end=start+length;
    for(i=1;i<TASK_MEMORY_LIMIT;++i)
        if(managers[i].active && start<managers[i].end && managers[i].start<end)return (unsigned)-9;
    m=managers+id;m->bytes=bytes;m->start=start;m->end=end;m->head=start;m->active=1;
    write32(m,start,0);write32(m,start+4U,owner);
    write32(m,start+8U,start+16U+initial);write32(m,start+12U,0);
    return start+16U;
}
unsigned task_memory_alloc(unsigned id,unsigned mode,unsigned size,unsigned owner)
{
    struct task_memory_view *m=manager(id);
    unsigned previous=0,node,cursor,chosen=0,before=0,after=0,best=~0U,largest=0;
    int space=0;
    if(!m || !valid(m))return (unsigned)-7;
    if(mode>2U)return (unsigned)-1;
    cursor=m->start;node=m->head;
    for(;;) {
        unsigned limit=node?node:m->end;
        if(cursor<=~0U-15U) {
            unsigned at=(cursor+15U)&~15U;
            if(at<=limit && limit-at>=16U) {
                unsigned available=limit-at-16U;
                space=1;if(available>largest)largest=available;
                if(size<=available && (!chosen || mode==2U || available<best)) {
                    chosen=mode==2U?(limit-size-16U)&~15U:at;
                    before=previous;after=node;best=available;
                    if(!mode)break;
                }
            }
        }
        if(!node)break;
        previous=node;cursor=read32(m,node+8U);node=read32(m,node+12U);
    }
    if(!chosen)return (space?0x81000000U:0x82000000U)|largest;
    write32(m,chosen,before);write32(m,chosen+4U,owner);
    write32(m,chosen+8U,chosen+16U+size);write32(m,chosen+12U,after);
    if(before)write32(m,before+12U,chosen);else m->head=chosen;
    if(after)write32(m,after,chosen);
    return chosen+16U;
}
unsigned task_memory_free(unsigned id,unsigned body,unsigned owner)
{
    struct task_memory_view *m=manager(id);unsigned node,next;
    if(!m || !valid(m))return (unsigned)-7;
    if(body){node=find(m,body);if(!node)return (unsigned)-9;unlink_node(m,node);return 0;}
    node=m->head;
    while(node){next=read32(m,node+12U);if(read32(m,node+4U)==owner)unlink_node(m,node);node=next;}
    return 0;
}
unsigned task_memory_resize(unsigned id,unsigned body,unsigned size,unsigned owner)
{
    struct task_memory_view *m=manager(id);unsigned node,next,available;
    if(!m || !valid(m))return (unsigned)-7;
    node=find(m,body);if(!node || (body==owner+16U && size<240U))return (unsigned)-9;
    next=read32(m,node+12U);available=(next?next:m->end)-body;
    if(size>available)return 0x81000000U|available;
    write32(m,node+8U,body+size);return 0;
}
int task_memory_release_task(unsigned id)
{
    struct task_memory_view *m=manager(id);
    if(!m)return 0;
    if(!valid(m))return -7;
    m->active=0;return 0;
}

static unsigned process_node(const struct task_memory_view *m,unsigned process)
{
    unsigned node;
    if(process>~0U-16U)return 0;
    node=find(m,process+16U);
    return node && read32(m,node+8U)-node>=256U?node:0;
}
unsigned task_memory_block_end(unsigned id,unsigned process)
{
    struct task_memory_view *m=manager(id);unsigned node;
    if(!m || !valid(m) || process>~0U-16U)return 0;
    node=find(m,process+16U);return node?read32(m,node+8U):0;
}
unsigned task_memory_parent(unsigned id,unsigned process)
{
    struct task_memory_view *m=manager(id);unsigned node;
    if(!m || !valid(m))return 0;
    node=process_node(m,process);
    return node && read32(m,node+4U)!=process?read32(m,node+4U):0;
}
int task_memory_split(unsigned id,unsigned block,unsigned prefix,unsigned *process)
{
    struct task_memory_view *m=manager(id);unsigned node,end,next,child;
    if(!m || !valid(m))return -7;
    node=find(m,block);
    if(!node || !prefix || (prefix&15U))return -9;
    end=read32(m,node+8U);next=read32(m,node+12U);
    if(prefix>end-block || end-block-prefix<256U)return -9;
    child=block+prefix;
    write32(m,child,node);write32(m,child+4U,read32(m,node+4U));
    write32(m,child+8U,end);write32(m,child+12U,next);
    write32(m,node+8U,child);write32(m,node+12U,child);
    if(next)write32(m,next,child);
    *process=child;return 0;
}
int task_memory_prepare_keep(unsigned id,unsigned process,unsigned requested,unsigned *effective)
{
    struct task_memory_view *m=manager(id);unsigned node,maximum,span;
    if(!m || !valid(m))return -7;
    node=process_node(m,process);if(!node)return -9;
    maximum=(read32(m,node+8U)-node)&~15U;
    span=(requested+271U)&~15U;if(span<256U)span=256U;
    if(span>maximum)span=maximum;
    *effective=span-256U;return 0;
}
int task_memory_finish(unsigned id,unsigned process,int keep,unsigned length)
{
    struct task_memory_view *m=manager(id);unsigned node,end;
    if(!m || !valid(m))return -7;
    node=process_node(m,process);if(!node)return -9;
    if(keep) {
        if(length>~0U-271U || process>~0U-256U-length)return -9;
        end=process+256U+length;if(end>~0U-15U)return -9;
        end=(end+15U)&~15U;if(end>read32(m,node+8U))return -9;
        write32(m,node+8U,end);write32(m,node+4U,process);return 0;
    }
    {
        unsigned p=m->head;
        while(p) {
            unsigned next=read32(m,p+12U);
            if(p!=node && read32(m,p+4U)==process)unlink_node(m,p);
            p=next;
        }
    }
    return (int)task_memory_free(id,process+16U,0);
}
