/* Independently implemented bounded OS work compatibility view.
 * Reference: X680x0 libc Vol.1 User's Reference, Appendix B, pp116-117
 * (PDF126-127). Its published table explicitly describes unofficial findings,
 * mainly Human68k v2, rather than a vendor-guaranteed interface.
 * Only six field meanings are reflected; no OS code or private data is used.
 * During INIT only, a lone aligned decrease of the boot anchor end may
 * reserve upper memory through a validated runtime callback. Other writes
 * remain invalid. Never follow a view pointer.
 */
#include "os_work.h"
#include "layout.h"
#include <stdint.h>
extern unsigned files_process_id(void);
extern int memory_work_view(unsigned,unsigned *,unsigned *,unsigned *);
extern unsigned device_runtime_last_header(void);
extern int device_runtime_lower_limit(unsigned) __attribute__((weak));
typedef char os_work_after_dos_vectors[
 (FUMAN_DOS_VECTORS+4UL*FUMAN_DOS_VECTOR_COUNT<=OS_WORK_BASE)?1:-1];
typedef char os_work_before_boot_sector[(OS_WORK_BASE+OS_WORK_BYTES<=0x2000UL)?1:-1];
typedef char os_work_longword_alignment[(OS_WORK_BASE&3UL)?-1:1];
typedef char os_work_unsigned_longword[(sizeof(unsigned)==4)?1:-1];
static const unsigned offsets[6]={0,4,0x1c,0x20,0x24,0x28};
static unsigned expected[6],published,tracking,tampered,busy;
/* Long-aligned, big-endian public slot, separate from authoritative FILES. */
static union {unsigned alignment;unsigned char bytes[4];} current_slot
 __attribute__((aligned(4)));
typedef char os_work_slot_longword_alignment[(__alignof__(current_slot)>=4)?1:-1];
#ifndef __m68k__
/* Host tests use guest bytes and a virtual address, never truncate host ptrs. */
static unsigned char host_region[OS_WORK_BYTES+32];
#define HOST_SLOT_ADDRESS 0x50000U
#endif
static volatile unsigned char *work_bytes(void)
{
#ifdef __m68k__
 return (volatile unsigned char *)OS_WORK_BASE;
#else
 return host_region+16;
#endif
}
static unsigned slot_address(void)
{
#ifdef __m68k__
 return (unsigned)(uintptr_t)current_slot.bytes;
#else
 return HOST_SLOT_ADDRESS;
#endif
}
static unsigned read_long(const volatile unsigned char *p)
{
#ifdef __m68k__
 /* Every work field and the dedicated slot is longword aligned. An IRQ can
  * run between 68000 instructions, not between the bus cycles of this load. */
 return *(const volatile unsigned *)p;
#else
 return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3];
#endif
}
static void write_long(volatile unsigned char *p,unsigned v)
{
#ifdef __m68k__
 *(volatile unsigned *)p=v;
#else
 p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v;
#endif
}
/* Snapshot all public fields before invoking a callback or replacing bytes.
 * The slot is data to compare, never a pointer to follow. */
static void check_publication(void)
{
 unsigned observed[6],slot,i,other=0;
 volatile unsigned char *p=work_bytes();
 for(i=0;i<6;++i)observed[i]=read_long(p+offsets[i]);
 slot=read_long(current_slot.bytes);
 for(i=1;i<6;++i)if(observed[i]!=expected[i])other=1;
 if(slot!=expected[1])other=1;
 if(!tracking || (!other && observed[0]==expected[0]))return;
 if(!tampered && !other && expected[1] && expected[1]==expected[3] &&
    observed[0]<expected[0] && !(observed[0]&15U) &&
    device_runtime_lower_limit && !device_runtime_lower_limit(observed[0]))return;
 tampered=1;
}
static void publish(void)
{
 unsigned head=0,end=0,system_end=0,current=files_process_id(),i;
 if(memory_work_view(current,&head,&end,&system_end)!=1)head=end=system_end=0;
 expected[0]=end;expected[1]=current;expected[2]=device_runtime_last_header();
 expected[3]=head;expected[4]=system_end;expected[5]=slot_address();
 write_long(current_slot.bytes,current);
 for(i=0;i<6;++i)write_long(work_bytes()+offsets[i],expected[i]);
 published=1;
}
/* Call before DOS memory mutations as well as at INIT completion. The
 * runtime callback validates and commits its authoritative ceilings together. */
int os_work_memory_sync(void)
{
 int result;
 if(busy){busy=2;if(tracking)tampered=1;return -13;}
 busy=1; /* A reentrant caller changes this to2 and fails both calls. */
 if(published)check_publication();
 publish();
 result=(busy==2 || (tracking&&tampered))?-13:0;
 busy=0;return result;
}
void os_work_refresh(void){(void)os_work_memory_sync();}
void os_work_task_select(unsigned current)
{
#ifdef __m68k__
 unsigned end=0;
 extern unsigned task_ram_end(void);
 unsigned ceiling=task_ram_end();
 if(!published){publish();return;}
 /* The scheduler owns the PSP selection. Do not walk the entire shared
  * allocation list from a millisecond IRQ: mutations publish its common
  * head/extent fields through the normal checked allocator path. */
 if(ceiling>=16U && current>=FUMAN_PSP_BASE && !(current&15U) && current<=ceiling-16U){
  end=*(const volatile unsigned *)(uintptr_t)(current+8U);
  if(end<current+16U || end>ceiling)end=0;
 }
 expected[0]=end;expected[1]=current;
 write_long(current_slot.bytes,current);
 write_long(work_bytes(),end);write_long(work_bytes()+4,current);
#else
 (void)current;os_work_refresh();
#endif
}
void os_work_init_begin(void)
{
 if(busy){busy=2;if(tracking)tampered=1;return;}
 if(tracking){os_work_refresh();return;}
 busy=1;tracking=1;tampered=0;publish();busy=0;
}
int os_work_init_end(void)
{
 int result;
 if(busy){busy=2;if(tracking)tampered=1;return -13;}
 result=os_work_memory_sync();
 tracking=0;tampered=0;return result;
}
