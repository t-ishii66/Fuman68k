/* SPDX-License-Identifier: MIT
 * Bounded file browser. Uses absolute paths and private FILES/NFILES state;
 * never changes a shell's directory. Copies exclusively create destinations. */
#include "files_ui.h"
#include <string.h>
static void append(char *out,unsigned cap,unsigned *used,const char *text)
{while(*text&&*used+1<cap)out[(*used)++]=*text++;out[*used]=0;}
static void decimal(char *out,uint32_t value)
{
 char reverse[10];unsigned n=0,i=0;
 do{reverse[n++]=(char)('0'+value%10U);value/=10U;}while(value);
 while(n){out[i++]=reverse[--n];}
 out[i]=0;
}
static void message(struct fxfiles *f,const char *s,int error)
{
 unsigned used=0;append(f->message,sizeof f->message,&used,s);
 if(error<0){
  char code[12];decimal(code,0U-(uint32_t)error);
  append(f->message,sizeof f->message,&used," (-");append(f->message,sizeof f->message,&used,code);append(f->message,sizeof f->message,&used,")");
 }
 f->selection_only=0;f->dirty=1;
}
static void reload(struct fxfiles *f)
{++f->revision;f->click_valid=0;f->count=f->selected=f->offset=f->started=f->truncated=0;f->scanning=f->dirty=1;message(f,"Reading directory...",0);}
void fxfiles_init(struct fxfiles *f)
{memset(f,0,sizeof *f);strcpy(f->path,"A:\\");f->input=f->output=-1;reload(f);}
static int join(char *out,unsigned cap,const char *base,const char *name)
{
 unsigned a=(unsigned)strlen(base),b=(unsigned)strlen(name);
 if(a+b>=cap)return 0;
 memcpy(out,base,a);memcpy(out+a,name,b+1);return 1;
}
static int selected_path(struct fxfiles *f,char *out,unsigned cap)
{return f->selected<f->count&&join(out,cap,f->path,f->entries[f->selected].name);}
static void copy_finish(struct fxfiles *f,int error)
{
 int result=0;
 if(f->input>=0)result=_dos_close(f->input);
 if(f->output>=0){int n=_dos_close(f->output);if(!error&&n<0)error=n;}
 if(!error&&result<0)error=result;
 f->input=f->output=-1;f->copying=0;
 /* The source is never removed. A failed copy stays explicitly partial. */
 reload(f);message(f,error<0?"Copy failed; destination may be partial":"Copy complete",error);
}
void fxfiles_close(struct fxfiles *f)
{if(f->copying)copy_finish(f,-1);else if(f->input>=0){(void)_dos_close(f->input);f->input=-1;}f->scanning=0;}
void fxfiles_step(struct fxfiles *f)
{
 if(f->viewing){
  if(f->input<0)return;
  unsigned room=sizeof f->preview-f->preview_bytes;
  int n=room?_dos_read(f->input,(char *)f->preview+f->preview_bytes,room>512?512:(int)room):0;
  if(n>0)f->preview_bytes+=(unsigned)n;
  else{(void)_dos_close(f->input);f->input=-1;f->dirty=1;message(f,n<0?"Preview read failed":"Preview: first 2 KiB | Backspace: return",n);}
  return;
 }
 if(f->copying){
  char bytes[512];int n=_dos_read(f->input,bytes,sizeof bytes);
  if(n<=0){copy_finish(f,n);return;}
  int wrote=_dos_write(f->output,bytes,n);
  if(wrote!=n)copy_finish(f,wrote<0?wrote:-23);
  return;
 }
 if(!f->scanning)return;
 int result;
 if(!f->started){
  char pattern[FXFILES_PATH];
  if(!join(pattern,sizeof pattern,f->path,"*.*")){f->scanning=0;message(f,"Path too long",-1);return;}
  memset(&f->search,0,sizeof f->search);result=_dos_files(&f->search,pattern,0x37);f->started=1;
 }else result=_dos_nfiles(&f->search);
 if(result<0){f->scanning=0;message(f,result==-2||result==-18?"Double-click or Open | Up: parent":"Cannot read directory",result==-2||result==-18?0:result);return;}
 if(!memchr(f->search.name,0,sizeof f->search.name)){f->scanning=0;message(f,"Invalid directory entry",-1);return;}
 if(!strcmp(f->search.name,".")||!strcmp(f->search.name,"..")||(f->search.atr&8))return;
 if(f->count==FXFILES_ENTRIES){f->scanning=0;f->truncated=1;message(f,"Directory truncated: first 128 entries",0);return;}
 struct fxfiles_entry *e=f->entries+f->count++;
 memcpy(e->name,f->search.name,sizeof e->name);e->directory=(f->search.atr&16)!=0;e->size=f->search.filelen;
 if(f->count<=FXFILES_LINES){f->selection_only=0;f->dirty=1;}
}
static void parent(struct fxfiles *f)
{
 unsigned n=(unsigned)strlen(f->path),parent_end=3;
 if(n<=3)return;
 /* Scan complete SJIS characters; a trail byte 0x5c is not a separator. */
 for(unsigned at=3;at+1<n;){
  unsigned char c=(unsigned char)f->path[at];
  if(((c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc))&&f->path[at+1])at+=2;
  else{if(c=='\\')parent_end=at+1;++at;}
 }
 f->path[parent_end]=0;reload(f);
}
static void prompt_start(struct fxfiles *f,unsigned mode)
{
 if(mode!=3&&(!selected_path(f,f->source,sizeof f->source)||f->entries[f->selected].directory)){
  message(f,"Select a regular file",0);return;
 }
 f->prompt_mode=mode;f->prompt_bytes=0;f->prompt[0]=0;f->dirty=1;
}
static void prompt_finish(struct fxfiles *f)
{
 char destination[FXFILES_PATH];int result=-1;
 if(!f->prompt_bytes){f->prompt_mode=0;f->dirty=1;return;}
 /* Require explicit absolute destination paths; do not inherit GUI cwd. */
 if(f->prompt_bytes<3||f->prompt[1]!=':'||(f->prompt[2]!='\\'&&f->prompt[2]!='/')){
  message(f,"Use an absolute destination such as A:\\NEW.TXT",0);return;
 }
 strcpy(destination,f->prompt);
 if(f->prompt_mode==1){
  f->input=_dos_open(f->source,0);
  if(f->input<0)result=f->input;
  else{
   f->output=_dos_newfile(destination,0x20);
   if(f->output<0){result=f->output;(void)_dos_close(f->input);f->input=-1;}
   else{f->copying=1;result=0;}
  }
 }else if(f->prompt_mode==2)result=_dos_rename(f->source,destination);
 else if(f->prompt_mode==3)result=_dos_mkdir(destination);
 f->prompt_mode=0;
 if(result<0)message(f,"Operation failed; no overwrite performed",result);
 else if(f->copying)message(f,"Copying; source retained",0);
 else{reload(f);message(f,"Operation complete",0);}
}
int fxfiles_key(struct fxfiles *f,unsigned raw,char *open_path,unsigned capacity)
{
 unsigned c=raw&255U,scan=(raw>>8)&255U;
 f->click_valid=0;f->selection_only=0;
 if(f->viewing){
  if(c==8||c==27){if(f->input>=0)(void)_dos_close(f->input);f->input=-1;f->viewing=0;reload(f);}
  return 0;
 }
 if(f->copying){message(f,"Copy in progress",0);return 0;}
 if(f->prompt_mode){
  if(c==27){f->prompt_mode=0;f->dirty=1;}
  else if(c==13)prompt_finish(f);
  else if(c==8){
   unsigned at=0,last=0;
   while(at<f->prompt_bytes){unsigned char b=(unsigned char)f->prompt[at];last=at;at+=((b>=0x81&&b<=0x9f)||(b>=0xe0&&b<=0xfc))&&at+1<f->prompt_bytes?2U:1U;}
   f->prompt[f->prompt_bytes=last]=0;f->dirty=1;
  }
  else if(c>=32&&c!=127&&f->prompt_bytes+1<sizeof f->prompt){f->prompt[f->prompt_bytes++]=(char)c;f->prompt[f->prompt_bytes]=0;f->dirty=1;}
  return 0;
 }
 if(scan==0x68){prompt_start(f,1);return 0;} /* F6 */
 if(scan==0x69){prompt_start(f,2);return 0;} /* F7 */
 if(scan==0x6a){prompt_start(f,3);return 0;} /* F8 */
 if(scan==0x6b){f->path[0]=f->path[0]=='A'?'B':'A';f->path[3]=0;reload(f);return 0;}
 if(c==8){parent(f);return 0;}
 if(scan==0x3c&&f->selected) --f->selected;
 else if(scan==0x3e&&f->selected+1<f->count)++f->selected;
 else if(c==13&&f->selected<f->count){
  if(f->entries[f->selected].directory){
   char next[FXFILES_PATH];
   if(selected_path(f,next,sizeof next)&&strlen(next)+1<sizeof f->path){strcpy(f->path,next);strcat(f->path,"\\");reload(f);}
   else message(f,"Path too long",0);
  }else if(selected_path(f,open_path,capacity)){
   const char *ext=strrchr(open_path,'.');
   if(ext&&(!strcmp(ext,".X")||!strcmp(ext,".x")||!strcmp(ext,".R")||!strcmp(ext,".r")))return 1;
   f->input=_dos_open(open_path,0);
   if(f->input<0)message(f,"Cannot preview file",f->input);
   else{strcpy(f->source,open_path);f->viewing=1;f->scanning=0;f->preview_bytes=0;message(f,"Reading preview...",0);}
  }
 }
 if(f->selected<f->offset)f->offset=f->selected;
 if(f->selected>=f->offset+FXFILES_LINES)f->offset=f->selected-FXFILES_LINES+1;
 f->dirty=1;return 0;
}
int fxfiles_action(struct fxfiles *f,unsigned action,char *open_path,unsigned capacity)
{
 f->click_valid=0;
 if(action>=FXL_FILES_BUTTONS)return 0;
 if(f->copying){message(f,"Copy in progress",0);return 0;}
 if(f->prompt_mode){
  if(action<2)return fxfiles_key(f,action?27U:13U,open_path,capacity);
  message(f,"Enter destination; Open accepts, Up cancels",0);return 0;
 }
 if(action==2||action==3||action==7){
  if(f->viewing)(void)fxfiles_key(f,8,open_path,capacity);
  if(action!=7){f->path[0]=action==2?'A':'B';f->path[1]=':';f->path[2]='\\';f->path[3]=0;}
  reload(f);return 0;
 }
 {static const unsigned keys[FXL_FILES_BUTTONS]={13,8,0,0,0x6800,0x6900,0x6a00,0,0x3c00,0x3e00};
  return fxfiles_key(f,keys[action],open_path,capacity);}
}
int fxfiles_click(struct fxfiles *f,unsigned row,uint32_t ticks,char *open_path,unsigned capacity)
{
 if(f->copying||f->viewing||f->prompt_mode||row>=FXFILES_LINES||f->offset+row>=f->count){f->click_valid=0;return 0;}
 unsigned at=f->offset+row;
 int twice=f->click_valid&&f->click_index==at&&f->click_revision==f->revision&&(uint32_t)(ticks-f->click_tick)<=60U;
 fxfiles_select(f,row);
 if(twice){f->click_valid=0;return fxfiles_key(f,13,open_path,capacity);}
 f->click_valid=1;f->click_index=at;f->click_revision=f->revision;f->click_tick=ticks;return 0;
}
void fxfiles_select(struct fxfiles *f,unsigned row)
{
 if(row<FXFILES_LINES&&f->offset+row<f->count){
  unsigned next=f->offset+row;
  if(next==f->selected)return;
  /* Keep a click responsive: changing selection must not erase/repaint the
   * entire file surface before the next physical button press is polled. */
  if(!f->dirty){f->selection_only=1;f->selection_before=f->selected;}
  f->selected=next;f->dirty=1;
 }
}
static void output(struct fx_system *s,fx_handle h,const char *text)
{(void)fx_write(s,h,(const unsigned char *)text,(unsigned)strlen(text));}
static void short_line(struct fx_system *s,fx_handle h,const char *text,unsigned cap)
{
 unsigned at=0;
 while(text[at]&&at<cap){unsigned char c=(unsigned char)text[at];
  unsigned n=((c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc))?2U:1U;
  if(at+n>cap||!text[at+n-1])break;
  at+=n;
 }
 (void)fx_write(s,h,(const unsigned char *)text,at);
}
static void render_entry(struct fxfiles *f,struct fx_system *s,fx_handle h,unsigned at)
{
 char line[128],number[12];unsigned used=0;
 if(at>=f->count)return;
 const struct fxfiles_entry *e=f->entries+at;
 line[used++]=at==f->selected?'>':' ';line[used++]=' ';
 append(line,sizeof line,&used,e->name);
 while(used<25)line[used++]=' ';
 line[used]=0;append(line,sizeof line,&used,e->directory?"<DIR> ":"");
 decimal(number,(uint32_t)e->size);append(line,sizeof line,&used,number);
 (void)fx_surface_row(s,h,FXL_FILES_FIRST_ROW+at-f->offset,
     (const uint8_t *)line,(unsigned)strlen(line),60,at==f->selected?0x1f:0xf0);
}
static void render_selection(struct fxfiles *f,struct fx_system *s,fx_handle h,unsigned at)
{
 if(at<f->offset||at>=f->offset+FXFILES_LINES)return;
 render_entry(f,s,h,at);
}
void fxfiles_render(struct fxfiles *f,struct fx_system *s,fx_handle h)
{
 /* Publish one complete listing, not a full surface after every FILES entry. */
 char line[128];if(!f->dirty||f->scanning)return;f->dirty=0;
 if(f->selection_only){
  f->selection_only=0;
  render_selection(f,s,h,f->selection_before);
  render_selection(f,s,h,f->selected);
  return;
 }
 (void)fx_surface_begin(s,h,0xf0);
 /* Keep unchanged cells intact, including the toolbar's empty backing rows. */
 for(unsigned row=1;row<20;++row)if(row==1||row==2||row==18||row==19)
  (void)fx_surface_row(s,h,row,NULL,0,60,0xf0);
 /* Clip paths by renderer, not by truncating a Shift-JIS byte pair. */
 const char *path=f->viewing?f->source:f->path;
 (void)fx_surface_row(s,h,0,(const uint8_t *)path,(unsigned)strlen(path),60,0xf0);
 static const uint8_t heading[]="  Name                    Kind / Bytes";
 (void)fx_surface_row(s,h,3,heading,sizeof heading-1,60,0xf0);
 if(f->viewing){
  unsigned at=0;
  for(unsigned row=0;row<FXFILES_LINES;++row){
   unsigned n=0;
   while(at<f->preview_bytes&&f->preview[at]!='\n'){
    unsigned char c=f->preview[at++];
    if(c=='\r')continue;
    if((c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc)){
     if(at<f->preview_bytes&&f->preview[at]>=0x40&&f->preview[at]<=0xfc&&f->preview[at]!=0x7f){
      if(n+2<=58){line[n++]=(char)c;line[n++]=(char)f->preview[at];}++at;
     }else if(n<58)line[n++]='.';
    }else if(n<58)line[n++]=(char)(c>=32&&c!=127?c:'.');
   }
   if(at<f->preview_bytes)++at;
   line[n]=0;(void)fx_surface_row(s,h,FXL_FILES_FIRST_ROW+row,(const uint8_t *)line,n,60,0xf0);
  }
 }else for(unsigned row=0;row<FXFILES_LINES;++row){
  unsigned at=f->offset+row;
  if(at<f->count){
   render_entry(f,s,h,at);
  }else (void)fx_surface_row(s,h,FXL_FILES_FIRST_ROW+row,NULL,0,60,0xf0);
 }
 (void)fx_surface_row(s,h,FXL_FILES_FIRST_ROW+FXFILES_LINES,(const uint8_t *)f->message,(unsigned)strlen(f->message),60,0xf0);
 if(f->prompt_mode){output(s,h,"\033[19;1H");output(s,h,f->prompt_mode==1?"Copy to: ":f->prompt_mode==2?"Rename to: ":"Mkdir: ");short_line(s,h,f->prompt,48);output(s,h,"\033[?25h");}
}
