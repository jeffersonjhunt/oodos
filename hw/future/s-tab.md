# Tab completion in the shell (the shell 4; OODOS 2.2) #

Built 2026-12-06 on branch `feat/tab-complete`, as **build 20** of the 2.1 series (prepared for release as OODOS 2.2, build 21: [release-2.2.md](release-2.2.md)); the owner's decision that day:
Tab ships as **OODOS 2.2** on its own, and the scheduler becomes 2.3. The release itself (the version text, the tag,
the card to S3) is a separate step on the owner's word; [what it would be](#the-22-release-proposed) is at the end.
The choices the brief didn't settle are marked **PROPOSED**, each with a recommendation.

## What was built ##

| Where | What |
|---|---|
| `oodos2/shell/tab.c` (new, the far code segment with `cmds.c`) | `sh_tab`: the line's last word found, the matches gathered, the line rewritten and echoed, or listed, or BEL |
| `oodos2/shell/shell.c` | `read_line`: Tab calls `sh_tab`, telling it whether the key before was Tab; after a list, the prompt and the line again (as ^T does) |
| `oodos2/shell/cmds.c` | `builtin_name(i)`: the built-ins' table, read by name |
| `oodos2/shell/shell.h` | `SH_VERSION` 4; the two prototypes |
| `oodos2/kernel/kernel.inc` | `OS_BUILD` 20 (the card's build; the kernel's code is unchanged) |
| `oodos2/Makefile`, `test/oo2/CMakeLists.txt` | `tab.c` linked after `cmds.c` (`-far`) |
| `docs/oodos2-users-guide/01-starting.md` | "Typing a line": Tab's row, and a section with an example; `03-commands.md`: `VER`'s example |
| `test/oo2/test_oo2_shell.cpp`, `test_oo2_cpm.cpp` | six tests, and a line on a CP/M volume; the version lines (build 20, the shell 4) |

**How it behaves.** Tab works on the word the line ends with: the editor has no cursor movement (S8's P16), so it is
always the last word. The word runs back to a space, or to an unclosed `"`.

- **The first word** is a command: the built-ins (`cmds.c`'s table), the volumes' names, and the programs the search
  would run from the current folder and `SYSTEM:/System/Commands`, by the search's own test (a bundle; a file named
  `.816` or of type `X816`). A program is offered without its `.816` or `.APP`, as the search finds it, unless what
  is typed already reaches into the ending (`ASM.` and Tab gives `ASM.816`). A first word with a `:` or `/` is a path
  to a program: that folder's programs, and its folders with `/`, to go on into.
- **A later word** is a path: when no folder is typed, the volumes' names and the current folder's entries; else the
  entries of the folder named so far (the word up to its last `/` or `:`), opened by `FS_OPEN` and read by
  `FS_READDIR`. `APPS:` lists `APPS:`'s current folder, as the path rules say.
- **One match:** the whole name, then `/` for a folder, a space for a file or a command, nothing for a volume (its
  `:` is part of what goes in).
- **Several:** what they all share; a second Tab in a row lists them under the line in columns (each column the
  longest name and two spaces, as many as fit in 80), then the prompt and the line again.
- **None, or nothing to add:** BEL, the line unchanged.
- **Case:** matched ignoring ASCII case; the name filled in as stored, the typed part of it rewritten (the folder
  part stays as typed): `ECHO /system/st` becomes `ECHO /system/Startup `. The echo takes back only from the first
  character that changed.
- **CP/M volumes** (S9): the same calls; their names are the directory's, in capitals, with no folders, so
  `TYPE A:/hel` gives `TYPE A:/HELLO.TXT ` (a test).
- **Quoting:** the parser has it, for a built-in's words (`word()`: a word that starts with `"` runs to the next
  `"`; the shell's own `command()` splits the command's name at the first space, unquoted). So a name with a space is
  completed in quotes from the word's start, `TYPE "My Notes/`, the quote closed after a file, `"My Notes/a.txt" `,
  and left open after a folder; a word already opened with `"` goes on inside it. A name with a space isn't offered
  as a command's name, which can't be quoted.

**A session** (COM1; `^I` is Tab, `<BEL>` the bell):

