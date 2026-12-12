#include "common.h"
#include "common_config.h"
#include "bootpolicy.h"
#include "files.h"
struct common_state common_runtime;
unsigned common_requested, common_reserved, common_limit;
int common_config_status;
void common_boot_initialize(unsigned bytes, unsigned end, int status)
{
    unsigned base=0, limit=end, reserved=0;
    common_requested=bytes; common_config_status=status;
    if (!status) common_config_status=common_pool_layout(end,bytes,FUMAN_APP_STACK_BYTES,
        FUMAN_PSP_BASE+4096U,&limit,&base,&reserved);
    if (common_config_status) base=reserved=0, limit=end;
    common_reserved=reserved; common_limit=limit;
    common_init(&common_runtime,(unsigned char *)base,reserved);
    common_runtime.bytes=reserved ? bytes : 0;
}
unsigned common_application_end(unsigned original)
{ return common_limit ? common_limit : original; }
int dos_common(unsigned mode, const char *name, unsigned position,
               unsigned char *buffer, unsigned length)
{ return common_process_call(&common_runtime,files_process_id(),mode,name,position,buffer,length); }
