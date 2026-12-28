# FreeDOS Edit on the OO-2 (hw/future/edit.md): EDIT.APP, a bundle, by oocc (cl65 -t oodos -O, the large model) with
# oodos's D-Flat (../dflat, its own Makefile building dflat.lib) and os.lib. oocc is the pin's (tools/toolchain/oocc.sh
# builds it the first time and says where), unless OOCC names another build; os.lib is built into OUT unless OSLIB
# names one:
#
#   make OUT=<dir> [OOCC=<oocc's build>] [OSLIB=<os.lib>] [DFLAT=<dir>/dflat.lib]   # OUT/EDIT.APP/, OUT/EDIT.map
#
# dflat.lib is made by ../dflat's Makefile in DFLAT's folder (OUT/dflat unless DFLAT names one already built there).
#
# The bundle: COMMAND.816 (the program), EDIT.HLP (its help, from edit.txt by ../dflat/mkhelp.py), COPYING.TXT (the GPL
# v2) and README.TXT (NOTICE). Edit.cfg, its settings, is written there by Options, Save options. oodos2's Makefile
# (card) and test/oo2's build run it.
#
# This folder is under the GNU GPL, version 2 (COPYING); ../dflat is MIT (NOTICE says how the two sit).
#
# Code: Edit's own goes in CODE, with D-Flat's port's; D-Flat's own files are in CODE2-CODE4 (../dflat/Makefile).
# Warnings: as for D-Flat's own files (written for 16-bit DOS compilers), pointer signedness, unused names and
# unreachable code aren't warned of; any other warning fails the build.

OOCC   ?= $(shell sh ../../tools/toolchain/oocc.sh)
OUT    ?= build
OSLIB  ?= $(OUT)/os.lib
CL65   := $(OOCC)/bin/cl65
PYTHON ?= python3

CFLAGS := -t oodos -O -DOODOS2 -I . -I ../dflat -I ../dflat/port -I ../include
WARN   := -W -pointer-sign,-pointer-types,-unused-var,-unused-param,-unused-set-var,-unused-func,-unreachable-code

SRC    := edit.c menus.c
OBJ    := $(patsubst %.c,$(OUT)/obj/%.o,$(SRC))
DFLAT  ?= $(OUT)/dflat/dflat.lib
APP    := $(OUT)/EDIT.APP

all: $(APP)/COMMAND.816 $(APP)/EDIT.HLP $(APP)/COPYING.TXT $(APP)/README.TXT

$(OUT)/obj/%.o: %.c edit.h $(wildcard ../dflat/*.h) ../dflat/port/oo2port.h ../include/os.h
	@mkdir -p $(OUT)/obj
	@echo "cl65 $<"
	@$(CL65) $(CFLAGS) $(WARN) -c -o $@ $< 2> $@.warn || { cat $@.warn; exit 1; }; \
	    if [ -s $@.warn ]; then cat $@.warn; exit 1; fi

$(DFLAT): FORCE
	$(MAKE) -C ../dflat OOCC=$(OOCC) OUT=$(abspath $(dir $(DFLAT))) OSLIB=$(abspath $(OSLIB)) $(abspath $(DFLAT))

$(OUT)/os.lib: ../lib/os.c ../lib/oscall.s ../lib/thlock.s ../include/os.h
	$(MAKE) -C ../lib oslib OOCC=$(OOCC) LIBOUT=$(abspath $(OUT))

$(APP)/COMMAND.816: $(OBJ) $(DFLAT) $(OSLIB)
	@mkdir -p $(APP)
	$(CL65) -t oodos -m $(OUT)/EDIT.map -o $@ $(OBJ) $(DFLAT) $(OSLIB)

$(APP)/EDIT.HLP: edit.txt ../dflat/mkhelp.py
	@mkdir -p $(APP)
	$(PYTHON) -I ../dflat/mkhelp.py --book EDIT --start HelpIndex edit.txt $@

$(APP)/COPYING.TXT: COPYING
	@mkdir -p $(APP)
	cp COPYING $@

$(APP)/README.TXT: NOTICE
	@mkdir -p $(APP)
	cp NOTICE $@

FORCE:

.PHONY: all FORCE
