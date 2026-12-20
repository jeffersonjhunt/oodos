#!/usr/bin/env python3
"""cardsum.py: (OODOS 2.14, oodos issue 104) the card repeats. Runs tools/mksyscard.py twice with the same arguments,
each into a fresh folder of its own, and compares the two images by sha256: equal, or it fails, saying both.

    python3 -I test/oo2/cardsum.py PYTHON MKSYSCARD ARG...      # ARG: mksyscard.py's, without OUT.IMG

The first run has no SOURCE_DATE_EPOCH (the caller's taken out), as a card made by hand with `make -C oodos2 card`;
the second has it set to mksyscard.py's own EPOCH, read from the script, as tools/gate.sh's runs have it. A card dated
by the clock can't match: two runs a moment apart could fall in one of OOFS's two-second steps and match by chance,
but not a run on the clock and one on a fixed date. Only the images' bytes are compared, never a date.
"""
import hashlib
import os
import re
import subprocess
import sys
import tempfile


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def main(argv):
    if len(argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    python, mksyscard, args = argv[0], argv[1], argv[2:]
    with open(mksyscard, encoding="utf-8") as f:
        epoch = re.search(r"^EPOCH = (\d+)", f.read(), re.M).group(1)
    env = {k: v for k, v in os.environ.items() if k != "SOURCE_DATE_EPOCH"}
    sums = []
    for n in (1, 2):
        if n == 2:
            env["SOURCE_DATE_EPOCH"] = epoch
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, f"card{n}.img")
            subprocess.run([python, "-I", mksyscard, *args, out], check=True, env=env, stdout=subprocess.DEVNULL)
            sums.append(sha256(out))
    print(f"build 1 (no SOURCE_DATE_EPOCH): {sums[0]}\nbuild 2 (SOURCE_DATE_EPOCH={epoch}): {sums[1]}")
    if sums[0] != sums[1]:
        print("cardsum: FAILED: two builds of the same card differ")
        return 1
    print("cardsum: OK: the two builds are the same bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
