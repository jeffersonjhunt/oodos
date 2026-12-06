#!/bin/sh
# GW-BASIC 3.22's oracle (hw/future/gwbasic2.md, T4; stage GW1b): the corpus run on real GW-BASIC 3.22 under DOSBox,
# each program's output compared with its expected text. The project's own. Run by hand (make oracle322): the disk
# image is the owner's alone, so it isn't part of any gate.
#
#   GW322_IMAGE=<the owner's MS-DOS 3.30 / GW-BASIC 3.22 disk image> sh run322.sh OUTDIR [NAME...]
#
# GW322_IMAGE: the image's path, never written here; with it unset the run is skipped (exit 0). GW322_SHA256, if
# set, is the sha256 the image must have. The image's sha256 is taken before and after the run and must not change.
#
# The image goes into a throwaway container (--network none, removed at the end) by docker cp, never a bind mount;
# inside, GWBASIC.EXE is read from a copy of it by mtools and run under DOSBox's own DOS. Each program, its lines
# ended by CR LF and its name in capitals, runs as GWBASIC NAME.BAS with its output redirected to NAME.SCR on the
# container's disk, stopped at the Ok prompt that follows the program or its error (gwrun.sh, in the image); only
# the NAME.SCR files come out, into OUTDIR/scr. Nothing of the image comes out but those outputs and
# the version line. compare.py then compares them (OUTDIR/report.txt).
#
# The corpus: ../programs/*.bas and ../oracle/math.bas (expected: NAME.differ where there is one, else NAME.out),
# and ooap/*.bas (ooap's vectors as programs, ooapcases.py). NAME... picks some of them.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
PY="python3 -I"
TAG=gw322-oracle:local
TIMEOUT=${GW322_TIMEOUT:-128}
if [ -z "${GW322_IMAGE:-}" ]; then
    echo "oracle322: skipped: GW322_IMAGE isn't set (the path of the owner's MS-DOS 3.30 / GW-BASIC 3.22 disk image)"
    exit 0
fi
[ $# -ge 1 ] || { echo "usage: GW322_IMAGE=... sh run322.sh OUTDIR [NAME...]" >&2; exit 2; }
out=$1
shift
[ -f "$GW322_IMAGE" ] || { echo "oracle322: GW322_IMAGE isn't a file" >&2; exit 1; }
before=$(sha256sum <"$GW322_IMAGE" | cut -d' ' -f1)
echo "oracle322: the image's sha256 before: $before"
if [ -n "${GW322_SHA256:-}" ] && [ "$before" != "$GW322_SHA256" ]; then
    echo "oracle322: the image's sha256 isn't GW322_SHA256 ($GW322_SHA256)" >&2
    exit 1
fi

DIRS="$HERE/../programs $HERE/../oracle $HERE/ooap"
mkdir -p "$out"
stage=$(mktemp -d "$out/stage.XXXXXX")
mkdir "$stage/c"
mkdir -p "$out/scr"
rm -f "$out"/scr/*.SCR
names=""
for d in $DIRS; do
    for f in "$d"/*.bas; do
        n=$(basename "$f" .bas)
        if [ $# -gt 0 ]; then
            case " $* " in *" $n "*) ;; *) continue ;; esac
        fi
        up=$(echo "$n" | tr '[:lower:]' '[:upper:]')
        [ ${#up} -le 8 ] || { echo "oracle322: $n: not a DOS name" >&2; exit 1; }
        [ ! -e "$stage/c/$up.BAS" ] || { echo "oracle322: $n twice in the corpus" >&2; exit 1; }
        sed 's/\r$//; s/$/\r/' "$f" >"$stage/c/$up.BAS"
        names="$names $up"
    done
done
cp "$HERE/dosbox.conf" "$stage/dosbox.conf"

docker build -q -t "$TAG" "$HERE" >/dev/null
name=gw322-oracle-$$
docker create --rm --network none --name "$name" "$TAG" sleep 7200 >/dev/null
cleanup() {
    docker rm -f "$name" >/dev/null 2>&1 || true
    rm -f "$stage"/c/* "$stage/dosbox.conf"
    rmdir "$stage/c" "$stage"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
docker start "$name" >/dev/null
docker cp "$GW322_IMAGE" "$name:/img/dos.img"
docker cp "$stage/c/." "$name:/work/c"
docker cp "$stage/dosbox.conf" "$name:/work/dosbox.conf"
docker exec "$name" sh -c 'chmod a-w /img/dos.img && mcopy -n -i /img/dos.img ::GWBASIC.EXE /work/c/GWBASIC.EXE'
version=$(docker exec "$name" sh -c "grep -a -o -m1 'GW-BASIC [0-9][.][0-9]*' /work/c/GWBASIC.EXE | head -1")
echo "oracle322: $version, DOSBox $(docker exec "$name" sh -c "dpkg-query -W -f '\${Version}' dosbox")"
echo "$version" >"$out/version.txt"

: >"$out/runs.txt"
for n in $names; do
    t0=$(date +%s)
    rc=$(docker exec "$name" sh /usr/local/bin/gwrun.sh "$n" "$TIMEOUT")
    t=$(( $(date +%s) - t0 ))
    if docker cp "$name:/work/c/$n.SCR" "$out/scr/$n.SCR" 2>/dev/null; then got=yes; else got=no; fi
    echo "$n end=$(echo $rc | tr " " "=")s total=${t}s output=$got" | tee -a "$out/runs.txt"
done
docker rm -f "$name" >/dev/null

after=$(sha256sum <"$GW322_IMAGE" | cut -d' ' -f1)
echo "oracle322: the image's sha256 after:  $after"
[ "$after" = "$before" ] || { echo "oracle322: the image changed" >&2; exit 1; }
echo "$before $after" >"$out/sha256.txt"
$PY "$HERE/compare.py" --scr "$out/scr" --runs "$out/runs.txt" --report "$out/report.txt" $DIRS
