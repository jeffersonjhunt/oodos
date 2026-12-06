# GW-BASIC 3.22's oracle (hw/future/gwbasic2.md, T4; stage GW1b): DOSBox and mtools in a throwaway container. The
# project's own. Nothing of the owner's disk image is in this image: run322.sh copies the image into a container made
# from it (docker cp, never a bind mount), runs it with --network none, and removes the container.
FROM debian@sha256:d74df7598108a173a621eda4d58a2adbf850b2d9a9d81bc2cca1a6c21174a880
RUN apt-get update && apt-get install -y --no-install-recommends dosbox mtools coreutils && rm -rf /var/lib/apt/lists/*
ENV SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
RUN mkdir /work /img
COPY gwrun.sh /usr/local/bin/gwrun.sh
