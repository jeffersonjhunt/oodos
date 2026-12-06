"""GW-BASIC's two code banks for OODOS 2.x (hw/future/gwbasic2.md, section 1: "The code banks"; stage GW1).

    python3 -I gw816.py tb --bbase ADDR --a OBJ... --b OBJ... -o DIR
    python3 -I gw816.py ta --map A0.map --lbl A0.lbl --a OBJ... --b OBJ... -o DIR
    python3 -I gw816.py asym --map A.map --lbl A.lbl --a OBJ... --b OBJ... -o DIR
    python3 -I gw816.py wsend --map A.map
    python3 -I gw816.py size --map A.map --map B.map [--min N] [--warn N] [--free FILE] [--top N]
    python3 -I gw816.py join --a A.bin --b B.bin -o FILE

Bank A (the resident core, P1-P4, P8) is one link and bank B (P5-P7) another, as 1.x's blocks were links of
their own. A far call across (gwbasic.inc's FJSR under CPU816) is a JSL to the target's thunk in the other bank,
JSR NAME then RTL, so no routine has two return conventions; a 1.x block's plain JSR or JMP to the resident core
(bank B's to bank A) lands on a stub of the same name in bank B, JSL TA_NAME then RTS. This makes them from the
objects' imports (od65) and bank A's link:

  tb    DIR/tbsym.s: TB_NAME = its thunk's address, for bank A's link, for each TB_NAME bank A's objects import;
        DIR/thunkb.s: bank B's thunk table, at its base (segment THUNKS): slot 0 bank B's start-up (BINIT,
        816/binit.s), then TB_NAME: JSR NAME, RTL, in that order (4 bytes each).
  ta    DIR/thunka.s: TA_NAME: JSR NAME, RTL (segment THUNKS) for each name bank B imports that bank A's first
        link (A0.map, no thunks) has in a code segment, and each TA_NAME bank B imports.
  asym  DIR/asym.s, for bank B's link: each name bank B imports and doesn't define, from bank A's link: a code
        label a stub (JSL TA_NAME, RTS), anything else its value (RAM in the workspace, a table in bank A, an
        equate); and each TA_NAME's address.
  wsend the first workspace byte past a link's RAM (DATA, LOWRAM, RAM, BRAM, BSS), in hex: bank B's RAM's start.
  size  the size gate (the plan's section 2, L1; the owner's answer 2): the two code banks against 64 KB each, the
        workspace's RAM, and the bytes free for BASIC: MEMSIZ, the TPA's top (--top, 816a.cfg's TPATOP: $FFFF, the
        bank's last byte) less 2 (VAL's zero at the top less 1),
        less TXTTAB (the RAM's end plus 1, after the zero before the program), less 2, as 1.x's gwsize.py counts
        them (FRE(0) with no program). Fails under --min (60,000); warns under --warn, if given (none by default: a warning that always fires is noise, the owner 2026-12-06); --free writes the
        figure. X1RAM (816a.cfg: 1.x's RAM the 2.x OEM layer drops) and bank B's BSS (OOLIB's state) are in the
        workspace until GW2-GW5 drop them: the figure as linked is said, and the gate's is the one without them,
        the program GW2-GW5 make (the plan's section 2).
  join  T1's image (test/run816.cpp): bank A's link padded to 64 KB, then bank B's.

od65 (cc65's) reads the objects. Exits 1 with the reason if a name bank B imports is nowhere.
"""
import argparse
import os
import re
import subprocess
import sys

EXEC_SEGS = ("STARTUP", "CODE", "LOADER", "THUNKS")
RAM_SEGS = ("DATA", "LOWRAM", "RAM", "BRAM", "BSS", "X1RAM")
BANK_SEGS = ("HARNESS", "STARTUP", "HOMTAB", "CODE", "THUNKS", "LOADER", "LOADDAT", "FARFIX", "RODATA")


