#!/bin/sh
# oocc.sh: oocc, OODOS 2.x's C compiler (hw/future/d2-switch.md), built from its pinned
# commit's source on this machine and cached per pin; never on PATH. oocc's tools keep cc65's names (cc65, ca65,
# ld65), which a system cc65 may have too (an OOBASIC that takes no OOCC is built by one, from PATH), so oocc's are
# always called by the full path this prints. OODOS 2.x's kernel is assembled and linked by oocc's ca65 and ld65 (the
# owner, 2026-12-09: oodos2/kernel/Makefile, given this directory as OOCC), and so are OODOS 1.x's programs (oodos
# issue 279: oodos/oocc.mk).
#
#   oocc.sh                      oocc at OOCC_PIN built (the first time) and its directory printed: bin/cc65,
#                                bin/ca65, bin/ld65, bin/cl65, lib/ (oodos.lib; (DS2b) oocc-free-large.lib,
#                                the freestanding library OOFS.BIN links), cfg/, include/
#   oocc.sh oofs OOFS OUT        (DS1) OOFS.BIN by oocc's large model at -O: liboofs from OOFS (a tree holding lib/
#                                and include/: `git archive` of oofs at its pin, unpatched) with oodos2/fs's C, linked
#                                with oodos2/fs/head.s by oodos2/fs/oofs.cfg (oodos2/fs/Makefile) into OUT: OOFS.BIN,
#                                OOFS.map, OOFS.lbl (ld65's labels), warnings.txt, make.log. (DS2) The OOFS.BIN the
#                                cards carry.
#   oocc.sh oslib OUT            (DS3) OUT/os.lib: oodos2/lib's wrappers, os.c and oscall.s (os_call in ca65), by
#                                oodos2/lib's Makefile
#   oocc.sh prog816 OUT NAME SOURCE.c... [-far FAR.c...] [-stack BYTES]
#                                (DS1) a .816 by cl65 -t oodos -O with os.lib (the environment's OSLIB, or one built
#                                into OUT), by oodos2/lib's Makefile, into OUT: NAME.816, NAME.map, make.log. (DS3)
#                                The programs' build. -far's files go in a second code segment (CODE2: --code-name),
#                                which the loader puts in a bank of its own; a .h is found beside the sources, not
#                                compiled; a .s is assembled by cl65 too (ZIP's and UNZIP's hot loops). -stack: the
#                                header's stack (cl65 --stack-size), oocc's 4096 without it
#   oocc.sh asm816 OUT.816 CFG SOURCE.s [CA65 OPTION...]
#                                a .816 in ca65: SOURCE.s by oocc's ca65 (--cpu 65816 -g, and the options given),
#                                linked by its ld65 with CFG, a config whose output is its o816 format (test/oo2/
#                                progs/prog1.cfg and prog816.cfg), into OUT.816, with OUT.o beside it; a warning of
#                                either is an error
#   oocc.sh oobasic SRC OUT      OUT/OOBASIC.816 by OOBASIC's own Makefile, from SRC, its source, which is given this
#                                oocc as OOCC (an OOBASIC from before oocc 1.0 takes no notice of it)
#   oocc.sh systools OUT         (OODOS 2.18, oodos issue 291) the system card's compiler, assembler and linker as
#                                OODOS programs, OUT/CC65.816, CA65.816 and LD65.816 (oocc's `make oodos-tools`), and
#                                OUT/Library, what they find in SYSTEM:/System/Library (its `make oodos-library`;
#                                oocc#276, oocc's doc/oodos.md). Built once per pin in the cache's tree, under a lock
#                                (a stamp, .systools, when both pass), then copied: OUT is made again from nothing;
#                                and (oocc 1.17.0) the build's lib/muldiv.lib in OUT/Library/lib, for CC65 -muldiv
#
# The pin is test/oo2/CMakeLists.txt's OOCC_PIN (or the environment's OOCC_PIN), a commit on oocc's main; oocc's
# repository is OOCC_REPO (default ~/workspace/oocc), read by `git archive` only, never changed. The build is
# ${XDG_CACHE_HOME:-~/.cache}/oodos/oocc-PIN: `make bin` and `make lib` (oocc 1.0's names:
# an older pin doesn't build here), a stamp when both pass and the libraries are there, so each pin is built once
# per machine and shared by every worktree and the gate. No Docker and no network.
set -eu
# (oocc's own variables would send its tools to another oocc's headers, libraries and configurations)
unset OOCC_HOME OOCC_INC OOCC_ASMINC OOCC_LIB OOCC_OBJ OOCC_CFG
# (oodos issue 293) and what oocc's make and src/oodos-tools.sh take from the environment into the tools' bytes, which
# the cache then keeps for every later build at the pin: BUILD_ID, the host tools' banner (src/Makefile), which
# oodos-tools.sh copies into CC65.816's, CA65.816's and LD65.816's; PREFIX, the search paths built into the host
# tools (its share/oocc/include and the rest, which would come before the tree's own headers)
unset BUILD_ID PREFIX

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)

