#include <assert.h>
#include <string.h>
#include <stdio.h>
#define FSH_HOST_TEST 1
#define main shell_main
#include "shell.c"
#undef main
static struct dos_psp own;
static unsigned char parent_env[4096];
static char output[4096],lookedup[512];
static int drive_count,cd_status,current_drive,curdir_status,curdir_calls;
static const char *cwd_value;
static const char *cd_expected;
static int child_status,lookup_status,exec_calls,dups,restored,closed,opened,gets_count,set_count,path_count,cd_count;
static const char *interactive_first;
static const char *profile_data;static unsigned profile_at;static int script_read_fail,script_close_fail;
void _dos_print(const char *s){assert(strlen(output)+strlen(s)<sizeof output);strcat(output,s);}
struct dos_psp *_dos_getpdb(void){return &own;}
int _dos_files(struct dos_filbuf *f,const char *p,int a){(void)f;assert(!strcmp(p,"*.*")&&a==0x31);return -2;}
int _dos_chmod(const char *p,int mode){assert(mode==0xffff);if(!strcmp(p,"DIR"))return 16;if(!strcmp(p,"FILE"))return 32;return -2;}
int _dos_nfiles(struct dos_filbuf *f){(void)f;assert(0);return -18;}
int _dos_curdrv(void){return current_drive;}int _dos_curdir(int n,char *s){assert(n==0);++curdir_calls;strcpy(s,cwd_value);return curdir_status;}
int _dos_chgdrv(int d){assert(d==1);++drive_count;return d;}int _dos_chdir(const char *s){assert(!strcmp(s,cd_expected));++cd_count;return cd_status;}
int _dos_setenv(const char *n,const char *e,const char *v){assert(e==(const char *)environment);if(!strcmp(n,"path")||!strcmp(n,"PATH")){assert(!strcmp(v,"B:\\BIN"));++path_count;}else{assert(!strcmp(n,"FLAG")&&!strcmp(v,"YES"));++set_count;}return 0;}
int _dos_getenv(const char *n,const char *e,char *v){(void)n;(void)e;(void)v;return -1;}
int _dos_exec2(int m,char *f,const char *c,const char *e){
 (void)c;++exec_calls;assert(((unsigned long)e&3UL)==0);assert(e==(const char *)environment);assert(!memcmp(e+4,"path=B:\\BIN\0temp=B:\\TMP\0MAKE_SHELL=A:\\SHELL.X\0\0",48));
 if(m==2){strcpy(lookedup,f);if(lookup_status<0)return lookup_status;strcpy(f,"B:\\CHILD.X");return 123;}
 assert(m==0&&!strcmp(f,"B:\\CHILD.X"));return child_status;
}
int _dos_dup(int f){++dups;return f+5;}int _dos_dup2(int f,int target){assert(f==target+5);++restored;return 99;}
int _dos_close(int f){if(f==20)return script_close_fail?-13:0;assert(f>=5&&f<10);++closed;return 0;}
int _dos_gets(struct dos_inpptr *p){const char *s=gets_count++?"exit":interactive_first;p->length=(unsigned char)strlen(s);strcpy(p->buffer,s);return 0;}
int _dos_open(const char *n,int mode){assert((!strcmp(n,"A:\\AUTOEXEC.SH")||!strcmp(n,"DEMO.SH")||!strcmp(n,"B:\\DEMO.SH"))&&mode==0);++opened;return profile_data?20:-2;}
int _dos_read(int fd,void *buf,int count){unsigned n;assert(fd==20);if(script_read_fail)return -13;n=(unsigned)strlen(profile_data)-profile_at;if(n>(unsigned)count)n=(unsigned)count;memcpy(buf,profile_data+profile_at,n);profile_at+=n;return (int)n;}
static void reset(void){
 static const char entries[]="path=B:\\BIN\0temp=B:\\TMP\0MAKE_SHELL=A:\\SHELL.X\0\0";
 memset(parent_env,0,sizeof parent_env);parent_env[2]=16;memcpy(parent_env+4,entries,sizeof entries);own.env=(char *)parent_env;
 current_drive=0;curdir_status=0;curdir_calls=0;cwd_value="WORK";drive_count=0;cd_status=0;cd_expected="B:\\WORK";output[0]=lookedup[0]=0;child_status=42;lookup_status=0;exec_calls=dups=restored=closed=opened=gets_count=set_count=path_count=cd_count=0;interactive_first="help";profile_data=0;profile_at=0;script_read_fail=script_close_fail=0;
}
int main(void){
 char *one[]={"SHELL.X",0};char *commandv[]={"SHELL.X","-c","  B:\\CHILD.X  \"Two Words\" ",0};char *slash[]={"SHELL.X","/C","B:\\CHILD.X",0};char *extra[]={"SHELL.X","-c","child","extra",0};unsigned char snapshot[4096];
 reset();memcpy(snapshot,parent_env,sizeof snapshot);assert(shell_main(3,commandv)==42);assert(!strcmp(lookedup,commandv[2]));assert(!output[0]&&opened==0&&exec_calls==2&&dups==5&&restored==5&&closed==5);assert(own.env==(char *)environment&&environment[2]==16);assert(!memcmp(snapshot,parent_env,sizeof snapshot));
 reset();child_status=7;assert(shell_main(3,slash)==7);assert(!opened);
 reset();assert(shell_main(4,extra)==2&&exec_calls==0&&opened==0);
 reset();assert(shell_main(2,commandv)==2&&exec_calls==0);
 reset();lookup_status=-2;assert(shell_main(3,slash)==127&&exec_calls==1&&dups==0);
 reset();child_status=-11;assert(shell_main(3,slash)==126&&restored==5&&closed==5);
 reset();assert(shell_main(1,one)==0&&opened==1&&gets_count==2&&strstr(output,"Fuman68k shell 0.7.0")&&strstr(output,"help  exit"));
 reset();profile_data="set FLAG=YES\r\npath B:\\BIN\r\ncd B:\\WORK\n";assert(shell_main(1,one)==0&&set_count==1&&path_count==1&&cd_count==1&&exec_calls==0);
 reset();profile_data="B:\\EVIL.X\n";assert(shell_main(1,one)==0&&exec_calls==2&&gets_count==2&&strstr(output,"AUTOEXEC.SH status 002A"));
 reset();child_status=0x20000;assert(shell_main(3,slash)==126&&restored==5&&closed==5&&strstr(output,"SHELL: abnormal exit 00020000"));
 reset();child_status=0x0300;assert(shell_main(3,slash)==0x0300&&restored==5&&closed==5&&!output[0]);
 reset();profile_data="B:\nset FLAG=YES\r\npath B:\\BIN\r\ncd B:\\WORK\n";assert(shell_main(1,one)==0&&drive_count==1&&set_count==1&&path_count==1&&cd_count==1&&exec_calls==0);
 {char *cdslash[]={"SHELL.X","-c","cd B:/WORK/HELLO",0};char *cdback[]={"SHELL.X","-c","cd B:\\WORK\\HELLO",0};char *badcd[]={"SHELL.X","-c","cd B:/MISSING",0};char *rawargs[]={"SHELL.X","-c","B:/CHILD.X \"Two/Words\" /Keep",0};
 reset();cd_expected="B:\\WORK\\HELLO";assert(shell_main(3,cdslash)==0&&cd_count==1&&exec_calls==0);assert(!strcmp(cdslash[2],"cd B:/WORK/HELLO"));
 reset();cd_expected="B:\\WORK\\HELLO";assert(shell_main(3,cdback)==0&&cd_count==1&&exec_calls==0);
 reset();cd_expected="B:\\MISSING";cd_status=-3;assert(shell_main(3,badcd)==1&&cd_count==1&&strstr(output,"SHELL: directory error FFFFFFFD"));
 reset();assert(shell_main(3,rawargs)==42&&!strcmp(lookedup,"B:\\CHILD.X \"Two/Words\" /Keep")&&strstr(lookedup,"Two/Words")&&strstr(lookedup,"/Keep"));}
 {char *upper[]={"SHELL.X","-c","ChDiR B:/WORK/HELLO",0};char *parent[]={"SHELL.X","-c","CD..",0};
 reset();cd_expected="B:\\WORK\\HELLO";assert(shell_main(3,upper)==0&&cd_count==1&&exec_calls==0);
 reset();cd_expected="..";assert(shell_main(3,parent)==0&&cd_count==1&&exec_calls==0);}
 {char *pathslash[]={"SHELL.X","-c","path B:/BIN",0};
  reset();assert(shell_main(3,pathslash)==0&&path_count==1);}
 {char *ls[]={"SHELL.X","-c"," ls ",0};char *args[]={"SHELL.X","-c","ls -l",0};char *explicit[]={"SHELL.X","-c","A:\\BIN\\LS.X",0};
 reset();assert(shell_main(3,ls)==42&&exec_calls==2&&dups==5&&!output[0]&&!strcmp(lookedup,ls[2]));
 reset();assert(shell_main(3,args)==42&&exec_calls==2&&!strcmp(lookedup,args[2]));
 reset();assert(shell_main(3,explicit)==42&&exec_calls==2&&!strcmp(lookedup,"A:\\BIN\\LS.X"));}
 {char *pwd[]={"SHELL.X","-c","pwd",0};char *space[]={"SHELL.X","-c"," \tpwd \t",0};char *args[]={"SHELL.X","-c","pwd extra",0};
 reset();current_drive=1;cwd_value="WORK\\HELLO";assert(shell_main(3,pwd)==0&&!strcmp(output,"B:\\WORK\\HELLO\r\n")&&curdir_calls==1&&exec_calls==0&&opened==0);
 reset();cwd_value="";assert(shell_main(3,space)==0&&!strcmp(output,"A:\\\r\n")&&curdir_calls==1&&exec_calls==0);
 reset();assert(shell_main(3,args)==2&&!strcmp(output,"Usage: pwd\r\n")&&curdir_calls==0&&exec_calls==0);
 reset();current_drive=-15;assert(shell_main(3,pwd)==1&&strstr(output,"SHELL: directory error FFFFFFF1")&&curdir_calls==0&&exec_calls==0);
 reset();curdir_status=-3;assert(shell_main(3,pwd)==1&&strstr(output,"SHELL: directory error FFFFFFFD")&&curdir_calls==1&&exec_calls==0);}
 {char *echo[]={"SHELL.X","-c","echo \\*",0};char *quoted[]={"SHELL.X","-c","echo \"*\"",0};char *glob[]={"SHELL.X","-c","echo *",0};
 reset();assert(shell_main(3,echo)==0&&!strcmp(output,"*\r\n")&&exec_calls==0);
 reset();assert(shell_main(3,quoted)==0&&!strcmp(output,"*\r\n")&&exec_calls==0);
 reset();assert(shell_main(3,glob)==0&&!strcmp(output,"*\r\n")&&exec_calls==0);}
 {char *sedargs[]={"SHELL.X","-c","sed \"s/37/38/\" HELLO.C",0};char *awkargs[]={"SHELL.X","-c","awk \"{print $1}\" HELLO.C",0};
 reset();assert(shell_main(3,sedargs)==42&&!strcmp(lookedup,sedargs[2]));
 reset();assert(shell_main(3,awkargs)==42&&!strcmp(lookedup,awkargs[2]));}
 {char *scriptv[]={"SH.X","DEMO.SH","yes","two words",0};
 {char *scriptpath[]={"SHELL.X","B:/DEMO.SH",0};
  reset();profile_data="export PATH='B:/BIN'\necho path-ready\n";
  assert(shell_main(2,scriptpath)==0&&path_count==1&&!strcmp(output,"path-ready\r\n"));}
 reset();profile_data="#!/bin/sh\r\necho \"$1\" '$2' \"$2\" $# $0\nFLAG=YES\nexport FLAG\nB:\\CHILD.X \"B:\\WORK\\HELLO\"\nexit 9\n";assert(shell_main(4,scriptv)==9&&opened==1&&set_count==1&&gets_count==0&&exec_calls==2);assert(strstr(output,"yes $2 two words 2 DEMO.SH\r\n"));assert(!strcmp(lookedup,"B:\\CHILD.X \"B:\\WORK\\HELLO\""));
 reset();profile_data="echo must-not-run\nwhile true\n";assert(shell_main(2,scriptv)==2&&!exec_calls&&!strstr(output,"must-not-run")&&strstr(output,"line 2"));
 reset();profile_data=0;assert(shell_main(2,scriptv)==127&&strstr(output,"script open error"));
 reset();profile_data="echo okay\n";script_read_fail=1;assert(shell_main(2,scriptv)==127&&strstr(output,"read/size/NUL"));
 reset();profile_data="echo okay\n";script_close_fail=1;assert(shell_main(2,scriptv)==127&&strstr(output,"read/size/NUL"));
 {static char oversized[16386];memset(oversized,'a',sizeof oversized-1);oversized[sizeof oversized-1]=0;reset();profile_data=oversized;assert(shell_main(2,scriptv)==127&&strstr(output,"read/size/NUL"));}
 reset();profile_data="[ \"$1\" = yes ]\n";assert(shell_main(3,scriptv)==0&&exec_calls==0);
 reset();profile_data="echo okay\n";assert(shell_main(2,scriptv)==0&&!strcmp(output,"okay\r\n"));
 reset();profile_data="ECHO 'quoted \"text\"'\n";assert(shell_main(2,scriptv)==0&&!strcmp(output,"quoted \"text\"\r\n"));
 reset();profile_data="EXIT\necho never\n";assert(shell_main(2,scriptv)==2&&!strstr(output,"never"));
 }
 reset();profile_data="# boot\r\nFLAG=YES\r\npath B:\\BIN\ncd B:\\WORK\necho $0\nexit 9\necho never\n";
 assert(shell_main(1,one)==0&&set_count==1&&path_count==1&&cd_count==1&&gets_count==2);
 assert(strstr(output,"A:\\AUTOEXEC.SH\r\n")&&strstr(output,"AUTOEXEC.SH status 0009")&&!strstr(output,"never"));
 reset();profile_data="echo never\nwhile true\n";
 assert(shell_main(1,one)==0&&gets_count==2&&!strstr(output,"never")&&strstr(output,"line 2"));
 reset();profile_data="echo ready\n";script_read_fail=1;
 assert(shell_main(1,one)==0&&gets_count==2&&strstr(output,"script read/size/NUL error"));
 reset();profile_data="echo ready\n";script_close_fail=1;
 assert(shell_main(1,one)==0&&gets_count==2&&strstr(output,"script read/size/NUL error"));
 {
 static const struct {const char *line;int status;} cases[]={
  {"test",1},{"test ''",1},{"test nonempty",0},{"test -n ''",1},{"test -z ''",0},
  {"test \"two words\" = 'two words'",0},{"test '$?' = '$?'",0},{"test a != b",0},
  {"test ! = !",0},{"test ! != !",1},{"test ! = x",1},{"test ! ! = !",1},{"[ ! = ! ]",0},
  {"test ! a = a",1},{"test ! ! a = a",0},{"test -2147483648 -lt +2147483647",0},
  {"test 2147483648 -eq 0",2},{"test -2147483649 -lt 0",2},{"test 1x -eq 1",2},
  {"test + -eq 0",2},{"test 000 -ge -0",0},{"test 3 -ne 4",0},{"test 4 -le 3",1},
  {"test 4 -gt 3",0},{"test 4 -ge 4",0},{"test -e FILE",0},{"test -f FILE",0},
  {"test -d FILE",1},{"test -d DIR",0},{"test -f DIR",1},{"test -e MISSING",1},
  {"test -unsupported FILE",2},{"test a -a b",2},{"test a b c d",2},
  {"[ ]",1},{"[ a = a ]",0},{"[ a != a ]",1},{"[ a = a",2},{"[ 'unterminated ]",2}
 };unsigned i;
 for(i=0;i<sizeof cases/sizeof cases[0];++i){char *v[]={"SHELL.X","-c",(char *)cases[i].line,0};reset();assert(shell_main(3,v)==cases[i].status&&exec_calls==0);}
 }
 {char *v[]={"SHELL.X","DEMO.SH","yes",0};
 reset();lookup_status=-2;profile_data="if test \"$1\" = yes\nthen\necho yes\nelse\necho no\nfi\n";
 assert(shell_main(3,v)==0&&!strcmp(output,"yes\r\n")&&exec_calls==0);
 reset();lookup_status=-2;profile_data="if [ \"$1\" != yes ]\nthen\necho no\nelse\necho yes\nfi\n";
 assert(shell_main(3,v)==0&&!strcmp(output,"yes\r\n")&&exec_calls==0);
 reset();lookup_status=-2;profile_data="if missing-condition\nthen\necho wrong\nelse\necho fallback\nfi\n";
 assert(shell_main(3,v)==0&&strstr(output,"lookup error")&&strstr(output,"fallback")&&!strstr(output,"wrong"));
 }
 {char *v[]={"SHELL.X","-c","ls BIN",0};reset();lookup_status=-2;
 assert(shell_main(3,v)==127&&strstr(output,"lookup error")&&!strstr(output,"[-lF]"));
 reset();child_status=127;assert(shell_main(3,v)==127&&!strstr(output,"external LS.X on PATH"));}
 {char *all[]={"SHELL.X","-c","set",0};char *query[]={"SHELL.X","-c","set path",0};
 char *prefix[]={"SHELL.X","-c","set pat",0};char *upper[]={"SHELL.X","-c","set PATH",0};
 char *invalid[]={"SHELL.X","-c","set two names",0};char *badname[]={"SHELL.X","-c","set 1FLAG",0};
 char *badassign[]={"SHELL.X","-c","set 1FLAG=value",0};char *help[]={"SHELL.X","-c","help",0};
 reset();memcpy(snapshot,parent_env,sizeof snapshot);assert(shell_main(3,all)==0);
 assert(!strcmp(output,"path=B:\\BIN\r\ntemp=B:\\TMP\r\nMAKE_SHELL=A:\\SHELL.X\r\n")&&exec_calls==0&&!set_count&&!path_count&&!memcmp(snapshot,parent_env,sizeof snapshot));
 reset();memcpy(snapshot,parent_env,sizeof snapshot);assert(shell_main(3,query)==0&&!strcmp(output,"path=B:\\BIN\r\n")&&!memcmp(snapshot,parent_env,sizeof snapshot));
 reset();assert(shell_main(3,prefix)==1&&!strcmp(output,"set: pat is not set\r\n")&&exec_calls==0);
 reset();assert(shell_main(3,upper)==1&&!strcmp(output,"set: PATH is not set\r\n"));
 reset();assert(shell_main(3,invalid)==2&&strstr(output,"Usage: set")&&!set_count&&!path_count);
 reset();assert(shell_main(3,badname)==2&&!set_count&&!path_count);
 reset();assert(shell_main(3,badassign)==2&&!set_count&&!path_count);
 reset();assert(shell_main(3,help)==0&&strstr(output,": (scripts only)")&&strstr(output,"export (scripts only)")&&strstr(output,"set [name[=value]]"));
 reset();memset(parent_env+4,0,sizeof parent_env-4);assert(shell_main(3,all)==0&&!strcmp(output,"path=A:\\BIN\r\n"));
 reset();memset(parent_env+4,0,sizeof parent_env-4);memcpy(parent_env+4,"LONG=",5);memset(parent_env+9,'v',4000);assert(shell_main(3,all)==0&&strlen(output)>4007&&output[4005]=='\r'&&strstr(output,"path=A:\\BIN\r\n"));
 reset();fsh_env_copy(environment,parent_env);memcpy(snapshot,environment,sizeof snapshot);assert(set_inspect("temp")==0&&!strcmp(output,"temp=B:\\TMP\r\n")&&!memcmp(snapshot,environment,sizeof snapshot));
 output[0]=0;memset(environment+4,'x',sizeof environment-4);assert(set_inspect("")==1&&!strcmp(output,"SHELL: invalid environment\r\n"));
 output[0]=0;fsh_env_empty(environment);environment[2]=32;assert(set_inspect("")==1&&!strcmp(output,"SHELL: invalid environment\r\n"));
 }
 {const char *commands[]={"ls","ls BIN","ls -lF BIN","cat BIN/FILE.TXT","vim HELLO.TXT"};
  for(unsigned i=0;i<sizeof commands/sizeof commands[0];++i){
   char *args[]={"SHELL.X","-c",(char *)commands[i],0};
   reset();assert(shell_main(3,args)==42&&exec_calls==2&&!strcmp(lookedup,commands[i])&&dups==5&&restored==5);
  }
  reset();interactive_first="ls BIN";child_status=0;
  assert(shell_main(1,one)==0&&exec_calls==2&&!strcmp(lookedup,"ls BIN"));
  {char *args[]={"SHELL.X","DEMO.SH",0};
   reset();profile_data="ls -lF BIN\n";child_status=0;
   assert(shell_main(2,args)==0&&exec_calls==2&&!strcmp(lookedup,"ls \"-lF\" \"BIN\""));
  }
 }
 puts("PASS external ls/cat/vim routing in interactive, -c and script modes");
 puts("PASS actual SHELL0.3 command/status/exactquote/ENV/stdIO/profile paths");return 0;
}
