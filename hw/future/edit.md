# EDIT on the OO-2 #

FreeDOS Edit, the text editor FreeDOS ships, ported to OODOS 2.x on oodos's D-Flat ([dflat.md](dflat.md)) and shipped
as `EDIT.APP`, a bundle in the system card's `/System/Commands`. Typing `EDIT` at the shell starts it with an empty
window; `EDIT file.txt` opens the file.

## Licence ##

By the owner's decision (2026-12-09), EDIT is ported **under the GNU GPL, version 2**, as FreeDOS Edit is. It lives in
its own folder, [`oodos2/edit/`](../../oodos2/edit/), with the GPL's text (`COPYING`) and a `NOTICE` saying where it
came from. It is the only GPL code in oodos; the README's licence section says so.

The D-Flat library it links, `oodos2/dflat/`, stays MIT: it is Al Stevens's public-domain D-Flat 20 with oodos's own
port. **None of FreeDOS Edit's changes to D-Flat was copied into it.** Where Edit relied on them, the port either
does without or does the work in Edit's own folder (see below). `EDIT.APP` as a whole is distributed under the GPL v2.

## The source ##

https://github.com/FDOS/edit at `4ed5d50a4d2d516e857478ab437985d1e07b9eb3`. That is FreeDOS Edit 0.7d (Eric Auer's
series, 2005, imported in 2006; this commit, from 2021, fixes its DOS build). It was chosen over the later 0.9c fork
(boeckmann/edit, with DFlat+) because 0.7d's editor is closest to D-Flat 20's interfaces.

