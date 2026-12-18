# Original FX-WINDOW state foundation, MIT. Uses the common SDK.
CC = m68k-xelf-gcc
HOST_CC ?= cc
OUTPUT ?= ../../build/fx-window
FX_TVRAM ?= 1
FX_TVRAM_DIRECT ?= $(FX_TVRAM)
ifneq ($(filter $(FX_TVRAM),0 1),$(FX_TVRAM))
$(error FX_TVRAM must be 0 or 1)
endif
ifneq ($(filter $(FX_TVRAM_DIRECT),0 1),$(FX_TVRAM_DIRECT))
$(error FX_TVRAM_DIRECT must be 0 or 1)
endif
DISPLAY_FLAGS := -DFX_TVRAM=$(FX_TVRAM) -DFX_TVRAM_DIRECT=$(FX_TVRAM_DIRECT)
ifeq ($(FX_TVRAM),1)
ifeq ($(FX_TVRAM_DIRECT),1)
GRAPHICS_SOURCE := direct_text_graphics.c
GRAPHICS_TEST := ../../tests/test_fx_direct_text_graphics.c
else
GRAPHICS_SOURCE := text_graphics.c
GRAPHICS_TEST := ../../tests/test_fx_text_graphics.c
endif
else
GRAPHICS_SOURCE := graphics.c
GRAPHICS_TEST := ../../tests/test_fx_graphics.c
endif
.PHONY: help check test check-image
.DEFAULT_GOAL := help
help:
	@echo 'make test HOST_CC=clang | make check | make check-image'
check: $(OUTPUT)/FXTEST.X
$(OUTPUT)/FXTEST.X: terminal.c terminal.h client.c client.h check.c ../../tests/fx_terminal_cases.h
	mkdir -p $(OUTPUT)
	$(CC) $(DISPLAY_FLAGS) -m68000 -Os -std=c99 -funsigned-char -Wall -Wextra -Werror terminal.c client.c check.c -Wl,-Map=$(OUTPUT)/FXTEST.map -o $@
test:
	mkdir -p $(OUTPUT)
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined terminal.c ../../tests/test_fx_terminal.c -o $(OUTPUT)/test_terminal
	$(OUTPUT)/test_terminal
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined terminal.c clipboard.c ../../tests/test_fx_clipboard.c -o $(OUTPUT)/test_clipboard
	$(OUTPUT)/test_clipboard
	$(HOST_CC) $(DISPLAY_FLAGS) -DFXFILES_TEST -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined terminal.c files_ui.c ../../tests/test_fx_files.c -o $(OUTPUT)/test_files
	$(OUTPUT)/test_files
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined ../../tests/test_fx_monochrome.c -o $(OUTPUT)/test_monochrome
	$(OUTPUT)/test_monochrome
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined window.c ../../tests/test_fx_window.c -o $(OUTPUT)/test_window
	$(OUTPUT)/test_window
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined -I. window.c drag.c ../../tests/test_fx_drag.c -o $(OUTPUT)/test_drag
	$(OUTPUT)/test_drag
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined ../../tests/test_fx_layout.c -o $(OUTPUT)/test_layout
	$(OUTPUT)/test_layout
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined -I. terminal.c window.c draw.c ../../tests/test_fx_draw.c -o $(OUTPUT)/test_draw
	$(OUTPUT)/test_draw
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined $(GRAPHICS_SOURCE) $(GRAPHICS_TEST) -o $(OUTPUT)/test_graphics
	$(OUTPUT)/test_graphics
	$(HOST_CC) $(DISPLAY_FLAGS) -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined -I. ime.c ../canna/compose.c ../canna/text.c ../../tests/test_fx_ime.c -o $(OUTPUT)/test_ime
	$(OUTPUT)/test_ime
check-image: check
	$(MAKE) -C ../.. PROGRAM=build/fx-window/FXTEST.X WITH_CANNA=0 OUTPUT=build/fx-window/check.xdf

.PHONY: all image
all: $(OUTPUT)/FXWIN.X $(OUTPUT)/FXSRV.X
FX_CANNA ?= 0
FX_LTO ?= -flto
ifneq ($(filter $(FX_CANNA),0 1),$(FX_CANNA))
$(error FX_CANNA must be 0 or 1)
endif
CANNA_TARGET := ../../build/optional/canna/target
IME_SOURCES := ime.c ../canna/compose.c ../canna/text.c
ifeq ($(FX_CANNA),1)
IME_FLAGS := -DFXIME_WITH_CANNA=1 -I$(CANNA_TARGET)/include -ffunction-sections -fdata-sections -Wl,--gc-sections
IME_SOURCES += ../canna/files.c
IME_LIBS := $(CANNA_TARGET)/libRK.a
endif

.PHONY: FORCE_FX
FORCE_FX:
$(OUTPUT)/FXSRV.X: FORCE_FX main.c files_ui.c files_ui.h clipboard.c clipboard.h monochrome.h drag.c drag.h client.c client.h ime.h $(IME_SOURCES) $(IME_LIBS) terminal.c terminal.h window.c window.h layout.h display.h $(GRAPHICS_SOURCE) graphics.h platform.c platform.h draw.c draw.h ../../src/terminal_bridge.h
	mkdir -p $(OUTPUT)
	$(CC) $(DISPLAY_FLAGS) -m68000 -Os -std=c99 -funsigned-char -Wall -Wextra -Werror $(FX_FLAGS) $(FX_LTO) $(IME_FLAGS) main.c files_ui.c clipboard.c drag.c client.c terminal.c window.c platform.c $(GRAPHICS_SOURCE) draw.c $(IME_SOURCES) $(IME_LIBS) -Wl,-Map=$(OUTPUT)/FXSRV.map -o $@
$(OUTPUT)/FXWIN.X: launcher.c
	mkdir -p $(OUTPUT)
	$(CC) $(DISPLAY_FLAGS) -m68000 -Os -std=c99 -funsigned-char -Wall -Wextra -Werror launcher.c -o $@
$(CANNA_TARGET)/libRK.a:
	$(MAKE) -C ../.. build/optional/canna/package/MANIFEST.TXT
image: all
	$(MAKE) -C ../.. build/boot.bin build/loader.bin build/SHELL.X $(if $(filter 1,$(FX_CANNA)),build/optional/canna/package/MANIFEST.TXT)
	mkdir -p $(OUTPUT)/tree-gui-$(FX_CANNA)/BIN $(OUTPUT)/tree-gui-$(FX_CANNA)/LICENSES
ifeq ($(FX_CANNA),1)
	cp -R ../../build/optional/canna/package/SHARE ../../build/optional/canna/package/LICENSES $(OUTPUT)/tree-gui-$(FX_CANNA)/
endif
	cp ../../LICENSE $(OUTPUT)/tree-gui-$(FX_CANNA)/LICENSE
	cp ../../LICENSES/elf2x68k-src-LICENSE.txt $(OUTPUT)/tree-gui-$(FX_CANNA)/LICENSES/SDK-BSD.TXT
	cp ../../LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt $(OUTPUT)/tree-gui-$(FX_CANNA)/LICENSES/NEWLIB.TXT
	cp ../../LICENSES/GCC-13.4.0-COPYING3.txt $(OUTPUT)/tree-gui-$(FX_CANNA)/LICENSES/GCC-GPL.TXT
	cp ../../LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt $(OUTPUT)/tree-gui-$(FX_CANNA)/LICENSES/GCC-RT.TXT
	cp $(OUTPUT)/FXSRV.X $(OUTPUT)/tree-gui-$(FX_CANNA)/BIN/FXSRV.X
	cp ../../build/SHELL.X $(OUTPUT)/tree-gui-$(FX_CANNA)/BIN/SHELL.X
	cp VIMFX.SH FXVIM.RC $(OUTPUT)/tree-gui-$(FX_CANNA)/BIN/
	printf 'PROCESS=8 2 10\r\n' > $(OUTPUT)/CONFIG.SYS
	cd ../.. && python3 -B tools/mkxdf128.py build/boot.bin build/loader.bin $(patsubst ../../%,%,$(OUTPUT))/FXWIN.X $(patsubst ../../%,%,$(OUTPUT))/fxwin.xdf --user-entry --file $(patsubst ../../%,%,$(OUTPUT))/CONFIG.SYS --tree $(patsubst ../../%,%,$(OUTPUT))/tree-gui-$(FX_CANNA)
