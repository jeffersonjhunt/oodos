#!/usr/bin/env python3
"""mkapps.py: S7's volume (hw/future/s7-loader.md, "The tests"): APPS.IMG, an OOFS volume made by mkfs.oofs at a
fixed time, with the .816 programs copied on by oofs's own command (oofs cp), and the bad ones the loader must
refuse, made here from a good one, each checked first to be refused by tools/read816.py (the loader's checks in
Python) for the reason it is meant to have.

    python3 -I mkapps.py MKFS OOFS READ816.PY OUT.IMG TWO.816 ASM.816 SCRATCH

On the volume:
    /BIN/TWO.816          the C program;  /BIN/ASM.816  the assembly one
    /BIN/TOOL             a bundle (a folder flagged bundle) whose COMMAND.816 is ASM.816
    /BIN/PLAIN            a folder, not a bundle
    /BAD/MAGIC.816        "O817"                      /BAD/VERSION.816  format version 2
    /BAD/BIGSEG.816       a segment of 65,537 bytes   /BAD/RELOC.816    a relocation past its segment's bytes
    /BAD/SHORT.816        cut off in its segment table
    /BAD/RESERVED.816     a header's reserved byte (+28) not 0 (S12f: the book's rule, which the loader now keeps)
"""

import os
import subprocess
import sys


def main():
    mkfs, oofs, reader, out, two, asm, scratch = sys.argv[1:8]
    sys.path.insert(0, os.path.dirname(os.path.abspath(reader)))
    import read816

    os.makedirs(scratch, exist_ok=True)
    good = open(asm, "rb").read()
    hdr, segs, relocs = read816.read816(good)
    assert relocs, "ASM.816 has relocations"
    hlen = int.from_bytes(good[4:6], "little")
    roff = int.from_bytes(good[24:28], "little")

    def bad(name, data, why):
        try:
            read816.read816(bytes(data))
        except read816.Bad as e:
            assert why in str(e), f"{name}: refused for {e}, not {why}"
        else:
            raise SystemExit(f"mkapps: {name} isn't refused")
        path = os.path.join(scratch, name)
        with open(path, "wb") as f:
            f.write(data)
        return path

    b = bytearray(good); b[3] = ord("7")
    files = {"MAGIC.816": bad("MAGIC.816", b, "no O816")}
    b = bytearray(good); b[6] = 2
    files["VERSION.816"] = bad("VERSION.816", b, "format version 2")
    b = bytearray(good); b[hlen + 4:hlen + 8] = (0x10001).to_bytes(4, "little")
    files["BIGSEG.816"] = bad("BIGSEG.816", b, "65,536")
    b = bytearray(good)
    seg = b[roff + 2]
    fsize = segs[seg]["fsize"]
    b[roff:roff + 2] = (fsize - 1).to_bytes(2, "little")      # its first relocation's field runs past the bytes
    b[roff + 3] = read816.R_LONG << 6 | (b[roff + 3] & 0x3F)
    files["RELOC.816"] = bad("RELOC.816", b, "out of range")
    files["SHORT.816"] = bad("SHORT.816", good[:hlen + 8], "")
    b = bytearray(good); b[28] = 1
    files["RESERVED.816"] = bad("RESERVED.816", b, "reserved")

    # More relocations than the loader reads at once (ld.c's LD_CHUNK, 8,192 of them): ASM.816 with one that adds to a
    # byte (R_HIGH) 33 x 256 times over, which adds up to nothing; and that with its last one broken.
    again = next(good[i:i + 4] for i in range(roff, roff + 4 * len(relocs), 4) if good[i + 3] >> 6 == read816.R_HIGH)
    b = bytearray(good)
    b[24:28] = len(b).to_bytes(4, "little")
    b += good[roff:roff + 4 * len(relocs)] + again * (33 * 256)
    b[20:24] = (len(relocs) + 33 * 256).to_bytes(4, "little")
    read816.read816(bytes(b))
    many = os.path.join(scratch, "MANY.816")
    with open(many, "wb") as f:
        f.write(b)
    b[-2] = len(segs)                                         # its segment: one past the last
    files["RELOC2.816"] = bad("RELOC2.816", b, "")

    if os.path.exists(out):
        os.remove(out)
    run = lambda *a: subprocess.run(a, check=True)
    run(mkfs, "-q", "-s", "512K", "-b", "1024", "-n", "2048", "-L", "Apps", "-T", "2026-12-04T12:00:00", out)
    run(oofs, out, "mkdir", "-p", "BIN/TOOL")
    run(oofs, out, "mkdir", "BIN/PLAIN")
    run(oofs, out, "cp", two, ":BIN/TWO.816")
    run(oofs, out, "cp", asm, ":BIN/ASM.816")
    run(oofs, out, "cp", many, ":BIN/PLAIN/MANY.816")
    run(oofs, out, "cp", asm, ":BIN/TOOL/COMMAND.816")
    run(oofs, out, "flags", "BIN/TOOL", "+bundle")
    run(oofs, out, "mkdir", "BAD")
    for name, path in files.items():
        run(oofs, out, "cp", path, ":BAD/" + name)
    for p in ("BIN/TWO.816", "BIN/ASM.816", "BIN/PLAIN/MANY.816", "BIN/TOOL/COMMAND.816"):
        run(oofs, out, "settype", p, "X816")


if __name__ == "__main__":
    main()
