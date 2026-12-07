"""GW-BASIC's native-mode check for OODOS 2.x (hw/future/gwbasic2.md, section 1: "What native mode changes";
stage GW1). The 65816 build's guard, as ../tools/rules.py is 1.x's.

    python3 -I native.py --bank A=IMG,MAP,LBL,SHIFTED [--bank B=...] [--pending] [-v]

Each bank is its link (tools/gw816.py, 816a.cfg and 816b.cfg): IMG its code bank's image, MAP and LBL ld65's -m
and -Ln, SHIFTED the same link with its code bank a page higher. Each code segment (STARTUP, CODE, LOADER,
THUNKS, HARNESS) is disassembled as 65816 code with A, X and Y 8 bits, REP and SEP followed, and it fails on:

  - an absolute operand an instruction reads or writes data by (DBR's bank, the workspace's) that moves with the
    code bank between the two links: a table in code read by its address (gwbasic.inc's CS, TABY, LDYX, LDXY);
  - any other absolute data operand that isn't in the workspace's RAM, either bank's DATA, LOWRAM, RAM, BRAM,
    BSS or X1RAM: zero page by an absolute address (D's page, in bank 0, isn't DBR's), the OO-1's I/O, a fixed
    address of OODOS 1.x's;
  - a long operand (f:, JSL, JML) outside both banks' images and bank A's far RAM (FARRAM, 816a.cfg: GW2's OEM
    layer's, data only), but JSL to OS_CALL ($00F800);
  - JSR or JMP to an address outside its own bank's code;
  - JMP (abs) or JMP [abs]: native mode reads the vector from bank 0 (gwbasic.inc's JMPI);
  - TXS but in gwbasic.inc's TXSS (REP #$10, TAX, TXS), TCS, or XCE: the stack's page and the mode are the
    start-up's;
  - an opcode the build never makes (BRK, COP, WDM, STP, WAI): data in code.

JMP (abs,X) and JSR (abs,X) read the program bank, where their tables are: not reported. A JSR to SYNCHR is
followed by its byte, as rules.py's --inline. BIT abs isn't held to the workspace's RAM ($2C is 1.x's skip over
the next two bytes, whatever they are), but is to the code's not moving.

--pending: what GW1 leaves to GW2-GW5's OEM layer is counted and listed (-v), not failed: an absolute operand in
X1RAM (816a.cfg: 1.x's OEM RAM that the 2.x layer drops) or bank B's BSS (OOLIB's state: the bank named B), and
one in the OO-1's I/O page ($C000-$C7FF). Exit 0 if no
problem, else 1, each problem a line.
"""
import argparse
import re
import sys

# Mode per opcode, the 65816's. imp acc imm(m) imm(x) imm8 dp dpx dpy ind(dp) idx(dp,x) idy(dp),y idl[dp]
# ily[dp],y sr sry abs abx aby al alx ind(abs) aix(abs,x) ial[abs] rel rell blk
ROWS = """
brk idx imm8 sr  dp  dp  dp  idl imp imm acc imp abs abs abs al
rel idy ind  sry dp  dpx dpx ily imp aby acc imp abs abx abx alx
jsr idx jsl  sr  dp  dp  dp  idl imp imm acc imp abs abs abs al
rel idy ind  sry dpx dpx dpx ily imp aby acc imp abx abx abx alx
imp idx wdm  sr  blk dp  dp  idl imp imm acc imp jmp abs abs al
rel idy ind  sry blk dpx dpx ily imp aby imp imp jml abx abx alx
imp idx per  sr  dp  dp  dp  idl imp imm acc imp jind abs abs al
rel idy ind  sry dpx dpx dpx ily imp aby imp imp aix abx abx alx
rel idx rell sr  dp  dp  dp  idl imp imm imp imp abs abs abs al
rel idy ind  sry dpx dpx dpy ily imp aby imp imp abs abx abx alx
immx idx immx sr dp  dp  dp  idl imp imm imp imp abs abs abs al
rel idy ind  sry dpx dpx dpy ily imp aby imp imp abx abx aby alx
immx idx imm8 sr dp  dp  dp  idl imp imm imp imp abs abs abs al
rel idy ind  sry pei dpx dpx ily imp aby imp imp ial abx abx alx
immx idx imm8 sr dp  dp  dp  idl imp imm imp imp abs abs abs al
rel idy ind  sry pea dpx dpx ily imp aby imp imp jsrx abx abx alx
"""
MODES = [m for row in ROWS.split("\n") if row for m in row.split()]
assert len(MODES) == 256
FIXED = {"imp": 1, "acc": 1, "brk": 2, "imm8": 2, "wdm": 2, "dp": 2, "dpx": 2, "dpy": 2, "ind": 2, "idx": 2,
         "idy": 2, "idl": 2, "ily": 2, "sr": 2, "sry": 2, "pei": 2, "rel": 2, "abs": 3, "abx": 3, "aby": 3,
         "jsr": 3, "jmp": 3, "jind": 3, "aix": 3, "jsrx": 3, "ial": 3, "rell": 3, "per": 3, "pea": 3, "blk": 3, "al": 4,
         "alx": 4, "jsl": 4, "jml": 4}
