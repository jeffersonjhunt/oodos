# A program in C by oocc (hw/future/d2-switch.md, stage DS1; DS3 makes it the programs' build): cl65 -t oodos -O,
# with oodos2/lib's wrappers (../os.c, compiled unchanged) and oscall.s, os_call in ca65. Run by
# tools/toolchain/oocc.sh prog816, which gives OOCC (the pin's build) and the rest:
#
#   make OOCC=<oocc's build> SRC="<a.c> ..." NAME=<NAME> OUT=<dir>    # OUT/NAME.816, OUT/NAME.map
#
# cl65 -t oodos compiles in the large model, links oocc's crt0 and oodos.lib by oodos.cfg, and ld65 writes the .816
# itself (o816, format version 1). cl65 is called by full path, and finds oocc's cc65, ca65 and ld65 beside itself:
# they share cc65's names, and the kernel is built by the system's cc65 2.19. A warning in os.c fails the build; a
# program's are printed (the shell's five unused parameters in cmds.c are DS3's to mark, when a warning fails it).

OOCC ?=
SRC  ?=
NAME ?= PROG
OUT  ?= build
CL65 := $(OOCC)/bin/cl65
CFLAGS := -t oodos -O -I ../../include

all: $(OUT)/$(NAME).816

$(OUT)/$(NAME).816: $(SRC) ../os.c oscall.s ../../include/os.h
	@mkdir -p $(OUT)/obj
	$(CL65) $(CFLAGS) -c -o $(OUT)/obj/os.o ../os.c 2> $(OUT)/obj/os.warn || \
	    (cat $(OUT)/obj/os.warn; exit 1)
	@if [ -s $(OUT)/obj/os.warn ]; then cat $(OUT)/obj/os.warn; exit 1; fi
	$(CL65) -t oodos -c -o $(OUT)/obj/oscall.o oscall.s
	@for f in $(SRC); do \
	    b=$$(basename $$f .c); \
	    echo "$(CL65) $(CFLAGS) -c -o $(OUT)/obj/$$b.o $$f"; \
	    $(CL65) $(CFLAGS) -c -o $(OUT)/obj/$$b.o $$f 2> $(OUT)/obj/$$b.warn || { cat $(OUT)/obj/$$b.warn; exit 1; }; \
	    cat $(OUT)/obj/$$b.warn; \
	done
	$(CL65) -t oodos -m $(OUT)/$(NAME).map -o $@ $(patsubst %.c,$(OUT)/obj/%.o,$(notdir $(SRC))) \
	    $(OUT)/obj/os.o $(OUT)/obj/oscall.o

.PHONY: all
