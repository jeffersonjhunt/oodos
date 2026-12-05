# OODOS 2.x's tests on the emulator (hw/future/oodos2.md, D11 and S0): built against ooe-6502's test API, taken
# as its CMake package from an ooe-6502 build tree (nothing of ooe-6502 is copied here):
#
#   cmake -S test/oo2 -B build/oo2 -Dooe-6502_DIR=<an ooe-6502 build>     (or CMAKE_PREFIX_PATH=<it>)
#   cmake --build build/oo2 && ctest --test-dir build/oo2
#
# The build is any of ooe-6502's with its tests on (EMU_BUILD_TESTS, the default), the target emu_test_api built;
# README.md, "The OO-2's tests", says how to make one. The kit the tests boot is that build's source tree's
# oo2/0.8, or OO2_KIT if given. tools/check.sh runs it all when OOE_6502_BUILD names such a build.
#
# S2's test (test_oo2_boot) and S3's (test_oo2_irq) boot OODOS's kernel from a card: the build makes oodos2/kernel's
# BOOT.BIN (make, with ca65 and ld65) and the card holding it (tools/mkcard.py, with Python 3), into this build tree.
# S3's allocator test (test_oo2_mem) runs BOOT.BIN's own allocator in the package's 65816 core, with no machine.
# S4's test (test_oo2_call) runs two programs under the kernel: one in ca65 (progs/hello.s, with cc65) and one in C
# (progs/ctest.c with oodos2/lib's wrappers, by vbcc in the toolchain's image: tools/toolchain/build.sh prog, which
# needs Docker and the image oodos-s1-vbcc:dev, `build.sh images`). S5's (test_oo2_blk) makes the block calls through
# progs/blkt.s, booting from a second card that holds DISK.IMG too, for a unit to mount. S6's (test_oo2_fs) boots a
# third card with OOFS.BIN (liboofs and oodos2/fs, by vbcc: build.sh oofs) and OOFS volumes on it, runs
# progs/fstest.c's scripts there and on the host (the same fs.c and liboofs, built here), and compares the two.
#
# S8's (test_oo2_shell) boots the kernel a card carries, its shell (oodos2/shell, by vbcc: build.sh prog816) on
# SYSTEM.OOF, from cards tools/mksyscard.py makes. The kernel S2-S7's cards carry is the debugging kernel (make DEBUG=1:
# its console keeps S4's ^R, which their tests start their programs by); S8's cards carry the kernel without it.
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
set(OODOS_TEST_API_PIN 0.11.0)

find_package(ooe-6502 REQUIRED COMPONENTS test_api)
if(NOT OOE_TEST_API_VERSION OR OOE_TEST_API_VERSION VERSION_LESS OODOS_TEST_API_PIN)
    message(FATAL_ERROR "ooe-6502's test API at ${ooe-6502_DIR} is '${OOE_TEST_API_VERSION}'; "
                        "OODOS's tests want ${OODOS_TEST_API_PIN} or later")
endif()
message(STATUS "ooe-6502's test API ${OOE_TEST_API_VERSION} (pinned ${OODOS_TEST_API_PIN}), from ${ooe-6502_DIR}")

# The kit: oo2/0.8 (BIOS 0.8: the OS boot, and BIOS_MONITOR and BIOS_APPLE safe after a take-over) in the source
# tree the ooe-6502 build was made from (its cache says where).
if(NOT OO2_KIT)
    load_cache("${ooe-6502_DIR}" READ_WITH_PREFIX OOE_ CMAKE_HOME_DIRECTORY)
    set(OO2_KIT "${OOE_CMAKE_HOME_DIRECTORY}/oo2/0.8")
endif()
set(OO2_KIT "${OO2_KIT}" CACHE PATH "the OO-2 kit the tests boot (ooe-6502's oo2/0.8)")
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

