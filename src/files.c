#include "file_recreate_read_v2.h"
#include "temp_name.h"
#include "files.h"
#include "file_lock.h"
#include "file_fatchk.h"
#include "common_config.h"
#include "block_driver.h"
#include "dpb.h"
#include "block_transfer.h"
#include "raw_file_extent.h"
#include "layout.h"
#include "block.h"
#include "boot_hdd.h"
#include "raw_read.h"
#include "raw_write.h"
#include "console.h"
#include "path_core.h"
#include "path_state.h"
#include "drive_state.h"
#include "drive_control.h"
#include "drive_control_reset.h"
#include "drive_control_action.h"
#include "assign_query.h"
#include "assign_join_core.h"
#include "readonly_volume.h"
#include "secondary_writer.h"
#include "disk_media.h"
#include "volume_identity.h"
#include "volume_scope.h"
#include "namecheck.h"
#include "process_files.h"
#include "file_inplace.h"
#include "file_create.h"
#include "file_grow.h"
#include "file_truncate.h"
#include "file_stamp.h"
#include "file_metadata.h"
#include "file_names.h"
#include "device_names.h"
#include "device_io.h"
#include "output_sense.h"
#include "input_sense.h"
#include "console_control.h"
#include "console_region.h"
#include "console_screen.h"
#include "disk_space.h"
#include "file_attribute.h"
#include "file_delete.h"
#include "file_rename.h"
#include "directory_lifecycle.h"
#include "clock.h"
#include "file_read_recovery.h"
#include "file_deferred.h"
extern int device_runtime_name(const char *,unsigned *,unsigned *) __attribute__((weak));
extern int device_runtime_char(unsigned,unsigned,void *,unsigned) __attribute__((weak));
static int dynamic_character(const struct file_handle *f)
{return f && f->first==FILE_DEVICE && f->stamp>=4 && device_runtime_char;}
struct files_state {
    struct file_volume volume;
    struct file_handle handles[FILE_DESCRIPTOR_COUNT];
    struct console_read_state input;
    char current[PATH_CURRENT_BYTES];
    struct file_ownership ownership;
    unsigned char access[FILE_DESCRIPTOR_COUNT + 1];
    unsigned short locations[FILE_DESCRIPTOR_COUNT + 1];
};
/* Variable-capacity state belongs to kernel BSS, initialized by files_initialize.
 * Old fixed low-RAM layouts remain historical diagnostic fixtures only. */
static struct files_state files_state_storage;
static struct file_metadata files_metadata_storage;
#ifdef __m68k__
static struct file_name_cache *files_names_storage;
#define NAMES (files_names_storage)
#else
static struct file_name_cache files_names_storage;
#define NAMES (&files_names_storage)
#endif
#define FILES (&files_state_storage)
static struct file_ctty_state ctty_state;
#include "file_sessions.h"
static struct file_session_pool file_sessions;
#define WRITER ((struct write_session *)0x3500UL)
#define METADATA (&files_metadata_storage)
#define LOOKUP_CURSOR ((unsigned short *)0x3576UL)
#define PHYSICAL_CURRENT ((char *)0x3580UL)
typedef char names_state_fits[(sizeof(struct file_name_cache) == 22 * (FILE_DESCRIPTOR_COUNT + 1)) ? 1 : -1];
typedef char metadata_state_fits[(sizeof(struct file_metadata) == 3 * (FILE_DESCRIPTOR_COUNT + 1)) ? 1 : -1];
typedef char write_session_fits[(sizeof(struct write_session) == 64 &&
    __builtin_offsetof(struct write_session, writer.ready) == 44 &&
    __builtin_offsetof(struct write_session, writer.locked) == 48 &&
    __builtin_offsetof(struct write_session, attempted) == 56 &&
    __builtin_offsetof(struct write_session, error) == 60) ? 1 : -1];
typedef char files_state_fits[(sizeof(struct files_state) <= 0x1000) ? 1 : -1];
/* Keep the read-only MAME diagnostics in step with this target-only RAM layout. */
typedef char files_diagnostic_layout[(sizeof(struct file_volume) == 44 &&
    sizeof(struct console_read_state) == 262 &&
    __builtin_offsetof(struct files_state, input) == 44 + 16 * FILE_DESCRIPTOR_COUNT &&
    __builtin_offsetof(struct files_state, current) == 306 + 16 * FILE_DESCRIPTOR_COUNT &&
    sizeof(struct file_handle) == 16 &&
    __builtin_offsetof(struct file_handle, used) == 10 &&
    __builtin_offsetof(struct file_handle, owner) == 11 &&
    __builtin_offsetof(struct file_handle, stamp) == 12 &&
    __builtin_offsetof(struct files_state, ownership) == 370 + 16 * FILE_DESCRIPTOR_COUNT &&
    sizeof(struct file_ownership) == 4 * (FILE_DESCRIPTOR_COUNT + 1)) ? 1 : -1];
/* Own diagnostics; initialized explicitly, never part of a Human structure. */
volatile unsigned sharing_prompt_count, sharing_prompt_active;
volatile unsigned management_prompt_count, management_prompt_active;
volatile unsigned media_prompt_count, media_prompt_active, media_retry_count;
static struct file_read_recovery read_recovery;
static struct drive_state drives;
static struct assign_drive_table assignments;
/* Own resident DPBs retain a JOIN namespace or an unassigned source's
 * unacquired root cluster until the next successful CHDIR/reset9. */
static unsigned assignment_dpb_cached;
static struct file_volume_identity volume_identity;
#include "external_files_runtime.h"
static int hdd_file(const struct file_handle *);
int files_secondary_busy(void)
{ unsigned i;for(i=0;i<FILE_DESCRIPTOR_COUNT;i++){struct file_handle *f=file_lookup(FILES->handles,i);if(f && volume_identity_of(&volume_identity,f)==1)return 1;}return 0; }
static void boot_clean_reset(void);
static int boot_media_check(void)
{
    if(disk_media_boot_check() || disk_media_fs_flags(drives.mounted)) {
        boot_clean_reset();
        write_session_fail_io(WRITER,&FILES->volume,-13);return -13;
    }
    return 0;
}
static unsigned handle_drive(const struct file_handle *f)
{
    if(hdd_file(f))return 2;
    return identity_unit(volume_identity_of(&volume_identity,f));
}
/* Namespace cwd belongs to its visible drive, even while a JOIN routes I/O
 * to a different physical volume. Open descriptors retain their own unit. */
static const char *namespace_current(unsigned logical)
{
    unsigned unit;
    if(logical>=26) return "";
    unit=assign_drive_slot(&drives,logical);
    if(assignments.entry[unit].active==1) return assignments.entry[unit].current;
    {struct external_volume *v=external_by_unit(unit);if(v)return v->current;}
    return unit==drives.mounted ? FILES->current :
        unit==readonly_volume.unit ? readonly_volume.current : "";
}
static int translate_namespace(const char *name,char *translated,char *relative,
    int directory,unsigned *unit)
{
    unsigned logical=assign_input_logical(&drives,name);
    int mapped=assign_join_translate(&assignments,&drives,name,namespace_current(logical),
        translated,relative,directory,unit);
    return mapped ? mapped : assign_drive_translate(&assignments,&drives,name,
        translated,relative,directory);
}
static unsigned logical_path_unit(const char *name)
{
    char translated[PATH_INPUT_BYTES],relative[PATH_INPUT_BYTES];
    unsigned unit=assign_requested_path(&assignments,&drives,name);
    /* Syntax errors are reported by the subsequent resolver, retaining the
     * established ordinary-volume error ordering. Hidden sources stay invalid. */
    (void)translate_namespace(name,translated,relative,3,&unit);
    return unit;
}
static unsigned logical_drive_unit(unsigned requested)
{ return assign_requested_number(&assignments,&drives,requested); }
static int resolve_namespace_path(const struct file_volume *v,const char *current,
    const char *input,unsigned drive,char output[PATH_INPUT_BYTES],int directory)
{
    char translated[PATH_INPUT_BYTES],relative[PATH_INPUT_BYTES];
    unsigned unit=drive_requested(&drives,input);
    int mapped=translate_namespace(input,translated,relative,directory,&unit);
    if(mapped<0) return mapped;
    return path_resolve(v,mapped ? "" : current,mapped ? translated : input,
        drive,output,directory);
}
static int assigned_change_directory(const struct file_volume *v,const char *name,unsigned logical)
{
    char translated[PATH_INPUT_BYTES],relative[PATH_INPUT_BYTES];
    unsigned i;
    unsigned unit=assign_requested_path(&assignments,&drives,name);
    int status=translate_namespace(name,translated,relative,1,&unit);
    if(status<0) return status;
    status=path_directory(v,translated+3,0);
    if(status) return status;
    for(i=0;relative[i];++i) if(i>=60) return -13;
    if(assignments.entry[assign_drive_slot(&drives,logical)].active==1) {
        for(i=0;(assignments.entry[assign_drive_slot(&drives,logical)].current[i]=relative[i])!=0;++i) {}
        for(i=0;(assignments.entry[assign_drive_slot(&drives,logical)].physical[i]=translated[i+3])!=0;++i) {}
    } else {
        unsigned base=drives.physical[logical];
        char *visible=base==drives.mounted ? FILES->current : readonly_volume.current;
        char *physical=base==drives.mounted ? PHYSICAL_CURRENT : readonly_volume.physical;
        if(base!=drives.mounted && base!=readonly_volume.unit) return -15;
        {
            const unsigned char *entry;
            unsigned cluster=0;
            if(translated[3]) {
                status=file_find(v,translated+3,&entry);
                if(status) return status;
                cluster=fat_le16(entry+26);
            }
            status=dpb_encode(block_driver_dpb(base),base,relative,cluster,
                (unsigned long)fuman_block_header,
                builtin_dpb_next(base));
            if(status) return status;
            if(base!=unit) assignment_dpb_cached|=1U<<base;
            else assignment_dpb_cached&=~(1U<<base);
        }
        for(i=0;(visible[i]=physical[i]=relative[i])!=0;++i) {}
    }
    return 0;
}
/* Preflight every affected alias before disk mutation. The second pass
 * commits the same paths only after a successful rename in this single task. */
static int assigned_rename_current(unsigned unit,const char *old_path,
    const char *new_path,int commit)
{
    char next[PATH_INPUT_BYTES];
    unsigned logical,i;
    int status;
    for(logical=0;logical<26;++logical) {
        struct assign_drive_entry *entry=&assignments.entry[logical];
        if(entry->active!=1 || entry->unit!=unit) continue;
        status=path_rename_current_limit(entry->physical,old_path,new_path,next,
            PATH_INPUT_BYTES-3);
        if(status) return status;
        if(commit) for(i=0;(entry->physical[i]=next[i])!=0;++i) {}
    }
    return 0;
}
/* Resolve one supported volume; mutable calls then select its independent
 * writer/cache context. Logical CHGDRV never changes the boot identity. */
