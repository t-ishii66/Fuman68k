/* Transitional data-write admission: the complete physical range must be
 * covered by one already-open regular file's validated allocation chain. */
#ifndef FUMAN_RAW_FILE_EXTENT_H
#define FUMAN_RAW_FILE_EXTENT_H
#include "fat12.h"
static int raw_file_extent(const struct fat12_layout *layout,const unsigned char *fat,
    unsigned short cluster,unsigned long first,unsigned long count)
{
    unsigned long visited=0,matched=0;
    if(!count || first<layout->data_lba || first>=1232UL || count>1232UL-first) return 0;
    while(cluster>=2 && cluster<=layout->cluster_limit && visited++<layout->cluster_limit-1) {
        unsigned long sector=layout->data_lba+cluster-2;
        if(sector>=first && sector-first<count) ++matched;
        cluster=fat12_next(fat,cluster);
    }
    return cluster>=0xff8 && matched==count;
}
#endif
