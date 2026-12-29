# Standalone Fuman68k v0.01 source build. Requires an existing Human68k-target SDK.
# TOOL is an optional execution prefix; default executes tools on this host.
INDOS_OBJECTS := build/indos-bridge.o
WRITEBACK_OBJECTS_BOOT_MEMORY := build/device-memory.o build/os-work.o
# CONFIG DEVICE support is shared by normal and fault candidates.
WRITEBACK_OBJECTS_DEVICE := build/device-chars.o build/device-loader.o build/config-devices.o build/device-runtime.o build/external-volume.o
WRITEBACK_OBJECTS := $(WRITEBACK_OBJECTS_BOOT_MEMORY) $(WRITEBACK_OBJECTS_DEVICE) build/file-ctty-runtime.o build/sector_writeback.o build/pending_fat.o build/file_writeback.o build/file_deferred.o
WRITEBACK_COMPILE = m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/sector_writeback.o src/sector_writeback.c && m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/pending_fat.o src/pending_fat.c && m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file_writeback.o src/file_writeback.c && m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file_deferred.o src/file_deferred.c
WRITEBACK_SOURCES := src/copy_forward.h src/direct_clean_cache.h src/sector_writeback.c src/sector_writeback.h src/pending_fat.c src/pending_fat.h src/file_writeback.c src/file_writeback.h src/file_deferred.c src/file_deferred.h
# The existing common-object hook is shared by normal and fault kernels.
WRITEBACK_OBJECTS += build/fefunc-integer.o
WRITEBACK_COMPILE += && m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/fefunc-integer.o src/fefunc_integer.c
WRITEBACK_SOURCES += src/fefunc_integer.c src/fefunc_integer.h
TOOL ?=
AS := m68k-xelf-as
LD := m68k-xelf-ld
# LTO deduplicates independently implemented core helpers across C units.
# Assembly must precede all C inputs to keep MC68000 PC16 branches in range.
KERNEL_LTO ?= -flto
# Development tools nest SHELL/make/compiler and preserve standard descriptors.
KERNEL_CAPACITY := -DFUMAN_FILE_HANDLE_COUNT=59
HDD_BOOT ?= 0
ifneq ($(HDD_BOOT),0)
ifneq ($(HDD_BOOT),1)
$(error HDD_BOOT must be 0 or 1)
endif
endif
ifeq ($(HDD_BOOT),1)
KERNEL_CAPACITY += -DFUMAN_HDD_BOOT=1
WRITEBACK_OBJECTS += build/boot-hdd.o build/freestanding-copy.o
build/loader.bin: build/boot-hdd.o build/freestanding-copy.o
endif
KERNEL_LD = m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -nostdlib -specs=src/kernel.specs -Wl,--gc-sections,-e,_start,-T,src/kernel.ld
OBJCOPY := m68k-xelf-objcopy

OUTPUT ?= build/fuman68k.xdf
.PHONY: all image parts canna-package base-tools-package vim-package clean distclean test test-shell test-tools
.DEFAULT_GOAL := all
all: $(OUTPUT)
image: $(OUTPUT)

# Component-only targets never create or replace an XDF.
parts: build/boot.bin build/loader.bin build/SHELL.X
canna-package: build/optional/canna/package/MANIFEST.TXT
base-tools-package: build/base-tools/package/MANIFEST.TXT
vim-package: build/optional/vim/package/MANIFEST.TXT

# Build the standalone shell from source with the existing Human-target SDK.
PROGRAM ?= build/SHELL.X
ROOT_USER_ENTRY ?= 1
ifeq ($(ROOT_USER_ENTRY),1)
ROOT_ENTRY_FLAGS := --user-entry
else ifeq ($(ROOT_USER_ENTRY),0)
ROOT_ENTRY_FLAGS :=
else
$(error ROOT_USER_ENTRY must be 0 or 1)
endif
# Independent HDD FAT16 object is linked by normal and every fault recipe.
WRITEBACK_OBJECTS += build/hdd-fat16-read.o
WRITEBACK_SOURCES += src/hdd_fat16_read.c src/hdd_fat16_read.h src/hdd_files_bridge.h
WRITEBACK_COMPILE += && m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/hdd-fat16-read.o src/hdd_fat16_read.c

