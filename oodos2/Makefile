# OODOS 2.x: a bootable card (stage S8, hw/future/s8-shell.md; the owner's decision of 2026-12-04, D6).
#
#   make -C oodos2 card [OOFS_REPO=~/workspace/oofs] [OUT=build/card] [STARTUP=file] [SIZE=2M] [CC816=oocc|vbcc]
#                  [OOBASIC_REPO=~/workspace/oobasic] [OOBASIC_SRC=<an oobasic working tree, instead of the pin>]
#
# OUT/oodos2.img: a FAT card image (tools/mkcard.py) with BOOT.BIN (the kernel), OOFS.BIN
# and SYSTEM.OOF, an OOFS volume holding /System/SHELL.816, /System/Startup (STARTUP, or comments only),
# /System/Commands with OOBASIC (OOBASIC.816, its licence, LICENSE.TXT, and its font's, LICENSE-FONT.TXT) and /Demos, the
# BASIC programs to try; made by tools/mksyscard.py. Write it to an SD card with any raw writer (dd on Linux), or give it
# to the emulator's slot. OUT/SYSTEM.OOF is kept beside it, for `oofs OUT/SYSTEM.OOF ...` to add to before writing
# the card again with mksyscard.py.
#
# What each piece needs: the kernel and OOBASIC ca65 and ld65 (cc65); OOFS.BIN and the shell by CC816: oocc (the default, from
# hw/future/d2-switch.md's DS2 for OOFS.BIN and DS3 for the shell) needs only oocc's repository (OOCC_REPO), built at
# test/oo2/CMakeLists.txt's OOCC_PIN by tools/toolchain/oocc.sh, and vbcc (kept until DS5) Docker and the toolchain's
# image (tools/toolchain/build.sh); mkfs.oofs and oofs, built here with the host's cc from oofs at
# the pin the tests use (test/oo2/CMakeLists.txt's OOFS_PIN), taken from OOFS_REPO by git archive; OOBASIC
# likewise, at OOBASIC_PIN from OOBASIC_REPO.

ROOT      := $(abspath ..)
OUT       ?= build/card
OOFS_REPO ?= $(HOME)/workspace/oofs
OOFS_PIN  := $(shell sed -n 's/^set(OOFS_PIN \([0-9a-f]*\))$$/\1/p' $(ROOT)/test/oo2/CMakeLists.txt)
OOBASIC_REPO ?= $(HOME)/workspace/oobasic
OOBASIC_PIN  := $(shell sed -n 's/^set(OOBASIC_PIN \([0-9a-f]*\))$$/\1/p' $(ROOT)/test/oo2/CMakeLists.txt)
SIZE      ?= 2M
CC        ?= cc
CC816     ?= oocc
O         := $(abspath $(OUT))
SRC       := $(O)/oofs-$(OOFS_PIN)
BASIC     := $(if $(OOBASIC_SRC),$(abspath $(OOBASIC_SRC)),$(O)/oobasic-$(OOBASIC_PIN))
HOSTC     := $(CC) -std=c99 -O2 -D_DEFAULT_SOURCE -I$(SRC)/include -I$(SRC)/host -I$(SRC)/lib

card: $(O)/oodos2.img

$(SRC)/include/oofs.h:
	@test -n "$(OOFS_PIN)" || { echo "no OOFS_PIN in test/oo2/CMakeLists.txt" >&2; exit 1; }
	mkdir -p $(SRC)
	git -C $(OOFS_REPO) archive --format=tar $(OOFS_PIN) | tar xf - -C $(SRC)

