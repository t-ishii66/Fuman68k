#include "fep_bridge.h"
#include "terminal_bridge.h"
#pragma weak dos_terminal_control
#include "tasks.h"
#include "console.h"
extern unsigned memory_block_end(unsigned process);
static struct fep_shared *shared;
static unsigned shared_address,service_owner,foreground,generation,render_open;
static void close_render(void)
{if(render_open){console_hendsp_finish(service_owner,0);render_open=0;}}
static uint32_t read32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void reset(unsigned owner)
{
    close_render();
    ++generation;if(!generation)++generation;
    foreground=owner;
    if(shared){shared->owner=owner;shared->raw_read=shared->raw_write=0;
        shared->commit_read=shared->commit_write=0;shared->enabled=shared->composing=0;
        shared->generation=generation;}
}
static int live(void)
{
    if(shared && !task_owned_by(shared->service_task,service_owner)) {
        close_render();shared=0;shared_address=service_owner=0;foreground=0;
    }
    return shared!=0;
}
int fep_bridge_attached(void){return live() && !shared->stop_requested;}
void fep_bridge_foreground(unsigned process)
{
    if(!live() || tasks_current_process()==service_owner)return;
    if(process!=foreground)reset(process);
}
int fep_bridge_space(unsigned process)
{
    fep_bridge_foreground(process);
    if(!shared || shared->stop_requested || tasks_current_process()==service_owner)return 1;
    return (uint32_t)(shared->raw_write-shared->raw_read)<FEP_RAW_CAPACITY;
}
int fep_bridge_push(unsigned process,unsigned key,unsigned modifiers)
{
    uint32_t w;struct fep_event *event;
    fep_bridge_foreground(process);
    if(!shared || shared->stop_requested || tasks_current_process()==service_owner)return 0;
    w=shared->raw_write;
    if((uint32_t)(w-shared->raw_read)>=FEP_RAW_CAPACITY)return -1;
    event=&shared->raw[w%FEP_RAW_CAPACITY];event->generation=generation;
    event->key=key;event->modifiers=modifiers;shared->raw_write=w+1;
    return 1;
}
int fep_bridge_pop(unsigned process)
{
    uint32_t r,n;unsigned c;
    fep_bridge_foreground(process);
    if(!shared || shared->stop_requested || tasks_current_process()==service_owner)return -1;
    r=shared->commit_read;n=shared->commit_write-r;
    if(!n || n>FEP_COMMIT_CAPACITY)return -1;
    c=shared->commit[r%FEP_COMMIT_CAPACITY];shared->commit_read=r+1;return (int)c;
}
void fep_bridge_flush(unsigned process)
{fep_bridge_foreground(process);if(shared && process==foreground)reset(process);}
void fep_bridge_finish(unsigned process,int keep)
{
    if(shared && process==service_owner && !keep){close_render();shared=0;shared_address=service_owner=foreground=0;}
    else if(shared && process==foreground)reset(0);
}
int dos_fep_control(const unsigned char *args)
{
    struct fep_request *request;struct fep_shared *p;unsigned address,owner,end;
    if(read32(args)==FXT_MAGIC)return dos_terminal_control?dos_terminal_control(args):-1;
    if(read32(args)!=FEP_MAGIC)return -1; /* Old ABI has only this long. */
    address=read32(args+4);
    if(address&3U)return -1;
    request=task_address(address,sizeof(*request),1);
    if(!request || request->version!=FEP_VERSION)return -1;
    if(request->operation==FEP_QUERY){
        int installed=live();request->shared_address=installed?shared_address:0;
        request->shared_bytes=installed?sizeof(*shared):0;
        request->service_task=installed?shared->service_task:0;
        request->value=installed?shared->stop_requested:0;return installed;
    }
    if(request->operation==FEP_RENDER){
        const unsigned char *text;unsigned bytes=request->shared_bytes,mode=request->service_task;
        if(!live() || tasks_current_process()!=service_owner ||
           task_current_id()!=shared->service_task || !foreground ||
           request->value!=generation || mode>2U || bytes<1U || bytes>65U)return -1;
        text=task_address(request->shared_address,bytes,0);
        if(!text || text[bytes-1])return -1;
        if(!mode){close_render();return 0;}
        if(!render_open){
            if(console_hendsp_control(0,0,0,service_owner)<0)return -1;
            render_open=1;
        }
        console_hendsp_control(7,0,0,service_owner);
        console_hendsp_control(1,0,(const unsigned char *)(mode==2?"Canna Kanji   ":"Canna Hiragana"),service_owner);
        console_hendsp_control(5,0,text,service_owner);
        return 0;
    }
    if(request->operation==FEP_STOP){
        if(!live())return 0;
        reset(0);shared->stop_requested=1;return 0;
    }
    if(request->operation==FEP_DETACH){
        if(!live() || tasks_current_process()!=service_owner ||
           task_current_id()!=shared->service_task || !shared->stop_requested)return -1;
        close_render();shared=0;shared_address=service_owner=foreground=0;return 0;
    }
    if(request->operation!=FEP_ATTACH || live())return -1;
    owner=tasks_current_process();address=request->shared_address;
    end=memory_block_end(owner);
    if(!owner || owner>~0U-256U || address<owner+256U || (address&3U) ||
       request->shared_bytes!=sizeof(*p) || address>end || sizeof(*p)>end-address ||
       !request->service_task || !task_owned_by(request->service_task,owner))return -1;
    p=task_address(address,sizeof(*p),1);if(!p)return -1;
    if(p->magic!=FEP_MAGIC || p->version!=FEP_VERSION || p->bytes!=sizeof(*p) ||
       p->service_task!=request->service_task)return -1;
    shared=p;shared_address=address;service_owner=owner;shared->stop_requested=0;reset(0);return 0;
}
