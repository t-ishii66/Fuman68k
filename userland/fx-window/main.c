/* SPDX-License-Identifier: MIT
 * Resident GUI/controller and two real DOS-EXEC shell workers. No shell emulation.
 * KILL_PR destroys an owner group: only the detached, idle GUI calls it. */
#include "client.h"
#include "draw.h"
#include "drag.h"
#include "platform.h"
#include "layout.h"
#include "ime.h"
#include "clipboard.h"
#include "files_ui.h"
#include "mouse_queue.h"
#include "../../src/fep_bridge.h"
#include "../shell-v7-script-v1/environment_copy.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <x68k/dos.h>
#include <x68k/iocs.h>
#define WORKERS 2
#define STACK_BYTES 32768
#define GUI_NAME "FX-WINDOW"
#define CLOSING_TITLE "Closing: finish app / exit"
typedef char closing_title_fits[(sizeof(CLOSING_TITLE)<=FXW_TITLE_BYTES)?1:-1];
unsigned int _stack_size=16384;
unsigned int _heap_size=262144;
struct worker {
 unsigned char usp[STACK_BYTES],ssp[STACK_BYTES];
 struct dos_prcctrl mailbox;
 unsigned char message[4];
 volatile unsigned job,done;
 volatile int result,lookup_result;
 int id,closing;
 unsigned session,generation;
 fx_handle terminal;
 fxw_handle window;
 char program[FXFILES_PATH];
};
static struct worker workers[WORKERS] __attribute__((aligned(4)));
static unsigned char gui_usp[STACK_BYTES] __attribute__((aligned(4)));
static unsigned char gui_ssp[STACK_BYTES] __attribute__((aligned(4)));
static unsigned char mouse_usp[8192] __attribute__((aligned(4)));
static unsigned char mouse_ssp[8192] __attribute__((aligned(4)));
static struct dos_prcctrl mouse_mailbox;
static unsigned char mouse_message[4];
static struct fxm_queue mouse_events;
static volatile unsigned mouse_ready;
static int mouse_id;
static void mouse_worker(void) __attribute__((noreturn));
static void mouse_worker(void)
{
 for(;;){
  if(mouse_ready){
   struct fxp_mouse sample;struct iocs_time ticks;
   fxp_mouse(&sample);ticks=_iocs_ontime();
   fxm_sample(&mouse_events,sample,(uint32_t)ticks.sec);
  }
  (void)_dos_sleep_pr(10);
 }
}
static unsigned char environment[4096] __attribute__((aligned(4)));
static struct dos_prcctrl gui_mailbox;
static unsigned char gui_message[4];
static struct terminal_shared channel;
static struct fx_system terminals;
static struct fxclip clipboard;
static struct fxfiles files;
static fxw_handle files_window;
static fx_handle files_terminal;
static struct fx_terminal selection_snapshot;
static fxw_handle selection_window;
static struct fxw_rect selection_client;
static unsigned selection_x,selection_y;
static struct fxw_manager windows;
static struct fxd_display display;
static struct fxp_platform platform;
static int gui_id,setup_error,ime_open_result;
static struct fxime ime;
static struct fxime_result ime_result;
static unsigned char ime_preedit[FXIME_BYTES];
static char status_line[65];
static int status_dirty;
static void status_text(const char *text)
{
 unsigned i=0;while(i<64&&text[i]){status_line[i]=text[i];++i;}
 status_line[i]=0;status_dirty=1;
}
static void status_result(const char *stage,int result)
{
 static const char hex[]="0123456789ABCDEF";
 unsigned length=0,i;const char *prefix="FX-WINDOW: ";
 while(*prefix)status_line[length++]=*prefix++;
 while(*stage && length<64-17)status_line[length++]=*stage++;
 memcpy(status_line+length," result=",8);length+=8;
 for(i=0;i<8;++i)status_line[length++]=hex[((uint32_t)result>>(28-i*4))&15U];
 status_line[length]=0;status_dirty=1;
}
static int self_id(void){struct dos_prcptr info;return _dos_get_pr(-2,&info);}
static void wake(int id){if(id>0)(void)_dos_send_pr(gui_id,id,0xfffb,NULL,0);}
static void park(void) __attribute__((noreturn));
static void park(void){for(;;)(void)_dos_sleep_pr(1000);}
static void shell_worker(unsigned index) __attribute__((noreturn));
static void shell_worker(unsigned index)
{
 struct worker *w=&workers[index];
 for(;;){
  if(w->job){
   char path[FXFILES_PATH];
   strcpy(path,w->program);
   unsigned char command[258]={0};
   int status=_dos_exec2(2,path,(const char *)command,(const char *)environment);
   w->lookup_result=status;
   if(status>=0)status=_dos_exec2(0,path,(const char *)command,(const char *)environment);
   w->result=status;
   __asm__ volatile("":::"memory");w->job=0;w->done=1;
  }
  (void)_dos_sleep_pr(100);
 }
}
static void shell_zero(void) __attribute__((noreturn));
static void shell_one(void) __attribute__((noreturn));
static void shell_zero(void){shell_worker(0);}
static void shell_one(void){shell_worker(1);}
static int active(void)
{unsigned i;int n=0;for(i=0;i<WORKERS;++i)if(workers[i].terminal)++n;return n;}
static struct worker *focused(void)
{
 unsigned i;for(i=0;i<WORKERS;++i)if(workers[i].window==windows.focus && workers[i].terminal)return &workers[i];
 return NULL;
}
static void next_terminal(void)
{
 struct worker *w=focused();unsigned start=w?(unsigned)(w-workers):WORKERS-1,i;
 for(i=1;i<=WORKERS;++i){
  struct worker *next=&workers[(start+i)%WORKERS];
  if(next->terminal){(void)fxw_restore(&windows,next->window);(void)fxw_focus(&windows,next->window);return;}
 }
}
static void closing(struct worker *w)
{
 if(!w || !w->terminal)return;
 w->closing=1;
 (void)fxw_restore(&windows,w->window);
 (void)fxw_title(&windows,w->window,CLOSING_TITLE);
}
static void open_terminal_program(const char *program)
{
 unsigned i;struct worker *w=NULL;int result;
 for(i=0;!program&&i<WORKERS;++i){
  const struct fxw_window *v=fxw_view(&windows,workers[i].window);
  if(v && v->minimized){(void)fxw_restore(&windows,workers[i].window);return;}
 }
 for(i=0;i<WORKERS;++i)if(!workers[i].terminal && workers[i].id>0){w=&workers[i];break;}
 if(!w){status_result("no free application worker",-1);return;}
 if(program&&strlen(program)>=sizeof w->program){status_text("Application path too long");return;}
 strcpy(w->program,program?program:"A:\\BIN\\SHELL.X");
 result=fxc_create(&w->session,&w->generation);
 if(result<0){status_result("CREATE",result);return;}
 w->terminal=fx_open(&terminals,FXL_TERMINAL_COLS,20);
 if(!w->terminal){status_result("fx_open",0);(void)fxc_close(w->session,w->generation);return;}
 w->window=fxw_open(&windows,(struct fxw_rect){14+(int)i*8,96+(int)i*24,FXL_TERMINAL_WIDTH,20*FXL_CELL_HEIGHT+FXL_TITLE_HEIGHT+2*FXL_BORDER},program?"Application":"Terminal - SHELL.X",w->terminal);
 result=w->window?fxc_bind(w->session,w->generation,(unsigned)w->id):FXT_INVALID;
 if(!w->window || result<0){
  status_result(w->window?"BIND_TASK":"fxw_open",w->window?result:0);
  if(w->window)(void)fxw_close(&windows,w->window);
  (void)fx_close(&terminals,w->terminal);w->terminal=0;
  (void)fxc_close(w->session,w->generation);return;
 }
 if(fxime_enabled(&ime,i))(void)fxime_key(&ime,i,0,&ime_result);
 w->closing=0;w->done=0;
 __asm__ volatile("":::"memory");w->job=1;wake(w->id);
 status_text("F2 New F3 Next F4 Min F10 Quit");
}
static void open_terminal(void){open_terminal_program(NULL);}
static void close_files(void)
{
 if(!files_window)return;
 fxfiles_close(&files);fxd_browser_window(&display,&windows,0);(void)fxw_close(&windows,files_window);
 (void)fx_close(&terminals,files_terminal);files_window=0;files_terminal=0;
}
static void update_files(void)
{
 if(files.scanning){
  for(unsigned batch=0;batch<32&&files.scanning;++batch)fxfiles_step(&files);
 }else fxfiles_step(&files);
 fxfiles_render(&files,&terminals,files_terminal);
}
static void open_files(void)
{
 if(files_window){(void)fxw_restore(&windows,files_window);(void)fxw_focus(&windows,files_window);return;}
 files_terminal=fx_open(&terminals,60,20);
 if(!files_terminal){status_text("No free file-browser surface");return;}
 files_window=fxw_open(&windows,(struct fxw_rect){220,70,FXL_TERMINAL_WIDTH,344},"Files",files_terminal);
 if(!files_window){(void)fx_close(&terminals,files_terminal);files_terminal=0;return;}
 fxd_browser_window(&display,&windows,files_terminal);fxfiles_init(&files);update_files();status_text("Files | Double-click / Open | Up parent | F5 Files");
}
static void service_workers(void)
{
 unsigned i;unsigned char bytes[256];
 for(i=0;i<WORKERS;++i){
  struct worker *w=&workers[i];int n=0;unsigned batch;
  if(!w->terminal)continue;
  /* Coalesce output before painting, retaining bounded work and short queue
   * critical sections. A screenful must not force a repaint every 256 bytes. */
  for(batch=0;batch<4;++batch){
   n=fxc_output(&channel,w->session,w->generation,bytes,sizeof(bytes));
   if(n<=0)break;
   (void)fxc_signal(w->session,w->generation,(unsigned)w->id);
   FXP_COUNT(3,(unsigned)n);(void)fx_write(&terminals,w->terminal,bytes,(unsigned)n);
  }
  if(w->done){
   int result;
   if(n>0)continue; /* Preserve trailing output until queue is drained. */
   result=fxc_unbind((unsigned)w->id);
   if(result<0){status_result("UNBIND_TASK retry",result);continue;}
   if(w->result)status_result(w->lookup_result<0?"SHELL lookup":"SHELL exit",w->result);
   else status_text("Terminal closed | F2 New terminal | F10 Quit");
   /* EXEC has unwound: process binding lifecycle cleanup is complete. */
   (void)fxc_close(w->session,w->generation);
   (void)fxw_close(&windows,w->window);
   (void)fx_close(&terminals,w->terminal);
   if(fxime_enabled(&ime,i))(void)fxime_key(&ime,i,0,&ime_result);
   w->terminal=0;w->window=0;w->done=0;
  }
 }
}
static unsigned key_bytes(int key,unsigned char *out)
{
 unsigned scan=((unsigned)key>>8)&255U,c=(unsigned)key&255U;
 if(scan>=0x3b && scan<=0x3e){
  static const char arrows[]="DACB";
  out[0]=27;out[1]='[';out[2]=(unsigned char)arrows[scan-0x3b];return 3;
 }
 if(c){out[0]=(unsigned char)c;return 1;}
 return 0;
}
/* Outline is a temporary GVRAM overlay, never part of the shadow image.
 * No compositing may run until it has been erased. Group both toggles under
 * one mouse hide/show pair; moving the mouse never redraws terminal contents. */
static int outline_visible;
static struct fxw_rect outline_rect;
static void outline_update(const struct fxw_rect *next)
{
 if(outline_visible&&next&&outline_rect.x==next->x&&outline_rect.y==next->y&&
    outline_rect.w==next->w&&outline_rect.h==next->h)return;
 if(!outline_visible&&!next)return;
 fxp_begin_draw();
 if(outline_visible)(void)fxp_outline(outline_rect.x,outline_rect.y,outline_rect.w,outline_rect.h);
 outline_visible=0;
 if(next){outline_rect=*next;outline_visible=fxp_outline(next->x,next->y,next->w,next->h)>0;}
 fxp_end_draw();
}
/* Selection snapshots the visible terminal at mouse-down. Output can continue
 * to drain without changing the text being selected or consuming app keys. */
static void selection_point(int x,int y,unsigned *col,unsigned *row)
{
 int cx=(x-selection_client.x)/FXL_CELL_WIDTH,cy=(y-selection_client.y)/FXL_CELL_HEIGHT;
 if(x<selection_client.x)cx=0;
 if(y<selection_client.y)cy=0;
 if(cx>=(int)selection_snapshot.cols)cx=(int)selection_snapshot.cols-1;
 if(cy>=(int)selection_snapshot.rows)cy=(int)selection_snapshot.rows-1;
 *col=(unsigned)cx;*row=(unsigned)cy;
}
static void controller(void) __attribute__((noreturn));
static void controller(void)
{
 unsigned i,pump,pending_count=0,pending_offset=0;unsigned char pending[FXCLIP_BYTES];
 unsigned pending_session=0,pending_generation=0;
 int quitting=0;struct fxdrag_state drag={0};
 struct fxp_mouse mouse={0,0,0},previous={0,0,0};
 gui_id=self_id();
 if(setup_error || gui_id<1){_dos_print("FX-WINDOW: insufficient PROCESS task slots\r\n");goto finish;}
 if(fxc_attach(&channel,(unsigned)gui_id)<0){_dos_print("FX-WINDOW: terminal transport unavailable or busy\r\n");goto finish;}
 if(fxp_open(&platform)<0){
  (void)fxc_detach();_dos_print("FX-WINDOW: graphics setup or screen-save memory unavailable\r\n");goto finish;
 }
 fx_initialize(&terminals);(void)fxw_initialize(&windows,FXL_SCREEN_WIDTH,FXL_SCREEN_HEIGHT-FXL_STATUS_HEIGHT);
 mouse_ready=1;wake(mouse_id);
 fxd_initialize(&display);open_terminal();
 if(ime_open_result<0)status_result("IME init; ASCII fallback",ime_open_result);
 for(;;){
  struct fxw_rect damage;struct fx_damage td;int dirty=0;
  FXP_MARK(100);FXP_COUNT(0,1);
  FXP_MARK(110);service_workers();
  if(files_window)update_files();
  FXP_MARK(1110);
  FXP_MARK(120);
  /* Drain bounded input bursts before painting. A redraw must not limit
   * physical key consumption to one event per frame. */
  for(pump=0;pump<32;++pump){
  if(pending_count){
   unsigned count=pending_count-pending_offset;int result;
   if(count>256)count=256;
   result=fxc_input(&channel,pending_session,pending_generation,pending+pending_offset,count);
   if(result>0){
    for(unsigned index=0;index<WORKERS;++index){struct worker *target=&workers[index];
     if(target->terminal&&target->session==pending_session&&target->generation==pending_generation)
      (void)fxc_signal(pending_session,pending_generation,(unsigned)target->id);
    }
    FXP_COUNT(2,(unsigned)result);pending_offset+=(unsigned)result;if(pending_offset==pending_count)pending_count=pending_offset=0;}
   else if(result!=FXT_FULL){pending_count=pending_offset=0;status_result("input endpoint closed",result);}
  }
  if(pending_count)break;
  if(!pending_count){int key=fxp_key();
   if(key<0)break;
   if(key>=0){
    FXP_COUNT(1,1);
    if(selection_window){outline_update(NULL);selection_window=0;if((key&255)==27)continue;}
    if(drag.active){
     outline_update(NULL);(void)fxdrag_finish(&drag,&windows,0);
     if((key&255)==27)continue; /* Escape cancels the move, not the application. */
    }
#ifdef FX_DEBUG_KEYS
    status_result("raw key",key);
#endif
    if((((unsigned)key>>8)&255U)==0x6c){
     quitting=1;close_files();for(i=0;i<WORKERS;++i)closing(&workers[i]);
    }else if((((unsigned)key>>8)&255U)==0x64){
     if(!quitting)open_terminal();
    }else if((((unsigned)key>>8)&255U)==0x65){
     next_terminal();
    }else if((((unsigned)key>>8)&255U)==0x66){
     if(windows.focus)(void)fxw_minimize(&windows,windows.focus);
    }else if((((unsigned)key>>8)&255U)==0x67){
     if(!quitting)open_files();
    }else if(files_window&&windows.focus==files_window){
     char path[FXFILES_PATH];
     if(fxfiles_key(&files,(unsigned)key,path,sizeof path)){
      /* Start a distinct EXEC job; never inject commands into a running
       * shell, editor or other application in an existing terminal. */
      open_terminal_program(path);
     }
    }else{struct worker *w=focused();
     if(w){
      unsigned index=(unsigned)(w-workers);int consumed=0;
      unsigned raw=(unsigned)key&65535U;
      /* IOCS B_SFTSNS bit1 is Control; use raw scan so plain Space stays Space. */
      unsigned modifiers=(unsigned)_iocs_b_sftsns();
      unsigned scan=(raw>>8)&255U;
      /* Ctrl+Shift+V uses the physical V scan, even when Control changes ASCII.
       * Paste is raw terminal input; committed clipboard text bypasses IME. */
      if((modifiers&3U)==3U && scan==0x2dU){
       pending_count=clipboard.length;memcpy(pending,clipboard.bytes,pending_count);
       pending_offset=0;pending_session=w->session;pending_generation=w->generation;
       status_text(pending_count?"Pasting clipboard":"Clipboard is empty");continue;
      }
      if(ime.engine){
       unsigned input=raw&255U;
       if(fep_toggle_key(raw,(unsigned)_iocs_b_sftsns()))input=0;
       else if(!input)input=256; /* Other scan-only keys never toggle IME. */
       consumed=fxime_key(&ime,index,input,&ime_result);
      }
      if(consumed>0){pending_count=ime_result.bytes;memcpy(pending,ime_result.commit,pending_count);}
      else if(!consumed)pending_count=key_bytes(key,pending);
      else status_result("IME conversion",consumed);
      if(pending_count)FXP_COUNT(4,1);
      pending_offset=0;pending_session=w->session;pending_generation=w->generation;
     }
    }
   }
  }
  }
  FXP_MARK(1120);FXP_MARK(130);
  struct fxm_event mouse_event;
  int mouse_result=fxm_next(&mouse_events,&mouse_event);
  mouse=mouse_event.mouse;

  if(mouse_result<0){previous=mouse;files.click_valid=0;}
  if((mouse.buttons&FXP_MOUSE_LEFT) && !(previous.buttons&FXP_MOUSE_LEFT)){
   fxw_handle hit=fxw_hit(&windows,mouse.x,mouse.y);
   const struct fxw_window *v=fxw_view(&windows,hit);
   if(v){
    int was_focused=windows.focus==hit;
    enum fxl_hit part=fxl_hit(v->rect,mouse.x,mouse.y);
    (void)fxw_focus(&windows,hit);
    /* Publish the raise before title dragging defers normal repaint, or a
     * Files action starts I/O. A press on an exposed background window must
     * visibly activate it without waiting for release or cursor movement. */
    if(!was_focused){
     struct fxw_rect raised;
     if(fxw_take_damage(&windows,&raised)>0)fxd_damage(&display,&raised);
     (void)fxd_render(&display,&windows,&terminals);
    }
    if(part==FXL_CLOSE){
     if(hit==files_window)close_files();
     for(i=0;i<WORKERS;++i)if(workers[i].window==hit)closing(&workers[i]);
    }else if(part==FXL_MINIMIZE){
     (void)fxw_minimize(&windows,hit);
    }else if(part==FXL_CLIENT&&hit==files_window){
     struct fxl_parts parts;
     if(fxl_layout(v->rect,&parts)){
      char path[FXFILES_PATH];int result=0;
      int action=fxl_files_button_hit(parts.client,mouse.x,mouse.y);
      if(action>=0)result=fxfiles_action(&files,(unsigned)action,path,sizeof path);
      else{
       int row=(mouse.y-parts.client.y)/16-FXL_FILES_FIRST_ROW;
       if(row>=0)result=fxfiles_click(&files,(unsigned)row,mouse_event.tick,path,sizeof path);
      }
      if(result)open_terminal_program(path);
     }
    }else if(part==FXL_CLIENT&&was_focused){
     const struct fx_terminal *t=fx_view(&terminals,v->client);struct fxl_parts parts;
     if(t&&fxl_layout(v->rect,&parts)){
      selection_snapshot=*t;selection_window=hit;selection_client=parts.client;
      selection_point(mouse.x,mouse.y,&selection_x,&selection_y);
      status_text("Select text; release to copy | Ctrl+Shift+V paste");
     }
    }else if(part==FXL_TITLE){
     (void)fxdrag_begin(&drag,&windows,hit,mouse.x,mouse.y);
    }
   }else if(!quitting && fxl_contains(fxl_icon_target(fxl_icon()),mouse.x,mouse.y))open_terminal();
   else if(!quitting && fxl_contains(fxl_icon_target(fxl_files_icon()),mouse.x,mouse.y))open_files();
  }
  if(selection_window){
   unsigned col,row;selection_point(mouse.x,mouse.y,&col,&row);
   if(!fxw_view(&windows,selection_window)){
    outline_update(NULL);selection_window=0;
   }else if(!(mouse.buttons&FXP_MOUSE_LEFT)){
    outline_update(NULL);
    (void)fxclip_copy(&clipboard,&selection_snapshot,selection_x,selection_y,col,row);
    selection_window=0;status_text("Copied selection | Ctrl+Shift+V paste");
   }else{
    unsigned first=selection_y*selection_snapshot.cols+selection_x,last=row*selection_snapshot.cols+col;
    if(first>last){unsigned swap=first;first=last;last=swap;}
    unsigned top=first/selection_snapshot.cols,bottom=last/selection_snapshot.cols;
    unsigned left=top==bottom?first%selection_snapshot.cols:0;
    unsigned right=top==bottom?last%selection_snapshot.cols+1:selection_snapshot.cols;
    struct fxw_rect r={selection_client.x+(int)left*8,selection_client.y+(int)top*16,(int)(right-left)*8,(int)(bottom-top+1)*16};
    outline_update(&r);
   }
  }
  if(drag.active){
   if(!(mouse.buttons&FXP_MOUSE_LEFT)){
    outline_update(NULL);
    if(fxdrag_motion(&drag,&windows,mouse.x,mouse.y)){
     fxw_handle moved=drag.window;struct fxw_rect target=drag.preview;
     target.x&=~1; /* Keep packed pixels byte-aligned for the common move. */
     (void)fxdrag_finish(&drag,&windows,0);
     /* The compositor can reuse an unchanged, fully visible top window.
      * It commits the move once and falls back safely when pixels are stale. */
     (void)fxd_move_window(&display,&windows,&terminals,moved,target.x,target.y);
    }
   }else{
    (void)fxdrag_motion(&drag,&windows,mouse.x,mouse.y);
    if(drag.active)drag.preview.x&=~1; /* Two-pixel horizontal drag grid. */
    outline_update(drag.active?&drag.preview:NULL);
   }
  }
  previous=mouse;FXP_MARK(1130);
  if(fxw_take_damage(&windows,&damage)>0){fxd_damage(&display,&damage);dirty=1;}
  for(i=0;i<WORKERS;++i)if(workers[i].terminal && fx_take_damage(&terminals,workers[i].terminal,&td)>0){
   fxd_terminal_damage(&display,&windows,workers[i].terminal,&td);dirty=1;
  }
  if(files_terminal&&fx_take_damage(&terminals,files_terminal,&td)>0)fxd_terminal_damage(&display,&windows,files_terminal,&td);
  FXP_MARK(150);
  { struct worker *w=focused();int mode=-1;
   ime_preedit[0]=0;
   if(w && ime.engine){unsigned index=(unsigned)(w-workers);
    mode=fxime_enabled(&ime,index);
    if(fxime_preedit(&ime,index,ime_preedit,sizeof ime_preedit)<0)ime_preedit[0]=0;
   }
   fxd_status(&display,status_line[0]?status_line:"F2 terminal | F3 next | F4 minimize | F10 exit",ime_preedit,mode);
   status_dirty=0;
  }
  FXP_MARK(1150);FXP_MARK(140);
  /* Continue draining application output while dragging, but accumulate its
   * damage. Repaint the latest contents once, after outline removal/release. */
  (void)dirty;if(!drag.active&&!selection_window)(void)fxd_render(&display,&windows,&terminals);FXP_MARK(1140);
  FXP_MARK(1100);
  if(quitting && !active())break;
  FXP_MARK(160);if(mouse_events.read==mouse_events.write&&
     !(files_window&&(files.scanning||files.copying||(files.viewing&&files.input>=0))))
      (void)_dos_sleep_pr(10);
  FXP_MARK(1160);
 }
 /* Never free shared channel while a task/process route remains. */
 while(fxc_detach()==FXT_BUSY)(void)_dos_sleep_pr(10);
 mouse_ready=0;outline_update(NULL);fxp_close(&platform);
finish:
 fxime_close(&ime);
 /* Daemon has KEEPPR'ed, so this owner differs from live main task zero. */
 _dos_kill_pr();park();
}
static void mailbox_init(struct dos_prcctrl *box,unsigned char *buffer)
{memset(box,0,sizeof(*box));box->length=4;box->buf_ptr=buffer;box->your_id=65535;}
static int daemon(void)
{
 struct dos_psp *psp=_dos_getpdb();unsigned i;void *reserve;
 const char *home;
 unsigned reserve_bytes;
 if(!psp || !psp->env)return 1;
 if(fsh_env_copy(environment,(const unsigned char *)psp->env)<0)return 1;
 psp->env=(char *)environment;
 (void)fsh_env_default(environment,"path","A:\\BIN");
 (void)fsh_env_default(environment,"VIMINIT","source A:\\BIN\\FXVIM.RC");
 if(_dos_setenv("FUMAN_FXTERM",(const char *)environment,"1")<0 ||
    _dos_setenv("LINES",(const char *)environment,"20")<0 ||
    _dos_setenv("COLUMNS",(const char *)environment,"60")<0){
  _dos_print("FX-WINDOW: cannot initialize terminal environment\r\n");return 1;
 }
 home=fsh_env_value(environment,"CANNA_HOME");
 ime_open_result=fxime_open(&ime,home&&*home?home:"B:\\SHARE\\IME");
 /* Initialize dictionaries first, then retain space for both the GUI screen
  * snapshot and conversion allocations before KEEPPR prevents heap growth. */
 if(!mallopt(M_TRIM_THRESHOLD,-1)){
  fxime_close(&ime);_dos_print("FX-WINDOW: cannot configure GUI/IME heap\r\n");return 1;
 }
#if FX_TVRAM && !FX_TVRAM_DIRECT
 /* Four saved text planes plus four planar shadow planes occupy ~384 KiB. */
 reserve_bytes=(ime.engine?640U:512U)*1024U;
#else
 reserve_bytes=(ime.engine?384U:256U)*1024U;
#endif
 reserve=malloc(reserve_bytes);
 if(!reserve){
  fxime_close(&ime);_dos_print("FX-WINDOW: cannot reserve GUI/IME heap\r\n");return 1;
 }
 free(reserve);
 mailbox_init(&gui_mailbox,gui_message);
 gui_id=_dos_open_pr(GUI_NAME,2,(int)(gui_usp+sizeof(gui_usp)),(int)(gui_ssp+sizeof(gui_ssp)),0x2000,(int)controller,&gui_mailbox,0);
 if(gui_id<1){fxime_close(&ime);return 1;}
 for(i=0;i<WORKERS;++i){
  struct worker *w=&workers[i];
  mailbox_init(&w->mailbox,w->message);
  w->id=_dos_open_pr(i?"FX-SHELL-2":"FX-SHELL-1",2,(int)(w->usp+sizeof(w->usp)),(int)(w->ssp+sizeof(w->ssp)),0,
                      (int)(i?shell_one:shell_zero),&w->mailbox,0);
  if(w->id<1)setup_error=1;
 }
 mailbox_init(&mouse_mailbox,mouse_message);
 mouse_id=_dos_open_pr("FX-MOUSE",2,(int)(mouse_usp+sizeof mouse_usp),
     (int)(mouse_ssp+sizeof mouse_ssp),0x2000,(int)mouse_worker,&mouse_mailbox,0);
 if(mouse_id<1)setup_error=1;
 /* Keep the entire allocation: static stacks, shared queues and GUI heap. */
 fflush(NULL);
 _dos_keeppr((int)(*(const uint32_t *)((uintptr_t)psp-8)-((uintptr_t)psp+240)),0);
 return 1;
}
int main(void)
{
 return daemon();
}
