# The Calypsi build image for stage S1's trial (hw/future/s1-toolchain.md): Calypsi's 65816 tools from their Debian
# package. Calypsi is built for x86-64 Linux only, so this image is linux/amd64 and runs under the Docker host's
# emulation on an arm64 machine (build.sh passes --platform linux/amd64).
#
# Calypsi is closed source, free for personal hobby use under its own licence, which installing it accepts; read it
# (the record says where) before using this image. In particular, that licence forbids publishing comparisons of
# Calypsi with other compilers: measurements made with this image are for the owner's own use and stay out of the
# repository.
#
# Built by tools/toolchain/build.sh. The network is used only here, by fetch.sh, which checks the package's sha256;
# the containers run from this image have none. Nothing in it is committed to oodos.

FROM debian:bookworm-slim@sha256:e67eeead736ff7bbe258ef088bff683635c561b1fcfefad0806c1df4ab49ce0e

ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl make python3 \
    && rm -rf /var/lib/apt/lists/*

COPY fetch.sh /usr/local/bin/fetch.sh
RUN sh /usr/local/bin/fetch.sh calypsi /opt/dl \
    && apt-get update && apt-get install -y --no-install-recommends /opt/dl/calypsi-65816-5.18.deb \
    && rm -rf /var/lib/apt/lists/*

ENV CALYPSI=/usr/local/lib/calypsi-65816-5.18
ENV PATH=/usr/local/lib/calypsi-65816-5.18/bin:$PATH
WORKDIR /work
