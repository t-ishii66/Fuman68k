/* Original synchronous, nested mode-0 EXEC with per-invocation resume state. */
#include "exec.h"
#include "exec_workspace.h"
extern unsigned indos_suspend(void);
extern void indos_resume(unsigned);
#include "layout.h"
#include "exec_data.h"
#include "environment.h"
#include "process_name.h"
#include "process_psp.h"
#include "process_vectors.h"
#include "dos_vectors.h"
#include "files.h"
#include "console.h"
#include "fep_bridge.h"
#include "terminal_bridge.h"
#pragma weak terminal_bridge_inherit
#pragma weak terminal_bridge_finish
static int exec_terminal_inherit(unsigned parent,unsigned child)
{return terminal_bridge_inherit ? terminal_bridge_inherit(parent,child) : 0;}
static void exec_terminal_finish(unsigned process,int keep)
{if(terminal_bridge_finish)terminal_bridge_finish(process,keep);}
#pragma weak fep_bridge_finish
static void exec_fep_finish(unsigned process,int keep)
{if(fep_bridge_finish)fep_bridge_finish(process,keep);}
extern int memory_keep_pending(unsigned process);
extern unsigned memory_block_end(unsigned);
#include "memory_core.h"
#include "program_image.h"
#include "program_stream.h"
#include "exec_bind_file.h"
#include "preload_registry.h"
#include "exec_path.h"
#define ACTIVE (*(struct exec_context * volatile *)0x3074UL)
#define EXEC_MAX_DEPTH 8U
#define STACK_MAGIC 0x53435021U
#define ENVIRONMENT (*(volatile unsigned *)0x3078UL)
/* Public WAIT is global and non-consuming, including across root RUNs.
 * Failed EXEC preparation does not change the last completed result. */
static unsigned last_process_result;
void exec_record_result(unsigned result) { last_process_result=result; }
int dos_wait(void) { return (int)last_process_result; }
/* Current environment is a documented, application-writable PSP field.
 * The low-memory slot is only the shell fallback while no process runs. */
static unsigned char *current_environment(void)
{
    unsigned process=files_process_id();
    return (unsigned char *)(process ?
        process_psp_read((const unsigned char *)process+0x10) : ENVIRONMENT);
}
int dos_getenv(const char *name, const unsigned char *environment, unsigned char *output)
{
    if (!environment) environment = current_environment();
    return environment_get(name, environment, output);
}
int dos_setenv(const char *name, unsigned char *environment, const char *value)
{
    if (!environment) environment = current_environment();
    return environment_set(name, environment, value);
}
extern int cpu_vector_get(unsigned selector);
void process_psp_save_context(unsigned char *psp,unsigned ssp,unsigned sr)
{
    unsigned i;
    process_psp_write(psp+0x40,ssp);
    psp[0x44]=sr>>8;psp[0x45]=sr;
    psp[0x46]=sr>>8;psp[0x47]=sr;
    process_psp_write(psp+0x48,ssp);
    for(i=0;i<5;++i)process_psp_write(psp+0x4c+4*i,(unsigned)cpu_vector_get(42+i));
}
unsigned dos_setpdb(unsigned char *body)
{
    unsigned previous = files_process_id();
    /* SETPDB selects an existing public PDB; PSPSET performs initialization. */
    files_process_begin((unsigned)body - 16U);
    return previous ? previous + 16U : 0;
}

