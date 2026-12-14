#!/usr/bin/env python3
"""oo2font.py: a bitmap font as code page 437's 256 glyphs, a PC Screen Font (PSF2) for SYSTEM:/System/Fonts.

    python3 -I tools/oo2font.py [options] INPUT [OUTPUT]

      INPUT                 a BDF (.bdf), PCF (.pcf), OTB (.otb, an OpenType file of bitmaps) or PSF (.psf,
                            version 1 or 2) font, any of them gzipped (.pcf.gz), or with --raw a raw font
      OUTPUT                the font written (PSF2 by default); it may be left out with --preview
      --raw WxH             INPUT is raw: 256 glyphs of the cell WxH in code page 437's order, each row ceil(W / 8)
                            bytes, the leftmost pixel in the top bit (oo2/font/vga8x16.bin, the ROM's form)
      --size WxH            the cell (default: the font's own, from its ascent and descent, or its bounding box);
                            an OTB's strike to take
      --name FAMILY         the family's name, for the preview and the report (default: the font's own)
      --preview FILE.PNG    the 256 glyphs in a 16 x 16 grid, each cell outlined, the codes along the edges
      --fill-boxes          draw the shades, box-drawing and block characters (B0-DF) the font lacks
      --strict              refuse a font that lacks any of code page 437's characters
      --format psf2|raw     psf2 (the default); raw, the glyphs alone, as --raw reads them (the kernel's console
                            font, oodos2/kernel/video.s, is 8x16 raw)
      --quiet               say nothing but errors

The design is the font manager's (hw/future/font-manager.md, sections 1 and 2, in oodos's history). On the OO-2 a font
is a PSF2 file: its 32-byte header, 256 glyphs in code page 437's order (glyph n draws code n, so the kernel never maps
a code) and a Unicode table saying which character each glyph is. A cell font, 1-8 pixels wide and 1-16 high, is what
OODOS 2.9 loads; an 8x16 font's glyphs, from the header's end, are a text layer's font byte for byte.

What it does to a font:

- Each code's character is looked for by its Unicode value (code page 437's: codes 1-31 and 127 the PC's pictures,
  128-255 Python's cp437 codec's; code 0 blank). A font keyed by code (a PSF without a Unicode table, a raw font, a
  BDF or PCF whose registry is IBM-437) is taken in code order. More glyphs than 256 are cut to those.
- A BDF's or PCF's registry says how its codes are read: ISO10646 as Unicode, ISO8859-1 as Latin-1, IBM-437 or CP437
  as code page 437 itself; another is refused, by name.
- Each glyph is placed in the cell by its box; one that falls outside, or glyphs that advance by different widths (a
  proportional font), are refused, the codes named.
- A character the font lacks is reported, by code and name, and its glyph left blank (space and code 0 are blank
  anyway); --strict refuses instead. --fill-boxes first draws the shades (B0-B2), the box-drawing characters
  (B3-DA) and the blocks (DB-DF) that are missing, from the cell's geometry, by code of ours: such a font still
  draws D-Flat's frames. (The glyphs it draws become part of that font, under its licence.)
- A 9-pixel-wide font (the VGA's 9-dot cell) is cut to 8 when its ninth column is blank, or, in codes C0-DF, a copy of
  the eighth; otherwise it is refused. A cell larger than 8x16 is written as it is, with a warning that OODOS 2.9
  doesn't load it.
- It says what it did: the family, the cell, and what was cut, dropped, drawn or missing.

Our own code (MIT, as oodos is), Python 3.9 or later and its standard library only; the PNG is written with zlib. It
reads a font as data and runs nothing from it. A converted font is not ours: it keeps its own licence.
"""

import argparse
import gzip
import os
import struct
import sys
import unicodedata
import zlib

COUNT = 256                     # glyphs written: code page 437's
LOAD_W, LOAD_H = 8, 16          # the largest cell OODOS 2.9 loads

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


PSF1_MAGIC = b"\x36\x04"
PSF1_512, PSF1_HASTAB, PSF1_HASSEQ = 1, 2, 4
PSF2_MAGIC = 0x864AB572
PSF2_HAS_UNICODE_TABLE = 1
PSF2_HEADER = struct.Struct("<8I")       # magic, version, header size, flags, glyphs, bytes a glyph, height, width
PSF2_SEPARATOR, PSF2_SEQUENCE = 0xFF, 0xFE


class FontError(ValueError):
    """A font that can't be made into a PSF2 as asked."""


class Glyph:
    """A glyph as its source holds it: its box (w x h pixels, its bottom left corner xoff across and yoff up from the
    origin, BDF's sense), its rows top first (each a w-bit number, the leftmost pixel the high bit) and its advance
    (None if the source has none)."""
    __slots__ = ("w", "h", "xoff", "yoff", "rows", "advance")

    def __init__(self, w, h, xoff, yoff, rows, advance=None):
        if len(rows) != h:
            raise FontError(f"a glyph of {len(rows)} rows, its box says {h}")
        self.w, self.h, self.xoff, self.yoff, self.rows, self.advance = w, h, xoff, yoff, list(rows), advance


class Source:
    """A font as read: its name, its cell (width, height), its ascent (the cell's rows above the baseline), left (the
    cell's column of the origin), keyed ("unicode": glyphs by code point; "code": by code page 437's code), its glyphs
    ({key: Glyph}) and how many it had."""

    def __init__(self, name, width, height, ascent, left, keyed, glyphs, count=None):
        self.name, self.width, self.height, self.ascent, self.left = name, width, height, ascent, left
        self.keyed, self.glyphs = keyed, glyphs
        self.count = len(glyphs) if count is None else count


