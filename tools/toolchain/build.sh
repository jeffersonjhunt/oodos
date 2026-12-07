#!/bin/sh
# build.sh: stage S1's toolchain trial (hw/future/s1-toolchain.md): the compilers' images, and the trial built in them;
# and (stage S4, hw/future/s4-oscall.md) an OODOS 2.x program in C, built with oodos2/lib's wrappers.
#
#   build.sh images                          build oodos-s1-vbcc:dev (native) and oodos-s1-calypsi:dev (linux/amd64)
#   build.sh vbcc|calypsi OOFS OUT [OPT]     build test/s1 with liboofs from OOFS (a tree holding lib/ and include/,
#                                            e.g. `git archive` of oofs main) into OUT: s1.bin, the map, warnings.txt
#   build.sh prog816 OUT NAME SOURCE.c... [-far FAR.c...] [-databank]
#                                            (stage S7, hw/future/s7-loader.md) a .816 program, by vbcc at -O0 with
#                                            oodos2/lib (Makefile.vbcc), made by tools/mk816.py from vlink's links,
#                                            into OUT: NAME.816, NAME.sym (the reference link's), make.log. FAR's
#                                            code goes in a second code segment; -databank puts the data on a
#                                            bank's start; (S8) a .h among them is copied beside the sources, not
#                                            compiled (the shell's shell.h).
#                                            (DS3, hw/future/d2-switch.md) vbcc's, kept until DS5: the programs are
#                                            oocc's (tools/toolchain/oocc.sh prog816)
#   build.sh oofs OOFS OUT                   (stage S6, hw/future/s6-oofs.md) OOFS.BIN, liboofs from OOFS (a tree
#                                            holding lib/ and include/: `git archive` of oofs at its pin) with
#                                            oodos2/fs's file group, by vbcc at -O0 (oodos2/fs/Makefile.vbcc), into
#                                            OUT: OOFS.BIN (loaded at $030000), OOFS.map, OOFS.sym, warnings.txt,
#                                            make.log. (DS2, hw/future/d2-switch.md) vbcc's, kept until DS5: the
#                                            OOFS.BIN the cards carry is oocc's (tools/toolchain/oocc.sh oofs)
#   build.sh cpmtools-image                  (stage S9, hw/future/s9-cpm.md) build oodos-cpmtools:dev, cpmtools and
#                                            mtools (cpmtools.Dockerfile; apt's network is used here only)
#   build.sh cpmtools OUT SCRIPT [FILE...]   SCRIPT (sh, or python3 for a .py) run in oodos-cpmtools:dev, built first if
#                                            it isn't there, in /work with SCRIPT and the FILEs in /work/in and a
#                                            diskdefs of cpmtools's own and oodos/diskdefs's; what it leaves in
#                                            /work/out comes back into OUT, its output in OUT/run.log
#
# Docker here may be Docker-out-of-Docker, so nothing is bind-mounted: the sources go into the container on stdin as
# a tar and the outputs come back the same way. The containers have no network and are removed when they end.
#
# OOFS is copied, never changed: the copy gets test/s1/oofs-int16.patch unless oofs has the fix (both compilers: oofs's code that assumed
# a 32-bit int) and, for vbcc, test/s1/oofs-vbcc.patch (a vbcc code-generation bug worked round). Both are findings
# of the trial, not changes to oofs. Run the result with test/s1/run816.cpp against ooe-6502's test API.
#
# Calypsi's licence allows personal, non-commercial use and forbids publishing comparisons with other products:
# what its build measures stays with the owner.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)

if [ "${1:-}" = images ]; then
    docker build -t oodos-s1-vbcc:dev -f "$here/vbcc.Dockerfile" "$here"
    docker build --platform linux/amd64 -t oodos-s1-calypsi:dev -f "$here/calypsi.Dockerfile" "$here"
    exit 0
fi

cpmtools_image() {
    ctx=$(mktemp -d)
    cp "$here/cpmtools.Dockerfile" "$ctx/Dockerfile"
    cp "$root/oodos/test/cpmtools-fsck-stamps.patch" "$ctx/"
    docker build -q -t oodos-cpmtools:dev "$ctx" > /dev/null
    rm -rf "$ctx"
}

if [ "${1:-}" = cpmtools-image ]; then
    cpmtools_image
    exit 0
fi

