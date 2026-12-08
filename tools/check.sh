#!/bin/sh
# oodos's checks, run locally (there is no CI): each step says what it did, and the script fails if any failed.
#
#   tools/check.sh changed [BASE]   # what the branch's changes choose (tools/test-map.txt): once, at a branch's end
#   tools/check.sh                  # everything: before a release
#
# changed: the paths that differ from BASE's merge base (origin/main by default), in the working tree, choose the steps
# and test/oo2's suites; the quick steps (oo1, docs, clock, oo2, os-names) always run. If it chose a step or suite that
# needs OOE_6502_BUILD and that isn't set, it fails. The suites run side by side, JOBS at once (half the CPUs by
# default): each is an emulator of its own, the cards read into its memory, its files in names of its own.
#
#   1. oo1/, the frozen register map, is what oo1/MANIFEST says;
#   2. the programs through the 65C816 rules gate, ld65's warnings fatal: make -C oodos all utils (the utilities,
#      the RSXs, OOLIB, OOUI, the examples), OODOS.SYS and its test programs (make -C oodos/sys), OOLDR
#      (make -C oodos/ldr) and the books' examples (make -C docs/examples); and OODOS 2.x's kernel, BOOT.BIN
#      (make -C oodos2/kernel, ld65's warnings fatal; native code, so not through the rules gate, which is 1.x's);
#   3. make -C oodos/sys check (mksys.py's tests);
#   4. GW-BASIC: make -C oodos/gwbasic (the size gate and the translation ledger, and the 65816 build's: native.py,
#      its size gate and its ledger, hw/future/gwbasic2.md's T6), then tools/gwlocale.sh (its images the same under
#      LC_ALL=C and en_US.UTF-8);
#   5. the BDOS model's own tests, with its RAM card (oodos/test/test_model.py, test/sd/oodos-ram.sparse);
#   6. the Guides against the sources they describe, then the check's own tests (make -C docs check);
#   7. no clock figure written as a number where HZ should be (tools/clock_literals.py);
#   8. oo2/, the OO-2's register map, is what oo2/MANIFEST says, and assembles (tools/oo2_refresh.py --check);
#   9. OODOS 2.x's system call names, oodos2/include's os.inc and os.h, the same (tools/os_names.py); (DS3,
#      hw/future/d2-switch.md) their blocks the same, every struct's sizeof and offsets in os.h under oocc against
#      os.inc's (tools/os_layout.py, oocc built first: tools/toolchain/oocc.sh); and tools/mk816.py's own tests (S7:
#      the .816 format's tool, its ld65 links; tools/test_mk816.py);
#  10. OODOS 2.x's tests on the emulator (test/oo2), built against ooe-6502's test API, booting the kernel from a
#      card tools/mkcard.py makes, with S4's programs and S6's OOFS.BIN, from oofs's repository (OOFS_REPO,
#      README.md), S7's .816 programs on an OOFS volume, and S8's shell on cards tools/mksyscard.py makes, and S9's
#      CP/M images, made and read back by cpmtools in Docker (tools/toolchain/build.sh cpmtools); and (DS1,
#      hw/future/d2-switch.md) oocc at test/oo2's OOCC_PIN, built first from OOCC_REPO's source into its cache
#      (tools/toolchain/oocc.sh): the cards' OOFS.BIN (DS2), the shell and the C programs (DS3) are oocc's:
#      only when OOE_6502_BUILD names an ooe-6502 build tree with emu_test_api built (README.md, "The OO-2's
#      tests"); else said, and skipped;
#  11. GW-BASIC's math vectors and programs (oodos/gwbasic/test/README.md) on the flat images, 1.x's on ooe-6502's
#      W65C02S core (make test) and the 65816 build's on its 65816 core (make test816: the plan's T1), the cores'
#      sources those of OOE_6502_BUILD's tree (its CMakeCache's source directory): only with OOE_6502_BUILD, as 10.
#
# Needs cc65 (ca65, ld65, ar65), Python 3, and oocc's repository (OOCC_REPO, default ~/workspace/oocc; a C compiler
# and make to build it, no network) from step 9; step 10 CMake, a C++17 compiler, and Docker for oodos-cpmtools:dev,
# which build.sh cpmtools builds the first time (its apt the only network used). (vbcc's image, oodos-s1-vbcc:dev,
# only when test/oo2's OODOS_CC chooses vbcc: tools/toolchain/build.sh images.) Not here yet, as they need
# the emulator's sources (the ooe-6502 repository's since the split): make -C oodos check (its run6502 case) and
# the books' examples on the emulator (test/test_docs_examples.cpp with test/oodos_rig.h).
set -u
mode=all
case ${1:-} in
    "") ;;
    changed) mode=changed; base=${2:-origin/main} ;;
    *) echo "usage: tools/check.sh [changed [BASE]]" >&2; exit 2 ;;
esac
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(mktemp -d "${TMPDIR:-/tmp}/oodos-check.XXXXXX")
trap 'rm -rf "$build"' EXIT
failed=""

steps=
suites=
if [ "$mode" = changed ]; then
    chosen=$(python3 -I "$root/tools/test_map.py" select "$base") || exit 1
    steps=" $(echo "$chosen" | sed -n 's/^steps *//p') "
    suites=$(echo "$chosen" | sed -n 's/^suites *//p')
    echo "changed from $base: steps:${steps}suites: ${suites:-none}"
fi
jobs=${JOBS:-$((($(nproc 2>/dev/null || echo 2) + 1) / 2))}

# wants NAME: everything is run, or the changes chose NAME.
wants() {
    [ "$mode" = all ] && return 0
    case $steps in *" $1 "*) return 0 ;; *) return 1 ;; esac
}

step() {
    name=$1
    shift
    echo "== $name"
    if "$@"; then
        echo "== $name: ok"
    else
        echo "== $name: FAILED"
        failed="$failed $name"
    fi
}

manifest() {
    (cd "$root/oo1" && grep -v '^#' MANIFEST | sha256sum -c --quiet)
}

programs() {
    make -s -C "$root/oodos" BUILD="$build/oodos" all utils &&
        make -s -C "$root/oodos/sys" BUILD="$build/sys" &&
        make -s -C "$root/oodos/ldr" BUILD="$build/ldr" &&
        make -s -C "$root/docs/examples" BUILD="$build/examples" &&
        make -s -C "$root/oodos2/kernel" BUILD="$build/kernel"
}

step test-map python3 -I "$root/tools/test_map.py" check
step oo1 manifest
wants build && step build programs
wants sys && step sys make -s -C "$root/oodos/sys" BUILD="$build/sys" check
wants step:gwbasic && step gwbasic make -s -C "$root/oodos/gwbasic" BUILD="$build/gwbasic"
wants gwlocale && step gwlocale sh "$root/tools/gwlocale.sh"
wants model && step model python3 -I "$root/oodos/test/test_model.py"
step docs make -s -C "$root/docs" check
step clock python3 -I "$root/tools/clock_literals.py"
step oo2 python3 -I "$root/tools/oo2_refresh.py" --check
step os-names python3 -I "$root/tools/os_names.py"
wants os-layout && step os-layout python3 -I "$root/tools/os_layout.py"
wants mk816 && step mk816 python3 -I "$root/tools/test_mk816.py"

oo2_tests() {
    oocc=$(sh "$root/tools/toolchain/oocc.sh") || return 1     # (DS1) oocc at its pin, built once per machine
    echo "oocc: $oocc"
    cmake -S "$root/test/oo2" -B "$build/oo2" -Dooe-6502_DIR="$OOE_6502_BUILD" >"$build/oo2-configure.log" 2>&1 ||
        { cat "$build/oo2-configure.log"; return 1; }
    grep -E "test API|OO-2 kit" "$build/oo2-configure.log"
    if [ "$mode" = all ]; then
        cmake --build "$build/oo2" -j "$jobs" >"$build/oo2-build.log" 2>&1 || { cat "$build/oo2-build.log"; return 1; }
        ctest --test-dir "$build/oo2" -j "$jobs" --no-tests=error --output-on-failure
    else
        # shellcheck disable=SC2086 # (a list of names)
        cmake --build "$build/oo2" -j "$jobs" --target $(printf 'test_%s ' $suites) >"$build/oo2-build.log" 2>&1 ||
            { cat "$build/oo2-build.log"; return 1; }
        ctest --test-dir "$build/oo2" -j "$jobs" --no-tests=error --output-on-failure \
            -R "^($(echo $suites | tr ' ' '|'))(_[0-9]+of[0-9]+)?\$"     # (a suite, or its shares)
    fi
}

gwbasic_tests() {
    src=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$OOE_6502_BUILD/CMakeCache.txt")
    [ -d "$src/components" ] || { echo "no components/ in $OOE_6502_BUILD's source tree ($src)"; return 1; }
    make -s -C "$root/oodos/gwbasic" BUILD="$build/gwbasic" EMU="$src/components" test test816
}

# The steps on the emulator: if chosen, and OOE_6502_BUILD is set. In changed mode, chosen and not set is a failure.
emulator() {
    if [ -n "${OOE_6502_BUILD:-}" ]; then
        step "$@"
    else
        echo "== $1: skipped (OOE_6502_BUILD names no ooe-6502 build: README.md, \"The OO-2's tests\")"
        [ "$mode" = all ] || failed="$failed $1"
    fi
}

if [ "$mode" = all ] || [ -n "$suites" ]; then emulator oo2-tests oo2_tests; fi
if wants gwbasic-tests; then emulator gwbasic-tests gwbasic_tests; fi

if [ -n "$failed" ]; then
    echo "check: failed:$failed"
    exit 1
fi
echo "check: all passed"
