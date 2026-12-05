# OOFS.BIN: liboofs, OODOS 2.x's file group (fs.c, with cpm.c, the CP/M driver: S9) and its loader (ld.c, stage
# S7), built by vbcc at -O0 (D2) in the toolchain's image
# (tools/toolchain/build.sh oofs, which streams the sources in and runs this there; hw/future/s6-oofs.md):
#
#   make OOFS=<liboofs's tree, patched> OUT=<dir>     # OUT/OOFS.BIN, loaded at $030000, with OUT/OOFS.map and .sym
#
# Each C file is compiled to assembly, passed through ../lib/dpcall.py (calls through a pointer read it through D:
# liboofs calls its block device that way), then assembled by vasm. liboofs's objects go into an archive, so vlink
# takes only the modules the file group needs (not mkfs or fsck's), then head.s and fs.c are linked with it by
# oofs.cmd, with ../lib/dpfix.s's memcpy and ___fmvn (libvc's assume D is 0) and vbcc's libvc for the
# rest of the C library and the integer helpers. A warning in fs.c fails the build; liboofs's are
# kept in OUT/warnings.txt (it has one known, harmless: s1-toolchain.md).

OOFS ?= ../../../oofs
OUT  ?= build
VC   := vc +s816
# C99, -O0 only (D2: the optimiser is wrong at -O1 and -O2, s1-toolchain.md), no automatic near data.
CFLAGS := -c99 -O0 -near-threshold=0 -I../include -I$(OOFS)/include -I$(OOFS)/lib
VASM := vasm6502_oldstyle -816 -vobj3 -quiet -nowarn=62 -opt-branch -ldots -Fvobj

LIB  := $(notdir $(basename $(wildcard $(OOFS)/lib/*.c)))
LOBJ := $(LIB:%=$(OUT)/lib/%.o)

all: $(OUT)/OOFS.BIN

$(OUT)/lib/%.s: $(OOFS)/lib/%.c ../lib/dpcall.py
	@mkdir -p $(dir $@)
	$(VC) $(CFLAGS) -S $< -o $@.vbcc 2> $@.warn || (cat $@.warn; exit 1)
	python3 -I ../lib/dpcall.py $@.vbcc $@

$(OUT)/fs.s $(OUT)/ld.s $(OUT)/cpm.s: $(OUT)/%.s: %.c fs.h cpm.h ../include/os.h ../lib/dpcall.py
	@mkdir -p $(OUT)
	$(VC) $(CFLAGS) -S $< -o $@.vbcc 2> $@.warn || (cat $@.warn; exit 1)
	@if [ -s $@.warn ]; then cat $@.warn; exit 1; fi
	python3 -I ../lib/dpcall.py $@.vbcc $@

$(OUT)/%.o: $(OUT)/%.s
	$(VASM) $< -o $@

$(OUT)/head.o: head.s
	@mkdir -p $(OUT)
	$(VASM) $< -o $@

$(OUT)/dpfix.o: ../lib/dpfix.s
	@mkdir -p $(OUT)
	$(VASM) $< -o $@

$(OUT)/liboofs.a: $(LOBJ)
	rm -f $@
	ar rcs $@ $(LOBJ)

$(OUT)/OOFS.BIN: $(OUT)/head.o $(OUT)/fs.o $(OUT)/cpm.o $(OUT)/ld.o $(OUT)/dpfix.o $(OUT)/liboofs.a oofs.cmd
	vlink -b rawbin1 -T oofs.cmd -M$(OUT)/OOFS.map -symfile $(OUT)/OOFS.sym \
	    -L$(OUT) -L$(VBCC)/targets/65816-sim/lib $(OUT)/head.o $(OUT)/fs.o $(OUT)/cpm.o $(OUT)/ld.o $(OUT)/dpfix.o -loofs -lvc -o $@
	@for f in $(OUT)/lib/*.warn; do [ -s $$f ] && { echo "== $$f"; cat $$f; }; done > $(OUT)/warnings.txt; true

.PHONY: all
.SECONDARY:
