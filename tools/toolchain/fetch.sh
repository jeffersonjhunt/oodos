#!/bin/sh
# fetch.sh: download Calypsi's files from their official site and check each against its sha256,
# for the build image (calypsi.Dockerfile). Stage S1's trial (hw/future/s1-toolchain.md).
#
#   fetch.sh calypsi DIR    Calypsi's 65816 Debian package
#
# Nothing fetched here is committed to oodos: the image holds it. A sum that doesn't match stops the build. The
# sums were taken on 2026-12-04, when each file was downloaded and read; a new release is a new line here, never an
# edited sum.
set -eu

if [ $# -ne 2 ]; then
    echo "usage: fetch.sh calypsi DIR" >&2
    exit 2
fi
what=$1
dir=$2
mkdir -p "$dir"

get() {
    # get URL FILE SHA256
    curl -fsSL --retry 3 -o "$dir/$2" "$1"
    echo "$3  $dir/$2" | sha256sum -c -
}

case $what in
calypsi)
    # Calypsi 5.18 for the 65816 (2026-07-17), Håkan Thörngren's, from its release page linked by
    # https://www.calypsi.cc/: https://github.com/hth313/Calypsi-tool-chains/releases/tag/5.18
    get https://github.com/hth313/Calypsi-tool-chains/releases/download/5.18/calypsi-65816-5.18.deb \
        calypsi-65816-5.18.deb 5ce2ac1b99e7cdf9a9edd6de10ec7685507706d71b7edd5756ab40486acb8462
    ;;
*)
    echo "fetch.sh: no toolchain $what" >&2
    exit 2
    ;;
esac
