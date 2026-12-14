# OODOS 2.x: a bootable card (stage S8, hw/future/s8-shell.md; the owner's decision of 2026-12-04, D6).
#
#   make -C oodos2 card [OOFS_REPO=~/workspace/oofs] [OUT=build/card] [STARTUP=file] [SIZE=2M]
#                  [OOBASIC_REPO=~/workspace/oobasic] [OOBASIC_SRC=<an oobasic working tree, instead of the pin>]
#                  [CONSOLE_FONT=ooterm|ibmvga]
#
# OUT/oodos2.img: a FAT card image (tools/mkcard.py) with BOOT.BIN (the kernel), OOFS.BIN
# and SYSTEM.OOF, an OOFS volume holding /System/SHELL.816, /System/Startup (STARTUP, or comments only),
# /System/Commands with the shell's commands that are programs (DIR, COPY, DELETE, MOVE, RENAME, MKDIR, DATE, TIME,
# MOUNT, TYPE, INFO, SETTYPE, KILL, TREE, HELP, ZIP, UNZIP, FONT and FONTS, from cmds/), /System/Help/OODOS.HLP (the system's help, from the User's Guide's chapters 1-4), OOBASIC (OOBASIC.816 and its licence, LICENSE.TXT), BASIC.APP
# (OOBASIC's IDE, Basic, on D-Flat, a bundle with its help and licences, from oobasic's ide/) and EDIT.APP
# (FreeDOS Edit on D-Flat, a bundle, GPL v2: edit/NOTICE), /System/Fonts (the console's two fonts and three more
# families as PSF2, each in its family's folder with its licence and ABOUT.TXT: fonts/README.md), /Demos, the BASIC programs to try, and
# /NOTICE.TXT
# (card/notice.txt: third-party components under their own licences, the rest the repository's; the owner,
# 2026-12-10); made by tools/mksyscard.py. CONSOLE_FONT, the font BOOT.BIN carries, goes down to kernel/Makefile
# (ooterm, OO Term 8x16, by default; ibmvga, the ROM's IBM VGA 8x16).
# Write it to an SD card with any raw writer (dd on Linux), or give it to
# the emulator's slot.
# OUT/SYSTEM.OOF is kept beside it, for `oofs OUT/SYSTEM.OOF ...` to add to before writing the card again with
# mksyscard.py.
#
# What each piece needs: the kernel, OOFS.BIN, the shell and OOBASIC oocc (the kernel its ca65 and ld65), from its
# repository (OOCC_REPO), built at test/oo2/CMakeLists.txt's OOCC_PIN by tools/toolchain/oocc.sh; mkfs.oofs and oofs, built here with the host's cc from oofs at
# the pin the tests use (test/oo2/CMakeLists.txt's OOFS_PIN), taken from OOFS_REPO by git archive; OOBASIC
# likewise, at OOBASIC_PIN from OOBASIC_REPO. EDIT.APP: oocc, by edit/Makefile (with dflat/'s), and python3. BASIC.APP
# likewise, by OOBASIC's ide/Makefile on this tree's D-Flat and os.lib, with oocc at the pin (its Makefile asks
# tools/toolchain/oocc.sh), and python3.

ROOT      := $(abspath ..)
OUT       ?= build/card
OOFS_REPO ?= $(HOME)/workspace/oofs
OOFS_PIN  := $(shell sed -n 's/^set(OOFS_PIN \([0-9a-f]*\))$$/\1/p' $(ROOT)/test/oo2/CMakeLists.txt)
OOBASIC_REPO ?= $(HOME)/workspace/oobasic
OOBASIC_PIN  := $(shell sed -n 's/^set(OOBASIC_PIN \([0-9a-f]*\))$$/\1/p' $(ROOT)/test/oo2/CMakeLists.txt)
SIZE      ?= 2M
# The shell's stack, its header's (OODOS 2.6, the owner, 2026-12-10; hw/future/sched.md, section 8): 1 KB, 4 pages of
# bank 0's pool where oocc's default 4 KB took 16, for the shell is in every chain of programs. Its deepest use, painted
# and read back across every oo2 suite, three shells deep, a 255-character line and every built-in, was 189 bytes; its
# guard word ends it as a fault if it ever runs over. test/oo2/CMakeLists.txt reads this line.
SHELL_STACK := 1024
CC        ?= cc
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

$(O)/oofsbin/OOFS.BIN: $(SRC)/include/oofs.h FORCE
	sh $(ROOT)/tools/toolchain/oocc.sh oofs $(SRC) $(O)/oofsbin

$(O)/shell/SHELL.816: FORCE
	sh $(ROOT)/tools/toolchain/oocc.sh prog816 $(O)/shell SHELL shell/shell.h cmds/cmd.h shell/shell.c shell/cmds.c \
	    shell/tab.c shell/uptime.c cmds/cmd.c -stack $(SHELL_STACK)

