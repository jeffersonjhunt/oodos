# OODOS 2.x's tests on the emulator (hw/future/oodos2.md, D11 and S0): built against ooe-6502's test API, taken
# as its CMake package from an ooe-6502 build tree (nothing of ooe-6502 is copied here):
#
#   cmake -S test/oo2 -B build/oo2 -Dooe-6502_DIR=<an ooe-6502 build>     (or CMAKE_PREFIX_PATH=<it>)
#   cmake --build build/oo2 && ctest --test-dir build/oo2
#
# The build is any of ooe-6502's with its tests on (EMU_BUILD_TESTS, the default), the target emu_test_api built;
# README.md, "The OO-2's tests", says how to make one. The kit the tests boot is that build's source tree's
# oo2/0.18, or OO2_KIT if given. tools/check.sh runs it all when OOE_6502_BUILD names such a build.
#
# S2's test (test_oo2_boot) and S3's (test_oo2_irq) boot OODOS's kernel from a card: the build makes oodos2/kernel's
# BOOT.BIN (make, with oocc's ca65 and ld65) and the card holding it alone (tools/mkcard.py, with Python 3), into this
# build tree: with no OOFS.BIN and no SYSTEM.OOF, the kernel comes to its console. S3's allocator test (test_oo2_mem)
# runs BOOT.BIN's own allocator in the package's 65816 core, with no machine.
#
# The tests of the stages that run programs, S4's (test_oo2_call), S5's (test_oo2_blk), S6's (test_oo2_fs), S7's
# (test_oo2_run), the key queue's (test_oo2_kbd) and the clock's (test_oo2_rtc), boot one card (progcard.img, made
# by tools/mksyscard.py) and type each program's name at the shell, which runs it from SYSTEM:/System/Commands: the
# .816 programs in progs/, in ca65 (oocc's ca65, its ld65 writing the .816: tools/toolchain/oocc.sh asm816) and in C
# (DS3: by oocc, tools/toolchain/oocc.sh prog816, below). Beside SYSTEM.OOF the card holds DISK.IMG (S5's, for a unit to mount), S6's
# OOFS volumes and S7's APPS.IMG. (Build 9: until then those tests booted a debugging kernel, `make DEBUG=1`, whose
# console's ^R started an OO2P image the test had written at $020000. hw/future/s8-shell.md, P2.)
#
# S8's (test_oo2_shell) boots its own cards, also from tools/mksyscard.py: the shell (oodos2/shell, in C as the
# programs are) on SYSTEM.OOF, with a Startup, and the card `make -C oodos2 card` makes.
#
# Each file is made by one custom command, in one custom target; a target that uses another's files depends on that
# target, so a parallel build makes each once.
#
# S6 takes oofs (liboofs, mkfs.oofs, fsck.oofs and its golden images) from its git repository at OOFS_PIN, by
# `git archive` into this build tree (OOFS_REPO, or the environment's OOFS_REPO, default ~/workspace/oofs): read,
# never changed, and nothing of it committed here. OOBASIC comes the same way, at OOBASIC_PIN from OOBASIC_REPO.
#
# Another repository's tests run on this rig by -DOODOS_OUTSIDE=<a CMake file>, included at the end of this one: oobasic's.

