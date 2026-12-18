#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fep_bridge.h"
#ifdef FEP_CONSOLE_TEST
#include "console.h"
#include <stdlib.h>
static unsigned keys[32],key_count,key_position,drop_keys;
static char echoed[128];static unsigned echo_count;
static unsigned row_blanks,row_restores,last_blank,row_planes,text_plane;
unsigned tasks_enabled=1;
unsigned files_process_id(void);
#endif
static struct fep_shared channel;
static struct fep_request request;
static unsigned current=0x1000,valid=1,current_task=1;
static unsigned char render_text[65];
#ifndef FEP_CONSOLE_TEST
static unsigned render_calls,render_closes,render_mode[16];
int console_hendsp_control(unsigned mode,unsigned position,const unsigned char *text,unsigned process)
{(void)position;assert(process==0x1000);assert(render_calls<16);render_mode[render_calls++]=mode;
 if(mode==1){assert(strlen((const char *)text)==14);assert(!strcmp((const char *)text,"Canna Hiragana")||!strcmp((const char *)text,"Canna Kanji   "));}return 0;}
void console_hendsp_finish(unsigned process,int keep)
{assert(process==0x1000 && !keep);++render_closes;}
#endif
unsigned task_current_id(void){return current_task;}
void *task_address(uint32_t address,uint32_t bytes,int write)
{
    (void)write;
    if(address==0x6000 && bytes<=sizeof(render_text))return render_text;
    if(address==0x3000 && bytes==sizeof(request))return &request;
    if(address==0x2000 && bytes==sizeof(channel))return &channel;
    return 0;
}
unsigned tasks_current_process(void){return current;}
int task_owned_by(unsigned id,unsigned owner){return valid && id==1 && owner==0x1000;}
unsigned memory_block_end(unsigned process){return process==0x1000?0x3000:0;}
#ifdef FEP_CONSOLE_TEST
unsigned files_process_id(void){return current;}
int console_peekkey(void){return key_position<key_count;}
int console_getkey(void){assert(key_position<key_count);return keys[key_position++];}
int console_control_iocs(unsigned call,unsigned first,unsigned second,const char *text)
{(void)second;(void)text;if(call==0x15)text_plane=first;
 if(call==0x1a||call==0x1b)assert(text_plane==1||text_plane==2);
 if(call==0x1b){assert(last_blank);++row_restores;row_planes|=text_plane;}return 0;}
int console_putchar(unsigned c){assert(echo_count<sizeof(echoed));echoed[echo_count++]=(char)c;return 0;}
void console_puts(const char *text){while(*text)console_putchar((unsigned char)*text++);}
void console_putmes(unsigned a,unsigned x,unsigned y,unsigned n,const char *text)
{(void)a;(void)x;if(y==31){unsigned i;last_blank=0;assert(text[0]);for(i=0;i<=n&&text[i]==' ';++i){}if(i==n+1){++row_blanks;last_blank=1;}}}
void dos_console_break(void){abort();}
void tasks_poll_idle(void)
{
    uint32_t r=channel.raw_read,w=channel.commit_write;
    if(r==channel.raw_write)return;
    if(!drop_keys){assert(w-channel.commit_read<2048);channel.commit[w%2048]=(unsigned char)channel.raw[r%64].key;channel.commit_write=w+1;}
    channel.raw_read=r+1;
}
#endif
static int control(void)
{
    static const unsigned char args[]={0x46,0x50,0x45,0x31,0,0,0x30,0};
    return dos_fep_control(args);
}
int main(void)
{
    unsigned i;
    static const unsigned char legacy[4]={0,0,0,0};
    assert(fep_toggle_key(0x0e1c,0) && fep_toggle_key(0x5400,0));
    assert(!fep_toggle_key(0x0e5c,0) && !fep_toggle_key(0x3d1c,0) && !fep_toggle_key(0x6300,0));
    assert(fep_toggle_key(0x3500,0) && fep_toggle_key(0x3520,2));
    assert(!fep_toggle_key(0x3520,0) && !fep_toggle_key(0x3520,1));
    assert(!fep_toggle_key(0x3d1c,2) && !fep_toggle_key(0x0e5c,0));
    assert(sizeof(channel)==2868 && sizeof(request)==24);
    assert(dos_fep_control(legacy)==-1);
    request.version=FEP_VERSION;request.operation=FEP_QUERY;
    assert(control()==0 && !request.shared_address);
    channel.magic=FEP_MAGIC;channel.version=FEP_VERSION;channel.bytes=sizeof(channel);channel.service_task=1;
    request.operation=FEP_ATTACH;request.shared_address=0x2000;request.shared_bytes=sizeof(channel);request.service_task=1;
    request.shared_address++;assert(control()==-1);request.shared_address--;
    request.shared_bytes--;assert(control()==-1);request.shared_bytes++;
    request.service_task=2;assert(control()==-1);request.service_task=1;
    assert(control()==0);assert(control()==-1);
    request.operation=FEP_QUERY;assert(control()==1 && request.shared_address==0x2000 && request.service_task==1);
    current=0x4000;fep_bridge_foreground(current);assert(channel.owner==current && channel.generation);
    for(i=0;i<64;i++)assert(fep_bridge_push(current,0x3500+i,2)==1);
    assert(!fep_bridge_space(current));assert(fep_bridge_push(current,99,2)==-1);
    assert(channel.raw[0].key==0x3500 && channel.raw[63].key==0x353f);
    assert(channel.raw[0].generation==channel.generation);
    channel.raw_read=1;assert(fep_bridge_push(current,99,2)==1);assert(channel.raw[0].key==99);
    assert(fep_bridge_pop(current)==-1); /* Preedit/raw is not input readiness. */
    channel.composing=1;assert(fep_bridge_pop(current)==-1);
    channel.commit[0]=0x93;channel.commit[1]=0xfa;channel.commit_write=2;
    channel.enabled=1;assert(fep_bridge_pop(current)==0x93);assert(fep_bridge_pop(current)==0xfa);
    channel.commit_write=channel.commit_read+2049;assert(fep_bridge_pop(current)==-1);
    /* Service UI work must never steal the foreground or reset generation. */
    i=channel.generation;current=0x1000;fep_bridge_foreground(current);assert(channel.owner==0x4000 && channel.generation==i);
#ifndef FEP_CONSOLE_TEST
    request.operation=FEP_RENDER;request.shared_address=0x6000;request.shared_bytes=1;request.service_task=1;request.value=i;
    assert(control()==0 && render_calls==4 && render_mode[0]==0 && render_mode[1]==7 && render_mode[2]==1 && render_mode[3]==5);
    request.value=i-1;assert(control()==-1 && render_calls==4 && !render_closes);request.value=i;
    current=0x4000;assert(control()==-1 && render_calls==4);current=0x1000;
    current_task=2;assert(control()==-1 && render_calls==4);current_task=1;
    request.shared_bytes=66;assert(control()==-1);request.shared_bytes=0;assert(control()==-1);
    request.shared_bytes=1;render_text[0]='x';assert(control()==-1 && render_calls==4);render_text[0]=0;
    request.shared_address=0x6004;assert(control()==-1);request.shared_address=0x6000;
    request.service_task=3;assert(control()==-1);request.service_task=2;
    request.shared_bytes=65;memset(render_text,'x',64);render_text[64]=0;
    assert(control()==0 && render_calls==7);request.service_task=0;
    assert(control()==0 && render_closes==1);assert(control()==0 && render_closes==1);
    request.service_task=1;assert(control()==0 && render_calls==11);
    request.operation=FEP_QUERY;assert(control()==1); /* Restore attach fields. */
#endif
    current=0x5000;fep_bridge_foreground(current);assert(channel.owner==current && !channel.enabled && !channel.raw_write && !channel.commit_write && channel.generation!=i);
#ifndef FEP_CONSOLE_TEST
    assert(render_closes==2);current=0x1000;request.operation=FEP_RENDER;request.shared_address=0x6000;request.shared_bytes=65;request.service_task=0;request.value=i;
    assert(control()==-1 && render_closes==2);request.operation=FEP_QUERY;assert(control()==1);current=0x5000;
#endif
    channel.raw_read=channel.raw_write=UINT32_MAX;assert(fep_bridge_push(current,7,0)==1);assert(channel.raw_write==0 && channel.raw[63].key==7);
    channel.commit_read=UINT32_MAX;channel.commit_write=0;channel.commit[2047]=0;assert(fep_bridge_pop(current)==0);
    fep_bridge_finish(0x1000,1);assert(fep_bridge_attached());
    fep_bridge_finish(current,0);assert(!channel.owner && !channel.commit_write);
    fep_bridge_finish(0x1000,0);assert(!fep_bridge_attached());
    current=0x1000;request.operation=FEP_ATTACH;assert(control()==0);
    request.operation=FEP_DETACH;assert(control()==-1);
    current=0x4000;fep_bridge_foreground(current);
    channel.commit_read=0;channel.commit_write=2;channel.commit[0]=0x93;channel.commit[1]=0xfa;
    assert(fep_bridge_pop(current)==0x93); /* Already-delivered prefix cannot be recalled. */
    i=channel.generation;request.operation=FEP_STOP;assert(control()==0);
    assert(channel.generation!=i && !channel.raw_write && !channel.commit_write);
    assert(channel.stop_requested && !fep_bridge_attached());
    request.operation=FEP_QUERY;assert(control()==1 && request.value==1);
    assert(fep_bridge_push(current,65,0)==0 && fep_bridge_pop(current)==-1);
    request.operation=FEP_DETACH;assert(control()==-1);
    current=0x1000;current_task=2;assert(control()==-1);current_task=1;
    assert(control()==0);request.operation=FEP_QUERY;assert(control()==0);
    request.operation=FEP_ATTACH;request.shared_address=0x2000;request.shared_bytes=sizeof(channel);request.service_task=1;
    assert(control()==0 && !channel.stop_requested);
    valid=0;assert(!fep_bridge_attached());request.operation=FEP_QUERY;assert(control()==0);
#ifdef FEP_CONSOLE_TEST
    {unsigned before=row_blanks;
     assert(console_hendsp_control(0,0,0,0x7000)==16);
     assert(row_blanks==before+1);
     assert(console_hendsp_control(1,0,(const unsigned char *)"Canna",0x7000)==5);
     console_hendsp_finish(0x7000,0);
     assert(row_restores==2&&row_planes==3&&!text_plane&&row_blanks==before+2);}
    valid=1;current=0x1000;request.operation=FEP_ATTACH;request.shared_address=0x2000;request.shared_bytes=sizeof(channel);request.service_task=1;assert(control()==0);current=0x4000;
    drop_keys=1;keys[0]=0x5400;key_count=1;key_position=0;
    {unsigned previous=channel.raw_write;assert(!console_pending());
     assert(channel.raw_write==previous+1 && channel.raw[previous%64].key==0x5400);}
    drop_keys=1;keys[0]='x';key_count=1;key_position=0;
    assert(!console_pending());assert(key_position==1); /* Raw preedit is not delivery. */
    drop_keys=0;keys[0]=0;keys[1]='A';key_count=2;key_position=0;
    assert(console_pending());assert(console_peek_raw()=='A');assert(console_read_raw()=='A');
    assert(!console_pending());
    keys[0]=0x93;keys[1]=0xfa;keys[2]=8;keys[3]='z';keys[4]=13;key_count=5;key_position=0;
    {char line[16];assert(console_read_line(line,15,CONSOLE_LINE_INPUT)==1);assert(!strcmp(line,"z"));}
    keys[0]=0x93;keys[1]=0xfa;keys[2]=13;key_count=3;key_position=0;
    {char line[16];assert(console_read_line(line,15,CONSOLE_LINE_INPUT)==2);assert((unsigned char)line[0]==0x93 && (unsigned char)line[1]==0xfa);}
    keys[0]='a';keys[1]=8;keys[2]='b';keys[3]=13;key_count=4;key_position=0;
    {char line[16];assert(console_read_line(line,15,CONSOLE_LINE_INPUT)==1);assert(!strcmp(line,"b"));}
    fep_bridge_finish(0x1000,0);
#endif
    puts("fep bridge: PASS");return 0;
}