static void assigned_open_dpb(const char *name)
{
    unsigned logical=assign_input_logical(&drives,name);
    unsigned slot=assign_join_open_slot(&assignments,&drives,name,namespace_current(logical));
    if(slot<4) {
        dpb_word(block_driver_dpb(slot)+28,65535U);
        assignment_dpb_cached|=1U<<slot;
    }
}
static int lookup_volume(const char *name, struct file_volume **volume,
                         char **current, char **physical, unsigned *unit)
{
    unsigned requested=logical_path_unit(name);
    int status;
    *unit=requested;
    {struct external_volume *v=external_by_unit(requested);if(v){
        if(external_volume_check(v))return -13;
        *volume=&v->volume;*current=v->current;*physical=v->physical;return 0;
    }}
    if (requested==drives.mounted) {
        if(boot_media_check()) return -13;
        *volume=&FILES->volume; *current=FILES->current; *physical=PHYSICAL_CURRENT;
        return 0;
    }
    status=readonly_volume_prepare(requested);
    if (status) return status;
    *volume=&readonly_volume.volume; *current=readonly_volume.current;
    *physical=readonly_volume.physical;
    return 0;
}
static int readonly_open(const char *name, unsigned mode)
{
    char path[PATH_INPUT_BYTES], *current, *physical;
    struct file_volume *v;
    struct directory_slot slot;
    unsigned char entry[32];
    unsigned unit;
    int status;
    if (mode>2) return -12;
    if (!external_by_unit(logical_path_unit(name)) &&
        (logical_path_unit(name)!=readonly_volume.unit || readonly_volume.unit>=2)) return -15;
    status=lookup_volume(name,&v,&current,&physical,&unit);
    if (status) return status;
    status=resolve_namespace_path(v,physical,name,drive_logical(&drives,unit),path,0);
    if (status) return status;
    if (!*path) return -5;
    status=directory_edit_locate_open(v,path,*identity_cursor(namespace_identity(unit)),&slot,entry);
    if (status) return status;
    *identity_cursor(namespace_identity(unit))=(unsigned short)(slot.lba*32+slot.offset/32+1);
    if (entry[11]&8) return -5;
    if (mode && (entry[11]&1)) return -19;
    if (mode && (external_by_unit(unit) ? external_volume_prepare(external_by_unit(unit)) : secondary_write_prepare())) return -13;
    status=file_open_entry(v,FILES->handles,entry);
    if (status>=0) {
        unsigned id=FILES->handles[status].used;
        FILES->ownership.descriptor[status]=FILES->ownership.current;
        FILES->access[id]=(unsigned char)mode;
        FILES->locations[id]=(unsigned short)(slot.lba*32+slot.offset/32+1);
        file_metadata_bind(METADATA,FILES->handles,status,entry[11]);
        file_read_recovery_bind(&read_recovery,FILES->handles+status);
        file_name_cache_bind_entry(NAMES,FILES->handles,status,entry);
        volume_identity_bind(&volume_identity,FILES->handles,status,namespace_identity(unit));
    }
    return status;
}
#include "hdd_files_bridge.h"
static int mounted_path(const char *current, const char *name, char *out, int directory)
{
    int status = logical_path_unit(name)==drives.mounted ? 0 : -15;
    return status ? status : resolve_namespace_path(&FILES->volume, current, name,
                                         drive_logical(&drives,drives.mounted), out, directory);
}
#define WRITEBACK_SLOTS 32
#define WRITEBACK_FAT_SLOTS 4
static struct sector_writeback writeback_data;
static struct sector_writeback_slot writeback_slots[WRITEBACK_SLOTS] __attribute__((aligned(4)));
static unsigned char boot_prefetch[8192] __attribute__((aligned(4)));
/* Standalone host filesystem tests need no physical floppy prefetch. */
extern int disk_read_prefetch_supported(void) __attribute__((weak));
static struct pending_fat writeback_fat;
static struct pending_fat_item writeback_allocations[WRITEBACK_FAT_SLOTS];
/* Every demand/prefetch hardware access must recheck both IOCS status modes,
 * even while a core file READ reuses checks for resident clean pages. */
static void boot_clean_reset(void)
{
    if(secondary_writer_workspace)
        direct_clean_cache_reset(&secondary_writer_workspace->large_boot);
}
static int physical_boot_read(unsigned long lba,unsigned long count,unsigned char *out)
{
    int status;
    if(boot_media_check()) return -13;
    status=disk_read_sectors(lba,count,out);
    if(status) {boot_clean_reset();disk_media_read_failed(drives.mounted);}
    return status;
}
static int checked_boot_read(unsigned long lba,unsigned long count,unsigned char *out)
{
    /* Large resident hits share only the existing core READ scope. Every
     * physical miss still forces both IOCS checks in physical_boot_read. */
    if(secondary_writer_workspace && secondary_writer_workspace->large_boot.bytes) {
        if(disk_media_read_check(drives.mounted)) {
            boot_clean_reset();
            write_session_fail_io(WRITER,&FILES->volume,-13);return -13;
        }
        return direct_clean_cache_read_ahead_staged(&secondary_writer_workspace->large_boot,
            lba,count,out,physical_boot_read,
            disk_read_prefetch_supported && disk_read_prefetch_supported(),boot_prefetch);
    }
    return physical_boot_read(lba,count,out);
}
static int physical_boot_write(unsigned long lba,unsigned long count,const unsigned char *source)
{
    int status=disk_write_sectors(lba,count,source);
    if(status)boot_clean_reset();
    else if(secondary_writer_workspace)
        direct_clean_cache_cohere(&secondary_writer_workspace->large_boot,lba,count,source);
    return status;
}
static int buffered_read(unsigned long lba, unsigned long count, unsigned char *out)
{
    unsigned long i;
    if (lba > writeback_data.sectors || count > writeback_data.sectors - lba) return -13;
    for (i = 0; i < count; ++i) {
        if(disk_media_read_check(drives.mounted)) {
            boot_clean_reset();
            write_session_fail_io(WRITER,&FILES->volume,-13);return -13;
        }
        if(writeback_data.failed)return -13;
        if(secondary_writer_workspace &&
           direct_clean_cache_has(&secondary_writer_workspace->large_boot,lba+i)) {
            unsigned slot;
            const unsigned char *bytes=secondary_writer_workspace->large_boot.bytes+(lba+i)*1024UL;
            /* Pending dirty ownership takes precedence over clean backing.
             * Resident clean pages need neither small-LRU touch nor refill. */
            for(slot=0;slot<writeback_data.capacity;++slot)
                if(writeback_data.slots[slot].valid && writeback_data.slots[slot].dirty &&
                   writeback_data.slots[slot].lba==lba+i) {
                    bytes=writeback_data.slots[slot].bytes;break;
                }
            fuman_copy_forward(out+i*1024UL,bytes,1024);
            continue;
        }
        if (sector_writeback_read(&writeback_data, lba + i, out + i * 1024)) return -13;
    }
    return 0;
}
/* A miss never modifies the destination. Reject aliases with the complete
 * resident backing, including future sectors: the legacy scratch isolates them. */
static int resident_overlap(const unsigned char *out, unsigned n,
    const unsigned char *base, unsigned long bytes)
{
    unsigned long d=(unsigned long)out, b=(unsigned long)base;
    if (!base || !bytes) return 0;
    if (d > ~0UL - n) return 1;
    return d >= b ? d-b < bytes : b-d < n;
}
static int resident_file_copy(struct file_volume *v, file_u32 lba,
    unsigned offset, unsigned n, unsigned char *out)
{
    struct secondary_writer_workspace *w=secondary_writer_workspace;
    struct sector_writeback *overlay;
    struct direct_clean_cache *clean;
    const unsigned char *source=0;
    unsigned i;
    if(v!=&FILES->volume && v!=&readonly_volume.volume) return 0;
    if(!n || offset>=1024 || n>1024-offset || lba>=1232UL) return -13;
    if(v==&FILES->volume) {
        if(disk_media_read_check(drives.mounted)) {
            boot_clean_reset();write_session_fail_io(WRITER,&FILES->volume,-13);return -13;
        }
        if(writeback_data.failed) return -13;
        if(!w) return 0;
        overlay=&writeback_data;clean=&w->large_boot;
    } else {
        if(readonly_volume_read_check_media()) return -13;
        if(!w) return 0;
        if(secondary_write_failed()) return -13;
        overlay=&w->cache;clean=&w->large_secondary;
    }
    if(overlay->capacity && lba>=overlay->sectors) return -13;
    /* Conservatively protect all slots and both full-volume payloads, so a
     * destination cannot corrupt later slices or cache metadata either. */
    if(resident_overlap(out,n,(const unsigned char *)w,sizeof(*w)) ||
       resident_overlap(out,n,(const unsigned char *)writeback_slots,sizeof(writeback_slots)) ||
       resident_overlap(out,n,w->large_boot.bytes,DIRECT_CLEAN_BYTES) ||
       resident_overlap(out,n,w->large_secondary.bytes,DIRECT_CLEAN_BYTES)) return 0;
    for(i=0;i<overlay->capacity;++i)
        if(overlay->slots[i].dirty && overlay->slots[i].lba==lba)
            return 0; /* Existing provider owns dirty visibility and LRU touch. */
    if(v==&readonly_volume.volume) {
        if(overlay->lru) return 0;
        if(w->clean.capacity && w->clean.failed) {readonly_volume_cache_reset();return -13;}
    }
    if(!source && direct_clean_cache_has(clean,lba)) source=clean->bytes+lba*1024UL;
    if(!source) return 0;
    fuman_copy_forward(out,source+offset,n);
    return (int)n;
}
static int coherent_write(unsigned long lba, unsigned long count, const unsigned char *source)
{
    int status;
    if(boot_media_check()) return -13;
    status = physical_boot_write(lba, count, source);
    if (!status) sector_writeback_cohere(&writeback_data, lba, count, source);
    return status;
}
static int files_writeback_barrier(void)
{
    if(boot_media_check()) return -13;
    if (!FILES->volume.mounted) return files_write_failed() ? -13 : 0;
    return file_writeback_flush(&writeback_data, &writeback_fat, WRITER, &FILES->volume);
}
/* Select by stable open identity; CHGDRV never retargets an open stream. */
struct file_io_context {
    struct file_volume *volume;
    struct write_session *session;
    struct sector_writeback *cache;
    struct pending_fat *pending;
    unsigned secondary;
};
static void file_io_volume(struct file_io_context *c,unsigned secondary)
{
    c->secondary=secondary;
    if(external_by_id(secondary)) {
        struct external_volume *v=external_by_id(secondary);
        c->volume=&v->volume;c->session=&v->session;c->cache=&v->cache;c->pending=&v->pending;
    } else if(c->secondary) {
        c->volume=&readonly_volume.volume;
        c->session=&secondary_writer_workspace->session;
        c->cache=&secondary_writer_workspace->cache;
        c->pending=&secondary_writer_workspace->pending;
    } else {
        c->volume=&FILES->volume;c->session=WRITER;
        c->cache=&writeback_data;c->pending=&writeback_fat;
    }
}
static void file_io_select(struct file_io_context *c,const struct file_handle *f)
{ file_io_volume(c,volume_identity_of(&volume_identity,f)); }
static int namespace_path(const char *name,char *path,struct file_io_context *io,char **physical_out)
{
    struct file_volume *volume;
    char *current,*physical;
    unsigned unit;
    int status=lookup_volume(name,&volume,&current,&physical,&unit);
    if(status) return status;
    status=resolve_namespace_path(volume,physical,name,drive_logical(&drives,unit),path,0);
    if(status) return status;
    file_io_volume(io,namespace_identity(unit));
    if(physical_out) *physical_out=physical;
    return 0;
}
static int file_io_check(const struct file_io_context *c)
{ struct external_volume *v=external_by_id(c->secondary);return v?external_volume_check(v):c->secondary ? readonly_volume_check_media() : boot_media_check(); }
static int file_io_prepare(const struct file_io_context *c)
{ struct external_volume *v=external_by_id(c->secondary);return v?external_volume_prepare(v):c->secondary ? secondary_write_prepare() : files_write_prepare(); }
static int file_io_flush(const struct file_io_context *c)
{ struct external_volume *v=external_by_id(c->secondary);return v?external_volume_flush(v):c->secondary ? secondary_write_flush() : files_writeback_barrier(); }
extern void dos_disk_abort(void) __attribute__((noreturn));
static void media_ignore(void)
{
    while (console_peekkey()) (void)console_getkey();
    media_prompt_active = 1;
    ++media_prompt_count;
    console_puts("Invalid media. Abort <A> Retry <R> Ignore <I> ? ");
    for (;;) {
        unsigned key = (unsigned)console_getkey() & 255U;
        if (key == 'I' || key == 'i') break;
        if (key == 'A' || key == 'a') {
            media_prompt_active = 0;
            console_puts("\r\n");
            dos_disk_abort();
        }
        if (key == 'R' || key == 'r') {
            ++media_retry_count;
            console_puts("\r\nInvalid media. Abort <A> Retry <R> Ignore <I> ? ");
        }
    }
    media_prompt_active = 0;
    console_puts("\r\n");
}
static void management_abort(void)
{
    while (console_peekkey()) (void)console_getkey();
    management_prompt_active = 1;
    ++management_prompt_count;
    console_puts("Disk management area damaged. Abort <A> ? ");
    for (;;) {
        unsigned key = (unsigned)console_getkey() & 255U;
        if (key == 'A' || key == 'a') break;
    }
    management_prompt_active = 0;
    console_puts("\r\n");
    dos_disk_abort();
}
static void sharing_ignore(void)
{
    sharing_prompt_active = 1;
    ++sharing_prompt_count;
    console_puts("File sharing violation. Ignore <I> ? ");
    for (;;) {
        unsigned key = (unsigned)console_getkey() & 255U;
        /* In the observed sharing profile A/R leave the dialog active. */
        if (key == 'I' || key == 'i') break;
    }
    sharing_prompt_active = 0;
    console_puts("\r\n");
}
/* FX sessions are deliberately limited to boot-order A/B paths and canonical
 * CTTY. Stable FCBs and descriptor ownership remain shared, never copied. */
