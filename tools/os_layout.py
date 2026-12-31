#!/usr/bin/env python3
"""os_layout.py: OODOS 2.x's blocks, os.h's structs under oocc against os.inc's offsets (hw/future/d2-switch.md, DS3).

    python3 -I tools/os_layout.py

os.h gives a C program each block a function reads or fills as a struct; os.inc gives ca65's programs and the kernel
the same block as offsets (OSV_, TMB_, STB_, MAB_ and the rest). os_names.py holds their names and values together,
not their layouts. This compiles one probe by oocc's cl65 -t oodos (the compiler OODOS's C programs are built by,
at tools/toolchain/oocc.sh's pin, built first if it isn't), every struct's sizeof and each field's offsetof as data,
reads the numbers back from the assembly it makes, and compares each with os.inc's: a field with the offset its
os.inc name gives, a struct with the size os.inc's _SIZE (or the name in TABLE) gives. Every struct in os.h must
be in TABLE, and every field in it named or marked as having none (a reserved one); a struct or a field TABLE
doesn't know fails, so a block added to os.h is added here too.

Exit 1, naming each difference.
"""

import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INC = os.path.join(ROOT, "oodos2", "include", "os.inc")
HDR = os.path.join(ROOT, "oodos2", "include", "os.h")
OOCC_SH = os.path.join(ROOT, "tools", "toolchain", "oocc.sh")

