#include "hdd_fat16_read.h"
#include "human_name.h"
static h16_u16 word(const unsigned char *p){return (h16_u16)(p[0]|((h16_u16)p[1]<<8));}
static h16_u32 longword(const unsigned char *p){return word(p)|((h16_u32)word(p+2)<<16);}
static int sector(struct hdd_fat16_volume *v,h16_u32 lba,unsigned char *out)
{
 if(lba>=v->sectors || lba>=v->device_sectors-v->base)return H16_INVALID;
 return v->read(v->context,v->base+lba,out)?H16_IO:H16_OK;
}
static int metadata(struct hdd_fat16_volume *v,h16_u32 lba)
{
 int s;if(v->cache_valid && v->cache_lba==lba)return H16_OK;
 v->cache_valid=0;s=sector(v,lba,v->metadata);if(s)return s;
 v->cache_lba=lba;v->cache_valid=1;return H16_OK;
}
static int cluster_valid(const struct hdd_fat16_volume *v,h16_u32 c)
{return c>=2 && c<=v->clusters+1 && c<0xfff0U;}
static int next(struct hdd_fat16_volume *v,h16_u16 cluster,h16_u16 *out)
{
 h16_u32 pos=(h16_u32)cluster*2;int s;
 if(!cluster_valid(v,cluster))return H16_CHAIN;
 s=metadata(v,v->fat_lba+pos/512);if(s)return s;
 *out=word(v->metadata+pos%512);return H16_OK;
}
int hdd_fat16_mount(struct hdd_fat16_volume *v,h16_read_sector read,void *context,h16_u32 device,h16_u32 base,h16_u32 length)
{
 h16_u32 reserved,fats,root,data,total,clusters,i,j;unsigned spc,media,shift;int s;
 if(!v)return H16_INVALID;
 v->mounted=v->cache_valid=0;v->write=0;v->epoch++;if(!v->epoch)v->epoch++;
 if(!read || base>=device || !length || length>device-base)return H16_INVALID;
 v->read=read;v->context=context;v->device_sectors=device;v->base=base;v->sectors=length;
 s=sector(v,0,v->metadata);if(s)return s;
 if(word(v->metadata+11)!=512 || v->metadata[510]!=0x55 || v->metadata[511]!=0xaa)return H16_INVALID;
 spc=v->metadata[13];reserved=word(v->metadata+14);fats=v->metadata[16];
 v->root_entries=word(v->metadata+17);total=word(v->metadata+19);if(!total)total=longword(v->metadata+32);
 v->fat_sectors=word(v->metadata+22);media=v->metadata[21];
 if(!spc || spc>64 || (spc&(spc-1)) || !reserved || fats!=2 || !v->root_entries || !v->fat_sectors || !total || total>length)return H16_INVALID;
 root=reserved+2U*v->fat_sectors;data=root+((h16_u32)v->root_entries*32+511)/512;
 if(data>=total)return H16_INVALID;
 shift=0;while((1U<<shift)<spc)shift++;
 clusters=(total-data)>>shift;
 if(clusters<4085 || clusters>=65525 || clusters+1>=0xfff0U || (clusters+2)*2>(h16_u32)v->fat_sectors*512)return H16_INVALID;
 v->sectors=total;v->fat_lba=reserved;v->root_lba=root;v->data_lba=data;v->clusters=clusters;v->sectors_per_cluster=(unsigned char)spc;v->cluster_shift=(unsigned char)(shift+9);
 /* Selected clean-volume contract: both complete FAT copies must agree. */
 for(i=0;i<v->fat_sectors;i++){
  s=sector(v,reserved+i,v->metadata);if(s)return s;
  s=sector(v,reserved+v->fat_sectors+i,v->data);if(s)return s;
  for(j=0;j<512;j++)if(v->metadata[j]!=v->data[j])return H16_INVALID;
  if(!i && (word(v->metadata)!=(h16_u16)(0xff00U|media) || word(v->metadata+2)<0xfff8U))return H16_INVALID;
 }
 v->cache_valid=0;v->mounted=1;return H16_OK;
}
static int find_root(struct hdd_fat16_volume *v,const unsigned char *name,int human,struct hdd_fat16_file *f)
{
 h16_u32 i,j,needed;h16_u16 first,c,n;int s;const unsigned char *e;unsigned char actual[21];
 if(!v || !v->mounted || !name || !f)return H16_INVALID;
 f->volume=0;f->writable=0;
 for(i=0;i<v->root_entries;i++){
  s=metadata(v,v->root_lba+i/16);if(s)return s;e=v->metadata+(i%16)*32;
  if(!e[0])return H16_NOT_FOUND;
  if(e[0]==0xe5 || (e[11]&0x18) || e[11]==0x0f)continue;
  if(human){human_name_load(e,actual);if(!human_name_equal(actual,name,1))continue;}
  else {for(j=0;j<11 && e[j]==name[j];j++){}if(j!=11)continue;}
  if(!human && word(e+20))return H16_INVALID;
  first=word(e+26);f->size=longword(e+28);f->attribute=e[11];f->stamp=word(e+22)|((h16_u32)word(e+24)<<16);
  needed=f->size?1+((f->size-1)>>v->cluster_shift):0;
  if(needed>v->clusters || (!needed && first))return H16_CHAIN;
  c=first;
  /* Full finite chain validated before returning a file or copying payload.
   * A cycle cannot terminate in EOC at the exact required chain length. */
  for(i=0;i<needed;i++){
   if(!cluster_valid(v,c))return H16_CHAIN;
   s=next(v,c,&n);if(s)return s;
   if(i+1==needed){if(n<0xfff8U)return H16_CHAIN;}
   else if(!cluster_valid(v,n))return H16_CHAIN;
   c=n;
  }
  f->first=f->cursor=first;f->cursor_index=0;f->volume=v;f->epoch=v->epoch;return H16_OK;
 }
 return H16_NOT_FOUND;
}
int hdd_fat16_open_root(struct hdd_fat16_volume *v,const unsigned char name[11],struct hdd_fat16_file *f)
{return find_root(v,name,0,f);}
int hdd_fat16_root_entry(struct hdd_fat16_volume *v,h16_u32 index,unsigned char entry[32])
{
 unsigned i;int s;if(!v || !v->mounted || !entry)return H16_INVALID;
 if(index>=v->root_entries)return H16_NOT_FOUND;
 s=metadata(v,v->root_lba+index/16);if(s)return s;
 for(i=0;i<32;i++)entry[i]=v->metadata[(index%16)*32+i];
 return entry[0]?H16_OK:H16_NOT_FOUND;
}
int hdd_fat16_open_name(struct hdd_fat16_volume *v,const char *leaf,struct hdd_fat16_file *f)
{
 unsigned char name[21];if(!leaf || !human_name_encode(leaf,name))return H16_INVALID;
 return find_root(v,name,1,f);
}
void hdd_fat16_enable_inplace(struct hdd_fat16_volume *v,h16_write_sector write)
{if(v && v->mounted)v->write=write;}
int hdd_fat16_open_name_mode(struct hdd_fat16_volume *v,const char *leaf,unsigned writable,struct hdd_fat16_file *f)
{
 int s;if(writable>1)return H16_INVALID;
 s=hdd_fat16_open_name(v,leaf,f);if(s)return s;
 if(writable && (!v->write || (f->attribute&1))){f->volume=0;return H16_READ_ONLY;}
 f->writable=(unsigned char)writable;return H16_OK;
}
int hdd_fat16_read(struct hdd_fat16_volume *v,struct hdd_fat16_file *f,h16_u32 offset,void *destination,h16_u32 count,h16_u32 *done)
{
 h16_u32 cluster_bytes,index,inside,lba,part,n,j;h16_u16 c;unsigned char *out=destination;int s;
 if(!done)return H16_INVALID;
 *done=0;
 if(!v || !f || !v->mounted || f->volume!=v || f->epoch!=v->epoch)return H16_STALE;
 if(!count || offset>=f->size)return H16_OK;
 if(!out)return H16_INVALID;
 if(count>f->size-offset)count=f->size-offset;
 cluster_bytes=1U<<v->cluster_shift;index=offset>>v->cluster_shift;
 c=f->first;j=0;if(f->cursor_index<=index){c=f->cursor;j=f->cursor_index;}
 while(j<index){s=next(v,c,&c);if(s)return s;j++;}
 f->cursor=c;f->cursor_index=index;
 while(count){
  if(!cluster_valid(v,c))return H16_CHAIN;
  inside=(offset&(cluster_bytes-1));lba=v->data_lba+(((h16_u32)c-2)<<(v->cluster_shift-9))+inside/512;part=inside%512;
  s=sector(v,lba,v->data);if(s)return s;n=512-part;if(n>count)n=count;
  for(j=0;j<n;j++)out[*done+j]=v->data[part+j];
  *done+=n;offset+=n;count-=n;
  if(count && (offset&(cluster_bytes-1))==0){s=next(v,c,&c);if(s)return s;f->cursor=c;f->cursor_index++;}
 }
 return H16_OK;
}
int hdd_fat16_write(struct hdd_fat16_volume *v,struct hdd_fat16_file *f,h16_u32 offset,const void *source,h16_u32 count,h16_u32 *done)
{
 h16_u32 cluster_bytes,index,inside,lba,part,n,j;h16_u16 c;const unsigned char *in=source;int s;
 if(!done)return H16_INVALID;
 *done=0;
 if(!v || !f || !v->mounted || f->volume!=v || f->epoch!=v->epoch)return H16_STALE;
 if(!f->writable || !v->write)return H16_READ_ONLY;
 if(offset>f->size || count>f->size-offset || (count && !in))return H16_INVALID;
 if(!count)return H16_OK;
 cluster_bytes=1U<<v->cluster_shift;index=offset>>v->cluster_shift;c=f->first;j=0;
 if(f->cursor_index<=index){c=f->cursor;j=f->cursor_index;}
 while(j<index){s=next(v,c,&c);if(s)return s;j++;}
 f->cursor=c;f->cursor_index=index;
 while(count){
  if(!cluster_valid(v,c))return H16_CHAIN;
  inside=(offset&(cluster_bytes-1));lba=v->data_lba+(((h16_u32)c-2)<<(v->cluster_shift-9))+inside/512;part=inside%512;
  n=512-part;if(n>count)n=count;
  if(part || n<512){s=sector(v,lba,v->data);if(s)return s;}
  for(j=0;j<n;j++)v->data[part+j]=in[*done+j];
  if(lba>=v->sectors || v->write(v->context,v->base+lba,v->data))return H16_IO;
  *done+=n;offset+=n;count-=n;
  if(count && (offset&(cluster_bytes-1))==0){s=next(v,c,&c);if(s)return s;f->cursor=c;f->cursor_index++;}
 }
 return H16_OK;
}
