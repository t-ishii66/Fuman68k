#include "resident_core.h"
#include "memory.h"
#include "task_memory.h"
#include "memory_smfree_p0.h"
#include "layout.h"
/* The legacy low-memory diagnostic view follows the active root/child.
 * The persistent allocator itself lives in kernel BSS, across root RUNs. */
#define ARENA ((struct memory_arena *)0x3040UL)
static unsigned char anchor[271];
static struct memory_arena persistent;
static unsigned initialized, keep_process, keep_length, last_root_keep;
extern unsigned files_process_id(void);
extern void exec_forget_memory(unsigned body,unsigned owner);
extern unsigned device_application_base(void) __attribute__((weak));
extern int device_memory_active(void) __attribute__((weak));
extern unsigned device_memory_malloc(unsigned,unsigned) __attribute__((weak));
extern unsigned device_memory_free(unsigned) __attribute__((weak));
extern unsigned device_memory_resize(unsigned,unsigned) __attribute__((weak));
extern int device_memory_work_view(unsigned,unsigned *,unsigned *,unsigned *) __attribute__((weak));
extern void os_work_refresh(void) __attribute__((weak));
extern int os_work_memory_sync(void) __attribute__((weak));
extern unsigned task_current_id(void);
extern int task_id_valid(unsigned);
extern int task_id_error(unsigned);
extern unsigned tasks_current_process(void);
extern int task_kill_request(unsigned);
extern void tasks_process_exiting(unsigned,int) __attribute__((weak));
static unsigned manager_binding[TASK_MEMORY_LIMIT];
static unsigned current_manager(void)
{
    unsigned id=task_current_id();
    return id<TASK_MEMORY_LIMIT && task_memory_active(manager_binding[id])?manager_binding[id]:0;
}
static unsigned backing_manager(unsigned body)
{
    unsigned id;struct task_memory_view view;
    for(id=1;id<TASK_MEMORY_LIMIT;++id)
        if(task_memory_active(id) && !task_memory_view(id,&view) && view.start==body)return id;
    return 0;
}
static unsigned process_manager(unsigned process)
{return process<=~0U-16U?task_memory_containing(process+16U):0;}
static unsigned main_free_owned(unsigned body,unsigned owner)
{
    unsigned node,next;
    if(body)return backing_manager(body)?(unsigned)-9:mm_free_owned(&persistent,body,owner);
    if(!mm_valid(&persistent))return (unsigned)-7;
    node=mm_read(&persistent,persistent.base+12U);
    while(node){next=mm_read(&persistent,node+12U);
        if(mm_read(&persistent,node+4U)==owner && !backing_manager(node+16U))mm_free(&persistent,node+16U);
        node=next;}
    return 0;
}
int memory_work_view(unsigned current,unsigned *head,unsigned *end,unsigned *system_end)
{
    unsigned node;
    *head=*end=*system_end=0;
    if(!initialized)return device_memory_work_view?
        device_memory_work_view(current,head,end,system_end):0;
    if(!mm_valid(&persistent))return 0;
    *head=persistent.base;*system_end=mm_read(&persistent,persistent.base+8);
    node=current<=0xffffffefU?mm_find(&persistent,current+16U):0;
    *end=node?mm_read(&persistent,node+8):0;
    if(process_manager(current))*end=task_memory_block_end(process_manager(current),current);
    return 1;
}
static int memory_device_initializing(void)
{return device_memory_active && device_memory_active();}
static unsigned memory_owner(void)
{ unsigned owner=tasks_current_process();if(!owner)owner=files_process_id();return owner ? owner : ARENA->base; }
unsigned memory_root_begin(unsigned end)
{
    unsigned largest,body;
    if(!initialized) {
        unsigned a=((unsigned)anchor+15U)&~15U;
        unsigned floor=device_application_base ? device_application_base() : FUMAN_PSP_BASE;
        if(resident_begin(&persistent,(unsigned char *)a,a,floor,end))return 0;
        task_memory_reset();initialized=1;
    }
    if(persistent.end!=end)return 0;
    largest=mm_alloc_owned(&persistent,~0U,0,0);
    if((largest&0xff000000U)!=0x81000000U || (largest&0xffffffU)<240)return 0;
    body=mm_alloc_owned(&persistent,largest&0xffffffU,0,0);
    if((int)body<=0)return 0;
    ARENA->bytes=(unsigned char *)(body-16);ARENA->base=body-16;
    ARENA->end=end;ARENA->active=1;last_root_keep=0;
    return body-16;
}
unsigned memory_block_end(unsigned process)
{
    unsigned p;
    unsigned manager=process_manager(process);
    if(manager)return task_memory_block_end(manager,process);
    if(!mm_valid(&persistent))return 0;
    p=mm_find(&persistent,process+16);
    return p ? mm_read(&persistent,p+8) : 0;
}
void memory_root_cancel(unsigned process)
{
    resident_finish(&persistent,process,0,0);
    ARENA->active=0;
}
int memory_keep_pending(unsigned process)
{ return keep_process && keep_process==process; }
int memory_prepare_keeppr(unsigned length)
{
    unsigned process=memory_owner(),effective;
    unsigned manager=process_manager(process);
    int status=manager?task_memory_prepare_keep(manager,process,length,&effective):resident_prepare(&persistent,process,length,&effective);
    if(status)return status;
    keep_process=process;keep_length=effective;
    return 0;
}
void memory_finish(void)
{
    unsigned process=memory_owner();
    unsigned manager;
    if(tasks_process_exiting)tasks_process_exiting(process,memory_keep_pending(process));
    manager=process_manager(process);
    if(!(manager?task_memory_finish(manager,process,memory_keep_pending(process),keep_length):resident_finish(&persistent,process,memory_keep_pending(process),keep_length)) && !memory_keep_pending(process)) {
        exec_forget_memory(0,process);exec_forget_memory(process+16,0);
    }
    if(keep_process==process)keep_process=0;
}
void memory_root_finish(void)
{
    last_root_keep=memory_keep_pending(ARENA->base);
    memory_finish();ARENA->active=0;
}
unsigned memory_root_kept(void) { return last_root_keep; }
unsigned memory_process_parent(unsigned process)
{
    unsigned manager=process_manager(process),parent;
    if(!manager)return mm_process_parent(&persistent,process);
    parent=task_memory_parent(manager,process);
    return parent && memory_block_end(parent)>=parent+256U?parent:0;
}
unsigned dos_malloc(unsigned size)
{ unsigned result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_malloc?device_memory_malloc(0,size):(unsigned)-7;
  else {unsigned manager=current_manager();result=manager?task_memory_alloc(manager,0,size,memory_owner()):mm_alloc_owned(&persistent,size,0,memory_owner());
        if((int)result>0)exec_forget_memory(result,0);}
  if(os_work_refresh)os_work_refresh();return result; }
