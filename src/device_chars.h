/* Own external character registry and raw driver transfer, separate from DOS
 * cooked-device policy. Public XC2.0 manual pp629-631 (PDF643-645).
 * READ4/WRITE8 +14 buffer and +18 byte count are INPUTS, not a short-count ABI. */
#ifndef FUMAN_DEVICE_CHARS_H
#define FUMAN_DEVICE_CHARS_H
#include "device_loader.h"
#define DEVICE_CHARS_SLOTS 16U
struct device_chars_entry {
    struct device_loader_header header;
    uint32_t owner,base,end;
    unsigned valid;
};
struct device_chars_state {struct device_chars_entry entry[DEVICE_CHARS_SLOTS];};
struct device_chars_result {unsigned status;uint32_t bytes;};
void device_chars_initialize(struct device_chars_state *);
/* Add returns slot or negative error. No header-chain writes or allocation.
 * Owner and retained range must survive process exit. Duplicate names fail.
 * Built-in/standard-device replacement policy remains with the DOS caller. */
int device_chars_add(struct device_chars_state *,const struct device_loader_header *,
    uint32_t owner,uint32_t base,uint32_t end);
/* Exact eight-byte space-padded name, with SJIS-safe ASCII case folding. */
int device_chars_find(const struct device_chars_state *,const unsigned char name[8]);
/* Only commands4/8. All other commands return -1 without invoking a driver.
 * Zero count succeeds without dispatch. Successful nonzero requests transfer
 * count bytes by the published raw ABI; rewritten request+18 is not an OUTcount.
 * EOF/cooked CTRL-Z, open/close, IOCTRL/status/flush are not implemented here. */
int device_chars_transfer(const struct device_chars_state *,unsigned slot,unsigned command,
    uint32_t buffer,uint32_t count,device_loader_invoke,void *context,
    struct device_chars_result *);
#endif
