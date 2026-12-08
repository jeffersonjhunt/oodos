# OODOS 2.x: a bootable card (stage S8, hw/future/s8-shell.md; the owner's decision of 2026-12-04, D6).
#
#   make -C oodos2 card [OOFS_REPO=~/workspace/oofs] [OUT=build/card] [STARTUP=file] [SIZE=2M] [CC816=oocc|vbcc]
#
# OUT/oodos2.img: a FAT card image (tools/mkcard.py) with BOOT.BIN (the kernel), OOFS.BIN
# and SYSTEM.OOF, an OOFS volume holding /System/SHELL.816, /System/Startup (STARTUP, or comments only),
# /System/Commands with GW-BASIC (GWBASIC.816, and its licence, LICENSE.TXT) and /Demos, the BASIC programs to try
# (GW7, hw/future/gwbasic2.md); made by tools/mksyscard.py. Write it to an SD card with any raw writer (dd on Linux), or give it
# to the emulator's slot. OUT/SYSTEM.OOF is kept beside it, for `oofs OUT/SYSTEM.OOF ...` to add to before writing
# the card again with mksyscard.py.
#
# What each piece needs: the kernel and GW-BASIC ca65 and ld65 (cc65); OOFS.BIN and the shell by CC816: oocc (the default, from
# hw/future/d2-switch.md's DS2 for OOFS.BIN and DS3 for the shell) needs only oocc's repository (OOCC_REPO), built at
# test/oo2/CMakeLists.txt's OOCC_PIN by tools/toolchain/oocc.sh, and vbcc (kept until DS5) Docker and the toolchain's
# image (tools/toolchain/build.sh); mkfs.oofs and oofs, built here with the host's cc from oofs at
# the pin the tests use (test/oo2/CMakeLists.txt's OOFS_PIN), taken from OOFS_REPO by git archive.

ROOT      := $(abspath ..)
OUT       ?= build/card
OOFS_REPO ?= $(HOME)/workspace/oofs
OOFS_PIN  := $(shell sed -n 's/^set(OOFS_PIN \([0-9a-f]*\))$$/\1/p' $(ROOT)/test/oo2/CMakeLists.txt)
SIZE      ?= 2M
CC        ?= cc
CC816     ?= oocc
O         := $(abspath $(OUT))
SRC       := $(O)/oofs-$(OOFS_PIN)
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

# (GW7) GW-BASIC, and the BASIC programs for /Demos: basic/'s, but the OO-2's own copies (basic/oo2) where there is one,
# and not cpi.bas (three points on a circle: a test, not a demo).
$(O)/gwbasic/GWBASIC.816: FORCE
	$(MAKE) -s -C $(ROOT)/oodos/gwbasic BUILD=$(O)/gwbasic $@

DEMOS := $(filter-out cpi $(basename $(notdir $(wildcard $(ROOT)/basic/oo2/*.bas))),\
           $(basename $(notdir $(wildcard $(ROOT)/basic/*.bas))))
DEMOS := $(sort $(DEMOS:%=$(ROOT)/basic/%.bas) $(wildcard $(ROOT)/basic/oo2/*.bas))
UPPER  = $(shell echo $(1) | tr a-z A-Z)

$(O)/oodos2.img: $(O)/mkfs.oofs $(O)/oofs $(O)/kernel/BOOT.BIN $(O)/oofsbin/OOFS.BIN $(O)/shell/SHELL.816 \
                 $(O)/gwbasic/GWBASIC.816 $(ROOT)/oodos/gwbasic/LICENSE $(DEMOS)
	python3 -I $(ROOT)/tools/mksyscard.py --mkfs $(O)/mkfs.oofs --oofs $(O)/oofs --boot $(O)/kernel/BOOT.BIN \
	    --oofsbin $(O)/oofsbin/OOFS.BIN --shell $(O)/shell/SHELL.816 --size $(SIZE) \
	    --command GWBASIC.816=$(O)/gwbasic/GWBASIC.816 \
	    --text System/Commands/LICENSE.TXT=$(ROOT)/oodos/gwbasic/LICENSE \
	    $(foreach d,$(DEMOS),--text Demos/$(call UPPER,$(notdir $(d)))=$(d)) \
	    $(if $(STARTUP),--startup $(STARTUP)) --sysoof $(O)/SYSTEM.OOF $@
	@echo "card: $@"

FORCE:

.PHONY: card FORCE
