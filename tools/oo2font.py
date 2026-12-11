#!/usr/bin/env python3
"""oo2font.py: an 8 x 16 bitmap font as code page 437's 256 glyphs, for the console and SYSTEM:/System/Fonts.

    python3 -I tools/oo2font.py [--raw 8x16] [--format psf2|raw] INPUT OUTPUT

INPUT is a BDF font, its glyphs found by Unicode, or with --raw 8x16 a raw font: 256 glyphs of 16 bytes in code page
437's order, as oo2/font/vga8x16.bin is. OUTPUT is written as:

    psf2    (the default) a PC Screen Font, version 2: its 32-byte header, the 256 glyphs, and a Unicode table saying
            which character each glyph is (code page 437's); for the font manager (hw/future/font-manager.md, which
            names this tool oo2font)
    raw     4,096 bytes, character c's row r at c * 16 + r, its leftmost pixel in bit 7: the kernel's console font
            (oodos2/kernel/video.s carries it in BOOT.BIN; the video card's text layer reads it so)

Code page 437 is the IBM PC's, the console's: codes 1-31 its graphic symbols (smiling faces, card suits, arrows),
127 a house, 128-255 accented letters, box drawing, shading, Greek and mathematics. Code 0 is blank. A BDF that lacks
a character code page 437 needs is refused, never quietly left blank, as is a glyph that doesn't fit the 8 x 16 cell.
So far: BDF and raw input, the 8 x 16 cell; the design's other inputs, sizes and options come with the font manager.

Our own code (MIT, as oodos is), the Python standard library only. It reads a font as data and runs nothing from it.
"""

import argparse
import struct
import sys

WIDTH, HEIGHT, COUNT = 8, 16, 256
RAW_SIZE = COUNT * HEIGHT

# Code page 437's characters below 128 that aren't ASCII's: codes 1-31 and 127 as the PC's screen shows them.
_LOW = [0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A,
        0x266B, 0x263C, 0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192,
        0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC]


def cp437():
    """Code page 437's 256 codes as Unicode code points; code 0 None (blank)."""
    table = [None] + _LOW + list(range(32, 127)) + [0x2302]
    table += [ord(bytes([c]).decode("cp437")) for c in range(128, 256)]
    assert len(table) == COUNT
    return table


PSF2_MAGIC = 0x864AB572
PSF2_HAS_UNICODE_TABLE = 1
PSF2_HEADER = struct.Struct("<8I")       # magic, version, header size, flags, glyphs, bytes a glyph, height, width
PSF2_SEPARATOR = 0xFF


def read_bdf(path):
    """A BDF font's glyphs as {code point: 16 rows of bytes, leftmost pixel in bit 7}, each placed in the 8 x 16 cell
    by its BBX against the font's ascent."""
    ascent = None
    glyphs = {}
    enc = bbx = rows = None
    with open(path, encoding="latin-1") as f:
        for n, line in enumerate(f, 1):
            word = line.split()
            if not word:
                continue
            key = word[0]
            if rows is not None:
                if key == "ENDCHAR":
                    if enc is not None and enc >= 0:
                        glyphs[enc] = _place(rows, bbx, ascent, path, enc)
                    enc = bbx = rows = None
                else:
                    rows.append((int(word[0], 16), 4 * len(word[0])))   # the row, and how many bits it has
                continue
            if key == "FONT_ASCENT":
                ascent = int(word[1])
            elif key == "ENCODING":
                enc = int(word[1])
            elif key == "BBX":
                bbx = tuple(int(v) for v in word[1:5])
            elif key == "BITMAP":
                if ascent is None or bbx is None:
                    raise ValueError(f"{path}:{n}: a BITMAP before FONT_ASCENT or its BBX")
                rows = []
    return glyphs


def _place(rows, bbx, ascent, path, enc):
    """A BDF glyph's rows (each its value and its width in bits, the leftmost pixel the high bit) in the 8 x 16 cell:
    its BBX's width, height and offsets from the cell's left and the baseline, the baseline ascent rows down."""
    w, h, xoff, yoff = bbx
    if len(rows) != h:
        raise ValueError(f"{path}: U+{enc:04X}: {len(rows)} rows, its BBX says {h}")
    cell = bytearray(HEIGHT)
    top = ascent - (yoff + h)           # the glyph's first row, counted down from the cell's top
    for i, (bits, nbits) in enumerate(rows):
        for x in range(min(w, nbits)):
            if bits >> (nbits - 1 - x) & 1:
                cx, cy = xoff + x, top + i
                if not (0 <= cx < WIDTH and 0 <= cy < HEIGHT):
                    raise ValueError(f"{path}: U+{enc:04X} doesn't fit an {WIDTH} x {HEIGHT} cell")
                cell[cy] |= 0x80 >> cx
    return bytes(cell)


def from_bdf(path):
    """Code page 437's 256 glyphs from a BDF, in code order: 4,096 bytes."""
    glyphs = read_bdf(path)
    out = bytearray()
    missing = []
    for code, cp in enumerate(cp437()):
        if cp is None:
            out += bytes(HEIGHT)
        elif cp in glyphs:
            out += glyphs[cp]
        else:
            missing.append(f"{code} (U+{cp:04X})")
    if missing:
        raise ValueError(f"{path} lacks code page 437's " + ", ".join(missing))
    return bytes(out)


def to_psf2(raw):
    """A raw 256-glyph font as PSF2, with code page 437's Unicode table."""
    if len(raw) != RAW_SIZE:
        raise ValueError(f"a raw font is {RAW_SIZE} bytes, not {len(raw)}")
    head = PSF2_HEADER.pack(PSF2_MAGIC, 0, PSF2_HEADER.size, PSF2_HAS_UNICODE_TABLE, COUNT, HEIGHT, HEIGHT, WIDTH)
    table = bytearray()
    for cp in cp437():
        if cp is not None:
            table += chr(cp).encode("utf-8")
        table.append(PSF2_SEPARATOR)
    return head + raw + bytes(table)


def read_psf2(data):
    """A PSF2 font as (width, height, glyphs, unicode): its glyphs a list of bytes, and unicode, if it has a table,
    each glyph's list of code points (sequences, which the table may hold, are left out)."""
    if len(data) < PSF2_HEADER.size:
        raise ValueError("not a PSF2 font: too short")
    magic, version, size, flags, count, charsize, height, width = PSF2_HEADER.unpack_from(data)
    if magic != PSF2_MAGIC or version != 0:
        raise ValueError("not a PSF2 font")
    end = size + count * charsize
    if charsize != height * ((width + 7) // 8) or len(data) < end:
        raise ValueError("a PSF2 font's glyphs don't fit it")
    glyphs = [data[size + i * charsize:size + (i + 1) * charsize] for i in range(count)]
    unicode = None
    if flags & PSF2_HAS_UNICODE_TABLE:
        unicode = []
        for entry in data[end:].split(bytes([PSF2_SEPARATOR]))[:count]:
            unicode.append([ord(c) for c in entry.split(b"\xfe")[0].decode("utf-8")])
        if len(unicode) != count:
            raise ValueError("a PSF2 font's Unicode table is short")
    return width, height, glyphs, unicode


def convert(src, raw=False):
    """INPUT (a BDF, or with raw a raw font) as the raw 4,096 bytes."""
    if not raw:
        return from_bdf(src)
    with open(src, "rb") as f:
        data = f.read()
    if len(data) != RAW_SIZE:
        raise ValueError(f"{src}: a raw 8x16 font is {RAW_SIZE} bytes, not {len(data)}")
    return data


def main(argv):
    ap = argparse.ArgumentParser(description="an 8 x 16 font as code page 437's 256 glyphs")
    ap.add_argument("input", help="a BDF font, or with --raw a raw font in code page 437's order")
    ap.add_argument("output", help="the font written")
    ap.add_argument("--raw", metavar="WxH", help="INPUT is raw glyphs of this cell (8x16 only, so far)")
    ap.add_argument("--format", choices=("psf2", "raw"), default="psf2", help="psf2 (default) or raw")
    a = ap.parse_args(argv)
    if a.raw not in (None, f"{WIDTH}x{HEIGHT}"):
        ap.error(f"--raw {a.raw}: only {WIDTH}x{HEIGHT} so far")
    try:
        glyphs = convert(a.input, raw=a.raw is not None)
    except (OSError, ValueError) as e:
        print(f"oo2font: {e}", file=sys.stderr)
        return 1
    with open(a.output, "wb") as f:
        f.write(glyphs if a.format == "raw" else to_psf2(glyphs))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
