/* Original read-only root FAT12 file layer; no host filesystem translation. */
#ifndef FUMAN_FILE_CORE_H
#define FUMAN_FILE_CORE_H
#include "fat12.h"
#include "copy_forward.h"
#include "name83.h"
#include "directory_core.h"
typedef unsigned int file_u32;
typedef int file_s32;
typedef char file_requires_32_bits[(sizeof(file_u32) == 4) ? 1 : -1];
#define FILE_FIRST_HANDLE 5
#ifndef FUMAN_FILE_HANDLE_COUNT
#define FUMAN_FILE_HANDLE_COUNT 12 /* Historical unit-test profile. */
#endif
#define FILE_HANDLE_COUNT FUMAN_FILE_HANDLE_COUNT
typedef char file_identity_fits_byte[(FILE_FIRST_HANDLE + FILE_HANDLE_COUNT < 255) ? 1 : -1];
#define FILE_DESCRIPTOR_COUNT (FILE_FIRST_HANDLE + FILE_HANDLE_COUNT)
#define FILE_DEVICE 0xffffU
#define FILE_DEVICE_CON 0U
#define FILE_DEVICE_AUX 1U
#define FILE_DEVICE_PRN 2U
#define FILE_DEVICE_NUL 3U
struct file_volume {
    struct fat12_layout layout;
    const unsigned char *root, *fat;
    unsigned char *scratch;
    int (*read)(unsigned long, unsigned long, unsigned char *);
    int mounted;
};
struct file_handle {
    file_u32 size, position;
    unsigned short first;
    unsigned char used; /* Zero if free; otherwise the stable open-state ID plus one. */
    unsigned char owner; /* Index of the live descriptor holding shared state. */
    file_u32 stamp; /* FAT date/time for files; FILE_DEVICE_* kind for devices. */
};
#include "file_ctty_core.h"
static int file_mount(struct file_volume *v, const unsigned char *boot,
    unsigned char *root, unsigned char *fat, unsigned char *scratch,
    int (*read)(unsigned long, unsigned long, unsigned char *))
{
    unsigned long i;
    v->mounted = 0;
    if (!fat12_layout_read(boot, &v->layout)) return -1;
    for (i = 0; i < v->layout.root_sectors; ++i)
        if (read(v->layout.root_lba + i, 1, root + i * 1024) < 0) return -2;
    for (i = 0; i < v->layout.fat_sectors; ++i)
        if (read(v->layout.fat_lba + i, 1, fat + i * 1024) < 0) return -2;
    v->root = root; v->fat = fat; v->scratch = scratch; v->read = read;
    v->mounted = 1;
    return 0;
}
static void file_close_all(struct file_handle *handles)
{
    unsigned i;
    for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i) handles[i].used = 0;
}
static void file_reset(struct file_handle *handles)
{
    unsigned i;
    for (i = FILE_FIRST_HANDLE; i < FILE_DESCRIPTOR_COUNT; ++i) handles[i].used = 0;
    for (i = 0; i < FILE_FIRST_HANDLE; ++i) {
        handles[i].size = i == 0 ? 0x80c1 : i < 3 ? 0x80c2 : 0x80c0;
        handles[i].position = 0; handles[i].first = FILE_DEVICE;
        handles[i].stamp = i < 3 ? FILE_DEVICE_CON : i == 3 ? FILE_DEVICE_AUX : FILE_DEVICE_PRN; handles[i].owner = i; handles[i].used = i + 1;
    }
}
static struct file_handle *file_lookup(struct file_handle *handles, unsigned handle)
{
    unsigned owner;
    if (handle >= FILE_DESCRIPTOR_COUNT)
        return (struct file_handle *)0;
    if (!handles[handle].used) return (struct file_handle *)0;
    if (file_ctty_context(handles) &&
        (file_ctty_borrowed(handles+handle) || handles[handle].used<=FILE_FIRST_HANDLE))
        return file_ctty_find(handles,file_ctty_id(handles+handle));
    owner = handles[handle].owner;
    if (owner >= FILE_DESCRIPTOR_COUNT || !handles[owner].used ||
        handles[owner].owner != owner) return (struct file_handle *)0;
    return handles + owner;
}
static int file_console_input(struct file_handle *handles, unsigned handle)
{
    struct file_handle *f = file_lookup(handles, handle);
    return f && f->first == FILE_DEVICE &&
        (f->size == 0x80c1 || f->size == 0x80c3);
}
static inline int file_chain_exact_valid(const struct file_volume *v, const struct file_handle *f)
{
    if (f->first == FILE_DEVICE) return 0;
    if (!f->size) return f->first == 0 ||
        fat12_chain_check(v->fat, v->layout.cluster_limit, f->first, 1) == FAT12_CHAIN_OK;
    if (f->size > 77U * 2 * 8 * 1024) return 0;
    if (fat12_chain_check(v->fat, v->layout.cluster_limit, f->first,
                         (f->size + 1023) >> 10) == FAT12_CHAIN_OK) return 1;
    /* Human WRITE(0) keeps the cluster containing the cursor, including an
     * optional extra cluster when the resulting size is exactly aligned. */
    return !(f->size & 1023) &&
        fat12_chain_check(v->fat, v->layout.cluster_limit, f->first,
                         (f->size >> 10) + 1) == FAT12_CHAIN_OK;
}
/* Public C09-E4: a stale writer may republish size17 over two allocated
 * clusters. Extra finite storage is valid; inspect its complete suffix too. */