# The shell's commands that are programs (OODOS 2.8: hw/future/shell-programs.md, milestones 2 and 3), oodos2/cmds,
# each with the shell's 1 KB stack, in /System/Commands: DIR, COPY, DELETE, MOVE (RENAME.816 the same file again),
# MKDIR, DATE (TIME.816 the same file again), MOUNT, TYPE, INFO, SETTYPE, KILL and TREE; and HELP
# (hw/future/help-system.md, milestone 1; its full screen, milestone 2, on D-Flat's port layer alone: cmds/helpview.c
# with dflat/port's screen and input files); and (milestone 4) ZIP and UNZIP, with our DEFLATE (cmds/zcodec.h), its hot
# loops in assembly (zcrc.s, zdef.s, zinf.s); and (OODOS 2.9, hw/future/font-manager.md, milestones 1 and 2) FONT, and
# FONTS, the fonts' demonstration (a program there, not one of the shell's commands).
CMDS     := DIR COPY DELETE MOVE MKDIR HELP DATE MOUNT TYPE INFO SETTYPE KILL TREE ZIP UNZIP FONT FONTS
CMD_DIR  := cmds/cmd.h cmds/files.h cmds/cmd.c cmds/files.c
CMD_COPY := cmds/tree.h cmds/tree.c
CMD_DEL  := cmds/tree.h cmds/deltree.c
CMD_SRC_DIR    := $(CMD_DIR) cmds/pager.c cmds/dir.c
CMD_SRC_COPY   := $(CMD_DIR) $(CMD_COPY) cmds/copy.c
CMD_SRC_DELETE := $(CMD_DIR) $(CMD_DEL) cmds/delete.c
CMD_SRC_MOVE   := $(CMD_DIR) $(CMD_COPY) cmds/deltree.c cmds/self.c cmds/move.c
CMD_SRC_MKDIR  := cmds/cmd.h cmds/cmd.c cmds/mkdir.c
CMD_SRC_HELP   := $(CMD_DIR) cmds/pager.c cmds/help.h cmds/help.c cmds/helpview.c dflat/port/oo2screen.c \
                  dflat/port/oo2input.c
CMD_SRC_DATE   := cmds/cmd.h cmds/cmd.c cmds/self.c cmds/date.c
CMD_SRC_MOUNT  := cmds/cmd.h cmds/cmd.c cmds/mount.c
CMD_SRC_TYPE   := $(CMD_DIR) cmds/type.c
CMD_SRC_INFO   := $(CMD_DIR) cmds/info.c
CMD_SRC_SETTYPE := cmds/cmd.h cmds/cmd.c cmds/settype.c
CMD_SRC_KILL   := cmds/cmd.h cmds/cmd.c cmds/kill.c
CMD_SRC_TREE   := $(CMD_DIR) cmds/treecmd.c
CMD_ZCODEC     := cmds/zcodec.h cmds/zipfmt.h cmds/ztables.c cmds/zcrc.s
CMD_SRC_ZIP    := $(CMD_DIR) $(CMD_ZCODEC) cmds/deflate.c cmds/zdef.s cmds/zip.c
CMD_SRC_UNZIP  := $(CMD_DIR) $(CMD_ZCODEC) cmds/inflate.c cmds/zinf.s cmds/unzip.c
CMD_SRC_FONT   := cmds/cmd.h cmds/cmd.c cmds/font.c
CMD_SRC_FONTS  := cmds/cmd.h cmds/cmd.c cmds/fonts.c

$(O)/cmds/%.816: FORCE
	sh $(ROOT)/tools/toolchain/oocc.sh prog816 $(O)/cmds/$* $* $(CMD_SRC_$*) -stack $(SHELL_STACK)
	cp $(O)/cmds/$*/$*.816 $@

# The system's help, SYSTEM:/System/Help/OODOS.HLP (hw/future/help-system.md, milestone 1): the User's Guide's
# chapters 1-4 made into help text by tools/ug2help.py, then into a help file by dflat/mkhelp.py, so the two never
# differ. Its first page, the contents, is what HELP alone shows.
UG2 := $(ROOT)/docs/oodos2-users-guide
$(O)/help/OODOS.HLP: $(wildcard $(UG2)/0[1-4]-*.md) $(ROOT)/tools/ug2help.py dflat/mkhelp.py
	@mkdir -p $(@D)
	python3 -I $(ROOT)/tools/ug2help.py --book $(UG2) $(O)/help/OODOS.TXT
	python3 -I dflat/mkhelp.py --book OODOS --start contents $(O)/help/OODOS.TXT $@

