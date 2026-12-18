/* SPDX-License-Identifier: MIT */
#include "ime.h"
#include <string.h>
#ifndef FXIME_WITH_CANNA
#define FXIME_WITH_CANNA 0
#endif
#if FXIME_WITH_CANNA
#define CANNA_NEW_WCHAR_AWARE
#define CANNA_WCHAR16
#include <canna/RK.h>
static int rk_begin(int c,const uint16_t *s,unsigned n)
{return RkwBgnBun(c,(uint16_t *)s,(int)n,RK_XFER);}
static int rk_next(int c){return RkwNext(c)<0?-1:0;}
static void rk_end(int c){(void)RkwEndBun(c,0);}
static int rk_render(int c,unsigned clauses,unsigned char *out,unsigned cap)
{
 uint16_t text[1024];unsigned used=0,i;int n,bytes;
 for(i=0;i<clauses;++i){
  if(RkwGoTo(c,(int)i)!=(int)i)return -1;
  n=RkwGetKanji(c,text,1024);if(n<0||n>=1024)return -1;
  bytes=fcan_sjis(text,(unsigned)n,out+used,cap-used);if(bytes<0)return -1;
  used+=(unsigned)bytes;
 }
 if(RkwGoTo(c,0)!=0)return -1;
 return (int)used;
}
static const struct fxime_engine rk_engine={rk_begin,rk_next,rk_render,rk_end};
#endif
void fxime_initialize(struct fxime *s,const struct fxime_engine *engine,int a,int b)
{
 memset(s,0,sizeof *s);s->engine=engine;
 s->terminal[0].context=a;s->terminal[1].context=b;
}
int fxime_open(struct fxime *s,const char *home)
{
 fxime_initialize(s,0,-1,-1);
#if FXIME_WITH_CANNA
 { int a,b;
  a=RkwInitialize((char *)home);if(a<0)return -1;
  if(RkwSetDicPath(a,"canna")<0||RkwMountDic(a,"iroha",0)<0||
     RkwMountDic(a,"fuzokugo",0)<0){RkwFinalize();return -1;}
  b=RkwDuplicateContext(a);if(b<0){RkwFinalize();return -1;}
  fxime_initialize(s,&rk_engine,a,b);s->owns_engine=1;return 1;
 }
#else
 (void)home;return 0;
#endif
}
static void cancel(struct fxime *s,struct fxime_state *t)
{
 if(t->converting)s->engine->end(t->context);
 t->converting=0;fcan_compose_clear(&t->compose);
}
void fxime_close(struct fxime *s)
{
 unsigned i;for(i=0;i<FXIME_TERMINALS;++i)cancel(s,&s->terminal[i]);
#if FXIME_WITH_CANNA
 if(s->owns_engine){RkwCloseContext(s->terminal[1].context);RkwFinalize();}
#endif
 fxime_initialize(s,0,-1,-1);
}
int fxime_enabled(const struct fxime *s,unsigned terminal)
{return terminal<FXIME_TERMINALS&&s->terminal[terminal].enabled;}
int fxime_preedit(const struct fxime *s,unsigned terminal,unsigned char *out,unsigned cap)
{
 const struct fxime_state *t;int n;unsigned pending;
 if(terminal>=FXIME_TERMINALS||!out||!cap)return -1;
 t=&s->terminal[terminal];
 if(t->converting)return s->engine->render(t->context,(unsigned)t->converting,out,cap);
 n=fcan_sjis(t->compose.kana,t->compose.length,out,cap);if(n<0)return n;
 pending=(unsigned)strlen(t->compose.pending);
 if((unsigned)n+pending>=cap)return -2;
 memcpy(out+n,t->compose.pending,pending+1);return n+(int)pending;
}
int fxime_key(struct fxime *s,unsigned terminal,unsigned key,struct fxime_result *out)
{
 struct fxime_state *t;struct fcan_compose copy;int n;
 if(!out)return -1;
 out->bytes=0;out->commit[0]=0;
 if(terminal>=FXIME_TERMINALS)return -1;
 t=&s->terminal[terminal];
 if(!s->engine||t->context<0)return 0;
 if(key==0){cancel(s,t);t->enabled=!t->enabled;return 1;}
 if(!t->enabled)return 0;
 if(key==27){if(fcan_compose_empty(&t->compose)&&!t->converting)return 0;cancel(s,t);return 1;}
 if(key==8||key==127){
  if(t->converting){s->engine->end(t->context);t->converting=0;return 1;}
  if(fcan_compose_empty(&t->compose))return 0;
  return fcan_compose_feed(&t->compose,key)<0?-1:1;
 }
 if(key==32||key==13||key==10){
  if(fcan_compose_empty(&t->compose))return 0;
  if(key==32&&t->converting)return s->engine->next(t->context)<0?-1:1;
  copy=t->compose;if(fcan_compose_finish(&copy)<0)return -1;
  if(key==32){
   n=s->engine->begin(t->context,copy.kana,(unsigned)copy.length);if(n<=0)return -1;
   t->compose=copy;t->converting=n;return 1;
  }
  n=t->converting?s->engine->render(t->context,(unsigned)t->converting,out->commit,sizeof out->commit):
     fcan_sjis(copy.kana,copy.length,out->commit,sizeof out->commit);
  if(n<0)return -1;
  out->bytes=(unsigned)n;cancel(s,t);return 1;
 }
 if(t->converting)return 1; /* Select/commit/cancel before changing reading. */
 if(key>=32&&key<127)return fcan_compose_feed(&t->compose,key)<0?-1:1;
 return 0;
}
