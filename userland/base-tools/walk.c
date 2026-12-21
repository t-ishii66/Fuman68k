/* SPDX-License-Identifier: MIT */
/* Original bounded TREE/WHERE over DOS FILES. */
#include "common.h"
#include <stdlib.h>
#include <string.h>
struct item {char name[23];unsigned char attr;};
struct list {struct item *v;unsigned count;};
static unsigned visited,found;static int all,files,status;
static int lead(unsigned c){return (c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);}
static int join(char *out,const char *path,const char *name)
{
 unsigned n=(unsigned)strlen(path),last=0;char prefix[256];
 if(n+2>sizeof prefix)return -1;
 memcpy(prefix,path,n+1);for(unsigned i=0;i<n;++i){if(lead((unsigned char)path[i])&&i+1<n)++i;else if(path[i]=='/'||path[i]=='\\'||path[i]==':')last=i+1;}
 if(n&&last!=n){prefix[n++]='\\';prefix[n]=0;}return fbt_path(out,256,prefix,name);
}
static int collect(const char *tool,const char *path,const char *pattern,struct list *list)
{
 char query[256];struct dos_filbuf f;list->count=0;list->v=NULL;
 if(join(query,path,pattern)){fbt_error(tool,path,"path exceeds 255 bytes",0);return -1;}
 unsigned capacity=0;memset(&f,0,sizeof f);int rc=_dos_files(&f,query,0x37);
 while(rc>=0){size_t n=0;while(n<sizeof f.name&&f.name[n])++n;
  if(n==sizeof f.name){fbt_error(tool,path,"invalid directory entry",0);return -1;}
  if(n&&strcmp(f.name,".")&&strcmp(f.name,"..")&&!(f.atr&8)&&(all||!(f.atr&6))){
   if(list->count==256||++visited>4096){fbt_error(tool,path,"directory/entry limit reached",0);return -1;}
   if(list->count==capacity){capacity=capacity?capacity*2:16;void *p=realloc(list->v,capacity*sizeof *list->v);if(!p){fbt_error(tool,path,"not enough memory",0);return -1;}list->v=p;}
   memcpy(list->v[list->count].name,f.name,n+1);list->v[list->count++].attr=f.atr;
  }rc=_dos_nfiles(&f);
 }
 if(rc!=-2&&rc!=-18){fbt_error(tool,path,"directory search failed",rc);return -1;}return 0;
}
static void walk(const char *tool,const char *path,const char *pattern,unsigned depth,int search)
{
 if(depth>16){fbt_error(tool,path,"directory depth exceeds 16",0);status=1;return;}
 struct list entries={NULL,0};char child[256];
 if(search){
  if(collect(tool,path,pattern,&entries)){free(entries.v);status=1;return;}
  for(unsigned i=0;i<entries.count;++i)if(!(entries.v[i].attr&16)){
   if(join(child,path,entries.v[i].name)){status=1;break;}fbt_text(child);fbt_text("\r\n");++found;
  }
  free(entries.v);entries.v=NULL;entries.count=0;
 }
 if(collect(tool,path,"*.*",&entries)){free(entries.v);status=1;return;}
 for(unsigned i=0;i<entries.count&&!status;++i){struct item *item=entries.v+i;
  if(join(child,path,item->name)){fbt_error(tool,path,"path exceeds 255 bytes",0);status=1;break;}
  if(!search&&((item->attr&16)||files)){for(unsigned n=0;n<=depth;++n)fbt_text("  ");fbt_text(item->name);if(item->attr&16)fbt_text("\\");fbt_text("\r\n");}
  if(item->attr&16)walk(tool,child,pattern,depth+1,search);
 }free(entries.v);
}
static int separator(const char *s)
{for(;*s;++s){if(lead((unsigned char)*s)&&s[1])++s;else if(*s=='/'||*s=='\\'||*s==':')return 1;}return 0;}
int fbt_walk(const char *command,int argc,char **argv)
{
 fbt_reset();visited=found=0;all=files=status=0;int search=!strcmp(command,"where"),first=1;
 if(argc==2&&(!strcmp(argv[1],"/?")||!strcmp(argv[1],"--help"))){fbt_text(search?"WHERE [/A] PATTERN [DIRECTORY]\r\nRecursive file search. /A includes hidden/system entries.\r\n":"TREE [/A] [/F] [DIRECTORY]\r\nDirectory tree; /F also lists files, /A includes hidden/system entries.\r\n");fbt_text("Limits: depth16, 256 entries/search, 4096 collected entries, 255-byte paths.\r\n");return fbt_flush()<0?2:0;}
 for(;first<argc&&argv[first][0]=='/';++first){
  if(!strcmp(argv[first],"/A")||!strcmp(argv[first],"/a"))all=1;
  else if(!search&&(!strcmp(argv[first],"/F")||!strcmp(argv[first],"/f")))files=1;
  else{fbt_error(command,argv[first],"unsupported option; use drive-qualified paths",0);return 2;}
 }
 if(search?(argc-first<1||argc-first>2):(argc-first>1)){fbt_error(command,NULL,"invalid arguments; see /?",0);return 2;}
 const char *pattern=search?argv[first++]:"*.*",*path=first<argc?argv[first]:".";
 if(separator(pattern)){fbt_error(command,pattern,"use PATTERN and DIRECTORY as separate arguments",0);return 2;}
 int attr=_dos_chmod(path,-1);if(attr<0||!(attr&16)){fbt_error(command,path,"expected a directory",attr);return 1;}
 if(!search){fbt_text(path);fbt_text("\r\n");}
 walk(command,path,pattern,0,search);if(fbt_flush()<0)status=1;return status?status:search&&!found?1:0;
}
#ifndef FBT_TEST
unsigned int _stack_size=32768;
unsigned int _heap_size=262144;
int main(int argc,char **argv){return fbt_walk(FBT_WALK_COMMAND,argc,argv);}
#endif
