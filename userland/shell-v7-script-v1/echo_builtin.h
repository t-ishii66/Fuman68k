/* Own echo-only quoting/globbing. External command tails are never expanded. */
#ifndef FSH_ECHO_BUILTIN_H
#define FSH_ECHO_BUILTIN_H
#include <string.h>
#define FSH_ECHO_OUTPUT 4096U
#define FSH_ECHO_MATCHES 128U
#define FSH_ECHO_NAME 23U
static struct {
 char output[FSH_ECHO_OUTPUT],word[256],query[260];
 unsigned char active[256];
 char names[FSH_ECHO_MATCHES][FSH_ECHO_NAME];
} fsh_echo_scratch;
static inline int fsh_echo_lead(unsigned char c)
{return (c>=0x81&&c<=0x9f)||(c>=0xe0&&c<=0xfc);}
static inline int fsh_echo_trail(unsigned char c)
{return (c>=0x40&&c<=0x7e)||(c>=0x80&&c<=0xfc);}
static inline unsigned fsh_echo_next(const char *s,unsigned n)
{return n+((fsh_echo_lead((unsigned char)s[n])&&s[n+1])?2U:1U);}
static inline unsigned char fsh_echo_fold(unsigned char c)
{return c>='a'&&c<='z'?(unsigned char)(c-'a'+'A'):c;}
/* 0=end, 1=word, -1=syntax/size error; mask records only unquoted * and ?. */
static inline int fsh_echo_word(const char **input)
{
 const char *p=*input;unsigned n=0,quote=0;int started=0;
 while(*p==' '||*p=='\t')++p;
 if(!*p){*input=p;return 0;}
 while(*p){
  unsigned char c=(unsigned char)*p;unsigned protected_char=quote!=0;
  if(!quote&&(c==' '||c=='\t'))break;
  started=1;
  if(c=='\''&&quote!=2){quote=quote==1?0:1;++p;continue;}
  if(c=='"'&&quote!=1){quote=quote==2?0:2;++p;continue;}
  if(c=='\\'&&quote!=1){
   if(!p[1])return -1;
   if(!quote||p[1]=='"'||p[1]=='\\'){++p;c=(unsigned char)*p;protected_char=1;}
  }
  if(n>=255)return -1;
  fsh_echo_scratch.word[n]=(char)c;
  fsh_echo_scratch.active[n]=(unsigned char)(!protected_char&&(c=='*'||c=='?'));
  ++n;++p;
  if(fsh_echo_lead(c)){
   if(!fsh_echo_trail((unsigned char)*p)||n>=255)return -1;
   fsh_echo_scratch.word[n]=*p++;fsh_echo_scratch.active[n++]=0;
  }
 }
 if(quote)return -1;
 fsh_echo_scratch.word[n]=0;fsh_echo_scratch.active[n]=0;*input=p;
 return started?1:0;
}
static inline int fsh_echo_match(const char *pattern,const unsigned char *active,const char *name)
{
 unsigned p=0,n=0,retry=0;int star=-1;
 while(name[n]){
  if(pattern[p]&&active[p]&&pattern[p]=='*'){star=(int)p++;retry=n;continue;}
  if(pattern[p]&&active[p]&&pattern[p]=='?'){++p;n=fsh_echo_next(name,n);continue;}
  if(pattern[p]&&fsh_echo_fold((unsigned char)pattern[p])==fsh_echo_fold((unsigned char)name[n])){
   if(fsh_echo_lead((unsigned char)pattern[p])){
    if(name[n+1]&&pattern[p+1]==name[n+1]){p+=2;n+=2;continue;}
   }else{++p;++n;continue;}
  }
  if(star<0)return 0;
  p=(unsigned)star+1;retry=fsh_echo_next(name,retry);n=retry;
 }
 while(pattern[p]&&active[p]&&pattern[p]=='*')++p;
 return !pattern[p];
}
static inline int fsh_echo_append(unsigned *used,const char *p,unsigned bytes)
{
 unsigned i;if(bytes>=FSH_ECHO_OUTPUT-*used)return -1;
 for(i=0;i<bytes;++i)fsh_echo_scratch.output[(*used)++]=p[i];
 fsh_echo_scratch.output[*used]=0;return 0;
}
static inline int fsh_echo_argument(unsigned *used,unsigned *arguments,const char *prefix,unsigned pn,const char *word)
{
 if((*arguments)++&&fsh_echo_append(used," ",1))return -1;
 if(fsh_echo_append(used,prefix,pn)||fsh_echo_append(used,word,(unsigned)strlen(word)))return -1;
 return 0;
}
/* -1=bounded output/search overflow, -2=DOS error, -3=invalid returned name,
 * -4=directory-component wildcard. No data is printed until the entire echo fits. */
