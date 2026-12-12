#include "device_chars.h"
#include "human_name.h"
static int canonical(const unsigned char *name,unsigned char *out)
{
    unsigned i,nonspace=0;
    if(!name)return -13;
    for(i=0;i<8;++i) {
        unsigned c=name[i];
        if(c==' '){out[i]=' ';continue;}
        if(c<33||c=='.'||c==':'||c=='/'||c=='\\')return -13;
        nonspace=1;out[i]=(unsigned char)(c>='a'&&c<='z'?c-32:c);
        if(human_name_sjis_lead((unsigned char)c)) {
            if(i==7||name[i+1]<0x40||name[i+1]>0xfc||name[i+1]==0x7f)return -13;
            ++i;out[i]=name[i];
        }
    }
    return nonspace?0:-13;
}
static int equal(const unsigned char *a,const unsigned char *b)
{unsigned i;for(i=0;i<8;++i)if(a[i]!=b[i])return 0;return 1;}
void device_chars_initialize(struct device_chars_state *s)
{unsigned i;if(s)for(i=0;i<DEVICE_CHARS_SLOTS;++i)s->entry[i].valid=0;}
int device_chars_find(const struct device_chars_state *s,const unsigned char name[8])
{
    unsigned char key[8],candidate[8];unsigned i;
    if(!s||canonical(name,key))return -13;
    for(i=0;i<DEVICE_CHARS_SLOTS;++i)
        if(s->entry[i].valid && !canonical(s->entry[i].header.name,candidate)&&equal(key,candidate))return (int)i;
    return -2;
}
int device_chars_add(struct device_chars_state *s,const struct device_loader_header *h,
    uint32_t owner,uint32_t base,uint32_t end)
{
    unsigned char key[8];unsigned i,j;struct device_chars_entry *e;
    if(!s||!h||!owner||!(h->attribute&0x8000)||canonical(h->name,key)||
       base>=end||end-base<22U||end>0x1000000UL||(base&1)||(h->address&1)||
       h->address<base||h->address>end-22U||
       h->strategy<base||h->strategy>end-2U||(h->strategy&1)||
       h->interrupt<base||h->interrupt>end-2U||(h->interrupt&1))return -13;
    if(device_chars_find(s,h->name)>=0)return -5;
    for(i=0;i<DEVICE_CHARS_SLOTS;++i)if(!s->entry[i].valid)break;
    if(i==DEVICE_CHARS_SLOTS)return -8;
    e=&s->entry[i];e->header.address=h->address;e->header.next=h->next;
    e->header.strategy=h->strategy;e->header.interrupt=h->interrupt;e->header.attribute=h->attribute;
    for(j=0;j<8;++j)e->header.name[j]=h->name[j];
    e->owner=owner;e->base=base;e->end=end;e->valid=1;return (int)i;
}
static void put32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v;}
int device_chars_transfer(const struct device_chars_state *s,unsigned slot,unsigned cmd,
    uint32_t buffer,uint32_t count,device_loader_invoke invoke,void *context,
    struct device_chars_result *out)
{
    unsigned char request[26];unsigned i;int status;const struct device_chars_entry *e;
    if(cmd!=4&&cmd!=8)return -1;
    if(!s||slot>=DEVICE_CHARS_SLOTS||!s->entry[slot].valid||!out||!invoke)return -13;
    out->status=0;out->bytes=0;if(!count)return 0;
    if(!buffer||buffer>=0x1000000UL||count>0x1000000UL-buffer)return -13;
    e=&s->entry[slot];
    for(i=0;i<26;++i)request[i]=0;
    request[0]=26;request[2]=(unsigned char)cmd;put32(request+14,buffer);put32(request+18,count);
    status=invoke(context,e->header.strategy,e->header.interrupt,request);
    if(status)return status<0?status:-13;
    out->status=request[3]|((unsigned)request[4]<<8);
    if(out->status)return -13;
    out->bytes=count;return 0;
}
