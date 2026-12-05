#!/usr/bin/env python3
"""mk816.py: OODOS 2.x's program format, .816, made from any linker's output (stage S7; hw/future/s7-loader.md;
the format is the OODOS 2.x Programmer's Guide's chapter 6, docs/oodos2-programmers-guide/06-the-816-format.md).

The relocations come from the linker itself, linked several times: once with every segment at its reference base,
then, for each segment, once with it a page higher and once a bank higher. A byte that moves with a segment's page
is the high byte of an address in it; one that moves with its bank, its bank byte; the two together, with the low
byte below them, a 24-bit address. Anything else that moves is refused. So the tool needs nothing of the linker but
that it link at the bases it is given and write each segment's bytes to a file: ld65 (ca65's, the kernel's and
oocc's) and vlink (vbcc's) both do, and so would any other. Cross-bank data and pointers in initialised data are
bytes like any other here (vlink's o65 output refuses the second: hw/future/s1-toolchain.md).

    mk816.py -o PROG.816 --seg NAME=KIND[,bss=N|SYMBOL][,align=bank] ... --link 'COMMAND' --file 'PATTERN'
             [--syms 'PATTERN'] [--entry SYMBOL|SEG[+N]] [--dbr SEG] [--stack N] [--dp N] [--keep DIR] [-v]
    mk816.py --dump PROG.816

--seg, once a segment, in the file's order: KIND is code, rodata, data or bss; bss= the bytes zeroed after the
segment's file bytes (a number, or a symbol of the reference link's); align=bank starts it on a bank (else a page).
--link is a shell command run once a link: {dir} is the link's own directory, {NAME} a segment's base (decimal).
--file is each segment's bytes after a link ({dir}, {seg}); a missing file is a segment with no file bytes.
--syms is the link's symbol file, ld65's -Ln ("al 020010 .start") or vlink's -symfile ("0x00020010:_start").
--entry: where the program starts, a symbol or SEG+offset (default the first code segment's start); --dbr: the
segment whose bank is the data bank at the start (default the first data, else bss, rodata, code segment);
--stack: its stack in bytes (0 the default, 4096); --dp: its direct page's bytes (0 for 256).
--dump: a .816 file checked as the loader checks it, and listed.

Run with python3 -I. Exit 0, or 1 with the reason on stderr.
"""

import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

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


def ref_base(i):
    """Segment i's base in the reference link: a bank of its own, two apart, so that it may move a bank up."""
    return (0x10 + 2 * i) << 16


# ---- the relocations, from the links ----------------------------------------------------------------------------

def find_relocs(segs, ref, moved):
    """The relocations, and the segments' bytes as the file holds them.

    segs: [(name, ...)], their order; ref: {name: bytes} the reference link's images; moved: {(name, 'page'|'bank'):
    {seg: bytes}}, each the link with that segment a page (or a bank) above its reference base. Returns (relocs,
    images): relocs [(seg index, offset, kind, target index)], images {name: bytearray} with each relocated field
    less its target's reference base, so that the loader adds the base it loads the target at."""
    names = [s[0] for s in segs]
    index = {n: i for i, n in enumerate(names)}
    for (t, how), imgs in moved.items():
        for n in names:
            if len(imgs[n]) != len(ref[n]):
                raise Bad(f"segment {n} is {len(imgs[n])} bytes when {t} moves a {how}, {len(ref[n])} at the "
                          f"reference bases: the linker changed the code with the address")
    owner = {}                                              # (seg, offset) -> the target whose move changed it
    for t in names:
        for n in names:
            r = ref[n]
            p = moved[(t, "page")][n]
            b = moved[(t, "bank")][n]
            for i in range(len(r)):
                if p[i] != r[i] or b[i] != r[i]:
                    if (n, i) in owner:
                        raise Bad(f"segment {n}, offset {i:#06x}: the byte moves with both {owner[(n, i)]} and {t}")
                    owner[(n, i)] = t
    relocs = []
    out = {n: bytearray(ref[n]) for n in names}
    for t in names:
        for n in names:
            r = ref[n]
            p = moved[(t, "page")][n]
            b = moved[(t, "bank")][n]
            hp = {i: (p[i] - r[i]) & 0xFF for i in range(len(r)) if p[i] != r[i]}
            bp = {i: (b[i] - r[i]) & 0xFF for i in range(len(r)) if b[i] != r[i]}
            done = set()
            for i in sorted(hp):
                if i in done:
                    continue
                if hp[i] != 1:
                    raise Bad(f"segment {n}, offset {i:#06x}: moves by {hp[i]} with {t}'s page, not as an "
                              f"address's high byte does")
                if i >= 1 and i + 1 < len(r) and i + 1 in bp and i - 1 not in hp and i - 1 not in bp:
                    v0 = int.from_bytes(r[i - 1:i + 2], "little")
                    vp = int.from_bytes(p[i - 1:i + 2], "little")
                    vb = int.from_bytes(b[i - 1:i + 2], "little")
                    if (vp - v0) & 0xFFFFFF == 0x100 and (vb - v0) & 0xFFFFFF == BANK and i not in bp:
                        relocs.append((index[n], i - 1, R_LONG, index[t]))
                        v = (v0 - ref_base(index[t])) & 0xFFFFFF
                        out[n][i - 1:i + 2] = v.to_bytes(3, "little")
                        done.update((i, i + 1))
                        continue
                if i in bp:
                    raise Bad(f"segment {n}, offset {i:#06x}: moves with both {t}'s page and its bank")
                relocs.append((index[n], i, R_HIGH, index[t]))
                done.add(i)                                 # (the reference bases' pages are 0: no change)
            for i in sorted(bp):
                if i in done:
                    continue
                if bp[i] != 1:
                    raise Bad(f"segment {n}, offset {i:#06x}: moves by {bp[i]} with {t}'s bank, not as a bank "
                              f"byte does")
                relocs.append((index[n], i, R_BANK, index[t]))
                out[n][i] = (r[i] - (ref_base(index[t]) >> 16)) & 0xFF
                done.add(i)
    relocs.sort()
    return relocs, out


