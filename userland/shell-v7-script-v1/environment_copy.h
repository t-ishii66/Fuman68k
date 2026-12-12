#ifndef FSH_ENVIRONMENT_COPY_H
#define FSH_ENVIRONMENT_COPY_H
#define FSH_ENV_BYTES 4096U
static inline void fsh_env_empty(unsigned char *out)
{
 unsigned i;for(i=0;i<FSH_ENV_BYTES;++i)out[i]=0;
 out[2]=(unsigned char)(FSH_ENV_BYTES>>8);out[3]=(unsigned char)FSH_ENV_BYTES;
}
static inline int fsh_env_copy(unsigned char *out,const unsigned char *in)
{
 unsigned size,limit,i,end=0;
 if(!in){fsh_env_empty(out);return 0;}
 size=((unsigned)in[0]<<24)|((unsigned)in[1]<<16)|((unsigned)in[2]<<8)|in[3];
 if(size<6){fsh_env_empty(out);return -13;}
 limit=size<FSH_ENV_BYTES?size:FSH_ENV_BYTES;
 for(i=4;i+1<limit;++i)if(!in[i]&&!in[i+1]){end=i+2;break;}
 if(!end){fsh_env_empty(out);return -13;}
 /* Copy the complete entry list before clearing spare capacity: in==out is valid. */
 for(i=4;i<end;++i)out[i]=in[i];
 for(i=end;i<FSH_ENV_BYTES;++i)out[i]=0;
 out[0]=out[1]=0;out[2]=(unsigned char)(FSH_ENV_BYTES>>8);out[3]=(unsigned char)FSH_ENV_BYTES;
 return 0;
}
#endif
