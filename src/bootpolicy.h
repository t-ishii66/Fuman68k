/* Fuman68k-owned boot policy; not a Human68k on-disk structure. */
#ifndef FUMAN_BOOTPOLICY_H
#define FUMAN_BOOTPOLICY_H

#include "layout.h"
#include "boot_hdd.h"
#include "human_name.h"
#define FUMAN_RAM_CAP 0xc00000UL
#define FUMAN_TOP_RESERVE 0x10000UL
#define FUMAN_APP_STACK_BYTES 0x2000UL

static int boot_device_valid(unsigned long device)
{
#ifdef FUMAN_HDD_BOOT
    return device==FUMAN_HDD_HANDOFF;
#else
    return device >= 0x9070UL && device <= 0x9370UL &&
           (device & 0xffUL) == 0x70UL;
#endif
}

static unsigned long boot_memory_end(unsigned long configured_ram)
{
    /* Accept the supported 1..12 MiB configurations, in 512 KiB units.
     * This is the IPL/SRAM configuration, not a destructive RAM probe.
     */
    if (configured_ram < 0x100000UL || configured_ram > 0xc00000UL ||
        (configured_ram & 0x7ffffUL)) return 0;
    if (configured_ram > FUMAN_RAM_CAP) configured_ram = FUMAN_RAM_CAP;
    return configured_ram - FUMAN_TOP_RESERVE - FUMAN_APP_STACK_BYTES - SECONDARY_WRITER_BYTES -
        (configured_ram >= FUMAN_DIRECT_CACHE_MIN_RAM ? FUMAN_DIRECT_CACHE_BYTES : 0);
}

static inline unsigned long boot_memory_end_detected(unsigned long configured_ram,
                                                     unsigned long physical_ram)
{
    if (!boot_memory_end(configured_ram) || physical_ram<0x100000UL ||
        physical_ram>0xc00000UL || (physical_ram&0x7ffffUL)) return 0;
    if (configured_ram>physical_ram) configured_ram=physical_ram;
    return boot_memory_end(configured_ram);
}

static int boot_file_fits(unsigned long bytes, unsigned long memory_end)
{
    unsigned long capacity;
    if (memory_end < FUMAN_IMAGE_BASE || bytes < 64) return 0;
    capacity = memory_end - FUMAN_IMAGE_BASE;
    /* The final disk read writes the complete sector, including padding. */
    return bytes <= 0x100000UL && (bytes + 1023) / 1024 <= capacity / 1024;
}
static inline int boot_program_file_fits(unsigned long bytes,
    unsigned long memory_end,unsigned raw)
{
    if(raw) {
        if(!bytes) return 0;
        if(bytes<64) bytes=64; /* Same whole-sector read bound for tiny R. */
    }
    return boot_file_fits(bytes,memory_end);
}

/* Offset 32: FB01; offset 36: uppercase, space-padded 8.3 filename.
 * Old images with zeroed bytes 32..46 retain first-.X selection.
 * Return -1 for unknown/invalid configuration, 0 for legacy, 1 for explicit.
 */
static inline int boot_selection_formats(const unsigned char *boot,unsigned raw)
{
    unsigned i;
    int nonzero = 0, spaces = 0;
    for (i = 32; i < 47; ++i) nonzero |= boot[i];
    if (!nonzero) return 0;
    if (boot[32] != 'F' || boot[33] != 'B' || boot[34] != '0' ||
        boot[35] != '1' || boot[36] == ' ') return -1;
    for (i = 36; i < 44; ++i) {
        unsigned char c = boot[i];
        if (c == ' ') spaces = 1;
        else if (spaces || !((c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_' || c == '-')) return -1;
    }
    return (boot[44] == 'X' || (raw && boot[44] == 'R')) &&
        boot[45] == ' ' && boot[46] == ' ' ? 1 : -1;
}
/* Retain the original X-only policy for old fixtures and its public tests. */
static inline int boot_selection_mode(const unsigned char *boot)
{ return boot_selection_formats(boot,0); }
static inline int boot_program_selection_mode(const unsigned char *boot)
{ return boot_selection_formats(boot,1); }

/* Offset48 is our own entry policy: 0 legacy SUP, 1 Human-compatible USER. */
static inline int boot_entry_mode(const unsigned char *boot)
{
    return boot[48]<=1 ? boot[48] : -1;
}

static int boot_entry_name_matches(const unsigned char *entry, const unsigned char *name)
{
    if (!entry[0] || entry[0] == 0xe5 || (entry[11] & 0x18)) return 0;
    return human_name_key_equal(entry,name);
}
static int boot_entry_matches(const unsigned char *entry,
                             const unsigned char *boot, int mode)
{
    if (mode < 0 || !entry[0] || entry[0] == 0xe5 || (entry[11] & 0x18)) return 0;
    if (!mode) return entry[8] == 'X' && entry[9] == ' ' && entry[10] == ' ';
    return boot_entry_name_matches(entry, boot + 36);
}
#endif
