/* SPDX-License-Identifier: MIT */
/* Original bounded Human-style file commands.
 * Public DOS interfaces only. No COMMAND.X code or binary is used. */
#include "common.h"
#include <string.h>
#define PATH_BYTES 256U
#define MAX_MATCHES 256U
int fbt_ls(int,char **);
int fbt_cat(int,char **);
int fbt_fileops(const char *,int,char **);
struct names {unsigned count;char name[MAX_MATCHES][23];};
static struct names matched;
static char prefix[PATH_BYTES];
static int lead(unsigned c){return (c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);}
static unsigned prefix_size(const char *s)
{
 unsigned i=0,last=0;
 while(s[i]){if(lead((unsigned char)s[i])&&s[i+1])i+=2;else{if(s[i]=='/'||s[i]=='\\'||(i==1&&s[i]==':'))last=i+1;++i;}}
 return last;
}
static int wildcard(const char *s)
{for(;*s;++s){if(lead((unsigned char)*s)&&s[1])++s;else if(*s=='*'||*s=='?')return 1;}return 0;}
static int error(const char *command,const char *path,const char *why,int code)
{fbt_error(command,path,why,code);return 1;}
static int collect(const char *command,const char *pattern,int all)
{
 struct dos_filbuf f;unsigned n=(unsigned)strlen(pattern),p=prefix_size(pattern);int rc;
 matched.count=0;
 if(!n||n>=PATH_BYTES||p>=PATH_BYTES)return error(command,pattern,"path too long or empty",0);
 memcpy(prefix,pattern,p);prefix[p]=0;
 if(wildcard(prefix))return error(command,pattern,"wildcards are allowed only in the final component",0);
 memset(&f,0,sizeof f);rc=_dos_files(&f,pattern,0x37);
 while(rc>=0){
  size_t length=0;while(length<sizeof f.name&&f.name[length])++length;
  if(length==sizeof f.name)return error(command,pattern,"invalid search entry",0);
  if(length&&strcmp(f.name,".")&&strcmp(f.name,"..")&&!(f.atr&0x18)&&(all||!(f.atr&6))){
   if(matched.count==MAX_MATCHES)return error(command,pattern,"more than 256 matched files; no changes made",0);
   memcpy(matched.name[matched.count++],f.name,length+1);
  }
  rc=_dos_nfiles(&f);
 }
 if(rc!=-2&&rc!=-18)return error(command,pattern,"search failed; no changes made",rc);
 return matched.count?0:error(command,pattern,"no matching files",0);
}
static int joined(char out[PATH_BYTES],const char *base,const char *leaf)
{
 unsigned n=(unsigned)strlen(base);char dir[PATH_BYTES];
 if(n+2>sizeof dir)return -1;
 memcpy(dir,base,n+1);
 if(n&&prefix_size(base)!=n){dir[n++]='\\';dir[n]=0;}
 return fbt_path(out,PATH_BYTES,dir,leaf);
}
static int copy(const char *command,const char *source,const char *destination)
{
 if(wildcard(destination))return error(command,destination,"wildcard destinations are not supported",0);
 char src[PATH_BYTES],dst[PATH_BYTES];int attr=_dos_chmod(destination,-1),directory=attr>=0&&(attr&16),many=wildcard(source);
 if(attr>=0&&!directory)return error(command,destination,"destination exists; no changes made",0);
 if(attr<0&&attr!=-2)return error(command,destination,"cannot inspect destination",attr);
 if(many&&!directory)return error(command,destination,"wildcard COPY requires an existing directory",0);
 if(many){if(collect(command,source,0))return 1;}
 else{
  attr=_dos_chmod(source,-1);if(attr<0||(attr&0x18))return error(command,source,"expected a regular file",attr);
  unsigned p=prefix_size(source),n=(unsigned)strlen(source+p);if(p>=sizeof prefix||!n||n>=sizeof matched.name[0])return error(command,source,"unsupported path or filename length",0);
  memcpy(prefix,source,p);prefix[p]=0;strcpy(matched.name[0],source+p);matched.count=1;
 }
 /* Validate every destination before the first copy. Never concatenate files
  * or translate wildcard destination masks into accidental overwrites. */
 for(unsigned i=0;i<matched.count;++i){
  if(fbt_path(src,sizeof src,prefix,matched.name[i])||(directory?joined(dst,destination,matched.name[i]):fbt_path(dst,sizeof dst,"",destination)))return error(command,NULL,"path too long",0);
  attr=_dos_chmod(dst,-1);if(attr!=-2)return error(command,dst,attr>=0?"destination exists; no changes made":"cannot inspect destination",attr);
 }
 for(unsigned i=0;i<matched.count;++i){
  if(fbt_path(src,sizeof src,prefix,matched.name[i])||(directory?joined(dst,destination,matched.name[i]):fbt_path(dst,sizeof dst,"",destination)))return 1;
  char *argv[]={"cp",src,dst};if(fbt_fileops("cp",3,argv))return 1;
 }
 return 0;
}
static int remove_files(const char *command,const char *pattern)
{
 if(!wildcard(pattern)){char *argv[]={"rm",(char *)pattern};return fbt_fileops("rm",2,argv);}
 if(collect(command,pattern,0))return 1;
 int status=0;char path[PATH_BYTES];
 for(unsigned i=0;i<matched.count;++i){if(fbt_path(path,sizeof path,prefix,matched.name[i]))return 1;
  int rc=_dos_delete(path);if(rc<0)status=error(command,path,"delete failed",rc);
 }return status;
}
static int rename_file(const char *command,const char *source,const char *name)
{
 char target[PATH_BYTES];unsigned p=prefix_size(source);
 if(wildcard(source)||wildcard(name))return error(command,NULL,"wildcard REN is not supported",0);
 if(prefix_size(name)){if(fbt_path(target,sizeof target,"",name))return 1;}
 else{if(p>=sizeof prefix)return 1;memcpy(prefix,source,p);prefix[p]=0;if(fbt_path(target,sizeof target,prefix,name))return 1;}
 char *argv[]={"mv",(char *)source,target};return fbt_fileops("mv",3,argv);
}
static int move_file(const char *command,const char *source,const char *destination)
{
 if(wildcard(source)||wildcard(destination))return error(command,NULL,"wildcard MOVE is not supported",0);
 int attr=_dos_chmod(destination,-1);char target[PATH_BYTES];
 if(attr>=0&&(attr&16)){
  if(joined(target,destination,source+prefix_size(source)))return error(command,destination,"path too long",0);
 }else{if(fbt_path(target,sizeof target,"",destination))return 1;}
 char *args[]={"mv",(char *)source,target};return fbt_fileops("mv",3,args);
}
static int attrib(int argc,char **argv)
{
 unsigned set=0,clear=0;int first=1;
 for(;first<argc&&(argv[first][0]=='+'||argv[first][0]=='-');++first){
  unsigned bit,c=(unsigned char)argv[first][1];if(c>='a'&&c<='z')c-=32;
  bit=c=='R'?1:c=='H'?2:c=='S'?4:c=='A'?32:0;
  if(!bit||argv[first][2])return error("attrib",argv[first],"use separate +R/-R/+H/-H/+S/-S/+A/-A switches",0);
  if(argv[first][0]=='+'){set|=bit;clear&=~bit;}else{clear|=bit;set&=~bit;}
 }
 if(argc-first>1)return error("attrib",NULL,"expected one file or pattern",0);
 const char *pattern=first==argc?"*.*":argv[first];
 if(collect("attrib",pattern,1))return 1;
 char path[PATH_BYTES];int status=0;
 for(unsigned i=0;i<matched.count;++i){
  if(fbt_path(path,sizeof path,prefix,matched.name[i]))return 1;
  int attr=_dos_chmod(path,-1);if(attr<0){status=error("attrib",path,"cannot read attributes",attr);continue;}
  if(set||clear){int rc=_dos_chmod(path,(attr|(int)set)&~(int)clear);if(rc<0)status=error("attrib",path,"cannot set attributes",rc);}
  else{char flags[6]={(attr&1)?'R':'-',(attr&32)?'A':'-',(attr&2)?'H':'-',(attr&4)?'S':'-',' ',0};fbt_text(flags);fbt_text(path);fbt_text("\r\n");}
 }
 if(fbt_flush()<0)status=1;
 return status;
}
static const char *usage(const char *command)
{
 if(!strcmp(command,"dir"))return "DIR [FILE|DIRECTORY|PATTERN]\r\nLists files with sizes/dates. Human switches such as /P and /W are not implemented.\r\n";
 if(!strcmp(command,"type"))return "TYPE FILE [FILE ...]\r\n";
 if(!strcmp(command,"copy"))return "COPY SOURCE DESTINATION\r\nCOPY PATTERN DIRECTORY\r\nExisting targets are preserved. No concatenation, destination masks, recursion or /switches.\r\n";
 if(!strcmp(command,"move"))return "MOVE SOURCE DESTINATION\r\nSame-drive rename; an existing destination directory receives the source name. No overwrite or wildcard moves.\r\n";
 if(!strcmp(command,"del"))return "DEL FILE|PATTERN\r\nNonrecursive deletion. Wildcards exclude directories and hidden/system files.\r\n";
 if(!strcmp(command,"ren")||!strcmp(command,"rename"))return "REN SOURCE NEWNAME\r\nA bare NEWNAME stays in SOURCE's directory. No overwrite or wildcard rename.\r\n";
 if(!strcmp(command,"md"))return "MD DIRECTORY\r\n";
 if(!strcmp(command,"rd"))return "RD DIRECTORY\r\nOnly empty directories can be removed.\r\n";
 if(!strcmp(command,"attrib"))return "ATTRIB [+R|-R|+A|-A|+H|-H|+S|-S ...] [FILE|PATTERN]\r\nNo /S recursion. Last switch for each attribute wins.\r\n";
 return !strcmp(command,"cls")?"CLS\r\n":"VER\r\n";
}
int fbt_human(const char *command,int argc,char **argv)
{
 fbt_reset();
 if(argc==2&&(!strcmp(argv[1],"--help")||!strcmp(argv[1],"/?"))){fbt_text(usage(command));return fbt_flush()<0?1:0;}
 /* Unknown DOS switches are errors; do not treat /Y as a file to delete.
  * Longer slash paths remain accepted as ordinary Fuman paths. */
 for(int i=1;i<argc;++i)if(argv[i][0]=='/'&&argv[i][1]&&!strchr(argv[i]+1,'/')&&!strchr(argv[i]+1,'\\'))return error(command,argv[i],"unsupported switch; see /?",0);
 if(!strcmp(command,"dir")){
  if(argc>2)return error(command,NULL,"expected one path or pattern",0);
  char *args[]={"ls","-lF","--",argc==2?argv[1]:"."};return fbt_ls(4,args);
 }
 if(!strcmp(command,"type")){
  if(argc<2)return error(command,NULL,"expected FILE",0);
  char *args[258];if(argc>256)return 2;args[0]="cat";args[1]="--";for(int i=1;i<argc;++i)args[i+1]=argv[i];return fbt_cat(argc+1,args);
 }
 if(!strcmp(command,"attrib"))return attrib(argc,argv);
 if(!strcmp(command,"cls")||!strcmp(command,"ver")){
  if(argc!=1)return error(command,NULL,"unexpected argument",0);
  fbt_text(!strcmp(command,"cls")?"\033[2J\033[H":"Fuman68k version 0.01 (development)\r\n");return fbt_flush()<0?1:0;
 }
 if(!strcmp(command,"md")||!strcmp(command,"rd")){if(argc!=2)return error(command,NULL,"expected one directory",0);return fbt_fileops(!strcmp(command,"md")?"mkdir":"rmdir",argc,argv);}
 if(!strcmp(command,"del")){if(argc!=2)return error(command,NULL,"expected one file or pattern",0);return remove_files(command,argv[1]);}
 if(argc!=3)return error(command,NULL,"expected SOURCE DESTINATION; see /?",0);
 if(!strcmp(command,"copy"))return copy(command,argv[1],argv[2]);
 if(!strcmp(command,"move"))return move_file(command,argv[1],argv[2]);
 return rename_file(command,argv[1],argv[2]);
}
#ifndef FBT_TEST
unsigned int _stack_size=32768;
unsigned int _heap_size=262144;
int main(int argc,char **argv){return fbt_human(FBT_HUMAN_COMMAND,argc,argv);}
#endif
