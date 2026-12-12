#ifndef FUMAN_DEVICE_IO_H
#define FUMAN_DEVICE_IO_H
/* IOCS adapters implemented independently in loader.s. */
int device_aux_sense(void);
int device_aux_input_sense(void);
int device_aux_getchar(void);
int device_prn_sense(void);
int device_aux_putchar(unsigned character);
int device_prn_putchar(unsigned character);
#endif
