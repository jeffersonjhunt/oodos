"""run6502's --ooap-operands mode (APD1, ooap's contract (d)): hand-checked cases.

The project's own. `make test-ooap` runs it (and `make test`):

    python3 -I test_ooap.py --runner RUN6502 --image flat.bin

Each case is a record of ooap's contract (c), written here, and its answer is worked out here from exact
arithmetic (fractions), not from mbf.py or ooap's model: 1+1, 1/3, CDBL and CSNG of a third, STR$ of the single
nearest the square root of 2, of -2.5 and of 1E+10, VAL of two texts, an overflow by FMUL with the product's sign, an
overflow by FADD (+max, GW-BASIC's DOINF), an underflow (GW-BASIC's silent 0), a divide by 0, FIX and INT of -2.5.
Then the header contract (d) asks for, and the mode's refusal of a file contract (d) doesn't cover.

STR$'s cases print digits with a clear margin: GW-BASIC's $FOUT isn't correctly rounded (the single nearest 1/3,
.33333334327, prints .3333334, as PC-BASIC's oracle has it too), so a case near a half would test that rule, not
exact arithmetic.
"""

import argparse
import math
import os
import struct
import subprocess
import sys
import tempfile
import zlib
from fractions import Fraction

FLD, FADD, FSUB, FMUL, FDIV, FINT, FTRUNC, FTOA, ATOF = 0x01, 0x08, 0x09, 0x0A, 0x0B, 0x10, 0x11, 0x30, 0x31
MBF32, MBF64 = 6, 7
MODE = 0x80  # MBF, SINGLE
OVF, UNF, DZ = 0x01, 0x02, 0x04
COMMIT = "0123456789abcdef0123456789abcdef01234567"
BUILD = "GW-BASIC for the OO-1"


