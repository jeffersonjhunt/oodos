#!/bin/sh
# build.sh: what runs in Docker: cpmtools, for the CP/M tests. (OODOS's own C is built by oocc, without Docker:
# oocc.sh. Stage S1's toolchain trial, Calypsi's half with test/s1, is in git's history: the trial is over.)
#
#   build.sh cpmtools-image                  (stage S9, hw/future/s9-cpm.md) build oodos-cpmtools:dev, cpmtools and
#                                            mtools (cpmtools.Dockerfile; apt's network is used here only)
#   build.sh cpmtools OUT SCRIPT [FILE...]   SCRIPT (sh, or python3 for a .py) run in oodos-cpmtools:dev, built first if
#                                            it isn't there, in /work with SCRIPT and the FILEs in /work/in and a
#                                            diskdefs of cpmtools's own and oodos/diskdefs's; what it leaves in
#                                            /work/out comes back into OUT, its output in OUT/run.log
#
# Docker here may be Docker-out-of-Docker, so nothing is bind-mounted: the sources go into the container on stdin as
# a tar and the outputs come back the same way. The containers have no network and are removed when they end.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)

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

echo "usage: build.sh cpmtools-image | build.sh cpmtools OUT SCRIPT [FILE...]" >&2
exit 2
