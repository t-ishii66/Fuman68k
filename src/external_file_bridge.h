/* The file namespace owns logical drive -> stable identity routing. This bridge
 * exposes generic core objects without retargeting A/B or the HDD identity. */
#ifndef FUMAN_EXTERNAL_FILE_BRIDGE_H
#define FUMAN_EXTERNAL_FILE_BRIDGE_H
#include "external_volume.h"
#define EXTERNAL_VOLUME_FIRST_ID 3U
struct external_file_context {
 struct file_volume *volume;
 struct write_session *session;
 struct sector_writeback *cache;
 struct pending_fat *pending;
};
static inline void external_file_bind(struct external_file_context *io,struct external_volume *v)
{io->volume=&v->volume;io->session=&v->session;io->cache=&v->cache;io->pending=&v->pending;}
#endif