if [ "${1:-}" = cpmtools ] && [ $# -ge 3 ]; then
    out=$2
    script=$3
    shift 3
    docker image inspect oodos-cpmtools:dev > /dev/null 2>&1 || cpmtools_image
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    mkdir -p "$tmp/in" "$out"
    cp "$script" "$root/oodos/diskdefs" "$tmp/in/"
    for f in "$@"; do cp "$f" "$tmp/in/"; done
    case "$script" in *.py) run="python3 -I in/$(basename "$script")" ;; *) run="sh in/$(basename "$script")" ;; esac
    tar cf - -C "$tmp" in | docker run --rm -i --network none oodos-cpmtools:dev sh -c "
        mkdir -p /work/out && cd /work && tar xf - &&
        cat /etc/cpmtools/diskdefs in/diskdefs > diskdefs &&
        { $run > out/run.log 2>&1; echo \"exit \$?\" >> out/run.log; } &&
        tar cf - -C /work/out ." | tar xf - -C "$out"
    if ! tail -1 "$out/run.log" | grep -q '^exit 0$'; then
        cat "$out/run.log" >&2
        exit 1
    fi
    exit 0
fi

if [ "${1:-}" = prog816 ] && [ $# -ge 4 ]; then
    out=$2
    name=$3
    shift 3
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    mkdir -p "$tmp/src" "$out"
    srcs=""
    fars=""
    databank=""
    far=0
    for f in "$@"; do
        case "$f" in
        -far) far=1; continue ;;
        -databank) databank=1; continue ;;
        *.h) cp "$f" "$tmp/src/"; continue ;;   # (S8) a header the sources include, beside them
        esac
        cp "$f" "$tmp/src/"
        if [ $far = 1 ]; then
            fars="$fars /work/src/$(basename "$f")"
        else
            srcs="$srcs /work/src/$(basename "$f")"
        fi
    done
    (cd "$root" && tar cf - oodos2/include oodos2/lib tools/mk816.py) > "$tmp/in.tar"
    tar rf "$tmp/in.tar" -C "$tmp" src
    docker run --rm -i --network none oodos-s1-vbcc:dev sh -c "
        mkdir -p /work && tar xf - -C /work &&
        make -C /work/oodos2/lib -f Makefile.vbcc 816 SRC='$srcs' FAR='$fars' DATABANK='$databank' NAME='$name' OUT=/work/out \
            > /work/make.log 2>&1
        echo \"make exit \$?\" >> /work/make.log
        mkdir -p /work/out && cp /work/make.log /work/out/ &&
        tar cf - -C /work/out make.log \$(cd /work/out && ls '$name.816' '$name.sym' 2>/dev/null)" < "$tmp/in.tar" |
        tar xf - -C "$out"
    if ! tail -1 "$out/make.log" | grep -q '^make exit 0$'; then
        cat "$out/make.log" >&2
        exit 1
    fi
    [ -f "$out/$name.816" ]
    exit 0
fi

if [ "${1:-}" = oofs ] && [ $# -eq 3 ]; then
    oofs=$2
    out=$3
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    mkdir -p "$tmp/oofs" "$out"
    (cd "$oofs" && tar cf - lib include) | tar xf - -C "$tmp/oofs"
    # the copy patched as S1's trial is (above): the 16-bit int fix only on an older tree, vbcc's workaround always
    if ! patch -s -d "$tmp/oofs" -p1 -R --dry-run < "$root/test/s1/oofs-int16.patch" > /dev/null 2>&1; then
        patch -s -d "$tmp/oofs" -p1 < "$root/test/s1/oofs-int16.patch"
    fi
    patch -s -d "$tmp/oofs" -p1 < "$root/test/s1/oofs-vbcc.patch"
    (cd "$root" && tar cf - oodos2/include oodos2/lib oodos2/fs) > "$tmp/in.tar"
    tar rf "$tmp/in.tar" -C "$tmp" oofs
    docker run --rm -i --network none oodos-s1-vbcc:dev sh -c "
        mkdir -p /work && tar xf - -C /work &&
        make -C /work/oodos2/fs -f Makefile.vbcc OOFS=/work/oofs OUT=/work/out > /work/make.log 2>&1
        echo \"make exit \$?\" >> /work/make.log
        mkdir -p /work/out && cp /work/make.log /work/out/ && tar cf - -C /work/out OOFS.BIN OOFS.map OOFS.sym warnings.txt make.log" < "$tmp/in.tar" | tar xf - -C "$out" 2>/dev/null
    if ! tail -1 "$out/make.log" | grep -q '^make exit 0$'; then
        cat "$out/make.log" >&2
        exit 1
    fi
    [ -f "$out/OOFS.BIN" ]
    exit 0
fi

if [ $# -lt 3 ] || { [ "$1" != vbcc ] && [ "$1" != calypsi ]; }; then
    echo "usage: build.sh images | build.sh vbcc|calypsi OOFS OUT [OPT] |" \
         "build.sh prog816 OUT NAME SOURCE.c... [-far FAR.c...] [-databank] | build.sh oofs OOFS OUT |" \
         "build.sh cpmtools-image | build.sh cpmtools OUT SCRIPT [FILE...]" >&2
    exit 2
fi
cc=$1
oofs=$2
out=$3
opt=${4:-}

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/oofs" "$out"
(cd "$oofs" && tar cf - lib include) | tar xf - -C "$tmp/oofs"
# oofs fixed its 16-bit int loops on 2026-12-04: the patch goes on an older tree only
if patch -s -d "$tmp/oofs" -p1 -R --dry-run < "$root/test/s1/oofs-int16.patch" > /dev/null 2>&1; then
    echo "oofs has the 16-bit int fix: oofs-int16.patch not applied"
else
    patch -s -d "$tmp/oofs" -p1 < "$root/test/s1/oofs-int16.patch"
fi
if [ "$cc" = vbcc ]; then
    patch -s -d "$tmp/oofs" -p1 < "$root/test/s1/oofs-vbcc.patch"
    image=oodos-s1-vbcc:dev
    platform=
    [ -n "$opt" ] || opt=-O0
else
    image=oodos-s1-calypsi:dev
    platform="--platform linux/amd64"
    [ -n "$opt" ] || opt="-O2 --space"
fi

(cd "$root" && tar cf - test/s1) > "$tmp/in.tar"
tar rf "$tmp/in.tar" -C "$tmp" oofs
# shellcheck disable=SC2086
docker run --rm -i --network none $platform "$image" sh -c "
    mkdir -p /work && tar xf - -C /work &&
    make -C /work/test/s1/$cc OOFS=/work/oofs OUT=/work/out OPT='$opt' > /work/out.log 2>&1
    echo \"make exit \$?\" >> /work/out.log
    mkdir -p /work/out && cp /work/out.log /work/out/make.log && tar cf - -C /work/out ." < "$tmp/in.tar" | tar xf - -C "$out"
tail -1 "$out/make.log"
[ -f "$out/s1.bin" ]
