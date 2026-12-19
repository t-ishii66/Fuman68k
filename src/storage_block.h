/* SPDX-License-Identifier: MIT */
#ifndef FUMAN_STORAGE_BLOCK_H
#define FUMAN_STORAGE_BLOCK_H
#include <stdint.h>
enum storage_status {
 STORAGE_OK=0,STORAGE_INVALID=-1,STORAGE_IO=-2,STORAGE_NOT_READY=-3,
 STORAGE_UNSUPPORTED=-4,STORAGE_SHORT=-5,STORAGE_PROTOCOL=-6
};
/* Callback reports whole blocks received even on error; uncompleted buffer
 * bytes are unspecified. It must not issue writes or reset a shared bus. */
typedef int (*storage_read_fn)(void *,uint32_t,uint32_t,unsigned char *,uint32_t *);
struct storage_block_device {
 void *context;storage_read_fn read;
 uint32_t sectors,sector_bytes,max_blocks;
};
/* Validate the entire request before I/O, then split it into bounded calls.
 * buffer/completed must not alias the descriptor or backend context. No
 * retry, rollback, implicit sector conversion or writable operation. Negative
 * backend errors propagate unchanged; their interpretation is backend-specific. */
int storage_block_read(const struct storage_block_device *,uint32_t lba,uint32_t count,
    void *buffer,uint32_t buffer_bytes,uint32_t *completed);
#endif
