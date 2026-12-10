"""D-Flat's help file, NAME.HLP, from its text, NAME.TXT (hw/future/edit.md): on the host, for a D-Flat program on the
OO-2 (helpbox.c and decomp.c read it).

    python3 -I oodos2/dflat/mkhelp.py NAME.TXT NAME.HLP

D-Flat 20 made the file with two DOS programs of its own, huffc (the text compressed by a Huffman code) and fixhelp
(the table of help windows appended), whose files were written in 16-bit DOS's sizes. This does both in one, from
their meaning, in the sizes the OO-2's D-Flat reads: int 2 bytes, long 4, little-endian.

The file:
  - the text's byte count (2 bytes, modulo 65,536; not read), the tree's node count N (2: 256 and up), the root's
    node (2), then each inner node 256..N-1 as its left and right (2 each);
  - the text compressed: each character's code, most significant bit first, a 1 the left branch and a 0 the right,
    the last byte padded with 0s;
  - the table: the window count (2), then for each window its name and its comment (each: a length, 2 bytes, then
    that many bytes and a 0 if the length isn't 0), its first line's place (byte offset, 4; bit, 2: 8 for a whole
    byte), its height and width (2 each), the next and previous windows' numbers (2 each, -1 none);
  - the table's offset (4).

The text: a line starting ';' is a comment, read as an empty line. "<name>" starts a window, "[<<]<name>" and
"[>>]<name>" name its previous and next, "[*]text" is its comment, then its title line and its text, to the next
"<name>"; "<end>" ends the file. A window's height counts its text's lines (its title not), and its width is its
longest line's (the line's '\\n' counted, as fixhelp did), less 4 for each "[" and the length of each "<...>" in it.

Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat is Al Stevens's, public domain (oodos2/dflat/NOTICE).
"""
import struct
import sys


def text_of(raw):
    """The characters compressed: CR LF made LF, comment lines made empty (huffc's way)."""
    raw = raw.replace(b"\r\n", b"\n").replace(b"\r", b"\n")
    out = bytearray()
    for line in raw.split(b"\n")[:-1] if raw.endswith(b"\n") else raw.split(b"\n"):
        out += b"\n" if line.startswith(b";") else line + b"\n"
    return bytes(out)


def tree(counts):
    """htree.c's Huffman tree: (parent, left, right) by node, nodes 256 up made by joining the two least counts, and
    the root."""
    n = 256
    cnt = list(counts)
    parent, left, right = [-1] * 256, [-1] * 256, [-1] * 256
    while True:
        h1 = h2 = -1
        for i in range(n):
            if i != h1 and cnt[i] > 0 and parent[i] == -1:
                if h1 == -1 or cnt[i] < cnt[h1]:
                    if h2 == -1 or cnt[h1] < cnt[h2]:
                        h2 = h1
                    h1 = i
                elif h2 == -1 or cnt[i] < cnt[h2]:
                    h2 = i
        if h2 == -1:
            return parent, left, right, h1, n
        parent[h1] = parent[h2] = n
        cnt.append(cnt[h1] + cnt[h2])
        right.append(h1)
        left.append(h2)
        parent.append(-1)
        n += 1


def main(argv):
    if len(argv) != 2:
        sys.exit("usage: mkhelp.py NAME.TXT NAME.HLP")
    with open(argv[0], "rb") as f:
        text = text_of(f.read())
    counts = [0] * 256
    for c in text:
        counts[c] += 1
    parent, left, right, root, n = tree(counts)

    codes = {}
    for c in set(text):
        bits, h = [], c
        while parent[h] != -1:
            p = parent[h]
            bits.append(1 if left[p] == h else 0)
            h = p
        codes[c] = bits[::-1]

    head = struct.pack("<Hhh", len(text) & 0xFFFF, n, root)
    for i in range(256, n):
        head += struct.pack("<hh", left[i], right[i])

    # The bits, and after each line the place the next starts: (byte offset in the file, bit 1-8).
    data, acc, nbits, places = bytearray(), 0, 0, []
    for c in text:
        for b in codes[c]:
            acc = acc << 1 | b
            nbits += 1
            if nbits % 8 == 0:
                data.append(acc)
                acc = 0
        if c == 10:
            byte, bit = divmod(nbits, 8)
            places.append((len(head) + byte, bit or 8))
    if nbits % 8:
        data.append(acc << (8 - nbits % 8))

    lines = text.split(b"\n")[:-1]
    windows, i = [], 0
    while i < len(lines) and not lines[i].startswith(b"<"):
        i += 1
    while i < len(lines) and lines[i].startswith(b"<") and not lines[i].startswith(b"<end>"):
        w = {"name": lines[i][1:lines[i].index(b">")] if b">" in lines[i] else lines[i][1:], "comment": b"",
             "prev": None, "next": None, "place": places[i], "height": 0, "width": 0}
        i += 1
        while i < len(lines) and lines[i].startswith(b"["):
            w["place"] = places[i]
            line = lines[i]
            if line.startswith(b"[*]"):
                w["comment"] = line[3:] + b"\n"
            elif line.startswith(b"[<<]") or line.startswith(b"[>>]"):
                lt, gt = line.find(b"<", 4), -1
                if lt >= 0:
                    gt = line.find(b">", lt)
                if gt >= 0:
                    w["prev" if line.startswith(b"[<<]") else "next"] = line[lt + 1:gt]
            else:
                break
            i += 1
        i += 1  # the title
        while i < len(lines) and not lines[i].startswith(b"<"):
            line = lines[i] + b"\n"
            width = len(line) - 4 * line.count(b"[")
            at = line.find(b"<")
            while at >= 0:
                gt = line.find(b">", at)
                if gt < 0:
                    break
                width -= gt - at + 1
                at = line.find(b"<", gt)
            w["width"] = max(w["width"], width)
            w["height"] += 1
            i += 1
        windows.append(w)

    names = [w["name"] for w in windows]
    number = lambda nm: names.index(nm) if nm in names else -1
    table = struct.pack("<h", len(windows))
    for w in windows:
        for s in (w["name"], w["comment"]):
            table += struct.pack("<h", len(s)) + (s + b"\0" if s else b"")
        table += struct.pack("<ihhhhh", w["place"][0], w["place"][1], w["height"], w["width"], number(w["next"]),
                             number(w["prev"]))
    where = len(head) + len(data)
    with open(argv[1], "wb") as f:
        f.write(head + data + table + struct.pack("<i", where))


if __name__ == "__main__":
    main(sys.argv[1:])