cmake_minimum_required(VERSION 3.18)
project(oodos_oo2_tests LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The test API's version these tests are written against. ooe-6502 reports it and never checks it, and its versions
# only add (test_api.h), so a build at this version or later is taken; an earlier one is refused here.
set(OODOS_TEST_API_PIN 0.14.0)

find_package(ooe-6502 REQUIRED COMPONENTS test_api)
if(NOT OOE_TEST_API_VERSION OR OOE_TEST_API_VERSION VERSION_LESS OODOS_TEST_API_PIN)
    message(FATAL_ERROR "ooe-6502's test API at ${ooe-6502_DIR} is '${OOE_TEST_API_VERSION}'; "
                        "OODOS's tests want ${OODOS_TEST_API_PIN} or later")
endif()
message(STATUS "ooe-6502's test API ${OOE_TEST_API_VERSION} (pinned ${OODOS_TEST_API_PIN}), from ${ooe-6502_DIR}")

# The kit: oo2/0.18 (oodos issue 314; BIOS 0.18; the north bridge's revision 7, with its multiply and divide unit;
# the video card's firmware 1.2, with SCOLS, and the sound card's 1.1, each with 32 MB; the USB card at $B2 with
# firmware 1.2, which keeps no Caps Lock (oo-2 issue 34; firmware 1.1's, from kit oo2/0.11, kept it in LOCKS, and the
# tests about it say fw=1.1 themselves); CPU 1 and the OO-AP, fitted only with the test API's switches) in the source
# tree the ooe-6502 build was made from (its cache says where).
if(NOT OO2_KIT)
    load_cache("${ooe-6502_DIR}" READ_WITH_PREFIX OOE_ CMAKE_HOME_DIRECTORY)
    set(OO2_KIT "${OOE_CMAKE_HOME_DIRECTORY}/oo2/0.18")
endif()
set(OO2_KIT "${OO2_KIT}" CACHE PATH "the OO-2 kit the tests boot (ooe-6502's oo2/0.18)")
if(NOT EXISTS "${OO2_KIT}/MANIFEST")
    message(FATAL_ERROR "no OO-2 kit at ${OO2_KIT} (set OO2_KIT)")
endif()
# The older kits some cases boot on purpose sit beside it, or are given: OO2_KIT_14 (oodos issue 314) is the tests'
# default kit before 2.19, for the cases that need its machine (the video card's firmware 1.0; a north bridge line
# with no rev=); OO2_KIT_15, _16 and _17 follow, where their suites are.
get_filename_component(OO2_KITS "${OO2_KIT}" DIRECTORY)
set(OO2_KIT_14 "${OO2_KITS}/0.14" CACHE PATH "the OO-2 kit with the video card's firmware 1.0 (ooe-6502's oo2/0.14)")
message(STATUS "the OO-2 kit: ${OO2_KIT}")

enable_testing()

# The kernel's version, read from kernel.inc (OS_TITLE, OS_BUILD, OS_MAJOR, OS_MINOR, OS_DEV) when this is configured,
# and again whenever kernel.inc changes: what the banner, VER and OS_VERSION say, for every test here (kernel_rig.h's
# TITLE), so that no test retypes it.
set(OODOS_KERNEL_INC "${CMAKE_CURRENT_SOURCE_DIR}/../../oodos2/kernel/kernel.inc")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${OODOS_KERNEL_INC}")
file(STRINGS "${OODOS_KERNEL_INC}" OODOS_VERSION_LINES REGEX "^(\\.define OS_TITLE|OS_BUILD|OS_MAJOR|OS_MINOR|OS_DEV) ")
foreach(line IN LISTS OODOS_VERSION_LINES)
    if(line MATCHES "^\\.define OS_TITLE \"([^\"]*)\"")
        set(OODOS_OS_TITLE "${CMAKE_MATCH_1}")
    elseif(line MATCHES "^(OS_BUILD|OS_MAJOR|OS_MINOR|OS_DEV) *= *([0-9]+)")
        set(OODOS_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif()
endforeach()
foreach(v OS_TITLE OS_BUILD OS_MAJOR OS_MINOR OS_DEV)
    if(NOT DEFINED OODOS_${v})
        message(FATAL_ERROR "no ${v} in ${OODOS_KERNEL_INC}")
    endif()
endforeach()
message(STATUS "the kernel: ${OODOS_OS_TITLE} (${OODOS_OS_MAJOR}.${OODOS_OS_MINOR}, dev ${OODOS_OS_DEV}) build ${OODOS_OS_BUILD}")
add_compile_definitions(OODOS_OS_TITLE="${OODOS_OS_TITLE}" OODOS_OS_BUILD=${OODOS_OS_BUILD}
                        OODOS_OS_MAJOR=${OODOS_OS_MAJOR} OODOS_OS_MINOR=${OODOS_OS_MINOR} OODOS_OS_DEV=${OODOS_OS_DEV})

# S2: the kernel's BOOT.BIN, its labels, and the card that holds it with (2.11, oodos issue 90) TERM.BIN, which the
# same link makes, the screen's terminal. The kernel is assembled and linked by
# oocc's ca65 and ld65 (the owner, 2026-12-09): its Makefile takes oocc at OOCC_PIN (below) from
# tools/toolchain/oocc.sh, given OOCC_REPO as the rest of oocc's commands are (below, DS1).
find_program(OODOS_MAKE make REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(OODOS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(OOCC_BUILD "${CMAKE_CURRENT_BINARY_DIR}/oocc")
set(OOCC_SH "${OODOS_ROOT}/tools/toolchain/oocc.sh")
if(DEFINED OOCC_REPO)
    set(OOCC_ENV_VARS "OOCC_REPO=${OOCC_REPO}")
    set(OOCC_ENV ${CMAKE_COMMAND} -E env ${OOCC_ENV_VARS})
else()
    set(OOCC_ENV_VARS)
    set(OOCC_ENV)
endif()
set(KERNEL_DIR "${OODOS_ROOT}/oodos2/kernel")
set(KERNEL_BUILD "${CMAKE_CURRENT_BINARY_DIR}/kernel")
file(GLOB KERNEL_SOURCES CONFIGURE_DEPENDS "${KERNEL_DIR}/*.s" "${KERNEL_DIR}/*.inc" "${KERNEL_DIR}/*.cfg"
     "${OODOS_ROOT}/oodos2/include/os.inc")
add_custom_command(
    OUTPUT "${KERNEL_BUILD}/BOOT.BIN" "${KERNEL_BUILD}/BOOT.lbl" "${KERNEL_BUILD}/TERM.BIN"
    COMMAND ${OOCC_ENV} "${OODOS_MAKE}" -s -C "${KERNEL_DIR}" "BUILD=${KERNEL_BUILD}"
    DEPENDS ${KERNEL_SOURCES} "${KERNEL_DIR}/Makefile" "${OODOS_ROOT}/oo2/backplane.inc" "${OODOS_ROOT}/oo2/bios.inc"
            "${OODOS_ROOT}/oo2/font/vga8x16.bin" "${OODOS_ROOT}/oodos2/fonts/ooterm/ooterm16.bin" "${OOCC_SH}"
            "${OOCC_BUILD}/pin.txt" "${OODOS_ROOT}/tools/termstamp.py"
    COMMENT "BOOT.BIN and TERM.BIN, OODOS 2.x's kernel")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/card.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/card.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN" "TERM.BIN=${KERNEL_BUILD}/TERM.BIN"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${KERNEL_BUILD}/TERM.BIN" "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "the kernel's card: BOOT.BIN and TERM.BIN alone in a FAT16 root")
add_custom_target(oo2_card ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/card.img" "${KERNEL_BUILD}/BOOT.lbl")

add_executable(test_oo2_boot test_oo2_boot.cpp)
add_dependencies(test_oo2_boot oo2_card)
target_link_libraries(test_oo2_boot PRIVATE ooe::test_api)
target_compile_options(test_oo2_boot PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_boot PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}" OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img"
                           OODOS_BOOT_BIN="${KERNEL_BUILD}/BOOT.BIN" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl")
add_test(NAME oo2_boot COMMAND test_oo2_boot)

# S3: interrupts and time on the emulator, booted as S2's test is; and the allocator on the host.
add_executable(test_oo2_irq test_oo2_irq.cpp)
add_dependencies(test_oo2_irq oo2_card)
target_link_libraries(test_oo2_irq PRIVATE ooe::test_api)
target_compile_options(test_oo2_irq PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_irq PRIVATE OODOS_OO2_KIT="${OO2_KIT}" OODOS_OO2_KIT_14="${OO2_KIT_14}" OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl")
add_test(NAME oo2_irq COMMAND test_oo2_irq)

add_executable(test_oo2_mem test_oo2_mem.cpp)
add_dependencies(test_oo2_mem oo2_card)
target_link_libraries(test_oo2_mem PRIVATE ooe::test_api)
target_compile_options(test_oo2_mem PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_mem PRIVATE OODOS_BOOT_BIN="${KERNEL_BUILD}/BOOT.BIN"
                           OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl")
add_test(NAME oo2_mem COMMAND test_oo2_mem)

# The tools: Docker for cpmtools' image (but where OODOS_CPMTOOLS=here says the machine has cpmtools itself: the gate's
# builder image, tools/toolchain/build.sh), and read816.py, the loader's checks in Python, for S7's bad programs. (The
# programs, in ca65 and in C, are all oocc's, below.)
if(NOT "$ENV{OODOS_CPMTOOLS}" STREQUAL "here")
    find_program(OODOS_DOCKER docker REQUIRED)
endif()
set(PROGS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/progs")
set(PROGS_BUILD "${CMAKE_CURRENT_BINARY_DIR}/progs")
set(READ816 "${OODOS_ROOT}/tools/read816.py")
file(GLOB OSLIB_SOURCES CONFIGURE_DEPENDS "${OODOS_ROOT}/oodos2/lib/*" "${OODOS_ROOT}/oodos2/include/os.h")

# S6: OOFS mounted. oofs at its pin, from its repository into the build tree. The pin is oofs's tag `format-1`, OOFS
# format version 1, frozen for OODOS 2.0 (the owner, 2026-12-05), (build 40) its reads made fast, and OOFS_CRC_EXTERN,
# which lets OOFS.BIN bring its own CRCs (oodos2/fs/crc.s), and (OODOS 2.14, oodos issue 104; oofs#8) the host tools'
# clock fixed by SOURCE_DATE_EPOCH, for cards that repeat, with liboofs's access dates written as the later of now and
# modified; by hash, since oodos2/Makefile reads the line below as lowercase hex.
set(OOFS_PIN 1941d66d2458dfdcb8fdad616173cbf3234b3872)
# (hw/future/d2-switch.md) oocc, OODOS 2.x's C compiler, at a commit on oocc's main (since oocc 1.0.0; for OODOS 2.5),
# by hash (oodos2/Makefile and tools/toolchain/oocc.sh read the line below as lowercase hex). It is built from that
# commit's source on each machine and cached per pin (oocc.sh); it moves only on a branch of its own (d2-switch.md,
# section 4). (OODOS 2.18) oocc 1.17.0, tag `oocc-1.17.0`: `-muldiv`, for the card's compiler and the build's.
set(OOCC_PIN 33494f91b2e624f8ea87c884cdeb20942c3f1959)
# OOBASIC, the BASIC on the card, at a commit of its repository's main, by hash (oodos2/Makefile reads the line below as
# lowercase hex). To move it: the new hash here, then test_oo2_basic.
set(OOBASIC_PIN 24210c3945a1dd2be6ee58550af3419dba4f77dd)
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

# (OODOS 2.14, oodos issue 13) test_oo2_ooap takes ooap's test vectors from its git repository at the commit
# oodos2/ooap.pin names (its first line), as liboofs is taken above: the vectors folder alone.
file(STRINGS "${OODOS_ROOT}/oodos2/ooap.pin" OOAP_PIN LIMIT_COUNT 1)
if(NOT OOAP_REPO)
    if(DEFINED ENV{OOAP_REPO})
        set(OOAP_REPO "$ENV{OOAP_REPO}")
    else()
        set(OOAP_REPO "$ENV{HOME}/workspace/ooap")
    endif()
endif()
set(OOAP_REPO "${OOAP_REPO}" CACHE PATH "ooap's git repository (test_oo2_ooap takes its vectors at oodos2/ooap.pin)")
set(OOAP_SRC "${CMAKE_CURRENT_BINARY_DIR}/ooap-${OOAP_PIN}")
if(NOT EXISTS "${OOAP_SRC}/vectors/basic")
    find_program(OODOS_GIT git REQUIRED)
    file(MAKE_DIRECTORY "${OOAP_SRC}")
    execute_process(COMMAND "${OODOS_GIT}" -c safe.directory=* -C "${OOAP_REPO}" archive --format=tar "${OOAP_PIN}"
                            vectors
                    COMMAND tar xf - -C "${OOAP_SRC}"
                    RESULTS_VARIABLE OOAP_GOT)
    if(NOT EXISTS "${OOAP_SRC}/vectors/basic")
        file(REMOVE_RECURSE "${OOAP_SRC}")
        message(FATAL_ERROR "no ooap ${OOAP_PIN} from ${OOAP_REPO} (${OOAP_GOT}): set OOAP_REPO")
    endif()
endif()
message(STATUS "ooap ${OOAP_PIN}, from ${OOAP_REPO}")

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
# the compiler's own name (__OOCC_LARGE__), and a guard that let it into the host build would cast a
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

file(GLOB FS_SOURCES LIST_DIRECTORIES false CONFIGURE_DEPENDS "${FS_DIR}/*")
# (DS1, hw/future/d2-switch.md) oocc at OOCC_PIN, built natively from its source and cached per pin by
# tools/toolchain/oocc.sh (OOCC_REPO, or the environment's, default ~/workspace/oocc: read by git archive, never
# changed), and called by full path only, never on PATH: its tools share cc65's names, which a system cc65 may have
# there. The kernel (above), the OOFS.BIN the cards carry (oocc's large model at -O), its link's labels (test_oo2_fs
# reads them: fs_rig.h), the shell and the test programs, in C and in ca65, are oocc's.
file(CONFIGURE OUTPUT "${OOCC_BUILD}/pin.txt" CONTENT "${OOCC_PIN}\n${OOFS_PIN}\n") # (touched only when a pin moves)
add_custom_command(
    OUTPUT "${OOCC_BUILD}/oofsbin/OOFS.BIN" "${OOCC_BUILD}/oofsbin/OOFS.lbl" "${OOCC_BUILD}/oofsbin/OOFS.map"
    COMMAND ${OOCC_ENV} sh "${OOCC_SH}" oofs "${OOFS_SRC}" "${OOCC_BUILD}/oofsbin"
    DEPENDS ${FS_SOURCES} "${OODOS_ROOT}/oodos2/include/os.h" "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
    COMMENT "OOFS.BIN by oocc (large model, -O)"
    VERBATIM)
set(CARD_OOFSBIN "${OOCC_BUILD}/oofsbin/OOFS.BIN")
set(CARD_OOFSSYM "${OOCC_BUILD}/oofsbin/OOFS.lbl")
add_custom_target(oo2_oofsbin ALL DEPENDS "${CARD_OOFSBIN}")
message(STATUS "oocc ${OOCC_PIN} (tools/toolchain/oocc.sh)")

# (OODOS 2.6) OOFS.BIN's CRCs, in 65C816 assembly (oodos2/fs/crc.s), run in the package's 65816 core against the
# host's liboofs, the C they replace.
add_executable(test_oo2_crc test_oo2_crc.cpp)
add_dependencies(test_oo2_crc oo2_oofsbin)
target_link_libraries(test_oo2_crc PRIVATE ooe::test_api oofs_host)
target_compile_options(test_oo2_crc PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_crc PRIVATE OODOS_OOFS_BIN="${CARD_OOFSBIN}" OODOS_OOFS_LBL="${CARD_OOFSSYM}")
add_test(NAME oo2_crc COMMAND test_oo2_crc)

# ---- the programs: each a .816 ----------------------------------------------------------------------------------
# oo2_asm816(NAME SOURCE): progs/SOURCE by oocc's ca65, NAME.816 written by its ld65 (oocc.sh asm816) by prog1.cfg:
# one segment, code, constants, data and BSS in a bank (the data bank the program's own), and, if the program has a
# BUF segment, a second, a bank of zeroes in no file. (S7's ASM.816 is linked by prog816.cfg instead, below.) Built
# after os.lib, as the C programs are, so that oocc is built once before them.
function(oo2_asm816 name source)
    add_custom_command(
        OUTPUT "${PROGS_BUILD}/${name}.816"
        COMMAND ${OOCC_ENV} sh "${OOCC_SH}" asm816 "${PROGS_BUILD}/${name}/${name}.816" "${PROGS_DIR}/prog1.cfg"
                "${PROGS_DIR}/${source}" -I "${OODOS_ROOT}/oodos2/include" -I "${PROGS_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/${name}/${name}.816" "${PROGS_BUILD}/${name}.816"
        DEPENDS "${PROGS_DIR}/${source}" "${PROGS_DIR}/prog1.cfg" "${PROGS_DIR}/say_at.inc"
                "${OODOS_ROOT}/oodos2/include/os.inc" "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
        COMMENT "${name}.816, a test program in ca65 (oocc's ca65 and ld65)"
        VERBATIM)
endfunction()
# oo2_c816(NAME SOURCE... [-far FAR...] [-stack BYTES]): a .816 in C, by oocc's cl65 -t oodos -O (oocc.sh prog816, with
# os.lib built once, below: -far's files in a second code segment; -stack its header's stack, oocc's 4 KB without it).
add_custom_command(
    OUTPUT "${OOCC_BUILD}/oslib/os.lib"
    COMMAND ${OOCC_ENV} sh "${OOCC_SH}" oslib "${OOCC_BUILD}/oslib"
    DEPENDS ${OSLIB_SOURCES} "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
    COMMENT "os.lib, OODOS 2.x's C wrappers, by oocc"
    VERBATIM)
add_custom_target(oo2_oslib DEPENDS "${OOCC_BUILD}/oslib/os.lib")
function(oo2_c816 name)
    set(deps)
    set(value FALSE)
    foreach(f ${ARGN})
        if(value)
            set(value FALSE) # (-stack's bytes: not a file)
        elseif(f STREQUAL "-stack")
            set(value TRUE)
        elseif(NOT f MATCHES "^-")
            list(APPEND deps "${f}")
        endif()
    endforeach()
    add_custom_command(
        OUTPUT "${PROGS_BUILD}/${name}.816"
        COMMAND ${CMAKE_COMMAND} -E env "OSLIB=${OOCC_BUILD}/oslib/os.lib" ${OOCC_ENV_VARS}
                sh "${OOCC_SH}" prog816 "${PROGS_BUILD}/${name}" ${name} ${ARGN}
        COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/${name}/${name}.816" "${PROGS_BUILD}/${name}.816"
        DEPENDS ${deps} "${OOCC_BUILD}/oslib/os.lib" "${OODOS_ROOT}/oodos2/lib/Makefile" "${OOCC_SH}"
                "${OOCC_BUILD}/pin.txt"
        COMMENT "${name}.816, in C (oocc's cl65 -t oodos -O)"
        VERBATIM)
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
oo2_asm816(BLKT blkt.s)
oo2_c816(CTEST "${PROGS_DIR}/ctest.c")
oo2_c816(FSTEST "${PROGS_DIR}/fstest.c")
oo2_c816(LAUNCH "${PROGS_DIR}/launch.c")
oo2_c816(VIDT "${PROGS_DIR}/vidt.c")
oo2_c816(SNDT "${PROGS_DIR}/sndt.c")
oo2_c816(TWO "${PROGS_DIR}/two.c" -far "${PROGS_DIR}/two_far.c")
oo2_c816(DEVT "${PROGS_DIR}/devt.c")
oo2_c816(MEMT "${PROGS_DIR}/memt.c")
# (P3, hw/future/sched.md's tests) SPIN.816 (BRA * for ever), LETTER.816 (a letter printed with a busy loop between)
# and STRESS.816 (the kernel-lock stress's first form), which the launcher starts beside each other (STRESS in
# test_oo2_io's and test_oo2_wait's stresses).
oo2_asm816(SPIN spin.s)
oo2_c816(LETTER "${PROGS_DIR}/letter.c")
oo2_c816(STRESS "${PROGS_DIR}/stress.c")
# (P6b, hw/future/p6.md, section 8) LINES.816 (long lines, whole, beside each other; without end, the background
# printer) and ECHO.816 (keys echoed), test_oo2_wait's.
oo2_c816(LINES "${PROGS_DIR}/lines.c")
oo2_c816(ECHO "${PROGS_DIR}/echo.c")
# (2.11, oodos issue 91) TERMT.816: the console's escape codes, test_oo2_call's.
oo2_c816(TERMT "${PROGS_DIR}/termt.c")
# (2.14, oodos issue 169) DBGT.816: the debug channel, test_oo2_debug's.
oo2_c816(DBGT "${PROGS_DIR}/dbgt.c")
# (P6c) CARDW.816: the video and sound cards' calls by a script (their locks, replies and loads asleep, the bell during
# a load), test_oo2_wait's.
oo2_c816(CARDW "${PROGS_DIR}/cardw.c")
# (P8) STDT.816: the standard streams, test_oo2_redir's.
oo2_c816(STDT "${PROGS_DIR}/stdt.c")
# (P5) COPYT.816: files read, copied and checked, timed, and the file stress (test_oo2_io).
oo2_c816(COPYT "${PROGS_DIR}/copyt.c")
# (OOShell 12, hw/future/command-output.md) ATTR.816: three attribute items set on a file, for test_oo2_shell's INFO.
oo2_c816(ATTR "${PROGS_DIR}/attr.c")
# (OODOS 2.9, the font manager) FNTT.816: group $05's calls from C, test_oo2_font's.
oo2_c816(FNTT "${PROGS_DIR}/fntt.c")
# (OODOS 2.14, oodos issue 13) APT.816: group $15 from C and the OO-AP's registers as a holder drives them, its timed
# path in assembly (aptreg.s), test_oo2_ooap's.
oo2_c816(APT "${PROGS_DIR}/apt.c" "${PROGS_DIR}/aptreg.s")
# (OODOS 2.14, oodos issue 40) ENVT.816: a program's path and its environment (group $04's interface 4), test_oo2_run's.
oo2_c816(ENVT "${PROGS_DIR}/envt.c")
# (OODOS 2.17, oodos issue 264) THTEST.816: threads in one program (group $04's interface 5), test_oo2_threads's.
oo2_c816(THTEST "${PROGS_DIR}/thtest.c" "${PROGS_DIR}/thtrap.s")
# The shell, with its stack as the card's (oodos2/Makefile's SHELL_STACK: 1 KB from OODOS 2.6).
set(SHELL_DIR "${OODOS_ROOT}/oodos2/shell")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${OODOS_ROOT}/oodos2/Makefile")
file(STRINGS "${OODOS_ROOT}/oodos2/Makefile" SHELL_STACK_LINE REGEX "^SHELL_STACK := [0-9]+$")
string(REGEX REPLACE "^SHELL_STACK := " "" SHELL_STACK "${SHELL_STACK_LINE}")
if(NOT SHELL_STACK)
    message(FATAL_ERROR "no SHELL_STACK in oodos2/Makefile")
endif()
set(CMDS_DIR "${OODOS_ROOT}/oodos2/cmds")
oo2_c816(SHELL "${SHELL_DIR}/shell.h" "${CMDS_DIR}/cmd.h" "${SHELL_DIR}/shell.c" "${SHELL_DIR}/cmds.c"
         "${SHELL_DIR}/tab.c" "${SHELL_DIR}/uptime.c" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/path.c" -stack ${SHELL_STACK})
# (OODOS 2.8, hw/future/shell-programs.md, milestone 2) The shell's commands that are programs, oodos2/cmds, with the
# shell's stack (1 KB): every card mksyscard.py makes here carries them in /System/Commands (SYSCARD_ARGS, below), as
# `make -C oodos2 card` does, RENAME.816 as MOVE.816 again; and HELP (hw/future/help-system.md, milestone 1), with
# the system's help, OODOS.HLP, in /System/Help. CMDS is their names; each one's sources follow.
set(CMD_FILES "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/files.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/files.c")
set(CMD_COPY "${CMDS_DIR}/tree.h" "${CMDS_DIR}/tree.c")
set(CMD_DEL "${CMDS_DIR}/tree.h" "${CMDS_DIR}/deltree.c")
oo2_c816(MKDIR "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/mkdir.c" -stack ${SHELL_STACK})
oo2_c816(DIR ${CMD_FILES} "${CMDS_DIR}/pager.c" "${CMDS_DIR}/dir.c" -stack ${SHELL_STACK})
oo2_c816(COPY ${CMD_FILES} ${CMD_COPY} "${CMDS_DIR}/copy.c" -stack ${SHELL_STACK})
oo2_c816(DELETE ${CMD_FILES} ${CMD_DEL} "${CMDS_DIR}/delete.c" -stack ${SHELL_STACK})
oo2_c816(MOVE ${CMD_FILES} ${CMD_COPY} "${CMDS_DIR}/deltree.c" "${CMDS_DIR}/self.c" "${CMDS_DIR}/move.c"
         -stack ${SHELL_STACK})
# (OODOS 2.9, milestone 2) HELP's full screen, helpview.c, on D-Flat's port layer alone: its screen and input files.
oo2_c816(HELP ${CMD_FILES} "${CMDS_DIR}/path.c" "${CMDS_DIR}/pager.c" "${CMDS_DIR}/help.h" "${CMDS_DIR}/help.c" "${CMDS_DIR}/helpview.c"
         "${OODOS_ROOT}/oodos2/dflat/port/oo2screen.c" "${OODOS_ROOT}/oodos2/dflat/port/oo2input.c"
         "${OODOS_ROOT}/oodos2/dflat/port/oo2vt.h"
         "${OODOS_ROOT}/oodos2/dflat/port/oo2cell.s" "${OODOS_ROOT}/oodos2/dflat/port/oo2port.h"
         "${OODOS_ROOT}/oodos2/dflat/keys.h" -far "${OODOS_ROOT}/oodos2/dflat/port/oo2vt.c" -stack ${SHELL_STACK})
# (milestone 3) DATE (TIME.816 the same file again), MOUNT, TYPE, INFO, SETTYPE, KILL and TREE.
oo2_c816(DATE "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/self.c" "${CMDS_DIR}/date.c" -stack ${SHELL_STACK})
oo2_c816(MOUNT "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/mount.c" -stack ${SHELL_STACK})
oo2_c816(TYPE ${CMD_FILES} "${CMDS_DIR}/type.c" -stack ${SHELL_STACK})
oo2_c816(INFO ${CMD_FILES} "${CMDS_DIR}/info.c" -stack ${SHELL_STACK})
oo2_c816(SETTYPE "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/settype.c" -stack ${SHELL_STACK})
oo2_c816(KILL "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/kill.c" -stack ${SHELL_STACK})
oo2_c816(TREE ${CMD_FILES} "${CMDS_DIR}/treecmd.c" -stack ${SHELL_STACK})
# (milestone 4) ZIP and UNZIP: our DEFLATE (zcodec.h: deflate.c, inflate.c), its hot loops in assembly (zcrc.s, zdef.s,
# zinf.s; zcore.c is the same in C, the host's: test_oo2_zip).
set(CMD_ZCODEC "${CMDS_DIR}/zcodec.h" "${CMDS_DIR}/zipfmt.h" "${CMDS_DIR}/ztables.c" "${CMDS_DIR}/zcrc.s")
oo2_c816(ZIP ${CMD_FILES} ${CMD_ZCODEC} "${CMDS_DIR}/deflate.c" "${CMDS_DIR}/zdef.s" "${CMDS_DIR}/zip.c"
         -stack ${SHELL_STACK})
oo2_c816(UNZIP ${CMD_FILES} ${CMD_ZCODEC} "${CMDS_DIR}/inflate.c" "${CMDS_DIR}/zinf.s" "${CMDS_DIR}/unzip.c"
         -stack ${SHELL_STACK})
# (OODOS 2.9, hw/future/font-manager.md, milestones 1 and 2) FONT, the fonts in /System/Fonts listed and chosen, and
# FONTS, their demonstration.
oo2_c816(FONT "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/font.c" -stack ${SHELL_STACK})
oo2_c816(FONTS "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/fonts.c" -stack ${SHELL_STACK})
# (OODOS 2.10, oodos issue 32) CARDS, the cards and their firmware.
oo2_c816(CARDS "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/cards.c" -stack ${SHELL_STACK})
# (OODOS 2.12, oodos issue 121) MODE, the console's screen mode.
oo2_c816(MODE "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/mode.c" -stack ${SHELL_STACK})
# (OODOS 2.14, oodos issue 169) DEBUG, the debug channel's setting.
oo2_c816(DEBUG "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/debug.c" -stack ${SHELL_STACK})
# (OODOS 2.14, oodos issue 179) VIEW, a picture shown as a sixel image.
oo2_c816(VIEW ${CMD_FILES} "${CMDS_DIR}/view.c" -stack ${SHELL_STACK})
# (OODOS 2.16, oodos issue 261) BENCH, the benchmark: its kernels in benchk.c, and (2.18, oodos issue 264) again in
# benchk2.c for its second thread.
oo2_c816(BENCH "${CMDS_DIR}/cmd.h" "${CMDS_DIR}/cmd.c" "${CMDS_DIR}/benchk.h" "${CMDS_DIR}/benchk.c"
         "${CMDS_DIR}/benchk2.c" "${CMDS_DIR}/bench.c" -stack ${SHELL_STACK})
# (OODOS 2.17, oodos issue 269) PLAY, a sound file played on the sound card.
oo2_c816(PLAY ${CMD_FILES} "${CMDS_DIR}/play.c" -stack ${SHELL_STACK})
set(CMDS DIR COPY DELETE MOVE MKDIR HELP DATE MOUNT TYPE INFO SETTYPE KILL TREE ZIP UNZIP FONT FONTS CARDS MODE DEBUG
         VIEW BENCH PLAY)
# OODOS.HLP, as oodos2/Makefile makes it: the User's Guide's chapters 1-4 by tools/ug2help.py, then mkhelp.py.
file(GLOB UG2_HELP_MD CONFIGURE_DEPENDS "${OODOS_ROOT}/docs/oodos2-users-guide/0[1-4]-*.md")
set(OODOS_HLP "${PROGS_BUILD}/help/OODOS.HLP")
add_custom_command(
    OUTPUT "${OODOS_HLP}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}/help"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/ug2help.py" --book "${OODOS_ROOT}/docs/oodos2-users-guide"
            "${PROGS_BUILD}/help/OODOS.TXT"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/oodos2/dflat/mkhelp.py" --book OODOS --start contents
            "${PROGS_BUILD}/help/OODOS.TXT" "${OODOS_HLP}"
    DEPENDS ${UG2_HELP_MD} "${OODOS_ROOT}/tools/ug2help.py" "${OODOS_ROOT}/oodos2/dflat/mkhelp.py"
    COMMENT "OODOS.HLP, the system's help, from the User's Guide's chapters 1-4"
    VERBATIM)
add_custom_command(
    OUTPUT "${PROGS_BUILD}/ASM.816"
    COMMAND ${OOCC_ENV} sh "${OOCC_SH}" asm816 "${PROGS_BUILD}/asm816/ASM.816" "${PROGS_DIR}/prog816.cfg"
            "${PROGS_DIR}/asm816.s" -I "${OODOS_ROOT}/oodos2/include"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/asm816/ASM.816" "${PROGS_BUILD}/ASM.816"
    DEPENDS "${PROGS_DIR}/asm816.s" "${PROGS_DIR}/prog816.cfg" "${OODOS_ROOT}/oodos2/include/os.inc" "${OOCC_SH}"
            "${OOCC_BUILD}/pin.txt"
    COMMENT "ASM.816, S7's program in ca65 (oocc's ca65 and ld65)"
    VERBATIM)
set(PROGS HELLO KEYS CLK BLKT CTEST FSTEST LAUNCH TWO SHELL ASM DEVT VIDT SNDT MEMT SPIN LETTER STRESS COPYT LINES
          ECHO CARDW STDT ATTR FNTT TERMT DBGT APT ENVT THTEST ${CMDS})
list(TRANSFORM PROGS PREPEND "${PROGS_BUILD}/")
list(TRANSFORM PROGS APPEND ".816")
# (OODOS 2.9, the font manager) /System/Fonts, as oodos2/Makefile's card has it: oodos2/fonts/card.txt's fonts, each
# family's folder (its PSF2 files, its licence and ABOUT.TXT, whose Licence: line FONT shows) made in FONTS_BUILD by
# tools/mkfonts.py, for mksyscard.py's --fonts. The tests read a font's file there as FONTS_BUILD/<family>/<W>x<H>.PSF.
set(FONTS_DIR "${OODOS_ROOT}/oodos2/fonts")
set(FONTS_BUILD "${PROGS_BUILD}/fonts")
file(GLOB FONT_SOURCES CONFIGURE_DEPENDS "${FONTS_DIR}/*/*")
add_custom_command(
    OUTPUT "${PROGS_BUILD}/fonts.made"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkfonts.py" "${FONTS_DIR}/card.txt" "${FONTS_BUILD}"
    COMMAND ${CMAKE_COMMAND} -E touch "${PROGS_BUILD}/fonts.made"
    DEPENDS "${OODOS_ROOT}/tools/mkfonts.py" "${OODOS_ROOT}/tools/oo2font.py" "${FONTS_DIR}/card.txt" ${FONT_SOURCES}
            "${OODOS_ROOT}/oo2/font/vga8x16.bin" "${OODOS_ROOT}/oo2/font/LICENSE-CC-BY-SA-4.0.txt"
    COMMENT "/System/Fonts, by tools/mkfonts.py"
    VERBATIM)
add_custom_target(oo2_progs ALL DEPENDS ${PROGS} "${OODOS_HLP}" "${PROGS_BUILD}/fonts.made")
add_dependencies(oo2_progs oo2_oslib)    # (os.lib made once, before the programs that link it)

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
            "${READ816}" "${FS_IMAGES}/APPS.IMG" "${PROGS_BUILD}/TWO.816" "${PROGS_BUILD}/ASM.816"
            "${PROGS_BUILD}/bad816"
    DEPENDS mkfs.oofs oofs.tool "${PROGS_DIR}/mkapps.py" "${READ816}" "${PROGS_BUILD}/TWO.816" "${PROGS_BUILD}/ASM.816"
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
# Each by tools/mksyscard.py (but nosys.img, by mkcard.py), with the kernel, (2.11) TERM.BIN and OOFS.BIN:
#   progcard.img  the earlier stages' card: the shell, the default Startup, and in /System/Commands HELLO, CTEST, KEYS,
#                 CLK, BLKT, FSTEST, LAUNCH, (S12a) DEVT, (S12b) VIDT, (S12c) SNDT, (S12f) MEMT and (P3) SPIN, LETTER and STRESS, (P6b) LINES and ECHO, (P6c) CARDW, (2.9) FNTT, (2.11) TERMT, (2.14) DBGT and (oodos issue 40) ENVT, the bundle ENVB.APP (ENVT as its COMMAND.816) and ENVT again in SYSTEM:/Tools; in the FAT root DISK.IMG, S6's volumes (V0.IMG among them)
#                 and APPS.IMG, and (S12e) S9's BLANKR.IMG, a CP/M volume for SNDT's loads from files; (2.14, oodos
#                 issue 96) in SYSTEM.OOF's root BLOCKS.SIX and OVER.TXT, (oodos issue 195) REPS.SIX, and (oodos
#                 issue 181) HLS.SIX and HLSRGB.SIX (sixel/)
#   syscard.img   S8's: SYSTEM.OOF with the shell, ASM.816, the bundle TOOL.APP (ASM.816 as its COMMAND.816) and
#                 (OOShell 12) ATTR.816 in /System/Commands, and progs/startup.txt as /System/Startup, which mounts APPS.OOF (S7's APPS.IMG,
#                 in the FAT root) as APPS:
#   defcard.img   the card `make -C oodos2 card` makes: the shell, the default Startup, no commands
#   nosys.img     BOOT.BIN, TERM.BIN and OOFS.BIN, no SYSTEM.OOF
#   cpmcard.img   S9's: the shell, the default Startup, FSTEST in /System/Commands, and the CP/M images in the FAT
#                 root
#   dbgcard.img   (2.14, oodos issue 169) test_oo2_debug's: the shell, DBGT in /System/Commands, and progs/dbgstart.txt
#                 as /System/Startup, which sets the debug channel to COM1 at trace
#   apcard.img    (OODOS 2.14) test_oo2_ooap's: the shell, the default Startup, APT in /System/Commands
#   logocard.img  (OODOS 2.14, oodos issue 186) test_oo2_sixel's boot plates: the shell, the default Startup, and
#                 /System/LOGO.SIX, the card's plate (oodos2/card/logo.six), as `make -C oodos2 card` puts it
#   logooff.img   the same with progs/logooff.txt as /System/Startup: LOGO OFF
#   logoapps.img  (OODOS 2.14.1, oodos issue 246) logocard.img's with VIDT and EDIT.APP in /System/Commands
#   viewcard.img  (OODOS 2.14, oodos issue 179) test_oo2_view's: the shell, the default Startup, and in SYSTEM.OOF's
#                 root the pictures view/mkview.py makes (BMPs, a sixel image, and files VIEW refuses)
#   playcard.img  (OODOS 2.17, oodos issue 269) test_oo2_play's: the shell, the default Startup, and in SYSTEM.OOF's
#                 root the sound files play/mkplay.py makes (a WAV, an MP3, a SID tune, a MOD, and files PLAY refuses),
#                 and DEVT in /System/Commands, to open the input device beside a PLAY in the background
#   envcard.img   (OODOS 2.16, oodos issue 212) test_oo2_shell's SET: the shell, progs/environment.txt as
#                 /System/Environment, progs/envstart.txt as /System/Startup, and ENVT, (oodos#214) ASM and TOOL.APP
#                 in /System/Commands
#   iocard.img    (P5) test_oo2_io's: the shell, the default Startup, LAUNCH, SPIN, LETTER, STRESS, COPYT and (P6b,
#                 test_oo2_wait's stress) LINES and (P6c) CARDW in /System/Commands, and IO.IMG in the FAT root
#   card128.img   (OODOS 2.16, oodos issue 254) test_oo2_fs's card_128mb: FSTEST in /System/Commands, and in the FAT
#                 root PAD.BIN (112 MB of zeros) and WORK.IMG after it, near the 128 MB card's end
# (oodos issue 254) Every card is at least 128 MB, 32,768 clusters of 4 KB (tools/mkcard.py), written sparse: on the
# disk each takes about what its files do, and a test that reads one into memory (fs_rig.h's Fs) holds 128 MB.
set(MKSYSCARD "${OODOS_ROOT}/tools/mksyscard.py")
set(CARD_SHELL "${PROGS_BUILD}/SHELL.816")
set(SYSCARD_DEPS mkfs.oofs oofs.tool "${MKSYSCARD}" "${OODOS_ROOT}/tools/mkcard.py" "${KERNEL_BUILD}/BOOT.BIN"
                 "${KERNEL_BUILD}/TERM.BIN" "${CARD_OOFSBIN}" "${CARD_SHELL}")
set(SYSCARD_ARGS --mkfs $<TARGET_FILE:mkfs.oofs> --oofs $<TARGET_FILE:oofs.tool> --boot "${KERNEL_BUILD}/BOOT.BIN"
                 --term "${KERNEL_BUILD}/TERM.BIN" --oofsbin "${CARD_OOFSBIN}" --shell "${CARD_SHELL}")
foreach(c ${CMDS})
    list(APPEND SYSCARD_DEPS "${PROGS_BUILD}/${c}.816")
    list(APPEND SYSCARD_ARGS --command "${c}.816=${PROGS_BUILD}/${c}.816")
endforeach()
list(APPEND SYSCARD_ARGS --command "RENAME.816=${PROGS_BUILD}/MOVE.816" --command "TIME.816=${PROGS_BUILD}/DATE.816"
                         --data "System/Help/OODOS.HLP=${OODOS_HLP}")
list(APPEND SYSCARD_DEPS "${OODOS_HLP}")
list(APPEND SYSCARD_ARGS --fonts "${FONTS_BUILD}")    # (every card's, as the card make -C oodos2 card makes)
list(APPEND SYSCARD_DEPS "${PROGS_BUILD}/fonts.made")
set(PROGCARD_ARGS)
foreach(p HELLO CTEST KEYS CLK BLKT FSTEST LAUNCH DEVT VIDT SNDT MEMT SPIN LETTER STRESS LINES ECHO CARDW STDT FNTT TERMT
          DBGT ENVT THTEST)
    list(APPEND PROGCARD_ARGS --command "${p}.816=${PROGS_BUILD}/${p}.816")
endforeach()
foreach(i DISK CAT FILES EMPTY V0 WORK SMALL APPS)
    list(APPEND PROGCARD_ARGS --file "${i}.IMG=${FS_IMAGES}/${i}.IMG")
endforeach()
list(APPEND PROGCARD_ARGS --file "BLANKR.IMG=${CPM_IMAGES_BUILD}/BLANKR.IMG")
# (2.14, oodos issue 40) test_oo2_run's paths: ENVT.816 in SYSTEM:/Tools too, and as the bundle ENVB.APP's COMMAND.816
# in /System/Commands
list(APPEND PROGCARD_ARGS --data "Tools/ENVT.816=${PROGS_BUILD}/ENVT.816" --command "ENVB.APP=${PROGS_BUILD}/ENVB.APP")
# (2.14, oodos issue 96) test_oo2_sixel's image and text, in SYSTEM.OOF's root (sixel/README.md says how they were made)
set(SIXEL_FILES "${CMAKE_CURRENT_SOURCE_DIR}/sixel/blocks.six" "${CMAKE_CURRENT_SOURCE_DIR}/sixel/over.txt"
                "${CMAKE_CURRENT_SOURCE_DIR}/sixel/reps.six" "${CMAKE_CURRENT_SOURCE_DIR}/sixel/hls.six"
                "${CMAKE_CURRENT_SOURCE_DIR}/sixel/hlsrgb.six")
list(APPEND PROGCARD_ARGS --data "BLOCKS.SIX=${CMAKE_CURRENT_SOURCE_DIR}/sixel/blocks.six"
                          --data "OVER.TXT=${CMAKE_CURRENT_SOURCE_DIR}/sixel/over.txt"
                          --data "REPS.SIX=${CMAKE_CURRENT_SOURCE_DIR}/sixel/reps.six"
                          --data "HLS.SIX=${CMAKE_CURRENT_SOURCE_DIR}/sixel/hls.six"
                          --data "HLSRGB.SIX=${CMAKE_CURRENT_SOURCE_DIR}/sixel/hlsrgb.six")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/progcard.img"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}/ENVB.APP"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/ENVT.816" "${PROGS_BUILD}/ENVB.APP/COMMAND.816"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} ${PROGCARD_ARGS}
            "${CMAKE_CURRENT_BINARY_DIR}/progcard.img"
    DEPENDS ${SYSCARD_DEPS} ${PROGS} ${IMAGES} "${CPM_IMAGES_BUILD}/BLANKR.IMG" ${SIXEL_FILES}
    COMMENT "the earlier stages' card: the shell, their programs, their volumes"
    VERBATIM)
# (OODOS 2.18, oodos issue 272) beside APT: APTB.APP, APT as a bundle with an overlay inside it (the emulator's copy of
# ooap's example overlay, at its pin), and a level's data for AP_FLOAD (any file of some pieces: the OO-AP's bank 0
# image as the emulator vendors it).
load_cache("${ooe-6502_DIR}" READ_WITH_PREFIX OOE_ CMAKE_HOME_DIRECTORY) # (the emulator's source, as for the kit)
set(OOAP_EXAMPLE_MC "${OOE_CMAKE_HOME_DIRECTORY}/test/host/ooap_traces/example.mc")
set(OOAP_LEVEL "${OOE_CMAKE_HOME_DIRECTORY}/ooap/0.7/ap.mc")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/apcard.img"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}/APTB.APP"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/APT.816" "${PROGS_BUILD}/APTB.APP/COMMAND.816"
    COMMAND ${CMAKE_COMMAND} -E copy "${OOAP_EXAMPLE_MC}" "${PROGS_BUILD}/APTB.APP/EXAMPLE.MC"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --command "APT.816=${PROGS_BUILD}/APT.816"
            --command "APTB.APP=${PROGS_BUILD}/APTB.APP" --data "Ooap/LEVEL.BIN=${OOAP_LEVEL}"
            "${CMAKE_CURRENT_BINARY_DIR}/apcard.img"
    DEPENDS ${SYSCARD_DEPS} "${PROGS_BUILD}/APT.816" "${OOAP_EXAMPLE_MC}" "${OOAP_LEVEL}"
    COMMENT "2.14's card: the shell and APT (2.18: APTB.APP and a level)"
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
            --command "ATTR.816=${PROGS_BUILD}/ATTR.816"
            --file "APPS.OOF=${FS_IMAGES}/APPS.IMG" --sysoof "${CMAKE_CURRENT_BINARY_DIR}/SYSTEM.OOF"
            "${CMAKE_CURRENT_BINARY_DIR}/syscard.img"
    DEPENDS ${SYSCARD_DEPS} "${PROGS_BUILD}/ASM.816" "${PROGS_BUILD}/ATTR.816" "${FS_IMAGES}/APPS.IMG"
            "${PROGS_DIR}/startup.txt"
    COMMENT "S8's card: the kernel, OOFS.BIN, SYSTEM.OOF (the shell, commands, Startup) and APPS.OOF"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/envcard.img" # (test_oo2_shell's)
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --environment "${PROGS_DIR}/environment.txt"
            --startup "${PROGS_DIR}/envstart.txt" --command "ENVT.816=${PROGS_BUILD}/ENVT.816"
            --command "ASM.816=${PROGS_BUILD}/ASM.816" --command "TOOL.APP=${PROGS_BUILD}/TOOL.APP"
            "${CMAKE_CURRENT_BINARY_DIR}/envcard.img"
    DEPENDS ${SYSCARD_DEPS} "${PROGS_BUILD}/ENVT.816" "${PROGS_DIR}/environment.txt" "${PROGS_DIR}/envstart.txt"
            "${CMAKE_CURRENT_BINARY_DIR}/syscard.img" # (TOOL.APP, made by syscard.img's command)
    COMMENT "(2.16) SET's card: an Environment file, ENVT, and (oodos#214) ASM and TOOL.APP"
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
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN" "TERM.BIN=${KERNEL_BUILD}/TERM.BIN" "OOFS.BIN=${CARD_OOFSBIN}"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${KERNEL_BUILD}/TERM.BIN" "${CARD_OOFSBIN}" "${OODOS_ROOT}/tools/mkcard.py"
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
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/dbgcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --startup "${PROGS_DIR}/dbgstart.txt"
            --command "DBGT.816=${PROGS_BUILD}/DBGT.816" "${CMAKE_CURRENT_BINARY_DIR}/dbgcard.img"
    DEPENDS ${SYSCARD_DEPS} "${PROGS_BUILD}/DBGT.816" "${PROGS_DIR}/dbgstart.txt"
    COMMENT "(2.14) the debug channel's card: DEBUG COM1 TRACE in its Startup"
    VERBATIM)
# (OODOS 2.14, oodos issue 186) the boot's plates: the card's plate as /System/LOGO.SIX, with the default Startup and
# with LOGO OFF in it.
set(LOGO_SIX "${OODOS_ROOT}/oodos2/card/logo.six")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/logocard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --data "System/LOGO.SIX=${LOGO_SIX}"
            "${CMAKE_CURRENT_BINARY_DIR}/logocard.img"
    DEPENDS ${SYSCARD_DEPS} "${LOGO_SIX}"
    COMMENT "(2.14) the boot plates' card: LOGO.SIX"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/logooff.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --data "System/LOGO.SIX=${LOGO_SIX}"
            --startup "${PROGS_DIR}/logooff.txt" "${CMAKE_CURRENT_BINARY_DIR}/logooff.img"
    DEPENDS ${SYSCARD_DEPS} "${LOGO_SIX}" "${PROGS_DIR}/logooff.txt"
    COMMENT "(2.14) the boot plates' card with LOGO OFF in its Startup"
    VERBATIM)
# (OODOS 2.14, oodos issue 179) test_oo2_view's pictures, made by view/mkview.py (it says what each is), each with its
# NAME.REF beside it in VIEW_BUILD, which the test reads; the pictures go in viewcard.img's root.
set(VIEW_BUILD "${PROGS_BUILD}/view")
set(VIEW_FILES P1.BMP P4.BMP P8.BMP P24.BMP P24T.BMP P32.BMP OS2.BMP PIC.SIX WIDE.BMP NOTE.TXT RLE.BMP SHORT.BMP)
set(VIEW_OUTPUTS)
set(VIEWCARD_ARGS)
foreach(f ${VIEW_FILES})
    list(APPEND VIEW_OUTPUTS "${VIEW_BUILD}/${f}")
    list(APPEND VIEWCARD_ARGS --data "${f}=${VIEW_BUILD}/${f}")
endforeach()
add_custom_command(
    OUTPUT ${VIEW_OUTPUTS}
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/view/mkview.py" "${VIEW_BUILD}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/view/mkview.py"
    COMMENT "(2.14) VIEW's pictures and their references, by view/mkview.py"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/viewcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} ${VIEWCARD_ARGS}
            "${CMAKE_CURRENT_BINARY_DIR}/viewcard.img"
    DEPENDS ${SYSCARD_DEPS} ${VIEW_OUTPUTS}
    COMMENT "(2.14) VIEW's card: its pictures"
    VERBATIM)
# (OODOS 2.17, oodos issue 269) test_oo2_play's sound files, made by play/mkplay.py (it says what each is), in PLAY_BUILD,
# which the test reads too (TONE.PCM, TONE.WAV's frames, isn't on the card); the rest go in playcard.img's root.
set(PLAY_BUILD "${PROGS_BUILD}/play")
set(PLAY_FILES TONE.WAV DEEP.WAV BAD.WAV SILENT.MP3 TUNE.SID SHORT.MOD NOTE.TXT)
set(PLAY_OUTPUTS "${PLAY_BUILD}/TONE.PCM")
set(PLAYCARD_ARGS)
foreach(f ${PLAY_FILES})
    list(APPEND PLAY_OUTPUTS "${PLAY_BUILD}/${f}")
    list(APPEND PLAYCARD_ARGS --data "${f}=${PLAY_BUILD}/${f}")
endforeach()
add_custom_command(
    OUTPUT ${PLAY_OUTPUTS}
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/play/mkplay.py" "${PLAY_BUILD}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/play/mkplay.py"
    COMMENT "(2.17) PLAY's sound files, by play/mkplay.py"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/playcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} ${PLAYCARD_ARGS}
            --command "DEVT.816=${PROGS_BUILD}/DEVT.816" "${CMAKE_CURRENT_BINARY_DIR}/playcard.img"
    DEPENDS ${SYSCARD_DEPS} ${PLAY_OUTPUTS} "${PROGS_BUILD}/DEVT.816"
    COMMENT "(2.17) PLAY's card: its sound files"
    VERBATIM)
# (OODOS 2.16, oodos issue 254) test_oo2_fs's card_128mb: the shell, FSTEST in /System/Commands, and in the FAT root
# PAD.BIN, 112 MB of zeros (a sparse file), then S6's WORK.IMG, which so lies past cluster 28,000, its sectors past
# 65,535 and 131,071: what a card of 128 MB holds near its end. mkcard.py keeps the card at 32,768 clusters.
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/card128.img"
    COMMAND "${Python3_EXECUTABLE}" -I -c "import sys; open(sys.argv[1], 'wb').truncate(int(sys.argv[2]))"
            "${CMAKE_CURRENT_BINARY_DIR}/PAD.BIN" 117440512
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --command "FSTEST.816=${PROGS_BUILD}/FSTEST.816"
            --file "PAD.BIN=${CMAKE_CURRENT_BINARY_DIR}/PAD.BIN" --file "WORK.IMG=${FS_IMAGES}/WORK.IMG"
            "${CMAKE_CURRENT_BINARY_DIR}/card128.img"
    DEPENDS ${SYSCARD_DEPS} "${PROGS_BUILD}/FSTEST.816" "${FS_IMAGES}/WORK.IMG"
    COMMENT "(2.16) the 128 MB card's test: FSTEST, PAD.BIN, then WORK.IMG near the card's end"
    VERBATIM)
add_custom_target(oo2_cards ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/progcard.img" "${CMAKE_CURRENT_BINARY_DIR}/cpmcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/syscard.img" "${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/nosys.img" "${CMAKE_CURRENT_BINARY_DIR}/iocard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/dbgcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/apcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/logocard.img" "${CMAKE_CURRENT_BINARY_DIR}/logooff.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/envcard.img" # (test_oo2_shell's)
                  "${CMAKE_CURRENT_BINARY_DIR}/viewcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/playcard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/card128.img") # (test_oo2_fs's card_128mb)
# The kernel is oo2_card's, OOFS.BIN oo2_oofsbin's, the programs oo2_progs's, the images oo2_images's: each made once.
add_dependencies(oo2_cards oo2_card oo2_oofsbin oo2_progs oo2_images oo2_cpmimages)

# (hw/future/dflat.md) D-Flat on the OO-2: DFDEMO.816 and DFEDIT.816, its demos, and dflat.lib, by oodos2/dflat's
# Makefile with oocc at OOCC_PIN (oocc.sh's build) and the os.lib above; (hw/future/edit.md) EDIT.APP, FreeDOS Edit's
# bundle, by oodos2/edit's; and dflatcard.img, the shell, both demos, EDIT.APP and ECHO.816 (DFEDIT's child) in
# /System/Commands, three text files in SYSTEM:/Docs (one with tabs, for EDIT's busy pointer), and WORK.OOF, a second
# volume with one, for DFEDIT's dialogs. All test_oo2_dflat's alone.
set(DFLAT_DIR "${OODOS_ROOT}/oodos2/dflat") # (test_oo2_dflat's)
set(DFLAT_BUILD "${PROGS_BUILD}/dflat") # (test_oo2_dflat's)
file(GLOB DFLAT_SOURCES CONFIGURE_DEPENDS "${DFLAT_DIR}/*.c" "${DFLAT_DIR}/*.h" "${DFLAT_DIR}/port/*" "${DFLAT_DIR}/demo/*") # (test_oo2_dflat's)
add_custom_command(
    OUTPUT "${DFLAT_BUILD}/DFDEMO.816" "${DFLAT_BUILD}/DFEDIT.816"
    COMMAND ${CMAKE_COMMAND} -E env ${OOCC_ENV_VARS} "${OODOS_MAKE}" -s -C "${DFLAT_DIR}" "OUT=${DFLAT_BUILD}"
            "OSLIB=${OOCC_BUILD}/oslib/os.lib"
    DEPENDS ${DFLAT_SOURCES} "${DFLAT_DIR}/Makefile" "${OOCC_BUILD}/oslib/os.lib" "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
    COMMENT "DFDEMO.816 and DFEDIT.816, D-Flat's demos, by oocc (oodos2/dflat): test_oo2_dflat's"
    VERBATIM)
set(EDIT_DIR "${OODOS_ROOT}/oodos2/edit") # (test_oo2_dflat's)
file(GLOB EDIT_SOURCES CONFIGURE_DEPENDS "${EDIT_DIR}/*") # (test_oo2_dflat's)
# (Its help, EDIT.HLP, an output too, so that a change to edit.txt alone makes the card again.) (test_oo2_dflat's)
add_custom_command(
    OUTPUT "${DFLAT_BUILD}/edit/EDIT.APP/COMMAND.816" "${DFLAT_BUILD}/edit/EDIT.APP/EDIT.HLP" # (test_oo2_dflat's)
    COMMAND ${CMAKE_COMMAND} -E env ${OOCC_ENV_VARS} "${OODOS_MAKE}" -s -C "${EDIT_DIR}" "OUT=${DFLAT_BUILD}/edit"
            "OSLIB=${OOCC_BUILD}/oslib/os.lib" "DFLAT=${DFLAT_BUILD}/dflat.lib" "PYTHON=${Python3_EXECUTABLE}"
    DEPENDS ${EDIT_SOURCES} "${DFLAT_BUILD}/DFDEMO.816" "${DFLAT_DIR}/Makefile" "${DFLAT_DIR}/mkhelp.py"
            "${OOCC_BUILD}/oslib/os.lib" "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
    COMMENT "EDIT.APP, FreeDOS Edit on D-Flat, by oocc (oodos2/edit): test_oo2_dflat's"
    VERBATIM)
# (oodos issue 100) D-Flat (its demos and dflat.lib) and EDIT.APP are each made by one target, which the cards that
# carry them (dflatcard.img, helpcard.img) depend on: a card's target that ran their commands itself would run them at
# the same moment as another card's, in a parallel build, each writing the same files.
add_custom_target(oo2_dflat DEPENDS "${DFLAT_BUILD}/DFDEMO.816" "${DFLAT_BUILD}/DFEDIT.816")
add_dependencies(oo2_dflat oo2_oslib)
add_custom_target(oo2_edit DEPENDS "${DFLAT_BUILD}/edit/EDIT.APP/COMMAND.816" "${DFLAT_BUILD}/edit/EDIT.APP/EDIT.HLP")
add_dependencies(oo2_edit oo2_dflat)
file(WRITE "${DFLAT_BUILD}/hello.txt" "Hello from the OO-2.\nD-Flat's editor read this.\n") # (test_oo2_dflat's)
file(WRITE "${DFLAT_BUILD}/inner.txt" "A file in a folder in a folder.\n") # (test_oo2_dflat's)
file(WRITE "${DFLAT_BUILD}/away.txt" "On the other volume.\n") # (test_oo2_dflat's)
# A file with tabs, large enough that EDIT is busy loading it for a while (EDIT's busy pointer). (test_oo2_dflat's)
set(DFLAT_TABS "")
foreach(n RANGE 1 640)
    string(APPEND DFLAT_TABS "${n}\tA line with a tab in it,\tand another, for EDIT to load and expand.\n")
endforeach()
file(WRITE "${DFLAT_BUILD}/tabs.txt" "${DFLAT_TABS}") # (test_oo2_dflat's)
# 200 lines, for EDIT's save in one write (test_oo2_dflat's)
set(DFLAT_LINES "") # (test_oo2_dflat's)
foreach(n RANGE 1 200) # (test_oo2_dflat's)
    string(APPEND DFLAT_LINES "Line ${n} of 200, for EDIT to save in one write, or a few.\n")
endforeach() # (test_oo2_dflat's)
file(WRITE "${DFLAT_BUILD}/lines.txt" "${DFLAT_LINES}") # (test_oo2_dflat's)
# (oodos#147) 600 lines, some 40 KB, as the P6 profile's file (oocc#88): keys typed fast at its top (test_oo2_dflat's)
set(DFLAT_LONG "") # (test_oo2_dflat's)
foreach(n RANGE 1 600) # (test_oo2_dflat's)
    string(APPEND DFLAT_LONG "Line ${n} of 600, a long file's, for keys typed fast at its top in EDIT.\n")
endforeach() # (test_oo2_dflat's)
file(WRITE "${DFLAT_BUILD}/long600.txt" "${DFLAT_LONG}") # (test_oo2_dflat's)
# (oodos#11) EDIT's wrapping: the card's NOTICE.TXT, with long lines, and a copy with its second line changed and
# longer, NOTICE.BAK, for Compare with soft wrap on. (test_oo2_dflat's)
file(READ "${OODOS_ROOT}/oodos2/card/notice.txt" DFLAT_NOTICE) # (test_oo2_dflat's)
string(REPLACE "2024-2026 Jefferson J. Hunt. Released under the MIT License."
       "2024-2026 One Off Endeavors, LLC. Released under the MIT License: see LICENSE in each repository."
       DFLAT_NOTICE_BAK "${DFLAT_NOTICE}") # (test_oo2_dflat's)
file(WRITE "${DFLAT_BUILD}/notice.txt" "${DFLAT_NOTICE}") # (test_oo2_dflat's)
file(WRITE "${DFLAT_BUILD}/notice.bak" "${DFLAT_NOTICE_BAK}") # (test_oo2_dflat's)
# (hw/future/dflat-compare.md) Compare's files: two short versions of a text, and 2,000-line texts with 10, 100 and
# every other line changed, and two of 61,440 bytes, for the time a compare takes (dflat_cmpfiles.py). (test_oo2_dflat's)
set(DFLAT_CMPFILES cmpa.txt cmpb.txt base.txt c10.txt c100.txt alt.txt big1.txt big2.txt # (test_oo2_dflat's)
    wrapa.txt wrapb.txt long.txt) # (test_oo2_dflat's; soft wrap's, oodos#11)
set(DFLAT_CMPOUT "") # (test_oo2_dflat's)
set(DFLAT_CMPARGS "") # (test_oo2_dflat's)
foreach(f ${DFLAT_CMPFILES}) # (test_oo2_dflat's)
    list(APPEND DFLAT_CMPOUT "${DFLAT_BUILD}/cmp/${f}")
    list(APPEND DFLAT_CMPARGS --data "Docs/Cmp/${f}=${DFLAT_BUILD}/cmp/${f}") # (as written, LF alone: their sizes kept)
endforeach() # (test_oo2_dflat's)
# and files at EDIT's limit on a file's size, 64,000 bytes, either side of it, in Docs/Size (CR LF as written)
set(DFLAT_SIZEFILES size61440.txt size61441.txt size63999.txt size64000.txt size64001.txt # (test_oo2_dflat's)
    tabsover.txt)
foreach(f ${DFLAT_SIZEFILES}) # (test_oo2_dflat's)
    list(APPEND DFLAT_CMPOUT "${DFLAT_BUILD}/cmp/${f}")
    list(APPEND DFLAT_CMPARGS --data "Docs/Size/${f}=${DFLAT_BUILD}/cmp/${f}")
endforeach() # (test_oo2_dflat's)
add_custom_command(
    OUTPUT ${DFLAT_CMPOUT}
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/dflat_cmpfiles.py" "${DFLAT_BUILD}/cmp"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/dflat_cmpfiles.py"
    COMMENT "Compare's files for EDIT: test_oo2_dflat's"
    VERBATIM)
add_custom_command(
    OUTPUT "${DFLAT_BUILD}/WORK.OOF"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${DFLAT_BUILD}/WORK.OOF"
    COMMAND $<TARGET_FILE:mkfs.oofs> -q -s 512K -b 1024 -n 2048 -L Work -T 2026-12-04T12:00:00 "${DFLAT_BUILD}/WORK.OOF"
    COMMAND $<TARGET_FILE:oofs.tool> "${DFLAT_BUILD}/WORK.OOF" cp "${DFLAT_BUILD}/away.txt" :away.txt
    DEPENDS mkfs.oofs oofs.tool
    COMMENT "WORK.OOF, a second volume for DFEDIT's dialogs: test_oo2_dflat's"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/dflatcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --command "DFDEMO.816=${DFLAT_BUILD}/DFDEMO.816"
            --command "DFEDIT.816=${DFLAT_BUILD}/DFEDIT.816" --text "Docs/hello.txt=${DFLAT_BUILD}/hello.txt"
            --text "Docs/Notes/inner.txt=${DFLAT_BUILD}/inner.txt" --file "WORK.OOF=${DFLAT_BUILD}/WORK.OOF"
            --text "Docs/tabs.txt=${DFLAT_BUILD}/tabs.txt" --text "Docs/lines.txt=${DFLAT_BUILD}/lines.txt"
            --text "Docs/long600.txt=${DFLAT_BUILD}/long600.txt"
            --text "Docs/NOTICE.TXT=${DFLAT_BUILD}/notice.txt" --text "Docs/NOTICE.BAK=${DFLAT_BUILD}/notice.bak"
            --command "EDIT.APP=${DFLAT_BUILD}/edit/EDIT.APP" --command "ECHO.816=${PROGS_BUILD}/ECHO.816"
            ${DFLAT_CMPARGS} --size 4M # (test_oo2_dflat's: 4 MB, for Compare's and the size files)
            "${CMAKE_CURRENT_BINARY_DIR}/dflatcard.img"
    DEPENDS ${SYSCARD_DEPS} "${DFLAT_BUILD}/DFDEMO.816" "${DFLAT_BUILD}/DFEDIT.816" "${DFLAT_BUILD}/WORK.OOF"
            "${PROGS_BUILD}/ECHO.816"
            "${DFLAT_BUILD}/edit/EDIT.APP/COMMAND.816" "${DFLAT_BUILD}/edit/EDIT.APP/EDIT.HLP" # (test_oo2_dflat's)
            "${DFLAT_BUILD}/hello.txt" "${DFLAT_BUILD}/inner.txt" "${DFLAT_BUILD}/tabs.txt" "${DFLAT_BUILD}/lines.txt"
            "${DFLAT_BUILD}/long600.txt" "${DFLAT_BUILD}/notice.txt" "${DFLAT_BUILD}/notice.bak" # (test_oo2_dflat's)
            ${DFLAT_CMPOUT} # (test_oo2_dflat's)
    COMMENT "D-Flat's card: the shell, DFDEMO, DFEDIT, EDIT.APP and their files, test_oo2_dflat's"
    VERBATIM)
add_custom_target(oo2_dflatcard DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/dflatcard.img") # test_oo2_dflat's
add_dependencies(oo2_dflatcard oo2_card oo2_oofsbin oo2_progs) # (test_oo2_dflat's: the kernel, OOFS.BIN, the shell, os.lib)
add_dependencies(oo2_dflatcard oo2_dflat oo2_edit) # (D-Flat's demos and EDIT.APP, made once: oodos issue 100)
# (OODOS 2.14.1, oodos issue 246) test_oo2_sixel's pictures after a full-screen program: logocard.img's plate at boot,
# with VIDT.816 (which holds the display and gives it back) and EDIT.APP (the second screen) in /System/Commands.
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/logoapps.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --data "System/LOGO.SIX=${LOGO_SIX}"
            --command "VIDT.816=${PROGS_BUILD}/VIDT.816" --command "EDIT.APP=${DFLAT_BUILD}/edit/EDIT.APP"
            "${CMAKE_CURRENT_BINARY_DIR}/logoapps.img"
    DEPENDS ${SYSCARD_DEPS} "${LOGO_SIX}" "${PROGS_BUILD}/VIDT.816"
            "${DFLAT_BUILD}/edit/EDIT.APP/COMMAND.816" "${DFLAT_BUILD}/edit/EDIT.APP/EDIT.HLP"
    COMMENT "(2.14.1) the boot plates' card with VIDT and EDIT.APP"
    VERBATIM)
add_custom_target(oo2_logoapps DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/logoapps.img") # test_oo2_sixel's
add_dependencies(oo2_logoapps oo2_card oo2_oofsbin oo2_progs oo2_edit)

# ---- the tests that boot progcard.img ------------------------------------------------------------------------------
# oo2_progtest(NAME [SHARES n] [SOURCE file] [DEFS...]): test_NAME.cpp (or SOURCE), booting progcard.img (and card.img for the kernel's
# console). SHARES: a slow suite as n tests, NAME_1ofn to NAME_nofn, each case in one of them (check.h's OODOS_SHARE).
# CARDS "target;target": the targets it waits for in place of oo2_cards, every card of this rig's (the CP/M images
# among them, which need cpmtools): for another repository's test that boots a card of its own (OODOS_OUTSIDE).
function(oo2_progtest name)
    cmake_parse_arguments(PARSE_ARGV 1 P "" "SHARES;SOURCE;CARDS" "")
    if(NOT P_CARDS)
        set(P_CARDS oo2_cards)
    endif()
    if(NOT P_SOURCE)
        set(P_SOURCE test_${name}.cpp)
    endif()
    add_executable(test_${name} "${P_SOURCE}")
    add_dependencies(test_${name} ${P_CARDS})
    target_link_libraries(test_${name} PRIVATE ooe::test_api)
    target_include_directories(test_${name} PRIVATE "${OODOS_ROOT}/oodos2/include" "${CMAKE_CURRENT_SOURCE_DIR}")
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

# (OODOS 2.14, oodos issue 13) the OO-AP's group, $15: the card switched on (the test API's set_ooap) and off, its
# calls by APT.816 on apcard.img, a failing card refused, and ooap's vectors at oodos2/ooap.pin through the group.
oo2_progtest(oo2_ooap OODOS_APCARD="${CMAKE_CURRENT_BINARY_DIR}/apcard.img"
             OODOS_OOAP_VECTORS="${OOAP_SRC}/vectors" OODOS_OOAP_EXAMPLE="${OOAP_EXAMPLE_MC}"
             OODOS_OOAP_LEVEL="${OOAP_LEVEL}")

# S12f: the memory group (hw/future/s12f-memory.md): MEMT.816 from the shell, its blocks and the allocator's owner
# bytes read through the rig.
oo2_progtest(oo2_memory)

# (P3) the scheduler (hw/future/sched.md): programs beside each other by LAUNCH.816's process calls, preemption,
# the foreground, the sleeps and the orphans (a fixed seed; OODOS_SEED picks another).
oo2_progtest(oo2_sched)

# (P5) the SD card's waits by interrupts and the file lock (hw/future/sched.md): on iocard.img, COPYT.816s beside each
# other on one volume, LETTER.816 in the foreground beside a reader, and the kernel-lock stress with files; fsck.oofs
# on the volume they leave (a fixed seed; OODOS_SEED picks another).
oo2_progtest(oo2_io OODOS_IOCARD="${CMAKE_CURRENT_BINARY_DIR}/iocard.img" OODOS_FSCK="$<TARGET_FILE:fsck.oofs>"
             OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/ioscratch")
add_dependencies(test_oo2_io fsck.oofs)

# (P6b) the console's and the serial waits asleep (hw/future/p6.md, section 8): LINES.816's whole lines beside each
# other, the foreground's echo beside a printer, the polled path's order, Break while a writer waits for room, a long
# SIO_WRITE through COM2's ring, the reads asleep, and P5's stress with long lines and bells (a fixed seed;
# OODOS_SEED picks another); (P6c, section 8) CARDW.816's: VOP_VSYNC and the FLOADs asleep, two cards' FLOADs at once, the bell during a
# long load, VID_INFO and SND_INFO while a holder's command waits.
oo2_progtest(oo2_wait OODOS_IOCARD="${CMAKE_CURRENT_BINARY_DIR}/iocard.img")

# (P4) the shell's jobs (hw/future/sched.md): `&`, JOBS, FG and KILL typed on the USB keyboard, with SPIN.816 and
# LETTER.816 as the jobs, what the shell says read from the screen.
oo2_progtest(oo2_jobs)

# (P8) redirection (hw/future/sched.md): the shell's `>`, `<` and the rest, with STDT.816 as the program.
oo2_progtest(oo2_redir)

# S12b: the video group and the kernel's own start of the card (hw/future/s12b-video.md): VIDT.816 from the shell,
# the frames' pixels, and the font the kernel carries: the one its build chose (CONSOLE_FONT), as the build copied it.
# (2.14, oodos issue 192) its cases about VSF_BANK and bitmap 256's WIDE boot kit oo2/0.15 (the video card's firmware
# 1.1), beside the kit the rest boot, or OO2_KIT_15 if given; (oodos issue 314) the case about a card without VSF_BANK
# boots oo2/0.14 (firmware 1.0), or OO2_KIT_14.
set(OO2_KIT_15 "${OO2_KITS}/0.15" CACHE PATH "the OO-2 kit with the video card's firmware 1.1 (ooe-6502's oo2/0.15)")
oo2_progtest(oo2_video OODOS_FONT="${KERNEL_BUILD}/console.fnt" OODOS_OO2_KIT_15="${OO2_KIT_15}"
             OODOS_OO2_KIT_14="${OO2_KIT_14}")
# (OODOS 2.9) test_oo2_font: the font manager, group $05, by FNTT.816 and FONT on progcard.img; the fonts' PSF2 files
# for their glyphs on the card.
oo2_progtest(oo2_font OODOS_FONTS_BUILD="${FONTS_BUILD}")
# (OODOS 2.10) test_oo2_scrollback: the console's scrollback (oodos issue 28), its keys on the USB keyboard at the
# shell's prompt and while LINES, KEYS and VIDT run, the view and its bar read from the card.
oo2_progtest(oo2_scrollback)

# (hw/future/dflat.md) D-Flat on the OO-2: DFDEMO.816 and DFEDIT.816 from the shell on dflatcard.img, keys and the
# mouse in, the screen's cells checked; the files DFEDIT wrote read back from the card by oofs; (OODOS 2.9) the fonts'
# PSF2 files, for a font on the card checked against its file.
oo2_progtest(oo2_dflat OODOS_DFCARD="${CMAKE_CURRENT_BINARY_DIR}/dflatcard.img" OODOS_OOFS="$<TARGET_FILE:oofs.tool>"
             OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/dflatscratch" OODOS_FONTS_BUILD="${FONTS_BUILD}")
add_dependencies(test_oo2_dflat oo2_dflatcard oofs.tool)
# (hw/future/undo.md) The edit box's log of changes, oodos2/dflat/undo.c, compiled for the host too: test_oo2_dflat's
# own test of it, a window with only the fields it uses (host/undo_host.h).
target_sources(test_oo2_dflat PRIVATE "${DFLAT_DIR}/undo.c")
set_source_files_properties("${DFLAT_DIR}/undo.c" PROPERTIES COMPILE_DEFINITIONS UNDO_HOST
                            INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/host") # (test_oo2_dflat's)
# (hw/future/dflat-compare.md) And compare.c's matching, the same way (host/compare_host.h): undo.c tells it of changes.
target_sources(test_oo2_dflat PRIVATE "${DFLAT_DIR}/compare.c")
set_source_files_properties("${DFLAT_DIR}/compare.c" PROPERTIES COMPILE_DEFINITIONS COMPARE_HOST
                            INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/host") # (test_oo2_dflat's)

# (OODOS 2.14, oodos issue 169) test_oo2_debug: the debug channel, group $06: DBGT.816's lines on COM1, COM2 and in a
# file, DEBUG's settings, drops counted, the marked form while COM1 is full-screen, and dbgcard.img's Startup.
oo2_progtest(oo2_debug OODOS_DBGCARD="${CMAKE_CURRENT_BINARY_DIR}/dbgcard.img")

# (OODOS 2.13, oodos issue 158) test_oo2_vterm: the main screen's virtual terminals, Ctrl+Alt+F1 to F4 on the USB
# keyboard, on progcard.img (LINES, VIDT) and dflatcard.img (EDIT, HELP).
oo2_progtest(oo2_vterm OODOS_DFCARD="${CMAKE_CURRENT_BINARY_DIR}/dflatcard.img")
add_dependencies(test_oo2_vterm oo2_dflatcard)

# (OODOS 2.14, oodos issue 96) test_oo2_sixel: sixel images on the main screen's terminals, by TYPE of a standard
# tool's image (sixel/blocks.six on progcard.img), checked on the card's frames; and on COM1, passed through to a far
# end (vt_model.h) that draws them; (OODOS 2.14, oodos issue 186) the boot's plates, on logocard.img and logooff.img.
oo2_progtest(oo2_sixel OODOS_LOGOCARD="${CMAKE_CURRENT_BINARY_DIR}/logocard.img"
             OODOS_LOGOOFF="${CMAKE_CURRENT_BINARY_DIR}/logooff.img"
             OODOS_LOGOAPPS="${CMAKE_CURRENT_BINARY_DIR}/logoapps.img") # ((2.14.1, oodos issue 246) after a program)
add_dependencies(test_oo2_sixel oo2_logoapps)

# (oodos issue 252, the dual-816 CPU card's K2) test_oo2_smp: OODOS on two CPUs, kit oo2/0.16 (or OO2_KIT_16) with the
# emulator's CPU 1 switch on (and off where a case says): CPU 1 started, LETTER.816 on both, the IPI, a fault on CPU 1,
# the boot's plates, and the locks with two CPUs (the K1 reviews' cases). The other suites stay on their kits.
set(OO2_KIT_16 "${OO2_KITS}/0.16" CACHE PATH "the OO-2 kit with the dual-816 CPU card (ooe-6502's oo2/0.16)")
oo2_progtest(oo2_smp OODOS_OO2_KIT_16="${OO2_KIT_16}" OODOS_LOGOCARD="${CMAKE_CURRENT_BINARY_DIR}/logocard.img")
add_dependencies(test_oo2_smp oo2_logoapps)
# (OODOS 2.17, oodos issue 264, steps T1 to T3) test_oo2_threads: threads in one program (THTEST.816), on kit oo2/0.16
# with CPU 1 on (and, for test 8, with it off and on kit oo2/0.15): a join, the program's end ending every thread, the
# limits and the process calls, a thread's children and the program's state, a detached thread freed, and (T3) the
# locks and TH_WAIT.
oo2_progtest(oo2_threads OODOS_OO2_KIT_16="${OO2_KIT_16}" OODOS_OO2_KIT_15="${OO2_KIT_15}")

# (OODOS 2.16, oodos issue 261) test_oo2_bench: BENCH on kit oo2/0.15 (OO2_KIT_15), its reference, from apcard.img (whose
# commands are every card's): every kernel run and checked, an answer altered in memory WRONG, the OO-AP's rows with the
# card and without it; and its two threads on kit oo2/0.16 (OO2_KIT_16) with CPU 1 on.
oo2_progtest(oo2_bench OODOS_OO2_KIT_15="${OO2_KIT_15}" OODOS_OO2_KIT_16="${OO2_KIT_16}"
             OODOS_APCARD="${CMAKE_CURRENT_BINARY_DIR}/apcard.img")

# (OODOS 2.14, oodos issue 179) test_oo2_view: VIEW on terminal 0, view/mkview.py's pictures on viewcard.img, each
# checked on the card's frames against its NAME.REF; and on COM1, to a far end (vt_model.h) with sixel or without.
oo2_progtest(oo2_view OODOS_VIEWCARD="${CMAKE_CURRENT_BINARY_DIR}/viewcard.img" OODOS_VIEW_DIR="${VIEW_BUILD}")

# (OODOS 2.17, oodos issue 269) test_oo2_play: PLAY on terminal 0, play/mkplay.py's files on playcard.img, each waited
# on by the card's own state: a WAV's frames against TONE.PCM, an MP3 played out, a tune's song, the card given back.
oo2_progtest(oo2_play OODOS_PLAYCARD="${CMAKE_CURRENT_BINARY_DIR}/playcard.img" OODOS_PLAY_DIR="${PLAY_BUILD}")

# (OODOS 2.14, oodos issue 159) test_oo2_com1: full-screen programs on COM1, a terminal at its far end the host's
# model of one (vt_model.h): EDIT on dflatcard.img, its file read back by oofs; HELP and Basic's IDE on helpcard.img;
# and the port's decoder of a terminal's keys (dflat/port/oo2vt.c), compiled for the host too.
# (oodos issue 214) BREAK_MS, the kernel's window for a second Break (oscall.s), read from its source: the double-Break
# test's own condition, that its two Breaks came within it.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${OODOS_ROOT}/oodos2/kernel/oscall.s")
file(STRINGS "${OODOS_ROOT}/oodos2/kernel/oscall.s" BREAK_MS_LINE REGEX "^BREAK_MS +=  *[0-9]+")
string(REGEX REPLACE "^BREAK_MS +=  *([0-9]+).*" "\\1" OODOS_BREAK_MS "${BREAK_MS_LINE}")
if(NOT OODOS_BREAK_MS)
    message(FATAL_ERROR "no BREAK_MS in oodos2/kernel/oscall.s")
endif()
oo2_progtest(oo2_com1 OODOS_DFCARD="${CMAKE_CURRENT_BINARY_DIR}/dflatcard.img"
             OODOS_HELPCARD="${CMAKE_CURRENT_BINARY_DIR}/helpcard.img" OODOS_OOFS="$<TARGET_FILE:oofs.tool>"
             OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/com1scratch" OODOS_BREAK_MS=${OODOS_BREAK_MS} SHARES 3)
add_dependencies(test_oo2_com1 oo2_dflatcard oo2_helpcard oofs.tool)
target_sources(test_oo2_com1 PRIVATE "${OODOS_ROOT}/oodos2/dflat/port/oo2vt.c")
target_include_directories(test_oo2_com1 PRIVATE "${OODOS_ROOT}/oodos2/dflat/port")

# S12c: the sound group and the kernel's own start of the card (hw/future/s12c-sound.md): SNDT.816 from the shell,
# the card's output by the test API's tap, and a boot with no sound card (the kit's machine file less its line).
oo2_progtest(oo2_sound OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}")

# S6's: the OO-2's logs and volumes against the host's (oo2_fs_host), and fsck.oofs on what the OO-2 wrote.
oo2_progtest(oo2_fs OODOS_FS_IMAGES="${FS_IMAGES}" OODOS_OOFS_SYM="${CARD_OOFSSYM}"
             OODOS_CARD128="${CMAKE_CURRENT_BINARY_DIR}/card128.img"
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
                           OODOS_ENVCARD="${CMAKE_CURRENT_BINARY_DIR}/envcard.img"
                           OODOS_NOSYS="${CMAKE_CURRENT_BINARY_DIR}/nosys.img"
                           OODOS_FONT_LIST="${FONTS_DIR}/card.txt")
add_test(NAME oo2_shell COMMAND test_oo2_shell)
# (OODOS 2.14, oodos issue 104) The card repeats: defcard.img's own command (SYSCARD_ARGS) run twice, each into a fresh
# folder, the first with no SOURCE_DATE_EPOCH and the second with mksyscard.py's own fixed time, and the two images'
# sha256 compared (cardsum.py). Guards a file on the card stamped with the time it was written, which made every
# build's checksum differ.
# Its target, test_oo2_cardsum, builds what the card is made of, as each suite's test_ target does (check.sh builds them).
add_custom_target(test_oo2_cardsum)
add_dependencies(test_oo2_cardsum oo2_cards)
add_test(NAME oo2_cardsum COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/cardsum.py"
         "${Python3_EXECUTABLE}" "${MKSYSCARD}" ${SYSCARD_ARGS})
# (OOShell 12, hw/future/command-output.md) STATUS's uptime, oodos2/shell/uptime.c, compiled for the host too: its
# forms at the day's boundary, the plurals and the milliseconds' wrap, which no run on the emulator reaches. The test
# gives it cmd.h's output.
target_sources(test_oo2_shell PRIVATE "${SHELL_DIR}/uptime.c")
set_source_files_properties("${SHELL_DIR}/uptime.c" PROPERTIES
                            INCLUDE_DIRECTORIES "${OODOS_ROOT}/oodos2/include") # (test_oo2_shell's)

# (hw/future/shell-programs.md, milestone 4) ZIP and UNZIP. On the host: zhost, our DEFLATE built with zcore.c (the hot
# loops in C), against Python's zlib (zip_host.py). On the emulator: zipcard.img, the system card with ZIPS.IMG in its
# FAT root (progs/mkzips.py: a folder to zip with a bundle and odd names, a 100 KB text, archives Python's zipfile
# made), and in zipref/ what UNZIP is to make of those; what the OO-2 wrote read back by oofs and checked by
# zipfile (zip_check.py).
add_executable(zhost host/zhost.c "${CMDS_DIR}/deflate.c" "${CMDS_DIR}/inflate.c" "${CMDS_DIR}/zcore.c"
               "${CMDS_DIR}/ztables.c")
target_include_directories(zhost PRIVATE "${CMDS_DIR}")
target_compile_options(zhost PRIVATE -Wall -Wextra -Werror)
set_target_properties(zhost PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
set(ZIPREF "${CMAKE_CURRENT_BINARY_DIR}/zipref")
add_custom_command(
    OUTPUT "${FS_IMAGES}/ZIPS.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FS_IMAGES}"
    COMMAND "${Python3_EXECUTABLE}" -I "${PROGS_DIR}/mkzips.py" $<TARGET_FILE:mkfs.oofs> $<TARGET_FILE:oofs.tool>
            "${FS_IMAGES}/ZIPS.IMG" "${ZIPREF}" "${PROGS_BUILD}/ASM.816" ${UG2_HELP_MD}
    DEPENDS mkfs.oofs oofs.tool "${PROGS_DIR}/mkzips.py" "${PROGS_BUILD}/ASM.816" ${UG2_HELP_MD}
    COMMENT "test_oo2_zip's volume, ZIPS.IMG, and what its archives hold"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/zipcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --file "ZIPS.IMG=${FS_IMAGES}/ZIPS.IMG"
            "${CMAKE_CURRENT_BINARY_DIR}/zipcard.img"
    DEPENDS ${SYSCARD_DEPS} "${FS_IMAGES}/ZIPS.IMG"
    COMMENT "test_oo2_zip's card: the system, and ZIPS.IMG"
    VERBATIM)
add_custom_target(oo2_zipcard DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/zipcard.img")
add_dependencies(oo2_zipcard oo2_card oo2_oofsbin oo2_progs)
oo2_progtest(oo2_zip OODOS_ZIPCARD="${CMAKE_CURRENT_BINARY_DIR}/zipcard.img"
             OODOS_PYTHON="${Python3_EXECUTABLE}"
             OODOS_ZHOST="$<TARGET_FILE:zhost>"
             OODOS_ZIP_HOST="${CMAKE_CURRENT_SOURCE_DIR}/zip_host.py"
             OODOS_ZIP_CHECK="${CMAKE_CURRENT_SOURCE_DIR}/zip_check.py"
             OODOS_OOFS="$<TARGET_FILE:oofs.tool>"
             OODOS_ZIPREF="${ZIPREF}"
             OODOS_CORPUS="${PROGS_BUILD}/SHELL.816"
             OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/zipscratch")
add_dependencies(test_oo2_zip oo2_zipcard zhost oofs.tool)

# ---- OOBASIC -------------------------------------------------------------------------------------------------------
# OOBASIC.816, built by its own Makefile from its repository at OOBASIC_PIN, by `git archive` into the build tree as oofs
# is (OOBASIC_REPO, or the environment's, default ~/workspace/oobasic); or from a working tree, -DOOBASIC_SRC=<it>.
if(NOT OOBASIC_REPO)
    if(DEFINED ENV{OOBASIC_REPO})
        set(OOBASIC_REPO "$ENV{OOBASIC_REPO}")
    else()
        set(OOBASIC_REPO "$ENV{HOME}/workspace/oobasic")
    endif()
endif()
set(OOBASIC_REPO "${OOBASIC_REPO}" CACHE PATH "oobasic's git repository (OOBASIC is taken from it at OOBASIC_PIN)")
set(OOBASIC_SRC "" CACHE PATH "an oobasic working tree to build instead of OOBASIC_PIN")
if(OOBASIC_SRC)
    set(BASIC_SRC "${OOBASIC_SRC}")
    message(STATUS "oobasic: the working tree ${BASIC_SRC}")
else()
    set(BASIC_SRC "${CMAKE_CURRENT_BINARY_DIR}/oobasic-${OOBASIC_PIN}")
    if(NOT EXISTS "${BASIC_SRC}/OOBASIC.CFG")
        find_program(OODOS_GIT git REQUIRED)
        file(MAKE_DIRECTORY "${BASIC_SRC}")
        execute_process(COMMAND "${OODOS_GIT}" -c safe.directory=* -C "${OOBASIC_REPO}" archive --format=tar "${OOBASIC_PIN}"
                        COMMAND tar xf - -C "${BASIC_SRC}"
                        RESULTS_VARIABLE BASIC_GOT)
        if(NOT EXISTS "${BASIC_SRC}/OOBASIC.CFG")
            message(FATAL_ERROR "no oobasic ${OOBASIC_PIN} from ${OOBASIC_REPO} (${BASIC_GOT}): set OOBASIC_REPO")
        endif()
    endif()
    message(STATUS "oobasic ${OOBASIC_PIN}, from ${OOBASIC_REPO}")
endif()
set(BASIC_BUILD "${CMAKE_CURRENT_BINARY_DIR}/oobasic")
file(GLOB BASIC_SOURCES CONFIGURE_DEPENDS "${BASIC_SRC}/*.ASM" "${BASIC_SRC}/*.INC" "${BASIC_SRC}/*.CFG" "${BASIC_SRC}/*.BIN"
     "${BASIC_SRC}/tools/*.py" "${BASIC_SRC}/tools/oodos/*")
add_custom_command(
    OUTPUT "${BASIC_BUILD}/OOBASIC.816"
    COMMAND ${OOCC_ENV} sh "${OOCC_SH}" oobasic "${BASIC_SRC}" "${BASIC_BUILD}"
    DEPENDS ${BASIC_SOURCES} "${BASIC_SRC}/Makefile" "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
    COMMENT "OOBASIC.816"
    VERBATIM)
add_custom_target(oo2_oobasic ALL DEPENDS "${BASIC_BUILD}/OOBASIC.816")
# BASIC.APP, OOBASIC's IDE (Basic), by oobasic's ide/Makefile on this tree's D-Flat and os.lib, as the card's is
# (oodos2/Makefile). (test_oo2_basic's)
set(BASIC_IDE "${BASIC_SRC}/ide") # (test_oo2_basic's)
set(BASIC_IDE_BUILD "${CMAKE_CURRENT_BINARY_DIR}/basic-ide") # (test_oo2_basic's)
file(GLOB BASIC_IDE_SOURCES CONFIGURE_DEPENDS "${BASIC_IDE}/*" "${BASIC_SRC}/LICENSE" "${BASIC_SRC}/IBMRES.ASM"
     "${BASIC_SRC}/GWDATA.ASM" "${DFLAT_DIR}/*.c" "${DFLAT_DIR}/*.h" "${DFLAT_DIR}/port/*" "${DFLAT_DIR}/NOTICE"
     "${DFLAT_DIR}/Makefile" "${DFLAT_DIR}/mkhelp.py") # (test_oo2_basic's)
add_custom_command(
    OUTPUT "${BASIC_IDE_BUILD}/BASIC.APP/COMMAND.816" "${BASIC_IDE_BUILD}/BASIC.APP/BASIC.HLP"
    COMMAND ${CMAKE_COMMAND} -E env ${OOCC_ENV_VARS} "${OODOS_MAKE}" -s -C "${BASIC_IDE}" "OODOS_SRC=${OODOS_ROOT}"
            "OUT=${BASIC_IDE_BUILD}" "OSLIB=${OOCC_BUILD}/oslib/os.lib"
    DEPENDS ${BASIC_IDE_SOURCES} "${OOCC_BUILD}/oslib/os.lib" "${OOCC_SH}" "${OOCC_BUILD}/pin.txt"
    COMMENT "BASIC.APP, OOBASIC's IDE, by oocc (oobasic's ide/): test_oo2_basic's"
    VERBATIM)
# (oodos issue 100) BASIC.APP made by one target, which basiccard.img's and helpcard.img's depend on, as EDIT.APP is.
add_custom_target(oo2_basicapp DEPENDS "${BASIC_IDE_BUILD}/BASIC.APP/COMMAND.816" "${BASIC_IDE_BUILD}/BASIC.APP/BASIC.HLP")
add_dependencies(oo2_basicapp oo2_oslib)
# basiccard.img: the shell, the default Startup, OOBASIC and BASIC.APP in /System/Commands.
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/basiccard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --command "OOBASIC.816=${BASIC_BUILD}/OOBASIC.816"
            --command "BASIC.APP=${BASIC_IDE_BUILD}/BASIC.APP" # (test_oo2_basic's)
            "${CMAKE_CURRENT_BINARY_DIR}/basiccard.img"
    DEPENDS ${SYSCARD_DEPS} "${BASIC_BUILD}/OOBASIC.816"
            "${BASIC_IDE_BUILD}/BASIC.APP/COMMAND.816" "${BASIC_IDE_BUILD}/BASIC.APP/BASIC.HLP"
    COMMENT "the card with OOBASIC"
    VERBATIM)
add_custom_target(oo2_basiccard ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/basiccard.img")
add_dependencies(oo2_basiccard oo2_card oo2_oofsbin oo2_progs oo2_oobasic)
add_dependencies(oo2_basiccard oo2_basicapp) # (BASIC.APP, made once: oodos issue 100)

# (OODOS 2.18, oodos issue 291) The system card itself, as `make -C oodos2 card` makes it (oodos2/Makefile's rule, every
# file's place written there by hand), into realcard/: its own build of each piece, with oofs, OOBASIC and oocc at this
# rig's pins (OOFS_REPO, OOBASIC_REPO or OOBASIC_SRC, OOCC_REPO), and oocc's OODOS tools and Library
# (tools/toolchain/oocc.sh systools). Its music needs lame (tools/builder/Dockerfile). Made each time it is asked for:
# make decides what is out of date, and the card is written again. Two tests read it: oo2_syscard_layout
# (syscard_layout.py: each file in its folder, by oofs's tool) and test_oo2_shell's shell_runs_an_application_by_name
# (OODOS_REALCARD), which boots it.
set(REALCARD_DIR "${CMAKE_CURRENT_BINARY_DIR}/realcard")
if(OOBASIC_SRC)
    set(REALCARD_BASIC "OOBASIC_SRC=${OOBASIC_SRC}")
else()
    set(REALCARD_BASIC "OOBASIC_REPO=${OOBASIC_REPO}")
endif()
add_custom_target(oo2_realcard
    COMMAND ${CMAKE_COMMAND} -E env ${OOCC_ENV_VARS} "${OODOS_MAKE}" -s -C "${OODOS_ROOT}/oodos2" card
            "OUT=${REALCARD_DIR}" "OOFS_REPO=${OOFS_REPO}" "${REALCARD_BASIC}"
    BYPRODUCTS "${REALCARD_DIR}/oodos2.img" "${REALCARD_DIR}/SYSTEM.OOF"
    COMMENT "the system card, as make -C oodos2 card makes it (oo2_syscard_layout's, test_oo2_shell's)"
    VERBATIM)
add_custom_target(test_oo2_syscard_layout)
add_dependencies(test_oo2_syscard_layout oo2_realcard oofs.tool)
add_test(NAME oo2_syscard_layout COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/syscard_layout.py"
         $<TARGET_FILE:oofs.tool> "${REALCARD_DIR}/SYSTEM.OOF")
add_dependencies(test_oo2_shell oo2_realcard)
target_compile_definitions(test_oo2_shell PRIVATE OODOS_REALCARD="${REALCARD_DIR}/oodos2.img")
# (OODOS 2.18, oocc 1.17.0's -muldiv) muldivcard.img: the system card above with one file more, progs/mdcard.c as
# /Documents/MD.C, for test_oo2_shell's a_muldiv_program_built_on_the_card_runs_on_kit_0_17, which builds it there by
# the card's own CC65 -muldiv, CA65 and LD65 and runs it on kit oo2/0.17 (OO2_KIT_17), the NorthBridge's revision 7.
set(MULDIVCARD_DIR "${CMAKE_CURRENT_BINARY_DIR}/muldivcard")
add_custom_target(oo2_muldivcard
    COMMAND ${CMAKE_COMMAND} -E make_directory "${MULDIVCARD_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy "${REALCARD_DIR}/SYSTEM.OOF" "${MULDIVCARD_DIR}/SYSTEM.OOF"
    COMMAND $<TARGET_FILE:oofs.tool> "${MULDIVCARD_DIR}/SYSTEM.OOF" cp "${PROGS_DIR}/mdcard.c" ":Documents/MD.C"
    COMMAND $<TARGET_FILE:oofs.tool> "${MULDIVCARD_DIR}/SYSTEM.OOF" settype "Documents/MD.C" TEXT
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${MULDIVCARD_DIR}/muldivcard.img"
            "BOOT.BIN=${REALCARD_DIR}/kernel/BOOT.BIN" "TERM.BIN=${REALCARD_DIR}/kernel/TERM.BIN"
            "OOFS.BIN=${REALCARD_DIR}/oofsbin/OOFS.BIN" "SYSTEM.OOF=${MULDIVCARD_DIR}/SYSTEM.OOF"
    BYPRODUCTS "${MULDIVCARD_DIR}/muldivcard.img"
    COMMENT "the system card with MD.C (test_oo2_shell's)"
    VERBATIM)
add_dependencies(oo2_muldivcard oo2_realcard oofs.tool)
add_dependencies(test_oo2_shell oo2_muldivcard)
set(OO2_KIT_17 "${OO2_KITS}/0.17" CACHE PATH "the OO-2 kit with the NorthBridge's multiplier (ooe-6502's oo2/0.17)")
target_compile_definitions(test_oo2_shell PRIVATE OODOS_MULDIVCARD="${MULDIVCARD_DIR}/muldivcard.img"
                           OODOS_OO2_KIT_17="${OO2_KIT_17}")
# OOBASIC started, a program run, saved and loaded, and back to the shell; BASIC, the IDE, started, a program typed and
# run by F5. The rest of their tests are oobasic's own (BASIC NAME opening a file among them).
oo2_progtest(oo2_basic OODOS_BASICCARD="${CMAKE_CURRENT_BINARY_DIR}/basiccard.img")
add_dependencies(test_oo2_basic oo2_basiccard)

# (OODOS 2.9, hw/future/help-system.md, milestone 2) HELP's full screen: helpcard.img, the shell and its commands with
# OODOS.HLP, EDIT.APP and BASIC.APP in /System/Commands, so three books; HELP driven by keys and the mouse on the USB
# keyboard, the screen's cells and colours checked. (test_oo2_helpview's)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/helpcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" ${SYSCARD_ARGS} --command "EDIT.APP=${DFLAT_BUILD}/edit/EDIT.APP"
            --command "BASIC.APP=${BASIC_IDE_BUILD}/BASIC.APP" "${CMAKE_CURRENT_BINARY_DIR}/helpcard.img"
    DEPENDS ${SYSCARD_DEPS} "${DFLAT_BUILD}/edit/EDIT.APP/COMMAND.816" "${DFLAT_BUILD}/edit/EDIT.APP/EDIT.HLP"
            "${BASIC_IDE_BUILD}/BASIC.APP/COMMAND.816" "${BASIC_IDE_BUILD}/BASIC.APP/BASIC.HLP"
    COMMENT "HELP's card: the shell, EDIT.APP and BASIC.APP, test_oo2_helpview's"
    VERBATIM)
add_custom_target(oo2_helpcard DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/helpcard.img") # (test_oo2_helpview's)
add_dependencies(oo2_helpcard oo2_card oo2_oofsbin oo2_progs oo2_oslib) # (test_oo2_helpview's)
add_dependencies(oo2_helpcard oo2_edit oo2_basicapp) # (EDIT.APP and BASIC.APP, made once: oodos issue 100)
oo2_progtest(oo2_helpview OODOS_HELPCARD="${CMAKE_CURRENT_BINARY_DIR}/helpcard.img")
add_dependencies(test_oo2_helpview oo2_helpcard)

# ---- another repository's tests on this rig ------------------------------------------------------------------------
# OODOS_OUTSIDE's file is included here, last, so it may use anything above (oo2_progtest's SOURCE for its own files).
set(OODOS_OUTSIDE "" CACHE FILEPATH "a CMake file of another repository's tests to add")
if(OODOS_OUTSIDE)
    include("${OODOS_OUTSIDE}")
endif()
