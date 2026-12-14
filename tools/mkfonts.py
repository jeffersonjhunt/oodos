#!/usr/bin/env python3
"""mkfonts.py: the card's /System/Fonts, as a folder for tools/mksyscard.py's --fonts (OODOS 2.9, the font manager:
hw/future/font-manager.md, section 3, in oodos's history; oodos2/fonts/README.md).

    python3 -I tools/mkfonts.py [--report] MANIFEST OUT

MANIFEST (oodos2/fonts/card.txt) has a line for each file of each family: the family, the file's name in the family's
folder, its source (a path from the repository's root) and, for a font, oo2font's options. OUT is made afresh, holding
a folder for each family: each <W>x<H>.PSF made from its source by oo2font (its cell must be the one its name says),
and each other file, a text, made ASCII (a licence's curly quotation marks made straight; anything else not ASCII is
refused) with its lines ended by LF (mksyscard ends them CR LF on the card). A family without a font, a licence or
ABOUT.TXT is refused, so no font goes on the card without its terms. --report says each family's files and bytes.

Copyright (c) 2026 Jefferson J. Hunt (MIT)
"""

import argparse
import os
import re
import shlex
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import oo2font  # noqa: E402  (beside this file)

QUOTES = {"“": '"', "”": '"', "‘": "'", "’": "'"}
CELL = re.compile(r"^([1-9][0-9]?)x([1-9][0-9]?)\.PSF$")


class Error(Exception):
    pass


def read_manifest(path):
    """[(family, name, source, options)], in the manifest's order."""
    out = []
    with open(path, encoding="ascii") as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = [p.strip() for p in line.split("|")]
            if len(parts) not in (3, 4) or not all(parts[:3]):
                raise Error(f"{path}:{n}: family | name | source [| options]")
            family, name, source = parts[:3]
            if len(family) > 31 or "/" in family or ":" in family:
                raise Error(f"{path}:{n}: {family}: a family's name is 1-31 characters, no / or :")
            out.append((family, name, source, shlex.split(parts[3]) if len(parts) == 4 else []))
    return out


def font(source, options, name, what):
    """The PSF2 file oo2font makes of source with options, its cell checked against name's."""
    ap = argparse.ArgumentParser(prog=what, add_help=False)
    ap.add_argument("--raw", type=lambda t: oo2font.cell_size(t, "--raw"))
    ap.add_argument("--size", type=lambda t: oo2font.cell_size(t, "--size"))
    ap.add_argument("--fill-boxes", action="store_true")
    a = ap.parse_args(options)
    m = CELL.match(name)
    if not m:
        raise Error(f"{what}: a font's name is <W>x<H>.PSF")
    try:
        cells, w, h, _, notes = oo2font.convert(source, a.raw, a.size, None, a.fill_boxes)
    except (OSError, ValueError, struct.error, UnicodeDecodeError) as e:
        raise Error(f"{what}: {e}")
    if (w, h) != (int(m.group(1)), int(m.group(2))):
        raise Error(f"{what}: its cell is {w}x{h}")
    if w > oo2font.LOAD_W or h > oo2font.LOAD_H:
        raise Error(f"{what}: a {w}x{h} cell, which OODOS doesn't load")
    return oo2font.to_psf2(cells, w, h)


def text(source, what):
    """A text file as ASCII, its lines ended by LF."""
    try:
        t = open(source, encoding="utf-8").read()
    except (OSError, UnicodeDecodeError) as e:
        raise Error(f"{what}: {e}")
    for k, v in QUOTES.items():
        t = t.replace(k, v)
    odd = sorted(set(c for c in t if ord(c) > 127))
    if odd:
        raise Error(f"{what}: not ASCII: " + " ".join(f"U+{ord(c):04X}" for c in odd))
    return "".join(line + "\n" for line in t.splitlines()).encode("ascii")


def make(manifest, out):
    """OUT made afresh from the manifest; {family: [(name, bytes)]}."""
    entries = read_manifest(manifest)
    fams = {}
    for family, name, source, options in entries:
        what = f"{family}/{name}"
        names = [n.upper() for n, _ in fams.get(family, [])]
        if name.upper() in names:
            raise Error(f"{what}: twice")
        path = os.path.join(ROOT, source)
        data = font(path, options, name, what) if name.upper().endswith(".PSF") else text(path, what)
        fams.setdefault(family, []).append((name, data))
    for family, files in fams.items():
        names = [n.upper() for n, _ in files]
        if not any(n.endswith(".PSF") for n in names):
            raise Error(f"{family}: no font")
        if "ABOUT.TXT" not in names:
            raise Error(f"{family}: no ABOUT.TXT")
        if not any(not n.endswith(".PSF") and n != "ABOUT.TXT" for n in names):
            raise Error(f"{family}: no licence")
    if os.path.isdir(out):
        shutil.rmtree(out)
    for family, files in fams.items():
        os.makedirs(os.path.join(out, family))
        for name, data in files:
            with open(os.path.join(out, family, name), "wb") as f:
                f.write(data)
    return fams


def main(argv):
    ap = argparse.ArgumentParser(description="the card's /System/Fonts, from oodos2/fonts/card.txt")
    ap.add_argument("--report", action="store_true", help="say each family's files and bytes")
    ap.add_argument("manifest", help="the manifest (oodos2/fonts/card.txt)")
    ap.add_argument("out", help="the folder made, a folder for each family in it")
    a = ap.parse_args(argv)
    try:
        fams = make(a.manifest, a.out)
    except Error as e:
        print(f"mkfonts: {e}", file=sys.stderr)
        return 1
    if a.report:
        total = 0
        for family, files in sorted(fams.items(), key=lambda f: f[0].upper()):
            size = sum(len(d) for _, d in files)
            total += size
            print(f"{family:10} {size:7} bytes  " + "  ".join(n for n, _ in files))
        fonts = sum(1 for files in fams.values() for n, _ in files if n.upper().endswith(".PSF"))
        print(f"{len(fams)} families, {fonts} fonts, {total} bytes (the texts LF; on the card CR LF)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
