# OODOS 2.x's kernel as BOOT.BIN, for the OO-2's ROM to load and call (stage S2, hw/future/s2-boot.md; S4's system
# call, oscall.s, takes its names from ../include/os.inc, what programs use).
# Needs cc65 (ca65, ld65).
#
#   make                    # build/BOOT.BIN, with build/BOOT.lbl (ld65 -Ln, the tests' labels) and build/BOOT.map
#   make BUILD=<dir>        # the same into <dir>
#
# As in ../../oodos/Makefile, an ld65 warning fails the build. The register map and the boot record's names are
# oo2/'s (backplane.inc and the ROM's bios.inc), copies of oo-2's (oo2/MANIFEST); so is the console's font (S12b:
# video.s's .incbin of oo2/font/vga8x16.bin, CC BY-SA 4.0 as oo2/font/README.md says, so BOOT.BIN carries it).

BUILD  ?= build
AFLAGS = --cpu 65816 -g -I ../../oo2 -I ../include -I . --bin-include-dir ../../oo2
INCS   = kernel.inc ../include/os.inc ../../oo2/backplane.inc ../../oo2/bios.inc
OBJS   = $(BUILD)/sysarea.o $(BUILD)/boot.o $(BUILD)/console.o $(BUILD)/irq.o $(BUILD)/time.o $(BUILD)/mem.o \
         $(BUILD)/proc.o $(BUILD)/oscall.o $(BUILD)/sd.o $(BUILD)/blk.o \
         $(BUILD)/kbd.o $(BUILD)/fs.o $(BUILD)/rtc.o $(BUILD)/run.o \
         $(BUILD)/dev.o $(BUILD)/input.o $(BUILD)/serial.o $(BUILD)/dp.o $(BUILD)/video.o \
         $(BUILD)/sound.o $(BUILD)/fload.o $(BUILD)/memgrp.o $(BUILD)/sched.o

LD65 = @echo ld65 $(1); ld65 $(1) 2>$(2).ld; s=$$?; w=$$(cat $(2).ld); rm -f $(2).ld; \
	[ -z "$$w" ] || echo "$$w" >&2; [ $$s = 0 ] && [ -z "$$w" ]

all: $(BUILD)/BOOT.BIN

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: %.s $(INCS) | $(BUILD)
	ca65 $(AFLAGS) $< -o $@

$(BUILD)/video.o: ../../oo2/font/vga8x16.bin

$(BUILD)/BOOT.BIN: $(OBJS) kernel.cfg
	$(call LD65,-C kernel.cfg $(OBJS) -o $@ -m $(BUILD)/BOOT.map -Ln $(BUILD)/BOOT.lbl,$@)

clean:
	rm -rf $(BUILD)

.PHONY: all clean
