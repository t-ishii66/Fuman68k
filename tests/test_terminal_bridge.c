#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "terminal_bridge.h"
#include "tasks.h"
static struct terminal_shared channel;
static struct terminal_request request;
static unsigned signaled;
void tasks_terminal_signal(unsigned id){signaled=id;}
static unsigned current=0x1000,current_task,valid=1;
static unsigned char in[FXT_OUTPUT_BYTES],out[FXT_OUTPUT_BYTES];
unsigned tasks_current_process(void){return current;}
unsigned task_current_id(void){return current_task;}
int task_owned_by(unsigned task,unsigned owner)
{return valid && owner==0x1000 && (task==1||task==2);}
unsigned memory_block_end(unsigned process)
{return process==0x1000?(valid?0xc000:0):process>=0xd000&&process<0x20000?process+0x1000:0;}
void *task_address(uint32_t address,uint32_t bytes,int write)
{
    assert(write==1);
    if(address==0x3000&&bytes==sizeof request)return &request;
    if(address==0x8000&&bytes==sizeof channel)return &channel;
    return 0;
}
static int control(unsigned operation)
{
    static const unsigned char args[]={0x46,0x58,0x54,0x31,0,0,0x30,0};
    request.operation=operation;return dos_terminal_control(args);
}
static void attach(void)
{
    memset(&channel,0,sizeof channel);channel.magic=FXT_MAGIC;
    channel.version=FXT_VERSION;channel.bytes=sizeof channel;
    memset(&request,0,sizeof request);request.version=FXT_VERSION;
    request.shared_address=0x8000;request.shared_bytes=sizeof channel;request.server_task=current_task;
    assert(control(FXT_ATTACH)==0);
}
int main(void)
{
    unsigned g1,g2,g3,epoch,i;int result;
    static const unsigned char old[]={0,0,0,0};
    assert(sizeof request==32 && sizeof channel==9352);
    assert(dos_terminal_control(old)==FXT_INVALID);
    request.version=FXT_VERSION;assert(control(FXT_QUERY)==0&&!request.shared_address);
    assert(!terminal_bridge_bound(0xd000));assert(terminal_bridge_get(0xd000)==FXT_UNBOUND);
    channel.magic=FXT_MAGIC;channel.version=FXT_VERSION;channel.bytes=sizeof channel;
    request.shared_address=0x8001;request.shared_bytes=sizeof channel;
    assert(control(FXT_ATTACH)==FXT_INVALID);
    request.shared_address=0x8000;request.shared_bytes--;assert(control(FXT_ATTACH)==FXT_INVALID);
    request.shared_bytes=sizeof channel;request.server_task=3;assert(control(FXT_ATTACH)==FXT_INVALID);
    attach();assert(control(FXT_ATTACH)==FXT_BUSY);
    epoch=channel.epoch;assert(control(FXT_QUERY)==1&&request.target==0x1000&&request.session==4);
    request.session=0;request.target=0;assert(control(FXT_CREATE)==0&&request.session==1);
    g1=request.generation;assert(g1&&channel.endpoint[0].owner==0x1000);
    request.target=0xd000;assert(control(FXT_BIND_PROCESS)==0);
    assert(terminal_bridge_bound(0xd000));assert(terminal_bridge_get(0xd000)==FXT_EMPTY);
    request.session=0;request.target=0;assert(control(FXT_CREATE)==0&&request.session==2);
    g2=request.generation;assert(g2!=g1);
    request.target=1;assert(control(FXT_BIND_TASK)==0);
    assert(control(FXT_SIGNAL_TASK)==0&&signaled==1);
    request.target=2;assert(control(FXT_SIGNAL_TASK)==FXT_INVALID&&signaled==1);request.target=1;
    /* GUI main is not implicitly bound; worker and its EXEC child are bound. */
    assert(!terminal_bridge_bound(0x1000));current_task=1;
    assert(terminal_bridge_bound(0x1000));current=0xe000;
    assert(terminal_bridge_bound(current));assert(terminal_bridge_get(current)==FXT_EMPTY);
    /* Process-specific mapping wins over task fallback. */
    assert(terminal_bridge_get(0xd000)==FXT_EMPTY);
    current=0x1000;current_task=2; /* Same-owner server worker is authorized. */
    assert(terminal_bridge_server_input(1,g1,(const unsigned char *)"A",1)==1);
    assert(terminal_bridge_server_input(2,g2,(const unsigned char *)"B",1)==1);
    current=0xe000;current_task=1;
    assert(terminal_bridge_get(current)=='B'&&terminal_bridge_get(0xd000)=='A');
    assert(terminal_bridge_inherit(current,0xf000)==0);
    current_task=0;assert(terminal_bridge_bound(0xf000));
    assert(terminal_bridge_write(0xf000,(const unsigned char *)"two",3)==3);
    current=0x1000;assert(terminal_bridge_server_output(1,g1,out,sizeof out)==0);
    assert(terminal_bridge_server_output(2,g2,out,sizeof out)==3&&!memcmp(out,"two",3));
    /* Full queues reject the whole write, preserving all earlier bytes. */
    for(i=0;i<sizeof in;++i)in[i]=(unsigned char)i;
    assert(terminal_bridge_server_input(1,g1,in,256)==256);
    assert(terminal_bridge_server_input(1,g1,in,1)==FXT_FULL);
    assert(terminal_bridge_read(0xd000,out,200)==200&&!memcmp(out,in,200));
    assert(terminal_bridge_server_input(1,g1,in,200)==200);
    assert(terminal_bridge_read(0xd000,out,256)==256);
    assert(!memcmp(out,in+200,56)&&!memcmp(out+56,in,200));
    assert(terminal_bridge_write(0xd000,in,2048)==2048);
    assert(terminal_bridge_write(0xd000,in,1)==FXT_FULL);
    assert(terminal_bridge_server_output(1,g1,out,2048)==2048&&!memcmp(out,in,2048));
    /* Wrapping counters and corrupt counter/metadata guards. */
    channel.endpoint[0].input_read=channel.endpoint[0].input_write=UINT32_MAX;
    assert(terminal_bridge_server_input(1,g1,in,2)==2);
    assert(channel.endpoint[0].input_write==1&&terminal_bridge_read(0xd000,out,2)==2&&!memcmp(out,in,2));
    channel.endpoint[0].output_read=channel.endpoint[0].output_write=UINT32_MAX;
    assert(terminal_bridge_write(0xd000,in,2)==2&&terminal_bridge_server_output(1,g1,out,2)==2);
    channel.endpoint[0].input_write=channel.endpoint[0].input_read+257;
    assert(terminal_bridge_get(0xd000)==FXT_INVALID);
    channel.endpoint[0].input_write=channel.endpoint[0].input_read;
    channel.endpoint[0].owner++;assert(terminal_bridge_write(0xd000,in,1)==FXT_INVALID);channel.endpoint[0].owner--;
    current=0xd000;assert(terminal_bridge_server_input(1,g1,in,1)==FXT_INVALID);
    request.session=1;request.generation=g1;assert(control(FXT_CLOSE)==FXT_INVALID);
    current=0x1000;assert(control(FXT_CLOSE)==0);
    assert(terminal_bridge_bound(0xd000)&&terminal_bridge_get(0xd000)==FXT_CLOSED);
    request.target=0;assert(control(FXT_CREATE)==0&&request.generation!=g1);g3=request.generation;
    assert(terminal_bridge_get(0xd000)==FXT_CLOSED);
    assert(terminal_bridge_server_input(1,g1,in,1)==FXT_CLOSED);
    request.generation=g1;request.target=0xd000;assert(control(FXT_BIND_PROCESS)==FXT_CLOSED);
    request.generation=g3;assert(control(FXT_BIND_PROCESS)==0);
    terminal_bridge_finish(0xd000,1);assert(terminal_bridge_bound(0xd000));
    terminal_bridge_finish(0xd000,0);assert(!terminal_bridge_bound(0xd000));
    assert(control(FXT_DETACH)==FXT_BUSY);
    terminal_bridge_task_release(1);terminal_bridge_finish(0xf000,0);
    assert(control(FXT_DETACH)==0);
    /* New attachment cannot revive stale bindings from an earlier channel. */
    attach();assert(channel.epoch!=epoch);
    request.session=0;request.target=0;assert(control(FXT_CREATE)==0);g1=request.generation;
    request.target=1;assert(control(FXT_BIND_TASK)==0);
    current_task=1;current=0xe000;assert(terminal_bridge_bound(current));
    current=0x1000;current_task=0;terminal_bridge_finish(current,0);
    current=0xe000;current_task=1;assert(terminal_bridge_get(current)==FXT_CLOSED);
    current=0x1000;current_task=0;attach();
    current=0xe000;current_task=1;assert(terminal_bridge_get(current)==FXT_CLOSED);
    terminal_bridge_task_release(1);assert(!terminal_bridge_bound(current));
    current=0x1000;current_task=0;
    /* Process table exhaustion is reported; inheritance never silently drops. */
    request.session=0;request.target=0;assert(control(FXT_CREATE)==0);g1=request.generation;
    for(i=0;i<FXT_PROCESS_BINDINGS;++i){request.target=0xd000+i*16;assert(control(FXT_BIND_PROCESS)==0);}
    request.target=0xf800;assert(control(FXT_BIND_PROCESS)==FXT_FULL);
    assert(terminal_bridge_inherit(0xd000,0xf900)==FXT_FULL);
    for(i=0;i<FXT_PROCESS_BINDINGS;++i)terminal_bridge_finish(0xd000+i*16,0);
    /* Active owned worker disappeared => closed until explicit cleanup. */
    request.target=2;assert(control(FXT_BIND_TASK)==0);current_task=2;
    assert(terminal_bridge_bound(0xe000));valid=0;
    result=terminal_bridge_read(0xe000,out,1);assert(result==FXT_CLOSED);
    terminal_bridge_task_release(2);valid=1;current_task=0;
    assert(control(FXT_QUERY)==0);attach();assert(control(FXT_DETACH)==0);
    /* Controller may register an owned server worker before it runs. */
    memset(&channel,0,sizeof channel);channel.magic=FXT_MAGIC;channel.version=FXT_VERSION;channel.bytes=sizeof channel;
    request.shared_address=0x8000;request.shared_bytes=sizeof channel;request.server_task=1;
    assert(control(FXT_ATTACH)==0);assert(control(FXT_QUERY)==1&&request.server_task==1);
    current_task=2;request.session=0;request.target=0;assert(control(FXT_CREATE)==0);
    assert(control(FXT_DETACH)==0);current_task=0;
    puts("terminal bridge: PASS process/task routing, queue boundaries and lifecycle");
    return 0;
}
