CC = m68k-xelf-gcc
OUTPUT ?= ../../build/storage-check
.PHONY: all
all: $(OUTPUT)/STORCHK.X
$(OUTPUT)/STORCHK.X: main.c ../../src/storage_block.c ../../src/storage_block.h ../../src/scsi_block.c ../../src/scsi_block.h ../../src/sasi_pio.c ../../src/sasi_pio.h ../../src/scsi_spc_pio.c ../../src/scsi_spc_pio.h
	mkdir -p $(OUTPUT)
	$(CC) -m68000 -Os -std=c99 -funsigned-char -Wall -Wextra -Werror -I../../src main.c ../../src/storage_block.c ../../src/scsi_block.c ../../src/sasi_pio.c ../../src/scsi_spc_pio.c -o $@
