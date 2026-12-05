#!/usr/bin/env python3
"""test_mk816.py: mk816.py's own tests (stage S7; hw/future/s7-loader.md), a step of tools/check.sh.

Real links by ca65 and ld65 (which check.sh needs anyway) for what the tool must find, and a stand-in linker, a few
lines of Python, for what no sane assembler emits but the tool must refuse. Each case says what it holds; the
figures checked are the format's (kinds, offsets, targets) and the program's own bytes, nothing incidental.

    python3 -I tools/test_mk816.py
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mk816  # noqa: E402

CFG = """MEMORY {
    M_CODE:  start = B_code,  size = $10000, type = rw, file = "%O.code";
    M_CODE2: start = B_code2, size = $10000, type = rw, file = "%O.code2";
    M_DATA:  start = B_data,  size = $10000, type = rw, file = "%O.data";
}
SEGMENTS {
    CODE:  load = M_CODE,  type = ro;
    CODE2: load = M_CODE2, type = ro;
    DATA:  load = M_DATA,  type = rw;
    BSS:   load = M_DATA,  type = bss, define = yes;
}
"""

PROG = """        .p816
        .smart off
        .export start
        .segment "CODE"
start:  lda var                 ; +0: a 16-bit address in data: its high byte at +2
        ldy #^var               ; +3: data's bank, at +4
        jsl far2                ; +5: a 24-bit address in code2, at +6
        pea start-1             ; +9: an address one below its segment, 16 bits: its high byte at +11
        rtl
        .segment "CODE2"
far2:   rtl
        .segment "DATA"
var:    .word 1                 ; +0
ptr:    .faraddr far2           ; +2: a pointer in initialised data, to another bank
under:  .faraddr start-1        ; +5: a 24-bit address below its segment: carries into the bank byte
        .byte <start            ; +8: a low byte never moves
        .segment "BSS"
buf:    .res 300
"""


class Ld65(unittest.TestCase):
    """A program in ca65, linked by ld65 at the bases the tool gives."""

    def setUp(self):
        if not (shutil.which("ca65") and shutil.which("ld65")):
            self.skipTest("no ca65 or ld65")       # (check.sh needs both: there, never skipped)
        self.dir = tempfile.mkdtemp(prefix="test_mk816.")

    def tearDown(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def make(self, source, extra=()):
        src = os.path.join(self.dir, "p.s")
        with open(src, "w") as f:
            f.write(source)
        with open(os.path.join(self.dir, "p.cfg"), "w") as f:
            f.write(CFG)
        subprocess.run(["ca65", "--cpu", "65816", "-g", src, "-o", os.path.join(self.dir, "p.o")], check=True)
        out = os.path.join(self.dir, "p.816")
        cmd = [sys.executable, "-I", os.path.join(HERE, "mk816.py"), "-o", out,
               "--seg", "code=code", "--seg", "code2=code", "--seg", "data=data,bss=__BSS_SIZE__",
               "--link", f"ld65 -C {self.dir}/p.cfg -D B_code={{code}} -D B_code2={{code2}} -D B_data={{data}} "
                         f"{self.dir}/p.o -o {{dir}}/out -Ln {{dir}}/lbl",
               "--file", "{dir}/out.{seg}", "--syms", "{dir}/lbl", *extra]
        run = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        return run, out

    def test_finds_each_kind_of_relocation_and_writes_what_the_loader_adds_to(self):
        run, out = self.make(PROG, ["--entry", "start", "--stack", "2048"])
        self.assertEqual(run.returncode, 0, run.stderr)
        with open(out, "rb") as f:
            data = f.read()
        hdr, segs, relocs = mk816.read816(data)
        self.assertEqual(hdr["entry"], (0, 0))
        self.assertEqual(hdr["dbr"], 2)                     # the data segment's bank, by default
        self.assertEqual(hdr["stack"], 2048)
        self.assertEqual([s["kind"] for s in segs], ["code", "code", "data"])
        self.assertEqual(segs[2]["msize"], segs[2]["fsize"] + 300)  # its BSS after it
        H, B, L = mk816.R_HIGH, mk816.R_BANK, mk816.R_LONG
        self.assertEqual(relocs, [(0, 2, H, 2), (0, 4, B, 2), (0, 6, L, 1), (0, 11, H, 0),
                                  (2, 2, L, 1), (2, 5, L, 0)])
        code = data[segs[0]["foff"]:segs[0]["foff"] + segs[0]["fsize"]]
        dseg = data[segs[2]["foff"]:segs[2]["foff"] + segs[2]["fsize"]]
        # Each field holds the address less its target's base: an offset in its segment.
        self.assertEqual(code[1:3], b"\x00\x00")            # var, data's first byte
        self.assertEqual(code[4], 0)                        # data's bank, less its own
        self.assertEqual(code[6:9], b"\x00\x00\x00")        # far2, code2's first byte
        self.assertEqual(code[10:12], b"\xFF\xFF")          # start - 1 in 16 bits: the loader's page sum wraps
        self.assertEqual(dseg[2:5], b"\x00\x00\x00")
        self.assertEqual(dseg[5:8], b"\xFF\xFF\xFF")        # start - 1 in 24 bits: the loader's sum carries
        self.assertEqual(dseg[8], 0)                        # the low byte, unrelocated

    def test_refuses_a_byte_that_moves_with_two_segments(self):
        run, _ = self.make(PROG + '        .segment "DATA"\n        .byte >(var - start)\n')
        self.assertEqual(run.returncode, 1)
        self.assertIn("moves with both", run.stderr)

    def test_refuses_a_byte_that_moves_unlike_an_address(self):
        run, _ = self.make(PROG + '        .segment "DATA"\n        .byte >(var * 2)\n')
        self.assertEqual(run.returncode, 1)
        self.assertIn("not as an address's high byte does", run.stderr)

    def test_refuses_an_entry_outside_the_segments(self):
        run, _ = self.make(PROG, ["--entry", "0x123456"])
        self.assertEqual(run.returncode, 1)
        self.assertIn("in no segment", run.stderr)


FAKE = r"""import sys
# A stand-in linker: argv dir, code's base, data's base, mode. Writes code and data as their bytes would be.
d, cb, db, mode = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
code = bytes([0xEA, db & 0xFF, (db >> 8) & 0xFF, db >> 16])
data = bytes([1, 2, 3])
if mode == "grow" and cb & 0xFF00:
    code += b"\xEA"                       # a linker that relaxes code by address
