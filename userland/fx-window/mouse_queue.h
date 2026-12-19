/* SPDX-License-Identifier: MIT. Single producer/consumer on the task scheduler. */
#ifndef FX_MOUSE_QUEUE_H
#define FX_MOUSE_QUEUE_H
#include "platform.h"
#define FXM_EVENTS 32
struct fxm_event { struct fxp_mouse mouse;uint32_t tick; };
struct fxm_queue {
 struct fxm_event events[FXM_EVENTS];
 volatile struct fxm_event latest[2];
 volatile unsigned short read,write,lost,version;
};
static inline void fxm_sample(struct fxm_queue *q,struct fxp_mouse mouse,uint32_t tick)
{
 unsigned next=(q->write+1U)%FXM_EVENTS;
 unsigned version=q->version,slot=(version+1U)&1U;
 unsigned changed=mouse.buttons!=q->latest[version&1U].mouse.buttons;
 /* Publish an inactive snapshot. A preempted producer must never leave the
  * GUI spinning on an odd seqlock version while that producer is asleep. */
 q->latest[slot].mouse=mouse;q->latest[slot].tick=tick;
 __asm__ volatile("":::"memory");q->version=(unsigned short)(version+1U);
 if(!changed)return;
 if(next==q->read){q->lost=1;return;}
 q->events[q->write]=q->latest[slot];
 __asm__ volatile("":::"memory");q->write=(unsigned short)next;
}
static inline void fxm_latest(struct fxm_queue *q,struct fxm_event *event)
{
 unsigned version;
 do{
  version=q->version;
  *event=q->latest[version&1U];__asm__ volatile("":::"memory");
 }while(version!=q->version);
}
/* -1 resynchronizes overflow, 1 queued edge, 0 latest pointer motion. */
static inline int fxm_next(struct fxm_queue *q,struct fxm_event *event)
{
 if(q->lost){q->read=q->write;q->lost=0;fxm_latest(q,event);return -1;}
 if(q->read==q->write){fxm_latest(q,event);return 0;}
 *event=q->events[q->read];
 __asm__ volatile("":::"memory");q->read=(q->read+1U)%FXM_EVENTS;return 1;
}
#endif
