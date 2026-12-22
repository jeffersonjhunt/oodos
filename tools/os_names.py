#!/usr/bin/env python3
"""os_names.py: OODOS 2.x's system call names, os.inc (ca65) and os.h (C), held together.

    python3 -I tools/os_names.py

oodos2/include/os.inc is the system call's names for ca65 programs and the kernel; oodos2/include/os.h is the same
for C (hw/future/s4-oscall.md; D9: "a generated copy ... in the other syntax, made by a script and checked"). Each
is written by hand, so this checks them: every function number, group, interface version, error code and OSVF_ flag
(names starting OS_, CON_, CNM_, E_, OSVF_, S12f's memory group's MEM_ and MAF_, S6's file group's FS_ and its flags'
FSM_, FSO_, FSS_, FSK_, FSF_, FSW_ and FSV_, S7's process group's PROC_ and PW_ (P8: SIF_; (OODOS 2.14) the environment's limits, ENV_), S12b's video group's VID_ and its
values' VFMT_, VSF_, VLT_, VCF_, VLW_, VLF_, VDW_, VDF_, VIF_, VOP_ and (OODOS 2.15) VFE_, S12c's sound group's SND_ and its values'
SNF_, SOP_, STF_, SMF_, SSRC_ and SNR_, S12e's sound events' SEV_, and S12a's device groups' IN_, INK_, INO_, IEK_,
IEF_, IRF_, ISF_, ICW_, ICC_, TM_, SIO_, SRF_, SSE_ and SSF_, (OODOS 2.10) OS_CARDS's flags' CDF_, and (OODOS 2.14) the debug group's DBG_, (OODOS 2.15)
the OO-AP group's AP_, APM_ and APF_, but OS_CALL and the include guard) is in both, with the same value. The
layouts (OSV_, S12f's MAB_ and MIB_, the video blocks' VIN_, VSB_ and the rest, the sound blocks' SNI_, SNL_ and SNC_,
S12e's VFB_ and IES_, and the OO-AP's APB_) aren't compared: os.h has them as structs, and the C programs' tests read
them.
Exit 1, naming each difference.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INC = os.path.join(ROOT, "oodos2", "include", "os.inc")
HDR = os.path.join(ROOT, "oodos2", "include", "os.h")
NAME = re.compile(r"^(OS_|CDF_|CON_|CNM_|MEM_|MAF_|E_|OSVF_|FS[MOSKFWV]?_|PROC_|PWF?_|ENV_|FNT_|FNF_|FHF_|DBG_|PL[SF]_|SIF_|IN[KO]?_|IE[KF]_|IRF_|ISF_|ICW_|ICC_|TM_|SIO_|SRF_|SS[EF]_|AP_|AP[MF]_|VID_|VFMT_|VSF_|VLT_|VCF_|VLW_|VLF_|VDW_|VDF_|VIF_|VFE_|VOP_|SND_|SNF_|SOP_|STF_|SMF_|SSRC_|SNR_|SEV_)")
SKIP = {"OS_CALL", "OS_INC"}


def number(text):
    text = text.strip()
    if text.startswith("$"):
        return int(text[1:], 16)
    m = re.match(r"^(0x[0-9A-Fa-f]+|\d+)[uU]?$", text)
    return int(m.group(1), 0) if m else None


def inc_names():
    out = {}
    with open(INC, encoding="ascii") as f:
        for line in f:
            m = re.match(r"^([A-Z_][A-Z0-9_]*)\s*=\s*([^;]+?)\s*(?:;.*)?$", line)
            if m and NAME.match(m.group(1)) and m.group(1) not in SKIP:
                out[m.group(1)] = number(m.group(2))
    return out


def h_names():
    out = {}
    with open(HDR, encoding="ascii") as f:
        for line in f:
            m = re.match(r"^#define\s+([A-Z_][A-Z0-9_]*)\s+(\S+)", line)
            if m and NAME.match(m.group(1)):
                out[m.group(1)] = number(m.group(2))
    return out


def main():
    inc, h = inc_names(), h_names()
    bad = []
    for name in sorted(set(inc) | set(h)):
        if name not in h:
            bad.append(f"{name}: in os.inc, not os.h")
        elif name not in inc:
            bad.append(f"{name}: in os.h, not os.inc")
        elif inc[name] is None or h[name] is None:
            bad.append(f"{name}: a value os_names.py can't read")
        elif inc[name] != h[name]:
            bad.append(f"{name}: os.inc ${inc[name]:04X}, os.h ${h[name]:04X}")
    if not inc:
        bad.append("os.inc: no names read")
    for b in bad:
        print(f"FAIL {b}")
    print(f"os_names: {len(inc)} names in os.inc, {len(h)} in os.h: " + ("OK" if not bad else f"{len(bad)} failures"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
