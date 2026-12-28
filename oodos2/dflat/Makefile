# D-Flat on the OO-2 (hw/future/dflat.md): the library, dflat.lib, and its demos, DFDEMO.816 and DFEDIT.816, by oocc (cl65 -t oodos
# -O, the large model), as oodos2/lib's Makefile builds a program. oocc is the pin's (tools/toolchain/oocc.sh builds it
# the first time and says where), unless OOCC names another build; os.lib is built into OUT unless OSLIB names one:
#
#   make OUT=<dir> [OOCC=<oocc's build>] [OSLIB=<os.lib>]   # OUT/dflat.lib, OUT/DFDEMO.816 and DFEDIT.816, their maps
#
# test/oo2's build runs it for test_oo2_dflat.
#
# dflat.lib holds D-Flat's files (this folder, as published but for the port's changes, each marked "the OO-2's
# port") and the port layer (port/). A program links it with os.lib (oodos2/lib), and takes only the modules it uses.
#
# Code: a program's files' CODE segments all go in one bank (oocc's doc/oodos.md, "How much code"), and D-Flat's are
# more than that, so its files are compiled into code segments of their own, CODE2-CODE5 (each a bank the loader
# places), by the groups below; the program's own code, the port's and fileopen.c's stay in CODE. CODE5 is undo.c's,
# the edit box's undo and redo (hw/future/undo.md), arrange.c's, the Window menu's Tile and Cascade, compare.c's,
# its Compare (hw/future/dflat-compare.md), new for OODOS: the banks before it were nearly full; and (OODOS 2.9)
# fontlist.c's, the Display dialog's Font list. softwrap.c, the edit box's soft wrap (oodos#11), has CODE7 (with, from
# OODOS 2.14, the port's oo2vt.c): CODE5 was nearly full too, and CODE6 is oobasic's IDE's.
#
# Warnings: the port's and the demo's fail the build, but pointer-sign's (D-Flat's own menu and dialog macros make
# them). D-Flat's own files, written for 16-bit DOS compilers, make hundreds of pointer-sign warnings and some unused
# ones; those are turned off for them, and so are const-comparison and unreachable-code, after a look at each
# (isDerivedFrom's `!= -1`, a real fault under oocc's unsigned enums, is fixed in system.h; popdown.c's
# SCREENHEIGHT == 25 was constant to 2.11: from 2.12 the screen's size is read at run time).

OOCC   ?= $(shell sh ../../tools/toolchain/oocc.sh)
OUT    ?= build
OSLIB  ?= $(OUT)/os.lib
CL65   := $(OOCC)/bin/cl65
AR65   := $(OOCC)/bin/ar65

CFLAGS  := -t oodos -O -DOODOS2 -I . -I port -I ../include
DFWARN  := -W -pointer-sign,-pointer-types,-unused-var,-unused-param,-unused-set-var,-unused-func,-const-comparison,-unreachable-code
OWNWARN := -W -pointer-sign

# D-Flat's files in the library, by code segment. Not built: direct.c (DOS's directory calls: port/oo2dir.c does its
# work on OODOS), and barchart.c, calendar.c and pictbox.c (the picture box, INCLUDE_PICTUREBOX).
DF_CODE  := fileopen.c
DF_CODE2 := normal.c window.c message.c video.c rect.c applicat.c dfalloc.c lists.c keys.c config.c sysmenu.c \
            menu.c menus.c
DF_CODE3 := textbox.c listbox.c editbox.c editor.c search.c clipbord.c combobox.c
DF_CODE4 := menubar.c popdown.c dialbox.c dialogs.c msgbox.c button.c checkbox.c radio.c spinbutt.c slidebox.c \
            text.c box.c statbar.c watch.c helpbox.c decomp.c log.c
DF_CODE5 := undo.c arrange.c compare.c fontlist.c
DF_CODE7 := softwrap.c
PORT     := port/oo2screen.c port/oo2input.c port/oo2dos.c port/oo2dir.c
PORT7    := port/oo2vt.c
PORTASM  := port/oo2str.s port/oo2cell.s
DEMO     := demo/dfdemo.c demo/dfedit.c