# OOBASIC: the program, its licences' texts, and the BASIC programs for /Demos (not cpi.bas, three points on a circle: a
# test, not a demo). LICENSE.TXT is for a reader with only the card: card/license.txt, then the notices of OOBASIC's
# LICENSE. OOBASIC carries no font (it draws with the console's), so it has no font licence of its own.
ifeq ($(OOBASIC_SRC),)
$(BASIC)/Makefile:
	@test -n "$(OOBASIC_PIN)" || { echo "no OOBASIC_PIN in test/oo2/CMakeLists.txt" >&2; exit 1; }
	mkdir -p $(BASIC)
	git -c safe.directory='*' -C $(OOBASIC_REPO) archive --format=tar $(OOBASIC_PIN) | tar xf - -C $(BASIC)
endif

$(O)/oobasic/OOBASIC.816: $(BASIC)/Makefile FORCE
	sh $(ROOT)/tools/toolchain/oocc.sh oobasic $(BASIC) $(O)/oobasic

NOTICES = ---- 1. Microsoft GW-BASIC ----
$(O)/oobasic/LICENSE.TXT: card/license.txt $(BASIC)/Makefile FORCE
	@mkdir -p $(@D)
	grep -q -e '^$(NOTICES)$$' $(BASIC)/LICENSE
	{ cat card/license.txt; sed -n '/^$(NOTICES)$$/,$$p' $(BASIC)/LICENSE; } > $@

# BASIC.APP: OOBASIC's IDE (oobasic's ide/), linked with this tree's D-Flat and os.lib, as EDIT.APP is. The bundle:
# COMMAND.816, BASIC.HLP (its help), LICENSE.TXT (oobasic's LICENSE) and DFLAT.TXT (D-Flat's NOTICE and oodos's LICENSE).
$(O)/basic-ide/BASIC.APP/COMMAND.816: $(BASIC)/Makefile FORCE
	$(MAKE) -s -C $(BASIC)/ide OODOS_SRC=$(ROOT) OUT=$(O)/basic-ide

$(O)/edit/EDIT.APP/COMMAND.816: FORCE
	$(MAKE) -C edit OUT=$(O)/edit

# /System/Fonts (hw/future/font-manager.md, section 3): a folder for each family, a PSF2 file for each cell size
# (tools/oo2font.py), the family's licence and our ABOUT.TXT beside them (fonts/README.md): OO Term/ (8x16.PSF, from
# the very bytes BOOT.BIN may carry, OFL.TXT as it came, ABOUT.TXT), VGA/ (8x16.PSF, LICENSE.TXT, the CC BY-SA
# licence, its quotation marks made ASCII, ABOUT.TXT), and (the font manager's milestone 1, OODOS 2.9) Spleen/
# (8x16.PSF), Gohufont/ (6x11.PSF, 8x14.PSF) and Fixed/ (8x13.PSF), each from its BDF, with its licence as it came, as
# LICENSE.TXT, and ABOUT.TXT. FONT lists them; the kernel's font manager (group $05, kernel/font.s) loads them.
OO2FONT := python3 -I $(ROOT)/tools/oo2font.py --quiet
FONTS := $(O)/fonts/ooterm.psf $(O)/fonts/vga.psf $(O)/fonts/vga-license.txt $(O)/fonts/spleen-8x16.psf \
         $(O)/fonts/gohufont-6x11.psf $(O)/fonts/gohufont-8x14.psf $(O)/fonts/fixed-8x13.psf

$(O)/fonts/ooterm.psf: fonts/ooterm/ooterm16.bin $(ROOT)/tools/oo2font.py
	@mkdir -p $(@D)
	$(OO2FONT) --raw 8x16 fonts/ooterm/ooterm16.bin $@

$(O)/fonts/vga.psf: $(ROOT)/oo2/font/vga8x16.bin $(ROOT)/tools/oo2font.py
	@mkdir -p $(@D)
	$(OO2FONT) --raw 8x16 $(ROOT)/oo2/font/vga8x16.bin $@

$(O)/fonts/vga-license.txt: $(ROOT)/oo2/font/LICENSE-CC-BY-SA-4.0.txt
	@mkdir -p $(@D)
	sed 's/“/"/g; s/”/"/g' $(ROOT)/oo2/font/LICENSE-CC-BY-SA-4.0.txt > $@

$(O)/fonts/spleen-8x16.psf: fonts/spleen/spleen-8x16.bdf $(ROOT)/tools/oo2font.py
	@mkdir -p $(@D)
	$(OO2FONT) fonts/spleen/spleen-8x16.bdf $@

$(O)/fonts/gohufont-6x11.psf: fonts/gohufont/gohufont-uni-11.bdf $(ROOT)/tools/oo2font.py
	@mkdir -p $(@D)
	$(OO2FONT) fonts/gohufont/gohufont-uni-11.bdf $@