void dos_pspset(unsigned char *body,unsigned argument_sp)
{
    unsigned node=*(volatile unsigned *)FUMAN_DOS_FRAME;
    unsigned return_pc=*(volatile unsigned *)(node+FUMAN_DOS_PC_OFFSET);
    unsigned short sr=*(volatile unsigned short *)(node+FUMAN_DOS_SR_OFFSET);
    process_psp_initialize(body,(const unsigned char *)files_process_id(),
        (unsigned)body,return_pc,argument_sp,node+FUMAN_DOS_FRAME_BYTES,sr);
    files_process_begin((unsigned)body-16U);
}
extern unsigned dos_malloc(unsigned);
extern unsigned dos_mfree(unsigned);
extern void memory_save(struct memory_arena *);
extern void memory_restore(const struct memory_arena *);
extern void memory_child_begin(unsigned, unsigned);
extern void memory_finish(void);
extern void process_normal_return(void);
extern void process_cancel_return(void);
extern void process_error_return(void);
extern int exec_run(const struct exec_start *, struct exec_context *);
typedef char context_assembly_abi[(sizeof(struct exec_context)==16 &&
    __builtin_offsetof(struct exec_context,saved_usp)==4 &&
    __builtin_offsetof(struct exec_context,previous)==8 &&
    __builtin_offsetof(struct exec_context,depth)==12) ? 1 : -1];
struct exec_frame {
    struct exec_context context;
    struct memory_arena parent;
    unsigned parent_process, parent_dos_node, normal_return, normal_callback;
    unsigned char command[2];
    unsigned char environment[16];
    unsigned char kernel_stack[4096];
    struct exec_start start;
};
#ifdef __m68k__
/* Supervisor stacks survive every root/child heap operation. The bootstrap
 * reserves this once above the application arena, before DEVICE can EXEC. */
static struct exec_frame *exec_frames;
#else
static struct exec_frame exec_frames[EXEC_MAX_DEPTH];
#endif
/* Concurrent threads share a bounded pool, never a depth-indexed stack slot. */
static unsigned char exec_frame_used[EXEC_MAX_DEPTH];
static struct exec_frame *exec_frame_acquire(void)
{
    unsigned i;for(i=0;i<EXEC_MAX_DEPTH;++i)if(!exec_frame_used[i]){
        exec_frame_used[i]=1;return &exec_frames[i];
    }return 0;
}
static void exec_frame_release(struct exec_frame *frame)
{
    unsigned i;for(i=0;i<EXEC_MAX_DEPTH;++i)if(frame==&exec_frames[i]){
        exec_frame_used[i]=0;return;
    }
}
unsigned exec_workspace_bytes(void)
{
#ifdef __m68k__
    return sizeof(struct exec_frame)*EXEC_MAX_DEPTH;
#else
    return 0;
#endif
}
int exec_workspace_begin(void *storage,unsigned bytes)
{
#ifdef __m68k__
    unsigned long base=(unsigned long)storage;
    if(base<FUMAN_PSP_BASE || (base&3U) || bytes<exec_workspace_bytes() ||
       base>0x1000000UL-exec_workspace_bytes())return -8;
    if(exec_frames)return exec_frames==storage?0:-8;
    exec_frames=storage;
#else
    (void)storage;(void)bytes;
#endif
    return 0;
}
static int exec_workspace_ready(void)
{
#ifdef __m68k__
    return exec_frames!=0;
#else
    return 1;
#endif
}
/* Public PSP SSP denotes the application's saved supervisor stack, distinct
 * from the OS/EXEC C return frame. Restore that stack even when SUPER changed
 * the current mode between PSPSET and EXIT. */
extern unsigned memory_process_parent(unsigned);
unsigned *exec_psp_exit(void)
{
    static unsigned resume[4];
    struct exec_frame *frame=(struct exec_frame *)ACTIVE;
    unsigned process=files_process_id(),parent;
    const unsigned char *psp=(const unsigned char *)process;
    if(process==(frame ? frame->start.psp : *(volatile unsigned *)0x3044UL)) return 0;
    parent=memory_process_parent(process);
    if(!parent) return 0;
    resume[0]=process_psp_read(psp+0x14);
    resume[1]=process_psp_read(psp+0x3c);
    resume[3]=((unsigned)psp[0x44]<<8)|psp[0x45];
    resume[2]=process_psp_read(psp+0x40);
    files_process_finish();
    console_hendsp_finish(process,memory_keep_pending(process));
    exec_fep_finish(process,memory_keep_pending(process));
    exec_terminal_finish(process,memory_keep_pending(process));
    memory_finish();
    files_process_begin(parent);
    ENVIRONMENT=process_psp_read((const unsigned char *)parent+0x10);
    return resume;
}
static void put32(unsigned char *p, unsigned v) {
    p[0]=v>>24; p[1]=v>>16; p[2]=v>>8; p[3]=v;
}
/* The public normal return is the parent's actual continuation address.
 * Custom callbacks run only after EXEC has restored/free'd the child context,
 * by replacing the parent's saved CPU PC while keeping its SR/SP/registers. */
