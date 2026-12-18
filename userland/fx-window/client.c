/* SPDX-License-Identifier: MIT */
#include "client.h"
#include <stdint.h>
#include <string.h>
int fxc_control(struct terminal_request *request)
{
 register int result __asm__("d0");
 __asm__ volatile("move.l %1,-(%%sp)\n\tmove.l #0x46585431,-(%%sp)\n\t"
                  ".word 0xff22\n\taddq.l #8,%%sp"
                  :"=d"(result):"a"(request):"d1","d2","a0","a1","cc","memory");
 return result;
}
void fxc_request(struct terminal_request *r,unsigned operation)
{memset(r,0,sizeof(*r));r->version=FXT_VERSION;r->operation=operation;}
int fxc_attach(struct terminal_shared *shared,unsigned task)
{
 struct terminal_request r;
 memset(shared,0,sizeof(*shared));shared->magic=FXT_MAGIC;
 shared->version=FXT_VERSION;shared->bytes=sizeof(*shared);
 fxc_request(&r,FXT_ATTACH);r.shared_address=(uint32_t)(uintptr_t)shared;
 r.shared_bytes=sizeof(*shared);r.server_task=task;return fxc_control(&r);
}
int fxc_detach(void){struct terminal_request r;fxc_request(&r,FXT_DETACH);return fxc_control(&r);}
int fxc_create(unsigned *session,unsigned *generation)
{
 struct terminal_request r;int status;fxc_request(&r,FXT_CREATE);status=fxc_control(&r);
 if(status>=0){*session=r.session;*generation=r.generation;}return status;
}
int fxc_close(unsigned session,unsigned generation)
{
 struct terminal_request r;fxc_request(&r,FXT_CLOSE);r.session=session;
 r.generation=generation;return fxc_control(&r);
}
int fxc_bind(unsigned session,unsigned generation,unsigned task)
{
 struct terminal_request r;fxc_request(&r,FXT_BIND_TASK);r.session=session;
 r.generation=generation;r.target=task;return fxc_control(&r);
}
int fxc_unbind(unsigned task)
{
 struct terminal_request r;fxc_request(&r,FXT_UNBIND_TASK);r.target=task;return fxc_control(&r);
}
int fxc_signal(unsigned session,unsigned generation,unsigned task)
{
 struct terminal_request r;fxc_request(&r,FXT_SIGNAL_TASK);r.session=session;
 r.generation=generation;r.target=task;return fxc_control(&r);
}
static unsigned lock(void)
{
 unsigned short sr,masked;
 __asm__ volatile("move.w %%sr,%0":"=d"(sr));
 /* A nonzero saved IPL prevents scheduler preemption. Keep keyboard/MFP
  * level6 and SCC mouse level5 serviceable during bounded queue copies. */
 masked=(sr&0x0700U)>=0x0400U?sr:(unsigned short)((sr&~0x0700U)|0x0400U);
 __asm__ volatile("move.w %0,%%sr"::"d"(masked):"cc","memory");
 return sr;
}
static void unlock(unsigned sr)
{__asm__ volatile("move.w %0,%%sr"::"d"((unsigned short)sr):"cc","memory");}
static struct terminal_endpoint *endpoint(struct terminal_shared *s,unsigned session,unsigned generation)
{
 struct terminal_endpoint *e;
 if(!s || s->magic!=FXT_MAGIC || s->version!=FXT_VERSION || session<1 || session>FXT_ENDPOINTS)return 0;
 e=&s->endpoint[session-1];
 return e->active==1 && e->generation==generation?e:0;
}
int fxc_input(struct terminal_shared *s,unsigned session,unsigned generation,const unsigned char *data,unsigned count)
{
 unsigned sr=lock(),i;int result=FXT_CLOSED;
 struct terminal_endpoint *e=endpoint(s,session,generation);
 if(e){uint32_t w=e->input_write,r=e->input_read,n=w-r;
  result=FXT_FULL;
  if(n<=FXT_INPUT_BYTES && count<=FXT_INPUT_BYTES-n && (data || !count)){
   for(i=0;i<count;++i)e->input[(w+i)%FXT_INPUT_BYTES]=data[i];
   __asm__ volatile("":::"memory");e->input_write=w+count;result=(int)count;
  }
 }
 unlock(sr);return result;
}
int fxc_output(struct terminal_shared *s,unsigned session,unsigned generation,unsigned char *out,unsigned capacity)
{
 unsigned sr=lock(),i;int result=FXT_CLOSED;
 struct terminal_endpoint *e=endpoint(s,session,generation);
 if(e){uint32_t w=e->output_write,r=e->output_read,n=w-r;
  result=FXT_INVALID;
  if(n<=FXT_OUTPUT_BYTES && (out || !capacity)){
   if(n>capacity)n=capacity;
   for(i=0;i<n;++i)out[i]=e->output[(r+i)%FXT_OUTPUT_BYTES];
   __asm__ volatile("":::"memory");e->output_read=r+n;result=(int)n;
  }
 }
 unlock(sr);return result;
}