pin=${OOCC_PIN:-$(sed -n 's/^set(OOCC_PIN \([0-9a-f]*\))$/\1/p' "$root/test/oo2/CMakeLists.txt")}
[ -n "$pin" ] || { echo "oocc.sh: no OOCC_PIN in test/oo2/CMakeLists.txt" >&2; exit 1; }
repo=${OOCC_REPO:-$HOME/workspace/oocc}
cache=${XDG_CACHE_HOME:-$HOME/.cache}/oodos
dir=$cache/oocc-$pin

if [ ! -f "$dir/.built" ]; then
    mkdir -p "$cache"
    # built beside the cache's directory, then moved into place: two builds at once never share a half-built tree
    work=$(mktemp -d "$cache/oocc-$pin.XXXXXX")
    if ! git -c safe.directory='*' -C "$repo" archive --format=tar "$pin" | tar xf - -C "$work"; then
        echo "oocc.sh: no oocc $pin in $repo: set OOCC_REPO" >&2
        rm -rf "$work"
        exit 1
    fi
    jobs=$(nproc 2>/dev/null || echo 4)
    if ! { make -C "$work" -j"$jobs" bin && make -C "$work" -j"$jobs" lib; } > "$work/build.log" 2>&1
    then
        tail -30 "$work/build.log" >&2
        echo "oocc.sh: oocc $pin didn't build (the log: $work/build.log)" >&2
        exit 1
    fi
    for lib in oodos.lib oocc-free-large.lib; do
        if [ ! -f "$work/lib/$lib" ]; then
            echo "oocc.sh: oocc $pin built no lib/$lib (it needs oocc 1.0.0 or later; the build: $work)" >&2
            exit 1
        fi
    done
    echo "$pin" > "$work/.built"
    if ! mv -T "$work" "$dir" 2>/dev/null; then
        [ -f "$dir/.built" ] || { echo "oocc.sh: can't put oocc at $dir" >&2; exit 1; }
        rm -rf "$work"                  # (another build put it there first)
    fi
fi

