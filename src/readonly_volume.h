/* Independent second 2HD volume workbank; no boot-cache or heap alias. */
#ifndef FUMAN_READONLY_VOLUME_H
#define FUMAN_READONLY_VOLUME_H
#include "file_core.h"
struct readonly_volume_state {
    struct file_volume volume;
    unsigned unit;
    unsigned short cursor, reserved;
    char current[64], physical[64];
    unsigned char boot[1024], root[6144], fat[2048];
    unsigned char scratch[1024] __attribute__((aligned(4)));
};
typedef char readonly_scratch_align4[
    (__builtin_offsetof(struct readonly_volume_state,scratch)&3)?-1:1];
extern struct readonly_volume_state readonly_volume;
void readonly_volume_initialize(unsigned boot_unit);
int readonly_volume_prepare(unsigned unit);
int readonly_volume_check_media(void);
int readonly_volume_read_check_media(void);
/* Stable-ID lifetime check provided by the filesystem owner. */
int files_secondary_busy(void);
/* Physical/raw I/O deliberately bypasses the filesystem read cache. */
void readonly_volume_cache_reset(void);
void readonly_volume_cache_cohere(unsigned long lba,unsigned long count,const unsigned char *bytes);
int readonly_volume_cached_read_sectors(unsigned long lba,unsigned long count,unsigned char *out);
int readonly_volume_read_sectors(unsigned long lba, unsigned long count, unsigned char *out);
#endif