unsigned dos_malloc2(unsigned mode,unsigned size)
{ unsigned result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_malloc?device_memory_malloc(mode,size):(unsigned)-7;
  else {unsigned manager=current_manager();result=manager?task_memory_alloc(manager,mode,size,memory_owner()):mm_alloc_owned(&persistent,size,mode,memory_owner());
        if((int)result>0)exec_forget_memory(result,0);}
  if(os_work_refresh)os_work_refresh();return result; }
unsigned dos_mfree(unsigned data)
{ unsigned owner,result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_free?device_memory_free(data):(unsigned)-7;
  else {unsigned manager=data?task_memory_containing(data):current_manager();owner=memory_owner();result=manager?task_memory_free(manager,data,owner):main_free_owned(data,owner);
        if(!result)exec_forget_memory(data,owner);}
  if(os_work_refresh)os_work_refresh();return result; }
unsigned dos_setblock(unsigned data,unsigned size)
{ unsigned result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_resize?device_memory_resize(data,size):(unsigned)-7;
  else {unsigned manager=task_memory_containing(data);result=manager?task_memory_resize(manager,data,size,memory_owner()):backing_manager(data)?(unsigned)-9:mm_resize_owned(&persistent,data,size,memory_owner());}
  if(os_work_refresh)os_work_refresh();return result; }
void memory_save(struct memory_arena *saved)
{ saved->bytes=ARENA->bytes;saved->base=ARENA->base;
  saved->end=ARENA->end;saved->active=ARENA->active; }
