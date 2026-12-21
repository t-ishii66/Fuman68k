/* SPDX-License-Identifier: MIT. Original bounded file-management commands. */
#include "common.h"
#include <string.h>
#if !defined(FBT_TEST) && !defined(FBT_LIBRARY)
unsigned int _stack_size=8192;
unsigned int _heap_size=8192;
#endif
static int operation(const char *command,const char *path)
{
 if(!strcmp(command,"rm"))return _dos_delete(path);
 if(!strcmp(command,"mkdir"))return _dos_mkdir(path);
 return _dos_rmdir(path);
}
static int copy_file(const char *source,const char *destination)
{
 char data[4096];int in,out,status=0;
 in=_dos_open(source,0);
 if(in<0){fbt_error("cp",source,"cannot open",in);return 1;}
 out=_dos_newfile(destination,0x20);
 if(out<0){fbt_error("cp",destination,"cannot create; existing files are preserved",out);(void)_dos_close(in);return 1;}
 for(;;){
  int n=_dos_read(in,data,sizeof data),at=0;
  if(n<0||(unsigned)n>sizeof data){fbt_error("cp",source,"read failed",n);status=1;break;}
  if(!n)break;
  while(at<n){int wrote=_dos_write(out,data+at,n-at);
   if(wrote<=0||wrote>n-at){fbt_error("cp",destination,"write failed",wrote);status=1;break;}
   at+=wrote;
  }
  if(status)break;
 }
 if(_dos_close(in)<0){fbt_error("cp",source,"close failed",0);status=1;}
 if(_dos_close(out)<0){fbt_error("cp",destination,"close failed",0);status=1;}
 if(status&&_dos_delete(destination)<0)fbt_error("cp",destination,"cannot remove incomplete copy",0);
 return status;
}
int fbt_fileops(const char *command,int argc,char **argv)
{
 int first=1,status=0,two=!strcmp(command,"cp")||!strcmp(command,"mv");
 fbt_reset();
 if(argc>1&&!strcmp(argv[1],"--help")){
  fbt_text("Usage: ");fbt_text(command);
  fbt_text(two?" [--] SOURCE DESTINATION\r\nExisting destinations are never replaced. Use an explicit destination name.\r\n":" [--] PATH ...\r\nNo recursion or wildcard expansion.\r\n");
  if(!strcmp(command,"mv"))fbt_text("Rename on the same drive only.\r\n");
  return fbt_flush()<0?1:0;
 }
 if(argc>first&&!strcmp(argv[first],"--"))++first;
 if((two&&argc-first!=2)||(!two&&argc==first)){
  fbt_error(command,0,two?"expected SOURCE DESTINATION; see --help":"expected PATH; see --help",0);return 2;
 }
 for(int i=first;i<argc;++i)if(argv[i][0]=='-'&&first==1){fbt_error(command,argv[i],"unsupported option; use -- before such paths",0);return 2;}
 if(two){
  const char *source=argv[first],*destination=argv[first+1];
  int attr=_dos_chmod(destination,-1);
  if(attr>=0){fbt_error(command,destination,"destination already exists",0);return 1;}
  if(attr!=-2){fbt_error(command,destination,"cannot check destination",attr);return 1;}
  if(!strcmp(command,"cp")){
   attr=_dos_chmod(source,-1);
   if(attr<0||(attr&0x18)){fbt_error(command,source,"expected a regular file",attr);return 1;}
   return copy_file(source,destination);
  }
  int result=_dos_rename(source,destination);
  if(result<0){fbt_error(command,source,"rename failed (cross-drive moves are unsupported)",result);return 1;}
  return 0;
 }
 for(int i=first;i<argc;++i){int result=operation(command,argv[i]);
  if(result<0){fbt_error(command,argv[i],"operation failed",result);status=1;}
 }
 return status;
}
#if !defined(FBT_TEST) && !defined(FBT_LIBRARY)
int main(int argc,char **argv){return fbt_fileops(FBT_COMMAND,argc,argv);}
#endif
