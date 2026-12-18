#include "tasks.h"
/* Independent CONFIG.SYS bootstrap using the public DEVICE request ABI.
 * Driver images grow bottom-up; workspaces grow down from below COMMON.
 * Failed INIT allocations remain reserved: a driver may have installed hooks.
 */
#include "device_runtime.h"
#include "device_loader.h"
#include "device_arena.h"
#include "device_memory.h"
#include "exec_workspace.h"
#include "exec.h"
#include "device_chars.h"
#include "human_name.h"
#include "config_devices.h"
#include "files.h"
#include "layout.h"
#include "bootpolicy.h"
#include "console.h"
#include "dpb.h"
#include "block_driver.h"
struct resident_unit {
    unsigned long header,strategy,interrupt;
    unsigned unit;
    unsigned char bpb[12],dpb[DPB_BYTES];
};
static struct resident_unit *units;
static struct device_chars_state *characters;
static unsigned unit_count,arena_top,application_limit,booted,driver_low,memory_conflict;
static unsigned char *chain_tail;
static const char *failed_line;
static const char *install_stage,*failed_stage;
static unsigned failure_count,failure_status,failure_reported;
static unsigned failed_process;
static unsigned failed_init_status,failed_init_range_valid;
static unsigned unsupported_opcode,failed_unsupported_opcode;
unsigned device_runtime_initializing;
static unsigned dos_error_opcode,dos_error_result,failed_dos_opcode,failed_dos_result;
void device_runtime_dos_error(unsigned opcode,unsigned result)
{
    if(!device_runtime_initializing || (int)result>=0)return;
    if(result<0xffffffddU){
        /* Availability replies encode a size. Report only the memory error
         * class, never that size or a pointer-shaped negative value. */
        if(((result>>24)!=0x81U && (result>>24)!=0x82U) ||
           (opcode!=0xff48U && opcode!=0xff4aU && opcode!=0xff58U &&
            opcode!=0xff88U && opcode!=0xff7dU && opcode!=0xffadU))return;
        result=(unsigned)-8;
    }
    dos_error_opcode=opcode&0xffffU;dos_error_result=result;
}
extern void os_work_refresh(void) __attribute__((weak));
extern void os_work_init_begin(void) __attribute__((weak));
extern int os_work_init_end(void) __attribute__((weak));
unsigned device_runtime_last_header(void)
{return (unsigned)(uintptr_t)(chain_tail?chain_tail:fuman_block_header);}
/* Explain a rejected public DOS request without exposing its arguments,
 * program counter, registers, or any driver's implementation. */
