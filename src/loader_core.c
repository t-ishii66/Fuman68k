/* Independent read-only FAT12 .X loader for X68000 2HD floppies. */
#include "program_image.h"
#include "console.h"
#include "files.h"
#include "process_name.h"
#include "block.h"
#include "bootpolicy.h"
#include "secondary_writer.h"
#include "disk_media.h"
#include "ram_probe.h"
#include "ram_boot.h"
#include "common.h"
#include "device_runtime.h"
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;

extern int read_disk(u32 chs, u32 byte_count, void *destination);
extern int run_x(void *psp, void *bss_end, void *cmdline, void *entry, u32 stack_top, unsigned user_entry);
extern unsigned memory_root_begin(unsigned);
extern unsigned memory_block_end(unsigned);
extern void memory_root_cancel(unsigned);
extern unsigned memory_root_kept(void);

static u16 le16(const u8 *p) { return ((u16)p[1] << 8) | p[0]; }
static u32 le32(const u8 *p) {
    return ((u32)p[3] << 24) | ((u32)p[2] << 16) | ((u32)p[1] << 8) | p[0];
}
static void put32(u8 *p, u32 v) {
    p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16);
    p[2] = (u8)(v >> 8); p[3] = (u8)v;
}
static int loader_read_sectors(unsigned long lba,unsigned long count,unsigned char *out)
{
    if(disk_media_boot_check() || disk_media_fs_flags(disk_media_state.boot)) return -13;
    return disk_read_sectors(lba,count,out);
}
static void print(const char *s) {
    register const char *a1 __asm__("a1") = s;
    register u32 d0 __asm__("d0") = 0x21;
    __asm__ volatile("trap #15" : "+d"(d0), "+a"(a1) : : "d1", "memory");
}

volatile struct ram_boot_status ram_boot_status;
struct secondary_writer_workspace *secondary_writer_workspace;
static unsigned boot_console_ready;
static unsigned boot_banner_shown;
static unsigned ram_mode(void)
{
    unsigned short sr;
    __asm__ volatile("move.w %%sr,%0" : "=d"(sr));
    return sr & 0xa700U;
}
static int ram_copy_word(void *context,unsigned long address,ram_probe_word *value,int write)
{
    (void)context;
    return write ? ram_boot_copy(value,(void *)address,4) :
                   ram_boot_copy((const void *)address,value,4);
}
static unsigned long detect_boot_ram(void)
{
    unsigned long slots[RAM_PROBE_MAX_SLOTS];
    ram_probe_word anchor[2]={0,0};
    struct ram_probe_result result;
    unsigned i,mode=ram_mode();
    unsigned long old_bus=*(volatile const unsigned long *)8;
    slots[0]=((unsigned long)anchor+3UL)&~3UL;
    for(i=1;i<RAM_PROBE_MAX_SLOTS;++i)
        slots[i]=i*RAM_BOOT_PAGE_BYTES-0x100UL;
    result=ram_probe_slots(slots,RAM_PROBE_MAX_SLOTS,ram_copy_word,0);
    ram_boot_status.accepted=result.accepted;
    ram_boot_status.stop=(unsigned)result.stop;
    ram_boot_status.restore_failed=result.restore_failed;
    ram_boot_status.vector_ok=*(volatile const unsigned long *)8==old_bus;
    ram_boot_status.mode_ok=ram_mode()==mode;
    if(result.restore_failed || !ram_boot_status.vector_ok || !ram_boot_status.mode_ok ||
       result.accepted<3) return 0;
    return (result.accepted-1)*RAM_BOOT_PAGE_BYTES;
}

