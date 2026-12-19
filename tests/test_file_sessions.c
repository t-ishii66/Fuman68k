/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define FUMAN_FILE_HANDLE_COUNT 59
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../src/console.h"
#include "../src/process_files.h"
#include "../src/file_sessions.h"
struct file_ctty_state *file_ctty_active;
static struct file_handle h[FILE_DESCRIPTOR_COUNT];
static struct file_ownership ownership;
static struct file_ctty_state ctty;
static struct file_session_pool pool;
static void initialize(void)
{
 memset(&pool,0,sizeof pool);owned_file_initialize(h,&ownership);file_ctty_initialize(&ctty,h);
}
static int fresh(void)
{
 struct file_handle f;
 memset(&f,0,sizeof f);f.first=0;f.size=10;
 return file_allocate(h,&f);
}
int main(void)
{
 struct file_session *a,*b,*base;int fd,another;unsigned i,id;
 initialize();assert(file_session_canonical_defaults(h));
 base=&pool.context[0];a=&pool.context[1];b=&pool.context[2];
 assert(file_session_reserve(base,h,&ownership,0)==0);
 assert(file_session_save_bindings(base,h)==0);
 assert(file_session_reserve(a,h,&ownership,1)==0&&file_session_save_bindings(a,h)==0);
 assert(file_session_reserve(b,h,&ownership,2)==0&&file_session_save_bindings(b,h)==0);
 pool.count=2;pool.current=base;
 assert(file_session_is_current(&pool,31));
 assert(!file_session_is_current(&pool,1));
 assert(!file_session_is_current(&pool,2));
 pool.current=a;assert(file_session_is_current(&pool,1));
 assert(!file_session_is_current(&pool,31)); /* stale context cannot skip copy */
 pool.current=base;
 for(i=0;i<5;++i){assert(file_session_reserved(&pool,a->saved[i]));assert(ownership.descriptor[a->saved[i]]==0);}
 assert(!file_session_reserved(&pool,1));
 assert(file_session_find(&pool,1)==a&&file_session_find(&pool,2)==b&&file_session_find(&pool,31)==base);
 /* Canonical CON mode changes belong to the selected session. */
 assert(file_session_load_bindings(a,h)==0);file_lookup(h,0)->size|=32;
 assert(file_session_save_bindings(a,h)==0&&file_session_load_bindings(b,h)==0);
 assert(!(file_lookup(h,0)->size&32));
 assert(file_session_load_bindings(a,h)==0&&(file_lookup(h,0)->size&32));
 /* A retains redirected stdout even after its child closes the original FD. */
 ownership.current=100;fd=fresh();assert(fd>=5);ownership.descriptor[fd]=100;
 id=file_lookup(h,fd)->used;assert(owned_file_dup2(h,&ownership,(unsigned)fd,1)>=0);
 file_lookup(h,1)->position=7;
 assert(file_session_save_bindings(a,h)==0&&file_session_load_bindings(b,h)==0);
 ownership.current=100;assert(owned_file_close(h,&ownership,(unsigned)fd)==0);
 another=fresh();assert(another==fd&&file_lookup(h,another)->used!=id);
 assert(file_session_load_bindings(a,h)==0&&file_lookup(h,1)->used==id&&file_lookup(h,1)->position==7);
 file_lookup(h,1)->position=9;
 assert(file_session_save_bindings(a,h)==0&&file_session_load_bindings(b,h)==0);
 assert(file_lookup(h,1)->first==FILE_DEVICE);
 for(i=0;i<100;++i){
  assert(file_session_load_bindings(a,h)==0&&file_lookup(h,1)->position==9);
  assert(file_session_load_bindings(b,h)==0&&file_lookup(h,1)->first==FILE_DEVICE);
 }
 /* Releasing A cannot destroy B's independent redirection. */
 ownership.current=200;ownership.descriptor[another]=200;assert(owned_file_dup2(h,&ownership,(unsigned)another,1)>=0);
 file_lookup(h,1)->position=3;
 assert(file_session_save_bindings(b,h)==0);
 file_session_release(a,h,&ownership);
 assert(file_session_load_bindings(b,h)==0&&file_lookup(h,1)->position==3);
 owned_file_finish(h,&ownership);assert(file_lookup(h,b->saved[1]));
 assert(file_session_load_bindings(base,h)==0&&file_lookup(h,1)->first==FILE_DEVICE);
 file_session_release(b,h,&ownership);file_session_release(base,h,&ownership);
 /* Failed create rolls back all partial duplicate reservations. */
 initialize();
 while((fd=fresh())>=0){}
 assert(file_release(h,FILE_DESCRIPTOR_COUNT-1)==0);
 assert(file_release(h,FILE_DESCRIPTOR_COUNT-2)==0);
 assert(file_session_reserve(&pool.context[1],h,&ownership,1)==-4);
 assert(!pool.context[1].active&&!h[FILE_DESCRIPTOR_COUNT-1].used&&!h[FILE_DESCRIPTOR_COUNT-2].used);
 /* Unsupported CTTY defaults are detectable without modifying them. */
 initialize();assert(file_ctty_dup0(h,5,0)>=0);assert(!file_session_canonical_defaults(h));
 printf("PASS file session stable aliases, canonical modes, child close, release and rollback; pool=%lu bytes\n",(unsigned long)sizeof pool);
 return 0;
}