# S2: the kernel's BOOT.BIN, its labels, and the card that holds it. (S8) Two builds of it: the debugging kernel
# (KERNEL_BUILD, make DEBUG=1), which S2-S7's cards carry, and the one a card carries (KERNEL_SYS_BUILD), S8's.
find_program(OODOS_MAKE make REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(OODOS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(KERNEL_DIR "${OODOS_ROOT}/oodos2/kernel")
set(KERNEL_BUILD "${CMAKE_CURRENT_BINARY_DIR}/kernel")
set(KERNEL_SYS_BUILD "${CMAKE_CURRENT_BINARY_DIR}/kernel-sys")
file(GLOB KERNEL_SOURCES CONFIGURE_DEPENDS "${KERNEL_DIR}/*.s" "${KERNEL_DIR}/*.inc" "${KERNEL_DIR}/*.cfg"
     "${OODOS_ROOT}/oodos2/include/os.inc")
add_custom_command(
    OUTPUT "${KERNEL_BUILD}/BOOT.BIN" "${KERNEL_BUILD}/BOOT.lbl"
    COMMAND "${OODOS_MAKE}" -s -C "${KERNEL_DIR}" DEBUG=1 "BUILD=${KERNEL_BUILD}"
    DEPENDS ${KERNEL_SOURCES} "${KERNEL_DIR}/Makefile" "${OODOS_ROOT}/oo2/backplane.inc" "${OODOS_ROOT}/oo2/bios.inc"
    COMMENT "BOOT.BIN, OODOS 2.x's debugging kernel (K_DEBUG: S4's ^R), for S2-S7's cards")
add_custom_command(
    OUTPUT "${KERNEL_SYS_BUILD}/BOOT.BIN" "${KERNEL_SYS_BUILD}/BOOT.lbl"
    COMMAND "${OODOS_MAKE}" -s -C "${KERNEL_DIR}" "BUILD=${KERNEL_SYS_BUILD}"
    DEPENDS ${KERNEL_SOURCES} "${KERNEL_DIR}/Makefile" "${OODOS_ROOT}/oo2/backplane.inc" "${OODOS_ROOT}/oo2/bios.inc"
    COMMENT "BOOT.BIN, OODOS 2.x's kernel as a card carries it (S8)")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/card.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/card.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "the test card: BOOT.BIN in a FAT16 root")
add_custom_target(oo2_card ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/card.img" "${KERNEL_BUILD}/BOOT.lbl"
                  "${KERNEL_SYS_BUILD}/BOOT.BIN" "${KERNEL_SYS_BUILD}/BOOT.lbl")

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

# S4: the system call and the console, with a program in ca65 and one in C, each started by the kernel.
find_program(OODOS_CA65 ca65 REQUIRED)
find_program(OODOS_LD65 ld65 REQUIRED)
find_program(OODOS_DOCKER docker REQUIRED)
set(PROGS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/progs")
set(PROGS_BUILD "${CMAKE_CURRENT_BINARY_DIR}/progs")
add_custom_command(
    OUTPUT "${PROGS_BUILD}/HELLO.BIN" "${PROGS_BUILD}/HELLO.lbl"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}"
    COMMAND "${OODOS_CA65}" --cpu 65816 -g -I "${OODOS_ROOT}/oodos2/include" "${PROGS_DIR}/hello.s"
            -o "${PROGS_BUILD}/hello.o"
    COMMAND "${OODOS_LD65}" -C "${PROGS_DIR}/prog.cfg" "${PROGS_BUILD}/hello.o" -o "${PROGS_BUILD}/HELLO.BIN"
            -Ln "${PROGS_BUILD}/HELLO.lbl"
    DEPENDS "${PROGS_DIR}/hello.s" "${PROGS_DIR}/prog.cfg" "${OODOS_ROOT}/oodos2/include/os.inc"
    COMMENT "HELLO.BIN, S4's program in ca65")
file(GLOB OSLIB_SOURCES CONFIGURE_DEPENDS "${OODOS_ROOT}/oodos2/lib/*" "${OODOS_ROOT}/oodos2/include/os.h")
add_custom_command(
    OUTPUT "${PROGS_BUILD}/CTEST.BIN"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" prog "${PROGS_BUILD}/ctest" CTEST "${PROGS_DIR}/ctest.c"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/ctest/CTEST.BIN" "${PROGS_BUILD}/CTEST.BIN"
    DEPENDS "${PROGS_DIR}/ctest.c" ${OSLIB_SOURCES} "${OODOS_ROOT}/tools/toolchain/build.sh"
    COMMENT "CTEST.BIN, S4's program in C (vbcc -O0, in Docker)")
add_custom_target(oo2_progs ALL DEPENDS "${PROGS_BUILD}/HELLO.BIN" "${PROGS_BUILD}/CTEST.BIN")

add_executable(test_oo2_call test_oo2_call.cpp)
add_dependencies(test_oo2_call oo2_card oo2_progs)
target_link_libraries(test_oo2_call PRIVATE ooe::test_api)
target_compile_options(test_oo2_call PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_call PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                           OODOS_HELLO_BIN="${PROGS_BUILD}/HELLO.BIN" OODOS_HELLO_LBL="${PROGS_BUILD}/HELLO.lbl"
                           OODOS_CTEST_BIN="${PROGS_BUILD}/CTEST.BIN")
add_test(NAME oo2_call COMMAND test_oo2_call)

# S5: the block devices and the cache, through a program that makes the kernel's block calls (progs/blkt.s), with a
# second card: BOOT.BIN and DISK.IMG, 256 KB of a pattern, for a unit to mount.
add_custom_command(
    OUTPUT "${PROGS_BUILD}/BLKT.BIN" "${PROGS_BUILD}/BLKT.lbl"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}"
    COMMAND "${OODOS_CA65}" --cpu 65816 -g -I "${OODOS_ROOT}/oodos2/include" "${PROGS_DIR}/blkt.s"
            -o "${PROGS_BUILD}/blkt.o"
    COMMAND "${OODOS_LD65}" -C "${PROGS_DIR}/prog.cfg" "${PROGS_BUILD}/blkt.o" -o "${PROGS_BUILD}/BLKT.BIN"
            -Ln "${PROGS_BUILD}/BLKT.lbl"
    DEPENDS "${PROGS_DIR}/blkt.s" "${PROGS_DIR}/prog.cfg" "${OODOS_ROOT}/oodos2/include/os.inc"
    COMMENT "BLKT.BIN, S5's program: the block calls for the test")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/DISK.IMG" "${CMAKE_CURRENT_BINARY_DIR}/card2.img"
    COMMAND "${Python3_EXECUTABLE}" -I -c
            "import sys; open(sys.argv[1], 'wb').write(bytes((s * 131 + i * 7 + (i >> 8)) & 255 for s in range(512) for i in range(512)))"
            "${CMAKE_CURRENT_BINARY_DIR}/DISK.IMG"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/card2.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN" "DISK.IMG=${CMAKE_CURRENT_BINARY_DIR}/DISK.IMG"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "S5's card: BOOT.BIN and DISK.IMG"
    VERBATIM)