$(O)/mkfs.oofs: $(SRC)/include/oofs.h
	$(HOSTC) -I$(SRC)/cmd $(SRC)/cmd/mkfs.c $(SRC)/lib/*.c $(SRC)/host/*.c -o $@

$(O)/oofs: $(SRC)/include/oofs.h
	$(HOSTC) -I$(SRC)/cmd -I$(SRC)/fuse $(SRC)/cmd/oofs.c $(SRC)/cmd/vol.c $(SRC)/cmd/osg.c $(SRC)/cmd/bundle.c \
	    $(SRC)/fuse/fmap.c $(SRC)/lib/*.c $(SRC)/host/*.c -o $@

$(O)/kernel/BOOT.BIN: FORCE
	$(MAKE) -C kernel BUILD=$(O)/kernel

ifeq ($(CC816),oocc)
$(O)/oofsbin/OOFS.BIN: $(SRC)/include/oofs.h FORCE
	sh $(ROOT)/tools/toolchain/oocc.sh oofs $(SRC) $(O)/oofsbin
else ifeq ($(CC816),vbcc)
$(O)/oofsbin/OOFS.BIN: $(SRC)/include/oofs.h FORCE
	sh $(ROOT)/tools/toolchain/build.sh oofs $(SRC) $(O)/oofsbin
else
$(error CC816 is '$(CC816)': oocc or vbcc)
endif

# (DS3) The shell by CC816 too: oocc's code in one segment, vbcc's in two (-far).
ifeq ($(CC816),oocc)
$(O)/shell/SHELL.816: FORCE
	sh $(ROOT)/tools/toolchain/oocc.sh prog816 $(O)/shell SHELL shell/shell.h shell/shell.c shell/cmds.c shell/tab.c
else
$(O)/shell/SHELL.816: FORCE
	sh $(ROOT)/tools/toolchain/build.sh prog816 $(O)/shell SHELL shell/shell.h shell/shell.c -far shell/cmds.c shell/tab.c
endif

# OOBASIC: the program, its licences' texts, and the BASIC programs for /Demos (not cpi.bas, three points on a circle: a
# test, not a demo). LICENSE.TXT is for a reader with only the card: card/license.txt, then the notices of OOBASIC's
# LICENSE. LICENSE-FONT.TXT, which it names, is the CC BY-SA licence, its quotation marks made ASCII.
ifeq ($(OOBASIC_SRC),)
$(BASIC)/Makefile:
	@test -n "$(OOBASIC_PIN)" || { echo "no OOBASIC_PIN in test/oo2/CMakeLists.txt" >&2; exit 1; }
	mkdir -p $(BASIC)
	git -c safe.directory='*' -C $(OOBASIC_REPO) archive --format=tar $(OOBASIC_PIN) | tar xf - -C $(BASIC)
endif

$(O)/oobasic/OOBASIC.816: $(BASIC)/Makefile FORCE
	$(MAKE) -s -C $(BASIC) BUILD=$(O)/oobasic $@

NOTICES = ---- 1. Microsoft GW-BASIC ----
$(O)/oobasic/LICENSE.TXT: card/license.txt $(BASIC)/Makefile FORCE
	@mkdir -p $(@D)
	grep -q -e '^$(NOTICES)$$' $(BASIC)/LICENSE
	{ cat card/license.txt; sed -n '/^$(NOTICES)$$/,$$p' $(BASIC)/LICENSE; } > $@

$(O)/oobasic/LICENSE-FONT.TXT: $(BASIC)/Makefile FORCE
	@mkdir -p $(@D)
	sed 's/“/"/g; s/”/"/g' $(BASIC)/docs/VGA8X16-LICENSE-CC-BY-SA-4.0.txt > $@

$(O)/oodos2.img: $(O)/mkfs.oofs $(O)/oofs $(O)/kernel/BOOT.BIN $(O)/oofsbin/OOFS.BIN $(O)/shell/SHELL.816 \
                 $(O)/oobasic/OOBASIC.816 $(O)/oobasic/LICENSE.TXT $(O)/oobasic/LICENSE-FONT.TXT
	python3 -I $(ROOT)/tools/mksyscard.py --mkfs $(O)/mkfs.oofs --oofs $(O)/oofs --boot $(O)/kernel/BOOT.BIN \
	    --oofsbin $(O)/oofsbin/OOFS.BIN --shell $(O)/shell/SHELL.816 --size $(SIZE) \
	    --command OOBASIC.816=$(O)/oobasic/OOBASIC.816 \
	    --text System/Commands/LICENSE.TXT=$(O)/oobasic/LICENSE.TXT \
	    --text System/Commands/LICENSE-FONT.TXT=$(O)/oobasic/LICENSE-FONT.TXT \
	    $$(cd $(BASIC)/demos && for d in *.bas; do [ $$d = cpi.bas ] || \
	        echo "--text Demos/$$(echo $$d | tr a-z A-Z)=$(BASIC)/demos/$$d"; done) \
	    $(if $(STARTUP),--startup $(STARTUP)) --sysoof $(O)/SYSTEM.OOF $@
	@echo "card: $@"

FORCE:

.PHONY: card FORCE
