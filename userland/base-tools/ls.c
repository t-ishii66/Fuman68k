/* SPDX-License-Identifier: MIT. Original external LS.X, public DOS APIs only. */
#include "common.h"
#include <stdlib.h>
#include <string.h>
#define PATH_BYTES 256U
#define MAX_DEPTH 16U
enum { ALL=1,DOTS=2,LONG=4,CLASSIFY=8,DIRECTORY=16,REVERSE=32,RECURSE=64,HUMAN=128,TIME=256,SIZE=512 };
struct item { char name[23]; unsigned attr;uint32_t bytes,date; };
struct items { struct item *v;unsigned n,capacity; };
static unsigned flags,printed;
static int status;
static int lead(unsigned c){return (c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);}
static int dot(const char *s){return !strcmp(s,".")||!strcmp(s,"..");}
static int wildcard(const char *s)
{while(*s){if(lead((unsigned char)*s)&&s[1])s+=2;else if(*s=='*'||*s=='?')return 1;else ++s;}return 0;}
static unsigned prefix_size(const char *s)
{
 unsigned at=0,last=0;
 while(s[at]){if(lead((unsigned char)s[at])&&s[at+1])at+=2;else{if(s[at]=='/'||s[at]=='\\'||(at==1&&s[at]==':'))last=at+1;++at;}}
 return last;
}
static int rootish(const char *s)
{
 if(dot(s))return 1;
 if(s[0]&&s[1]==':')s+=2;
 while(*s=='/'||*s=='\\')++s;
 return !*s;
}
static int compare(const void *va,const void *vb)
{
 const struct item *a=va,*b=vb;int result=0;
 if((flags&SIZE)&&a->bytes!=b->bytes)result=a->bytes>b->bytes?-1:1;
 else if((flags&TIME)&&a->date!=b->date)result=a->date>b->date?-1:1;
 if(!result){
  const unsigned char *x=(const unsigned char *)a->name,*y=(const unsigned char *)b->name;
  while(*x&&*y){unsigned cx=*x,cy=*y;
   if(cx==cy&&lead(cx)&&x[1]&&y[1]){
    if(x[1]!=y[1]){result=x[1]<y[1]?-1:1;break;}x+=2;y+=2;continue;
   }
   if(cx>='a'&&cx<='z')cx-='a'-'A';
   if(cy>='a'&&cy<='z')cy-='a'-'A';
   if(cx!=cy){result=cx<cy?-1:1;break;}++x;++y;
  }
  if(!result)result=*x?1:*y?-1:0;
 }
 return flags&REVERSE?-result:result;
}
static void error(const char *path,const char *why,int code)
{fbt_error("ls",path,why,code);status=1;}
static int collect(const char *pattern,struct items *list,int hide)
{
 struct dos_filbuf entry;int result;memset(list,0,sizeof *list);memset(&entry,0,sizeof entry);
 result=_dos_files(&entry,pattern,0x37);
 while(result>=0){
  unsigned n=0;while(n<sizeof entry.name&&entry.name[n])++n;
  if(n==sizeof entry.name){error(pattern,"invalid directory entry",0);return -1;}
  if(n&&!(entry.atr&8)&&(!dot(entry.name)||(flags&DOTS))&&
     (!hide||(flags&ALL)||(!(entry.atr&6)&&entry.name[0]!='.'))){
   if(list->n==list->capacity){
    unsigned capacity=list->capacity?list->capacity*2:32;
    if(capacity>8192){error(pattern,"too many entries",0);return -1;}
    void *next=realloc(list->v,capacity*sizeof *list->v);
    if(!next){error(pattern,"not enough memory",0);return -1;}list->v=next;list->capacity=capacity;
   }
   struct item *out=list->v+list->n++;memcpy(out->name,entry.name,n+1);out->attr=entry.atr;out->bytes=entry.filelen;
   out->date=((uint32_t)entry.date<<16)|entry.time;
  }
  result=_dos_nfiles(&entry);
 }
 if(result!=-2&&result!=-18){error(pattern,"directory search failed",result);return -1;}
 if(list->n>1){qsort(list->v,list->n,sizeof *list->v,compare);}
 return 0;
}
static void number(uint32_t n,unsigned width,char pad)
{char text[16];fbt_decimal(text,n,width,pad);fbt_text(text);}
static void show(const struct item *e,const char *name)
{
 if(flags&LONG){
  char attr[5]={(e->attr&16)?'d':'-','r',(e->attr&1)?'-':'w',' ',0};fbt_text(attr);
  if(flags&HUMAN){
   uint32_t scale=1;unsigned unit=0;static const char units[]=" KMG";
   while(unit<3&&e->bytes/scale>=1024){scale*=1024;++unit;}
   uint32_t rounded=e->bytes/scale+(scale>1&&e->bytes%scale>=scale/2);
   number(rounded,9,' ');fbt_emit(units+unit,1);
  }else number(e->bytes,10,' ');
  fbt_text(" ");number(1980+(e->date>>25),4,'0');fbt_text("-");number((e->date>>21)&15,2,'0');fbt_text("-");number((e->date>>16)&31,2,'0');
  fbt_text(" ");number((e->date>>11)&31,2,'0');fbt_text(":");number((e->date>>5)&63,2,'0');fbt_text(" ");
 }
 fbt_text(name);
 if(flags&CLASSIFY){
  unsigned n=(unsigned)strlen(e->name);
  if(e->attr&16)fbt_text("/");
  else if(n>=2&&e->name[n-2]=='.'&&(e->name[n-1]=='X'||e->name[n-1]=='x'||e->name[n-1]=='R'||e->name[n-1]=='r'))fbt_text("*");
 }
 fbt_text("\r\n");
}
static void directory(const char *path,unsigned depth,int heading)
{
 struct items list;char prefix[PATH_BYTES],pattern[PATH_BYTES];unsigned n=(unsigned)strlen(path);
 if(depth>MAX_DEPTH){error(path,"directory nesting limit",0);return;}
 if(n+2>=sizeof prefix){error(path,"path too long",0);return;}
 memcpy(prefix,path,n);prefix[n++]='/';prefix[n]=0;
 if(fbt_path(pattern,sizeof pattern,prefix,"*.*")<0){error(path,"path too long",0);return;}
 if(collect(pattern,&list,1)<0){free(list.v);return;}
 if(heading){if(printed)fbt_text("\r\n");fbt_text(path);fbt_text(":\r\n");}
 ++printed;
 for(unsigned i=0;i<list.n;++i)show(list.v+i,list.v[i].name);
 if(flags&RECURSE)for(unsigned i=0;i<list.n;++i)if((list.v[i].attr&16)&&!dot(list.v[i].name)){
  char child[PATH_BYTES];if(fbt_path(child,sizeof child,prefix,list.v[i].name)<0)error(path,"path too long",0);else directory(child,depth+1,1);
 }
 free(list.v);
}
static void operand(const char *path,int multiple)
{
 char normalized[PATH_BYTES];unsigned n=(unsigned)strlen(path),last=0;
 if(!n||n>=sizeof normalized){error(path,"invalid or too long pathname",0);return;}
 memcpy(normalized,path,n+1);
 /* Remove only complete trailing separator characters, never SJIS trails. */
 for(unsigned at=0;at<n;){last=at;at+=lead((unsigned char)normalized[at])&&at+1<n?2U:1U;}
 if(n>1&&last==n-1&&(normalized[last]=='/'||normalized[last]=='\\')&&!rootish(normalized)){normalized[last]=0;--n;}
 if(!wildcard(normalized)){
  int attr=_dos_chmod(normalized,-1);
  if((attr>=0&&(attr&16))||rootish(normalized)){
   if(!(flags&DIRECTORY)){directory(normalized,0,multiple||(flags&RECURSE));return;}
   if(rootish(normalized)){struct item entry;memset(&entry,0,sizeof entry);entry.attr=16;show(&entry,normalized);++printed;return;}
  }
  if(attr<0){error(path,"no such file or directory",attr);return;}
 }
 struct items list;int has_wild=wildcard(normalized);unsigned prefix=prefix_size(normalized);char base[PATH_BYTES];
 memcpy(base,normalized,prefix);base[prefix]=0;
 if(collect(normalized,&list,has_wild)<0){free(list.v);return;}
 if(!list.n){error(path,"no matching file or directory",-2);free(list.v);return;}
 for(unsigned i=0;i<list.n;++i){
  char full[PATH_BYTES];if(fbt_path(full,sizeof full,base,list.v[i].name)<0){error(path,"path too long",0);continue;}
  if((list.v[i].attr&16)&&!(flags&DIRECTORY)&&!dot(list.v[i].name))directory(full,0,multiple||list.n>1||(flags&RECURSE));
  else{show(list.v+i,full);++printed;}
 }
 free(list.v);
}
int fbt_ls(int argc,char **argv)
{
 int first=1;flags=printed=0;status=0;fbt_reset();
 for(;first<argc&&argv[first][0]=='-'&&argv[first][1];++first){
  if(!strcmp(argv[first],"--")){++first;break;}
  if(!strcmp(argv[first],"--help")){fbt_text("Usage: ls [-aAlFdrRh1tS] [--] [FILE ...]\r\nList directory contents or files; -R recurses, -d lists directories themselves.\r\n");return fbt_flush()<0?1:0;}
  const char *p=argv[first]+1;
  for(;*p;++p)switch(*p){
   case 'a':flags|=ALL|DOTS;break;case 'A':flags=(flags|ALL)&~DOTS;break;
   case 'l':flags|=LONG;break;case 'F':flags|=CLASSIFY;break;case 'd':flags|=DIRECTORY;break;
   case 'r':flags|=REVERSE;break;case 'R':flags|=RECURSE;break;case 'h':flags|=HUMAN;break;
   case 't':flags=(flags|TIME)&~SIZE;break;case 'S':flags=(flags|SIZE)&~TIME;break;case '1':break;
   default:fbt_error("ls",argv[first],"unsupported option (see ls --help)",0);return 2;
  }
 }
 if(first==argc)operand(".",0);else for(int at=first;at<argc;++at)operand(argv[at],argc-first>1);
 if(fbt_flush()<0){fbt_error("ls",NULL,"output failed",0);status=1;}return status;
}
#if !defined(FBT_TEST) && !defined(FBT_LIBRARY)
unsigned int _stack_size=32768;
unsigned int _heap_size=262144;
int main(int argc,char **argv){return fbt_ls(argc,argv);}
#endif
