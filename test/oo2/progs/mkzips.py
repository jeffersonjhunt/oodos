#!/usr/bin/env python3
"""mkzips.py: test_oo2_zip's volume (hw/future/shell-programs.md, section 8, milestone 4): ZIPS.IMG, an OOFS volume
made by mkfs.oofs at a fixed time, its files put on by oofs's own command (oofs cp, flags, settype); and beside it, in
REF, what UNZIP is to make of each archive Python's zipfile made here (the test's oracle).

    python3 -I mkzips.py MKFS OOFS OUT.IMG REF ASM.816 TEXT.md...

On the volume:
    /SRC                     a folder to zip: Notes/ (A.TXT typed TEXT/ttxt, "Café Menu.txt", Old/B.TXT locked and
                             hidden, EMPTY.DAT, NOISE.BIN, 8 KB that won't deflate), and TOOL.APP, a bundle (its
                             COMMAND.816 ASM.816), so a round trip can run it
    /BIG.TXT                 100 KB of text (the User's Guide's), to time
    /PY/PLAIN.ZIP            deflated and stored entries, folders, a UTF-8 name (flagged) and one in code page 437
                             (not flagged), dates of 2021-03-04 05:06:08
    /PY/DESC.ZIP             written to a stream that can't seek, so each entry's CRC and sizes follow its data in a
                             data descriptor
    /PY/MAC.ZIP              as a Mac's Archive Utility makes one: data descriptors, a name decomposed (e and an
                             accent after it), and a __MACOSX folder of AppleDouble files; and a UTF-8 name without
                             the flag for it, as macOS's ditto writes one
    /PY/EVIL.ZIP             paths UNZIP refuses (../, /, a volume's name, a/../../) among two it expands
    /PY/FAR.ZIP              200 KB of text, and matches reaching back 32 KB, deflated by zlib at level 9
    /PY/BAD.ZIP              a stored entry with a byte changed: its CRC is wrong
"""

import io
import os
import random
import shutil
import subprocess
import sys
import zipfile

WHEN = (2021, 3, 4, 5, 6, 8)


def entry(z, name, data, method=zipfile.ZIP_DEFLATED, when=WHEN, system=None, attr=None):
    i = zipfile.ZipInfo(name, when)
    i.compress_type = method
    if system is not None:
        i.create_system = system
    if attr is not None:
        i.external_attr = attr
    z.writestr(i, data)


def unflag(a, name):
    """The archive a with the UTF-8 flag cleared on the entry named name (bytes), in its local and central headers,
    as macOS's ditto writes a UTF-8 name."""
    a = bytearray(a)
    for sig, at in ((b"PK\x03\x04", 26), (b"PK\x01\x02", 28)):
        i = a.find(sig)
        while i >= 0:
            n = int.from_bytes(a[i + at:i + at + 2], "little")
            if a[i + at + (4 if at == 26 else 18):][:n] == name:
                f = 6 if at == 26 else 8
                a[i + f + 1] &= ~0x08 & 0xFF
            i = a.find(sig, i + 4)
    return bytes(a)


class NoSeek(io.RawIOBase):
    """A stream zipfile can't seek: it writes data descriptors."""
    def __init__(self):
        self.b = bytearray()

    def writable(self):
        return True

    def write(self, data):
        self.b += data
        return len(data)


def main():
    mkfs, oofs, out, ref, asm = sys.argv[1:6]
    texts = sys.argv[6:]
    r = random.Random(4)
    text = b"".join(open(t, "rb").read() for t in texts)
    while len(text) < 210_000:
        text += text
    work = out + ".d"
    shutil.rmtree(work, ignore_errors=True)
    shutil.rmtree(ref, ignore_errors=True)
    os.makedirs(work)
    run = lambda *a: subprocess.run(a, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def put(rel, data):
        p = os.path.join(work, rel.replace("/", "_"))
        with open(p, "wb") as f:
            f.write(data)
        return p

    def expect(arch, rel, data):
        p = os.path.join(ref, arch, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f:
            f.write(data)

    # the archives
    archives = {}
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        entry(z, "Docs/", b"")
        entry(z, "Docs/READ.ME", text[:5000])
        entry(z, "Docs/Stored.txt", text[5000:6000], zipfile.ZIP_STORED)
        entry(z, "Docs/Deep/Down/LAST.TXT", text[6000:6100])
        entry(z, "Docs/Résumé.txt", b"in UTF-8\r\n")
        entry(z, "CAF#.TXT", b"code page 437\r\n")
        entry(z, "Empty/", b"")
    a = bytearray(b.getvalue())
    while b"CAF#" in a:                                  # the name in code page 437 (0x82 is e acute), not flagged
        a[a.index(b"CAF#") + 3] = 0x82
    archives["PLAIN.ZIP"] = bytes(a)
    for rel, data in (("Docs/READ.ME", text[:5000]), ("Docs/Stored.txt", text[5000:6000]),
                      ("Docs/Deep/Down/LAST.TXT", text[6000:6100]), ("Docs/Résumé.txt", b"in UTF-8\r\n"),
                      ("CAFé.TXT", b"code page 437\r\n")):
        expect("PLAIN", rel, data)
    os.makedirs(os.path.join(ref, "PLAIN", "Empty"))

    s = NoSeek()
    with zipfile.ZipFile(s, "w") as z:
        for k in range(3):
            entry(z, "D/F%d.TXT" % k, text[k * 7000:(k + 1) * 7000 + k])
            expect("DESC", "D/F%d.TXT" % k, text[k * 7000:(k + 1) * 7000 + k])
    archives["DESC.ZIP"] = bytes(s.b)
    assert zipfile.ZipFile(io.BytesIO(archives["DESC.ZIP"])).infolist()[0].flag_bits & 8

    s = NoSeek()
    with zipfile.ZipFile(s, "w") as z:
        entry(z, "Folder/", b"", system=3, attr=0o40755 << 16)
        entry(z, "Folder/Café.txt", text[:3000], system=3, attr=0o100644 << 16)
        entry(z, "Folder/plain.txt", b"plain\n", system=3, attr=0o100644 << 16)
        entry(z, "__MACOSX/", b"", system=3)
        entry(z, "__MACOSX/Folder/", b"", system=3)
        entry(z, "__MACOSX/Folder/._Café.txt", b"\x00\x05\x16\x07\x00\x02\x00\x00Mac OS X        " + bytes(64),
              system=3)
        entry(z, "Folder/Nai\u0308ve.txt", b"no flag\n", system=3, attr=0o100644 << 16)
    archives["MAC.ZIP"] = unflag(bytes(s.b), "Folder/Nai\u0308ve.txt".encode())
    expect("MAC", "Folder/Café.txt", text[:3000])
    expect("MAC", "Folder/Naïve.txt", b"no flag\n")
    expect("MAC", "Folder/plain.txt", b"plain\n")

    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        entry(z, "OK.TXT", b"ok\r\n")
        entry(z, "../UP.TXT", b"up\r\n")
        entry(z, "/ROOT.TXT", b"root\r\n")
        entry(z, "SYSTEM:X.TXT", b"volume\r\n")
        entry(z, "A/../../B.TXT", b"up twice\r\n")
        entry(z, "A/C.TXT", b"c\r\n")
    archives["EVIL.ZIP"] = b.getvalue()
    expect("EVIL", "OK.TXT", b"ok\r\n")
    expect("EVIL", "A/C.TXT", b"c\r\n")

    noise = bytes(r.getrandbits(8) for _ in range(32_000))
    far = noise + text[:700] + noise + text[:5000]
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w", compresslevel=9) as z:
        entry(z, "LONG.TXT", text[:200_000])
        entry(z, "FAR.BIN", far)
    archives["FAR.ZIP"] = b.getvalue()
    expect("FAR", "LONG.TXT", text[:200_000])
    expect("FAR", "FAR.BIN", far)

    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        entry(z, "GOOD.TXT", b"good\r\n")
        entry(z, "BAD.TXT", b"this one is damaged\r\n", zipfile.ZIP_STORED)
    a = bytearray(b.getvalue())
    a[a.index(b"this one") + 5] ^= 0x20                  # ("ONE": its CRC no longer matches)
    archives["BAD.ZIP"] = bytes(a)

    # the volume
    if os.path.exists(out):
        os.remove(out)
    run(mkfs, "-q", "-s", "2M", "-b", "1024", "-n", "2048", "-L", "Zips", "-T", "2026-12-04T12:00:00", out)
    for d in ("SRC", "SRC/Notes", "SRC/Notes/Old", "SRC/TOOL.APP", "PY"):
        run(oofs, out, "mkdir", ":/" + d)
    files = {
        "SRC/Notes/A.TXT": text[10_000:13_000],
        "SRC/Notes/Café Menu.txt": "Crème brûlée, 4.50\r\n".encode("latin-1"),
        "SRC/Notes/Old/B.TXT": text[20_000:20_400],
        "SRC/Notes/EMPTY.DAT": b"",
        "SRC/Notes/NOISE.BIN": bytes(r.getrandbits(8) for _ in range(8192)),
        "SRC/TOOL.APP/COMMAND.816": open(asm, "rb").read(),
        "SRC/TOOL.APP/INFO": b"a bundle\r\n",
        "BIG.TXT": text[:100_000],
    }
    for name, data in archives.items():
        files["PY/" + name] = data
    for rel, data in files.items():
        run(oofs, out, "cp", put(rel, data), ":/" + rel)
    run(oofs, out, "settype", ":/SRC/Notes/A.TXT", "TEXT", "ttxt")
    run(oofs, out, "flags", ":/SRC/Notes/Old/B.TXT", "+locked", "+hidden")
    run(oofs, out, "flags", ":/SRC/TOOL.APP", "+bundle")
    run(oofs, out, "settype", ":/SRC/TOOL.APP/COMMAND.816", "X816")
    shutil.rmtree(work)


if __name__ == "__main__":
    main()
