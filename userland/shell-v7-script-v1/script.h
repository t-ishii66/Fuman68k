/* Own finite script interpreter. All control structure links validated before callbacks. */
#ifndef FSH_SCRIPT_H
#define FSH_SCRIPT_H
#include <string.h>
#define SS_LINES 256
#define SS_DEPTH 8
#define SS_WORDS 32
#define SS_BYTES 256
struct ss_words {int n;char s[SS_WORDS][SS_BYTES];};
struct ss_line {char *text;int type,next,other,line;};
enum {SS_CMD,SS_IF,SS_THEN,SS_ELSE,SS_FI,SS_FOR,SS_DO,SS_DONE};
struct ss_engine {
 struct ss_line lines[SS_LINES];int count,error_line,status,steps,argc;char **argv;
 int (*run)(struct ss_words *,void *);const char *(*get)(const char *,void *);
 int (*set)(const char *,const char *,void *);void *ctx;
 struct ss_words words,loops[SS_DEPTH];int loop_pc[SS_DEPTH],loop_item[SS_DEPTH];
};
static int ss_ident(char c,int first){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||(!first&&c>='0'&&c<='9');}
static int ss_put(char *s,unsigned *n,const char *v){while(*v){if(*n>=SS_BYTES-1)return -1;s[(*n)++]=*v++;}s[*n]=0;return 0;}
static void ss_number(int x,char *s){char r[12];unsigned n=0,i=0,v=(unsigned)x;do{r[n++]=(char)('0'+v%10);v/=10;}while(v);while(n)s[i++]=r[--n];s[i]=0;}
/* Expansion never re-enters lexical parsing; expanded metacharacters are data. */
static int ss_lex(struct ss_engine *e,const char *p,struct ss_words *w,int expand)
{
 int quote=0,active=0;unsigned n=0;char name[SS_BYTES],num[12],one[2];const char *v;w->n=0;
 while(*p){char c=*p++;
  if(!quote&&(c==' '||c=='\t')){if(active){w->s[w->n][n]=0;++w->n;active=0;n=0;}continue;}
  if(!quote&&c=='#'&&!active)break;
  if(!active){if(w->n>=SS_WORDS)return -1;active=1;w->s[w->n][0]=0;}
  if(c=='\''&&quote!=2){quote=quote==1?0:1;continue;}
  if(c=='"'&&quote!=1){quote=quote==2?0:2;continue;}
  if(c=='\\'&&quote!=1){char d=*p;
   if(d=='$'||d=='"'||d=='\''||d=='\\'||(!quote&&(d==' '||d=='\t'||d=='#'||d=='*'||d=='?'))){c=*p++;one[0]=c;one[1]=0;if(ss_put(w->s[w->n],&n,one))return -1;continue;}
  }
  if(c=='$'&&quote!=1){unsigned k=0;v="";
   if(*p=='('||*p=='{'||*p=='@'||*p=='*'||*p=='$'||*p=='!'||*p=='-')return -1;
   if(*p>='0'&&*p<='9'){int a=*p++-'0';v=a<e->argc?e->argv[a]:"";}
   else if(*p=='#'){++p;ss_number(e->argc?e->argc-1:0,num);v=num;}
   else if(*p=='?'){++p;ss_number(e->status,num);v=num;}
   else if(ss_ident(*p,1)){while(ss_ident(*p,0)){if(k>=sizeof(name)-1)return -1;name[k++]=*p++;}name[k]=0;v=expand?e->get(name,e->ctx):"";if(!v)v="";}
   else v="$";
   if(expand&&ss_put(w->s[w->n],&n,v))return -1;
   continue;
  }
  if(!quote&&(c=='|'||c=='&'||c=='<'||c=='>'||c==';'||c=='('||c==')'))return -1;
  if(c=='`'||(unsigned char)c<32)return -1;
  one[0]=c;one[1]=0;if(ss_put(w->s[w->n],&n,one))return -1;
 }
 if(quote)return -1;
 if(active)++w->n;
 return 0;
}
static int ss_type(const char *p){static const char *const names[]={"if","then","else","fi","for","do","done"};int i;unsigned n=0;while(p[n]&&p[n]!=' '&&p[n]!='\t')++n;for(i=0;i<7;++i)if(strlen(names[i])==n&&!memcmp(p,names[i],n))return i+1;return SS_CMD;}
static int ss_parse(struct ss_engine *e,char *data)
{
 int stack[SS_DEPTH],phase[SS_DEPTH],depth=0,line=1;char *p=data,*start=data;struct ss_line *r;
 e->count=0;e->error_line=1;e->status=0;
 for(;;){if(*p=='\n'||!*p){int final=!*p;char *end=p;if(end>start&&end[-1]=='\r')--end;*end=0;if(!final)*p=0;
   while(*start==' '||*start=='\t')++start;
   e->error_line=line;
   if(strlen(start)>255||ss_lex(e,start,&e->words,0))return -1;
   if(e->words.n){int t=ss_type(start),idx=e->count;if(idx>=SS_LINES)return -1;r=&e->lines[idx];r->text=start;r->line=line;r->type=t;r->next=r->other=-1;++e->count;
    if(depth&&!phase[depth-1]&&t!=(e->lines[stack[depth-1]].type==SS_IF?SS_THEN:SS_DO))return -1;
    if(t==SS_IF||t==SS_FOR){if(depth>=SS_DEPTH)return -1;if(t==SS_IF&&(e->words.n<2||!strcmp(e->words.s[1],"exit")||!strcmp(e->words.s[1],"!")))return -1;if(t==SS_FOR&&(e->words.n<3||strcmp(e->words.s[2],"in")))return -1;
     if(t==SS_FOR){unsigned k;for(k=0;e->words.s[1][k];++k)if(!ss_ident(e->words.s[1][k],k==0))return -1;if(!k)return -1;}
     stack[depth]=idx;phase[depth++]=0;
    }else if(t){int open;if(!depth||e->words.n!=1)return -1;open=stack[depth-1];
     if(t==SS_THEN||t==SS_DO){if(phase[depth-1]||e->lines[open].type!=(t==SS_THEN?SS_IF:SS_FOR))return -1;phase[depth-1]=1;}
     else if(t==SS_ELSE){if(e->lines[open].type!=SS_IF||phase[depth-1]!=1)return -1;phase[depth-1]=2;e->lines[open].other=idx;}
     else if(t==SS_FI||t==SS_DONE){if(!phase[depth-1]||e->lines[open].type!=(t==SS_FI?SS_IF:SS_FOR))return -1;e->lines[open].next=idx;r->next=open;if(e->lines[open].other>=0)e->lines[e->lines[open].other].next=idx;--depth;}
     else return -1;
    }else {const char *cmd=e->words.s[0];if(!strcmp(cmd,"while")||!strcmp(cmd,"until")||!strcmp(cmd,"case")||!strcmp(cmd,"function")||!strcmp(cmd,"break")||!strcmp(cmd,"continue")||!strcmp(cmd,"elif")||!strcmp(cmd,"esac")||!strcmp(cmd,"!")||!strcmp(cmd,"{")||!strcmp(cmd,"}"))return -1;}
   }
   if(final)break;
   start=p+1;++line;
  }++p;
 }
 if(depth){e->error_line=e->lines[stack[depth-1]].line;return -1;}return 0;
}
static const char *ss_after(const char *p){while(*p&&*p!=' '&&*p!='\t')++p;while(*p==' '||*p=='\t')++p;return p;}
static int ss_run(struct ss_engine *e)
{
 int pc=0,depth=0;e->steps=0;e->status=0;
 while(pc<e->count){struct ss_line *r=&e->lines[pc];e->error_line=r->line;if(++e->steps>4096)return -1;
  if(r->type==SS_IF){if(ss_lex(e,ss_after(r->text),&e->words,1)||!e->words.n)return -1;e->status=e->run(&e->words,e->ctx);if(e->status<0)return -1;if(e->status&&r->other<0){e->status=0;pc=r->next+1;}else pc=e->status?r->other+1:pc+1;continue;}
  if(r->type==SS_ELSE){pc=r->next+1;continue;}
  if(r->type==SS_FOR){struct ss_words *w;if(depth>=SS_DEPTH)return -1;w=&e->loops[depth];if(ss_lex(e,r->text,w,1))return -1;if(w->n<3)return -1;if(w->n==3){e->status=0;pc=r->next+1;continue;}e->loop_pc[depth]=pc;e->loop_item[depth]=3;if(e->set(w->s[1],w->s[3],e->ctx)<0)return -1;++depth;++pc;continue;}
  if(r->type==SS_DONE){struct ss_words *w;int i;if(!depth||e->loop_pc[depth-1]!=r->next)return -1;i=++e->loop_item[depth-1];w=&e->loops[depth-1];if(i<w->n){if(e->set(w->s[1],w->s[i],e->ctx)<0)return -1;pc=r->next+1;}else{--depth;++pc;}continue;}
  if(r->type==SS_CMD){if(ss_lex(e,r->text,&e->words,1))return -1;if(e->words.n){
    if(!strcmp(e->words.s[0],"exit")){unsigned v=0,k;if(e->words.n>2)return -1;if(e->words.n==1)return e->status;for(k=0;e->words.s[1][k];++k){char c=e->words.s[1][k];if(c<'0'||c>'9')return -1;v=v*10+(unsigned)(c-'0');if(v>255)return -1;}if(!k)return -1;return (int)v;}
    e->status=e->run(&e->words,e->ctx);if(e->status<0)return -1;
   }}++pc;
 }return e->status;
}
#endif
