/* Human68k block request format; byte error order is low, high. */
#ifndef FUMAN_BLOCK_DRIVER_CORE_H
#define FUMAN_BLOCK_DRIVER_CORE_H
#include "dpb.h"
struct block_driver_ops {
    int (*read)(unsigned,unsigned long,unsigned long,unsigned char *);
    int (*media)(unsigned);
    int (*status)(unsigned);
    unsigned (*write)(unsigned,unsigned long,unsigned long,const unsigned char *,unsigned);
    unsigned long resident_end,bpb_table;
};
static unsigned block_request(unsigned char *r,const struct block_driver_ops *ops)
{
    unsigned error=0,unit,cmd;
    unsigned long start,count,address;
    /* Four-byte malformed packets cannot even hold the complete error. */
    if(r[0]<5U) return 0x1003U;
    unit=r[1];cmd=r[2];
    if(r[0]<26U) error=3;
    else if(cmd==0) {
        r[13]=4;dpb_long(r+14,ops->resident_end);dpb_long(r+18,ops->bpb_table);
    } else if(unit>=4U) error=1;
    else if(cmd==1) r[14]=(unsigned char)(ops->media(unit) ? 255U : 1U);
    else if(cmd==5 && r[13]==0) {
        int status=ops->status(unit);
        if(status<0) error=2;else r[13]=(unsigned char)status;
    } else if(cmd==4 || cmd==8 || cmd==9) {
        address=dpb_read_long(r+14);count=dpb_read_long(r+18);start=dpb_read_long(r+22);
        if(start>=1232UL || count>1232UL-start) error=8;
        else if(count && (!address || count>(0xffffffffUL-address)/1024UL)) error=8;
        else if(count) {
            if(cmd==4) { if(ops->read(unit,start,count,(unsigned char *)address)) error=11; }
            else error=ops->write(unit,start,count,(const unsigned char *)address,cmd==9);
        }
    } else error=3;
    if(error) error|=0x1000U;
    r[3]=(unsigned char)error;r[4]=(unsigned char)(error>>8);
    return error;
}
#endif
