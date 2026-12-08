# OODOS 2.x's tests on the emulator (hw/future/oodos2.md, D11 and S0): built against ooe-6502's test API, taken
# as its CMake package from an ooe-6502 build tree (nothing of ooe-6502 is copied here):
#
#   cmake -S test/oo2 -B build/oo2 -Dooe-6502_DIR=<an ooe-6502 build>     (or CMAKE_PREFIX_PATH=<it>)
#   cmake --build build/oo2 && ctest --test-dir build/oo2
#
# The build is any of ooe-6502's with its tests on (EMU_BUILD_TESTS, the default), the target emu_test_api built;
# README.md, "The OO-2's tests", says how to make one. The kit the tests boot is that build's source tree's
# oo2/0.11, or OO2_KIT if given. tools/check.sh runs it all when OOE_6502_BUILD names such a build.
#
# S2's test (test_oo2_boot) and S3's (test_oo2_irq) boot OODOS's kernel from a card: the build makes oodos2/kernel's
# BOOT.BIN (make, with ca65 and ld65) and the card holding it alone (tools/mkcard.py, with Python 3), into this build
# tree: with no OOFS.BIN and no SYSTEM.OOF, the kernel comes to its console. S3's allocator test (test_oo2_mem) runs
# BOOT.BIN's own allocator in the package's 65816 core, with no machine.
#
# The tests of the stages that run programs, S4's (test_oo2_call), S5's (test_oo2_blk), S6's (test_oo2_fs), S7's
# (test_oo2_run), the key queue's (test_oo2_kbd) and the clock's (test_oo2_rtc), boot one card (progcard.img, made
# by tools/mksyscard.py) and type each program's name at the shell, which runs it from SYSTEM:/System/Commands: the
# .816 programs in progs/, in ca65 (made .816s by tools/mk816.py from ld65's links) and in C (DS3: by oocc,
# tools/toolchain/oocc.sh prog816, below; with OODOS_CC=vbcc by vbcc in the toolchain's image, tools/toolchain/build.sh
# prog816, which needs Docker and the image oodos-s1-vbcc:dev, `build.sh images`). Beside SYSTEM.OOF the card holds DISK.IMG (S5's, for a unit to mount), S6's OOFS volumes and S7's
# APPS.IMG. (Build 9: until then those tests booted a debugging kernel, `make DEBUG=1`, whose console's ^R started
# an OO2P image the test had written at $020000. hw/future/s8-shell.md, P2.)
#
# S8's (test_oo2_shell) boots its own cards, also from tools/mksyscard.py: the shell (oodos2/shell, in C as the
# programs are) on SYSTEM.OOF, with a Startup, and the card `make -C oodos2 card` makes.
#
# Each file is made by one custom command, in one custom target; a target that uses another's files depends on that
# target, so a parallel build makes each once.
#
# S6 takes oofs (liboofs, mkfs.oofs, fsck.oofs and its golden images) from its git repository at OOFS_PIN, by
# `git archive` into this build tree (OOFS_REPO, or the environment's OOFS_REPO, default ~/workspace/oofs): read,
# never changed, and nothing of it committed here.

