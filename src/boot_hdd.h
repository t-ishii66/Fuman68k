/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_BOOT_HDD_H
#define FUMAN_BOOT_HDD_H
#define FUMAN_HDD_HANDOFF 0xa070U
#define FUMAN_HDD_UNIT 2U
#define FUMAN_HDD_BASE 64UL
#define FUMAN_HDD_SECTORS 1232UL
int boot_hdd_active(void);
int boot_hdd_read(unsigned long,unsigned long,unsigned char *);
int boot_hdd_write(unsigned long,unsigned long,const unsigned char *);
int boot_hdd_status(void);
#endif
