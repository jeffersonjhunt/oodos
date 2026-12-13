#!/usr/bin/env python3
"""check_docs.py's own test (docs/README.md, "Checking the books").

    python3 -I -B docs/tools/test_check_docs.py

Copies what the check reads (docs/, hw/, AGENTS.md, README.md, oodos.inc,
oolib.inc and ooui.inc, OODOS 2.x's os.inc and its shell's cmds.c, tools/ug2help.py, the utilities' sources, ccp.s and
the files the books link to) into a scratch directory, checks the copy as
it is (it must pass), then breaks a fresh copy one way at a time and expects the check to fail, saying
what it found. Python 3's standard library only.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
CHECK = os.path.join(HERE, "check_docs.py")
PG7 = "docs/oodos-programmers-guide/07-function-reference.md"
INC = "oodos/include/oodos.inc"
UNWRITTEN = "docs/tools/unwritten.txt"
UTILS = "oodos/utils"
CCP = "oodos/sys/ccp.s"
SYSINC = "oodos/sys/sys.inc"
APPA = "docs/oodos-programmers-guide/appendix-a-errors.md"
APPD = "docs/oodos-programmers-guide/appendix-d-function-summary.md"
PG8 = "docs/oodos-programmers-guide/08-game-services.md"
PG5 = "docs/oodos-programmers-guide/05-memory-and-banking.md"
PG9 = "docs/oodos-programmers-guide/09-user-interface.md"
PG6 = "docs/oodos-programmers-guide/06-program-formats.md"
OOLIB = "oodos/include/oolib.inc"
OOUI = "oodos/include/ooui.inc"
VMEM = "oodos/include/vmem.inc"
BIOSFN = "oodos/include/biosfn.inc"
OS_INC = "oodos2/include/os.inc"
PG2_3 = "docs/oodos2-programmers-guide/03-function-reference.md"
SHELL_CMDS = "oodos2/shell/cmds.c"
UG2_3 = "docs/oodos2-users-guide/03-commands.md"
UG2_1 = "docs/oodos2-users-guide/01-starting.md"
UG2_5 = "docs/oodos2-users-guide/05-oobasic.md"
UG2HELP = "tools/ug2help.py"

# An OOUI call's entry as its template has it (guard D3).
UILOAD = """
<a id="ui-load"></a>
### ui_load: OOUI.BNK loaded

#### Entry

A/X an FCB, or 0.

#### Exit

Carry clear.

#### Refusals

None.

#### Side effects

A, X and Y.

#### Since

`UI_IFACE` 1

#### Status

**built**
"""

# The same for a call that isn't there (add_call).
UIFROB = UILOAD.replace("ui-load", "ui-frob").replace("ui_load", "ui_frob")

# A utility entry as the template has it, for a command that isn't one.
FROB = """
<a id="util-frob"></a>
### FROB: nothing

#### Forms

```
FROB
```

#### Options

None.

#### Output

None.

#### Errors

None.

#### Since

Not yet.

#### Status

**proposed**

#### CP/M 3