add_custom_target(oo2_blk_files ALL DEPENDS "${PROGS_BUILD}/BLKT.BIN" "${CMAKE_CURRENT_BINARY_DIR}/card2.img")
# card2.img needs BOOT.BIN, which oo2_card builds: without this, a parallel build runs the kernel's make twice at once
# and ld65 can read a half-written object.
add_dependencies(oo2_blk_files oo2_card)

add_executable(test_oo2_blk test_oo2_blk.cpp)
add_dependencies(test_oo2_blk oo2_card oo2_blk_files)
target_link_libraries(test_oo2_blk PRIVATE ooe::test_api)
target_compile_options(test_oo2_blk PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_blk PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                           OODOS_CARD2="${CMAKE_CURRENT_BINARY_DIR}/card2.img"
                           OODOS_DISK_IMG="${CMAKE_CURRENT_BINARY_DIR}/DISK.IMG"
                           OODOS_BLKT_BIN="${PROGS_BUILD}/BLKT.BIN" OODOS_BLKT_LBL="${PROGS_BUILD}/BLKT.lbl")
add_test(NAME oo2_blk COMMAND test_oo2_blk)

# S6: OOFS mounted. oofs at its pin, from its repository into the build tree.
set(OOFS_PIN 78042e5)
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
add_library(oo2_fs_host STATIC "${FS_DIR}/fs.c" host/host_kio.c host/host_os.c "${PROGS_DIR}/fstest.c")
target_include_directories(oo2_fs_host PUBLIC host PRIVATE "${OODOS_ROOT}/oodos2/include" "${FS_DIR}")
target_compile_definitions(oo2_fs_host PRIVATE FST_HOST _DEFAULT_SOURCE)
target_compile_options(oo2_fs_host PRIVATE -Wall -Wextra)
target_link_libraries(oo2_fs_host PUBLIC oofs_host)
set_target_properties(oo2_fs_host PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)

