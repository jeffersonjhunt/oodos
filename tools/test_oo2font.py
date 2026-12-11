#!/usr/bin/env python3
"""tools/oo2font.py's tests, and the console's fonts checked by it (tools/check.sh's fonts step).

    python3 -I tools/test_oo2font.py

- oodos2/fonts/ooterm/ooterm16.bin is what oo2font.py makes of ooterm/ter-u16n.bdf, so the font BOOT.BIN carries is
  the BDF's, by the table here, and not a stale or hand-edited copy;
- code page 437's table: each code a different character, and the ones a misreading would most likely get wrong
  (the graphic symbols below 32, the house at 127, box drawing, the blocks) the right ones;
- every code but the blank ones has a glyph with pixels in both fonts (a character missing from a font is refused,
  but a glyph found blank would pass silently);
- a BDF glyph is placed in the cell by its box: offsets across and from the baseline; one that doesn't fit, or a
  character the BDF lacks, is refused;
- PSF2: both fonts written and read back, glyphs and Unicode table the same.
"""

import os
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import oo2font  # noqa: E402

FONTS = os.path.join(ROOT, "oodos2", "fonts")
OOTERM_BDF = os.path.join(FONTS, "ooterm", "ter-u16n.bdf")
OOTERM = os.path.join(FONTS, "ooterm", "ooterm16.bin")
IBMVGA = os.path.join(ROOT, "oo2", "font", "vga8x16.bin")
BLANK = {0, 32, 255}                    # nothing, space, no-break space


def bdf(glyphs, ascent=12, descent=4):
    """A small BDF: glyphs a list of (code point, BBX, rows as hex)."""
    out = ["STARTFONT 2.1", "FONT test", "SIZE 16 72 72", "FONTBOUNDINGBOX 8 16 0 -4", "STARTPROPERTIES 2",
           f"FONT_ASCENT {ascent}", f"FONT_DESCENT {descent}", "ENDPROPERTIES", f"CHARS {len(glyphs)}"]
    for cp, box, rows in glyphs:
        out += [f"STARTCHAR u{cp:04X}", f"ENCODING {cp}", "SWIDTH 500 0", "DWIDTH 8 0",
                "BBX " + " ".join(map(str, box)), "BITMAP"] + rows + ["ENDCHAR"]
    return "\n".join(out + ["ENDFONT"]) + "\n"


class Fonts(unittest.TestCase):
    def test_ooterm_is_the_bdf_converted(self):
        with open(OOTERM, "rb") as f:
            self.assertEqual(f.read(), oo2font.from_bdf(OOTERM_BDF),
                             "ooterm16.bin isn't what oo2font.py makes of ter-u16n.bdf: make it again "
                             "(oodos2/fonts/README.md)")

    def test_every_printable_code_has_pixels(self):
        for path in (OOTERM, IBMVGA):
            raw = oo2font.convert(path, raw=True)
            for code in range(256):
                glyph = raw[code * 16:code * 16 + 16]
                if code in BLANK:
                    continue
                self.assertTrue(any(glyph), f"{os.path.basename(path)}: code {code} is blank")
            self.assertFalse(any(raw[:16]), "code 0 is blank")


class Table(unittest.TestCase):
    def test_each_code_a_different_character(self):
        t = oo2font.cp437()
        self.assertIsNone(t[0])
        self.assertEqual(len(set(t[1:])), len(t) - 1)

    def test_the_codes_most_easily_got_wrong(self):
        t = oo2font.cp437()
        want = {1: 0x263A, 3: 0x2665, 7: 0x2022, 13: 0x266A, 20: 0x00B6, 21: 0x00A7, 31: 0x25BC, 32: 0x20, 65: 0x41,
                126: 0x7E, 127: 0x2302, 128: 0xC7, 176: 0x2591, 179: 0x2502, 196: 0x2500, 201: 0x2554, 205: 0x2550,
                219: 0x2588, 224: 0x03B1, 225: 0x00DF, 254: 0x25A0, 255: 0x00A0}
        for code, cp in want.items():
            self.assertEqual(t[code], cp, f"code {code}")


class Bdf(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)

    def write(self, text):
        path = os.path.join(self.tmp.name, "t.bdf")
        with open(path, "w") as f:
            f.write(text)
        return path

    def test_a_glyph_is_placed_by_its_box(self):
        # 'A' a full cell; 'B' 3 x 2, 2 across and its bottom 1 above the baseline (ascent 12: rows 9 and 10);
        # 'C' 4 wide in a 2-byte row, as BDF pads it.
        path = self.write(bdf([(0x41, (8, 16, 0, -4), ["FF"] * 16),
                               (0x42, (3, 2, 2, 1), ["A0", "40"]),
                               (0x43, (4, 1, 0, 0), ["F000"])]))
        g = oo2font.read_bdf(path)
        self.assertEqual(g[0x41], b"\xff" * 16)
        want = bytearray(16)
        want[9], want[10] = 0xA0 >> 2, 0x40 >> 2
        self.assertEqual(g[0x42], bytes(want))
        want = bytearray(16)
        want[11] = 0xF0
        self.assertEqual(g[0x43], bytes(want))

    def test_a_glyph_out_of_the_cell_is_refused(self):
        for box, rows in (((8, 1, 1, 0), ["01"]), ((8, 1, 0, 12), ["80"]), ((8, 1, 0, -5), ["80"])):
            path = self.write(bdf([(0x41, box, rows)]))
            with self.assertRaises(ValueError, msg=str(box)):
                oo2font.read_bdf(path)

    def test_a_missing_character_is_refused(self):
        path = self.write(bdf([(0x41, (8, 16, 0, -4), ["FF"] * 16)]))
        with self.assertRaises(ValueError):
            oo2font.from_bdf(path)


class Psf2(unittest.TestCase):
    def test_both_fonts_read_back(self):
        t = oo2font.cp437()
        for path in (OOTERM, IBMVGA):
            raw = oo2font.convert(path, raw=True)
            width, height, glyphs, uni = oo2font.read_psf2(oo2font.to_psf2(raw))
            self.assertEqual((width, height), (8, 16))
            self.assertEqual(b"".join(glyphs), raw)
            self.assertEqual(uni, [[] if cp is None else [cp] for cp in t])

    def test_the_command_writes_what_the_builds_use(self):
        # The kernel's raw bytes from the BDF, and the card's PSF2 from them (oodos2/kernel's and oodos2's Makefiles).
        with tempfile.TemporaryDirectory() as tmp:
            raw, psf = os.path.join(tmp, "f.bin"), os.path.join(tmp, "f.psf")
            self.assertEqual(oo2font.main([OOTERM_BDF, raw, "--format", "raw"]), 0)
            self.assertEqual(oo2font.main(["--raw", "8x16", raw, psf]), 0)
            with open(raw, "rb") as f, open(OOTERM, "rb") as g:
                self.assertEqual(f.read(), g.read())
            with open(psf, "rb") as f:
                self.assertEqual(b"".join(oo2font.read_psf2(f.read())[2]), oo2font.convert(OOTERM, raw=True))

    def test_not_a_psf2_is_refused(self):
        with self.assertRaises(ValueError):
            oo2font.read_psf2(bytes(64))


if __name__ == "__main__":
    unittest.main(verbosity=1)
