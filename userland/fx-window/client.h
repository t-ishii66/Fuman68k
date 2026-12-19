/* SPDX-License-Identifier: MIT */
#ifndef FX_CLIENT_H
#define FX_CLIENT_H
#include "../../src/terminal_bridge.h"
int fxc_control(struct terminal_request *);
void fxc_request(struct terminal_request *,unsigned operation);
int fxc_attach(struct terminal_shared *,unsigned server_task);
int fxc_detach(void);
int fxc_create(unsigned *session,unsigned *generation);
int fxc_close(unsigned session,unsigned generation);
int fxc_bind(unsigned session,unsigned generation,unsigned task);
int fxc_unbind(unsigned task);
int fxc_signal(unsigned session,unsigned generation,unsigned task);
/* GUI server only; bounded publication, without DOS calls inside the lock. */
int fxc_input(struct terminal_shared *,unsigned session,unsigned generation,const unsigned char *,unsigned);
int fxc_output(struct terminal_shared *,unsigned session,unsigned generation,unsigned char *,unsigned);
#endif
