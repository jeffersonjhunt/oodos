#!/usr/bin/env python3
"""ug2help.py: OODOS.TXT, the system's help, from the OODOS 2.x User's Guide's chapters 1-4 (OODOS 2.8:
hw/future/help-system.md, section 5), when the card is built; oodos2/dflat/mkhelp.py then makes OODOS.HLP, which
mksyscard.py puts in SYSTEM:/System/Help for HELP. The book is the one source: the help never says other than it.

    python3 -I tools/ug2help.py [--book DIR] OUT.TXT     # DIR: docs/oodos2-users-guide, by default

The pages (mkhelp.py's text: "<name>", "[=]" words, the title, the text; links "[..text]<name>"):

  - contents, the book's first page, laid out as HELP's index (oodos#45): "Topics", then each chapter (a link if it
    has a page of its own) with its topics' short titles (before any ':') in two columns, as links; then
    "Commands", every command's name in five columns, filled down, as text (HELP name shows one). Only the topics
    are links, so the commands never count against a page's 50. A short title too long for its column puts its
    chapter's topics one a line.
  - A page for each command, each entry of chapter 3 ("### NAME: what"): named NAME, found by NAME, titled by its
    heading; its Forms, Output, Errors, Since and Examples as text (Status left out).
  - A page for each topic: each "##" section of chapters 1, 2 and 4, the text of chapter 3 before its entries, and
    each paragraph there with an anchor of its own (Patterns). Named cN-anchor (c2-jobs; a long one cut to 29 characters at a '-'); found by its anchor's words
    and its heading's words before any ':' ("The" left off), and by the words of a marker in it,
    "<!-- help: WORD, WORD -->" (the docs check knows it), but never by a command's name, which is the command's.

Markdown made text: paragraphs and list items wrapped at 70 characters (the help box's width, mkhelp.py's limit),
tables as two columns, code as it is; `code` and **bold** as their text; a link to an entry or a
topic of chapters 1-4 a link to its page, any other link its text. A code line wider than 70 is folded at a space,
the rest four spaces in. A line whose links' marks make mkhelp.py count it narrower than it shows gets blanks at its
end, as Basic's help.py does, so its page is as wide as it shows.

It fails, saying where and why, if it can't: a command with no entry or an entry with no Forms, a link to an anchor
of chapters 1-4 that isn't there, a word two topics claim, a section with no page name of its own, a line it can't fit in 70
(a word wider than that), or text that would read as a help file's marks ("[." or "[*", a line starting "<").

Copyright (c) 2026 Jefferson J. Hunt (MIT). Python 3's standard library only.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BOOK = os.path.join(ROOT, "docs", "oodos2-users-guide")
CHAPTERS = ("01-starting.md", "02-volumes-and-programs.md", "03-commands.md", "04-making-a-card.md")
COMMANDS = "03-commands.md"
WIDTH = 70
MAX_NAME = 29
SECTIONS = ("Forms", "Output", "Errors", "Since", "Examples")

ANCHOR = re.compile(r'^<a id="([^"]+)"></a>\s*$')
HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*$")
MARKER = re.compile(r"^<!--\s*help:\s*(.*?)\s*-->\s*$")
COMMENT = re.compile(r"<!--.*?-->")
INLINE = re.compile(r"`([^`]*)`|\[([^\]]*)\]\(([^)\s]*)\)|\*\*")
ENTRY = re.compile(r"^### ([A-Z][A-Z0-9]*): (.+)$")


class Fail(Exception):
    pass


def slug(heading):
    """GitHub's anchor for a heading: lower case, punctuation but '-' dropped, spaces made '-'."""
    s = re.sub(r"[^\w\- ]", "", heading.lower().replace("`", ""))
    return s.replace(" ", "-")


def words_of(text):
    """A topic's words from its heading: the part before any ':', "The " left off, in capitals."""
    w = text.split(":")[0].strip().replace("`", "")
    if w.lower().startswith("the "):
        w = w[4:]
    return w.upper()


