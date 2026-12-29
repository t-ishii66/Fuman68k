/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/boot_hdd_core.h"
#include "../userland/boot-floppy/profile.h"
static unsigned calls,fail_at,cmd,sector,blocks;static void *address;
static int request(unsigned c,unsigned l,unsigned n,void *p){++calls;cmd=c;sector=l;blocks=n;address=p;return calls==fail_at?-15:0;}
static unsigned fd_calls,fd_fail,fd_present=2,fd_commands[8];
static int fd_status(unsigned mode){assert(mode==9);return (int)fd_present;}
static int fd_sector(unsigned command,unsigned lba,unsigned char *data){assert(lba>=5&&lba<=6&&data);fd_commands[fd_calls++]=command;return fd_calls==fd_fail?DISK_WRITE_IO:0;}
int main(void)
{
 unsigned char data[8192];calls=0;
 unsigned char packet[26]={22,0,0};assert(boot_floppy_request_valid(packet));
 packet[2]=4;assert(!boot_floppy_request_valid(packet));packet[0]=26;assert(boot_floppy_request_valid(packet));
 packet[2]=0;assert(!boot_floppy_request_valid(packet));assert(!boot_floppy_request_valid(0));
 assert(disk_write_status(0)==0&&disk_write_status(0x40000000UL)==DISK_WRITE_IO);
 assert(!boot_hdd_transfer(0,8,data,0,request)&&calls==1&&cmd==0x21&&sector==64&&blocks==16&&address==data);
 assert(!boot_hdd_transfer(1231,1,data,0,request)&&sector==2526&&blocks==2);
 unsigned n=calls;assert(boot_hdd_transfer(1232,1,data,0,request)==-1&&calls==n);
 assert(boot_hdd_transfer(1231,2,data,0,request)==-1&&calls==n);
 assert(boot_hdd_transfer(~0UL,1,data,0,request)==-1&&calls==n);
 assert(boot_hdd_transfer(0,0,data,0,request)==-1&&boot_hdd_transfer(0,9,data,0,request)==-1&&boot_hdd_transfer(0,1,0,0,request)==-1&&calls==n);
 calls=0;fail_at=2;assert(boot_hdd_transfer(2,3,data,1,request)==DISK_WRITE_IO&&calls==2&&sector==70&&blocks==2&&address==data+1024);
 calls=0;fail_at=1;assert(boot_hdd_transfer(0,1,data,0,request)==DISK_WRITE_IO&&calls==1);
 fd_calls=0;assert(!boot_floppy_transfer(5,2,data,2,fd_status,fd_sector)&&fd_calls==4&&fd_commands[0]==0x45&&fd_commands[1]==0x41&&fd_commands[2]==0x45&&fd_commands[3]==0x41);
 fd_calls=0;fd_fail=2;assert(boot_floppy_transfer(5,2,data,2,fd_status,fd_sector)==DISK_WRITE_IO&&fd_calls==2);
 fd_calls=0;fd_present=0;assert(boot_floppy_transfer(5,1,data,0,fd_status,fd_sector)==DISK_WRITE_IO&&!fd_calls);
 puts("PASS HDD boot transport: bounds,512/1024 conversion, no IO for invalid ranges, errors and partial-write prefix");
}
