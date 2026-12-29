# The books' examples (docs/README.md, "Examples"). Each NAME.s here is an
# OODOS .COM, built by oodos/Makefile's rules (oodos.inc, cfg/com.cfg, the
# 65C816 rules gate, ld65's warnings fatal) into BUILD/NAME.com; each NAME.c
# is a C program, built by its C target's (cfg/c.cfg, oodosc.lib, cc65's
# warnings fatal too) only when asked: `make CPROGRAMS=NAME`, with a stock
# cc65 on PATH (oodos/Makefile's C target; oodos issue 279: the gate builds
# and runs no C program, and test_docs_examples skips them). NAME.out
# beside it is what it prints when run from the CCP: test_docs_examples
# (../../test/test_docs_examples.cpp) runs each one and compares.
#
#   make                 # build/NAME.com for each NAME.s
#   make BUILD=dir       # somewhere else

BUILD    ?= build
OODOS    := $(abspath ../../oodos)
HERE     := $(abspath .)
PROGRAMS := $(basename $(notdir $(wildcard $(HERE)/*.s)))
CPROGRAMS ?=
PYTHON   ?= python3 -I

all:
	$(MAKE) -C $(OODOS) SRC=$(HERE) BUILD=$(abspath $(BUILD)) PROGRAMS="$(PROGRAMS)" \
		CPROGRAMS="$(CPROGRAMS)" PYTHON="$(PYTHON)" $(PROGRAMS:%=$(abspath $(BUILD))/%.com) \
		$(CPROGRAMS:%=$(abspath $(BUILD))/%.com)

clean:
	rm -rf $(BUILD)

.PHONY: all clean
