"""D-Flat's help file, NAME.HLP, from its text, NAME.TXT (hw/future/edit.md): on the host, for a D-Flat program on the
OO-2 (helpbox.c and decomp.c read it), and from OODOS 2.8 for HELP, which reads every book (hw/future/help-system.md):
the one format for help on OODOS.

    python3 -I oodos2/dflat/mkhelp.py [--book NAME] [--start PAGE] NAME.TXT NAME.HLP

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
  - (OODOS 2.8) the extension block, version 1, laid out so that HELP reads only what it needs of a book: the
    version (2: 1), the book's first page's number (2), the page count (2: the table's), the word count (2), the
    pages' records' offset (4) and the titles' (4), the book's name (a string, as the table's); the words' buckets,
    29 offsets (4 each): where the words whose first capital is before 'A', each of 'A' to 'Z', and after 'Z' start,
    the 29th where the words end; the words, each a string and its page's number (2), in the order of their
    capitals; for each page its record, its first line's place (4 and 2, as the table's), its height (2) and its
    title's offset (4); then the titles (each a string: its title line as shown, its links' marks taken out);
  - (2.8) the block's offset (4) and the mark "HELP" (4 bytes);
  - the table's offset (4).

D-Flat's help box reads the last 4 bytes, then the table, and nothing past its last window, so it never sees the
block: a file made with the block opens in it as one made without. HELP finds the block by the mark, 8 bytes from the
end. In a file made without it, those 4 bytes are the last window's next and previous numbers, 2 bytes each, which
can't be two pairs of capital letters ($41xx and up) in a file of fewer than 16,000 windows; such a file is still a
book to HELP, its name the file's, its first page the first, each page found by its name.

The text: a line starting ';' is a comment, read as an empty line. "<name>" starts a window, "[<<]<name>" and
"[>>]<name>" name its previous and next, "[*]text" is its comment, then its title line and its text, to the next
"<name>"; "<end>" ends the file. A window's height counts its text's lines (its title not), and its width is its
longest line's (the line's '\\n' counted, as fixhelp did), less 4 for each "[" and the length of each "<...>" in it.
In the text, "[..text]<name>" is a link to the window name, shown as text, and "[**text]<name>" a definition.

Added for OODOS 2.8 (help-system.md, section 1). A text that uses none of them makes the file it always made, and
the block after it:
  - "[=]WORD, WORD" among a window's header lines: the words that find its page in HELP (HELP DIR). They go in the
    block only, not in the compressed text. A page with none is found by its name.
  - "{WORD}" in a text line is a link to the page WORD, shown as WORD; "{text|NAME}" a link to NAME shown as text,
    as Basic's help.py has made them: each becomes "[..text]<NAME>", and must name a page of the book. Such a line's
    width is what it shows (help.py's padding to the same end). A '{' or '}' left that isn't a link fails.
  - --book NAME, the book's name (default: the output file's, without its extension, in capitals), and --start
    PAGE, its first page (default: the first).
  - The help box's limits, checked, so that a file one reader takes every reader takes: a page's name at most 29
    characters (FixedHelp[30]), at most 50 links and definitions a page (MAXHELPKEYWORDS), a line at most 158
    characters with its marks (hline[160], with its '\\n' and 0), and at most 70 shown (blanks at its end not counted),
    a title too, so the box fits the screen. A word at most 29 characters, with no '/' (HELP book/word).

Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat is Al Stevens's, public domain (oodos2/dflat/NOTICE).
"""
import os
import re
import struct
import sys

BLOCK_VERSION = 1
MARK = b"HELP"
BUCKETS = 28            # the words' first letters: before A, A to Z, after Z
MAX_NAME = 29           # helpbox.c's FixedHelp[30]
MAX_LINKS = 50          # helpbox.c's MAXHELPKEYWORDS
MAX_LINE = 158          # helpbox.c's hline[160], less the line's '\n' and its 0
MAX_SHOWN = 70          # so the help box fits the 80-column screen (Basic's help.py's rule)
HEADS = (b"[*]", b"[<<]", b"[>>]", b"[=]")

