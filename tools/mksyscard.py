#!/usr/bin/env python3
"""mksyscard.py: a bootable OODOS 2.x card (stage S8, hw/future/s8-shell.md; the owner's decision of 2026-12-04, D6).

    python3 -I tools/mksyscard.py --mkfs MKFS --oofs OOFS --boot BOOT.BIN [--term TERM.BIN] --oofsbin OOFS.BIN
                                  --shell SHELL.816
                                  [--startup FILE] [--environment FILE] [--command NAME=PATH ...] [--text TO=PATH ...] [--size SIZE]
                                  [--data TO=PATH ...] [--folder TO=DIR ...] [--app NAME=DIR ...] [--fonts DIR]
                                  [--file NAME=PATH ...] [--sysoof OUT.OOF] OUT.IMG

The card is FAT, as a PC formats it (tools/mkcard.py), holding:

    BOOT.BIN        the kernel, which the ROM loads
    TERM.BIN        (2.11) the screen's terminal, which the kernel loads; the same link makes it beside BOOT.BIN,
                    where --term finds it unless told
    OOFS.BIN        the file group's C, which the kernel loads
    SYSTEM.OOF      an OOFS volume, which the kernel mounts as SYSTEM:, holding
                      /System/SHELL.816      the shell, which the kernel runs
                      /System/Startup        the shell's script at boot (one command a line, ';' comments)
                      /System/Environment    (OODOS 2.16) the variables every shell the kernel starts sets
                                             (NAME=VALUE a line, ';' comments); (oodos issue 214) by
                                             default it sets PATH, where the shell looks for a program typed
                                             by name: (OODOS 2.18, oodos issue 291)
                                             PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications
                      /System/Commands/      the commands beyond the built-ins (--command), each NAME there
                      /Applications/         (2.18) the applications, bundles (--app), each NAME there; made
                                             on every card, empty without one, so PATH's entry is a folder
                      (--text)               text files anywhere on it (OOBASIC's licences, the BASIC demos)
                      (--data)               other files anywhere on it, as they are
                      (--folder)             (2.18) a folder anywhere on it, with all in it, as it is (oocc's
                                             System/Library: its headers, libraries and link configs)
                      /System/Fonts/         (--fonts) DIR's folders, a font family each, as tools/mkfonts.py makes
                                             them: each .PSF as it is, each other file (a licence, ABOUT.TXT) a text
    (--file)        anything else for the FAT root: further OOFS images for Startup to mount, say

SYSTEM.OOF is made by oofs's own tools, as S7's volume was: mkfs.oofs (MKFS), then the oofs command (OOFS: cp, mkdir,
settype, flags). (OODOS 2.14, oodos issue 104) Every date they write is one fixed time, so two cards from the same
inputs are the same bytes: the environment's SOURCE_DATE_EPOCH when it is set (the gate's workflow sets it), else EPOCH,
2026-12-04 12:00:00 UTC, the date the cards' FAT files have (tools/mkcard.py); never the clock. The tools take it as
SOURCE_DATE_EPOCH (oofs#8). A --command whose PATH is a folder goes in
as a bundle (copied with all in it, flagged bundle); a file gets the type X816. The shell is X816 too; Startup and
Environment are TEXT. A --text is an ASCII text file put on SYSTEM.OOF at TO (System/Commands/LICENSE.TXT), its
folders made, its lines ended by CR and LF (as OOBASIC wants a program's), its type TEXT. A --data is copied byte for
byte, its folders made, its type what oofs's cp gives it. A --folder is DIR copied to TO with all in it, byte for
byte, in name order, its folders made, each file's type what oofs's cp gives it. An --app is a bundle, a folder, copied to
/Applications/NAME and flagged bundle, as a --command that is a folder is in /System/Commands. --size is SYSTEM.OOF's (default 16M); --sysoof keeps a copy of it.

Making a card from the build: `make -C oodos2 card` (oodos2/Makefile) builds each piece and runs this. Write the
image to an SD card with any raw writer (dd on Linux), or give it to the emulator's slot.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
EPOCH = 1796385600                      # 2026-12-04 12:00:00 UTC: every date on SYSTEM.OOF, unless SOURCE_DATE_EPOCH

STARTUP = """\
; Startup: the commands the shell runs at boot, one a line, before its first prompt.
; A line that starts with ';' is a comment, and so is the rest of a line after a ' ;'.
; Mount another OOFS image from the card as a volume, for example:
;   MOUNT WORK: WORK.OOF
"""

# (OODOS 2.16, oodos issue 212) /System/Environment by default: (oodos issue 214) PATH, and comments.
ENVIRONMENT = """\
; Environment: the variables every shell OODOS starts sets, before Startup runs.
; One NAME=VALUE a line: the value is the rest of the line after '='.
; A line that starts with ';' is a comment, and so is the rest of a line after a ' ;'.
; A name is letters, digits and _, at most 31, not starting with a digit. For example:
;   WORK=WORK:/Projects

; Where the shell looks for a program typed by name, in order: the current folder, the system's commands, then
; the applications.
PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications
"""


def main(argv):
    ap = argparse.ArgumentParser(description="a bootable OODOS 2.x card image")
    ap.add_argument("--mkfs", required=True, help="mkfs.oofs")
    ap.add_argument("--oofs", required=True, help="oofs's command")
    ap.add_argument("--boot", required=True, help="BOOT.BIN, the kernel")
    ap.add_argument("--term", help="TERM.BIN (default: beside --boot's BOOT.BIN, as the kernel's link makes it)")
    ap.add_argument("--oofsbin", required=True, help="OOFS.BIN")
    ap.add_argument("--shell", required=True, help="SHELL.816")
    ap.add_argument("--startup", help="/System/Startup's text (default: comments only)")
    ap.add_argument("--environment", help="/System/Environment's text (default: PATH, and comments)")
    ap.add_argument("--command", action="append", default=[], metavar="NAME=PATH",
                    help="a command for /System/Commands: a .816 file, or a folder (a bundle)")
    ap.add_argument("--text", action="append", default=[], metavar="TO=PATH",
                    help="an ASCII text file for SYSTEM.OOF, at TO, its lines ended by CR LF")
    ap.add_argument("--data", action="append", default=[], metavar="TO=PATH",
                    help="a file for SYSTEM.OOF, at TO, as it is")
    ap.add_argument("--folder", action="append", default=[], metavar="TO=DIR",
                    help="a folder for SYSTEM.OOF, at TO, with all in it, as it is")
    ap.add_argument("--app", action="append", default=[], metavar="NAME=DIR",
                    help="an application for /Applications: a folder (a bundle)")
    ap.add_argument("--fonts", metavar="DIR", help="/System/Fonts's families, a folder each (tools/mkfonts.py)")
    ap.add_argument("--size", default="16M", help="SYSTEM.OOF's size (default 16M)")
    ap.add_argument("--file", action="append", default=[], metavar="NAME=PATH", help="another file for the FAT root")
    ap.add_argument("--sysoof", help="keep SYSTEM.OOF here too")
    ap.add_argument("out", help="the card image")
    a = ap.parse_args(argv)

    with tempfile.TemporaryDirectory() as tmp:
        sysoof = os.path.join(tmp, "SYSTEM.OOF")
        env = dict(os.environ)
        env.setdefault("SOURCE_DATE_EPOCH", str(EPOCH))
        run = lambda *args: subprocess.run(args, check=True, env=env)
        oofs = lambda *args: run(a.oofs, sysoof, *args)
        run(a.mkfs, "-q", "-s", a.size, "-b", "1024", "-n", "2048", "-L", "System", sysoof)
        oofs("mkdir", "-p", "System/Commands")
        oofs("mkdir", "Applications")
        oofs("cp", a.shell, ":System/SHELL.816")
        oofs("settype", "System/SHELL.816", "X816")
        startup = os.path.join(tmp, "Startup")
        if a.startup:
            shutil.copyfile(a.startup, startup)
        else:
            with open(startup, "w", encoding="ascii", newline="\n") as f:
                f.write(STARTUP)
        oofs("cp", startup, ":System/Startup")
        oofs("settype", "System/Startup", "TEXT")
        environment = os.path.join(tmp, "Environment")
        if a.environment:
            shutil.copyfile(a.environment, environment)
        else:
            with open(environment, "w", encoding="ascii", newline="\n") as f:
                f.write(ENVIRONMENT)
        oofs("cp", environment, ":System/Environment")
        oofs("settype", "System/Environment", "TEXT")
        for c in a.command:
            name, path = c.split("=", 1)
            to = "System/Commands/" + name
            if os.path.isdir(path):
                oofs("cp", "-r", path, ":" + to)
                oofs("flags", to, "+bundle")
            else:
                oofs("cp", path, ":" + to)
                oofs("settype", to, "X816")
        for c in a.app:
            name, path = c.split("=", 1)
            if not os.path.isdir(path):
                ap.error(f"--app {c}: not a folder (an application is a bundle)")
            oofs("cp", "-r", path, ":Applications/" + name)
            oofs("flags", "Applications/" + name, "+bundle")
        for c in a.folder:
            to, path = c.split("=", 1)
            if not os.path.isdir(path):
                ap.error(f"--folder {c}: not a folder")
            # (walked in name order, each folder made and each file copied, so the volume is the same bytes whatever
            # order the host's folder lists them in)
            oofs("mkdir", "-p", to)
            for top, dirs, names in os.walk(path):
                dirs.sort()
                rel = os.path.relpath(top, path)
                at = to if rel == "." else to + "/" + rel.replace(os.sep, "/")
                for d in dirs:
                    oofs("mkdir", at + "/" + d)
                for n in sorted(names):
                    oofs("cp", os.path.join(top, n), ":" + at + "/" + n)
        texts, datas = list(a.text), list(a.data)
        if a.fonts:
            for fam in sorted(os.listdir(a.fonts)):
                for name in sorted(os.listdir(os.path.join(a.fonts, fam))):
                    pair = f"System/Fonts/{fam}/{name}={os.path.join(a.fonts, fam, name)}"
                    (datas if name.upper().endswith(".PSF") else texts).append(pair)
        for t in texts:
            to, path = t.split("=", 1)
            lines = open(path, encoding="ascii").read().splitlines()
            text = os.path.join(tmp, "text")
            with open(text, "w", encoding="ascii", newline="") as f:
                f.write("".join(line + "\r\n" for line in lines))
            if os.path.dirname(to):
                oofs("mkdir", "-p", os.path.dirname(to))
            oofs("cp", text, ":" + to)
            oofs("settype", to, "TEXT")
        for d in datas:
            to, path = d.split("=", 1)
            if os.path.dirname(to):
                oofs("mkdir", "-p", os.path.dirname(to))
            oofs("cp", path, ":" + to)
        term = a.term or os.path.join(os.path.dirname(a.boot), "TERM.BIN")
        files = [f"BOOT.BIN={a.boot}", f"TERM.BIN={term}", f"OOFS.BIN={a.oofsbin}", f"SYSTEM.OOF={sysoof}"] + a.file
        run(sys.executable, "-I", os.path.join(HERE, "mkcard.py"), a.out, *files)
        if a.sysoof:
            shutil.copyfile(sysoof, a.sysoof)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
