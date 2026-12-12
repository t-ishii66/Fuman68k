/* Original process ownership for a shared descriptor table. Alias owner indexes
 * in file_handle remain independent of the process which owns a descriptor. */
#ifndef FUMAN_PROCESS_FILES_H
#define FUMAN_PROCESS_FILES_H
#include "file_core.h"
struct file_ownership {
    unsigned current;
    unsigned descriptor[FILE_DESCRIPTOR_COUNT];
};
static void owned_file_initialize(struct file_handle *handles, struct file_ownership *ownership)
{
    unsigned i;
    file_reset(handles);
    ownership->current=0; /* OS standard bindings survive an application. */
    for(i=0;i<FILE_DESCRIPTOR_COUNT;i++) ownership->descriptor[i]=0;
}
static int owned_file_open(struct file_volume *volume, struct file_handle *handles,
    struct file_ownership *ownership, const char *name, unsigned mode)
{
    int h=file_open(volume,handles,name,mode);
    if(h>=0) ownership->descriptor[h]=ownership->current;
    return h;
}
static int owned_file_close(struct file_handle *handles,
    struct file_ownership *ownership, unsigned handle)
{
    int status=file_close(handles,handle);
    if(!status && handle>=FILE_FIRST_HANDLE) ownership->descriptor[handle]=0;
    return status;
}
static int owned_file_dup(struct file_handle *handles,
    struct file_ownership *ownership, unsigned source)
{
    int h=file_dup(handles,source);
    if(h>=0) ownership->descriptor[h]=ownership->current;
    return h;
}
static int owned_file_dup2(struct file_handle *handles,
    struct file_ownership *ownership, unsigned source, unsigned target)
{
    int status=file_dup2(handles,source,target);
    if(status>=0 && target>=FILE_FIRST_HANDLE &&
       (source!=target || file_ctty_context(handles)))
        ownership->descriptor[target]=ownership->current;
    return status;
}
static void owned_file_finish(struct file_handle *handles, struct file_ownership *ownership)
{
    unsigned h;
    for(h=FILE_FIRST_HANDLE;h<FILE_DESCRIPTOR_COUNT;h++)
        if(handles[h].used && ownership->descriptor[h]==ownership->current) {
            file_release(handles,h);
            ownership->descriptor[h]=0;
        }
}
#endif
