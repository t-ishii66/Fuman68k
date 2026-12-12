/* Own DOS-file integration. Measured missing=-2/index=-11; invalid catalog
 * metadata is safely rejected as Fuman invalid-X policy, not a new Human claim.
 * Valid catalog module0 uses its slice; invalid metadata falls back to ordinary X.
 */
#ifndef FUMAN_EXEC_BIND_FILE_H
#define FUMAN_EXEC_BIND_FILE_H
#include "bind_catalog.h"
#include "program_image.h"
#include "human_name.h"
struct exec_bind_access {
 void *context;
 int (*seek)(void *,unsigned long);
 int (*read)(void *,unsigned char *,unsigned);
 int error;
};
static inline unsigned exec_bind_control(unsigned md){return md&255U;}
static inline unsigned exec_bind_module(unsigned md){return (md>>8)&255U;}
static inline int exec_bind_at(void *opaque,unsigned long offset,unsigned char *out,unsigned n)
{
 struct exec_bind_access *a=opaque;int status;
 if(offset>0x7fffffffUL){a->error=-11;return -1;}
 status=a->seek(a->context,offset);
 if(status<0){a->error=status;return status;}
 status=a->read(a->context,out,n);
 if(status<0)a->error=status;
 return status;
}
static inline int exec_bind_error(int status,const struct exec_bind_access *a)
{ return status==BIND_IO ? (a->error<0 ? a->error : -13) : status==BIND_NAME ? -2 : -11; }
static inline int exec_bind_slice(struct exec_bind_access *a,unsigned long bytes,
 int format,unsigned module,struct bind_member *out)
{
 struct bind_reader r;struct bind_catalog c;int status;
 out->offset=0;out->bytes=bytes;
 if(format==PROGRAM_FORMAT_X){
  r.context=a;r.read_at=exec_bind_at;r.bytes=bytes;a->error=0;
  status=bind_open(&r,&c);
  if(status==BIND_OK){status=bind_select(&r,&c,module,out);if(status)return exec_bind_error(status,a);}
  else if(status==BIND_IO)return exec_bind_error(status,a);
  else if(module)return -11;
  /* Plain X or invalid catalog metadata at module0 keeps the old full-file
     path; the existing X loader still owns executable section validation. */
 } else if(module)return -11; /* Never read HU/catalog metadata for R/Z. */
 if(out->offset>0x7fffffffUL)return -11;
 return a->seek(a->context,out->offset);
}
static inline int exec_bind_find(struct exec_bind_access *a,unsigned long bytes,const char *name)
{
 struct bind_reader r;struct bind_catalog c;unsigned char wanted[HUMAN_NAME_BYTES],found[HUMAN_NAME_BYTES],row[32];unsigned i;int status;
 if(!name || !human_name_encode(name,wanted))return -2;
 r.context=a;r.read_at=exec_bind_at;r.bytes=bytes;a->error=0;
 status=bind_open(&r,&c);if(status!=BIND_OK)return exec_bind_error(status,a);
 for(i=0;i<c.count;++i){
  status=bind_read(&r,c.table+32UL*i,row,32);if(status)return exec_bind_error(status,a);
  human_name_load(row,found);
  if(human_name_equal(wanted,found,1))return (int)(i<<8);
 }
 return -2;
}
#endif
