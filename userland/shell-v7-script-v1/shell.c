/* Original standalone Human68k-ABI SHELL0.7.0. v6-echo-v1 remains unchanged. */
#ifdef FSH_HOST_TEST
#include "host_dos.h"
#else
#include <x68k/dos.h>
#endif
#include "parse.h"
#include "standard_io.h"
#include "environment_copy.h"
#include "invocation.h"
#include "ls_builtin.h"
#include "echo_builtin.h"
#include "script.h"
#include "test_builtin.h"
unsigned int _stack_size=8192;
unsigned int _heap_size=4096;
static struct dos_inpptr input;
static struct fsh_request request;
static char filename[FSH_BUFFER_BYTES],value[FSH_BUFFER_BYTES],directory[128];
static unsigned char command[FSH_BUFFER_BYTES],environment[FSH_ENV_BYTES] __attribute__((aligned(4)));
static void path_slashes(char *text)
{for(;*text;++text)if(*text=='/')*text='\\';}
static int set_environment(const char *name,const char *setting)
{
 unsigned i;const char key[]="path";
 for(i=0;i<4;++i){unsigned c=(unsigned char)name[i];
  if(c>='A'&&c<='Z')c+='a'-'A';
  if(c!=(unsigned)key[i])break;
 }
 if(i==4&&!name[4]){
  if(strlen(setting)>=sizeof value)return -13;
  strcpy(value,setting);path_slashes(value);setting=value;
 }
 return _dos_setenv(name,(const char *)environment,setting);
}
static void print_result(const char *label,int result)
{
 static const char digits[]="0123456789ABCDEF";char hex[9];
 unsigned v=(unsigned)result,i,n=result>=0&&v<=65535U?4U:8U;
 for(i=0;i<n;++i)hex[n-1-i]=digits[(v>>(i*4))&15U];
 hex[n]=0;_dos_print(label);_dos_print(hex);_dos_print("\r\n");
}
static int print_directory(void)
{
 int drive=_dos_curdrv(),status;char prefix[4];
 if(drive<0||drive>=26){print_result("SHELL: directory error ",drive);return 1;}
 status=_dos_curdir(0,directory);
 if(status<0){print_result("SHELL: directory error ",status);return 1;}
 prefix[0]=(char)('A'+drive);prefix[1]=':';prefix[2]='\\';prefix[3]=0;
 _dos_print(prefix);_dos_print(directory);_dos_print("\r\n");return 0;
}
static int path_command(const char *argument)
{
 int status;
 if(*argument)status=set_environment("path",argument);
 else {status=_dos_getenv("path",(const char *)environment,value);
  if(status>=0){_dos_print(value);_dos_print("\r\n");}
  else if(status==-1){_dos_print("path is not set\r\n");return 0;}}
 if(status<0){print_result("SHELL: path error ",status);return 1;}return 0;
}
/* Inspect only our copied environment. Validate the complete list before
 * emitting any entry, and never copy a potentially long inherited value. */