cmake_minimum_required(VERSION 3.18)
project(oodos_oo2_tests LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The test API's version these tests are written against. ooe-6502 reports it and never checks it, and its versions
# only add (test_api.h), so a build at this version or later is taken; an earlier one is refused here.
set(OODOS_TEST_API_PIN 0.12.0)

find_package(ooe-6502 REQUIRED COMPONENTS test_api)
if(NOT OOE_TEST_API_VERSION OR OOE_TEST_API_VERSION VERSION_LESS OODOS_TEST_API_PIN)
    message(FATAL_ERROR "ooe-6502's test API at ${ooe-6502_DIR} is '${OOE_TEST_API_VERSION}'; "
                        "OODOS's tests want ${OODOS_TEST_API_PIN} or later")
endif()
message(STATUS "ooe-6502's test API ${OOE_TEST_API_VERSION} (pinned ${OODOS_TEST_API_PIN}), from ${ooe-6502_DIR}")

# The kit: oo2/0.11 (BIOS 0.11 and the USB card at $B2 with firmware 1.1, its Caps Lock in LOCKS; 0.9's IRQ handlers, 0.8's OS boot) in the source
# tree the ooe-6502 build was made from (its cache says where).
if(NOT OO2_KIT)
    load_cache("${ooe-6502_DIR}" READ_WITH_PREFIX OOE_ CMAKE_HOME_DIRECTORY)
    set(OO2_KIT "${OOE_CMAKE_HOME_DIRECTORY}/oo2/0.11")
endif()
set(OO2_KIT "${OO2_KIT}" CACHE PATH "the OO-2 kit the tests boot (ooe-6502's oo2/0.11)")
if(NOT EXISTS "${OO2_KIT}/MANIFEST")
    message(FATAL_ERROR "no OO-2 kit at ${OO2_KIT} (set OO2_KIT)")
endif()
message(STATUS "the OO-2 kit: ${OO2_KIT}")

enable_testing()

add_executable(test_oo2_monitor test_oo2_monitor.cpp)
target_link_libraries(test_oo2_monitor PRIVATE ooe::test_api)
target_compile_options(test_oo2_monitor PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_monitor PRIVATE OODOS_OO2_KIT="${OO2_KIT}")
add_test(NAME oo2_monitor COMMAND test_oo2_monitor)

# S2: the kernel's BOOT.BIN, its labels, and the card that holds it alone.
find_program(OODOS_MAKE make REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(OODOS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(KERNEL_DIR "${OODOS_ROOT}/oodos2/kernel")
set(KERNEL_BUILD "${CMAKE_CURRENT_BINARY_DIR}/kernel")
file(GLOB KERNEL_SOURCES CONFIGURE_DEPENDS "${KERNEL_DIR}/*.s" "${KERNEL_DIR}/*.inc" "${KERNEL_DIR}/*.cfg"
     "${OODOS_ROOT}/oodos2/include/os.inc")
add_custom_command(
    OUTPUT "${KERNEL_BUILD}/BOOT.BIN" "${KERNEL_BUILD}/BOOT.lbl"
    COMMAND "${OODOS_MAKE}" -s -C "${KERNEL_DIR}" "BUILD=${KERNEL_BUILD}"
    DEPENDS ${KERNEL_SOURCES} "${KERNEL_DIR}/Makefile" "${OODOS_ROOT}/oo2/backplane.inc" "${OODOS_ROOT}/oo2/bios.inc"
            "${OODOS_ROOT}/oo2/font/vga8x16.bin"
    COMMENT "BOOT.BIN, OODOS 2.x's kernel")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/card.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/card.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "the kernel's card: BOOT.BIN alone in a FAT16 root")
add_custom_target(oo2_card ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/card.img" "${KERNEL_BUILD}/BOOT.lbl")

add_executable(test_oo2_boot test_oo2_boot.cpp)
add_dependencies(test_oo2_boot oo2_card)
target_link_libraries(test_oo2_boot PRIVATE ooe::test_api)
target_compile_options(test_oo2_boot PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_boot PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img"
                           OODOS_BOOT_BIN="${KERNEL_BUILD}/BOOT.BIN" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl")
add_test(NAME oo2_boot COMMAND test_oo2_boot)

# S3: interrupts and time on the emulator, booted as S2's test is; and the allocator on the host.
add_executable(test_oo2_irq test_oo2_irq.cpp)
add_dependencies(test_oo2_irq oo2_card)
target_link_libraries(test_oo2_irq PRIVATE ooe::test_api)
target_compile_options(test_oo2_irq PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_irq PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl")
add_test(NAME oo2_irq COMMAND test_oo2_irq)

add_executable(test_oo2_mem test_oo2_mem.cpp)
add_dependencies(test_oo2_mem oo2_card)
target_link_libraries(test_oo2_mem PRIVATE ooe::test_api)
target_compile_options(test_oo2_mem PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_mem PRIVATE OODOS_BOOT_BIN="${KERNEL_BUILD}/BOOT.BIN"
                           OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl")
add_test(NAME oo2_mem COMMAND test_oo2_mem)

# The tools: ca65 and ld65 for the programs in assembly, Docker for cpmtools' image (and vbcc's, when OODOS_CC chooses
# it), and mk816.py.
find_program(OODOS_CA65 ca65 REQUIRED)
find_program(OODOS_LD65 ld65 REQUIRED)
find_program(OODOS_DOCKER docker REQUIRED)
set(PROGS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/progs")
set(PROGS_BUILD "${CMAKE_CURRENT_BINARY_DIR}/progs")
set(MK816 "${OODOS_ROOT}/tools/mk816.py")
file(GLOB OSLIB_SOURCES CONFIGURE_DEPENDS "${OODOS_ROOT}/oodos2/lib/*" "${OODOS_ROOT}/oodos2/include/os.h")

# S6: OOFS mounted. oofs at its pin, from its repository into the build tree. The pin is oofs's tag `format-1`, OOFS
# format version 1, frozen for OODOS 2.0 (the owner, 2026-12-05): its merge commit, by hash, since oodos2/Makefile
# reads the line below as lowercase hex.
set(OOFS_PIN 2e75c899a7bf3286ce98f1e1522f13afcbc2f5c5)
# (DS1, hw/future/d2-switch.md) oocc, the C compiler OODOS 2.x's C moves to, at a commit on oocc's main, by hash
# (oodos2/Makefile and tools/toolchain/oocc.sh read the line below as lowercase hex). It is built from that commit's
# source on each machine and cached per pin (oocc.sh); it moves only on a branch of its own (d2-switch.md, section 4).
set(OOCC_PIN 225b0ca420504d938b4593a0f8f16d813a09bfae)
if(NOT OOFS_REPO)
    if(DEFINED ENV{OOFS_REPO})
        set(OOFS_REPO "$ENV{OOFS_REPO}")
    else()
        set(OOFS_REPO "$ENV{HOME}/workspace/oofs")
    endif()
endif()
set(OOFS_REPO "${OOFS_REPO}" CACHE PATH "oofs's git repository (S6's tests take liboofs from it at OOFS_PIN)")
set(OOFS_SRC "${CMAKE_CURRENT_BINARY_DIR}/oofs-${OOFS_PIN}")
if(NOT EXISTS "${OOFS_SRC}/include/oofs.h")
    find_program(OODOS_GIT git REQUIRED)
    file(MAKE_DIRECTORY "${OOFS_SRC}")
    execute_process(COMMAND "${OODOS_GIT}" -c safe.directory=* -C "${OOFS_REPO}" archive --format=tar "${OOFS_PIN}"
                    COMMAND tar xf - -C "${OOFS_SRC}"
                    RESULTS_VARIABLE OOFS_GOT)
    if(NOT EXISTS "${OOFS_SRC}/include/oofs.h")
        file(REMOVE_RECURSE "${OOFS_SRC}")
        message(FATAL_ERROR "no oofs ${OOFS_PIN} from ${OOFS_REPO} (${OOFS_GOT}): set OOFS_REPO")
    endif()
endif()
message(STATUS "oofs ${OOFS_PIN}, from ${OOFS_REPO}")

# The host's liboofs and its block devices, and the two tools the tests use.
file(GLOB OOFS_LIB_SOURCES "${OOFS_SRC}/lib/*.c" "${OOFS_SRC}/host/*.c")
add_library(oofs_host STATIC ${OOFS_LIB_SOURCES})
target_include_directories(oofs_host PUBLIC "${OOFS_SRC}/include" "${OOFS_SRC}/host" PRIVATE "${OOFS_SRC}/lib")
set_target_properties(oofs_host PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
foreach(tool mkfs fsck)
    add_executable(${tool}.oofs "${OOFS_SRC}/cmd/${tool}.c")
    target_include_directories(${tool}.oofs PRIVATE "${OOFS_SRC}/cmd" "${OOFS_SRC}/lib")
    target_compile_definitions(${tool}.oofs PRIVATE _DEFAULT_SOURCE)
    target_link_libraries(${tool}.oofs PRIVATE oofs_host)
    set_target_properties(${tool}.oofs PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
endforeach()

# The file group on the host: oodos2/fs's fs.c over the host's liboofs, the block units in memory (host/), and
# fstest.c's script runner.
set(FS_DIR "${OODOS_ROOT}/oodos2/fs")
add_library(oo2_fs_host STATIC "${FS_DIR}/fs.c" "${FS_DIR}/cpm.c" host/host_kio.c host/host_os.c "${PROGS_DIR}/fstest.c")
target_include_directories(oo2_fs_host PUBLIC host PRIVATE "${OODOS_ROOT}/oodos2/include" "${FS_DIR}")
target_compile_definitions(oo2_fs_host PRIVATE FST_HOST _DEFAULT_SOURCE)
# (DS1) Its warnings are errors: the 65C816's code in fs.c and ld.c (crosses(), the layout checks) is guarded by
# the compilers' own names (__VBCC__, __OOCC_LARGE__), and a guard that let it into the host build would cast a
# host pointer to 32 bits, a warning, which the host's runs alone wouldn't notice (d2-switch.md, DS1's must-fail).
target_compile_options(oo2_fs_host PRIVATE -Wall -Wextra -Werror)
target_link_libraries(oo2_fs_host PUBLIC oofs_host)
set_target_properties(oo2_fs_host PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)

add_executable(oofs.tool "${OOFS_SRC}/cmd/oofs.c" "${OOFS_SRC}/cmd/vol.c" "${OOFS_SRC}/cmd/osg.c"
               "${OOFS_SRC}/cmd/bundle.c" "${OOFS_SRC}/fuse/fmap.c")
target_include_directories(oofs.tool PRIVATE "${OOFS_SRC}/cmd" "${OOFS_SRC}/lib" "${OOFS_SRC}/fuse")
target_compile_definitions(oofs.tool PRIVATE _DEFAULT_SOURCE)
target_link_libraries(oofs.tool PRIVATE oofs_host)
set_target_properties(oofs.tool PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON OUTPUT_NAME oofs)

# vbcc's OOFS.BIN, in Docker (build.sh oofs: liboofs patched as S1's trial is, in a copy; oodos2/fs/Makefile.vbcc),
# made only when OODOS_CC is vbcc (DS2, below): kept beside oocc's until DS5 (hw/future/d2-switch.md, section 6).
set(OOFSBIN_BUILD "${CMAKE_CURRENT_BINARY_DIR}/oofsbin")
file(GLOB FS_SOURCES LIST_DIRECTORIES false CONFIGURE_DEPENDS "${FS_DIR}/*")
add_custom_command(
    OUTPUT "${OOFSBIN_BUILD}/OOFS.BIN" "${OOFSBIN_BUILD}/OOFS.sym" "${OOFSBIN_BUILD}/OOFS.map"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" oofs "${OOFS_SRC}" "${OOFSBIN_BUILD}"
    DEPENDS ${FS_SOURCES} ${OSLIB_SOURCES} "${OODOS_ROOT}/oodos2/include/os.h"
            "${OODOS_ROOT}/tools/toolchain/build.sh" "${OODOS_ROOT}/test/s1/oofs-vbcc.patch"
            "${OODOS_ROOT}/test/s1/oofs-int16.patch"
    COMMENT "OOFS.BIN, liboofs and the file group (vbcc -O0, in Docker)")

# (DS1, hw/future/d2-switch.md) oocc at OOCC_PIN, built natively from its source and cached per pin by
# tools/toolchain/oocc.sh (OOCC_REPO, or the environment's, default ~/workspace/oocc: read by git archive, never
# changed), and called by full path only, never on PATH: its tools share cc65's names, and the kernel and the ca65
# programs here are the system's cc65's. OOFS.BIN by oocc's large model at -O, linked in every build (oo2_oocc);
# (DS2) oocc's OOFS.BIN is the one the cards carry; (DS3) the shell and the C test programs are oocc's too.
#
# (DS2, DS3) OODOS_CC chooses the compiler of OODOS's own C on the cards: OOFS.BIN, the shell and the C test programs,
# oocc (the default) or vbcc, whose build is kept until DS5 and run through the whole suite at DS2's, DS3's and DS4's
# merges (d2-switch.md, section 6). test_oo2_fs reads either link's symbols: ld65's labels or vlink's (fs_rig.h).
set(OODOS_CC oocc CACHE STRING "the C compiler of OOFS.BIN, the shell and the C programs: oocc or vbcc (d2-switch.md)")
set_property(CACHE OODOS_CC PROPERTY STRINGS vbcc oocc)
if(NOT OODOS_CC MATCHES "^(vbcc|oocc)$")
    message(FATAL_ERROR "OODOS_CC is '${OODOS_CC}': vbcc or oocc")
endif()
set(OOCC_BUILD "${CMAKE_CURRENT_BINARY_DIR}/oocc")
file(CONFIGURE OUTPUT "${OOCC_BUILD}/pin.txt" CONTENT "${OOCC_PIN}\n") # (touched only when the pin moves)
set(OOCC_SH "${OODOS_ROOT}/tools/toolchain/oocc.sh")
if(DEFINED OOCC_REPO)
    set(OOCC_ENV_VARS "OOCC_REPO=${OOCC_REPO}")
    set(OOCC_ENV ${CMAKE_COMMAND} -E env ${OOCC_ENV_VARS})
else()
    set(OOCC_ENV_VARS)
    set(OOCC_ENV)
endif()
add_custom_command(
    OUTPUT "${OOCC_BUILD}/oofsbin/OOFS.BIN" "${OOCC_BUILD}/oofsbin/OOFS.lbl" "${OOCC_BUILD}/oofsbin/OOFS.map"
    COMMAND ${OOCC_ENV} sh "${OOCC_SH}" oofs "${OOFS_SRC}" "${OOCC_BUILD}/oofsbin"
    DEPENDS ${FS_SOURCES} "${OODOS_ROOT}/oodos2/include/os.h" "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
    COMMENT "OOFS.BIN by oocc (large model, -O)"
    VERBATIM)
set(SHELL_DIR "${OODOS_ROOT}/oodos2/shell")
file(GLOB SHELL_SOURCES CONFIGURE_DEPENDS "${SHELL_DIR}/*")
add_custom_target(oo2_oocc ALL DEPENDS "${OOCC_BUILD}/oofsbin/OOFS.BIN")
# (DS2) The OOFS.BIN the cards carry, and its link's symbols (test_oo2_fs): OODOS_CC's; vbcc's made only for it.
# (oocc's is oo2_oocc's file, so oo2_oofsbin waits for that target rather than run its command a second time.)
if(OODOS_CC STREQUAL "oocc")
    set(CARD_OOFSBIN "${OOCC_BUILD}/oofsbin/OOFS.BIN")
    set(CARD_OOFSSYM "${OOCC_BUILD}/oofsbin/OOFS.lbl")
    add_custom_target(oo2_oofsbin ALL)
    add_dependencies(oo2_oofsbin oo2_oocc)
else()
    set(CARD_OOFSBIN "${OOFSBIN_BUILD}/OOFS.BIN")
    set(CARD_OOFSSYM "${OOFSBIN_BUILD}/OOFS.sym")
    add_custom_target(oo2_oofsbin ALL DEPENDS "${CARD_OOFSBIN}")
endif()
message(STATUS "oocc ${OOCC_PIN} (tools/toolchain/oocc.sh); OOFS.BIN, the shell and the C programs by ${OODOS_CC}")

# ---- the programs: each a .816 ----------------------------------------------------------------------------------
# oo2_asm816(NAME SOURCE [BUF]): progs/SOURCE by ca65, made NAME.816 by mk816.py from ld65's links by prog1.cfg: one
# segment, code, constants, data and BSS in a bank (the data bank the program's own), and with BUF a second, a bank
# of zeroes in no file. (S7's ASM.816 is linked by prog816.cfg instead, below.)
function(oo2_asm816 name source)
    cmake_parse_arguments(A "BUF" "" "" ${ARGN})
    set(work "${PROGS_BUILD}/${name}")
    set(segs --seg prog=code,bss=__BSS_SIZE__,align=bank)
    set(bufbase 16711680) # (no BUF: any base for prog1.cfg's M_BUF, which holds nothing)
    if(A_BUF)
        list(APPEND segs --seg buf=bss,bss=65536,align=bank)
        set(bufbase "{buf}")
    endif()
    add_custom_command(
        OUTPUT "${PROGS_BUILD}/${name}.816"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${work}"
        COMMAND "${OODOS_CA65}" --cpu 65816 -g -I "${OODOS_ROOT}/oodos2/include" -I "${PROGS_DIR}"
                "${PROGS_DIR}/${source}" -o "${work}/${name}.o"
        COMMAND "${Python3_EXECUTABLE}" -I "${MK816}" -o "${PROGS_BUILD}/${name}.816" ${segs} --entry start --dbr prog
                --link "${OODOS_LD65} -C ${PROGS_DIR}/prog1.cfg -D B_prog={prog} -D B_buf=${bufbase} ${work}/${name}.o -o {dir}/p -Ln {dir}/p.lbl"
                --file "{dir}/p.{seg}" --syms "{dir}/p.lbl"
        DEPENDS "${PROGS_DIR}/${source}" "${PROGS_DIR}/prog1.cfg" "${PROGS_DIR}/say_at.inc"
                "${OODOS_ROOT}/oodos2/include/os.inc" "${MK816}"
        COMMENT "${name}.816, a test program in ca65 (ld65's links, by mk816.py)"
        VERBATIM)
endfunction()
# oo2_c816(NAME SOURCE... [-far FAR...] [-databank]): a .816 in C, by OODOS_CC: (DS3) oocc's cl65 -t oodos -O
# (oocc.sh prog816, with os.lib built once, below: -far's files in a second code segment, -databank ignored), or
# vbcc's (build.sh prog816, in Docker: -far's code on a bank of its own, -databank the data on a bank's start).
if(OODOS_CC STREQUAL "oocc")
    add_custom_command(
        OUTPUT "${OOCC_BUILD}/oslib/os.lib"
        COMMAND ${OOCC_ENV} sh "${OOCC_SH}" oslib "${OOCC_BUILD}/oslib"
        DEPENDS ${OSLIB_SOURCES} "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
        COMMENT "os.lib, OODOS 2.x's C wrappers, by oocc"
        VERBATIM)
    add_custom_target(oo2_oslib DEPENDS "${OOCC_BUILD}/oslib/os.lib")
endif()
function(oo2_c816 name)
    set(deps)
    foreach(f ${ARGN})
        if(NOT f MATCHES "^-")
            list(APPEND deps "${f}")
        endif()
    endforeach()
    if(OODOS_CC STREQUAL "oocc")
        add_custom_command(
            OUTPUT "${PROGS_BUILD}/${name}.816"
            COMMAND ${CMAKE_COMMAND} -E env "OSLIB=${OOCC_BUILD}/oslib/os.lib" ${OOCC_ENV_VARS}
                    sh "${OOCC_SH}" prog816 "${PROGS_BUILD}/${name}" ${name} ${ARGN}
            COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/${name}/${name}.816" "${PROGS_BUILD}/${name}.816"
            DEPENDS ${deps} "${OOCC_BUILD}/oslib/os.lib" "${OODOS_ROOT}/oodos2/lib/Makefile" "${OOCC_SH}"
                    "${OOCC_BUILD}/pin.txt"
            COMMENT "${name}.816, in C (oocc's cl65 -t oodos -O)"
            VERBATIM)
    else()
        add_custom_command(
            OUTPUT "${PROGS_BUILD}/${name}.816"
            COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" prog816 "${PROGS_BUILD}/${name}" ${name} ${ARGN}
            COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/${name}/${name}.816" "${PROGS_BUILD}/${name}.816"
            DEPENDS ${deps} ${OSLIB_SOURCES} "${MK816}" "${OODOS_ROOT}/tools/toolchain/build.sh"
            COMMENT "${name}.816, in C (vbcc -O0 and vlink's links, by mk816.py, in Docker)"
            VERBATIM)
    endif()
endfunction()

# S4's: the system call and the console, in ca65 and in C. S5's: the block calls. The key queue's (S4's P9,
# hw/future/s-usbkbd.md): keys read by CON_STATUS and CON_IN, each said in hex. The clock's (hw/future/s-rtc.md):
# OS_TIME_GET and OS_TIME_SET. S6's: fstest.c's scripts, also run on the host. S7's: ASM.816 (ca65 and ld65, two code
# segments and data on a bank of its own), TWO.816 (in C, two code segments: DS3, its data where the loader puts it),
# and LAUNCH.816, which runs them by
# PROC_RUN from a script the test writes. S8's: the shell. S12a's: DEVT, the device groups' calls by a script on its
# command line (hw/future/s12a-devices.md). S12b's: VIDT.816, the video group from C. S12c's: SNDT.816, the sound
# group from C. S12f's: MEMT.816, the memory group from C.
oo2_asm816(HELLO hello.s)
oo2_asm816(KEYS keys.s)
oo2_asm816(CLK clk.s)
oo2_asm816(BLKT blkt.s BUF)
oo2_c816(CTEST "${PROGS_DIR}/ctest.c")
oo2_c816(FSTEST "${PROGS_DIR}/fstest.c")
oo2_c816(LAUNCH "${PROGS_DIR}/launch.c")
oo2_c816(VIDT "${PROGS_DIR}/vidt.c")
oo2_c816(SNDT "${PROGS_DIR}/sndt.c")
oo2_c816(TWO "${PROGS_DIR}/two.c" -far "${PROGS_DIR}/two_far.c" -databank)
oo2_c816(DEVT "${PROGS_DIR}/devt.c")
oo2_c816(MEMT "${PROGS_DIR}/memt.c")
# (P3, hw/future/sched.md's tests) SPIN.816 (BRA * for ever), LETTER.816 (a letter printed with a busy loop between)
# and STRESS.816 (the kernel-lock stress's first form), which test_oo2_sched's launcher starts beside each other.
oo2_asm816(SPIN spin.s)
oo2_c816(LETTER "${PROGS_DIR}/letter.c")
oo2_c816(STRESS "${PROGS_DIR}/stress.c")
# (P6b, hw/future/p6.md, section 8) LINES.816 (long lines, whole, beside each other; without end, the background
# printer) and ECHO.816 (keys echoed), test_oo2_wait's.
oo2_c816(LINES "${PROGS_DIR}/lines.c")
oo2_c816(ECHO "${PROGS_DIR}/echo.c")
# (P6c) CARDW.816: the video and sound cards' calls by a script (their locks, replies and loads asleep, the bell during
# a load), test_oo2_wait's.
oo2_c816(CARDW "${PROGS_DIR}/cardw.c")
# (P8) STDT.816: the standard streams, test_oo2_redir's.
oo2_c816(STDT "${PROGS_DIR}/stdt.c")
# (P5) COPYT.816: files read, copied and checked, timed, and the file stress (test_oo2_io).
oo2_c816(COPYT "${PROGS_DIR}/copyt.c")
# The shell: vbcc's needs its second code segment (-far); oocc's code is one segment, which holds a bank (DS3).
if(OODOS_CC STREQUAL "oocc")
    oo2_c816(SHELL "${SHELL_DIR}/shell.h" "${SHELL_DIR}/shell.c" "${SHELL_DIR}/cmds.c" "${SHELL_DIR}/tab.c")
else()
    oo2_c816(SHELL "${SHELL_DIR}/shell.h" "${SHELL_DIR}/shell.c" -far "${SHELL_DIR}/cmds.c" "${SHELL_DIR}/tab.c")
endif()
add_custom_command(
    OUTPUT "${PROGS_BUILD}/ASM.816"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}/asm816"
    COMMAND "${OODOS_CA65}" --cpu 65816 -g -I "${OODOS_ROOT}/oodos2/include" "${PROGS_DIR}/asm816.s"
            -o "${PROGS_BUILD}/asm816/asm816.o"
    COMMAND "${Python3_EXECUTABLE}" -I "${MK816}" -o "${PROGS_BUILD}/ASM.816"
            --seg code=code --seg code2=code,align=bank --seg rodata=rodata --seg data=data,align=bank,bss=__BSS_SIZE__
            --entry start --dbr data
            --link "${OODOS_LD65} -C ${PROGS_DIR}/prog816.cfg -D B_code={code} -D B_code2={code2} -D B_rodata={rodata} -D B_data={data} ${PROGS_BUILD}/asm816/asm816.o -o {dir}/p -Ln {dir}/p.lbl"
            --file "{dir}/p.{seg}" --syms "{dir}/p.lbl"
    DEPENDS "${PROGS_DIR}/asm816.s" "${PROGS_DIR}/prog816.cfg" "${OODOS_ROOT}/oodos2/include/os.inc" "${MK816}"
    COMMENT "ASM.816, S7's program in ca65 (ld65's links, by mk816.py)"
    VERBATIM)
set(PROGS HELLO KEYS CLK BLKT CTEST FSTEST LAUNCH TWO SHELL ASM DEVT VIDT SNDT MEMT SPIN LETTER STRESS COPYT LINES
          ECHO CARDW STDT)
list(TRANSFORM PROGS PREPEND "${PROGS_BUILD}/")
list(TRANSFORM PROGS APPEND ".816")
add_custom_target(oo2_progs ALL DEPENDS ${PROGS})
if(OODOS_CC STREQUAL "oocc")
    add_dependencies(oo2_progs oo2_oslib)    # (os.lib made once, before the programs that link it)
endif()

# ---- the volumes and images the cards carry ------------------------------------------------------------------------
# S5's DISK.IMG, 256 KB of a pattern, for a unit to mount. S6's volumes: oofs's three golden images of format version 1
# (1 MB each, read only), its empty one of version 0 (V0.IMG, which OODOS 2.0 refuses: E_BADFS), a work volume and a
# small one to fill, made by mkfs.oofs at a fixed time, so the same bytes each build.
# S7's APPS.IMG: ASM.816 and TWO.816 put on an OOFS volume by oofs's own command (oofs cp), with the bad ones
# progs/mkapps.py makes.
set(FS_IMAGES "${CMAKE_CURRENT_BINARY_DIR}/fsimg")
add_custom_command(
    OUTPUT "${FS_IMAGES}/DISK.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FS_IMAGES}"
    COMMAND "${Python3_EXECUTABLE}" -I -c
            "import sys; open(sys.argv[1], 'wb').write(bytes((s * 131 + i * 7 + (i >> 8)) & 255 for s in range(512) for i in range(512)))"
            "${FS_IMAGES}/DISK.IMG"
    COMMENT "S5's DISK.IMG"
    VERBATIM)
add_custom_command(
    OUTPUT "${FS_IMAGES}/CAT.IMG" "${FS_IMAGES}/FILES.IMG" "${FS_IMAGES}/EMPTY.IMG" "${FS_IMAGES}/V0.IMG"
           "${FS_IMAGES}/WORK.IMG" "${FS_IMAGES}/SMALL.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FS_IMAGES}"
    COMMAND "${Python3_EXECUTABLE}" -I -c
            "import gzip, sys; [open(o, 'wb').write(gzip.open(i).read()) for i, o in zip(sys.argv[1::2], sys.argv[2::2])]"
            "${OOFS_SRC}/tests/golden/v1-cat-1m.oofs.gz" "${FS_IMAGES}/CAT.IMG"
            "${OOFS_SRC}/tests/golden/v1-files-1m.oofs.gz" "${FS_IMAGES}/FILES.IMG"
            "${OOFS_SRC}/tests/golden/v1-1m.oofs.gz" "${FS_IMAGES}/EMPTY.IMG"
            "${OOFS_SRC}/tests/golden/v0-1m.oofs.gz" "${FS_IMAGES}/V0.IMG"
    COMMAND ${CMAKE_COMMAND} -E rm -f "${FS_IMAGES}/WORK.IMG" "${FS_IMAGES}/SMALL.IMG"
    COMMAND $<TARGET_FILE:mkfs.oofs> -q -s 512K -b 1024 -n 2048 -L Work -T 2026-12-04T12:00:00 "${FS_IMAGES}/WORK.IMG"
    COMMAND $<TARGET_FILE:mkfs.oofs> -q -s 64K -b 512 -n 2048 -l 0 -L Small -T 2026-12-04T12:00:00
            "${FS_IMAGES}/SMALL.IMG"
    DEPENDS mkfs.oofs
    COMMENT "S6's volumes: oofs's golden images, WORK and SMALL"
    VERBATIM)
add_custom_command(
    OUTPUT "${FS_IMAGES}/APPS.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FS_IMAGES}"
    COMMAND "${Python3_EXECUTABLE}" -I "${PROGS_DIR}/mkapps.py" $<TARGET_FILE:mkfs.oofs> $<TARGET_FILE:oofs.tool>
            "${OODOS_ROOT}/tools" "${FS_IMAGES}/APPS.IMG" "${PROGS_BUILD}/TWO.816" "${PROGS_BUILD}/ASM.816"
            "${PROGS_BUILD}/bad816"
    DEPENDS mkfs.oofs oofs.tool "${PROGS_DIR}/mkapps.py" "${MK816}" "${PROGS_BUILD}/TWO.816" "${PROGS_BUILD}/ASM.816"
    COMMENT "S7's volume, APPS.IMG: the .816 programs by oofs cp, and the bad ones"
    VERBATIM)
# (P5) IO.IMG: test_oo2_io's volume, 2 MB, with SRC1.BIN and SRC2.BIN, 320 KB each of fstest.c's pattern (seeds 1
# and 2), more than the kernel's sector cache holds (256 KB), put on by oofs cp (progs/mkio.py).
add_custom_command(
    OUTPUT "${FS_IMAGES}/IO.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FS_IMAGES}"
    COMMAND "${Python3_EXECUTABLE}" -I "${PROGS_DIR}/mkio.py" $<TARGET_FILE:mkfs.oofs> $<TARGET_FILE:oofs.tool>
            "${FS_IMAGES}/IO.IMG" "${FS_IMAGES}/io" 327680
    DEPENDS mkfs.oofs oofs.tool "${PROGS_DIR}/mkio.py"
    COMMENT "P5's volume, IO.IMG"
    VERBATIM)
set(IMAGES DISK CAT FILES EMPTY V0 WORK SMALL APPS IO)
list(TRANSFORM IMAGES PREPEND "${FS_IMAGES}/")
list(TRANSFORM IMAGES APPEND ".IMG")
add_custom_target(oo2_images ALL DEPENDS ${IMAGES})
add_dependencies(oo2_images oo2_progs) # (APPS.IMG's programs)

# S9's CP/M images, by cpmtools in Docker (cpm/make_images.sh, by build.sh cpmtools): one of each diskdefs format,
# two blank ones to fill, one no format is the size of, and 1.x's test cards' (test/sd/*.sparse), taken out with
# mtools. The creation stamps are the build's time; nothing reads them but as the images hold them.
set(CPM_IMAGES_BUILD "${CMAKE_CURRENT_BINARY_DIR}/cpmimg")
set(CPM_IMAGES C8M.IMG C32M.IMG CRAM.IMG APPLE.DSK APPLEX.DSK BLANKA.DSK BLANKR.IMG A1X.IMG B1X.IMG CPM1X.DSK
               ODD1X.DSK RAM1X.IMG)
list(TRANSFORM CPM_IMAGES PREPEND "${CPM_IMAGES_BUILD}/" OUTPUT_VARIABLE CPM_IMAGE_FILES)
set(CPMTOOLS_DEPS "${OODOS_ROOT}/tools/toolchain/build.sh" "${OODOS_ROOT}/tools/toolchain/cpmtools.Dockerfile"
                  "${OODOS_ROOT}/oodos/test/cpmtools-fsck-stamps.patch" "${OODOS_ROOT}/oodos/diskdefs")
add_custom_command(
    OUTPUT ${CPM_IMAGE_FILES}
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${CPM_IMAGES_BUILD}"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" cpmtools "${CPM_IMAGES_BUILD}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cpm/make_images.sh" "${OODOS_ROOT}/test/sd/oodos.sparse"
            "${OODOS_ROOT}/test/sd/oodos-ram.sparse"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cpm/make_images.sh" "${OODOS_ROOT}/test/sd/oodos.sparse"
            "${OODOS_ROOT}/test/sd/oodos-ram.sparse" ${CPMTOOLS_DEPS}
    COMMENT "S9's CP/M images, by cpmtools (in Docker)"
    VERBATIM)
add_custom_target(oo2_cpmimages ALL DEPENDS ${CPM_IMAGE_FILES})

# ---- the cards ---------------------------------------------------------------------------------------------------
# Each by tools/mksyscard.py (but nosys.img, by mkcard.py), with the kernel and OOFS.BIN:
#   progcard.img  the earlier stages' card: the shell, the default Startup, and in /System/Commands HELLO, CTEST, KEYS,
#                 CLK, BLKT, FSTEST, LAUNCH, (S12a) DEVT, (S12b) VIDT, (S12c) SNDT, (S12f) MEMT and (P3) SPIN, LETTER and STRESS, (P6b) LINES and ECHO, (P6c) CARDW; in the FAT root DISK.IMG, S6's volumes (V0.IMG among them)
#                 and APPS.IMG, and (S12e) S9's BLANKR.IMG, a CP/M volume for SNDT's loads from files
#   syscard.img   S8's: SYSTEM.OOF with the shell, ASM.816 and the bundle TOOL.APP (ASM.816 as its COMMAND.816) in
#                 /System/Commands, and progs/startup.txt as /System/Startup, which mounts APPS.OOF (S7's APPS.IMG,
#                 in the FAT root) as APPS:
#   defcard.img   the card `make -C oodos2 card` makes: the shell, the default Startup, no commands
#   nosys.img     BOOT.BIN and OOFS.BIN, no SYSTEM.OOF
#   cpmcard.img   S9's: the shell, the default Startup, FSTEST in /System/Commands, and the CP/M images in the FAT
#                 root
#   iocard.img    (P5) test_oo2_io's: the shell, the default Startup, LAUNCH, SPIN, LETTER, STRESS, COPYT and (P6b,
#                 test_oo2_wait's stress) LINES and (P6c) CARDW in /System/Commands, and IO.IMG in the FAT root
set(MKSYSCARD "${OODOS_ROOT}/tools/mksyscard.py")
# The OOFS.BIN the cards carry is OODOS_CC's (above), and (DS3) so is the shell.
set(CARD_SHELL "${PROGS_BUILD}/SHELL.816")
set(SYSCARD_DEPS mkfs.oofs oofs.tool "${MKSYSCARD}" "${OODOS_ROOT}/tools/mkcard.py" "${KERNEL_BUILD}/BOOT.BIN"
                 "${CARD_OOFSBIN}" "${CARD_SHELL}")
set(SYSCARD_ARGS --mkfs $<TARGET_FILE:mkfs.oofs> --oofs $<TARGET_FILE:oofs.tool> --boot "${KERNEL_BUILD}/BOOT.BIN"
                 --oofsbin "${CARD_OOFSBIN}" --shell "${CARD_SHELL}")
set(PROGCARD_ARGS)
foreach(p HELLO CTEST KEYS CLK BLKT FSTEST LAUNCH DEVT VIDT SNDT MEMT SPIN LETTER STRESS LINES ECHO CARDW STDT)
    list(APPEND PROGCARD_ARGS --command "${p}.816=${PROGS_BUILD}/${p}.816")
endforeach()
foreach(i DISK CAT FILES EMPTY V0 WORK SMALL APPS)
    list(APPEND PROGCARD_ARGS --file "${i}.IMG=${FS_IMAGES}/${i}.IMG")
endforeach()
list(APPEND PROGCARD_ARGS --file "BLANKR.IMG=${CPM_IMAGES_BUILD}/BLANKR.IMG")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/progcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} ${PROGCARD_ARGS}
            "${CMAKE_CURRENT_BINARY_DIR}/progcard.img"
    DEPENDS ${SYSCARD_DEPS} ${PROGS} ${IMAGES} "${CPM_IMAGES_BUILD}/BLANKR.IMG"
    COMMENT "the earlier stages' card: the shell, their programs, their volumes"
    VERBATIM)
set(IOCARD_ARGS --file "IO.IMG=${FS_IMAGES}/IO.IMG")
foreach(p LAUNCH SPIN LETTER STRESS COPYT LINES CARDW)
    list(APPEND IOCARD_ARGS --command "${p}.816=${PROGS_BUILD}/${p}.816")
endforeach()
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/iocard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} ${IOCARD_ARGS}
            "${CMAKE_CURRENT_BINARY_DIR}/iocard.img"
    DEPENDS ${SYSCARD_DEPS} ${PROGS} "${FS_IMAGES}/IO.IMG"
    COMMENT "P5's card: the launcher, the programs beside it, IO.IMG"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/syscard.img" "${CMAKE_CURRENT_BINARY_DIR}/SYSTEM.OOF"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}/TOOL.APP"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/ASM.816" "${PROGS_BUILD}/TOOL.APP/COMMAND.816"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --startup "${PROGS_DIR}/startup.txt"
            --command "ASM.816=${PROGS_BUILD}/ASM.816" --command "TOOL.APP=${PROGS_BUILD}/TOOL.APP"
            --file "APPS.OOF=${FS_IMAGES}/APPS.IMG" --sysoof "${CMAKE_CURRENT_BINARY_DIR}/SYSTEM.OOF"
            "${CMAKE_CURRENT_BINARY_DIR}/syscard.img"
    DEPENDS ${SYSCARD_DEPS} "${PROGS_BUILD}/ASM.816" "${FS_IMAGES}/APPS.IMG" "${PROGS_DIR}/startup.txt"
    COMMENT "S8's card: the kernel, OOFS.BIN, SYSTEM.OOF (the shell, commands, Startup) and APPS.OOF"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} "${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
    DEPENDS ${SYSCARD_DEPS}
    COMMENT "S8's default card, as make -C oodos2 card makes it"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/nosys.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/nosys.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN" "OOFS.BIN=${CARD_OOFSBIN}"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${CARD_OOFSBIN}" "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "S8's card with no SYSTEM.OOF")
set(CPMCARD_ARGS --command "FSTEST.816=${PROGS_BUILD}/FSTEST.816")
foreach(i ${CPM_IMAGES})
    list(APPEND CPMCARD_ARGS --file "${i}=${CPM_IMAGES_BUILD}/${i}")
endforeach()
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/cpmcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} ${CPMCARD_ARGS}
            "${CMAKE_CURRENT_BINARY_DIR}/cpmcard.img"
    DEPENDS ${SYSCARD_DEPS} "${PROGS_BUILD}/FSTEST.816" ${CPM_IMAGE_FILES}
    COMMENT "S9's card: the shell, FSTEST, the CP/M images"
    VERBATIM)
add_custom_target(oo2_cards ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/progcard.img" "${CMAKE_CURRENT_BINARY_DIR}/cpmcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/syscard.img" "${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/nosys.img" "${CMAKE_CURRENT_BINARY_DIR}/iocard.img")
# The kernel is oo2_card's, OOFS.BIN oo2_oofsbin's, the programs oo2_progs's, the images oo2_images's: each made once.
add_dependencies(oo2_cards oo2_card oo2_oofsbin oo2_oocc oo2_progs oo2_images oo2_cpmimages)

# ---- the tests that boot progcard.img ------------------------------------------------------------------------------
# oo2_progtest(NAME [SHARES n] [DEFS...]): test_NAME.cpp, booting progcard.img (and card.img for the kernel's
# console). SHARES: a slow suite as n tests, NAME_1ofn to NAME_nofn, each case in one of them (check.h's OODOS_SHARE).
function(oo2_progtest name)
    cmake_parse_arguments(PARSE_ARGV 1 P "" "SHARES" "")
    add_executable(test_${name} test_${name}.cpp)
    add_dependencies(test_${name} oo2_cards)
    target_link_libraries(test_${name} PRIVATE ooe::test_api)
    target_include_directories(test_${name} PRIVATE "${OODOS_ROOT}/oodos2/include")
    target_compile_options(test_${name} PRIVATE -Wall -Wextra)
    target_compile_definitions(test_${name} PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                               OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img"
                               OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                               OODOS_PROGCARD="${CMAKE_CURRENT_BINARY_DIR}/progcard.img"
                               ${P_UNPARSED_ARGUMENTS})
    if(P_SHARES)
        foreach(k RANGE 1 ${P_SHARES})
            add_test(NAME ${name}_${k}of${P_SHARES} COMMAND test_${name})
            set_tests_properties(${name}_${k}of${P_SHARES} PROPERTIES ENVIRONMENT "OODOS_SHARE=${k}/${P_SHARES}")
        endforeach()
    else()
        add_test(NAME ${name} COMMAND test_${name})
    endif()
endfunction()
oo2_progtest(oo2_call)
oo2_progtest(oo2_blk OODOS_DISK_IMG="${FS_IMAGES}/DISK.IMG")
oo2_progtest(oo2_kbd)
oo2_progtest(oo2_rtc)
oo2_progtest(oo2_run)
# test_oo2_dev: (interface 3) Caps Lock's cases boot the kit's machine file with the USB card at revision 2 too, written
# into the build folder.
oo2_progtest(oo2_dev OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}")

# S12f: the memory group (hw/future/s12f-memory.md): MEMT.816 from the shell, its blocks and the allocator's owner
# bytes read through the rig.
oo2_progtest(oo2_memory)

# (P3) the scheduler (hw/future/sched.md): programs beside each other by LAUNCH.816's process calls, preemption,
# the foreground, the sleeps, the orphans, and the kernel-lock stress (OODOS_SEED to repeat one).
oo2_progtest(oo2_sched)

# (P5) the SD card's waits by interrupts and the file lock (hw/future/sched.md): on iocard.img, COPYT.816s beside each
# other on one volume, LETTER.816 in the foreground beside a reader, and the kernel-lock stress with files; fsck.oofs
# on the volume they leave (OODOS_SEED to repeat one).
oo2_progtest(oo2_io OODOS_IOCARD="${CMAKE_CURRENT_BINARY_DIR}/iocard.img" OODOS_FSCK="$<TARGET_FILE:fsck.oofs>"
             OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/ioscratch")
add_dependencies(test_oo2_io fsck.oofs)

# (P6b) the console's and the serial waits asleep (hw/future/p6.md, section 8): LINES.816's whole lines beside each
# other, the foreground's echo beside a printer, the polled path's order, Break while a writer waits for room, a long
# SIO_WRITE through COM2's ring, the reads asleep, and P5's stress with long lines and bells (OODOS_SEED to repeat
# one); (P6c, section 8) CARDW.816's: VOP_VSYNC and the FLOADs asleep, two cards' FLOADs at once, the bell during a
# long load, VID_INFO and SND_INFO while a holder's command waits.
oo2_progtest(oo2_wait OODOS_IOCARD="${CMAKE_CURRENT_BINARY_DIR}/iocard.img")

# (P4) the shell's jobs (hw/future/sched.md): `&`, JOBS, FG and KILL typed on the USB keyboard, with SPIN.816 and
# LETTER.816 as the jobs, what the shell says read from the screen.
oo2_progtest(oo2_jobs)

# (P8) redirection (hw/future/sched.md): the shell's `>`, `<` and the rest, with STDT.816 as the program.
oo2_progtest(oo2_redir)

# S12b: the video group and the kernel's own start of the card (hw/future/s12b-video.md): VIDT.816 from the shell,
# the frames' pixels, and the font the kernel carries.
oo2_progtest(oo2_video OODOS_FONT="${OODOS_ROOT}/oo2/font/vga8x16.bin")

# S12c: the sound group and the kernel's own start of the card (hw/future/s12c-sound.md): SNDT.816 from the shell,
# the card's output by the test API's tap, and a boot with no sound card (the kit's machine file less its line).
oo2_progtest(oo2_sound OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}")

# S6's: the OO-2's logs and volumes against the host's (oo2_fs_host), and fsck.oofs on what the OO-2 wrote.
oo2_progtest(oo2_fs OODOS_FS_IMAGES="${FS_IMAGES}" OODOS_OOFS_SYM="${CARD_OOFSSYM}"
             OODOS_FSCK="$<TARGET_FILE:fsck.oofs>" OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/fsscratch")
target_link_libraries(test_oo2_fs PRIVATE oo2_fs_host)
add_dependencies(test_oo2_fs fsck.oofs)

# S9's: CP/M images through FSTEST and the shell, against the host's (oo2_fs_host) and cpmtools (cpm/check.py, in
# Docker, on what the OO-2 wrote).
oo2_progtest(oo2_cpm OODOS_CPMCARD="${CMAKE_CURRENT_BINARY_DIR}/cpmcard.img" OODOS_CPM_IMAGES="${CPM_IMAGES_BUILD}"
             OODOS_ROOT="${OODOS_ROOT}" OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/cpmscratch")
target_link_libraries(test_oo2_cpm PRIVATE oo2_fs_host)

# S8: the shell (hw/future/s8-shell.md).
add_executable(test_oo2_shell test_oo2_shell.cpp)
add_dependencies(test_oo2_shell oo2_cards)
target_link_libraries(test_oo2_shell PRIVATE ooe::test_api)
target_compile_options(test_oo2_shell PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_shell PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/syscard.img"
                           OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                           OODOS_DEFCARD="${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
                           OODOS_NOSYS="${CMAKE_CURRENT_BINARY_DIR}/nosys.img")
add_test(NAME oo2_shell COMMAND test_oo2_shell)

# ---- GW-BASIC on OODOS 2.x (stage GW2: hw/future/gwbasic2.md, sections 6 and 7) ------------------------------------
# GWBASIC.816, made by oodos/gwbasic's Makefile (its two code banks, by tools/mk816.py), on gwcard.img's SYSTEM.OOF in
# /System/Commands, with the shell and the default Startup. test_oo2_gwbasic types GWBASIC at the shell's prompt and
# BASIC at GW-BASIC's: T2's programs (oodos/gwbasic/test/programs, the 44 the flat image runs), the workspace filled,
# the clock, SYSTEM; files on the two volumes below.
set(GW_DIR "${OODOS_ROOT}/oodos/gwbasic")
set(GW_BUILD "${CMAKE_CURRENT_BINARY_DIR}/gwbasic")
file(GLOB_RECURSE GW_SOURCES CONFIGURE_DEPENDS "${GW_DIR}/*.s" "${GW_DIR}/*.inc" "${GW_DIR}/*.cfg"
     "${GW_DIR}/tools/*.py" "${OODOS_ROOT}/oodos/lib/*.s" "${OODOS_ROOT}/oodos/lib/*.inc")
add_custom_command(
    OUTPUT "${GW_BUILD}/GWBASIC.816"
    COMMAND "${OODOS_MAKE}" -s -C "${GW_DIR}" "BUILD=${GW_BUILD}" "${GW_BUILD}/GWBASIC.816"
    DEPENDS ${GW_SOURCES} "${GW_DIR}/Makefile" "${OODOS_ROOT}/oodos2/include/os.inc"
            "${OODOS_ROOT}/oodos/include/oodos.inc" "${MK816}"
    COMMENT "GWBASIC.816, GW-BASIC for OODOS 2.x"
    VERBATIM)
# GW2's volumes, in gwcard.img's FAT root for the test to mount: GWV.IMG an empty OOFS volume (mkfs.oofs, at a fixed
# time), GWCPM.IMG a CP/M one, S9's BLANKR.IMG (an OODOS 1.x RAM drive's format) with two programs saved as GW-BASIC
# on the OO-1 saves them (gw/gwcpm.py).
add_custom_command(
    OUTPUT "${GW_BUILD}/GWV.IMG" "${GW_BUILD}/GWCPM.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${GW_BUILD}"
    COMMAND ${CMAKE_COMMAND} -E rm -f "${GW_BUILD}/GWV.IMG"
    COMMAND $<TARGET_FILE:mkfs.oofs> -q -s 512K -b 1024 -n 2048 -L GW -T 2026-12-04T12:00:00 "${GW_BUILD}/GWV.IMG"
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/gw/gwcpm.py" "${CPM_IMAGES_BUILD}/BLANKR.IMG"
            "${GW_DIR}/test" "${GW_BUILD}/GWCPM.IMG"
    DEPENDS mkfs.oofs "${CPM_IMAGES_BUILD}/BLANKR.IMG" "${CMAKE_CURRENT_SOURCE_DIR}/gw/gwcpm.py"
            "${GW_DIR}/test/basic.py" "${GW_DIR}/test/mbf.py"
    COMMENT "GW2's volumes: GWV.IMG (OOFS) and GWCPM.IMG (CP/M)"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/gwcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --command "GWBASIC.816=${GW_BUILD}/GWBASIC.816"
            --file "GWV.IMG=${GW_BUILD}/GWV.IMG" --file "GWCPM.IMG=${GW_BUILD}/GWCPM.IMG"
            "${CMAKE_CURRENT_BINARY_DIR}/gwcard.img"
    DEPENDS ${SYSCARD_DEPS} "${GW_BUILD}/GWBASIC.816" "${GW_BUILD}/GWV.IMG" "${GW_BUILD}/GWCPM.IMG"
    COMMENT "GW2's card: the shell, GWBASIC.816 and two volumes' images"
    VERBATIM)
add_custom_target(oo2_gwcard ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/gwcard.img")
add_dependencies(oo2_gwcard oo2_card oo2_oofsbin oo2_progs oo2_cpmimages)
oo2_progtest(oo2_gwbasic OODOS_GWCARD="${CMAKE_CURRENT_BINARY_DIR}/gwcard.img"
             OODOS_GW_PROGRAMS="${GW_DIR}/test/programs")
add_dependencies(test_oo2_gwbasic oo2_gwcard)
# (GW3) GW-BASIC's own screen and keyboard (hw/future/gwbasic2.md, stage GW3): the same card, the kit's video card
# and USB keyboard taken; T3's screen cases, T2's programs on the screen, and ERDEV. test_oo2_gwbasic floats the video
# card, so its cases keep the console's mode.
oo2_progtest(oo2_gwscreen SHARES 7 OODOS_GWCARD="${CMAKE_CURRENT_BINARY_DIR}/gwcard.img"
             OODOS_GW_PROGRAMS="${GW_DIR}/test/programs" OODOS_FONT="${OODOS_ROOT}/oo2/font/vga8x16.bin")
add_dependencies(test_oo2_gwscreen oo2_gwcard)
# (GW4) GW-BASIC's graphics, DEF SEG's graphics pages, BLOAD and BSAVE: the same card; T3's graphics cases, the
# programs they type (gw/gfx: 1.x's, with PC-BASIC's dumps), the pixels read from the card.
oo2_progtest(oo2_gwgfx SHARES 7 OODOS_GWCARD="${CMAKE_CURRENT_BINARY_DIR}/gwcard.img"
             OODOS_GW_GFX="${CMAKE_CURRENT_SOURCE_DIR}/gw/gfx")
add_dependencies(test_oo2_gwgfx oo2_gwcard)
# (GW5) GW-BASIC's devices: SOUND, PLAY, BEEP and ON PLAY on the sound group, STICK and STRIG on the game port, COM2:
# and ON COM on the serial group, ON TIMER and ON KEY by the trap poll, LPT1:'s refusal, CALL and USR; T3's sound, COM
# and trap cases. The same card; the kit with no sound card written into the build folder.
oo2_progtest(oo2_gwdev OODOS_GWCARD="${CMAKE_CURRENT_BINARY_DIR}/gwcard.img" OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}")
add_dependencies(test_oo2_gwdev oo2_gwcard)
