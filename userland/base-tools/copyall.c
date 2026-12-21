/* SPDX-License-Identifier: MIT */
/* Original preflighted recursive content copier. */
#include "common.h"
#include <stdlib.h>
#include <string.h>
struct action {char source[256],target[256];unsigned directory,create;};
struct name {char text[23];unsigned attr;};
static struct action *actions;static unsigned count,capacity;static int include_all;
int fbt_fileops(const char *,int,char **);
static int lead(unsigned c){return (c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);}
static unsigned prefix_size(const char *s)
{unsigned last=0;for(unsigned i=0;s[i];++i){if(lead((unsigned char)s[i])&&s[i+1])++i;else if(s[i]=='/'||s[i]=='\\'||s[i]==':')last=i+1;}return last;}
static int wildcard(const char *s)
{for(;*s;++s){if(lead((unsigned char)*s)&&s[1])++s;else if(*s=='*'||*s=='?')return 1;}return 0;}
static int fail(const char *path,const char *why,int rc){fbt_error("copyall",path,why,rc);return -1;}
static int join(char out[256],const char *base,const char *leaf)
{char text[256];unsigned n=(unsigned)strlen(base);if(n+2>sizeof text)return -1;memcpy(text,base,n+1);if(n&&prefix_size(base)!=n){text[n++]='\\';text[n]=0;}return fbt_path(out,256,text,leaf);}
/* Canonical ASCII case and SJIS byte boundaries are used only for detecting
 * copies into the source tree. No direct filesystem pointers or raw writes. */
