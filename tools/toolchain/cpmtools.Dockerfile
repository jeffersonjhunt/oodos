# The cpmtools image for stage S9's tests (hw/future/s9-cpm.md): Debian's cpmtools package (mkfs.cpm, cpmcp, cpmls,
# cpmrm, cpmchattr, fsck.cpm) and mtools, with fsck.cpm rebuilt from Debian's own cpmtools source with
# oodos/test/cpmtools-fsck-stamps.patch (cpmtools 2.23's fsck.cpm reads an SFCB's first slot crosswise:
# oodos/test/fsck_fixed.sh says how), as 1.x's tests have it. The package's other tools are as Debian ships them.
#
# Built by tools/toolchain/build.sh cpmtools-image, from a context of this file and the patch alone. The network is
# used only here, by apt; the containers run from this image have none (--network none), and get their files by tar
# on stdin, as build.sh's other images do. Nothing in it is committed to oodos.
#
# The base is pinned by its index digest (Debian 12, bookworm-slim), as the Calypsi image is.

FROM debian:bookworm-slim@sha256:e67eeead736ff7bbe258ef088bff683635c561b1fcfefad0806c1df4ab49ce0e

ARG DEBIAN_FRONTEND=noninteractive
COPY cpmtools-fsck-stamps.patch /tmp/fsck.patch
RUN sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/debian.sources \
    && apt-get update \
    && apt-get install -y --no-install-recommends cpmtools mtools python3 dpkg-dev build-essential patch \
    && mkdir -p /tmp/src && cd /tmp/src && apt-get source -qq cpmtools \
    && cd cpmtools-* && patch -s -p1 < /tmp/fsck.patch && ./configure >/dev/null \
    && make fsck.cpm >/dev/null && install -m 755 fsck.cpm /usr/local/bin/fsck.cpm \
    && cd / && rm -rf /tmp/src /tmp/fsck.patch \
    && apt-get purge -y dpkg-dev build-essential patch && apt-get autoremove -y \
    && rm -rf /var/lib/apt/lists/* \
    && mkdir -p /usr/local/share && ln -s /etc/cpmtools/diskdefs /usr/local/share/diskdefs \
    && [ "$(command -v fsck.cpm)" = /usr/local/bin/fsck.cpm ]

WORKDIR /work
