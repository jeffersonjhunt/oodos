# OODOS 2.x's C wrappers, os.lib, and a program in C, by oocc (hw/future/d2-switch.md, stages DS1 and DS3: the
# programs' build from DS3): cl65 -t oodos -O. Run by tools/toolchain/oocc.sh (oslib, prog816), which gives OOCC
# (the pin's build) and the rest:
#
#   make oslib OOCC=<oocc's build> LIBOUT=<dir>                       # LIBOUT/os.lib
#   make OOCC=<oocc's build> SRC="<a.c> ..." [FAR="<b.c> ..."] NAME=<NAME> OUT=<dir> [OSLIB=<os.lib>]
#                                                                     # OUT/NAME.816, OUT/NAME.map
#
# os.lib is os.c (the wrappers, compiled unchanged) and oscall.s (os_call, in ca65), an archive: built once
# (test/oo2's build makes one for all its programs), or into OUT when OSLIB isn't given. cl65 -t oodos compiles in
# the large model, links oocc's crt0 and oodos.lib by oodos.cfg, and ld65 writes the .816 itself (o816, format
# version 1: the Programmer's Guide, chapter 6). FAR's files are compiled with --code-name CODE2, a second code
# segment (oodos.cfg), which the loader places as it places any segment: TWO.816's far half. Nothing else needs one:
# oocc's CODE holds a bank. cl65 is called by full path, and finds
# oocc's cc65, ca65 and ld65 beside itself: they share cc65's names, and the kernel is built by the system's cc65
# 2.19. A compiler warning fails the build, as ld65's do the kernel's.
#
# (DS3) Makefile.vbcc is vbcc's build, kept until DS5 (tools/toolchain/build.sh prog816).

OOCC   ?=
SRC    ?=
FAR    ?=
NAME   ?= PROG
OUT    ?= build
LIBOUT ?= $(OUT)
OSLIB  ?= $(LIBOUT)/os.lib
CL65   := $(OOCC)/bin/cl65
AR65   := $(OOCC)/bin/ar65
CFLAGS := -t oodos -O -I ../include

all: $(OUT)/$(NAME).816

oslib: $(LIBOUT)/os.lib

# A C file to an object, a warning failing it: $(call cc,SOURCE,OBJECT,MORE FLAGS), one shell command.
cc = $(CL65) $(CFLAGS) $(3) -c -o $(2) $(1) 2> $(2).warn || { cat $(2).warn; exit 1; }; \
     if [ -s $(2).warn ]; then cat $(2).warn; exit 1; fi

$(LIBOUT)/os.lib: os.c oscall.s ../include/os.h
	@mkdir -p $(LIBOUT)/oslib
	$(call cc,os.c,$(LIBOUT)/oslib/os.o)
	$(CL65) -t oodos -c -o $(LIBOUT)/oslib/oscall.o oscall.s
	$(AR65) r $@ $(LIBOUT)/oslib/os.o $(LIBOUT)/oslib/oscall.o

$(OUT)/$(NAME).816: $(SRC) $(FAR) $(OSLIB)
	@mkdir -p $(OUT)/obj
	@set -e; for f in $(SRC); do o=$(OUT)/obj/$$(basename $$f .c).o; \
	    echo "cl65 $$f"; $(call cc,$$f,$$o); done
	@set -e; for f in $(FAR); do o=$(OUT)/obj/$$(basename $$f .c).o; \
	    echo "cl65 --code-name CODE2 $$f"; $(call cc,$$f,$$o,--code-name CODE2); done
	$(CL65) -t oodos -m $(OUT)/$(NAME).map -o $@ $(patsubst %.c,$(OUT)/obj/%.o,$(notdir $(SRC) $(FAR))) $(OSLIB)

.PHONY: all oslib
