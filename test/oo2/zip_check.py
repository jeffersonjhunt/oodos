#!/usr/bin/env python3
"""zip_check.py: what ZIP and UNZIP wrote on the OO-2, read back from the volume by oofs and checked with Python's
zipfile, the test oracle (hw/future/shell-programs.md, section 8, milestone 4). Run by test_oo2_zip on ZIPS.IMG as the
OO-2 left it. Each mode says what it found wrong, and ends with "zip_check: ok" or "zip_check: N wrong" (exit 1).

    zip_check.py archive OOFS IMG ARCHIVE FOLDER SCRATCH
        ARCHIVE (a path on the volume, ":/OUT.ZIP") read by zipfile: every entry's bytes against FOLDER's (on the
        volume; the archive holds FOLDER's last name first), its CRC (testzip), its date against the file's modified
        date, the UTF-8 flag on a name with a character from 0x80 up and only then, "version made by" MS-DOS 2.0, the
        MS-DOS attributes, and our extra field (0x4F4F: version 1, the type, creator and flags oofs info says); and
        every file and folder under FOLDER in it
    zip_check.py tree OOFS IMG A B SCRATCH
        the folders A and B on the volume the same: names, bytes, and each entry's type, creator, flags and modified date
        (to the even second, as ZIP keeps it)
    zip_check.py ref OOFS IMG FOLDER REF SCRATCH
        FOLDER on the volume holds what the host's folder REF does, name for name and byte for byte, and no more
"""

import os
import shutil
import subprocess
import sys
import zipfile

FLAGS = {"locked": 1, "hidden": 2, "system": 4, "bundle": 8, "customicon": 16, "archived": 32}
wrong = 0


def bad(what):
    global wrong
    wrong += 1
    print("  WRONG:", what)


def oofs(tool, img, *args):
    return subprocess.run([tool, img] + list(args), check=True, capture_output=True, text=True).stdout


def fetch(tool, img, path, to):
    if os.path.exists(to):
        shutil.rmtree(to) if os.path.isdir(to) else os.remove(to)
    oofs(tool, img, "cp", "-r", path, to)


def info(tool, img, path):
    d = {}
    for line in oofs(tool, img, "info", path).splitlines():
        k, _, v = line.partition(" ")
        d[k] = v.strip()
    code = lambda v: b"\0\0\0\0" if v == "none" else v.strip("'").encode("latin-1").ljust(4)
    flags = 0 if d["flags"] in ("none", "-") else sum(FLAGS[f] for f in d["flags"].split(","))
    return {"type": code(d["type"]), "creator": code(d["creator"]), "flags": flags, "modified": d["modified"],
            "kind": d["kind"]}


def fat(when):
    """A date as ZIP keeps it (the MS-DOS form): to the even second below."""
    return when[:-2] + "%02d" % (int(when[-2:]) & ~1) if when not in ("none", "-") else when


def walk(top):
    """Every file and folder below top, as paths relative to it ("/" between, folders ending in "/")."""
    out = []
    for root, dirs, files in os.walk(top):
        rel = os.path.relpath(root, top)
        rel = "" if rel == "." else rel.replace(os.sep, "/") + "/"
        out += [rel + d + "/" for d in dirs] + [rel + f for f in files]
    return sorted(out)


def oo_field(extra):
    i = 0
    while i + 4 <= len(extra):
        tag, n = int.from_bytes(extra[i:i + 2], "little"), int.from_bytes(extra[i + 2:i + 4], "little")
        if tag == 0x4F4F:
            return extra[i + 4:i + 4 + n]
        i += 4 + n
    return None


