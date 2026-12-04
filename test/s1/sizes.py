#!/usr/bin/env python3
"""sizes.py: each module's code and data sizes in a stage S1 trial build, from the toolchain's own reports.

    sizes.py vbcc OUT/s1.map          vlink's map: each object's sections (text, rodata, data, bss)
    sizes.py calypsi OUT              the compiler's list files, OUT/lib/*.lst and OUT/*.lst ("Memory sizes")

Prints a table, a module a line: code, constants, data, zeroed data, in bytes; then the totals for liboofs's
modules (lib/) and for everything. Python's standard library alone."""

import re
import sys
from pathlib import Path

COLS = ("code", "const", "data", "zero")


def vbcc(map_path):
    sizes = {}
    in_files = False
    for line in Path(map_path).read_text(errors="replace").splitlines():
        if line.startswith("Files:"):
            in_files = True
            continue
        if in_files and line.startswith("Section mapping"):
            break
        m = re.match(r"\s+(.+?\.(?:o|a \([^)]+\))):\s+(.*) hex$", line) if in_files else None
        if not m:
            continue
        name = m.group(1)
        lib = re.match(r"^.*/(\w+)\.a \(([^)]+)\)$", name)
        name = f"{lib.group(1)}:{lib.group(2)}" if lib else Path(name).name
        row = sizes.setdefault(name, dict.fromkeys(COLS, 0))
        for sec, size in re.findall(r"(\S+) [0-9a-f]+\(([0-9a-f]+)\)", m.group(2)):
            n = int(size, 16)
            if "text" in sec or sec in ("S1HEAD", "S1TEXT"):
                row["code"] += n
            elif "rodata" in sec:
                row["const"] += n
            elif "bss" in sec or sec == "zpage":
                row["zero"] += n
            elif "data" in sec:
                row["data"] += n
    return sizes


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
    if len(sys.argv) != 3 or sys.argv[1] not in ("vbcc", "calypsi"):
        print(__doc__)
        return 2
    sizes = vbcc(sys.argv[2]) if sys.argv[1] == "vbcc" else calypsi(sys.argv[2])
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