static int files_session_snapshot(struct file_session *s,int restore)
{
    unsigned i;int status;
    status=restore ? file_session_load_bindings(s,FILES->handles) :
        file_session_save_bindings(s,FILES->handles);
    if(status<0)return status;
    if(restore)drives.current=s->drive;else s->drive=drives.current;
#define SESSION_COPY(a,b,n) file_session_copy(restore?(void *)(a):(void *)(b),restore?(const void *)(b):(const void *)(a),n)
    SESSION_COPY(&FILES->input,&s->input,sizeof s->input);
    SESSION_COPY(FILES->current,s->cwd[0],64);
    SESSION_COPY(PHYSICAL_CURRENT,s->cwd[1],64);
    SESSION_COPY(readonly_volume.current,s->cwd[2],64);
    SESSION_COPY(readonly_volume.physical,s->cwd[3],64);
    for(i=0;i<2;++i)SESSION_COPY(block_driver_dpb(i)+28,s->dpb[i],66);
#undef SESSION_COPY
    return 0;
}
int files_session_is_current(unsigned task)
{return file_session_is_current(&file_sessions,task);}
int files_session_save(unsigned task)
{
    if(!file_sessions.count)return 0;
    { struct file_session *s=file_session_find(&file_sessions,task);
      if(s!=file_sessions.current)return 0;
      return files_session_snapshot(s,0); }
}
int files_session_load(unsigned task)
{
    struct file_session *s;int status;
    if(!file_sessions.count)return 0;
    s=file_session_find(&file_sessions,task);
    if(s==file_sessions.current)return 0;
    status=files_session_snapshot(s,1);
    if(!status)file_sessions.current=s;
    return status;
}
int files_session_create(unsigned task)
{
    struct file_session *s=0;unsigned i;int status,first=!file_sessions.count;
    if(!task||file_sessions.count==FILE_SESSION_LIMIT)return -4;
    if(file_session_find(&file_sessions,task)!=file_sessions.context)return -4;
    if(drives.current>=2||drives.mounted>=2||readonly_volume.unit>=2||
        !file_session_canonical_defaults(FILES->handles))return -1;
    for(i=0;i<26;++i)if(drives.physical[i]!=drive_default_physical(&drives,i)||assignments.entry[i].active)return -1;
    if(first){
        status=file_session_reserve(file_sessions.context,FILES->handles,&FILES->ownership,0);
        if(status<0)return status;
        status=files_session_snapshot(file_sessions.context,0);
        if(status<0){file_session_release(file_sessions.context,FILES->handles,&FILES->ownership);return status;}
    }
    for(i=1;i<FILE_SESSION_CONTEXTS;++i)if(!file_session_at(&file_sessions,i)->active){s=file_session_at(&file_sessions,i);break;}
    status=file_session_reserve(s,FILES->handles,&FILES->ownership,task);
    if(status>=0)status=files_session_snapshot(s,0);
    if(status<0){file_session_release(s,FILES->handles,&FILES->ownership);
        if(first)file_session_release(file_sessions.context,FILES->handles,&FILES->ownership);
        return status;}
    ++file_sessions.count;return 0;
}
int files_session_destroy(unsigned task)
{
    struct file_session *s;int status;
    if(!file_sessions.count)return 0;
    s=file_session_find(&file_sessions,task);
    if(s==file_sessions.context)return -1;
    if(file_sessions.current==s||file_sessions.count==1){
        status=files_session_snapshot(file_sessions.context,1);if(status<0)return status;
        file_sessions.current=file_sessions.context;
    }
    file_session_release(s,FILES->handles,&FILES->ownership);
    if(!--file_sessions.count)file_session_release(file_sessions.context,FILES->handles,&FILES->ownership);
    return 0;
}
void files_initialize(void) {
    unsigned i;
    file_sessions.count=0;file_sessions.current=file_sessions.context;
    for(i=0;i<FILE_SESSION_CONTEXTS;++i)file_session_at(&file_sessions,i)->active=0;
    for(i=0;i<DEVICE_RUNTIME_UNITS;++i){external_devices[i]=0;external_attached[i]=external_status[i]=0;}
    hdd_attempted=0;hdd_volume.mounted=0;hdd_volume.write=0;
#ifdef FUMAN_HDD_BOOT
    drive_initialize(&drives,boot_hdd_active()?FUMAN_HDD_UNIT:(*(volatile const unsigned short *)0x3000>>8)&3);
#else
    drive_initialize(&drives, (*(volatile const unsigned short *)0x3000 >> 8) & 3);
#endif
    block_driver_initialize();
    disk_media_initialize(drives.mounted);
    (void)disk_media_claim(drives.mounted);
    readonly_volume_initialize(drives.mounted);
    volume_identity_initialize(&volume_identity);
    sharing_prompt_count = sharing_prompt_active = 0;
    management_prompt_count = management_prompt_active = 0;
    media_prompt_count = media_prompt_active = media_retry_count = 0;
    file_read_recovery_reset(&read_recovery);
    sector_writeback_init(&writeback_data, writeback_slots, WRITEBACK_SLOTS, 77UL * 2 * 8,
                         checked_boot_read, physical_boot_write);
    sector_writeback_enable_lru(&writeback_data);
    if (disk_read_prefetch_supported && disk_read_prefetch_supported())
        sector_writeback_enable_prefetch(&writeback_data,boot_prefetch,8);
    pending_fat_init(&writeback_fat, writeback_allocations, WRITEBACK_FAT_SLOTS);
    write_session_init(WRITER);
    file_metadata_init(METADATA);
#ifdef __m68k__
    files_names_storage=0;
    hdd_open_files=0;
#else
    file_name_cache_init(NAMES);
#endif
    *LOOKUP_CURSOR = 0;
    for (i = 0; i <= FILE_DESCRIPTOR_COUNT; ++i) FILES->access[i] = 0, FILES->locations[i] = 0;
    FILES->current[0]=PHYSICAL_CURRENT[0]=0;
    FILES->volume.mounted=0;
    owned_file_initialize(FILES->handles,&FILES->ownership);
    file_ctty_initialize(&ctty_state,FILES->handles);
    console_read_reset(&FILES->input);
}
int files_prepare(void)
{
    if(boot_media_check()) return -13;
    if (write_session_blocked(WRITER)) return -13;
    /* Once writable, this snapshot belongs to the volume lifetime. Do not
     * overwrite its current FAT behind the writer with a one-copy reload. */
    if (WRITER->writer.ready) return FILES->volume.mounted ? 0 : -13;
    return file_mount(&FILES->volume, (const unsigned char *)0x2000,
        (unsigned char *)FUMAN_ROOT_BASE, (unsigned char *)FUMAN_FAT_BASE,
        (unsigned char *)FUMAN_SCRATCH_BASE, buffered_read);
}
int files_common_config_bytes(unsigned *bytes)
{
    struct common_config_parser parser;
    const unsigned char *entry;
    unsigned size, left, i, count;
    unsigned short cluster;
    int status;
    *bytes=0;
    status=files_prepare();
    if (status) return status;
    status=file_find(&FILES->volume,"CONFIG.SYS",&entry);
    if (status==-2) return 0;
    if (status) return status;
    if (entry[11]&0x18) return -14;
    size=(unsigned)entry[28]|((unsigned)entry[29]<<8)|
        ((unsigned)entry[30]<<16)|((unsigned)entry[31]<<24);
    cluster=fat_le16(entry+26);
    if (size && !file_read_chain_valid(&FILES->volume,cluster,size)) return -13;
    parser.used=parser.overflow=parser.ended=parser.bytes=parser.previous_cr=0;
    left=size;
    while (left) {
        if (FILES->volume.read(FILES->volume.layout.data_lba+cluster-2,1,
                              FILES->volume.scratch)<0) return -13;
        count=left<1024 ? left : 1024;
        for (i=0;i<count;++i) common_config_feed(&parser,FILES->volume.scratch[i]);
        left-=count;
        if (left) cluster=fat12_next(FILES->volume.fat,cluster);
    }
    common_config_finish(&parser);
    *bytes=parser.bytes;
    return 0;
}
/* One writer for the whole boot-volume lifetime, never reset by process exit. */
int files_write_failed(void) { return write_session_blocked(WRITER); }
int files_write_prepare(void)
{
    int status;
    if(boot_media_check()) return -13;
    status = write_session_prepare(WRITER, &FILES->volume,
        (const unsigned char *)0x2000, (unsigned char *)FUMAN_MIRROR_BASE,
        (unsigned char *)0x3600, coherent_write);
    if (!status) {
        fat_writer_enable_hint(&WRITER->writer);
        fat_writer_enable_recreate_release(&WRITER->writer);
        fat_writer_enable_create_residue(&WRITER->writer);
        fat_writer_enable_growth_residue(&WRITER->writer);
    }
    return status;
}
int files_reserve_clusters(unsigned long count, unsigned short tail, unsigned short *first)
{
    int status = files_write_prepare();
    if (!status) status = files_writeback_barrier();
    return status ? status : write_session_reserve(WRITER, &FILES->volume, count, tail, first);
}
int files_release_clusters(unsigned short first)
{
    int status = files_write_prepare();
    if (!status) status = files_writeback_barrier();
    return status ? status : write_session_release(WRITER, &FILES->volume, first);
}
static int stale_file(unsigned handle)
{
    struct file_handle *f = file_lookup(FILES->handles, handle);
    if(!f || f->first==FILE_DEVICE || hdd_file(f)) return 0;
    if(external_by_id(volume_identity_of(&volume_identity,f)))
        return external_volume_check(external_by_id(volume_identity_of(&volume_identity,f)));
    if(volume_identity_of(&volume_identity,f))
        return readonly_volume_check_media() || secondary_write_failed();
    return boot_media_check() || files_write_failed();
}
const struct file_volume *files_volume(void) { return &FILES->volume; }
int files_program_path(const char *name, char *canonical, unsigned *source_drive)
{
    if(hdd_path(name)){const char *leaf=hdd_leaf(name);unsigned i;if(!leaf || !*leaf)return -3;if(hdd_prepare())return -13;for(i=0;(canonical[i]=leaf[i])!=0;i++){}*source_drive=2;return 0;}
    struct file_volume *volume;
    char *current, *physical;
    unsigned unit;
    int status=lookup_volume(name,&volume,&current,&physical,&unit);
    if (!status) status=resolve_namespace_path(volume,physical,name,drive_logical(&drives,unit),canonical,0);
    if (!status) {
        unsigned logical=assign_input_logical(&drives,name);
        /* The public child PSP names the caller's namespace. Loading still
         * opens the original name through the physical resolver above. */
        if(logical<26 && (assignments.entry[assign_drive_slot(&drives,logical)].active==1 ||
            assign_join_namespace(&assignments,assign_drive_slot(&drives,logical)))) {
            status=path_normalize(namespace_current(logical),name,logical,canonical,0);
            if(!status) *source_drive=logical;
        } else *source_drive=drive_logical(&drives,unit);
    }
    return status;
}
extern void os_work_refresh(void) __attribute__((weak));
extern int os_work_memory_sync(void) __attribute__((weak));
void files_process_begin(unsigned process)
{ if(os_work_memory_sync)(void)os_work_memory_sync();
  FILES->ownership.current=process;if(os_work_refresh)os_work_refresh(); }
unsigned files_process_id(void) { return FILES->ownership.current; }
/* Scheduler selection is already serialized at an exception boundary. */
void files_task_process_select(unsigned process)
{ extern void os_work_task_select(unsigned) __attribute__((weak));
  FILES->ownership.current=process;
  if(os_work_task_select)os_work_task_select(process); }
int dos_hendsp(unsigned mode,unsigned position,const unsigned char *text)
{ return console_hendsp_control(mode,position,text,FILES->ownership.current); }
extern int memory_keep_pending(unsigned);
void files_process_finish(void)
{
    unsigned h;
    int error = 0;
    if(memory_keep_pending(FILES->ownership.current)) return;
    for (h = FILE_FIRST_HANDLE; h < FILE_DESCRIPTOR_COUNT; ++h)
        if (FILES->handles[h].used && !file_session_reserved(&file_sessions,h) && FILES->ownership.descriptor[h] == FILES->ownership.current) {
            if(file_ctty_dead_binding(FILES->handles,h)) FILES->ownership.descriptor[h]=0;
            else if (dos_close(h) < 0) error = 1;
        }
    if (error) console_puts("File close error\r\n");
}
void files_finish(void) {
    unsigned h;
    int error = 0;
    int keep = memory_keep_pending(FILES->ownership.current);
    files_process_finish();
    console_hendsp_finish(FILES->ownership.current,keep);
    /* Ordinary root EXIT closes aliases and restores canonical devices.
     * KEEPPR preserves the public standard bindings across the next RUN. */
    if (!keep)
        for (h = 0; h < FILE_FIRST_HANDLE; ++h)
            if (dos_close(h) < 0) error = 1;
    if (error) console_puts("File close error\r\n");
    files_process_begin(0);
    console_read_reset(&FILES->input);
}
int dos_open(const char *name, unsigned mode)
{
#ifdef __m68k__
    if (!NAMES) return -13;
#endif
    char path[PATH_INPUT_BYTES];
    unsigned kind, info;
    int status = file_device_name(name, &kind, &info);
    if(!status && device_runtime_name)status=device_runtime_name(name,&kind,&info);
    if (status < 0) return status;
    if (status) {
        if (mode > 2) return -12;
        status = file_open_device(FILES->handles, kind, info);
        if (status >= 0) {
            unsigned id = FILES->handles[status].used, i;
            FILES->ownership.descriptor[status] = FILES->ownership.current;
            volume_identity_bind(&volume_identity, FILES->handles, status, 0);
            FILES->access[id] = (unsigned char)mode;
            FILES->locations[id] = 0;
            file_metadata_bind(METADATA, FILES->handles, status, 0);
            file_read_recovery_bind(&read_recovery, FILES->handles + status);
            NAMES->moved[id] = 0;
            for (i = 0; i < 21; ++i) NAMES->value[id][i] = 0;
        }
        return status;
    }
    if(hdd_path(name))return hdd_open(name,mode);
    if(mode<=2) assigned_open_dpb(name);
    if (logical_path_unit(name)!=drives.mounted) return readonly_open(name,mode);
    status = mounted_path(PHYSICAL_CURRENT, name, path, 0);
    if (status) return status;
    if (!*path) return -5;
    if (mode <= 2) {
        struct directory_slot slot;
        unsigned char entry[32];
        status = directory_edit_locate_open(&FILES->volume, path, *LOOKUP_CURSOR, &slot, entry);
        if (status) return status;
        *LOOKUP_CURSOR = (unsigned short)(slot.lba * 32 + slot.offset / 32 + 1);
        if (entry[11] & 8) return -5; /* Public OPEN excludes volume labels. */
        if (mode && (entry[11] & 1)) return -19;
        status = file_open_entry(&FILES->volume, FILES->handles, entry);
        if (status >= 0) FILES->ownership.descriptor[status] = FILES->ownership.current;
        if (status >= 0) {
            unsigned id = FILES->handles[status].used;
            volume_identity_bind(&volume_identity, FILES->handles, status, 0);
            FILES->access[id] = (unsigned char)mode;
            file_metadata_bind(METADATA, FILES->handles, status, entry[11]);
            file_read_recovery_bind(&read_recovery, FILES->handles + status);
            file_name_cache_bind_entry(NAMES, FILES->handles, status, entry);
            FILES->locations[id] = (unsigned short)(slot.lba * 32 + slot.offset / 32 + 1);
        }
        return status;
    }
    return -12;
}
static int create_named_file(const char *name, unsigned attribute, unsigned exclusive)
{
#ifdef __m68k__
    if (!NAMES) return -13;
#endif
    char path[PATH_INPUT_BYTES];
    struct file_io_context io;
    unsigned kind, info;
    int status = file_device_name(name, &kind, &info);
    /* Human NUL CREATE rejects the reserved device instead of creating a
       directory entry, independently of the requested attribute word. */
    if (status < 0) return status;
    if (status && kind == FILE_DEVICE_NUL) return -13;
    status = namespace_path(name,path,&io,0);
    if (status) return status;
    if (!*path) return exclusive ? -13 : -5;
    if (attribute > 65535) return -12;
    if (exclusive) {
        struct directory_slot slot;
        unsigned char entry[32];
        status=directory_edit_locate(io.volume,path,&slot,entry);
        if(status && status!=-23) return status;
        if(!status && slot.exists) return -80;
    }
    {
        unsigned stamp;
        struct file_volume_scope scope;
        if (clock_now(&stamp) || file_io_prepare(&io) || file_io_flush(&io)) return -13;
        volume_scope_begin(&scope,&volume_identity,io.secondary,FILES->locations,METADATA->unlinked);
        status = (exclusive ? file_create_exclusive : file_create_live)(io.session, io.volume, FILES->handles, &FILES->ownership,
            FILES->access, scope.locations, scope.unlinked, path, attribute, stamp);
        if (status >= 0) {
            volume_identity_bind(&volume_identity, FILES->handles, status, io.secondary);
            file_metadata_bind(METADATA, FILES->handles, status, attribute ? attribute & 255 : 0x20);
            file_read_recovery_bind(&read_recovery, file_lookup(FILES->handles, status));
            file_name_cache_bind_path(NAMES, FILES->handles, status, path);
            file_name_cache_created(NAMES, FILES->handles, scope.locations, status);
        }
        volume_scope_finish(&scope,&volume_identity,io.secondary,FILES->locations,0);
        return status;
    }
}

int dos_create(const char *name,unsigned attribute)
{ return create_named_file(name,attribute,0); }
int dos_newfile(const char *name,unsigned attribute)
{ return create_named_file(name,attribute,1); }

int dos_lock(unsigned mode, unsigned handle, unsigned offset, unsigned length)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    /* The default local-volume reference rejects all observed live requests,
     * including invalid mode/range, without touching cursor, cache or media. */
    (void)mode; (void)offset; (void)length;
    return file_lock_result(FILES->handles,handle);
}
int dos_maketmp(char *name,unsigned attribute)
{
    unsigned length,leaf;
    int status=temporary_name_prepare(name,&length,&leaf);
    if(status) return status;
    for(;;) {
        status=dos_newfile(name,attribute);
        if(status!=-80) return status;
        if(!temporary_name_advance(name,length,leaf)) return -80;
    }
}

int dos_namests(const char *name, unsigned char *buffer)
{
    unsigned logical=assign_input_logical(&drives,name);
    unsigned drive = logical_path_unit(name);
    if(logical<26 && (assignments.entry[assign_drive_slot(&drives,logical)].active==1 || assign_join_namespace(&assignments,assign_drive_slot(&drives,logical))))
        return file_namests(name,namespace_current(logical),logical,buffer);
    return file_namests(name, drive == drives.mounted ? FILES->current : drive == readonly_volume.unit ? readonly_volume.current : external_by_unit(drive) ? external_by_unit(drive)->current : "", drive_logical(&drives,drive), buffer);
}

int dos_nameck(const char *name, unsigned char *buffer)
{
    unsigned logical=assign_input_logical(&drives,name);
    unsigned drive = logical_path_unit(name);
    if(logical<26 && (assignments.entry[assign_drive_slot(&drives,logical)].active==1 || assign_join_namespace(&assignments,assign_drive_slot(&drives,logical))))
        return file_namecheck(name,namespace_current(logical),logical,buffer);
    return file_namecheck(name, drive == drives.mounted ? FILES->current : drive == readonly_volume.unit ? readonly_volume.current : external_by_unit(drive) ? external_by_unit(drive)->current : "", drive_logical(&drives,drive), buffer);
}

int dos_rename(const char *old_name, const char *new_name)
{
#ifdef __m68k__
    if (!NAMES) return -13;
#endif
    char old_path[PATH_INPUT_BYTES], new_path[PATH_INPUT_BYTES], physical[PATH_CURRENT_BYTES];
    struct file_volume_scope scope;
    struct file_io_context io;
    char *current_physical;
    unsigned i,unit;
    int status = namespace_path(old_name,old_path,&io,&current_physical);
    if (status) return status;
    if(logical_path_unit(old_name)!=logical_path_unit(new_name)) return -15;
    status=resolve_namespace_path(io.volume,current_physical,new_name,
        drive_logical(&drives,identity_unit(io.secondary)),new_path,0);
    if (status) return status;
    if (!*old_path || !*new_path) return -19;
    status = path_rename_current(current_physical, old_path, new_path, physical);
    if (status) return status;
    unit=identity_unit(io.secondary);
    status=assigned_rename_current(unit,old_path,new_path,0);
    if(status) return status;
    if (file_io_prepare(&io) || file_io_flush(&io)) return -13;
    volume_scope_begin(&scope,&volume_identity,io.secondary,FILES->locations,METADATA->unlinked);
    status = file_rename_live(io.session, io.volume, FILES->handles, FILES->access,
        scope.locations, scope.unlinked, METADATA->dirty, NAMES->moved, old_path, new_path);
    volume_scope_finish(&scope,&volume_identity,io.secondary,FILES->locations,0);
    if (!status) {
        for(i=0;(current_physical[i]=physical[i])!=0;++i) {}
        (void)assigned_rename_current(unit,old_path,new_path,1);
    }
    return status;
}

