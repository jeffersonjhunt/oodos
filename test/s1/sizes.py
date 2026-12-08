#!/usr/bin/env python3
"""sizes.py: each module's code and data sizes in a stage S1 trial build, from the toolchain's own reports.

    sizes.py calypsi OUT              the compiler's list files, OUT/lib/*.lst and OUT/*.lst ("Memory sizes")

Prints a table, a module a line: code, constants, data, zeroed data, in bytes; then the totals for liboofs's
modules (lib/) and for everything. Python's standard library alone."""

import re
import sys
from pathlib import Path

COLS = ("code", "const", "data", "zero")


def calypsi(out_dir):
    sizes = {}
    for lst in sorted(Path(out_dir).glob("lib/*.lst")) + sorted(Path(out_dir).glob("*.lst")):
        if lst.name == "s1.lst":
            continue
        row = dict.fromkeys(COLS, 0)
        for kind, n in re.findall(r"^(Executable|Constant|Data|Zero[^:]*?)\s.*?:\s*(\d+) bytes", lst.read_text(errors="replace"), re.M):
            col = {"Executable": "code", "Constant": "const", "Data": "data"}.get(kind, "zero")
            row[col] += int(n)
        sizes[lst.stem + ".o"] = row
    return sizes


def main():
    if len(sys.argv) != 3 or sys.argv[1] != "calypsi":
        print(__doc__)
        return 2
    sizes = calypsi(sys.argv[2])
    lib = {k: v for k, v in sizes.items() if Path(sys.argv[2]).parent and k not in (
        "crt0.o", "smoke.o", "trial.o", "print.o", "main816.o") and ":" not in k}
    print(f"{'module':24} " + " ".join(f"{c:>7}" for c in COLS))
    for name in sorted(sizes):
        print(f"{name:24} " + " ".join(f"{sizes[name][c]:7}" for c in COLS))
    for label, group in (("liboofs (lib/)", lib), ("everything", sizes)):
        print(f"{label:24} " + " ".join(f"{sum(r[c] for r in group.values()):7}" for c in COLS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