void memory_restore(const struct memory_arena *saved)
{ ARENA->bytes=saved->bytes;ARENA->base=saved->base;
  ARENA->end=saved->end;ARENA->active=saved->active; }
int memory_child_split(unsigned block,unsigned prefix)
{
    unsigned process;
    unsigned manager=task_memory_containing(block);
    return manager?task_memory_split(manager,block,prefix,&process):resident_split(&persistent,block,prefix,&process);
}
void memory_child_begin(unsigned base,unsigned end)
{
    ARENA->bytes=(unsigned char *)base;ARENA->base=base;
    ARENA->end=end;ARENA->active=1;
}

int memory_task_inherit(unsigned id,unsigned parent)
{
    if(id>=TASK_MEMORY_LIMIT || parent>=TASK_MEMORY_LIMIT || task_memory_active(id))return -9;
    manager_binding[id]=task_memory_active(parent)?parent:manager_binding[parent];return 0;
}
unsigned dos_smalloc(unsigned mode,unsigned size)
{
    unsigned result;
    size&=0xffffffU;
    if(memory_device_initializing())return device_memory_malloc?device_memory_malloc(mode,size):(unsigned)-7;
    result=mm_alloc_owned(&persistent,size,mode,memory_owner());
    if((int)result>0)exec_forget_memory(result,0);
    if(os_work_refresh)os_work_refresh();return result;
}
unsigned dos_sprocess(unsigned id,unsigned start,unsigned length,unsigned initial)
{
    unsigned p,result,owner=memory_owner();
    if(!id || !task_id_valid(id) || id>=TASK_MEMORY_LIMIT)return (unsigned)task_id_error(id);
    if(length<16U || initial>length-16U || start>~0U-length)return (unsigned)-14;
    if(!mm_valid(&persistent))return (unsigned)-7;
    p=mm_find(&persistent,start);
    /* A live main allocation is the backing object. Arbitrary subranges and
     * PSP descriptors are rejected rather than overwriting unrelated state. */
    if(!p || p==persistent.base || p==owner || mm_read(&persistent,p+4U)!=owner ||
       length>mm_read(&persistent,p+8U)-start)return (unsigned)-9;
    result=task_memory_create(id,persistent.bytes+(start-persistent.base),start,length,initial,owner);
    if((int)result>0){manager_binding[id]=id;exec_forget_memory(start,0);}
    if(os_work_refresh)os_work_refresh();return result;
}
static unsigned view_read(const struct task_memory_view *v,unsigned p)
{
    const unsigned char *b=v->bytes+(p-v->start);
    return ((unsigned)b[0]<<24)|((unsigned)b[1]<<16)|((unsigned)b[2]<<8)|b[3];
}
static int resident_owner(const struct task_memory_view *v,unsigned owner)
{
    unsigned p;
    if(owner>~0U-256U)return 0;
    if(owner>=v->start && owner<=v->end && v->end-owner>=256U) {
        p=v->head;
        while(p){if(p==owner)return view_read(v,p+4U)==p && view_read(v,p+8U)-p>=256U;p=view_read(v,p+12U);}
    }
    p=mm_find(&persistent,owner+16U);
    return p && mm_read(&persistent,p+4U)==owner && mm_read(&persistent,p+8U)-p>=256U;
}
int memory_task_release(unsigned id)
{
    struct task_memory_view v;
    unsigned outer,previous,next,p,last,owner,i;
    if(!id || id>=TASK_MEMORY_LIMIT)return -1;
    if(!task_memory_active(id)){manager_binding[id]=0;return 0;}
    if(task_memory_view(id,&v) || !mm_valid(&persistent))return -7;
    outer=mm_find(&persistent,v.start);
    if(!outer || outer==persistent.base || v.end>mm_read(&persistent,outer+8U))return -9;
    previous=mm_read(&persistent,outer);next=mm_read(&persistent,outer+12U);
    /* Discard nonresident nodes while the main list is still unchanged;
     * classification can refer to a resident owner anywhere in that list. */
    p=v.head;
    while(p) {
        unsigned following=view_read(&v,p+12U);owner=view_read(&v,p+4U);
        if(!resident_owner(&v,owner)) {
            unsigned status=task_memory_free(id,p+16U,0);if(status)return (int)status;
        }
        p=following;
    }
    if(task_memory_view(id,&v))return -7;
    if(task_memory_release_task(id))return -7;
    last=previous;p=v.head;
    if(p){mm_write(&persistent,previous+12U,p);mm_write(&persistent,p,previous);
        while(p){last=p;p=view_read(&v,p+12U);}}
    mm_write(&persistent,last+12U,next);if(next)mm_write(&persistent,next,last);
    for(i=1;i<TASK_MEMORY_LIMIT;++i)if(manager_binding[i]==id)manager_binding[i]=0;
    exec_forget_memory(v.start,0);
    return mm_valid(&persistent)?0:-7;
}
int memory_task_process_release(unsigned process)
{
    unsigned id;struct task_memory_view v;
    for(id=1;id<TASK_MEMORY_LIMIT;++id)
        if(task_memory_active(id) && !task_memory_view(id,&v)) {
            unsigned p=mm_find(&persistent,v.start);
            if(p && mm_read(&persistent,p+4U)==process){int status=memory_task_release(id);if(status)return status;}
        }
    return process_manager(process)?task_memory_finish(process_manager(process),process,0,0):resident_finish(&persistent,process,0,0);
}
static int owner_descends(unsigned owner,unsigned ancestor)
{
    unsigned hops=(persistent.end-persistent.base)/16U;
    while(owner && hops--) {
        unsigned parent;
        if(owner==ancestor)return 1;
        parent=memory_process_parent(owner);if(!parent || parent==owner)return 0;
        owner=parent;
    }
    return 0;
}
static int has_owned_nodes(unsigned owner)
{
    unsigned p,id;struct task_memory_view v;
    p=mm_read(&persistent,persistent.base+12U);
    while(p){if(p!=owner && mm_read(&persistent,p+4U)==owner)return 1;p=mm_read(&persistent,p+12U);}
    for(id=1;id<TASK_MEMORY_LIMIT;++id)if(task_memory_active(id)) {
        if(task_memory_view(id,&v))return 1;
        p=v.head;while(p){if(p!=owner && view_read(&v,p+4U)==owner)return 1;p=view_read(&v,p+12U);}
    }
    return 0;
}
unsigned dos_smfree(unsigned body)
{
    unsigned id=backing_manager(body),result;
    if(memory_device_initializing())return dos_mfree(body);
    if(id)return (unsigned)task_kill_request(id);
    if(!body) {
        unsigned p,next,owner=memory_owner(),again;
        struct task_memory_view v;
        if(!mm_valid(&persistent))return (unsigned)-7;
        /* Release suballocations before their owner descriptors, so ancestry
         * remains available while resolving the complete owned subtree. */
        do {
            again=0;
            for(id=1;id<TASK_MEMORY_LIMIT;++id)if(task_memory_active(id)) {
                if(task_memory_view(id,&v))return (unsigned)-7;
                p=v.head;
                while(p){next=view_read(&v,p+12U);
                    if(p!=owner && owner_descends(view_read(&v,p+4U),owner) && !has_owned_nodes(p)) {
                        result=task_memory_free(id,p+16U,0);if(result)return result;again=1;
                    }
                    p=next;
                }
            }
        }while(again);
        /* Protected manager backing is released only after the scheduler has
         * left all affected task stacks. Request every relevant group first. */
        p=mm_read(&persistent,persistent.base+12U);
        while(p){next=mm_read(&persistent,p+12U);
            if(p!=owner && owner_descends(mm_read(&persistent,p+4U),owner) &&
               (id=backing_manager(p+16U))!=0) {
                result=(unsigned)task_kill_request(id);if(result)return result;
            }
            p=next;
        }
        do {
            again=0;p=mm_read(&persistent,persistent.base+12U);
            while(p){next=mm_read(&persistent,p+12U);
                if(p!=owner && !backing_manager(p+16U) &&
                   owner_descends(mm_read(&persistent,p+4U),owner) && !has_owned_nodes(p)) {
                    result=mm_free(&persistent,p+16U);if(result)return result;again=1;
                }
                p=next;
            }
        }while(again);
        if(os_work_refresh)os_work_refresh();return 0;
    }
    result=dos_mfree(body);return result;
}
