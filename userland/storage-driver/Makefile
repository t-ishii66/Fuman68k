# SPDX-License-Identifier: MIT
CC = m68k-xelf-gcc
OUTPUT ?= ../../build/storage-driver
.PHONY: all
all: $(OUTPUT)/SCSIDRV.X
$(OUTPUT)/SCSIDRV.X: entry.s driver.c profile.h ../../src/scsi_spc_pio.c ../../src/scsi_spc_pio.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) -m68000 -Os -ffreestanding -fno-builtin -funsigned-char -Wall -Wextra -Werror -I../../src -nostartfiles -nostdlib -Wl,-e,_start entry.s driver.c ../../src/scsi_spc_pio.c -lgcc -o $@
