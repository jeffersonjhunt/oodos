#!/usr/bin/env python3
"""syscard_layout.py: (OODOS 2.18, oodos issue 291) the system card's folders. Reads SYSTEM.OOF of the card
`make -C oodos2 card` makes (test/oo2/CMakeLists.txt's oo2_realcard) by oofs's own tool, and checks each file is in
the folder the owner's layout puts it in (the issue, 2026-12-30), and nothing is left where it was before 2.18.

    python3 -I test/oo2/syscard_layout.py OOFS SYSTEM.OOF

Guards a file put in the wrong folder, or left out, when the card's rule (oodos2/Makefile, where every file's place is
written by hand) or tools/mksyscard.py changes. What a folder must hold is named; what the build chooses (the list of
commands, the demos, the fonts, the headers) is checked only where the layout says something of it. Prints each
problem, and fails if there is one.
"""
import os
import subprocess
import sys
import tempfile

# Each folder whose entries are the layout's, all of them: a name ending in / is a folder.
EXACT = {
    "": ["Applications/", "Documents/", "NOTICE.TXT", "System/"],
    "System": ["Commands/", "Environment", "Fonts/", "Help/", "LOGO.SIX", "Library/", "SHELL.816", "Startup"],
    "Applications": ["BASIC.APP/", "EDIT.APP/"],
    "Applications/BASIC.APP": ["BASIC.HLP", "COMMAND.816", "DFLAT.TXT", "LICENSE.TXT", "OOBASIC.TXT"],
    "Applications/EDIT.APP": ["COMMAND.816", "COPYING.TXT", "EDIT.HLP", "README.TXT"],
    "Documents": ["Demos/", "Music/", "Pictures/"],
    "Documents/Pictures": ["PICTURE.SIX"],
    "Documents/Music": ["SAMPLE.MOD", "SAMPLE.MP3", "SAMPLE.SID"],
    "System/Help": ["OODOS.HLP"],
    "System/Library": ["asminc/", "cfg/", "include/", "lib/"],
    "System/Library/cfg": ["oodos-bank.cfg", "oodos.cfg"],
    "System/Library/lib": ["muldiv.lib", "oodos.lib"],
}
# Folders that must hold at least these (the rest is the build's to choose).
SOME = {
    "System/Commands": ["CA65.816", "CC65.816", "DIR.816", "HELP.816", "LD65.816", "OOBASIC.816", "PLAY.816"],
    "System/Library/asminc": ["longbranch.mac"],
    "System/Library/include": ["stdio.h"],
    "Documents/Demos": ["FIB.BAS"],
}
# The PATH every shell starts with, a line of /System/Environment (mksyscard.py's default).
PATH = "PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications"


def main(argv):
    if len(argv) != 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    oofs, vol = argv

    def ls(folder):
        r = subprocess.run([oofs, vol, "ls"] + ([folder] if folder else []), capture_output=True, text=True)
        if r.returncode != 0:
            return ["(no such folder)"]
        return sorted(line for line in r.stdout.splitlines() if line)

    bad = []
    for folder, want in EXACT.items():
        got = ls(folder)
        if got != sorted(want):
            bad.append(f"/{folder}: {got}, not {sorted(want)}")
    for folder, want in SOME.items():
        got = ls(folder)
        for name in want:
            if name not in got:
                bad.append(f"/{folder}: no {name}")
    # /System/Commands holds programs alone now: no bundle (EDIT.APP, BASIC.APP) and no text (LICENSE.TXT)
    for name in ls("System/Commands"):
        if not name.endswith(".816"):
            bad.append(f"/System/Commands: {name}, which isn't a program (from 2.18 it is elsewhere)")
    if not ls("System/Fonts"):
        bad.append("/System/Fonts: empty")
    for app in ("BASIC.APP", "EDIT.APP"):
        info = subprocess.run([oofs, vol, "info", "Applications/" + app], capture_output=True, text=True).stdout
        if not any(line.split()[:1] == ["flags"] and "bundle" in line for line in info.splitlines()):
            bad.append(f"/Applications/{app}: not flagged a bundle")
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([oofs, vol, "cp", ":System/Environment", os.path.join(tmp, "Environment")])
        try:
            with open(os.path.join(tmp, "Environment"), encoding="ascii") as f:
                env = f.read()
        except OSError:
            env = ""
    if PATH not in env.splitlines():
        bad.append(f"/System/Environment: no line {PATH}")
    for b in bad:
        print("syscard_layout:", b)
    if bad:
        print(f"syscard_layout: FAILED: {len(bad)} problem(s)")
        return 1
    print("syscard_layout: OK: every file in its folder")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