# ---- the file ----------------------------------------------------------------------------------------------------

def write816(segs, images, relocs, entry, dbr, stack, dp):
    """The .816 file's bytes. segs: [(name, kind, align, memsize)]; images {name: bytes}; entry (seg, offset)."""
    n = len(segs)
    off = HDR_SIZE + SEG_SIZE * n
    table = b""
    body = b""
    for name, kind, align, msize in segs:
        data = bytes(images[name])
        table += struct.pack("<BBBBIII", KINDS[kind], SF_ONEBANK, align, 0, msize, len(data), off if data else 0)
        body += data
        off += len(data)
    rel = b"".join(struct.pack("<HBB", o, s, k << 6 | t) for s, o, k, t in relocs)
    hdr = struct.pack("<4sHHHBBBBHHHII4x", MAGIC, HDR_SIZE, VERSION, 0, CPU_65816, n, entry[0], dbr, entry[1],
                      stack, dp, len(relocs), off if relocs else 0)
    return hdr + table + body + rel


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


# ---- the links ---------------------------------------------------------------------------------------------------

def parse_syms(path):
    """A symbol file, ld65's -Ln or vlink's -symfile: {name: address}."""
    syms = {}
    with open(path, encoding="latin-1") as f:
        for line in f:
            m = re.match(r"al\s+([0-9A-Fa-f]+)\s+\.(\S+)", line) or re.match(r"(0x[0-9A-Fa-f]+):(\S+)", line)
            if m:
                syms[m.group(2)] = int(m.group(1), 16)
    return syms


