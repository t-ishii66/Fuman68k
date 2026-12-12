/* Namespace scans use a volume-local slot view. Descriptor/ID allocation stays
 * global: never hide another volume's live handles from the allocator. */
#ifndef FUMAN_VOLUME_SCOPE_H
#define FUMAN_VOLUME_SCOPE_H
#include "volume_identity.h"
struct file_volume_scope {
    unsigned short locations[FILE_DESCRIPTOR_COUNT+1];
    unsigned char unlinked[FILE_DESCRIPTOR_COUNT+1];
};
static void volume_scope_begin(struct file_volume_scope *view,
    const struct file_volume_identity *identity, unsigned volume,
    const unsigned short *locations, const unsigned char *unlinked)
{
    unsigned id;
    view->locations[0]=view->unlinked[0]=0;
    for(id=1;id<=FILE_DESCRIPTOR_COUNT;++id) {
        int selected=identity->value[id]==volume;
        view->locations[id]=selected ? locations[id] : 0;
        view->unlinked[id]=selected && unlinked ? unlinked[id] : 0;
    }
}
/* CREATE must bind the newly allocated stable ID before publishing this view.
 * On failure publish too: keep any committed selected-volume changes without
 * copying another volume's zeroed-out entries into the shared metadata. */
static void volume_scope_finish(const struct file_volume_scope *view,
    const struct file_volume_identity *identity, unsigned volume,
    unsigned short *locations, unsigned char *unlinked)
{
    unsigned id;
    for(id=1;id<=FILE_DESCRIPTOR_COUNT;++id)
        if(identity->value[id]==volume) {
            locations[id]=view->locations[id];
            if(unlinked) unlinked[id]=view->unlinked[id];
        }
}
#endif
