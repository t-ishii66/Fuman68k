/* Independent explicit-unit writer, isolated from the boot cache and journal. */
#include "secondary_writer.h"
#include "readonly_volume.h"
#include "file_writeback.h"
#include "block.h"
int secondary_write_failed(void)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    return w && w->cache.capacity &&
        (w->cache.failed || write_session_blocked(&w->session));
}
void secondary_write_invalidate(void)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    readonly_volume_cache_reset();
    readonly_volume.volume.mounted=0;
    if(w && w->cache.capacity) {
        w->cache.failed=1;
        write_session_fail_io(&w->session,&readonly_volume.volume,-13);
    }
}
void secondary_write_reset(void)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    readonly_volume_cache_reset();
    if(w) {
        w->cache.capacity=0;w->cache.failed=0;w->pending.count=0;
        write_session_init(&w->session);
    }
}
static int buffered_secondary_read(unsigned long lba,unsigned long count,unsigned char *out)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    unsigned long i;
    if (readonly_volume_read_check_media() || !w || secondary_write_failed() || lba>w->cache.sectors || count>w->cache.sectors-lba) return -13;
    for(i=0;i<count;++i)
        if(sector_writeback_read(&w->cache,lba+i,out+i*1024)) return -13;
    return 0;
}
static int coherent_secondary_write(unsigned long lba,unsigned long count,const unsigned char *in)
{
    int status;
    if(readonly_volume_check_media()) return -13;
    status=disk_write_unit(readonly_volume.unit,lba,count,in);
    if(!status) {
        sector_writeback_cohere(&secondary_writer_workspace->cache,lba,count,in);
        readonly_volume_cache_cohere(lba,count,in);
    } else readonly_volume_cache_reset();
    return status;
}
int secondary_write_prepare(void)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    int status;
    if(readonly_volume_check_media() || !w || !readonly_volume.volume.mounted || secondary_write_failed()) return -13;
    if(!w->cache.capacity) {
        sector_writeback_init(&w->cache,w->slots,SECONDARY_WRITER_SLOTS,
            fat_le16(readonly_volume.boot+19),readonly_volume_cached_read_sectors,
            coherent_secondary_write);
        pending_fat_init(&w->pending,w->allocations,SECONDARY_WRITER_RESERVATIONS);
        write_session_init(&w->session);
        readonly_volume.volume.read=buffered_secondary_read;
    }
    status=write_session_prepare(&w->session,&readonly_volume.volume,
        readonly_volume.boot,w->mirror,w->work,coherent_secondary_write);
    if(status) return -13;
    fat_writer_enable_hint(&w->session.writer);
    fat_writer_enable_recreate_release(&w->session.writer);
    fat_writer_enable_create_residue(&w->session.writer);
    fat_writer_enable_growth_residue(&w->session.writer);
    return 0;
}
int secondary_write_flush(void)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    if(!w || !w->cache.capacity) return 0;
    if(readonly_volume_check_media()) return -13;
    return file_writeback_flush(&w->cache,&w->pending,&w->session,&readonly_volume.volume);
}
