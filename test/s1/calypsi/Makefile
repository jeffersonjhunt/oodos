# Stage S1's trial built by Calypsi for the 65C816, in the Calypsi image (tools/toolchain/build.sh runs it there):
#
#   make -C test/s1/calypsi OOFS=<liboofs's tree> OUT=<dir>
#
# liboofs's modules, the smoke test, the OOFS trial and crt0.s, linked by link.scm into OUT/s1.bin (loaded at
# $010000), with OUT/s1.lst (the linker's map). The compiler's warnings are kept in OUT/warnings.txt.
#
# Calypsi's licence forbids publishing comparisons with other compilers: what this build measures is for the
# owner's own use (hw/future/s1-toolchain.md).

OOFS ?= ../../../oofs
OUT  ?= build
CC   := cc65816
OPT  ?= -O2 --space
# The large code and data models (24-bit code and data pointers, an object within a bank: D2's ABI).
CFLAGS := --code-model=large --data-model=large $(OPT) -I$(OOFS)/include -I$(OOFS)/lib -I..

LIB  := $(notdir $(basename $(wildcard $(OOFS)/lib/*.c)))
OBJS := $(LIB:%=$(OUT)/lib/%.o) $(OUT)/smoke.o $(OUT)/trial.o $(OUT)/print.o $(OUT)/main816.o

all: $(OUT)/s1.bin

$(OUT)/lib/%.o: $(OOFS)/lib/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) --list-file $(OUT)/lib/$*.lst $< -o $@ > $(OUT)/lib/$*.warn 2>&1 || (cat $(OUT)/lib/$*.warn; exit 1)

$(OUT)/%.o: ../%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) --list-file $(OUT)/$*.lst $< -o $@ > $(OUT)/$*.warn 2>&1 || (cat $(OUT)/$*.warn; exit 1)

$(OUT)/crt0.o: crt0.s
	@mkdir -p $(dir $@)
	as65816 --code-model=large --data-model=large $< -o $@

$(OUT)/s1.bin: $(OUT)/crt0.o $(OBJS) link.scm
	ln65816 link.scm $(OUT)/crt0.o $(OBJS) clib-lc-ld.a --cstartup=s1 --hosted \
	    --output-format raw -o $(OUT)/s1.raw --list-file $(OUT)/s1.lst
	cp $(OUT)/s1.raw $@
	@for f in $(OUT)/lib/*.warn $(OUT)/*.warn; do [ -s $$f ] && { echo "== $$f"; cat $$f; }; done \
	    > $(OUT)/warnings.txt; true

.PHONY: all
