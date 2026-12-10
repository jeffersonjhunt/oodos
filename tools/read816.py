#!/usr/bin/env python3
"""read816.py: an OODOS 2.x program, a .816 file (the OODOS 2.x Programmer's Guide's chapter 6,
docs/oodos2-programmers-guide/06-the-816-format.md), read and checked as OODOS's loader checks it (oodos2/fs/ld.c),
and listed. oocc's ld65 writes every .816 (its o816 output format; test/oo2/progs/prog1.cfg and prog816.cfg for
programs in ca65, tools/toolchain/oocc.sh prog816 for C); this reads one, to say on a host why the loader refuses
it (the loader says only E_BADPROG), and gives test/oo2/progs/mkapps.py the loader's checks for its bad files.

    read816.py PROG.816...

Run with python3 -I. Exit 0, or 1 with the reason on stderr.
"""

import struct
import sys

MAGIC = b"O816"
VERSION = 1
HDR_SIZE = 32
SEG_SIZE = 16
REL_SIZE = 4
CPU_65816 = 1
KINDS = {"code": 1, "rodata": 2, "data": 3, "bss": 4}
KIND_NAMES = {v: k for k, v in KINDS.items()}
SF_ONEBANK = 0x01
ALIGN_PAGE, ALIGN_BANK = 8, 16
R_HIGH, R_BANK, R_LONG = 1, 2, 3
R_NAMES = {R_HIGH: "high", R_BANK: "bank", R_LONG: "long"}
R_WIDTH = {R_HIGH: 1, R_BANK: 1, R_LONG: 3}
SEGS_MAX = 16
STACK_DEF, STACK_MAX, DP_MAX = 4096, 16384, 256
BANK = 0x10000


class Bad(Exception):
    """What makes a program unfit for the format, said in words."""


def read816(data):
    """A .816 file read and checked as OODOS's loader checks it (oodos2/fs/ld.c). Returns (header dict, segments
    [dict], relocs [(seg, offset, kind, target)]); raises Bad with the reason."""
    if len(data) < HDR_SIZE or data[:4] != MAGIC:
        raise Bad("not a .816 file (no O816)")
    (_, hlen, ver, flags, cpu, n, eseg, dbr, eoff, stack, dp, nrel, roff) = struct.unpack_from("<4sHHHBBBBHHHII", data)
    if hlen < HDR_SIZE:
        raise Bad(f"the header's length {hlen} is under {HDR_SIZE}")
    if ver == 0 or ver > VERSION:
        raise Bad(f"format version {ver}: this tool reads 1 to {VERSION}")
    if flags or cpu != CPU_65816:
        raise Bad(f"flags {flags:#x}, CPU {cpu}: version 1 has no flags and one CPU, 1 (the 65C816)")
    if data[28:32] != bytes(4):
        raise Bad("the header's reserved bytes, +28 to +31, aren't 0")
    if not 1 <= n <= SEGS_MAX or eseg >= n or dbr >= n:
        raise Bad(f"{n} segments (1-{SEGS_MAX}), entry segment {eseg}, data bank segment {dbr}")
    if stack > STACK_MAX or dp > DP_MAX:
        raise Bad(f"stack {stack} (at most {STACK_MAX}), direct page {dp} (at most {DP_MAX})")
    if hlen + SEG_SIZE * n > len(data) or (nrel and roff + REL_SIZE * nrel > len(data)):
        raise Bad("the segment table or the relocations run past the file's end")
    segs = []
    for i in range(n):
        kind, sflags, align, res, msize, fsize, foff = struct.unpack_from("<BBBBIII", data, hlen + SEG_SIZE * i)
        if kind not in KIND_NAMES or sflags != SF_ONEBANK or align not in (ALIGN_PAGE, ALIGN_BANK) or res:
            raise Bad(f"segment {i}: kind {kind}, flags {sflags:#x}, align {align}")
        if not 1 <= msize <= BANK:
            raise Bad(f"segment {i}: {msize} bytes: a segment is 1 to 65,536 bytes, within one bank")
        if fsize > msize or (kind == KINDS["bss"] and fsize) or (fsize and foff + fsize > len(data)):
            raise Bad(f"segment {i}: {fsize} file bytes at {foff} for {msize} in memory")
        segs.append({"kind": KIND_NAMES[kind], "align": align, "msize": msize, "fsize": fsize, "foff": foff})
    if segs[eseg]["kind"] != "code" or eoff >= segs[eseg]["fsize"]:
        raise Bad(f"the entry, segment {eseg} offset {eoff:#06x}, isn't in a code segment's bytes")
    relocs = []
    for j in range(nrel):
        o, s, kt = struct.unpack_from("<HBB", data, roff + REL_SIZE * j)
        k, t = kt >> 6, kt & 0x3F
        if s >= n or t >= n or k == 0 or o + R_WIDTH[k] > segs[s]["fsize"]:
            raise Bad(f"relocation {j}: segment {s}, offset {o:#06x}, kind {k}, target {t}: out of range")
        relocs.append((s, o, k, t))
    hdr = {"version": ver, "entry": (eseg, eoff), "dbr": dbr, "stack": stack, "dp": dp}
    return hdr, segs, relocs


def dump(path):
    with open(path, "rb") as f:
        data = f.read()
    hdr, segs, relocs = read816(data)
    print(f"{path}: .816 version {hdr['version']}, {len(segs)} segments, {len(relocs)} relocations")
    print(f"  entry segment {hdr['entry'][0]} + {hdr['entry'][1]:#06x}; data bank segment {hdr['dbr']}; "
          f"stack {hdr['stack'] or STACK_DEF}; direct page {hdr['dp'] or DP_MAX}")
    for i, s in enumerate(segs):
        counts = {}
        for r in relocs:
            if r[0] == i:
                counts[R_NAMES[r[2]]] = counts.get(R_NAMES[r[2]], 0) + 1
        print(f"  {i}: {s['kind']:<6} {s['msize']:6} bytes ({s['fsize']} in the file), "
              f"{'a bank' if s['align'] == ALIGN_BANK else 'a page'}; relocations "
              + (", ".join(f"{v} {k}" for k, v in sorted(counts.items())) or "none"))


def main():
    if len(sys.argv) < 2:
        print("usage: read816.py PROG.816...", file=sys.stderr)
        return 2
    try:
        for path in sys.argv[1:]:
            dump(path)
    except (Bad, OSError) as e:
        print(f"read816: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
