# The vbcc build image for stage S1's trial (hw/future/s1-toolchain.md): vbcc's 65816 compiler and its vc driver
# built from Volker Barthelmann's source for this machine's own CPU (arm64 here), with vasm and vlink from the
# 65816 release, which ships them as Linux x86-64 binaries only (their source isn't offered for download: see the
# record). On an arm64 Docker host those two run through the host's x86-64 emulation (Docker Desktop's binfmt
# handler); they are statically linked, so the image needs no x86-64 libraries.
#
# Built by tools/toolchain/build.sh. The network is used only here, by fetch.sh, which checks every file's sha256;
# the containers run from this image have none. Nothing in it is committed to oodos.
#
# The base is pinned by its index digest (Debian 12, bookworm-slim), as oofs's image is.

FROM debian:bookworm-slim@sha256:e67eeead736ff7bbe258ef088bff683635c561b1fcfefad0806c1df4ab49ce0e

ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential ca-certificates curl unzip python3 \
    && rm -rf /var/lib/apt/lists/*

COPY fetch.sh /usr/local/bin/fetch.sh
RUN sh /usr/local/bin/fetch.sh vbcc /opt/dl

# vbcc65816 and vc from the source. dtgen asks for the host's types for each of the target's: Enter takes the
# type it found itself, which is right for a cross-compiler on any 64-bit host.
RUN mkdir -p /opt/src && tar -xzf /opt/dl/vbcc.tar.gz -C /opt/src \
    && cd /opt/src/vbcc && mkdir -p bin objects/65816 \
    && yes '' | make TARGET=65816 bin/vbcc65816 bin/vc >/opt/src/build.log 2>&1 \
    || (tail -40 /opt/src/build.log; exit 1)

# The release's tree: its config, targets (the C library's archives and headers) and the x86-64 vasm and vlink;
# then the compiler and driver built above in place of the release's own.
RUN cd /opt && unzip -q /opt/dl/vbcc65816_r2.zip 'vbcc65816/vbcc65816_linux/*' 'vbcc65816/libsrc/*' \
    && mv /opt/vbcc65816/vbcc65816_linux/vbcc /opt/vbcc \
    && mv /opt/vbcc/bin/vbcc65816 /opt/vbcc/bin/vbcc65816-r2 \
    && cp /opt/src/vbcc/bin/vbcc65816 /opt/src/vbcc/bin/vc /opt/vbcc/bin/ \
    && rm -f /opt/vbcc/bin/vobjdump

ENV VBCC=/opt/vbcc
ENV PATH=/opt/vbcc/bin:$PATH
WORKDIR /work