# Each struct: (os.inc's prefix, its size's name or expression, the fields whose os.inc names aren't PREFIX_FIELD).
# A field mapped to None has no os.inc name (reserved, 0); a name may be NAME+n, a byte within a wider os.inc field.
TABLE = {
    "os_version": ("OSV", "OSV_SIZE", {"rom_major": "OSV_ROMMAJ", "rom_minor": "OSV_ROMMIN",
                                       "record": "OSV_RECVER", "group": "OSV_GROUPS"}),
    "os_time": ("TMB", "TMB_SIZE", {}),
    "os_status": ("STB", "STB_SIZE", {"keys_lost": "STB_KLOST"}),
    "os_card": ("CDE", "CDE_SIZE", {"cls": "CDE_CLASS", "fw_major": "CDE_FWMAJ", "fw_minor": "CDE_FWMIN",
                                    "fw_build": "CDE_FWBUILD", "reserved": None}),
    "os_cards": ("CDB", "CDB_ENTRY+OS_CARDS_MAX*CDE_SIZE", {"e": "CDB_ENTRY"}),
    "mem_block": ("MAB", "MAB_SIZE", {}),
    "mem_info": ("MIB", "MIB_SIZE", {}),
    "fs_mount": ("MTB", "MTB_SIZE", {}),
    "fs_volinfo": ("VIB", "VIB_SIZE", {"block_size": "VIB_BLKSIZE"}),
    "fs_open": ("OPB", "OPB_SIZE", {}),
    "fs_rw": ("RWB", "RWB_SIZE", {}),
    "fs_seek": ("SKB", "SKB_SIZE", {}),
    "fs_trunc": ("TRB", "TRB_SIZE", {}),
    "fs_info": ("FIB", "FIB_SIZE", {"reserved": None, "attr_length": "FIB_ATTRLEN", "name_length": "FIB_NAMELEN"}),
    "fs_rename": ("RNB", "RNB_SIZE", {"reserved": None}),
    "fs_attr": ("ATB", "ATB_SIZE", {}),
    "proc_run": ("PRB", "PRB_SIZE", {}),
    "proc_wait": ("PWB", "PWB_SIZE", {"code": "PWB_EXIT"}),
    "th_start": ("THB", "THB_SIZE", {}),
    "th_wait": ("TWB", "TWB_SIZE", {}),
    "proc_entry": ("PLE", "PLE_SIZE", {}),
    "proc_list": ("PLB", "PLB_ENTRY+PLE_SIZE", {"e": "PLB_ENTRY"}),         # (one entry declared)
    "proc_stdio": ("SIB", "SIB_SIZE", {}),
    "proc_cwd": ("CWB", "CWB_SIZE", {}),
    "proc_path": ("PPB", "PPB_SIZE", {}),
    "proc_env": ("EVB", "EVB_SIZE", {}),
    "con_size": ("CSB", "CSB_SIZE", {}),
    "con_cells": ("CCB", "CCB_SIZE", {"cells": "CCB_BUF"}),
    "con_pointer": ("CPB", "CPB_SIZE", {}),
    "con_ptrshape": ("PSB", "PSB_SIZE", {"format": "PSB_FMT", "pixels": "PSB_BUF"}),
    "fnt_info": ("FNI", "FNI_SIZE", {}),
    "fnt_open": ("FOB", "FOB_SIZE", {}),
    "fnt_held": ("FHB", "FHB_SIZE", {}),
    "dbg_config": ("DCB", "DCB_SIZE", {}),
    "vid_info": ("VIN", "VIN_SIZE", {"fw_major": "VIN_FWVER", "fw_minor": "VIN_FWVER+1",
                                     "vfeatures": "VIN_FEATURES+1"}),
    "vid_surface": ("VSB", "VSB_BLOCK", {"size": "VSB_BYTES"}),
    "vid_range": ("VPB", "VPB_SIZE", {}),                                   # (VID_SPRITES's VSP_ too: SECOND)
    "vid_layer": ("VLB", "VLB_SIZE", {}),
    "vid_display": ("VDB", "VDB_SIZE", {}),
    "vid_draw": ("VWB", "VWB_SIZE", {}),
    "vid_fload": ("VFB", "VFB_SIZE", {}),
    "vid_rect": ("VRB", "VRB_SIZE", {}),                                    # (2.14, interface 6) VID_WRITE, VID_READ
    "vid_mode": ("VMB", "VMB_SIZE", {"reserved1": None, "reserved2": None}),
    "snd_info": ("SNI", "SNI_SIZE", {"fw_major": "SNI_FWVER", "fw_minor": "SNI_FWVER+1", "fw_build": "SNI_FWBUILD",
                                     "cls": "SNI_CLASS"}),
    "snd_load": ("SNL", "SNL_SIZE", {}),
    "snd_cmd": ("SNC", "SNC_SIZE", {}),
    "in_event": ("IE", "IE_SIZE", {"ch": "IE_CHAR"}),
    "in_sound": ("IES", "IE_SIZE", {"kind": "IE_KIND", "flags": "IE_FLAGS", "time": "IE_TIME"}),
    "in_read": ("IRB", "IRB_SIZE", {}),
    "in_status": ("ISB", "ISB_SIZE", {"paddle": "ISB_PADDLES"}),
    "in_config": ("ICB", "ICB_SIZE", {"reserved": None}),
    "tm_info": ("TIB", "TIB_SIZE", {"tick_ms": "TIB_TICKMS", "via_hz": "TIB_VIAHZ", "t1_owner": "TIB_T1OWNER"}),
    "sio_config": ("SCB", "SCB_SIZE", {}),
    "sio_rw": ("SRB", "SRB_SIZE", {}),
    "sio_status": ("SSB", "SSB_SIZE", {}),
    "ap_info": ("APB", "APB_SIZE", {"fw_major": "APB_FWVER", "fw_minor": "APB_FWVER+1", "fw_build": "APB_FWBUILD",
                                    "host_major": "APB_HOST", "host_minor": "APB_HOST+1"}),
    "ap_alloc": ("APA", "APA_SIZE", {}),                                  # (2.18) group $15's jobs
    "ap_xfer": ("APX", "APX_SIZE", {}),
    "ap_ucload": ("APU", "APU_SIZE", {}),
    "ap_job": ("APJ", "APJ_SIZE", {}),
    "ap_batch": ("APQ", "APQ_SIZE", {}),
    "ap_fload": ("APL", "APL_SIZE", {}),
    "ap_prog": ("APP", "APP_SIZE", {}),
}
# A struct that is a second block's too: the second's prefix and size, the same field names.
SECOND = {"vid_range": ("VSP", "VSP_SIZE")}
# os_call's result (A and X), and (2.17) th_lock, os.lib's own lock: not blocks of OODOS's, so no os.inc layout.
NOT_BLOCKS = {"os_regs", "th_lock"}


def inc_values():
    """os.inc's NAME = value lines, the values evaluated (numbers, names defined before, + - * and brackets)."""
    out = {}
    with open(INC, encoding="ascii") as f:
        for line in f:
            m = re.match(r"^([A-Z_][A-Z0-9_]*)\s*=\s*([^;]+?)\s*(?:;.*)?$", line)
            if m:
                v = evaluate(m.group(2), out)
                if v is not None:
                    out[m.group(1)] = v
    return out


def evaluate(expr, names):
    tokens = re.findall(r"\$[0-9A-Fa-f]+|%[01]+|\d+|[A-Z_][A-Z0-9_]*|[-+*()]|\S", expr)
    py = []
    for t in tokens:
        if t.startswith("$"):
            py.append(str(int(t[1:], 16)))
        elif t.startswith("%"):
            py.append(str(int(t[1:], 2)))
        elif t.isdigit():
            py.append(t)
        elif t in "+-*()":
            py.append(t)
        elif t in names:
            py.append(str(names[t]))
        else:
            return None
    try:
        return int(eval(" ".join(py), {"__builtins__": {}}, {}))  # (digits and + - * ( ) only)
    except (SyntaxError, ValueError):
        return None


