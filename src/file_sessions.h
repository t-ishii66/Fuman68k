/* SPDX-License-Identifier: MIT
 * Opt-in A/B file-session snapshots. Only standard bindings and canonical CON
 * endpoint state are saved: the descriptor table and stable FCB IDs stay shared.
 * Call while serialized, with canonical CTTY defaults. Reserved duplicates are
 * OS-owned and unavailable through public CLOSE/DUP/DUP2 while enabled. */
#ifndef FUMAN_FILE_SESSIONS_H
#define FUMAN_FILE_SESSIONS_H
#include "copy_forward.h"
#define FILE_SESSION_LIMIT 2U
#define FILE_SESSION_CONTEXTS (FILE_SESSION_LIMIT+1U)
#define FILE_SESSION_PATH 64U
struct file_session {
    unsigned task,active;
    unsigned saved[FILE_FIRST_HANDLE];
    struct file_handle canonical[FILE_FIRST_HANDLE];
    struct console_read_state input;
    char cwd[4][FILE_SESSION_PATH];
    unsigned char dpb[2][66];
    unsigned drive;
};
struct file_session_pool {
    struct file_session context[FILE_SESSION_CONTEXTS];
    unsigned count;
    struct file_session *current;
};
static void file_session_copy(void *out,const void *in,unsigned n)
{
    fuman_copy_forward(out,in,n);
}
static struct file_session *file_session_at(struct file_session_pool *p,unsigned i)
{ return i==0 ? &p->context[0] : i==1 ? &p->context[1] : &p->context[2]; }
static struct file_session *file_session_find(struct file_session_pool *p,unsigned task)
{
    unsigned i;
    for(i=1;i<FILE_SESSION_CONTEXTS;++i)
        if(file_session_at(p,i)->active&&file_session_at(p,i)->task==task)return file_session_at(p,i);
    return p->context;
}
/* Tasks without an independent terminal session share the live base state.
 * Leave it live until a switch to a different session actually needs a copy. */
static int file_session_is_current(struct file_session_pool *p,unsigned task)
{
 return !p->count || file_session_find(p,task)==p->current;
}
static int file_session_reserved(struct file_session_pool *p,unsigned fd)
{
    unsigned i,j;
    if(!p->count)return 0;
    for(i=0;i<FILE_SESSION_CONTEXTS;++i)if(file_session_at(p,i)->active)
        for(j=0;j<FILE_FIRST_HANDLE;++j)if(file_session_at(p,i)->saved[j]==fd)return 1;
    return 0;
}
static int file_session_canonical_defaults(struct file_handle *h)
{
    struct file_ctty_state *c=file_ctty_context(h);unsigned i;
    if(!c)return 0;
    for(i=0;i<FILE_FIRST_HANDLE;++i)
        if(c->defaults[i]!=i+1U||!file_lookup(h,i)||!file_ctty_find(h,i+1U))return 0;
    return 1;
}
static int file_session_reserve(struct file_session *s,struct file_handle *h,
    struct file_ownership *ownership,unsigned task)
{
    unsigned i;int fd;
    s->active=0;s->task=task;
    for(i=0;i<FILE_FIRST_HANDLE;++i){
        fd=file_dup(h,i);
        if(fd<0){while(i)file_close(h,s->saved[--i]);return fd;}
        s->saved[i]=(unsigned)fd;ownership->descriptor[fd]=0;
    }
    s->active=1;return 0;
}
static int file_session_save_bindings(struct file_session *s,struct file_handle *h)
{
    unsigned i;int status;
    /* Preflight all sources and reserved slots before any binding changes. */
    for(i=0;i<FILE_FIRST_HANDLE;++i)
        if(!file_lookup(h,i)||!file_lookup(h,s->saved[i]))return -6;
    for(i=0;i<FILE_FIRST_HANDLE;++i){
        status=file_dup2(h,i,s->saved[i]);if(status<0)return status;
        file_ctty_copy(s->canonical+i,file_ctty_find(h,i+1U));
    }
    return 0;
}
/* Restore values without changing canonical owner identity. Existing aliases
 * already point at that owner; rehoming it would needlessly scan all 64 FDs. */
static void file_session_restore_canonical(struct file_handle *h,unsigned id,
    const struct file_handle *value)
{
    struct file_ctty_state *c=file_ctty_context(h);
    struct file_handle *f=file_ctty_find(h,id);
    file_ctty_copy(c->retained+id,value);c->live[id]=1;
    if(f && f!=c->retained+id){
        f->size=value->size;f->position=value->position;
        f->first=value->first;f->stamp=value->stamp;
    }
}
static int file_session_load_bindings(const struct file_session *s,struct file_handle *h)
{
    struct file_ctty_state *c=file_ctty_context(h);unsigned i;int status;
    for(i=0;i<FILE_FIRST_HANDLE;++i)if(!file_lookup(h,s->saved[i]))return -6;
    for(i=0;i<FILE_FIRST_HANDLE;++i){
        file_session_restore_canonical(h,i+1U,s->canonical+i);c->defaults[i]=(unsigned char)(i+1U);
    }
    for(i=0;i<FILE_FIRST_HANDLE;++i){status=file_dup2(h,s->saved[i],i);if(status<0)return status;}
    return 0;
}
static void file_session_release(struct file_session *s,struct file_handle *h,
    struct file_ownership *ownership)
{
    unsigned i;
    if(!s->active)return;
    for(i=0;i<FILE_FIRST_HANDLE;++i){
        (void)file_close(h,s->saved[i]);ownership->descriptor[s->saved[i]]=0;
    }
    s->active=0;
}
#endif
