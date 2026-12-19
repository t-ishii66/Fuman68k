/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_SCSI_BLOCK_H
#define FUMAN_SCSI_BLOCK_H
#include "storage_block.h"
enum { SCSI_IOCS_READ=0x21,SCSI_IOCS_TESTUNIT=0x24,SCSI_IOCS_READCAP=0x25 };
/* Public IOCS F5: D1=command D2=LBA D3=count D4=target D5=size code A1=buffer.
 * The platform owns the actual IOCS call and availability/serialization.
 * IOCS timeouts remain firmware-dependent; this is not a raw SPC driver. */
typedef int (*scsi_iocs_fn)(void *,unsigned,unsigned,uint32_t,uint32_t,unsigned,void *);
struct scsi_block {
 scsi_iocs_fn call;void *context;
 uint32_t sectors,sector_bytes;unsigned target,size_code,ready;int last_error;
};
int scsi_block_probe(struct scsi_block *,scsi_iocs_fn,void *,unsigned target);
/* Initial READ(6) backend: only LUN0, targets0..6, first 2^21 blocks.
 * No bus reset, write commands or request-sense retry on failure. */
int scsi_block_read(void *,uint32_t,uint32_t,unsigned char *,uint32_t *);
int scsi_block_bind(struct scsi_block *,struct storage_block_device *);
/* Conservative initial platform guard for the public F5 vector: recognized
 * external/internal ROM slots only. Default IPL error handlers and resident
 * RAM drivers are not accepted. Does not read firmware code or identify it. */
int scsi_iocs_rom_available(uint32_t vector);
#endif
