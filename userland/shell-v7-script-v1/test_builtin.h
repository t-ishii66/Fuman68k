/* SPDX-License-Identifier: MIT
 * Original bounded test/[ builtin. DOS attributes are not Unix permissions. */
#ifndef FSH_TEST_BUILTIN_H
#define FSH_TEST_BUILTIN_H
#include <stdint.h>
static int fsh_test_integer(const char *p,int32_t *out)
{
 uint32_t n=0,limit;int negative=0;unsigned digit;
 if(*p=='-'||*p=='+'){negative=*p=='-';++p;}
 if(!*p)return -1;
 limit=negative?2147483648UL:2147483647UL;
 while(*p){if(*p<'0'||*p>'9')return -1;digit=(unsigned)(*p++-'0');if(n>(limit-digit)/10U)return -1;n=n*10U+digit;}
 *out=negative?(n==2147483648UL?INT32_MIN:-(int32_t)n):(int32_t)n;return 0;
}
static int fsh_test_eval(int n,char words[][SS_BYTES])
{
 int invert=0,result,attribute;int32_t left,right;
 while(n>1&&!strcmp(words[0],"!")){
  /* A three-argument string comparison gives its operands literal meaning. */
  if(n==3&&(!strcmp(words[1],"=")||!strcmp(words[1],"!=")))break;
  invert=!invert;--n;++words;
 }
 if(!n)result=0;
 else if(n==1)result=words[0][0]!=0;
 else if(n==2){
  const char *op=words[0],*path=words[1];
  if(!strcmp(op,"-n"))result=*path!=0;
  else if(!strcmp(op,"-z"))result=*path==0;
  else if(!strcmp(op,"-e")||!strcmp(op,"-d")||!strcmp(op,"-f")){
   attribute=_dos_chmod(path,0xffff);
   result=attribute>=0&&(!strcmp(op,"-e")||(!strcmp(op,"-d")?!!(attribute&16):!(attribute&16)));
  }else return 2;
 }else if(n==3){
  const char *op=words[1];
  if(!strcmp(op,"=")||!strcmp(op,"!="))result=(!strcmp(words[0],words[2]))==(!strcmp(op,"="));
  else {
   if(strcmp(op,"-eq")&&strcmp(op,"-ne")&&strcmp(op,"-lt")&&strcmp(op,"-le")&&strcmp(op,"-gt")&&strcmp(op,"-ge"))return 2;
   if(fsh_test_integer(words[0],&left)||fsh_test_integer(words[2],&right))return 2;
   if(!strcmp(op,"-eq"))result=left==right;
   else if(!strcmp(op,"-ne"))result=left!=right;
   else if(!strcmp(op,"-lt"))result=left<right;
   else if(!strcmp(op,"-le"))result=left<=right;
   else if(!strcmp(op,"-gt"))result=left>right;
   else result=left>=right;
  }
 }else return 2;
 return (result!=0)==invert?1:0;
}
static int fsh_test_words(struct ss_words *w)
{
 int n=w->n-1;
 if(!strcmp(w->s[0],"[")){if(n<1||strcmp(w->s[n],"]"))return 2;--n;}
 return fsh_test_eval(n,w->s+1);
}
/* Literal interactive/-c arguments: quoting groups words, but no expansion.
 * Script execution passes its already-expanded words directly to the evaluator. */
static int fsh_test_line(const char *p)
{
 static struct ss_words words;unsigned used=0;int active=0,quote=0;words.n=0;
 while(*p){char c=*p++;
  if(!quote&&(c==' '||c=='\t')){if(active){words.s[words.n][used]=0;++words.n;used=0;active=0;}continue;}
  if(!active){if(words.n>=SS_WORDS)return 2;active=1;words.s[words.n][0]=0;}
  if(c=='\''&&quote!=2){quote=quote==1?0:1;continue;}
  if(c=='"'&&quote!=1){quote=quote==2?0:2;continue;}
  if(c=='\\'&&quote!=1&&(*p=='"'||*p=='\''||*p=='\\'||(!quote&&(*p==' '||*p=='\t'))))c=*p++;
  if(used>=SS_BYTES-1)return 2;
  words.s[words.n][used++]=c;words.s[words.n][used]=0;
 }
 if(quote)return 2;
 if(active)++words.n;
 return words.n?fsh_test_words(&words):2;
}
#endif