$(O)/fonts/gohufont-8x14.psf: fonts/gohufont/gohufont-uni-14.bdf $(ROOT)/tools/oo2font.py
	@mkdir -p $(@D)
	$(OO2FONT) fonts/gohufont/gohufont-uni-14.bdf $@

$(O)/fonts/fixed-8x13.psf: fonts/fixed/8x13.bdf $(ROOT)/tools/oo2font.py
	@mkdir -p $(@D)
	$(OO2FONT) fonts/fixed/8x13.bdf $@

$(O)/oodos2.img: $(O)/mkfs.oofs $(O)/oofs $(O)/kernel/BOOT.BIN $(O)/oofsbin/OOFS.BIN $(O)/shell/SHELL.816 \
                 $(patsubst %,$(O)/cmds/%.816,$(CMDS)) $(O)/help/OODOS.HLP \
                 $(O)/oobasic/OOBASIC.816 $(O)/oobasic/LICENSE.TXT \
                 $(O)/basic-ide/BASIC.APP/COMMAND.816 $(O)/edit/EDIT.APP/COMMAND.816 card/notice.txt $(FONTS) \
                 $(wildcard fonts/*/ABOUT.TXT) fonts/ooterm/OFL.TXT fonts/spleen/LICENSE \
                 fonts/gohufont/COPYING-LICENSE fonts/fixed/COPYING
	python3 -I $(ROOT)/tools/mksyscard.py --mkfs $(O)/mkfs.oofs --oofs $(O)/oofs --boot $(O)/kernel/BOOT.BIN \
	    --oofsbin $(O)/oofsbin/OOFS.BIN --shell $(O)/shell/SHELL.816 --size $(SIZE) \
	    $(foreach c,$(CMDS),--command $(c).816=$(O)/cmds/$(c).816) --command RENAME.816=$(O)/cmds/MOVE.816 \
	    --command TIME.816=$(O)/cmds/DATE.816 \
	    --command OOBASIC.816=$(O)/oobasic/OOBASIC.816 --command BASIC.APP=$(O)/basic-ide/BASIC.APP \
	    --command EDIT.APP=$(O)/edit/EDIT.APP \
	    --text System/Commands/LICENSE.TXT=$(O)/oobasic/LICENSE.TXT \
	    --text NOTICE.TXT=card/notice.txt \
	    --data System/Help/OODOS.HLP=$(O)/help/OODOS.HLP \
	    --data "System/Fonts/OO Term/8x16.PSF=$(O)/fonts/ooterm.psf" \
	    --text "System/Fonts/OO Term/OFL.TXT=fonts/ooterm/OFL.TXT" \
	    --text "System/Fonts/OO Term/ABOUT.TXT=fonts/ooterm/ABOUT.TXT" \
	    --data "System/Fonts/VGA/8x16.PSF=$(O)/fonts/vga.psf" \
	    --text "System/Fonts/VGA/LICENSE.TXT=$(O)/fonts/vga-license.txt" \
	    --text "System/Fonts/VGA/ABOUT.TXT=fonts/vga/ABOUT.TXT" \
	    --data "System/Fonts/Spleen/8x16.PSF=$(O)/fonts/spleen-8x16.psf" \
	    --text "System/Fonts/Spleen/LICENSE.TXT=fonts/spleen/LICENSE" \
	    --text "System/Fonts/Spleen/ABOUT.TXT=fonts/spleen/ABOUT.TXT" \
	    --data "System/Fonts/Gohufont/6x11.PSF=$(O)/fonts/gohufont-6x11.psf" \
	    --data "System/Fonts/Gohufont/8x14.PSF=$(O)/fonts/gohufont-8x14.psf" \
	    --text "System/Fonts/Gohufont/LICENSE.TXT=fonts/gohufont/COPYING-LICENSE" \
	    --text "System/Fonts/Gohufont/ABOUT.TXT=fonts/gohufont/ABOUT.TXT" \
	    --data "System/Fonts/Fixed/8x13.PSF=$(O)/fonts/fixed-8x13.psf" \
	    --text "System/Fonts/Fixed/LICENSE.TXT=fonts/fixed/COPYING" \
	    --text "System/Fonts/Fixed/ABOUT.TXT=fonts/fixed/ABOUT.TXT" \
	    $$(cd $(BASIC)/demos && for d in *.bas; do [ $$d = cpi.bas ] || \
	        echo "--text Demos/$$(echo $$d | tr a-z A-Z)=$(BASIC)/demos/$$d"; done) \
	    $(if $(STARTUP),--startup $(STARTUP)) --sysoof $(O)/SYSTEM.OOF $@
	@echo "card: $@"

FORCE:

.PHONY: card FORCE
