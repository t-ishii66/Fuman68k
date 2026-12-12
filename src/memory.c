#include "resident_core.h"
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
    return 1;
}
static int memory_device_initializing(void)
{return device_memory_active && device_memory_active();}
static unsigned memory_owner(void)
{ unsigned owner=files_process_id();return owner ? owner : ARENA->base; }
unsigned memory_root_begin(unsigned end)
{
    unsigned largest,body;
    if(!initialized) {
        unsigned a=((unsigned)anchor+15U)&~15U;
        unsigned floor=device_application_base ? device_application_base() : FUMAN_PSP_BASE;
        if(resident_begin(&persistent,(unsigned char *)a,a,floor,end))return 0;
        initialized=1;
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
    unsigned process=files_process_id(),effective;
    int status=resident_prepare(&persistent,process,length,&effective);
    if(status)return status;
    keep_process=process;keep_length=effective;
    return 0;
}
void memory_finish(void)
{
    unsigned process=files_process_id();
    if(!process)process=ARENA->base;
    if(!resident_finish(&persistent,process,memory_keep_pending(process),keep_length) && !memory_keep_pending(process)) {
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
{ return mm_process_parent(&persistent,process); }
unsigned dos_malloc(unsigned size)
{ unsigned result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_malloc?device_memory_malloc(0,size):(unsigned)-7;
  else {result=mm_alloc_owned(&persistent,size,0,memory_owner());
        if((int)result>0)exec_forget_memory(result,0);}
  if(os_work_refresh)os_work_refresh();return result; }
unsigned dos_malloc2(unsigned mode,unsigned size)
{ unsigned result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_malloc?device_memory_malloc(mode,size):(unsigned)-7;
  else {result=mm_alloc_owned(&persistent,size,mode,memory_owner());
        if((int)result>0)exec_forget_memory(result,0);}
  if(os_work_refresh)os_work_refresh();return result; }
unsigned dos_mfree(unsigned data)
{ unsigned owner,result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_free?device_memory_free(data):(unsigned)-7;
  else {owner=memory_owner();result=mm_free_owned(&persistent,data,owner);
        if(!result)exec_forget_memory(data,owner);}
  if(os_work_refresh)os_work_refresh();return result; }
/* P0 ordinary owned block only. ADR0/submanager/task semantics stay unsupported. */
unsigned dos_smfree(unsigned data)
{ if(memory_device_initializing())return dos_mfree(data);
  if(!mm_smfree_p0_allowed(&persistent,data,memory_owner()))return (unsigned)-1;
  return dos_mfree(data); }
unsigned dos_setblock(unsigned data,unsigned size)
{ unsigned result;
  if(memory_device_initializing() && os_work_memory_sync && os_work_memory_sync())return (unsigned)-13;
  if(memory_device_initializing())result=device_memory_resize?device_memory_resize(data,size):(unsigned)-7;
  else result=mm_resize_owned(&persistent,data,size,memory_owner());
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
    return resident_split(&persistent,block,prefix,&process);
}
void memory_child_begin(unsigned base,unsigned end)
{
    ARENA->bytes=(unsigned char *)base;ARENA->base=base;
    ARENA->end=end;ARENA->active=1;
}
