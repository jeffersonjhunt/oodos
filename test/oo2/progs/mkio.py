#!/usr/bin/env python3
"""mkio.py: (P5, hw/future/sched.md's tests) IO.IMG, test_oo2_io's volume: an OOFS volume of 2 MB made by mkfs.oofs at
a fixed time, with two files of fstest.c's pattern (byte p of seed s is (7p + 13s + p / 256) mod 256) copied on by
oofs's own command (oofs cp): SRC1.BIN of seed 1 and SRC2.BIN of seed 2, each SIZE bytes, larger than the kernel's
sector cache, so that reading them reaches the card.

    python3 -I mkio.py MKFS OOFS OUT.IMG SCRATCH SIZE
"""

import os
import subprocess
import sys


def pattern(size, seed):
    return bytes((7 * p + 13 * seed + (p >> 8)) & 255 for p in range(size))


def main():
    mkfs, oofs, out, scratch, size = sys.argv[1:6]
    size = int(size)
    os.makedirs(scratch, exist_ok=True)
    if os.path.exists(out):
        os.remove(out)
    run = lambda *a: subprocess.run(a, check=True)
    run(mkfs, "-q", "-s", "2M", "-b", "1024", "-n", "2048", "-L", "IO", "-T", "2026-12-07T12:00:00", out)
    for seed in (1, 2):
        path = os.path.join(scratch, "SRC%d.BIN" % seed)
        with open(path, "wb") as f:
            f.write(pattern(size, seed))
        run(oofs, out, "cp", path, ":SRC%d.BIN" % seed)


if __name__ == "__main__":
    main()
