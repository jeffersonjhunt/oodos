#!/bin/sh
# oodos's checks: each step says what it did, and the script fails if any failed. It is the gate's command, at a desk
# and in a job on the fleet's Actions runner (.gitea/workflows/gate.yaml; tools/builder/README.md).
#
#   tools/check.sh changed [BASE] [--list]   # what the branch's changes choose (tools/test-map.txt); --list stops once
#                                            # they are chosen, and prints them as names on its `chosen:` line
#   tools/check.sh NAME...                   # the quick steps and what these names choose: in a job, whose clone is
#                                            # one commit with no history. Whoever starts the run names them
#   tools/check.sh                           # everything: before a release
#
# NAME: a step (build sys model os-layout read816 fonts help docs-tests oo1-tests), one of test/oo2's suites without
# its oo2_ (boot, shell, cpm), core (boot, call and shell), all (every suite), none (the quick steps alone): what
# `changed --list` prints. A name that is none of these is an error (exit 2: nothing is run), never a skip. NOT run
# with names, and the run says so: working out what changed, which needs the history (it is `changed`'s, at a desk);
# and oobasic's own suites on this commit (its `make test-oo2`, from a checkout of oobasic), which a change to
# D-Flat, its port or the shell also owes (the oocs repository's AGENTS.md).
#
# changed: the paths that differ from BASE's merge base (origin/main by default, fetched first), in the working tree,
# choose the steps and test/oo2's suites; the quick steps (test-map, gate, oo1, docs, clock, oo2, os-names, ooap)
# always run. The suites run side by side, JOBS at once (half the CPUs by default): each is an emulator of its own, the
# cards read into its memory, its files in names of its own.
#
# The other repositories it reads, each at the commit its pin names, are fetched from the forge once per pin into
# ~/.cache/oodos (tools/toolchain/sibling.sh: from origin's address, in a job from the job's own server, or from
# SIBLING_URL): oocc (OOCC_PIN), oofs (OOFS_PIN) and oobasic (OOBASIC_PIN), test/oo2/CMakeLists.txt's; ooap
# (oodos2/ooap.pin); and the emulator, ooe-6502 (tools/toolchain/ooe-6502.pin), built by tools/toolchain/ooe.sh. One
# already named in the environment is taken as it is: OOCC_REPO, OOFS_REPO, OOBASIC_REPO, OOAP_REPO (a git
# repository each), OOE_6502_BUILD (an ooe-6502 build tree with emu_test_api built: README.md, "The OO-2's tests").
#
#   1. oo1/, the frozen register map, is what oo1/MANIFEST says;
#   2. the programs through the 65C816 rules gate, ld65's warnings fatal: make -C oodos all utils (the utilities,
#      the RSXs, OOLIB, OOUI, the examples), OODOS.SYS and its test programs (make -C oodos/sys), OOLDR
#      (make -C oodos/ldr) and the books' examples (make -C docs/examples); and OODOS 2.x's kernel, BOOT.BIN
#      (make -C oodos2/kernel, by oocc's ca65 and ld65, built first: tools/toolchain/oocc.sh; ld65's warnings fatal;
#      native code, so not through the rules gate, which is 1.x's);
#   3. make -C oodos/sys check (mksys.py's tests);
#   4. the BDOS model's own tests, with its RAM card (oodos/test/test_model.py, test/sd/oodos-ram.sparse);
#   5. the Guides against the sources they describe (make -C docs check); and the check's own tests (make -C docs
#      check-tests) when the check changed (docs-tests, tools/test-map.txt), or in the full check;
#   6. no clock figure written as a number where HZ should be (tools/clock_literals.py);
#   7. oo2/, the OO-2's register map, is what oo2/MANIFEST says, and assembles by oocc's ca65
#      (tools/oo2_refresh.py --check);
#   8. OODOS 2.x's system call names, oodos2/include's os.inc and os.h, the same (tools/os_names.py); (DS3,
#      hw/future/d2-switch.md) their blocks the same, every struct's sizeof and offsets in os.h under oocc against
#      os.inc's (tools/os_layout.py, oocc built first: tools/toolchain/oocc.sh); and tools/read816.py's own tests
#      (the .816 format read as the loader reads it; tools/test_read816.py);
#   9. OODOS 2.x's tests on the emulator (test/oo2), built against ooe-6502's test API, booting the kernel from a
#      card tools/mkcard.py makes, with S4's programs and S6's OOFS.BIN, from oofs's repository (OOFS_REPO,
#      README.md), S7's .816 programs on an OOFS volume, and S8's shell on cards tools/mksyscard.py makes, and S9's
#      CP/M images, made and read back by cpmtools (tools/toolchain/build.sh cpmtools: in Docker, or the builder
#      image's own), and OOBASIC, from its repository (OOBASIC_REPO; its own tests are run there); and (DS1,
#      hw/future/d2-switch.md) oocc at test/oo2's OOCC_PIN, built first from OOCC_REPO's source into its cache
#      (tools/toolchain/oocc.sh): the cards' OOFS.BIN (DS2), the shell and the C programs (DS3) are oocc's:
#      on the ooe-6502 build OOE_6502_BUILD names, or the pin's;
#  10. the console's fonts and their converter: oodos2/fonts/ooterm/ooterm16.bin what tools/oo2font.py makes of its BDF,
#      code page 437's table, every glyph there, and PSF2 read back (tools/test_oo2font.py);
#  11. (OODOS 2.8) the help's tools: oodos2/dflat/mkhelp.py's additions made and read back, and tools/ug2help.py's
#      book from the User's Guide, a page for every command (tools/test_help.py);
#  12. (OODOS 2.16, oodos issue 13) the OO-AP's pin: ooap (OOAP_REPO) cloned at
#      oodos2/ooap.pin's release, and its tools/check_pin.py run on the pin and the vendored oodos2/ooap/; and the
#      kernel's OO-AP names, backplane.inc's and ooap.s's, held to the vendored ooap.inc (tools/ooap_names.py);
#  13. (oodos issue 222) OODOS 1.x's tests on the emulator (test/CMakeLists.txt), built against ooe-6502's test API
#      as step 9's are: the books' examples (docs/examples) run from the CCP of OODOS.SYS on the OO-1 1.0 kit's
#      machine, booted from test/sd/oodos.sparse (test/test_docs_examples.cpp, with test/oodos_rig.h);
#  14. (oodos issue 275) the gate's workflow on the fleet's runner is the sdlc gate scaffold's text, and it, the
#      builder image's Dockerfile and the runbook name nothing private (tools/test_gate.py).
#
# Needs Python 3, git, and a C compiler and make to build oocc (tools/toolchain/oocc.sh), whose ca65, ld65 and ar65
# assemble and link OODOS 1.x's programs and the kernel in steps 2, 3 and 13 (oodos issue 279: no stock cc65), and
# whose tools steps 7 and 8 use; steps 9 and 13 CMake and a C++17 compiler; step 9 cpmtools: Docker
# for oodos-cpmtools:dev, which build.sh cpmtools builds the first time, or, where OODOS_CPMTOOLS=here says so (the
# builder image, tools/builder/Dockerfile, which has no Docker), the machine's own. Not here yet, as it needs the
# emulator's sources (the ooe-6502 repository's since the split): make -C oodos check (its run6502 case).
set -u
usage() { echo "usage: tools/check.sh [changed [BASE] [--list] | NAME...]" >&2; exit 2; }
mode=all
list=0
given=
case ${1:-} in
    "") ;;
    changed)
        mode=changed
        shift
        case ${1:-} in "" | -*) ;; *) given=$1; shift ;; esac
        case $# in
            0) ;;
            1) [ "$1" = --list ] || usage; list=1 ;;
            *) usage ;;
        esac
        base=${given:-origin/main} ;;
    -*) usage ;;
    *) mode=names ;;