DATA_ABS = ("abs", "abx", "aby")
DATA_LONG = ("al", "alx")
NOT_DATA = {0x20, 0x4C, 0xF4}  # JSR, JMP abs, PEA (abs's mode table entries that aren't data)
NEVER = {0x00: "BRK", 0x02: "COP", 0x42: "WDM", 0xDB: "STP", 0xCB: "WAI"}
CODE_SEGS = ("HARNESS", "STARTUP", "CODE", "LOADER", "THUNKS")
TABLE_SEGS = ("HARNESS", "STARTUP", "CODE", "LOADER", "THUNKS", "RODATA", "HOMTAB", "LOADDAT")
RAM_SEGS = ("DATA", "LOWRAM", "RAM", "BRAM", "BSS", "X1RAM")
OS_CALL = 0x00F800
IO = (0xC000, 0xC7FF)


def segments(mapfile):
    """name -> (start, end): the map's segment list (the run addresses), each with bytes."""
    segs = {}
    for l in open(mapfile):
        m = re.match(r"(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})", l)
        if m and int(m.group(4), 16):
            segs[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    return segs


def labels(lblfile):
    out = {}
    for l in open(lblfile):
        m = re.match(r"al ([0-9A-F]+) \.(\w+)", l)
        if m:
            out.setdefault(m.group(2), int(m.group(1), 16))
    return out


def near(lbl, addr):
    best = None
    for n, v in lbl.items():
        if v <= addr and (best is None or v > best[1]):
            best = (n, v)
    return "%s+%d" % (best[0], addr - best[1]) if best and addr != best[1] else (best[0] if best else "?")


class Bank:
    def __init__(self, name, spec):
        img, mp, lbl, shifted = spec.split(",")
        self.name = name
        self.data, self.shifted = open(img, "rb").read(), open(shifted, "rb").read()
        self.segs, self.lbl = segments(mp), labels(lbl)
        code = [s for n, s in self.segs.items() if n in TABLE_SEGS]
        self.base = min(s for s, _ in code)
        self.base &= 0xFFFF00


def inside(segs, names, addr, mask=0xFFFFFF):
    return any(s & mask <= addr <= e & mask for n, (s, e) in segs.items() if n in names)


def check(bank, banks, pending, verbose, out):
    problems, pend, count = [], [], 0
    synchr = bank.lbl.get("SYNCHR")
    ram = lambda a: any(inside(b.segs, RAM_SEGS, a) for b in banks)
    x1 = lambda a: any(inside(b.segs, ("X1RAM",) + (("BSS",) if b.name == "B" else ()), a) for b in banks)
    table = lambda a: any(b.base <= a < b.base + len(b.data) for b in banks)  # (DATA's copy too: the start-ups')
    far = lambda a: any(inside(b.segs, ("FARRAM",), a) for b in banks)
    for name in CODE_SEGS:
        if name not in bank.segs:
            continue
        start, end = bank.segs[name]
        pc, m16, x16 = start, False, False
        last = []
        while pc <= end:
            off = pc - bank.base
            op = bank.data[off]
            mode = MODES[op]
            n = FIXED.get(mode) or (3 if (mode == "imm" and m16) or (mode == "immx" and x16) else 2)
            raw = bank.data[off + 1:off + n]
            opd = int.from_bytes(raw, "little") if n > 1 else None
            sopd = int.from_bytes(bank.shifted[off + 1:off + n], "little") if n > 1 else None
            where = "%s $%06X %s" % (name, pc, near(bank.lbl, pc))
            why = None
            if op in NEVER:
                why = "%s: data in code?" % NEVER[op]
            elif op in (0x6C, 0xDC):
                why = "JMP %s: native mode reads the vector from bank 0 (JMPI)" % ("(abs)" if op == 0x6C else "[abs]")
            elif op == 0x9A and last[-3:] != [0xC2, 0x10, 0xAA]:
                why = "TXS outside TXSS: S's page is the start-up's"
            elif op in (0x1B, 0xFB):
                why = "%s: the stack and the mode are the start-up's" % ("TCS" if op == 0x1B else "XCE")
            elif mode in DATA_ABS and op not in NOT_DATA:
                if opd != sopd:
                    why = "absolute operand $%04X into code (%s): a table read through DBR (CS)" % (
                        opd, near(bank.lbl, (bank.base & 0xFF0000) | opd))
                elif x1(opd):
                    pend.append("%s: X1RAM $%04X (1.x's OEM RAM, which GW2-GW5 drop)" % (where, opd))
                elif not ram(opd) and op != 0x2C:  # (BIT abs: 1.x's skip, $2C over the next 2 bytes, as well)
                    if opd < 0x100:
                        why = "absolute operand $%04X: zero page by an absolute address (D's page isn't DBR's)" % opd
                    elif IO[0] <= opd <= IO[1]:
                        pend.append("%s: the OO-1's I/O $%04X" % (where, opd))
                    else:
                        why = "absolute operand $%04X outside the workspace's RAM" % opd
            elif mode in DATA_LONG or mode in ("jsl", "jml"):
                if mode == "jsl" and opd == OS_CALL:
                    pass
                elif mode in DATA_LONG and far(opd):
                    pass
                elif not table(opd):
                    why = "long operand $%06X outside both banks' images" % opd
                elif mode in ("jsl", "jml") and not any(inside(b.segs, CODE_SEGS, opd) for b in banks):
                    why = "%s $%06X: not code" % (mode.upper(), opd)
            elif mode in ("jsr", "jmp"):
                tgt = (pc & 0xFF0000) | opd
                if not inside(bank.segs, CODE_SEGS, tgt):
                    why = "%s $%04X: outside this bank's code" % (mode.upper(), opd)
            if why:
                problems.append("%s %s: %s" % (bank.name, where, why))
            count += 1
            if op == 0xC2 and raw:
                m16 |= bool(raw[0] & 0x20)
                x16 |= bool(raw[0] & 0x10)
            elif op == 0xE2 and raw:
                m16 &= not (raw[0] & 0x20)
                x16 &= not (raw[0] & 0x10)
            elif op == 0x28:  # PLP: the macros' (JMPI) give back the 8-bit widths they found
                m16 = x16 = False
            last = (last + [op] + list(raw))[-4:]
            pc += n
            if op == 0x20 and synchr is not None and ((pc - n) & 0xFF0000) | opd == synchr:
                pc += 1
        if pc != end + 1:
            problems.append("%s %s: the disassembly ran past the segment's end" % (bank.name, name))
    for p in problems:
        out.append(p)
    if pending and verbose:
        out.extend("pending: " + p for p in pend)
    if not pending:
        out.extend(pend)
        problems += pend
        pend = []
    return count, len(problems), len(pend)


def main():
    ap = argparse.ArgumentParser(description="Check GW-BASIC's 65816 build for 6502-isms native mode breaks.")
    ap.add_argument("--bank", action="append", required=True, help="NAME=IMG,MAP,LBL,SHIFTED")
    ap.add_argument("--pending", action="store_true", help="count GW2-GW5's OEM sites, don't fail them")
    ap.add_argument("-v", action="store_true")
    a = ap.parse_args()
    banks = [Bank(*s.split("=", 1)) for s in a.bank]
    bad = 0
    for b in banks:
        out = []
        count, nbad, npend = check(b, banks, a.pending, a.v, out)
        for l in out:
            print(l)
        print("native.py: bank %s, %d instructions, %d problems%s" % (
            b.name, count, nbad, ", %d OEM sites pending (GW2-GW5)" % npend if a.pending else ""))
        bad += nbad
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