Taken as published, except for line endings: `copying` (as `COPYING`), `contrib.txt`, and from `source/`: `edit.c`,
`edit.txt` and `menus.c`. The first commit on the branch is those files untouched, so that `git diff` shows the port.
Not taken: the rest of `source/` (Edit's own copy of D-Flat), the DOS build files, and `edit.lsm`.

## The build ##

`oodos2/edit/Makefile` builds `dflat.lib` through `../dflat`'s Makefile, compiles `edit.c` and `menus.c` with oocc
(`-DOODOS2`, with the same warnings D-Flat's own files have), and links `COMMAND.816`. It then assembles the bundle
`EDIT.APP/`:

| File | What it is |
|---|---|
| `COMMAND.816` | the program |
| `EDIT.HLP` | its help |
| `COPYING.TXT` | the GPL v2 |
| `README.TXT` | the NOTICE |

`make -C oodos2 card` puts the bundle on the system card (`--command EDIT.APP=...`). The test build
(`test/oo2/CMakeLists.txt`'s D-Flat block) puts it on D-Flat's test card.

**Help** is built from `edit.txt` by `oodos2/dflat/mkhelp.py`, a host tool of ours (MIT). It does in one step what
D-Flat's `huffc` and `fixhelp` do together: a Huffman tree over the text, the compressed bits, then a table of each
help window's position and size. It was written from what those programs do, not compiled from them, because their
`int` and `long` sizes on a 64-bit host don't match the 65C816's, and the file has to be read by the 65C816.
`edit.txt` makes a 29 KB `EDIT.HLP` with 127 help windows.

**Settings.** D-Flat looks for `Edit.cfg` and `Edit.hlp` beside the program, using `Argv[0]`. A program on OODOS
can't learn its own path, so EDIT works out where its bundle is: `EDIT.APP` in the current folder if there is one,
otherwise `SYSTEM:/System/Commands/EDIT.APP`. Options, Save options writes `Edit.cfg` into the bundle. That has not
been tested.

## What the port changed ##

### In `edit.c` and `menus.c` (GPL) ###

Each change is under `#ifdef OODOS2` and marked "the OO-2's port".

- **The command line** comes from `proc_args()`, split into words, and `main` returns rather than calling `exit`.
- **Paths.** A file named on the command line, or opened from a dialog, is made into a whole path, starting from the
  current folder. Names are split on `/`. There are no wildcards: OODOS has none, so `EDIT *.txt` is one file's name.
- **Files.** Files are read and written in binary, because OODOS has no text mode. Carriage returns are dropped on
  reading, and each line, the last included, is written with CR LF. A failed write or close is reported as a failure.
  A file's size comes from `fs_info` rather than `stat`.
- **Left out:**
  - printing and the printer setup;
  - the DOS shell;
  - the Calendar and the ASCII table;
  - the Utilities menu;
  - the Upcase, Downcase and word-count commands, and raw tabs. These need FreeDOS's changes to D-Flat.
- **Edit's D-Flat additions it still uses**, done on Edit's side:
  - `ID_CLOSE` is defined in `edit.h`.
  - Read-only mode (`/R`) is a variable in `edit.c` rather than a field of D-Flat's `cfg`.
  - `strupr` is a small static function.
  - The library's own system menu is used.
  - D-Flat 20's `EDITOR` class already uses the name `EditorProc`, so Edit's procedure of that name is renamed by a
    `#define`.

### In D-Flat (MIT, ours, small and generic) ###

- **`config.c`**: `BuildFileName` splits on `/`. With no `Argv` set, it uses just the name, in the current folder.
- **`dflat.h`**: under `OODOS2`, D-Flat 20's own switches for several document windows are on:
  `INCLUDE_MULTI_WINDOWS`, `INCLUDE_MINIMIZE`, `INCLUDE_MAXIMIZE` and `INCLUDE_RESTORE`. They are D-Flat's code, not
  Edit's. The other switches of a full build stay off.
- **`normal.c`**: one declaration that was initialised from a function's returned `RECT` is split into a declaration
  and an assignment. oocc rejects the initialised form (`'{' expected`, `Constant expression expected`).
- **`port/oo2input.c`**, a fix to the port: keys still waiting in the queue now go to D-Flat before a change of the
  modifier keys is taken. D-Flat reads the modifiers with each key, so before this fix a letter typed just before
  Alt was pressed could be read as an Alt combination. EDIT's test found it.

## What works ##

These are checked by `test_oo2_dflat`, in two cases:

- `EDIT Docs/hello.txt` shows the file in a maximized window with its name as the title. The status bar shows the
  line and column.
- **Search, Find** moves the cursor to the word.
- **Search, Replace** asks D-Flat's question and then replaces the text.
- A line typed at the end, then **File, Save**: the file on the card, read back by `oofs`, holds exactly the replaced
  text with CR LF line endings.
- **File, New** opens a second window. The **Window** menu lists both windows.
- **Alt+X** with nothing unsaved ends EDIT. The console is shown again and every handle is closed.
- **Help, Help for help** opens a help window from `EDIT.HLP` in the bundle, and Escape closes it.
- Text typed in an untitled window, then **Alt+X**: EDIT asks whether to save; **No** ends it.

Built, but not covered by the test: the Open and Save As dialogs (`fileopen.c`, already tested with `DFEDIT`), the
Edit menu's clipboard, the mouse, Options and saving the settings.

One thing seen in testing: a key pressed in the half second after EDIT's first screen appears can be lost, because
EDIT is still maximizing its window. The test waits half a second before its first key.

## Memory and size ##

The figures are from `EDIT.map`, built by oocc at the pin:

| Segment | Size | Room left |
|---|---|---|
| `CODE`: EDIT (`edit.c`, 14.0 KB), D-Flat's file dialogs and the port | 33.0 KB | 31 KB |
| `CODE2` (D-Flat) | 55.9 KB | 8.1 KB |
| `CODE3` (D-Flat) | 58.3 KB | 5.7 KB |
| `CODE4` (D-Flat) | 55.1 KB | 8.9 KB |
| `LIBCODE` (the C library) | 30.7 KB | |
| Data segment (`RODATA`, `DATA`, `BSS`) | 40.4 KB | 23.6 KB of 64 KB |

- In the data segment, EDIT's menus take 5.7 KB and its own data about 3.2 KB.
- Turning on D-Flat's multi-window switches made `CODE2` to `CODE4` grow by about 12 KB in total, most of it in
  `CODE2`, compared with the figures in dflat.md.
- `COMMAND.816` is 297 KB on the card, since every bank is stored at its full size. The whole bundle is about 350 KB.

**EDIT's own code fits in `CODE`, with room to spare.** D-Flat's banks are what is tight. Adding more of D-Flat,
such as the picture box, logging or extended selections, would need either room in `CODE` or a fifth code bank in
oocc's oodos target.

## What doesn't fit, or is left for later ##

- **Wildcards** on the command line and in the Open dialog's file name: OODOS has none.
- **Printing** and the **DOS shell**: there is no printer device and no shell to drop into.
- **FreeDOS's changes to D-Flat**: the block commands, raw tabs, the Calendar and the ASCII table. Each could be
  added later, either from its meaning in our library, or under the GPL in Edit's folder.
- **The `/B` and `/R` options** are parsed but have not been tested.