def imports_exports(objs, zp=None):
    """The objects' imports and exports (names); zp, if given, gets the exports of zero page size."""
    imp, exp = set(), set()
    for o in objs:
        out = subprocess.run(["od65", "--dump-imports", "--dump-exports", o], capture_output=True, text=True,
                             check=True).stdout
        section, size = None, None
        for line in out.splitlines():
            if line.strip().startswith("Imports:"):
                section = imp
            elif line.strip().startswith("Exports:"):
                section = exp
            m = re.match(r"\s+Address size:.*\((\w+)\)", line)
            if m:
                size = m.group(1)
            m = re.match(r'\s+Name:\s+"([^"]+)"', line)
            if m and section is not None:
                section.add(m.group(1))
                if section is exp and zp is not None and size == "zeropage":
                    zp.add(m.group(1))
    return imp, exp


def a_exports(objs, lblfile, want):
    """Bank A's exports, name -> (value, "Z" or ""): the names from its objects (od65), the values from the
    link's labels (-Ln: the map lists only the exports something in the link imports). A name bank B wants
    (want) that the labels give two values (a module's own label of the same name) is an error, not a guess."""
    zp = set()
    _, names = imports_exports(objs, zp)
    vals = {}
    for l in open(lblfile):
        m = re.match(r"al ([0-9A-F]+) \.(\w+)", l)
        if m and m.group(2) in names:
            vals.setdefault(m.group(2), set()).add(int(m.group(1), 16))
    two = sorted(n for n, v in vals.items() if len(v) > 1 and n in want)
    if two:
        sys.exit("gw816.py: bank A's labels give these two values: " + ", ".join(two))
    return {n: (min(v), "Z" if n in zp else "") for n, v in vals.items() if len(v) == 1 or n not in want}