# OOFS.BIN, by vbcc in Docker (build.sh oofs: liboofs patched as S1's trial is, in a copy), and FSTEST.BIN.
set(OOFSBIN_BUILD "${CMAKE_CURRENT_BINARY_DIR}/oofsbin")
file(GLOB FS_SOURCES CONFIGURE_DEPENDS "${FS_DIR}/*")
add_custom_command(
    OUTPUT "${OOFSBIN_BUILD}/OOFS.BIN" "${OOFSBIN_BUILD}/OOFS.sym" "${OOFSBIN_BUILD}/OOFS.map"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" oofs "${OOFS_SRC}" "${OOFSBIN_BUILD}"
    DEPENDS ${FS_SOURCES} ${OSLIB_SOURCES} "${OODOS_ROOT}/oodos2/include/os.h"
            "${OODOS_ROOT}/tools/toolchain/build.sh" "${OODOS_ROOT}/test/s1/oofs-vbcc.patch"
            "${OODOS_ROOT}/test/s1/oofs-int16.patch"
    COMMENT "OOFS.BIN, liboofs and the file group (vbcc -O0, in Docker)")
add_custom_command(
    OUTPUT "${PROGS_BUILD}/FSTEST.BIN" "${PROGS_BUILD}/FSTEST.sym"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" prog "${PROGS_BUILD}/fstest" FSTEST "${PROGS_DIR}/fstest.c"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/fstest/FSTEST.BIN" "${PROGS_BUILD}/FSTEST.BIN"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/fstest/FSTEST.sym" "${PROGS_BUILD}/FSTEST.sym"
    DEPENDS "${PROGS_DIR}/fstest.c" ${OSLIB_SOURCES} "${OODOS_ROOT}/tools/toolchain/build.sh"
    COMMENT "FSTEST.BIN, S6's script runner in C (vbcc -O0, in Docker)")

