#!/usr/bin/env python3
"""dflat_cmpfiles.py: test_oo2_dflat's files for EDIT's Compare (hw/future/dflat-compare.md, milestone B), written
into a folder:

    python3 -I test/oo2/dflat_cmpfiles.py OUT

- cmpa.txt and cmpb.txt, 60 lines each: b is a with line 5 changed, a line put in after line 20 and line 40 taken out,
  and line 50 in other case and spacing (the same under Ignore case and Ignore blanks);
- base.txt, 2,000 distinct lines of some 20 bytes, and c10.txt, c100.txt and alt.txt, the same with 10 lines, 100
  lines and every other line changed, for the time a compare takes;
- big1.txt and big2.txt, 1,920 lines of 32 bytes (61,440 bytes, the most EDIT loads whole), the second with 96
  changed.
"""
import os
import sys


def write(path, lines):
    with open(path, "w", newline="\n") as f:
        f.write("".join(l + "\n" for l in lines))


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    a = ["Line %d of the first text." % (i + 1) for i in range(60)]
    b = list(a)
    b[4] = "Line 5 was changed here."
    b[49] = "LINE  50 OF THE  FIRST TEXT."
    del b[39]
    b.insert(20, "A line put in after line 20.")
    write(os.path.join(out, "cmpa.txt"), a)
    write(os.path.join(out, "cmpb.txt"), b)

    base = ["Line %04d is here." % (i + 1) for i in range(2000)]
    write(os.path.join(out, "base.txt"), base)
    for name, every in (("c10.txt", 200), ("c100.txt", 20), ("alt.txt", 2)):
        write(os.path.join(out, name),
              ["Line %04d changed." % (i + 1) if i % every == every // 2 else l for i, l in enumerate(base)])
    big = ["Line %04d of two full texts, ok" % (i + 1) for i in range(1920)]
    write(os.path.join(out, "big1.txt"), big)
    write(os.path.join(out, "big2.txt"),
          ["Line %04d of two full texts, NO" % (i + 1) if i % 20 == 10 else l for i, l in enumerate(big)])


if __name__ == "__main__":
    main()