int dos_delete(const char *name)
{
    char path[PATH_INPUT_BYTES];
    struct file_volume_scope scope;
    struct file_io_context io;
    int status=namespace_path(name,path,&io,0);
    if(status) return status;
    if(!*path) return -19;
    if(file_io_prepare(&io) || file_io_flush(&io)) return -13;
    volume_scope_begin(&scope,&volume_identity,io.secondary,FILES->locations,METADATA->unlinked);
    status=file_delete_live(io.session,io.volume,FILES->handles,FILES->access,
        scope.locations,scope.unlinked,METADATA->dirty,path);
    volume_scope_finish(&scope,&volume_identity,io.secondary,FILES->locations,METADATA->unlinked);
    return status;
}

int dos_fatchk(const char *name, unsigned long address, unsigned length)
{
    unsigned wide = (address & 0x80000000UL) != 0;
    unsigned char *buffer = (unsigned char *)(wide ? address & 0x00ffffffUL : address);
    struct file_volume *volume;
    const unsigned char *entry;
    char path[PATH_INPUT_BYTES], *current, *physical;
    unsigned unit, used = 0, limit = wide ? length & 65535U : 65536U;
    int status;
    if (limit < 2) return -14;
    status = lookup_volume(name, &volume, &current, &physical, &unit);
    if (status) return status;
    fatchk_emit(buffer, &used, limit, 2, drive_logical(&drives, unit) + 1U);
    status = resolve_namespace_path(volume, physical, name, drive_logical(&drives, unit), path, 0);
    if (status) return status;
    status = file_find(volume, path, &entry);
    if (status) return status;
    return file_fatchk_chain(volume, fat_le16(entry + 26), buffer, limit, wide);
}

int dos_chmod(const char *name,unsigned attribute)
{
    char path[PATH_INPUT_BYTES];
    struct file_io_context io;
    if(hdd_path(name))return hdd_chmod(name,attribute);
    int status=namespace_path(name,path,&io,0);
    if(status) return status;
    if(!*path) return attribute==0xffffU ? 0x10 : -12;
    if(attribute==0xffffU) {
        struct directory_slot slot;
        unsigned char entry[32];
        unsigned short *cursor=identity_cursor(io.secondary);
        status=directory_edit_locate_open(io.volume,path,*cursor,&slot,entry);
        if(status) return status;
        *cursor=(unsigned short)(slot.lba*32+slot.offset/32+1);
        return entry[11];
    }
    if(attribute>65535) return -12;
    if(file_io_prepare(&io) || file_io_flush(&io)) return -13;
    return file_attribute_set(io.session,io.volume,path,attribute);
}
/* A final dot component is rejected by these public mutation calls before
 * normalization; absolute names of the current directory have a distinct error. */
static int directory_dot_leaf(const char *name)
{
    const char *leaf = name;
    unsigned i;
    for (i = 0; name[i]; ++i) {
        if (human_name_lead((unsigned char)name[i]) && name[i+1]) ++i;
        else if (human_path_separator((unsigned char)name[i]) || name[i] == ':') leaf = name + i + 1;
    }
    return leaf[0] == '.' && (!leaf[1] || (leaf[1] == '.' && !leaf[2]));
}
int dos_mkdir(const char *name)
{
    char path[PATH_INPUT_BYTES];
    struct file_io_context io;
    char *physical;
    unsigned stamp;
    int status = namespace_path(name,path,&io,&physical);
    if (status) return status;
    if (!*path || directory_dot_leaf(name)) return -13;
    if (clock_now(&stamp) || file_io_prepare(&io) || file_io_flush(&io)) return -13;
    return directory_make(io.session, io.volume, path, stamp);
}
int dos_rmdir(const char *name)
{
    char path[PATH_INPUT_BYTES];
    struct file_io_context io;
    char *physical;
    int status = namespace_path(name,path,&io,&physical);
    if (status) return status;
    if (!*path || directory_dot_leaf(name)) return -13;
    if (file_io_prepare(&io) || file_io_flush(&io)) return -13;
    return directory_remove(io.session, io.volume, path, physical);
}
int dos_chdir(const char *name)
{
    if(file_sessions.count&&assign_input_logical(&drives,name)>=2)return -15;
    if(hdd_path(name)){const char *leaf=hdd_leaf(name);return !leaf?-3:*leaf && !(leaf[0]=='.' && !leaf[1])?-3:hdd_prepare();}
    struct file_volume *v;
    char *current,*physical;
    unsigned unit;
    const unsigned char *entry;
    char next_current[PATH_CURRENT_BYTES],next_physical[PATH_CURRENT_BYTES];
    unsigned i,cluster=0;
    int status=lookup_volume(name,&v,&current,&physical,&unit);
    unsigned logical=assign_input_logical(&drives,name);
    if(status) return status;
    if(logical<26 && (assignments.entry[assign_drive_slot(&drives,logical)].active==1 ||
        assign_join_namespace(&assignments,assign_drive_slot(&drives,logical))))
        return assigned_change_directory(v,name,logical);
    for(i=0;(next_current[i]=current[i])!=0;++i) {}
    for(i=0;(next_physical[i]=physical[i])!=0;++i) {}
    status=path_change_pair(v,next_current,next_physical,name,drive_logical(&drives,unit));
    if(status) return status;
    if(*next_physical) {
        status=file_find(v,next_physical,&entry);
        if(status) return status;
        cluster=fat_le16(entry+26);
    }
    /* Publish the directory and its own resident DPB together. A failed
     * lookup or path-boundary check leaves both previous views intact. */
    if(external_by_unit(unit))status=external_dpb(external_index(unit),device_runtime_dpb(external_index(unit)),next_physical,cluster);
    else status=dpb_encode(block_driver_dpb(unit),unit,next_physical,cluster,
        (unsigned long)fuman_block_header,
        builtin_dpb_next(unit));
    if(status) return status;
    assignment_dpb_cached&=~(1U<<unit);
    for(i=0;(current[i]=next_current[i])!=0;++i) {}
    for(i=0;(physical[i]=next_physical[i])!=0;++i) {}
    return 0;
}
int dos_curdir(unsigned drive, char *buffer)
{
    unsigned logical=assign_number_logical(&drives,drive),slot=assign_drive_slot(&drives,logical),i;
    if(slot>=26 || assignments.entry[slot].active==2) return -15;
    if(assignments.entry[slot].active==1) {
        for(i=0;(buffer[i]=assignments.entry[slot].current[i])!=0;++i) {}
        return 0;
    }
    drive=logical_drive_unit(drive);
    if(drive && external_by_unit(drive-1))return path_current(external_by_unit(drive-1)->current,drive,drive-1,buffer);
    if (drive==drives.mounted+1) return path_current(FILES->current,drive,drives.mounted,buffer);
    if (readonly_volume.unit<2 && drive==readonly_volume.unit+1)
        return path_current(readonly_volume.current,drive,readonly_volume.unit,buffer);
    if(drive>=3 && drive<=4) {buffer[0]=0;return 0;} /* Empty registered C/D metadata only. */
    return -15;
}

