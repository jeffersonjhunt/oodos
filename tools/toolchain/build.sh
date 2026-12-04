#!/bin/sh
# build.sh: stage S1's toolchain trial (hw/future/s1-toolchain.md): the compilers' images, and the trial built in them.
#
#   build.sh images                          build oodos-s1-vbcc:dev (native) and oodos-s1-calypsi:dev (linux/amd64)
#   build.sh vbcc|calypsi OOFS OUT [OPT]     build test/s1 with liboofs from OOFS (a tree holding lib/ and include/,
#                                            e.g. `git archive` of oofs main) into OUT: s1.bin, the map, warnings.txt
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

if [ $# -lt 3 ] || { [ "$1" != vbcc ] && [ "$1" != calypsi ]; }; then
    echo "usage: build.sh images | build.sh vbcc|calypsi OOFS OUT [OPT]" >&2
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
