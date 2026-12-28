# The image this repository's gate runs in on the fleet's Actions runner (the workflow is
# .gitea/workflows/gate.yaml; the runbook is README.md, beside this file). It began as the sdlc skill's
# `forge.py gate init` starter; what follows the starter's list is oodos's, found by running the gate's command
# (`sh tools/check.sh`, every step) in the image on a job's kind of clone, as root.
#
# WHAT OODOS'S GATE NEEDS, and which step needs it:
#   make, gcc, libc6-dev             oocc at its pin, built from source (tools/toolchain/oocc.sh): the kernel, the
#                                    programs, the quick step oo2; and fsck.cpm (below)
#   cc65                             OODOS 1.x's programs (ca65, ld65, ar65 from PATH): the steps build, sys, oo1-tests
#   g++, cmake                       the emulator's test API (tools/toolchain/ooe.sh: ooe-6502 at its pin) and the
#                                    tests built against it (test/oo2, test/); oofs's host tools
#   cpmtools, mtools                 the suite cpm, with no Docker (OODOS_CPMTOOLS, below): what
#                                    tools/toolchain/cpmtools.Dockerfile's image holds at a desk
#   patch, and cpmtools's source     fsck.cpm with oodos/test/cpmtools-fsck-stamps.patch: the package's source as
#   in /usr/local/src/cpmtools       Debian has it, unpacked and not built. tools/toolchain/build.sh applies the
#                                    repository's patch and builds it in the job, so the patch stays one file, in
#                                    the repository, and this image is not built again when it changes
# LANG=C.UTF-8 (the base's libc has it; no package): the tools' messages and the books are read as UTF-8, as at a
# desk and in the fleet's gate tool.
# git's system-wide safe.directory: a job's clone is root's and the job is root, but a clone made by another user
# must still be readable.
#
# WHAT A GATE IMAGE MUST CONTAIN, whatever else a project adds (the starter's list):
#   git and CA certificates          the checkout
#   python3                          the mark on the commit (standard library only)
#   sh, coreutils, and util-linux's  the gate step: `flock -w` is the wait in the host's lock's own queue.
#   flock, which has -w              Debian's base image has them. With a flock that has no -w (busybox's) the
#                                    job still runs but waits by tries, which queued gate.sh runs can starve.
# Then add what the gate's command needs (a compiler, an assembler, a test runner, a browser's libraries), in
# the one RUN below, and say here what and why. THIS FILE IS WHERE A PROJECT'S TOOLS GO: nothing is added to the
# fleet's gate tool, its image or a build host for one project's needs. No credential goes into this image or
# its container, and no Docker: the gate job is given no socket.
#
# THE IMAGE'S TAG IS THIS FILE'S SHA-256, all 64 hex digits, and the workflow builds it from this file alone, on
# docker's input, with no build context. So any change here, a comment too, makes a new tag and one build; and
# this file has one FROM, and no COPY, ADD or mount (the gate's test holds that). If it ever must, the tag has to
# cover what comes in.
#
# How far it is pinned:
# - the base, by digest, through the build argument BASE. Its default is the public reference (Debian 13, trixie,
#   the slim variant; the digest is the multi-platform index), so this file builds anywhere as it is and names
#   no registry. The workflow's build gives `--build-arg BASE=<the registry>/ci/<the text after ARG BASE=>`: the
#   registry's own copy of the same manifest, so the digest is the same and docker checks it. It reads that text
#   with sed, so: ONE `ARG BASE=` line, at the start of a line, with no quotes, and one `FROM ${BASE}`. There is
#   no fall-back to Docker Hub: a base that is not in the registry's `ci` fails the build. To move to a new
#   digest, have it copied there first (the runbook says how), then change the line;
# - every Debian package, by the archive's state at one moment: apt reads only snapshot.debian.org at SNAPSHOT, so
#   the same file installs the same versions for as long as that service keeps the moment. No version is written
#   out package by package; the moment fixes them all, the dependencies included;
# - not pinned: the snapshot service being there. Without it a build fails; it never falls back.
# To move to newer packages, change SNAPSHOT (and the base's digest to one from about the same day).

ARG BASE=debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979
FROM ${BASE}

ARG SNAPSHOT=20261226T000000Z
ARG DEBIAN_FRONTEND=noninteractive
# The base has no CA certificates yet, so the archive is read over plain HTTP: apt checks every index against
# Debian's signing keys, which are in the base. A snapshot's indexes are past their Valid-Until by design.
RUN rm -f /etc/apt/sources.list.d/* /etc/apt/sources.list \
    && printf '%s\n' \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie main" \
        "deb-src http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie-updates main" \
        "deb http://snapshot.debian.org/archive/debian-security/$SNAPSHOT trixie-security main" \
        > /etc/apt/sources.list \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends \
        git ca-certificates python3 \
        make gcc g++ libc6-dev cmake cc65 cpmtools mtools patch dpkg-dev \
    && mkdir /tmp/src && cd /tmp/src && apt-get source -qq cpmtools \
    && mv cpmtools-*/ /usr/local/src/cpmtools && cd / && rm -rf /tmp/src \
    && apt-get purge -y dpkg-dev && apt-get autoremove -y \
    && rm -rf /var/lib/apt/lists/* \
    && git config --system --add safe.directory '*'

# tools/toolchain/build.sh runs cpmtools here, on the machine itself, when this is set; without it, in a container,
# which a gate job cannot start (no Docker in a job). CPMTOOLS_SRC is the source it builds fsck.cpm from.
ENV OODOS_CPMTOOLS=here
ENV CPMTOOLS_SRC=/usr/local/src/cpmtools
# the tools' messages and the books read as UTF-8, as at a desk (above)
ENV LANG=C.UTF-8
