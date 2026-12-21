# Original standalone LS.X/CAT.X, MIT; shared external Human68k-target SDK.
CC = m68k-xelf-gcc
HOST_CC ?= clang
OUTPUT ?= ../../build/base-tools
CFLAGS := -m68000 -Os -flto -ffunction-sections -fdata-sections -funsigned-char -Wall -Wextra -Werror
.PHONY: all package test
COMMANDS := CP MV RM MKDIR RMDIR
HUMAN_COMMANDS := DIR TYPE COPY DEL REN RENAME MD RD ATTRIB CLS VER MOVE
TEXT_COMMANDS := FC FIND SORT MORE
WALK_COMMANDS := TREE WHERE
INFO_COMMANDS := DRIVE COPYALL
all: $(OUTPUT)/LS.X $(OUTPUT)/CAT.X $(addprefix $(OUTPUT)/,$(addsuffix .X,$(COMMANDS) $(HUMAN_COMMANDS) $(TEXT_COMMANDS) $(WALK_COMMANDS) $(INFO_COMMANDS)))
$(OUTPUT)/LS.X: ls.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) ls.c common.c -Wl,--gc-sections,-Map=$(OUTPUT)/LS.map -o $@
$(OUTPUT)/CAT.X: cat.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) cat.c common.c -Wl,--gc-sections,-Map=$(OUTPUT)/CAT.map -o $@
$(addprefix $(OUTPUT)/,$(addsuffix .X,$(COMMANDS))): $(OUTPUT)/%.X: fileops.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -DFBT_COMMAND='"$(shell echo $* | tr A-Z a-z)"' fileops.c common.c -Wl,--gc-sections -o $@
$(addprefix $(OUTPUT)/,$(addsuffix .X,$(HUMAN_COMMANDS))): $(OUTPUT)/%.X: human.c ls.c cat.c fileops.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -DFBT_LIBRARY -DFBT_HUMAN_COMMAND='"$(shell echo $* | tr A-Z a-z)"' human.c ls.c cat.c fileops.c common.c -Wl,--gc-sections -o $@
$(addprefix $(OUTPUT)/,$(addsuffix .X,$(TEXT_COMMANDS))): $(OUTPUT)/%.X: text.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -DFBT_TEXT_COMMAND='"$(shell echo $* | tr A-Z a-z)"' text.c common.c -Wl,--gc-sections -o $@
$(addprefix $(OUTPUT)/,$(addsuffix .X,$(WALK_COMMANDS))): $(OUTPUT)/%.X: walk.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -DFBT_WALK_COMMAND='"$(shell echo $* | tr A-Z a-z)"' walk.c common.c -Wl,--gc-sections -o $@
$(OUTPUT)/COPYALL.X: copyall.c fileops.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -DFBT_LIBRARY copyall.c fileops.c common.c -Wl,--gc-sections -o $@
$(OUTPUT)/DRIVE.X: drive.c common.c common.h Makefile
	mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) drive.c common.c -Wl,--gc-sections -o $@
package: all
	mkdir -p $(OUTPUT)/package/BIN $(OUTPUT)/package/LICENSES
	cp $(OUTPUT)/LS.X $(OUTPUT)/CAT.X $(addprefix $(OUTPUT)/,$(addsuffix .X,$(COMMANDS) $(HUMAN_COMMANDS) $(TEXT_COMMANDS) $(WALK_COMMANDS) $(INFO_COMMANDS))) $(OUTPUT)/package/BIN/
	cp ../../LICENSE $(OUTPUT)/package/LICENSES/FUMAN.TXT
	python3 -c 'import hashlib,pathlib; p=pathlib.Path("$(OUTPUT)/package"); (p/"MANIFEST.TXT").write_text("".join(hashlib.sha256(f.read_bytes()).hexdigest()+"  "+str(f.relative_to(p))+"\n" for f in sorted(p.rglob("*")) if f.is_file() and f.name!="MANIFEST.TXT"))'
test:
	mkdir -p $(OUTPUT)
	$(HOST_CC) -DFBT_TEST -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined ls.c cat.c common.c ../../tests/test_base_tools.c -o $(OUTPUT)/test_base_tools
	$(OUTPUT)/test_base_tools
	$(HOST_CC) -DFBT_TEST -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined fileops.c common.c ../../tests/test_fileops.c -o $(OUTPUT)/test_fileops
	$(OUTPUT)/test_fileops
	$(HOST_CC) -DFBT_TEST -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined human.c walk.c drive.c copyall.c ls.c cat.c fileops.c common.c ../../tests/test_human_tools.c -o $(OUTPUT)/test_human_tools
	$(OUTPUT)/test_human_tools
	$(HOST_CC) -DFBT_TEST -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined text.c common.c ../../tests/test_text_tools.c -o $(OUTPUT)/test_text_tools
	$(OUTPUT)/test_text_tools
