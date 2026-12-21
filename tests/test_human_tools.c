/* SPDX-License-Identifier: MIT */
/* Independent in-memory DOS fixture. */
#include "base_tools_dos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int fbt_human(const char *,int,char **);
int fbt_walk(const char *,int,char **);
int fbt_drive(int,char **);
int fbt_copyall(int,char **);
int _dos_curdir(int drive,char *out){assert(drive>=1&&drive<=26);out[0]=0;return 0;}
int _dos_curdrv(void){return 0;}
int _dos_getdpb(int drive,struct dos_dpbptr *out){assert(drive>=1&&drive<=26);if(drive>2)return -15;out->drive=(unsigned char)(drive-1);out->byte=1024;out->sec=0;return 0;}
#define COUNT 270
struct entry {char path[256];unsigned attr,size;unsigned char data[64];int alive;};
static struct entry entries[COUNT];static unsigned count,changes;
static struct {int used,index;unsigned at;} handles[8];
static int missing_parent_errors;
static unsigned prefix(const char *);
static char output[16384],query[256];static unsigned printed,cursor;
static int lead(unsigned c){return (c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);}
static int same(const char *a,const char *b)
{
 while(*a&&*b){unsigned x=(unsigned char)*a++,y=(unsigned char)*b++;if(lead(x)&&x==y){if(*a++!=*b++)return 0;continue;}if(x=='/')x='\\';if(y=='/')y='\\';if(x>='a'&&x<='z')x-=32;if(y>='a'&&y<='z')y-=32;if(x!=y)return 0;}return !*a&&!*b;
}
static int find(const char *p){for(unsigned i=0;i<count;++i)if(entries[i].alive&&same(entries[i].path,p))return (int)i;return -1;}
static void add(const char *path,unsigned attr){assert(count<COUNT);struct entry *e=entries+count++;memset(e,0,sizeof *e);strcpy(e->path,path);e->attr=attr;e->alive=1;if(!(attr&16)){e->size=6;memcpy(e->data,"a\0b\r\n\377",6);}}
static void reset(void){memset(entries,0,sizeof entries);memset(handles,0,sizeof handles);count=changes=printed=cursor=0;missing_parent_errors=0;output[0]=0;}
int _dos_chmod(const char *p,int mode){int i=find(p);if(i<0){unsigned n=prefix(p);if(missing_parent_errors&&n&&p[n-1]!=':'){char parent[256];memcpy(parent,p,n-1);parent[n-1]=0;if(find(parent)<0)return -3;}return -2;}if(mode==-1)return (int)entries[i].attr;entries[i].attr=(unsigned)mode;++changes;return 0;}
int _dos_open(const char *p,int mode){assert(mode==0);int i=find(p);if(i<0||entries[i].attr&16)return -2;for(unsigned f=0;f<8;++f)if(!handles[f].used){handles[f].used=1;handles[f].index=i;handles[f].at=0;return (int)f+3;}return -4;}
int _dos_close(int fd){assert(fd>=3&&fd<11&&handles[fd-3].used);handles[fd-3].used=0;return 0;}
int _dos_newfile(const char *p,int attr){assert(attr==32);if(find(p)>=0)return -80;add(p,32);entries[count-1].size=0;++changes;return _dos_open(p,0);}
int _dos_read(int fd,char *p,int n){assert(fd>=3&&fd<11&&handles[fd-3].used);unsigned f=(unsigned)fd-3;struct entry *e=entries+handles[f].index;unsigned size=e->size-handles[f].at;if(size>(unsigned)n)size=(unsigned)n;if(size>2)size=2;memcpy(p,e->data+handles[f].at,size);handles[f].at+=size;return (int)size;}
int _dos_write(int fd,const char *p,int n){if(fd==2)return n;if(fd==1){assert(printed+(unsigned)n<sizeof output);memcpy(output+printed,p,(unsigned)n);printed+=(unsigned)n;output[printed]=0;return n;}assert(fd>=3&&fd<11&&handles[fd-3].used);unsigned f=(unsigned)fd-3;struct entry *e=entries+handles[f].index;if(n>3)n=3;assert(handles[f].at+(unsigned)n<=sizeof e->data);memcpy(e->data+handles[f].at,p,(unsigned)n);handles[f].at+=(unsigned)n;e->size=handles[f].at;++changes;return n;}
int _dos_delete(const char *p){int i=find(p);if(i<0)return -2;if(entries[i].attr&17)return -19;entries[i].alive=0;++changes;return 0;}
int _dos_rename(const char *a,const char *b){int i=find(a);if(i<0)return -2;if(find(b)>=0)return -22;strcpy(entries[i].path,b);++changes;return 0;}
int _dos_mkdir(const char *p){if(find(p)>=0)return -20;add(p,16);++changes;return 0;}
int _dos_rmdir(const char *p){int i=find(p);if(i<0)return -2;if(!(entries[i].attr&16))return -20;entries[i].alive=0;++changes;return 0;}
static unsigned prefix(const char *p){unsigned last=0;for(unsigned i=0;p[i];++i){if(lead((unsigned char)p[i])&&p[i+1])++i;else if(p[i]=='/'||p[i]=='\\'||p[i]==':')last=i+1;}return last;}
static int match(const char *p,const char *name){if(!strcmp(p,"*.*"))return 1;const char *star=strchr(p,'*');if(!star)return same(p,name);unsigned first=(unsigned)(star-p),n=(unsigned)strlen(name),tail=(unsigned)strlen(star+1);if(n<first+tail)return 0;char head[256];memcpy(head,name,first);head[first]=0;char pat[256];memcpy(pat,p,first);pat[first]=0;return same(head,pat)&&same(star+1,name+n-tail);}
static int next(struct dos_filbuf *f){unsigned qp=prefix(query);for(;cursor<count;++cursor){struct entry *e=entries+cursor;unsigned ep=prefix(e->path);if(!e->alive||qp!=ep)continue;char parent[256],wanted[256];memcpy(parent,e->path,ep);parent[ep]=0;memcpy(wanted,query,qp);wanted[qp]=0;if(!same(parent,wanted)||!match(query+qp,e->path+ep))continue;memset(f,0,sizeof *f);strcpy(f->name,e->path+ep);f->atr=(unsigned char)e->attr;f->filelen=e->size;++cursor;return 0;}return -18;}
int _dos_files(struct dos_filbuf *f,const char *p,int attr){assert(attr==0x37);assert(strlen(p)<sizeof query);strcpy(query,p);cursor=0;return next(f);}
int _dos_nfiles(struct dos_filbuf *f){return next(f);}
static int run(const char *command,const char *a,const char *b){char *args[]={(char *)command,(char *)a,(char *)b};return fbt_human(command,b?3:a?2:1,args);}
static void fixture(void){reset();add("SRC",16);add("OUT",16);add("SRC\\A.TXT",32);add("SRC\\B.TXT",32);add("SRC\\HID.TXT",34);add("SRC\\SUB.TXT",16);}
int main(void)
{
 fixture();assert(!run("copy","SRC\\*.TXT","OUT"));assert(find("OUT\\A.TXT")>=0&&find("OUT\\B.TXT")>=0&&find("OUT\\HID.TXT")<0&&find("OUT\\SUB.TXT")<0);assert(!memcmp(entries[find("OUT\\A.TXT")].data,entries[find("SRC\\A.TXT")].data,6));unsigned before=changes;assert(run("copy","SRC\\A.TXT","OUT")&&changes==before);
 fixture();add("OUT\\B.TXT",32);assert(run("copy","SRC\\*.TXT","OUT")&&find("OUT\\A.TXT")<0);
 fixture();assert(!run("copy","SRC\\A.TXT","NEW.BIN")&&find("NEW.BIN")>=0);before=changes;assert(run("copy","SRC\\*.TXT","BAD*.TXT")&&changes==before);assert(run("copy","SRC\\NONE*.TXT","OUT")&&changes==before);
 fixture();assert(!run("del","SRC\\*.TXT",NULL));assert(find("SRC\\A.TXT")<0&&find("SRC\\B.TXT")<0&&find("SRC\\HID.TXT")>=0&&find("SRC\\SUB.TXT")>=0);
 fixture();assert(!run("ren","SRC\\A.TXT","NEW.TXT")&&find("SRC\\NEW.TXT")>=0&&find("NEW.TXT")<0);before=changes;assert(run("rename","SRC\\NEW.TXT","B.TXT")&&changes==before);assert(run("ren","SRC\\*.TXT","*.DAT")&&changes==before);
 fixture();assert(!run("md","NEW",NULL)&&find("NEW")>=0);assert(!run("rd","NEW",NULL)&&find("NEW")<0);
 fixture();assert(!run("attrib","+R","SRC\\A.TXT")&&entries[find("SRC\\A.TXT")].attr==33);assert(run("del","SRC\\A.TXT",NULL));assert(!run("attrib","-R","SRC\\A.TXT")&&entries[find("SRC\\A.TXT")].attr==32);assert(!run("attrib","SRC\\*.TXT",NULL)&&strstr(output,"HID.TXT"));before=changes;assert(run("attrib","/S",NULL)&&changes==before);assert(run("attrib","+Z","SRC\\A.TXT")&&changes==before);assert(run("del","/Y",NULL)&&changes==before);
 fixture();assert(!run("dir","SRC",NULL)&&strstr(output,"A.TXT")&&!strstr(output,"HID.TXT"));printed=0;assert(!run("type","SRC\\A.TXT",NULL)&&printed==6&&!memcmp(output,entries[find("SRC\\A.TXT")].data,6));assert(!run("ver",NULL,NULL)&&strstr(output+6,"Fuman68k"));assert(!run("cls",NULL,NULL));
 reset();add("OUT",16);for(unsigned i=0;i<257;++i){char p[32];snprintf(p,sizeof p,"F%03u.TXT",i);add(p,32);}before=changes;assert(run("del","*.TXT",NULL)&&changes==before);assert(run("copy","*.TXT","OUT")&&changes==before);
 reset();add("SRC",16);add("OUT",16);add("SRC\\\201\\A.TXT",32);assert(!run("copy","SRC\\\201\\A.TXT","OUT")&&find("OUT\\\201\\A.TXT")>=0);
 reset();add("SRC",16);add("\201\\",16);add("SRC\\A.TXT",32);assert(!run("copy","SRC\\A.TXT","\201\\")&&find("\201\\\\A.TXT")>=0);
 fixture();assert(!run("move","SRC\\A.TXT","OUT")&&find("OUT\\A.TXT")>=0&&find("SRC\\A.TXT")<0);
 fixture();char *tree[]={"tree","SRC"};assert(!fbt_walk("tree",2,tree)&&strstr(output,"SUB.TXT")&&!strstr(output,"A.TXT"));
 printed=0;char *where[]={"where","*.TXT","SRC"};assert(!fbt_walk("where",3,where)&&strstr(output,"SRC\\A.TXT")&&!strstr(output,"HID.TXT"));
 printed=0;char *all[]={"where","/A","*.TXT","SRC"};assert(!fbt_walk("where",4,all)&&strstr(output,"HID.TXT"));
 char *missing[]={"where","NONE*.TXT","SRC"};assert(fbt_walk("where",3,missing)==1);
 printed=0;char *drive[]={"drive"};assert(!fbt_drive(1,drive)&&strstr(output,"A: *")&&strstr(output,"B: ")&&!strstr(output,"C: "));
 fixture();missing_parent_errors=1;add("SRC\\SUB.TXT\\INNER.TXT",32);char *copyall[]={"copyall","SRC","NEW"};assert(!fbt_copyall(3,copyall)&&find("NEW\\A.TXT")>=0&&find("NEW\\SUB.TXT\\INNER.TXT")>=0&&find("NEW\\HID.TXT")<0);before=changes;assert(fbt_copyall(3,copyall)&&changes==before);
 fixture();char *nested[]={"copyall","SRC","SRC\\CHILD"};before=changes;assert(fbt_copyall(3,nested)&&changes==before);
 fixture();char *hidden[]={"copyall","/A","SRC","ALL"};assert(!fbt_copyall(4,hidden)&&find("ALL\\HID.TXT")>=0);
 puts("PASS Human-style tools: wildcard snapshot/preflight, binary short IO, no overwrite, parent-relative REN, attributes, bounded deletion, SJIS and command routing");return 0;
}
