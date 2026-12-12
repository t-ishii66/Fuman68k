#ifndef FUMAN_BLOCK_DRIVER_H
#define FUMAN_BLOCK_DRIVER_H
extern unsigned char fuman_block_header[];
void block_driver_initialize(void);
unsigned char *block_driver_dpb(unsigned unit);
unsigned block_driver_request(unsigned char *request);
int files_block_read(unsigned unit,unsigned long sector,unsigned long count,unsigned char *out);
int files_block_media(unsigned unit);
unsigned files_block_write(unsigned unit,unsigned long sector,unsigned long count,
    const unsigned char *source,unsigned verify);
#endif