int exec_normal_exit(unsigned target)
{
    struct exec_frame *frame=(struct exec_frame *)ACTIVE;
    if(!frame) return 0;
    frame->normal_callback=target && target!=frame->normal_return ? target : 0;
    return 1;
}
static int exec_stream_read(void *context,unsigned char *destination,unsigned count)
{
    return dos_read(*(unsigned *)context,destination,count);
}
static int exec_bind_seek_file(void *context,unsigned long offset)
{
    if(offset>0x7fffffffUL) return -11;
    return dos_seek(*(unsigned *)context,(int)offset,0);
}
static void exec_bind_access_initialize(struct exec_bind_access *access,void *handle)
{
    access->context=handle;access->seek=exec_bind_seek_file;
    access->read=exec_stream_read;access->error=0;
}
static int exec_module_index(const char *name,const char *module_name)
{
    char canonical[PROCESS_NAME_INPUT_BYTES];
    unsigned drive,handle;int status,size,opened;
    struct exec_bind_access access;
    status=files_program_path(name,canonical,&drive);
    if(status<0) return status;
    opened=dos_open(name,0);if(opened<0) return opened;
    handle=(unsigned)opened;size=dos_seek(handle,0,2);
    if(size<0) status=size;
    else {exec_bind_access_initialize(&access,&handle);status=exec_bind_find(&access,(unsigned)size,module_name);}
    dos_close(handle);return status;
}
static int exec_load_only(const char *name,unsigned type,unsigned char *destination,
                          unsigned long limit,unsigned module)
{
    char canonical[PROCESS_NAME_INPUT_BYTES];
    unsigned drive,handle;
    int status,format,size,opened;
    struct exec_bind_access access;
    struct bind_member member;
    if(!destination || limit<(unsigned long)destination) return -8;
    status=files_program_path(name,canonical,&drive);
    if(status<0) return status;
    opened=dos_open(name,0);
    if(opened<0) return opened;
    handle=(unsigned)opened;
    format=program_format_from_name(canonical,type);
    if(format<0) {status=format;goto close;}
    size=dos_seek(handle,0,2);
    if(size<0) {status=size;goto close;}
    exec_bind_access_initialize(&access,&handle);
    status=exec_bind_slice(&access,(unsigned)size,format,module,&member);
    if(status<0) goto close;
    status=program_stream_load(exec_stream_read,&handle,member.bytes,destination,
        limit-(unsigned long)destination,(unsigned long)destination,format);
close:
    dos_close(handle);
    return status;
}
extern unsigned exec_parent_usp(void);
static struct preload_slot pending_programs[PRELOAD_SLOTS];
void exec_forget_memory(unsigned body,unsigned owner)
{
    if(owner){
        exec_fep_finish(owner,0);
        /* MFREE of ordinary data does not end its still-live process route. */
        if(!memory_block_end(owner))exec_terminal_finish(owner,0);
    }
    preload_forget(pending_programs,body,owner);
}
static void preload_register_results(const struct preload_slot *slot)
{
    unsigned node=*(volatile unsigned *)FUMAN_DOS_FRAME;
    unsigned values[5]={slot->psp,slot->program_end,slot->command,
                        slot->environment,slot->entry};
    exec_loaded_registers((unsigned char *)node,values);
}
static int exec_preload(const char *name,unsigned type,const unsigned char *command,
                        const unsigned char *environment,unsigned module)
{
    struct preload_slot *slot=preload_available(pending_programs);
    struct x_image image;
    struct exec_inputs inputs;
    struct exec_bind_access access;
    struct bind_member member;
    char canonical[PROCESS_NAME_INPUT_BYTES];
    unsigned drive,handle,largest,body,psp,i,parent=files_process_id();
    int opened,format,size,status;
    if(!slot) return -8;
    status=files_program_path(name,canonical,&drive);
    if(status<0) return status;
    opened=dos_open(name,0);
    if(opened<0) return opened;
    handle=(unsigned)opened;body=0;
    format=program_format_from_name(canonical,type);
    if(format<0) {status=format;goto close;}
    if(format==PROGRAM_FORMAT_Z) {status=-11;goto close;}
    size=dos_seek(handle,0,2);
    if(size<0) {status=size;goto close;}
    exec_bind_access_initialize(&access,&handle);
    status=exec_bind_slice(&access,(unsigned)size,format,module,&member);
    if(status<0) goto close;
    largest=dos_malloc(0x7fffffffU);
    if((largest&0xff000000U)!=0x81000000U || (largest&0xffffffU)<240+2048) {
        status=-8;goto close;
    }
    largest&=0xffffffU;body=dos_malloc(largest);
    if((int)body<0) {body=0;status=-8;goto close;}
    psp=body-16;
    status=program_stream_load_image(exec_stream_read,&handle,member.bytes,
        (unsigned char *)(psp+256),largest-240-2048,psp+256,format,&image);
    dos_close(handle);
    if(status<0) goto release;
    if(!environment) environment=current_environment();
    status=exec_prepare_inputs(&inputs,command,environment,slot->empty_command,slot->empty_environment);
    if(status<0) goto release;
    for(i=16;i<256;++i) ((unsigned char *)psp)[i]=0;
    status=process_name_set((unsigned char *)psp,canonical,drive);
    if(status<0) goto release;
    slot->psp=psp;slot->entry=psp+256+image.entry;
    slot->program_end=psp+256+image.bss_end;slot->parent=parent;
    slot->command=(unsigned)inputs.command;slot->environment=(unsigned)inputs.environment;
    put32((unsigned char *)(psp+0x10),slot->environment);
    put32((unsigned char *)(psp+0x20),slot->command);
    put32((unsigned char *)(psp+0x30),psp+256+image.bss_start);
    put32((unsigned char *)(psp+0x34),psp+256+image.bss_start);
    put32((unsigned char *)(psp+0x38),slot->program_end);
    put32((unsigned char *)(psp+0x3c),exec_parent_usp());
    slot->state=1;preload_register_results(slot);files_process_begin(psp);
    return (int)slot->entry;
close:
    dos_close(handle);
release:
    if(body) dos_mfree(body);
    return status;
}
static int exec_preloaded_run(unsigned entry)
{
    struct preload_slot *slot=preload_find(pending_programs,entry);
    struct exec_frame *frame;
    unsigned end,node,old_environment=ENVIRONMENT;
    int status;
    if(!slot) return -11;
    if(!exec_workspace_ready())return -8;
    end=memory_block_end(slot->psp);
    if(end<slot->program_end) {slot->state=0;return -11;}
    if(ACTIVE && ACTIVE->depth>=EXEC_MAX_DEPTH) return -8;
    frame=exec_frame_acquire();if(!frame)return -8;
    frame->context.previous=ACTIVE;frame->context.depth=ACTIVE ? ACTIVE->depth+1 : 1;
    node=*(volatile unsigned *)FUMAN_DOS_FRAME;frame->parent_dos_node=node;
    frame->normal_return=node ? *(volatile unsigned *)(node+FUMAN_DOS_PC_OFFSET) : (unsigned)process_normal_return;
    frame->normal_callback=0;frame->parent_process=slot->parent;
    if(exec_terminal_inherit(slot->parent,slot->psp)<0){exec_frame_release(frame);return -8;}
    memory_save(&frame->parent);memory_child_begin(slot->psp,end);
    files_process_begin(slot->psp);
    frame->start.psp=slot->psp;frame->start.end=slot->program_end;
    frame->start.command=slot->command;frame->start.environment=slot->environment;
    frame->start.entry=slot->entry;frame->start.usp=exec_parent_usp();
    frame->start.ssp=(unsigned)(frame->kernel_stack+sizeof(frame->kernel_stack))&~3U;
    put32((unsigned char *)(slot->psp+0x14),frame->normal_return);
    put32((unsigned char *)(slot->psp+0x18),(unsigned)process_cancel_return);
    put32((unsigned char *)(slot->psp+0x1c),(unsigned)process_error_return);
    process_psp_save_context((unsigned char *)slot->psp,frame->start.ssp,
        node ? *(volatile unsigned short *)(node+FUMAN_DOS_SR_OFFSET) : 0);
    put32(frame->kernel_stack,STACK_MAGIC);slot->state=2;
    ENVIRONMENT=slot->environment;ACTIVE=&frame->context;
    {
        unsigned indos_saved=indos_suspend();
        status=exec_run(&frame->start,&frame->context);
        indos_resume(indos_saved);
    }
    if(frame->kernel_stack[0]!=0x53 || frame->kernel_stack[1]!=0x43 ||
       frame->kernel_stack[2]!=0x50 || frame->kernel_stack[3]!=0x21) status=0x20000;
    exec_record_result((unsigned)status);files_process_finish();
    console_hendsp_finish(files_process_id(),memory_keep_pending(files_process_id()));
    exec_fep_finish(files_process_id(),memory_keep_pending(files_process_id()));
    exec_terminal_finish(files_process_id(),memory_keep_pending(files_process_id()));
    memory_finish();memory_restore(&frame->parent);files_process_begin(frame->parent_process);
    ENVIRONMENT=old_environment;ACTIVE=frame->context.previous;slot->state=0;
    if(frame->normal_callback && frame->parent_dos_node)
        *(volatile unsigned *)(frame->parent_dos_node+FUMAN_DOS_PC_OFFSET)=frame->normal_callback;
    exec_frame_release(frame);return status;
}
static int exec_path_regular_file(void *context,const char *name)
{
    int attribute;
    (void)context;
    /* Attribute lookup preserves public file-search cursors and handles. */
    attribute=dos_chmod(name,0xffffU);
    return attribute>=0 && !(attribute&0x18);
}
int dos_exec(unsigned mode, const char *name, const unsigned char *command,
             const unsigned char *environment)
{
    unsigned block, largest;
    unsigned end, psp, i, parent_usp, program_drive, old_environment = ENVIRONMENT;
    int handle, size, status, format;
    unsigned type=(unsigned long)name>>24;
    unsigned module=exec_bind_module(mode);
    struct exec_bind_access access;
    struct bind_member member;
    char program_name[PROCESS_NAME_INPUT_BYTES];
    struct exec_frame *frame=0;
    struct x_image prepared;
    struct exec_inputs inputs;
    unsigned char *image;
    name=(const char *)((unsigned long)name&0xffffffUL);
    mode=exec_bind_control(mode);
    if(mode==5) return exec_module_index(name,(const char *)command);
    if(mode==3) return exec_load_only(name,type,(unsigned char *)command,(unsigned long)environment,module);
    if(mode==2) return exec_path_split((char *)name,(unsigned char *)command,
        environment ? environment : current_environment(),exec_path_regular_file,0);
    if(mode==1) return exec_preload(name,type,command,environment,module);
    if(mode==4) return exec_preloaded_run((unsigned)name);
    if (mode) return -1;
    if(!exec_workspace_ready())return -8;
    if (ACTIVE && ACTIVE->depth>=EXEC_MAX_DEPTH) return -8;
    status = files_program_path(name, program_name, &program_drive);
    if (status < 0) return status;
    handle = dos_open(name, 0);
    if (handle < 0) return handle;
    format=program_format_from_name(program_name,type);
    if(format<0) {status=format;goto close_only;}
    if(format==PROGRAM_FORMAT_Z) {status=-11;goto close_only;}
    size = dos_seek(handle, 0, 2);
    if (size < (format==PROGRAM_FORMAT_R ? 1 : 64)) {
        status = size < 0 ? size : -11; goto close_only;
    }
    exec_bind_access_initialize(&access,&handle);
    status=exec_bind_slice(&access,(unsigned)size,format,module,&member);
    if(status<0) goto close_only;
    size=(int)member.bytes;
    largest = dos_malloc(0x7fffffffU);
    if ((largest & 0xff000000U) != 0x81000000U) { status=-8; goto close_only; }
    largest &= 0xffffffU;
    /* Retain conservative image headroom; entry USP follows the caller. */
    if (largest < 240+2048 || (unsigned)size > largest-240-2048) {
        status=-8; goto close_only;
    }
    block = dos_malloc(largest);
    if ((int)block < 0) { status=-8; goto close_only; }
    frame=exec_frame_acquire();if(!frame){dos_close(handle);status=-8;goto free_only;}
    psp = block - 16;
    end = (block + largest) & ~15U;
    image = (unsigned char *)(psp+256);
    status = dos_read(handle, image, (unsigned)size);
    dos_close(handle);
    if (status != size) { if (status >= 0) status=-13; goto free_only; }
    status = program_image_prepare(image, (unsigned)size, end-2048-psp-256,
                             psp+256, format, &prepared);
    if (status < 0) goto free_only;
    if (!environment) environment=current_environment();
    status=exec_prepare_inputs(&inputs,command,environment,frame->command,frame->environment);
    if (status<0) goto free_only;
    frame->context.previous=ACTIVE;
    frame->context.depth=ACTIVE ? ACTIVE->depth+1 : 1;
    frame->parent_dos_node=*(volatile unsigned *)FUMAN_DOS_FRAME;
    frame->normal_return=frame->parent_dos_node ?
        *(volatile unsigned *)(frame->parent_dos_node+FUMAN_DOS_PC_OFFSET) : (unsigned)process_normal_return;
    frame->normal_callback=0;
    frame->parent_process=files_process_id();
    for(i=16;i<256;i++) ((unsigned char *)psp)[i]=0;
    status=process_name_set((unsigned char *)psp,program_name,program_drive);
    if(status<0) goto free_only;
    if(exec_terminal_inherit(frame->parent_process,psp)<0){status=-8;goto free_only;}
    memory_save(&frame->parent);
    memory_child_begin(psp,end);
    put32((unsigned char *)(psp+0x30),psp+256+prepared.bss_start);
    put32((unsigned char *)(psp+0x34),psp+256+prepared.bss_start);
    files_process_begin(psp);
    frame->start.psp=psp;
    frame->start.end=psp+256+prepared.bss_end;
    frame->start.command=(unsigned)inputs.command;
    frame->start.environment=(unsigned)inputs.environment;
    put32((unsigned char *)(psp+0x14),frame->normal_return);
    put32((unsigned char *)(psp+0x18),(unsigned)process_cancel_return);
    put32((unsigned char *)(psp+0x1c),(unsigned)process_error_return);
    put32((unsigned char *)(psp+0x10),frame->start.environment);
    put32((unsigned char *)(psp+0x20),frame->start.command);
    put32((unsigned char *)(psp+0x38),frame->start.end);
    parent_usp=exec_parent_usp();
    put32((unsigned char *)(psp+0x3c),parent_usp);
    {
        unsigned node=frame->parent_dos_node;
        unsigned short parent_sr=node ? *(volatile unsigned short *)(node+FUMAN_DOS_SR_OFFSET) : 0;
        process_psp_save_context((unsigned char *)psp,
            (unsigned)(frame->kernel_stack+sizeof(frame->kernel_stack))&~3U,parent_sr);
    }
    frame->start.entry=psp+256+prepared.entry;
    frame->start.usp=parent_usp;
    frame->start.ssp=(unsigned)(frame->kernel_stack+sizeof(frame->kernel_stack))&~3U;
    put32(frame->kernel_stack,STACK_MAGIC);
    ENVIRONMENT=frame->start.environment;
    ACTIVE=&frame->context;
    {
        unsigned indos_saved=indos_suspend();
        status=exec_run(&frame->start,&frame->context);
        indos_resume(indos_saved);
    }
    if(frame->kernel_stack[0]!=0x53 || frame->kernel_stack[1]!=0x43 ||
       frame->kernel_stack[2]!=0x50 || frame->kernel_stack[3]!=0x21) status=0x20000;
    exec_record_result((unsigned)status);
    files_process_finish();
    console_hendsp_finish(files_process_id(),memory_keep_pending(files_process_id()));
    exec_fep_finish(files_process_id(),memory_keep_pending(files_process_id()));
    exec_terminal_finish(files_process_id(),memory_keep_pending(files_process_id()));
    memory_finish();
    memory_restore(&frame->parent);
    files_process_begin(frame->parent_process);
    ENVIRONMENT=old_environment;
    ACTIVE=frame->context.previous;
    if(frame->normal_callback && frame->parent_dos_node)
        *(volatile unsigned *)(frame->parent_dos_node+FUMAN_DOS_PC_OFFSET)=frame->normal_callback;
    exec_frame_release(frame);return status;
free_only:
    if(frame)exec_frame_release(frame);
    dos_mfree(block);
    return status;
close_only:
    dos_close(handle);
    return status;
}

