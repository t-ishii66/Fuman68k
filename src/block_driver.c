#include "block_driver.h"
#include "block_driver_core.h"
#include "block.h"
static unsigned char dpbs[4][DPB_BYTES];
static const unsigned char bpbs[4][12]={
    {4,0,1,2,0,1,0,192,4,208,254,2},
    {4,0,1,2,0,1,0,192,4,208,254,2},
    {4,0,1,2,0,1,0,192,4,208,254,2},
    {4,0,1,2,0,1,0,192,4,208,254,2}
};
static const unsigned char *const bpb_table[4]={bpbs[0],bpbs[1],bpbs[2],bpbs[3]};
extern unsigned char _end[];
void block_driver_initialize(void)
{
    unsigned i;
    for(i=0;i<4;++i) dpb_encode(dpbs[i],i,"",i>=2U ? 65535U : 0,(unsigned long)fuman_block_header,
        i==3 ? 0xffffffffUL : (unsigned long)dpbs[i+1]);
}
unsigned char *block_driver_dpb(unsigned unit) { return dpbs[unit]; }
static int block_status(unsigned unit) { return disk_drive_status(unit,0); }
unsigned block_driver_request(unsigned char *request)
{
    const struct block_driver_ops ops={files_block_read,files_block_media,block_status,files_block_write,
        (unsigned long)_end,(unsigned long)bpb_table};
    return block_request(request,&ops);
}
