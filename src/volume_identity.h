/* Volume affiliation follows the stable open state, not descriptor/owner slot. */
#ifndef FUMAN_VOLUME_IDENTITY_H
#define FUMAN_VOLUME_IDENTITY_H
#include "file_core.h"
struct file_volume_identity { unsigned char value[FILE_DESCRIPTOR_COUNT+1]; };
static void volume_identity_initialize(struct file_volume_identity *m)
{
    unsigned i;
    for (i=0;i<=FILE_DESCRIPTOR_COUNT;++i) m->value[i]=0;
}
static void volume_identity_bind(struct file_volume_identity *m,
    struct file_handle *handles, unsigned handle, unsigned volume)
{
    struct file_handle *f=file_lookup(handles,handle);
    if (f && f->used<=FILE_DESCRIPTOR_COUNT) m->value[f->used]=(unsigned char)volume;
}
static unsigned volume_identity_of(const struct file_volume_identity *m,
    const struct file_handle *f)
{
    return f && f->first!=FILE_DEVICE && f->used<=FILE_DESCRIPTOR_COUNT ? m->value[f->used] : 0;
}
static int volume_identity_secondary_open(const struct file_volume_identity *m,
    struct file_handle *handles)
{
    unsigned i;
    for (i=0;i<FILE_DESCRIPTOR_COUNT;++i)
        if (volume_identity_of(m,file_lookup(handles,i))) return 1;
    return 0;
}
/* Public DRVCTRL9 checks usable descriptor bindings. An unbound DUP0
 * retained FCB is not busy; rebinding it to a usable standard handle is. */
static int volume_identity_drive_busy(const struct file_volume_identity *m,
    struct file_handle *handles, unsigned secondary)
{
    unsigned i;
    for (i=0;i<FILE_DESCRIPTOR_COUNT;++i) {
        struct file_handle *f=file_lookup(handles,i);
        if (f && f->first!=FILE_DEVICE &&
            volume_identity_of(m,f)==secondary) return 1;
    }
    return 0;
}
static int volume_identity_boot_writer(const struct file_volume_identity *m,
    struct file_handle *handles, const unsigned char *access, const unsigned char *dirty)
{
    unsigned i;
    for (i=0;i<FILE_DESCRIPTOR_COUNT;++i) {
        struct file_handle *f=file_lookup(handles,i);
        if (f && f->first!=FILE_DEVICE && f->used<=FILE_DESCRIPTOR_COUNT &&
            !volume_identity_of(m,f) && (access[f->used] || dirty[f->used])) return 1;
    }
    return 0;
}
#endif
