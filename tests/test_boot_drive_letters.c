/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../src/drive_state.h"
#include "../src/drive_control.h"
static unsigned status_unit;
static int status(unsigned unit,unsigned mode){assert(mode==0);status_unit=unit;return 7;}
int main(void)
{
 for(unsigned boot=0;boot<4;++boot){
  struct drive_state s;unsigned seen=0;drive_initialize(&s,boot);
  assert(s.current==0&&s.mounted==boot);
  for(unsigned letter=0;letter<26;++letter){unsigned physical=s.physical[letter];assert(physical<26);assert(!(seen&(1U<<physical)));seen|=1U<<physical;assert(drive_logical(&s,physical)==letter);}
  assert(drive_requested(&s,"A:\\FILE")==boot&&drive_requested(&s,"FILE")==boot);
  assert(!drive_mounted_path(&s,"A:\\FILE"));assert(drive_request_number(&s,0)==boot+1);
  assert(drive_control_status(&s,1,status)==7&&status_unit==boot);
  assert(drive_change(&s,1)==26&&s.current==1);assert(drive_requested(&s,"relative")==s.physical[1]);
  assert(drive_change(&s,0)==26&&s.current==0);
  assert(drive_exchange(&s,1,2)==0);assert(drive_logical(&s,boot)==1);
  (void)drive_exchange(&s,65535U,65535U);assert(drive_logical(&s,boot)==0&&s.current==0);
  struct drive_state before=s;assert(drive_exchange(&s,27,1)==-15&&!memcmp(&s,&before,sizeof s));
  assert(drive_requested(&s,"?:bad")==26&&drive_request_number(&s,27)==27);
 }
 struct drive_state s;drive_initialize(&s,1);assert(s.physical[0]==1&&s.physical[1]==0&&s.physical[2]==2&&s.physical[3]==3);
#ifdef FUMAN_HDD_BOOT
 drive_initialize(&s,2);assert(s.physical[0]==2&&s.physical[1]==0&&s.physical[2]==4&&s.physical[4]==1);
#endif
 puts("PASS boot-first letters: A boot identity, ordered remainder, physical IO, exchange/reset and invalid requests");
}