static inline int fsh_echo_expand(unsigned *used,unsigned *arguments)
{
 struct dos_filbuf entry;unsigned i,prefix=0,count=0,visited=0;int glob=0,status;
 char temporary[FSH_ECHO_NAME];
 for(i=0;fsh_echo_scratch.word[i];){
  unsigned char c=(unsigned char)fsh_echo_scratch.word[i];
  if(fsh_echo_lead(c)){i+=2;continue;}
  if(c=='/'||c=='\\'||c==':')prefix=i+1;
  ++i;
 }
 for(i=0;fsh_echo_scratch.word[i];++i)if(fsh_echo_scratch.active[i]){
  if(i<prefix)return -4;
  glob=1;
 }
 if(!glob)return fsh_echo_argument(used,arguments,"",0,fsh_echo_scratch.word);
 if(prefix+4>sizeof fsh_echo_scratch.query)return -1;
 for(i=0;i<prefix;++i){
  unsigned char c=(unsigned char)fsh_echo_scratch.word[i];
  fsh_echo_scratch.query[i]=c=='/'?'\\':(char)c;
  if(fsh_echo_lead(c)){++i;fsh_echo_scratch.query[i]=fsh_echo_scratch.word[i];}
 }
 memcpy(fsh_echo_scratch.query+prefix,"*.*",4);
 status=_dos_files(&entry,fsh_echo_scratch.query,0x31);
 while(status>=0){
  unsigned n;
  if(++visited>2048)return -1;
  for(n=0;n<sizeof entry.name&&entry.name[n];++n){}
  if(n==sizeof entry.name)return -3;
  if(!(entry.atr&0x0e)&&n&&
     !(entry.name[0]=='.'&&(n==1||(n==2&&entry.name[1]=='.')))&&
     !(entry.name[0]=='.'&&fsh_echo_scratch.word[prefix]!='.')&&
     fsh_echo_match(fsh_echo_scratch.word+prefix,fsh_echo_scratch.active+prefix,entry.name)){
   if(count>=FSH_ECHO_MATCHES)return -1;
   memcpy(fsh_echo_scratch.names[count++],entry.name,n+1);
  }
  status=_dos_nfiles(&entry);
 }
 if(status!=-2&&status!=-18&&(status!=-3||visited))return -2;
 if(!count)return fsh_echo_argument(used,arguments,"",0,fsh_echo_scratch.word);
 for(i=1;i<count;++i){
  unsigned j=i;memcpy(temporary,fsh_echo_scratch.names[i],FSH_ECHO_NAME);
  while(j&&strcmp(fsh_echo_scratch.names[j-1],temporary)>0){
   memcpy(fsh_echo_scratch.names[j],fsh_echo_scratch.names[j-1],FSH_ECHO_NAME);--j;
  }
  memcpy(fsh_echo_scratch.names[j],temporary,FSH_ECHO_NAME);
 }
 for(i=0;i<count;++i)if(fsh_echo_argument(used,arguments,fsh_echo_scratch.word,prefix,fsh_echo_scratch.names[i]))return -1;
 return 0;
}
static inline int fsh_echo_run(const char *input)
{
 unsigned used=0,arguments=0;int token,first=1,newline=1,status;
 fsh_echo_scratch.output[0]=0;
 while((token=fsh_echo_word(&input))>0){
  if(first&&!strcmp(fsh_echo_scratch.word,"-n")){newline=0;first=0;continue;}
  first=0;status=fsh_echo_expand(&used,&arguments);
  if(status){
   _dos_print(status==-2?"echo: directory search failed\r\n":status==-3?"echo: invalid directory name\r\n":status==-4?"echo: directory wildcards unsupported\r\n":"echo: expansion/output limit exceeded\r\n");
   return status==-2||status==-3?1:2;
  }
 }
 if(token<0){_dos_print("echo: invalid quoting/escape or word too long\r\n");return 2;}
 if(newline&&fsh_echo_append(&used,"\r\n",2)){_dos_print("echo: expansion/output limit exceeded\r\n");return 2;}
 _dos_print(fsh_echo_scratch.output);return 0;
}
#endif
