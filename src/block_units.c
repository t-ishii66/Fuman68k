/* Independently authored explicit floppy-unit block I/O. Never changes the
 * stage-1 boot handoff or a filesystem/cache's mounted-volume identity. */
#include "block.h"
#include "boot_hdd.h"
extern int read_disk_device(unsigned device, unsigned long chs,
                            unsigned long bytes, void *destination);
extern unsigned long write_disk_device(unsigned device, unsigned long chs,
                                       unsigned long bytes, const void *source);
static int unit_request_valid(unsigned unit, unsigned long lba, unsigned long count)
{
    return unit < 4 && count && count <= 8 && lba < 1232UL &&
           (lba & 7) + count <= 8 && count <= 1232UL - lba;
}
static unsigned long unit_chs(unsigned long lba)
{
    return 0x03000000UL | ((lba >> 4) << 16) |
           (((lba >> 3) & 1) << 8) | ((lba & 7) + 1);
}
int disk_read_unit(unsigned unit, unsigned long lba, unsigned long count,
                   unsigned char *destination)
{
    if (!destination || !unit_request_valid(unit, lba, count)) return DISK_WRITE_INVALID;
#ifdef FUMAN_HDD_BOOT
    if(unit==FUMAN_HDD_UNIT && boot_hdd_active())return boot_hdd_read(lba,count,destination);
#endif
    return disk_write_status((unsigned long)(unsigned int)read_disk_device(
        0x9070U + (unit << 8), unit_chs(lba), count << 10, destination));
}
int disk_write_unit(unsigned unit, unsigned long lba, unsigned long count,
                    const unsigned char *source)
{
    unsigned long i;
    int status;
    if (!source || !unit_request_valid(unit, lba, count)) return DISK_WRITE_INVALID;
#ifdef FUMAN_HDD_BOOT
    if(unit==FUMAN_HDD_UNIT && boot_hdd_active())return boot_hdd_write(lba,count,source);
#endif
    for (i = 0; i < count; ++i) {
        status = disk_write_status(write_disk_device(0x9070U + (unit << 8),
            unit_chs(lba + i), 1024, source + (i << 10)));
        if (status) return status;
    }
    return 0;
}

extern unsigned long drive_status_device(unsigned device,unsigned mode);
int disk_drive_status(unsigned unit,unsigned mode)
{
    if(unit>=4 || (mode!=0 && mode!=8 && mode!=9)) return DISK_WRITE_INVALID;
#ifdef FUMAN_HDD_BOOT
    if(unit==FUMAN_HDD_UNIT && boot_hdd_active())return boot_hdd_status()?DISK_WRITE_IO:mode==8?1:2;
#endif
    return (int)(drive_status_device(0x9000U+(unit<<8),mode)&255U);
}
int disk_drive_control(unsigned unit,unsigned mode)
{
    if(unit>=4 || mode<1 || mode>4) return DISK_WRITE_INVALID;
#ifdef FUMAN_HDD_BOOT
    if(unit==FUMAN_HDD_UNIT && boot_hdd_active())return DISK_WRITE_INVALID;
#endif
#ifdef FUMAN_HDD_BOOT
    if(unit==FUMAN_HDD_UNIT && boot_hdd_active())return boot_hdd_status()?DISK_WRITE_IO:mode==8?1:2;
#endif
    return (int)(drive_status_device(0x9000U+(unit<<8),mode)&255U);
}
