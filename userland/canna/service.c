/* Original Fuman68k resident Canna worker and controller, MIT.
 * Dictionary access occurs only in this task, never in an input/IRQ hook. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <x68k/dos.h>
#define CANNA_NEW_WCHAR_AWARE
#define CANNA_WCHAR16
#include <canna/RK.h>
#include "compose.h"
#include "service.h"
#include "../../src/fep_bridge.h"

static struct fep_shared channel;
static unsigned char user_stack[24576] __attribute__((aligned(4)));
static unsigned char supervisor_stack[32768] __attribute__((aligned(4)));
static unsigned char environment[4096] __attribute__((aligned(4)));
static struct dos_prcctrl mailbox;
static unsigned char message[16];
static struct fcan_compose preedit;
static uint16_t candidate[1024];
static unsigned char display[2049];
static int context,clauses,clause,selected,on;
static uint32_t generation;
static int service_id;

/* Fuman extension only. Other KNJCTRL arguments retain the absent-FEP result. */
static int control(struct fep_request *request)
{
    register int result __asm__("d0");
    __asm__ volatile("move.l %1,-(%%sp)\n\t"
                     "move.l #0x46504531,-(%%sp)\n\t"
                     ".word 0xff22\n\taddq.l #8,%%sp"
                     :"=d"(result):"a"(request):"d1","d2","a0","a1","cc","memory");
    return result;
}
static void request_init(struct fep_request *r,unsigned op)
{memset(r,0,sizeof *r);r->version=1;r->operation=op;}
static void end_conversion(void)
{if(clauses){RkwEndBun(context,0);clauses=0;}clause=selected=0;}
static void clear(void)
{end_conversion();fcan_compose_clear(&preedit);}
/* Worker runs as a supervisor task. Only bounded queue publication masks IRQs;
 * all Canna/file/display calls run with interrupts enabled. */
