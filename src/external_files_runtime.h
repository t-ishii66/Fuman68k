/* Included by the namespace owner after drive/identity state declarations. */
#ifndef FUMAN_EXTERNAL_FILES_RUNTIME_H
#define FUMAN_EXTERNAL_FILES_RUNTIME_H
#include "external_file_bridge.h"
#include "device_runtime.h"
extern void console_puts(const char *) __attribute__((weak));
#pragma weak device_runtime_count
#pragma weak device_runtime_drive
#pragma weak device_runtime_unit
#pragma weak device_runtime_bpb
#pragma weak device_runtime_header
#pragma weak device_runtime_dpb
#pragma weak device_runtime_alloc
#pragma weak device_runtime_read
#pragma weak device_runtime_write
#pragma weak device_runtime_check
#pragma weak external_volume_initialize
#pragma weak external_volume_mount
#pragma weak external_volume_check
#pragma weak external_volume_read
#pragma weak external_volume_write
#pragma weak external_volume_cached_read
#pragma weak external_volume_prepare
#pragma weak external_volume_flush
static struct external_volume *external_devices[DEVICE_RUNTIME_UNITS];
static unsigned char external_attached[DEVICE_RUNTIME_UNITS];
static unsigned char external_status[DEVICE_RUNTIME_UNITS];
static unsigned external_index(unsigned unit)
{unsigned i;if(device_runtime_drive)for(i=0;i<DEVICE_RUNTIME_UNITS;++i)if(external_attached[i]&&device_runtime_drive(i)==unit)return i;return DEVICE_RUNTIME_UNITS;}
static struct external_volume *external_by_unit(unsigned unit)
{
 unsigned i=external_index(unit);
#ifdef FUMAN_HDD_BOOT
 if(i==DEVICE_RUNTIME_UNITS && device_runtime_count && device_runtime_drive && device_runtime_count() && unit==device_runtime_drive(0)) {
  files_device_attach();i=external_index(unit); /* First insertion of the own FD1 adapter. */
 }
#endif
 return i<DEVICE_RUNTIME_UNITS?external_devices[i]:0;
}
static struct external_volume *external_by_id(unsigned id)
{unsigned i=id-EXTERNAL_VOLUME_FIRST_ID;return id>=EXTERNAL_VOLUME_FIRST_ID&&i<DEVICE_RUNTIME_UNITS&&external_attached[i]?external_devices[i]:0;}
static unsigned external_id_unit(unsigned id)
{return device_runtime_drive(id-EXTERNAL_VOLUME_FIRST_ID);}
static int external_driver_read(void *ctx,unsigned long l,unsigned long n,unsigned char *p)
{return device_runtime_read((unsigned)(unsigned long)ctx,l,n,p);}
static int external_driver_write(void *ctx,unsigned long l,unsigned long n,const unsigned char *p)
{return device_runtime_write((unsigned)(unsigned long)ctx,l,n,p);}
static int external_driver_check(void *ctx)
{return device_runtime_check((unsigned)(unsigned long)ctx);}
#define EXTERNAL_SHIMS(N) \
static int external_read_##N(unsigned long l,unsigned long n,unsigned char *p){return external_volume_read(external_devices[N],l,n,p);} \
static int external_write_##N(unsigned long l,unsigned long n,const unsigned char *p){return external_volume_write(external_devices[N],l,n,p);} \
static int external_cached_##N(unsigned long l,unsigned long n,unsigned char *p){return external_volume_cached_read(external_devices[N],l,n,p);}
EXTERNAL_SHIMS(0)
EXTERNAL_SHIMS(1)
EXTERNAL_SHIMS(2)
EXTERNAL_SHIMS(3)
#undef EXTERNAL_SHIMS
static int external_dpb(unsigned index,unsigned char *out,const char *path,unsigned cluster)
{
 struct external_volume *v=external_devices[index];unsigned i,n=0,unit=device_runtime_unit?device_runtime_unit(index):out[1];
 while(n<62&&path[n])++n;
 if(n==62)return -13;
 for(i=0;i<30;++i)out[i]=0;
 out[0]=(unsigned char)device_runtime_drive(index);out[1]=(unsigned char)unit;
 dpb_word(out+2,1024);dpb_word(out+6,v->actual.fat_lba);
 out[8]=v->actual.fat_count;out[9]=(unsigned char)v->actual.fat_sectors;
 dpb_word(out+10,v->actual.root_entries);dpb_word(out+12,v->actual_data);
 dpb_word(out+14,v->volume.layout.cluster_limit);dpb_word(out+16,v->actual_root);
 dpb_long(out+18,device_runtime_header(index));out[22]=v->actual.media;out[23]=255;
 dpb_long(out+24,index+1<device_runtime_count()?(unsigned long)device_runtime_dpb(index+1):0xffffffffUL);
 dpb_word(out+28,cluster);out[30]='\\';
 for(i=0;i<n;++i)out[31+i]=(unsigned char)path[i];
 i=31+n;if(n)out[i++]='\\';out[i]=0;
 return 0;
}
static void external_dpb_copy(unsigned index,unsigned char *out,unsigned logical)
{
 unsigned i,n=0;const char *path=external_devices[index]->physical;
 while(path[n])++n;
 n=32+n+(n?1:0);
 for(i=0;i<n;++i)out[i]=device_runtime_dpb(index)[i];
 out[0]=(unsigned char)logical;
}
void files_device_attach(void)
{
 static int (*const read_shims[])(unsigned long,unsigned long,unsigned char *)={external_read_0,external_read_1,external_read_2,external_read_3};
 static int (*const write_shims[])(unsigned long,unsigned long,const unsigned char *)={external_write_0,external_write_1,external_write_2,external_write_3};
 static int (*const cached_shims[])(unsigned long,unsigned long,unsigned char *)={external_cached_0,external_cached_1,external_cached_2,external_cached_3};
 const struct external_volume_ops ops={external_driver_read,external_driver_write,external_driver_check};
 unsigned i,count;
 if(!device_runtime_count || !device_runtime_alloc || !device_runtime_bpb || !device_runtime_drive ||
    !device_runtime_read || !device_runtime_write || !device_runtime_check || !device_runtime_dpb ||
    !device_runtime_header || !external_volume_mount || !external_volume_initialize)return;
 count=device_runtime_count();if(count>DEVICE_RUNTIME_UNITS)count=DEVICE_RUNTIME_UNITS;
 for(i=0;i<count;++i){
  const unsigned char *b=device_runtime_bpb(i);struct external_volume_geometry g;
  struct external_volume *v;
#ifdef FUMAN_HDD_BOOT
  if(external_attached[i])continue;
#else
  if(external_devices[i])continue;
#endif
  if(!b){external_status[i]=3;continue;}
  if(((unsigned)b[0]<<8|b[1])!=1024 || b[2]!=1){external_status[i]=1;continue;}
  g.total_sectors=((unsigned)b[8]<<8)|b[9];g.fat_lba=((unsigned)b[4]<<8)|b[5];
  g.root_entries=(unsigned short)(((unsigned)b[6]<<8)|b[7]);g.fat_count=b[3];g.media=b[10];g.fat_sectors=b[11];
  v=external_devices[i];
  if(!v){v=device_runtime_alloc(sizeof(*v));if(!v){external_status[i]=2;continue;}external_devices[i]=v;}
  external_volume_initialize(v);
  if(external_volume_mount(v,&g,&ops,(void *)(unsigned long)i,read_shims[i],write_shims[i],cached_shims[i])){external_status[i]=3;continue;}
  external_status[i]=0;external_attached[i]=1;(void)external_dpb(i,device_runtime_dpb(i),"",0);
 }
 if(count)dpb_long(block_driver_dpb(3)+24,(unsigned long)device_runtime_dpb(0));
}
static void external_hex(unsigned value)
{char text[5];unsigned i;for(i=0;i<4;++i)text[i]="0123456789ABCDEF"[(value>>(12-4*i))&15];text[4]=0;console_puts(text);}
void files_device_report(void)
{
 static const unsigned char offsets[]={0,2,3,11,8,4,6};
 unsigned i,j,count=device_runtime_count?device_runtime_count():0;
 if(!console_puts)return;
 if(count>DEVICE_RUNTIME_UNITS)count=DEVICE_RUNTIME_UNITS;
 for(i=0;i<count;++i)if(external_status[i]){
#ifdef FUMAN_HDD_BOOT
  if(boot_hdd_active() && i==0 && external_status[i]==3 && device_runtime_check && device_runtime_check(i))continue;
#endif
  const unsigned char *b=device_runtime_bpb(i);char drive[3];
  drive[0]=(char)('A'+drive_logical(&drives,device_runtime_drive(i)));drive[1]=':';drive[2]=0;
  console_puts("DEVICE ");console_puts(drive);
  console_puts(external_status[i]==1?" unsupported sector/cluster size":external_status[i]==2?" workspace allocation failed":" FAT layout or I/O error");
  if(b){
   console_puts(" BPB bps/spc/fats/spf/total/start/root=");
   for(j=0;j<7;++j){unsigned off=offsets[j];if(j)console_puts("/");external_hex(j==0||j>=4?((unsigned)b[off]<<8)|b[off+1]:b[off]);}
  }
  console_puts("\r\n");
 }
}
static unsigned long builtin_dpb_next(unsigned unit)
{return unit!=3?(unsigned long)block_driver_dpb(unit+1):device_runtime_count&&device_runtime_count()?(unsigned long)device_runtime_dpb(0):0xffffffffUL;}
static unsigned namespace_identity(unsigned unit)
{unsigned i=external_index(unit);return i<DEVICE_RUNTIME_UNITS?EXTERNAL_VOLUME_FIRST_ID+i:unit==drives.mounted?0:1;}
static unsigned identity_unit(unsigned id)
{return id>=EXTERNAL_VOLUME_FIRST_ID?external_id_unit(id):id?readonly_volume.unit:drives.mounted;}
static struct file_volume *identity_volume(unsigned id)
{struct external_volume *v=external_by_id(id);return v?&v->volume:id?&readonly_volume.volume:&FILES->volume;}
static unsigned short *identity_cursor(unsigned id)
{struct external_volume *v=external_by_id(id);return v?&v->cursor:id?&readonly_volume.cursor:LOOKUP_CURSOR;}
#endif