esac
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(mktemp -d "${TMPDIR:-/tmp}/oodos-check.XXXXXX")
trap 'rm -rf "$build"' EXIT
failed=""

steps=
suites=
if [ "$mode" = changed ]; then
    # The default base is Gitea's main as it is now: fetch it first, so a stale copy doesn't choose too much.
    if [ -z "$given" ]; then
        if git -C "$root" fetch -q origin main 2>/dev/null; then
            echo "changed: origin/main fetched now, at $(git -C "$root" rev-parse --short origin/main)"
        else
            echo "changed: could not fetch origin; comparing with origin/main as last fetched"
        fi
    fi
    chosen=$(python3 -I "$root/tools/test_map.py" select "$base") || exit 1
    steps=" $(echo "$chosen" | sed -n 's/^steps *//p') "
    suites=$(echo "$chosen" | sed -n 's/^suites *//p')
    echo "changed from $base: steps:${steps}suites: ${suites:-none}"
    echo "chosen: $(echo "$chosen" | sed -n 's/^names *//p')"
    [ "$list" = 0 ] || exit 0
fi
# NAME...: what the names choose (tools/test_map.py names: one it does not know is refused, and nothing is run)
not_run="NOT run: working out what changed (\`tools/check.sh changed\`, at a desk: it needs the history), and oobasic's \`make test-oo2\` on this commit (from a checkout of oobasic)"
if [ "$mode" = names ]; then
    chosen=$(python3 -I "$root/tools/test_map.py" names "$@") || exit 2
    steps=" $(echo "$chosen" | sed -n 's/^steps *//p') "
    suites=$(echo "$chosen" | sed -n 's/^suites *//p')
    echo "named ($*), not chosen here: steps:${steps}suites: ${suites:-none}"
    echo "$not_run"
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