def mbf(x, bits=24):
    """x as MBF32 (bits 24) or MBF64 (bits 56), rounded to nearest (the cases here have no ties)."""
    if x == 0:
        return bytes(4 if bits == 24 else 8)
    sign, a = (1, -x) if x < 0 else (0, x)
    e = 0
    while a >= 1:
        a /= 2
        e += 1
    while a < Fraction(1, 2):
        a *= 2
        e -= 1
    m = a * 2 ** bits
    r = math.floor(m)
    assert m - r != Fraction(1, 2), "a tie: pick another case"
    if m - r > Fraction(1, 2):
        r += 1
    if r == 2 ** bits:
        r //= 2
        e += 1
    assert 1 <= e + 128 <= 255
    r = (r & ~(1 << (bits - 1))) | (sign << (bits - 1))  # the sign where the understood 1 was
    return r.to_bytes(bits // 8, "little") + bytes([e + 128])


MAX32 = bytes([0xFF, 0xFF, 0x7F, 0xFF])
NMAX32 = bytes([0xFF, 0xFF, 0xFF, 0xFF])


def sqrt2_single():
    """The single nearest the square root of 2: 0.1xxx times 2, its 24 bits the nearest to sqrt(2) * 2^23."""
    n = math.isqrt(1 << 49)        # floor(sqrt(2) * 2^24), one bit more
    m = (n + 1) >> 1               # rounded (no tie: sqrt(2) is irrational)
    return Fraction(m, 2 ** 23)


def record(op, fmt, a=b"", b=b"", result_fmt=MBF32, text=b""):
    r = bytearray(96)
    struct.pack_into("<H", r, 0, op)
    r[2], r[3] = MODE, fmt
    r[4:4 + len(a)] = a
    r[12:12 + len(b)] = b
    r[38] = result_fmt
    r[48:48 + len(text)] = text
    return bytes(r)


def vec_file(path, op, fmt, recs, mode=MODE):
    h = bytearray(128)
    h[0:8] = b"OOAPVEC\0"
    h[8], h[9] = 0, 1
    struct.pack_into("<HHHHBBI", h, 10, 128, 96, 0, op, mode, fmt, len(recs))
    h[32:72] = b"8e7f71872b58820f8ed37f180b33720170fbc76b"
    h[72:76] = b"hand"
    h[104] = 1
    data = bytes(h) + b"".join(recs)
    open(path, "wb").write(data)
    return data


# (operation, operands' format, [(the record, expected result bytes or text, expected ERRCODE, what)])
THIRD = Fraction(1, 3)
CASES = [
    (FADD, MBF32, [(record(FADD, MBF32, mbf(1), mbf(1)), mbf(2), 0, "1 + 1"),
                   (record(FADD, MBF32, MAX32, MAX32), MAX32, OVF, "max + max: +max, Overflow")]),
    (FDIV, MBF32, [(record(FDIV, MBF32, mbf(1), mbf(3)), mbf(THIRD), 0, "1 / 3"),
                   (record(FDIV, MBF32, mbf(1), mbf(0)), MAX32, DZ, "1 / 0: +max, Division by zero")]),
    (FMUL, MBF32, [(record(FMUL, MBF32, mbf(Fraction(-3, 2) * 2 ** 126), mbf(Fraction(3, 2))), NMAX32, OVF,
                    "-1.5*2^126 * 1.5: -max, Overflow (the product's sign)"),
                   (record(FMUL, MBF32, mbf(Fraction(1, 2 ** 100)), mbf(Fraction(1, 2 ** 100))), mbf(0), 0,
                    "2^-100 * 2^-100: 0, silent (no UNF from GW-BASIC)")]),
    (FLD, MBF32, [(record(FLD, MBF32, mbf(THIRD), result_fmt=MBF64), bytes(4) + mbf(THIRD), 0,
                   "CDBL of the single third"),
                  (record(FLD, MBF32, mbf(THIRD), result_fmt=MBF32), None, 0, "to MBF32: left out")]),
    (FLD, MBF64, [(record(FLD, MBF64, mbf(THIRD, 56), result_fmt=MBF32), mbf(THIRD), 0,
                   "CSNG of the double third")]),
    (FTRUNC, MBF32, [(record(FTRUNC, MBF32, b=mbf(Fraction(-5, 2))), mbf(-2), 0, "FIX(-2.5)")]),
    (FINT, MBF32, [(record(FINT, MBF32, b=mbf(Fraction(-5, 2))), mbf(-3), 0, "INT(-2.5)")]),
    (FTOA, MBF32, [(record(FTOA, MBF32, mbf(sqrt2_single())), b" 1.414214", 0, "STR$ of the single sqrt(2)"),
                   (record(FTOA, MBF32, mbf(Fraction(-5, 2))), b"-2.5", 0, "STR$(-2.5)"),
                   (record(FTOA, MBF32, mbf(10 ** 10)), b" 1E+10", 0, "STR$(1E+10)")]),
    (ATOF, MBF32, [(record(ATOF, MBF32, text=b"1.5"), mbf(Fraction(3, 2)), 0, "VAL(\"1.5\")"),
                   (record(ATOF, MBF32, text=b"  3"), mbf(3), 0, "VAL(\"  3\")")]),
]


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--runner", required=True)
    ap.add_argument("--image", required=True)
    args = ap.parse_args()
    bad = 0
    with tempfile.TemporaryDirectory() as d:
        def run(src, dst):
            return subprocess.run([args.runner, args.image, "--ooap-operands", src, "--out", dst, "--commit", COMMIT,
                                   "--build", BUILD], capture_output=True, text=True)

        for k, (op, fmt, cases) in enumerate(CASES):
            src, dst = os.path.join(d, "%d.vec" % k), os.path.join(d, "%d.gwb" % k)
            vdata = vec_file(src, op, fmt, [c[0] for c in cases])
            p = run(src, dst)
            if p.returncode:
                print("FAIL op $%02X: run6502: %s" % (op, p.stderr.strip()))
                bad += 1
                continue
            out = open(dst, "rb").read()
            kept = [c for c in cases if c[1] is not None]
            h = out[:128]
            want_h = (b"OOAPGWB\0", COMMIT.encode(), BUILD.encode().ljust(32, b"\0"), 2, 1, zlib.crc32(vdata))
            got_h = (h[0:8], h[32:72], h[72:104], h[104], h[105], struct.unpack_from("<I", h, 106)[0])
            if got_h != want_h or struct.unpack_from("<I", h, 20)[0] != len(kept) or h[16:20] != vdata[16:20] or \
                    any(h[110:128]) or len(out) != 128 + 96 * len(kept):
                print("FAIL op $%02X: the header %r, want %r" % (op, got_h, want_h))
                bad += 1
            for i, (rec, want, err, what) in enumerate(kept):
                r = out[128 + 96 * i:128 + 96 * (i + 1)]
                if op == FTOA:
                    got = r[48:80].rstrip(b"\0")
                else:
                    got = r[20:20 + len(want)]
                ok = got == want and r[36] == err and r[37] == 0 and r[:20] == rec[:20] and r[38] == rec[38]
                if op != FTOA:
                    ok = ok and r[48:80] == rec[48:80]
                print("%s %-52s %s err %02X%s" % ("ok  " if ok else "FAIL", what, got.hex() if op != FTOA else got,
                                                r[36], "" if ok else "; want %s err %02X" % (
                                                    want.hex() if op != FTOA else want, err)))
                bad += not ok
        # A file contract (d) doesn't cover (nearest-even mode) is refused.
        src, dst = os.path.join(d, "ne.vec"), os.path.join(d, "ne.gwb")
        vec_file(src, FADD, MBF32, [record(FADD, MBF32, mbf(1), mbf(1))], mode=0x90)
        p = run(src, dst)
        refused = p.returncode == 2 and not os.path.exists(dst)
        print("%s %-52s exit %d" % ("ok  " if refused else "FAIL", "nearest-even mode refused", p.returncode))
        bad += not refused
    print("FAIL: %d" % bad if bad else "PASS")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
