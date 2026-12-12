/* Independent single-mounted-2HD raw read adapter; never mutate FAT/cache. */
#ifndef FUMAN_RAW_READ_H
#define FUMAN_RAW_READ_H
static int raw_disk_read_check(unsigned char *destination, unsigned drive,
    unsigned current_drive, unsigned long sector, unsigned long count,
    int (*read_sectors)(unsigned long,unsigned long,unsigned char *))
{
    if (current_drive>=26 || drive>26 || (drive && drive-1!=current_drive)) return -15;
    if (!destination || !read_sectors || !count || sector>=1232UL || count>1232UL-sector ||
        (__UINTPTR_TYPE__)destination>(__UINTPTR_TYPE__)-1-count*1024UL) return -14;
    return 0;
}
static int raw_disk_read(unsigned char *destination, unsigned drive,
    unsigned current_drive, unsigned long sector, unsigned long count,
    int (*read_sectors)(unsigned long,unsigned long,unsigned char *))
{
    unsigned long chunk;
    int status=raw_disk_read_check(destination,drive,current_drive,sector,count,read_sectors);
    if (status) return status;
    while (count) {
        chunk=8UL-(sector&7UL);
        if (chunk>count) chunk=count;
        if (read_sectors(sector,chunk,destination)) return -13;
        destination+=chunk*1024UL;sector+=chunk;count-=chunk;
    }
    return 0;
}
#endif