static unsigned lock(void)
{unsigned short sr;__asm__ volatile("move.w %%sr,%0\n\tori.w #0x0700,%%sr":"=d"(sr)::"cc","memory");return sr;}
static void unlock(unsigned sr)
{__asm__ volatile("move.w %0,%%sr"::"d"((unsigned short)sr):"cc","memory");}
static int fresh(void){return channel.generation==generation;}
static int commit(const unsigned char *bytes,unsigned count)
{
    unsigned sr=lock();
    uint32_t w=channel.commit_write,r=channel.commit_read;
    if(!fresh()||w-r>FEP_COMMIT_CAPACITY||count>FEP_COMMIT_CAPACITY-(w-r)){unlock(sr);return -1;}
    for(unsigned i=0;i<count;i++)channel.commit[(w+i)%FEP_COMMIT_CAPACITY]=bytes[i];
    __asm__ volatile("":::"memory");channel.commit_write=w+count;unlock(sr);return 0;
}
static int reading(unsigned char *out,unsigned capacity,int finish)
{
    struct fcan_compose copy=preedit;
    if(finish&&fcan_compose_finish(&copy)<0){
        /* Preserve incomplete Latin text as literal ASCII when confirming. */
    }
    int n=fcan_sjis(copy.kana,copy.length,out,capacity);
    if(n<0)return -1;
    unsigned tail=(unsigned)strlen(copy.pending);
    if((unsigned)n+tail>=capacity)return -1;
    memcpy(out+n,copy.pending,tail+1);return n+(int)tail;
}
static int converted(unsigned char *out,unsigned capacity)
{
    int used=0;
    for(int i=0;i<clauses;i++){
        if(RkwGoTo(context,i)!=i)return -1;
        int n=RkwGetKanji(context,candidate,1024);
        if(n<0||n>=1024)return -1;
        int bytes=fcan_sjis(candidate,(unsigned)n,out+used,capacity-(unsigned)used);
        if(bytes<0)return -1;
        used+=bytes;
    }
    RkwGoTo(context,clause);return used;
}
static void render(unsigned mode,unsigned bytes)
{
    struct fep_request request;request_init(&request,FEP_RENDER);
    request.shared_address=(uint32_t)(uintptr_t)display;request.shared_bytes=bytes;
    request.service_task=mode;request.value=generation;
    (void)control(&request);
}
static void close_row(void){display[0]=0;render(0,1);}
static void draw(void)
{
    unsigned sr=lock();
    if(!fresh()){unlock(sr);return;}
    channel.enabled=(uint32_t)on;
    channel.composing=(uint32_t)!fcan_compose_empty(&preedit);
    unlock(sr);
    if(!on){close_row();return;}
    int n=clauses?converted(display,sizeof display):reading(display,sizeof display,0);
    if(n<0)return;
    /* HENDSP width is in cells/bytes. Never truncate a Shift-JIS pair. */
    unsigned end=0;
    while(display[end]&&end<64){
        unsigned c=display[end],bytes=((c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc))?2:1;
        if(end+bytes>64)break;
        end+=bytes;
    }
    display[end]=0;
    /* Generation and service ownership are checked inside the same DOS entry
     * that paints the complete row. No stale user-task redraw can interleave. */
    render(clauses?2:1,end+1);
}
static int confirm(void)
{
    int n=clauses?converted(display,sizeof display):reading(display,sizeof display,1);
    if(n<0||commit(display,(unsigned)n)<0)return -1;
    clear();return 0;
}
static void convert_or_next(int reverse)
{
    if(clauses){
        RkStat st;
        if(RkwGoTo(context,clause)==clause&&RkwGetStat(context,&st)>=0&&st.maxcand>0){
            selected=st.candnum+(reverse?-1:1);
            if(selected<0)selected=st.maxcand-1;
            if(selected>=st.maxcand)selected=0;
            RkwXfer(context,selected);
        }
        return;
    }
    struct fcan_compose copy=preedit;
    if(fcan_compose_finish(&copy)<0||!copy.length||copy.pending[0])return;
    int n=RkwBgnBun(context,copy.kana,(int)copy.length,RK_XFER);
    if(n>0){clauses=n;clause=selected=0;}
}
static void feed(unsigned raw,unsigned modifiers)
{
    unsigned key=raw&255,scan=(raw>>8)&255;
    if(key==28&&scan==0x0e){ /* Ctrl+backslash: not the Right cursor key. */
        if(on&&!fcan_compose_empty(&preedit)&&confirm()<0)return;
        on=!on;draw();return;
    }
    if(!on){unsigned char b=(unsigned char)key;(void)commit(&b,1);return;}
    if(key==27){
        if(clauses)end_conversion();
        else if(!fcan_compose_empty(&preedit))clear();
        else {on=0;unsigned char b=27;(void)commit(&b,1);}
    }else if(key=='\r'||key=='\n'){
        if(!fcan_compose_empty(&preedit))(void)confirm();
        else {unsigned char b=(unsigned char)key;(void)commit(&b,1);}
    }else if(key==' '){
        if(!fcan_compose_empty(&preedit))convert_or_next((modifiers&1)!=0);
        else {unsigned char b=' ';(void)commit(&b,1);}
    }else if(clauses&&(scan==0x3b||scan==0x3d)){
        clause+=scan==0x3b?-1:1;
        if(clause<0)clause=0;
        if(clause>=clauses)clause=clauses-1;
        RkwGoTo(context,clause);
    }else if(key==8||key==127){
        if(fcan_compose_empty(&preedit)){unsigned char b=(unsigned char)key;(void)commit(&b,1);}
        else {end_conversion();(void)fcan_compose_feed(&preedit,key);}
    }else if(key>=32&&key<=126){
        if(clauses&&confirm()<0)return;
        (void)fcan_compose_feed(&preedit,key);
    }else if(!key){/* Modifier-only events do not become text in Japanese mode. */
    }else {clear();unsigned char b=(unsigned char)key;(void)commit(&b,1);}
    draw();
}
static void worker(void) __attribute__((noreturn));
static void worker(void)
{
    struct fep_request request;request_init(&request,FEP_ATTACH);
    request.shared_address=(uint32_t)(uintptr_t)&channel;request.shared_bytes=sizeof channel;
    request.service_task=(unsigned)service_id;
    if(control(&request)<0){RkwFinalize();_dos_allclose();_dos_kill_pr();for(;;){} }
    generation=channel.generation;fcan_compose_init(&preedit);
    for(;;){
        if(!fresh()){
            generation=channel.generation;clear();on=0;close_row();
            channel.enabled=channel.composing=0;
        }
        struct fep_event e;int have=0;
        unsigned sr=lock();
        uint32_t r=channel.raw_read,w=channel.raw_write;
        /* Maximum confirmation fits in 2048 bytes. Leave an event queued
         * until earlier output has drained instead of discarding it. */
        if(fresh()&&w-r<=FEP_RAW_CAPACITY&&r!=w&&
           channel.commit_write==channel.commit_read){
            e=channel.raw[r%FEP_RAW_CAPACITY];channel.raw_read=r+1;have=1;
        }
        unlock(sr);
        if(have){if(e.generation==generation)feed(e.key,e.modifiers);}
        else _dos_sleep_pr(10);
    }
}
static int daemon(const char *home)
{
    struct dos_psp *psp=_dos_getpdb();
    if(!psp)return 1;
    memset(environment,0,sizeof environment);
    if(psp->env){
        const unsigned char *src=(const unsigned char *)psp->env;
        uint32_t size=((uint32_t)src[0]<<24)|((uint32_t)src[1]<<16)|((uint32_t)src[2]<<8)|src[3];
        if(size<6||size>sizeof environment)return 1;
        memcpy(environment,src,size);
    }else {environment[2]=0x10;}
    psp->env=(char *)environment;
    context=RkwInitialize((char *)home);
    if(context<0||RkwSetDicPath(context,"canna")<0||RkwMountDic(context,"iroha",0)<0||RkwMountDic(context,"fuzokugo",0)<0){
        fputs("CANNA: cannot mount dictionaries\n",stderr);RkwFinalize();return 1;
    }
    mailbox.length=sizeof message;mailbox.buf_ptr=message;mailbox.your_id=65535;
    int id=_dos_open_pr("CANNA-FEP",2,(int)(user_stack+sizeof user_stack),
                       (int)(supervisor_stack+sizeof supervisor_stack),0x2000,(int)worker,&mailbox,0);
    if(id<1){fputs("CANNA: PROCESS scheduling is required\n",stderr);RkwFinalize();return 1;}
    memset(&channel,0,sizeof channel);
    channel.magic=FEP_MAGIC;channel.version=FEP_VERSION;channel.bytes=sizeof channel;
    channel.service_task=(unsigned)id;
    service_id=id;
    fflush(NULL);
    uintptr_t p=(uintptr_t)psp;
    uint32_t end=*(const uint32_t *)(p-8);
    _dos_keeppr((int)(end-(p+240)),0);
}
int fcan_service_command(int argc,char **argv)
{
    if(argc<2||strncmp(argv[1],"--",2))return -1;
    int install=!strcmp(argv[1],"--install"),status=!strcmp(argv[1],"--status");
    if(!strcmp(argv[1],"--fep-daemon"))return daemon(argc==3?argv[2]:"A:\\SHARE\\IME");
    if(!install&&!status)return -1;
    if(argc!=2){fputs("CANNA: service command takes no arguments\n",stderr);return 2;}
    struct fep_request request;request_init(&request,FEP_QUERY);
    int found=control(&request);
    if(found<0){fputs("CANNA: this kernel has no console FEP interface\n",stderr);return 1;}
    if(status){puts(found?"CANNA FEP installed":"CANNA FEP not installed");return found?0:1;}
    if(found){puts("CANNA FEP already installed");return 0;}
    char filename[256];unsigned char command[128];
    if(strlen(argv[0])+16>=sizeof filename)return 2;
    strcpy(filename,argv[0]);strcat(filename," --fep-daemon");
    const char *tail="--fep-daemon";command[0]=(unsigned char)strlen(tail);strcpy((char *)command+1,tail);
    struct dos_psp *psp=_dos_getpdb();
    if(_dos_exec2(2,filename,(const char *)command,psp->env)<0){fputs("CANNA: cannot find own executable\n",stderr);return 1;}
    int result=_dos_exec2(0,filename,(const char *)command,psp->env);
    if(result!=0x10000){fputs("CANNA: FEP installation failed\n",stderr);return 1;}
    struct dos_prcptr info;
    memset(&info,0,sizeof info);strcpy((char *)info.name,"CANNA-FEP");
    int id=_dos_get_pr(-1,&info);
    int my=_dos_get_pr(-2,&info);
    if(id<1||my<0||_dos_send_pr(my,id,0xfffb,NULL,0)<0){
        fputs("CANNA: cannot start FEP worker\n",stderr);return 1;
    }
    /* The worker attaches only after waking, so a failed wake never captures
     * console input. Wait for its bounded attach handshake before reporting. */
    unsigned start=(unsigned)_dos_time_pr();
    for(;;){
        request_init(&request,FEP_QUERY);
        if(control(&request)==1)break;
        if(_dos_get_pr(id,&info)<0||((unsigned)_dos_time_pr()-start)>5000U){
            fputs("CANNA: FEP worker did not become ready\n",stderr);return 1;
        }
        _dos_change_pr();
    }
    puts("CANNA FEP installed - Ctrl+backslash toggles Japanese input");return 0;
}
