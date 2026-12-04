# Stage S1's trial built by vbcc for the 65C816, in the vbcc image (tools/toolchain/build.sh runs it there):
#
#   make -C test/s1/vbcc OOFS=<liboofs's tree> OUT=<dir>
#
# liboofs's modules, the smoke test, the OOFS trial and crt0.s, linked by link.cmd into OUT/s1.bin (loaded at
# $010000), with OUT/s1.map (vlink's map) and OUT/s1.sym (the symbols). The compiler's warnings are kept in
# OUT/warnings.txt, a file's each.

OOFS ?= ../../../oofs
OUT  ?= build
VC   := vc +s816
# C99; the optimisation level OPT; no automatic near data (the large data model reaches everything by long address,
# so the data bank doesn't matter). -O0 by default: the trial found the optimiser's code wrong at -O1 and -O2
# (hw/future/s1-toolchain.md), and only -O0's runs the trial correctly.
OPT    ?= -O0
CFLAGS := -c99 $(OPT) -near-threshold=0 -I$(OOFS)/include -I$(OOFS)/lib -I..

LIB  := $(notdir $(basename $(wildcard $(OOFS)/lib/*.c)))
OBJS := $(LIB:%=$(OUT)/lib/%.o) $(OUT)/smoke.o $(OUT)/trial.o $(OUT)/print.o $(OUT)/main816.o

all: $(OUT)/s1.bin

$(OUT)/lib/%.o: $(OOFS)/lib/%.c
	@mkdir -p $(dir $@)
	$(VC) $(CFLAGS) -c $< -o $@ 2> $(OUT)/lib/$*.warn || (cat $(OUT)/lib/$*.warn; exit 1)

$(OUT)/%.o: ../%.c
	@mkdir -p $(dir $@)
	$(VC) $(CFLAGS) -c $< -o $@ 2> $(OUT)/$*.warn || (cat $(OUT)/$*.warn; exit 1)

$(OUT)/crt0.o: crt0.s
	@mkdir -p $(dir $@)
	vasm6502_oldstyle -816 -quiet -opt-branch -ldots -Fvobj $< -o $@

$(OUT)/s1.bin: $(OUT)/crt0.o $(OBJS) link.cmd
	vlink -b rawbin1 -T link.cmd -M$(OUT)/s1.map -symfile $(OUT)/s1.sym \
	    -L$(VBCC)/targets/65816-sim/lib $(OUT)/crt0.o $(OBJS) -lvc -o $@
	@for f in $(OUT)/lib/*.warn $(OUT)/*.warn; do [ -s $$f ] && { echo "== $$f"; cat $$f; }; done \
	    > $(OUT)/warnings.txt; true

.PHONY: all
