/* SPDX-License-Identifier: MIT. Original DOS-console utilities. */
#ifndef FBT_COMMON_H
#define FBT_COMMON_H
#include <stddef.h>
#include <stdint.h>
#ifdef FBT_TEST
#include "../../tests/base_tools_dos.h"
#else
#include <x68k/dos.h>
#endif
int fbt_emit(const void *,unsigned);
int fbt_text(const char *);
int fbt_flush(void);
void fbt_error(const char *command,const char *path,const char *reason,int code);
void fbt_decimal(char *,uint32_t,unsigned,char);
int fbt_path(char *,unsigned,const char *,const char *);
void fbt_reset(void);
#endif
