/* Public six-profile comparison: these BPB fields do not change the filesystem
 * geometry of the fixed physical 2HD driver. This is not a generic BPB parser. */
#ifndef FUMAN_FLOPPY_GEOMETRY_H
#define FUMAN_FLOPPY_GEOMETRY_H
static inline void floppy_2hd_filesystem_geometry(unsigned char *boot)
{
    boot[11]=0; boot[12]=4; /* 1024-byte physical sectors */
    boot[13]=1;
    boot[14]=1; boot[15]=0;
    boot[17]=192; boot[18]=0;
    boot[19]=0xd0; boot[20]=4; /* 1232 physical sectors */
}
#endif