class Book:
    def __init__(self, folder):
        self.folder = folder
        self.anchors = {}               # (chapter file, anchor) -> page name
        self.pages = []                 # {"name", "title", "words", "body": [md lines], "where"}
        self.commands = []              # (NAME, what)
        self.chapters = {}              # "cN" -> the chapter's title ("Starting")

    def read(self, f):
        with open(os.path.join(self.folder, f), encoding="ascii") as fh:
            return fh.read().splitlines()

    # ---- the pages, as Markdown ----

    def split(self):
        for ch, f in enumerate(CHAPTERS, 1):
            lines = self.read(f)
            h = next((HEADING.match(l) for l in lines if HEADING.match(l)), None)
            if not h or len(h.group(1)) != 1:
                raise Fail("%s: no title ('# %d. Title') at its start" % (f, ch))
            self.chapters["c%d" % ch] = re.sub(r"^\d+\.\s*", "", h.group(2))
            if f == COMMANDS:
                self.split_commands(ch, f, lines)
            else:
                self.split_topics(ch, f, lines)

    def topic(self, ch, f, anchor, title, n):
        name = "c%d-%s" % (ch, anchor) if anchor else "c%d" % ch
        while len(name) > MAX_NAME and "-" in name[3:]:
            name = name[:name.rindex("-")]      # (a long heading's: its first words)
        if len(name) > MAX_NAME or any(q["name"].upper() == name.upper() for q in self.pages):
            raise Fail("%s:%d: no page name for this section (%s): give it an anchor" % (f, n, name))
        page = {"name": name, "title": title, "words": [], "body": [], "where": "%s:%d" % (f, n)}
        self.pages.append(page)
        return page

    def split_topics(self, ch, f, lines):
        page, anchor = None, None
        for n, line in enumerate(lines, 1):
            m = ANCHOR.match(line)
            if m:
                anchor = m.group(1)
                if page:
                    self.anchors[(f, anchor)] = page["name"]
                continue
            h = HEADING.match(line)
            if h and len(h.group(1)) == 1:
                page = self.topic(ch, f, None, re.sub(r"^\d+\.\s*", "", h.group(2)), n)
                self.anchors[(f, "")] = page["name"]
                anchor = None
                continue
            if h and len(h.group(1)) == 2:
                title = h.group(2).replace("`", "")
                page = self.topic(ch, f, anchor or slug(h.group(2)), title, n)
                for a in {anchor, slug(h.group(2))} - {None}:
                    self.anchors[(f, a)] = page["name"]
                if anchor:
                    page["words"].append(anchor.upper().replace("-", " "))
                page["words"].append(words_of(h.group(2)))
                anchor = None
                continue
            if h and page:
                self.anchors[(f, anchor or slug(h.group(2)))] = page["name"]
                anchor = None
            if page:
                page["body"].append(line)
        # A chapter's text before its first section: its own page only if it has any.
        for p in list(self.pages):
            if p["name"] == "c%d" % ch and not any(l.strip() for l in p["body"]):
                self.pages.remove(p)
                first = next(q for q in self.pages if q["name"].startswith("c%d-" % ch))
                self.anchors[(f, "")] = first["name"]

    def split_commands(self, ch, f, lines):
        intro = self.topic(ch, f, None, "Commands", 1)
        intro["words"].append("COMMANDS")
        self.anchors[(f, "")] = intro["name"]
        page, anchor, in_table = intro, None, False
        for n, line in enumerate(lines, 1):
            m = ANCHOR.match(line)
            if m:
                anchor = m.group(1)
                continue
            e = ENTRY.match(line)
            if e:
                if anchor != "sh-" + e.group(1).lower():
                    raise Fail("%s:%d: the entry %s has no anchor sh-%s" % (f, n, e.group(1), e.group(1).lower()))
                page = {"name": e.group(1), "title": "%s: %s" % (e.group(1), e.group(2)), "words": [e.group(1)],
                        "body": [], "where": "%s:%d" % (f, n), "command": True}
                self.pages.append(page)
                self.commands.append((e.group(1), e.group(2)))
                self.anchors[(f, anchor)] = page["name"]
                anchor = None
                continue
            if page is intro:
                if line.startswith("# "):
                    continue
                if anchor and line.strip():
                    b = re.match(r"^\*\*([^*]+?)\.\*\*\s*", line)
                    if not b:
                        raise Fail("%s:%d: an anchor in chapter 3's text before a bold heading" % (f, n))
                    page = self.topic(ch, f, anchor, b.group(1), n)
                    self.anchors[(f, anchor)] = page["name"]
                    page["words"] += [anchor.upper().replace("-", " "), words_of(b.group(1))]
                    page["body"].append(line[b.end():])
                    anchor = None
                    continue
                if line.startswith("| Command |"):
                    in_table = True
                if in_table:
                    in_table = line.startswith("|")
                    continue
                intro["body"].append(line)
            elif page.get("command"):
                page["body"].append(line)
            else:
                # an anchored paragraph of the text before the entries: to its blank line, then the text again
                if not line.strip():
                    page = intro
                    intro["body"].append(line)
                else:
                    page["body"].append(line)

    # ---- the words ----

    def settle_words(self):
        names = {c for c, _ in self.commands}
        claimed = {}
        for p in self.pages:
            for line in p["body"]:
                m = MARKER.match(line.strip())
                if m:
                    p["words"] += [w.strip().upper() for w in m.group(1).split(",") if w.strip()]
            if p.get("command"):
                continue
            kept = []
            for w in p["words"]:
                if w in names or w in kept:
                    continue
                if w in claimed:
                    raise Fail("%s: the word %s is claimed by %s too: give one a marker of its own" %
                               (p["where"], w, claimed[w]))
                if len(w) > MAX_NAME or "/" in w:
                    raise Fail("%s: the word %r: at most %d characters, and no '/'" % (p["where"], w, MAX_NAME))
                claimed[w] = p["name"]
                kept.append(w)
            p["words"] = kept

    # ---- Markdown made text ----

    def link(self, f, target):
        """A link's page, or None (text only). A link into chapters 1-4 that names nothing fails."""
        if target.startswith("#"):
            file, anchor = f, target[1:]
        else:
            file, _, anchor = target.partition("#")
            if "/" in file or file not in CHAPTERS:
                return None
        if (file, anchor) not in self.anchors:
            raise Fail("%s: a link to %s, which names nothing in chapters 1-4" % (f, target))
        return self.anchors[(file, anchor)]

    def pieces(self, f, text):
        """A paragraph's words for wrapping: each a list of (shown, written) pieces, split at spaces outside links."""
        text = COMMENT.sub("", text)
        out, cur = [], []

        def plain(s):
            for i, part in enumerate(re.split(r"( +)", s)):
                if part.startswith(" "):
                    if cur:
                        out.append(list(cur))
                        cur.clear()
                elif part:
                    cur.append((part, part))
        at = 0
        for m in INLINE.finditer(text):
            plain(text[at:m.start()])
            at = m.end()
            if m.group(0) == "**":
                continue
            if m.group(1) is not None:
                plain(m.group(1)) if " " in m.group(1) else cur.append((m.group(1), m.group(1)))
                continue
            shown = m.group(2).replace("`", "").replace("**", "")
            page = self.link(f, m.group(3))
            if page:
                cur.append((shown, "[..%s]<%s>" % (shown, page)))
            else:
                plain(shown)
        plain(text[at:])
        if cur:
            out.append(cur)
        for w in out:
            for s, _ in w:
                if "[." in s or "[*" in s:
                    raise Fail("%s: %r would read as a link's marks" % (f, s))
        return out

    @staticmethod
    def wrap(words, first, rest, where):
        """Words wrapped into lines of WIDTH shown: the first line after `first`, the others after `rest`."""
        lines, line, width = [], first, len(shown(first))
        fresh = True
        for w in words:
            seen = "".join(s for s, _ in w)
            written = "".join(t for _, t in w)
            if not fresh and width + 1 + len(seen) > WIDTH:
                lines.append(line)
                line, width, fresh = rest, len(rest), True
            if len(rest) + len(seen) > WIDTH:
                raise Fail("%s: %r is wider than a line" % (where, seen))
            line += ("" if fresh else " ") + written
            width += (0 if fresh else 1) + len(seen)
            fresh = False
        lines.append(line)
        return lines

    def text(self, p):
        """A page's Markdown made text lines."""
        f = p["where"].split(":")[0]
        out, para, code, table = [], [], None, []
        lead = [("", "")]                   # (the first line's start, the others')

        def flush_para():
            if para:
                words = self.pieces(f, " ".join(l.strip() for l in para))
                if words:
                    out.extend(self.wrap(words, lead[0][0], lead[0][1], p["where"]))
                para.clear()
            lead[0] = ("", "")

        def flush_table():
            if not table:
                return
            rows = []
            for row in table:
                cells = [c.strip() for c in re.split(r"(?<!\\)\|", row.strip())[1:-1]]
                if all(re.match(r"^:?-+:?$", c) for c in cells):
                    continue
                rows.append([self.pieces(f, c) for c in cells])
            span = lambda ws: len(" ".join("".join(s for s, _ in w) for w in ws))
            col = min(max(span(r[0]) for r in rows), 22) + 4
            for r in rows:
                head = self.wrap(r[0], "  ", "    ", p["where"]) if r[0] else ["  "]
                if len(r) < 2 or not r[1]:
                    out.extend(head)
                    continue
                if span(r[0]) + 2 > col - 2:
                    out.extend(head)
                    out.extend(self.wrap(r[1], " " * col, " " * col, p["where"]))
                else:
                    first = head[0] + " " * (col - span(r[0]) - 2)
                    out.extend(self.wrap(r[1], first, " " * col, p["where"]))
            table.clear()

        section, heading = None, False
        for line in p["body"]:
            if code is not None:
                if line.startswith("```"):
                    code = None
                    continue
                for piece in self.fold(line, p["where"]):
                    out.append(piece)
                continue
            if line.startswith("```"):
                flush_para()
                flush_table()
                code = line
                continue
            if MARKER.match(line.strip()) or ANCHOR.match(line):
                continue
            if line.startswith("|"):
                flush_para()
                table.append(line)
                continue
            flush_table()
            h = HEADING.match(line)
            if h:
                flush_para()
                section = h.group(2).replace("`", "")
                if section == "Status":
                    continue
                if out and out[-1]:
                    out.append("")
                out.append(section)
                heading = True
                continue
            if section == "Status":
                continue
            if not line.strip():
                flush_para()
                if out and out[-1] and not heading:
                    out.append("")
                continue
            heading = False
            item = re.match(r"^(\s*)(- |\d+\. )(.*)$", line)
            if item:
                flush_para()
                lead[0] = (item.group(1) + item.group(2), " " * (len(item.group(1)) + len(item.group(2))))
                para.append(item.group(3))
                continue
            para.append(line)
        flush_para()
        flush_table()
        while out and not out[-1]:
            out.pop()
        while out and not out[0]:
            out.pop(0)
        return out

    @staticmethod
    def fold(line, where):
        """A code line as it is; folded at a space before WIDTH, the rest four spaces in."""
        line = line.rstrip()
        out = []
        while len(line) > WIDTH:
            cut = line.rfind(" ", 0, WIDTH + 1)
            if cut <= 4:
                raise Fail("%s: a code line with a word wider than a line: %r" % (where, line.strip()))
            out.append(line[:cut].rstrip())
            line = "    " + line[cut:].strip()
        out.append(line)
        return out

    # ---- the help text ----

    def contents(self):
        """The book's first page, laid out as the viewer's index: the topics by chapter, two columns, as links (a
        chapter with a page of its own a link too); then every command's name, five columns filled down (oodos#169:
        four took a row past COM1's 24 with DEBUG), as text. Only the topics are links, so the commands never count
        against a page's 50 (mkhelp.py's MAX_LINKS)."""
        body = ["Topics"]
        topics = [p for p in self.pages if not p.get("command")]
        for ch in sorted({p["name"].split("-")[0] for p in topics}, key=lambda c: int(c[1:])):
            own = any(p["name"] == ch for p in topics)
            title = self.chapters[ch]
            body.append("  %s. %s" % (ch[1:], "[..%s]<%s>" % (title, ch) if own else title))
            cells = [(p["title"].split(":")[0], "[..%s]<%s>" % (p["title"].split(":")[0], p["name"]))
                     for p in topics if p["name"].startswith(ch + "-")]
            body += columns(cells, 5, 36, 2)
        body.append("")
        body.append("Commands (HELP name shows one)")
        body += columns([(name, name) for name, _ in self.commands], 2, 13, 5)
        return {"name": "contents", "title": "OODOS: the topics and commands of the User's Guide",
                "words": ["CONTENTS"], "lines": body}

    def make(self):
        self.split()
        self.settle_words()
        pages = [self.contents()]
        for p in self.pages:
            lines = self.text(p)
            if p.get("command") and not any(l == "Forms" for l in lines):
                raise Fail("%s: the entry %s has no Forms" % (p["where"], p["name"]))
            if not lines:
                raise Fail("%s: the page %s has no text" % (p["where"], p["name"]))
            pages.append({"name": p["name"], "title": p["title"], "words": p["words"], "lines": lines})
        out = ["; OODOS.TXT, made by tools/ug2help.py from the OODOS 2.x User's Guide, chapters 1-4: edit the book,",
               "; not this"]
        for p in pages:
            if len(p["title"]) > WIDTH:
                raise Fail("the page %s's title is wider than a line" % p["name"])
            out.append("<%s>" % p["name"])
            if p["words"]:
                out.append("[=]" + ", ".join(p["words"]))
            out.append(p["title"])
            for line in p["lines"]:
                if line.startswith("<"):
                    line = " " + line
                out.append(padded(line))
        out.append("<end>")
        return out, pages


