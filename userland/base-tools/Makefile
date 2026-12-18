# Original standalone LS.X/CAT.X, MIT; shared external Human68k-target SDK.
CC = m68k-xelf-gcc
HOST_CC ?= clang
OUTPUT ?= ../../build/base-tools
CFLAGS := -m68000 -Os -flto -ffunction-sections -fdata-sections -funsigned-char -Wall -Wextra -Werror
.PHONY: all package test
COMMANDS := CP MV RM MKDIR RMDIR
all: $(OUTPUT)/LS.X $(OUTPUT)/CAT.X $(addprefix $(OUTPUT)/,$(addsuffix .X,$(COMMANDS)))
$(OUTPUT)/LS.X: ls.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) ls.c common.c -Wl,--gc-sections,-Map=$(OUTPUT)/LS.map -o $@
$(OUTPUT)/CAT.X: cat.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) cat.c common.c -Wl,--gc-sections,-Map=$(OUTPUT)/CAT.map -o $@
$(addprefix $(OUTPUT)/,$(addsuffix .X,$(COMMANDS))): $(OUTPUT)/%.X: fileops.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -DFBT_COMMAND='"$(shell echo $* | tr A-Z a-z)"' fileops.c common.c -Wl,--gc-sections -o $@
package: all
	mkdir -p $(OUTPUT)/package/BIN $(OUTPUT)/package/LICENSES
	cp $(OUTPUT)/LS.X $(OUTPUT)/CAT.X $(addprefix $(OUTPUT)/,$(addsuffix .X,$(COMMANDS))) $(OUTPUT)/package/BIN/
	cp ../../LICENSE $(OUTPUT)/package/LICENSES/FUMAN.TXT
	python3 -c 'import hashlib,pathlib; p=pathlib.Path("$(OUTPUT)/package"); (p/"MANIFEST.TXT").write_text("".join(hashlib.sha256(f.read_bytes()).hexdigest()+"  "+str(f.relative_to(p))+"\n" for f in sorted(p.rglob("*")) if f.is_file() and f.name!="MANIFEST.TXT"))'
test:
	mkdir -p $(OUTPUT)
	$(HOST_CC) -DFBT_TEST -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined ls.c cat.c common.c ../../tests/test_base_tools.c -o $(OUTPUT)/test_base_tools
	$(OUTPUT)/test_base_tools
	$(HOST_CC) -DFBT_TEST -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined fileops.c common.c ../../tests/test_fileops.c -o $(OUTPUT)/test_fileops
	$(OUTPUT)/test_fileops
