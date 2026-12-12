/* Original boot MCB list. During INIT, DOS blocks name the current public
 * process as owner. Completed/failed INIT blocks become protected OS storage.
 * A conservative occupied envelope survives DEVICE; holes are deliberately
 * not handed to the later root allocator. */
#include "device_memory.h"
#include "memory_owner.h"
#include "device_arena.h"
#include "layout.h"
static struct memory_arena boot_memory;
static unsigned pool_end,public_end,image_node,enabled,frozen,boot_process_ready;
extern unsigned files_process_id(void) __attribute__((weak));
static unsigned allocation_owner(void)
{unsigned owner=files_process_id?files_process_id():0;return owner?owner:boot_memory.base;}
static unsigned occupied(void)
{
    unsigned p,last=FUMAN_PSP_BASE;
    if(!boot_memory.active)return last;
    if(!mm_valid(&boot_memory))return 0;
    p=boot_memory.base;
    do {
        unsigned end=mm_read(&boot_memory,p+8);
        if(end>last)last=end;
        p=mm_read(&boot_memory,p+12);
    }while(p);
    return last>0xfffffff0U?0:(last+15U)&~15U;
}
void device_memory_configure(unsigned top)
{
    unsigned reserve=DEVICE_ARENA_MIN_APP+DEVICE_ARENA_STACK+DEVICE_ARENA_ATTACH;
    if(boot_memory.active||frozen)return;
    public_end=top;
    pool_end=top>=reserve?(top-reserve)&~15U:0;
}
int device_memory_clamp(unsigned top)
{
    unsigned end,high;
    if(top<DEVICE_ARENA_MIN_APP+DEVICE_ARENA_STACK)return -8;
    end=(top-DEVICE_ARENA_MIN_APP-DEVICE_ARENA_STACK)&~15U;
    if(end>=pool_end){if(top<public_end)public_end=top;return 0;}
    high=occupied();if(!high||end<high)return -8;
    pool_end=end;if(top<public_end)public_end=top;
    if(boot_memory.active)boot_memory.end=end;
    return 0;
}
int device_memory_image_begin(unsigned declared,unsigned *base,unsigned *capacity)
{
    unsigned p,last,end;
    if(!base||!capacity||!declared||enabled||frozen||image_node||
       pool_end>0x1000000U||pool_end<=FUMAN_PSP_BASE+272U)return -8;
    if(!boot_memory.active){
        mm_begin(&boot_memory,(unsigned char *)FUMAN_PSP_BASE,FUMAN_PSP_BASE,pool_end);
        mm_write(&boot_memory,FUMAN_PSP_BASE+8,FUMAN_PSP_BASE+256U);
    }
    if(!mm_valid(&boot_memory))return -7;
    end=occupied();if(!end||end>pool_end||pool_end-end<16U||declared>pool_end-end-16U)return -8;
    last=boot_memory.base;
    while((p=mm_read(&boot_memory,last+12))!=0)last=p;
    /* Append beyond every occupied node: images never reuse discarded holes. */
    p=end;mm_write(&boot_memory,p,last);mm_write(&boot_memory,p+4,0);
    mm_write(&boot_memory,p+8,p+16U+declared);mm_write(&boot_memory,p+12,0);
    mm_write(&boot_memory,last+12,p);image_node=p;
    *base=p+16U;*capacity=pool_end-*base;return 0;
}
void device_memory_init_enter(void){if(image_node&&!frozen)enabled=1;}
unsigned device_memory_boot_process(unsigned environment)
{
    unsigned i,base=boot_memory.base;
    if(!boot_memory.active || !mm_valid(&boot_memory))return 0;
    if(!boot_process_ready){
        /* The anchor's MCB stays intact; its body is an empty OS context.
         * No executable image is claimed by this protected descriptor. */
        for(i=16;i<256;++i)boot_memory.bytes[i]=0;
        mm_write(&boot_memory,base+0x10,environment);
        mm_write(&boot_memory,base+0x20,base+0xe0);
        for(i=0x30;i<=0x38;i+=4)mm_write(&boot_memory,base+i,base+256);
        boot_process_ready=1;
    }
    return base;
}
void device_memory_init_leave(void){enabled=0;}
int device_memory_active(void){return enabled&&!frozen;}
unsigned device_memory_image_capacity(void)
{
    unsigned next;
    if(!image_node||!mm_valid(&boot_memory))return 0;
    next=mm_read(&boot_memory,image_node+12);
    return (next?next:boot_memory.end)-image_node-16U;
}
int device_memory_image_protect(unsigned end)
{
    unsigned capacity=device_memory_image_capacity(),body=image_node+16U;
    if(!image_node || !capacity || end<=body || end-body>capacity)return -13;
    if(end>mm_read(&boot_memory,image_node+8))mm_write(&boot_memory,image_node+8,end);
    return 0;
}
int device_memory_image_finish(unsigned returned_end,int success)
{
    unsigned body=image_node+16U,capacity=device_memory_image_capacity(),end,p;
    enabled=0;
    if(!image_node||!capacity)return -13;
    end=mm_read(&boot_memory,image_node+8);
    if(success){
        if(returned_end<=body||returned_end-body>capacity)return -13;
        end=returned_end;
    }else if(returned_end>body&&returned_end-body<=capacity&&returned_end>end)end=returned_end;
    mm_write(&boot_memory,image_node+8,end);
    /* Every earlier INIT allocation is already protected. Promote the live
     * allocations of this INIT, including those made after SETPDB, so that
     * a later module's MFREE(0) cannot release permanent driver storage. */
    p=mm_read(&boot_memory,boot_memory.base+12);
    while(p){mm_write(&boot_memory,p+4,0);p=mm_read(&boot_memory,p+12);}
    image_node=0;return 0;
}
unsigned device_memory_floor(void)
{unsigned high=occupied();return high?high:pool_end;}
int device_memory_work_view(unsigned current,unsigned *head,unsigned *end,unsigned *system_end)
{
    unsigned node;
    if(!boot_memory.active || !mm_valid(&boot_memory))return 0;
    *head=boot_memory.base;*system_end=mm_read(&boot_memory,boot_memory.base+8);
    node=current<=0xffffffefU?mm_find(&boot_memory,current+16U):0;
    /* The boot context describes the admitted upper RAM boundary, not its
     * small protected MCB extent. Keep workspace reservations outside it. */
    *end=node?(current==boot_memory.base?public_end:mm_read(&boot_memory,node+8)):0;
    return 1;
}
void device_memory_freeze(void){enabled=0;frozen=1;}
unsigned device_memory_malloc(unsigned mode,unsigned size)
{
    if(!device_memory_active())return (unsigned)-7;
    return mm_alloc_owned(&boot_memory,size,mode,allocation_owner());
}
unsigned device_memory_free(unsigned body)
{
    unsigned p;
    if(!device_memory_active())return (unsigned)-9;
    if(!mm_valid(&boot_memory))return (unsigned)-7;
    if(body){p=mm_find(&boot_memory,body);if(!p||!mm_read(&boot_memory,p+4))return (unsigned)-9;}
    return mm_free_owned(&boot_memory,body,allocation_owner());
}
unsigned device_memory_resize(unsigned body,unsigned size)
{
    unsigned p;
    if(!device_memory_active())return (unsigned)-9;
    if(!mm_valid(&boot_memory))return (unsigned)-7;
    p=mm_find(&boot_memory,body);
    if(!p||!mm_read(&boot_memory,p+4))return (unsigned)-9;
    /* This is an ordinary owned block, not the protected bootstrap PSP. */
    return mm_resize(&boot_memory,body,size);
}