def h_structs():
    """os.h's structs: each name's fields, in order (the C is simple: one declaration a line or several names)."""
    with open(HDR, encoding="ascii") as f:
        text = re.sub(r"/\*.*?\*/", "", f.read(), flags=re.S)
    out = {}
    for m in re.finditer(r"^struct\s+(\w+)\s*\{(.*?)^\};", text, flags=re.S | re.M):
        fields = []
        for decl in m.group(2).split(";"):
            decl = decl.strip()
            if not decl:
                continue
            decl = re.sub(r"\[[^]]*\]", "", decl)                   # arrays: the name is what matters
            parts = decl.split(",")
            first = re.match(r"^(?:const\s+)?(?:struct\s+)?\w+\s*(.*)$", parts[0].strip())
            names = [first.group(1)] + parts[1:]
            for n in names:
                fields.append(n.strip().lstrip("*").strip())
        out[m.group(1)] = fields
    return out


def main():
    inc = inc_values()
    structs = h_structs()
    bad = []
    checks = []                                     # (what, os.inc's name or expression, the C expression)

    def want(expr):
        v = evaluate(expr, inc)
        if v is None:
            bad.append(f"{expr}: not in os.inc")
        return v

    for s, fields in structs.items():
        if s in NOT_BLOCKS:
            continue
        if s not in TABLE:
            bad.append(f"struct {s}: not in os_layout.py's TABLE")
            continue
        prefix, size, names = TABLE[s]
        layouts = [(prefix, size)]
        if SECOND.get(s):
            layouts.append(SECOND[s])
        for p, z in layouts:
            v = want(z)
            if v is not None:
                checks.append((f"sizeof(struct {s})", z, v, f"sizeof(struct {s})"))
            for f in fields:
                if p == prefix:
                    name = names.get(f, f"{p}_{f.upper()}")
                else:                                   # (the second block: the same names, its prefix)
                    name = None if f in names and names[f] is None else f"{p}_{f.upper()}"
                if name is None:
                    continue
                v = want(name)
                if v is not None:
                    checks.append((f"struct {s}'s {f}", name, v, f"offsetof(struct {s}, {f})"))
        for f in names:
            if f not in fields:
                bad.append(f"struct {s}: TABLE names a field {f} it hasn't")
    for s in TABLE:
        if s not in structs:
            bad.append(f"struct {s}: in TABLE, not in os.h")

    oocc = subprocess.run(["sh", OOCC_SH], capture_output=True, text=True)
    if oocc.returncode != 0:
        print(oocc.stderr, end="")
        print("FAIL oocc isn't there to build (tools/toolchain/oocc.sh)")
        return 1
    cl65 = os.path.join(oocc.stdout.strip(), "bin", "cl65")
    with tempfile.TemporaryDirectory() as tmp:
        c = os.path.join(tmp, "probe.c")
        with open(c, "w", encoding="ascii") as f:
            f.write('#include <stddef.h>\n#include "os.h"\nconst unsigned long probe[] = {\n')
            f.write("".join(f"    {e},\n" for _, _, _, e in checks))
            f.write("};\n")
        out = os.path.join(tmp, "probe.s")
        r = subprocess.run([cl65, "-t", "oodos", "-O", "-S", "-I", os.path.join(ROOT, "oodos2", "include"),
                            "-o", out, c], capture_output=True, text=True)
        if r.returncode != 0 or r.stderr.strip():
            print(r.stdout + r.stderr, end="")
            print("FAIL the probe didn't compile cleanly under oocc")
            return 1
        with open(out, encoding="ascii") as f:
            got = [int(v, 16) for v in re.findall(r"^\s*\.dword\s+\$([0-9A-Fa-f]+)", f.read(), flags=re.M)]
    if len(got) != len(checks):
        bad.append(f"the probe gave {len(got)} numbers for {len(checks)} checks")
    else:
        for (what, name, v, _), g in zip(checks, got):
            if g != v:
                bad.append(f"{what}: {g} under oocc, os.inc's {name} {v}")
    for b in bad:
        print(f"FAIL {b}")
    print(f"os_layout: {len(structs) - len(NOT_BLOCKS)} structs, {len(checks)} sizes and offsets under oocc against "
          f"os.inc: " + ("OK" if not bad else f"{len(bad)} failures"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
