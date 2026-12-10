# OOFS.BIN (hw/future/d2-switch.md, stages DS1-DS2b; section 4): liboofs, the file group (fs.c), the CP/M driver
# (cpm.c) and the loader (ld.c), by oocc's large model at -O, with head.s, ldrel.s and crc.s (ca65) and oofs.cfg;
# run by tools/toolchain/oocc.sh oofs, which gives OOCC (the pin's build: oocc.sh) and the rest:
#
#   make OOCC=<oocc's build> OOFS=<liboofs's tree, unpatched> OUT=<dir>   # OUT/OOFS.BIN, OUT/OOFS.map, OOFS.lbl
#
# oocc's tools are called by full path: they share cc65's names, which a system cc65 may have on PATH.
# Each C file's code goes in its bank's segment by the table below (BANK3 with the header, BANK4, BANK5; the rest
# in bank 6); a bank that overflows is ld65's error naming it, and the table is rebalanced then (the owner's answer
# 5). liboofs's objects go into an archive, so ld65 takes only the modules the file group needs. The library is
# (DS2b) oocc's freestanding large-model one, oocc-free-large.lib (oocc's doc/oodos.md, spec/abi-65816.md 9.7),
# of which string.h's functions, the runtime helpers and the model's mark are taken. liboofs's two CRCs,
# oofs_crc32 and oofs_crc32c, are crc.s's, in 65C816 assembly: liboofs is compiled with OOFS_CRC_EXTERN, which
# leaves its C ones out, and bytes.c with them renamed too (oofs_crc32_c, oofs_crc32c_c), for a pinned oofs from
# before that switch, whose C ones would otherwise clash with crc.s's at the link (unused then, and not called). A
# warning in fs.c, cpm.c or ld.c fails the build; liboofs's go to OUT/warnings.txt.

OOCC ?=
OOFS ?= ../../../oofs
OUT  ?= build
CC65 := $(OOCC)/bin/cc65
CA65 := $(OOCC)/bin/ca65
LD65 := $(OOCC)/bin/ld65
AR65 := $(OOCC)/bin/ar65
CFLAGS := --data-model large -O --standard c99 -I $(OOCC)/include -I ../include \
          -I $(OOFS)/include -I $(OOFS)/lib
AFLAGS := --cpu 65816 -D __OOCC_LARGE__=1

# The bank table: each file's code segment (d2-switch.md, section 2's measured layout); a file not named here goes
# in bank 6, before the library and the data (file.c from build 38, fs.c having grown).
BANK3 := fs cpm name order
BANK4 := catalog btree walk node ld types
BANK5 := stream own log attr check hdr
seg = $(if $(filter $(1),$(BANK3)),CODE,$(if $(filter $(1),$(BANK4)),CODE2,$(if $(filter $(1),$(BANK5)),CODE3,CODE4)))

LIB  := $(notdir $(basename $(wildcard $(OOFS)/lib/*.c)))
LOBJ := $(LIB:%=$(OUT)/lib/%.o)

all: $(OUT)/OOFS.BIN

# liboofs's headers, and which tree it is: another pin's tree, or a header changed, and everything here is compiled
# again (its files may be older than the objects made from the last pin's; and fs.c takes struct oofs's size from them).
$(OUT)/oofs.tree: FORCE
	@mkdir -p $(OUT)
	@echo '$(abspath $(OOFS))' | cmp -s - $@ || echo '$(abspath $(OOFS))' > $@
OOFSDEP := $(OUT)/oofs.tree $(wildcard $(OOFS)/include/*.h $(OOFS)/lib/*.h)

$(OUT)/lib/%.s: $(OOFS)/lib/%.c Makefile $(OOFSDEP)
	@mkdir -p $(dir $@)
	$(CC65) $(CFLAGS) -D OOFS_CRC_EXTERN --code-name $(call seg,$*) $< -o $@ 2> $@.warn || (cat $@.warn; exit 1)

$(OUT)/lib/bytes.s: CFLAGS += -D oofs_crc32=oofs_crc32_c -D oofs_crc32c=oofs_crc32c_c

$(OUT)/fs.s $(OUT)/ld.s $(OUT)/cpm.s: $(OUT)/%.s: %.c fs.h cpm.h ../include/os.h $(OOFSDEP)
	@mkdir -p $(OUT)
	$(CC65) $(CFLAGS) --code-name $(call seg,$*) $< -o $@ 2> $@.warn || (cat $@.warn; exit 1)
	@if [ -s $@.warn ]; then cat $@.warn; exit 1; fi

$(OUT)/%.o: $(OUT)/%.s
	$(CA65) $(AFLAGS) $< -o $@

$(OUT)/head.o $(OUT)/ldrel.o $(OUT)/crc.o: $(OUT)/%.o: %.s
	@mkdir -p $(OUT)
	$(CA65) $(AFLAGS) $< -o $@

$(OUT)/liboofs.lib: $(LOBJ)
	rm -f $@
	$(AR65) r $@ $(LOBJ)

$(OUT)/OOFS.BIN: $(OUT)/head.o $(OUT)/fs.o $(OUT)/cpm.o $(OUT)/ld.o $(OUT)/ldrel.o $(OUT)/crc.o $(OUT)/liboofs.lib \
                oofs.cfg
	$(LD65) -C oofs.cfg -m $(OUT)/OOFS.map -Ln $(OUT)/OOFS.lbl -o $@ \
	    $(OUT)/head.o $(OUT)/fs.o $(OUT)/cpm.o $(OUT)/ld.o $(OUT)/ldrel.o $(OUT)/crc.o $(OUT)/liboofs.lib $(OOCC)/lib/oocc-free-large.lib
	@for f in $(OUT)/lib/*.warn; do [ -s $$f ] && { echo "== $$f"; cat $$f; }; done > $(OUT)/warnings.txt; true

FORCE:

.PHONY: all FORCE
.SECONDARY:
