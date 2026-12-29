# OODOS 1.x's tests on the emulator: the books' examples (test_docs_examples.cpp) run from the CCP of OODOS.SYS on the
# OO-1, with the rig in oodos_rig.h. Built against ooe-6502's test API, taken as its CMake package from an ooe-6502
# build tree, as test/oo2's are (nothing of ooe-6502 is copied here):
#
#   cmake -S test -B build/oo1 -Dooe-6502_DIR=<an ooe-6502 build>     (or CMAKE_PREFIX_PATH=<it>)
#   cmake --build build/oo1 && ctest --test-dir build/oo1
#
# The machine is the OO-1 1.0 kit (ooe-6502's oo1/1.0: backplane.machine and its ROM BIOS 0.26) in the source tree
# the ooe-6502 build was made from, or OO1_KIT if given. The card is test/sd/oodos.sparse, OODOS's own test card.
# OODOS.SYS (make -C oodos/sys) and the examples (make -C docs/examples) are built with oocc's ca65 and ld65
# (oodos/oocc.mk; OOCC, or tools/toolchain/oocc.sh) into this build tree. A C example (NAME.c) is not built or run.
# tools/check.sh runs it all when OOE_6502_BUILD names such a build (its step oo1-tests).

cmake_minimum_required(VERSION 3.18)
project(oodos_oo1_tests LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The test API's version these tests are written against, as test/oo2's: a build at this version or later is taken.
set(OODOS_TEST_API_PIN 0.14.0)
find_package(ooe-6502 REQUIRED COMPONENTS test_api)
if(NOT OOE_TEST_API_VERSION OR OOE_TEST_API_VERSION VERSION_LESS OODOS_TEST_API_PIN)
    message(FATAL_ERROR "ooe-6502's test API at ${ooe-6502_DIR} is '${OOE_TEST_API_VERSION}'; "
                        "OODOS's tests want ${OODOS_TEST_API_PIN} or later")
endif()
message(STATUS "ooe-6502's test API ${OOE_TEST_API_VERSION} (pinned ${OODOS_TEST_API_PIN}), from ${ooe-6502_DIR}")

if(NOT OO1_KIT)
    load_cache("${ooe-6502_DIR}" READ_WITH_PREFIX OOE_ CMAKE_HOME_DIRECTORY)
    set(OO1_KIT "${OOE_CMAKE_HOME_DIRECTORY}/oo1/1.0")
endif()
set(OO1_KIT "${OO1_KIT}" CACHE PATH "the OO-1 kit the tests boot (ooe-6502's oo1/1.0)")
if(NOT EXISTS "${OO1_KIT}/backplane.machine" OR NOT EXISTS "${OO1_KIT}/bios.rom")
    message(FATAL_ERROR "no OO-1 kit at ${OO1_KIT} (set OO1_KIT)")
endif()
message(STATUS "the OO-1 kit: ${OO1_KIT}")

enable_testing()

find_program(OODOS_MAKE make REQUIRED)
set(OODOS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(SYS_BUILD "${CMAKE_CURRENT_BINARY_DIR}/sys")
set(EXAMPLES_BUILD "${CMAKE_CURRENT_BINARY_DIR}/examples")

# OODOS.SYS and its labels; and the books' examples, each NAME.s or NAME.c in docs/examples a NAME.com. Both are always
# made again (make decides what is out of date): their sources are oodos's whole 1.x tree.
add_custom_target(oo1_sys ALL
    COMMAND "${OODOS_MAKE}" -s -C "${OODOS_ROOT}/oodos/sys" "BUILD=${SYS_BUILD}"
    COMMENT "OODOS.SYS")
add_custom_target(oo1_examples ALL
    COMMAND "${OODOS_MAKE}" -s -C "${OODOS_ROOT}/docs/examples" "BUILD=${EXAMPLES_BUILD}"
    COMMENT "the books' examples")

add_executable(test_docs_examples test_docs_examples.cpp)
add_dependencies(test_docs_examples oo1_sys oo1_examples)
target_link_libraries(test_docs_examples PRIVATE ooe::test_api)
target_compile_options(test_docs_examples PRIVATE -Wall -Wextra)
target_compile_definitions(test_docs_examples PRIVATE
    OODOS_OO1_KIT="${OO1_KIT}"
    OODOS_SD_DIR="${CMAKE_CURRENT_SOURCE_DIR}/sd"
    OODOS_DISKDEFS="${OODOS_ROOT}/oodos/diskdefs"
    OODOS_SYS_BUILD="${SYS_BUILD}"
    OODOS_DOCS_EXAMPLES_SRC="${OODOS_ROOT}/docs/examples"
    OODOS_DOCS_EXAMPLES_BUILD="${EXAMPLES_BUILD}")
add_test(NAME oo1_docs_examples COMMAND test_docs_examples)