static int file_read_chain_valid(const struct file_volume *v,
    unsigned short cluster, file_u32 end);
static int file_chain_valid(const struct file_volume *v, const struct file_handle *f)
{
    /* Public E5: logical EOF can precede a finite multi-cluster allocation.
     * first0 is empty storage; any allocated suffix still needs full validation.
     * Deleted-stream exact-count checks retain their separate bounded profile. */
    if (!f->size) return !f->first || (f->first != FILE_DEVICE &&
        file_read_chain_valid(v, f->first, 1));
    return f->first != FILE_DEVICE && file_read_chain_valid(v, f->first, f->size);
}
/* A different open may have published another logical size. Both the caller's
 * cached view (checked before I/O) and this current entry must describe valid
 * chains at the same first cluster before its snapshot can be republished. */
static inline int file_entry_current_valid(const struct file_volume *v,
    unsigned short first, const unsigned char entry[32])
{
    struct file_handle current; /* Validation reads only first and size. */
    if (!entry[0] || entry[0] == 0xe5 || fat_le16(entry + 26) != first) return 0;
    current.first = first;
    current.size = (file_u32)entry[28] | ((file_u32)entry[29] << 8) |
        ((file_u32)entry[30] << 16) | ((file_u32)entry[31] << 24);
    return file_chain_valid(v, &current);
}
static int file_find_mode(const struct file_volume *v, const char *name,
                     const unsigned char **entry, unsigned final_parent)
{
    unsigned char name83[11];
    struct directory_reader reader;
    unsigned short first = 0;
    unsigned length;
    if (!v->mounted) return -13;
    for (length = 0; length < 256 && name[length]; ++length) {}
    if (length == 256) return -3;
    reader.layout = &v->layout; reader.root = v->root; reader.fat = v->fat;
    reader.scratch = v->scratch; reader.read = v->read;
    for (;;) {
        const char *next;
        int kind = human_parent_component(name, name83, &next, final_parent);
        int status;
        if (!kind) return -2;
        status = directory_find_mode(&reader, first, name83, 0x08, entry,
                                     kind == 2 || final_parent);
        if (status) return status == -2 && kind == 2 ? -3 : status;
        if (kind == 1) return 0;
        if (!((*entry)[11] & 0x10)) return -3;
        first = fat_le16(*entry + 26);
        if (first < 2 || first > v->layout.cluster_limit) return -13;
        if (!*next) return -13; /* Observed Human68k trailing separator. */
        name = next;
    }
}
static int file_find(const struct file_volume *v, const char *name,
                     const unsigned char **entry)
{ return file_find_mode(v,name,entry,0); }
static int file_attribute(const struct file_volume *v, const char *name, unsigned attribute)
{
    const unsigned char *e;
    int status;
    if (attribute != 0xffffU) return -12; /* Read-only service. */
    status = file_find(v, name, &e);
    return status ? status : e[11];
}
/* One allocator for regular files and devices: descriptor slots and shared
   open-state identities must remain independent across DUP and slot reuse. */