def link(args, segs, bases, where):
    """One link at the bases given, in its own directory: {name: bytes}, {symbol: address}."""
    os.makedirs(where, exist_ok=True)
    values = {name: str(base) for name, base in bases.items()}
    cmd = args.link.format(dir=where, **values)
    run = subprocess.run(cmd, shell=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if run.returncode:
        raise Bad(f"the link failed ({run.returncode}): {cmd}\n{run.stdout}")
    imgs = {}
    for name, *_ in segs:
        path = args.file.format(dir=where, seg=name)
        imgs[name] = b""
        if os.path.exists(path):
            with open(path, "rb") as f:
                imgs[name] = f.read()
    syms = parse_syms(args.syms.format(dir=where)) if args.syms else {}
    return imgs, syms


def value(text, syms, what):
    """A number, a symbol of the reference link's, or one less another (vlink lists no absolute symbols, so a BSS's
    size is its end less its start)."""
    if "-" in text:
        a, b = text.split("-", 1)
        return value(a, syms, what) - value(b, syms, what)
    if re.fullmatch(r"(0x[0-9A-Fa-f]+|\d+)", text):
        return int(text, 0)
    if text not in syms:
        raise Bad(f"{what}: no symbol {text} in the reference link's symbols")
    return syms[text]


def build(args):
    segs = []
    for spec in args.seg:
        m = re.fullmatch(r"([A-Za-z_]\w*)=(\w+)((?:,[\w=+-]+)*)", spec)
        if not m or m.group(2) not in KINDS or m.group(1) in ("dir", "seg"):
            raise Bad(f"--seg {spec}: NAME=KIND[,bss=N|SYMBOL][,align=bank], KIND one of {', '.join(KINDS)}")
        opts = dict(o.split("=", 1) if "=" in o else (o, "") for o in m.group(3).split(",") if o)
        if set(opts) - {"bss", "align"} or opts.get("align", "bank") not in ("bank", "page"):
            raise Bad(f"--seg {spec}: unknown options")
        segs.append((m.group(1), m.group(2), opts))
    if not 1 <= len(segs) <= SEGS_MAX or len({s[0] for s in segs}) != len(segs):
        raise Bad(f"1 to {SEGS_MAX} segments, each named once")
    work = args.keep or tempfile.mkdtemp(prefix="mk816.")
    try:
        names = [s[0] for s in segs]
        ref = {n: ref_base(i) for i, n in enumerate(names)}
        ref_imgs, syms = link(args, segs, ref, os.path.join(work, "ref"))
        moved = {}
        for t in names:
            for how, delta in (("page", 0x100), ("bank", BANK)):
                bases = dict(ref, **{t: ref[t] + delta})
                moved[(t, how)], _ = link(args, segs, bases, os.path.join(work, f"{t}.{how}"))
    finally:
        if not args.keep:
            shutil.rmtree(work, ignore_errors=True)
    table = []
    for i, (name, kind, opts) in enumerate(segs):
        size = len(ref_imgs[name])
        if kind == "bss" and size:
            raise Bad(f"segment {name}: a bss segment with {size} bytes in the file")
        size += value(opts["bss"], syms, f"segment {name}'s bss") if "bss" in opts else 0
        if not 0 <= size <= BANK:
            raise Bad(f"segment {name}: {size} bytes: a segment is 1 to 65,536 bytes, within one bank")
        table.append((name, kind, ALIGN_BANK if opts.get("align") == "bank" else ALIGN_PAGE, size))
    relocs, images = find_relocs(segs, ref_imgs, moved)
    # A segment with nothing in it (no code given to a second code segment, no constants) is left out: nothing can
    # point into it, and the loader gives memory to none.
    keep = [i for i, t in enumerate(table) if t[3]]
    for s_, o, k, t in relocs:
        if t not in keep:
            raise Bad(f"segment {names[s_]}, offset {o:#06x}: an address in {names[t]}, which is empty")
    new = {old: n for n, old in enumerate(keep)}
    relocs = [(new[s_], o, k, new[t]) for s_, o, k, t in relocs]
    ref = {table[i][0]: ref[table[i][0]] for i in keep}
    table = [table[i] for i in keep]
    names = [t[0] for t in table]
    if not table:
        raise Bad("every segment is empty")
    # where it starts
    if args.entry is None:
        code = [i for i, s in enumerate(table) if s[1] == "code"]
        if not code:
            raise Bad("no code segment")
        entry = (code[0], 0)
    elif re.fullmatch(r"[A-Za-z_]\w*(\+(0x[0-9A-Fa-f]+|\d+))?", args.entry) and args.entry.split("+")[0] in names:
        seg, _, off = args.entry.partition("+")
        entry = (names.index(seg), int(off, 0) if off else 0)
    else:
        a = value(args.entry, syms, "--entry")
        hits = [i for i, s in enumerate(table) if ref[s[0]] <= a < ref[s[0]] + s[3]]
        if not hits:
            raise Bad(f"--entry {args.entry}: {a:#08x} is in no segment")
        entry = (hits[0], a - ref[table[hits[0]][0]])
    if args.dbr is None:
        dbr = next((i for k in ("data", "bss", "rodata", "code") for i, s in enumerate(table) if s[1] == k), 0)
    elif args.dbr in names:
        dbr = names.index(args.dbr)
    else:
        raise Bad(f"--dbr {args.dbr}: no such segment")
    data = write816(table, images, relocs, entry, dbr, args.stack, args.dp)
    read816(data)                                           # what the loader will check, checked here first
    with open(args.output, "wb") as f:
        f.write(data)
    if args.verbose:
        dump(args.output)


def main():
    ap = argparse.ArgumentParser(description="OODOS 2.x's .816 program format, from any linker's output")
    ap.add_argument("-o", "--output")
    ap.add_argument("--seg", action="append", default=[])
    ap.add_argument("--link")
    ap.add_argument("--file")
    ap.add_argument("--syms")
    ap.add_argument("--entry")
    ap.add_argument("--dbr")
    ap.add_argument("--stack", type=lambda s: int(s, 0), default=0)
    ap.add_argument("--dp", type=lambda s: int(s, 0), default=0)
    ap.add_argument("--keep")
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("--dump")
    args = ap.parse_args()
    try:
        if args.dump:
            dump(args.dump)
            return 0
        if not (args.output and args.seg and args.link and args.file):
            ap.error("-o, --seg, --link and --file are needed (or --dump)")
        if not 0 <= args.stack <= STACK_MAX or not 0 <= args.dp <= DP_MAX:
            raise Bad(f"--stack at most {STACK_MAX}, --dp at most {DP_MAX}")
        build(args)
    except (Bad, OSError) as e:
        print(f"mk816: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