if [ $# -eq 0 ]; then
    echo "$dir"
    exit 0
fi

if [ "$1" = oofs ] && [ $# -eq 3 ]; then
    oofs=$(cd "$2" && pwd)
    mkdir -p "$3"
    out=$(cd "$3" && pwd)
    if make -C "$root/oodos2/fs" OOCC="$dir" OOFS="$oofs" OUT="$out" > "$out/make.log" 2>&1; then
        echo "make exit 0" >> "$out/make.log"
    else
        echo "make exit $?" >> "$out/make.log"
        cat "$out/make.log" >&2
        exit 1
    fi
    [ -f "$out/OOFS.BIN" ]
    exit 0
fi

if [ "$1" = oslib ] && [ $# -eq 2 ]; then
    mkdir -p "$2"
    out=$(cd "$2" && pwd)
    if make -C "$root/oodos2/lib" oslib OOCC="$dir" LIBOUT="$out" > "$out/make.log" 2>&1; then
        echo "make exit 0" >> "$out/make.log"
    else
        echo "make exit $?" >> "$out/make.log"
        cat "$out/make.log" >&2
        exit 1
    fi
    [ -f "$out/os.lib" ]
    exit 0
fi

if [ "$1" = prog816 ] && [ $# -ge 4 ]; then
    mkdir -p "$2"
    out=$(cd "$2" && pwd)
    name=$3
    shift 3
    srcs=""
    fars=""
    far=0
    stack=""
    want_stack=0
    for f in "$@"; do
        if [ $want_stack = 1 ]; then stack=$f; want_stack=0; continue; fi
        case "$f" in
        -far) far=1; continue ;;
        -stack) want_stack=1; continue ;;
        *.h) continue ;;                # (a header the sources include, found beside them)
        esac
        f="$(cd "$(dirname "$f")" && pwd)/$(basename "$f")"
        if [ $far = 1 ]; then fars="$fars $f"; else srcs="$srcs $f"; fi
    done
    oslib=${OSLIB:-$out/os.lib}
    # shellcheck disable=SC2086
    if make -C "$root/oodos2/lib" OOCC="$dir" OUT="$out" LIBOUT="$out" OSLIB="$oslib" NAME="$name" SRC="$srcs" \
            FAR="$fars" STACK="$stack" > "$out/make.log" 2>&1; then
        echo "make exit 0" >> "$out/make.log"
    else
        echo "make exit $?" >> "$out/make.log"
        cat "$out/make.log" >&2
        exit 1
    fi
    [ -f "$out/$name.816" ]
    exit 0
fi

if [ "$1" = asm816 ] && [ $# -ge 4 ]; then
    out=$2
    cfg=$3
    src=$4
    shift 4
    mkdir -p "$(dirname "$out")"
    "$dir/bin/ca65" --cpu 65816 -g --warnings-as-errors "$@" -o "${out%.816}.o" "$src"
    exec "$dir/bin/ld65" --warnings-as-errors -C "$cfg" -o "$out" "${out%.816}.o"
fi

if [ "$1" = oobasic ] && [ $# -eq 3 ]; then
    mkdir -p "$3"
    out=$(cd "$3" && pwd)
    exec make -s -C "$2" BUILD="$out" OOCC="$dir" "$out/OOBASIC.816"
fi

if [ "$1" = systools ] && [ $# -eq 2 ]; then
    if [ ! -f "$dir/.systools" ]; then
        # (in the shared tree, which oocc's scripts write in: one build at a time, the others wait and find the stamp)
        # (oodos issue 293: ccopts, cfg and stack are oodos-tools.sh's own, read unset for CA65.816 and LD65.816, so
        # one in the environment would change their bytes; and the order it packs and links the modules in is sort's,
        # ls's and the shell's, which follow the locale's collation: C, the same on every machine)
        if ! env -u ccopts -u cfg -u stack LC_ALL=C flock "$dir/.systools.lock" sh -c '
            [ -f "$1/.systools" ] && exit 0
            { make -C "$1" oodos-tools && make -C "$1" oodos-library; } > "$1/systools.log" 2>&1 &&
                touch "$1/.systools"' sh "$dir"
        then
            tail -30 "$dir/systools.log" >&2
            echo "oocc.sh: oocc $pin's OODOS tools didn't build (the log: $dir/systools.log)" >&2
            exit 1
        fi
    fi
    for f in CC65.816 CA65.816 LD65.816 Library/lib/oodos.lib; do
        [ -f "$dir/oodos/$f" ] || { echo "oocc.sh: oocc $pin made no oodos/$f (oocc#276 or later is needed)" >&2; exit 1; }
    done
    rm -rf "$2"
    mkdir -p "$2"
    cp "$dir/oodos/CC65.816" "$dir/oodos/CA65.816" "$dir/oodos/LD65.816" "$2/"
    cp -R "$dir/oodos/Library" "$2/Library"
    # (OODOS 2.18, oocc 1.17.0's -muldiv) lib/muldiv.lib, which a program compiled with CC65 -muldiv links before
    # oodos.lib (LD65 ... HELLO.O muldiv.lib oodos.lib: oocc's doc/guide/cc65.md); oocc 1.17.0's oodos-library.sh
    # leaves it out, so it is copied from the same build's lib/
    [ -f "$dir/lib/muldiv.lib" ] ||
        { echo "oocc.sh: oocc $pin made no lib/muldiv.lib (oocc 1.17.0 or later is needed)" >&2; exit 1; }
    cp "$dir/lib/muldiv.lib" "$2/Library/lib/"
    exit 0
fi

echo "usage: oocc.sh | oocc.sh oofs OOFS OUT | oocc.sh oslib OUT |" \
     "oocc.sh prog816 OUT NAME SOURCE.c... [-far FAR.c...] [-stack BYTES] |" \
     "oocc.sh asm816 OUT.816 CFG SOURCE.s [CA65 OPTION...] | oocc.sh oobasic SRC OUT | oocc.sh systools OUT" >&2
exit 2
