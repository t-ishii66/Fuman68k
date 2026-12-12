/* Own CONFIG DEVICE HU loader. No DOS process or allocator dependency.
 * Public references: XC2.0 Programming Manual pp621-636;
 * X68000 Assembly Language Programming Introduction pp296-305. */
#ifndef FUMAN_DEVICE_LOADER_H
#define FUMAN_DEVICE_LOADER_H
#include <stdint.h>
#define DEVICE_LOADER_HU 1U
#define DEVICE_LOADER_RAW 2U /* Explicitly unsupported until a raw ABI is fixed. */
#define DEVICE_LOADER_HEADERS 16U
#define DEVICE_LOADER_REQUEST_BYTES 26U
/* INIT's byte-zero constant is 22, independent of the backing packet size.
 * FILE SYSTEM MANUAL: character/local/remote initialization requests. */
#define DEVICE_LOADER_INIT_CONSTANT 22U
struct device_loader_image {
    unsigned char *bytes;
    uint32_t base,capacity,code_bytes,image_bytes;
};
struct device_loader_header {
    uint32_t address,next,strategy,interrupt;
    uint16_t attribute;
    unsigned char name[8];
};
struct device_loader_result {
    uint32_t resident_end,bpb_table;
    unsigned status,units;
};
/* invoke returns 0 if both calls completed; negative if the trampoline failed.
 * It must call strategy then interrupt with A5=request, in supervisor context.
 * Driver status comes ONLY from request[3]/[4], not D0. */
typedef int (*device_loader_invoke)(void *,uint32_t,uint32_t,unsigned char *);
int device_loader_prepare(unsigned char *bytes,uint32_t file_bytes,
    uint32_t capacity,uint32_t guest_base,unsigned format,struct device_loader_image *out);
int device_loader_header(const struct device_loader_image *,unsigned index,
    struct device_loader_header *out);
/* Re-read the same writable header after INIT. Links/type remain unchanged;
 * fresh entry points must be even and inside the returned resident extent. */
int device_loader_refresh(const struct device_loader_image *,struct device_loader_header *,
    uint32_t resident_end);
int device_loader_validate(const struct device_loader_image *,unsigned *headers);
int device_loader_request_init(unsigned char request[DEVICE_LOADER_REQUEST_BYTES],
    unsigned attribute,uint32_t args_guest,unsigned first_drive);
/* Seed the returned-end field with image.base before invoking INIT. */
int device_loader_initialize(const struct device_loader_image *,unsigned index,
    unsigned char request[DEVICE_LOADER_REQUEST_BYTES],device_loader_invoke,void *context,
    struct device_loader_result *out);
/* Pure layout helper only. upper excludes COMMON/cache/stacks; caller commits. */
int device_loader_reservation(uint32_t upper,uint32_t bytes,uint32_t floor,uint32_t *base);
#endif
