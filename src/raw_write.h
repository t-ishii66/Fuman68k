/* Original DOS adapter for the selected built-in 2HD raw-write profile. */
#ifndef FUMAN_RAW_WRITE_H
#define FUMAN_RAW_WRITE_H
static int raw_disk_write(const unsigned char *source, unsigned unit,
    unsigned long sector, unsigned long count,
    unsigned (*write_sectors)(unsigned,unsigned long,unsigned long,
        const unsigned char *,unsigned))
{
    if(unit>=2) return -15;
    if(!source || !write_sectors || !count || sector>=1232UL ||
       count>1232UL-sector ||
       (__UINTPTR_TYPE__)source>(__UINTPTR_TYPE__)-1-count*1024UL) return -14;
    /* D0 is unspecified by the public successful-call contract. Keep an
     * internal failure distinct; additional Human error dialogs need probes. */
    return write_sectors(unit,sector,count,source,0) ? -13 : 0;
}
#endif
