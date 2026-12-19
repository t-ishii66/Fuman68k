/* Platform glue for independently implemented DOS background tasks. */
#include "tasks.h"
#include "task_switch.h"
#include "memory.h"
#include "files.h"
#include "terminal_bridge.h"
extern unsigned indos_suspend(void);
extern void indos_resume(unsigned);
extern unsigned indos_level(void);
extern void files_task_process_select(unsigned);
extern void exec_task_abandon(unsigned);
extern void exec_forget_memory(unsigned,unsigned);
struct runtime {
    unsigned arena[4],active,environment,owner,root_stack,root_process;
};
static struct runtime saved[TASK_LIMIT];
/* The scheduler guard remains set while copying file contexts. Keep MFP
 * receive IRQs (level 6) and SCC mouse IRQs (level 5) serviceable; a 68000 byte serial receiver cannot
 * tolerate a millisecond-scale all-interrupts-masked snapshot. Nested timer
 * callbacks only advance time and never switch or mutate task records. */
static unsigned session_interrupts(void)
{
    unsigned short previous,enabled;
    __asm__ volatile("move.w %%sr,%0":"=d"(previous));
    enabled=(unsigned short)((previous&~0x0700U)|0x0400U);
    __asm__ volatile("move.w %0,%%sr"::"d"(enabled):"cc","memory");
    return previous;
}
static void session_interrupts_restore(unsigned previous)
{__asm__ volatile("move.w %0,%%sr"::"d"((unsigned short)previous):"cc","memory");}
void *task_address(uint32_t address,uint32_t bytes,int write)
{
    unsigned end=task_ram_end();(void)write;
    if(address<0x40000U||address>end||bytes>end-address)return 0;
    return (void *)(uintptr_t)address;
}
uint32_t task_address_value(const void *p){return (uint32_t)(uintptr_t)p;}
uint32_t task_current_usp(void)
{unsigned value;__asm__ volatile("move.l %%usp,%0":"=a"(value));return value;}
unsigned task_runtime_process(void){return files_process_id();}
unsigned task_runtime_dos_level(void){return indos_level();}
static void save_runtime(unsigned id,int files)
{
    unsigned i;for(i=0;i<4;++i)saved[id].arena[i]=((volatile unsigned *)0x3040UL)[i];
    saved[id].active=*(volatile unsigned *)0x3074UL;
    saved[id].environment=*(volatile unsigned *)0x3078UL;
    saved[id].root_stack=*(volatile unsigned *)0x3010UL;
    saved[id].root_process=*(volatile unsigned *)0x3014UL;
    saved[id].owner=files_process_id();
    if(files){unsigned sr=session_interrupts();(void)files_session_save(id);session_interrupts_restore(sr);}
}
static void load_runtime(unsigned id,int files)
{
    unsigned i;for(i=0;i<4;++i)((volatile unsigned *)0x3040UL)[i]=saved[id].arena[i];
    *(volatile unsigned *)0x3074UL=saved[id].active;
    *(volatile unsigned *)0x3078UL=saved[id].environment;
    *(volatile unsigned *)0x3010UL=saved[id].root_stack;
    *(volatile unsigned *)0x3014UL=saved[id].root_process;
    files_task_process_select(saved[id].owner);
    if(files){unsigned sr=session_interrupts();(void)files_session_load(id);session_interrupts_restore(sr);}
}
void task_runtime_save(unsigned id){save_runtime(id,1);}
void task_runtime_load(unsigned id){load_runtime(id,1);}
void task_runtime_switch(unsigned from,unsigned to)
{
 int copy_files=!files_session_is_current(to);
 save_runtime(from,copy_files);load_runtime(to,copy_files);
}
void task_runtime_new(unsigned id,unsigned owner)
{task_runtime_save(id);saved[id].active=0;saved[id].owner=owner;}
void task_runtime_release(unsigned id){terminal_bridge_task_release(id);(void)files_session_destroy(id);exec_task_abandon(saved[id].active);saved[id].active=0;(void)memory_task_release(id);}
void task_runtime_free_process(unsigned owner){(void)memory_task_process_release(owner);exec_forget_memory(0,owner);exec_forget_memory(owner+16,0);}
void task_runtime_idle(void){__asm__ volatile("stop #0x2000\n\tori.w #0x0700,%%sr":::"memory");}
void task_runtime_cooperate(void)
{unsigned state=indos_suspend();task_switch_cooperate();indos_resume(state);}
