#!/usr/bin/env python3
"""dpcall.py: vbcc's 65816 assembly with its calls through a pointer made to read the pointer through D.

    python3 -I dpcall.py IN.s OUT.s

vbcc (D2) calls through a function pointer by `JSL` to a local stub holding `JMP [btmp3]` (JML [abs], opcode $DC):
an absolute indirect in bank 0, which reads the pointer at btmp3's link address, not where the direct page has put
it. OODOS gives each program its direct page from the bank 0 pool at run time (hw/future/s4-oscall.md, PROPOSED),
so the link address is never right. Each such stub becomes one that reads the pointer through D and jumps by RTL,
keeping A and X (a call's arguments); Y, which vbcc never passes anything in, carries A meanwhile. A file with no
such stub is copied as it is. Exit 1 on a `JMP [` it can't read.
"""

import re
import sys

STUB = re.compile(r"^(\s*)jmp\s*\[\s*([A-Za-z_.][\w.]*(?:\+\d+)?)\s*\]\s*$", re.IGNORECASE)
ANY = re.compile(r"^\s*jmp\s*\[", re.IGNORECASE)


def through_d(indent, ptr):
    """The pointer's 24 bits at ptr (direct page), as an RTL's return address: its bank, then its address - 1."""
    return [f"{indent}tay",
            f"{indent}sep\t#32",
            f"{indent}lda\t{ptr}+2",
            f"{indent}pha",
            f"{indent}rep\t#32",
            f"{indent}lda\t{ptr}",
            f"{indent}dec\ta",
            f"{indent}pha",
            f"{indent}tya",
            f"{indent}rtl"]


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().split("\n\n")[1].strip(), file=sys.stderr)
        return 2
    out, n = [], 0
    with open(sys.argv[1], encoding="ascii") as f:
        for no, line in enumerate(f.read().split("\n"), 1):
            m = STUB.match(line)
            if m:
                out += through_d(m.group(1) or "\t", m.group(2))
                n += 1
            elif ANY.match(line):
                print(f"{sys.argv[1]}:{no}: a JMP [ dpcall.py can't read: {line.strip()}", file=sys.stderr)
                return 1
            else:
                out.append(line)
    with open(sys.argv[2], "w", encoding="ascii") as f:
        f.write("\n".join(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