# (OODOS 2.16) ooap at the pin's release, a clone of OOAP_REPO checked out at its tag (check_pin.py wants a checkout),
# then its check of the pin and the vendored folder, and the names.
ooap_pin() {
    repo=$OOAP_REPO
    release=$ooap_release
    rm -rf "$build/ooap" &&
        git -c safe.directory='*' clone -q --no-checkout "$repo" "$build/ooap" &&
        git -c safe.directory='*' -c advice.detachedHead=false -C "$build/ooap" checkout -q "refs/tags/$release" &&
        python3 -I "$build/ooap/tools/check_pin.py" "$root/oodos2/ooap.pin" "$build/ooap" "$root/oodos2/ooap" &&
        python3 -I "$root/tools/ooap_names.py"
}

# (oodos issue 279) oocc at its pin, built first (once per machine: its cache) and given to every make as OOCC: OODOS
# 1.x's programs are oocc's ca65, ld65 and ar65's (oodos/oocc.mk), as the kernel is.
oocc_first() {
    OOCC=$(sh "$root/tools/toolchain/oocc.sh") || return 1
    export OOCC
}

sys_check() {
    oocc_first && make -s -C "$root/oodos/sys" BUILD="$build/sys" check
}

programs() {
    oocc_first &&
        make -s -C "$root/oodos" BUILD="$build/oodos" all utils &&
        make -s -C "$root/oodos/sys" BUILD="$build/sys" &&
        make -s -C "$root/oodos/ldr" BUILD="$build/ldr" &&
        make -s -C "$root/docs/examples" BUILD="$build/examples" &&
        make -s -C "$root/oodos2/kernel" BUILD="$build/kernel" OOCC="$OOCC"
}

