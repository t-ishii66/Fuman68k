/* SPDX-License-Identifier: MIT. Pure-state test, not a GUI or a shell. */
#include <stdio.h>
#include <x68k/dos.h>
#include "client.h"
#include "../../tests/fx_terminal_cases.h"
static int bridge_lifetime(void)
{
 static struct terminal_shared shared;
 struct terminal_request request;void *block;int result;
 if(fxc_attach(&shared,0)<0)return -101;
 block=_dos_malloc(64);
 if((int)(long)block<0){(void)fxc_detach();return -102;}
 result=_dos_mfree(block);
 fxc_request(&request,FXT_QUERY);
 if(result<0||fxc_control(&request)!=1){(void)fxc_detach();return -103;}
 return fxc_detach()<0?-104:0;
}
int main(void)
{
 int result=fx_terminal_cases();FILE *f;
 if(!result)result=bridge_lifetime();
 f=fopen("FXPASS.TXT","wb");
 if(result){printf("FX TERMINAL FAIL line %d\n",result);if(f){fputs("FAIL\r\n",f);fclose(f);}return 1;}
 printf("FX TERMINAL PASS\nState: %lu bytes for %u slots\n",(unsigned long)sizeof(struct fx_system),(unsigned)FX_MAX_TERMINALS);
 if(!f)return 2;
 if(fputs("FX TERMINAL PASS\r\n",f)<0){fclose(f);return 3;}
 return fclose(f)?4:0;
}
