#!/bin/sh
# oodos's checks, run locally (there is no CI): each step says what it did, and the script fails if any failed.
#
#   tools/check.sh
#
#   1. oo1/, the frozen register map, is what oo1/MANIFEST says;
#   2. the programs through the 65C816 rules gate, ld65's warnings fatal: make -C oodos all utils (the utilities,
#      the RSXs, OOLIB, OOUI, the examples), OODOS.SYS and its test programs (make -C oodos/sys), OOLDR
#      (make -C oodos/ldr) and the books' examples (make -C docs/examples);
#   3. make -C oodos/sys check (mksys.py's tests);
#   4. GW-BASIC: make -C oodos/gwbasic (the size gate and the translation ledger), then tools/gwlocale.sh (its
#      images the same under LC_ALL=C and en_US.UTF-8);
#   5. the BDOS model's own tests, with its RAM card (oodos/test/test_model.py, test/sd/oodos-ram.sparse);
#   6. the Guides against the sources they describe, then the check's own tests (make -C docs check);
#   7. no clock figure written as a number where HZ should be (tools/clock_literals.py);
#   8. oo2/, the OO-2's register map, is what oo2/MANIFEST says, and assembles (tools/oo2_refresh.py --check).
#
# Needs cc65 (ca65, ld65, ar65) and Python 3. Not here yet, as they need the emulator's sources (the ooe-6502
# repository's since the split): make -C oodos check (its run6502 case), GW-BASIC's make test, and the books'
# examples on the emulator (test/test_docs_examples.cpp with test/oodos_rig.h).
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(mktemp -d "${TMPDIR:-/tmp}/oodos-check.XXXXXX")
trap 'rm -rf "$build"' EXIT
failed=""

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
        make -s -C "$root/docs/examples" BUILD="$build/examples"
}

step oo1 manifest
step build programs
step sys make -s -C "$root/oodos/sys" BUILD="$build/sys" check
step gwbasic make -s -C "$root/oodos/gwbasic" BUILD="$build/gwbasic"
step gwlocale sh "$root/tools/gwlocale.sh"
step model python3 -I "$root/oodos/test/test_model.py"
step docs make -s -C "$root/docs" check
step clock python3 -I "$root/tools/clock_literals.py"
step oo2 python3 -I "$root/tools/oo2_refresh.py" --check

if [ -n "$failed" ]; then
    echo "check: failed:$failed"
    exit 1
fi
echo "check: all passed"
