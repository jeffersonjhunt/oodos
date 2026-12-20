#!/usr/bin/env python3
"""ooap_names.py: (OODOS 2.15, oodos issue 13) the OO-AP's names the kernel builds with, held to the vendored ooap.inc.

    python3 -I tools/ooap_names.py

The kernel can't include oodos2/ooap/ooap.inc (the headers of the ooap release oodos2/ooap.pin names, vendored by
ooap's make_vendor.py) while oo2/backplane.inc still defines the OO-AP's names by hand: ca65 would refuse each name
defined twice. Until oo-2's APO3 has backplane.inc include ooap.inc, this checks them name by name:

  - every OOAP_ name in oo2/backplane.inc and in oodos2/kernel/ooap.s (the few the kernel needs that backplane.inc
    doesn't have) is in ooap.inc with the same value, or is one of the machine's names ooap.inc names in a comment
    (OOAP_ID, OOAP_ID_V1, OOAP_DEVICE) with the value it says; OOAP itself is the module's block, $F85000;
  - ooap.s's AP_HOSTMAJ and AP_HOSTMIN, the host contract the kernel takes a card at, are the pin's `host` line.

Exit 1, naming each difference. When APO3 lands, backplane.inc includes ooap.inc and this goes (the plan's section 5).
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VENDORED = os.path.join(ROOT, "oodos2", "ooap", "ooap.inc")
BACKPLANE = os.path.join(ROOT, "oo2", "backplane.inc")
KERNEL = os.path.join(ROOT, "oodos2", "kernel", "ooap.s")
PIN = os.path.join(ROOT, "oodos2", "ooap.pin")
OOAP = 0xF85000                       # the module's block: module 5 of the I/O region at $F80000

ASSIGN = re.compile(r"^([A-Z_][A-Z0-9_]*)\s*=\s*([^;]+?)\s*(?:;.*)?$")
MACHINE = re.compile(r"^;\s*(OOAP_[A-Z0-9_]*)\s*=\s*([^:]+?):\s*the machine's name")


def value(expr, names):
    """A number ($hex, decimal), a name already defined, or a sum of them; None if it is something else."""
    total = 0
    for term in expr.split("+"):
        term = term.strip()
        if term.startswith("$"):
            total += int(term[1:], 16)
        elif term.isdigit():
            total += int(term)
        elif term in names:
            total += names[term]
        else:
            return None
    return total


def assignments(path, seed=None):
    """The NAME = value lines of a ca65 file, each evaluated as value() can; the names in order."""
    names = dict(seed or {})
    out = {}
    with open(path, encoding="ascii") as f:
        for line in f:
            m = ASSIGN.match(line)
            if m:
                v = value(m.group(2), names)
                if v is not None:
                    names[m.group(1)] = v
                    out[m.group(1)] = v
    return out


def main():
    problems = []
    vendored = assignments(VENDORED, {"OOAP": OOAP})
    with open(VENDORED, encoding="ascii") as f:
        for line in f:
            m = MACHINE.match(line)
            if m:
                v = value(m.group(2), {"OOAP": OOAP})
                if v is not None:
                    vendored[m.group(1)] = v
    if not vendored:
        problems.append(f"{VENDORED}: no names")
    ours = {}
    for path, seed in ((BACKPLANE, {"IO_BASE": 0xF80000}), (KERNEL, {"OOAP": OOAP})):
        for name, v in assignments(path, seed).items():
            if name.startswith("OOAP"):
                ours.setdefault(name, []).append((os.path.relpath(path, ROOT), v))
    if ours.get("OOAP", [(None, OOAP)])[0][1] != OOAP:
        problems.append(f"OOAP is ${ours['OOAP'][0][1]:X} in {ours['OOAP'][0][0]}, not ${OOAP:X}")
    checked = 0
    for name, where in sorted(ours.items()):
        if name == "OOAP":
            continue
        for path, v in where:
            if name not in vendored:
                problems.append(f"{path}: {name} isn't in the vendored ooap.inc")
            elif vendored[name] != v:
                problems.append(f"{path}: {name} is ${v:X}, the vendored ooap.inc's ${vendored[name]:X}")
            checked += 1
    kernel = assignments(KERNEL, {"OOAP": OOAP})
    host = None
    with open(PIN, encoding="ascii") as f:
        for line in f:
            parts = line.split("#", 1)[0].split()
            if len(parts) == 2 and parts[0] == "host":
                host = parts[1]
    if host is None or not re.fullmatch(r"\d+\.\d+", host):
        problems.append(f"{PIN}: no host line major.minor")
    elif (kernel.get("AP_HOSTMAJ"), kernel.get("AP_HOSTMIN")) != tuple(int(x) for x in host.split(".")):
        problems.append(f"ooap.s's AP_HOSTMAJ.AP_HOSTMIN is {kernel.get('AP_HOSTMAJ')}.{kernel.get('AP_HOSTMIN')}, "
                        f"the pin's host {host}")
    for p in problems:
        print(f"ooap_names: {p}")
    if problems:
        return 1
    print(f"ooap_names: {checked} names held to the vendored ooap.inc, the host contract {host} the pin's: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
