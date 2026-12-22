#!/usr/bin/env python3
# mkview.py: test_oo2_view's pictures (OODOS 2.14, oodos issue 179), made at the build, nothing third-party.
#
#   python3 -I mkview.py OUT
#
# Writes into OUT the files viewcard.img carries in SYSTEM.OOF's root, for VIEW to show, and beside each picture
# NAME.REF, what the host's decoder makes of it: "W H\n", then each pixel's red, green and blue, row by row from the
# top. The reference is the picture as this script made it, before it was written in the file's format, so it is
# what any decoder that reads the file right gives.
#
# Each picture's pixels come in a pattern that changes at every pixel (a hash of x and y), from colours that differ
# from one another by at least three of the screen's 16 levels in some channel, so a pixel out of place, a row
# flipped or a palette entry taken wrong shows as a wrong colour, while the card's rounding of a colour to its 4 bits
# doesn't. The colours carry low bits the screen drops (each 8-bit value a 4-bit level times 16, plus up to 15).
#
#   P1.BMP    1 bit a pixel, bottom-up, 37 x 30 (rows padded to 4 bytes)
#   P4.BMP    4 bits, top-down, 45 x 31
#   P8.BMP    8 bits, bottom-up, 50 x 26, a palette of 216 colours (biClrUsed)
#   P24.BMP   24 bits, bottom-up, 41 x 33 (each row padded by 1 byte): 216 colours, which the quantizer keeps
#   P24T.BMP  24 bits, top-down, 41 x 33, another pattern
#   P32.BMP   32 bits, BI_BITFIELDS with the usual masks, a 124-byte (V5) header, bottom-up, 30 x 20
#   OS2.BMP   8 bits, OS/2's 12-byte header (a palette of 3 bytes a colour), bottom-up, 20 x 14
#   PIC.SIX   a sixel image, 60 x 40, written here as an encoder writes one (repeats, a pass per colour)
#   WIDE.BMP  8 bits, bottom-up, 1300 x 100: wider than the screen, so VIEW scales it down
#   NOTE.TXT  text: not a picture
#   RLE.BMP   an 8-bit BMP with BI_RLE8: a kind VIEW doesn't show
#   SHORT.BMP P8.BMP cut short in its pixels: a damaged picture
import os
import struct
import sys

LEVELS = (0, 3, 6, 9, 12, 15)
COLOURS = [(r, g, b) for r in LEVELS for g in LEVELS for b in LEVELS]   # 216, as 4-bit levels


def hash_(x, y, seed):
    """A number for each pixel that changes from one to the next, every way."""
    v = (x * 73856093) ^ (y * 19349663) ^ (seed * 83492791)
    v ^= v >> 13
    v = (v * 0x5BD1E995) & 0xFFFFFFFF
    return v ^ (v >> 15)


def colour8(c, k):
    """A 4-bit colour as 8-bit values, with low bits the screen drops (k picks them)."""
    return tuple(l * 16 + (k * (i + 5) * 7) % 16 for i, l in enumerate(c))


def palette(n, seed):
    """n colours (n <= 216), each at least three levels from the others in some channel."""
    order = sorted(range(len(COLOURS)), key=lambda i: hash_(i, 0, seed))[:n]
    return [colour8(COLOURS[i], i + seed) for i in order]


def indexed(w, h, n, seed):
    """Rows of palette indices, 0 to n - 1."""
    return [[hash_(x, y, seed) % n for x in range(w)] for y in range(h)]


def rgb_rows(w, h, seed):
    """Rows of colours: each pixel one of the 216, with the low bits that colour has here (so at most 216 colours
    of 8 bits too, which a host's decoder and encoder keep)."""
    return [[colour8(COLOURS[hash_(x, y, seed) % 216], seed + hash_(x, y, seed) % 216) for x in range(w)]
            for y in range(h)]


def pack(idx, bpp):
    """A row of indices as bytes, the first pixel in the high bits, padded to 4 bytes."""
    out, acc, nbits = bytearray(), 0, 0
    for i in idx:
        acc = acc << bpp | i
        nbits += bpp
        if nbits == 8:
            out.append(acc)
            acc, nbits = 0, 0
    if nbits:
        out.append(acc << (8 - nbits))
    while len(out) % 4:
        out.append(0)
    return bytes(out)