def _stem(path):
    """A file's name without its folder, ".gz" or extension: the name of a font that has no name of its own."""
    name = os.path.basename(path)
    if name.lower().endswith(".gz"):
        name = name[:-3]
    return os.path.splitext(name)[0]


def _cell_glyph(rows, w, h):
    """A glyph that is the whole cell (a PSF's or a raw font's)."""
    return Glyph(w, h, 0, 0, rows)


def _rows_of(data, w, h):
    """h rows of ceil(w / 8) bytes each, leftmost pixel in the first byte's top bit, as w-bit numbers."""
    rb = (w + 7) // 8
    return [int.from_bytes(data[r * rb:(r + 1) * rb], "big") >> (8 * rb - w) for r in range(h)]


def _keyed_by_registry(registry, encoding, what):
    reg, enc = (registry or "").upper(), (encoding or "").upper()
    if reg == "ISO10646" or (reg == "ISO8859" and enc == "1"):
        return "unicode"                 # (Latin-1's codes are Unicode's first 256)
    if reg in ("IBM-437", "CP437", "IBM437") or (reg in ("IBM", "CP") and enc == "437"):
        return "code"
    name = f"{registry}-{encoding}" if registry else "not given"
    raise FontError(f"{what}: its encoding is {name}: Unicode (ISO10646), Latin-1 (ISO8859-1) or IBM-437 is read")


# ---- BDF ------------------------------------------------------------------------------------------------------------

def read_bdf(path):
    """A BDF font, as text."""
    props = {}
    fbb = None
    glyphs = {}
    rows = None
    enc = bbx = dwidth = None
    count = 0
    with open(path, encoding="latin-1") as f:
        for n, line in enumerate(f, 1):
            word = line.split()
            if not word:
                continue
            key = word[0]
            if rows is not None:
                if key == "ENDCHAR":
                    if enc is not None and enc >= 0:
                        w, h, xoff, yoff = bbx
                        if len(rows) != h:
                            raise FontError(f"{path}:{n}: {len(rows)} rows, its BBX says {h}")
                        glyphs[enc] = Glyph(w, h, xoff, yoff, rows, dwidth)
                    enc = bbx = dwidth = rows = None
                else:
                    bits, nbits = int(word[0], 16), 4 * len(word[0])
                    rows.append(bits >> (nbits - bbx[0]) if nbits >= bbx[0] else bits << (bbx[0] - nbits))
                continue
            if key == "FONTBOUNDINGBOX":
                fbb = tuple(int(v) for v in word[1:5])
            elif key in ("FONT_ASCENT", "FONT_DESCENT", "CHARSET_REGISTRY", "CHARSET_ENCODING", "FAMILY_NAME"):
                props[key] = line.split(None, 1)[1].strip().strip('"')
            elif key == "FONT" and len(word) > 1:
                props["FONT"] = word[1]
            elif key == "STARTCHAR":
                count += 1
                enc = bbx = dwidth = None
            elif key == "ENCODING":
                enc = int(word[1])
            elif key == "DWIDTH":
                dwidth = int(word[1])
            elif key == "BBX":
                bbx = tuple(int(v) for v in word[1:5])
            elif key == "BITMAP":
                if bbx is None:
                    raise FontError(f"{path}:{n}: a BITMAP before its BBX")
                rows = []
    if fbb is None:
        raise FontError(f"{path}: no FONTBOUNDINGBOX: not a BDF font")
    registry, encoding = props.get("CHARSET_REGISTRY"), props.get("CHARSET_ENCODING")
    if registry is None and props.get("FONT", "").count("-") >= 14:     # an XLFD name says it last
        registry, encoding = props["FONT"].split("-")[13:15]
    keyed = _keyed_by_registry(registry, encoding, path)
    if "FONT_ASCENT" in props and "FONT_DESCENT" in props:
        ascent = int(props["FONT_ASCENT"])
        height = ascent + int(props["FONT_DESCENT"])
    else:
        ascent, height = fbb[1] + fbb[3], fbb[1]
    name = props.get("FAMILY_NAME") or _stem(path)
    return Source(name, fbb[0], height, ascent, max(0, -fbb[2]), keyed, glyphs, count)


# ---- PCF (X11's compiled bitmap fonts) ------------------------------------------------------------------------------

PCF_PROPERTIES, PCF_ACCELERATORS, PCF_METRICS, PCF_BITMAPS = 1, 2, 4, 8
PCF_BDF_ENCODINGS, PCF_BDF_ACCELERATORS = 32, 256
PCF_COMPRESSED_METRICS = 0x100
_REVERSE = bytes(int(f"{b:08b}"[::-1], 2) for b in range(256))


def read_pcf(path, data):
    """A PCF font: a table of contents, then typed tables, each with its own format word (byte and bit order, the
    rows' padding, the scan unit)."""
    if data[:4] != b"\x01fcp":
        raise FontError(f"{path}: not a PCF font")
    toc = {}
    (ntables,) = struct.unpack_from("<I", data, 4)
    for i in range(ntables):
        typ, _fmt, _size, off = struct.unpack_from("<4I", data, 8 + 16 * i)
        toc[typ] = off

    def table(typ):
        if typ not in toc:
            raise FontError(f"{path}: a PCF font without its table {typ}")
        off = toc[typ]
        (fmt,) = struct.unpack_from("<I", data, off)
        return fmt, ">" if fmt & 4 else "<", off + 4

    # Properties: the registry, the family, the ascent and descent.
    fmt, e, p = table(PCF_PROPERTIES)
    (nprops,) = struct.unpack_from(e + "i", data, p)
    p += 4
    raw = [struct.unpack_from(e + "ibi", data, p + 9 * i) for i in range(nprops)]
    p += 9 * nprops + (4 - (nprops & 3) if nprops & 3 else 0)
    (slen,) = struct.unpack_from(e + "i", data, p)
    strings = data[p + 4:p + 4 + slen]

    def string(off):
        return strings[off:strings.index(b"\0", off)].decode("latin-1")
    props = {string(n): (string(v) if s else v) for n, s, v in raw}

    # Metrics: each glyph's bearings, advance, ascent and descent.
    fmt, e, p = table(PCF_METRICS)
    if fmt & PCF_COMPRESSED_METRICS:
        (n,) = struct.unpack_from(e + "h", data, p)
        metrics = [tuple(b - 0x80 for b in data[p + 2 + 5 * i:p + 7 + 5 * i]) for i in range(n)]
    else:
        (n,) = struct.unpack_from(e + "i", data, p)
        metrics = [struct.unpack_from(e + "5h", data, p + 4 + 12 * i) for i in range(n)]

    # Bitmaps: made MSB-first bytes, left to right.
    fmt, e, p = table(PCF_BITMAPS)
    (n,) = struct.unpack_from(e + "i", data, p)
    offsets = struct.unpack_from(e + f"{n}i", data, p + 4)
    sizes = struct.unpack_from(e + "4i", data, p + 4 + 4 * n)
    start = p + 4 + 4 * n + 16
    bits = data[start:start + sizes[fmt & 3]]
    pad, unit, msbyte, msbit = 1 << (fmt & 3), 1 << ((fmt >> 4) & 3), bool(fmt & 4), bool(fmt & 8)
    if not msbit:
        bits = bits.translate(_REVERSE)
    if msbyte != msbit and unit > 1:
        bits = b"".join(bits[i:i + unit][::-1] for i in range(0, len(bits), unit))

    # Encodings: a code's glyph, by its two bytes.
    fmt, e, p = table(PCF_BDF_ENCODINGS)
    min2, max2, min1, max1, _default = struct.unpack_from(e + "5h", data, p)
    span = max2 - min2 + 1
    index = struct.unpack_from(e + f"{span * (max1 - min1 + 1)}H", data, p + 10)

    keyed = _keyed_by_registry(props.get("CHARSET_REGISTRY"), props.get("CHARSET_ENCODING"), path)
    glyphs = {}
    for b1 in range(min1, max1 + 1):
        for b2 in range(min2, max2 + 1):
            i = index[(b1 - min1) * span + (b2 - min2)]
            if i == 0xFFFF or i >= len(metrics):
                continue
            lsb, rsb, adv, asc, desc = metrics[i][:5]
            w, h = max(rsb - lsb, 0), max(asc + desc, 0)
            stride = (w + 8 * pad - 1) // (8 * pad) * pad
            rows = _rows_of(b"".join(bits[offsets[i] + r * stride:offsets[i] + r * stride + (w + 7) // 8]
                                     for r in range(h)), w, h) if w else [0] * h
            glyphs[b1 << 8 | b2] = Glyph(w, h, lsb, -desc, rows, adv)

    accel = PCF_BDF_ACCELERATORS if PCF_BDF_ACCELERATORS in toc else PCF_ACCELERATORS
    fmt, e, p = table(accel)
    font_ascent, font_descent = struct.unpack_from(e + "2i", data, p + 8)
    minb = struct.unpack_from(e + "5h", data, p + 20)
    maxb = struct.unpack_from(e + "5h", data, p + 32)
    if isinstance(props.get("FONT_ASCENT"), int) and isinstance(props.get("FONT_DESCENT"), int):
        font_ascent, font_descent = props["FONT_ASCENT"], props["FONT_DESCENT"]
    name = props.get("FAMILY_NAME") or _stem(path)
    return Source(name, maxb[2], font_ascent + font_descent, font_ascent, max(0, -minb[0]), keyed, glyphs,
                  len(metrics))


# ---- OTB (an OpenType file with only bitmaps: EBLC, EBDT and cmap) ---------------------------------------------------

def _cmap(data, off):
    """The cmap table's best Unicode subtable (format 4 or 12): {code point: glyph ID}."""
    (n,) = struct.unpack_from(">H", data, off + 2)
    best = None
    for i in range(n):
        plat, enc, sub = struct.unpack_from(">HHI", data, off + 4 + 8 * i)
        (fmt,) = struct.unpack_from(">H", data, off + sub)
        rank = {(3, 10): 4, (0, 4): 4, (0, 6): 4, (3, 1): 3, (0, 3): 3, (0, 1): 2, (0, 0): 2}.get((plat, enc), 0)
        if fmt in (4, 12) and rank and (best is None or rank > best[0]):
            best = (rank, off + sub, fmt)
    if best is None:
        raise FontError("an OTB font with no Unicode cmap")
    _, p, fmt = best
    out = {}
    if fmt == 12:
        (ngroups,) = struct.unpack_from(">I", data, p + 12)
        for g in range(ngroups):
            first, last, gid = struct.unpack_from(">3I", data, p + 16 + 12 * g)
            for c in range(first, last + 1):
                out[c] = gid + c - first
        return out
    (segx2,) = struct.unpack_from(">H", data, p + 6)
    seg = segx2 // 2
    ends = struct.unpack_from(f">{seg}H", data, p + 14)
    starts = struct.unpack_from(f">{seg}H", data, p + 16 + segx2)
    deltas = struct.unpack_from(f">{seg}h", data, p + 16 + 2 * segx2)
    ro_at = p + 16 + 3 * segx2
    ranges = struct.unpack_from(f">{seg}H", data, ro_at)
    for i in range(seg):
        for c in range(starts[i], ends[i] + 1):
            if c == 0xFFFF:
                continue
            if ranges[i] == 0:
                gid = (c + deltas[i]) & 0xFFFF
            else:
                (gid,) = struct.unpack_from(">H", data, ro_at + 2 * i + ranges[i] + 2 * (c - starts[i]))
                gid = (gid + deltas[i]) & 0xFFFF if gid else 0
            if gid:
                out[c] = gid
    return out


def _otb_name(data, tables):
    """The name table's family (name 1), or None."""
    if b"name" not in tables:
        return None
    off = tables[b"name"]
    _, n, strs = struct.unpack_from(">3H", data, off)
    found = {}
    for i in range(n):
        plat, _enc, _lang, nid, ln, so = struct.unpack_from(">6H", data, off + 6 + 12 * i)
        if nid == 1:
            raw = data[off + strs + so:off + strs + so + ln]
            found[plat] = raw.decode("utf-16-be" if plat in (0, 3) else "latin-1", "replace")
    return found.get(3) or found.get(0) or found.get(1)


def read_otb(path, data, size=None):
    """An OTB font: the strike (bitmap size) asked for, or its only one; its glyphs through the cmap."""
    (ntables,) = struct.unpack_from(">H", data, 4)
    tables = {}
    for i in range(ntables):
        tag, _sum, off, _len = struct.unpack_from(">4sIII", data, 12 + 16 * i)
        tables[tag] = off
    eblc = tables.get(b"EBLC", tables.get(b"bloc"))
    ebdt = tables.get(b"EBDT", tables.get(b"bdat"))
    if eblc is None or ebdt is None or b"cmap" not in tables:
        raise FontError(f"{path}: an OpenType font without bitmaps (EBLC, EBDT and cmap)")
    (nsizes,) = struct.unpack_from(">I", data, eblc + 4)
    strikes = []
    for s in range(nsizes):
        base = eblc + 8 + 48 * s
        arr, _tsize, nsub, _color = struct.unpack_from(">4I", data, base)
        hori = struct.unpack_from(">bbBbbbbbbbbb", data, base + 16)
        _first, _last, _ppemx, ppemy, depth, _flags = struct.unpack_from(">HHBBBb", data, base + 40)
        strikes.append((hori[2], hori[0] - hori[1], hori, ppemy, depth, arr, nsub))
    sizes = ", ".join(f"{s[0]}x{s[1]}" for s in strikes)
    if size:
        chosen = [s for s in strikes if s[1] == size[1] or s[3] == size[1]]
        if not chosen:
            raise FontError(f"{path}: no strike {size[0]}x{size[1]} (it has {sizes})")
    elif len(strikes) == 1:
        chosen = strikes
    else:
        raise FontError(f"{path}: {len(strikes)} strikes ({sizes}): --size says which")
    width, height, hori, _ppem, depth, arr, nsub = chosen[0]
    if depth != 1:
        raise FontError(f"{path}: {depth} bits a pixel: 1 is read")

    located = {}                                     # glyph ID: (image format, its data's place, its index metrics)
    for j in range(nsub):
        first, last, addl = struct.unpack_from(">HHI", data, eblc + arr + 8 * j)
        h = eblc + arr + addl
        ifmt, imgfmt, imgoff = struct.unpack_from(">HHI", data, h)
        p, n = h + 8, last - first + 1
        if ifmt in (1, 3):
            f = ">I" if ifmt == 1 else ">H"
            step = struct.calcsize(f)
            offs = [struct.unpack_from(f, data, p + step * i)[0] for i in range(n + 1)]
            for i in range(n):
                if offs[i + 1] > offs[i]:
                    located[first + i] = (imgfmt, ebdt + imgoff + offs[i], None)
        elif ifmt == 2:
            (isize,) = struct.unpack_from(">I", data, p)
            big = struct.unpack_from(">BBbbB", data, p + 4)
            for i in range(n):
                located[first + i] = (imgfmt, ebdt + imgoff + isize * i, big)
        elif ifmt == 4:
            (count,) = struct.unpack_from(">I", data, p)
            pairs = [struct.unpack_from(">HH", data, p + 4 + 4 * i) for i in range(count + 1)]
            for i in range(count):
                located[pairs[i][0]] = (imgfmt, ebdt + imgoff + pairs[i][1], None)
        elif ifmt == 5:
            (isize,) = struct.unpack_from(">I", data, p)
            big = struct.unpack_from(">BBbbB", data, p + 4)
            (count,) = struct.unpack_from(">I", data, p + 12)
            ids = struct.unpack_from(f">{count}H", data, p + 16)
            for i, gid in enumerate(ids):
                located[gid] = (imgfmt, ebdt + imgoff + isize * i, big)
        else:
            raise FontError(f"{path}: index format {ifmt}")

    def glyph(gid):
        imgfmt, p, big = located[gid]
        if imgfmt in (1, 2):
            h, w, bx, by, adv = struct.unpack_from(">BBbbB", data, p)
            p += 5
        elif imgfmt in (6, 7):
            h, w, bx, by, adv = struct.unpack_from(">BBbbB", data, p)
            p += 8
        elif imgfmt == 5 and big:
            h, w, bx, by, adv = big
        else:
            raise FontError(f"{path}: image format {imgfmt}")
        if imgfmt in (1, 6):
            rows = _rows_of(data[p:p + h * ((w + 7) // 8)], w, h) if w else [0] * h
        else:                                       # bit-aligned: the rows one after another, no padding
            nbytes = (w * h + 7) // 8
            whole, nbits = int.from_bytes(data[p:p + nbytes], "big"), 8 * nbytes
            rows = [(whole >> (nbits - (r + 1) * w)) & ((1 << w) - 1) for r in range(h)]
        return Glyph(w, h, bx, by - h, rows, adv)

    glyphs = {}
    for cp, gid in _cmap(data, tables[b"cmap"]).items():
        if gid in located:
            glyphs[cp] = glyph(gid)
    name = _otb_name(data, tables) or _stem(path)
    return Source(name, width, height, hori[0], max(0, -hori[6]), "unicode", glyphs, len(located))


# ---- PSF, raw --------------------------------------------------------------------------------------------------------

def read_psf(path, data):
    """A PSF font, version 1 or 2: by its Unicode table if it has one, else in code order."""
    stem = _stem(path)
    if data[:2] == PSF1_MAGIC:
        mode, height = data[2], data[3]
        count, width, start = (512 if mode & PSF1_512 else 256), 8, 4
        end = start + count * height
        if height < 1 or len(data) < end:
            raise FontError(f"{path}: a PSF1 font's glyphs don't fit it")
        cells = [_rows_of(data[start + i * height:start + (i + 1) * height], 8, height) for i in range(count)]
        uni = None
        if mode & (PSF1_HASTAB | PSF1_HASSEQ):
            uni, p = [], end
            for _ in range(count):
                cps, seq = [], False
                while p + 2 <= len(data):
                    (v,) = struct.unpack_from("<H", data, p)
                    p += 2
                    if v == 0xFFFF:
                        break
                    if v == 0xFFFE:
                        seq = True
                    elif not seq:
                        cps.append(v)
                uni.append(cps)
    else:
        width, height, cells, uni = read_psf2(data, path)
    glyphs = {}
    if uni is None:
        for i, rows in enumerate(cells[:COUNT]):
            glyphs[i] = _cell_glyph(rows, width, height)
        keyed = "code"
    else:
        for i, cps in enumerate(uni):
            for cp in cps:
                glyphs.setdefault(cp, _cell_glyph(cells[i], width, height))
        keyed = "unicode"
    return Source(stem, width, height, height, 0, keyed, glyphs, len(cells))


def read_psf2(data, path="a PSF2 font"):
    """A PSF2 font as (width, height, glyphs, unicode): each glyph its rows (width-bit numbers), and unicode, if it
    has a table, each glyph's code points (sequences, which the table may hold, left out)."""
    if len(data) < PSF2_HEADER.size:
        raise FontError(f"{path}: not a PSF font: too short")
    magic, version, size, flags, count, charsize, height, width = PSF2_HEADER.unpack_from(data)
    if magic != PSF2_MAGIC or version != 0:
        raise FontError(f"{path}: not a PSF font")
    end = size + count * charsize
    if width < 1 or height < 1 or charsize != height * ((width + 7) // 8) or len(data) < end:
        raise FontError(f"{path}: a PSF2 font's glyphs don't fit it")
    cells = [_rows_of(data[size + i * charsize:size + (i + 1) * charsize], width, height) for i in range(count)]
    uni = None
    if flags & PSF2_HAS_UNICODE_TABLE:
        uni = []
        for entry in data[end:].split(bytes([PSF2_SEPARATOR]))[:count]:
            uni.append([ord(c) for c in entry.split(bytes([PSF2_SEQUENCE]))[0].decode("utf-8")])
        if len(uni) != count:
            raise FontError(f"{path}: a PSF2 font's Unicode table is short")
    return width, height, cells, uni


def read_raw(path, data, w, h):
    """256 glyphs of a w x h cell in code page 437's order."""
    size = COUNT * h * ((w + 7) // 8)
    if len(data) != size:
        raise FontError(f"{path}: a raw {w}x{h} font is {size} bytes, not {len(data)}")
    step = size // COUNT
    glyphs = {i: _cell_glyph(_rows_of(data[i * step:(i + 1) * step], w, h), w, h) for i in range(COUNT)}
    return Source(_stem(path), w, h, h, 0, "code", glyphs)


def read_font(path, raw=None, size=None):
    """INPUT as a Source, by its form: raw if asked, else by its first bytes."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:2] == b"\x1f\x8b":                         # gzipped (a .pcf.gz, a .psf.gz)
        data = gzip.decompress(data)
    if raw:
        return read_raw(path, data, *raw)
    if data[:2] == PSF1_MAGIC or data[:4] == struct.pack("<I", PSF2_MAGIC):
        return read_psf(path, data)
    if data[:4] == b"\x01fcp":
        return read_pcf(path, data)
    if data[:4] in (b"\x00\x01\x00\x00", b"true"):
        return read_otb(path, data, size)
    if data.lstrip()[:9] == b"STARTFONT":
        return read_bdf(path)
    raise FontError(f"{path}: not a font read here (BDF, PCF, OTB, PSF, or raw with --raw WxH)")


# ---- the 256 glyphs -------------------------------------------------------------------------------------------------

def place(src, g, w, h, what):
    """A source glyph in the w x h cell, by its box against the source's baseline and origin: h rows of w bits."""
    cell = [0] * h
    top = src.ascent - (g.yoff + g.h)                   # its first row, counted down from the cell's top
    col = src.left + g.xoff                             # its first column
    low = (1 << 64) - 1
    for i, row in enumerate(g.rows):
        if not row:
            continue
        v = row << (64 + w - col - g.w)                 # the cell's columns are bits 64 to 64 + w - 1
        y = top + i
        if not 0 <= y < h or v & low or v >> (64 + w):
            raise FontError(f"{what} doesn't fit the {w}x{h} cell")
        cell[y] |= v >> 64
    return cell


def name_of(code, cp=None):
    """A code as the report says it: its hex and its character's name, lower case ("B3 box drawings light vertical")."""
    cp = cp437()[code] if cp is None else cp
    return f"{code:02X} " + (unicodedata.name(chr(cp), f"U+{cp:04X}").lower() if cp is not None else "blank")


def select(src, w, h, fill=False, strict=False):
    """Code page 437's 256 glyphs from src, in code order, each h rows of w bits; and the report's notes, a list of
    (kind, text), kind one of "cut", "drawn", "missing"."""
    table = cp437()
    out, missing, drawn, advances = [], [], [], {}
    for code, cp in enumerate(table):
        key = code if src.keyed == "code" else cp
        g = src.glyphs.get(key) if key is not None else None
        if g is None:
            if fill and (code in BOX_ARMS or code in SHADES or code in BLOCKS):
                out.append(draw_box(code, w, h))
                drawn.append(code)
                continue
            if code not in (0, 32) and cp is not None:
                missing.append(code)
            out.append([0] * h)
            continue
        if g.advance:
            advances.setdefault(g.advance, []).append(code)
        out.append(place(src, g, w, h, f"{src.name}: {name_of(code, cp)}"))
    if len(advances) > 1:
        common = max(advances, key=lambda a: len(advances[a]))
        odd = sorted(c for a, cs in advances.items() if a != common for c in cs)
        raise FontError(f"{src.name}: a proportional font: " + ", ".join(f"{c:02X}" for c in odd[:16]) +
                        (" and more" if len(odd) > 16 else "") + f" advance otherwise than the rest's {common}")
    notes = []
    if src.count > COUNT:
        notes.append(("cut", f"{src.count} glyphs in the source, cut to code page 437's 256"))
    if drawn:
        notes.append(("drawn", "drawn by --fill-boxes: " + _ranges(drawn)))
    if missing:
        text = "missing, left blank: " + "; ".join(name_of(c) for c in missing)
        if strict:
            raise FontError(f"{src.name}: --strict: {text}")
        notes.append(("missing", text))
    return out, notes


def _ranges(codes):
    """Codes as hex runs: "B0-B2, C4"."""
    runs = []
    for c in codes:
        if runs and c == runs[-1][1] + 1:
            runs[-1][1] = c
        else:
            runs.append([c, c])
    return ", ".join(f"{a:02X}" if a == b else f"{a:02X}-{b:02X}" for a, b in runs)


def drop_ninth(cells):
    """A 9-wide font's glyphs cut to 8: its ninth column must be blank, or in codes C0-DF repeat the eighth."""
    bad = []
    for code, rows in enumerate(cells):
        ninth = [r & 1 for r in rows]
        if any(ninth) and not (0xC0 <= code <= 0xDF and ninth == [(r >> 1) & 1 for r in rows]):
            bad.append(code)
    if bad:
        raise FontError("its ninth column holds more than a copy of the eighth, in " +
                        ", ".join(f"{c:02X}" for c in bad[:16]) + (" and more" if len(bad) > 16 else "") +
                        ": not cut to 8")
    return [[r >> 1 for r in rows] for rows in cells]


# ---- --fill-boxes: the shades, box-drawing and block characters, drawn from the cell -------------------------------

# Each box-drawing code's arms, up, down, left and right: 0 none, 1 a single line, 2 a double one.
BOX_ARMS = {
    0xB3: (1, 1, 0, 0), 0xB4: (1, 1, 1, 0), 0xB5: (1, 1, 2, 0), 0xB6: (2, 2, 1, 0), 0xB7: (0, 2, 1, 0),
    0xB8: (0, 1, 2, 0), 0xB9: (2, 2, 2, 0), 0xBA: (2, 2, 0, 0), 0xBB: (0, 2, 2, 0), 0xBC: (2, 0, 2, 0),
    0xBD: (2, 0, 1, 0), 0xBE: (1, 0, 2, 0), 0xBF: (0, 1, 1, 0), 0xC0: (1, 0, 0, 1), 0xC1: (1, 0, 1, 1),
    0xC2: (0, 1, 1, 1), 0xC3: (1, 1, 0, 1), 0xC4: (0, 0, 1, 1), 0xC5: (1, 1, 1, 1), 0xC6: (1, 1, 0, 2),
    0xC7: (2, 2, 0, 1), 0xC8: (2, 0, 0, 2), 0xC9: (0, 2, 0, 2), 0xCA: (2, 0, 2, 2), 0xCB: (0, 2, 2, 2),
    0xCC: (2, 2, 0, 2), 0xCD: (0, 0, 2, 2), 0xCE: (2, 2, 2, 2), 0xCF: (1, 0, 2, 2), 0xD0: (2, 0, 1, 1),
    0xD1: (0, 1, 2, 2), 0xD2: (0, 2, 1, 1), 0xD3: (2, 0, 0, 1), 0xD4: (1, 0, 0, 2), 0xD5: (0, 1, 0, 2),
    0xD6: (0, 2, 0, 1), 0xD7: (2, 2, 1, 1), 0xD8: (1, 1, 2, 2), 0xD9: (1, 0, 1, 0), 0xDA: (0, 1, 0, 1),
}
SHADES = (0xB0, 0xB1, 0xB2)
BLOCKS = (0xDB, 0xDC, 0xDD, 0xDE, 0xDF)


def _arm_stop(kind, near, other, opposite):
    """Where an arm's line stops, against the crossing arms: 0 at the centre, -1 at a double crossing's near line, +1
    at its far one. kind: the arm's (1 single, 2 double); near: the crossing arm on this line's side (for a single arm,
    either crossing arm), other: the one on the far side; opposite: the arm straight across."""
    if kind == 1:
        if near != 2 and other != 2:
            return 0                            # meets single lines, or none, at the centre
        if near == 2 and other == 2:            # a double line runs through: crossed (to the centre), or met
            return 0 if opposite else -1
        return 1                                # a double arm on one side: on to its far line
    if near == 2:
        return -1                               # turns into the crossing double arm's near line: an inner corner
    if opposite == 2 or other != 2:
        return 0                                # runs on through, or meets single lines at the centre
    return 1                                    # an outer corner: on to the crossing arm's far line


def draw_box(code, w, h):
    """Code page 437's shade, box-drawing or block character, drawn in the w x h cell: h rows of w bits. Lines run
    through the cell's middle (column (w - 1) // 2, row (h - 1) // 2), a double one's two lines either side of it."""
    px = [[0] * w for _ in range(h)]
    if code in SHADES:
        for y in range(h):
            for x in range(w):
                k = (x + 2 * (y % 2)) % 4
                px[y][x] = (k == 0, (x + y) % 2 == 0, k != 2)[code - 0xB0]
    elif code in BLOCKS:
        for y in range(h):
            for x in range(w):
                px[y][x] = {0xDB: True, 0xDC: y >= h // 2, 0xDD: x < w // 2, 0xDE: x >= w // 2,
                            0xDF: y < h // 2}[code]
    else:
        up, down, left, right = BOX_ARMS[code]
        cx, cy = (w - 1) // 2, (h - 1) // 2
        # Each arm: its kind, its sense (-1: from the top or left edge in, +1: from the centre on to the bottom or
        # right edge), vertical or not, the crossing arms on its lines' minus and plus sides, the arm opposite.
        arms = ((up, -1, True, left, right, down), (down, 1, True, left, right, up),
                (left, -1, False, up, down, right), (right, 1, False, up, down, left))
        for kind, sense, vertical, minus, plus, opposite in arms:
            if not kind:
                continue
            centre, across, length = (cy, cx, h) if vertical else (cx, cy, w)
            for o in ((0,) if kind == 1 else (-1, 1)):
                near, other = (plus, minus) if o > 0 else (minus, plus)
                end = centre - sense * _arm_stop(kind, near, other, opposite)
                for t in (range(0, end + 1) if sense < 0 else range(end, length)):
                    x, y = (across + o, t) if vertical else (t, across + o)
                    if 0 <= x < w and 0 <= y < h:
                        px[y][x] = 1
    return [sum(bit << (w - 1 - x) for x, bit in enumerate(row)) for row in px]


# ---- writing --------------------------------------------------------------------------------------------------------

def to_psf2(cells, w, h):
    """256 glyphs (h rows of w bits each) as PSF2, with code page 437's Unicode table."""
    rb = (w + 7) // 8
    head = PSF2_HEADER.pack(PSF2_MAGIC, 0, PSF2_HEADER.size, PSF2_HAS_UNICODE_TABLE, len(cells), h * rb, h, w)
    return head + to_raw(cells, w) + unicode_table()


def to_raw(cells, w):
    """The glyphs alone, each row ceil(w / 8) bytes, the leftmost pixel in the first byte's top bit."""
    rb = (w + 7) // 8
    return b"".join((r << (8 * rb - w)).to_bytes(rb, "big") for rows in cells for r in rows)


def unicode_table():
    """Code page 437's: each code's character in UTF-8, then FF (code 0's entry empty)."""
    out = bytearray()
    for cp in cp437():
        if cp is not None:
            out += chr(cp).encode("utf-8")
        out.append(PSF2_SEPARATOR)
    return bytes(out)


# ---- the preview: a PNG, written with zlib ------------------------------------------------------------------------

# Hex digits for the preview's edges, 3 x 5 pixels each (ours): each row 3 bits, the leftmost the high one.
_DIGITS = [[7, 5, 5, 5, 7], [2, 6, 2, 2, 7], [7, 1, 7, 4, 7], [7, 1, 3, 1, 7], [5, 5, 7, 1, 1],
           [7, 4, 7, 1, 7], [7, 4, 7, 5, 7], [7, 1, 2, 2, 2], [7, 5, 7, 5, 7], [7, 5, 7, 1, 7],
           [2, 5, 7, 5, 5], [6, 5, 6, 5, 6], [3, 4, 4, 4, 3], [6, 5, 5, 5, 6], [7, 4, 6, 4, 7],
           [7, 4, 6, 4, 4]]
WHITE, GRID, INK, LABEL = 255, 200, 0, 110
SCALE = 2                       # the preview's pixels a font's pixel, each way


def preview(cells, w, h, title, scale=SCALE):
    """The 256 glyphs as a greyscale PNG: the title above in the font itself, then a 16 x 16 grid, each cell
    outlined, the code's high digit down the left and its low digit along the top."""
    px, py = w + 1, h + 1                               # a cell's pitch: the glyph and a grid line
    title_h, labels = h + 4, 7
    gx, gy = 6, title_h + labels
    gw, gh = 16 * px + 1, 16 * py + 1
    width, height = max(gx + gw, 4 + len(title) * w) + 2, gy + gh + 2
    img = [[WHITE] * width for _ in range(height)]

    def draw(rows, bits, x0, y0, ink):
        for y, r in enumerate(rows):
            for x in range(bits):
                if r >> (bits - 1 - x) & 1:
                    img[y0 + y][x0 + x] = ink

    for i, ch in enumerate(title.encode("cp437", "replace")):
        draw(cells[ch], w, 2 + i * w, 2, INK)
    for i in range(16):
        draw(_DIGITS[i], 3, gx + i * px + 1 + max(0, (w - 3) // 2), title_h + 1, LABEL)
        draw(_DIGITS[i], 3, 1, gy + i * py + 1 + max(0, (h - 5) // 2), LABEL)
    for i in range(17):
        for y in range(gh):
            img[gy + y][gx + i * px] = GRID
        for x in range(gw):
            img[gy + i * py][gx + x] = GRID
    for code, rows in enumerate(cells):
        draw(rows, w, gx + (code % 16) * px + 1, gy + (code // 16) * py + 1, INK)
    rows = [bytes(v for v in row for _ in range(scale)) for row in img for _ in range(scale)]
    return png(width * scale, height * scale, rows)


def png(width, height, rows):
    """An 8-bit greyscale PNG of the rows (each width bytes), filter 0 on each."""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + r for r in rows)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


# ---- the command -----------------------------------------------------------------------------------------------------

def cell_size(text, what="a cell"):
    """WxH as (W, H)."""
    try:
        w, h = (int(v) for v in text.lower().split("x"))
    except ValueError:
        raise argparse.ArgumentTypeError(f"{what} {text}: WxH, as 8x16")
    if not (1 <= w <= 64 and 1 <= h <= 64):
        raise argparse.ArgumentTypeError(f"{what} {text}: 1-64 by 1-64")
    return w, h


def convert(path, raw=None, size=None, name=None, fill=False, strict=False):
    """INPUT made into code page 437's 256 glyphs: (cells, width, height, name, notes), notes a list of (kind, text),
    kind one of "cut", "drawn", "missing", "dropped" and "warning"."""
    src = read_font(path, raw, size)
    if name:
        src.name = name
    w, h = size if size else (src.width, src.height)
    cells, notes = select(src, w, h, fill, strict)
    if w == 9:
        try:
            cells = drop_ninth(cells)
        except FontError as e:
            raise FontError(f"{src.name}: a 9-wide font: {e}")
        w = 8
        notes.append(("dropped", "the ninth column dropped (blank, or a copy of the eighth in C0-DF)"))
    if w > LOAD_W or h > LOAD_H:
        notes.append(("warning", f"a {w}x{h} cell: written, but OODOS 2.9 loads cells up to {LOAD_W}x{LOAD_H}"))
    return cells, w, h, src.name, notes


def main(argv):
    ap = argparse.ArgumentParser(prog="oo2font", description="a bitmap font as code page 437's 256 glyphs, as PSF2")
    ap.add_argument("input", help="a BDF, PCF (.pcf.gz too), OTB or PSF font, or with --raw a raw font")
    ap.add_argument("output", nargs="?", help="the font written (may be left out with --preview)")
    ap.add_argument("--raw", metavar="WxH", type=lambda t: cell_size(t, "--raw"),
                    help="INPUT is 256 raw glyphs of this cell, in code page 437's order")
    ap.add_argument("--size", metavar="WxH", type=lambda t: cell_size(t, "--size"),
                    help="the cell (default: the font's); an OTB's strike")
    ap.add_argument("--name", metavar="FAMILY", help="the family's name (default: the font's own)")
    ap.add_argument("--preview", metavar="FILE.PNG", help="a PNG of the 256 glyphs")
    ap.add_argument("--fill-boxes", action="store_true", help="draw the shades, box-drawing and block characters "
                    "(B0-DF) the font lacks")
    ap.add_argument("--strict", action="store_true", help="refuse a font that lacks any of code page 437's characters")
    ap.add_argument("--format", choices=("psf2", "raw"), default="psf2", help="psf2 (the default) or raw")
    ap.add_argument("--quiet", action="store_true", help="say nothing but errors")
    a = ap.parse_args(argv)
    if not a.output and not a.preview:
        ap.error("OUTPUT, or --preview, or both")
    try:
        cells, w, h, name, notes = convert(a.input, a.raw, a.size, a.name, a.fill_boxes, a.strict)
    except (OSError, ValueError, struct.error, UnicodeDecodeError) as e:
        print(f"oo2font: {e}", file=sys.stderr)
        return 1
    if a.output:
        with open(a.output, "wb") as f:
            f.write(to_psf2(cells, w, h) if a.format == "psf2" else to_raw(cells, w))
    if a.preview:
        with open(a.preview, "wb") as f:
            f.write(preview(cells, w, h, f"{name} {w}x{h}"))
    for kind, text in notes:
        if kind == "warning":
            print(f"oo2font: {name} {w}x{h}: {text}", file=sys.stderr)
        elif not a.quiet:
            print(f"oo2font: {name} {w}x{h}: {text}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
