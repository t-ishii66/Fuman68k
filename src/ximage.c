/* Original HU parser and relocation/BSS implementation. */
#include "ximage.h"
#include "xvalidate.h"
#include "copy_forward.h"
#include <limits.h>
#include <stdint.h>
typedef unsigned char u8;
typedef unsigned long u32;
typedef unsigned int alias32 __attribute__((__may_alias__,__aligned__(2)));
typedef char alias32_must_be_32_bits[(sizeof(alias32)*CHAR_BIT==32)?1:-1];
static void clear_bytes(u8 *to,u32 bytes)
{
    while(bytes && ((uintptr_t)to&3U)) {*to++=0;--bytes;}
    while(bytes>=4) {*(alias32 *)to=0;to+=4;bytes-=4;}
    while(bytes) {*to++=0;--bytes;}
}
static unsigned short be16(const u8 *p) { return ((unsigned short)p[0] << 8) | p[1]; }
/* MC68000 longwords need even alignment, including fixups at address mod4=2.
 * Convert explicitly on little-endian hosts so sanitizer tests use this path
 * with the same HU byte order as the target. Odd image buffers stay bytewise. */
static alias32 native_be32(alias32 value) {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return __builtin_bswap32(value);
#elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return value;
#else
#error Unsupported byte order
#endif
}
static u32 be32(const u8 *p) {
    /* Keep the validated longword access intact instead of allowing GCC to
     * merge it with the odd-pointer byte fallback into four byte loads. */
    if (!((uintptr_t)p&1U)) return native_be32(*(const volatile alias32 *)p);
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}
static void put32(u8 *p, u32 v) {
    if (!((uintptr_t)p&1U)) {
        *(alias32 *)p=native_be32((alias32)v);return;
    }
    p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16);
    p[2] = (u8)(v >> 8); p[3] = (u8)v;
}
int x_image_prepare(u8 *image, u32 file_size, u32 capacity,
                    u32 relocation_base, struct x_image *result) {
    u32 text, data, bss, reloc, symbols, entry, fix;
    u8 *reloc_ptr, *reloc_end, *bss_start;
    if (file_size < 64 || file_size > capacity) return -11;
    if (image[0] != 'H' || image[1] != 'U') {
        return -11;
    }
    entry = be32(image + 8);
    text = be32(image + 12); data = be32(image + 16);
    bss = be32(image + 20); reloc = be32(image + 24);
    symbols = be32(image + 28);
    if (!x_sections_valid(file_size, entry, text, data, bss, reloc,
                          symbols, capacity)) {
        return -11;
    }
    /* Remove the 64-byte HU header. Ascending copy is safe for overlap. */
    fuman_copy_forward(image,image+64,text+data+reloc);
    reloc_ptr = image + text + data;
    reloc_end = reloc_ptr + reloc;
    fix = 0;
    while (reloc_ptr < reloc_end) {
        u32 delta;
        if (reloc_end - reloc_ptr < 2) goto bad_reloc;
        delta = be16(reloc_ptr); reloc_ptr += 2;
        if (delta == 1) {
            if (reloc_end - reloc_ptr < 4) goto bad_reloc;
            delta = be32(reloc_ptr); reloc_ptr += 4;
        }
        if (!x_fixup_valid(fix, delta, text + data)) goto bad_reloc;
        fix += delta;
        put32(image + fix, be32(image + fix) + relocation_base);
    }
    bss_start = image + text + data;
    clear_bytes(bss_start,bss);
    result->entry = entry;
    result->bss_start = text + data;
    result->bss_end = text + data + bss;
    return 0;
bad_reloc:
    return -11;
}