if mode == "bank2" :
    data += bytes([(cb >> 16) * 2 & 0xFF])  # a bank byte doubled
open(d + "/code", "wb").write(code)
open(d + "/data", "wb").write(data)
"""


class Fake(unittest.TestCase):
    """A stand-in linker, for links no assembler makes."""

    def setUp(self):
        self.dir = tempfile.mkdtemp(prefix="test_mk816.")
        self.fake = os.path.join(self.dir, "fake.py")
        with open(self.fake, "w") as f:
            f.write(FAKE)

    def tearDown(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def make(self, mode, extra=()):
        out = os.path.join(self.dir, "f.816")
        cmd = [sys.executable, "-I", os.path.join(HERE, "mk816.py"), "-o", out, "--seg", "code=code",
               "--seg", "data=data", "--link", f"{sys.executable} -I {self.fake} {{dir}} {{code}} {{data}} {mode}",
               "--file", "{dir}/{seg}", *extra]
        return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True), out

    def test_a_24_bit_address_in_code(self):
        run, out = self.make("plain")
        self.assertEqual(run.returncode, 0, run.stderr)
        with open(out, "rb") as f:
            _, segs, relocs = mk816.read816(f.read())
        self.assertEqual(relocs, [(0, 1, mk816.R_LONG, 1)])
        self.assertEqual([s["kind"] for s in segs], ["code", "data"])

    def test_refuses_a_link_whose_size_changes_with_the_base(self):
        run, _ = self.make("grow")
        self.assertEqual(run.returncode, 1)
        self.assertIn("changed the code with the address", run.stderr)

    def test_refuses_a_byte_that_moves_by_two_banks(self):
        run, _ = self.make("bank2")
        self.assertEqual(run.returncode, 1)
        self.assertIn("not as a bank byte does", run.stderr)

    def test_refuses_a_stack_over_16_kb(self):
        run, _ = self.make("plain", ["--stack", "16385"])
        self.assertEqual(run.returncode, 1)


class Read(unittest.TestCase):
    """read816, the loader's checks in Python: each refusal the loader must make too."""

    def good(self):
        segs = [("c", "code", 8, 16), ("d", "data", 16, 0x10000)]
        return bytearray(mk816.write816(segs, {"c": bytes(16), "d": bytes(4)}, [(0, 1, mk816.R_LONG, 1)], (0, 0),
                                        1, 0, 0))

    def test_a_good_file_reads(self):
        hdr, segs, relocs = mk816.read816(bytes(self.good()))
        self.assertEqual((hdr["version"], len(segs), relocs), (1, 2, [(0, 1, mk816.R_LONG, 1)]))
        self.assertEqual(segs[1]["align"], mk816.ALIGN_BANK)

    def refused(self, data, why):
        with self.assertRaises(mk816.Bad) as e:
            mk816.read816(bytes(data))
        self.assertIn(why, str(e.exception))

    def test_refusals(self):
        g = self.good()
        b = bytearray(g); b[0] = ord("X"); self.refused(b, "no O816")
        b = bytearray(g); b[6] = 2; self.refused(b, "format version 2")
        b = bytearray(g); b[32 + 16 + 4:32 + 16 + 8] = (0x10001).to_bytes(4, "little"); self.refused(b, "65,536")
        b = bytearray(g); b[32 + 1] = 0; self.refused(b, "flags")
        b = bytearray(g); b[-4:-2] = (14).to_bytes(2, "little"); self.refused(b, "out of range")
        b = bytearray(g); b[-1] = mk816.R_LONG << 6 | 5; self.refused(b, "out of range")
        b = bytearray(g); b[12] = 1; self.refused(b, "isn't in a code segment")
        for at in range(28, 32):  # (S12f) the header's reserved bytes, as the book and the loader have them
            b = bytearray(g); b[at] = 1; self.refused(b, "reserved")


if __name__ == "__main__":
    unittest.main(verbosity=2)
