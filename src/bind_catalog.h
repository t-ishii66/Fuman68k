/* Own bounded reader for the observed two-module BIND catalog convention.
 * Internal statuses are NOT DOS errors. No private OS/tool implementation used.
 * Name lookup deliberately exact8.3 until public case/path probes establish policy.
 */
#ifndef FUMAN_BIND_CATALOG_H
#define FUMAN_BIND_CATALOG_H
#define BIND_OK 0
#define BIND_PLAIN 1
#define BIND_INVALID 2
#define BIND_IO 3
#define BIND_INDEX 4
#define BIND_NAME 5
struct bind_reader { void *context;int (*read_at)(void *,unsigned long,unsigned char *,unsigned);unsigned long bytes; };
struct bind_catalog { unsigned long table;unsigned count; };
struct bind_member { unsigned long offset,bytes; };
static inline unsigned long bind_be32(const unsigned char *p)
{ return ((unsigned long)p[0]<<24)|((unsigned long)p[1]<<16)|((unsigned long)p[2]<<8)|p[3]; }
static inline int bind_read(const struct bind_reader *r,unsigned long at,unsigned char *out,unsigned n)
{
 if(at>r->bytes || n>r->bytes-at)return BIND_INVALID;
 return r->read_at(r->context,at,out,n)==(int)n ? BIND_OK : BIND_IO;
}
static inline int bind_open(const struct bind_reader *r,struct bind_catalog *result)
{
 unsigned char h[64],row[32];unsigned long table,at,previous=0,count;unsigned n,i;int status;
 status=bind_read(r,0,h,64);if(status)return status;
 if(h[0]!='H'||h[1]!='U')return BIND_INVALID;
 table=bind_be32(h+60);if(!table){result->table=0;result->count=1;return BIND_PLAIN;}
 if(table<64 || table>r->bytes || (r->bytes-table)%32)return BIND_INVALID;
 count=(r->bytes-table)/32;if(!count || count>256)return BIND_INVALID;n=(unsigned)count;
 for(i=0;i<n;++i){
  status=bind_read(r,table+32UL*i,row,32);if(status)return status;
  at=bind_be32(row+28);
  if((i==0 && at!=0) || (i && at<=previous) || at>table || table-at<64)return BIND_INVALID;
  if(i && at-previous<64)return BIND_INVALID;
  previous=at;
 }
 result->table=table;result->count=n;return BIND_OK;
}
static inline int bind_select(const struct bind_reader *r,const struct bind_catalog *c,unsigned index,struct bind_member *out)
{
 unsigned char row[32],h[2];unsigned long begin,end;int status;
 if(index>=c->count)return BIND_INDEX;
 if(!c->table){begin=0;end=r->bytes;}
 else{
  status=bind_read(r,c->table+32UL*index,row,32);if(status)return status;begin=bind_be32(row+28);
  if(index+1<c->count){status=bind_read(r,c->table+32UL*(index+1),row,32);if(status)return status;end=bind_be32(row+28);}else end=c->table;
 }
 if(end<begin || end-begin<64)return BIND_INVALID;
 status=bind_read(r,begin,h,2);if(status)return status;if(h[0]!='H'||h[1]!='U')return BIND_INVALID;
 out->offset=begin;out->bytes=end-begin;return BIND_OK;
}
static inline int bind_lookup_exact(const struct bind_reader *r,const struct bind_catalog *c,const unsigned char name83[11],unsigned *index)
{
 unsigned char row[32];unsigned i,j;int status;
 if(!c->table)return BIND_NAME;
 for(i=0;i<c->count;++i){status=bind_read(r,c->table+32UL*i,row,32);if(status)return status;
  for(j=0;j<11 && row[j]==name83[j];++j){}
  if(j==11){*index=i;return BIND_OK;}
 }
 return BIND_NAME;
}
#endif
