/* Independent selected EXEC2 command split and public path search. */
#ifndef FUMAN_EXEC_PATH_H
#define FUMAN_EXEC_PATH_H
#include "human_name.h"
#include "environment.h"
#define EXEC_PATH_NAME_BYTES 90U
#define EXEC_PATH_INPUT_BYTES 256U
typedef int (*exec_path_exists)(void *,const char *);
static int exec_path_try(const char *stem,int extension,char *output,
                         exec_path_exists exists,void *context)
{
    char candidate[EXEC_PATH_NAME_BYTES];
    static const char suffix[3]={'r','z','x'};
    unsigned n,i,k;
    for(n=0;n<EXEC_PATH_NAME_BYTES && stem[n];++n) candidate[n]=stem[n];
    if(n==EXEC_PATH_NAME_BYTES || (!extension && n+2>=EXEC_PATH_NAME_BYTES)) return 0;
    for(k=0;k<(extension ? 1U : 3U);++k) {
        if(!extension) {candidate[n]='.';candidate[n+1]=suffix[k];candidate[n+2]=0;}
        else candidate[n]=0;
        if(exists(context,candidate)) {
            for(i=0;candidate[i];++i) output[i]=candidate[i];
            output[i]=0;return 1;
        }
    }
    return 0;
}
/* A trail byte $5c belongs to a two-byte filename, not a path separator. */
static int exec_path_tail_separator(const unsigned char *value,unsigned length)
{
    unsigned i;int separator=0;
    for(i=0;i<length;++i) {
        if(human_name_lead(value[i])) {
            if(i+1>=length || !human_name_tail(value[i+1],0)) return -1;
            ++i;separator=0;
        } else separator=human_path_separator(value[i]) || value[i]==':';
    }
    return separator;
}
/* Preserve legacy attached DOS /options after an executable leaf. Fuman's
 * unambiguous slash paths are drive/root forms or names whose following path
 * contains an explicit .X/.R/.Z leaf. Never retry a missing path as another
 * program plus arguments. Extensionless relative paths can use backslashes. */
static int exec_path_executable_leaf(const char *text,unsigned n)
{
 unsigned char c;if(n<3||text[n-2]!='.')return 0;
 c=(unsigned char)text[n-1];if(c>='A'&&c<='Z')c+=32;
 return c=='x'||c=='r'||c=='z';
}
static int exec_path_slash_suffix(const char *text,unsigned at)
{
 unsigned start=at+1,i=start;
 for(;i<EXEC_PATH_INPUT_BYTES;++i){
  unsigned char c=(unsigned char)text[i];
  if(!c||c==' '||c=='\t'||human_path_separator(c)){
   if(exec_path_executable_leaf(text+start,i-start))return 1;
   if(!c||c==' '||c=='\t')return 0;
   start=i+1;
  }else if(human_name_lead(c)){
   if(i+1>=EXEC_PATH_INPUT_BYTES||!text[i+1])return 0;
   ++i;
  }
 }
 return 0;
}
static int exec_path_split(char *filename,unsigned char *command,
    const unsigned char *environment,exec_path_exists exists,void *context)
{
    char token[EXEC_PATH_NAME_BYTES],joined[EXEC_PATH_NAME_BYTES];
    unsigned char path[256],logical[HUMAN_NAME_BYTES];
    unsigned at=0,n=0,leaf=0,i,args,length,output_length,start,end,used;
    int extension=0,qualified=0,separator,overlong,slash_root=0;
    if(!filename || !command || !exists) return -13;
    while(at<EXEC_PATH_INPUT_BYTES && (filename[at]==' ' || filename[at]=='\t')) ++at;
    while(at<EXEC_PATH_INPUT_BYTES) {
        unsigned char c=(unsigned char)filename[at];
        if(!c || c==' ' || c=='\t') break;
        if(c=='/'){
            if(exec_path_executable_leaf(token+leaf,n-leaf))break;
            if(!n || (n==2&&token[1]==':'))slash_root=1;
            if(!slash_root&&!exec_path_slash_suffix(filename,at))break;
            c='\\';
        }
        if(n+1>=EXEC_PATH_NAME_BYTES) return -2;
        token[n++]=(char)c;++at;
        if(c=='\\'||c==':')leaf=n;
        if(human_name_lead(c)) {
            if(at>=EXEC_PATH_INPUT_BYTES || n+1>=EXEC_PATH_NAME_BYTES ||
               !human_name_tail((unsigned char)filename[at],0)) return -2;
            token[n++]=filename[at++];
        }
    }
    if(at==EXEC_PATH_INPUT_BYTES || !n) return -2;
    token[n]=0;
    for(i=0;i<n;++i) {
        if(human_name_lead((unsigned char)token[i])) ++i;
        else if(token[i]=='\\' || token[i]==':') {leaf=i+1;extension=0;qualified=1;}
        else if(token[i]=='.') extension=1;
    }
    /* Public MODE2 keeps a slash at the start of arguments. Empty leaves
     * expose only the scratch prefix and NUL, without an argument count. */
    if(leaf==n) {
        for(i=0;i<=n;++i) command[i]=(unsigned char)token[i];
        return -2;
    }
    if(!human_name_encode(token+leaf,logical)) return -2;
    while(at<EXEC_PATH_INPUT_BYTES && (filename[at]==' ' || filename[at]=='\t')) ++at;
    args=at;
    for(length=0;at<EXEC_PATH_INPUT_BYTES && filename[at];++length,++at) {}
    overlong=at==EXEC_PATH_INPUT_BYTES;
    /* Long public calls expose a first-256-input-byte prefix followed by
     * the original leaf, without an added extension. Reconstruct only these
     * caller-owned bytes; never inspect an OS workspace. */
    output_length=length+(overlong ? n-leaf : 0);
    if(output_length>255) return -13;
    /* Public calls expose this scratch-name tail after argument replacement. */
    for(i=0;i<=n;++i) command[i]=(unsigned char)token[i];
    command[0]=(unsigned char)output_length;
    for(i=0;i<length;++i) command[i+1]=(unsigned char)filename[args+i];
    if(overlong) for(i=leaf;i<n;++i) command[1+length+i-leaf]=(unsigned char)token[i];
    /* The observed count255 result places NUL at +256. The full legacy
     * write span is257 bytes; all boundary fixtures own512 bytes. */
    command[output_length+1]=0;
    if(exec_path_try(token,extension,filename,exists,context)) return 0;
    if(qualified || !environment || environment_get("path",environment,path)) return -2;
    start=0;
    while(path[start]) {
        end=start;
        while(path[end] && path[end]!=';') {
            if(human_name_lead(path[end]) && path[end+1]) end+=2;
            else ++end;
        }
        used=end-start;
        if(used && used<EXEC_PATH_NAME_BYTES) {
            separator=exec_path_tail_separator(path+start,used);
            if(separator>=0 && used+(separator ? 0U : 1U)+n<EXEC_PATH_NAME_BYTES) {
                for(i=0;i<used;++i){
                    unsigned char c=path[start+i];joined[i]=(char)c;
                    if(human_name_lead(c)&&i+1<used){++i;joined[i]=(char)path[start+i];}
                    else if(c=='/')joined[i]='\\';
                }
                if(!separator) joined[used++]='\\';
                for(i=0;i<=n;++i) joined[used+i]=token[i];
                if(exec_path_try(joined,extension,filename,exists,context)) return 0;
            }
        }
        if(!path[end]) break;
        start=end+1;
    }
    return -2;
}
#endif