# The volumes: oofs's three golden images (1 MB each, read only), a work volume and a small one to fill, made by
# mkfs.oofs at a fixed time, so the same bytes each build. The card: BOOT.BIN, OOFS.BIN and the five images.
set(FS_IMAGES "${CMAKE_CURRENT_BINARY_DIR}/fsimg")
add_custom_command(
    OUTPUT "${FS_IMAGES}/CAT.IMG" "${FS_IMAGES}/FILES.IMG" "${FS_IMAGES}/EMPTY.IMG" "${FS_IMAGES}/WORK.IMG"
           "${FS_IMAGES}/SMALL.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FS_IMAGES}"
    COMMAND "${Python3_EXECUTABLE}" -I -c
            "import gzip, sys; [open(o, 'wb').write(gzip.open(i).read()) for i, o in zip(sys.argv[1::2], sys.argv[2::2])]"
            "${OOFS_SRC}/tests/golden/v0-cat-1m.oofs.gz" "${FS_IMAGES}/CAT.IMG"
            "${OOFS_SRC}/tests/golden/v0-files-1m.oofs.gz" "${FS_IMAGES}/FILES.IMG"
            "${OOFS_SRC}/tests/golden/v0-1m.oofs.gz" "${FS_IMAGES}/EMPTY.IMG"
    COMMAND ${CMAKE_COMMAND} -E rm -f "${FS_IMAGES}/WORK.IMG" "${FS_IMAGES}/SMALL.IMG"
    COMMAND $<TARGET_FILE:mkfs.oofs> -q -s 512K -b 1024 -n 2048 -L Work -T 2026-12-04T12:00:00 "${FS_IMAGES}/WORK.IMG"
    COMMAND $<TARGET_FILE:mkfs.oofs> -q -s 64K -b 512 -n 2048 -l 0 -L Small -T 2026-12-04T12:00:00
            "${FS_IMAGES}/SMALL.IMG"
    DEPENDS mkfs.oofs
    COMMENT "S6's volumes: oofs's golden images, WORK and SMALL"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/card3.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/card3.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN" "OOFS.BIN=${OOFSBIN_BUILD}/OOFS.BIN"
            "CAT.IMG=${FS_IMAGES}/CAT.IMG" "FILES.IMG=${FS_IMAGES}/FILES.IMG" "EMPTY.IMG=${FS_IMAGES}/EMPTY.IMG"
            "WORK.IMG=${FS_IMAGES}/WORK.IMG" "SMALL.IMG=${FS_IMAGES}/SMALL.IMG"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${OOFSBIN_BUILD}/OOFS.BIN" "${FS_IMAGES}/WORK.IMG"
            "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "S6's card: BOOT.BIN, OOFS.BIN and the volumes")
add_custom_target(oo2_fs_files ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/card3.img" "${PROGS_BUILD}/FSTEST.BIN")
# card3.img needs BOOT.BIN, which oo2_card builds (one make of the kernel at a time, as for oo2_blk_files).
add_dependencies(oo2_fs_files oo2_card)

add_executable(test_oo2_fs test_oo2_fs.cpp)
add_dependencies(test_oo2_fs oo2_card oo2_progs oo2_fs_files fsck.oofs)
target_link_libraries(test_oo2_fs PRIVATE ooe::test_api oo2_fs_host)
target_include_directories(test_oo2_fs PRIVATE "${OODOS_ROOT}/oodos2/include")
target_compile_options(test_oo2_fs PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_fs PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                           OODOS_CARD3="${CMAKE_CURRENT_BINARY_DIR}/card3.img" OODOS_FS_IMAGES="${FS_IMAGES}"
                           OODOS_FSTEST_BIN="${PROGS_BUILD}/FSTEST.BIN" OODOS_FSTEST_SYM="${PROGS_BUILD}/FSTEST.sym"
                           OODOS_OOFS_SYM="${OOFSBIN_BUILD}/OOFS.sym" OODOS_FSCK="$<TARGET_FILE:fsck.oofs>"
                           OODOS_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}/fsscratch")
add_test(NAME oo2_fs COMMAND test_oo2_fs)

# S4's P9: the key queue, COM1's and the USB keyboard's (hw/future/s-usbkbd.md), through progs/keys.s, which reads
# keys by CON_STATUS and CON_IN and says each in hex.
add_custom_command(
    OUTPUT "${PROGS_BUILD}/KEYS.BIN" "${PROGS_BUILD}/KEYS.lbl"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}"
    COMMAND "${OODOS_CA65}" --cpu 65816 -g -I "${OODOS_ROOT}/oodos2/include" "${PROGS_DIR}/keys.s"
            -o "${PROGS_BUILD}/keys.o"
    COMMAND "${OODOS_LD65}" -C "${PROGS_DIR}/prog.cfg" "${PROGS_BUILD}/keys.o" -o "${PROGS_BUILD}/KEYS.BIN"
            -Ln "${PROGS_BUILD}/KEYS.lbl"
    DEPENDS "${PROGS_DIR}/keys.s" "${PROGS_DIR}/prog.cfg" "${OODOS_ROOT}/oodos2/include/os.inc"
    COMMENT "KEYS.BIN, the key queue's program")
add_custom_target(oo2_kbd_files ALL DEPENDS "${PROGS_BUILD}/KEYS.BIN")

add_executable(test_oo2_kbd test_oo2_kbd.cpp)
add_dependencies(test_oo2_kbd oo2_card oo2_kbd_files)
target_link_libraries(test_oo2_kbd PRIVATE ooe::test_api)
target_compile_options(test_oo2_kbd PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_kbd PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                           OODOS_KEYS_BIN="${PROGS_BUILD}/KEYS.BIN" OODOS_KEYS_LBL="${PROGS_BUILD}/KEYS.lbl")
add_test(NAME oo2_kbd COMMAND test_oo2_kbd)

# The real-time clock (hw/future/s-rtc.md): the kernel's time of day and group $00's OS_TIME_GET and OS_TIME_SET,
# through progs/clk.s, with the DS3231 set (or stopped) by the test API before the boot.
add_custom_command(
    OUTPUT "${PROGS_BUILD}/CLK.BIN" "${PROGS_BUILD}/CLK.lbl"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}"
    COMMAND "${OODOS_CA65}" --cpu 65816 -g -I "${OODOS_ROOT}/oodos2/include" "${PROGS_DIR}/clk.s"
            -o "${PROGS_BUILD}/clk.o"
    COMMAND "${OODOS_LD65}" -C "${PROGS_DIR}/prog.cfg" "${PROGS_BUILD}/clk.o" -o "${PROGS_BUILD}/CLK.BIN"
            -Ln "${PROGS_BUILD}/CLK.lbl"
    DEPENDS "${PROGS_DIR}/clk.s" "${PROGS_DIR}/prog.cfg" "${OODOS_ROOT}/oodos2/include/os.inc"
    COMMENT "CLK.BIN, the clock's program")