def bmp(w, h, bpp, rows, pal=None, topdown=False, header=40, comp=0):
    """A BMP of rows (indices, or (r, g, b) for 24 and 32 bits)."""
    data = bytearray()
    for row in (rows if topdown else rows[::-1]):
        if bpp <= 8:
            data += pack(row, bpp)
        else:
            line = bytearray()
            for r, g, b in row:
                line += bytes((b, g, r)) + (b'\x00' if bpp == 32 else b'')
            while len(line) % 4:
                line.append(0)
            data += line
    if header == 12:
        dib = struct.pack('<IHHHH', 12, w, h, 1, bpp)    # (its palette always 2^bpp colours: no biClrUsed)
        pbytes = b''.join(bytes((b, g, r)) for r, g, b in pal) + bytes(3 * ((1 << bpp) - len(pal)))
    else:
        dib = struct.pack('<IiiHHIIiiII', header, w, -h if topdown else h, 1, bpp, comp, len(data), 2835, 2835,
                          len(pal) if pal else 0, 0)
        if header > 40:                 # V4/V5: the masks, then what VIEW doesn't read, zeroes
            masks = struct.pack('<IIII', 0x00FF0000, 0x0000FF00, 0x000000FF, 0) if comp == 3 else bytes(16)
            dib += masks + bytes(header - 40 - 16)
        pbytes = b''.join(bytes((b, g, r, 0)) for r, g, b in pal) if pal else b''
    off = 14 + len(dib) + len(pbytes)
    return b'BM' + struct.pack('<IHHI', off + len(data), 0, 0, off) + dib + pbytes + bytes(data)


def six(w, h, rows):
    """A sixel image of rows (r, g, b): its colours in percent, a pass per colour a band, runs of 3 or more as !n."""
    cols = sorted({c for row in rows for c in row})
    reg = {c: i for i, c in enumerate(cols)}
    out = '\x1bP0;1q"1;1;%d;%d' % (w, h)
    for c, i in reg.items():
        out += '#%d;2;%d;%d;%d' % ((i,) + tuple(round(v * 100 / 255) for v in c))
    for band in range(0, h, 6):
        passes = []
        for c in cols:
            sixels = [sum(1 << l for l in range(6) if band + l < h and rows[band + l][x] == c) for x in range(w)]
            while sixels and not sixels[-1]:
                sixels.pop()
            if not sixels:
                continue
            s, x = '#%d' % reg[c], 0
            while x < len(sixels):
                n = 1
                while x + n < len(sixels) and sixels[x + n] == sixels[x]:
                    n += 1
                ch = chr(63 + sixels[x])
                s += ch * n if n < 3 else '!%d%s' % (n, ch)
                x += n
            passes.append(s)
        out += '$'.join(passes) + ('-' if band + 6 < h else '')
    return (out + '\x1b\\').encode('ascii')


def ref(w, h, rows):
    return b'%d %d\n' % (w, h) + bytes(v for row in rows for c in row for v in c)


def main(outdir):
    os.makedirs(outdir, exist_ok=True)
    files = {}

    def paletted(name, w, h, bpp, n, seed, **kw):
        pal = palette(n, seed)
        idx = indexed(w, h, n, seed)
        files[name + '.BMP'] = bmp(w, h, bpp, idx, pal, **kw)
        files[name + '.REF'] = ref(w, h, [[pal[i] for i in row] for row in idx])

    def truecolour(name, w, h, bpp, seed, **kw):
        rows = rgb_rows(w, h, seed)
        files[name + '.BMP'] = bmp(w, h, bpp, rows, **kw)
        files[name + '.REF'] = ref(w, h, rows)

    paletted('P1', 37, 30, 1, 2, 1)
    paletted('P4', 45, 31, 4, 16, 2, topdown=True)
    paletted('P8', 50, 26, 8, 216, 3)
    truecolour('P24', 41, 33, 24, 4)
    truecolour('P24T', 41, 33, 24, 5, topdown=True)
    truecolour('P32', 30, 20, 32, 6, header=124, comp=3)
    paletted('OS2', 20, 14, 8, 200, 7, header=12)
    paletted('WIDE', 1300, 100, 8, 216, 8)
    rows = rgb_rows(60, 40, 9)          # (216 colours: a sixel image has 256 registers at most)
    files['PIC.SIX'] = six(60, 40, rows)
    files['PIC.REF'] = ref(60, 40, rows)
    files['NOTE.TXT'] = b'Not a picture.\r\n'
    rle = bytearray(files['P8.BMP'])
    struct.pack_into('<I', rle, 30, 1)                  # biCompression: BI_RLE8
    files['RLE.BMP'] = bytes(rle)
    files['SHORT.BMP'] = files['P8.BMP'][:-200]
    for name, data in files.items():
        with open(os.path.join(outdir, name), 'wb') as f:
            f.write(data)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit('usage: mkview.py OUT')
    main(sys.argv[1])