static int file_allocate(struct file_handle *handles, const struct file_handle *f)
{
    unsigned slot, identity;
    for (slot = 0; slot < FILE_DESCRIPTOR_COUNT; ++slot)
        if (!handles[slot].used) {
            /* Allocate an ID independently of the reusable descriptor. */
            for (identity = FILE_FIRST_HANDLE + 1;
                 identity <= FILE_DESCRIPTOR_COUNT; ++identity) {
                if (file_ctty_identity_available(handles,identity)) break;
            }
            if (identity > FILE_DESCRIPTOR_COUNT) return -4;
            handles[slot].size = f->size; handles[slot].position = 0;
            handles[slot].first = f->first; handles[slot].used = identity;
            handles[slot].owner = slot; handles[slot].stamp = f->stamp;
            file_ctty_identity_opened(handles,identity);
            return slot;
        }
    return -4;
}
static inline int file_open_device(struct file_handle *handles, unsigned kind, unsigned info)
{
    struct file_handle f;
    f.first = FILE_DEVICE; f.size = info; f.stamp = kind;
    return file_allocate(handles, &f);
}
static int file_null_device(const struct file_handle *f)
{
    return f && f->first == FILE_DEVICE && f->stamp == FILE_DEVICE_NUL;
}
static int file_open_entry(struct file_volume *v, struct file_handle *handles,
                           const unsigned char e[32])
{
    struct file_handle f;
    if (e[11] & 0x10) return -5; /* Directories cannot be opened as files. */
    f.first = fat_le16(e + 26);
    f.size = (file_u32)e[28] | ((file_u32)e[29] << 8) |
             ((file_u32)e[30] << 16) | ((file_u32)e[31] << 24);
    f.stamp = ((file_u32)fat_le16(e + 24) << 16) | fat_le16(e + 22);
    if (!file_chain_valid(v, &f)) return -13;
    return file_allocate(handles, &f);
}
static int file_open(struct file_volume *v, struct file_handle *handles,
                     const char *name, unsigned mode)
{
    const unsigned char *entry;
    int status;
    if (mode) return -12;
    status = file_find(v, name, &entry);
    return status ? status : file_open_entry(v, handles, entry);
}
/* Standard AUX/PRN are output-capable; new OPENs retain their access mode. */
static inline int file_device_output_check(const struct file_handle *f, unsigned mode)
{
    if (!f || f->first != FILE_DEVICE) return -12;
    if (file_null_device(f) || f->used > FILE_FIRST_HANDLE)
        return mode == 1 || mode == 2 ? 0 : -12;
    if (f->stamp == FILE_DEVICE_AUX || f->stamp == FILE_DEVICE_PRN) return 0;
    return f->size & 2 ? 0 : -12;
}
static int file_write_check(struct file_handle *handles, unsigned handle)
{
    struct file_handle *f;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    return f->first == FILE_DEVICE && (f->size & 2) ? 0 : -12;
}
static int file_release(struct file_handle *handles, unsigned handle)
{
    struct file_handle *f = file_lookup(handles, handle);
    unsigned index, i, replacement;
    if (!f) return -6;
    if (file_ctty_context(handles)) return file_ctty_release(handles,handle,f);
    index = handle;
    if (f == handles + index) {
        /* Move shared state before making its old descriptor reusable. */
        for (replacement = 0; replacement < FILE_DESCRIPTOR_COUNT; ++replacement)
            if (replacement != index && handles[replacement].used &&
                handles[replacement].owner == index) break;
        if (replacement < FILE_DESCRIPTOR_COUNT) {
            handles[replacement].size = f->size;
            handles[replacement].position = f->position;
            handles[replacement].first = f->first;
            handles[replacement].stamp = f->stamp;
            for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i)
                if (handles[i].used && handles[i].owner == index)
                    handles[i].owner = replacement;
        }
    }
    handles[index].used = 0;
    return 0;
}
static int file_close(struct file_handle *handles, unsigned handle)
{
    struct file_handle *f = file_lookup(handles, handle);
    unsigned i;
    int status;
    if (!f) return -6;
    if (file_ctty_context(handles)) {
        status=file_release(handles,handle);
        if(!status && handle<FILE_FIRST_HANDLE)
            file_ctty_bind(handles,handle,file_ctty_context(handles)->defaults[handle]);
        return status;
    }
    if (handle >= FILE_FIRST_HANDLE) return file_release(handles, handle);
    /* Restore the initial standard binding, retaining any aliases of it. */
    if (f->used == handle + 1) return 0;
    status = file_release(handles, handle);
    if (status) return status;
    for (i = 0; i < FILE_DESCRIPTOR_COUNT; ++i)
        if (handles[i].used == handle + 1) {
            handles[handle].owner = handles[i].owner;
            handles[handle].used = handle + 1;
            return 0;
        }
    handles[handle].size = handle == 0 ? 0x80c1 : handle < 3 ? 0x80c2 : 0x80c0;
    handles[handle].position = 0; handles[handle].first = FILE_DEVICE;
    handles[handle].stamp = handle < 3 ? FILE_DEVICE_CON : handle == 3 ? FILE_DEVICE_AUX : FILE_DEVICE_PRN; handles[handle].owner = handle;
    handles[handle].used = handle + 1;
    return 0;
}
static int file_dup(struct file_handle *handles, unsigned handle)
{
    struct file_handle *f;
    unsigned slot;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    for (slot = 0; slot < FILE_DESCRIPTOR_COUNT; ++slot)
        if (!handles[slot].used) {
            if(file_ctty_context(handles)) file_ctty_alias(handles,slot,f);
            else {handles[slot].owner = f->owner;handles[slot].used = f->used;}
            return slot;
        }
    return -4;
}
static int file_dup2(struct file_handle *handles, unsigned source, unsigned target)
{
    struct file_handle *f;
    unsigned slot;
    if (source >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, source);
    if (!f) return -6;
    if (target >= FILE_DESCRIPTOR_COUNT) return -4;
    if (source == target) return f->used - 1;
    if(file_ctty_context(handles)) {
        struct file_handle *previous=file_lookup(handles,target);
        /* Borrowed references must not destroy their sole shared state. */
        if(previous && previous->used==f->used) return f->used-1;
    }
    slot = target;
    if (handles[slot].used) {
        if(file_ctty_context(handles) && file_ctty_borrowed(handles+slot) &&
           file_ctty_id(handles+slot)>0 && file_ctty_id(handles+slot)<20 &&
           !file_lookup(handles,slot)) {
            handles[slot].used=0; /* Replace a closed binding, not an open FCB. */
        } else {
            int status=file_release(handles,target);
            if(status) return status;
        }
    }
    /* Closing the target may move the source's shared state to another alias. */
    f = file_lookup(handles, source);
    if(!f) return -6;
    {unsigned id=f->used;
     if(file_ctty_context(handles)) file_ctty_alias(handles,slot,f);
     else {handles[slot].owner=f->owner;handles[slot].used=f->used;}
     return (int)id-1;}

}
static int file_ioctrl(struct file_handle *handles, unsigned mode,
                       unsigned handle, unsigned drive)
{
    struct file_handle *f;
    if (mode != 0 && mode != 6 && mode != 7) return -1;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    /* Human68k 3.02 comparison: valid endpoints returned -1 for modes 6/7,
       including EOF and empty/ready CON. Do not infer readiness from position. */
    if (mode) return -1;
    return f->first == FILE_DEVICE ? (int)f->size : (int)(0x4000 | drive);
}
/* Public IOCTRL mode1 changes only raw bit 5 on a shared device endpoint.
   Other bits are preserved; ordinary files return the low information byte. */
