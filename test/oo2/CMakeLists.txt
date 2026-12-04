# OODOS 2.x's tests on the emulator (hw/future/oodos2.md, D11 and S0): built against ooe-6502's test API, taken
# as its CMake package from an ooe-6502 build tree (nothing of ooe-6502 is copied here):
#
#   cmake -S test/oo2 -B build/oo2 -Dooe-6502_DIR=<an ooe-6502 build>     (or CMAKE_PREFIX_PATH=<it>)
#   cmake --build build/oo2 && ctest --test-dir build/oo2
#
# The build is any of ooe-6502's with its tests on (EMU_BUILD_TESTS, the default), the target emu_test_api built;
# README.md, "The OO-2's tests", says how to make one. The kit the tests boot is that build's source tree's
# oo2/0.5, or OO2_KIT if given. tools/check.sh runs it all when OOE_6502_BUILD names such a build.

cmake_minimum_required(VERSION 3.18)
project(oodos_oo2_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The test API's version these tests are written against. ooe-6502 reports it and never checks it, and its versions
# only add (test_api.h), so a build at this version or later is taken; an earlier one is refused here.
set(OODOS_TEST_API_PIN 0.9.0)

find_package(ooe-6502 REQUIRED COMPONENTS test_api)
if(NOT OOE_TEST_API_VERSION OR OOE_TEST_API_VERSION VERSION_LESS OODOS_TEST_API_PIN)
    message(FATAL_ERROR "ooe-6502's test API at ${ooe-6502_DIR} is '${OOE_TEST_API_VERSION}'; "
                        "OODOS's tests want ${OODOS_TEST_API_PIN} or later")
endif()
message(STATUS "ooe-6502's test API ${OOE_TEST_API_VERSION} (pinned ${OODOS_TEST_API_PIN}), from ${ooe-6502_DIR}")

# The kit: oo2/0.5 in the source tree the ooe-6502 build was made from (its cache says where).
if(NOT OO2_KIT)
    load_cache("${ooe-6502_DIR}" READ_WITH_PREFIX OOE_ CMAKE_HOME_DIRECTORY)
    set(OO2_KIT "${OOE_CMAKE_HOME_DIRECTORY}/oo2/0.5")
endif()
set(OO2_KIT "${OO2_KIT}" CACHE PATH "the OO-2 kit the tests boot (ooe-6502's oo2/0.5)")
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
