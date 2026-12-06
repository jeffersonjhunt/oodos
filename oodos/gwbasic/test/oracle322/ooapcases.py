"""ooap's GW-BASIC cases as programs for the 3.22 oracle (hw/future/gwbasic2.md, T4; stage GW1b). The project's own.

    python3 -I ooapcases.py --vectors <ooap>/vectors --commit <ooap commit> [--out DIR]

ooap's contract (d), GW-BASIC's own results for its vectors, has no data yet (its first set is ooap's AP4). What ooap
has is its small set of vectors (contract (c)), whose MBF mode with SINGLE takes FADD, FSUB, FMUL and FDIV from
GW-BASIC's own steps (ooap's `ref.gw`, checked against real 3.22), and whose FINT and FTRUNC are exact. This turns
each of those files, MBF32 operands, into a program: each record's operands made by CVS from their four bytes, the
operation done on singles (+, -, *, /, INT, FIX), and the result printed as MKS$'s four bytes in hex ("0" where the
exponent byte is 0: values are compared as values, and GW-BASIC leaves junk behind a zero exponent). NAME.out is
what the record says GW-BASIC prints: "Overflow" for OVF and "Division by zero" for DZ, each on a line of its own
before the record's line (GW-BASIC goes on with its +-max); UNF prints nothing (GW-BASIC flushes to 0 silently).

The programs and their .out are committed in ooap/ beside this file, with the ooap commit and each file's sha256 in
the program's first line; run this again only when ooap's vectors change, and look at the difference.
"""

import argparse
import hashlib
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
OPS = {  # file's operation: (short name, BASIC, unary)
    "fadd": ("fadd", "C!=A!+B!", False),
    "fsub": ("fsub", "C!=A!-B!", False),
    "fmul": ("fmul", "C!=A!*B!", False),
    "fdiv": ("fdiv", "C!=A!/B!", False),
    "fint": ("fint", "C!=INT(B!)", True),
    "ftrunc": ("ftrunc", "C!=FIX(B!)", True),
}
SETS = {"edge": "e", "basic": "b"}
MBF32, SINGLE_MBF = 6, 0x80
OVF, UNF, DZ, INEXACT = 0x01, 0x02, 0x04, 0x80


def cvs(b):
    return "CVS(" + "+".join("CHR$(%d)" % x for x in b) + ")"


def shown(b):
    return "0" if b[3] == 0 else " ".join("%X" % x for x in b)


def make(path, setname, op, commit):
    data = open(path, "rb").read()
    assert data[:8] == b"OOAPVEC\0", path
    hlen, rlen = struct.unpack_from("<HH", data, 10)
    count = struct.unpack_from("<I", data, 20)[0]
    assert (hlen, rlen) == (128, 96) and data[18] == SINGLE_MBF and data[19] == MBF32, path
    short, stmt, unary = OPS[op]
    sha = hashlib.sha256(data).hexdigest()
    lines = ["1 REM ooap %s, vectors/%s/%s-mbf-single-mbf32.vec, sha256 %s" % (commit[:12], setname, op, sha[:16]),
             "2 REM each record: %s on singles, MKS$ of C! in hex, 0 for a zero exponent" % stmt]
    out = []
    for i in range(count):
        r = data[hlen + rlen * i: hlen + rlen * (i + 1)]
        assert r[3] == MBF32 and r[38] == MBF32 and r[37] == 0, (path, i)
        err = r[36]
        assert not err & ~(OVF | UNF | DZ | INEXACT), (path, i, err)
        a, b, want = r[4:8], r[12:16], r[20:24]
        load = ("B!=%s" % cvs(b)) if unary else ("A!=%s:B!=%s" % (cvs(a), cvs(b)))
        lines.append('%d %s:%s:PRINT "%d:";:GOSUB 9000' % (100 + 10 * i, load, stmt, i))
        if err & OVF:
            out.append("Overflow")
        if err & DZ:
            out.append("Division by zero")
        out.append("%d: %s" % (i, shown(want)))
    lines += ["8990 END",
              "9000 X$=MKS$(C!):IF ASC(RIGHT$(X$,1))=0 THEN PRINT \" 0\":RETURN",
              "9010 PRINT \" \";HEX$(ASC(X$));\" \";HEX$(ASC(MID$(X$,2,1)));\" \";HEX$(ASC(MID$(X$,3,1)));"
              "\" \";HEX$(ASC(RIGHT$(X$,1))):RETURN"]
    for l in lines:
        assert len(l) < 250, l
    return short + "_" + SETS[setname], "\n".join(lines) + "\n", "".join(l + "\r\n" for l in out), count


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--vectors", required=True, help="ooap's vectors/")
    ap.add_argument("--commit", required=True, help="the ooap commit the vectors were read at")
    ap.add_argument("--out", default=os.path.join(HERE, "ooap"))
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    total = 0
    for setname in SETS:
        for op in OPS:
            name, bas, out, n = make(os.path.join(a.vectors, setname, "%s-mbf-single-mbf32.vec" % op), setname, op,
                                     a.commit)
            assert len(name) <= 8, name
            open(os.path.join(a.out, name + ".bas"), "w", newline="\n").write(bas)
            open(os.path.join(a.out, name + ".out"), "w", newline="").write(out)
            print("%-9s %3d records" % (name, n))
            total += n
    print("%d records" % total)


if __name__ == "__main__":
    main()