/* The shell owns this public block across root RUNs. Files end below
 * $3400; the environment is $34a0..$34df, below the kernel; EXEC preparation uses the saved OS stack. */
void exec_environment_begin(void)
{
    unsigned char *root=(unsigned char *)0x34a0UL;
    exec_empty_environment(root,EXEC_ROOT_ENVIRONMENT_BYTES);
    ENVIRONMENT=(unsigned)root;
}
unsigned char *exec_root_environment(void)
{
    return (unsigned char *)0x34a0UL;
}

/* CPU/IOCS selectors use public vector RAM; return slots are process-local. */
extern int cpu_vector_get(unsigned selector);
extern int cpu_vector_set(unsigned selector,unsigned value);
int dos_intvcg(unsigned selector)
{
    if(selector<=0x1ffU) return cpu_vector_get(selector);
    if(dos_vector_address(selector)) return dos_vector_get(selector);
    unsigned psp=files_process_id();
    return psp ? process_vector_get((const unsigned char *)psp,selector) : -1;
}
int dos_intvcs(unsigned selector,unsigned value)
{
    if(selector<=0x1ffU) return cpu_vector_set(selector,value);
    if(dos_vector_address(selector)) return dos_vector_set(selector,value);
    unsigned psp=files_process_id();
    return psp ? process_vector_set((unsigned char *)psp,selector,value) : -1;
}

/* A killed thread never resumes its synchronous EXEC chain. Release only
 * pool entries owned by that chain, after leaving its last active SSP. */
extern int memory_task_process_release(unsigned);
extern void tasks_process_exiting(unsigned,int);
void exec_task_abandon(unsigned active)
{
    struct exec_context *context=(struct exec_context *)active;
    unsigned i,hops=EXEC_MAX_DEPTH;
    while(context&&hops--){
        struct exec_frame *frame=0;struct exec_context *previous;
        for(i=0;i<EXEC_MAX_DEPTH;++i)if(&exec_frames[i].context==context&&exec_frame_used[i]){frame=&exec_frames[i];break;}
        if(!frame)break;previous=context->previous;
        for(i=0;i<PRELOAD_SLOTS;++i)if(pending_programs[i].state==2 && pending_programs[i].psp==frame->start.psp)
            pending_programs[i].state=0;
        exec_terminal_finish(frame->start.psp,0);
        tasks_process_exiting(frame->start.psp,0);
        (void)memory_task_process_release(frame->start.psp);
        exec_forget_memory(0,frame->start.psp);exec_frame_release(frame);context=previous;
    }
}
