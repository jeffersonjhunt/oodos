# OODOS 2.x's C wrappers and an S4 program in C, built by vbcc at -O0 (D2) in the toolchain's image
# (tools/toolchain/build.sh prog, which streams the sources in and runs this there; hw/future/s4-oscall.md):
#
#   make SRC="<a.c> ..." NAME=<NAME> OUT=<dir>     # OUT/NAME.BIN, loaded at $020000, with OUT/NAME.map and .sym
#
# Each C file is compiled to assembly, passed through dpcall.py (calls through a pointer read it through D), then
# assembled by vasm; the program is crt0.s, oscall.s, os.c and SRC, linked by prog.cmd with vbcc's libvc (its
# integer helpers). A compiler warning fails the build, as ld65's do the kernel's.

SRC  ?=
NAME ?= PROG
OUT  ?= build
VC   := vc +s816
# C99, -O0 only (D2: the optimiser is wrong at -O1 and -O2, s1-toolchain.md), no automatic near data.
CFLAGS := -c99 -O0 -near-threshold=0 -I../include
VASM := vasm6502_oldstyle -816 -vobj3 -quiet -nowarn=62 -opt-branch -ldots -Fvobj

vpath %.c $(sort $(dir $(SRC))) .
OBJS := $(OUT)/crt0.o $(OUT)/oscall.o $(OUT)/dpfix.o $(OUT)/os.o $(patsubst %.c,$(OUT)/%.o,$(notdir $(SRC)))

all: $(OUT)/$(NAME).BIN

$(OUT)/%.s: %.c ../include/os.h dpcall.py
	@mkdir -p $(OUT)
	$(VC) $(CFLAGS) -S $< -o $@.vbcc 2> $@.warn || (cat $@.warn; exit 1)
	@if [ -s $@.warn ]; then cat $@.warn; exit 1; fi
	python3 -I dpcall.py $@.vbcc $@

$(OUT)/%.o: $(OUT)/%.s
	$(VASM) $< -o $@

$(OUT)/crt0.o: crt0.s
	@mkdir -p $(OUT)
	$(VASM) $< -o $@

$(OUT)/oscall.o: oscall.s
	@mkdir -p $(OUT)
	$(VASM) $< -o $@

$(OUT)/dpfix.o: dpfix.s
	@mkdir -p $(OUT)
	$(VASM) $< -o $@

$(OUT)/$(NAME).BIN: $(OBJS) prog.cmd
	vlink -b rawbin1 -T prog.cmd -M$(OUT)/$(NAME).map -symfile $(OUT)/$(NAME).sym \
	    -L$(VBCC)/targets/65816-sim/lib $(OBJS) -lvc -o $@

.PHONY: all
.SECONDARY:
