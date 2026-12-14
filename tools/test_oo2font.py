#!/usr/bin/env python3
"""tools/oo2font.py's tests, and the fonts the card carries checked by it (tools/check.sh's fonts step).

    python3 -I tools/test_oo2font.py

- oodos2/fonts/ooterm/ooterm16.bin is what oo2font.py makes of ooterm/ter-u16n.bdf, so the font BOOT.BIN carries is
  the BDF's, by the table here, and not a stale or hand-edited copy;
- the built-in fonts from their raw bytes to PSF2 and back, byte for byte: an 8x16 PSF2's glyphs, from its header's
  end, are the raw font (the font manager's design counts on it: the kernel loads them as they are);
- code page 437's table: each code a different character, and the ones a misreading would most likely get wrong;
- a small test font of our own (test_oo2font/oo2test.bdf), and the PCF and OTB made from it once by X.Org's bdftopcf
  and fonttosfnt (committed beside it): every form gives the same PSF2, its glyphs placed by their boxes;
- PSF1 and PSF2 read, by their Unicode tables or in code order; raw fonts of other cells;
- refused: a glyph outside the cell, a proportional font, an unknown encoding, a 9-wide font whose ninth column holds
  more than the eighth's copy; a 9-wide one that holds only that cut to 8; missing characters reported, --strict
  refusing; a cell over 8x16 written with a warning;
- --fill-boxes: only what is missing drawn; each line reaches the cell's edge where its arm is and nowhere else; at
  8x16 the box-drawing characters as Terminus draws them;
- the preview read back by a PNG reader of its own (zlib);
- every family in oodos2/fonts: its sources convert, and it has a licence and an ABOUT.TXT with the "Licence:" line
  FONT shows.
"""

import gzip
import io
import os
import struct
import sys
import tempfile
import unittest
import zlib
from contextlib import redirect_stderr, redirect_stdout

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import oo2font  # noqa: E402
import mkfonts  # noqa: E402

FONTS = os.path.join(ROOT, "oodos2", "fonts")
OOTERM_BDF = os.path.join(FONTS, "ooterm", "ter-u16n.bdf")
OOTERM = os.path.join(FONTS, "ooterm", "ooterm16.bin")
IBMVGA = os.path.join(ROOT, "oo2", "font", "vga8x16.bin")
TESTS = os.path.join(ROOT, "tools", "test_oo2font")
TEST_FORMS = ("oo2test.bdf", "oo2test.pcf", "oo2test-lsb.pcf", "oo2test.otb")
BLANK = {0, 32, 255}                    # nothing, space, no-break space


def bdf(glyphs, ascent=12, descent=4, registry="ISO10646", encoding="1", box=(8, 16, 0, -4)):
    """A small BDF: glyphs a list of (code point, BBX, rows as hex[, advance (default: the box's width)])."""
    out = ["STARTFONT 2.1", "FONT test", "SIZE 16 72 72", "FONTBOUNDINGBOX " + " ".join(map(str, box)),
           "STARTPROPERTIES 5", 'FAMILY_NAME "Test"', f'CHARSET_REGISTRY "{registry}"',
           f'CHARSET_ENCODING "{encoding}"', f"FONT_ASCENT {ascent}", f"FONT_DESCENT {descent}", "ENDPROPERTIES",
           f"CHARS {len(glyphs)}"]
    for g in glyphs:
        cp, bbx, rows = g[:3]
        adv = g[3] if len(g) > 3 else box[0]
        out += [f"STARTCHAR u{cp:04X}", f"ENCODING {cp}", "SWIDTH 500 0", f"DWIDTH {adv} 0",
                "BBX " + " ".join(map(str, bbx)), "BITMAP"] + rows + ["ENDCHAR"]
    return "\n".join(out + ["ENDFONT"]) + "\n"


