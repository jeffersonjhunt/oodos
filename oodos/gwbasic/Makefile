# GW-BASIC for OODOS (hw/oodos.md, "The plan, phase 7"). Needs cc65 (ca65,
# ld65) and python3.
#
#   make            # BUILD/GWBASIC.COM and BUILD/GWBASIC.OVL, the gates passed, and the
#                   # translation ledger checked; and OODOS 2.x's 65816 build, its two
#                   # code banks in BUILD/816, with its gates, and BUILD/GWBASIC.816 (gw816, below)
#   make sizes      # the size gate's table alone
#   make test       # BUILD/flat.bin, the flat test image (test/README.md), and
#                   # BUILD/run6502 if a C++20 compiler is there; then
#                   # test/check.py (CHECK=--timing for the cycles) and
#                   # test/programs.py and test/test_ooap.py
#   make ooap-data OOAP=... OUT=...  # ooap's contract (d) data, GW-BASIC's answers to ooap's vectors (APD1)
#   make test816    # the same tests on the 65816 build (test/run816.cpp: T1)
#   make oracle322  # by hand: the corpus on real GW-BASIC 3.22 under DOSBox, from the
#                   # owner's disk image (GW322_IMAGE; test/oracle322/README.md)
#
# The resident core is res/*.s, linked as an OODOS .COM (res.cfg); each block
# P1-P8 is pN/*.s, linked at $C800 (blk.cfg) with the resident core's exports
# (tools/gwsym.py) and its header and jump table (tools/gwgen.py, from the
# ";@entry" lines). Every link must give no ld65 warning, every code segment
# must pass OODOS's 65C816 rules (../tools/rules.py), and the size gate
# (tools/gwsize.py) must pass: at least 32 KB free for BASIC, LOWRAM under
# $4000. GWSIZE_MIN raises the gate, to see it fail. And the translation
# ledger (ledger.txt, tools/ledger.py) must pass against the source's names
# (srcnames.txt, made from the source by ledger.py --write-names) and the
# links' labels: every routine a translated one reaches has its line, and
# every 6502 label a line names is in its link.