# The other repositories, each at its pin (tools/toolchain/sibling.sh), but one the environment already names. oocc
# and ooap are read by the quick steps, oofs and oobasic by test/oo2's suites, the emulator by the steps on it.
pin() {
    sed -n "s/^set($1 \\([0-9a-f]*\\))\$/\\1/p" "$root/test/oo2/CMakeLists.txt"
}
ooap_release=$(sed -n 's/^release[[:space:]]*\([^[:space:]#]*\).*/\1/p' "$root/oodos2/ooap.pin")
siblings() {
    [ -n "${OOCC_REPO:-}" ] || OOCC_REPO=$(sh "$root/tools/toolchain/sibling.sh" oocc "$(pin OOCC_PIN)") || return 1
    [ -n "${OOAP_REPO:-}" ] ||
        OOAP_REPO=$(sh "$root/tools/toolchain/sibling.sh" ooap "$(head -1 "$root/oodos2/ooap.pin")" \
            "refs/tags/$ooap_release") || return 1
    export OOCC_REPO OOAP_REPO
    if [ "$mode" = all ] || [ -n "$suites" ]; then
        [ -n "${OOFS_REPO:-}" ] || OOFS_REPO=$(sh "$root/tools/toolchain/sibling.sh" oofs "$(pin OOFS_PIN)") || return 1
        [ -n "${OOBASIC_REPO:-}" ] ||
            OOBASIC_REPO=$(sh "$root/tools/toolchain/sibling.sh" oobasic "$(pin OOBASIC_PIN)") || return 1
        export OOFS_REPO OOBASIC_REPO
    fi
    # (oodos issue 277) the one input not at a pin: the environment's OOE_6502_BUILD, said so in the output
    emu_from=" (the environment's OOE_6502_BUILD, not tools/toolchain/ooe-6502.pin's)"
    if [ -z "${OOE_6502_BUILD:-}" ] && { [ "$mode" = all ] || [ -n "$suites" ] || wants oo1-tests; }; then
        emu_from=
        OOE_6502_BUILD=$(sh "$root/tools/toolchain/ooe.sh") || return 1
        export OOE_6502_BUILD
    fi
    echo "oocc: $OOCC_REPO; ooap: $OOAP_REPO; oofs: ${OOFS_REPO:-not needed}; oobasic: ${OOBASIC_REPO:-not needed};" \
        "the emulator: ${OOE_6502_BUILD:-not needed}${OOE_6502_BUILD:+$emu_from}"
}
step siblings siblings
[ -z "$failed" ] || { echo "check: failed:$failed"; exit 1; }

step test-map python3 -I "$root/tools/test_map.py" check
step gate python3 -I "$root/tools/test_gate.py"
step oo1 manifest
wants build && step build programs
wants sys && step sys sys_check
wants model && step model python3 -I "$root/oodos/test/test_model.py"
step docs make -s -C "$root/docs" check
wants docs-tests && step docs-tests make -s -C "$root/docs" check-tests
step clock python3 -I "$root/tools/clock_literals.py"
step oo2 python3 -I "$root/tools/oo2_refresh.py" --check
step os-names python3 -I "$root/tools/os_names.py"
step ooap ooap_pin
wants os-layout && step os-layout python3 -I "$root/tools/os_layout.py"
wants read816 && step read816 python3 -I "$root/tools/test_read816.py"
wants fonts && step fonts python3 -I "$root/tools/test_oo2font.py"
wants help && step help python3 -I "$root/tools/test_help.py"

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

# The steps on the emulator, on OOE_6502_BUILD's build (the environment's, or the pin's: siblings, above).
if [ "$mode" = all ] || [ -n "$suites" ]; then step oo2-tests oo2_tests; fi

# (oodos issue 222) OODOS 1.x's tests on the emulator: OODOS.SYS and the examples built by oocc's ca65 and ld65 (OOCC)
# into the build tree.
oo1_tests() {
    oocc_first || return 1
    cmake -S "$root/test" -B "$build/oo1" -Dooe-6502_DIR="$OOE_6502_BUILD" >"$build/oo1-configure.log" 2>&1 ||
        { cat "$build/oo1-configure.log"; return 1; }
    grep -E "test API|OO-1 kit" "$build/oo1-configure.log"
    cmake --build "$build/oo1" -j "$jobs" >"$build/oo1-build.log" 2>&1 || { cat "$build/oo1-build.log"; return 1; }
    ctest --test-dir "$build/oo1" --no-tests=error --output-on-failure
}

if wants oo1-tests; then step oo1-tests oo1_tests; fi

if [ -n "$failed" ]; then
    echo "check: failed:$failed"
    exit 1
fi
[ "$mode" != names ] || echo "$not_run"
echo "check: all passed"