def columns(cells, indent, width, most):
    """Lines of cells, each (shown, written), in up to `most` columns `width` apart, filled down, after `indent`
    blanks. Fewer columns if a cell doesn't fit its column (it would meet the next) or the line would show wider than
    WIDTH; one a line, wrapped, if even that won't do."""
    if not cells:
        return []
    longest = max(len(s) for s, _ in cells)
    n = most
    while n > 1 and (longest >= width or indent + (n - 1) * width + longest > WIDTH):
        n -= 1
    if n == 1:
        out = []
        for s, w in cells:
            out += Book.wrap([[(s, w)]], " " * indent, " " * indent, "contents")
        return out
    rows = (len(cells) + n - 1) // n
    out = []
    for r in range(rows):
        line = " " * indent
        for c in range(r, len(cells), rows):
            if c != r:
                line += " " * (width - len(cells[c - rows][0]))
            line += cells[c][1]
        out.append(line)
    return out


def shown(line):
    """What the help box shows of a line: its links' text."""
    return re.sub(r"\[\.\.([^\]]*)\]<[^>]*>", r"\1", line)


def padded(line):
    """The line with blanks at its end if mkhelp.py would count it narrower than it shows (Basic's help.py's way)."""
    width = len(line) + 1 - 4 * line.count("[")
    at = line.find("<")
    while at >= 0:
        gt = line.find(">", at)
        if gt < 0:
            break
        width -= gt - at + 1
        at = line.find("<", gt)
    short = len(shown(line)) + 1 - width
    return line + " " * short if short > 0 else line


def build(folder=BOOK):
    """OODOS.TXT's lines and its pages ({"name", "title", "words", "lines"}). Raises Fail."""
    return Book(folder).make()


def main(argv):
    folder = BOOK
    if len(argv) == 3 and argv[0] == "--book":
        folder, argv = argv[1], argv[2:]
    if len(argv) != 1:
        sys.exit("usage: ug2help.py [--book DIR] OUT.TXT")
    try:
        lines, pages = build(folder)
    except Fail as e:
        sys.exit("ug2help.py: %s" % e)
    with open(argv[0], "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("ug2help.py: %d pages (%d commands)" % (len(pages), sum(1 for p in pages if p["name"].isupper())))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
