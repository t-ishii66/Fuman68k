#include "readonly_volume.h"
#include "block.h"
#include "boot_hdd.h"
#include "secondary_writer.h"
#include "disk_media.h"
#include "floppy_geometry.h"
extern int disk_read_prefetch_supported(void) __attribute__((weak));
struct readonly_volume_state readonly_volume;
void readonly_volume_cache_reset(void)
{
    if(secondary_writer_workspace) {
        secondary_writer_workspace->clean.capacity=0;
        direct_clean_cache_reset(&secondary_writer_workspace->large_secondary);
    }
}
void readonly_volume_cache_cohere(unsigned long lba,unsigned long count,const unsigned char *bytes)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    if(w) {
        direct_clean_cache_cohere(&w->large_secondary,lba,count,bytes);
        if(w->clean.capacity) sector_writeback_cohere(&w->clean,lba,count,bytes);
    }
}
int readonly_volume_read_sectors(unsigned long lba, unsigned long count, unsigned char *out)
{
    int status;
    if(disk_media_known(readonly_volume.unit) && readonly_volume_check_media()) return -13;
    status=disk_read_unit(readonly_volume.unit,lba,count,out);
    if(status) {readonly_volume_cache_reset();disk_media_read_failed(readonly_volume.unit);}
    return status;
}
/* Optional speculative read errors must not discard the successful demand page.
 * The outer demand path still resets every clean page on an actual read error. */
static int cache_uncached_read(unsigned long lba,unsigned long count,unsigned char *out)
{
    if(readonly_volume_check_media()) return -13;
    {int status=disk_read_unit(readonly_volume.unit,lba,count,out);
     if(status) {disk_media_read_failed(readonly_volume.unit);}
     return status;}
}
static int cache_physical_read(unsigned long lba,unsigned long count,unsigned char *out)
{
    if(secondary_writer_workspace && secondary_writer_workspace->large_secondary.bytes) {
        /* Only resident hits reuse a core READ check; cache_uncached_read
         * retains the forced check before every hardware access. */
        if(readonly_volume_read_check_media())return -13;
        return direct_clean_cache_read_ahead_staged(&secondary_writer_workspace->large_secondary,
            lba,count,out,cache_uncached_read,
            disk_read_prefetch_supported && disk_read_prefetch_supported(),
            secondary_writer_workspace->read_ahead);
    }
    return cache_uncached_read(lba,count,out);
}
int readonly_volume_cached_read_sectors(unsigned long lba,unsigned long count,unsigned char *out)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    unsigned long i;
    if(!out || !count || lba>=1232UL || count>1232UL-lba) return -13;
    if(readonly_volume_read_check_media()) return -13;
    if(!w) return readonly_volume_read_sectors(lba,count,out);
    if(!w->clean.capacity) {
        sector_writeback_init(&w->clean,w->clean_slots,SECONDARY_CLEAN_SLOTS,1232UL,
            cache_physical_read,0);
        sector_writeback_enable_lru(&w->clean);
        sector_writeback_enable_prefetch(&w->clean,w->read_ahead,8);
    }
    for(i=0;i<count;++i) {
        if(w->clean.failed) {readonly_volume_cache_reset();return -13;}
        /* The secondary writer overlays its dirty pages before this layer.
         * A large resident clean hit leaves the small clean LRU untouched. */
        if(direct_clean_cache_has(&w->large_secondary,lba+i)) {
            fuman_copy_forward(out+i*1024UL,w->large_secondary.bytes+(lba+i)*1024UL,1024);
            continue;
        }
        if(sector_writeback_read(&w->clean,lba+i,out+i*1024UL)) {
            readonly_volume_cache_reset();return -13;
        }
    }
    return 0;
}
void readonly_volume_initialize(unsigned boot_unit)
{
    readonly_volume_cache_reset();
    readonly_volume.volume.mounted = 0;
    /* First two-volume profile: built-in A/B pair only. External units retain
     * explicit block I/O but are not assigned this one filesystem slot. */
    readonly_volume.unit = boot_unit < 2 ? boot_unit ^ 1U : 4U;
#ifdef FUMAN_HDD_BOOT
    if(boot_hdd_active())readonly_volume.unit=0;
#endif
    readonly_volume.cursor = readonly_volume.reserved = 0;
    readonly_volume.current[0] = readonly_volume.physical[0] = 0;
}
int readonly_volume_check_media(void)
{
    if(disk_media_check(readonly_volume.unit) || disk_media_fs_flags(readonly_volume.unit)) {
        readonly_volume_cache_reset();secondary_write_invalidate();return -13;
    }
    return 0;
}
int readonly_volume_read_check_media(void)
{
    if(disk_media_read_check(readonly_volume.unit)) {
        readonly_volume_cache_reset();secondary_write_invalidate();return -13;
    }
    return 0;
}
int readonly_volume_prepare(unsigned unit)
{
    int status;
    if (unit >= 2 || unit != readonly_volume.unit) return -15;
    if(disk_media_fs_flags(unit) && !disk_media_lost(unit))
        (void)disk_media_check(unit); /* Observe a real exchange even while FS-invalid. */
    if(disk_media_lost(unit) || disk_media_fs_flags(unit)) {
        if(files_secondary_busy()) return -13;
        if(disk_media_lost(unit)) { if(disk_media_claim(unit)) return -13; }
        else if(disk_media_fs_accept(unit)) return -13;
        readonly_volume_cache_reset();secondary_write_reset();
        readonly_volume.volume.mounted=0;
        readonly_volume.current[0]=readonly_volume.physical[0]=0;
        readonly_volume.cursor=0;
    } else if(!disk_media_known(unit)) {
        if(disk_media_claim(unit)) return -13;
    } else if(readonly_volume_check_media()) return -13;
    if (secondary_write_failed()) return -13;
    if (readonly_volume.volume.mounted) return 0;
    if (disk_read_unit(unit, 0, 1, readonly_volume.boot)) return -13;
    floppy_2hd_filesystem_geometry(readonly_volume.boot);
    status = file_mount(&readonly_volume.volume, readonly_volume.boot,
        readonly_volume.root, readonly_volume.fat, readonly_volume.scratch,
        readonly_volume_cached_read_sectors);
    return status ? -13 : 0;
}
