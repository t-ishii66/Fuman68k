#include "tasks.h"
#include "task_switch.h"
#ifndef FUMAN_TASK_HOST
#include "memory.h"
#endif
enum { T_UNUSED,T_READY,T_WAIT,T_DEAD };
struct task {
    unsigned char state,count,max_count,forced,wait_call,has_deadline,terminal_wait;
    unsigned owner,process;
    uint32_t start,duration,mailbox;
    unsigned char *frame;
    char name[16];
    unsigned char info[TASK_INFO_BYTES];
};
static struct task threads[TASK_LIMIT];
unsigned tasks_enabled;
#define enabled tasks_enabled
static unsigned requested,limit,level,slice,current,quantum,need_switch;
static volatile unsigned in_scheduler,copying_context;
static uint32_t milliseconds,ram_limit;
static volatile uint32_t next_wait=UINT32_MAX;
#ifdef FUMAN_TASK_HOST
static unsigned waiter_scans;
unsigned tasks_waiter_scans(void){return waiter_scans;}
#endif
static uint32_t rd32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static unsigned rd16(const unsigned char *p){return ((unsigned)p[0]<<8)|p[1];}
static void wr32(unsigned char *p,uint32_t v)
{p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static void wr16(unsigned char *p,unsigned v){p[0]=v>>8;p[1]=v;}
static void zero(void *p,unsigned n){unsigned char *b=p;while(n--)*b++=0;}
static void copy(void *to,const void *from,unsigned n)
{unsigned char *d=to;const unsigned char *s=from;while(n--)*d++=*s++;}
static int same(const char *a,const char *b)
{unsigned i;for(i=0;i<16;++i){if(a[i]!=b[i])return 0;if(!a[i])return 1;}return 1;}
static uint32_t elapsed(const struct task *t){return (milliseconds-t->start)&0x7fffffffUL;}
static unsigned remaining(const struct task *t)
{uint32_t e=elapsed(t);return !t->has_deadline?0:e>=t->duration?0:t->duration-e;}
/* Deadline ordering is a countdown, so the 31-bit public clock can wrap.
 * Only a newly registered earlier timeout can shorten the next scan. */
static void register_timeout(const struct task *t)
{
#ifndef FUMAN_TASK_HOST
 unsigned short sr;
 __asm__ volatile("move.w %%sr,%0\n\tori.w #0x0700,%%sr":"=d"(sr)::"cc","memory");
#endif
 if(t->state==T_WAIT&&!t->forced&&t->has_deadline){
  unsigned left=remaining(t);if(left<next_wait)next_wait=left;
 }
#ifndef FUMAN_TASK_HOST
 __asm__ volatile("move.w %0,%%sr"::"d"(sr):"cc","memory");
#endif
}
unsigned task_ram_end(void){return ram_limit;}
unsigned task_current_id(void){return enabled?current:0;}
int task_id_valid(unsigned id)
{return enabled&&id<limit&&threads[id].state!=T_UNUSED&&threads[id].state!=T_DEAD;}
int task_owned_by(unsigned id,unsigned process)
{return task_id_valid(id)&&threads[id].owner==process;}
int task_id_error(unsigned id){(void)id;return (int)(0xffff0000UL|(limit?limit-1:0));}
unsigned tasks_current_process(void){return task_runtime_process();}
static int find(unsigned id)
{return !task_id_valid(id)?task_id_error(id):0;}
static unsigned upper(unsigned x){return x>='a'&&x<='z'?x-32:x;}
void tasks_initialize(unsigned end)
{
    if(enabled)task_timer_stop();
    zero(threads,sizeof threads);enabled=requested=current=need_switch=in_scheduler=0;
    milliseconds=quantum=0;next_wait=UINT32_MAX;
#ifdef FUMAN_TASK_HOST
    waiter_scans=0;
#endif
    ram_limit=end;limit=TASK_LIMIT;level=2;slice=10;
}
int tasks_config_line(const unsigned char *line,unsigned bytes)
{
    const char key[]="PROCESS";unsigned i=0,j,values[3],n;
    while(i<bytes&&(line[i]==' '||line[i]=='\t'))++i;
    for(j=0;j<7;++j)if(i+j>=bytes||upper(line[i+j])!=(unsigned)key[j])return 0;
    i+=7;if(i<bytes&&line[i]!='='&&line[i]!=' '&&line[i]!='\t')return 0;
    while(i<bytes&&(line[i]==' '||line[i]=='\t'))++i;
    if(i==bytes||line[i++]!='=')return -13;
    for(j=0;j<3;++j){
        while(i<bytes&&(line[i]==' '||line[i]=='\t'))++i;
        n=0;if(i==bytes||line[i]<'0'||line[i]>'9')return -13;
        while(i<bytes&&line[i]>='0'&&line[i]<='9'){
            n=n*10+line[i++]-'0';if(n>255)return -13;
        }values[j]=n;
    }
    while(i<bytes&&(line[i]==' '||line[i]=='\t'||line[i]=='\r'||line[i]=='\n'))++i;
    if(i!=bytes||values[0]<2||values[0]>TASK_LIMIT||values[1]<2||
       values[2]<1||values[2]>100)return -13;
    if(requested)return -13;
    limit=values[0];level=values[1];slice=values[2];requested=1;return 1;
}
int tasks_config_finish(void)
{
    int result;if(!requested)return 0;
    result=task_timer_start();if(result)return result;
    enabled=1;threads[0].state=T_READY;threads[0].max_count=threads[0].count=level;
    copy(threads[0].name,"MAIN",5);return 0;
}
static int name_read(uint32_t address,char out[16])
{
    unsigned i;for(i=0;i<16;++i){const unsigned char *p=task_address(address+i,1,0);
        if(!p)return -13;out[i]=(char)*p;if(!out[i])return i?0:-13;
    }return -13;
}
static void wake(struct task *t)
{
    unsigned result=remaining(t);
    if(t->wait_call){
        if(t->has_deadline&&!result)result=(unsigned)-2;
        if(t->frame)wr32(t->frame+TASK_SWITCH_D0_OFFSET,result);
    }
    t->state=T_READY;t->forced=t->wait_call=t->has_deadline=t->terminal_wait=0;
}
void tasks_clock_tick(void)
{
    unsigned i;if(!enabled)return;
    milliseconds=(milliseconds+1)&0x7fffffffUL;
    if(next_wait!=UINT32_MAX&&next_wait)--next_wait;
    if(copying_context)return; /* Time still advances during an interruptible copy. */
    if(!next_wait){
#ifdef FUMAN_TASK_HOST
        ++waiter_scans;
#endif
        next_wait=UINT32_MAX;
        for(i=0;i<limit;++i){struct task *t=&threads[i];
            if(t->state==T_WAIT&&!t->forced&&t->has_deadline){
                unsigned left=remaining(t);
                if(!left){
                    if(t->wait_call&&t->frame)wr32(t->frame+TASK_SWITCH_D0_OFFSET,(unsigned)-1);
                    t->state=T_READY;t->wait_call=t->has_deadline=t->terminal_wait=0;
                }else if(left<next_wait)next_wait=left;
            }
        }
    }
    if(++quantum>=slice){quantum=0;
        if(threads[current].state==T_READY&&threads[current].count&&--threads[current].count==0){
            threads[current].count=threads[current].max_count;need_switch=1;
        }
    }
}
static unsigned open_task(const unsigned char *a)
{
    char name[16];unsigned id,j,count=rd16(a+4),sr=rd16(a+14),owner=task_runtime_process();
    uint32_t usp=rd32(a+6),ssp=rd32(a+10),pc=rd32(a+16),box=rd32(a+20),delay=rd32(a+24);
    unsigned char *frame;
    zero(name,sizeof name);
    if(name_read(rd32(a),name)||count>255|| (sr!=0&&sr!=0x2000)||
       delay>0x7fffffffUL||(ssp&1)||(pc&1)||(usp&1)||ssp<0x40000U+6144U||
       !task_address(ssp-6144U,6144,1)||!task_address(pc,2,0)||
       (!sr&&!task_address(usp-2,2,1))||!task_address(box,12,1))return (unsigned)-13;
    for(id=0;id<limit;++id)if(task_id_valid(id)&&same(name,threads[id].name))return (unsigned)-27;
    for(id=1;id<limit;++id)if(threads[id].state==T_UNUSED)break;
    if(id==limit)return (unsigned)-29;
    frame=task_address(ssp-TASK_SWITCH_BYTES,TASK_SWITCH_BYTES,1);
    if(!frame)return (unsigned)-13;
    zero(frame,TASK_SWITCH_BYTES);wr32(frame,usp);wr16(frame+TASK_SWITCH_SR_OFFSET,sr);
    wr32(frame+TASK_SWITCH_PC_OFFSET,pc);
    zero(&threads[id],sizeof threads[id]);
    threads[id].state=T_WAIT;threads[id].owner=threads[id].process=owner;threads[id].mailbox=box;
    threads[id].count=threads[id].max_count=count<2?2:count;threads[id].frame=frame;
    threads[id].start=milliseconds;threads[id].duration=delay;threads[id].has_deadline=delay!=0;
    for(j=0;j<16;++j)threads[id].name[j]=name[j];
    register_timeout(threads+id);
    task_runtime_new(id,owner);
#ifndef FUMAN_TASK_HOST
    memory_task_inherit(id,current);
#endif
    return id;
}
static void snapshot(unsigned id,const unsigned char *live_node)
{
    struct task *t=&threads[id];unsigned char *p=t->info,*f=t->frame;unsigned i,next=0;
    zero(p,TASK_INFO_BYTES);
    for(i=id+1;i<limit;++i)if(task_id_valid(i)){next=task_address_value(threads[i].info);break;}
    wr32(p,next);p[4]=t->state==T_WAIT?255:0;p[5]=t->count;p[6]=t->max_count;
    wr32(p+8,id==current?task_runtime_process():t->process);
    if(live_node){
        wr32(p+12,task_current_usp());wr32(p+16,id);
        copy(p+20,live_node+8,56);copy(p+76,live_node+64,6);
        wr32(p+82,task_address_value(live_node)+70);
    }else if(f){
        copy(p+12,f,4);copy(p+16,f+4,4);copy(p+20,f+16,56);
        copy(p+76,f+72,6);wr32(p+82,task_address_value(f)+TASK_SWITCH_BYTES);
    }
    copy(p+96,t->name,16);wr32(p+92,t->mailbox);wr32(p+112,remaining(t));
}
static unsigned get_task(const unsigned char *a,const unsigned char *node)
{
    int id=(int16_t)rd16(a);unsigned char *p=task_address(rd32(a+2),TASK_INFO_BYTES,1);unsigned i;
    if(!p)return (unsigned)-13;
    if(id==-2)id=(int)current;
    else if(id==-1){
        char name[16];copy(name,p+96,16);
        for(i=0;i<16&&name[i];++i){}if(i==16)return (unsigned)-1;
        for(i=0;i<limit;++i)if(task_id_valid(i)&&same(name,threads[i].name))break;
        if(i==limit)return (unsigned)-1;id=(int)i;
    }
    if(id<0||(unsigned)id>=limit)return (unsigned)task_id_error((unsigned)id);
    if(!task_id_valid((unsigned)id))return (unsigned)task_id_error((unsigned)id);
    snapshot((unsigned)id,(unsigned)id==current?node:0);copy(p,threads[id].info,TASK_INFO_BYTES);return (unsigned)id;
}
int task_kill_request(unsigned id)
{
    unsigned i,owner;int error=find(id);if(error)return error;
    owner=threads[id].owner;
    /* Deleting the live foreground process has no portable return contract. */
    if(owner==threads[0].owner && threads[0].state!=T_UNUSED && threads[0].state!=T_DEAD)return -1;
    for(i=0;i<limit;++i)if(task_id_valid(i)&&threads[i].owner==owner)threads[i].state=T_DEAD;
    need_switch=1;return 0;
}
static unsigned send_task(const unsigned char *a)
{
    unsigned my=rd16(a),your=rd16(a+2),cmd=rd16(a+4),n=rd32(a+10),capacity,i;
    struct task *t;unsigned char *box,*dst;const unsigned char *src;int error;
    if(my>=limit||your>=limit)return (unsigned)task_id_error(your);
    if(!task_id_valid(my)||(error=find(your)))return !task_id_valid(my)?(unsigned)-1:(unsigned)error;
    t=&threads[your];
    if(cmd==0xfffb){wake(t);return 0;}
    box=task_address(t->mailbox,12,1);if(!box||rd16(box+10)!=0xffff)return (unsigned)-28;
    capacity=rd32(box);if(n>capacity)return 0x80000000UL+capacity;
    src=task_address(rd32(a+6),n,0);dst=task_address(rd32(box+4),n,1);
    if(n&&(!src||!dst))return (unsigned)-28;
    if((uintptr_t)dst>(uintptr_t)src&&(uintptr_t)dst-(uintptr_t)src<n){for(i=n;i;--i)dst[i-1]=src[i-1];}
    else for(i=0;i<n;++i)dst[i]=src[i];
    wr32(box,n);wr16(box+8,cmd);wr16(box+10,my);wake(t);return 0;
}
unsigned dos_tasks(unsigned opcode,const unsigned char *args,unsigned char *node)
{
    unsigned id,time;struct task *t;int error;
    if(!enabled)return (unsigned)-1;
    threads[current].process=task_runtime_process();if(!current)threads[current].owner=threads[current].process;t=&threads[current];
    switch(opcode&255U){
    case 0x7f:case 0xaf:
#ifndef FUMAN_TASK_HOST
        return dos_sprocess(rd16(args),rd32(args+2),rd32(args+6),rd32(args+10));
#else
        return (unsigned)-1;
#endif
    case 0xf8:return open_task(args);
    case 0xf9:return (unsigned)task_kill_request(current);
    case 0xfa:return get_task(args,node);
    case 0xfb:
        id=rd16(args);error=find(id);if(error)return (unsigned)error;
        if(id==current)return (unsigned)-1;
        threads[id].forced=1;threads[id].state=T_WAIT;if(id==current)need_switch=1;return 0;
    case 0xfc:
        time=rd32(args);if(time>0x7fffffffUL)return (unsigned)-13;
        {const unsigned char *box=task_address(t->mailbox,12,0);
         if(box&&rd16(box+10)!=0xffff)return time;}
        t->start=milliseconds;t->duration=time;t->has_deadline=time!=0;t->wait_call=1;
        t->forced=t->terminal_wait=0;t->state=T_WAIT;register_timeout(t);need_switch=1;return 0;
    case 0xfd:return send_task(args);
    case 0xfe:return milliseconds;
    case 0xff:need_switch=1;return node?rd32(node+8):0; /* D0 is not specified. */
    default:return (unsigned)-1;
    }
}
static void reap(void)
{
    unsigned i,j,owner;
    for(i=1;i<limit;++i)if(threads[i].state==T_DEAD&&i!=current){
        owner=threads[i].owner;if(owner==threads[current].owner||owner==task_runtime_process())continue;
        for(j=1;j<limit;++j)if(threads[j].state==T_DEAD&&threads[j].owner==owner){
            task_runtime_release(j);zero(&threads[j],sizeof threads[j]);
        }
        task_runtime_free_process(owner);
    }
}
static unsigned char *schedule(unsigned char *frame,int irq)
{
    unsigned next,i;uint32_t pc=rd32(frame+TASK_SWITCH_PC_OFFSET);unsigned sr=rd16(frame+TASK_SWITCH_SR_OFFSET);
    if(!enabled||in_scheduler)return frame;
    /* IRQs may interrupt the kernel only to update time, never to switch it. */
    if(irq&&(task_runtime_dos_level()||(sr&0x0700)||pc<0x40000U||pc>=ram_limit))return frame;
    if(!irq&&rd16(frame+12)!=0)return frame; /* saved outer INDOS level */
    if(!need_switch&&threads[current].state==T_READY){if(!irq)reap();return frame;}
    in_scheduler=1;threads[current].frame=frame;threads[current].process=task_runtime_process();
    if(!current)threads[current].owner=threads[current].process;
    /* Allocator cleanup is deferred out of the millisecond IRQ. */
    if(!irq)reap();
    for(;;){
        next=current;
        for(i=1;i<=limit;++i){unsigned candidate=current+i;if(candidate>=limit)candidate-=limit;
            if(threads[candidate].state==T_READY){next=candidate;break;}}
        if(i<=limit)break;
        task_runtime_idle();
    }
    if(next!=current){copying_context=1;task_runtime_switch(current,next);current=next;copying_context=0;}
    need_switch=0;threads[current].count=threads[current].max_count;in_scheduler=0;return threads[current].frame?threads[current].frame:frame;
}
unsigned char *tasks_return(unsigned char *frame){return schedule(frame,0);}
unsigned char *tasks_return_irq(unsigned char *frame){tasks_clock_tick();return schedule(frame,1);}
/* A terminal waiter is blocked rather than polling another empty reader.
 * Input uses a longer idle timeout than output backpressure. Direct shared
 * queue publication is still observed within the bounded timeout; no mailbox
 * or DOS SLEEP return value is used. */
void tasks_terminal_wait(unsigned delay)
{
    struct task *t;
    if(!enabled||in_scheduler)return;
    t=threads+current;t->start=milliseconds;t->duration=delay;
    t->has_deadline=1;t->terminal_wait=1;t->wait_call=t->forced=0;t->state=T_WAIT;register_timeout(t);
    need_switch=1;task_runtime_cooperate();
}
void tasks_terminal_signal(unsigned id)
{
 if(id<limit&&threads[id].state==T_WAIT&&threads[id].terminal_wait&&!threads[id].forced&&!threads[id].wait_call)wake(threads+id);
}
void tasks_poll_idle(void)
{unsigned i;if(!enabled||in_scheduler)return;for(i=0;i<limit;++i)if(i!=current&&threads[i].state==T_READY){
    need_switch=1;task_runtime_cooperate();break;}}
void tasks_process_exiting(unsigned owner,int keep)
{
    unsigned i;if(!enabled||keep)return;
    for(i=1;i<limit;++i)if(threads[i].state!=T_UNUSED&&threads[i].owner==owner){
        if(i==current){threads[i].state=T_DEAD;need_switch=1;continue;}
        task_runtime_release(i);zero(&threads[i],sizeof threads[i]);
    }
}
void tasks_abort_current(void)
{
    if(!enabled||!current)return;
    if(task_kill_request(current))threads[current].state=T_DEAD;
    need_switch=1;
    /* There is no synchronous caller frame for a new background entry. */
    task_runtime_cooperate();
    for(;;)task_runtime_idle();
}