LINK = re.compile(rb"\{([^{}|]+)(?:\|([^{}]+))?\}")
MARKS = re.compile(rb"\[(?:\.\.|\*\*)([^\]]*)\]<[^>]*>")


class HelpError(Exception):
    pass


def text_of(raw):
    """The characters compressed: CR LF made LF, comment lines made empty (huffc's way)."""
    raw = raw.replace(b"\r\n", b"\n").replace(b"\r", b"\n")
    out = bytearray()
    for line in raw.split(b"\n")[:-1] if raw.endswith(b"\n") else raw.split(b"\n"):
        out += b"\n" if line.startswith(b";") else line + b"\n"
    return bytes(out)


def shown(line):
    """What the help box shows of a line: its links' and definitions' text."""
    return MARKS.sub(rb"\1", line)


def additions(text):
    """2.8's additions taken out of the text: [=] lines dropped and their words kept, by the window's number, and {}
    links made D-Flat's. Returns the text, the words, and the lines (by their number in the text) whose width is
    what they show."""
    lines = text.split(b"\n")[:-1]
    names = set()
    for line in lines:
        if line.startswith(b"<end>"):
            break
        if line.startswith(b"<"):
            names.add((line[1:line.index(b">")] if b">" in line else line[1:]).upper())
    out, words, exact = [], {}, set()
    window, head = -1, False
    for n, line in enumerate(lines):
        if line.startswith(b"<end>"):
            out += lines[n:]
            break
        if line.startswith(b"<"):
            window, head = window + 1, True
        elif head and line.startswith(b"[=]"):
            for w in line[3:].split(b","):
                if w.strip():
                    words.setdefault(window, []).append(w.strip())
            continue
        elif head and line.startswith(HEADS):
            pass
        elif head:
            head = False                        # the title
        elif window >= 0 and (b"{" in line or b"}" in line):
            def one(m):
                name = m.group(2) or m.group(1)
                if name.upper() not in names:
                    raise HelpError("a link to %r, which isn't a page: %r" % (name.decode("latin-1"),
                                                                             line.decode("latin-1")))
                return b"[..%s]<%s>" % (m.group(1), name)
            line = LINK.sub(one, line)
            if b"{" in line or b"}" in line:
                raise HelpError("a '{' or '}' that isn't a link: %r" % line.decode("latin-1"))
            exact.add(len(out))
        out.append(line)
    return b"".join(l + b"\n" for l in out), words, exact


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


def string(s):
    """A string as the table writes one: its length (2), then its bytes and a 0 if it has any."""
    return struct.pack("<h", len(s)) + (s + b"\0" if s else b"")


def check_line(w, line):
    """A line's limits: its blanks at the end not counted as shown (help.py pads a line with them, so its page is as
    wide as it shows)."""
    seen = len(shown(line).rstrip(b" "))
    if len(line) > MAX_LINE or seen > MAX_SHOWN:
        raise HelpError("page %s: a line of %d characters, %d shown (at most %d, and %d shown): %r" % (
            w["name"].decode("latin-1"), len(line), seen, MAX_LINE, MAX_SHOWN, line.decode("latin-1")))


def bucket(c):
    """The bucket of a word whose first capital is the byte c: 0 before 'A', 1-26 'A' to 'Z', 27 after 'Z'."""
    return 0 if c < 0x41 else c - 0x40 if c <= 0x5A else 27


