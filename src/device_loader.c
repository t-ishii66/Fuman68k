#include "device_loader.h"
#include "program_image.h"
static uint32_t get32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void put32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v;}
static int region(uint32_t base,uint32_t bytes,uint32_t p,uint32_t count)
{return p>=base && count<=bytes && p-base<=bytes-count;}
int device_loader_prepare(unsigned char *bytes,uint32_t file_bytes,
    uint32_t capacity,uint32_t base,unsigned format,struct device_loader_image *out)
{
    struct x_image x;uint32_t text;int status;
    if(!bytes||!out||format!=DEVICE_LOADER_HU||file_bytes<64||file_bytes>capacity||
       (base&1)||base<0x40000UL||base>=0x1000000UL||capacity>0x1000000UL-base)return -11;
    if(bytes[0]!='H'||bytes[1]!='U')return -11;
    text=get32(bytes+12);
    status=program_image_prepare(bytes,file_bytes,capacity,base,PROGRAM_FORMAT_X,&x);
    if(status)return status;
    if(text<22||x.bss_end>capacity)return -11;
    out->bytes=bytes;out->base=base;out->capacity=capacity;
    out->code_bytes=text;out->image_bytes=(uint32_t)x.bss_end;return 0;
}
static int header_at(const struct device_loader_image *im,uint32_t address,
    struct device_loader_header *h,int entries)
{
    const unsigned char *p;unsigned i;
    if(!im||!im->bytes||!h||im->base>=0x1000000UL||
       im->capacity>0x1000000UL-im->base||im->image_bytes>im->capacity||
       im->code_bytes>im->image_bytes||(address&1)||
       !region(im->base,im->image_bytes,address,22))return -11;
    p=im->bytes+(address-im->base);h->address=address;h->next=get32(p);
    h->attribute=(uint16_t)(((unsigned)p[4]<<8)|p[5]);
    h->strategy=get32(p+6);h->interrupt=get32(p+10);
    for(i=0;i<8;++i)h->name[i]=p[14+i];
    if(entries && ((h->strategy&1)||(h->interrupt&1)||
       !region(im->base,im->code_bytes,h->strategy,2)||
       !region(im->base,im->code_bytes,h->interrupt,2)))return -11;
    if(h->next!=0xffffffffUL && ((h->next&1)||
       !region(im->base,im->image_bytes,h->next,22)))return -11;
    return 0;
}
int device_loader_header(const struct device_loader_image *im,unsigned index,
    struct device_loader_header *out)
{
    uint32_t seen[DEVICE_LOADER_HEADERS],address;unsigned i,j;struct device_loader_header h;
    if(!im||!out)return -11;
    if(index>=DEVICE_LOADER_HEADERS)return -8;
    address=im->base;
    for(i=0;i<=index;++i) {
        for(j=0;j<i;++j)if(seen[j]==address)return -11;
        seen[i]=address;if(header_at(im,address,&h,i==index))return -11;
        if(i==index){
            out->address=h.address;out->next=h.next;out->strategy=h.strategy;
            out->interrupt=h.interrupt;out->attribute=h.attribute;
            for(j=0;j<8;++j)out->name[j]=h.name[j];
            return 0;
        }
        if(h.next==0xffffffffUL)return -2;
        address=h.next;
    }
    return -11;
}
int device_loader_validate(const struct device_loader_image *im,unsigned *headers)
{
    struct device_loader_header h;unsigned n;int status;
    if(!headers)return -11;
    for(n=0;n<DEVICE_LOADER_HEADERS;++n) {
        status=device_loader_header(im,n,&h);if(status)return status;
        if(h.next==0xffffffffUL){*headers=n+1;return 0;}
    }
    return -8;
}
int device_loader_refresh(const struct device_loader_image *im,struct device_loader_header *h,
    uint32_t end)
{
    const unsigned char *p;uint32_t strategy,interrupt;unsigned attribute,i;
    if(!im||!im->bytes||!h||end<im->base||end-im->base>im->capacity||
       !region(im->base,im->image_bytes,h->address,22)||
       !region(im->base,end-im->base,h->address,22))return -13;
    p=im->bytes+(h->address-im->base);strategy=get32(p+6);interrupt=get32(p+10);
    attribute=((unsigned)p[4]<<8)|p[5];
    if(get32(p)!=h->next || ((attribute^h->attribute)&0xa000U)||
       (strategy&1)||(interrupt&1)||!region(im->base,end-im->base,strategy,2)||
       !region(im->base,end-im->base,interrupt,2))return -13;
    h->strategy=strategy;h->interrupt=interrupt;h->attribute=(uint16_t)attribute;
    for(i=0;i<8;++i)h->name[i]=p[14+i];
    return 0;
}
int device_loader_request_init(unsigned char r[DEVICE_LOADER_REQUEST_BYTES],unsigned attribute,uint32_t args,unsigned drive)
{
    unsigned i;if(!r||!args||args>=0x1000000UL||drive>=26)return -13;
    for(i=0;i<26;++i)r[i]=0;
    r[0]=DEVICE_LOADER_INIT_CONSTANT;r[2]=(unsigned char)((attribute&0x2000)?0x40:0);
    put32(r+18,args);r[22]=(unsigned char)drive;return 0;
}
int device_loader_initialize(const struct device_loader_image *im,unsigned index,
    unsigned char r[DEVICE_LOADER_REQUEST_BYTES],device_loader_invoke invoke,void *context,struct device_loader_result *out)
{
    struct device_loader_header h;struct device_loader_result v;unsigned drive;int status;
    if(!r||!invoke||!out||device_loader_header(im,index,&h))return -11;
    if(r[0]!=DEVICE_LOADER_INIT_CONSTANT||r[2]!=((h.attribute&0x2000)?0x40:0))return -13;
    drive=r[22];if(drive>=26)return -13;
    /* Own single-header probes on Human initialize this output to the image
     * header, not zero or an invented available-memory limit. Leaving it
     * unchanged still cannot claim a valid resident header on success. */
    put32(r+14,im->base);
    status=invoke(context,h.strategy,h.interrupt,r);if(status)return status<0?status:-13;
    v.status=r[3]|((unsigned)r[4]<<8);v.resident_end=get32(r+14);
    v.units=(h.attribute&0x8000)?0:r[13];v.bpb_table=(h.attribute&0x8000)?0:get32(r+18);
    out->resident_end=v.resident_end;out->bpb_table=v.bpb_table;
    out->status=v.status;out->units=v.units;
    if(v.status)return -13;
    if(device_loader_refresh(im,&h,v.resident_end))return -13;
    if(v.units>26-drive)return -8;
    if(v.units && (!v.bpb_table||(v.bpb_table&1)||v.bpb_table>=0x1000000UL||
                  v.units*4U>0x1000000UL-v.bpb_table))return -13;
    /* BPB/table memory reads and actual volume registration belong to caller. */
    return 0;
}
int device_loader_reservation(uint32_t upper,uint32_t bytes,uint32_t floor,uint32_t *base)
{
    uint32_t rounded;if(!base||!bytes||bytes>0xfffffff0UL||upper<floor)return -8;
    rounded=(bytes+15U)&~15U;if(rounded>upper-floor)return -8;
    *base=(upper-rounded)&~15U;if(*base<floor)return -8;return 0;
}
