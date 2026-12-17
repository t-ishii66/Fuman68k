/* SPDX-License-Identifier: MIT
 * Small foreground launcher. GUI code, static stacks and heap live only in
 * FXSRV.X; this process waits without retaining a second server allocation. */
#include <string.h>
#include <x68k/dos.h>
#define GUI_NAME "FX-WINDOW"
unsigned int _stack_size=8192;
unsigned int _heap_size=4096;
int main(void)
{
 struct dos_prcptr info;
 struct dos_psp *psp;
 char filename[258]="A:\\BIN\\FXSRV.X";
 unsigned char command[258]={0};
 int id,my,status;unsigned owner;
 unsigned char server_name[16];
 memset(&info,0,sizeof(info));strcpy((char *)info.name,GUI_NAME);
 if(_dos_get_pr(-1,&info)>=1){_dos_print("FX-WINDOW: already active\r\n");return 1;}
 my=_dos_get_pr(-2,&info);
 if(my<0){_dos_print("FX-WINDOW: enable PROCESS=8 2 1 in CONFIG.SYS\r\n");return 1;}
 psp=_dos_getpdb();
 if(!psp || _dos_exec2(2,filename,(const char *)command,psp->env)<0){
  _dos_print("FX-WINDOW: cannot locate A:\\BIN\\FXSRV.X\r\n");return 1;
 }
 status=_dos_exec2(0,filename,(const char *)command,psp->env);
 if(status!=0x10000){_dos_print("FX-WINDOW: cannot create resident controller\r\n");return 1;}
 memset(&info,0,sizeof(info));strcpy((char *)info.name,GUI_NAME);
 id=_dos_get_pr(-1,&info);
 if(id<1){_dos_print("FX-WINDOW: resident controller not found; reboot required\r\n");return 1;}
 owner=info.psp_id;memcpy(server_name,info.name,sizeof server_name);
 if(_dos_send_pr(my,id,0xfffb,NULL,0)<0){
  _dos_print("FX-WINDOW: controller wake failed; reboot required\r\n");return 1;
 }
 /* Wait for this controller, not a later task reusing its numeric ID.
  * No timeout frees a resident group still executing user programs. */
 for(;;){
  if(_dos_get_pr(id,&info)<0 || info.psp_id!=owner ||
     memcmp(info.name,server_name,sizeof server_name))break;
  (void)_dos_sleep_pr(100);
 }
 return 0;
}