static int set_inspect(const char *name)
{
 unsigned size,end,start,next,length=(unsigned)strlen(name),i;
 if(length){
  if(!((name[0]>='A'&&name[0]<='Z')||(name[0]>='a'&&name[0]<='z')||name[0]=='_'))goto usage;
  for(i=1;i<length;++i)if(!((name[i]>='A'&&name[i]<='Z')||(name[i]>='a'&&name[i]<='z')||(name[i]>='0'&&name[i]<='9')||name[i]=='_'))goto usage;
 }
 size=((unsigned)environment[0]<<24)|((unsigned)environment[1]<<16)|((unsigned)environment[2]<<8)|environment[3];
 if(size<6||size>FSH_ENV_BYTES)goto invalid;
 for(end=4;end+1<size;++end)if(!environment[end]&&!environment[end+1])break;
 if(end+1>=size)goto invalid;
 for(start=4;start<end&&environment[start];start=next+1){
  for(next=start;next<end&&environment[next];++next){}
  if(!length||(next-start>length&&environment[start+length]=='='&&!memcmp(environment+start,name,length))){
   _dos_print((const char *)environment+start);_dos_print("\r\n");if(length)return 0;
  }
 }
 if(!length)return 0;
 _dos_print("set: ");_dos_print(name);_dos_print(" is not set\r\n");return 1;
usage:_dos_print("Usage: set [name[=value]]\r\n");return 2;
invalid:_dos_print("SHELL: invalid environment\r\n");return 1;
}
static int execute(const char *line,int quiet,int *fatal)
{
 unsigned i;int status,io_status;struct fsh_standard_io saved;
 for(i=0;i<FSH_BUFFER_BYTES;++i){filename[i]=0;command[i]=0;}
 for(i=0;line[i];++i)filename[i]=line[i];
 /* EXEC2 preserves Human68k's '/' option delimiter. Translate only the
  * executable pathname here; arguments such as sed expressions stay intact. */
 for(i=0;filename[i]==' '||filename[i]=='\t';++i){}
 for(;filename[i]&&filename[i]!=' '&&filename[i]!='\t';++i)
  if(filename[i]=='/')filename[i]='\\';
 status=_dos_exec2(2,filename,(const char *)command,(const char *)environment);
 if(status<0){
  const char *name=line;while(fsh_space((unsigned char)*name))++name;
  print_result("SHELL: lookup error ",status);
  if(fsh_word(name,(unsigned)strcspn(name," \t"),"ls"))
   _dos_print("ls: this form requires an external LS.X on PATH; builtin supports ls [-lF] in the current directory\r\n");
  return 127;
 }
 io_status=fsh_standard_save(&saved,_dos_dup,_dos_close);
 if(io_status<0){print_result("SHELL: save standard IO error ",io_status);*fatal=1;return 127;}
 status=_dos_exec2(0,filename,(const char *)command,(const char *)environment);
 io_status=fsh_standard_restore(&saved,_dos_dup2,_dos_close);
 if(io_status<0){print_result("SHELL: restore standard IO error ",io_status);*fatal=1;return 127;}
 if(status<0){print_result("SHELL: exec error ",status);return 126;}
 if((unsigned)status>65535U){print_result("SHELL: abnormal exit ",status);return 126;}
 if(!quiet && status)print_result("SHELL: status ",status);
 return status;
}
static int dispatch(const char *line,int command_mode,int *leave,int *fatal)
{
 int status;char *name,*setting;enum fsh_kind kind=fsh_parse(line,&request);
 switch(kind){
 case FSH_EMPTY:return 0;
 case FSH_EXIT:*leave=1;return 0;
 case FSH_HELP:_dos_print("help  exit  ls  pwd  test/[  export (scripts only)  : (scripts only)  SHELL script [args]  echo [-n] [words]  cd [path]  path [dirs]  set [name[=value]]  B:  program [args]\r\n");return 0;
 case FSH_DRIVE:status=_dos_chgdrv((int)request.drive);if(status<0){print_result("SHELL: drive error ",status);return 1;}return 0;
 case FSH_ECHO:return fsh_echo_run(request.text);
 case FSH_PWD:if(request.text[0]){_dos_print("Usage: pwd\r\n");return 2;}return print_directory();
 case FSH_CD:if(!request.text[0])return print_directory();for(name=request.text;*name;++name)if(*name=='/')*name='\\';status=_dos_chdir(request.text);if(status<0){print_result("SHELL: directory error ",status);return 1;}return 0;
 case FSH_PATH:return path_command(request.text);
 case FSH_SET:
  if(!strchr(request.text,'='))return set_inspect(request.text);
  if(fsh_assignment(request.text,&name,&setting)){_dos_print("Usage: set [name[=value]]\r\n");return 2;}
  status=set_environment(name,setting);if(status<0){print_result("SHELL: set error ",status);return 1;}return 0;
 case FSH_EXTERNAL:
  status=fsh_ls_options(request.text);
  if(status>=0)return fsh_list_directory_options(status);
  if(fsh_word(request.text,(unsigned)(strcspn(request.text," \t")),"test")||
     fsh_word(request.text,(unsigned)(strcspn(request.text," \t")),"[")){
   status=fsh_test_line(request.text);if(status==2)_dos_print("test: invalid or unsupported expression\r\n");return status;
  }
  /* In -c mode preserve argv[2] byte-for-byte, including quotes and spacing. */
  return execute(command_mode?line:request.text,command_mode,fatal);
 default:_dos_print("Invalid command\r\n");return 2;
 }
}
static struct ss_engine script_engine;
static char script_data[16385],script_command[FSH_LINE_BYTES+1],script_env[FSH_ENV_BYTES];
static const char *script_get(const char *name,void *ctx)
{(void)ctx;return _dos_getenv(name,(const char *)environment,script_env)<0?"":script_env;}
static int script_set(const char *name,const char *setting,void *ctx)
{(void)ctx;return set_environment(name,setting);}
static int script_assignment(char *word)
{
 char *p=word;unsigned n=0;int result;while(p[n]&&p[n]!='='){if(!ss_ident(p[n],n==0))return -1;++n;}
 if(!n||p[n]!='=')return -1;
 p[n]=0;result=script_set(p,p+n+1,0);p[n]='=';return result<0?-1:0;
}
static int script_command_run(struct ss_words *w,void *ctx)
{
 unsigned used=0,i,j;int leave=0,fatal=0,status,plain;const char *name=w->s[0];(void)ctx;
 if(!strcmp(name,"exit")||!strcmp(name,"!"))return -1;
 if(!strcmp(name,":"))return w->n==1?0:-1;
 if(strchr(name,'='))return w->n==1?script_assignment(w->s[0]):-1;
 if(!strcmp(name,"export")){
  if(w->n!=2)return -1;
  if(strchr(w->s[1],'='))return script_assignment(w->s[1]);
  for(i=0;w->s[1][i];++i)if(!ss_ident(w->s[1][i],i==0))return -1;
  return i?0:-1; /* Environment assignments are always inherited. */
 }
 if(!strcmp(name,"test")||!strcmp(name,"[")){
  status=fsh_test_words(w);if(status==2)_dos_print("test: invalid or unsupported expression\r\n");return status;
 }
 plain=!strcmp(name,"cd")||!strcmp(name,"path")||!strcmp(name,"set");
 if(plain&&w->n>2)return -1;
 for(i=0;i<(unsigned)w->n;++i){
  int quoted=i&&!plain;
  if(i){if(used>=FSH_LINE_BYTES)return -1;script_command[used++]=' ';}
  if(quoted){if(used>=FSH_LINE_BYTES)return -1;script_command[used++]='"';}
  for(j=0;w->s[i][j];++j){char c=w->s[i][j];
   if((!i&&(c==' '||c=='\t'||c=='"'))||(c=='"'&&strcmp(name,"echo")))return -1;
   if(quoted&&!strcmp(name,"echo")&&(c=='"'||c=='\\')){if(used>=FSH_LINE_BYTES)return -1;script_command[used++]='\\';}
   if(used>=FSH_LINE_BYTES)return -1;
   script_command[used++]=c;
  }
  if(quoted){if(used>=FSH_LINE_BYTES)return -1;script_command[used++]='"';}
 }
 script_command[used]=0;status=dispatch(script_command,1,&leave,&fatal);return fatal?-1:status;
}
static int load_script(int argc,char **argv,int missing_ok)
{
 int fd,got,result=0;unsigned used=0,i;char beyond,line[12];struct ss_engine *e=&script_engine;
 if(strlen(argv[0])>=sizeof filename){_dos_print("SHELL: script path too long\r\n");return 127;}
 strcpy(filename,argv[0]);path_slashes(filename);
 fd=_dos_open(filename,0);if(fd==-2&&missing_ok)return 0;if(fd<0){print_result("SHELL: script open error ",fd);return 127;}
 while(used<16384){got=_dos_read(fd,script_data+used,(int)(16384-used));if(got<0){result=127;break;}if(!got)break;used+=(unsigned)got;}
 if(!result&&used==16384){got=_dos_read(fd,&beyond,1);if(got!=0)result=127;}
 if(_dos_close(fd)<0)result=127;
 for(i=0;i<used;++i)if(!script_data[i])result=127;
 if(result){_dos_print("SHELL: script read/size/NUL error\r\n");return result;}
 script_data[used]=0;memset(e,0,sizeof *e);e->argc=argc;e->argv=argv;e->get=script_get;e->set=script_set;e->run=script_command_run;
 if(ss_parse(e,script_data)){result=2;_dos_print("SHELL: script syntax/unsupported at line ");}
 else {result=ss_run(e);if(result>=0)return result;result=2;_dos_print("SHELL: script expansion/limit/fatal at line ");}
 ss_number(e->error_line,line);_dos_print(line);_dos_print("\r\n");return result;
}
int main(int argc,char **argv)
{
 struct dos_psp *psp;const char *single;int status,mode,leave=0,fatal=0;
 mode=fsh_invocation(argc,argv,&single);
 if(argc>=2&&argv&&argv[1]&&argv[1][0]!='-'&&strcmp(argv[1],"/c")&&strcmp(argv[1],"/C"))mode=2;
 if(mode<0){_dos_print("Usage: SHELL [-c|/c command] | SHELL script [args]\r\n");return 2;}
 psp=_dos_getpdb();if(!psp){_dos_print("SHELL: process unavailable\r\n");return 127;}
 if(fsh_env_copy(environment,(const unsigned char *)psp->env)<0){_dos_print("SHELL: invalid/oversized environment\r\n");return 127;}
 psp->env=(char *)environment;
 if(mode==2)return load_script(argc-1,argv+1,0);
 if(mode)return dispatch(single,1,&leave,&fatal);
 _dos_print("Fuman68k shell 0.7.0\r\n");
 {char *startup[]={"A:\\AUTOEXEC.SH",0};
  status=load_script(1,startup,1);
  if(status)print_result("SHELL: AUTOEXEC.SH status ",status);
 }
 for(;;){
  _dos_print("fuman$ ");input.max=FSH_LINE_BYTES;input.length=0;status=_dos_gets(&input);
  if(status<0){print_result("SHELL: input error ",status);return 127;}
  input.buffer[input.length]=0;_dos_print("\r\n");(void)dispatch(input.buffer,0,&leave,&fatal);
  if(fatal)return 127;
  if(leave)return 0;
 }
}
