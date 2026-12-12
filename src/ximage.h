/* Independently implemented HU image preparation, shared by all loaders. */
#ifndef FUMAN_XIMAGE_H
#define FUMAN_XIMAGE_H
struct x_image {
    unsigned long entry, bss_start, bss_end;
};
/* image contains file_size bytes; capacity includes the complete input file.
 * A rejected relocation may leave image modified. Outputs change on success only.
 * relocation_base is a guest address, independent of the host buffer address. */
int x_image_prepare(unsigned char *image, unsigned long file_size,
                    unsigned long capacity, unsigned long relocation_base,
                    struct x_image *result);
#endif
