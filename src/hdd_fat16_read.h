/* Independent, read-only 512-byte FAT16 reader. No FD/global DOS state. */
#ifndef FUMAN_HDD_FAT16_READ_H
#define FUMAN_HDD_FAT16_READ_H
typedef unsigned int h16_u32;
typedef unsigned short h16_u16;
typedef char h16_word_width[(sizeof(h16_u32)==4 && sizeof(h16_u16)==2)?1:-1];
enum h16_status { H16_OK=0,H16_INVALID=-1,H16_IO=-2,H16_NOT_FOUND=-3,H16_CHAIN=-4,H16_STALE=-5,H16_READ_ONLY=-6 };
/* Absolute device LBA, exactly one physical 512-byte sector. Zero=success. */
typedef int (*h16_read_sector)(void *,h16_u32,unsigned char *);
typedef int (*h16_write_sector)(void *,h16_u32,const unsigned char *);
/* Zero-initialize before first mount. Mount invalidates all old file tokens. */
struct hdd_fat16_volume {
 h16_read_sector read;h16_write_sector write;void *context;
 h16_u32 device_sectors,base,sectors,fat_lba,root_lba,data_lba,clusters;
 h16_u32 epoch,cache_lba;
 h16_u16 fat_sectors,root_entries;
 unsigned char sectors_per_cluster,cluster_shift,mounted,cache_valid;
 unsigned char metadata[512],data[512];
};
struct hdd_fat16_file {
 const struct hdd_fat16_volume *volume;
 h16_u32 epoch,size,cursor_index,stamp;
 h16_u16 first,cursor;
 unsigned char writable,attribute;
};
int hdd_fat16_mount(struct hdd_fat16_volume *,h16_read_sector,void *,h16_u32 device_sectors,h16_u32 partition_lba,h16_u32 partition_sectors);
/* Exact uppercase, space-padded 11-byte short name; root regular files only. */
int hdd_fat16_open_root(struct hdd_fat16_volume *,const unsigned char name[11],struct hdd_fat16_file *);
/* Explicit generated hybrid profile: LE FAT16 with independently specified
 * Human18.3 name2 at directory bytes12..21. Not VFAT long-name parsing. */
int hdd_fat16_open_name(struct hdd_fat16_volume *,const char *leaf,struct hdd_fat16_file *);
int hdd_fat16_root_entry(struct hdd_fat16_volume *,h16_u32 index,unsigned char entry[32]);
/* Opt in explicitly after mount; a failed/new mount clears the writer. */
void hdd_fat16_enable_inplace(struct hdd_fat16_volume *,h16_write_sector);
int hdd_fat16_open_name_mode(struct hdd_fat16_volume *,const char *,unsigned writable,struct hdd_fat16_file *);
/* No allocation/writes. On I/O error, *done identifies any copied prefix.
 * No implicit file position; caller owns offset and may advance by *done. */
int hdd_fat16_read(struct hdd_fat16_volume *,struct hdd_fat16_file *,h16_u32 offset,void *,h16_u32 count,h16_u32 *done);
/* Existing payload only, no allocation/metadata/size changes. Entire range is
 * checked before first write. Failure may leave *done bytes already written;
 * no rollback or hardware atomicity is promised. Source must not alias caches. */
int hdd_fat16_write(struct hdd_fat16_volume *,struct hdd_fat16_file *,h16_u32 offset,const void *,h16_u32 count,h16_u32 *done);
#endif