static int canonical(const char *path,char out[256])
{
 int drive=_dos_curdrv();char cwd[128],combined[512];const char *p=path;unsigned used=3,marks[128],depth=0;
 if(p[0]&&p[1]==':'){unsigned c=(unsigned char)p[0];if(c>='a'&&c<='z')c-=32;if(c<'A'||c>'Z')return -1;drive=(int)(c-'A');p+=2;}
 if(drive<0||drive>=26)return -1;
 cwd[0]=0;if(*p!='/'&&*p!='\\'){memset(cwd,0,sizeof cwd);if(_dos_curdir(drive+1,cwd)<0||!memchr(cwd,0,sizeof cwd))return -1;}
 if(strlen(cwd)+strlen(p)+2>sizeof combined)return -1;
 strcpy(combined,cwd);if(*cwd)strcat(combined,"\\");strcat(combined,p);p=combined;
 out[0]=(char)('A'+drive);out[1]=':';out[2]='\\';out[3]=0;
 while(*p){while(*p=='/'||*p=='\\')++p;if(!*p)break;const char *start=p;
  while(*p){if(lead((unsigned char)*p)&&p[1]){p+=2;continue;}if(*p=='/'||*p=='\\')break;++p;}
  unsigned n=(unsigned)(p-start);if(n==1&&*start=='.')continue;
  if(n==2&&start[0]=='.'&&start[1]=='.'){if(depth)used=marks[--depth];out[used]=0;continue;}
  if(depth==128||used+n+2>256)return -1;
  marks[depth++]=used;if(used>3)out[used++]='\\';
  for(unsigned i=0;i<n;++i){unsigned c=(unsigned char)start[i];out[used++]=(char)(c>='a'&&c<='z'?c-32:c);if(lead(c)&&i+1<n)out[used++]=start[++i];}out[used]=0;
 }return 0;
}
static int add(const char *source,const char *target,int directory)
{
 if(count==256)return fail(target,"more than 256 planned entries; no changes made",0);
 int attr=_dos_chmod(target,-1),create=attr==-2;
 /* DOS -3 means a missing path component. Accept only a direct parent that
  * this already validated plan will create, never an arbitrary failed query. */
 if(attr==-3){char parent[256];unsigned p=prefix_size(target);
  for(unsigned i=0;i<count;++i)if(actions[i].directory&&actions[i].create&&
    !join(parent,actions[i].target,"")&&strlen(parent)==p&&!memcmp(parent,target,p)){create=1;break;}
 }
 if(attr<0&&!create)return fail(target,"cannot inspect destination",attr);
 if(attr>=0&&(!directory||!(attr&16)))return fail(target,"destination exists or has wrong type; no changes made",0);
 if(count==capacity){unsigned next=capacity?capacity*2:16;void *p=realloc(actions,next*sizeof *actions);if(!p)return fail(NULL,"not enough memory; no changes made",0);actions=p;capacity=next;}
 struct action *a=actions+count;memset(a,0,sizeof *a);if(fbt_path(a->source,sizeof a->source,"",source)||fbt_path(a->target,sizeof a->target,"",target))return fail(target,"path too long",0);
 a->directory=(unsigned)directory;a->create=(unsigned)create;++count;return 0;
}
static int names(const char *source,const char *pattern,struct name **out,unsigned *number)
{
 char query[256];struct dos_filbuf f;unsigned capacity=0;*out=NULL;*number=0;
 if(join(query,source,pattern))return fail(source,"path too long",0);
 memset(&f,0,sizeof f);int rc=_dos_files(&f,query,0x37);
 while(rc>=0){size_t n=0;while(n<sizeof f.name&&f.name[n])++n;
  if(n==sizeof f.name)return fail(source,"invalid directory entry",0);
  if(n&&strcmp(f.name,".")&&strcmp(f.name,"..")&&!(f.atr&8)&&(include_all||!(f.atr&6))){
   if(*number==256)return fail(source,"directory exceeds 256 entries; no changes made",0);
   if(*number==capacity){capacity=capacity?capacity*2:16;void *p=realloc(*out,capacity*sizeof **out);if(!p)return fail(NULL,"not enough memory",0);*out=p;}
   strcpy((*out)[*number].text,f.name);(*out)[(*number)++].attr=f.atr;
  }rc=_dos_nfiles(&f);
 }return rc==-2||rc==-18?0:fail(source,"search failed",rc);
}
static int plan(const char *source,const char *target,const char *pattern,unsigned depth)
{
 if(depth>16)return fail(source,"depth exceeds 16; no changes made",0);
 if(add("",target,1))return -1;
 struct name *list=NULL;unsigned n=0;char in[256],out[256];int rc=names(source,pattern,&list,&n);
 if(rc){free(list);return -1;}
 for(unsigned i=0;i<n;++i)if(!(list[i].attr&16)){
  if(join(in,source,list[i].text)||join(out,target,list[i].text)||add(in,out,0)){free(list);return -1;}
 }
 free(list);list=NULL;n=0;
 rc=names(source,"*.*",&list,&n);if(rc){free(list);return -1;}
 for(unsigned i=0;i<n;++i)if(list[i].attr&16){
  if(join(in,source,list[i].text)||join(out,target,list[i].text)||plan(in,out,pattern,depth+1)){free(list);return -1;}
 }
 free(list);return 0;
}
int fbt_copyall(int argc,char **argv)
{
 fbt_reset();actions=NULL;count=capacity=0;include_all=0;int first=1,status=1;
 if(argc==2&&(!strcmp(argv[1],"/?")||!strcmp(argv[1],"--help"))){fbt_text("COPYALL [/A] SOURCE DIRECTORY\r\nRecursive content copy; SOURCE is a directory or final-component file pattern.\r\n/A includes hidden/system entries. Existing files are never replaced.\r\nDepth16, 256 planned entries, 255-byte paths. Copies into source tree are refused.\r\nNo timestamps/attributes or system transfer. Prior completed copies remain after I/O failure.\r\n");return fbt_flush()<0?1:0;}
 if(first<argc&&(!strcmp(argv[first],"/A")||!strcmp(argv[first],"/a"))){include_all=1;++first;}
 if(argc-first!=2){fbt_error("copyall",NULL,"use COPYALL [/A] SOURCE DIRECTORY",0);return 2;}
 const char *source=argv[first],*target=argv[first+1],*pattern="*.*";char parent[256],src[256],dst[256];
 if(wildcard(target)){fail(target,"wildcard destination is unsupported",0);goto done;}
 int attr=_dos_chmod(source,-1),single=0;
 if(attr>=0&&(attr&16)){if(fbt_path(parent,sizeof parent,"",source))goto done;}
 else{
  unsigned p=prefix_size(source);if(p>=sizeof parent)goto done;
  memcpy(parent,source,p);parent[p]=0;if(!p)strcpy(parent,".");pattern=source+p;single=!wildcard(pattern);
  if(!*pattern||wildcard(parent)){fail(source,"invalid source pattern",0);goto done;}
  if(single&&attr<0){fail(source,"cannot inspect source",attr);goto done;}
 }
 if(canonical(parent,src)||canonical(target,dst)){fail(NULL,"cannot resolve paths",0);goto done;}
 unsigned n=(unsigned)strlen(src);if(!single&&!strncmp(src,dst,n)&&(!dst[n]||src[n-1]=='\\'||dst[n]=='\\')){fail(target,"destination is inside source tree",0);goto done;}
 if(single){char out[256];if(add("",target,1)||join(out,target,pattern)||add(source,out,0))goto done;}
 else if(plan(parent,target,pattern,0))goto done;
 for(unsigned i=0;i<count;++i){struct action *a=actions+i;
  if(a->directory){if(a->create){int rc=_dos_mkdir(a->target);if(rc<0){fail(a->target,"mkdir failed; prior copies remain",rc);goto done;}}}
  else{char *args[]={"cp",a->source,a->target};if(fbt_fileops("cp",3,args))goto done;}
 }status=0;
done:free(actions);actions=NULL;count=capacity=0;return status;
}
#ifndef FBT_TEST
unsigned int _stack_size=32768;
unsigned int _heap_size=262144;
int main(int argc,char **argv){return fbt_copyall(argc,argv);}
#endif
