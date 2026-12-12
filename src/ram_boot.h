#ifndef FUMAN_RAM_BOOT_H
#define FUMAN_RAM_BOOT_H
#define RAM_BOOT_PAGE_BYTES 0x80000UL
#define RAM_BOOT_MAX_BYTES 0xc00000UL
struct ram_boot_status {
    unsigned long configured,physical,effective;
    unsigned accepted,stop,restore_failed,vector_ok,mode_ok;
};
extern volatile struct ram_boot_status ram_boot_status;
void ram_boot_initialize(void);
int ram_boot_copy(const void *source,void *destination,unsigned width);
#endif
