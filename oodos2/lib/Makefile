# OODOS 2.x's C wrappers, os.lib, and a program in C, by oocc (hw/future/d2-switch.md, stages DS1 and DS3: the
# programs' build from DS3): cl65 -t oodos -O. Run by tools/toolchain/oocc.sh (oslib, prog816), which gives OOCC
# (the pin's build) and the rest:
#
#   make oslib OOCC=<oocc's build> LIBOUT=<dir>                       # LIBOUT/os.lib
#   make OOCC=<oocc's build> SRC="<a.c> ..." [FAR="<b.c> ..."] NAME=<NAME> OUT=<dir> [OSLIB=<os.lib>] [STACK=<n>]
#                                                                     # (a .s among them: ca65's, by cl65 too)
#                                                                     # OUT/NAME.816, OUT/NAME.map
#
# os.lib is os.c (the wrappers, a function an object), oscall.s (os_call, in ca65) and (2.17) thlock.s (the threads'
# locks, in ca65), an archive: built once (test/oo2's build makes one for all its programs), or into OUT when OSLIB isn't given. cl65 -t oodos compiles in
# the large model, links oocc's crt0 and oodos.lib by oodos.cfg, and ld65 writes the .816 itself (o816, format
# version 1: the Programmer's Guide, chapter 6). FAR's files are compiled with --code-name CODE2, a second code
# segment (oodos.cfg), which the loader places as it places any segment: TWO.816's far half. Nothing else needs one:
# oocc's CODE holds a bank. STACK, if given, is the header's stack in bytes (cl65 --stack-size; oocc's default, 4096,
# without it): a program whose deepest use is measured asks for less, so more programs fit bank 0's pool (the shell,
# hw/future/sched.md, section 8). cl65 is called by full path, and finds
# oocc's cc65, ca65 and ld65 beside itself: they share cc65's names, which a system cc65 may have on PATH. A compiler
# warning fails the build, as ld65's do the kernel's.

OOCC   ?=
SRC    ?=
FAR    ?=
STACK  ?=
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

# os.c is cut into a file a function (split.awk) and each compiled alone, so that a program links only the wrappers
# it calls (OODOS 2.8: hw/future/shell-programs.md, section 4; os.h is the source API, not how the library is built).
# An os.lib of before, with os.c whole as its member os.o, has that member taken out (ar65 d) before the rest replace
# theirs: the functions only grow, so the files a function keep their names.
$(LIBOUT)/os.lib: os.c oscall.s thlock.s split.awk ../include/os.h
	@mkdir -p $(LIBOUT)/oslib/c
	awk -v out=$(LIBOUT)/oslib/c -f split.awk os.c
	@set -e; for f in $(LIBOUT)/oslib/c/*.c; do o=$${f%.c}.o; $(call cc,$$f,$$o); done
	$(CL65) -t oodos -c -o $(LIBOUT)/oslib/oscall.o oscall.s
	$(CL65) -t oodos -c -o $(LIBOUT)/oslib/thlock.o thlock.s
	@if [ -f $@ ] && $(AR65) t $@ | grep -qx os.o; then $(AR65) d $@ os.o; fi
	$(AR65) r $@ $(LIBOUT)/oslib/c/*.o $(LIBOUT)/oslib/oscall.o $(LIBOUT)/oslib/thlock.o

# (STACK in a file of its own, rewritten only when it changes: a new stack relinks the program)
$(OUT)/stack.txt: FORCE
	@mkdir -p $(OUT); echo '$(STACK)' | cmp -s - $@ || echo '$(STACK)' > $@

$(OUT)/$(NAME).816: $(SRC) $(FAR) $(OSLIB) $(OUT)/stack.txt
	@mkdir -p $(OUT)/obj
	@set -e; for f in $(SRC); do o=$$(basename $$f); o=$(OUT)/obj/$${o%.*}.o; \
	    echo "cl65 $$f"; $(call cc,$$f,$$o); done
	@set -e; for f in $(FAR); do o=$$(basename $$f); o=$(OUT)/obj/$${o%.*}.o; \
	    echo "cl65 --code-name CODE2 $$f"; $(call cc,$$f,$$o,--code-name CODE2); done
	$(CL65) -t oodos $(if $(STACK),--stack-size $(STACK)) -m $(OUT)/$(NAME).map -o $@ $(addprefix $(OUT)/obj/,$(addsuffix .o,$(basename $(notdir $(SRC) $(FAR))))) $(OSLIB)

.PHONY: all oslib FORCE
FORCE:
