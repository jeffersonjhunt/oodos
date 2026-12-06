"""The 3.22 oracle's comparison (run322.sh; hw/future/gwbasic2.md, T4). The project's own.

    python3 -I compare.py --scr DIR --runs RUNS --report FILE CORPUSDIR...

For each program run322.sh ran (RUNS, its lines "NAME dosbox=RC seconds=T output=yes|no"), DIR/NAME.SCR is what
GW-BASIC 3.22 wrote with its output redirected. That text is made comparable as programs.py makes the port's: the
$FF marks after a message dropped, and the text from GW-BASIC's first Ok prompt on cut off (and reported).
The expected text is the program's NAME.differ where there is one (its lines after the first, "# why"), else its
NAME.out ($FF marks dropped), as programs.py takes it. Where there is a .differ, 3.22 is compared with the .out too,
so the report says which of the two 3.22 agrees with. oracle/math is compared PRINT by PRINT with the port's model
instead (math_rows).

The report lists each program: "agrees", or "DIFFERS" with every differing line (its number in the output, what
3.22 printed, what is expected). Exit 1 if any program differs or has no output.
"""

import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


PROMPT = "Ok\xff\r\n"


def norm322(text):
    """(what the program printed, what came after the prompt): the text up to GW-BASIC's first prompt, its $FF
    marks dropped; after a Syntax error 3.22 lists the line for editing after the prompt."""
    i = text.find(PROMPT)
    if i < 0:
        return text.replace("\xff", ""), None
    return text[:i].replace("\xff", ""), text[i + len(PROMPT):].replace("\xff", "")


def expected(d, name):
    out = open(os.path.join(d, name + ".out"), encoding="latin-1", newline="").read().replace("\xff", "")
    differ = os.path.join(d, name + ".differ")
    if not os.path.exists(differ):
        return out, None
    lines = open(differ, encoding="latin-1").read().rstrip("\n").split("\n")
    if not lines[0].startswith("# "):
        sys.exit("%s: the first line must be '# why'" % differ)
    return "".join(l + "\r\n" for l in lines[1:]), out


def diff(got, want):
    gl, wl = got.split("\r\n"), want.split("\r\n")
    rows = []
    for i in range(max(len(gl), len(wl))):
        g = gl[i] if i < len(gl) else "<none>"
        w = wl[i] if i < len(wl) else "<none>"
        if g != w:
            rows.append((i + 1, g, w))
    return rows


def math_rows(got):
    """oracle/math.bas: its .differ is check.py's list of expressions where the model (the port, bit for bit) and
    PC-BASIC differ, not an expected text, so the port's text is the model's (check.py's model_print). 3.22's output
    is grouped as check.py groups PC-BASIC's (each PRINT's messages, then its number); each group that differs from
    the model's is a row: the expression, 3.22's, the port's (the model's) and PC-BASIC's."""
    sys.path.insert(0, os.path.dirname(HERE))
    import check  # noqa: E402
    import mbf  # noqa: E402

    def groups(text):
        gs, cur = [], []
        for l in text.split("\r\n"):
            if not l:
                continue
            cur.append(l)
            if l.endswith(" ") or l.startswith("Illegal"):
                gs.append(cur)
                cur = []
        return gs

    pcb = groups(open(os.path.join(check.ORACLE, "math.out"), encoding="latin-1", newline="").read()
                 .replace("\xff", ""))
    exprs = check.oracle_lines()
    check.Expr.rndx = list(mbf.RNDCOP)
    rows, n = [], 0
    for e, g, p in zip(exprs, groups(got), pcb):
        w = check.model_print(e)
        n += 1
        if g != w:
            rows.append((e, " / ".join(g), " / ".join(w), " / ".join(p)))
    return rows, n, len(exprs)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scr", required=True)
    ap.add_argument("--runs", required=True)
    ap.add_argument("--report", required=True)
    ap.add_argument("dirs", nargs="+")
    a = ap.parse_args()
    where = {}
    for d in a.dirs:
        for f in sorted(os.listdir(d)):
            if f.endswith(".bas"):
                where[f[:-4].upper()] = (d, f[:-4])
    runs = [l.split() for l in open(a.runs) if l.strip()]
    rep, bad, agree = [], 0, 0
    for r in runs:
        up, info = r[0], " ".join(r[1:])
        d, name = where[up]
        label = "%s/%s" % (os.path.basename(os.path.normpath(d)), name)
        scr = os.path.join(a.scr, up + ".SCR")
        if not os.path.exists(scr):
            rep.append("%-18s NO OUTPUT (%s)" % (label, info))
            bad += 1
            continue
        got, after = norm322(open(scr, encoding="latin-1", newline="").read())
        if (os.path.basename(os.path.normpath(d)), name) == ("oracle", "math"):
            rows, n, total = math_rows(got)
            if n != total:
                rows.append(("(the output)", "%d PRINTs" % n, "%d PRINTs" % total, ""))
            if not rows:
                rep.append("%-18s agrees with the port's model (%d PRINTs)" % (label, n))
                agree += 1
                continue
            bad += 1
            rep.append("%-18s DIFFERS from the port's model: %d of %d PRINTs" % (label, len(rows), n))
            for e, g, w, p in rows:
                rep.append("    %-30s 3.22 %-16r port %-16r PC-BASIC %r" % (e, g, w, p))
            continue
        want, out = expected(d, name)
        if got.endswith("\r\n") and got[:-2] == want:
            got = got[:-2]  # the new line GW-BASIC starts the prompt on, after a PRINT ending in ";"
        note = ""
        if after is None:
            note = "; no prompt in the output"
        elif after:
            note = "; after the prompt %r" % after
        rows = diff(got, want)
        kind = ".differ" if out is not None else ".out"
        if not rows:
            rep.append("%-18s agrees with its %s (%d lines)%s" % (label, kind, want.count("\r\n"), note))
            agree += 1
            continue
        bad += 1
        also = ""
        if out is not None:
            also = "; agrees with its .out" if not diff(got, out) else "; differs from its .out too"
        rep.append("%-18s DIFFERS from its %s: %d lines%s%s" % (label, kind, len(rows), also, note))
        for n, g, w in rows:
            rep.append("    line %d: 3.22 %r" % (n, g))
            rep.append("    line %d: want %r" % (n, w))
    rep.append("%d programs: %d agree, %d differ or have no output" % (len(runs), agree, bad))
    open(a.report, "w").write("\n".join(rep) + "\n")
    print(rep[-1] + " (%s)" % a.report)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