def archive(tool, img, arch, folder, scratch):
    os.makedirs(scratch, exist_ok=True)
    a, src = os.path.join(scratch, "a.zip"), os.path.join(scratch, "src")
    fetch(tool, img, arch, a)
    fetch(tool, img, folder, src)
    top = folder.rstrip("/").split("/")[-1] + "/"
    z = zipfile.ZipFile(a)
    if z.testzip() is not None:
        bad("testzip: %s's CRC is wrong" % z.testzip())
    names = []
    for i in z.infolist():
        names.append(i.filename)
        if not i.filename.startswith(top):
            bad("%s: not under %s" % (i.filename, top))
            continue
        rel = i.filename[len(top):]
        vpath = folder.rstrip("/") + "/" + rel.rstrip("/")
        wide = any(ord(c) > 127 for c in i.filename)
        if bool(i.flag_bits & 0x800) != wide:
            bad("%s: the UTF-8 flag is %s" % (i.filename, "set" if i.flag_bits & 0x800 else "clear"))
        if i.create_system != 0 or i.create_version != 20:
            bad("%s: made by system %d, version %d" % (i.filename, i.create_system, i.create_version))
        m = info(tool, img, vpath if rel else folder)
        if i.is_dir() != (m["kind"] == "folder"):
            bad("%s: a folder in one, not the other" % i.filename)
        elif not i.is_dir():
            with open(os.path.join(src, rel), "rb") as f:
                if z.read(i) != f.read():
                    bad("%s: its bytes" % i.filename)
        when = "%04d-%02d-%02d %02d:%02d:%02d" % i.date_time
        if when != fat(m["modified"]):
            bad("%s: dated %s, modified %s" % (i.filename, when, m["modified"]))
        oo = oo_field(i.extra)
        want = bytes([1]) + m["type"] + m["creator"] + m["flags"].to_bytes(2, "little")
        if oo is None:
            bad("%s: no 0x4F4F field" % i.filename)
        elif oo != (want if m["kind"] == "file" else bytes([1]) + bytes(8) + m["flags"].to_bytes(2, "little")):
            bad("%s: its 0x4F4F field %s, not %s" % (i.filename, oo.hex(), want.hex()))
        attr = i.external_attr & 0xFF
        dos = (1 if m["flags"] & 1 else 0) | (2 if m["flags"] & 2 else 0) | (4 if m["flags"] & 4 else 0) | \
              (0x10 if m["kind"] == "folder" else 0) | (0x20 if m["flags"] & 32 else 0)
        if attr != dos:
            bad("%s: MS-DOS attributes %02x, not %02x" % (i.filename, attr, dos))
    for rel in walk(src):
        if top + rel not in names:
            bad("%s%s: not in the archive" % (top, rel))
    print("archive: %d entries read" % len(names))


def tree(tool, img, a, b, scratch):
    os.makedirs(scratch, exist_ok=True)
    ha, hb = os.path.join(scratch, "ta"), os.path.join(scratch, "tb")
    fetch(tool, img, a, ha)
    fetch(tool, img, b, hb)
    la, lb = walk(ha), walk(hb)
    if la != lb:
        bad("the trees differ: %s against %s" % (sorted(set(la) - set(lb)), sorted(set(lb) - set(la))))
    for rel in sorted(set(la) & set(lb)):
        if not rel.endswith("/"):
            with open(os.path.join(ha, rel), "rb") as f, open(os.path.join(hb, rel), "rb") as g:
                if f.read() != g.read():
                    bad("%s: its bytes" % rel)
        ma, mb = info(tool, img, a + "/" + rel.rstrip("/")), info(tool, img, b + "/" + rel.rstrip("/"))
        ma["modified"], mb["modified"] = fat(ma["modified"]), fat(mb["modified"])
        for k in ("type", "creator", "flags", "modified"):
            if ma[k] != mb[k]:
                bad("%s: its %s, %r against %r" % (rel, k, ma[k], mb[k]))
    print("tree: %d entries compared" % len(la))


def ref(tool, img, folder, refdir, scratch):
    os.makedirs(scratch, exist_ok=True)
    h = os.path.join(scratch, "ref")
    fetch(tool, img, folder, h)
    got, want = walk(h), walk(refdir)
    if got != want:
        bad("%s holds %s more, %s fewer" % (folder, sorted(set(got) - set(want)), sorted(set(want) - set(got))))
    for rel in sorted(set(got) & set(want)):
        if not rel.endswith("/"):
            with open(os.path.join(h, rel), "rb") as f, open(os.path.join(refdir, rel), "rb") as g:
                if f.read() != g.read():
                    bad("%s: its bytes" % rel)
    print("ref: %d entries compared" % len(want))


def main():
    mode, tool, img = sys.argv[1:4]
    {"archive": archive, "tree": tree, "ref": ref}[mode](tool, img, *sys.argv[4:])
    print("zip_check: %s" % ("%d wrong" % wrong if wrong else "ok"))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