int dos_assign(unsigned mode,const char *name,char *other,unsigned flags)
{
    unsigned logical,slot,unit,physical;
    const char *current="";
    mode&=65535U;
    if(file_sessions.count&&mode)return -1;
    if(mode!=0 && mode!=1 && mode!=4) return -14;
    logical=assign_drive_name(name);
    if(logical>=26) return -14;
    slot=assign_drive_slot(&drives,logical);
    if(mode==4) {
        unsigned kind=assignments.entry[slot].active;
        unsigned source_unit=assignments.entry[slot].unit;
        int status=assign_drive_cancel(&assignments,slot,assign_drive_slot(&drives,drives.current));
        if(!status && kind==2) {
            if(source_unit==drives.mounted) FILES->current[0]=PHYSICAL_CURRENT[0]=0;
            else if(source_unit==readonly_volume.unit)
                readonly_volume.current[0]=readonly_volume.physical[0]=0;
            (void)dpb_encode(block_driver_dpb(source_unit),source_unit,"",65535U,
                (unsigned long)fuman_block_header,source_unit==3 ? 0xffffffffUL :
                (unsigned long)block_driver_dpb(source_unit+1));
            assignment_dpb_cached|=1U<<source_unit;
        }
        return status;
    }
    if(mode==1) {
        struct file_volume *volume;
        char *logical_current,*physical_current,path[PATH_INPUT_BYTES];
        int status;
        if(((flags&65535U)!=0x50 && (flags&65535U)!=0x60) ||
            logical==drives.current || assignments.entry[slot].active) return -14;
        status=lookup_volume(other,&volume,&logical_current,&physical_current,&unit);
        if(status) return status;
        if(unit==drives.mounted && (status=files_prepare())) return status;
        status=resolve_namespace_path(volume,physical_current,other,drive_logical(&drives,unit),path,1);
        if(status) return status==-3 ? -2 : status;
        if((flags&65535U)==0x60) {
            unsigned source_unit=slot;
            unsigned namespace_drive=assign_drive_slot(&drives,assign_input_logical(&drives,other));
            if(source_unit==unit) return -14;
            if(source_unit>=4) return -14;
            return assign_join_install(&assignments,slot,assign_drive_slot(&drives,drives.current),source_unit,
                namespace_drive,path);
        }
        return assign_drive_install(&assignments,slot,assign_drive_slot(&drives,drives.current),unit,unit,path);
    }
    if(assignments.entry[slot].active)
        return assign_drive_query_mapped(&assignments.entry[slot],&drives,other);
    physical=slot;
    if(physical==drives.mounted) current=FILES->current;
    else if(physical==readonly_volume.unit) current=readonly_volume.current;
    return assign_query_unmapped(logical,current,physical<4,other);
}
static const unsigned char *cached_name(unsigned handle)
{
    struct file_handle *f = file_lookup(FILES->handles, handle);
    if (!f || f->first == FILE_DEVICE || f->used > FILE_DESCRIPTOR_COUNT) return 0;
    return NAMES->value[f->used][0] ? NAMES->value[f->used] : 0;
}
int dos_filedate(unsigned handle, unsigned stamp)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    if(hdd_file(file_lookup(FILES->handles,handle)))return stamp?-12:(int)file_lookup(FILES->handles,handle)->stamp;
    struct file_io_context io;
    struct file_handle *f;
    if (stale_file(handle)) return -13;
    f = file_lookup(FILES->handles, handle);
    if (!stamp || !f) return file_date(FILES->handles, handle, stamp);
    file_io_select(&io,f);
    if (f->first == FILE_DEVICE) return 0; /* Public FILEDATE setter: no-op. */
    if (f->used > FILE_DESCRIPTOR_COUNT ||
        (FILES->access[f->used] != 1 && FILES->access[f->used] != 2)) return -12;
    if (NAMES->moved[f->used]) {
        /* Deleted streams still have a separate publication profile. */
        if (METADATA->unlinked[f->used]) return -12;
        if (file_io_prepare(&io) || file_io_flush(&io) || !file_chain_valid(io.volume, f)) return -13;
        sharing_ignore();
        f->stamp = stamp; /* Public cache changes even though the entry does not. */
        /* Public dirty WRITE -> move -> FILEDATE/Ignore does not prompt again
         * at CLOSE. The failed publication completes this dirty lifetime. */
        file_metadata_clear(METADATA, FILES->handles, handle);
        return 0;
    }
    if (METADATA->unlinked[f->used]) {
        int status = file_unlinked_rebound(io.session, io.volume, f, FILES->locations[f->used]);
        if (status == -12) {
            /* Ignore changes the open date, including a dirty deleted stream.
             * Data stays in the independent sector cache until CLOSE/FFLUSH;
             * clearing metadata dirty must neither publish nor flush it here. */
            status = file_unlinked_free_check(io.session, io.volume, f,
                FILES->locations[f->used], cached_name(handle));
            if (status) return status;
            sharing_ignore();
            f->stamp = stamp;
            file_metadata_clear(METADATA, FILES->handles, handle);
            return 0;
        }
        if (status) return status;
    }
    if (file_io_prepare(&io) || file_io_flush(&io)) return -13;
    {
        int status = file_stamp_commit_full_named(io.session, io.volume, FILES->handles,
            FILES->access, FILES->locations, handle, stamp, METADATA->attributes[f->used], cached_name(handle));
        if (!status) file_metadata_clear(METADATA, FILES->handles, handle);
        return status;
    }
}
int dos_conctrl(unsigned mode, unsigned first, unsigned second)
{
    static unsigned screen_mode;
    if(file_sessions.count&&mode==16)return -1;
    if (mode == 14)return console_function_control(first);
    if (mode == 16) {
        int previous=console_control_screen(first,&screen_mode,console_function_mode(),console_control_iocs);
        if((first&65535U)<=5)console_function_screen(screen_mode<2?96:64);
        return previous;
    }
    if (mode == 15)
        return console_control_region(first, second, console_function_mode()==3?32:31, console_region_size, console_control_iocs);
    return console_control_basic(mode, first, second, console_control_iocs);
}
int dos_legacy_consns(void)
{
    return file_output_sense(FILES->handles, 1, device_aux_sense, device_prn_sense);
}
int dos_prnsns(void)
{
    return file_output_sense(FILES->handles, 4, device_aux_sense, device_prn_sense);
}
int dos_cinsns(void)
{
    return file_aux_input_status(FILES->handles, 3, device_aux_input_sense);
}
int dos_coutsns(void)
{
    return file_output_sense(FILES->handles, 3, device_aux_sense, device_prn_sense);
}
void dos_kflush_input(void)
{
    struct file_handle *f = file_lookup(FILES->handles, 0);
    if (f && f->first == FILE_DEVICE && f->stamp == FILE_DEVICE_CON)
        console_flush_input(&FILES->input);
}
int dos_ioctrl(unsigned mode, unsigned handle)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    struct file_handle *f=file_lookup(FILES->handles,handle);
    /* Foreign character devices currently dispatch raw READ/WRITE only. */
    if(dynamic_character(f) && mode>=2)return -1;
    int status=file_ioctrl(FILES->handles,mode,handle,handle_drive(f));
    if(!mode && status>=0 && f && f->first!=FILE_DEVICE &&
       f->used<=FILE_DESCRIPTOR_COUNT && METADATA->dirty[f->used]) status|=0x40;
    return status;
}
int dos_ioctrl_set(unsigned handle, unsigned value)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    struct file_handle *f=file_lookup(FILES->handles,handle);
    int status=file_ioctrl_set(FILES->handles,handle,value,handle_drive(f));
    if(status>=0 && f && f->first!=FILE_DEVICE &&
       f->used<=FILE_DESCRIPTOR_COUNT && METADATA->dirty[f->used]) status|=0x40;
    return status;
}
static int close_metadata(unsigned handle)
{
    if(hdd_file(file_lookup(FILES->handles,handle)))return 0;
    struct file_io_context io;
    struct file_handle *f = file_lookup(FILES->handles, handle);
    file_io_select(&io,f);
    if(f && f->first!=FILE_DEVICE) {
        unsigned unit=identity_unit(io.secondary);
        unsigned already_lost=disk_media_lost(unit);
        if(file_io_check(&io)) {
            METADATA->dirty[f->used]=0;
            return already_lost ? 0 : -13;
        }
    }
    if (f && f->first != FILE_DEVICE && f->used <= FILE_DESCRIPTOR_COUNT && METADATA->dirty[f->used]) {
        int shared = NAMES->moved[f->used] && !METADATA->unlinked[f->used];
        if (!io.volume->mounted || write_session_blocked(io.session)) {
            METADATA->dirty[f->used] = 0;
            return 0; /* Resource release after a prior physical I/O failure. */
        }
        if (METADATA->unlinked[f->used]) {
            /* A valid reallocated slot/first retains the existing rebound
             * metadata behavior. A freed/tombstoned stream must not recreate
             * an entry when its delayed metadata is ignored. */
            int status = file_unlinked_rebound(io.session, io.volume, f, FILES->locations[f->used]);
            if (status == -13) {
                METADATA->dirty[f->used] = 0;
                return status;
            }
            shared = status != 0;
        }
        if (shared) {
            sharing_ignore();
            METADATA->dirty[f->used] = 0;
            return file_io_flush(&io);
        }
    }
    if (f && f->first != FILE_DEVICE && io.volume->mounted && !write_session_blocked(io.session)) {
        int status = file_io_flush(&io);
        if (status) { METADATA->dirty[f->used] = 0; return status; }
    }
    return file_metadata_close_full_named(METADATA, io.session, io.volume, FILES->handles,
        FILES->access, FILES->locations, handle, clock_now, cached_name(handle));
}
int dos_close(unsigned handle)
{
    int status;
    if(file_session_reserved(&file_sessions,handle))return -4;
    status = close_metadata(handle);
    int released = owned_file_close(FILES->handles, &FILES->ownership, handle);
    return status ? status : released;
}
int dos_dup0(unsigned source,unsigned target)
{ return file_sessions.count ? -1 : file_ctty_dup0(FILES->handles,source,target); }
int dos_dup(unsigned handle) { if(file_session_reserved(&file_sessions,handle))return -4; return owned_file_dup(FILES->handles, &FILES->ownership, handle); }
int dos_dup2(unsigned source, unsigned target)
{
    int status;
    if(file_session_reserved(&file_sessions,source)||file_session_reserved(&file_sessions,target))return -4;
    if (source >= FILE_DESCRIPTOR_COUNT) return -4;
    if (!file_lookup(FILES->handles, source)) return -6;
    if (target >= FILE_DESCRIPTOR_COUNT) return -4;
    if (source != target && file_lookup(FILES->handles, target)) {
        status = close_metadata(target);
        if (status) {
            owned_file_close(FILES->handles, &FILES->ownership, target);
            return status;
        }
    }
    return owned_file_dup2(FILES->handles, &FILES->ownership, source, target);
}
int dos_fgetc(unsigned handle)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    struct file_handle *hf=file_lookup(FILES->handles,handle);if(hdd_file(hf)){unsigned char byte;int n=hdd_transfer(hf,&byte,1,0);return n==1?byte:n?n:-1;}
    if(dynamic_character(hf)) {
        unsigned char byte;int n;
        if(FILES->access[hf->used]==1)return -12;
        n=device_runtime_char(hf->stamp,4,&byte,1);return n==1?byte:n?n:-1;
    }
    if(stale_file(handle)) return -13;
    struct file_handle *f = file_lookup(FILES->handles, handle);
    struct file_volume *volume=identity_volume(volume_identity_of(&volume_identity,f));
    if (f && METADATA->unlinked[f->used]) {
        unsigned char byte;
        int status = file_unlinked_read(volume, f, &byte, 1);
        return status == 1 ? byte : status ? status : -1;
    }
    if (f && f->first == FILE_DEVICE && f->stamp == FILE_DEVICE_AUX)
        return device_aux_getchar();
    /* Public FGETC is raw on both input and output CON endpoints, including
       aliases resolved by file_lookup. Cooked READ also accepts OPEN(CON). */
    if (f && f->first == FILE_DEVICE &&
        ((f->size & ~32U) == 0x80c1 ||
         (f->size & ~32U) == 0x80c2 ||
         (f->size & ~32U) == 0x80c3)) return dos_console_fgetc();
    return file_getc(volume, FILES->handles, handle);
}
int dos_read(unsigned handle, unsigned char *destination, unsigned count)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    struct file_handle *f;
    struct file_volume *volume;
    /* Public zero READ bypasses even bad/closed handle validation. */
    if (!count) return 0;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(FILES->handles, handle);
    if (!f) return -6;
    if(dynamic_character(f)) {
        if(FILES->access[f->used]==1)return -12;
        return device_runtime_char(f->stamp,4,destination,count);
    }
    if(hdd_file(f))return hdd_transfer(f,destination,count,0);
    if(stale_file(handle)) return -13;
    volume=identity_volume(volume_identity_of(&volume_identity,f));
    if (METADATA->unlinked[f->used] && f->size > 1024 && f->position < 1024 &&
        count >= 1024 - f->position && f->first >= 2 &&
        f->first <= volume->layout.cluster_limit &&
        fat12_next(volume->fat, f->first) == 0) {
        int status = file_unlinked_boundary_prepare(volume, f, destination, count);
        if (status) return status;
        management_abort();
    }
    if (METADATA->unlinked[f->used])
        return file_unlinked_read(volume, f, destination, count);
    if (f->first == FILE_DEVICE && f->stamp == FILE_DEVICE_AUX) {
        unsigned i;
        for (i = 0; i < count; ++i) destination[i] = (unsigned char)device_aux_getchar();
        return (int)count;
    }
    if (f->first == FILE_DEVICE &&
        (f->size == 0x80c2 || f->size == 0x80e1 ||
         f->size == 0x80e2 || f->size == 0x80e3))
        return dos_console_read_raw(destination, count);
    if (file_console_input(FILES->handles, handle)) return dos_console_read(&FILES->input, destination, count);
    {
        int released = file_recreate_read_v2(volume, FILES->handles, handle, destination,
            count, NAMES->moved[f->used], FILES->access[f->used], METADATA->unlinked[f->used]);
        if (released == FILE_RECREATE_READ_MANAGEMENT) management_abort();
        if (released != FILE_RECREATE_READ_OTHER) return released;
        struct disk_media_read_scope saved_scope;
        int result;
        /* stale_file above is an unconditional mandatory physical status pair.
         * Only this core read is scoped; exception/recovery paths stay outside. */
        if(f->first!=FILE_DEVICE)disk_media_read_enter(handle_drive(f),&saved_scope);
        result = file_read_snapshot_with_copy(volume, FILES->handles, handle, destination, count,
                                   FILES->locations[f->used], resident_file_copy);
        if(f->first!=FILE_DEVICE)disk_media_read_leave(&saved_scope);
        if (result != FILE_READ_MISSING_SUFFIX) {
            if (result > 0) file_read_recovery_bind(&read_recovery, f);
            return result;
        }
        result = (int)file_read_recovery_read(&read_recovery, f, destination, count);
        if (result) return result;
        /* The initial error action profile is READ1. A previously ignored
         * block can subsequently supply its remaining zero bytes. */
        if (count != 1) return -13;
        media_ignore();
        file_read_recovery_mark(&read_recovery, f);
        return (int)file_read_recovery_read(&read_recovery, f, destination, count);
    }
}
/* A permission query must never issue WRITE(0), which truncates files. */
int dos_output_access(unsigned handle)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    struct file_handle *f;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(FILES->handles, handle);
    if (!f) return -6;
    if(dynamic_character(f))
        return FILES->access[f->used]==1 || FILES->access[f->used]==2 ? 0 : -12;
    if (f->first == FILE_DEVICE)
        return file_device_output_check(f, FILES->access[f->used]);
    if (f->used > FILE_DESCRIPTOR_COUNT ||
        (FILES->access[f->used] != 1 && FILES->access[f->used] != 2)) return -12;
    if(stale_file(handle)) return -13;
    if(hdd_file(f))return hdd_volume.mounted?0:-13;
    {
        struct file_volume *v=identity_volume(volume_identity_of(&volume_identity,f));
        return v->mounted && file_chain_valid(v,f) ? 0 : -13;
    }
}
int dos_fflush(void)
{
    unsigned i;int external_status=0;
    int boot_status=files_writeback_barrier();
    int other_status=secondary_write_flush();
    for(i=0;i<DEVICE_RUNTIME_UNITS;++i)if(external_attached[i]&&external_volume_flush(external_devices[i]))external_status=-13;
    return boot_status ? boot_status : other_status ? other_status : external_status;
}
int dos_write(unsigned handle, const unsigned char *source, unsigned count)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    struct file_io_context io;
    struct file_handle *f = file_lookup(FILES->handles, handle);
    int status;
    if(hdd_file(f))return hdd_transfer(f,(void *)source,count,1);
    if (file_null_device(f)) {
        status = dos_output_access(handle);
        return status ? status : (int)count; /* NUL consumes without touching source or disk. */
    }
    if (f && f->first == FILE_DEVICE) {
        unsigned i;
        status = dos_output_access(handle);
        if (status) return status;
        if(dynamic_character(f))return device_runtime_char(f->stamp,8,(void *)source,count);
        if (f->stamp == FILE_DEVICE_AUX || f->stamp == FILE_DEVICE_PRN) {
            for (i = 0; i < count; ++i) {
                if (f->stamp == FILE_DEVICE_AUX) device_aux_putchar(source[i]);
                else device_prn_putchar(source[i]);
            }
            return (int)count;
        }
        return dos_console_write(source, count);
    }
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    if (!f) return -6;
    file_io_select(&io,f);
    if (FILES->access[f->used] != 1 && FILES->access[f->used] != 2) return -12;
    if (file_io_check(&io) || !io.volume->mounted) return -13;
    /* Public legacy empty first0: OPEN/EOF are valid, but positive WRITE
     * returns -25 without allocating. Keep zero-count behavior separate. */
    if (count && !f->first) return -25;
    if (METADATA->unlinked[f->used]) {
        if (count) {
            if (file_io_prepare(&io)) return -13;
            status = file_deferred_unlinked_write(io.session, io.volume, io.cache,
                io.pending, f, FILES->locations[f->used], cached_name(handle), source, count);
            if (status == FILE_DEFERRED_FULL) {
                if (file_io_flush(&io)) return -13;
                status = file_deferred_unlinked_write(io.session, io.volume, io.cache,
                    io.pending, f, FILES->locations[f->used], cached_name(handle), source, count);
            }
            if (status == FILE_DEFERRED_FULL) return -12;
            if (status > 0) file_metadata_mark(METADATA, FILES->handles, handle);
            return status;
        }
        /* Keep the pre-existing bounded zero-count profile separate. */
        if (f->position >= 1024) return -12;
        status = file_unlinked_rebound(io.session, io.volume, f, FILES->locations[f->used]);
        if (status) return status;
    }
    if (!file_chain_valid(io.volume, f)) return -13;
    /* Positive WRITE is -25 on a volume stream. Human3.02 WRITE(0) on
     * that stream enters its disk-error prompt; use the same bounded refusal
     * here rather than interpreting cluster0 as a mutable data chain. */
    if (METADATA->attributes[f->used] & 8) return -25;
    /* In-place data WRITE completes before the observed close-time sharing
     * dialogue. Allocation/truncation combinations still need public tests. */
    if (NAMES->moved[f->used] && (!count || f->position > f->size ||
        count > f->size - f->position)) return -12;
    if (count && f->position < f->size && count <= f->size - f->position &&
        count <= 3072 - (f->position & 1023) &&
        ((f->size & 1023) || count < f->size - f->position) &&
        (!NAMES->moved[f->used] || (!f->position && count == 1 && f->size <= 1024))) {
        if (file_io_prepare(&io)) return -13;
        status = (NAMES->moved[f->used] ? file_deferred_moved_write :
            file_deferred_renamed_write)(io.session, io.volume, io.cache,
            f, FILES->locations[f->used], cached_name(handle), source, count);
        if (status == FILE_DEFERRED_FULL) {
            if (file_io_flush(&io)) return -13;
            status = (NAMES->moved[f->used] ? file_deferred_moved_write :
            file_deferred_renamed_write)(io.session, io.volume, io.cache,
                f, FILES->locations[f->used], cached_name(handle), source, count);
        }
        if (status != FILE_DEFERRED_SKIP) {
            if (status > 0) file_metadata_mark(METADATA, FILES->handles, handle);
            return status == FILE_DEFERRED_FULL ? -12 : status;
        }
    }
    if (file_io_prepare(&io) || file_io_flush(&io)) return -13;
    if (!count && f->position == f->size) status = 0;
    else if (!count) status = file_truncate(io.session, io.volume, FILES->handles, FILES->access,
        FILES->locations, handle);
    else status = file_grow_write(io.session, io.volume, FILES->handles, FILES->access,
        FILES->locations, handle, source, count);
    if (status > 0 || (!count && !status))
        file_metadata_mark(METADATA, FILES->handles, handle);
    return status;
}
/* Public high-level output probes observe one status query before WRITE(1).
 * READ/flow control, busy/error handling and redirection have separate profiles. */
