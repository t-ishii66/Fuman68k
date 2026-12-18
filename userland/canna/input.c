/* Original Fuman68k Japanese conversion command and service entry, MIT. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CANNA_NEW_WCHAR_AWARE
#define CANNA_WCHAR16
#include <canna/RK.h>
#include "files.h"
#include "text.h"
#include "service.h"
#define RESULT_MAX 1024
#define LINE_MAXIMUM 768
static uint16_t result[RESULT_MAX];
static unsigned char encoded[RESULT_MAX*2+1];
static int line_read(char *out,size_t size)
{
    size_t n;
    if(!fgets(out,(int)size,stdin))return ferror(stdin)?-2:0;
    n=strlen(out);
    if(n&&out[n-1]=='\n')out[--n]=0;
    else if(!feof(stdin)){
        int c;while((c=getchar())!=EOF&&c!='\n'){}
        fputs("CANNA: input line too long\n",stderr);return -1;
    }
    if(n&&out[n-1]=='\r')out[--n]=0;
    return 1;
}
static int show_candidate(int context,int index)
{
    uint16_t text[RESULT_MAX];int n,bytes;RkStat stat;
    if(RkwXfer(context,index)!=index||RkwGetStat(context,&stat)<0||stat.candnum!=index||stat.klen<0||stat.klen>=RESULT_MAX)return -1;
    n=RkwGetKanji(context,text,RESULT_MAX);
    if(n<0||n!=stat.klen||n>=RESULT_MAX)return -1;
    bytes=fcan_sjis(text,(size_t)n,encoded,sizeof encoded);
    if(bytes<0)return -1;
    fprintf(stderr,"%d: ",index+1);
    if(fwrite(encoded,1,(size_t)bytes,stderr)!=(size_t)bytes)return -1;
    fputc('\n',stderr);return 0;
}
/* -1 error, -2 user cancellation, otherwise absolute candidate index. */
static int choose(int context,int clause,int clauses,int count)
{
    int page=0;char line[40];
    for(;;){
        fprintf(stderr,"Clause %d/%d, candidates %d-%d/%d\n",clause+1,clauses,
                page+1,page+8<count?page+8:count,count);
        for(int i=page;i<count&&i<page+8;i++)if(show_candidate(context,i))return -1;
        fputs("Number, Enter=first on page, n/p=page, q=cancel: ",stderr);fflush(stderr);
        int ready=line_read(line,sizeof line);
        if(!ready)return -2;
        if(ready==-2)return -1;
        if(ready<0)continue;
        if(!line[0])return page;
        if(!strcmp(line,"q"))return -2;
        if(!strcmp(line,"n")){if(page+8<count)page+=8;continue;}
        if(!strcmp(line,"p")){if(page>=8)page-=8;continue;}
        char *end;errno=0;long number=strtol(line,&end,10);
        if(!errno&&end!=line&&!*end&&number>=1&&number<=count)return (int)number-1;
        fputs("CANNA: invalid candidate number\n",stderr);
    }
}
/* Conversion is collected before writing output, so cancelling discards a line. */
static int convert(int context,const char *latin,int interactive)
{
    uint16_t reading[FCAN_READING_MAX];int length,clauses,code=0;size_t used=0;
    length=fcan_romaji(latin,reading,FCAN_READING_MAX);
    if(length<=0){fputs("CANNA: unsupported or oversized romaji input\n",stderr);return 3;}
    clauses=RkwBgnBun(context,reading,length,RK_XFER);
    if(clauses<=0||clauses>length){fputs("CANNA: conversion failed\n",stderr);return 1;}
    for(int i=0;i<clauses;i++){
        RkStat stat;int selection=0,n;
        if(RkwGoTo(context,i)!=i||RkwGetStat(context,&stat)<0||stat.bunnum!=i||
           stat.maxcand<1||stat.maxcand>4096){code=1;break;}
        if(interactive)selection=choose(context,i,clauses,stat.maxcand);
        if(selection<0){code=selection==-2?5:1;break;}
        if(RkwXfer(context,selection)!=selection||RkwGetStat(context,&stat)<0||stat.candnum!=selection||stat.klen<0||
           (size_t)stat.klen>=RESULT_MAX-used){code=1;break;}
        n=RkwGetKanji(context,result+used,(int)(RESULT_MAX-used));
        if(n<0||n!=stat.klen||(size_t)n>=RESULT_MAX-used){code=1;break;}
        used+=(size_t)n;
    }
    if(RkwEndBun(context,0)<0&&!code)code=1; /* No learning updates. */
    if(code)return code;
    code=fcan_sjis(result,used,encoded,sizeof encoded);
    if(code<0){fputs("CANNA: candidate cannot be represented in Shift-JIS\n",stderr);return 3;}
    return 0;
}
static void help(void)
{
    puts("CANNA [-d dictionary-home] [-o new-file] [romaji]");
    puts("With romaji: output the first candidate for each clause as Shift-JIS.");
    puts("Without romaji: interactive candidate selection; :q ends input.");
    puts("Dictionary home: CANNA_HOME or B:\\SHARE\\IME; -d overrides it.");
    puts("Output files must not exist.");
    puts("CANNA --install | --status | --remove: console FEP (CONFIG.SYS PROCESS required).");
    puts("FEP: Ctrl+Space, HELP or Ctrl+backslash on/off, Space candidates, Enter confirm, Esc cancel.");
    puts("No learning updates.");
}
int main(int argc,char **argv)
{
    int service_status=fcan_service_command(argc,argv);
    if(service_status>=0)return service_status;
    char *home=fcan_dictionary_home();const char *output=NULL,*latin=NULL;
    char line[LINE_MAXIMUM];FILE *destination=NULL;int context,status=0,interactive;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--help")||!strcmp(argv[i],"-h")){help();return 0;}
        if((!strcmp(argv[i],"-d")||!strcmp(argv[i],"-o"))&&i+1<argc){
            if(argv[i][1]=='d')home=argv[++i];else output=argv[++i];
        }else if(argv[i][0]=='-'||latin){help();return 2;}
        else latin=argv[i];
    }
    interactive=latin==NULL;
    context=RkwInitialize(home);
    if(context<0){fputs("CANNA: cannot open dictionary home\n",stderr);return 1;}
    if(RkwSetDicPath(context,"canna")<0||RkwMountDic(context,"iroha",0)<0||RkwMountDic(context,"fuzokugo",0)<0){
        fputs("CANNA: cannot mount iroha dictionary\n",stderr);RkwFinalize();return 1;
    }
    do{
        if(interactive){
            fputs("romaji (:q to quit)> ",stderr);fflush(stderr);
            int ready=line_read(line,sizeof line);
            if(!ready)break;
            if(ready==-2){fputs("CANNA: input read failed\n",stderr);status=4;break;}
            if(ready<0)continue;
            if(!strcmp(line,":q"))break;
            if(!line[0])continue;
            latin=line;
        }
        status=convert(context,latin,interactive);
        if(status){
            if(status==5){status=0;continue;}
            if(interactive&&status==3){status=0;continue;}
            break;
        }
        if(!destination){
            if(output){
                int flags=O_WRONLY|O_CREAT|O_EXCL;
#ifdef O_BINARY
                flags|=O_BINARY;
#endif
                int fd=fcan_open(output,flags,0666);
                if(fd<0){fputs("CANNA: cannot create output (it must not exist)\n",stderr);status=4;break;}
                destination=fdopen(fd,"wb");
                if(!destination){close(fd);status=4;break;}
            }else destination=stdout;
        }
        size_t size=strlen((char *)encoded);
        if(fwrite(encoded,1,size,destination)!=size||fwrite("\r\n",1,2,destination)!=2||fflush(destination)){
            fputs("CANNA: output write failed\n",stderr);status=4;break;
        }
    }while(interactive);
    if(destination&&destination!=stdout&&fclose(destination)){fputs("CANNA: output close failed\n",stderr);status=4;}
    RkwFinalize();return status;
}