void device_runtime_unsupported(unsigned opcode)
{if(device_memory_active())unsupported_opcode=opcode&0xffffU;}
extern void files_device_attach(void);
extern unsigned files_hdd_workspace_bytes(void);
extern void files_hdd_workspace_begin(void *);
static void failure(int status,const char *line)
{++failure_count;failure_status=(unsigned)status;failed_line=line;failed_stage=install_stage;failed_process=0;}
static void report_hex(unsigned v)
{
    char text[9];unsigned i;
    for(i=0;i<8;++i)text[7-i]="0123456789ABCDEF"[(v>>(i*4))&15];
    text[8]=0;console_puts(text);
}
void device_runtime_report(void)
{
    if(!failure_count||failure_reported)return;
    failure_reported=1;
    console_puts(failed_process?"Fuman68k: PROCESS errors ":"Fuman68k: DEVICE errors ");report_hex(failure_count);
    console_puts(" last ");report_hex(failure_status);console_puts(": ");
    if(failed_stage){console_puts("\r\nDEVICE stage: ");console_puts(failed_stage);console_puts("\r\n");}
    if(failed_stage && failed_stage[0]=='I'){
        console_puts("\r\nINIT reply status=");report_hex(failed_init_status);
        console_puts("\r\nINIT resident range=");
        console_puts(failed_init_range_valid?"valid":"invalid");
        console_puts("\r\n");
        if(failed_unsupported_opcode){
            console_puts("INIT unsupported DOS opcode=");
            report_hex(failed_unsupported_opcode);console_puts("\r\n");
        }
        if(failed_dos_opcode){
            console_puts("INIT last DOS error=");report_hex(failed_dos_opcode);
            console_puts("/");report_hex(failed_dos_result);console_puts("\r\n");
        }
    }
    console_puts(failed_line?failed_line:"CONFIG.SYS");console_puts("\r\n");
}
static int driver_invoke(void *context,uint32_t strategy,uint32_t interrupt,unsigned char *request)
{return device_strategy_interrupt(context,(unsigned long)strategy,(unsigned long)interrupt,request);}
static void char_remove_owner(uint32_t owner)
{
    unsigned i;
    if(characters && owner)for(i=0;i<DEVICE_CHARS_SLOTS;++i)
        if(characters->entry[i].valid && characters->entry[i].owner==owner)
            characters->entry[i].valid=0;
}
int device_runtime_name(const char *name,unsigned *kind,unsigned *info)
{
    unsigned char key[8];unsigned i,n,leaf=0,end,base,bad_drive=0,colon=0;int slot;
    if(!name||!kind||!info)return -13;
    if(!characters)return 0;
    for(n=0;n<256 && name[n];++n){}
    if(n==256)return -3;
    if(n>=2 && name[1]==':') {
        unsigned c=(unsigned char)name[0];if(c>='a'&&c<='z')c-=32;
        bad_drive=c<'A'||c>'Z';leaf=2;
    }
    for(i=leaf;i<n;++i) {
        if(human_name_lead((unsigned char)name[i]) && i+1<n){++i;continue;}
        if(name[i]=='\\')leaf=i+1;
        if(name[i]==':')colon=1;
    }
    end=n;while(leaf<end && name[leaf]==' ')++leaf;
    while(end>leaf && name[end-1]==' ')--end;
    for(base=leaf;base<end;++base) {
        if(human_name_lead((unsigned char)name[base]) && base+1<end){++base;continue;}
        if(name[base]=='.'||name[base]==':')break;
    }
    while(base>leaf && name[base-1]==' ')--base;
    if(base==leaf || base-leaf>8)return 0;
    for(i=0;i<8;++i)key[i]=i<base-leaf?(unsigned char)name[leaf+i]:' ';
    slot=device_chars_find(characters,key);if(slot<0)return 0;
    if(bad_drive)return -15;
    if(colon)return -13;
    *kind=4U+(unsigned)slot;*info=0x80c0;return 1;
}
int device_runtime_char(unsigned kind,unsigned command,void *buffer,unsigned count)
{
    struct device_chars_result result;int status;
    if(!characters||kind<4||kind-4>=DEVICE_CHARS_SLOTS)return -6;
    status=device_chars_transfer(characters,kind-4,command,(uint32_t)(uintptr_t)buffer,
        count,driver_invoke,0,&result);
    return status?status:(int)result.bytes;
}
static unsigned long rd32(const unsigned char *p){return dpb_read_long(p);}
static void clear(void *p,unsigned n){unsigned char *b=p;while(n--)*b++=0;}
void *device_runtime_alloc(unsigned bytes)
{
    uint32_t base,floor;
    unsigned i;
    if(memory_conflict || device_arena_floor(driver_low?driver_low:FUMAN_PSP_BASE,&floor) ||
       !bytes || device_loader_reservation(arena_top,bytes,floor,&base)) return 0;
    if(device_memory_clamp(base))return 0;
    arena_top=base;
    if(base-FUMAN_APP_STACK_BYTES<application_limit)
        application_limit=base-FUMAN_APP_STACK_BYTES;
    for(i=0;i<bytes;++i)((unsigned char *)base)[i]=0;
    return (void *)base;
}
/* A driver may reserve upper memory through the published bootstrap limit.
 * Commit all allocator/workspace/root ceilings together; never undo on failure. */
