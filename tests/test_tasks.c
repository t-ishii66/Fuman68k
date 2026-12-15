/* Independent host checks for public task buffers and the Fuman scheduler.
 * Register frames are big-endian guest bytes even on little-endian hosts.
 * No returned opaque task pointers are followed. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/tasks.h"
#include "../src/task_switch.h"
#define BASE 0x100000U
#define BYTES 0x100000U
#define MAIN_OWNER (BASE+0x3000U)
static unsigned char ram[BYTES];
static unsigned char *active;
static unsigned runtime_owner,owners[TASK_LIMIT],released[TASK_LIMIT];
static unsigned saves,loads,new_count,freed,idles,timer_starts,timer_stops;
static int timer_error;
static unsigned runtime_dos_level;
static void p16(unsigned char *p,unsigned x){p[0]=(unsigned char)(x>>8);p[1]=(unsigned char)x;}
static void p32(unsigned char *p,uint32_t x){p[0]=(unsigned char)(x>>24);p[1]=(unsigned char)(x>>16);p[2]=(unsigned char)(x>>8);p[3]=(unsigned char)x;}
static uint32_t r32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static unsigned r16(const unsigned char *p){return (unsigned)p[0]<<8|p[1];}
void *task_address(uint32_t a,uint32_t n,int writing)
{(void)writing;if(a<BASE||n>BYTES||a-BASE>BYTES-n)return NULL;return ram+(a-BASE);}
uint32_t task_address_value(const void *p)
{uintptr_t a=(uintptr_t)p,b=(uintptr_t)ram;return a>=b&&a-b<=BYTES?BASE+(uint32_t)(a-b):0;}
uint32_t task_current_usp(void){return r32(active);}
unsigned task_runtime_process(void){return runtime_owner;}
unsigned task_runtime_dos_level(void){return runtime_dos_level;}
void task_runtime_save(unsigned id){assert(id<TASK_LIMIT);owners[id]=runtime_owner;++saves;}
void task_runtime_load(unsigned id){assert(id<TASK_LIMIT);runtime_owner=owners[id];++loads;}
void task_runtime_release(unsigned id){assert(id<TASK_LIMIT);++released[id];}
void task_runtime_free_process(unsigned owner){assert(owner!=MAIN_OWNER);++freed;}
void task_runtime_new(unsigned id,unsigned owner){assert(id<TASK_LIMIT);owners[id]=owner;++new_count;}
void task_runtime_idle(void){assert(++idles<1000);tasks_clock_tick();}
void task_runtime_cooperate(void){}
int task_timer_start(void){++timer_starts;return timer_error;}
int task_timer_stop(void){++timer_stops;return 0;}
static unsigned call(unsigned op,const unsigned char *a)
{unsigned d=dos_tasks(op,a,active+8);p32(active+4,d);return d;}
static void setup(int configured)
{
    tasks_initialize(BASE+BYTES);memset(ram,0xa5,sizeof ram);
    memset(owners,0,sizeof owners);memset(released,0,sizeof released);
    runtime_owner=MAIN_OWNER;owners[0]=runtime_owner;saves=loads=new_count=freed=idles=0;runtime_dos_level=0;
    active=task_address(BASE+0xf0000,78,1);memset(active,0,78);
    p32(active,BASE+0xe0000);p32(active+74,BASE+0x10000);timer_error=0;
    if(configured){const unsigned char line[]="PROCESS=4 3 1";assert(tasks_config_line(line,sizeof line-1)==1);assert(tasks_config_finish()==0);}
}
static unsigned nameaddr(unsigned index){return BASE+0x100+index*32;}
static unsigned boxaddr(unsigned index){return BASE+0x800+index*32;}
static unsigned dataaddr(unsigned index){return BASE+0x1000+index*64;}
static void receive_ready(unsigned index,unsigned capacity)
{unsigned char *b=task_address(boxaddr(index),12,1);p32(b,capacity);p32(b+4,dataaddr(index));p16(b+8,0x7777);p16(b+10,0xffff);}
static unsigned open_worker(unsigned index,const char *name,unsigned count,unsigned sr,unsigned timeout)
{
    unsigned char a[28];unsigned old=runtime_owner,result;
    strcpy(task_address(nameaddr(index),16,1),name);receive_ready(index,16);
    p32(a,nameaddr(index));p16(a+4,count);p32(a+6,BASE+0x20000+index*0x1000);
    p32(a+10,BASE+0x40000+index*0x2000);p16(a+14,sr);p32(a+16,BASE+0x10000);
    p32(a+20,boxaddr(index));p32(a+24,timeout);
    /* Model registration by a resident child, then restore foreground owner. */
    runtime_owner=BASE+0x4000+index*0x100;result=call(0xfff8,a);runtime_owner=old;return result;
}
static unsigned get(unsigned id,unsigned char **out)
{
    unsigned char a[6];unsigned char *p=task_address(BASE+0x2000,118,1);
    p[0]=p[117]=0x5a;p16(a,id);p32(a+2,BASE+0x2001);
    unsigned result=call(0xfffa,a);assert(p[0]==0x5a&&p[117]==0x5a);*out=p+1;return result;
}
static unsigned send(unsigned from,unsigned to,unsigned command,unsigned source,unsigned length)
{unsigned char a[14];p16(a,from);p16(a+2,to);p16(a+4,command);p32(a+6,source);p32(a+10,length);return call(0xfffd,a);}
static void yield(void){(void)call(0xffff,NULL);active=tasks_return(active);}
static void sleep_now(unsigned duration)
{unsigned char a[4];p32(a,duration);(void)call(0xfffc,a);active=tasks_return(active);}
static void suspend(unsigned id)
{unsigned char a[2];p16(a,id);assert(call(0xfffb,a)==0);}
static void test_config_registration_query(void)
{
    unsigned char *p;setup(0);assert(!task_id_valid(0));assert(call(0xfffe,NULL)==(unsigned)-1);
    const unsigned char bad[]="PROCESS=1 2 1",good[]="process = 4 3 1";
    assert(tasks_config_line(bad,sizeof bad-1)<0);assert(tasks_config_line(good,sizeof good-1)==1);
    assert(tasks_config_line(good,sizeof good-1)<0);assert(tasks_config_finish()==0);
    assert(task_id_valid(0)&&task_current_id()==0);
    unsigned id=open_worker(1,"WORKER",0,0,0);assert(id==1);
    assert(get(id,&p)==id&&p[4]==0xff&&p[5]==2&&p[6]==2);
    assert(r32(p+8)==BASE+0x4100&&r32(p+12)==BASE+0x21000);
    for(unsigned i=16;i<76;++i)assert(p[i]==0);
    assert(r16(p+76)==0&&r32(p+78)==BASE+0x10000&&r32(p+82)==BASE+0x42000);
    assert(r32(p+92)==boxaddr(1)&&!strcmp((char *)p+96,"WORKER")&&r32(p+112)==0);
    for(unsigned i=103;i<112;++i)assert(p[i]==0); /* Name tail after NUL is deterministic. */
    assert(open_worker(2,"WORKER",2,0,0)==(unsigned)-27);
    memset(p,0,116);strcpy((char *)p+96,"WORKER");assert(get(0xffff,&p)==id);
    assert(get(0xfffe,&p)==0); /* Fuman main descriptor; its name is not a Human naming claim. */
    assert(get(0x7fff,&p)==0xffff0003U);
    assert(open_worker(2,"SECOND",1,0x2000,0)==2);assert(get(2,&p)==2&&p[6]==2&&r16(p+76)==0x2000);
    assert(open_worker(3,"THIRD",255,0,0)==3);assert(get(3,&p)==3&&p[6]==255);
    assert(open_worker(4,"FULL",2,0,0)==(unsigned)-29);
}
static void test_missing_id_and_self_suspend(void)
{
    unsigned char *p,a[2];setup(1);
    /* An in-range but unregistered ID uses the same ID error as an overflow. */
    assert(get(1,&p)==0xffff0003U);p16(a,1);
    assert(call(0xfffb,a)==0xffff0003U);
    unsigned id=open_worker(1,"SELF",2,0,0);
    p16(a,0);assert(call(0xfffb,a)==(unsigned)-1);
    assert(get(0,&p)==0&&p[4]==0); /* Foreground must remain ready. */
    assert(send(0,id,0xfffb,0,0)==0);yield();assert(task_current_id()==id);
    p16(a,id);assert(call(0xfffb,a)==(unsigned)-1);
    assert(get(id,&p)==id&&p[4]==0); /* Background must remain ready too. */
    yield();assert(task_current_id()==0);
    tasks_process_exiting(BASE+0x4100,0);
    assert(get(id,&p)==0xffff0003U);p16(a,id);
    assert(call(0xfffb,a)==0xffff0003U);
    assert(send(0,id,0xfffb,0,0)==0xffff0003U);
}
static void test_ipc_bounds(void)
{
    unsigned char *b,*d;setup(1);unsigned id=open_worker(1,"IPC",2,0,0);
    b=task_address(boxaddr(1),12,1);d=task_address(dataaddr(1)-1,18,1);memset(d,0x6a,18);
    memcpy(task_address(BASE+0x1800,4,1),"DATA",4);
    unsigned char before[12];memcpy(before,b,12);
    assert(send(0,id,0x1234,BASE+0x1800,17)==0x80000010U);assert(!memcmp(before,b,12));
    assert(send(0,id,0x1234,BASE+0x1800,4)==0);assert(r32(b)==4&&r16(b+8)==0x1234&&r16(b+10)==0);
    assert(!memcmp(d+1,"DATA",4)&&d[0]==0x6a&&d[5]==0x6a&&d[17]==0x6a);
    memcpy(before,b,12);assert(send(0,id,0x2222,BASE+0x1800,4)==(unsigned)-28);assert(!memcmp(before,b,12));
    assert(send(0,id,0xfffb,0xdeadbeef,0xffffffffU)==0);assert(!memcmp(before,b,12));
    receive_ready(1,0);assert(send(0,id,0x123,0,0)==0&&r32(b)==0);
    assert(send(0,0x7fff,0,0,0)==0xffff0003U);
}
static void test_switch_and_safe_boundaries(void)
{
    setup(1);unsigned id=open_worker(1,"SWITCH",2,0,0);unsigned char *main_frame=active;
    for(unsigned i=0;i<14;++i)p32(active+16+4*i,0x11220000U+i);
    unsigned char before[62];memcpy(before,active+16,62);
    assert(send(0,id,0xfffb,0,0)==0);
    p16(active+12,1);(void)call(0xffff,NULL);assert(tasks_return(active)==main_frame&&task_current_id()==0);
    p16(active+12,0);active=tasks_return(active);assert(task_current_id()==id&&active!=main_frame);
    assert(r32(active)==BASE+0x21000&&r16(active+72)==0&&r32(active+74)==BASE+0x10000);
    yield();assert(task_current_id()==0&&active==main_frame&&!memcmp(before,active+16,62));
    /* IRQ in masked/kernel code updates time but must not switch context. */
    (void)call(0xffff,NULL);p16(active+72,0x2700);assert(tasks_return_irq(active)==active&&task_current_id()==0);
    p16(active+72,0);p32(active+74,0x4000);assert(tasks_return_irq(active)==active&&task_current_id()==0);
    p32(active+74,BASE+0x10000);runtime_dos_level=1;
    unsigned char irq_before[78];memcpy(irq_before,active,78);
    unsigned clock_before=call(0xfffe,NULL);memcpy(irq_before,active,78);
    assert(tasks_return_irq(active)==main_frame&&task_current_id()==0);
    assert(!memcmp(irq_before,active,78));
    assert(call(0xfffe,NULL)>clock_before);
    runtime_dos_level=0;active=tasks_return_irq(active);assert(task_current_id()==id);
    assert(saves>=3&&loads>=3&&new_count==1);
}
static void test_timeout_and_forced_wake(void)
{
    setup(1);unsigned id=open_worker(1,"WAIT",2,0,0);assert(send(0,id,0xfffb,0,0)==0);yield();assert(task_current_id()==id);
    sleep_now(20);assert(task_current_id()==0);
    for(unsigned i=0;i<20;++i)tasks_clock_tick();yield();assert(task_current_id()==id&&r32(active+4)==0xffffffffU);
    sleep_now(20);assert(task_current_id()==0);suspend(id);
    for(unsigned i=0;i<30;++i)tasks_clock_tick();yield();assert(task_current_id()==0);
    assert(send(0,id,0xfffb,0,0)==0);yield();assert(task_current_id()==id&&r32(active+4)==0xfffffffeU);
    receive_ready(1,16);sleep_now(100);assert(task_current_id()==0);tasks_clock_tick();
    assert(send(0,id,0x55,0,0)==0);yield();assert(task_current_id()==id&&r32(active+4)==99);
    unsigned char a[4];p32(a,37);assert(call(0xfffc,a)==37);assert(tasks_return(active)==active); /* Already received. */
}
static void test_lifecycle_and_rollback(void)
{
    setup(1);unsigned char main_before[78];memcpy(main_before,active,78);
    assert(call(0xfff9,NULL)==(unsigned)-1);
    assert(tasks_return(active)==active&&task_current_id()==0&&task_id_valid(0));
    assert(runtime_owner==MAIN_OWNER&&freed==0&&released[0]==0);
    assert(!memcmp(main_before,active,4)&&!memcmp(main_before+8,active+8,70));
    unsigned id=open_worker(1,"KILL",2,0,0);assert(send(0,id,0xfffb,0,0)==0);yield();assert(task_current_id()==id);
    (void)call(0xfff9,NULL);active=tasks_return(active);assert(task_current_id()==0&&!task_id_valid(id));
    (void)tasks_return(active);assert(released[id]==1&&freed==1);assert(open_worker(1,"REUSE",2,0,0)==id);
    tasks_process_exiting(BASE+0x4100,1);assert(task_id_valid(id));
    tasks_process_exiting(BASE+0x4100,0);assert(!task_id_valid(id)&&task_id_valid(0));
    setup(0);const unsigned char line[]="PROCESS=4 3 1";assert(tasks_config_line(line,sizeof line-1)==1);
    timer_error=-13;assert(tasks_config_finish()==-13&&!task_id_valid(0));
}
int main(void)
{
    test_config_registration_query();test_missing_id_and_self_suspend();test_ipc_bounds();test_switch_and_safe_boundaries();
    test_timeout_and_forced_wake();test_lifecycle_and_rollback();
    puts("PASS task registration/query, IPC guards, frame switching, timeout/forced wake and lifecycle");return 0;
}
