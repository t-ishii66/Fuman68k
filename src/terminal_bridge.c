#include "terminal_bridge.h"
#include "tasks.h"
extern unsigned memory_block_end(unsigned process);
extern int files_session_create(unsigned task) __attribute__((weak));
extern int files_session_destroy(unsigned task) __attribute__((weak));
struct route { unsigned process,session,generation,epoch; };
struct endpoint_state { unsigned active,generation,owner; };
static struct terminal_shared *shared;
static unsigned shared_address,server_owner,server_task,epoch,serial;
static struct endpoint_state endpoints[FXT_ENDPOINTS];
static struct route processes[FXT_PROCESS_BINDINGS],task_routes[TASK_LIMIT];
static uint32_t read32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void zero(void *p,unsigned n){unsigned char *b=p;while(n--)*b++=0;}
static unsigned next_generation(void){if(!++serial)++serial;return serial;}
static int valid_process(unsigned process)
{return process && process<=~0U-256U && memory_block_end(process)>=process+256U;}
static int live(void)
{
    unsigned end;
    if(!shared)return 0;
    end=memory_block_end(server_owner);
    if(!valid_process(server_owner) || shared_address>end || sizeof(*shared)>end-shared_address ||
       (server_task && !task_owned_by(server_task,server_owner)) ||
       task_address(shared_address,sizeof(*shared),1)!=shared ||
       shared->magic!=FXT_MAGIC || shared->version!=FXT_VERSION ||
       shared->bytes!=sizeof(*shared) || shared->epoch!=epoch ||
       shared->server_process!=server_owner || shared->server_task!=server_task) {
        shared=0;shared_address=server_owner=server_task=0;return 0;
    }
    return 1;
}
static int server(void)
{
    unsigned id=task_current_id();
    return live() && tasks_current_process()==server_owner &&
        (!id || task_owned_by(id,server_owner));
}
static struct route *process_route(unsigned process)
{
    unsigned i;for(i=0;i<FXT_PROCESS_BINDINGS;++i)if(processes[i].process==process)return processes+i;
    return 0;
}
static struct route *resolve(unsigned process)
{
    unsigned id;struct route *r;
    if(!process)return 0;
    r=process_route(process);if(r)return r;
    id=task_current_id();
    if(id>=TASK_LIMIT || !task_routes[id].session)return 0;
    r=task_routes+id;
    /* Preserve invalidated routes as CLOSED, even after server disappearance. */
    if(r->epoch==epoch && server_owner && !task_owned_by(id,server_owner))r->generation=0;
    return r;
}
static int endpoint(unsigned session,unsigned generation,struct terminal_endpoint **out)
{
    struct endpoint_state *s;struct terminal_endpoint *p;
    if(!live())return FXT_CLOSED;
    if(!session || session>FXT_ENDPOINTS)return FXT_INVALID;
    s=endpoints+session-1;p=shared->endpoint+session-1;
    if(!s->active || s->generation!=generation)return FXT_CLOSED;
    if(p->active!=1 || p->generation!=generation || p->owner!=s->owner)return FXT_INVALID;
    *out=p;return 0;
}
static int routed(unsigned process,struct terminal_endpoint **out)
{
    struct route *r=resolve(process);
    if(!r)return FXT_UNBOUND;
    if(r->epoch!=epoch)return FXT_CLOSED;
    return endpoint(r->session,r->generation,out);
}
static int put(unsigned char *buffer,volatile uint32_t *read,volatile uint32_t *write,
    unsigned capacity,const unsigned char *data,unsigned count)
{
    uint32_t w=*write,n=w-*read;unsigned i;
    if(n>capacity || (!data&&count))return FXT_INVALID;
    if(count>capacity-n)return FXT_FULL;
    for(i=0;i<count;++i)buffer[(w+i)&(capacity-1U)]=data[i];
    *write=w+count;return (int)count;
}
static int get(const unsigned char *buffer,volatile uint32_t *read,volatile uint32_t *write,
    unsigned capacity,unsigned char *out,unsigned count)
{
    uint32_t r=*read,n=*write-r;unsigned i;
    if(n>capacity || (!out&&count))return FXT_INVALID;
    if(count>n)count=(unsigned)n;
    for(i=0;i<count;++i)out[i]=buffer[(r+i)&(capacity-1U)];
    *read=r+count;return (int)count;
}
int terminal_bridge_bound(unsigned process){return resolve(process)!=0;}
int terminal_bridge_read(unsigned process,unsigned char *out,unsigned count)
{
    struct terminal_endpoint *p;int status=routed(process,&p);if(status)return status;
    return get(p->input,&p->input_read,&p->input_write,FXT_INPUT_BYTES,out,count);
}
int terminal_bridge_get(unsigned process)
{
    unsigned char byte;int result=terminal_bridge_read(process,&byte,1);
    return result>0?byte:result?result:FXT_EMPTY;
}
int terminal_bridge_peek(unsigned process)
{
    struct terminal_endpoint *p;uint32_t n;int status=routed(process,&p);if(status)return status;
    n=p->input_write-p->input_read;
    if(n>FXT_INPUT_BYTES)return FXT_INVALID;
    return n?p->input[p->input_read&(FXT_INPUT_BYTES-1U)]:FXT_EMPTY;
}
void terminal_bridge_flush(unsigned process)
{
    struct terminal_endpoint *p;if(!routed(process,&p))p->input_read=p->input_write;
}
int terminal_bridge_write(unsigned process,const unsigned char *data,unsigned count)
{
    struct terminal_endpoint *p;int status=routed(process,&p);if(status)return status;
    return put(p->output,&p->output_read,&p->output_write,FXT_OUTPUT_BYTES,data,count);
}
int terminal_bridge_server_input(unsigned session,unsigned generation,const unsigned char *data,unsigned count)
{
    struct terminal_endpoint *p;int status;if(!server())return FXT_INVALID;
    status=endpoint(session,generation,&p);if(status)return status;
    return put(p->input,&p->input_read,&p->input_write,FXT_INPUT_BYTES,data,count);
}
int terminal_bridge_server_output(unsigned session,unsigned generation,unsigned char *out,unsigned count)
{
    struct terminal_endpoint *p;int status;if(!server())return FXT_INVALID;
    status=endpoint(session,generation,&p);if(status)return status;
    return get(p->output,&p->output_read,&p->output_write,FXT_OUTPUT_BYTES,out,count);
}
static int bind_process(unsigned process,unsigned session,unsigned generation)
{
    struct route *r;unsigned i;
    if(!valid_process(process))return FXT_INVALID;
    r=process_route(process);
    if(!r){for(i=0;i<FXT_PROCESS_BINDINGS;++i)if(!processes[i].process)break;
        if(i==FXT_PROCESS_BINDINGS)return FXT_FULL;
        r=processes+i;}
    r->process=process;r->session=session;r->generation=generation;r->epoch=epoch;return 0;
}
int terminal_bridge_inherit(unsigned parent,unsigned child)
{
    struct terminal_endpoint *ep;struct route *r=resolve(parent);int status;
    if(!r)return 0;
    if(r->epoch!=epoch)return FXT_CLOSED;
    status=endpoint(r->session,r->generation,&ep);if(status)return status;
    if(process_route(child))return FXT_BUSY;
    return bind_process(child,r->session,r->generation);
}
void terminal_bridge_finish(unsigned process,int keep)
{
    struct route *r;if(keep)return;
    r=process_route(process);if(r)zero(r,sizeof(*r));
    if(process==server_owner){shared=0;shared_address=server_owner=server_task=0;}
}
void terminal_bridge_task_release(unsigned task)
{if(task<TASK_LIMIT)zero(task_routes+task,sizeof(*task_routes));}
int dos_terminal_control(const unsigned char *args)
{
    struct terminal_request *r;struct terminal_shared *p;struct terminal_endpoint *ep;
    unsigned address,owner,end,i,target;int status;
    if(read32(args)!=FXT_MAGIC)return FXT_INVALID;
    address=read32(args+4);if(address&3U)return FXT_INVALID;
    r=task_address(address,sizeof(*r),1);
    if(!r || r->version!=FXT_VERSION)return FXT_INVALID;
    if(r->operation==FXT_QUERY){
        int attached=live();r->shared_address=attached?shared_address:0;
        r->shared_bytes=attached?sizeof(*shared):0;r->server_task=attached?server_task:0;
        r->session=FXT_ENDPOINTS;r->generation=attached?epoch:0;r->target=attached?server_owner:0;
        return attached;
    }
    if(r->operation==FXT_ATTACH){
        if(live())return FXT_BUSY;
        owner=tasks_current_process();address=r->shared_address;end=memory_block_end(owner);
        if(!valid_process(owner) || address&3U || address<owner+256U || address>end ||
           r->shared_bytes!=sizeof(*p) || sizeof(*p)>end-address ||
           (task_current_id()&&!task_owned_by(task_current_id(),owner)) ||
           (r->server_task&&!task_owned_by(r->server_task,owner)))return FXT_INVALID;
        p=task_address(address,sizeof(*p),1);
        if(!p || p->magic!=FXT_MAGIC || p->version!=FXT_VERSION || p->bytes!=sizeof(*p))return FXT_INVALID;
        /* Old routes remain tombstones until explicit lifecycle cleanup. */
        shared=p;shared_address=address;server_owner=owner;server_task=r->server_task;epoch=next_generation();
        zero(endpoints,sizeof endpoints);zero(p->endpoint,sizeof p->endpoint);
        p->epoch=epoch;p->server_process=owner;p->server_task=server_task;return 0;
    }
    if(!server())return FXT_INVALID;
    target=r->target;
    if(r->operation==FXT_DETACH){
        for(i=0;i<FXT_PROCESS_BINDINGS;++i)if(processes[i].process)return FXT_BUSY;
        for(i=0;i<TASK_LIMIT;++i)if(task_routes[i].session)return FXT_BUSY;
        shared=0;shared_address=server_owner=server_task=0;return 0;
    }
    if(r->operation==FXT_UNBIND_PROCESS){
        struct route *route=process_route(target);if(route)zero(route,sizeof(*route));return 0;
    }
    if(r->operation==FXT_UNBIND_TASK){
        if(!target || target>=TASK_LIMIT)return FXT_INVALID;
        if(files_session_destroy && files_session_destroy(target)<0)return FXT_BUSY;
        terminal_bridge_task_release(target);
        return 0;
    }
    if(r->operation==FXT_CREATE){
        i=r->session;
        if(i>FXT_ENDPOINTS)return FXT_INVALID;
        if(!i){for(i=1;i<=FXT_ENDPOINTS;++i)if(!endpoints[i-1].active)break;}
        if(i>FXT_ENDPOINTS)return FXT_FULL;
        if(endpoints[i-1].active)return FXT_BUSY;
        if(!target)target=server_owner;
        if(!valid_process(target))return FXT_INVALID;
        endpoints[i-1].active=1;endpoints[i-1].generation=next_generation();endpoints[i-1].owner=target;
        ep=shared->endpoint+i-1;zero(ep,sizeof(*ep));ep->generation=endpoints[i-1].generation;
        ep->owner=target;ep->active=1;r->session=i;r->generation=ep->generation;return 0;
    }
    status=endpoint(r->session,r->generation,&ep);if(status)return status;
    if(r->operation==FXT_SIGNAL_TASK){
        if(!target||target>=TASK_LIMIT||!task_owned_by(target,server_owner)||
           task_routes[target].session!=r->session||task_routes[target].generation!=r->generation)return FXT_INVALID;
        tasks_terminal_signal(target);return 0;
    }
    if(r->operation==FXT_CLOSE){ep->active=0;endpoints[r->session-1].active=0;return 0;}
    if(r->operation==FXT_BIND_PROCESS)return bind_process(target,r->session,r->generation);
    if(r->operation==FXT_BIND_TASK){
        struct route *route;if(!target || target>=TASK_LIMIT || !task_owned_by(target,server_owner))return FXT_INVALID;
        if(files_session_create && files_session_create(target)<0)return FXT_FULL;
        route=task_routes+target;route->session=r->session;route->generation=r->generation;route->epoch=epoch;return 0;
    }
    return FXT_INVALID;
}