None.
"""


def links_out(root):
    """The files outside docs/ and hw/ that docs/ and AGENTS.md link to."""
    out = set()
    for dirpath, _, files in os.walk(os.path.join(root, "docs")):
        for f in files:
            if f.endswith(".md"):
                out |= targets(root, os.path.join(dirpath, f))
    out |= targets(root, os.path.join(root, "AGENTS.md"))
    return {p for p in out if not p.startswith(("docs" + os.sep, "hw" + os.sep))}


def targets(root, path):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    out = set()
    found = re.findall(r"\]\(([^)\s#]+)(?:#[^)]*)?\)", text)
    # A listing's file too, if it is there: docs/README.md shows the marker itself, in a code block.
    found += [t for t in re.findall(r"^<!--\s*listing:\s*(\S+?)(?::\d+-\d+)?\s*-->\s*$", text, re.M)
              if os.path.isfile(os.path.join(os.path.dirname(path), t))]
    for t in found:
        if not re.match(r"^[a-z][a-z0-9+.-]*:", t):
            p = os.path.relpath(os.path.normpath(os.path.join(os.path.dirname(path), t)), root)
            if not p.startswith(".."):
                out.add(p)
    return out


def copy_tree(dest):
    ignore = shutil.ignore_patterns("build", "__pycache__")
    for d in ("docs", UTILS):  # hw/, the design record, left the tree on 2026-12-13 (planning moved to Gitea)
        shutil.copytree(os.path.join(REPO, d), os.path.join(dest, d), ignore=ignore)
    for f in sorted({"AGENTS.md", "README.md", INC, OOLIB, OOUI, VMEM, BIOSFN, CCP, SYSINC, OS_INC,
                       SHELL_CMDS, UG2HELP} | links_out(REPO)):
        src = os.path.join(REPO, f)
        if os.path.isdir(src):
            os.makedirs(os.path.join(dest, f), exist_ok=True)  # a link to a directory: it need only exist
            continue
        os.makedirs(os.path.dirname(os.path.join(dest, f)), exist_ok=True)
        shutil.copy2(src, os.path.join(dest, f))


def run(root, *args):
    p = subprocess.run([sys.executable, "-I", "-B", CHECK, "--root", root, *args],
                       capture_output=True, text=True)
    return p.returncode, p.stdout + p.stderr


def edit(root, rel, old, new, count=1):
    path = os.path.join(root, rel)
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if old not in text:
        raise AssertionError(f"the case's own text isn't in {rel}: {old!r}")
    with open(path, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new, count))


def edit_re(root, rel, pattern, new):
    """The first match of `pattern` in `rel` replaced by `new` (re.sub's), so a case needn't name text, such as
    a version, that the books change."""
    path = os.path.join(root, rel)
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if not re.search(pattern, text):
        raise AssertionError(f"the case's own pattern isn't in {rel}: {pattern!r}")
    with open(path, "w", encoding="utf-8") as f:
        f.write(re.sub(pattern, new, text, count=1))


def append(root, rel, text):
    with open(os.path.join(root, rel), "a", encoding="utf-8") as f:
        f.write(text)


def write(root, rel, text):
    with open(os.path.join(root, rel), "w", encoding="utf-8") as f:
        f.write(text)


def drop_line(root, rel, pattern):
    path = os.path.join(root, rel)
    with open(path, encoding="utf-8") as f:
        lines = f.read().splitlines(keepends=True)
    kept = [l for l in lines if not re.match(pattern, l)]
    if len(kept) == len(lines):
        raise AssertionError(f"no line {pattern!r} in {rel}")
    with open(path, "w", encoding="utf-8") as f:
        f.writelines(kept)


def oolib_iface(root):
    """sys.inc's OOLIB_IFACE in the copy, so a case needn't name a version the books change."""
    with open(os.path.join(root, SYSINC), encoding="utf-8") as f:
        return int(re.search(r"^OOLIB_IFACE\s*=\s*(\d+)", f.read(), re.M).group(1))


def ui_iface(root):
    """ooui.inc's UI_IFACE in the copy (guard D5)."""
    with open(os.path.join(root, OOUI), encoding="utf-8") as f:
        return int(re.search(r"^UI_IFACE\s*=\s*(\d+)", f.read(), re.M).group(1))


def unlist(root, line):
    """A line taken off unwritten.txt, as a writer does when the entry or the name is written."""
    drop_line(root, UNWRITTEN, rf"^{re.escape(line)}\n")



def add_call(root, *names):
    """OOUI calls that aren't there, ui_frob and the rest, added to ooui.inc's .global lines (guard D3): a case
    writes, lists or breaks their entries whatever the books have of the real calls."""
    edit(root, OOUI, ".global ui_setrange,", ".global " + "".join(f"{n}, " for n in names) + "ui_setrange,")


def add_name(root, *names):
    """Names that aren't there, UW_FROB and the rest, added to ooui.inc (guard D4), for the same reason."""
    edit(root, OOUI, ".endmacro\n\n.endif",
         ".endmacro\n" + "".join(f"{n:<15} = 99\n" for n in names) + "\n.endif")


def add_inc_name(root, name):
    """A name that isn't there added to oodos.inc (guard D4: anywhere in the Programmer's Guide)."""
    edit(root, INC, "EQ_LEN          = 8\n", f"EQ_LEN          = 8\n{name:<15} = 99\n")

def coverage_adds_up(root, out):
    """make coverage's lines for guard D4's names add up, with D3's calls, to the names the check counted: so no
    call is counted twice, as a name in the books too."""
    total = int(re.search(r"(\d+) include names", out).group(1))
    calls = int(re.search(r"(\d+) OOUI calls", out).group(1))
    lines = re.findall(r"^(\S+)'s names: (\d+) in the books, (\d+) to write$", out, re.M)
    files = {f for f, _, _ in lines}
    return ({"oodos.inc", "biosfn.inc", "oolib.inc", "vmem.inc", "ooui.inc"} <= files
            and sum(int(a) + int(b) for _, a, b in lines) + calls == total)


def ooui_row(root, out):
    """ooui.json's row for ui_frob is its entry's: written, its anchor, file, Since and Status; ui_frob2's unwritten"""
    import json
    with open(os.path.join(root, "docs/index/ooui.json"), encoding="utf-8") as f:
        rows = {r["name"]: r for r in json.load(f)}
    return (rows.get("ui_frob") == {"name": "ui_frob", "documented": True, "anchor": "ui-frob",
                                    "file": "oodos-programmers-guide/09-user-interface.md",
                                    "since": "`UI_IFACE` 1", "status": "built"}
            and rows.get("ui_frob2", {}).get("documented") is False)


def pruned(root, out):
    """--prune took off unwritten.txt the call and the name written now, and only those: what it took off"""
    with open(os.path.join(root, UNWRITTEN), encoding="utf-8") as f:
        lines = set(f.read().splitlines())
    return ("ui-frob" not in lines and "name-UW_FROB" not in lines and "ui-frob2" in lines
            and "name-UW_FROB2" in lines and "pruned 2 written entries and names" in out)


def drop_listings(root):
    """Every listing marker in the books gone, wherever the books have them."""
    for dirpath, _, files in os.walk(os.path.join(root, "docs")):
        for f in files:
            if f.endswith(".md"):
                path = os.path.join(dirpath, f)
                with open(path, encoding="utf-8") as fh:
                    text = fh.read()
                cut = re.sub(r"^<!--\s*listing:[^\n]*-->\n", "", text, flags=re.M)
                if cut != text:
                    with open(path, "w", encoding="utf-8") as fh:
                        fh.write(cut)


def edit_entry(root, rel, anchor, old, new):
    """edit(), but only within the entry whose anchor is `anchor`, up to the next entry's."""
    path = os.path.join(root, rel)
    with open(path, encoding="utf-8") as f:
        text = f.read()
    start = text.index(f'<a id="{anchor}"></a>')
    end = text.find('<a id="', start + 1)
    end = len(text) if end < 0 else end
    if old not in text[start:end]:
        raise AssertionError(f"the case's own text isn't in {rel}'s {anchor}: {old!r}")
    with open(path, "w", encoding="utf-8") as f:
        f.write(text[:start] + text[start:end].replace(old, new, 1) + text[end:])


def drop_entry(root, rel, anchor):
    """An entry taken out of its chapter: from its anchor to the next anchor, or the end."""
    path = os.path.join(root, rel)
    with open(path, encoding="utf-8") as f:
        text = f.read()
    start = text.index(f'<a id="{anchor}"></a>')
    end = text.find('<a id="', start + 1)
    end = len(text) if end < 0 else end
    with open(path, "w", encoding="utf-8") as f:
        f.write(text[:start] + text[end:])


# (name, what breaks the copy, a message the check must give; None: the check must pass)
CASES = [
    ("the tree as it is", lambda r: None, None),
    ("a function in oodos.inc with no entry",
     lambda r: edit(r, INC, "F_PARSE         = 152", "F_PARSE         = 152\nF_NEWONE        = 200"),
     "no entry bdos-200 (F_NEWONE)"),
    ("a function in hex in oodos.inc with no entry",
     lambda r: edit(r, INC, "F_PARSE         = 152", "F_PARSE         = 152\nF_NEWONE        = $C8"),
     "no entry bdos-200 (F_NEWONE)"),
    ("a function in oodos.inc the check can't read",
     lambda r: edit(r, INC, "F_PARSE         = 152", "F_PARSE         = 152\nF_NEWONE        = 2OO"),
     "can't evaluate F_NEWONE = 2OO"),
    ("oodos.inc renames a function an entry names",
     lambda r: edit(r, INC, "C_WRITESTR      = 9", "C_PRINTSTR      = 9"),
     "oodos.inc calls function 9 C_PRINTSTR, not C_WRITESTR"),
    ("an entry for a function oodos.inc hasn't",
     lambda r: drop_line(r, INC, r"^C_WRITESTR\s*="), "function 9 isn't in oodos.inc"),
    ("a written entry still on the unwritten list",
     lambda r: append(r, UNWRITTEN, "bdos-9\n"), "bdos-9 is written now: take it off the list"),
    ("an unwritten name that names nothing",
     lambda r: append(r, UNWRITTEN, "bdos-201\n"), "bdos-201 names nothing in the sources"),
    ("a utility with no entry and off the list",
     lambda r: edit(r, "docs/oodos-users-guide/04-built-in-commands.md", '<a id="util-type"></a>\n', ""),
     "no entry util-type (oodos/utils/type.s)"),
    ("a utility misspelled on the list",
     lambda r: append(r, UNWRITTEN, "util-setdeff\n"), "util-setdeff names nothing in the sources"),
    ("a new utility's source with no entry",
     lambda r: write(r, UTILS + "/newone.s", "; a new utility\n"), "no entry util-newone (oodos/utils/newone.s)"),
    ("a utility entry for a command that isn't one",
     lambda r: append(r, "docs/oodos-users-guide/05-utilities.md", FROB),
     "util-frob: no oodos/utils/frob.s, built-in or planned command"),
    ("a built-in with a hex length and no entry",
     lambda r: edit(r, CCP, '                .byte   2, "GO"',
                    '                .byte   $04, "HELP"\n                .word   B_HELP\n                .byte   2, "GO"'),
     "no entry util-help (a built-in in ccp.s)"),
    ("a line in BINAMES the check can't read",
     lambda r: edit(r, CCP, '                .byte   2, "GO"',
                    '                .byte   4 "HELP"\n                .word   B_HELP\n                .byte   2, "GO"'),
     "BINAMES: '.byte   4 \"HELP\"' isn't"),
    ("an entry missing a template heading",
     lambda r: edit(r, PG7, "#### Cycles\n\nNot measured.", "Not measured."), "no '#### Cycles'"),
    ("an entry's headings out of order",
     lambda r: edit_re(r, PG7, r"#### Since\n\n(OODOS \d+\.\d+)\n\n#### Status\n\n\*\*built\*\*",
                       r"#### Status\n\n**built**\n\n#### Since\n\n\1"),
     "no '#### Since' where the function template has it"),
    ("an entry with a heading the template hasn't",
     lambda r: edit(r, PG7, "#### CP/M 3\n", "#### Notes\n\nSome.\n\n#### CP/M 3\n"), "no '#### CP/M 3'"),
    ("an entry with an unknown status", lambda r: edit(r, PG7, "**built**", "**done**"), "its Status is"),
    ("an entry whose heading has another number",
     lambda r: edit(r, PG7, "### 9 C_WRITESTR:", "### 8 C_WRITESTR:"), "bdos-9: the heading says function 8"),
    ("a function entry in another book",
     lambda r: (edit(r, PG7, '<a id="bdos-2"></a>\n', ""),
                append(r, "docs/oodos-users-guide/06-errors.md",
                       "\n<a id=\"bdos-2\"></a>\n### 2 C_WRITE: a character\n")), "a function entry belongs in"),
    ("the same entry twice",
     lambda r: append(r, "docs/oodos-programmers-guide/appendix-a-errors.md",
                      "\n<a id=\"bdos-9\"></a>\n### 9 C_WRITESTR: again\n"), "entry bdos-9 twice"),
    ("an anchor twice in a file",
     lambda r: append(r, "docs/oodos-users-guide/06-errors.md", '\n<a id="here"></a>\n\n<a id="here"></a>\n'),
     "anchor here twice"),
    ("a link to a file that isn't there",
     lambda r: append(r, "docs/oodos-users-guide/06-errors.md", "\nSee [nothing](no-such-file.md).\n"),
     "link to no-such-file.md: no docs/oodos-users-guide/no-such-file.md"),
    ("a link to an anchor that isn't there",
     lambda r: append(r, "docs/oodos-users-guide/06-errors.md",
                      "\nSee [it](../oodos-programmers-guide/07-function-reference.md#bdos-201).\n"),
     "no anchor bdos-201 in docs/oodos-programmers-guide/07-function-reference.md"),
    ("a link to a heading outside docs/ that isn't there",
     lambda r: append(r, "docs/oodos-users-guide/06-errors.md",
                      "\nSee [it](../../test/gwbasic-ibm-pass.md#no-such-heading).\n"),
     "no anchor no-such-heading in test/gwbasic-ibm-pass.md"),
    ("a link from hw/ into docs/ to a file that isn't there",
     lambda r: (os.makedirs(os.path.join(r, "hw"), exist_ok=True),
                write(r, "hw/note.md", "# A note\n\nSee [nothing](../docs/no-such-file.md).\n")),
     "link to ../docs/no-such-file.md: no docs/no-such-file.md"),
    ("a link from README.md into docs/ to an anchor that isn't there",
     lambda r: edit(r, "README.md", "](docs/README.md)", "](docs/README.md#no-such-heading)"),
     "no anchor no-such-heading in docs/README.md"),
    ("a listing that isn't its file",
     lambda r: edit(r, "docs/examples/writestr.s", "; the function in Y", "; Y: the function"),
     "listing of ../examples/writestr.s differs from the file at its line 11"),
    ("a listing marker that isn't one",
     lambda r: edit(r, PG7, "<!-- listing: ../examples/writestr.out -->", "<!-- listing ../examples/writestr.out -->"),
     "a listing marker that isn't"),
    ("no listings", drop_listings, "examined no listings"),
    ("an example's code with no listing marker",
     lambda r: edit(r, PG7, "At the prompt, with WRITESTR.COM", "```\n        lda     #0\n```\n\nAt the prompt, with WRITESTR.COM"),
     "a code block under #### Example with no listing marker"),
    ("a heading under an entry's field is part of that field",
     lambda r: edit(r, PG7, "#### Errors\n\nNone.\n", "#### Errors\n\nNone.\n\n##### In each error mode\n\nThe same.\n"),
     None),
    ("an example's code under a deeper heading with no listing marker",
     lambda r: edit(r, PG7, "At the prompt, with WRITESTR.COM",
                    "##### Another\n\n```\n        lda     #0\n```\n\nAt the prompt, with WRITESTR.COM"),
     "a code block under #### Example with no listing marker"),
    ("a listed example with no expected output",
     lambda r: os.remove(os.path.join(r, "docs/examples/writestr.out")),
     "an example with no expected output isn't tested"),
    ("an example with a utility's name",
     lambda r: (write(r, "docs/examples/date.s", "; not DATE.COM\n"), write(r, "docs/examples/date.out", "")),
     "date is a utility's name"),
    ("a C example with no expected output",
     lambda r: write(r, "docs/examples/cnoout.c", "int main(void) { return 0; }\n"),
     "docs/examples/cnoout.c: no expected output beside it"),
    ("a C example and a ca65 one with one name",
     lambda r: (write(r, "docs/examples/writestr.c", "int main(void) { return 0; }\n")),
     "writestr.s and writestr.c: two programs"),
    ("an example with a name longer than 8",
     lambda r: (write(r, "docs/examples/longnamed.s", "; LONGNAMED\n"), write(r, "docs/examples/longnamed.out", "")),
     "a name longer than 8 characters"),
    ("an index edited by hand",
     lambda r: edit_re(r, "docs/index/functions.json", r'"since": "OODOS \d+\.\d+"', '"since": "OODOS 9.9"'),
     "docs/index/functions.json: isn't what the entries generate"),
    ("an index naming an anchor that isn't there",
     lambda r: edit(r, "docs/index/functions.json", '"anchor": "bdos-9"', '"anchor": "bdos-999"'),
     "anchor bdos-999 isn't in oodos-programmers-guide/07-function-reference.md"),
    ("appendix A's unassigned numbers with 77-97 back in them (guard D1)",
     lambda r: edit_re(r, APPA, r"the unassigned 61–71, \d+–97 and", "the unassigned 61–71, 77–97 and"),
     "listed but not free"),
    ("appendix D's unassigned numbers missing one (guard D1)",
     lambda r: edit_re(r, APPD, r"the unassigned 61-71, 86-97 and", "the unassigned 61-71, 87-97 and"),
     "free but not listed"),
    ("chapter 5's table with 84 no longer reserved (guard D1)",
     lambda r: edit(r, PG5, "| 79, 84 | reserved for OODOS", "| 79 | reserved for OODOS"),
     "chapter 5's reserved numbers aren't oodos.inc's and the policy's: [] listed reserved but not, [84]"),
    ("chapter 5's table giving 86 away (guard D1)",
     lambda r: edit(r, PG5, "| 86–97 | OODOS's reserve, unassigned", "| 87–97 | OODOS's reserve, unassigned"),
     "chapter 5's unassigned numbers aren't oodos.inc's and the policy's: [] listed unassigned but not, [86]"),
    ("a reserved number given a function in oodos.inc (guard D1)",
     lambda r: edit(r, INC, "F_PARSE         = 152", "F_PARSE         = 152\nO_RESERVED      = 79"),
     "79 is reserved, but oodos.inc names it O_RESERVED"),
    ("chapter 8's current interface version behind sys.inc's (guard D2)",
     lambda r: edit_re(r, PG8, r"\*\*The current interface version is \d+\*\*",
                       "**The current interface version is 22**"),
     "says the current interface version is 22"),
    ("chapter 8's table of versions short of sys.inc's (guard D2)",
     lambda r: drop_line(r, PG8, rf"^\| {oolib_iface(r)} \| "), "the table of interface versions ends at"),
    # Guard D3: OOUI's calls
    ("a ui_ call on ooui.inc's .global lines with no entry (guard D3)",
     lambda r: edit(r, OOUI, ".global ui_setrange,", ".global ui_newone, ui_setrange,"),
     "no entry ui-newone (ooui.inc's ui_newone), and it isn't in docs/tools/unwritten.txt"),
    ("a call's entry written and taken off the list (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, UNWRITTEN, "ui-frob\n"), append(r, PG9, UIFROB),
                unlist(r, "ui-frob"), run(r, "--write-index")), None),
    ("a call's entry written and still on the list (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, UNWRITTEN, "ui-frob\n"), append(r, PG9, UIFROB),
                run(r, "--write-index")), "ui-frob is written now: take it off the list"),
    ("an entry for a call ooui.inc hasn't (guard D3)",
     lambda r: append(r, PG9, UIFROB),
     "ui-frob: ooui.inc's .global lines have no ui_frob"),
    ("a call on the list that names nothing (guard D3)",
     lambda r: append(r, UNWRITTEN, "ui-frob\n"), "ui-frob names nothing in the sources"),
    ("a call's entry with a heading that isn't its name (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, PG9, UIFROB.replace("### ui_frob:", "### UI_FROB:"))),
     "ui-frob: the heading isn't '### ui_name: what'"),
    ("a call's entry missing a template heading (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, PG9, UIFROB.replace("#### Refusals\n\nNone.\n\n", ""))),
     "ui-frob: no '#### Refusals' where the call template has it"),
    ("a built call's Since that isn't a UI_IFACE (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, PG9, UIFROB.replace("`UI_IFACE` 1", "OODOS 0.9"))),
     "ui-frob: a built call's Since is 'UI_IFACE n'"),
    ("a call's entry outside chapter 9 (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, PG8, UIFROB)),
     "ui-frob: an OOUI call's entry belongs in oodos-programmers-guide's 09-user-interface.md"),
    ("no ui_ calls on ooui.inc's .global lines (guard D3)",
     lambda r: drop_line(r, OOUI, r"^\.global ui_"),
     "examined no ui_ calls on ooui.inc's .global lines"),
    ("ooui.json says what a call's entry says (guard D3)",
     lambda r: (add_call(r, "ui_frob", "ui_frob2"), append(r, UNWRITTEN, "ui-frob2\n"), append(r, PG9, UIFROB),
                run(r, "--write-index")), ooui_row),
    ("a call's Since past ooui.inc's UI_IFACE (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, PG9, UIFROB.replace("`UI_IFACE` 1", "`UI_IFACE` 99"))),
     "ui-frob: its Since is UI_IFACE 99, and ooui.inc's UI_IFACE is"),
    ("a call's Since of UI_IFACE 0 (guard D3)",
     lambda r: (add_call(r, "ui_frob"), append(r, PG9, UIFROB.replace("`UI_IFACE` 1", "`UI_IFACE` 0"))),
     "ui-frob: its Since is UI_IFACE 0"),
    ("a .global line with a token that isn't a name (guard D3, D4)",
     lambda r: edit(r, OOUI, ".global ui_setrange,", ".global ui_x+1, ui_setrange,"),
     "can't read 'ui_x+1' on a .global line"),
    # Guard D4: the includes' names
    ("a name in oolib.inc nowhere in the Programmer's Guide and off the list (guard D4)",
     lambda r: edit(r, OOLIB, ".global GX_FONT, GX_TEXT, GX_ASSET", ".global GX_FONT, GX_TEXT, GX_ASSET, GX_NEWONE"),
     "GX_NEWONE isn't in the Programmer's Guide as a code span, and name-GX_NEWONE isn't in docs/tools/unwritten.txt"),
    ("an equate in oodos.inc nowhere in the Programmer's Guide and off the list (guard D4)",
     lambda r: edit(r, INC, "F_PARSE         = 152", "F_PARSE         = 152\nSL_NEWONE       = 3"),
     "SL_NEWONE isn't in the Programmer's Guide as a code span"),
    ("a macro in ooui.inc not in chapter 9 and off the list (guard D4)",
     lambda r: edit(r, OOUI, ".endmacro\n\n.endif", ".endmacro\n.macro UI_NEWONE id\n        .byte id\n.endmacro\n.endif"),
     "UI_NEWONE isn't in the Programmer's Guide's 09-user-interface.md as a code span"),
    ("a name written in a code span and taken off the list (guard D4)",
     lambda r: (add_inc_name(r, "SL_FROB"), append(r, PG6, "\nThe count is `SL_FROB`.\n")), None),
    ("a name written in a code span and still on the list (guard D4)",
     lambda r: (add_inc_name(r, "SL_FROB"), append(r, UNWRITTEN, "name-SL_FROB\n"),
                append(r, PG6, "\nThe count is `SL_FROB`.\n")),
     "name-SL_FROB is in the Programmer's Guide now: take it off the list"),
    ("an ooui.inc name in chapter 9 and still on the list (guard D4)",
     lambda r: (add_name(r, "UW_FROB"), append(r, UNWRITTEN, "name-UW_FROB\n"), append(r, PG9, "\nIt is `UW_FROB`.\n")),
     "name-UW_FROB is in the Programmer's Guide's 09-user-interface.md now: take it off the list"),
    ("an ooui.inc name only outside chapter 9, taken off the list (guard D4)",
     lambda r: (add_name(r, "UW_FROB"), append(r, PG8, "\nIt is `UW_FROB`.\n")),
     "UW_FROB isn't in the Programmer's Guide's 09-user-interface.md as a code span"),
    ("a name only in a fenced block, taken off the list (guard D4)",
     lambda r: (add_inc_name(r, "SL_FROB"), append(r, PG6, "\n```\n        lda     #SL_FROB ; `SL_FROB`\n```\n")),
     "SL_FROB isn't in the Programmer's Guide as a code span"),
    ("a name only in prose, not a code span, taken off the list (guard D4)",
     lambda r: (add_inc_name(r, "SL_FROB"), append(r, PG6, "\nThe count is SL_FROB.\n")),
     "SL_FROB isn't in the Programmer's Guide as a code span"),
    ("a listed name that no include defines (guard D4)",
     lambda r: append(r, UNWRITTEN, "name-NO_SUCH\n"), "name-NO_SUCH names nothing in oodos.inc, oolib.inc, ooui.inc or the files they include"),
    ("a name listed twice (guard D4)",
     lambda r: (add_name(r, "UW_FROB"), append(r, UNWRITTEN, "name-UW_FROB\nname-UW_FROB\n")), "name-UW_FROB twice"),
    ("a private name and the include guard aren't asked for (guard D4)",
     lambda r: edit(r, OOLIB, ".endif", "_OOLIB_OWN      = 1\n.endif"), None),
    ("a line in an include the check can't read (guard D4)",
     lambda r: edit(r, OOLIB, ".endif", "        lda     #1\n.endif"), "can't read 'lda     #1'"),
    ("a name defined twice in an include (guard D4)",
     lambda r: edit(r, OOUI, ".endmacro\n\n.endif", ".endmacro\nUW_LEN          = 16\n.endif"), "UW_LEN twice"),
    ("a .define nowhere in the Programmer's Guide and off the list (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "vmem.inc"\n.define OO_TWO 2'), "OO_TWO isn't in"),
    ("a label nowhere in the Programmer's Guide and off the list (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "vmem.inc"\nOO_LABEL:'), "OO_LABEL isn't in"),
    ("a := equate nowhere in the Programmer's Guide and off the list (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "vmem.inc"\nOO_COLON := 3'), "OO_COLON isn't in"),
    ("a .set equate nowhere in the Programmer's Guide and off the list (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "vmem.inc"\nOO_SET .set 4'), "OO_SET isn't in"),
    ("a .macro inside a macro (guard D4)",
     lambda r: edit(r, OOUI, ".macro UI_DESKTOP id\n", ".macro UI_DESKTOP id\n.macro UI_INNER\n"),
     ".macro inside a macro"),
    ("a macro ended by .endmac, then a name off the list (guard D4)",
     lambda r: edit(r, OOUI, ".endmacro\n\n.endif", ".endmac\nUX_NEWONE       = 99\n.endif"),
     "UX_NEWONE isn't in the Programmer's Guide's 09-user-interface.md"),
    ("a macro ended by an indented .endmacro, then a name off the list (guard D4)",
     lambda r: edit(r, OOUI, ".endmacro\n\n.endif", "        .endmacro\nUX_NEWONE       = 99\n.endif"),
     "UX_NEWONE isn't in the Programmer's Guide's 09-user-interface.md"),
    ("a macro with no .endmacro (guard D4)",
     lambda r: edit(r, OOUI, ".endmacro\n\n.endif", "\n.endif"), ".macro with no .endmacro"),
    ("a name only in an HTML comment, taken off the list (guard D4)",
     lambda r: (add_name(r, "UW_FROB"), append(r, PG9, "\n<!-- TODO: `UW_FROB` -->\n")),
     "UW_FROB isn't in the Programmer's Guide's 09-user-interface.md as a code span"),
    ("a name only in an HTML comment over lines, taken off the list (guard D4)",
     lambda r: (add_name(r, "UW_FROB"), append(r, PG9, "\n<!-- TODO:\nIt is `UW_FROB`.\n-->\n")),
     "UW_FROB isn't in the Programmer's Guide's 09-user-interface.md as a code span"),
    # Guard D4: the files the includes include, read under the includer's rule
    ("a name of vmem.inc, through oolib.inc, nowhere in the Programmer's Guide and not on the list (guard D4)",
     lambda r: edit(r, VMEM, "VM_PROG_END     = $1C0000\n", "VM_PROG_END     = $1C0000\nVM_FROB         = 1\n"),
     "VM_FROB isn't in the Programmer's Guide as a code span"),
    ("a member added to biosfn.inc's .enum, through oodos.inc (guard D4)",
     lambda r: edit(r, BIOSFN, "        COUNT\n", "        COUNT\n        NEWONE\n"),
     "BIOS::NEWONE isn't in the Programmer's Guide as a code span"),
    ("an .enum member written as NAME::MEMBER and still on the list (guard D4)",
     lambda r: append(r, UNWRITTEN, "name-BIOS::BOOT\n"),
     "name-BIOS::BOOT is in the Programmer's Guide now: take it off the list"),
    ("an .enum with no .endenum (guard D4)",
     lambda r: edit(r, BIOSFN, ".endenum\n", ""), ".enum BIOS with no .endenum"),
    ("an include from outside oodos/include (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "../sys/sys.inc"'),
     '.include "../sys/sys.inc": not a file in oodos/include'),
    ("an include of a file that isn't there (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "vmem.inc"\n.include "nosuch.inc"'),
     '.include "nosuch.inc": not a file in oodos/include'),
    ("a top-level .assert in an include (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "vmem.inc"\n.assert 1 = 1, error, "one"'), None),
    ("a .define with arguments is its name (guard D4)",
     lambda r: edit(r, OOLIB, '.include "vmem.inc"', '.include "vmem.inc"\n.define OO_MAX(a, b) ((a) > (b))'),
     "OO_MAX isn't in the Programmer's Guide as a code span, and name-OO_MAX isn't"),
    ("make coverage's names add up, D3's calls apart (guard D4)",
     lambda r: None, coverage_adds_up, ("--coverage",)),
    # --prune (make prune): the list shrunk by the check, not by hand
    ("--prune takes what is written now off the list",
     lambda r: (add_call(r, "ui_frob", "ui_frob2"), add_name(r, "UW_FROB", "UW_FROB2"),
                append(r, UNWRITTEN, "ui-frob\nui-frob2\nname-UW_FROB\nname-UW_FROB2\n"), append(r, PG9, UIFROB),
                append(r, PG9, "\nIt is `UW_FROB`.\n"), run(r, "--write-index")), pruned,
     ("--prune",)),
    ("--prune leaves a listed name that names nothing, which fails",
     lambda r: append(r, UNWRITTEN, "name-NO_SUCH\n"), "name-NO_SUCH names nothing", ("--prune",)),
    # Guard D5: OOUI's version
    ("chapter 9's UI_IFACE behind ooui.inc's (guard D5)",
     lambda r: edit_re(r, PG9, r"\*\*The current `UI_IFACE` is \d+\*\*",
                       f"**The current `UI_IFACE` is {ui_iface(r) - 1}**"),
     "says the current UI_IFACE is"),
    ("ooui.inc's UI_IFACE raised and chapter 9 not (guard D5)",
     lambda r: edit_re(r, OOUI, r"(?m)^UI_IFACE        = \d+", f"UI_IFACE        = {ui_iface(r) + 1}"),
     "says the current UI_IFACE is"),
    ("ooui.inc with no UI_IFACE = n (guard D5)",
     lambda r: drop_line(r, OOUI, r"^UI_IFACE\s*="), "no UI_IFACE = n (guard D5)"),
    ("chapter 9 with no UI_IFACE line (guard D5)",
     lambda r: edit_re(r, PG9, r"\*\*The current `UI_IFACE` is (\d+)\*\*", r"The current `UI_IFACE` is \1"),
     "no one line '**The current `UI_IFACE` is N**' (guard D5)"),
    # OODOS 2.x's book (stage S4): os.inc's functions and their os- entries
    ("a function in os.inc with no entry",
     lambda r: edit(r, OS_INC, "CON_WRITE       = $0103", "CON_WRITE       = $0103\nCON_FROB        = $010F"),
     "no entry os-010f (os.inc's CON_FROB)"),
    ("os.inc renames a function an entry names",
     lambda r: edit(r, OS_INC, "CON_WRITE       = $0103", "CON_PUTS        = $0103"),
     "os.inc calls function $0103 CON_PUTS, not CON_WRITE"),
    ("a line among os.inc's functions the check can't read",
     lambda r: edit(r, OS_INC, "CON_WRITE       = $0103", "CON_WRITE       = $0103\nCON_FROB        = $01O4"),
     "can't read 'CON_FROB        = $01O4"),
    ("a 2.x entry missing a template heading",
     lambda r: edit_entry(r, PG2_3, "os-0102", "#### C\n", ""), "os-0102: no '#### C'"),
    ("a 2.x entry's Since still the development series'",
     lambda r: edit_entry(r, PG2_3, "os-0102", "#### Since\n\nOODOS 2.0\n", "#### Since\n\nOODOS 2.0-dev build 3\n"),
     "os-0102: a built 2.x function's Since is 'OODOS 2.n'"),
    ("no function numbers in os.inc",
     lambda r: edit(r, OS_INC, "; --- functions", "; --- (none)"),
     "examined no function numbers in oodos2/include/os.inc"),
    # OODOS 2.x's User's Guide (stage S8): the shell's built-ins and their sh- entries
    ("a shell built-in with no entry",
     lambda r: edit(r, SHELL_CMDS, '    /* (end of the built-ins) */', '    { "FROB", c_frob },\n    /* (end of the built-ins) */'),
     "no entry sh-frob (the 2.x shell's FROB)"),
    ("a line among the built-ins the check can't read",
     lambda r: edit(r, SHELL_CMDS, '    /* (end of the built-ins) */', '    { "FROB", c_frob, "frob" },\n    /* (end of the built-ins) */'),
     "can't read '{ \"FROB\", c_frob, \"frob\" },' among the built-ins"),
    ("an sh- entry for a command the shell hasn't",
     lambda r: edit(r, SHELL_CMDS, '    { "ECHO", c_echo }', '    { "ECHOX", c_echo }'),
     "sh-echo: cmds.c's tables of built-ins and programs have no ECHO"),
    ("a command that is a program with no entry",
     lambda r: edit(r, SHELL_CMDS, '    /* (end of the programs) */', '    "FROB",\n    /* (end of the programs) */'),
     "no entry sh-frob (the 2.x shell's FROB)"),
    ("a line among the programs the check can't read",
     lambda r: edit(r, SHELL_CMDS, '    /* (end of the programs) */', '    { "FROB", "frob" },\n    /* (end of the programs) */'),
     "can't read '{ \"FROB\", \"frob\" },' among the programs"),
    ("an sh- entry for a program the table hasn't",
     lambda r: edit(r, SHELL_CMDS, '    "MOVE",', '    "MOVEX",'),
     "sh-move: cmds.c's tables of built-ins and programs have no MOVE"),
    # (OODOS 2.8) the system's help, made from the User's Guide's chapters 1-4 by tools/ug2help.py
    ("a word two of the help's topics claim",
     lambda r: edit(r, UG2_1, "## The boot\n", "## The boot\n\n<!-- help: CARD -->\n"),
     "can't make the help from the User's Guide: 01-starting.md:14: the word CARD is claimed by c1-the-card too"),
    ("a help marker that isn't one",
     lambda r: edit(r, UG2_1, "## The boot\n", "## The boot\n\n<!-- help: boot -->\n"),
     "a help marker that isn't '<!-- help: WORD, WORD -->'"),
    ("a help marker outside chapters 1-4",
     lambda r: edit(r, UG2_5, "\n## ", "\n<!-- help: OOBASIC -->\n\n## "),
     "a help marker outside the 2.x User's Guide's chapters 1-4"),
    ("a link in chapters 1-4 to nothing",
     lambda r: edit(r, UG2_1, "[chapter 4](04-making-a-card.md)", "[chapter 4](04-making-a-card.md#frob)"),
     "a link to 04-making-a-card.md#frob, which names nothing in chapters 1-4"),
    ("a 2.x command entry missing a template heading",
     lambda r: edit_entry(r, UG2_3, "sh-dir", "#### Errors\n", ""), "sh-dir: no '#### Errors'"),
    ("a 2.x command entry's Since still the development series'",
     lambda r: edit_entry(r, UG2_3, "sh-cd", "#### Since\n\nOODOS 2.0\n", "#### Since\n\nOODOS 2.0-dev build 8\n"),
     "sh-cd: a built 2.x command's Since is 'OODOS 2.n'"),
    ("no function numbers in oodos.inc",
     lambda r: edit(r, INC, "; BDOS functions", "; (no functions)"), "examined no function numbers in oodos.inc"),
]


def main():
    failed = 0
    with tempfile.TemporaryDirectory(prefix="check_docs.") as tmp:
        for i, (name, breaks, want, *args) in enumerate(CASES):
            root = os.path.join(tmp, str(i))
            copy_tree(root)
            breaks(root)
            code, out = run(root, *(args[0] if args else ()))
            if callable(want):  # a check of what it printed, the copy as it is
                ok = code == 0 and want(root, out)
            elif want is None:
                ok = code == 0 and "check_docs: OK" in out
            else:
                ok = code == 1 and want in out
            print(f"{'ok  ' if ok else 'FAIL'} {name}")
            if not ok:
                failed += 1
                wanted = ("a pass" if want is None else want.__doc__.split(":")[0].strip() if callable(want)
                          else repr(want))
                print(f"     exit {code}; wanted {wanted}; it said:")
                print("     " + out.strip().replace("\n", "\n     "))
            shutil.rmtree(root)
    print(f"test_check_docs: {len(CASES)} cases, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