void ram_boot_initialize(void)
{
    unsigned long i;
    secondary_writer_workspace=0;
    ram_boot_status.configured=*(volatile const u32 *)0xed0008UL;
    ram_boot_status.physical=ram_boot_status.effective=0;
    ram_boot_status.accepted=ram_boot_status.restore_failed=0;
    ram_boot_status.stop=RAM_PROBE_INVALID;
    ram_boot_status.vector_ok=ram_boot_status.mode_ok=0;
    if (!boot_memory_end(ram_boot_status.configured)) return;
    ram_boot_status.physical=detect_boot_ram();
    ram_boot_status.effective=boot_memory_end_detected(ram_boot_status.configured,
                                                     ram_boot_status.physical);
    if (ram_boot_status.effective) {
        /* The root stack pair ends before this volume-lifetime reservation.
         * It is never part of a root/child malloc arena. */
        unsigned char *work=(unsigned char *)(ram_boot_status.effective+FUMAN_APP_STACK_BYTES);
        for(i=0;i<SECONDARY_WRITER_BYTES;++i) work[i]=0;
        secondary_writer_workspace=(struct secondary_writer_workspace *)work;
        /* Decide from the verified minimum, never from SRAM configuration alone. */
        if(ram_boot_status.configured>=FUMAN_DIRECT_CACHE_MIN_RAM &&
           ram_boot_status.physical>=FUMAN_DIRECT_CACHE_MIN_RAM) {
            direct_clean_cache_init(&secondary_writer_workspace->large_boot,
                work+SECONDARY_WRITER_BYTES);
            direct_clean_cache_init(&secondary_writer_workspace->large_secondary,
                work+SECONDARY_WRITER_BYTES+DIRECT_CLEAN_BYTES);
        }
        {
            unsigned bytes=0;
            int status=files_common_config_bytes(&bytes);
            common_boot_initialize(bytes,ram_boot_status.effective,status);
            /* Keep the driver's own public INIT diagnostics on screen. */
            console_initialize();boot_console_ready=1;
            device_runtime_boot(common_application_end(ram_boot_status.effective));
        }
    }
}

