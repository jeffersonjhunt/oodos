#!/bin/sh
# oocc.sh: oocc, the C compiler OODOS 2.x's C moves to (hw/future/d2-switch.md, stage DS1), built from its pinned
# commit's source on this machine and cached per pin; never on PATH. oocc's tools keep cc65's names (cc65, ca65,
# ld65), while the kernel, 1.x and GW-BASIC are built by the system's cc65 2.19 from PATH, so oocc's are always
# called by the full path this prints.
#
#   oocc.sh                      oocc at OOCC_PIN built (the first time) and its directory printed: bin/cc65,
#                                bin/ca65, bin/ld65, bin/cl65, lib/ (oodos.lib; (DS2b) native816-free-large.lib,
#                                the freestanding library OOFS.BIN links), cfg/, include/
#   oocc.sh oofs OOFS OUT        (DS1) OOFS.BIN by oocc's large model at -O: liboofs from OOFS (a tree holding lib/
#                                and include/: `git archive` of oofs at its pin, unpatched) with oodos2/fs's C, linked
#                                with oodos2/fs/head.s by oodos2/fs/oofs.cfg (oodos2/fs/Makefile) into OUT: OOFS.BIN,
#                                OOFS.map, OOFS.lbl (ld65's labels), warnings.txt, make.log. (DS2) The OOFS.BIN the
#                                cards carry.
#   oocc.sh oslib OUT            (DS3) OUT/os.lib: oodos2/lib's wrappers, os.c and oscall.s (os_call in ca65), by
#                                oodos2/lib's Makefile
#   oocc.sh prog816 OUT NAME SOURCE.c... [-far FAR.c...] [-databank]
#                                (DS1) a .816 by cl65 -t oodos -O with os.lib (the environment's OSLIB, or one built
#                                into OUT), by oodos2/lib's Makefile, into OUT: NAME.816, NAME.map, make.log. (DS3)
#                                The programs' build. -far's files go in a second code segment (CODE2: --code-name),
#                                which the loader puts in a bank of its own; a .h is found beside the sources, not
#                                compiled; -databank (vbcc's: the data on a bank's start) has no o816 equivalent and is
#                                ignored (d2-switch.md, section 4)
#
# The pin is test/oo2/CMakeLists.txt's OOCC_PIN (or the environment's OOCC_PIN), a commit on oocc's main; oocc's
# repository is OOCC_REPO (default ~/workspace/oocc), read by `git archive` only, never changed. The build is
# ${XDG_CACHE_HOME:-~/.cache}/oodos/oocc-PIN: `make bin` and `make -C libsrc native816` (which makes the freestanding
# library too, from oocc 6be65386 on), a stamp when both pass and the libraries are there, so
# each pin is built once per machine and shared by every worktree and the gate. No Docker and no network.
set -eu
# (cc65's own variables would send oocc's tools to the system cc65's headers, libraries and configurations)
unset CC65_HOME CC65_INC CA65_INC LD65_LIB LD65_OBJ LD65_CFG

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
    if ! { make -C "$work" -j"$jobs" bin && make -C "$work/libsrc" -j"$jobs" native816; } > "$work/build.log" 2>&1
    then
        tail -30 "$work/build.log" >&2
        echo "oocc.sh: oocc $pin didn't build (the log: $work/build.log)" >&2
        exit 1
    fi
    for lib in oodos.lib native816-free-large.lib; do
        if [ ! -f "$work/lib/$lib" ]; then
            echo "oocc.sh: oocc $pin built no lib/$lib (OOFS.BIN needs oocc 6be65386 or later; the build: $work)" >&2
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
    for f in "$@"; do
        case "$f" in
        -far) far=1; continue ;;
        -databank) continue ;;          # (vbcc's: o816 bank-aligns no data segment smaller than a bank)
        *.h) continue ;;                # (a header the sources include, found beside them)
        esac
        f="$(cd "$(dirname "$f")" && pwd)/$(basename "$f")"
        if [ $far = 1 ]; then fars="$fars $f"; else srcs="$srcs $f"; fi
    done
    oslib=${OSLIB:-$out/os.lib}
    # shellcheck disable=SC2086
    if make -C "$root/oodos2/lib" OOCC="$dir" OUT="$out" LIBOUT="$out" OSLIB="$oslib" NAME="$name" SRC="$srcs" \
            FAR="$fars" > "$out/make.log" 2>&1; then
        echo "make exit 0" >> "$out/make.log"
    else
        echo "make exit $?" >> "$out/make.log"
        cat "$out/make.log" >&2
        exit 1
    fi
    [ -f "$out/$name.816" ]
    exit 0
fi

echo "usage: oocc.sh | oocc.sh oofs OOFS OUT | oocc.sh oslib OUT |" \
     "oocc.sh prog816 OUT NAME SOURCE.c... [-far FAR.c...] [-databank]" >&2
exit 2