add_custom_target(oo2_rtc_files ALL DEPENDS "${PROGS_BUILD}/CLK.BIN")

add_executable(test_oo2_rtc test_oo2_rtc.cpp)
add_dependencies(test_oo2_rtc oo2_card oo2_rtc_files)
target_link_libraries(test_oo2_rtc PRIVATE ooe::test_api)
target_include_directories(test_oo2_rtc PRIVATE "${OODOS_ROOT}/oodos2/include")
target_compile_options(test_oo2_rtc PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_rtc PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                           OODOS_CLK_BIN="${PROGS_BUILD}/CLK.BIN" OODOS_CLK_LBL="${PROGS_BUILD}/CLK.lbl")
add_test(NAME oo2_rtc COMMAND test_oo2_rtc)

# S7: the loader and .816 (hw/future/s7-loader.md). Two .816 programs made by tools/mk816.py from their linker's
# output: progs/asm816.s by ca65 and ld65 (prog816.cfg), progs/two.c and two_far.c by vbcc and vlink (build.sh
# prog816, in Docker); oofs's own command (oofs cp) puts them on an OOFS volume, APPS.IMG, with the bad ones
# progs/mkapps.py makes; the card: BOOT.BIN, OOFS.BIN and APPS.IMG. progs/launch.c, an S4 program, runs them by
# PROC_RUN from a script the test writes.
set(MK816 "${OODOS_ROOT}/tools/mk816.py")
add_executable(oofs.tool "${OOFS_SRC}/cmd/oofs.c" "${OOFS_SRC}/cmd/vol.c" "${OOFS_SRC}/cmd/osg.c"
               "${OOFS_SRC}/cmd/bundle.c" "${OOFS_SRC}/fuse/fmap.c")
target_include_directories(oofs.tool PRIVATE "${OOFS_SRC}/cmd" "${OOFS_SRC}/lib" "${OOFS_SRC}/fuse")
target_compile_definitions(oofs.tool PRIVATE _DEFAULT_SOURCE)
target_link_libraries(oofs.tool PRIVATE oofs_host)
set_target_properties(oofs.tool PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON OUTPUT_NAME oofs)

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
add_custom_command(
    OUTPUT "${PROGS_BUILD}/TWO.816"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" prog816 "${PROGS_BUILD}/two" TWO "${PROGS_DIR}/two.c"
            -far "${PROGS_DIR}/two_far.c" -databank
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/two/TWO.816" "${PROGS_BUILD}/TWO.816"
    DEPENDS "${PROGS_DIR}/two.c" "${PROGS_DIR}/two_far.c" ${OSLIB_SOURCES} "${MK816}"
            "${OODOS_ROOT}/tools/toolchain/build.sh"
    COMMENT "TWO.816, S7's program in C (vbcc -O0 and vlink's links, by mk816.py, in Docker)")
add_custom_command(
    OUTPUT "${PROGS_BUILD}/LAUNCH.BIN" "${PROGS_BUILD}/LAUNCH.sym"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" prog "${PROGS_BUILD}/launch" LAUNCH "${PROGS_DIR}/launch.c"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/launch/LAUNCH.BIN" "${PROGS_BUILD}/LAUNCH.BIN"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/launch/LAUNCH.sym" "${PROGS_BUILD}/LAUNCH.sym"
    DEPENDS "${PROGS_DIR}/launch.c" ${OSLIB_SOURCES} "${OODOS_ROOT}/tools/toolchain/build.sh"
    COMMENT "LAUNCH.BIN, S7's launcher (vbcc -O0, in Docker)")
add_custom_command(
    OUTPUT "${FS_IMAGES}/APPS.IMG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${FS_IMAGES}"
    COMMAND "${Python3_EXECUTABLE}" -I "${PROGS_DIR}/mkapps.py" $<TARGET_FILE:mkfs.oofs> $<TARGET_FILE:oofs.tool>
            "${OODOS_ROOT}/tools" "${FS_IMAGES}/APPS.IMG" "${PROGS_BUILD}/TWO.816" "${PROGS_BUILD}/ASM.816"
            "${PROGS_BUILD}/bad816"
    DEPENDS mkfs.oofs oofs.tool "${PROGS_DIR}/mkapps.py" "${MK816}" "${PROGS_BUILD}/TWO.816" "${PROGS_BUILD}/ASM.816"
    COMMENT "S7's volume, APPS.IMG: the .816 programs by oofs cp, and the bad ones"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/card4.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/card4.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN" "OOFS.BIN=${OOFSBIN_BUILD}/OOFS.BIN" "APPS.IMG=${FS_IMAGES}/APPS.IMG"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${OOFSBIN_BUILD}/OOFS.BIN" "${FS_IMAGES}/APPS.IMG"
            "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "S7's card: BOOT.BIN, OOFS.BIN and APPS.IMG")
add_custom_target(oo2_run_files ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/card4.img" "${PROGS_BUILD}/LAUNCH.BIN")
# card4.img needs BOOT.BIN (oo2_card's) and OOFS.BIN (oo2_fs_files's): each built once, by its own target.
add_dependencies(oo2_run_files oo2_card oo2_fs_files)

add_executable(test_oo2_run test_oo2_run.cpp)
add_dependencies(test_oo2_run oo2_card oo2_run_files)
target_link_libraries(test_oo2_run PRIVATE ooe::test_api)
target_compile_options(test_oo2_run PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_run PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/card.img" OODOS_BOOT_LBL="${KERNEL_BUILD}/BOOT.lbl"
                           OODOS_CARD4="${CMAKE_CURRENT_BINARY_DIR}/card4.img"
                           OODOS_LAUNCH_BIN="${PROGS_BUILD}/LAUNCH.BIN" OODOS_LAUNCH_SYM="${PROGS_BUILD}/LAUNCH.sym")
add_test(NAME oo2_run COMMAND test_oo2_run)

# S8: the shell (hw/future/s8-shell.md). SHELL.816 by vbcc (build.sh prog816: shell.c, and cmds.c's built-ins as the
# far code segment); the cards by tools/mksyscard.py, each with the kernel a card carries (KERNEL_SYS_BUILD):
#   syscard.img   SYSTEM.OOF with the shell, ASM.816 and the bundle TOOL.APP (ASM.816 as its COMMAND.816) in
#                 /System/Commands, and progs/startup.txt as /System/Startup, which mounts APPS.OOF (S7's APPS.IMG,
#                 in the FAT root) as APPS:
#   defcard.img   the card `make -C oodos2 card` makes: the shell, the default Startup, no commands
#   nosys.img     BOOT.BIN and OOFS.BIN, no SYSTEM.OOF
set(SHELL_DIR "${OODOS_ROOT}/oodos2/shell")
file(GLOB SHELL_SOURCES CONFIGURE_DEPENDS "${SHELL_DIR}/*")
set(MKSYSCARD "${OODOS_ROOT}/tools/mksyscard.py")
add_custom_command(
    OUTPUT "${PROGS_BUILD}/SHELL.816"
    COMMAND sh "${OODOS_ROOT}/tools/toolchain/build.sh" prog816 "${PROGS_BUILD}/shell" SHELL "${SHELL_DIR}/shell.h"
            "${SHELL_DIR}/shell.c" -far "${SHELL_DIR}/cmds.c"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/shell/SHELL.816" "${PROGS_BUILD}/SHELL.816"
    DEPENDS ${SHELL_SOURCES} ${OSLIB_SOURCES} "${MK816}" "${OODOS_ROOT}/tools/toolchain/build.sh"
    COMMENT "SHELL.816, the shell (vbcc -O0 and vlink's links, by mk816.py, in Docker)")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/syscard.img" "${CMAKE_CURRENT_BINARY_DIR}/SYSTEM.OOF"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROGS_BUILD}/TOOL.APP"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROGS_BUILD}/ASM.816" "${PROGS_BUILD}/TOOL.APP/COMMAND.816"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" --mkfs $<TARGET_FILE:mkfs.oofs> --oofs $<TARGET_FILE:oofs.tool>
            --boot "${KERNEL_SYS_BUILD}/BOOT.BIN" --oofsbin "${OOFSBIN_BUILD}/OOFS.BIN"
            --shell "${PROGS_BUILD}/SHELL.816" --startup "${PROGS_DIR}/startup.txt"
            --command "ASM.816=${PROGS_BUILD}/ASM.816" --command "TOOL.APP=${PROGS_BUILD}/TOOL.APP"
            --file "APPS.OOF=${FS_IMAGES}/APPS.IMG" --sysoof "${CMAKE_CURRENT_BINARY_DIR}/SYSTEM.OOF"
            "${CMAKE_CURRENT_BINARY_DIR}/syscard.img"
    DEPENDS mkfs.oofs oofs.tool "${MKSYSCARD}" "${OODOS_ROOT}/tools/mkcard.py" "${KERNEL_SYS_BUILD}/BOOT.BIN"
            "${OOFSBIN_BUILD}/OOFS.BIN" "${PROGS_BUILD}/SHELL.816" "${PROGS_BUILD}/ASM.816" "${FS_IMAGES}/APPS.IMG"
            "${PROGS_DIR}/startup.txt"
    COMMENT "S8's card: the kernel, OOFS.BIN, SYSTEM.OOF (the shell, commands, Startup) and APPS.OOF"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${MKSYSCARD}" --mkfs $<TARGET_FILE:mkfs.oofs> --oofs $<TARGET_FILE:oofs.tool>
            --boot "${KERNEL_SYS_BUILD}/BOOT.BIN" --oofsbin "${OOFSBIN_BUILD}/OOFS.BIN"
            --shell "${PROGS_BUILD}/SHELL.816" "${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
    DEPENDS mkfs.oofs oofs.tool "${MKSYSCARD}" "${OODOS_ROOT}/tools/mkcard.py" "${KERNEL_SYS_BUILD}/BOOT.BIN"
            "${OOFSBIN_BUILD}/OOFS.BIN" "${PROGS_BUILD}/SHELL.816"
    COMMENT "S8's default card, as make -C oodos2 card makes it"
    VERBATIM)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/nosys.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/nosys.img"
            "BOOT.BIN=${KERNEL_SYS_BUILD}/BOOT.BIN" "OOFS.BIN=${OOFSBIN_BUILD}/OOFS.BIN"
    DEPENDS "${KERNEL_SYS_BUILD}/BOOT.BIN" "${OOFSBIN_BUILD}/OOFS.BIN" "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "S8's card with no SYSTEM.OOF")
