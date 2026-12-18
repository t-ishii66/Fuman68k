/* SPDX-License-Identifier: MIT. Mock public FEP/GET_PR calls, no Canna engine. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static char *mock_home;
static char *mock_getenv(const char *name){assert(!strcmp(name,"CANNA_HOME"));return mock_home;}
#define getenv mock_getenv
#include "../userland/canna/service.h"
#undef getenv
#include "../src/fep_bridge.h"
struct dos_prcptr { unsigned char max_counter,name[16]; };
static int interface_result,write_query,process_result,fill_info,query_calls,process_calls;
static unsigned query_mode;
static int control(struct fep_request *request)
{
    ++query_calls;
    assert(request->version==FEP_VERSION&&request->operation==FEP_QUERY);
    if(write_query){
        request->shared_address=interface_result==1?0x100000U:0;
        request->shared_bytes=interface_result==1?sizeof(struct fep_shared):0;
        request->service_task=interface_result==1?1:0;request->value=query_mode;
    }
    return interface_result;
}
static int _dos_get_pr(int id,struct dos_prcptr *info)
{
    const unsigned char *bytes=(const unsigned char *)info;
    assert(query_calls==1&&id==-2);
    for(unsigned i=0;i<sizeof *info;++i)assert(bytes[i]==0);
    ++process_calls;
    if(fill_info){info->max_counter=2;memcpy(info->name,"MAIN",5);}
    if(fill_info==2)memset(info->name,'X',sizeof info->name);
    if(fill_info==3)info->max_counter=1;
    if(fill_info==4)info->max_counter=0;
    return process_result;
}
#include "../userland/canna/service_start.h"
static void reset(void)
{interface_result=0;write_query=1;process_result=0;fill_info=1;query_calls=process_calls=0;query_mode=0;}
int main(void)
{
    const char *error;
    assert(!strcmp(fcan_dictionary_home(),"B:\\SHARE\\IME"));
    mock_home="A:\\CUSTOM";assert(fcan_dictionary_home()==mock_home);
    mock_home="";assert(!strcmp(fcan_dictionary_home(),"B:\\SHARE\\IME"));
    mock_home=NULL;
    reset();assert(!fcan_service_start_error());assert(process_calls==1);
    reset();process_result=7;assert(!fcan_service_start_error());
    reset();process_result=-1;error=fcan_service_start_error();assert(error&&strstr(error,"PROCESS scheduling is required"));assert(process_calls==1);
    reset();process_result=-13;assert(strstr(fcan_service_start_error(),"CONFIG.SYS"));
    reset();interface_result=-1;error=fcan_service_start_error();assert(error&&strstr(error,"no console FEP interface"));assert(!process_calls);
    reset();write_query=0;assert(strstr(fcan_service_start_error(),"no console FEP interface"));assert(!process_calls);
    reset();interface_result=2;assert(strstr(fcan_service_start_error(),"no console FEP interface"));assert(!process_calls);
    reset();query_mode=1;assert(strstr(fcan_service_start_error(),"no console FEP interface"));assert(!process_calls);
    reset();fill_info=0;assert(strstr(fcan_service_start_error(),"PROCESS scheduling is required"));
    reset();fill_info=2;assert(strstr(fcan_service_start_error(),"PROCESS scheduling is required"));
    reset();fill_info=3;assert(strstr(fcan_service_start_error(),"PROCESS scheduling is required"));
    reset();fill_info=3;process_result=7;assert(!fcan_service_start_error());
    reset();fill_info=4;process_result=1;assert(strstr(fcan_service_start_error(),"PROCESS scheduling is required"));
    reset();interface_result=1;assert(!fcan_service_start_error());assert(process_calls==1);
    reset();interface_result=1;query_mode=1;assert(!fcan_service_start_error());
    reset();interface_result=1;query_mode=2;assert(strstr(fcan_service_start_error(),"no console FEP interface"));assert(!process_calls);
    puts("PASS resident Canna preflight: MAIN=0, caller IDs, disabled/unsupported PROCESS, FEP interface/no-op detection and read-only call order");return 0;
}
