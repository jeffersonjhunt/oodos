# oocc.mk: the assembler, linker and librarian OODOS 1.x's programs are built with (oodos issue 279): oocc's own
# ca65, ld65, ar65 and od65, at test/oo2/CMakeLists.txt's OOCC_PIN, as OODOS 2.x's are (oodos2/kernel/Makefile). Every
# 1.x Makefile includes this. OOCC is oocc's build directory, by default what ../tools/toolchain/oocc.sh prints (it
# builds oocc the first time, and caches it per pin); tools/check.sh and make_card.sh's container give it. The
# tools are called by full path, never from PATH, where a system cc65 may have the same names. No stock cc65 is
# needed: its output for these programs was oocc's, byte for byte, when they moved (the pull request of issue 279).
OOCC_MK := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
ifeq ($(OOCC),)
OOCC   := $(shell sh $(OOCC_MK)../tools/toolchain/oocc.sh)
endif
ifeq ($(OOCC),)
$(error no oocc: tools/toolchain/oocc.sh didn't build it (its message is above))
endif
export OOCC
CA65    := $(OOCC)/bin/ca65
LD65BIN := $(OOCC)/bin/ld65
AR65    := $(OOCC)/bin/ar65
# tools/libzp.py reads a module's segment sizes with it
export OD65 := $(OOCC)/bin/od65
# (oocc's own variables would send its tools to another oocc's includes and configurations, as oocc.sh says)
unexport OOCC_HOME OOCC_INC OOCC_ASMINC OOCC_LIB OOCC_OBJ OOCC_CFG
