#!/usr/bin/env python3
"""dflat_cmpfiles.py: test_oo2_dflat's files for EDIT's Compare (hw/future/dflat-compare.md, milestone B), written
into a folder:

    python3 -I test/oo2/dflat_cmpfiles.py OUT

- cmpa.txt and cmpb.txt, 60 lines each: b is a with line 5 changed, a line put in after line 20 and line 40 taken out,
  and line 50 in other case and spacing (the same under Ignore case and Ignore blanks);
- base.txt, 2,000 distinct lines of some 20 bytes, and c10.txt, c100.txt and alt.txt, the same with 10 lines, 100
  lines and every other line changed, for the time a compare takes;
- big1.txt and big2.txt, 1,920 lines of 32 bytes (61,440 bytes), the second with 96 changed;
- and for EDIT's limit on a file, 64,000 bytes: size61440.txt, size61441.txt, size63999.txt, size64000.txt and
  size64001.txt, of those sizes, lines of 64 bytes ended by CR LF, numbered (so that one dropped or cut shows), the last
  line shorter; and tabsover.txt, 1,000 lines of 40 tabs and a letter (43,000 bytes), over what EDIT's window holds,
  65,000 bytes, once its tabs are expanded at any width from 2;
- and for EDIT's soft wrap (oodos#11): wrapa.txt and wrapb.txt, 60 lines, every fourth long enough to fold, b with
  line 9 made longer (more rows) and line 30 changed; and long.txt, 60 lines of some 200 bytes, a screen of folded
  lines for the time a redraw takes.
"""
import os
import sys


def write(path, lines):
    with open(path, "w", newline="\n") as f:
        f.write("".join(l + "\n" for l in lines))


def sized(n):
    """n bytes of numbered lines of 64 bytes, CR LF ended, the last of 2-65 bytes."""
    k = (n - 2) // 64
    lines = [("Line %05d of a file at EDIT's limit, loaded whole, saved as it was" % (i + 1))[:62] + "\r\n"
             for i in range(k)]
    rest = n - 64 * k
    lines.append(("Last line, %d bytes into the file" % n).ljust(rest - 2, ".")[:rest - 2] + "\r\n")
    data = "".join(lines).encode("ascii")
    assert len(data) == n
    return data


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

    def long_line(i, words):
        return "Line %d is long: " % i + " ".join("w%d-%d" % (i, j) for j in range(words))
    wa = [long_line(i + 1, 20) if i % 4 == 0 else "Line %d of the wrap texts." % (i + 1) for i in range(60)]
    wb = list(wa)
    wb[8] = long_line(9, 40)
    wb[29] = "Line 30 was changed here."
    write(os.path.join(out, "wrapa.txt"), wa)
    write(os.path.join(out, "wrapb.txt"), wb)
    write(os.path.join(out, "long.txt"), [long_line(i + 1, 30) for i in range(60)])

    for n in (61440, 61441, 63999, 64000, 64001):
        with open(os.path.join(out, "size%d.txt" % n), "wb") as f:
            f.write(sized(n))
    with open(os.path.join(out, "tabsover.txt"), "wb") as f:
        f.write(b"".join(b"\t" * 40 + b"A\r\n" for _ in range(1000)))


if __name__ == "__main__":
    main()
