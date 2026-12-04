#!/bin/sh
# fetch.sh: download a 65C816 C toolchain's files from their official sites and check each against its sha256,
# for the build images (vbcc.Dockerfile, calypsi.Dockerfile). Stage S1's trial (hw/future/s1-toolchain.md).
#
#   fetch.sh vbcc DIR       vbcc's source and the 65816 release (its vasm and vlink binaries, its target files)
#   fetch.sh calypsi DIR    Calypsi's 65816 Debian package
#
# Nothing fetched here is committed to oodos: the images hold it. A sum that doesn't match stops the build. The
# sums were taken on 2026-12-04, when each file was downloaded and read; a new release is a new line here, never an
# edited sum.
set -eu

if [ $# -ne 2 ]; then
    echo "usage: fetch.sh vbcc|calypsi DIR" >&2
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
vbcc)
    # vbcc's source, the snapshot of 2026-01-10 ("vbcc V0.9i pre", the 65816 code generator V0.2), from Volker
    # Barthelmann's page http://www.compilers.de/vbcc.html ("Download compiler sources"); Last-Modified 2026-01-11.
    get http://www.ibaug.de/vbcc/vbcc.tar.gz vbcc.tar.gz \
        67e221062b50fb590613487ec2948a00db80552e061bbe348e6eaed5b33f0af8
    # vbcc for the 65816, Release 2 (2025-10-22), the same page: vasm 2.0d (vasm6502_oldstyle) and vlink 0.18a as
    # Linux x86-64 binaries, the target configurations, the C library's archives, and the manuals.
    get http://www.ibaug.de/vbcc/vbcc65816_r2.zip vbcc65816_r2.zip \
        e8950454d55327e50f6a5f98dc22ac020ee3d6084a17c92d37e088d3c63a922c
    ;;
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
