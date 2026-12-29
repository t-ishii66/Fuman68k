# SPDX-License-Identifier: MIT
CC = m68k-xelf-gcc
OUTPUT ?= ../../build/boot-floppy
.PHONY: all
all: $(OUTPUT)/FDD1.X
$(OUTPUT)/FDD1.X: entry.s driver.c profile.h ../../src/block_write_status.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) -m68000 -Os -ffreestanding -fno-builtin -funsigned-char -Wall -Wextra -Werror -I../../src -nostartfiles -nostdlib -Wl,-e,_start entry.s driver.c -lgcc -o $@
