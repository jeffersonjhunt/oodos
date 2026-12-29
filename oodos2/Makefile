# OODOS 2.x: a bootable card (stage S8, hw/future/s8-shell.md; the owner's decision of 2026-12-04, D6).
#
#   make -C oodos2 card [OOFS_REPO=~/workspace/oofs] [OUT=build/card] [STARTUP=file] [SIZE=16M]
#                  [OOBASIC_REPO=~/workspace/oobasic] [OOBASIC_SRC=<an oobasic working tree, instead of the pin>]
#                  [CONSOLE_FONT=ooterm|ibmvga]
#
# OUT/oodos2.img: a FAT card image (tools/mkcard.py) with BOOT.BIN (the kernel), (2.11) TERM.BIN (the screen's terminal,
# made by the kernel's link), OOFS.BIN and SYSTEM.OOF, an OOFS volume holding /System/SHELL.816, /System/Startup (STARTUP: card/startup.txt by default),
# /System/Commands with the shell's commands that are programs (DIR, COPY, DELETE, MOVE, RENAME, MKDIR, DATE, TIME,
# MOUNT, TYPE, INFO, SETTYPE, KILL, TREE, HELP, ZIP, UNZIP, FONT, FONTS, CARDS and the rest, from cmds/), /System/Help/OODOS.HLP (the system's help, from the User's Guide's chapters 1-4), OOBASIC (OOBASIC.816 and its licence, LICENSE.TXT), BASIC.APP
# (OOBASIC's IDE, Basic, on D-Flat, a bundle with its help and licences, from oobasic's ide/) and EDIT.APP
# (FreeDOS Edit on D-Flat, a bundle, GPL v2: edit/NOTICE), /System/Fonts (fonts/card.txt's fonts as PSF2, each family
# in its folder with its licence and ABOUT.TXT: fonts/README.md), (2.14, oodos issue 186) /System/LOGO.SIX (the OO-2
# plate the shell draws at the boot, card/logo.six: the livery's, all rights reserved, TRADEMARKS.md), /Demos, the
# BASIC programs to try, and /NOTICE.TXT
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
SIZE      ?= 16M
# /System/Startup: the card's (2.13: the console in 800x600 and the VGA font); STARTUP=file for another
STARTUP   ?= card/startup.txt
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
	    shell/tab.c shell/uptime.c cmds/cmd.c cmds/path.c -stack $(SHELL_STACK)

# The shell's commands that are programs (OODOS 2.8: hw/future/shell-programs.md, milestones 2 and 3), oodos2/cmds,
# each with the shell's 1 KB stack, in /System/Commands: DIR, COPY, DELETE, MOVE (RENAME.816 the same file again),
# MKDIR, DATE (TIME.816 the same file again), MOUNT, TYPE, INFO, SETTYPE, KILL and TREE; and HELP
# (hw/future/help-system.md, milestone 1; its full screen, milestone 2, on D-Flat's port layer alone: cmds/helpview.c
# with dflat/port's screen and input files); and (milestone 4) ZIP and UNZIP, with our DEFLATE (cmds/zcodec.h), its hot
# loops in assembly (zcrc.s, zdef.s, zinf.s); and (OODOS 2.9, hw/future/font-manager.md, milestones 1 and 2) FONT, and
# FONTS, the fonts' demonstration (a program there, not one of the shell's commands); and (OODOS 2.10, oodos issue
# 32) CARDS, the cards and their firmware; and (OODOS 2.12, oodos issue 121) MODE, the console's screen mode; and
# (OODOS 2.14, oodos issue 169) DEBUG, the debug channel's setting; and (OODOS 2.14, oodos issue 179) VIEW, a picture
# shown as a sixel image, a BMP converted by oocc's <sixel.h>; and (OODOS 2.16, oodos issue 261) BENCH, the benchmark,
# its kernels in cmds/benchk.c; and (OODOS 2.17, oodos issue 269) PLAY, a SID, WAV, MP3 or MOD file on the sound card.
CMDS     := DIR COPY DELETE MOVE MKDIR HELP DATE MOUNT TYPE INFO SETTYPE KILL TREE ZIP UNZIP FONT FONTS CARDS MODE \
            DEBUG VIEW BENCH PLAY