BUILD      ?= build
PYTHON      = python3 -I
GWSIZE_MIN ?= 32768
AFLAGS      = -g -I . -I $(BUILD) -I ../include
BLOCKS      = $(sort $(patsubst %/,%,$(dir $(wildcard p[1-8]/*.s))))
# Every source list is sorted ($(sort), byte order): $(wildcard) follows the locale's collation (glob), and the
# link's order is the images' layout, so an unsorted list made GWBASIC.COM and .OVL differ between LC_ALL=C and
# en_US.UTF-8 builds (oodos/Makefile's UISRC and LIBSRC the same; tools/gwgen.py's sorted() is byte order too).
RES_SRC     = $(sort $(wildcard res/*.s))
RES_OBJ     = $(RES_SRC:res/%.s=$(BUILD)/res/%.o)
INCS        = gwbasic.inc ../include/oodos.inc ../include/biosfn.inc $(BUILD)/entries.inc $(BUILD)/homent.inc $(sort $(wildcard p5/*.inc p6/*.inc))
FARMISS     = $$(awk '/\.FARMISS$$/ {print "0x" $$2; exit}' $(BUILD)/gwbasic.lbl)

LD65 = @echo ld65 $(1); ld65 $(1) 2>$(2).ld; s=$$?; w=$$(cat $(2).ld); rm -f $(2).ld; \
	[ -z "$$w" ] || echo "$$w" >&2; [ $$s = 0 ] && [ -z "$$w" ]

all: $(BUILD)/GWBASIC.COM $(BUILD)/ledger.ok gw816

$(BUILD) $(BUILD)/res $(addprefix $(BUILD)/,$(BLOCKS)):
	mkdir -p $@

# The entries, whenever a block's source changes (gwgen.py writes only what changed). The headers it
# writes have no recipe of their own, so make doesn't see them change in the run that makes them: each
# header's object depends on entries.inc as well.
$(BUILD)/entries.inc: $(sort $(wildcard p[1-8]/*.s)) tools/gwgen.py | $(BUILD)
	$(PYTHON) tools/gwgen.py $(BUILD) $(BLOCKS)
$(BUILD)/homent.inc: $(BUILD)/entries.inc
$(foreach b,$(BLOCKS),$(BUILD)/$(b)_hdr.s): $(BUILD)/entries.inc

$(BUILD)/res/%.o: res/%.s $(INCS) | $(BUILD)/res
	ca65 $(AFLAGS) $< -o $@

$(BUILD)/gwbasic.res: $(RES_OBJ) res.cfg
	$(call LD65,-C res.cfg $(RES_OBJ) -o $@ -m $(BUILD)/gwbasic.map -vm -Ln $(BUILD)/gwbasic.lbl,$@)
	$(PYTHON) ../tools/rules.py $@ --map $(BUILD)/gwbasic.map --code STARTUP,CODE,LOADER --farcall $(FARMISS) \
	    --lbl $(BUILD)/gwbasic.lbl --inline SYNCHR

$(BUILD)/ressym.s: $(BUILD)/gwbasic.res tools/gwsym.py
	$(PYTHON) tools/gwsym.py $(BUILD)/gwbasic.map -o $@
$(BUILD)/ressym.o: $(BUILD)/ressym.s
	ca65 $(AFLAGS) $< -o $@
$(BUILD)/ressym.lst: $(BUILD)/ressym.s
	awk '/^[A-Za-z_]/ && $$1 != ".export" {printf "%s0x%s", s, substr($$3,2); s=","}' $< > $@

# A block: its header, its modules, the resident core's symbols. Its rules check takes the resident core's
# exports as the addresses outside the block a JSR or JMP may go to.
# P8 is the home block (p8/home.s): linked by home.cfg, which puts STMDSP at HOMTAB; the other blocks are
# assembled with NOHOME, so none can name the home block's entries (gwbasic.inc), and none links with its
# labels, so no banked code calls it.
# The OOLIB modules a block links (below): P5's gxmem and gxmode, P7's music (7f).
LIB_p5      = $(BUILD)/p5/gxmem.o $(BUILD)/p5/gxmode.o
LIB_p7      = $(BUILD)/p7/mu.o $(BUILD)/p7/physof.o
define BLOCK
$(BUILD)/$(1)/%.o: $(1)/%.s $(INCS) | $(BUILD)/$(1)
	ca65 $$(AFLAGS) -D BLOCK_$(1) $(if $(filter p8,$(1)),,-D NOHOME) $$< -o $$@
$(BUILD)/$(1)_hdr.o: $(BUILD)/$(1)_hdr.s $(BUILD)/entries.inc
	ca65 $$(AFLAGS) $$< -o $$@
$(BUILD)/$(1).bin: $(BUILD)/$(1)_hdr.o $(patsubst $(1)/%.s,$(BUILD)/$(1)/%.o,$(sort $(wildcard $(1)/*.s))) $(LIB_$(1)) $(BUILD)/ressym.o $(BUILD)/ressym.lst $(if $(filter p8,$(1)),home.cfg,blk.cfg)
	$$(call LD65,-C $(if $(filter p8,$(1)),home.cfg,blk.cfg) $(BUILD)/$(1)_hdr.o $(patsubst $(1)/%.s,$(BUILD)/$(1)/%.o,$(sort $(wildcard $(1)/*.s))) $(LIB_$(1)) $(BUILD)/ressym.o -o $$@ -m $(BUILD)/$(1).map -Ln $(BUILD)/$(1).lbl,$$@)
	$$(PYTHON) ../tools/rules.py $$@ --load 0xC800 --map $(BUILD)/$(1).map --code CODE --farcall $$(FARMISS) \
	    --import $$$$(cat $(BUILD)/ressym.lst) --lbl $(BUILD)/gwbasic.lbl --inline SYNCHR
endef
$(foreach b,$(BLOCKS),$(eval $(call BLOCK,$(b))))

# Block P5 also links OOLIB's gxmem.s (7c's tail: P5's seed, p5/seed.s) and gxmode.s (7d1's TXMODE), assembled as the library's own
# modules are (../Makefile's lib rule), its zero page gwbasic.inc's (p5/seed.s exports GXP, GXQ, GXT).
$(BUILD)/p5/gxmem.o: ../lib/gxmem.s $(sort $(wildcard ../lib/*.inc)) ../include/oodos.inc ../include/biosfn.inc ../include/oolib.inc | $(BUILD)/p5
	ca65 $(AFLAGS) -I ../lib $< -o $@
$(BUILD)/p5/gxmode.o: ../lib/gxmode.s $(sort $(wildcard ../lib/*.inc)) ../include/oodos.inc ../include/biosfn.inc ../include/oolib.inc | $(BUILD)/p5
	ca65 $(AFLAGS) -I ../lib $< -o $@

# Block P7 (7f) links OOLIB's music: mu.s (MU_INIT, MU_BLOCK, MU_COUNT, MU_THRESH, MU_STOP, MU_QUIT, on
# the sound card's music sequencer: revision 3) and physof.s, assembled as the library's own modules are,
# MUP gwbasic.inc's (p7/sound.s exports it). P7 builds its own note blocks (one a statement, the tone
# generator's voice), so neither munote.s nor mutone.s is linked (branch C of the sound device).
$(BUILD)/p7/mu.o $(BUILD)/p7/physof.o: $(BUILD)/p7/%.o: ../lib/%.s $(sort $(wildcard ../lib/*.inc)) ../include/oodos.inc ../include/biosfn.inc ../include/oolib.inc | $(BUILD)/p7
	ca65 $(AFLAGS) -I ../lib $< -o $@

$(BUILD)/GWBASIC.COM: $(BUILD)/gwbasic.res $(BLOCKS:%=$(BUILD)/%.bin) tools/mkgw.py tools/gwsize.py
	$(PYTHON) tools/gwsize.py $(BUILD)/gwbasic.map $(BLOCKS:%=--block $(BUILD)/%.map) --min $(GWSIZE_MIN) --free $(BUILD)/free.txt
	$(PYTHON) tools/mkgw.py --com $(BUILD)/gwbasic.res $(foreach b,$(BLOCKS),--block $(subst p,,$(b)):$(BUILD)/$(b).bin) -o $(BUILD)

$(BUILD)/ledger.ok: ledger.txt srcnames.txt tools/ledger.py $(BUILD)/gwbasic.res $(BLOCKS:%=$(BUILD)/%.bin)
	@$(PYTHON) tools/ledger.py ledger.txt --names srcnames.txt --lbl res=$(BUILD)/gwbasic.lbl \
	    $(foreach b,$(BLOCKS),--lbl $(b)=$(BUILD)/$(b).lbl) > $@.out || { cat $@.out; rm -f $@.out; exit 1; }
	@head -1 $@.out; tail -1 $@.out; mv $@.out $@

sizes: $(BUILD)/gwbasic.res $(BLOCKS:%=$(BUILD)/%.bin)
	$(PYTHON) tools/gwsize.py $(BUILD)/gwbasic.map $(BLOCKS:%=--block $(BUILD)/%.map) --min $(GWSIZE_MIN)

# The flat test image (test/, the project's own): every module, resident and banked, assembled with
# -D FLAT (a far call is a JSR) and linked as one image at $0300 with the math harness first
# (test/flat.cfg), for test/check.py on the emulator's W65C02S core (test/run6502.cpp). P4, the
# files, is left out (the image has no OODOS), and so are its statements' home block stubs
# (p8/far4.s) and CHAIN (p8/chain.s, F3's M4); test/flatp4.s stands in for them. P5 (OOLIB, and DEF SEG's router: 7c's tail) is
# left out too, test/flatp5.s standing in, P6 (the screen: 7d1),
# test/flatp6.s, and P7 (sound, input and events: 7f), test/flatp7.s. ctest's
# test_gwbasic_math builds the runner itself and runs check.py on this image.
FLAT_SRC    = test/harness.s test/flatp4.s test/flatp5.s test/flatp6.s test/flatp7.s $(RES_SRC) \
              $(filter-out p4/% p5/% p6/% p7/% p8/far4.s p8/chain.s,$(sort $(wildcard p[1-8]/*.s)))
FLAT_OBJ    = $(FLAT_SRC:%.s=$(BUILD)/flat/%.o)
# The emulator's components/, the ooe-6502 repository's since the split: make test EMU=<ooe-6502>/components
EMU        ?= ../../emulator/components
CHECK      ?=

$(BUILD)/flat/%.o: %.s $(INCS)
	@mkdir -p $(dir $@)
	ca65 $(AFLAGS) -D FLAT $< -o $@
$(BUILD)/flat.bin: $(FLAT_OBJ) test/flat.cfg
	$(call LD65,-C test/flat.cfg $(FLAT_OBJ) -o $@ -m $(BUILD)/flat.map -Ln $(BUILD)/flat.lbl,$@)
$(BUILD)/run6502: test/run6502.cpp | $(BUILD)
	$(CXX) -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror \
	    -I$(EMU)/cpu6502/include -I$(EMU)/bus/include -I$(EMU)/emu_log/include \
	    test/run6502.cpp $(EMU)/cpu6502/cpu6502.cpp $(EMU)/emu_log/emu_log.cpp -o $@

test: $(BUILD)/flat.bin $(BUILD)/run6502
	$(PYTHON) test/check.py --runner $(BUILD)/run6502 --image $(BUILD)/flat.bin $(CHECK)
	$(PYTHON) test/programs.py --runner $(BUILD)/run6502 --image $(BUILD)/flat.bin
	$(PYTHON) test/test_ooap.py --runner $(BUILD)/run6502 --image $(BUILD)/flat.bin

# ooap's contract (d) (APD1, ooap's docs/plan.md): GW-BASIC's answers to ooap's vectors, by run6502's
# --ooap-operands mode on the flat image (test/ooap_data.py), for ooap to commit (its AP4). OOAP is an ooap
# checkout at the tag wanted, read only; OUT gets gwbasic/*/*.gwb, README.md and SHA256SUMS. The oodos commit
# written into the files is HEAD's, so oodos/gwbasic must be clean. test-ooap: the mode's own hand-checked cases.
#   make ooap-data OOAP=<ooap at ooap-0.1> OUT=<folder> EMU=<ooe-6502>/components
#   make test-ooap EMU=<ooe-6502>/components
ooap-data: $(BUILD)/flat.bin $(BUILD)/run6502
	@[ -n "$(OOAP)" ] && [ -n "$(OUT)" ] || { echo "make ooap-data OOAP=<an ooap checkout> OUT=<folder>" >&2; exit 2; }
	$(PYTHON) test/ooap_data.py --runner $(BUILD)/run6502 --image $(BUILD)/flat.bin --ooap $(OOAP) --out $(OUT)
	$(PYTHON) test/ooap_data.py --compare $(OUT) --ooap $(OOAP)
test-ooap: $(BUILD)/flat.bin $(BUILD)/run6502
	$(PYTHON) test/test_ooap.py --runner $(BUILD)/run6502 --image $(BUILD)/flat.bin

# --- OODOS 2.x's GW-BASIC (hw/future/gwbasic2.md; stage GW1) ------------------------------------------------------
#
# The same sources assembled with -D CPU816 (gwbasic.inc, "OODOS 2.x: the 65816 build") into $(B8): code bank A
# (the resident core, P1-P4, P8, 816/start.s, 816/bdos.s, 816/dos.s, 816/scrram.s, 816/main.s and 816/devram.s)
# and code bank B (P5-P7, 816/binit.s, 816/synchb.s, 816/scr.s, 816/gfx.s, 816/snd.s and 816/sio.s; GW5 dropped P7's
# OOLIB modules, mu.s and physof.s, for 816/snd.s on the sound group), each one link (816a.cfg,
# 816b.cfg), the far calls across by thunks (tools/gw816.py); GWBASIC.816 is the two (GW2, below). `make` builds
# them and runs
# their gates, beside 1.x's: tools/native.py (the native-mode check, on each bank and on the bank linked a page
# higher), the size gate (gw816.py size: at least GW816_MIN free for BASIC, the owner's floor of 60,000,
# no warning line), and the translation ledger against the two links' labels.
#
#   make test816 EMU=<ooe-6502>/components   # T1: BUILD/816/flat, check.py and programs.py on test/run816.cpp,
#                                            # ooe-6502's 65816 core
B8         = $(BUILD)/816
AFLAGS816  = $(AFLAGS) -D CPU816
GW816_MIN ?= 60000
BASEA       = 0x020000
BASEB       = 0x030000
BASEF       = 0x040000
SHIFTA      = 0x020100
SHIFTB      = 0x030100
A816_SRC    = $(RES_SRC) $(sort $(wildcard p1/*.s p2/*.s p3/*.s p4/*.s p8/*.s)) 816/start.s 816/bdos.s 816/dos.s 816/scrram.s 816/main.s \
              816/devram.s
B816_SRC    = $(sort $(wildcard p5/*.s p6/*.s p7/*.s)) 816/binit.s 816/synchb.s 816/scr.s 816/gfx.s 816/snd.s 816/sio.s
A816_OBJ    = $(A816_SRC:%.s=$(B8)/%.o)
B816_OBJ    = $(B816_SRC:%.s=$(B8)/%.o)
B816_LIB    =
INCS816     = $(INCS) $(BUILD)/os2.inc

# OODOS 2.x's names (oodos2/include/os.inc) for the 2.x OEM layer (816/), less the one 1.x's oodos.inc has too.
$(BUILD)/os2.inc: ../../oodos2/include/os.inc | $(BUILD)
	grep -v '^IN_FLUSH ' $< > $@

$(B8)/res/%.o: res/%.s $(INCS816)
	@mkdir -p $(dir $@)
	ca65 $(AFLAGS816) $< -o $@
$(B8)/816/%.o: 816/%.s $(INCS816)
	@mkdir -p $(dir $@)
	ca65 $(AFLAGS816) $< -o $@
define BLK816
$(B8)/$(1)/%.o: $(1)/%.s $(INCS816)
	@mkdir -p $$(dir $$@)
	ca65 $$(AFLAGS816) -D BLOCK_$(1) $(if $(filter p8,$(1)),,-D NOHOME) $$< -o $$@
endef
$(foreach b,$(BLOCKS),$(eval $(call BLK816,$(b))))
$(B8)/lib/%.o: ../lib/%.s $(sort $(wildcard ../lib/*.inc)) ../include/oodos.inc ../include/biosfn.inc ../include/oolib.inc
	@mkdir -p $(dir $@)
	ca65 $(AFLAGS816) -I ../lib $< -o $@

# A pair of links (LINKS816: the directory, bank A's objects, bank B's, WSTOP, TPATOP): bank A's and B's, and each
# a page higher for native.py (gwa1, gwb1). The thunks first: bank B's table from bank A's imports (tb), bank A's
# from bank B's imports and a first link of bank A (ta), then bank B's stubs from bank A's link (asym). Bank B's
# RAM follows bank A's (WSB, from bank A's map).
LINK816 = $(call LD65,-C $(1) -D WSTOP=$(4) -D TPATOP=$(5) $(6) $(2) -o $(3) -m $(3:.bin=.map) -Ln $(3:.bin=.lbl),$(3))
define LINKS816
$(1)/gen/tbsym.s $(1)/gen/thunkb.s: $(2) tools/gw816.py
	@mkdir -p $(1)/gen
	$$(PYTHON) tools/gw816.py tb --bbase $$(BASEB) --a $(2) -o $(1)/gen
$(1)/a0.bin: $(2) $(1)/gen/tbsym.o 816a.cfg
	$$(call LINK816,816a.cfg,$(2) $(1)/gen/tbsym.o,$$@,$(4),$(5),-D BASEA=$$(BASEA) -D BASEF=$$(BASEF))
$(1)/gen/thunka.s: $(1)/a0.bin $(3) tools/gw816.py
	$$(PYTHON) tools/gw816.py ta --map $(1)/a0.map --lbl $(1)/a0.lbl --a $(2) --b $(3) -o $(1)/gen
$(1)/gwa.bin $(1)/gwa1.bin: $(1)/%.bin: $(2) $(1)/gen/tbsym.o $(1)/gen/thunka.o 816a.cfg
	$$(call LINK816,816a.cfg,$(2) $(1)/gen/tbsym.o $(1)/gen/thunka.o,$$@,$(4),$(5),-D BASEA=$$(if $$(filter gwa1,$$*),$$(SHIFTA),$$(BASEA)) -D BASEF=$$(BASEF))
$(1)/gen/asym.s: $(1)/gwa.bin $(1)/gen/thunka.o $(3) tools/gw816.py
	$$(PYTHON) tools/gw816.py asym --map $(1)/gwa.map --lbl $(1)/gwa.lbl --a $(2) $(1)/gen/thunka.o --b $(3) -o $(1)/gen
$(1)/gwb.bin $(1)/gwb1.bin: $(1)/%.bin: $(1)/gen/thunkb.o $(3) $(1)/gen/asym.o $(1)/gwa.bin 816b.cfg
	$$(call LINK816,816b.cfg,$(1)/gen/thunkb.o $(3) $(1)/gen/asym.o,$$@,$(4),$(5),-D BASEB=$$(if $$(filter gwb1,$$*),$$(SHIFTB),$$(BASEB)) -D WSB=$$$$($$(PYTHON) tools/gw816.py wsend --map $(1)/gwa.map))
$(1)/gen/%.o: $(1)/gen/%.s
	ca65 $$(AFLAGS816) $$< -o $$@
endef
$(eval $(call LINKS816,$(B8),$(A816_OBJ),$(B816_OBJ) $(B816_LIB),0x10000,0xFFFF))

$(B8)/native.ok: $(B8)/gwa.bin $(B8)/gwa1.bin $(B8)/gwb.bin $(B8)/gwb1.bin tools/native.py
	$(PYTHON) tools/native.py --bank A=$(B8)/gwa.bin,$(B8)/gwa.map,$(B8)/gwa.lbl,$(B8)/gwa1.bin \
	    --bank B=$(B8)/gwb.bin,$(B8)/gwb.map,$(B8)/gwb.lbl,$(B8)/gwb1.bin > $@.out || { cat $@.out; exit 1; }
	@grep "^native.py" $@.out; mv $@.out $@
$(B8)/size.ok: $(B8)/gwa.bin $(B8)/gwb.bin tools/gw816.py
	$(PYTHON) tools/gw816.py size --map $(B8)/gwa.map --map $(B8)/gwb.map --min $(GW816_MIN) --free $(B8)/free.txt
	@touch $@
# The labels the 65816 build names otherwise: S (FOUT's; a register to ca65), P6's PGINIT and FLUSH (P5's and
# P7's share bank B's link: p6/p6.inc).
RENAME816 = p1:S=FOUTS p6:PGINIT=PGINIT6 p6:FLUSH=FLUSH6
$(B8)/ledger.ok: ledger.txt srcnames.txt tools/ledger.py $(B8)/gwa.bin $(B8)/gwb.bin
	@$(PYTHON) tools/ledger.py ledger.txt --names srcnames.txt $(foreach b,res p1 p2 p3 p4 p8,--lbl $(b)=$(B8)/gwa.lbl) \
	    $(foreach b,p5 p6 p7,--lbl $(b)=$(B8)/gwb.lbl) $(RENAME816:%=--rename %) > $@.out || { cat $@.out; exit 1; }
	@echo "OODOS 2.x's links:"; tail -1 $@.out; mv $@.out $@

gw816: $(B8)/native.ok $(B8)/size.ok $(B8)/ledger.ok $(BUILD)/GWBASIC.816

# GWBASIC.816 (stage GW2): the two code banks as the format's two code segments, each on a bank's start, and the OEM
# layer's far RAM (816a.cfg's FAR) a bss segment, made by
# tools/mk816.py, which links them as it needs them (at its bases, a page and a bank higher) by this Makefile again:
# GWLINK the link's directory, BASEA, BASEB and BASEF its bases, the whole chain above (LINKS816) for it. The workspace is
# MEM_ALLOC's (816/main.s). GW816_STACK: the stack's bytes (the plan's section 2, "Bank 0"), from the depth measured
# (test/oo2's test_oo2_gwbasic.cpp, T2 and the full workspace: 54 bytes at most, GW2): GW-BASIC keeps S in its top
# page (TXSS; GETSTK's Out of memory below $40 of it), and OS_CALL's entry and an interrupt push below a deep S, so two
# pages, its own and one under it.
GW816_STACK ?= 512
ifdef GWLINK
$(eval $(call LINKS816,$(GWLINK),$(A816_OBJ),$(B816_OBJ) $(B816_LIB),0x10000,0xFFFF))
endif
$(BUILD)/GWBASIC.816: $(A816_OBJ) $(B816_OBJ) $(B816_LIB) 816a.cfg 816b.cfg tools/gw816.py ../../tools/mk816.py Makefile
	$(PYTHON) ../../tools/mk816.py -o $@ --seg a=code,align=bank --seg b=code,align=bank --seg f=bss,bss=__FARRAM_SIZE__ \
	    --link '$(MAKE) -s --no-print-directory -C $(CURDIR) BUILD=$(abspath $(BUILD)) GWLINK={dir} BASEA={a} BASEB={b} BASEF={f} {dir}/gwb.bin' \
	    --file '{dir}/gw{seg}.bin' --syms '{dir}/gwa.lbl' --entry GW2GO --dbr a --stack $(GW816_STACK) --dp 256

# T1 (the plan's section 6) on the 65816 build: as 1.x's flat image (test/flat.cfg), the same sources assembled
# with -D FLAT too (ERRHOOK, the harness's), in $(F8), P4-P7, P8's far4.s and chain.s left out and test/flatp4.s
# to flatp7.s standing in, but in the two banks as the build has them: bank A the harness (first, at its base),
# the resident core, P1-P3, P8 and test/flatp4.s; bank B test/flatp5.s to flatp7.s, so the far calls go by the
# thunks. The test data at $C000 (WSTOP) and the control block at $CBF0, the TPA's top as 1.x's flat image's.
# tools/gw816.py join makes the one image test/run816.cpp loads.
F8          = $(B8)/flat
FA816_SRC   = test/harness.s test/flatp4.s $(RES_SRC) \
              $(filter-out p4/% p5/% p6/% p7/% p8/far4.s p8/chain.s,$(sort $(wildcard p[1-8]/*.s))) 816/start.s 816/bdos.s
FB816_SRC   = test/flatp5.s test/flatp6.s test/flatp7.s 816/binit.s
FA816_OBJ   = $(FA816_SRC:%.s=$(F8)/%.o)
FB816_OBJ   = $(FB816_SRC:%.s=$(F8)/%.o)
$(F8)/%.o: %.s $(INCS816)
	@mkdir -p $(dir $@)
	ca65 $(AFLAGS816) -D FLAT $(if $(filter test/flatp5.s test/flatp6.s test/flatp7.s,$<),-D BLOCK_$(subst test/flat,,$(basename $<))) $< -o $@
$(eval $(call LINKS816,$(F8),$(FA816_OBJ),$(FB816_OBJ),0xC000,0xCBF0))
$(F8)/flat.bin: $(F8)/gwa.bin $(F8)/gwb.bin tools/gw816.py
	$(PYTHON) tools/gw816.py join --a $(F8)/gwa.bin --b $(F8)/gwb.bin -o $@
	cat $(F8)/gwa.map $(F8)/gwb.map > $(F8)/flat.map
	cat $(F8)/gwa.lbl $(F8)/gwb.lbl > $(F8)/flat.lbl
$(BUILD)/run816: test/run816.cpp | $(BUILD)
	$(CXX) -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror \
	    -I$(EMU)/cpu65816/include -I$(EMU)/bus/include test/run816.cpp $(EMU)/cpu65816/cpu65816.cpp -o $@

test816: $(F8)/flat.bin $(BUILD)/run816
	$(PYTHON) test/check.py --runner $(BUILD)/run816 --image $(F8)/flat.bin $(CHECK)
	$(PYTHON) test/programs.py --runner $(BUILD)/run816 --image $(F8)/flat.bin

# --- GW-BASIC 3.22's oracle (hw/future/gwbasic2.md, T4; stage GW1b) ------------------------------------------------
#
# By hand, never a gate: the disk image is the owner's, outside the repositories, its path given by GW322_IMAGE
# (unset: skipped). GW322_SHA256 is the sha256 the image must have, taken before and after the run.
#   make oracle322 GW322_IMAGE=<the image>   # BUILD/oracle322/report.txt
GW322_SHA256 ?= 4cf39e357c6e4e3aec22fc308071a9ad1236081c2b3b39fe558301ae59c84860
oracle322:
	GW322_SHA256=$(GW322_SHA256) sh test/oracle322/run322.sh $(BUILD)/oracle322 $(NAMES)

.PHONY: all sizes test gw816 test816 oracle322 ooap-data test-ooap