def read_png(data):
    """An 8-bit greyscale PNG (filter 0, as preview() writes it) as (width, height, rows), each chunk's CRC checked."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    p, idat, head = 8, b"", None
    while p < len(data):
        (n,) = struct.unpack_from(">I", data, p)
        kind, body = data[p + 4:p + 8], data[p + 8:p + 8 + n]
        (crc,) = struct.unpack_from(">I", data, p + 8 + n)
        assert crc == zlib.crc32(kind + body) & 0xFFFFFFFF, kind
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        p += 12 + n
    width, height, depth, colour = head[:4]
    assert (depth, colour) == (8, 0)
    raw = zlib.decompress(idat)
    rows = []
    for y in range(height):
        line = raw[y * (width + 1):(y + 1) * (width + 1)]
        assert line[0] == 0
        rows.append(line[1:])
    return width, height, rows


class Case(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)

    def write(self, name, data):
        path = os.path.join(self.tmp.name, name)
        with open(path, "wb" if isinstance(data, bytes) else "w") as f:
            f.write(data)
        return path

    def run_main(self, args):
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = oo2font.main(args)
        return code, out.getvalue(), err.getvalue()


class BuiltIn(Case):
    def test_ooterm_is_the_bdf_converted(self):
        cells, w, h, _, _ = oo2font.convert(OOTERM_BDF)
        with open(OOTERM, "rb") as f:
            self.assertEqual(f.read(), oo2font.to_raw(cells, w),
                             "ooterm16.bin isn't what oo2font.py makes of ter-u16n.bdf: make it again "
                             "(oodos2/fonts/README.md)")
        self.assertEqual((w, h), (8, 16))

    def test_raw_to_psf2_and_back_byte_for_byte(self):
        t = oo2font.cp437()
        for path in (OOTERM, IBMVGA):
            with open(path, "rb") as f:
                raw = f.read()
            psf = oo2font.to_psf2(*oo2font.convert(path, raw=(8, 16))[:3])
            self.assertEqual(psf[32:32 + 4096], raw, f"{path}: the glyphs from offset 32")
            width, height, glyphs, uni = oo2font.read_psf2(psf)
            self.assertEqual((width, height), (8, 16))
            self.assertEqual(oo2font.to_raw(glyphs, 8), raw)
            self.assertEqual(uni, [[] if cp is None else [cp] for cp in t])
            back = self.write("back.psf", psf)
            self.assertEqual(oo2font.to_raw(oo2font.convert(back)[0], 8), raw, "a PSF2 read back by its table")

    def test_every_printable_code_has_pixels(self):
        for path in (OOTERM, IBMVGA):
            cells = oo2font.convert(path, raw=(8, 16))[0]
            for code in range(256):
                if code not in BLANK:
                    self.assertTrue(any(cells[code]), f"{os.path.basename(path)}: code {code} is blank")
            self.assertFalse(any(cells[0]), "code 0 is blank")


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


class Forms(Case):
    def test_bdf_pcf_and_otb_give_the_same_psf2(self):
        first = None
        for name in TEST_FORMS:
            cells, w, h, family, _ = oo2font.convert(os.path.join(TESTS, name))
            psf = oo2font.to_psf2(cells, w, h)
            self.assertEqual((w, h, family), (8, 16, "OO2Test"), name)
            if first is None:
                first = psf
            self.assertEqual(psf, first, f"{name} differs from oo2test.bdf")
        with open(os.path.join(TESTS, "oo2test.pcf"), "rb") as f:
            gz = self.write("t.pcf.gz", gzip.compress(f.read()))
        self.assertEqual(oo2font.to_psf2(*oo2font.convert(gz)[:3]), first, "a gzipped PCF")

    def test_the_test_fonts_glyphs_in_their_places(self):
        cells = oo2font.convert(os.path.join(TESTS, "oo2test.bdf"))[0]
        want = [0] * 16                     # '.': 2 x 2, 3 across, on the baseline (ascent 12: rows 10 and 11)
        want[10] = want[11] = 0x18
        self.assertEqual(cells[0x2E], want)
        g = cells[ord("g")]                 # 'g': 1 across, 3 below the baseline: rows 6-14
        self.assertEqual((g[5], g[6], g[14], g[15]), (0, 0x3E, 0x3C, 0))
        self.assertEqual(cells[0xDB], [0xFF] * 16)          # the full block, the font's whole box
        self.assertEqual(cells[0xDF], [0xFF] * 8 + [0] * 8)  # the upper half, 4 above the baseline
        self.assertEqual(cells[0xB3], [0x10] * 16)
        self.assertEqual(cells[1][2], 0x7E)                 # code 1, the smiling face, by Unicode
        self.assertEqual(cells[0x82][3], 0x0C)              # code 82, e acute, by Unicode: 9 high, 1 across

    def test_psf1_by_its_table_or_in_code_order(self):
        with open(IBMVGA, "rb") as f:
            raw = f.read()
        plain = self.write("a.psf", b"\x36\x04\x00\x10" + raw)
        self.assertEqual(oo2font.to_raw(oo2font.convert(plain)[0], 8), raw)
        # 512 glyphs, the table saying glyph 300 is 'A' and glyph 65 nothing; 'A' then is glyph 300's.
        glyphs = raw + bytes(16) * 44 + b"\xAA" * 16 + bytes(16) * 211
        table = b""
        for i in range(512):
            cps = [0x41] if i == 300 else [] if i == 65 else [oo2font.cp437()[i]] if 0 < i < 256 else []
            table += b"".join(struct.pack("<H", c) for c in cps) + b"\xff\xff"
        uni = self.write("b.psf", b"\x36\x04\x03\x10" + glyphs + table)
        cells, _, _, _, notes = oo2font.convert(uni)
        self.assertEqual(cells[0x41], [0xAA] * 16)
        self.assertEqual(oo2font.to_raw(cells[0x42:0x43], 8), raw[0x42 * 16:0x43 * 16])
        self.assertIn("cut", [k for k, _ in notes])

    def test_a_psf2_without_a_table_is_in_code_order(self):
        with open(IBMVGA, "rb") as f:
            raw = f.read()
        head = struct.pack("<8I", oo2font.PSF2_MAGIC, 0, 32, 0, 256, 16, 16, 8)
        path = self.write("c.psf", head + raw)
        self.assertEqual(oo2font.to_raw(oo2font.convert(path)[0], 8), raw)

    def test_a_raw_font_of_another_cell(self):
        # 8x8: 2,048 bytes; 12x6: two bytes a row, 3,072.
        path = self.write("r8.bin", bytes(range(256)) * 8)
        cells = oo2font.convert(path, raw=(8, 8))[0]
        self.assertEqual(cells[3], list(range(24, 32)))
        path = self.write("r12.bin", b"\xFF\xF0" * 6 * 256)
        cells, w, h, _, _ = oo2font.convert(path, raw=(12, 6))
        self.assertEqual((w, h, cells[9]), (12, 6, [0xFFF] * 6))
        with self.assertRaises(oo2font.FontError):
            oo2font.convert(path, raw=(8, 16))

    def test_not_a_font_is_refused(self):
        with self.assertRaises(oo2font.FontError):
            oo2font.read_psf2(bytes(64))
        with self.assertRaises(oo2font.FontError):
            oo2font.convert(self.write("x.txt", "hello\n"))


class Refused(Case):
    def test_a_glyph_out_of_the_cell(self):
        for box, rows in (((8, 1, 1, 0), ["01"]), ((8, 1, 0, 12), ["80"]), ((8, 1, 0, -5), ["80"])):
            path = self.write("t.bdf", bdf([(0x41, box, rows)]))
            with self.assertRaises(oo2font.FontError, msg=str(box)) as e:
                oo2font.convert(path)
            self.assertIn("41 latin capital letter a", str(e.exception))
        # Not a glyph the 256 don't take: U+0100 is out of its cell, and isn't code page 437's.
        path = self.write("t.bdf", bdf([(0x41, (8, 16, 0, -4), ["FF"] * 16), (0x100, (8, 1, 0, 12), ["80"])]))
        oo2font.convert(path)

    def test_a_proportional_font(self):
        path = self.write("t.bdf", bdf([(0x41, (8, 16, 0, -4), ["FF"] * 16, 8), (0x42, (5, 2, 0, 0), ["F8"] * 2, 6),
                                        (0x43, (8, 16, 0, -4), ["FF"] * 16, 8)]))
        with self.assertRaises(oo2font.FontError) as e:
            oo2font.convert(path)
        self.assertIn("proportional", str(e.exception))
        self.assertIn("42", str(e.exception))

    def test_an_unknown_encoding(self):
        path = self.write("t.bdf", bdf([(0x41, (8, 16, 0, -4), ["FF"] * 16)], registry="KOI8", encoding="R"))
        with self.assertRaises(oo2font.FontError) as e:
            oo2font.convert(path)
        self.assertIn("KOI8-R", str(e.exception))

    def test_latin1_and_ibm437_registries(self):
        path = self.write("t.bdf", bdf([(0xE9, (8, 16, 0, -4), ["0F"] * 16)], registry="ISO8859", encoding="1"))
        self.assertEqual(oo2font.convert(path)[0][0x82], [0x0F] * 16)       # e acute: Latin-1's E9, our 82
        path = self.write("t.bdf", bdf([(0xE9, (8, 16, 0, -4), ["0F"] * 16)], registry="IBM", encoding="437"))
        self.assertEqual(oo2font.convert(path)[0][0xE9], [0x0F] * 16)       # code page 437's E9 itself

    def test_missing_characters_reported_and_strict_refusing(self):
        path = os.path.join(TESTS, "oo2test.bdf")
        code, out, err = self.run_main([path, os.path.join(self.tmp.name, "t.psf")])
        self.assertEqual(code, 0)
        self.assertIn("missing, left blank: ", out)
        self.assertIn("B4 box drawings light vertical and left", out)
        self.assertNotIn("20 space", out)
        code, out, err = self.run_main(["--strict", path, os.path.join(self.tmp.name, "t.psf")])
        self.assertEqual(code, 1)
        self.assertIn("--strict", err)

    def test_nine_wide_cut_to_eight_or_refused(self):
        # A ninth column blank but in C4 (repeating the eighth): cut; a ninth column in 'A': refused.
        good = bdf([(0x41, (9, 16, 0, -4), ["FF00"] * 16, 9), (0x2500, (9, 1, 0, 4), ["FF80"], 9)],
                   box=(9, 16, 0, -4))
        cells, w, h, _, notes = oo2font.convert(self.write("g.bdf", good))
        self.assertEqual((w, h), (8, 16))
        self.assertEqual(cells[0x41], [0xFF] * 16)
        self.assertEqual(cells[0xC4][7], 0xFF)
        self.assertIn("dropped", [k for k, _ in notes])
        bad = bdf([(0x41, (9, 16, 0, -4), ["FF80"] * 16, 9)], box=(9, 16, 0, -4))
        with self.assertRaises(oo2font.FontError) as e:
            oo2font.convert(self.write("b.bdf", bad))
        self.assertIn("41", str(e.exception))

    def test_a_cell_over_8x16_is_written_with_a_warning(self):
        path = self.write("t.bdf", bdf([(0x41, (12, 24, 0, -6), ["FFF0"] * 24, 12)], ascent=18, descent=6,
                                        box=(12, 24, 0, -6)))
        out = os.path.join(self.tmp.name, "t.psf")
        code, _, err = self.run_main(["--quiet", path, out])
        self.assertEqual(code, 0)
        self.assertIn("OODOS 2.9 loads cells up to 8x16", err)
        with open(out, "rb") as f:
            width, height, glyphs, _ = oo2font.read_psf2(f.read())
        self.assertEqual((width, height, glyphs[0x41][0]), (12, 24, 0xFFF))


class FillBoxes(Case):
    def test_only_what_is_missing_is_drawn(self):
        path = os.path.join(TESTS, "oo2test.bdf")
        cells, _, _, _, notes = oo2font.convert(path, fill=True)
        plain = oo2font.convert(path)[0]
        self.assertEqual(cells[0xB3], plain[0xB3], "the font's own glyph kept")
        self.assertEqual(cells[0xDB], plain[0xDB])
        self.assertEqual(cells[0xC4], oo2font.draw_box(0xC4, 8, 16))
        drawn = dict(notes)["drawn"]
        self.assertIn("B0-B2, B4-", drawn)
        self.assertNotIn("DB", drawn)
        self.assertNotIn("B4 box", dict(notes)["missing"])

    def test_each_arm_reaches_its_edge_and_no_other(self):
        for w, h in ((8, 16), (8, 14), (6, 11), (5, 8), (8, 8)):
            cx, cy = (w - 1) // 2, (h - 1) // 2
            for code, (up, down, left, right) in oo2font.BOX_ARMS.items():
                g = oo2font.draw_box(code, w, h)

                def at(x, y):
                    return g[y] >> (w - 1 - x) & 1
                for kind, edge in ((up, [at(cx + o, 0) for o in (-1, 0, 1)]),
                                   (down, [at(cx + o, h - 1) for o in (-1, 0, 1)]),
                                   (left, [at(0, cy + o) for o in (-1, 0, 1)]),
                                   (right, [at(w - 1, cy + o) for o in (-1, 0, 1)])):
                    self.assertEqual(edge, [[0, 0, 0], [0, 1, 0], [1, 0, 1]][kind], f"{code:02X} at {w}x{h}")

    def test_the_lines_join_as_terminus_draws_them(self):
        with open(OOTERM, "rb") as f:
            raw = f.read()
        for code in oo2font.BOX_ARMS:
            self.assertEqual(oo2font.to_raw([oo2font.draw_box(code, 8, 16)], 8), raw[code * 16:code * 16 + 16],
                             f"{code:02X}")

    def test_shades_and_blocks(self):
        for w, h in ((8, 16), (6, 11)):
            full = (1 << w) - 1
            self.assertEqual(oo2font.draw_box(0xDB, w, h), [full] * h)
            self.assertEqual(oo2font.draw_box(0xDC, w, h), [0] * (h // 2) + [full] * (h - h // 2))
            self.assertEqual(oo2font.draw_box(0xDF, w, h), [full] * (h // 2) + [0] * (h - h // 2))
            self.assertEqual(oo2font.draw_box(0xDD, w, h), [full ^ ((1 << (w - w // 2)) - 1)] * h)
            dots = [bin(r).count("1") for c in oo2font.SHADES for r in oo2font.draw_box(c, w, h)]
            light, medium, dark = (sum(dots[i * h:(i + 1) * h]) for i in range(3))
            self.assertTrue(0 < light < medium < dark < w * h, (w, h))


class Preview(Case):
    def test_the_preview_reads_back(self):
        png = os.path.join(self.tmp.name, "t.png")
        code, _, _ = self.run_main(["--quiet", "--name", "Ag", "--preview", png, os.path.join(TESTS, "oo2test.bdf")])
        self.assertEqual(code, 0)
        with open(png, "rb") as f:
            width, height, rows = read_png(f.read())
        s = oo2font.SCALE
        self.assertEqual((len(rows), len(rows[0])), (height, width))
        # The full block, code DB (row D, column B): its cell is ink all over, the grid lines about it not.
        gx, gy = 6, 16 + 4 + 7
        x0, y0 = (gx + 11 * 9 + 1) * s, (gy + 13 * 17 + 1) * s
        cell = [rows[y][x] for y in range(y0, y0 + 16 * s) for x in range(x0, x0 + 8 * s)]
        self.assertEqual(set(cell), {oo2font.INK})
        self.assertEqual(rows[y0 - 1][x0], oo2font.GRID)
        self.assertEqual(rows[y0][x0 - 1], oo2font.GRID)

        # The title, "Ag 8x16", in the font itself: its A has ink; its 8 doesn't (the test font has no 8).
        def ink(i):
            return oo2font.INK in [rows[y][x] for y in range(2 * s, 18 * s)
                                   for x in range((2 + i * 8) * s, (2 + (i + 1) * 8) * s)]
        self.assertTrue(ink(0))
        self.assertFalse(ink(3))


class CardFonts(Case):
    def test_each_family_converts_and_carries_its_licence(self):
        # oodos2/fonts/card.txt made as the card's build makes it (tools/mkfonts.py): each family a font or more that
        # OODOS loads, with an A; its licence; and ABOUT.TXT with the Licence: line FONT shows. Every font source in
        # oodos2/fonts/ goes on the card: none is kept and forgotten.
        manifest = os.path.join(FONTS, "card.txt")
        out = os.path.join(self.tmp.name, "fonts")
        fams = mkfonts.make(manifest, out)
        self.assertIn("OO Term", fams)
        for fam, files in fams.items():
            names = [n for n, _ in files]
            about = dict(files)["ABOUT.TXT"].decode("ascii")
            self.assertTrue(any(line.startswith("Licence: ") and line[9:].strip() for line in about.splitlines()),
                            f"{fam}/ABOUT.TXT: no Licence: line for FONT")
            self.assertTrue(any(n.upper().startswith(("LICENSE", "OFL")) for n in names), f"{fam}: no licence file")
            for n, data in files:
                if n.endswith(".PSF"):
                    w, h, cells, _ = oo2font.read_psf2(data, n)
                    self.assertTrue(1 <= w <= oo2font.LOAD_W and 1 <= h <= oo2font.LOAD_H, f"{fam}/{n}: {w}x{h}")
                    self.assertTrue(any(cells[ord("A")]), f"{fam}/{n}: no A")
        used = {os.path.normpath(os.path.join(mkfonts.ROOT, src)) for _, _, src, _ in mkfonts.read_manifest(manifest)}
        used.add(OOTERM_BDF)            # (OO Term 8x16's, by way of ooterm16.bin: the test below)
        for d in sorted(os.listdir(FONTS)):
            folder = os.path.join(FONTS, d)
            for n in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
                if n.endswith((".bdf", ".bin")):
                    self.assertTrue(os.path.join(folder, n) in used, f"{d}/{n}: not in card.txt")

    def test_the_command_writes_what_the_builds_use(self):
        # The kernel's raw bytes from the BDF, and the card's PSF2 from them (oodos2/kernel's and oodos2's Makefiles).
        raw, psf = os.path.join(self.tmp.name, "f.bin"), os.path.join(self.tmp.name, "f.psf")
        self.assertEqual(self.run_main([OOTERM_BDF, raw, "--format", "raw"])[0], 0)
        self.assertEqual(self.run_main(["--quiet", "--raw", "8x16", raw, psf])[0], 0)
        with open(raw, "rb") as f, open(OOTERM, "rb") as g:
            self.assertEqual(f.read(), g.read())
        with open(psf, "rb") as f, open(OOTERM, "rb") as g:
            self.assertEqual(f.read()[32:32 + 4096], g.read())


if __name__ == "__main__":
    unittest.main(verbosity=1)