CMD_DIR  := cmds/cmd.h cmds/files.h cmds/cmd.c cmds/files.c
CMD_COPY := cmds/tree.h cmds/tree.c
CMD_DEL  := cmds/tree.h cmds/deltree.c
CMD_SRC_DIR    := $(CMD_DIR) cmds/pager.c cmds/dir.c
CMD_SRC_COPY   := $(CMD_DIR) $(CMD_COPY) cmds/copy.c
CMD_SRC_DELETE := $(CMD_DIR) $(CMD_DEL) cmds/delete.c
CMD_SRC_MOVE   := $(CMD_DIR) $(CMD_COPY) cmds/deltree.c cmds/self.c cmds/move.c
CMD_SRC_MKDIR  := cmds/cmd.h cmds/cmd.c cmds/mkdir.c
CMD_SRC_HELP   := $(CMD_DIR) cmds/path.c cmds/pager.c cmds/help.h cmds/help.c cmds/helpview.c dflat/port/oo2screen.c \
                  dflat/port/oo2input.c dflat/port/oo2vt.h dflat/port/oo2cell.s \
                  -far dflat/port/oo2vt.c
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
CMD_SRC_CARDS  := cmds/cmd.h cmds/cmd.c cmds/cards.c
CMD_SRC_MODE   := cmds/cmd.h cmds/cmd.c cmds/mode.c
CMD_SRC_DEBUG  := cmds/cmd.h cmds/cmd.c cmds/debug.c
CMD_SRC_VIEW   := $(CMD_DIR) cmds/view.c
CMD_SRC_BENCH  := cmds/cmd.h cmds/cmd.c cmds/benchk.h cmds/benchk.c cmds/benchk2.c cmds/bench.c
CMD_SRC_PLAY   := $(CMD_DIR) cmds/play.c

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

# /System/Fonts (hw/future/font-manager.md, section 3): a folder for each family, a PSF2 file for each cell size, the
# family's licence and our ABOUT.TXT beside them (fonts/README.md), as fonts/card.txt lists them: tools/mkfonts.py
# makes each font by tools/oo2font.py (OO Term's 8x16 from the very bytes BOOT.BIN may carry, VGA's from oo2's) and
# each licence ASCII, and mksyscard.py's --fonts puts the folder on the card. FONT lists them; the kernel's font
# manager (group $05, kernel/font.s) loads them. The tests' cards take the same list (test/oo2/CMakeLists.txt).
FONTS := $(O)/fonts/made

$(FONTS): fonts/card.txt $(wildcard fonts/*/*) $(ROOT)/oo2/font/vga8x16.bin $(ROOT)/oo2/font/LICENSE-CC-BY-SA-4.0.txt \
          $(ROOT)/tools/oo2font.py $(ROOT)/tools/mkfonts.py
	@mkdir -p $(@D)
	python3 -I $(ROOT)/tools/mkfonts.py fonts/card.txt $(O)/fonts/System
	@touch $@

$(O)/oodos2.img: $(O)/mkfs.oofs $(O)/oofs $(O)/kernel/BOOT.BIN $(O)/oofsbin/OOFS.BIN $(O)/shell/SHELL.816 \
                 $(patsubst %,$(O)/cmds/%.816,$(CMDS)) $(O)/help/OODOS.HLP \
                 $(O)/oobasic/OOBASIC.816 $(O)/oobasic/LICENSE.TXT \
                 $(O)/basic-ide/BASIC.APP/COMMAND.816 $(O)/edit/EDIT.APP/COMMAND.816 card/notice.txt card/picture.six card/logo.six $(FONTS) $(STARTUP)
	python3 -I $(ROOT)/tools/mksyscard.py --mkfs $(O)/mkfs.oofs --oofs $(O)/oofs --boot $(O)/kernel/BOOT.BIN \
	    --term $(O)/kernel/TERM.BIN --oofsbin $(O)/oofsbin/OOFS.BIN --shell $(O)/shell/SHELL.816 --size $(SIZE) \
	    $(foreach c,$(CMDS),--command $(c).816=$(O)/cmds/$(c).816) --command RENAME.816=$(O)/cmds/MOVE.816 \
	    --command TIME.816=$(O)/cmds/DATE.816 \
	    --command OOBASIC.816=$(O)/oobasic/OOBASIC.816 --command BASIC.APP=$(O)/basic-ide/BASIC.APP \
	    --command EDIT.APP=$(O)/edit/EDIT.APP \
	    --text System/Commands/LICENSE.TXT=$(O)/oobasic/LICENSE.TXT \
	    --text NOTICE.TXT=card/notice.txt \
	    --data PICTURE.SIX=card/picture.six \
	    --data System/LOGO.SIX=card/logo.six \
	    --data System/Help/OODOS.HLP=$(O)/help/OODOS.HLP \
	    --fonts $(O)/fonts/System \
	    $$(cd $(BASIC)/demos && for d in *.bas; do [ $$d = cpi.bas ] || \
	        echo "--text Demos/$$(echo $$d | tr a-z A-Z)=$(BASIC)/demos/$$d"; done) \
	    $(if $(STARTUP),--startup $(STARTUP)) --sysoof $(O)/SYSTEM.OOF $@
	@echo "card: $@"

FORCE:

.PHONY: card FORCE
