#!/usr/bin/env python3
"""oo2/, the OO-2's register map (and the ROM's font), refreshed from an oo-2 commit, or checked.

    python3 -I tools/oo2_refresh.py OO2_REPO COMMIT   # oo2/ from that commit of an oo-2 checkout, then checked
    python3 -I tools/oo2_refresh.py --check           # oo2/ is what oo2/MANIFEST says, and ca65 takes it

oo2/ is a copy of oo-2's register map (hw/future/oodos2.md, S0; roadmap E2), held as oo1/ is: each file's sha256
and the commit it came from in oo2/MANIFEST, and tools/check.sh checking them. Unlike oo1/ it isn't frozen: the OO-2
is still being designed, so a refresh takes a newer commit, and the diff it leaves is reviewed like any other.
The repository is only read (git show), never changed; COMMIT is any name git takes (main, a tag, a hash).

The check also assembles a file that includes oo2/backplane.inc, and one that includes oo2/bios.inc, with ca65 --cpu
65816, so a header that no longer assembles on its own is caught here, not at the first program that includes it.
The ca65 is oocc's, at test/oo2/CMakeLists.txt's OOCC_PIN (tools/toolchain/oocc.sh, which builds it the first time),
the one the kernel and OODOS 2.x's programs are assembled by (the owner, 2026-12-09); skipped, and said, if oocc
can't be built here.

(S12b) oo2/font/ is the ROM's text font, vga8x16.bin, with its README (the credit) and its licence beside it, as
oo-2 keeps them: the kernel starts the video card with it (hw/future/s12b-video.md). Unlike the rest of oodos (MIT),
the font is CC BY-SA 4.0, as oo2/font/README.md says; it is carried whole, never edited here.
"""

import hashlib
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OO2 = os.path.join(ROOT, "oo2")
MANIFEST = os.path.join(OO2, "MANIFEST")

# What oo2/ holds: oo-2's path -> the name here. bios.inc is the ROM BIOS's own header: OODOS 2.x takes from it only
# the boot record's names (RB_, RC_, RBF_, RCF_, which oo-2's hw/bios.md, "The boot record", says it names) and its
# width macros; the rest of it is the BIOS's inside, which OODOS never relies on (S2, hw/future/s2-boot.md).
FILES = [
    ("backplane/bios/backplane.inc", "backplane.inc"),
    ("backplane/bios/bios.inc", "bios.inc"),
    ("backplane/bios/font/vga8x16.bin", "font/vga8x16.bin"),
    ("backplane/bios/font/README.md", "font/README.md"),
    ("backplane/bios/font/LICENSE-CC-BY-SA-4.0.txt", "font/LICENSE-CC-BY-SA-4.0.txt"),
]

HEADER = """\
# The OO-2's register map for OODOS 2.x, the ROM BIOS's header for the boot record's names, and (S12b) the ROM's
# text font with its credit and licence (CC BY-SA 4.0, font/README.md): copies of oo-2's, not edited here
# (hw/future/oodos2.md, S0 and S2; hw/future/s12b-video.md).
#
# Source: the oo-2 repository (https://github.com/jeffersonjhunt/oo-2), commit
# {short} ({full}):
{mapping}
# Refreshed from a newer commit by tools/oo2_refresh.py, which rewrites this file; tools/check.sh holds oo2/ to it.
# A change to the OO-2's registers is oo-2's.
#
# sha256                                                            file
"""


def sha256(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def git(repo, *args):
    return subprocess.run(["git", "-c", "safe.directory=*", "-C", repo, *args], check=True,
                          stdout=subprocess.PIPE).stdout


def refresh(repo, commit):
    full = git(repo, "rev-parse", "--verify", commit + "^{commit}").decode().strip()
    os.makedirs(OO2, exist_ok=True)
    for src, dst in FILES:
        data = git(repo, "show", f"{full}:{src}")
        os.makedirs(os.path.dirname(os.path.join(OO2, dst)), exist_ok=True)
        with open(os.path.join(OO2, dst), "wb") as f:
            f.write(data)
    width = max(len(src) for src, _ in FILES)
    mapping = "\n".join(f"#   {src.ljust(width)}  ->  oo2/{dst}" for src, dst in FILES)
    text = HEADER.format(short=full[:7], full=full, mapping=mapping)
    text += "".join(f"{sha256(os.path.join(OO2, dst))}  {dst}\n" for _, dst in FILES)
    with open(MANIFEST, "w") as f:
        f.write(text)
    print(f"oo2: {len(FILES)} file(s) from oo-2 {full[:12]}")


def check():
    ok = True
    listed = {}
    with open(MANIFEST) as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            digest, name = line.split()
            listed[name] = digest
    for _, dst in FILES:
        path = os.path.join(OO2, dst)
        if dst not in listed:
            print(f"oo2: {dst} isn't in MANIFEST")
            ok = False
        elif not os.path.exists(path):
            print(f"oo2: {dst} is missing")
            ok = False
        elif sha256(path) != listed[dst]:
            print(f"oo2: {dst} isn't what MANIFEST says")
            ok = False
    for name in sorted(set(listed) - {dst for _, dst in FILES}):
        print(f"oo2: MANIFEST names {name}, which oo2_refresh.py doesn't take")
        ok = False
    oocc = subprocess.run(["sh", os.path.join(ROOT, "tools", "toolchain", "oocc.sh")],
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if oocc.returncode != 0:
        print(oocc.stderr, end="")
        print("oo2: no oocc (tools/toolchain/oocc.sh), so backplane.inc not assembled")
        return ok
    ca65 = os.path.join(oocc.stdout.strip(), "bin", "ca65")
    # (oocc's own variables would send its ca65 to another oocc's includes, as oocc.sh says)
    unset = ("OOCC_HOME", "OOCC_INC", "OOCC_ASMINC", "OOCC_LIB", "OOCC_OBJ", "OOCC_CFG")
    env = {k: v for k, v in os.environ.items() if k not in unset}
    with tempfile.TemporaryDirectory() as tmp:
        for _, dst in FILES:
            if not dst.endswith(".inc"):
                continue
            src = os.path.join(tmp, "map.s")
            with open(src, "w") as f:
                f.write(f'        .p816\n        .include "{dst}"\n')
            run = subprocess.run([ca65, "--cpu", "65816", "-I", OO2, src, "-o", os.path.join(tmp, "map.o")],
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env)
            if run.returncode != 0 or run.stdout.strip():
                print(f"oo2: {dst} doesn't assemble cleanly:\n" + run.stdout.decode(errors="replace"))
                ok = False
    return ok


def main(argv):
    if argv == ["--check"]:
        return 0 if check() else 1
    if len(argv) == 2 and not argv[0].startswith("-"):
        refresh(argv[0], argv[1])
        return 0 if check() else 1
    sys.stderr.write(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