int dos_cominp(void)
{
    struct file_handle *f = file_lookup(FILES->handles, 3);
    if (f && f->first == FILE_DEVICE && f->stamp == FILE_DEVICE_AUX)
        device_aux_input_sense();
    return dos_fgetc(3);
}
int dos_comout(unsigned character)
{
    unsigned char byte = (unsigned char)character;
    struct file_handle *f = file_lookup(FILES->handles, 3);
    if (f && f->first == FILE_DEVICE && f->stamp == FILE_DEVICE_AUX)
        device_aux_sense();
    return dos_write(3, &byte, 1);
}
int dos_prnout(unsigned character)
{
    unsigned char byte = (unsigned char)character;
    struct file_handle *f = file_lookup(FILES->handles, 4);
    if (f && f->first == FILE_DEVICE && f->stamp == FILE_DEVICE_PRN)
        device_prn_sense();
    return dos_write(4, &byte, 1);
}

int dos_seek(unsigned handle, int offset, unsigned mode)
{
    if(file_session_reserved(&file_sessions,handle))return -4;
    return stale_file(handle) ? -13 : file_seek(FILES->handles, handle, offset, mode);
}

int dos_files(unsigned char *result, const char *pattern, unsigned attribute)
{
    if(hdd_path(pattern))return hdd_search(result,pattern,attribute);
    struct file_volume *v;
    char *current,*physical,translated[PATH_INPUT_BYTES],relative[PATH_INPUT_BYTES];
    unsigned unit;
    int status=lookup_volume(pattern,&v,&current,&physical,&unit);
    if (status) return status;
    status=translate_namespace(pattern,translated,relative,3,&unit);
    if(status<0) return status;
    if(status) pattern=translated;
    status=file_search_path(v,result,pattern,physical,drive_logical(&drives,unit),attribute,
                           external_by_unit(unit)?*(volatile const unsigned int *)0x301c+1U:
                           disk_media_search_token(unit,*(volatile const unsigned int *)0x301c+1U));
    if (!status && external_by_unit(unit))result[0]=(unsigned char)(0x80+external_index(unit));
    else if (!status && unit!=drives.mounted) result[0]='T';
    return status;
}
int dos_dskfre(unsigned drive, unsigned char *buffer)
{
    int status;
    drive=logical_drive_unit(drive);
    if(drive && external_by_unit(drive-1)) {
        struct external_volume *v=external_by_unit(drive-1);
        if(external_volume_check(v))return -13;
        return file_disk_space(&v->volume,drive,drive-1,buffer);
    }
    if (drive==drives.mounted+1) {
        if (files_write_failed()) return -13;
        return file_disk_space(&FILES->volume,drive,drives.mounted,buffer);
    }
    if (!drive || drive>26) return -15;
    status=readonly_volume_prepare(drive-1);
    return status ? status : file_disk_space(&readonly_volume.volume,drive,drive-1,buffer);
}
unsigned files_boot_drive(void)
{return drive_logical(&drives,drives.mounted);}
int dos_curdrv(void)
{
    return (int)drives.current;
}
int dos_drvxchg(unsigned old,unsigned next)
{
    if(file_sessions.count)return -1;
    return drive_exchange(&drives,old,next);
}
static int drive_control_flush(unsigned unit)
{
    return unit==drives.mounted ? files_writeback_barrier() : secondary_write_flush();
}
int dos_drvctrl(unsigned mode)
{
    struct drive_control_volume v;
    unsigned command=(mode>>8)&255U, drive, unit;
    int secondary;
    unsigned logical=assign_number_logical(&drives,mode&255U),slot=assign_drive_slot(&drives,logical);
    if(logical<26 && external_by_unit(slot))return command?-1:external_volume_check(external_by_unit(slot))?-1:2;
    if(logical==2 && !hdd_prepare())return command?-1:2;
    if(logical<26 && assignments.entry[slot].active==2) return -15;
    if (!command) {
        if(logical<26 && assignments.entry[slot].active)
            return disk_drive_status(assignments.entry[slot].unit,0);
        return drive_control_status(&drives,mode,disk_drive_status);
    }
    if ((command<1 || command>4) && command!=9 && command!=10) return -1;
    drive=logical_drive_unit(mode&255U);
    if (!drive || drive>2U) return -15; /* Filesystem controls selected for A/B. */
    unit=drive-1U;
    secondary=unit!=drives.mounted;
    if (secondary && unit!=readonly_volume.unit) return -15;
    if (command<=4) {
        int result=drive_control_action(unit,command,
            command==1 ? volume_identity_drive_busy(&volume_identity,FILES->handles,
                (unsigned)secondary) : 0,drive_control_flush,disk_drive_control);
        if(command==1 && result>=0 && !(result&2)) disk_media_removed(unit);
        return result;
    }
    v.unit=unit;
    v.current=secondary ? readonly_volume.current : FILES->current;
    v.physical=secondary ? readonly_volume.physical : PHYSICAL_CURRENT;
    v.writer=secondary ? (secondary_writer_workspace ?
        &secondary_writer_workspace->session.writer : 0) : &WRITER->writer;
    v.dpb=block_driver_dpb(unit);
    v.driver=(unsigned long)fuman_block_header;
    v.next=unit==3U ? 0xffffffffUL : (unsigned long)block_driver_dpb(unit+1U);
    if(logical<26 && assignments.entry[slot].active==1) {
        int result=assign_drive_reset_current(&assignments.entry[slot],command,
            command==9 ? volume_identity_drive_busy(&volume_identity,FILES->handles,
                (unsigned)secondary) : 0);
        if(result) return result;
        /* Rewind the shared allocation hint, retaining the physical cwd/DPB. */
        return drive_control_reset(&v,10,0,disk_drive_status);
    }
    {
        int result=drive_control_reset(&v,command,command==9 ?
            volume_identity_drive_busy(&volume_identity,FILES->handles,(unsigned)secondary) : 0,
            disk_drive_status);
        if(command==9 && result>=0) assignment_dpb_cached&=~(1U<<unit);
        return result;
    }
}
int dos_chgdrv(unsigned drive)
{
    unsigned logical=drive&255U,slot=assign_drive_slot(&drives,logical);
    if(file_sessions.count&&logical>=2)return -15;
    if(logical<26 && external_by_unit(slot)){drives.current=logical;return 26;}
    if(logical==2 && !hdd_prepare()){drives.current=2;return 26;}
    if(logical<26 && assignments.entry[slot].active==2) return (int)logical;
    if(logical<26 && assignments.entry[slot].active==1) {drives.current=logical;return 26;}
    return drive_change(&drives, drive);
}
static int raw_boot_read(unsigned long lba,unsigned long count,unsigned char *out)
{
    if(boot_media_check()) return -13;
    return disk_read_sectors(lba,count,out);
}
int dos_diskred(unsigned char *destination, unsigned drive, unsigned long sector,
    unsigned long count)
{
    unsigned current;
    int status;
    int (*read_sectors)(unsigned long,unsigned long,unsigned char *);
    drive=logical_drive_unit(drive);
    if (!drive || drive>26) return -15;
    current=drive-1;
    if (current==drives.mounted) read_sectors=raw_boot_read;
    else if (current==readonly_volume.unit && current<2) read_sectors=readonly_volume_read_sectors;
    else return -15;
    status=raw_disk_read_check(destination,drive,current,sector,count,read_sectors);
    if (status) return status;
    if(disk_media_fs_flags(current))
        return files_block_read(current,sector,count,destination);
    if ((current==drives.mounted ? files_writeback_barrier() : secondary_write_flush())) return -13;
    return raw_disk_read(destination,drive,current,sector,count,read_sectors);
}
int dos_diskwrt(const unsigned char *source,unsigned drive,unsigned long sector,
    unsigned long count)
{
    drive=logical_drive_unit(drive);
    if(!drive || drive>26) return -15;
    return raw_disk_write(source,drive-1,sector,count,files_block_write);
}
int dos_nfiles(unsigned char *result)
{
    if(result[0]>=0x80 && result[0]<0x80+DEVICE_RUNTIME_UNITS){
        unsigned index=result[0]-0x80;int status;struct external_volume *v=external_devices[index];
        if(!external_attached[index] || external_volume_check(v))return -13;
        result[0]='S';status=file_search_next(&v->volume,result,*(volatile const unsigned int *)0x301c+1U);result[0]=(unsigned char)(0x80+index);return status;
    }
    if(result[0]=='H')return hdd_search_next(result);
    int status;
    unsigned unit=result[0]=='T' ? readonly_volume.unit : drives.mounted;
    unsigned token;
    if((result[0]=='T' ? readonly_volume_check_media() : boot_media_check())) return -13;
    token=disk_media_search_token(unit,*(volatile const unsigned int *)0x301c+1U);
    if(result[0]!='T') return file_search_next(&FILES->volume,result,token);
    result[0]='S';status=file_search_next(&readonly_volume.volume,result,token);result[0]='T';
    return status;
}

