#!/usr/bin/env python3
"""zip_host.py: oodos2/cmds's DEFLATE (deflate.c, inflate.c, zcore.c), built on the host as zhost, against Python's
zlib, the test oracle (hw/future/shell-programs.md, section 8, milestone 4): each input compressed by ours and expanded
by zlib, and compressed by zlib (its levels, window sizes and strategies) and expanded by ours, byte for byte, with the
CRC-32 and lengths ours says checked against zlib's. Then the sizes ours makes against zlib's level 6, reported, not
pinned. Run by test_oo2_zip.

    python3 -I zip_host.py ZHOST SCRATCH [FILE...]      (FILE: more inputs, the test's built programs say)
"""

import os
import random
import subprocess
import sys
import zlib


def corpus(files):
    r = random.Random(1951)
    words = ("the a of to and in is it that for on was with as by at this from or be are an which have one had not "
             "but what all were when we there can file folder volume card program shell basic print goto next").split()
    text = []
    while sum(len(w) + 1 for w in text) < 100_000:
        text.append(r.choice(words) + ("\n" if r.random() < 0.08 else ""))
    text = " ".join(text).encode()
    noise = bytes(r.getrandbits(8) for _ in range(40_000))
    far = noise[:32_000] + b"-" * 700 + noise[:32_000]          # a match 32,700 back
    farthest = noise[:32_768 - 3] + b"xyz" + noise[:300]       # back the whole 32 KB
    c = {
        "empty": b"",
        "one byte": b"A",
        "two bytes": b"AB",
        "three same": b"aaa",
        "258 same": b"z" * 258,
        "259 same": b"z" * 259,
        "zeros 200 KB": bytes(200_000),
        "ab repeated": b"ab" * 70_000,
        "incompressible 100 KB": bytes(r.getrandbits(8) for _ in range(100_000)),
        "text 100 KB": text,
        "text then noise": text[:30_000] + noise[:20_000] + text[:30_000],
        "32 KB back": far,
        "32 KB back exactly": farthest,
        "every byte": bytes(range(256)) * 300,
        "short runs": b"".join(bytes([r.randrange(4)]) * r.randrange(1, 9) for _ in range(30_000)),
        "a 64 KB ring's turn": text[:66_000] + text[:5_000],
    }
    for f in files:
        with open(f, "rb") as h:
            c[os.path.basename(f)] = h.read()
    return c


def run(zhost, mode, data, scratch):
    src, dst = os.path.join(scratch, "in"), os.path.join(scratch, "out")
    with open(src, "wb") as f:
        f.write(data)
    p = subprocess.run([zhost, mode, src, dst], capture_output=True, text=True)
    with open(dst, "rb") as f:
        return p.returncode, p.stdout.split(), f.read()


def raw(data, level=6, wbits=15, mem=8, strategy=zlib.Z_DEFAULT_STRATEGY):
    c = zlib.compressobj(level, zlib.DEFLATED, -wbits, mem, strategy)
    return c.compress(data) + c.flush()


def main():
    zhost, scratch = sys.argv[1:3]
    os.makedirs(scratch, exist_ok=True)
    failed = 0
    sizes = []

    def bad(what):
        nonlocal failed
        failed += 1
        print("  FAIL:", what)

    for name, data in corpus(sys.argv[3:]).items():
        crc, n = "%08x" % zlib.crc32(data), str(len(data))
        # ours, expanded by zlib
        code, said, ours = run(zhost, "deflate", data, scratch)
        if code or said[:2] != [crc, n] or said[2] != str(len(ours)):
            bad("%s: our deflate said %s (code %d), not %s %s %d" % (name, said, code, crc, n, len(ours)))
            continue
        d = zlib.decompressobj(-15)
        try:
            back = d.decompress(ours) + d.flush()
        except zlib.error as e:
            bad("%s: zlib can't expand ours: %s" % (name, e))
            continue
        if back != data or not d.eof or d.unused_data:
            bad("%s: zlib expanded ours to %d bytes, not the %d (end %s, %d after)" %
                (name, len(back), len(data), d.eof, len(d.unused_data)))
        # ours, expanded by ours
        code, said, back = run(zhost, "inflate", ours, scratch)
        if code or said != [crc, n] or back != data:
            bad("%s: our inflate of ours said %s (code %d)" % (name, said, code))
        # zlib's, expanded by ours
        for level, wbits, mem, strategy in ((0, 15, 8, 0), (1, 15, 8, 0), (6, 15, 8, 0), (9, 15, 9, 0),
                                            (6, 9, 1, 0), (9, 12, 8, 0), (6, 15, 8, zlib.Z_HUFFMAN_ONLY),
                                            (6, 15, 8, zlib.Z_RLE), (6, 15, 8, zlib.Z_FIXED),
                                            (6, 15, 8, zlib.Z_FILTERED)):
            theirs = raw(data, level, wbits, mem, strategy)
            code, said, back = run(zhost, "inflate", theirs, scratch)
            if code or said != [crc, n] or back != data:
                bad("%s: our inflate of zlib's (level %d, window %d, memory %d, strategy %d) said %s (code %d), "
                    "%d bytes" % (name, level, wbits, mem, strategy, said, code, len(back)))
        sizes.append((name, len(data), len(ours), len(raw(data, 6))))

    # Damaged and cut-off streams: refused (error 1 or 2), never a crash or a loop.
    data = corpus([])["text 100 KB"]
    good = raw(data, 6)
    for cut in (1, 2, 10, len(good) // 2, len(good) - 1):
        code, said, _ = run(zhost, "inflate", good[:cut], scratch)
        if code != 1 or said not in (["error", "1"], ["error", "2"]):
            bad("zlib's stream cut to %d bytes: ours said %s (code %d)" % (cut, said, code))
    for bad_block in (b"\x07", b"\xff" * 64):          # a block of type 3; a dynamic header out of range
        code, said, _ = run(zhost, "inflate", bad_block, scratch)
        if code != 1 or said != ["error", "1"]:
            bad("a damaged stream %r: ours said %s (code %d)" % (bad_block[:4], said, code))
    r = random.Random(7)
    for i in range(40):                                  # bytes changed at random: an error, or bytes out (no CRC here)
        b = bytearray(good)
        for _ in range(r.randrange(1, 4)):
            b[r.randrange(len(b))] ^= 1 << r.randrange(8)
        code, said, _ = run(zhost, "inflate", bytes(b), scratch)
        if code not in (0, 1):
            bad("a stream with bits changed (%d): ours ended with code %d" % (i, code))

    print("sizes (bytes: the input, ours, zlib level 6):")
    for name, n, ours, theirs in sizes:
        print("  %-24s %8d %8d %8d  %s" % (name, n, ours, theirs,
                                           "%.1f%% of zlib's" % (100.0 * ours / theirs) if theirs else ""))
    print("zip_host: %s" % ("%d failed" % failed if failed else "all passed"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
