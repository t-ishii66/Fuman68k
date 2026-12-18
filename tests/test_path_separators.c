/* SPDX-License-Identifier: MIT
 * Own synthetic filesystem and command inputs; no host path translation. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/path_state.h"
#include "../src/exec_path.h"
struct file_ctty_state *file_ctty_active; /* Standalone default descriptor policy. */
static unsigned char disk[1232][1024],root[6144],fat[2048],scratch[1024];
static struct file_volume volume;
static int read_block(unsigned long l,unsigned long n,unsigned char *p)
{assert(l<1232&&n==1);memcpy(p,disk[l],1024);return 0;}
static void word(unsigned char *p,unsigned n){p[0]=(unsigned char)n;p[1]=(unsigned char)(n>>8);}
static void entry(unsigned char *p,const char *name,unsigned attributes,unsigned cluster)
{memset(p,0,32);assert(file_name83(name,p));p[11]=(unsigned char)attributes;word(p+26,cluster);}
static void setup(void)
{
 unsigned char *boot=disk[0];memset(disk,0,sizeof disk);
 word(boot+11,1024);boot[13]=1;word(boot+14,25);boot[16]=2;word(boot+17,192);word(boot+19,1232);boot[21]=0xfe;word(boot+22,2);word(boot+24,8);word(boot+26,2);
 memset(fat,0,sizeof fat);fat[0]=0xfe;fat[1]=fat[2]=255;fat[3]=255;fat[4]=15;
 memcpy(disk[25],fat,2048);memcpy(disk[27],fat,2048);
 entry(disk[29],"NEST",16,2);entry(disk[29]+32,"ROOT.TXT",32,0);
 entry(disk[35],"DATA.TXT",32,0);
 assert(!file_mount(&volume,boot,root,fat,scratch,read_block));
}
static void normalize(const char *cwd,const char *input,unsigned drive,int mode,int status,const char *expected)
{
 struct {unsigned char before;char text[PATH_INPUT_BYTES];unsigned char after;} out;
 char saved[PATH_INPUT_BYTES];size_t n=strlen(input);assert(n<sizeof saved);memcpy(saved,input,n+1);
 memset(&out,0xa5,sizeof out);assert(path_normalize(cwd,input,drive,out.text,mode)==status);
 assert(out.before==0xa5&&out.after==0xa5&&!memcmp(saved,input,n+1));
 if(!status)assert(!strcmp(out.text,expected));
}
static const char *const *programs;
static unsigned attempts;
static int exists(void *context,const char *name)
{
 unsigned i;(void)context;++attempts;
 for(i=0;programs[i];++i)if(!strcmp(programs[i],name))return 1;
 return 0;
}
static void command(const char *input,const char *path,const char *const *names,int result,const char *name,const char *args)
{
 unsigned char env[128]={0},before[128],cmd[512];char text[512];size_t n=strlen(path);
 env[3]=128;assert(n<120);memcpy(env+4,path,n+1);memcpy(before,env,sizeof env);
 memset(text,0xa5,sizeof text);strcpy(text,input);memset(cmd,0xa5,sizeof cmd);programs=names;attempts=0;
 assert(exec_path_split(text,cmd,env,exists,0)==result);assert(!memcmp(env,before,sizeof env));
 assert((unsigned char)text[511]==0xa5&&cmd[511]==0xa5);
 if(!result){assert(!strcmp(text,name)&&cmd[0]==strlen(args)&&!strcmp((char *)cmd+1,args));}
}
int main(void)
{
 static const char *const normal[]={"A:\\BIN\\APP.X","BIN\\APP.X","\\BIN\\APP.X","A:\\BIN\\APP.r",0};
 static const char *const attached[]={"A:\\APP.X","APP.r",0};
 static const char *const trap[]={"BIN.r","BIN.x",0};
 char cwd[64]="NEST",physical[64]="NEST",output[64];struct file_handle handles[FILE_DESCRIPTOR_COUNT];int handle;
 setup();
 normalize("","A:/NEST/DATA.TXT",0,0,0,"NEST\\DATA.TXT");
 normalize("","A:\\NEST/DATA.TXT",0,0,0,"NEST\\DATA.TXT");
 normalize("NEST","../ROOT.TXT",0,0,0,"ROOT.TXT");
 normalize("","/NEST/./CHILD/../DATA.TXT",0,0,0,"NEST\\DATA.TXT");
 normalize("NEST","/",0,1,0,"");normalize("NEST","A:/",0,1,0,"");
 normalize("","B:/NEST",0,1,-15,"");normalize("","1:/NEST",0,0,-15,"");
 normalize("","//NEST",0,0,-3,"");normalize("","/\\NEST",0,1,-3,"");normalize("","\\/NEST",0,1,-3,"");
 normalize("","NEST//FILE",0,0,-13,"");normalize("","NEST/",0,0,-13,"");normalize("","NEST/",0,1,0,"NEST");
 normalize("","../ROOT.TXT",0,0,-13,"");normalize("","NEST/X:TXT",0,0,-13,"");
 normalize("","\201\\DIR/FILE.X",0,0,0,"\201\\DIR\\FILE.X");
 normalize("","AB\201/CD/FILE.X",0,0,0,"AB\201/CD\\FILE.X");
 {const char *leaf;char boundary[256];memset(boundary,'A',sizeof boundary);boundary[255]=(char)0x81;assert(file_path_leaf(boundary,0,&leaf)==-3);
 assert(!file_path_leaf("A:/NEST/DATA.TXT",0,&leaf)&&!strcmp(leaf,"NEST/DATA.TXT"));}
 assert(human_name_component_bytes("\201\\DIR/FILE.X",23)==5);
 assert(!strcmp(human_path_leaf("A:/\201\\DIR/FILE.X"),"FILE.X"));
 assert(path_prefix_bytes("NEST","NEST/CHILD")==4&&path_prefix_bytes("NEST/CHILD","NEST\\CHILD\\FILE")==10);
 assert(!path_prefix_bytes("NEST","NESTED/CHILD"));
 assert(!path_change(&volume,cwd,"A:/NEST",0)&&!strcmp(cwd,"NEST"));
 assert(!path_change_pair(&volume,cwd,physical,"/",0)&&!cwd[0]&&!physical[0]);
 assert(path_change_pair(&volume,cwd,physical,"//NEST",0)==-3&&!cwd[0]&&!physical[0]);
 assert(!path_current("NEST",1,0,output)&&!strcmp(output,"NEST"));assert(path_current("NEST",2,0,output)==-15);
 assert(!path_rename_current("NEST\\SUB","NEST","OTHER",output)&&!strcmp(output,"OTHER\\SUB"));
 file_reset(handles);handle=file_open(&volume,handles,"NEST/DATA.TXT",0);assert(handle>=5);assert(!file_close(handles,(unsigned)handle));
 command("A:/BIN/APP.X /flag", "",normal,0,"A:\\BIN\\APP.X","/flag");
 command("A:/BIN/APP arg", "",normal,0,"A:\\BIN\\APP.r","arg");
 command("BIN/APP.X /flag", "",normal,0,"BIN\\APP.X","/flag");
 command("/BIN/APP.X", "",normal,0,"\\BIN\\APP.X","");
 command("APP.X argument", "path=A:/BIN/",normal,0,"A:\\BIN\\APP.X","argument");
 command("A:\\APP.X/flag", "",attached,0,"A:\\APP.X","/flag");
 command("APP/flag", "",attached,0,"APP.r","/flag");
 command("BIN/MISSING.X", "",trap,-2,"","");assert(attempts==1);
 {static const char *const sjis[]={"A:\\\201\\DIR\\APP.X",0};command("A:/\201\\DIR/APP.X","",sjis,0,"A:\\\201\\DIR\\APP.X","");}
 puts("PASS slash/backslash paths, canonical output, root/drive/trailing errors, SJIS, file lookup and bounded EXEC disambiguation");return 0;
}