obj = $(OUT)/obj/$(basename $(notdir $(1))).o

# A C file to an object, a warning failing it: $(call cc,SOURCE,OBJECT,MORE FLAGS), one shell command.
cc = $(CL65) $(CFLAGS) $(3) -c -o $(2) $(1) 2> $(2).warn || { cat $(2).warn; exit 1; }; \
     if [ -s $(2).warn ]; then cat $(2).warn; exit 1; fi

HEADERS := $(wildcard *.h) port/oo2port.h port/oo2vt.h

all: $(OUT)/DFDEMO.816 $(OUT)/DFEDIT.816

define dfrule
$(call obj,$(1)): $(1) $(HEADERS)
	@mkdir -p $(OUT)/obj
	@echo "cl65 --code-name $(2) $(1)"
	@$(call cc,$(1),$$@,--code-name $(2) $(DFWARN))
endef
$(foreach f,$(DF_CODE),$(eval $(call dfrule,$(f),CODE)))
$(foreach f,$(DF_CODE2),$(eval $(call dfrule,$(f),CODE2)))
$(foreach f,$(DF_CODE3),$(eval $(call dfrule,$(f),CODE3)))
$(foreach f,$(DF_CODE4),$(eval $(call dfrule,$(f),CODE4)))
$(foreach f,$(DF_CODE5),$(eval $(call dfrule,$(f),CODE5)))
$(foreach f,$(DF_CODE7),$(eval $(call dfrule,$(f),CODE7)))

define ownrule
$(call obj,$(1)): $(1) $(HEADERS) ../include/os.h
	@mkdir -p $(OUT)/obj
	@echo "cl65 $(1)"
	@$(call cc,$(1),$$@,$(OWNWARN))
endef
$(foreach f,$(PORT) $(DEMO),$(eval $(call ownrule,$(f))))

# (OODOS 2.14, oodos issue 159) oo2vt.c, a remote terminal's keys, in CODE7 beside softwrap.c: the programs' own CODE
# (oobasic's IDE's above all) has no room for it.
define own7rule
$(call obj,$(1)): $(1) $(HEADERS) ../include/os.h
	@mkdir -p $(OUT)/obj
	@echo "cl65 --code-name CODE7 $(1)"
	@$(call cc,$(1),$$@,--code-name CODE7 $(OWNWARN))
endef
$(foreach f,$(PORT7),$(eval $(call own7rule,$(f))))

define asmrule
$(call obj,$(1)): $(1)
	@mkdir -p $(OUT)/obj
	@echo "cl65 $(1)"
	@$(CL65) -t oodos -c -o $$@ $(1)
endef
$(foreach f,$(PORTASM),$(eval $(call asmrule,$(f))))

LIBOBJ := $(foreach f,$(DF_CODE) $(DF_CODE2) $(DF_CODE3) $(DF_CODE4) $(DF_CODE5) $(DF_CODE7) $(PORT) $(PORT7) $(PORTASM),$(call obj,$(f)))

$(OUT)/dflat.lib: $(LIBOBJ)
	@rm -f $@
	$(AR65) r $@ $(LIBOBJ)

$(OUT)/os.lib: ../lib/os.c ../lib/oscall.s ../lib/thlock.s ../include/os.h
	$(MAKE) -C ../lib oslib OOCC=$(OOCC) LIBOUT=$(abspath $(OUT))

# A demo, NAME.816 from demo/name.c: $(call link,NAME,demo/name.c)
define link
$(OUT)/$(1).816: $(call obj,$(2)) $(OUT)/dflat.lib $(OSLIB)
	$(CL65) -t oodos -m $(OUT)/$(1).map -o $$@ $(call obj,$(2)) $(OUT)/dflat.lib $(OSLIB)
endef
$(eval $(call link,DFDEMO,demo/dfdemo.c))
$(eval $(call link,DFEDIT,demo/dfedit.c))

.PHONY: all