SHELL_DIR ?= userland/shell-v7-script-v1
SHELL_SOURCES := $(SHELL_DIR)/shell.c $(wildcard $(SHELL_DIR)/*.h)

# A normal interactive disk always has real external minimum commands.
# Canna is opt-in and adds a dictionary data disk for drive B.
WITH_FEP ?= 0
ifneq ($(filter $(WITH_FEP),0 1),$(WITH_FEP))
$(error WITH_FEP must be 0 or 1)
endif
WITH_CANNA ?= $(if $(filter 1,$(WITH_FEP)),1,0)
TREE ?=
CANNA_ARCHIVE ?=
CANNA_HOST_CC ?= cc
VIM_ARCHIVE ?=
VIM_PORT_ARCHIVE ?=
CANNA_PACKAGE := build/optional/canna/package/MANIFEST.TXT
BASE_PACKAGE := build/base-tools/package/MANIFEST.TXT
VIM_PACKAGE := build/optional/vim/package/MANIFEST.TXT
STANDARD_USERLAND := $(if $(filter build/SHELL.X,$(PROGRAM)),1,0)
IMAGE_TREE :=
IMAGE_EXTRAS :=
ifeq ($(STANDARD_USERLAND),1)
IMAGE_PACKAGER := tools/userland_image.py
IMAGE_EXTRAS += $(BASE_PACKAGE) $(VIM_PACKAGE)
else
IMAGE_PACKAGER := tools/image_target.py
endif
ifeq ($(WITH_CANNA),1)
IMAGE_EXTRAS += $(CANNA_PACKAGE)
ifeq ($(STANDARD_USERLAND),1)
IMAGE_TREE += --canna-package build/optional/canna/package
else
IMAGE_TREE += --tree build/optional/canna/package
endif
else ifneq ($(WITH_CANNA),0)
$(error WITH_CANNA must be 0 or 1)
endif
ifeq ($(WITH_FEP),1)
ifneq ($(WITH_CANNA),1)
$(error WITH_FEP=1 requires WITH_CANNA=1)
endif
ifneq ($(PROGRAM),build/SHELL.X)
$(error WITH_FEP=1 requires the standard build/SHELL.X startup program)
endif
IMAGE_TREE += --with-fep
endif
ifneq ($(strip $(TREE)),)
IMAGE_TREE += --tree "$(TREE)"
endif

.PHONY: FORCE_CANNA_PACKAGE FORCE_BASE_PACKAGE FORCE_VIM_PACKAGE FORCE_IMAGE
FORCE_CANNA_PACKAGE:
FORCE_BASE_PACKAGE:
FORCE_VIM_PACKAGE:
FORCE_IMAGE:

$(CANNA_PACKAGE): FORCE_CANNA_PACKAGE $(wildcard userland/canna/*) tools/optional/canna.py tools/optional/canna_dictionary.py $(wildcard LICENSES/*.txt) LICENSE Makefile
	$(TOOL) python3 -B tools/optional/canna.py ensure --host-cc "$(CANNA_HOST_CC)" $(if $(CANNA_ARCHIVE),--archive "$(CANNA_ARCHIVE)")

$(BASE_PACKAGE): FORCE_BASE_PACKAGE $(wildcard userland/base-tools/*) LICENSE Makefile
	$(TOOL) $(MAKE) -C userland/base-tools OUTPUT=../../build/base-tools package

$(VIM_PACKAGE): FORCE_VIM_PACKAGE tools/optional/vim.py $(wildcard userland/vim/*) $(wildcard LICENSES/*.txt) Makefile
	$(TOOL) python3 -B tools/optional/vim.py ensure $(if $(VIM_ARCHIVE),--archive "$(VIM_ARCHIVE)") $(if $(VIM_PORT_ARCHIVE),--port-archive "$(VIM_PORT_ARCHIVE)")

REPLACE_MODIFIED_IMAGE ?= 0

$(OUTPUT): build/boot.bin build/loader.bin $(PROGRAM) tools/mkxdf128.py tools/image_target.py tools/userland_image.py tools/data_image.py tools/fatjournal.py tools/fattree.py LICENSE $(wildcard LICENSES/*.txt) $(IMAGE_EXTRAS) Makefile FORCE_IMAGE
	python3 -B $(IMAGE_PACKAGER) build/boot.bin build/loader.bin $(PROGRAM) "$@" $(ROOT_ENTRY_FLAGS) $(IMAGE_TREE) $(if $(filter 1,$(REPLACE_MODIFIED_IMAGE)),--replace-modified)

build/SHELL.X: $(SHELL_SOURCES) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os -funsigned-char -Wall -Wextra -Werror $(SHELL_DIR)/shell.c -Wl,-Map=build/SHELL.map -o $@

build/boot.bin: src/boot.s src/layout.inc
	mkdir -p build
	$(TOOL) sh -c '$(AS) -m68000 -o build/boot.o src/boot.s && $(LD) -Ttext 0x2000 -o build/boot.elf build/boot.o && $(OBJCOPY) -O binary build/boot.elf $@'

# Each translation unit has its own target; the historical link order is
# retained because LTO and MC68000 PC-relative branches depend on that order.
KERNEL_OBJECTS = build/loader.o build/cpu-error-ui.o build/cpu-error.o build/dos.o build/loader_core.o build/exec.o build/dos-vectors.o build/ximage.o build/shell.o build/console.o build/legacy.o build/memory.o build/block.o build/files.o build/sector_writeback.o build/pending_fat.o build/file_writeback.o build/file_deferred.o build/fefunc-integer.o build/hdd-fat16-read.o build/fat-write.o build/write-session.o build/file-inplace.o build/directory-edit.o build/file-create.o build/file-grow.o build/file-truncate.o build/file-stamp.o build/clock.o build/file-metadata.o build/file-attribute.o build/file-delete.o build/file-rename.o build/directory-lifecycle.o build/fat-journal.o
build/loader.bin: $(KERNEL_OBJECTS) src/kernel.ld src/kernel.specs tools/check_kernel_boundaries.py tools/check_workbank_kernel.py Makefile
	mkdir -p build
	$(TOOL) $(KERNEL_LD) -o build/loader.elf build/loader.o build/cpu-error.o build/dos.o build/block-driver-entry.o build/loader_core.o build/ximage.o build/exec.o build/dos-vectors.o build/cpu-error-ui.o build/shell.o build/console.o build/legacy.o build/memory.o build/block.o build/files.o build/block-units.o build/readonly-volume.o build/secondary-write.o build/disk-media.o build/block-driver.o $(WRITEBACK_OBJECTS) $(INDOS_OBJECTS) build/fat-write.o build/fat-journal.o build/write-session.o build/directory-edit.o build/file-create.o build/file-truncate.o build/file-grow.o build/file-inplace.o build/file-stamp.o build/clock.o build/file-metadata.o build/file-attribute.o build/file-delete.o build/file-rename.o build/directory-lifecycle.o
	$(TOOL) $(OBJCOPY) -O binary build/loader.elf $@
	$(TOOL) m68k-xelf-nm -n build/loader.elf > build/loader.symbols
	$(TOOL) m68k-xelf-objdump -h build/loader.elf > build/loader.sections
	python3 -B tools/check_kernel_boundaries.py build/loader.symbols
	python3 -B tools/check_workbank_kernel.py build/loader.symbols build/loader.sections build/loader.bin

build/loader.o: src/loader.s Makefile $(wildcard src/*.h) src/layout.inc
	mkdir -p build
	$(TOOL) $(AS) -m68000 $(if $(filter 1,$(HDD_BOOT)),--defsym FUMAN_HDD_BOOT=1,) -o build/loader.o src/loader.s

build/cpu-error-ui.o: src/cpu_error.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/cpu-error-ui.o src/cpu_error.c

build/cpu-error.o: src/cpu_error.s Makefile $(wildcard src/*.h) src/layout.inc
	mkdir -p build
	$(TOOL) $(AS) -m68000 -o build/cpu-error.o src/cpu_error.s

build/dos.o: src/dos.s Makefile $(wildcard src/*.h) src/layout.inc
	mkdir -p build
	$(TOOL) $(AS) -m68000 -o build/dos.o src/dos.s

build/loader_core.o: src/loader_core.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/loader_core.o src/loader_core.c

build/exec.o: src/exec.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/exec.o src/exec.c

build/dos-vectors.o: src/dos_vectors.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/dos-vectors.o src/dos_vectors.c

build/ximage.o: src/ximage.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/ximage.o src/ximage.c

build/shell.o: src/shell.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/shell.o src/shell.c

build/console.o: src/console.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/console.o src/console.c

build/legacy.o: src/legacy.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/legacy.o src/legacy.c

build/memory.o: src/memory.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/memory.o src/memory.c

build/block.o: src/block.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/block.o src/block.c

build/files.o: src/files.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/files.o src/files.c

build/sector_writeback.o: src/sector_writeback.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/sector_writeback.o src/sector_writeback.c

build/pending_fat.o: src/pending_fat.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/pending_fat.o src/pending_fat.c

build/file_writeback.o: src/file_writeback.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file_writeback.o src/file_writeback.c

build/file_deferred.o: src/file_deferred.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file_deferred.o src/file_deferred.c

build/fefunc-integer.o: src/fefunc_integer.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/fefunc-integer.o src/fefunc_integer.c

build/hdd-fat16-read.o: src/hdd_fat16_read.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/hdd-fat16-read.o src/hdd_fat16_read.c

build/fat-write.o: src/fat_write.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/fat-write.o src/fat_write.c

build/write-session.o: src/write_session.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/write-session.o src/write_session.c

build/file-inplace.o: src/file_inplace.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o build/file-inplace.o src/file_inplace.c

build/directory-edit.o: src/directory_edit.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/directory-edit.o src/directory_edit.c

build/file-create.o: src/file_create.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-create.o src/file_create.c

build/file-grow.o: src/file_grow.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-grow.o src/file_grow.c

build/file-truncate.o: src/file_truncate.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-truncate.o src/file_truncate.c

build/file-stamp.o: src/file_stamp.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-stamp.o src/file_stamp.c

build/clock.o: src/clock.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/clock.o src/clock.c

build/file-metadata.o: src/file_metadata.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-metadata.o src/file_metadata.c

build/file-attribute.o: src/file_attribute.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-attribute.o src/file_attribute.c

build/file-delete.o: src/file_delete.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-delete.o src/file_delete.c

build/file-rename.o: src/file_rename.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/file-rename.o src/file_rename.c

build/directory-lifecycle.o: src/directory_lifecycle.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/directory-lifecycle.o src/directory_lifecycle.c

build/fat-journal.o: src/fat_journal.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o build/fat-journal.o src/fat_journal.c


HOST_CC ?= clang
HOST_TEST_FLAGS ?= -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined
SHELL_TESTS := parse standard_io environment shell echo script

test: test-shell test-tools

test-shell:
	mkdir -p build/tests
	@set -eu; for name in $(SHELL_TESTS); do \
	  $(HOST_CC) $(HOST_TEST_FLAGS) $(SHELL_DIR)/test_$$name.c -o build/tests/test_$$name; \
	  ./build/tests/test_$$name; \
	done

test-tools: test-path
	python3 -B tests/test_public_build.py
	python3 -B tests/test_userland_image.py
	python3 -B tests/test_fattree.py
	python3 -B tests/test_canna_optional.py

.PHONY: test-path
test-path:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) -Wno-unused-function tests/test_path_separators.c -o build/tests/test_path_separators
	./build/tests/test_path_separators

clean:
	rm -f build/boot.o build/boot.elf build/boot.bin build/loader.bin build/loader.elf build/loader.symbols build/loader.sections build/SHELL.X build/SHELL.X.elf build/SHELL.map
	rm -f build/*.o
	rm -rf build/tests

# Optional downloads and writable guest images survive ordinary clean.
# distclean is the explicit removal of generated/downloaded build contents.
distclean: clean
	rm -rf build/optional
	rm -f build/*.xdf build/*.xdf.inputs.json
# OUTPUT can name an external artifact; clean intentionally never deletes it.

# Standalone object rules also belong to the normal kernel closure.
WRITEBACK_OBJECTS += build/verify.o build/common.o
build/loader.bin: build/block-units.o build/readonly-volume.o build/secondary-write.o build/disk-media.o build/block-driver-entry.o build/block-driver.o build/verify.o build/common.o build/file-ctty-runtime.o build/indos-bridge.o build/device-loader.o build/config-devices.o build/device-runtime.o build/external-volume.o build/device-chars.o build/device-memory.o build/os-work.o

build/block-units.o: src/block_units.c src/block.h src/block_write_status.h Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o $@ src/block_units.c

build/readonly-volume.o: src/readonly_volume.c src/readonly_volume.h src/file_core.h src/fat12.h Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o $@ src/readonly_volume.c

build/secondary-write.o: src/secondary_write.c src/secondary_writer.h src/readonly_volume.h Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ src/secondary_write.c

build/disk-media.o: src/disk_media.c src/disk_media.h src/block.h Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ src/disk_media.c

build/block-driver-entry.o: src/block_driver_entry.s Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) $(AS) -m68000 -o $@ src/block_driver_entry.s

build/block-driver.o: src/block_driver.c src/block_driver.h src/block_driver_core.h src/dpb.h Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ src/block_driver.c

build/verify.o: src/verify.c Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o $@ src/verify.c

build/common.o: src/common.c src/common.h src/common_core.h src/common_config.h src/files.h Makefile $(wildcard src/*.h)
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o $@ $<

build/file-ctty-runtime.o: src/file_ctty_runtime.c $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -c -o $@ $<

build/indos-bridge.o: src/indos_bridge.c src/indos_view.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) sh -c 'm68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ src/indos_bridge.c'

build/device-loader.o: src/device_loader.c src/device_loader.h src/ximage.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<

build/config-devices.o: src/config_devices.c src/config_devices.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<

build/device-runtime.o: src/device_runtime.c src/device_runtime.h src/device_loader.h src/config_devices.h src/files.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<

build/external-volume.o: src/external_volume.c src/external_volume.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<

build/device-chars.o: src/device_chars.c src/device_chars.h src/device_loader.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<

build/device-memory.o: src/device_memory.c src/device_memory.h src/memory_core.h src/memory_owner.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<

build/os-work.o: src/os_work.c src/os_work.h src/layout.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<


# Background task services and public timer context boundary.
WRITEBACK_OBJECTS += build/tasks.o build/task-runtime.o build/task-memory.o build/task-switch.o
build/loader.bin: build/tasks.o build/task-runtime.o build/task-memory.o build/task-switch.o
build/tasks.o: src/tasks.c $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<
build/task-runtime.o: src/task_runtime.c $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<
build/task-memory.o: src/task_memory.c $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<
build/task-switch.o: src/task_switch.s src/layout.inc Makefile
	mkdir -p build
	$(TOOL) $(AS) -m68000 -o $@ $<

.PHONY: test-tasks
test: test-tasks
test-tasks:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) -DFUMAN_TASK_HOST -Isrc src/tasks.c tests/test_tasks.c -o build/tests/test_tasks
	./build/tests/test_tasks

.PHONY: test-task-memory
test: test-task-memory
test-task-memory:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc src/task_memory.c tests/test_task_memory.c -o build/tests/test_task_memory
	./build/tests/test_task_memory

.PHONY: test-canna-text
test: test-canna-text
test-canna-text:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) userland/canna/text.c tests/test_canna_text.c -o build/tests/test_canna_text
	./build/tests/test_canna_text

# Fuman console FEP transport. The conversion engine stays in resident userland.
WRITEBACK_OBJECTS += build/fep-bridge.o
build/loader.bin: build/fep-bridge.o
build/fep-bridge.o: src/fep_bridge.c src/fep_bridge.h $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<
.PHONY: test-canna-compose test-fep-bridge
test-canna-compose:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) tests/test_canna_compose.c userland/canna/compose.c userland/canna/text.c -o build/tests/test_canna_compose
	./build/tests/test_canna_compose
test-fep-bridge:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc tests/test_fep_bridge.c src/fep_bridge.c -o build/tests/test_fep_bridge
	./build/tests/test_fep_bridge
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc -DFEP_CONSOLE_TEST -ffunction-sections -fdata-sections tests/test_fep_bridge.c src/fep_bridge.c src/console.c -Wl,--gc-sections -o build/tests/test_fep_console
	./build/tests/test_fep_console
test: test-canna-compose test-fep-bridge

.PHONY: test-canna-service-start
test-canna-service-start:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) tests/test_canna_service_start.c -o build/tests/test_canna_service_start
	./build/tests/test_canna_service_start
test: test-canna-service-start
# Terminal routing metadata; cell buffers remain in the FX-WINDOW process.
WRITEBACK_OBJECTS += build/terminal-bridge.o
build/loader.bin: build/terminal-bridge.o
build/terminal-bridge.o: src/terminal_bridge.c $(wildcard src/*.h) Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<

.PHONY: test-fx
test: test-fx
test-fx:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc tests/test_terminal_bridge.c src/terminal_bridge.c -o build/tests/test_terminal_bridge
	./build/tests/test_terminal_bridge
	$(HOST_CC) $(HOST_TEST_FLAGS) tests/test_file_sessions.c -o build/tests/test_file_sessions
	./build/tests/test_file_sessions
	$(MAKE) -C userland/fx-window test HOST_CC="$(HOST_CC)"

.PHONY: test-base-tools
test: test-base-tools
test-base-tools:
	$(MAKE) -C userland/base-tools OUTPUT=../../build/base-tools test HOST_CC="$(HOST_CC)"

.PHONY: test-vim-entry
test: test-storage
.PHONY: test-storage
test-storage:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) tests/test_storage_driver.c -o build/tests/test_storage_driver
	./build/tests/test_storage_driver
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc src/storage_block.c tests/test_storage_block.c -o build/tests/test_storage_block
	./build/tests/test_storage_block
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc src/storage_block.c src/scsi_block.c tests/test_scsi_block.c -o build/tests/test_scsi_block
	./build/tests/test_scsi_block
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc src/sasi_pio.c tests/test_sasi_pio.c -o build/tests/test_sasi_pio
	./build/tests/test_sasi_pio
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc src/scsi_spc_pio.c tests/test_scsi_spc_pio.c -o build/tests/test_scsi_spc_pio
	./build/tests/test_scsi_spc_pio

test: test-vim-entry
test-vim-entry:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) -Dmain=fuman_vim_entry -c userland/vim/entry.c -o build/tests/vim-entry.o
	$(HOST_CC) $(HOST_TEST_FLAGS) tests/test_vim_entry.c build/tests/vim-entry.o -o build/tests/test_vim_entry
	./build/tests/test_vim_entry

.PHONY: test-boot-drive-letters
test: test-boot-drive-letters
test-boot-drive-letters:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) tests/test_boot_drive_letters.c -o build/tests/test_boot_drive_letters
	./build/tests/test_boot_drive_letters


# Kernel flags must never silently reuse objects from the other boot profile.
.PHONY: FORCE_KERNEL_PROFILE
FORCE_KERNEL_PROFILE:
build/kernel-profile: FORCE_KERNEL_PROFILE
	mkdir -p build
	python3 -c 'from pathlib import Path; p=Path("$@"); value="HDD_BOOT=$(HDD_BOOT)\n"; p.write_text(value) if not p.exists() or p.read_text()!=value else None'
$(sort $(KERNEL_OBJECTS) $(WRITEBACK_OBJECTS) $(INDOS_OBJECTS) build/block-driver-entry.o build/block-units.o build/readonly-volume.o build/secondary-write.o build/disk-media.o build/block-driver.o build/verify.o build/common.o build/tasks.o build/task-runtime.o build/task-memory.o build/task-switch.o build/fep-bridge.o build/terminal-bridge.o): build/kernel-profile
build/boot-hdd.o: src/boot_hdd.c src/boot_hdd_core.h src/boot_hdd.h Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os $(KERNEL_LTO) $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<
build/boot-hdd.bin: src/boot_hdd.s Makefile
	mkdir -p build
	$(TOOL) $(AS) -m68000 -o build/boot-hdd-ipl.o $<
	$(TOOL) $(LD) -Ttext=0x2000 -e _start -o build/boot-hdd-ipl.elf build/boot-hdd-ipl.o
	$(TOOL) $(OBJCOPY) -O binary -j .text build/boot-hdd-ipl.elf $@
.PHONY: test-boot-hdd
test: test-boot-hdd
test-boot-hdd:
	mkdir -p build/tests
	$(HOST_CC) $(HOST_TEST_FLAGS) -Isrc tests/test_boot_hdd.c -o build/tests/test_boot_hdd
	./build/tests/test_boot_hdd
	$(HOST_CC) $(HOST_TEST_FLAGS) -DFUMAN_HDD_BOOT=1 tests/test_boot_drive_letters.c -o build/tests/test_hdd_drive_letters
	./build/tests/test_hdd_drive_letters
	$(HOST_CC) $(HOST_TEST_FLAGS) tests/test_hdd_boot_policy.c -o build/tests/test_hdd_boot_policy
	./build/tests/test_hdd_boot_policy
	python3 -B tests/test_hdd_boot_image.py

HDD_OUTPUT ?= build/fuman68k.hds
.PHONY: hdd-image
hdd-image:
	$(TOOL) python3 -B tools/build_hdd.py --output "$(HDD_OUTPUT)" $(if $(strip $(TREE)),--tree "$(TREE)")

# Compiler-generated aggregate calls appear after LTO's symbol pruning.
build/freestanding-copy.o: src/freestanding_copy.c src/copy_forward.h Makefile
	mkdir -p build
	$(TOOL) m68k-xelf-gcc -m68000 -Os -fno-lto $(KERNEL_CAPACITY) -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -c -o $@ $<
