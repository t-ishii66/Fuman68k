#include "block.h"
#include "bootpolicy.h"
extern int read_disk(unsigned long chs, unsigned long bytes, void *destination);
extern unsigned long write_disk(unsigned long chs, unsigned long bytes, const void *source);
/* Fault-injection builds retain their original physical-read countdown. */
int disk_read_prefetch_supported(void)
{
#ifdef FUMAN_IO_FAULT_TEST
    return 0;
#else
    return 1;
#endif
}
#ifdef FUMAN_BLOCK_HOST_TEST
extern unsigned short block_test_device(void);
#define BLOCK_DEVICE() block_test_device()
#else
#define BLOCK_DEVICE() (*(volatile const unsigned short *)0x3000)
#endif
static int request_valid(unsigned long lba, unsigned long count)
{
    return boot_device_valid(BLOCK_DEVICE()) && count && count <= 8 &&
        lba < 77UL * 2 * 8 && (lba & 7) + count <= 8 &&
        count <= 77UL * 2 * 8 - lba;
}
static unsigned long sector_chs(unsigned long lba)
{
    return 0x03000000UL | ((lba >> 4) << 16) |
        (((lba >> 3) & 1) << 8) | ((lba & 7) + 1);
}
int disk_read_sectors(unsigned long lba, unsigned long count, unsigned char *destination)
{
    unsigned long chs;
    if (!request_valid(lba, count)) return -1;
#ifdef FUMAN_IO_FAULT_TEST
    /* Test image only: fail the selected future request, then recover. */
    if (*(volatile unsigned *)0x3080 &&
        --*(volatile unsigned *)0x3080 == 0) return -1;
#endif
#ifdef FUMAN_HDD_BOOT
    if(boot_hdd_active())return boot_hdd_read(lba,count,destination);
#endif
    chs = sector_chs(lba);
    /* Normalize positive FDC errors before exposing data to FAT callers. */
    return disk_write_status((unsigned long)(unsigned int)
                             read_disk(chs, count << 10, destination));
}

int disk_write_sectors(unsigned long lba, unsigned long count, const unsigned char *source)
{
    unsigned long i;
    int result;
    if (!source || !request_valid(lba, count)) return DISK_WRITE_INVALID;
#ifdef FUMAN_HDD_BOOT
    if(boot_hdd_active())return boot_hdd_write(lba,count,source);
#endif
    /* Single-sector calls bound the failure point. A preceding sector may
     * already be on disk; callers must not interpret an error as rollback. */
    for (i = 0; i < count; ++i) {
#ifdef FUMAN_WRITE_FAULT_TEST
        if (*(volatile unsigned *)0x3094) return DISK_WRITE_PROTECTED;
        if (*(volatile unsigned *)0x3090 &&
            --*(volatile unsigned *)0x3090 == 0) return DISK_WRITE_IO;
#endif
        result = disk_write_status(write_disk(sector_chs(lba + i), 1024,
                                             source + (i << 10)));
        if (result) return result;
    }
    return 0;
}
