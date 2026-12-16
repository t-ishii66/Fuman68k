# Original optional Canna integration entry points, MIT.
PYTHON ?= python3
SDK_BIN ?=
HOST_CC ?= cc
SCRIPT := ../../tools/optional/canna.py
.PHONY: help fetch build dictionaries package test
.DEFAULT_GOAL := help
help:
	@echo 'make fetch | build SDK_BIN=/path/to/m68k-xelf/bin | dictionaries | package'
	@echo 'See ../../docs/canna.md; Canna source and output stay under ../../build/optional/canna'
fetch:
	$(PYTHON) $(SCRIPT) fetch
build:
	$(PYTHON) $(SCRIPT) build $(if $(SDK_BIN),--sdk-bin "$(SDK_BIN)")
dictionaries:
	$(PYTHON) $(SCRIPT) dictionaries --host-cc "$(HOST_CC)"
package:
	$(PYTHON) $(SCRIPT) package
test:
	$(MAKE) -C ../.. test-canna-text
