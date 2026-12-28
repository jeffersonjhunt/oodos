# OODOS 2.x's kernel as BOOT.BIN, for the OO-2's ROM to load and call (stage S2, hw/future/s2-boot.md; S4's system
# call, oscall.s, takes its names from ../include/os.inc, what programs use).
# Assembled and linked by oocc's ca65 and ld65 (the owner, 2026-12-09), at test/oo2/CMakeLists.txt's OOCC_PIN:
# OOCC is that build's directory, by default what ../../tools/toolchain/oocc.sh prints (it builds oocc the first time).
# They are called by full path, never from PATH, where a system cc65 may have the same names.
#
#   make                    # build/BOOT.BIN and (2.11) build/TERM.BIN, with build/BOOT.lbl (ld65 -Ln, the tests'
#                           # labels, TERM.BIN's too) and build/BOOT.map
#   make BUILD=<dir>        # the same into <dir>
#   make OOCC=<oocc's build> # with an oocc already built (tools/check.sh and test/oo2's build pass it)
#   make CONSOLE_FONT=ibmvga # with the other console font (below)
#
# As in ../../oodos/Makefile, an ld65 warning fails the build. The register map and the boot record's names are
# oo2/'s (backplane.inc and the ROM's bios.inc), copies of oo-2's (oo2/MANIFEST).
#
# The console's font, which BOOT.BIN carries (video.s's .incbin of $(BUILD)/console.fnt, a copy of the one chosen):
#   CONSOLE_FONT=ooterm  OO Term 8x16, the default from OODOS 2.8: ../fonts/ooterm/ooterm16.bin, derived from Terminus Font
#                        by tools/oo2font.py, under the SIL Open Font License 1.1 (../fonts/README.md)
#   CONSOLE_FONT=ibmvga  IBM VGA 8x16, the ROM's font and the console's to 2.7: oo2/font/vga8x16.bin, a copy of oo-2's,
#                        under CC BY-SA 4.0 (oo2/font/README.md)

BUILD  ?= build
ifeq ($(OOCC),)
OOCC   := $(shell sh ../../tools/toolchain/oocc.sh)
endif
ifeq ($(OOCC),)
$(error no oocc: tools/toolchain/oocc.sh didn't build it (its message is above))
endif
CA65   := $(OOCC)/bin/ca65
LD65   := $(OOCC)/bin/ld65
# (oocc's own variables would send its tools to another oocc's includes and configurations, as oocc.sh says)
unexport OOCC_HOME OOCC_INC OOCC_ASMINC OOCC_LIB OOCC_OBJ OOCC_CFG
CONSOLE_FONT ?= ooterm
FONT_ooterm := ../fonts/ooterm/ooterm16.bin
FONT_ibmvga := ../../oo2/font/vga8x16.bin
FONT   := $(FONT_$(CONSOLE_FONT))
ifeq ($(FONT),)
$(error CONSOLE_FONT=$(CONSOLE_FONT): it is ooterm or ibmvga)
endif
AFLAGS = --cpu 65816 -g -I ../../oo2 -I ../include -I . --bin-include-dir $(BUILD)
ifeq ($(CONSOLE_FONT),ibmvga)
AFLAGS += -D CONSOLE_VGA=1             # (2.9) font.s: the built-in font's family, VGA (else OO Term)
endif
INCS   = kernel.inc ../include/os.inc ../../oo2/backplane.inc ../../oo2/bios.inc
OBJS   = $(BUILD)/sysarea.o $(BUILD)/boot.o $(BUILD)/console.o $(BUILD)/irq.o $(BUILD)/time.o $(BUILD)/mem.o \
         $(BUILD)/proc.o $(BUILD)/oscall.o $(BUILD)/sd.o $(BUILD)/blk.o \
         $(BUILD)/kbd.o $(BUILD)/fs.o $(BUILD)/rtc.o $(BUILD)/run.o \
         $(BUILD)/dev.o $(BUILD)/input.o $(BUILD)/serial.o $(BUILD)/dp.o $(BUILD)/video.o $(BUILD)/font.o \
         $(BUILD)/sound.o $(BUILD)/fload.o $(BUILD)/memgrp.o $(BUILD)/sched.o $(BUILD)/term.o $(BUILD)/termc1.o $(BUILD)/termsx.o \
         $(BUILD)/ooap.o $(BUILD)/smp.o $(BUILD)/thread.o

ld65 = @echo ld65 $(1); cd $(BUILD) && $(LD65) $(1) 2>$(2).ld; s=$$?; w=$$(cat $(2).ld); rm -f $(2).ld; \
	[ -z "$$w" ] || echo "$$w" >&2; [ $$s = 0 ] && [ -z "$$w" ]

all: $(BUILD)/BOOT.BIN

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: %.s $(INCS) | $(BUILD)
	$(CA65) $(AFLAGS) $< -o $@

# The chosen font, copied only when it differs, so a change of CONSOLE_FONT rebuilds video.o and nothing else does.
$(BUILD)/console.fnt: $(FONT) FORCE | $(BUILD)
	@cmp -s $(FONT) $@ || cp $(FONT) $@

$(BUILD)/video.o $(BUILD)/font.o: $(BUILD)/console.fnt

# (2.11, oodos issue 90) The link writes TERM.BIN too (kernel.cfg's TERM area), into BUILD, its working directory; then
# tools/termstamp.py writes the build's stamp into both (kernel.inc's TERM_BASE says why).
$(BUILD)/BOOT.BIN: $(OBJS) kernel.cfg ../../tools/termstamp.py
	$(call ld65,-C $(abspath kernel.cfg) $(abspath $(OBJS)) -o BOOT.BIN -m BOOT.map -Ln BOOT.lbl,BOOT.BIN)
	python3 -I ../../tools/termstamp.py $(BUILD)/BOOT.BIN $(BUILD)/BOOT.lbl $(BUILD)/TERM.BIN

$(BUILD)/TERM.BIN: $(BUILD)/BOOT.BIN

clean:
	rm -rf $(BUILD)

.PHONY: all clean FORCE

FORCE:
