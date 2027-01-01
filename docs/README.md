# OODOS's books

Four books, for people and for agents: the OODOS Programmer's Guide and the OODOS User's Guide, for OODOS 1.x on
the OO-1, and the OODOS 2.x Programmer's Guide and User's Guide, for OODOS 2.x on the OO-2. The third book of the
OO-1, the [OO-1 Technical Reference](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/docs/oo1-technical-reference/README.md), is the oo-1
repository's, with the hardware it describes. [hw/](https://github.com/jeffersonjhunt/oodos/tree/95825e29242bea3655b0fb0892f8e4cfeeef03b0/hw) is the design record (out of the tree since
2026-12-13, kept in git history): the why, the decisions, the
options turned down. These are the reference: the what, written from hw/'s as-built sections and the code, linking
back to hw/ for the reasons. For the interfaces OODOS 1.0 froze ([AGENTS.md](../AGENTS.md) lists them), the book is
right: where the code differs, the code is the bug, and making it do what the entry says is a fix, not a change (an
entry that is plainly a slip goes to the owner, not quietly to the code). Elsewhere (the Technical Reference's
registers, OODOS's internals, system.inc, the ROM's entries, the emulator, cycle timing) the code is right and the
book is a bug.

| Book | For | Covers |
|---|---|---|
| [OODOS Programmer's Guide](oodos-programmers-guide/README.md) | anyone writing a `.COM` or `.PRL` program | the BDOS call, the file system, the console and the SCB, memory and banking, the program formats, every function |
| [OODOS User's Guide](oodos-users-guide/README.md) | whoever types at `A>` | the command line, drives and files, the built-in commands, the utilities, errors, GW-BASIC |
| [OODOS 2.x Programmer's Guide](oodos2-programmers-guide/README.md) | anyone writing a native program for OODOS 2.x on the OO-2 | what OODOS 2.0 froze ([oodos2-freeze.md](oodos2-freeze.md)) and what each later 2.x release adds: the system call, its groups, the errors and blocks, programs, the C wrappers, files, the `.816` format, the devices, video, sound and fonts |
| [OODOS 2.x User's Guide](oodos2-users-guide/README.md) | whoever types at OODOS 2.x's prompt on the OO-2 | what OODOS 2.0 froze and what each later 2.x release adds: the boot, volumes and paths, programs by name, Startup, the shell's commands, making a card, OOBASIC, EDIT and Basic |

The Programmer's and User's Guides follow the outlines of CP/M 3's two guides and keep the meaning of every
function number, but every word is ours: no Digital Research text or code goes into them, as none goes into OODOS
([hw/oodos.md, "Goals"](https://github.com/jeffersonjhunt/oodos/blob/36bb1093899a2d28f4acb20d1d5f072784475411/hw/oodos.md#goals)). An agent starting on OO-1 code reads [AGENTS.md](../AGENTS.md)
first. The Technical Reference ([in oo-1](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/docs/oo1-technical-reference/README.md)) is for BIOS,
driver and OOLIB writers and bare-metal and ROM programs: the backplane, banking, the boot, interrupts, DMA, each card's registers, Apple II mode.

## Phases

The books are written in phases of their own (decided 2026-10-31):

- **G0:** this skeleton: every chapter's scope and sections, the templates, the indexes, the checks, the examples
  suite, and one entry written in full ([function 9](oodos-programmers-guide/07-function-reference.md#bdos-9)).
- **G1:** the Programmer's Guide for what OODOS phases 0-4 have built, and the User's Guide.
- **G2:** the Technical Reference (now oo-1's), for what the emulator implements: every chapter, and an entry for
  each of the 155 registers backplane.inc names.
- **G3:** with the OOLIB phase, which settles [hw/oolib.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/oolib.md)'s open questions first: the
  Programmer's Guide's chapter 8. Done: chapter 8 covers OOLIB's steps L1-L6.
- **G4:** the books for OODOS 1.0 (roadmap phase 4,
  [oo-1's hw/roadmap.md](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/hw/roadmap.md#phase-4-the-books-for-10)),
  since the 1.0 wording makes the books the reference for the frozen interfaces: guards D3-D5 (OOUI's calls, every
  name the includes define, OOUI's version); the Programmer's Guide's chapter 9, OOUI, and the names left in the
  rest of it; the User's Guide's chapter 7, GW-BASIC; a check pass of the Technical Reference.
- **1.0:** the Programmer's Guide is the reference for the interfaces OODOS 1.0 froze (roadmap phase 5).
- **2.x:** OODOS 2.x's own books, in folders of their own ([hw/future/oodos2.md, D12](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#d12-versions-branches-and-the-1x-line)):
  the [Programmer's Guide](oodos2-programmers-guide/README.md) and the
  [User's Guide](oodos2-users-guide/README.md), the reference for what OODOS 2.0 froze
  ([oodos2-freeze.md](oodos2-freeze.md)); a later 2.x release adds to them (2.1: Caps Lock,
  [hw/future/release-2.1.md](https://github.com/jeffersonjhunt/oodos/blob/f0cb684165fe63b6c9e9ecfac0c997d1452ffba4/hw/future/release-2.1.md); 2.2: the shell's Tab,
  [hw/future/release-2.2.md](https://github.com/jeffersonjhunt/oodos/blob/ad352d7c524122dad547d11f24099316d0fbede2/hw/future/release-2.2.md); 2.3: programs side by side, redirection and OOBASIC,
  [hw/future/release-2.3.md](https://github.com/jeffersonjhunt/oodos/blob/11b84c2f187f7f335c6cbf73a54784649b8ee9c3/hw/future/release-2.3.md); 2.3.1: programs load faster,
  [hw/future/release-2.3.1.md](https://github.com/jeffersonjhunt/oodos/blob/6f2701af4f56805c0c401d87df7a76ad165cbdba/hw/future/release-2.3.1.md); 2.4: jobs that wait for `FG`, OOBASIC's native files,
  [hw/future/release-2.4.md](https://github.com/jeffersonjhunt/oodos/blob/dc24ccc6531dc408f1570489d2d91e68d18fbe4d/hw/future/release-2.4.md); 2.5: EDIT and D-Flat,
  [hw/future/release-2.5.md](https://github.com/jeffersonjhunt/oodos/blob/ce053d69fa1728bc079fe32afb82980ac24e0fbb/hw/future/release-2.5.md); 2.5.1: Edit 1.0, with the mouse, the cursor and a busy
  pointer, [hw/future/release-2.5.1.md](https://github.com/jeffersonjhunt/oodos/blob/edcdb57d67a5251d784c29071aa50f86f2eb6bb6/hw/future/release-2.5.1.md); 2.6: `-` switches for `MOUNT` and OOBASIC,
  faster file writes and room for more programs, [hw/future/release-2.6.md](https://github.com/jeffersonjhunt/oodos/blob/b4ec22ccc80d7e907848dc219555c67dd16aeb27/hw/future/release-2.6.md); 2.6.1: EDIT
  and D-Flat about four times faster a key, [hw/future/release-2.6.1.md](https://github.com/jeffersonjhunt/oodos/blob/79861949902b76123d4f4a98a76d12fa8d063d25/hw/future/release-2.6.1.md); 2.7: Basic 1.0 on the card,
  Undo and Redo, Search's wrap-around, `IN_WAIT` and an idle CPU, and the `/` switches removed,
  [hw/future/release-2.7.md](https://github.com/jeffersonjhunt/oodos/blob/ecb3f97596ef1d59c0faafa5eee1f60c98cd0adf/hw/future/release-2.7.md); 2.8: the shell's line editing and history, its commands as
  programs, ZIP and UNZIP, HELP as text, EDIT's Tile, Cascade and Compare, and Basic 2.0,
  [hw/future/release-2.8.md](https://github.com/jeffersonjhunt/oodos/blob/95825e29242bea3655b0fb0892f8e4cfeeef03b0/hw/future/release-2.8.md);
  from 2.9, each release's additions are in [CHANGELOG.md](../CHANGELOG.md)).

After G3, an OODOS phase isn't done until its chapters, entries and indexes are.

The books were one tree with the Technical Reference until the split of 2026-12-01; its registers, their entries
and their check went to oo-1 with it.

## Status tags

Every entry says how far what it describes has got, in its `#### Status`:

- **built:** in OODOS.SYS (or on the card) and tested.
- **proposed:** designed, not built.

## Conventions

- **Numbers.** Hex with a `$`, in a code span: `$C680`, `$FF`. Decimal plain: function 9, 128 bytes. Binary with
  a `%`: `%1010`. Bits are numbered from 0, the least significant; "bit 7" is the top of a byte.
- **Registers.** The CPU's are A, X, Y, S, P and its flags (C, Z, I, D, V, N). A word in registers is "A (low)
  and X (high)", written A/X. A hardware register is called by its equate (`NB_WIN0`) and address
  (`$C680`), as [`backplane.inc`](../oo1/backplane.inc) names it (the frozen copy of oo-1 v1.0's).
- **Names.** BDOS functions by number and [`oodos.inc`](../oodos/include/oodos.inc)'s name: 9 `C_WRITESTR`.
  Drives as `A:`, files as `NAME.TYP`, keys as ^C.
- **Anchors.** Every entry has an explicit HTML anchor on the line before its heading, so a reader or an agent can
  link to it and the indexes can name it: `bdos-` and the function number (`bdos-14`), `util-` and the command's
  name (`util-dir`), `ui-` and an OOUI call's name after
  `ui_` (`ui-load`), `os-` and a 2.x function's number in four hex digits (`os-0103`), `sh-` and a 2.x shell
  command's name (`sh-dir`). Link to an entry as
  `07-function-reference.md#bdos-14`; to a section by GitHub's heading anchor.
- **Prose.** As [hw/oodos.md](https://github.com/jeffersonjhunt/oodos/blob/36bb1093899a2d28f4acb20d1d5f072784475411/hw/oodos.md): plain, short sentences, "ours" for what OODOS does its own way, no
  selling.

## Entries

Functions, commands and OOUI calls are written as entries, each from its template, with fixed headings in a fixed
order:

- [templates/function.md](templates/function.md): a BDOS function (Entry, Exit, Errors, Side effects, Cycles,
  Since, Status, CP/M 3; Example optional).
- [templates/utility.md](templates/utility.md): a built-in command or utility (Forms, Options, Output, Errors,
  Since, Status, CP/M 3; Examples optional).
- [templates/ooui-call.md](templates/ooui-call.md): an OOUI call, in the Programmer's Guide's chapter 9 (Entry,
  Exit, Refusals, Side effects, Since, Status; Example optional).
- [templates/os-function.md](templates/os-function.md): an OODOS 2.x function, in the 2.x Programmer's Guide's
  chapter 3 (Entry, Exit, Errors, Side effects, C, Since, Status), each checked against `oodos2/include/os.inc`.
- [templates/shell-command.md](templates/shell-command.md): a built-in command of the 2.x shell, in the 2.x User's
  Guide's chapter 3 (Forms, Output, Errors, Since, Status; Examples optional), anchored `sh-` and the name, each
  checked against the table in `oodos2/shell/cmds.c`.

The fields are `####` headings. A field may have its own `#####` headings; they are part of that field.

**To add an entry:**

1. Copy the template's block into the right chapter, in order (functions by number).
2. Fill in every heading. Take the facts from the code and its tests, and the reasons from hw/.
3. Take its anchor off [tools/unwritten.txt](tools/unwritten.txt), by hand or with `make -C docs prune`.
4. If it shows code, put the program in [examples/](examples/) with its expected output (below), and show it
   with a listing marker.
5. `make -C docs index`, then `make -C docs check`.

## Indexes

[index/functions.json](index/functions.json) and [index/ooui.json](index/ooui.json) list every BDOS function
number and every OOUI call, with its anchor, file and status once its entry is written (`"documented": false` until
then). An agent can find what it needs there without reading the books.

They are **generated**, by `make -C docs index` (`check_docs.py --write-index`), from the books' entries and the
includes, and committed (the Technical Reference's `registers.json` is oo-1's). One source of truth: a function's
name, its number and its anchor are said once, in
the entry and oodos.inc, and the index can't drift from them, because `make check` fails when the committed index
isn't what the entries generate. Kept by hand, an index would be a third copy to fall behind.

## Examples

[examples/](examples/) holds every program a book shows. Each `NAME.s` is an OODOS `.COM`, built by
[examples/Makefile](examples/Makefile) through oodos's own rules (`oodos.inc`, `cfg/com.cfg`, the 65C816 rules
gate). `NAME` is 8 characters at most, as it goes on `M:` as `NAME.COM`, and isn't a utility's, which
oodos/Makefile would build instead. `NAME.out` beside it is what it prints when typed at the CCP.
[`test_docs_examples`](../test/test_docs_examples.cpp), with the rig [`test/oodos_rig.h`](../test/oodos_rig.h),
puts each one on `M:`, runs it from the prompt and compares what it prints with its `.out`. It runs on the
emulator, the ooe-6502 repository's since the split, through its test API: `tools/check.sh` runs it (its step
`oo1-tests`), on the ooe-6502 build `OOE_6502_BUILD` names or, without it, on one it makes at the commit
`tools/toolchain/ooe-6502.pin` names.

A book shows a file with a listing marker, then a fenced block:

````
<!-- listing: ../examples/writestr.s -->
```
...the file, exactly...
```
````

`<!-- listing: path:10-20 -->` shows lines 10-20 only. The check fails a listing that differs from its file, a
listed example without a `.out`, a marker that isn't one of these two, and a code block under an entry's
`#### Example` with no marker before it, so a book can't show code that isn't tested.

## Checking the books

```sh
make -C docs check      # the check
make -C docs check-tests # its own negative cases: when tools/check_docs.py changes (tools/check.sh runs them then)
make -C docs coverage   # what is written, and what isn't yet
make -C docs index      # regenerate index/*.json
make -C docs prune      # take what is written now off tools/unwritten.txt, then check
```

[tools/check_docs.py](tools/check_docs.py) (Python 3's standard library, run as `python3 -I -B`) checks:

- every function number in `oodos/include/oodos.inc` has an entry, with oodos.inc's name, and every entry's
  number is there;
- every command of the 2.x shell, built in or a program (a line of either of the two tables in
  `oodos2/shell/cmds.c`), has an `sh-` entry in the 2.x User's Guide's chapter 3, and every `sh-` entry is one of
  them; a line in either table it can't read fails it;
- every utility (`oodos/utils/NAME.s`), every built-in command (`BINAMES` in `oodos/sys/ccp.s`, by its long
  name) and every command planned with no source yet (`PLANNED` in check_docs.py: none left after phase 5c) has an
  entry, and every command's entry is one of them;
- a line among oodos.inc's functions or in `BINAMES` that the check can't read fails it, so nothing is passed
  over;
- entries follow their template's headings, in order, with a known status;
- every anchor the indexes name exists, no anchor is there twice, and every relative link in docs/ and AGENTS.md,
  and every one in hw/*.md and README.md into docs/, resolves, to its file and its anchor (reference-style links
  aren't read; a link to another repository is an absolute URL to its GitHub mirror, pinned to a tag, and isn't
  followed);
- listings are their files, listed examples are tested, and an entry's Example, headings under it too, is a
  listing; an example's name is 8 characters at most and isn't a utility's;
- the indexes are what the entries generate;
- appendices A and D list the function numbers OODOS hasn't as the unassigned ones, 0-152 less oodos.inc's
  functions and the reserved 79 and 84, and the reserved apart, and chapter 5's table of function numbers says the
  same (guard D1 of the interface audit before 1.0);
- the Programmer's Guide's chapter 8 says the current OOLIB interface version, on its line "**The current
  interface version is N**" and in its table's last row, as `oodos/sys/sys.inc`'s `OOLIB_IFACE` (guard D2);
- every OOUI call, each `ui_` name on `oodos/include/ooui.inc`'s `.global` lines, has an entry in the Programmer's
  Guide's chapter 9, anchored `ui-` and the name after `ui_`, and every `ui-` entry is one of them; a built
  call's Since is a `UI_IFACE` from 1 to ooui.inc's (guard D3);
- every name that `oodos.inc`, `oolib.inc` and `ooui.inc` define is in the Programmer's Guide in a code span,
  ooui.inc's in chapter 9, the books' prose and tables, not a listing's fenced block or an HTML comment (guard D4). The names are each
  include's equates (`=`, `:=`, `.set`), labels, `.define`s, macros (to `.endmacro` or `.endmac`; one left open
  fails), `.global` names and `.enum`s (a member as
  `NAME::MEMBER`, as `BIOS::SELDSK`), outside a macro's body; not its include guard, nor a name starting with `_`,
  which is the include's own; not ooui.inc's `ui_` calls, which are D3's. A file of `oodos/include` that one
  includes is read too, under the includer's rule (oodos.inc's `biosfn.inc`, oolib.inc's `vmem.inc`); an
  `.include` from anywhere else fails, and so does a line that isn't one of those, a comment, `.ifndef`, `.endif`
  or `.assert`;
- the Programmer's Guide's chapter 9 says the current OOUI interface version, on its line "**The current
  `UI_IFACE` is N**", as ooui.inc's `UI_IFACE` (guard D5).

What D3-D5 can't see (review A2 and A10 of roadmap phase 4's branch A, accepted by the owner 2026-11-30):

- D4 checks that a name is **named**, in a code span, not that it is **documented**: one mention in passing
  counts. A review of a chapter that takes names off the list checks that each has its row or sentence saying
  what it is. Chapter 9's placeholder named ten of ooui.inc's that way; the chapter that replaced it
  (roadmap phase 4's branch B) defines each in a table or a sentence.
- D5, like D2, finds its line anywhere in chapter 9, a fenced block too, and a line wrapped in the middle of
  its bold text isn't found (that fails, loudly).
- An OOUI call's anchor and heading take `ui_` and letters and digits (`ui-[a-z0-9]+`): a call with a second
  underscore (`ui_set_font`) needs check_docs.py's `ENTRY_ID` and `UI_HEAD` widened first, and fails until then.

It prints how many function numbers, utilities, built-ins, OOUI calls, include names, files, entries, links and
listings it examined, and fails if it found no function numbers, utilities, built-ins, OOUI calls, names in any of
the three includes, Markdown files, links, listings or entries: a check that examined nothing hasn't passed. It
reads nothing of backplane.inc: the registers' check is the Technical Reference's, in oo-1.

**What isn't written yet** is listed in [tools/unwritten.txt](tools/unwritten.txt), one anchor a line, and guard
D4's names after them, `name-` and the name a line (`name-UW_LEN`). A missing entry or name fails the check unless
it's listed there; a listed one that has been written, or that names nothing in the sources, fails it too; for a
command, the sources are the utilities, the built-ins and `PLANNED`; for a call or a name, the includes. So the list can
only shrink: G1 wrote every function and command phases 0-4 built, function 47 among them; phase 5a took off functions 59 and 60, and 5b and 5c GENCOM, GET, PUT and SUBMIT. Roadmap phase 4's guards put
OOUI's 23 calls and the 400 names the Programmer's Guide didn't name on it (2026-11-30), for its chapters to take
off. `make prune` (`check_docs.py --prune`) takes off every listed entry that is written now and every listed name
the Programmer's Guide names now, then checks, so a unit that writes many needn't edit the list by hand: run it,
look at what it took off, and commit the shorter list with the chapter. It never takes off a line that names
nothing, which still fails. Branches that each shrink the list run one after the other, or run it again after
taking in the other's merge. A function, utility, call, name or
built-in added to the sources fails the check until it gets an entry or a line on the list, which is the point: the
books can't fall behind the code without someone saying so. `make coverage` lists both sides.

[tools/test_check_docs.py](tools/test_check_docs.py) is the check's own test: it copies the tree, breaks the copy
one way at a time (a function with no entry, an entry for one that doesn't exist, a wrong heading, a
stale index, a broken link, a listing that isn't its file, and so on) and expects each to fail with its message.
`make check` runs the check and `make check-tests` its tests; `tools/check.sh` runs `make check` every time, and
the tests when the check changes, so the books can't drift from the code unnoticed.