def make(src, book, start=None):
    """The .HLP file's bytes from the text's bytes, the book's name and its first page's name (bytes; None for the
    first): (the file, its windows). Raises HelpError."""
    text, words, exact = additions(text_of(src))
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
             "prev": None, "next": None, "place": places[i], "height": 0, "width": 0, "title": b"", "links": 0,
             "words": words.get(len(windows), [])}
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
        if i < len(lines):
            w["title"] = lines[i]
            check_line(w, lines[i])
        i += 1  # the title
        while i < len(lines) and not lines[i].startswith(b"<"):
            line = lines[i] + b"\n"
            if i in exact:
                width = len(shown(lines[i])) + 1
            else:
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
            w["links"] += lines[i].count(b"[.") + lines[i].count(b"[*")
            check_line(w, lines[i])
            i += 1
        if len(w["name"]) > MAX_NAME:
            raise HelpError("page %s: a name is at most %d characters" % (w["name"].decode("latin-1"), MAX_NAME))
        if w["links"] > MAX_LINKS:
            raise HelpError("page %s: %d links and definitions, the help box keeps %d" % (
                w["name"].decode("latin-1"), w["links"], MAX_LINKS))
        windows.append(w)
    if not windows:
        raise HelpError("no pages")

    names = [w["name"] for w in windows]
    number = lambda nm: names.index(nm) if nm in names else -1
    table = struct.pack("<h", len(windows))
    for w in windows:
        table += string(w["name"]) + string(w["comment"])
        table += struct.pack("<ihhhhh", w["place"][0], w["place"][1], w["height"], w["width"], number(w["next"]),
                             number(w["prev"]))

    first = 0
    if start is not None:
        upper = [nm.upper() for nm in names]
        if start.upper() not in upper:
            raise HelpError("--start %s: no such page" % start.decode("latin-1"))
        first = upper.index(start.upper())
    entries = []
    for k, w in enumerate(windows):
        for word in w["words"] or [w["name"]]:
            if len(word) > MAX_NAME or b"/" in word:
                raise HelpError("page %s: the word %r: at most %d characters, and no '/'" % (
                    w["name"].decode("latin-1"), word.decode("latin-1"), MAX_NAME))
            entries.append((word.upper(), k, word))
    entries.sort()
    # The block: its head, the words' buckets, the words, the pages' records, the titles (the module's doc).
    where = len(head) + len(data)
    at = where + len(table)
    name = string(book)
    words_at = at + 16 + len(name) + 4 * (BUCKETS + 1)
    words, starts = b"", []
    for upper, k, word in entries:
        while len(starts) <= bucket(upper[0]):
            starts.append(words_at + len(words))
        words += string(word) + struct.pack("<H", k)
    end = words_at + len(words)
    starts += [end] * (BUCKETS + 1 - len(starts))
    recs_at = end
    titles_at = recs_at + 12 * len(windows)
    recs, titles = b"", b""
    for w in windows:
        recs += struct.pack("<iHHi", w["place"][0], w["place"][1], w["height"], titles_at + len(titles))
        titles += string(shown(w["title"]))
    block = struct.pack("<HHHHii", BLOCK_VERSION, first, len(windows), len(entries), recs_at, titles_at) + name
    block += b"".join(struct.pack("<i", x) for x in starts) + words + recs + titles
    assert len(block) == titles_at + len(titles) - at
    return head + data + table + block + struct.pack("<i", at) + MARK + struct.pack("<i", where), windows


def read(data, name=b"BOOK"):
    """A .HLP file read back, as D-Flat's help box and HELP read it (the host's tests and tools; HELP does it on the
    OO-2, oodos2/cmds/help.c): {"book", "start", "block" (its version, or None), "pages": [{"name", "height",
    "width", "next", "prev", "title", "lines"}], "titles", "words": [(word, page number)], and from the block
    "records": [(place, bit, height)] and "buckets": each bucket's words}. Each page's title and
    lines are decoded from its place, as decomp.c does; without the block, the book is `name` and each page's word
    its name."""
    def strg(at):
        n = struct.unpack_from("<h", data, at)[0]
        return (data[at + 2:at + 2 + n], at + 3 + n) if n else (b"", at + 2)

    where = struct.unpack_from("<i", data, len(data) - 4)[0]
    count, at = struct.unpack_from("<h", data, where)[0], where + 2
    pages = []
    for _ in range(count):
        nm, at = strg(at)
        _, at = strg(at)
        place, bit, height, width, nxt, prv = struct.unpack_from("<ihhhhh", data, at)
        at += 14
        pages.append({"name": nm, "place": place, "bit": bit, "height": height, "width": width, "next": nxt,
                      "prev": prv})
    nodes, root = struct.unpack_from("<hh", data, 2)
    kids = [struct.unpack_from("<hh", data, 6 + 4 * i) for i in range(nodes - 256)]
    for p in pages:
        # decomp.c's SeekHelpLine (the byte, its bits already taken), then GetHelpLine's walk of the tree.
        byte, taken, cur = p["place"], p["bit"], 0
        if taken < 8:
            cur, byte = data[byte] << taken & 0xFF, byte + 1
        lines, line = [], bytearray()
        while len(lines) < p["height"] + 1:
            h = root
            while h > 255:
                if taken == 8:
                    cur, byte, taken = data[byte], byte + 1, 0
                h = kids[h - 256][0] if cur & 0x80 else kids[h - 256][1]
                cur, taken = cur << 1 & 0xFF, taken + 1
            if h == 10:
                lines.append(bytes(line))
                line = bytearray()
            elif h != 13:
                line.append(h)
        p["title"], p["lines"] = lines[0], lines[1:]
    out = {"book": name, "start": 0, "block": None, "pages": pages, "titles": [shown(p["title"]) for p in pages],
           "words": [(p["name"], k) for k, p in enumerate(pages)]}
    if len(data) >= 16 and data[-8:-4] == MARK:
        at = struct.unpack_from("<i", data, len(data) - 12)[0]
        version, start, n, nwords, recs_at, titles_at = struct.unpack_from("<HHHHii", data, at)
        book, at = strg(at + 16)
        starts = [struct.unpack_from("<i", data, at + 4 * k)[0] for k in range(BUCKETS + 1)]
        words, at = [], starts[0]
        for _ in range(nwords):
            w, at = strg(at)
            words.append((w, struct.unpack_from("<H", data, at)[0]))
            at += 2
        recs, titles = [], []
        for k in range(n):
            place, bit, height, title = struct.unpack_from("<iHHi", data, recs_at + 12 * k)
            recs.append((place, bit, height))
            titles.append(strg(title)[0])
        buckets = [[] for _ in range(BUCKETS)]
        at = starts[0]
        for w, _ in words:
            b = next(k for k in range(BUCKETS) if starts[k] <= at < starts[k + 1])
            buckets[b].append(w)
            at += 2 + len(w) + (1 if w else 0) + 2
        out.update(book=book, start=start, block=version, titles=titles, words=words, records=recs,
                   buckets=buckets, recs_at=recs_at, titles_at=titles_at)
    return out


def main(argv):
    book = start = None
    while len(argv) > 1 and argv[0] in ("--book", "--start"):
        if argv[0] == "--book":
            book = argv[1].encode("ascii")
        else:
            start = argv[1].encode("ascii")
        argv = argv[2:]
    if len(argv) != 2:
        sys.exit("usage: mkhelp.py [--book NAME] [--start PAGE] NAME.TXT NAME.HLP")
    if book is None:
        book = os.path.splitext(os.path.basename(argv[1]))[0].upper().encode("ascii")
    if not 0 < len(book) <= MAX_NAME or b"/" in book:
        sys.exit("mkhelp.py: --book %s: at most %d characters, and no '/'" % (book.decode("ascii"), MAX_NAME))
    with open(argv[0], "rb") as f:
        src = f.read()
    try:
        out, _ = make(src, book, start)
    except HelpError as e:
        sys.exit("mkhelp.py: %s: %s" % (argv[0], e))
    with open(argv[1], "wb") as f:
        f.write(out)


if __name__ == "__main__":
    main(sys.argv[1:])
