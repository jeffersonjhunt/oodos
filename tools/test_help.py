#!/usr/bin/env python3
"""The help's tools on the host (OODOS 2.8: hw/future/help-system.md, milestone 1): oodos2/dflat/mkhelp.py's
additions, made and read back, and the limits it holds a book to; tools/ug2help.py's OODOS.TXT from the User's
Guide, a page for every command of the shell's tables, made into a book by mkhelp.py. HELP itself is test_oo2_shell's
and test_oo2_basic's; EDIT's and Basic's F1 on the files mkhelp.py makes, test_oo2_dflat's and oobasic's.

    python3 -I tools/test_help.py

Python 3's standard library only.
"""
import importlib.util
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


mkhelp = load("mkhelp", os.path.join(ROOT, "oodos2", "dflat", "mkhelp.py"))
ug2help = load("ug2help", os.path.join(ROOT, "tools", "ug2help.py"))

failed = 0


def check(what, ok):
    global failed
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        failed += 1


def fails(what, src, says, book=b"T", start=None):
    try:
        mkhelp.make(src, book, start)
    except mkhelp.HelpError as e:
        check(what, says in str(e))
        if says not in str(e):
            print("     it said: %s" % e)
        return
    check(what + " (it made the file)", False)


BOOK = b"""; a book of three pages
<A>
[>>]<B>
[=]ALPHA, first
A: the first page
 Its text.
<B>
[<<]<A>
B: the second
 See {A}, or {the first|A}.
<C>
C: the third, found by its name
 [..A link]<A> as D-Flat writes one.
<end>
"""


def additions():
    data, _ = mkhelp.make(BOOK, b"T", b"B")
    r = mkhelp.read(data)
    check("the block, version 1, after the table", r["block"] == 1)
    check("the book's name and its first page", r["book"] == b"T" and r["start"] == 1)
    check("each page's title, as shown", r["titles"] == [b"A: the first page", b"B: the second",
                                                          b"C: the third, found by its name"])
    words = dict(r["words"])
    check("[=]'s words, and a page without them found by its name, in either case",
          words.get(b"ALPHA") == 0 and words.get(b"first") == 0 and words.get(b"B") == 1 and words.get(b"C") == 2)
    check("the words in the order of their capitals", [w.upper() for w, _ in r["words"]] ==
          sorted(w.upper() for w, _ in r["words"]))
    a, b = r["pages"][0], r["pages"][1]
    check("[=] lines left out of the text", b"[=]" not in b"".join(a["lines"]) and a["height"] == 1)
    check("{} links made D-Flat's", b["lines"] == [b" See [..A]<A>, or [..the first]<A>."])
    check("a link line's width what it shows", b["width"] == len(b" See A, or the first.") + 1)
    plain = BOOK.replace(b"[=]ALPHA, first\n", b"").replace(b"{A}, or {the first|A}", b"[..A]<A>, or so")
    data, _ = mkhelp.make(plain, b"T")
    r = mkhelp.read(data)
    table = int.from_bytes(data[-4:], "little")
    block = int.from_bytes(data[-12:-8], "little")
    check("a text without the additions: the table, then the block straight after it, which the help box never "
          "reads", data[-8:-4] == b"HELP" and table < block and r["start"] == 0 and r["block"] == 1)
    check("a file without the block read as a book of its pages' names",
          mkhelp.read(data[:block] + data[-4:])["words"] == [(b"A", 0), (b"B", 1), (b"C", 2)])


def limits():
    """The mistakes a book's author can make that a reader would take badly: said when the book is made."""
    fails("a link to a page that isn't there", BOOK.replace(b"{A}", b"{Z}"), "a link to 'Z', which isn't a page")
    fails("a page's name over 29 characters", BOOK.replace(b"<C>", b"<" + b"C" * 30 + b">"), "29")
    fails("a line showing over 70", BOOK.replace(b" Its text.", b" " + b"x" * 71), "70")


def system_book():
    lines, pages = ug2help.build()
    names = {p["name"] for p in pages}
    with open(os.path.join(ROOT, "oodos2", "shell", "cmds.c"), encoding="utf-8") as f:
        cmds = set(re.findall(r'^    (?:\{ )?"([A-Z][A-Z0-9]*)",', f.read(), re.M))
    check("cmds.c's commands read (%d)" % len(cmds), len(cmds) > 20 and "HELP" in cmds and "DIR" in cmds)
    check("a page for every command", cmds <= names)
    src = ("\n".join(lines) + "\n").encode("ascii")
    data, _ = mkhelp.make(src, b"OODOS", b"contents")
    r = mkhelp.read(data)
    words = dict((w.upper(), n) for w, n in r["words"])
    check("OODOS.HLP made, its first page the contents", r["book"] == b"OODOS" and r["pages"][r["start"]]["name"] ==
          b"contents")
    mk = r["pages"][words[b"MKDIR"]]
    check("MKDIR finds its page, titled by its entry's heading", mk["title"] == b"MKDIR: make a folder")
    check("a topic found by its words (PATTERNS)", r["pages"][words[b"PATTERNS"]]["title"] == b"Patterns")
    # (oodos#45) The contents: the topics as links, every one and nothing else, so that a command never counts
    # against the page's 50; every command's name as text, in the columns.
    c = next(p for p in pages if p["name"] == "contents")
    linked = re.findall(r"\[\.\.[^\]]*\]<([^>]*)>", "\n".join(c["lines"]))
    topics = [p["name"] for p in pages if p["name"] != "contents" and not p["name"].isupper()]
    check("the contents links each topic once (%d), and no command" % len(linked), sorted(linked) == sorted(topics))
    shown = [ug2help.shown(l) for l in c["lines"]]
    at = shown.index("Commands (HELP name shows one)")
    named = " ".join(shown[at + 1:]).split()
    check("the contents names every command, as text",
          sorted(named) == sorted(n for n in names if n.isupper()) and cmds <= set(named))
    check("the contents' topics by chapter, short titles, two columns",
          "     Jobs" + " " * 32 + "Errors" in shown and "  3. Commands" in shown and "Topics" == shown[0])


additions()
limits()
system_book()
print("test_help: %s" % ("%d failed" % failed if failed else "OK"))
sys.exit(1 if failed else 0)