void loader_main(const char *requested) {
    u8 *psp;
    u8 *image;
    u8 *const command = (u8 *)0x3400;
    u8 *const root = (u8 *)FUMAN_ROOT_BASE;
    u8 *const fat = (u8 *)FUMAN_FAT_BASE;
    const u8 *const boot = (const u8 *)0x2000;
    u32 file_size = 0, i;
    struct x_image prepared;
    u32 data_lba, sector_count, cluster_limit;
    u16 cluster = 0;
    u32 memory_end, image_end;
    int result;
    u32 boot_device = *(volatile const u16 *)0x3000;
    int selection, entry_mode, raw;
    struct fat12_layout layout;
    enum fat12_chain_result chain;
    u8 *bss_start;
    const u8 *selected_name = 0;
    if (!boot_device_valid(boot_device)) {
        print("Fuman68k: invalid boot handoff\r\n"); return;
    }
    if(!boot_console_ready)console_initialize();
    boot_console_ready=0;
    if (!boot_banner_shown) {
        /* IOCS B_COLOR: bit2 emphasizes text; -1 queries without changing it.
         * Restore the original attribute before the rest of the banner.
         * https://datacrystal.tcrf.net/wiki/X68k/IOCS */
        unsigned attribute=(unsigned)console_control_iocs(0x22,0xffffU,0,0)&15U;
        console_control_iocs(0x22,attribute|4U,0,0);
        print("Fuman68k");
        console_control_iocs(0x22,attribute,0,0);
        print(" for X680x0/X68000Z version 0.01 (development)\r\n");
        print("Free and Open Source | MIT License | 2026\r\n");
        device_runtime_report();
        files_device_report();
        boot_banner_shown=1;
    }
    if(disk_media_boot_check() || disk_media_fs_flags(disk_media_state.boot)) {
        print("Fuman68k: boot media changed; reset required\r\n"); return;
    }
    /* RAM was checked once before any application was loaded. */
    if (!boot_memory_end(ram_boot_status.configured)) {
        print("Fuman68k: unsupported RAM configuration\r\n"); return;
    }
    memory_end=device_application_end(common_application_end(ram_boot_status.effective));
    if (!memory_end) {
        print("Fuman68k: RAM probe failed\r\n"); return;
    }
    selection = boot_program_selection_mode(boot);
    if (selection < 0) {
        print("Fuman68k: invalid boot selection\r\n"); return;
    }
    entry_mode = boot_entry_mode(boot);
    if (entry_mode < 0) {
        print("Fuman68k: invalid entry mode\r\n"); return;
    }
    result = files_prepare();
    if (result < 0) {
        print(result == -1 ? "Fuman68k: unsupported FAT12 geometry\r\n" :
                            "Fuman68k: filesystem read failed\r\n"); return;
    }
    layout = files_volume()->layout;
    data_lba = layout.data_lba;
    cluster_limit = layout.cluster_limit;
    for (i = 0; i < layout.root_entries; ++i) {
        const u8 *e = root + i * 32;
        if (e[0] == 0) break;
        if (requested ? boot_entry_name_matches(e, (const u8 *)requested) :
                        boot_entry_matches(e, boot, selection)) {
            selected_name = e;
            cluster = le16(e + 26);
            file_size = le32(e + 28);
            break;
        }
    }
    if (!cluster) {
        print("Fuman68k: boot program not found\r\n"); return;
    }
    raw=selected_name[8]=='R' && selected_name[9]==' ' && selected_name[10]==' ';
    if (cluster < 2 || !boot_program_file_fits(file_size, memory_end,raw)) {
        print("Fuman68k: .X file exceeds RAM limits\r\n"); return;
    }
    sector_count = (file_size + 1023) >> 10;
    chain = fat12_chain_check(fat, cluster_limit, cluster, sector_count);
    /* The same optional boundary-cursor cluster accepted by DOS file reads. */
    if (chain == FAT12_CHAIN_LONG && !(file_size & 1023) &&
        fat12_chain_check(fat, cluster_limit, cluster, sector_count + 1) == FAT12_CHAIN_OK)
        chain = FAT12_CHAIN_OK;
    if (chain != FAT12_CHAIN_OK) {
        if (chain == FAT12_CHAIN_CYCLE) print("Fuman68k: cyclic FAT chain\r\n");
        else if (chain == FAT12_CHAIN_SHORT) print("Fuman68k: short FAT chain\r\n");
        else if (chain == FAT12_CHAIN_LONG) print("Fuman68k: long FAT chain\r\n");
        else print("Fuman68k: invalid FAT cluster\r\n");
        return;
    }
    psp=(u8 *)memory_root_begin(memory_end);
    if(!psp) { print("Fuman68k: no contiguous application memory\r\n"); return; }
    image=psp+256;
    image_end=memory_block_end((unsigned)psp);
    if(image_end<(u32)image || (sector_count<<10)>image_end-(u32)image) {
        print("Fuman68k: .X file exceeds available memory\r\n");
        memory_root_cancel((unsigned)psp);return;
    }
    for (i = 0; i < sector_count;) {
        u32 lba, count = 1, j;
        u16 next;
        if (cluster < 2 || cluster > cluster_limit) {
            print("Fuman68k: .X read failed\r\n"); goto load_failed;
        }
        lba = data_lba + cluster - 2;
        while (count < sector_count - i && count < 8 - (lba & 7) &&
               cluster + count <= cluster_limit &&
               fat12_next(fat, cluster + count - 1) == cluster + count)
            ++count;
        if (loader_read_sectors(lba, count, image + (i << 10)) < 0) {
            print("Fuman68k: .X read failed\r\n"); goto load_failed;
        }
        next = cluster;
        for (j = 0; j < count; ++j) next = fat12_next(fat, next);
        i += count;
        cluster = next;
        if (i < sector_count && cluster >= 0xff8) {
            print("Fuman68k: short FAT chain\r\n"); goto load_failed;
        }
    }
    if (program_image_prepare(image, file_size, image_end - (u32)image,
                        (u32)image, raw ?
                        PROGRAM_FORMAT_R : PROGRAM_FORMAT_X, &prepared) < 0) {
        print("Fuman68k: invalid .X image\r\n"); goto load_failed;
    }
    bss_start = image + prepared.bss_start;
    for (i = 16; i < 256; ++i) psp[i] = 0;
    if (process_name_set_entry(psp, selected_name, (boot_device >> 8) & 3) < 0) {
        print("Fuman68k: invalid process filename\r\n"); goto load_failed;
    }
    files_process_begin((unsigned)psp);
    put32(psp + 0x30, (u32)bss_start);
    put32(psp + 0x34, (u32)bss_start);
    command[0] = 0;
    command[1] = 0;
    print("Fuman68k: starting ");
    print((const char *)psp + 0xc4);
    print("\r\n");
    result = run_x(psp, image + prepared.bss_end, command, image + prepared.entry, memory_end + FUMAN_APP_STACK_BYTES, (unsigned)entry_mode);
    if ((u32)result > 0xffffUL && !memory_root_kept()) {
        print("Fuman68k: invalid F-line instruction\r\n");
    } else {
        char status[5];
        const char *digits = "0123456789ABCDEF";
        for (i = 0; i < 4; ++i)
            status[i] = digits[((u32)result >> ((3 - i) * 4)) & 15];
        status[4] = 0;
        print("Fuman68k: exit status "); print(status); print("\r\n");
    }
    return;
load_failed:
    memory_root_cancel((unsigned)psp);
}
