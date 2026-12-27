#!/usr/bin/env python3
"""An OO-2 SD card image with files in its FAT root: OODOS 2.x's test card (hw/future/s2-boot.md, S2).

    python3 -I tools/mkcard.py OUT NAME=PATH [NAME=PATH ...]
    python3 -I tools/mkcard.py build/card.img BOOT.BIN=oodos2/kernel/build/BOOT.BIN

The OO-2's ROM boots BOOT.BIN from the root of the SD card's FAT volume (oo-2's hw/bios.md, "The OS boot"), and
the card itself reads FAT (its LIST and MOUNT). This writes what a PC would: FAT16 over the whole card (no partition
table, a "superfloppy"), 512-byte sectors, 4 KB clusters, two FATs, a 512-entry root with the volume's label first,
then each file, in one run of clusters, under its 8.3 name. Nothing else: no folders, no long names. The image is
the same bytes for the same files (the time stamps are fixed), so a test's card doesn't change from build to build.

(OODOS 2.15, oodos issue 254) A card is at least 128 MB of clusters, 32,768 of 4 KB (it was 4,200, about 16 MB, which
a test that adds a volume to the card soon filled: the owner, 2026-12-26, "just make them 128mb"); a card whose files
need more grows past it, to FAT16's last, 65,524 clusters. Its total sectors are over 65,535, so they go in the
boot sector's 32-bit field (+32), the 16-bit one (+19) 0. The reserved sectors are as many (1 to 8) as start the data
area on a 4 KB boundary, so each cluster is one 4 KB page of the card's flash. The empty clusters are zeros: the file is written sparse
where the system allows (its zero runs skipped, not written), and a card's .img.gz stays small.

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
ALIGN = 8                    # (oodos issue 254) the data area starts on a 4 KB boundary, as SD formatters align it
MIN_CLUSTERS = 32768         # (oodos issue 254) 128 MB of 4 KB clusters
MAX_CLUSTERS = 65524         # FAT16's last: 4,085 to 65,524 clusters (fewer is FAT12, more FAT32)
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
    """files: [(name, bytes)] -> the card image's bytes (a bytearray)."""
    clusters_of = [(len(data) + CLUSTER - 1) // CLUSTER for _, data in files]
    clusters = max(sum(clusters_of) + 16, MIN_CLUSTERS)
    if clusters > MAX_CLUSTERS:
        raise ValueError(f"the files need {clusters} clusters, more than FAT16's {MAX_CLUSTERS}")
    fat_sectors = ((clusters + 2) * 2 + SECTOR - 1) // SECTOR
    # The reserved sectors: the boot sector, and as many more (up to 7) as put the data area's first sector on a
    # multiple of ALIGN, so a 4 KB cluster is one 4 KB page of the card's flash (6 for a 128 MB card: data at 296).
    reserved = 1 + (-(1 + FATS * fat_sectors + ROOT_ENTRIES * 32 // SECTOR)) % ALIGN
    root = reserved + FATS * fat_sectors
    data = root + ROOT_ENTRIES * 32 // SECTOR
    total = data + clusters * SPC
    card = bytearray(total * SECTOR)

    # The boot sector: a jump, the OEM name, the BIOS parameter block, the extended one, the signature.
    bpb = struct.pack("<3s8sHBHBHHBHHHII", b"\xEB\x3C\x90", b"OODOS2  ", SECTOR, SPC, reserved, FATS,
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
        at = (reserved + k * fat_sectors) * SECTOR
        card[at:at + len(fat_bytes)] = fat_bytes
    at = root * SECTOR
    for e in entries:
        card[at:at + 32] = e
        at += 32
    return card                  # (the bytearray itself: a copy would hold the card twice)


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
    try:
        card = make_card(files)
    except ValueError as e:
        sys.stderr.write(f"mkcard: {e}\n")
        return 2
    write_sparse(out, card)
    return 0


def write_sparse(path, card):
    """The card to path: its runs of zero clusters skipped (a hole where the system makes one), its length set at the
    end. The same bytes read back as written whole."""
    zero = bytes(CLUSTER)
    with open(path, "wb") as f:
        at = 0
        while at < len(card):
            piece = card[at:at + CLUSTER]
            if piece == zero[:len(piece)]:
                f.seek(len(piece), os.SEEK_CUR)
            else:
                f.write(piece)
            at += len(piece)
        f.truncate(len(card))


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