add_custom_target(oo2_shell_files ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/syscard.img"
                  "${CMAKE_CURRENT_BINARY_DIR}/defcard.img" "${CMAKE_CURRENT_BINARY_DIR}/nosys.img")
# The kernels are oo2_card's, OOFS.BIN oo2_fs_files's, ASM.816 and APPS.IMG oo2_run_files's: each built once.
add_dependencies(oo2_shell_files oo2_card oo2_fs_files oo2_run_files)

add_executable(test_oo2_shell test_oo2_shell.cpp)
add_dependencies(test_oo2_shell oo2_shell_files)
target_link_libraries(test_oo2_shell PRIVATE ooe::test_api)
target_compile_options(test_oo2_shell PRIVATE -Wall -Wextra)
target_compile_definitions(test_oo2_shell PRIVATE OODOS_OO2_KIT="${OO2_KIT}"
                           OODOS_CARD="${CMAKE_CURRENT_BINARY_DIR}/syscard.img"
                           OODOS_BOOT_LBL="${KERNEL_SYS_BUILD}/BOOT.lbl"
                           OODOS_DEFCARD="${CMAKE_CURRENT_BINARY_DIR}/defcard.img"
                           OODOS_NOSYS="${CMAKE_CURRENT_BINARY_DIR}/nosys.img")
add_test(NAME oo2_shell COMMAND test_oo2_shell)