def segments(mapfile):
    segs = {}
    for l in open(mapfile):
        m = re.match(r"(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})", l)
        if m and int(m.group(4), 16):
            segs[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    return segs


def ws_end(segs):
    return max(e for n, (s, e) in segs.items() if n in RAM_SEGS and e < 0x10000) + 1


def in_code(segs, value):
    return any(s <= value <= e for n, (s, e) in segs.items() if n in EXEC_SEGS)


def put(path, lines):
    text = "\n".join(lines) + "\n"
    if not os.path.exists(path) or open(path).read() != text:
        open(path, "w").write(text)


HEAD = "; Made by tools/gw816.py: don't edit (gwbasic.inc, CPU816)."


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("what", choices=("tb", "ta", "asym", "wsend", "size", "join"))
    ap.add_argument("--bbase", type=lambda s: int(s, 0))
    ap.add_argument("--map", action="append")
    ap.add_argument("--min", type=int, default=60000)
    ap.add_argument("--warn", type=int, default=0)
    ap.add_argument("--free")
    ap.add_argument("--top", type=lambda s: int(s, 0), default=0xFFFF, help="the TPA's top (816a.cfg's TPATOP)")
    ap.add_argument("--lbl")
    ap.add_argument("--a", nargs="*", default=[])
    ap.add_argument("--b", nargs="*", default=[])
    ap.add_argument("-o")
    a = ap.parse_args()
    if a.what == "wsend":
        print("$%04X" % ws_end(segments(a.map[0])))
        return 0
    if a.what == "size":
        return size(a)
    if a.what == "join":
        abin, bbin = open(a.a[0], "rb").read(), open(a.b[0], "rb").read()
        if len(abin) > 0x10000 or len(bbin) > 0x10000:
            sys.exit("gw816.py: a bank's image is past 64 KB")
        open(a.o, "wb").write(abin + bytes(0x10000 - len(abin)) + bbin)
        return 0
    a.map = a.map[0] if a.map else None
    if a.what == "tb":
        aimp, _ = imports_exports(a.a)
        names = sorted(n[3:] for n in aimp if n.startswith("TB_") and n != "TB__INIT")
        sym = [HEAD, '.setcpu "65816"', "TB__INIT = $%06X" % a.bbase, ".export TB__INIT"]
        thk = [HEAD, '.setcpu "65816"', ".import BINIT", ".import __THUNKS_RUN__", '.segment "THUNKS"',
               "TB__INIT:       JSR     BINIT", "                RTL",
               '.assert TB__INIT = __THUNKS_RUN__, lderror, "bank B\'s thunk table isn\'t at its base"']
        for k, n in enumerate(names, 1):
            sym += ["TB_%s = $%06X" % (n, a.bbase + 4 * k), ".export TB_%s" % n]
            thk += [".import %s" % n, ".export TB_%s" % n, "TB_%s:  JSR     %s" % (n, n), "                RTL",
                    '.assert TB_%s = __THUNKS_RUN__ + %d, lderror, "bank B\'s thunk table isn\'t at its base"' % (n, 4 * k)]
        put(os.path.join(a.o, "tbsym.s"), sym)
        put(os.path.join(a.o, "thunkb.s"), thk)
        return 0
    bimp, bexp = imports_exports(a.b)
    wanted = sorted(n for n in bimp - bexp if not n.startswith("__"))  # (__NAME__: bank B's own link's)
    segs, exp = segments(a.map), a_exports(a.a, a.lbl, set(wanted) | {n[3:] for n in wanted if n.startswith("TA_")})
    if a.what == "ta":
        names = sorted({n[3:] for n in wanted if n.startswith("TA_")} |
                       {n for n in wanted if not n.startswith("TA_") and n in exp and in_code(segs, exp[n][0])})
        out = [HEAD, '.setcpu "65816"', '.segment "THUNKS"']
        for n in names:
            out += [".import %s" % n, ".export TA_%s" % n, "TA_%s:  JSR     %s" % (n, n), "                RTL"]
        put(os.path.join(a.o, "thunka.s"), out)
        return 0
    out, bad = [HEAD, '.setcpu "65816"', ".code"], []
    for n in wanted:
        if n.startswith("TA_"):
            if n not in exp:
                bad.append(n)
                continue
            out += ["%s = $%06X" % (n, exp[n][0]), ".export %s" % n]
        elif n not in exp:
            bad.append(n)
        elif in_code(segs, exp[n][0]):
            if "TA_" + n not in exp:
                bad.append("TA_" + n)
                continue
            out += [".export %s" % n, "%s:  JSL     $%06X          ; TA_%s" % (n, exp["TA_" + n][0], n),
                    "                RTS"]
        elif "Z" in exp[n][1]:
            out += [".exportzp %s" % n, "%s = $%02X" % (n, exp[n][0])]
        else:
            out += [".export %s" % n, "%s = $%06X" % (n, exp[n][0])]
    if bad:
        sys.exit("gw816.py: bank B imports what bank A's link hasn't: " + ", ".join(bad))
    put(os.path.join(a.o, "asym.s"), out)
    return 0


def size(a):
    (amap, bmap), bad = a.map, 0
    sa, sb = segments(amap), segments(bmap)
    for name, segs in (("A", sa), ("B", sb)):
        code = sum(e - s + 1 for n, (s, e) in segs.items() if n in BANK_SEGS)
        data = sum(e - s + 1 for n, (s, e) in segs.items() if n in ("DATA", "LOWRAM", "RAM", "BRAM"))
        print("GW-BASIC (OODOS 2.x): code bank %s, %d bytes of code and tables (the RAM's first copy %d more), %d "
              "free of 65,280" % (name, code, data, 0xFF00 - code - data))
        if code + data > 0xFF00:
            bad = 1
    ram = {n: sum(e - s + 1 for segs in (sa, sb) for k, (s, e) in segs.items() if k == n and e < 0x10000)
           for n in RAM_SEGS}
    end = ws_end(sb)
    x1 = sum(e - s + 1 for k, (s, e) in sa.items() if k == "X1RAM") + \
        sum(e - s + 1 for k, (s, e) in sb.items() if k == "BSS")
    now = (a.top - 2) - (end + 1) - 2
    free = now + x1
    print("  the workspace's RAM, $0100-$%04X: %d bytes (bank A's and B's: %s)"
          % (end - 1, end - 0x100, ", ".join("%s %d" % (n, v) for n, v in ram.items() if v)))
    print("  BASIC's workspace from $%04X: %d bytes free for BASIC as linked; %d without X1RAM and bank B's BSS "
          "(1.x's OEM RAM, %d bytes, which GW2-GW5 drop), the gate's figure (the gate %d)"
          % (end, now, free, x1, a.min))
    if free < a.min:
        print("gw816.py: %d bytes free, %d under the gate's %d" % (free, a.min - free, a.min))
        bad = 1
    elif free < a.warn:
        print("gw816.py: warning: %d bytes free, under %d" % (free, a.warn))
    if a.free:
        open(a.free, "w").write("%d\n" % free)
    return bad


if __name__ == "__main__":
    sys.exit(main())
