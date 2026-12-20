#!/usr/bin/env python3
"""termstamp.py: the build's stamp, written into BOOT.BIN and TERM.BIN (OODOS 2.11, oodos issue 90).

    python3 -I tools/termstamp.py BOOT.BIN BOOT.lbl TERM.BIN

TERM.BIN is linked with the kernel (oodos2/kernel/kernel.cfg), so it reaches the kernel's names at their addresses in
that build alone. Its header's +6 and the kernel's descriptor for it (fs.s's tm_stamp, BLD_VER) get the same 16-bit
stamp, the low half of BOOT.BIN's CRC-32 as ld65 wrote it (both slots still 0), never 0; the kernel's loader refuses
a TERM.BIN whose stamp isn't its own, as another build's. BOOT.BIN's bytes are at their addresses less $010000 (the
ROM loads it at $010000), so the slot's place in the file is tm_stamp's address, from the link's labels, less that;
(2.14, oodos issue 171) tm_stamp is FARRO's, linked in bank 2 and carried in BOOT.BIN at FARRO's image (kernel.cfg's
KFAR), so its address is taken back to the image's first (its offset from __FARRO_RUN__, from __FARRO_LOAD__).
"""
import sys
import zlib

LOAD = 0x010000                         # where the ROM loads BOOT.BIN
TERM_VER = 6                            # TERM.BIN's header: +6, the stamp


def main(argv):
    if len(argv) != 4:
        sys.exit("usage: termstamp.py BOOT.BIN BOOT.lbl TERM.BIN")
    boot_path, lbl_path, term_path = argv[1:]
    labels = {}
    with open(lbl_path) as f:
        for line in f:
            parts = line.split()
            if len(parts) == 3 and parts[0] == "al":
                labels[parts[2].lstrip(".")] = int(parts[1], 16)
    if "tm_stamp" not in labels:
        sys.exit(f"termstamp.py: no tm_stamp in {lbl_path}")
    at = labels["tm_stamp"]
    run, load, size = (labels.get("__FARRO_" + k + "__") for k in ("RUN", "LOAD", "SIZE"))
    if None not in (run, load, size) and run <= at < run + size:
        at += load - run                # FARRO's: where its image is in BOOT.BIN
    at -= LOAD
    boot = bytearray(open(boot_path, "rb").read())
    term = bytearray(open(term_path, "rb").read())
    if not 0 <= at <= len(boot) - 2 or len(term) < TERM_VER + 2 or term[0:4] != b"TERM":
        sys.exit("termstamp.py: BOOT.BIN or TERM.BIN isn't as the link makes them")
    if boot[at:at + 2] != b"\0\0" or term[TERM_VER:TERM_VER + 2] != b"\0\0":
        sys.exit("termstamp.py: stamped already (link them again first)")
    stamp = zlib.crc32(bytes(boot)) & 0xFFFF or 1
    for buf, off in ((boot, at), (term, TERM_VER)):
        buf[off:off + 2] = stamp.to_bytes(2, "little")
    open(boot_path, "wb").write(boot)
    open(term_path, "wb").write(term)


if __name__ == "__main__":
    main(sys.argv)
