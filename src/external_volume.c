#include "external_volume.h"
static void zero(unsigned char *p,unsigned long n){while(n--)*p++=0;}
static void word(unsigned char *p,unsigned long v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
void external_volume_initialize(struct external_volume *v)
{zero((unsigned char *)v,sizeof(*v));write_session_init(&v->session);}
static int failed(struct external_volume *v)
{v->cache.failed=1;write_session_fail_io(&v->session,&v->volume,-13);return -13;}
static int transport_ready(struct external_volume *v)
{return v && v->attached && !v->cache.failed && !write_session_blocked(&v->session);}
static int same_sector(const unsigned char *a,const unsigned char *b)
{unsigned i;for(i=0;i<1024;++i)if(a[i]!=b[i])return 0;return 1;}
int external_volume_check(struct external_volume *v)
{
 unsigned long s,copy;int status;const unsigned char *baseline;
 if(!transport_ready(v))return -13;
 status=v->ops.check?v->ops.check(v->context):0;
 if(!status)return 0;
 if(status!=2)return failed(v);
 if(!v->volume.mounted)return 0;
 /* UNKNOWN is not a promise of unchanged media. Compare committed FAT, not
  * in-memory pending reservations, and the committed root directory. Both
  * physical replicas must agree in this foreign-driver profile; own journal
  * recovery and geometry-changing remounts are deliberately not implied. */
 baseline=v->session.writer.ready?v->mirror:v->fat;
 for(copy=0;copy<v->actual.fat_count;++copy)for(s=0;s<v->actual.fat_sectors;++s)
  if(v->ops.read(v->context,v->actual.fat_lba+(copy?v->actual.fat_sectors:0)+s,1,v->scratch) ||
     !same_sector(v->scratch,baseline+s*1024))return failed(v);
 for(s=0;s<v->volume.layout.root_sectors;++s)
  if(v->ops.read(v->context,v->actual_root+s,1,v->scratch) ||
     !same_sector(v->scratch,v->root+s*1024))return failed(v);
 return 0;
}
static int bounds(const struct external_volume *v,unsigned long l,unsigned long n)
{return v && v->attached && n && l<v->virtual_total && n<=v->virtual_total-l;}
static unsigned long physical_sector(const struct external_volume *v,unsigned long l)
{
 unsigned long fats=v->actual.fat_sectors,root=1+2*fats;
 /* Both admitted factors are 1 or 2, so the physical FAT span is 1/2/4.
  * A mask avoids a freestanding MC68000 long-division runtime dependency. */
 if(l<root)return v->actual.fat_lba+((l-1)&((unsigned long)v->actual.fat_count*fats-1));
 return v->actual_root+l-root;
}
int external_volume_read(struct external_volume *v,unsigned long l,unsigned long n,unsigned char *out)
{
 unsigned long i;
 if(!out || !bounds(v,l,n) || !transport_ready(v))return -13;
 for(i=0;i<n;++i){
  if(!l)fuman_copy_forward(out,v->boot,1024);
  else if(v->ops.read(v->context,physical_sector(v,l),1,out))return failed(v);
  ++l;out+=1024;
 }
 return 0;
}
int external_volume_write(struct external_volume *v,unsigned long l,unsigned long n,const unsigned char *in)
{
 unsigned long i;
 if(!in || !l || !bounds(v,l,n) || !transport_ready(v))return -13;
 if(!v->ops.write)return -19;
 for(i=0;i<n;++i){
  if(v->ops.write(v->context,physical_sector(v,l+i),1,in+i*1024))return failed(v);
  sector_writeback_cohere(&v->cache,l+i,1,in+i*1024);
 }
 return 0;
}
int external_volume_cached_read(struct external_volume *v,unsigned long l,unsigned long n,unsigned char *out)
{
 unsigned long i;
 if(!out || !bounds(v,l,n) || !transport_ready(v))return -13;
 for(i=0;i<n;++i)if(sector_writeback_read(&v->cache,l+i,out+i*1024))return failed(v);
 return 0;
}
int external_volume_mount(struct external_volume *v,const struct external_volume_geometry *g,
 const struct external_volume_ops *ops,void *context,
 int (*read_shim)(unsigned long,unsigned long,unsigned char *),
 int (*write_shim)(unsigned long,unsigned long,const unsigned char *),
 int (*cached_read_shim)(unsigned long,unsigned long,unsigned char *))
{
 unsigned long root,data,total;
 if(!v || !g || !ops || !ops->read || !read_shim || !write_shim || !cached_read_shim ||
    v->attached || v->session.error || !g->total_sectors || g->total_sectors>1232 ||
    !g->fat_sectors || g->fat_sectors>2 || !g->root_entries || g->root_entries>192 ||
    (g->fat_count!=1 && g->fat_count!=2) || g->fat_lba>=g->total_sectors)return -13;
 root=g->fat_lba+(unsigned long)g->fat_count*g->fat_sectors;
 data=root+((unsigned long)g->root_entries*32+1023)/1024;
 if(data>=g->total_sectors)return -13;
 total=1+2*(unsigned long)g->fat_sectors+(g->total_sectors-root);
 if(total>1232)return -13;
 /* Freestanding kernel: aggregate assignment can emit a libc memcpy call. */
 v->actual.total_sectors=g->total_sectors;v->actual.fat_lba=g->fat_lba;
 v->actual.fat_sectors=g->fat_sectors;v->actual.root_entries=g->root_entries;
 v->actual.fat_count=g->fat_count;v->actual.media=g->media;
 v->ops.read=ops->read;v->ops.write=ops->write;v->ops.check=ops->check;v->context=context;
 v->actual_root=root;v->actual_data=data;v->virtual_total=total;
 zero(v->boot,sizeof(v->boot));word(v->boot+11,1024);v->boot[13]=1;
 word(v->boot+14,1);v->boot[16]=2;word(v->boot+17,g->root_entries);
 word(v->boot+19,total);v->boot[21]=g->media;word(v->boot+22,g->fat_sectors);
 word(v->boot+24,8);word(v->boot+26,2);
 if(!fat12_layout_read(v->boot,&v->volume.layout))return -13;
 v->attached=1;
 sector_writeback_init(&v->cache,v->slots,EXTERNAL_VOLUME_SLOTS,total,read_shim,write_shim);
 pending_fat_init(&v->pending,v->reservations,EXTERNAL_VOLUME_RESERVATIONS);
 if(external_volume_check(v))return -13;
 if(file_mount(&v->volume,v->boot,v->root,v->fat,v->scratch,cached_read_shim))return failed(v);
 /* A foreign driver can omit a boot sector; its BPB and FAT are sufficient. */
 if(v->fat[0]!=g->media || v->fat[1]!=255 || v->fat[2]!=255)return failed(v);
 return 0;
}
int external_volume_prepare(struct external_volume *v)
{
 int status;
 if(external_volume_check(v) || !v->volume.mounted)return -13;
 if(!v->ops.write)return -19;
 status=write_session_prepare(&v->session,&v->volume,v->boot,v->mirror,v->work,v->cache.write);
 if(status)return -13;
 fat_writer_enable_hint(&v->session.writer);
 fat_writer_enable_recreate_release(&v->session.writer);
 fat_writer_enable_create_residue(&v->session.writer);
 fat_writer_enable_growth_residue(&v->session.writer);
 return 0;
}
int external_volume_flush(struct external_volume *v)
{
 if(external_volume_check(v) || !v->volume.mounted)return -13;
 return file_writeback_flush(&v->cache,&v->pending,&v->session,&v->volume);
}
int external_volume_free(const struct external_volume *v,unsigned long *free,unsigned long *total)
{
 unsigned long c,n=0;
 if(!v || !free || !total || !v->volume.mounted || v->session.error)return -13;
 for(c=2;c<=v->volume.layout.cluster_limit;++c)if(!fat12_next(v->volume.fat,(unsigned short)c))++n;
 *free=n;*total=v->volume.layout.cluster_limit-1;return 0;
}
