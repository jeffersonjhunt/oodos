#!/usr/bin/env python3
"""An OO-2 SD card image with files in its FAT root: OODOS 2.x's test card (hw/future/s2-boot.md, S2).

    python3 -I tools/mkcard.py OUT NAME=PATH [NAME=PATH ...]
    python3 -I tools/mkcard.py build/card.img BOOT.BIN=oodos2/kernel/build/BOOT.BIN

The OO-2's ROM boots BOOT.BIN from the root of the SD card's FAT volume (oo-2's hw/bios.md, "The OS boot"), and
the card itself reads FAT (its LIST and MOUNT). This writes what a PC would: FAT16 over the whole card (no partition
table, a "superfloppy"), 512-byte sectors, 4 KB clusters, two FATs, a 512-entry root with the volume's label first,
then each file, in one run of clusters, under its 8.3 name. Nothing else: no folders, no long names. The image is
the same bytes for the same files (the time stamps are fixed), so a test's card doesn't change from build to build.

It is the successor, for OODOS 2.x, of the card ooe-6502's tests make in C++ (their sd_images.h, fat_card), which
isn't part of the test API; this one is oodos's own, written from FAT's published layout.
"""

import os
import struct
import sys

SECTOR = 512
SPC = 8                      # sectors a cluster: 4 KB
CLUSTER = SPC * SECTOR
ROOT_ENTRIES = 512
FATS = 2
RESERVED = 1                 # the boot sector
MIN_CLUSTERS = 4200          # FAT16 is 4,085 clusters or more; a margin over it
LABEL = b"OODOS      "
STAMP_DATE = ((2026 - 1980) << 9) | (12 << 5) | 4   # 2026-12-04, FAT's packed date
STAMP_TIME = 0


def name83(name):
    """"BOOT.BIN" as FAT's 11 bytes, "BOOT    BIN". Refuses what isn't a plain 8.3 name."""
    base, dot, ext = name.upper().partition(".")
    ok = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-~!#$%&'()@^`{}")
    if not base or len(base) > 8 or len(ext) > 3 or not set(base + ext) <= ok:
        raise ValueError(f"{name!r} isn't an 8.3 name")
    return base.ljust(8).encode() + ext.ljust(3).encode()


def make_card(files):
    """files: [(name, bytes)] -> the card image's bytes."""
    clusters_of = [(len(data) + CLUSTER - 1) // CLUSTER for _, data in files]
    clusters = max(sum(clusters_of) + 16, MIN_CLUSTERS)
    fat_sectors = ((clusters + 2) * 2 + SECTOR - 1) // SECTOR
    root = RESERVED + FATS * fat_sectors
    data = root + ROOT_ENTRIES * 32 // SECTOR
    total = data + clusters * SPC
    card = bytearray(total * SECTOR)

    # The boot sector: a jump, the OEM name, the BIOS parameter block, the extended one, the signature.
    bpb = struct.pack("<3s8sHBHBHHBHHHII", b"\xEB\x3C\x90", b"OODOS2  ", SECTOR, SPC, RESERVED, FATS,
                      ROOT_ENTRIES, total if total < 0x10000 else 0, 0xF8, fat_sectors, 32, 64, 0,
                      0 if total < 0x10000 else total)
    ext = struct.pack("<BBBI11s8s", 0x80, 0, 0x29, 0x0D052026, LABEL, b"FAT16   ")
    card[0:len(bpb)] = bpb
    card[len(bpb):len(bpb) + len(ext)] = ext
    card[510:512] = b"\x55\xAA"

    fat = [0xFFF8, 0xFFFF]
    entries = [entry(LABEL, 0x08, 0, 0)]
    for (name, blob), n in zip(files, clusters_of):
        first = len(fat) if n else 0
        for i in range(n):
            fat.append(len(fat) + 1 if i + 1 < n else 0xFFFF)
        if n:
            at = (data + (first - 2) * SPC) * SECTOR
            card[at:at + len(blob)] = blob
        entries.append(entry(name83(name), 0x20, first, len(blob)))
    fat_bytes = struct.pack(f"<{len(fat)}H", *fat)
    for k in range(FATS):
        at = (RESERVED + k * fat_sectors) * SECTOR
        card[at:at + len(fat_bytes)] = fat_bytes
    at = root * SECTOR
    for e in entries:
        card[at:at + 32] = e
        at += 32
    return bytes(card)


def entry(name11, attributes, cluster, size):
    """A 32-byte directory entry: the name, the attributes, 10 bytes this leaves 0 (the creation and access stamps,
    the cluster's high word, which FAT16 doesn't use), the time and date written, the first cluster, the size."""
    return name11 + bytes([attributes]) + bytes(10) + struct.pack("<HHHI", STAMP_TIME, STAMP_DATE, cluster, size)


def main(argv):
    if len(argv) < 2 or any("=" not in a for a in argv[1:]):
        sys.stderr.write(__doc__)
        return 2
    files = []
    for arg in argv[1:]:
        name, path = arg.split("=", 1)
        with open(path, "rb") as f:
            files.append((name, f.read()))
    names = [name83(n) for n, _ in files]
    if len(set(names)) != len(names):
        sys.stderr.write("mkcard: a name given twice\n")
        return 2
    out = argv[0]
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as f:
        f.write(make_card(files))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