int device_runtime_lower_limit(unsigned top)
{
    if(memory_conflict || !device_runtime_initializing || (top&15U) || top>arena_top)return -13;
    if(device_memory_clamp(top))return -8;
    arena_top=top;
    if(top-FUMAN_APP_STACK_BYTES<application_limit)
        application_limit=top-FUMAN_APP_STACK_BYTES;
    return 0;
}
unsigned device_application_base(void)
{return driver_low?driver_low:FUMAN_PSP_BASE;}
unsigned device_application_end(unsigned original)
{return memory_conflict?0:booted && application_limit ? application_limit : original;}
unsigned device_runtime_count(void){return unit_count;}
unsigned device_runtime_drive(unsigned i){return i<unit_count ? 4U+i : 26U;}
unsigned device_runtime_unit(unsigned i){return i<unit_count ? units[i].unit : 0;}
const unsigned char *device_runtime_bpb(unsigned i){return i<unit_count ? units[i].bpb : 0;}
unsigned long device_runtime_header(unsigned i){return i<unit_count ? units[i].header : 0;}
unsigned char *device_runtime_dpb(unsigned i){return i<unit_count ? units[i].dpb : 0;}
static int transfer(unsigned i,unsigned command,unsigned long sector,unsigned long count,void *buffer)
{
    unsigned char request[26];
    struct resident_unit *u;
    if(i>=unit_count)return -15;
    u=units+i;clear(request,sizeof(request));
    request[0]=26;request[1]=(unsigned char)u->unit;request[2]=(unsigned char)command;
    dpb_long(request+14,(unsigned long)buffer);
    dpb_long(request+18,count);dpb_long(request+22,sector);
    if(device_strategy_interrupt(0,u->strategy,u->interrupt,request))return -13;
    return request[3] || request[4] ? -13 : 0;
}
int device_runtime_check(unsigned i)
{
    unsigned char request[26];struct resident_unit *u;
    if(i>=unit_count)return -15;
    u=units+i;clear(request,sizeof(request));request[0]=26;
    request[1]=(unsigned char)u->unit;request[2]=1;
    request[13]=u->bpb[10];
    if(device_strategy_interrupt(0,u->strategy,u->interrupt,request))return -13;
    if(request[3] || request[4])return -13;
    /* Public -1 means changed OR unknown, not a transport error. The volume
     * layer revalidates committed metadata before trusting a mounted cache. */
    return request[14]==255 ? 2 : 0;
}
int device_runtime_read(unsigned i,unsigned long s,unsigned long n,unsigned char *p)
{return transfer(i,4,s,n,p);}
int device_runtime_write(unsigned i,unsigned long s,unsigned long n,const unsigned char *p)
{return transfer(i,8,s,n,(void *)p);}
static int resident_pointer(const struct device_loader_image *image,unsigned end,
                            unsigned long p,unsigned bytes)
{return !(p&1) && p>=image->base && p<=end && bytes<=end-p;}
static int install(const struct config_device_line *line,uint32_t *owner)
{
    unsigned char header[64],*buffer,*args;
    struct device_loader_image image;
    struct device_loader_header h;
    struct device_loader_result result;
    unsigned size,needed,memory_bytes,headers,i,j,start;
    unsigned base,capacity,returned=0,next,old_process,boot_process,init_capacity;
    int fd,status;
    *owner=0;
    install_stage="open";
    fd=dos_open(line->path,0);if(fd<0)return fd;
    /* Allocate every known upper workspace before admitting an expandable
     * INIT extent. Later volume attachments have an explicit reserved gap. */
    if(!units){
        units=device_runtime_alloc(sizeof(*units)*DEVICE_RUNTIME_UNITS);
        if(!units){dos_close((unsigned)fd);return -8;}
    }
    if(!characters){
        characters=device_runtime_alloc(sizeof(*characters));
        if(!characters){dos_close((unsigned)fd);return -8;}
        device_chars_initialize(characters);
    }
    args=device_runtime_alloc(line->args_bytes);
    if(!args){dos_close((unsigned)fd);return -8;}
    for(i=0;i<line->args_bytes;++i)args[i]=line->args[i];
    status=dos_read((unsigned)fd,header,sizeof(header));
    size=(unsigned)dos_seek((unsigned)fd,0,2);
    if(status!=64 || (int)size<64 || header[0]!='H' || header[1]!='U'){
        dos_close((unsigned)fd);return -11;
    }
    memory_bytes=rd32(header+12);
    if(memory_bytes>0xc00000U || rd32(header+16)>0xc00000UL-memory_bytes){
        dos_close((unsigned)fd);return -8;
    }
    memory_bytes+=rd32(header+16);
    if(rd32(header+20)>0xc00000UL-memory_bytes){dos_close((unsigned)fd);return -8;}
    memory_bytes+=rd32(header+20);
    needed=memory_bytes>size ? memory_bytes : size;
    if(device_memory_image_begin(needed,&base,&capacity)){
        dos_close((unsigned)fd);return -8;
    }
    buffer=(unsigned char *)(uintptr_t)base;*owner=base;
    status=dos_seek((unsigned)fd,0,0);
    if(!status)status=dos_read((unsigned)fd,buffer,size);
    dos_close((unsigned)fd);
    if(status!=(int)size){status=-13;goto failed;}
    install_stage="HU image";
    status=device_loader_prepare(buffer,size,capacity,base,DEVICE_LOADER_HU,&image);
    if(status)goto failed;
    install_stage="headers";
    status=device_loader_validate(&image,&headers);if(status)goto failed;
    for(i=0;i<headers;++i){
        unsigned char request[26];
        status=device_loader_header(&image,i,&h);if(status)goto failed;
        if(!(h.attribute&0x8000U) && unit_count==DEVICE_RUNTIME_UNITS){status=-8;goto failed;}
        status=device_loader_request_init(request,h.attribute,(unsigned long)args,4+unit_count);
        if(status)goto failed;
        result.resident_end=0;
        result.status=0;
        install_stage="INIT";
        image.capacity=device_memory_image_capacity();init_capacity=image.capacity;
        boot_process=device_memory_boot_process((unsigned)(uintptr_t)exec_root_environment());
        if(!boot_process){status=-7;goto failed;}
        old_process=files_process_id();
        files_process_begin(boot_process);
        unsupported_opcode=0;
        dos_error_opcode=dos_error_result=0;
        if(os_work_init_begin)os_work_init_begin();
        device_memory_init_enter();
        device_runtime_initializing=1;
        status=device_loader_initialize(&image,i,request,driver_invoke,0,&result);
        /* Protect this reply before a final published-limit change is accepted.
         * Earlier headers stay in the same MCB high-water until final finish. */
        capacity=device_memory_image_capacity();
        if(result.resident_end>base && result.resident_end-base<=capacity)
            (void)device_memory_image_protect(result.resident_end);
        else if(result.resident_end>base && result.resident_end-base<=init_capacity)
            memory_conflict=1; /* Never reuse a returned extent lost to a lower limit. */
        if(os_work_init_end && os_work_init_end()){
            status=-13;install_stage="OS work write";
        }
        device_runtime_initializing=0;
        device_memory_init_leave();
        files_process_begin(old_process);
        capacity=device_memory_image_capacity();
        if(result.resident_end>base && result.resident_end-base>capacity)status=-13;
        if(result.resident_end>base && result.resident_end-base<=capacity &&
           result.resident_end>returned)returned=result.resident_end;
        if(status){
            failed_init_status=result.status;
            failed_init_range_valid=result.resident_end>base && result.resident_end-base<=capacity;
            failed_unsupported_opcode=unsupported_opcode;
            failed_dos_opcode=dos_error_opcode;failed_dos_result=dos_error_result;
            goto failed;
        }
        status=device_loader_refresh(&image,&h,result.resident_end);
        if(status)goto failed;
        if(h.attribute&0x8000U){
            status=device_chars_add(characters,&h,image.base,image.base,result.resident_end);
            if(status<0)goto failed;
            continue;
        }
        /* BPBs are copied now to create OS-owned DPBs. INIT-only constants
         * may occupy the declared image tail discarded by resident_end.
         * Admit only initialized HU storage or the validated retained extent,
         * never the whole unused expansion arena. Entry points stay resident. */
        unsigned readable_end=image.base+image.image_bytes;
        if(result.resident_end>readable_end)readable_end=result.resident_end;
        install_stage="BPB table";
        if(result.units>DEVICE_RUNTIME_UNITS-unit_count ||
           (result.units && !resident_pointer(&image,readable_end,result.bpb_table,result.units*4))){status=-13;goto failed;}
        start=unit_count;
        for(j=0;j<result.units;++j){
            unsigned long address=rd32((const unsigned char *)result.bpb_table+j*4);
            struct resident_unit *u=units+start+j;
            install_stage="BPB";
            if(!resident_pointer(&image,readable_end,address,12)){status=-13;goto failed;}
            u->header=h.address;u->strategy=h.strategy;u->interrupt=h.interrupt;u->unit=j;
            u->dpb[1]=(unsigned char)j;
            for(status=0;status<12;++status)u->bpb[status]=((const unsigned char *)address)[status];
        }
        unit_count+=result.units;
    }
    install_stage="resident end";
    if(device_memory_image_finish(returned,1)){status=-13;goto failed;}
    next=device_memory_floor();
    driver_low=next;
    if(!chain_tail)chain_tail=fuman_block_header;
    dpb_long(chain_tail,(unsigned long)buffer);
    chain_tail=(unsigned char *)h.address;
    if(os_work_refresh)os_work_refresh();
    return 0;
failed:
    /* Even a failed INIT may have installed hooks. Keep its declared image
     * and every returned extent that lies inside the admitted arena. */
    (void)device_memory_image_finish(returned,0);
    driver_low=device_memory_floor();
    return status;
}
void device_runtime_boot(unsigned upper)
{
    unsigned used=0,start,i;int fd,n,status;
    unsigned char *config_text;
    struct config_device_line line;
    if(booted)return;
    booted=1;tasks_initialize(upper);driver_low=FUMAN_PSP_BASE;arena_top=upper;application_limit=upper;
    device_memory_configure(upper);
    {unsigned bytes=exec_workspace_bytes();
     void *workspace=bytes?device_runtime_alloc(bytes):0;
     if(exec_workspace_begin(workspace,bytes))failure(-8,"EXEC workspace");}
    {unsigned bytes=files_hdd_workspace_bytes();
     void *workspace=bytes?device_runtime_alloc(bytes):0;
     files_hdd_workspace_begin(workspace);}
    fd=dos_open("CONFIG.SYS",0);
    if(fd==-2)return;
    if(fd<0){failure(fd,"CONFIG.SYS");return;}
    config_text=device_runtime_alloc(4097);
    if(!config_text){dos_close((unsigned)fd);failure(-8,"CONFIG.SYS");return;}
    n=dos_read((unsigned)fd,config_text,4096);
    if(n>0)used=(unsigned)n;
    if(n==4096){
        unsigned char extra;
        if(dos_read((unsigned)fd,&extra,1)!=0)n=-8;
    }
    dos_close((unsigned)fd);
    if(n<0){failure(n,"CONFIG.SYS");return;}
    config_text[used]=0;
    start=0;
    for(i=0;i<=used;++i)if(i==used || config_text[i]=='\r' || config_text[i]=='\n'){
        install_stage=0;
        status=tasks_config_line(config_text+start,i-start);
        if(status){
            if(status<0){failure(status,"PROCESS");failed_process=1;}
            start=i+1;continue;
        }
        status=config_devices_parse(config_text+start,i-start,&line);
        if(status==1){
            unsigned previous_units=unit_count;uint32_t owner=0;
            status=install(&line,&owner);
            if(status){
                char_remove_owner(owner);unit_count=previous_units;
                config_text[i]=0;failure(status,(const char *)config_text+start);
                if(memory_conflict)break;
            }
        }else if(status<0){config_text[i]=0;failure(status,(const char *)config_text+start);}
        start=i+1;
    }
    if(!memory_conflict){status=tasks_config_finish();if(status){failure(status,"PROCESS timer");failed_process=1;}}
    device_memory_freeze();
    if(!memory_conflict)files_device_attach();
}
