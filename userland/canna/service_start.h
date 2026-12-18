/* SPDX-License-Identifier: MIT
 * Read-only preflight for resident installation. The including translation
 * unit supplies the public DOS structures/API and the Fuman control wrapper. */
#ifndef FCAN_SERVICE_START_H
#define FCAN_SERVICE_START_H
static const char *fcan_service_start_error(void)
{
    struct fep_request request;
    struct dos_prcptr info;
    int found,id;
    memset(&request,0,sizeof request);
    request.version=FEP_VERSION;request.operation=FEP_QUERY;
    /* A real QUERY overwrites all four result fields, including when no FEP
     * is installed. A foreign no-op returning zero is not an interface. */
    request.shared_address=request.shared_bytes=UINT32_MAX;
    request.service_task=request.value=UINT32_MAX;
    found=control(&request);
    if(found<0 || found>1 ||
       (!found && (request.shared_address || request.shared_bytes || request.service_task || request.value)) ||
       (found && (!request.shared_address || request.shared_bytes!=sizeof(struct fep_shared) ||
                  !request.service_task || request.value>1)))
        return "CANNA: this kernel has no console FEP interface\n";
    memset(&info,0,sizeof info);
    id=_dos_get_pr(-2,&info);
    /* GET_PR(-2) returns the caller's task ID (MAIN is zero). A disabled or
     * unavailable PROCESS API returns an error instead of a management record. */
    if(id<0 || info.max_counter<(id==0?2:1) || !info.name[0] || !memchr(info.name,0,sizeof info.name))
        return "CANNA: PROCESS scheduling is required; set PROCESS=8 2 1 in CONFIG.SYS and reboot\n";
    return NULL;
}
#endif