```
SYSTEM:/> DI^I                     ->  SYSTEM:/> DIR
SYSTEM:/> TYPE SYSTEM:/Sys^I       ->  SYSTEM:/> TYPE SYSTEM:/System/
          St^I                     ->  SYSTEM:/> TYPE SYSTEM:/System/Startup
SYSTEM:/> ECHO Work/Notes^I        ->  SYSTEM:/> ECHO Work/Notes-
          ^I                       ->  Notes-one.txt  Notes-two.txt
                                       SYSTEM:/> ECHO Work/Notes-
SYSTEM:/> TYPE /System/Zz^I        ->  <BEL>, nothing changed
SYSTEM:/> ap^I                     ->  SYSTEM:/> APPS:
SYSTEM:/> TYPE My^I                ->  SYSTEM:/> TYPE "My Notes/
```

**The limits kept.** The line stays within `SH_LINE` (255): a completion that would pass it is BEL, nothing added.
The matches go in a static 2 KB pool, each name once (the current folder may be `Commands` itself); past its room
they are still counted and shared from, and the list ends "(and more)". Nothing new on the 4 KB stack beyond a few
locals; nothing from bank 0's pool. **Its size** (vbcc `-O0`, against `origin/main`'s shell): the far code segment
8,361 to 11,228 bytes (+2,867: `tab.c` and `builtin_name`), the near code 10,465 to 10,576 (+111: `read_line`),
the constants +66, the BSS 13,130 to 16,717 (+3,587: the pool, the new line, the folder's path, an `fs_info` and an
`fs_volinfo`); `SHELL.816` 28,244 to 32,280 bytes. The far segment is a bank of its own, so it has room to spare.

## The PROPOSED choices ##

**Decided (the owner, 2026-12-06): P1-P8 as recommended,** the 2 KB static pool of matches kept as built, and the branch merged. The 2.2 release below waits for its own word.

1. **P1. Volumes in the first word.** The brief named the built-ins and the programs; a volume's name alone is a
   command too (`CD` to it), so it is offered there as well. *Recommendation:* keep.
2. **P2. A completed volume gets nothing after its `:`.** `APPS:` then Tab lists `APPS:`'s current folder, and
   `APPS:B` is a path the rules read. Adding `/` would make `APPS:/` (always the root), and as a first word `APPS:/`
   isn't a `CD` (the shell takes a volume's name alone only with nothing after the colon). *Recommendation:* keep.
3. **P3. A first word with `:` or `/` offers folders as well as programs,** so a path can be walked down to the
   program; a bare first word offers no plain folders (the search passes over them). *Recommendation:* keep.
4. **P4. The list is in the directory's order,** not sorted (the built-ins come in their table's order, which is
   alphabetical); OOFS's folders read in their own order. Sorting would cost a pass over the pool. *Recommendation:*
   keep unless a long `/System/Commands` makes it hard to read.
5. **P5. The list's width is 80,** the screen's (the kernel's console is 80 x 30); a terminal on COM1 gets the same.
   The shell has no call that says a console's width. *Recommendation:* keep.
6. **P6. No "show all n?" question** before a long list: the pool's 2 KB bounds it to a screenful or two, ended by
   "(and more)". *Recommendation:* keep.
7. **P7. Hidden entries are offered,** as `DIR` lists them. *Recommendation:* keep, with `DIR`.
8. **P8. A Tab that a line used to carry is now a key.** Before the shell 4, Tab (`$09`) was dropped like any
   control character, so a line pasted on COM1 with tabs in it lost them; now each one completes. Startup is read
   from its file, not through the editor, and is unchanged. *Recommendation:* keep; noted in the release record.

## Gaps ##

- **Quoting** is the parser's own and no more: no escapes, and a quote only at a word's start, so a name with a
  `"` in it (OOFS allows one) can't be completed or typed. A command's name can't have a space.
- **No in-line editing** (S8's P16, deferred in [freeze-2.0.md](freeze-2.0.md)): Tab completes the last word only.
- **A line longer than the screen's row** is taken back by Backspace characters, which don't climb to the row above
  on the screen; ^U has the same limit.

## The tests ##

In `test_oo2_shell.cpp` (the `syscard.img`: SYSTEM:, and APPS: from Startup), on the emulated OO-2; each types on
COM1 or the USB keyboard and reads COM1 or the screen:

| Test | What it guards |
|---|---|
| `tab_completes_a_built_in_and_a_program_on_the_search_path` | Tab on the USB keyboard reaches the editor; `DI` is `DIR` alone of the three `D` built-ins (a prefix that matched too much, or too little, fails); a unique command gets its space; `AS` finds `ASM.816` in `Commands` and offers it without `.816`, so the line runs |
| `tab_completes_a_folder_with_a_slash_then_a_file_in_it_and_quotes_a_name_with_a_space` | a folder ends with `/` and the next Tab lists *that* folder (the word's folder part), a file ends with a space; a name with a space is quoted so `TYPE` reads it back (a completion the parser splits would fail) |
| `tab_fills_what_several_names_share_and_a_second_tab_lists_them` | the shared part filled with no BEL; only the second Tab in a row lists, and only the matches; the prompt and the line come back as they were and typing goes on; a folder listed with its `/`; the User's Guide's example, its list in columns (`SHELL.816  Startup`) |
| `tab_with_no_match_rings_the_bell_and_leaves_the_line` | BEL, and the line unchanged (a stray character or a dropped one shows in what `ECHO` says); the first word too |
| `tab_matches_in_any_case_and_fills_in_the_name_as_stored` | a lower-case word matches, and the line holds the stored case (the echo's Backspaces and the buffer agree, as `ECHO` shows) |
| `tab_completes_a_volumes_name` | `FS_VOLINFO`'s names offered, with their `:` and nothing after, as a command (it `CD`s) and as a later word; `APPS:BA` goes into `APPS:`'s folder |

And a line in `test_oo2_cpm.cpp`'s shell test: `TYPE A:/hel` and Tab on a CP/M volume gives `HELLO.TXT `, and the file
is typed. The version lines (`VER`'s "the shell 4", the banner's build 20) are the existing tests'.

## The gate ##

`tools/check.sh` in full (2026-12-06, under the gate lock), `OOE_6502_BUILD` an ooe-6502 build of its main
(`49b9e8d`, the test API 0.12.0, the pin) booting kit `oo2/0.11`: every step ok, test/oo2's 16 suites passed
(`oo2_shell` 21 cases). `make -C oodos2 card` builds the card with the new shell.

## The 2.2 release (PROPOSED) ##

**Prepared 2026-12-06** on branch `release/2.2` (the owner: "prepare 2.2"), as below: [release-2.2.md](release-2.2.md).

Under [freeze-2.0.md's growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): a key in the line editor is an addition
to the shell, which raises the shell's version (3 to 4, done here) and, at its release, OODOS's minor. Nothing
existing changes meaning: no function, block, error code or `.816` rule is touched; every key the editor had keeps
its meaning; Startup is read as before. The kernel's code is unchanged (only its build number); `SHELL.816` and the
books are what is new.

The release change, a commit on a branch `release/2.2` after this one merges, on the owner's word, as
[release-2.1.md](release-2.1.md) did:

1. **The version:** `kernel.inc`'s `OS_TITLE` "OODOS 2.2", `OS_MINOR` 2, `OS_BUILD` **21** (2.0 and 2.1 each took a
   build of their own for the release), `OSVF_DEV` clear. The banner's first line "OODOS 2.2 build 21",
   `OS_VERSION`'s A `$0202`, `VER` "OODOS 2.2 build 21; ROM BIOS 0.11; the shell 4" with the interfaces line as now
   (no group's version moves). The tests that read them follow (`kernel_rig.h`'s `TITLE`, `test_oo2_call`'s line,
   `test_oo2_shell`'s `VER`), and the User's Guide's `VER` example.
2. **The books:** the line editor's Tab says "since OODOS 2.2"; nothing in the Programmer's Guide changes.
3. **The record:** `hw/future/release-2.2.md`: what 2.2 adds (Tab, the shell 4), what it fixes (nothing), the
   freeze's check (above), that 2.1's cards and programs are unaffected and nobody has to move, the card's sha256.
   AGENTS.md names 2.2 the current release.
4. **The gate:** `tools/check.sh` in full with `OOE_6502_BUILD` (the test API 0.12.0 or later, kit `oo2/0.11`), under
   the gate lock.
5. **The card**, after the merge to main: `make -C oodos2 card`, published at
   `https://assets.oneoffendeavors.com/oo-2/oodos/2.2/oodos2-2.2.img.gz` with `oodos2-2.2.sha256` beside it; the tag
   `oodos-2.2` on the merge. oocc's suites pin 2.1's card by its sha256 ([oocc-programs.md](oocc-programs.md), its
   answer 3) and move to 2.2's by a change of their own; ooe-6502's Mac app and the site's OO-2 page likewise.