static int file_ioctrl_set(struct file_handle *handles, unsigned handle,
                          unsigned value, unsigned drive)
{
    struct file_handle *f;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    if (f->first != FILE_DEVICE) return (int)(drive & 255);
    f->size = (f->size & ~32U) | (value & 32U);
    return (int)(f->size & 255);
}
static file_s32 file_date(struct file_handle *handles, unsigned handle, file_u32 stamp)
{
    struct file_handle *f;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    if (f->first == FILE_DEVICE) return 0;
    if (stamp) return -12; /* Metadata writes are not implemented. */
    return (file_s32)f->stamp;
}
static file_s32 file_seek(struct file_handle *handles, unsigned handle,
                          file_s32 offset, unsigned mode)
{
    struct file_handle *f;
    file_u32 base, magnitude, position;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    f = file_lookup(handles, handle);
    if (!f) return -6;
    /* Public CON seek ignores offset/mode and returns zero, like NUL.
       Other device kinds retain the unmeasured local rejection. */
    if (f->first == FILE_DEVICE)
        return file_null_device(f) || f->stamp == FILE_DEVICE_CON ? 0 : -1;
    if (mode > 2) return -14;
    base = mode == 0 ? 0 : mode == 1 ? f->position : f->size;
    if (offset < 0) {
        magnitude = 0U - (file_u32)offset;
        if (magnitude > base) return -25;
        position = base - magnitude;
    } else {
        if ((file_u32)offset > 0x7fffffffU - base) return -25;
        position = base + (file_u32)offset;
    }
    if (position > f->size) return -25;
    f->position = position;
    return (file_s32)position;
}
/* A live reader retains its OPEN size while other writers can resize the
 * physical chain. Validate the complete current chain, requiring enough data
 * for this request rather than an exact match to that historical size.
 * OPEN/writers require enough clusters for their complete logical size. */
static file_u32 file_read_chain_bytes(const struct file_volume *v,
    unsigned short cluster)
{
    unsigned char seen[160];
    unsigned i, length = 0;
    if (v->layout.cluster_limit < 2 ||
        v->layout.cluster_limit >= sizeof(seen) * 8) return 0;
    for (i = 0; i < sizeof(seen); ++i) seen[i] = 0;
    for (;;) {
        unsigned char mask;
        if (cluster >= 0xff8) return (file_u32)length << 10;
        if (cluster < 2 || cluster > v->layout.cluster_limit) return 0;
        mask = (unsigned char)(1U << (cluster & 7));
        if (seen[cluster >> 3] & mask) return 0;
        seen[cluster >> 3] |= mask;
        ++length; cluster = fat12_next(v->fat, cluster);
    }
}
static int file_read_chain_valid(const struct file_volume *v,
    unsigned short cluster, file_u32 end)
{
    if (!end || end > 77U * 2 * 8 * 1024) return 0;
    return file_read_chain_bytes(v, cluster) >= end;
}
typedef int (*file_resident_copy)(struct file_volume *, file_u32, unsigned,
    unsigned, unsigned char *);
static file_s32 file_read_with_copy(struct file_volume *v, struct file_handle *handles,
    unsigned handle, unsigned char *destination, file_u32 count, file_resident_copy copy)
{
    struct file_handle *f = file_lookup(handles, handle);
    file_u32 done = 0, skip, offset;
    unsigned short cluster;
    if (!f) return -6;
    if (f->first == FILE_DEVICE) return file_null_device(f) ? 0 : -1;
    if (!v->mounted || f->size > 77U * 2 * 8 * 1024) return -13;
    if (f->position >= f->size || !count) return 0;
    if (count > f->size - f->position) count = f->size - f->position;
    if (!file_read_chain_valid(v, f->first, f->position + count)) return -13;
    skip = f->position >> 10; cluster = f->first;
    while (skip--) cluster = fat12_next(v->fat, cluster);
    offset = f->position & 1023;
    while (done < count) {
        file_u32 n = 1024 - offset;
        if (n > count - done) n = count - done;
        int hit = copy ? copy(v, v->layout.data_lba + cluster - 2,
                              offset, n, destination + done) : 0;
        if (hit < 0 || (hit && (file_u32)hit != n))
            return done ? (file_s32)done : -13;
        if (!hit) {
            if (v->read(v->layout.data_lba + cluster - 2, 1, v->scratch) < 0)
                return done ? (file_s32)done : -13;
            fuman_copy_forward(destination+done,v->scratch+offset,n);
        }
        done += n; f->position += n; offset = 0;
        if (done < count) cluster = fat12_next(v->fat, cluster);
    }
    return (file_s32)done;
}
static file_s32 file_read(struct file_volume *v, struct file_handle *handles,
    unsigned handle, unsigned char *destination, file_u32 count)
{ return file_read_with_copy(v, handles, handle, destination, count, 0); }
/* A short physical chain is legitimate only when its current directory entry
 * confirms the resize. Keep strict READ available to callers without identity. */
#define FILE_READ_MISSING_SUFFIX (-65536) /* Internal; never a public DOS result. */
static inline file_s32 file_read_snapshot_with_copy(struct file_volume *v, struct file_handle *handles,
    unsigned handle, unsigned char *destination, file_u32 count, unsigned short location,
    file_resident_copy copy)
{
    struct file_handle *f = file_lookup(handles, handle);
    file_u32 physical;
    unsigned long lba;
    unsigned offset;
    const unsigned char *entry;
    if (!f || f->first == FILE_DEVICE || !v->mounted || !count ||
        f->position >= f->size || f->size > 77U * 2 * 8 * 1024)
        return file_read_with_copy(v, handles, handle, destination, count, copy);
    if (count > f->size - f->position) count = f->size - f->position;
    physical = file_read_chain_bytes(v, f->first);
    if (!physical) return -13;
    if (f->position < physical && count <= physical - f->position)
        return file_read_with_copy(v, handles, handle, destination, count, copy);
    if (!location) return -13;
    lba = (location - 1) / 32; offset = ((location - 1) % 32) * 32;
    if (lba < v->layout.root_lba || lba >= v->layout.data_lba + v->layout.cluster_limit - 1)
        return -13;
    if (v->read(lba, 1, v->scratch) < 0) return -13;
    entry = v->scratch + offset;
    if ((entry[11] & 0x18) || !file_entry_current_valid(v, f->first, entry)) return -13;
    if (f->position >= physical) return FILE_READ_MISSING_SUFFIX;
    return file_read_with_copy(v, handles, handle, destination, physical - f->position, copy);
}
static inline file_s32 file_read_snapshot(struct file_volume *v, struct file_handle *handles,
    unsigned handle, unsigned char *destination, file_u32 count, unsigned short location)
{ return file_read_snapshot_with_copy(v, handles, handle, destination, count, location, 0); }
static int file_getc(struct file_volume *v, struct file_handle *handles,
                     unsigned handle)
{
    unsigned char byte;
    int result;
    if (handle >= FILE_DESCRIPTOR_COUNT) return -4;
    result = file_read(v, handles, handle, &byte, 1);
    return result == 1 ? (int)byte : result == 0 ? -1 : result;
}
#endif
