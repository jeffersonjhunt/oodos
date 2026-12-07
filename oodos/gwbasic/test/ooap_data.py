"""GW-BASIC's answers to ooap's vectors: ooap's contract (d) data (APD1, ooap's docs/plan.md).

The project's own. `make ooap-data OOAP=<an ooap checkout> OUT=<folder>` runs it:

    python3 -I ooap_data.py --runner RUN6502 --image flat.bin --ooap OOAP --out OUT [--build NAME] [--allow-dirty]
    python3 -I ooap_data.py --compare OUT --ooap OOAP

The first form runs run6502's --ooap-operands mode on each vectors file contract (d) names (FILES, below) in
OOAP's vectors/, and writes OUT/gwbasic/<set>/<operation>-<format>.gwb, OUT/gwbasic/README.md and
OUT/gwbasic/SHA256SUMS. The oodos commit written into each file is this checkout's HEAD, so oodos/gwbasic must be
clean (--allow-dirty, for a trial, writes it anyway and says so in the README). Nothing in OOAP is written.

The second compares OUT's records with the vectors' expected results, which are ooap's reference model's (ref.gw
for MBF mode's arithmetic, ref.exact for the rest): per file, how many values differ and how many ERRCODEs differ
beyond what contract (d) allows (UNF set by the vectors where GW-BASIC is silent). A preview of ooap's AP4.
"""

import argparse
import hashlib
import os
import struct
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
OODOS = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))  # the repository's top
SETS = ("edge", "basic")
# Contract (d)'s table, as ooap-0.1's vectors name the files: (the vectors file, the data's name).
FILES = [("%s-mbf-single-mbf32.vec" % op, "%s-mbf32.gwb" % op)
         for op in ("fadd", "fsub", "fmul", "fdiv", "fint", "ftrunc")] + [
    ("fld-mbf-single-mbf32.vec", "fld-mbf32.gwb"),  # CDBL: its records to MBF64
    ("fld-mbf-single-mbf64.vec", "fld-mbf64.gwb"),  # CSNG: its records to MBF32
]
# FTOA ($30) and ATOF ($31) are contract (d)'s too, but ooap-0.1 has no vectors for them: taken when it has.
LATER = [("ftoa-mbf-single-mbf32.vec", "ftoa-mbf32.gwb"), ("atof-mbf-single-mbf32.vec", "atof-mbf32.gwb")]
HDR, REC = 128, 96
UNF, INEXACT = 0x02, 0x80
SIZE = {6: 4, 7: 8}  # MBF32, MBF64
NAMES = {0x01: "FLD", 0x08: "FADD", 0x09: "FSUB", 0x0A: "FMUL", 0x0B: "FDIV", 0x10: "FINT", 0x11: "FTRUNC",
         0x30: "FTOA", 0x31: "ATOF"}


def git(*args, cwd):
    return subprocess.run(["git", "-c", "safe.directory=*"] + list(args), cwd=cwd, capture_output=True, text=True,
                          check=True).stdout.strip()


def sign_on(image):
    """The sign-on's name, as the image holds it: OEMHED (p2/gwinit.s, the OO-1's under 1.x), by flat.lbl."""
    lbl = os.path.splitext(image)[0] + ".lbl"
    for line in open(lbl):
        f = line.split()
        if len(f) == 3 and f[2] == ".OEMHED":
            data = open(image, "rb").read()
            at = int(f[1], 16) - 0x0300  # the flat image loads at $0300
            return data[at:data.index(b"\0", at)].decode("ascii")
    sys.exit("ooap_data: no OEMHED in %s" % lbl)


def records(path):
    b = open(path, "rb").read()
    n = struct.unpack_from("<I", b, 20)[0]
    return b[:HDR], [b[HDR + REC * i:HDR + REC * (i + 1)] for i in range(n)]


