/* Original normalization of the public 2HD IOCS result; not DOS error codes. */
#ifndef FUMAN_BLOCK_WRITE_STATUS_H
#define FUMAN_BLOCK_WRITE_STATUS_H
#define DISK_WRITE_INVALID (-1)
#define DISK_WRITE_PROTECTED (-2)
#define DISK_WRITE_IO (-3)
static int disk_write_status(unsigned long status)
{
    if (status == 0xffffffffUL) return DISK_WRITE_INVALID;
    if (status & 0x00020000UL) return DISK_WRITE_PROTECTED; /* ST1.NW */
    /* ST0 interrupt code, ST1/ST2 errors; unit/head/cylinder are not errors. */
    if (status & 0xc0ffff00UL) return DISK_WRITE_IO;
    return 0;
}
#endif
