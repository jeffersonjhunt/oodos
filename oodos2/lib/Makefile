# OODOS 2.x's C wrappers and a program in C, built by vbcc at -O0 (D2) in the toolchain's image
# (tools/toolchain/build.sh prog and prog816, which stream the sources in and run this there; hw/future/s4-oscall.md,
# s7-loader.md):
#
#   make SRC="<a.c> ..." NAME=<NAME> OUT=<dir>     # OUT/NAME.BIN, S4's, loaded at $020000, with OUT/NAME.map and .sym
#   make 816 SRC="<a.c> ..." [FAR="<b.c> ..."] [DATABANK=1] NAME=<NAME> OUT=<dir>
#                                                  # (S7) OUT/NAME.816, with OUT/NAME.sym (its reference link's)
#
# A .816 is crt816.s, oscall.s, os.c and SRC, linked by prog816.cmd at the bases tools/mk816.py gives (MK816), which
# makes the format from the links: FAR's code goes in a second code segment, on a bank of its own; DATABANK=1 puts
# the data segment on a bank's start too, so that it is never in the code's bank.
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

vpath %.c $(sort $(dir $(SRC) $(FAR))) .
OBJS := $(OUT)/crt0.o $(OUT)/oscall.o $(OUT)/dpfix.o $(OUT)/os.o $(patsubst %.c,$(OUT)/%.o,$(notdir $(SRC)))

all: $(OUT)/$(NAME).BIN

MK816 ?= ../../tools/mk816.py
FOBJS := $(patsubst %.c,%.o,$(notdir $(FAR)))
OBJS816 := $(OUT)/crt816.o $(OUT)/oscall.o $(OUT)/dpfix.o $(OUT)/os.o $(patsubst %.c,$(OUT)/%.o,$(notdir $(SRC) $(FAR)))
comma := ,
DALIGN := $(if $(DATABANK),$(comma)align=bank)

816: $(OUT)/$(NAME).816

$(OUT)/prog816.cmd: prog816.cmd
	@mkdir -p $(OUT)
	sed 's|@FAR@|$(foreach o,$(FOBJS),*$(o)(*text*))|' $< > $@

$(OUT)/$(NAME).816: $(OBJS816) $(OUT)/prog816.cmd $(MK816)
	python3 -I $(MK816) -o $@ --keep $(OUT)/links --seg code2=code,align=bank --seg code=code --seg rodata=rodata \
	    --seg data=data$(DALIGN) --seg bss=bss,bss=bss_end-bss_start --entry _start --dbr data \
	    --link 'vlink -b rawbin1 -multifile -T $(OUT)/prog816.cmd -D B_code2={code2} -D B_code={code} \
	            -D B_rodata={rodata} -D B_data={data} -D B_bss={bss} -symfile {dir}/p.sym \
	            -L$(VBCC)/targets/65816-sim/lib $(OBJS816) -lvc -o {dir}/p' \
	    --file '{dir}/p.{seg}' --syms '{dir}/p.sym'
	cp $(OUT)/links/ref/p.sym $(OUT)/$(NAME).sym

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

$(OUT)/crt816.o: crt816.s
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

.PHONY: all 816
.SECONDARY:
