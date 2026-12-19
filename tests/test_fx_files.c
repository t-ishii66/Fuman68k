/* SPDX-License-Identifier: MIT */
#include "../userland/fx-window/files_ui.h"
#include "../userland/fx-window/mouse_queue.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int index_at,calls,reads,closed,created,renamed,made,read_error,write_short,exists;
static char pattern[256],destination[256];
static int entry(struct dos_filbuf *f)
{
 if(index_at==0){strcpy(f->name,"WORK");f->atr=16;}
 else if(index_at==1){strcpy(f->name,"HELLO.TXT");f->atr=32;f->filelen=3;}
 else if(index_at==2){strcpy(f->name,"DEMO.X");f->atr=32;f->filelen=32;}
 else return -18;
 ++index_at;return 0;
}
int _dos_files(struct dos_filbuf *f,const char *s,int attr)
{assert(attr==0x37);strcpy(pattern,s);++calls;index_at=0;return entry(f);}
int _dos_nfiles(struct dos_filbuf *f){++calls;return entry(f);}
int _dos_open(const char *s,int mode){assert(strstr(s,"HELLO.TXT")&&mode==0);reads=0;return 10;}
int _dos_close(int fd){assert(fd==10||fd==11);++closed;return 0;}
int _dos_newfile(const char *s,int attr){assert(attr==0x20);++created;strcpy(destination,s);return exists?-80:11;}
int _dos_read(int fd,char *bytes,int cap)
{assert(fd==10&&cap>0&&cap<=512);++reads;if(read_error)return -23;if(reads>1)return 0;memcpy(bytes,"ABC",3);return 3;}
int _dos_write(int fd,const char *bytes,int n)
{assert(fd==11&&n==3&&!memcmp(bytes,"ABC",3));return write_short?1:3;}
int _dos_rename(const char *a,const char *b){assert(strstr(a,"HELLO.TXT"));++renamed;strcpy(destination,b);return 0;}
int _dos_mkdir(const char *s){++made;strcpy(destination,s);return 0;}
static void scan(struct fxfiles *f)
{while(f->scanning){int before=calls;fxfiles_step(f);assert(calls==before+1);}}
static void key(struct fxfiles *f,unsigned k)
{char out[256];assert(!fxfiles_key(f,k,out,sizeof out));}
static void enter_text(struct fxfiles *f,const char *s)
{for(;*s;++s)key(f,(unsigned char)*s);key(f,13);}
int main(void)
{
 struct fxm_queue queue={0};struct fxm_event event;
 /* An unfinished inactive snapshot must not stall the GUI consumer. */
 queue.latest[1].mouse.x=99;queue.latest[1].tick=50;
 assert(!fxm_next(&queue,&event)&&event.mouse.x==0&&event.tick==0);
 queue.version=1;assert(!fxm_next(&queue,&event)&&event.mouse.x==99&&event.tick==50);
 /* Draw delays must not collapse a complete click pair into one sample. */
 fxm_sample(&queue,(struct fxp_mouse){10,20,0x8000},100);
 fxm_sample(&queue,(struct fxp_mouse){10,20,0},105);
 fxm_sample(&queue,(struct fxp_mouse){10,20,0x8000},120);
 fxm_sample(&queue,(struct fxp_mouse){10,20,0},125);
 for(unsigned i=0;i<4;++i){assert(fxm_next(&queue,&event)==1);assert(event.mouse.buttons==(i%2?0:0x8000));assert(event.tick==(i==0?100:i==1?105:i==2?120:125));}
 assert(!fxm_next(&queue,&event)&&event.mouse.x==10);
 for(unsigned i=0;i<FXM_EVENTS+4;++i)fxm_sample(&queue,(struct fxp_mouse){1,2,i%2?0:0x8000},200+i);
 assert(fxm_next(&queue,&event)==-1);assert(!fxm_next(&queue,&event));
 struct fxfiles f;char out[256];fxfiles_init(&f);scan(&f);
 assert(f.count==3&&!strcmp(pattern,"A:\\*.*"));
 key(&f,13);assert(!strcmp(f.path,"A:\\WORK\\"));scan(&f);
 key(&f,8);assert(!strcmp(f.path,"A:\\"));scan(&f);
 strcpy(f.path,"A:\\\x81\x5c\\SUB\\");key(&f,8);assert(!strcmp(f.path,"A:\\\x81\x5c\\"));
 key(&f,8);assert(!strcmp(f.path,"A:\\"));scan(&f);
 fxfiles_select(&f,1);assert(f.selected==1);
 key(&f,13);assert(f.viewing);fxfiles_step(&f);fxfiles_step(&f);assert(f.preview_bytes==3&&!memcmp(f.preview,"ABC",3));key(&f,8);scan(&f);
 f.selected=2;assert(fxfiles_key(&f,13,out,sizeof out)==1&&!strcmp(out,"A:\\DEMO.X"));
 f.selected=1;key(&f,0x6800);assert(f.prompt_mode==1);enter_text(&f,"relative.txt");assert(f.prompt_mode==1&&!created);key(&f,27);
 key(&f,0x6800);enter_text(&f,"B:\\COPY.TXT");assert(f.copying&&created==1);fxfiles_step(&f);fxfiles_step(&f);assert(!f.copying&&strstr(f.message,"Copy complete"));scan(&f);
 exists=1;f.selected=1;key(&f,0x6800);enter_text(&f,"B:\\COPY.TXT");assert(!f.copying&&strstr(f.message,"no overwrite"));exists=0;
 write_short=1;f.selected=1;key(&f,0x6800);enter_text(&f,"B:\\PART.TXT");fxfiles_step(&f);assert(!f.copying&&strstr(f.message,"partial"));write_short=0;scan(&f);
 read_error=1;f.selected=1;key(&f,0x6800);enter_text(&f,"B:\\FAIL.TXT");fxfiles_step(&f);assert(!f.copying&&strstr(f.message,"failed"));read_error=0;scan(&f);
 f.selected=1;key(&f,0x6900);enter_text(&f,"A:\\NEW.TXT");assert(renamed==1&&!strcmp(destination,"A:\\NEW.TXT"));scan(&f);
 key(&f,0x6a00);enter_text(&f,"A:\\NEW");assert(made==1);scan(&f);
 key(&f,0x6b00);scan(&f);assert(!strcmp(pattern,"B:\\*.*"));
 key(&f,0x6a00);key(&f,0x81);key(&f,0x5c);key(&f,8);assert(!f.prompt_bytes);key(&f,27);
 f.selected=1;key(&f,0x6800);enter_text(&f,"B:\\STOP.TXT");assert(f.copying);fxfiles_close(&f);assert(!f.copying&&f.input==-1&&f.output==-1&&closed>0);
 struct fx_system terminals;fx_initialize(&terminals);fx_handle h=fx_open(&terminals,60,20);assert(h);f.dirty=1;fxfiles_render(&f,&terminals,h);assert(!f.dirty);
 fxfiles_init(&f);scan(&f);
 assert(!fxfiles_click(&f,0,100,out,sizeof out));assert(!strcmp(f.path,"A:\\"));
 assert(!fxfiles_click(&f,0,160,out,sizeof out));assert(!strcmp(f.path,"A:\\WORK\\"));scan(&f);
 assert(!fxfiles_action(&f,1,out,sizeof out));scan(&f);assert(!strcmp(f.path,"A:\\"));
 assert(!fxfiles_click(&f,2,UINT32_MAX-20U,out,sizeof out));
 assert(fxfiles_click(&f,2,10,out,sizeof out)==1&&!strcmp(out,"A:\\DEMO.X"));
 assert(!fxfiles_click(&f,0,200,out,sizeof out));
 assert(!fxfiles_action(&f,7,out,sizeof out));scan(&f);
 assert(!fxfiles_click(&f,0,220,out,sizeof out)&&!strcmp(f.path,"A:\\"));
 assert(!fxfiles_click(&f,99,225,out,sizeof out)&&!f.click_valid);
 assert(!fxfiles_action(&f,3,out,sizeof out));scan(&f);assert(!strcmp(f.path,"B:\\"));
 assert(!fxfiles_action(&f,2,out,sizeof out));scan(&f);assert(!strcmp(f.path,"A:\\"));
 f.selected=1;
 for(unsigned action=4;action<=6;++action){
  assert(!fxfiles_action(&f,action,out,sizeof out)&&f.prompt_mode==action-3);
  assert(!fxfiles_click(&f,0,300,out,sizeof out)&&f.selected==1);
  assert(!fxfiles_action(&f,1,out,sizeof out)&&!f.prompt_mode);
 }
 assert(!fxfiles_action(&f,9,out,sizeof out)&&f.selected==2);
 assert(!fxfiles_action(&f,8,out,sizeof out)&&f.selected==1);
 assert(!fxfiles_action(&f,99,out,sizeof out));
 f.dirty=1;fxfiles_render(&f,&terminals,h);
 const struct fx_terminal *screen=fx_view(&terminals,h);
 assert(screen->cells[(FXL_FILES_FIRST_ROW+1)*FX_MAX_COLS].color==0x1f);
 assert(screen->cells[0].color==0xf0);
 /* A directory scan must not publish/repaint one full surface per entry. */
 struct fxfiles loading;fxfiles_init(&loading);
 struct fx_damage pending_damage;while(fx_take_damage(&terminals,h,&pending_damage)>0){}
 for(unsigned i=0;i<3;++i){
  fxfiles_step(&loading);assert(loading.scanning);
  fxfiles_render(&loading,&terminals,h);assert(loading.dirty);
  assert(!fx_take_damage(&terminals,h,&pending_damage));
 }
 fxfiles_step(&loading);assert(!loading.scanning);
 fxfiles_render(&loading,&terminals,h);assert(!loading.dirty);
 assert(fx_take_damage(&terminals,h,&pending_damage)>0);
 /* Selection updates must not invalidate the full browser between clicks. */
 struct fx_damage damage;while(fx_take_damage(&terminals,h,&damage)>0){}
 f.dirty=1;f.selected=1;f.offset=0;fxfiles_render(&f,&terminals,h);
 while(fx_take_damage(&terminals,h,&damage)>0){}
 assert(!fxfiles_click(&f,2,1000,out,sizeof out)&&f.selection_only);
 fxfiles_render(&f,&terminals,h);
 assert(fx_take_damage(&terminals,h,&damage)>0);
 assert(damage.y==FXL_FILES_FIRST_ROW+1&&damage.h<=2);
 assert(screen->cells[(FXL_FILES_FIRST_ROW+1)*FX_MAX_COLS].glyph==' ');
 assert(screen->cells[(FXL_FILES_FIRST_ROW+2)*FX_MAX_COLS].glyph=='>');
 assert(fxfiles_click(&f,2,1030,out,sizeof out)==1&&!strcmp(out,"A:\\DEMO.X"));
 /* A reload cancels selection-only drawing and an in-progress double click. */
 assert(!fxfiles_click(&f,1,1100,out,sizeof out));
 assert(!fxfiles_action(&f,7,out,sizeof out));scan(&f);
 fxfiles_render(&f,&terminals,h);assert(!f.selection_only);
 while(fx_take_damage(&terminals,h,&damage)>0){}
 f.dirty=1;fxfiles_render(&f,&terminals,h);
 assert(!fx_take_damage(&terminals,h,&damage));
 f.viewing=1;strcpy(f.source,"A:\\PREVIEW.TXT");
 memset(f.preview,'Z',sizeof f.preview);f.preview_bytes=sizeof f.preview;f.dirty=1;
 fxfiles_render(&f,&terminals,h);f.viewing=0;f.dirty=1;fxfiles_render(&f,&terminals,h);
 assert(screen->cells[(FXL_FILES_FIRST_ROW+FXFILES_LINES-1)*FX_MAX_COLS].glyph==' ');
 /* Direct GUI rows preserve input and never execute text as ANSI control. */
 assert(!fx_input(&terminals,h,(const uint8_t *)"K",1));
 assert(!fx_surface_clear(&terminals,h,0xf0));
 const uint8_t wide[]={'A',0x82,0xa0};
 assert(!fx_surface_row(&terminals,h,0,wide,sizeof wide,3,0x1f));
 assert(screen->cells[1].wide==FX_WIDE_LEAD&&screen->cells[2].wide==FX_WIDE_TAIL);
 assert(!fx_surface_row(&terminals,h,0,(const uint8_t *)"B",1,2,0xf0));
 assert(screen->cells[2].glyph==' '&&!screen->cells[2].wide);
 assert(!fx_surface_row(&terminals,h,1,(const uint8_t *)"\033[2J",4,4,0xf0));
 assert(screen->cells[FX_MAX_COLS].glyph=='.'&&screen->cells[0].glyph=='B');
 assert(fx_surface_row(&terminals,h,20,wide,sizeof wide,3,0)==FX_INVALID);
 while(fx_take_damage(&terminals,h,&damage)>0){}
 assert(!fx_surface_begin(&terminals,h,0xf0)&&screen->cells[0].glyph=='B');
 assert(!fx_take_damage(&terminals,h,&damage));
 assert(!fx_surface_row(&terminals,h,0,(const uint8_t *)"C",1,2,0xf0));
 assert(fx_take_damage(&terminals,h,&damage)>0&&damage.x==0&&damage.y==0&&damage.w==1&&damage.h==1);
 assert(!fx_surface_row(&terminals,h,0,(const uint8_t *)"C",1,2,0xf0));
 assert(!fx_take_damage(&terminals,h,&damage));
 uint8_t input;assert(fx_read_input(&terminals,h,&input,1)==1&&input=='K');
 puts("PASS mouse toolbar, double-click timing/wrap/reload, preview and selected row colors");
 puts("PASS Files: bounded scans, private absolute paths, SJIS parent/edit, preview, launch path, exclusive copy, partial failures, rename/mkdir, close");
 return 0;
}
