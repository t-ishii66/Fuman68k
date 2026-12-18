/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include "fx_terminal_cases.h"
int main(void)
{
 int result=fx_terminal_cases();
 if(result){fprintf(stderr,"FX terminal failure at line %d\n",result);return 1;}
 printf("PASS FX terminal isolation, bounded input, stale handles, SJIS/CSI/scroll/chunk guards; state=%lu bytes\n",(unsigned long)sizeof(struct fx_system));
 return 0;
}