/* A real resident own descriptor accompanies every successful public DPB. */
int dos_getdpb(unsigned drive,unsigned char *out)
{
    unsigned requested=dpb_drive(drive,drives.current),slot,unit,cluster=0;
    unsigned char *resident;
    const unsigned char *entry,*boot;
    struct file_volume *volume;
    char *physical;
    int status;
    slot=requested<26 ? assign_drive_slot(&drives,requested) : requested;
    dpb_word(out+2,'A'+slot);
    if(requested>=26 || assignments.entry[slot].active) return -15;
    unit=slot;
    if(external_by_unit(unit)) {
        unsigned index=external_index(unit);struct external_volume *v=external_devices[index];
        if(external_volume_check(v))return -13;
        if(*v->physical){status=file_find(&v->volume,v->physical,&entry);if(status)return status;cluster=fat_le16(entry+26);}
        status=external_dpb(index,device_runtime_dpb(index),v->physical,cluster);
        if(!status)external_dpb_copy(index,out,requested);
        return status;
    }
    if(unit>=4) return -15;
    if(unit>=2 && unit!=drives.mounted) {
        /* Registered empty C/D units expose initial public metadata only. */
        status=dpb_encode(out,unit,"",65535U,(unsigned long)fuman_block_header,
            builtin_dpb_next(unit));
        if(!status) out[0]=(unsigned char)requested;
        return status;
    }
    if(unit==drives.mounted) {
        if(boot_media_check()) return -13;
        volume=&FILES->volume;physical=PHYSICAL_CURRENT;
    } else {
        status=readonly_volume_prepare(unit);
        if(status) return status;
        volume=&readonly_volume.volume;physical=readonly_volume.physical;
    }
    if(unit==drives.mounted && (status=files_prepare())) return status;
    boot=unit==drives.mounted ? (const unsigned char *)0x2000 : readonly_volume.boot;
    /* A different BPB needs its own public geometry comparison. Never use
     * the DPB's public cluster count as a filesystem allocation bound. */
    if(fat_le16(boot+19)!=1232 || boot[21]!=254 ||
       volume->layout.fat_lba!=1 || volume->layout.root_lba!=5 ||
       volume->layout.data_lba!=11 || volume->layout.root_entries!=192) return -13;
    resident=block_driver_dpb(unit);
    if(assignment_dpb_cached&(1U<<unit)) cluster=((unsigned)resident[28]<<8)|resident[29];
    else if(*physical) {
        status=file_find(volume,physical,&entry);
        if(status) return status;
        if(!(entry[11]&16)) return -13;
        cluster=fat_le16(entry+26);
    }
    status=dpb_encode(out,unit,physical,cluster,(unsigned long)fuman_block_header,
        builtin_dpb_next(unit));
    if(!status) out[0]=(unsigned char)requested;
    if(!status) dpb_encode(resident,unit,physical,cluster,(unsigned long)fuman_block_header,
        builtin_dpb_next(unit));
    return status;
}
int files_block_media(unsigned unit)
{
    if((unit>=2 && unit!=drives.mounted) || !disk_media_known(unit) || disk_media_lost(unit)) return -13;
    if(disk_media_check(unit)) {
        if(unit==drives.mounted) write_session_fail_io(WRITER,&FILES->volume,-13);
        else secondary_write_invalidate();
        return -13;
    }
    return 0;
}
static int block_raw_prepare(unsigned unit)
{
    if(unit>=2 && unit!=drives.mounted) return -13;
    if(!disk_media_known(unit)) return disk_media_claim_raw(unit);
    if(!disk_media_lost(unit) && !files_block_media(unit)) return 0;
    if(!disk_media_lost(unit)) return -13;
    /* Never flush dirty pages after an observed physical loss. A new raw
     * baseline must leave the old DOS snapshot invalid, even when live
     * handles prevent a filesystem mount on the new medium. */
    if(unit==drives.mounted) {
        boot_clean_reset();
        writeback_data.failed=1;
        write_session_fail_io(WRITER,&FILES->volume,-13);
    } else secondary_write_invalidate();
    return disk_media_claim_raw(unit);
}
int files_block_read(unsigned unit,unsigned long sector,unsigned long count,unsigned char *out)
{
    unsigned long i;
    if(unit>=2 && unit!=drives.mounted) return -15;
    if(block_raw_prepare(unit)) return -13;
    if(!disk_media_fs_flags(unit)) return dos_diskred(out,drive_logical(&drives,unit)+1U,sector,count);
    /* Raw diagnostics/formatting survive FS invalidation, without flushing
     * an obsolete cache or consulting a possibly overwritten BPB/FAT. */
    for(i=0;i<count;++i)
        if(files_block_media(unit) || disk_read_unit(unit,sector+i,1,out+i*1024UL)) return -13;
    return 0;
}
/* Raw writes outside a known open regular-file extent invalidate only the
 * selected filesystem snapshot; physical driver I/O remains available. */
static unsigned char block_verify_work[1024] __attribute__((aligned(4)));
struct files_block_write_context { struct file_io_context io; unsigned metadata; };
static unsigned block_write_begin(void *opaque,unsigned unit,unsigned long first,unsigned long count)
{
    struct files_block_write_context *c=opaque;
    const unsigned char *journal;
    struct file_volume *volume;
    unsigned h,journal_first=0;
    int admitted=0;
    if(block_raw_prepare(unit)) return 2;
    if(!secondary_writer_workspace && unit!=drives.mounted) return 2;
    file_io_volume(&c->io,unit!=drives.mounted);
    volume=c->io.volume;c->metadata=1;
    if(disk_media_fs_flags(unit)) return 0;
    if(write_session_blocked(c->io.session) || c->io.cache->failed) return 2;
    if(!volume->mounted) return file_io_flush(&c->io) ? 2U : 0U;
    if(file_find(volume,"FUMANJNL.SYS",&journal)==0) {
        unsigned long lba;
        journal_first=fat_le16(journal+26);
        lba=volume->layout.data_lba+journal_first-2;
        if(lba>=first && lba-first<count) return file_io_flush(&c->io) ? 2U : 0U;
    }
    for(h=0;h<FILE_DESCRIPTOR_COUNT;++h) {
        struct file_handle *f=file_lookup(FILES->handles,h);
        if(!f || f->first==FILE_DEVICE || f->first==journal_first || handle_drive(f)!=unit || !file_chain_valid(volume,f)) continue;
        if(raw_file_extent(&volume->layout,volume->fat,f->first,first,count)) {admitted=1;break;}
    }
    c->metadata=!admitted;
    return file_io_flush(&c->io) ? 2U : 0U;
}
static int block_write_check(void *opaque,unsigned unit)
{ (void)opaque;return files_block_media(unit); }
static int block_write_sector(void *opaque,unsigned unit,unsigned long sector,const unsigned char *bytes)
{ (void)opaque;return disk_write_unit(unit,sector,1,bytes); }
static int block_verify_sector(void *opaque,unsigned unit,unsigned long sector,unsigned char *bytes)
{ (void)opaque;return disk_read_unit(unit,sector,1,bytes); }
static void block_write_cohere(void *opaque,unsigned unit,unsigned long sector,const unsigned char *bytes)
{
    struct files_block_write_context *c=opaque;(void)unit;
    if(!c->metadata && !c->io.secondary && secondary_writer_workspace)
        direct_clean_cache_cohere(&secondary_writer_workspace->large_boot,sector,1,bytes);
    if(!c->metadata && c->io.cache->capacity) sector_writeback_cohere(c->io.cache,sector,1,bytes);
    if(!c->metadata && c->io.secondary) readonly_volume_cache_cohere(sector,1,bytes);
}
static void block_write_complete(void *opaque,unsigned unit,unsigned long first,const struct block_transfer_result *result)
{
    struct files_block_write_context *c=opaque;(void)unit;(void)first;
    unsigned uncertain=result->error && result->error!=2 && result->error!=14;
    if(c->metadata && result->attempted) {
        if(!c->io.secondary)boot_clean_reset();
        disk_media_fs_invalidate(unit,uncertain);
        if(c->io.secondary) secondary_write_invalidate();
        else {
            c->io.cache->failed=1;
            write_session_fail_io(c->io.session,c->io.volume,-13);
        }
    } else if(result->attempted && uncertain) {
        if(c->io.secondary) readonly_volume_cache_reset();
        else boot_clean_reset();
        c->io.cache->failed=1;
        write_session_fail_io(c->io.session,c->io.volume,-13);
    }
}
unsigned files_block_write(unsigned unit,unsigned long sector,unsigned long count,const unsigned char *source,unsigned verify)
{
    struct files_block_write_context c;
    struct block_transfer_result result;
    const struct block_transfer_ops ops={&c,block_write_begin,block_write_check,
        block_write_sector,block_verify_sector,block_write_cohere,block_write_complete};
    block_transfer(unit,sector,count,source,block_verify_work,verify,&ops,&result);
    return result.error;
}