def generate(args):
    dirty = git("status", "--porcelain", "--", "oodos/gwbasic", cwd=OODOS)
    if dirty and not args.allow_dirty:
        sys.exit("ooap_data: oodos/gwbasic has changes; commit them (or --allow-dirty for a trial):\n" + dirty)
    commit = git("rev-parse", "HEAD", cwd=OODOS)
    ooap_commit = git("rev-parse", "HEAD", cwd=args.ooap)
    ooap_tag = git("describe", "--tags", "--always", "--dirty", cwd=args.ooap)
    build = args.build or sign_on(args.image)
    rows = []
    for s in SETS:
        os.makedirs(os.path.join(args.out, "gwbasic", s), exist_ok=True)
        wanted = FILES + [f for f in LATER if os.path.exists(os.path.join(args.ooap, "vectors", s, f[0]))]
        for vec, name in wanted:
            src = os.path.join(args.ooap, "vectors", s, vec)
            dst = os.path.join(args.out, "gwbasic", s, name)
            p = subprocess.run([args.runner, args.image, "--ooap-operands", src, "--out", dst, "--commit", commit,
                                "--build", build], capture_output=True, text=True)
            if p.returncode:
                sys.exit("ooap_data: run6502 failed on %s:\n%s" % (src, p.stderr))
            data = open(dst, "rb").read()
            vdata = open(src, "rb").read()
            n = struct.unpack_from("<I", data, 20)[0]
            rows.append(("%s/%s" % (s, name), "%s/%s" % (s, vec), struct.unpack_from("<I", vdata, 20)[0], n,
                         hashlib.sha256(data).hexdigest(), "%08x" % zlib.crc32(vdata)))
            zeros = p.stderr.split(" zeros written whole")[0].rsplit(" ", 1)[-1]
            print("%-22s %4d records (of %d) from vectors/%s; %s zeros written whole" % (
                rows[-1][0], n, rows[-1][2], rows[-1][1], zeros))
    sums = "".join("%s  %s\n" % (r[4], r[0]) for r in rows)
    open(os.path.join(args.out, "gwbasic", "SHA256SUMS"), "w").write(sums)
    readme = [
        "# GW-BASIC's answers to the vectors: contract (d)'s data",
        "",
        "Made by oodos's GW-BASIC test runner (`oodos/gwbasic/test/run6502.cpp`, its `--ooap-operands` mode, version "
        "1), driven by `oodos/gwbasic/test/ooap_data.py` (`make -C oodos/gwbasic ooap-data`): each vectors file "
        "below answered by GW-BASIC 1.x's own routines on the emulated W65C02S. The format is "
        "[contract (d)](../contracts/gwbasic.md), version 0.1.",
        "",
        "- **oodos commit:** `%s`%s" % (commit, " (**with uncommitted changes: a trial, not data**)" if dirty else ""),
        "- **GW-BASIC build:** %s" % build,
        "- **The vectors:** ooap `%s` (`%s`)" % (ooap_tag, ooap_commit),
        "- **FLD:** only the records contract (d) covers are taken: from MBF32 the ones to MBF64 (CDBL), from MBF64 "
        "the ones to MBF32 (CSNG); so those files hold fewer records than their vectors.",
        "",
        "%d files, %d records. `SHA256SUMS` holds each file's sum (`sha256sum -c SHA256SUMS`); its own sha256 is `%s`."
        % (len(rows), sum(r[3] for r in rows), hashlib.sha256(sums.encode()).hexdigest()),
        "",
        "| File | Records | From | Its records | Its CRC-32 | sha256 |",
        "|---|---:|---|---:|---|---|",
    ] + ["| `%s` | %d | `vectors/%s` | %d | `%s` | `%s` |" % (r[0], r[3], r[1], r[2], r[5], r[4]) for r in rows]
    open(os.path.join(args.out, "gwbasic", "README.md"), "w").write("\n".join(readme) + "\n")
    print("ooap_data: %d files, %d records, in %s/gwbasic (oodos %s, ooap %s)" % (
        len(rows), sum(r[3] for r in rows), args.out, commit[:12], ooap_tag))


def compare(args):
    """Per file and per operation: values that differ, ERRCODEs that differ beyond UNF."""
    total = {}
    for s in SETS:
        d = os.path.join(args.compare, "gwbasic", s)
        for vec, name in FILES + LATER:
            gpath = os.path.join(d, name)
            if not os.path.exists(gpath):
                continue
            _, vrecs = records(os.path.join(args.ooap, "vectors", s, vec))
            gh, grecs = records(gpath)
            op = struct.unpack_from("<H", gh, 16)[0]
            if op == 0x01:  # FLD: the records contract (d) takes, in order
                fmt = gh[19]
                vrecs = [r for r in vrecs if r[38] == (7 if fmt == 6 else 6)]
            assert len(vrecs) == len(grecs), gpath
            key = NAMES[op] + ("" if op != 0x01 else (" CDBL" if gh[19] == 6 else " CSNG"))
            t = total.setdefault(key, [0, 0, 0, 0, 0, []])
            for i, (v, g) in enumerate(zip(vrecs, grecs)):
                assert v[:20] == g[:20], (gpath, i)
                t[0] += 1
                if op == 0x30:
                    vdiff = v[48:80] != g[48:80]
                else:
                    n = SIZE[g[38]]
                    vdiff = v[20:20 + n] != g[20:20 + n]
                ev, eg = v[36], g[36]
                unf_only = (ev & ~eg) == UNF and (eg & ~ev) == 0
                ediff = ev != eg and not unf_only
                inexact_only = ediff and (ev ^ eg) & ~UNF == INEXACT
                t[1] += vdiff
                t[2] += ediff and not inexact_only
                t[3] += inexact_only
                t[4] += unf_only
                if (vdiff or (ediff and not inexact_only)) and len(t[5]) < 8:
                    t[5].append("%s/%s #%d: A %s B %s: ref %s err %02x; GW-BASIC %s err %02x" % (
                        s, name, i, v[4:12].hex(), v[12:20].hex(), v[20:28].hex(), ev, g[20:28].hex(), eg))
    print("%-12s %8s %8s %8s %8s %8s" % ("operation", "records", "values", "flags", "INEXACT", "UNF ok"))
    for k, t in total.items():
        print("%-12s %8d %8d %8d %8d %8d" % (k, t[0], t[1], t[2], t[3], t[4]))
    for k, t in total.items():
        for line in t[5]:
            print("  " + line)
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--runner")
    ap.add_argument("--image")
    ap.add_argument("--ooap", required=True, help="an ooap checkout (read only)")
    ap.add_argument("--out")
    ap.add_argument("--build", help="the GW-BASIC build's name (default: the image's sign-on, OEMHED)")
    ap.add_argument("--allow-dirty", action="store_true")
    ap.add_argument("--compare", metavar="OUT")
    args = ap.parse_args()
    if args.compare:
        return compare(args)
    if not (args.runner and args.image and args.out):
        ap.error("--runner, --image and --out, or --compare")
    generate(args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
