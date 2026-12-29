/* Selected own X68SCSI1/LE-FAT16 C: profile, separate from both FD writers. */
#ifndef FUMAN_HDD_FILES_BRIDGE_H
#define FUMAN_HDD_FILES_BRIDGE_H
#include "hdd_fat16_read.h"
extern int scsi_request(unsigned,unsigned,unsigned,void *);
static struct hdd_fat16_volume hdd_volume;
union hdd_file_slot {struct hdd_fat16_file file;unsigned char bytes[32];};
typedef char hdd_slot_power_two[(sizeof(union hdd_file_slot)==32)?1:-1];
#ifdef __m68k__
/* Cold HDD handle state lives in the resident top arena. This frees scarce
 * kernel BSS for DEVICE code without changing the application heap lifetime. */
static union hdd_file_slot *hdd_open_files;
unsigned files_hdd_workspace_bytes(void)
{return ((sizeof(struct file_name_cache)+3U)&~3U)+sizeof(union hdd_file_slot)*(FILE_DESCRIPTOR_COUNT+1);}
void files_hdd_workspace_begin(void *workspace)
{
 files_names_storage=workspace;
 hdd_open_files=workspace?(union hdd_file_slot *)((unsigned char *)workspace+
     ((sizeof(struct file_name_cache)+3U)&~3U)):0;
 if(NAMES)file_name_cache_init(NAMES);
}
#else
static union hdd_file_slot hdd_open_files[FILE_DESCRIPTOR_COUNT+1];
unsigned files_hdd_workspace_bytes(void){return 0;}
void files_hdd_workspace_begin(void *workspace){(void)workspace;}
#endif
static void hdd_zero(void *p,unsigned n){volatile unsigned char *out=p;while(n--)*out++=0;}
static void hdd_copy(void *p,const void *q,unsigned n){volatile unsigned char *out=p;const unsigned char *in=q;while(n--)*out++=*in++;}
static unsigned hdd_attempted;
static unsigned hdd_be32(const unsigned char *p)
{return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3];}
static int hdd_read_sector(void *context,unsigned lba,unsigned char *out)
{(void)context;return scsi_request(0x21,lba,1,out);}
static int hdd_write_sector(void *context,unsigned lba,const unsigned char *in)
{(void)context;return scsi_request(0x22,lba,1,(void *)in);}
static int hdd_equal(const unsigned char *p,const char *s,unsigned n)
{unsigned i;for(i=0;i<n;i++)if(p[i]!=(unsigned char)s[i])return 0;return 1;}
static int hdd_prepare(void)
{
#ifdef FUMAN_HDD_BOOT
 return -13; /* The native boot volume replaces this legacy C: data profile. */
#else
 unsigned char *p=hdd_volume.data;unsigned capacity,start,length,last;
 if(hdd_volume.mounted)return 0;
#ifdef __m68k__
 if(!hdd_open_files)return -13;
#endif
 if(hdd_attempted)return -13;
 hdd_attempted=1;
 if(scsi_request(0x25,0,0,p))return -13;
 last=hdd_be32(p);if(last==0xffffffffU || hdd_be32(p+4)!=512)return -13;
 capacity=last+1;
 if(capacity!=32768 || hdd_read_sector(0,0,p))return -13;
 if(!hdd_equal(p,"X68SCSI1",8) || p[8]!=2 || p[9] || hdd_be32(p+10)!=capacity || p[14]!=1 ||
    !hdd_equal(p+16,"Fuman independent FAT16 Linux data disk v1",40))return -13;
 if(hdd_read_sector(0,4,p) || !hdd_equal(p,"X68K",4) || !hdd_equal(p+16,"Human68k",8))return -13;
 if(hdd_be32(p+4)!=capacity/2 || hdd_be32(p+8)!=capacity/2 || hdd_be32(p+12)!=capacity/2)return -13;
 start=hdd_be32(p+24);length=hdd_be32(p+28);
 if((start>>24)!=2 || (start&0xffffffU)!=32 || length!=16352)return -13;
 start=(start&0xffffffU)*2;length*=2;
 if(hdd_fat16_mount(&hdd_volume,hdd_read_sector,0,capacity,start,length))return -13;
 hdd_fat16_enable_inplace(&hdd_volume,hdd_write_sector);return 0;
#endif
}
static int hdd_file(const struct file_handle *f)
{
#ifdef FUMAN_HDD_BOOT
 (void)f;return 0;
#else
 return f && f->first!=FILE_DEVICE && volume_identity_of(&volume_identity,f)==2;
#endif
}
static int hdd_path(const char *name)
{return drive_requested(&drives,name)==2 && !hdd_prepare();}
static const char *hdd_leaf(const char *name)
{
 unsigned i;if(name[0] && name[1]==':')name+=2;
 if(human_path_separator((unsigned char)*name))name++;
 if(name[0]=='.' && human_path_separator((unsigned char)name[1]))name+=2;
 for(i=0;i<64;i++){
  if(!name[i])return name;
  if(human_name_lead((unsigned char)name[i])){if(i+1>=64||!name[i+1])return 0;++i;}
  else if(human_path_separator((unsigned char)name[i])||name[i]==':')return 0;
 }
 return 0;
}
static int hdd_open(const char *name,unsigned mode)
{
 struct hdd_fat16_file opened;struct file_handle entry;unsigned char physical[32],logical[21];
 const char *leaf=hdd_leaf(name);unsigned id;int status;
 hdd_zero(physical,sizeof(physical));
 if(mode>2)return -12;
 if(!leaf || !*leaf)return -5;
 if(hdd_prepare())return -13;
 status=hdd_fat16_open_name_mode(&hdd_volume,leaf,mode!=0,&opened);
 if(status)return status==H16_NOT_FOUND?-2:status==H16_READ_ONLY?-19:-13;
 entry.first=opened.first;entry.size=opened.size;entry.stamp=opened.stamp;
 status=file_allocate(FILES->handles,&entry);if(status<0)return status;
 id=FILES->handles[status].used;hdd_copy(&hdd_open_files[id].file,&opened,sizeof(opened));
 FILES->ownership.descriptor[status]=FILES->ownership.current;FILES->access[id]=(unsigned char)mode;FILES->locations[id]=0;
 volume_identity_bind(&volume_identity,FILES->handles,(unsigned)status,2);
 physical[11]=opened.attribute;human_name_encode(leaf,logical);human_name_store(physical,logical);
 file_metadata_bind(METADATA,FILES->handles,(unsigned)status,opened.attribute);
 file_read_recovery_bind(&read_recovery,FILES->handles+status);file_name_cache_bind_entry(NAMES,FILES->handles,(unsigned)status,physical);
 return status;
}
/* Attribute query does not allocate a DOS descriptor or bind handle metadata. */
static int hdd_chmod(const char *name,unsigned attribute)
{
 struct hdd_fat16_file found;const char *leaf;int status;
 if(attribute!=0xffffU)return -12;
 leaf=hdd_leaf(name);if(!leaf)return -3;
 if(hdd_prepare())return -13;
 if(!*leaf || (leaf[0]=='.' && !leaf[1]))return 0x10;
 status=hdd_fat16_open_name(&hdd_volume,leaf,&found);
 return status==H16_OK?found.attribute:status==H16_NOT_FOUND?-2:-13;
}
static int hdd_transfer(struct file_handle *f,void *buffer,unsigned count,int write)
{
 unsigned done=0;int s;
 if((write && FILES->access[f->used]==0) || (!write && FILES->access[f->used]==1))return -12;
 if(write && !count)return -12; /* Truncation is outside the in-place profile. */
 s=write?hdd_fat16_write(&hdd_volume,&hdd_open_files[f->used].file,f->position,buffer,count,&done):
         hdd_fat16_read(&hdd_volume,&hdd_open_files[f->used].file,f->position,buffer,count,&done);
 f->position+=done;
 return done?(int)done:s==H16_OK?0:s==H16_READ_ONLY||s==H16_INVALID?-12:-13;
}
static void hdd_search_entry(unsigned char *result,const unsigned char *e)
{
 unsigned char name[21];unsigned i;
 result[21]=e[11];result[22]=e[23];result[23]=e[22];result[24]=e[25];result[25]=e[24];
 for(i=0;i<4;i++)result[26+i]=e[31-i];
 hdd_zero(result+30,23);
 human_name_load(e,name);human_name_text(name,(char *)result+30);
}
static int hdd_search_next(unsigned char *result)
{
 unsigned i,j;unsigned char e[32];int s;
 if(hdd_prepare())return -13;
 if(result[0]!='H' || hdd_be32(result+1)!=hdd_volume.epoch || result[19])return -18;
 i=((unsigned)result[5]<<8)|result[6];
 for(;i<hdd_volume.root_entries;i++){
  s=hdd_fat16_root_entry(&hdd_volume,i,e);if(s)return s==H16_NOT_FOUND?-18:-13;
  if(e[0]==0xe5 || (e[11]&0x18) || (e[11]&6&~result[7]))continue;
  for(j=0;j<11;j++)if(result[8+j]!='?' && file_ascii_fold(result[8+j])!=file_ascii_fold(e[j]))break;
  if(j!=11)continue;
  result[5]=(i+1)>>8;result[6]=(unsigned char)(i+1);hdd_search_entry(result,e);return 0;
 }
 return -18;
}
static int hdd_search(unsigned char *result,const char *pattern,unsigned attribute)
{
 const char *leaf=hdd_leaf(pattern);unsigned i,wild=0;unsigned char e[32],name[21],actual[21];int s;
 if(!leaf)return -3;
 if(hdd_prepare())return -13;
 hdd_zero(result,21);
 result[0]='H';result[1]=hdd_volume.epoch>>24;result[2]=hdd_volume.epoch>>16;result[3]=hdd_volume.epoch>>8;result[4]=hdd_volume.epoch;
 result[7]=(unsigned char)(attribute&0x3fU);
 if(!*leaf || (leaf[0]=='.' && !leaf[1])){
  hdd_zero(e,32);
  for(i=0;i<11;i++)e[i]=' ';
  e[0]='.';e[11]=16;result[19]=1;hdd_search_entry(result,e);return 0;
 }
 for(i=0;leaf[i];i++)if(leaf[i]=='*'||leaf[i]=='?')wild=1;
 if(wild){if(!file_pattern83(leaf,result+8))return -3;return hdd_search_next(result);}
 if(!human_name_encode(leaf,name))return -3;
 for(i=0;i<hdd_volume.root_entries;i++){
  s=hdd_fat16_root_entry(&hdd_volume,i,e);if(s)return s==H16_NOT_FOUND?-2:-13;
  if(e[0]==0xe5 || (e[11]&0x18))continue;
  human_name_load(e,actual);if(!human_name_equal(actual,name,1))continue;
  result[19]=1;hdd_search_entry(result,e);return 0;
 }
 return -2;
}
#endif
