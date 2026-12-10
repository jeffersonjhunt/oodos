#!/usr/bin/env python3
"""test_read816.py: read816.py's own tests, a step of tools/check.sh: read816, the loader's checks in Python
(oodos2/fs/ld.c), takes a good file and refuses each fault the loader must refuse too. The good file is made here,
field by field as chapter 6 lays it out, so that the reader is checked against the book and not against a writer.

    python3 -I tools/test_read816.py
"""

import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import read816  # noqa: E402


def good():
    """Two segments: code, 16 bytes in the file, page-aligned; data, 4 bytes in the file of a bank, bank-aligned;
    one long relocation in the code against the data; the entry at the code's start, the data bank the data's."""
    n, hlen = 2, 32
    code_off = hlen + 16 * n
    data_off = code_off + 16
    roff = data_off + 4
    hdr = struct.pack("<4sHHHBBBBHHHII4x", b"O816", hlen, 1, 0, 1, n, 0, 1, 0, 0, 0, 1, roff)
    segs = (struct.pack("<BBBBIII", 1, 1, 8, 0, 16, 16, code_off)
            + struct.pack("<BBBBIII", 3, 1, 16, 0, 0x10000, 4, data_off))
    reloc = struct.pack("<HBB", 1, 0, read816.R_LONG << 6 | 1)
    return bytearray(hdr + segs + bytes(16) + bytes(4) + reloc)


class Read(unittest.TestCase):
    """read816, the loader's checks in Python: each refusal the loader must make too."""

    def test_a_good_file_reads(self):
        hdr, segs, relocs = read816.read816(bytes(good()))
        self.assertEqual((hdr["version"], hdr["entry"], hdr["dbr"], len(segs), relocs),
                         (1, (0, 0), 1, 2, [(0, 1, read816.R_LONG, 1)]))
        self.assertEqual([(s["kind"], s["align"]) for s in segs], [("code", read816.ALIGN_PAGE),
                                                                     ("data", read816.ALIGN_BANK)])

    def refused(self, data, why):
        with self.assertRaises(read816.Bad) as e:
            read816.read816(bytes(data))
        self.assertIn(why, str(e.exception))

    def test_refusals(self):
        g = good()
        b = bytearray(g); b[0] = ord("X"); self.refused(b, "no O816")
        b = bytearray(g); b[6] = 2; self.refused(b, "format version 2")
        b = bytearray(g); b[32 + 16 + 4:32 + 16 + 8] = (0x10001).to_bytes(4, "little"); self.refused(b, "65,536")
        b = bytearray(g); b[32 + 1] = 0; self.refused(b, "flags")
        b = bytearray(g); b[-4:-2] = (14).to_bytes(2, "little"); self.refused(b, "out of range")
        b = bytearray(g); b[-1] = read816.R_LONG << 6 | 5; self.refused(b, "out of range")
        b = bytearray(g); b[12] = 1; self.refused(b, "isn't in a code segment")
        for at in range(28, 32):  # (S12f) the header's reserved bytes, as the book and the loader have them
            b = bytearray(g); b[at] = 1; self.refused(b, "reserved")


if __name__ == "__main__":
    unittest.main(verbosity=2)
