#include <assert.h>
#include <string.h>
#include "environment_copy.h"
int main(void){
 struct {unsigned guard;unsigned char env[4096];unsigned end;} out;
 unsigned char in[4096],before[4096];unsigned i;
 out.guard=0x12345678;out.end=0xdeadbeef;
 memset(in,0,sizeof in);in[2]=16;memcpy(in+4,"PATH=B:\\BIN\0temp=B:\\TMP\0\0",26);memcpy(before,in,sizeof in);
 assert(!fsh_env_copy(out.env,in));assert(!memcmp(out.env+4,in+4,26));assert(!memcmp(in,before,sizeof in));assert(out.guard==0x12345678&&out.end==0xdeadbeef);
 in[1]=1;assert(!fsh_env_copy(out.env,in)); /* larger declared capacity; entries fit bounded copy */
 memset(in,'X',sizeof in);in[0]=in[1]=0;in[2]=16;in[3]=0;assert(fsh_env_copy(out.env,in)==-13);for(i=4;i<4096;++i)assert(!out.env[i]);
 assert(!fsh_env_copy(out.env,0)&&out.env[2]==16);assert(!fsh_env_copy(out.env,out.env));
 in[0]=in[1]=in[2]=0;in[3]=5;assert(fsh_env_copy(out.env,in)==-13);
 memset(in,'X',sizeof in);in[0]=in[1]=0;in[2]=16;in[3]=0;in[4094]=in[4095]=0;assert(!fsh_env_copy(out.env,in));assert(!out.env[4094]&&!out.env[4095]);
 assert(out.guard==0x12345678&&out.end==0xdeadbeef);
 fsh_env_empty(out.env);assert(fsh_env_default(out.env,"path","A:\\BIN")==1);
 assert(!strcmp(fsh_env_value(out.env,"path"),"A:\\BIN"));
 memcpy(before,out.env,sizeof before);assert(!fsh_env_default(out.env,"path","B:\\BIN"));assert(!memcmp(before,out.env,sizeof before));
 assert(fsh_env_default(out.env,"VIMINIT","")==1);assert(fsh_env_value(out.env,"VIMINIT")&&!fsh_env_value(out.env,"VIMINIT")[0]);
 assert(!fsh_env_default(out.env,"VIMINIT","set kt=1"));
 memset(out.env+4,'X',4090);out.env[4094]=out.env[4095]=0;memcpy(before,out.env,sizeof before);
 assert(fsh_env_default(out.env,"path","A:\\BIN")==-13&&!memcmp(before,out.env,sizeof before));
 assert(out.guard==0x12345678&&out.end==0xdeadbeef);return 0;
}
