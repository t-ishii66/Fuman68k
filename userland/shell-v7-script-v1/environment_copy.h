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
/* The caller first validates/copies the environment with fsh_env_copy. */
static inline const char *fsh_env_value(const unsigned char *env,const char *name)
{
 unsigned at=4,n=0;while(name[n])++n;
 while(at<FSH_ENV_BYTES&&env[at]){
  unsigned end=at,i=0;while(end<FSH_ENV_BYTES&&env[end])++end;
  if(end==FSH_ENV_BYTES)return 0;
  while(i<n&&at+i<end&&env[at+i]==(unsigned char)name[i])++i;
  if(i==n&&at+i<end&&env[at+i]=='=')return (const char *)env+at+i+1;
  at=end+1;
 }
 return 0;
}
/* A missing optional default must not displace user entries. Full inherited
 * environments remain usable; callers can still use explicit command paths. */
static inline int fsh_env_default(unsigned char *env,const char *name,const char *setting)
{
 unsigned at=4,n=0,v=0,i;
 if(fsh_env_value(env,name))return 0;
 while(at<FSH_ENV_BYTES&&env[at]){while(at<FSH_ENV_BYTES&&env[at])++at;++at;}
 while(name[n])++n;
 while(setting[v])++v;
 if(at>=FSH_ENV_BYTES||n+v+3>FSH_ENV_BYTES-at)return -13;
 for(i=0;i<n;++i){env[at++]=(unsigned char)name[i];}
 env[at++]='=';
 for(i=0;i<v;++i){env[at++]=(unsigned char)setting[i];}
 env[at++]=0;env[at]=0;
 return 1;
}
#endif
