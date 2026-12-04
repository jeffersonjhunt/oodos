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

cmake_minimum_required(VERSION 3.18)
project(oodos_oo2_tests LANGUAGES CXX)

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

# S2: the kernel's BOOT.BIN, its labels, and the card that holds it.
find_program(OODOS_MAKE make REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(OODOS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(KERNEL_DIR "${OODOS_ROOT}/oodos2/kernel")
set(KERNEL_BUILD "${CMAKE_CURRENT_BINARY_DIR}/kernel")
file(GLOB KERNEL_SOURCES CONFIGURE_DEPENDS "${KERNEL_DIR}/*.s" "${KERNEL_DIR}/*.inc" "${KERNEL_DIR}/*.cfg")
add_custom_command(
    OUTPUT "${KERNEL_BUILD}/BOOT.BIN" "${KERNEL_BUILD}/BOOT.lbl"
    COMMAND "${OODOS_MAKE}" -s -C "${KERNEL_DIR}" "BUILD=${KERNEL_BUILD}"
    DEPENDS ${KERNEL_SOURCES} "${KERNEL_DIR}/Makefile" "${OODOS_ROOT}/oo2/backplane.inc" "${OODOS_ROOT}/oo2/bios.inc"
    COMMENT "BOOT.BIN, OODOS 2.x's kernel")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/card.img"
    COMMAND "${Python3_EXECUTABLE}" -I "${OODOS_ROOT}/tools/mkcard.py" "${CMAKE_CURRENT_BINARY_DIR}/card.img"
            "BOOT.BIN=${KERNEL_BUILD}/BOOT.BIN"
    DEPENDS "${KERNEL_BUILD}/BOOT.BIN" "${OODOS_ROOT}/tools/mkcard.py"
    COMMENT "the test card: BOOT.BIN in a FAT16 root")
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
