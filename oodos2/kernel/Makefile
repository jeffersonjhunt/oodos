# OODOS 2.x's kernel as BOOT.BIN, for the OO-2's ROM to load and call (stage S2, hw/future/s2-boot.md; S4's system
# call, oscall.s, takes its names from ../include/os.inc, what programs use).
# Needs cc65 (ca65, ld65).
#
#   make                    # build/BOOT.BIN, with build/BOOT.lbl (ld65 -Ln, the tests' labels) and build/BOOT.map
#   make BUILD=<dir>        # the same into <dir>
#   make DEBUG=1 BUILD=<dir>  # (S8) the debugging kernel, K_DEBUG: its console keeps S4's ^R, for the earlier stages'
#                           # tests (hw/future/s8-shell.md); a card's BOOT.BIN is built without it
#
# As in ../../oodos/Makefile, an ld65 warning fails the build. The register map and the boot record's names are
# oo2/'s (backplane.inc and the ROM's bios.inc), copies of oo-2's (oo2/MANIFEST).

BUILD  ?= build
AFLAGS = --cpu 65816 -g -I ../../oo2 -I ../include -I . -D K_DEBUG=$(if $(DEBUG),1,0)
INCS   = kernel.inc ../include/os.inc ../../oo2/backplane.inc ../../oo2/bios.inc
OBJS   = $(BUILD)/sysarea.o $(BUILD)/boot.o $(BUILD)/console.o $(BUILD)/irq.o $(BUILD)/time.o $(BUILD)/mem.o \
         $(BUILD)/proc.o $(BUILD)/oscall.o $(BUILD)/sd.o $(BUILD)/blk.o \
         $(BUILD)/kbd.o $(BUILD)/fs.o $(BUILD)/rtc.o $(BUILD)/run.o

LD65 = @echo ld65 $(1); ld65 $(1) 2>$(2).ld; s=$$?; w=$$(cat $(2).ld); rm -f $(2).ld; \
	[ -z "$$w" ] || echo "$$w" >&2; [ $$s = 0 ] && [ -z "$$w" ]

all: $(BUILD)/BOOT.BIN

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: %.s $(INCS) | $(BUILD)
	ca65 $(AFLAGS) $< -o $@

$(BUILD)/BOOT.BIN: $(OBJS) kernel.cfg
	$(call LD65,-C kernel.cfg $(OBJS) -o $@ -m $(BUILD)/BOOT.map -Ln $(BUILD)/BOOT.lbl,$@)

clean:
	rm -rf $(BUILD)

.PHONY: all clean
