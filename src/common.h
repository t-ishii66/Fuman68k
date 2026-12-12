#ifndef FUMAN_COMMON_H
#define FUMAN_COMMON_H
#include "common_core.h"
extern struct common_state common_runtime;
extern unsigned common_requested, common_reserved, common_limit;
extern int common_config_status;
void common_boot_initialize(unsigned bytes, unsigned end, int status);
unsigned common_application_end(unsigned original);
int dos_common(unsigned mode, const char *name, unsigned position,
               unsigned char *buffer, unsigned length);
#endif
