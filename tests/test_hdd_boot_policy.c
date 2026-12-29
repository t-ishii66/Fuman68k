/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#pragma GCC diagnostic ignored "-Wunused-function"
#define FUMAN_HDD_BOOT 1
#include "../src/bootpolicy.h"
int main(void)
{
 assert(boot_device_valid(FUMAN_HDD_HANDOFF));
 for(unsigned unit=0;unit<4;++unit)assert(!boot_device_valid(0x9070UL+(unit<<8)));
 assert(!boot_device_valid(0xa170)&&!boot_device_valid(0xa071)&&!boot_device_valid(0));
 puts("PASS native HDD policy: dedicated handoff only; FD/intermediate and other targets refused");
}
