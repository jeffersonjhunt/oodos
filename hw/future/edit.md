# EDIT on the OO-2 #

FreeDOS Edit, the text editor FreeDOS ships, ported to OODOS 2.x on oodos's D-Flat ([dflat.md](dflat.md)) and shipped
as `EDIT.APP`, a bundle in the system card's `/System/Commands`. **From OODOS 2.5.1 it is Edit 1.0** (the owner,
2026-12-10: it is our fork): `VERSION` is "1.0", its title bar "Edit 1.0" (or "Edit 1.0 (viewer mode)"), its usage's
first line "Edit 1.0 for OODOS, from FreeDOS Edit 0.7d.", and its About box, "About Edit", says it is Edit 1.0 for
OODOS, forked from FreeDOS Edit 0.7d by Shaun Raven, Joe Cosentino, Eric Auer, Jeremy Davis and Patric Rufflar
(contrib.txt's names), built on D-Flat by Al Stevens, under the GNU GPL v2. Its help's first page is titled "Edit
1.0". `contrib.txt`, `COPYING` and the GPL notices in the source are as they were, with their copyright lines. Typing `EDIT` at the shell starts it with an empty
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
otherwise `SYSTEM:/System/Commands/EDIT.APP`. Options, Save options writes `Edit.cfg` into the bundle, and the next
run of EDIT reads it (tested: see below).

## What the port changed ##

### In `edit.c` and `menus.c` (GPL) ###

Each change is under `#ifdef OODOS2` and marked "the OO-2's port".

- **Busy** (2.5.1): opening a file, EDIT calls D-Flat's `WatchIconMessage("Loading...")` where it called `WatchIcon()`,
  so the status bar says what it is doing.
- **Loading** (2.5.1): `LoadFile` read a line at a time with `fgets` (about 2 ms a line on the OO-2), grew its
  buffer by a `DFrealloc` for every line (so the copying grew with the square of the file's size), cleared 1 KB a
  line, let messages flow on every line, and moved 1 KB for every tab it expanded. Under `OODOS2` it reads the file
  whole at once and takes its lines from memory, doubles the buffer when it needs more, clears nothing it doesn't
  read, lets messages flow every 16 lines, moves only the rest of the line for a tab, and looks at each character only
  in a line with a tab to expand. `COPYING.TXT` (18 KB, 339 lines), from Yes to the text shown, in the machine's
  time: 2.9 s in 2.5, 1.3 s in 2.5.1 (from the command to the text, less the question's wait: 4.6 s and 3.2 s).
  D-Flat's own `SETTEXT` of the text is about 0.4 s of what is left.
- **The command line** comes from `proc_args()`, split into words, and `main` returns rather than calling `exit`.
- **Paths.** A file named on the command line, or opened from a dialog, is made into a whole path, starting from the
  current folder. Names are split on `/`. There are no wildcards: OODOS has none, so `EDIT *.txt` is one file's name.
- **Files.** Files are read and written in binary, because OODOS has no text mode. Carriage returns are dropped on
  reading, and each line, the last included, is written with CR LF. A failed write or close is reported as a failure.
  From 2.7 the file is written by OODOS's calls in one `FS_WRITE` (a few past 32 KB), its lines gathered with their
  CR LF by D-Flat's `dfp_crlf`: through stdio, whose stream is line-buffered, each line was a write of its own, some
  0.12 s each, so 200 lines took 25.8 s to save; now 0.43 s, most of it OOFS's open and write.
  A file's size comes from `fs_info` rather than `stat`.
- **Left out:**
  - printing and the printer setup;
  - the DOS shell;
  - the Calendar and the ASCII table;
  - the Utilities menu;
  - the Upcase, Downcase and word-count commands, and raw tabs. These need FreeDOS's changes to D-Flat.
- **Edit's D-Flat additions it still uses**, done on Edit's side:
  - `ID_CLOSE` is defined in `edit.h`.
  - Read-only mode (`-R`) is a variable in `edit.c` rather than a field of D-Flat's `cfg`.
  - `strupr` is a small static function.
  - The library's own system menu is used.
  - D-Flat 20's `EDITOR` class already uses the name `EditorProc`, so Edit's procedure of that name is renamed by a
    `#define`.
- **Undo and redo** (2.7, [undo.md](undo.md)): the Edit menu has Redo (Ctrl+Y) after Undo (Ctrl+Z), and
  `PrepEditMenu` enables each when D-Flat's `CanUndo` or `CanRedo` says there is something to undo or redo. The help
  describes both, and its key lists are corrected (Ctrl+Z and Ctrl+C, not Ctrl+U and Ctrl+K; no Ctrl+P, which this
  D-Flat doesn't have).
- **Arranging windows** (2.8, [dflat-compare.md](dflat-compare.md), milestone A): the Window menu has D-Flat's Tile
  side by side (Shift+F4), Tile stacked and Cascade above Close all, and the help a page for each, and Shift+F4 in its
  keys. Cascade's letter is A, since C is Close all's. Nothing else: the commands are D-Flat's (`arrange.c`).
- **Comparing two windows** (2.8, [dflat-compare.md](dflat-compare.md), milestone B): the Window menu has D-Flat's
  Compare..., Next difference (Alt+Down), Previous difference (Alt+Up) and End compare between Cascade and Close all,
  the help a page for each and for the Compare dialog and its controls, and the two keys in its keys list. Nothing
  else: the commands are D-Flat's (`compare.c`), and the count reaches EDIT's status line through D-Flat's
  `ADDSTATUS`.
- **Merging** (2.8, [dflat-compare.md](dflat-compare.md), milestone C): Copy to the right (Alt+Shift+Right) and Copy
  to the left (Alt+Shift+Left) between Previous difference and End compare, a help page for each, and the two keys in
  its keys list. Nothing else: the copying is D-Flat's (`compare.c`).
- **A fix** (2.8, found by Compare's work, [dflat-compare.md](dflat-compare.md)): EDIT opens every file it accepts,
  up to 64,000 bytes, whole. Through 2.7 it read the file 4 KB at a time, asking each time for room for 4 KB more,
  which the load's 65,520-byte ceiling refused once 61,440 bytes were in: a file of 61,441 to 64,000 bytes was cut
  to 61,440 bytes, saying nothing, and saved so. Now it reads up to 64,000 bytes and one more, and a file it can't
  hold whole is refused with a message, never opened in part: one over 64,000 bytes (grown since its size was
  checked), one it can't read to the end, and one whose tabs, expanded, make more than the window holds (65,000
  bytes, D-Flat's `MAXTEXTLEN`), which before was cut short or opened empty. A refused file's window is closed, so
  nothing can be saved over it. The limits agree: 64,000 bytes a file (`EDIT_MAX`, the size check's and the load's),
  within the load's 65,520 and the window's 65,000, which leaves room for typing and for tabs.
- **A fix** (found by the clipboard test): after a save, the status line's `*` (text changed) is taken off at once.
  Edit redrew the status line only when the cursor next moved, so a save by Ctrl+S, which closes no menu, left the
  `*` showing until then. A save from the File menu hid this, because closing the menu redraws it.

### In D-Flat (MIT, ours, small and generic) ###

- **`config.c`**: `BuildFileName` splits on `/`. With no `Argv` set, it uses just the name, in the current folder.
- **`dflat.h`**: under `OODOS2`, D-Flat 20's own switches for several document windows are on:
  `INCLUDE_MULTI_WINDOWS`, `INCLUDE_MINIMIZE`, `INCLUDE_MAXIMIZE` and `INCLUDE_RESTORE`. They are D-Flat's code, not
  Edit's. The other switches of a full build stay off.
- **`normal.c`**: one declaration that was initialised from a function's returned `RECT` is split into a declaration
  and an assignment. oocc rejects the initialised form (`'{' expected`, `Constant expression expected`).
- **`menubar.c` and `msgbox.c`**, a fix (2.8, found by the fix above): a key's code is lowered by `tolower` only if it
  is a character. D-Flat lowered every key, and `tolower` of a key's code (`ALT_H` is `0x10A3`) read past the C
  library's table, whatever lay there: once EDIT's code moved, Alt+H with no document open opened the Edit menu.
- **`port/oo2input.c`**, a fix to the port: keys still waiting in the queue now go to D-Flat before a change of the
  modifier keys is taken. D-Flat reads the modifiers with each key, so before this fix a letter typed just before
  Alt was pressed could be read as an Alt combination. EDIT's test found it.

## What works ##

These are checked by `test_oo2_dflat`, in eight cases:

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
- **File, Open** with the volume `WORK:` mounted: into `Docs`, then `Notes` from the folder list, then `WORK:` from the
  volume list; a file there opened by its name, in a second window. A line typed, then **File, Save as** in the same
  dialog, under a new name: the new file on `WORK:` (read back from the card's `WORK.OOF` by `oofs`) holds the text with
  CR LF, the old file is as it was, and the **Window** menu lists both windows.
- **The clipboard**: Shift+End selects a line; **Edit, Copy**, then **Edit, Paste** at the end; the line selected again
  and **Edit, Cut**; **Ctrl+V** pastes it once more. **Ctrl+S** saves, and the saved file holds exactly the result.
- **The mouse**: given as one point on the screen, as the Mac app and the web page give it (2.5.1), the pointer is
  there and a click on File opens its menu; a click on a menu bar's title opens its menu, a click on an item runs it (Search, Find); a click in
  the text moves the cursor there (the status line's line and column); the button held and dragged selects text, which
  Del then deletes.
- **Options, Insert** turns overtype on (`OVER` on the status line); **Options, Save options** writes `Edit.cfg` into
  `SYSTEM:/System/Commands/EDIT.APP`; EDIT run again starts in overtype.
- **`-R`** opens the file read-only: the title says "(viewer mode)", the status line's flag is `R`, and typing changes
  nothing. **`-b`** (a switch is taken in either case) gives D-Flat's monochrome colours (the title bar's attribute
  changes from black on cyan to black on light grey).
- **Busy** (2.5.1): `EDIT Docs/tabs.txt`, a file of 640 lines with tabs: D-Flat's question about the tabs is drawn and
  stays as drawn for over two seconds (no cell changes; its No button keeps its colour), with the arrow for a pointer
  and "Loading..." in the status bar; after Yes, while the file loads, the pointer is the hourglass and the status
  bar still says "Loading..."; then the text, the arrow, and the status bar's line and column
  ([dflat.md, "Busy"](dflat.md#the-port-layer)).
- **The cursor** (2.5.1): moved to a character, it is seen in the frame over the cell (the rows its shape covers
  differ from the cell's background) in one frame, and the character under it in another, half a blink apart.
- **Names and paths** (2.5): `EDIT hello.txt` in `SYSTEM:/Docs` opens that folder's file; `EDIT /Docs/hello.txt`, a path
  from the volume's root, opens it from anywhere; and `EDIT /R` is a file `R` in the root, not a switch: EDIT makes it,
  and File, Save writes it there.

**The switches start with `-`** (the owner, 2026-12-10: on OODOS `-` starts a switch and `/` always starts a path;
[freeze-2.0.md](freeze-2.0.md#deprecations)). FreeDOS Edit's own `/` switches are its DOS build's; under `OODOS2`
`classify_args` takes a word starting with `-` as a switch and every other word as a file, and the usage text says
`-`. Until 2.5's second release candidate the port kept the `/`, so a path from the root was taken for a switch by
its first letter: `EDIT /file.txt` said `Invalid parameter` and ended, and `EDIT /REL.TXT` opened an empty viewer.
The options, on OODOS:

| Option | What it does |
|---|---|
| `-R` | read-only viewer: no typing, no Save, no New (tested) |
| `-B` | D-Flat's monochrome colour scheme, for a monochrome screen (tested) |
| `-I` | D-Flat's reverse colour scheme (not tested; it works as `-B` does) |
| `-H` | nothing: on DOS it asks for 43 or 50 rows on EGA or VGA; the OO-2's console is 30 rows and stays so |
| `-?` | the usage text on the console, then EDIT ends |

Not covered by a test: Options, Display (whose dialog is laid out for DOS's adapters), word wrap and tab sizes, and
Help's other pages.

The first slice's test waited half a second before its first key, because a key typed straight after EDIT's screen came
up seemed to be lost. That was the port's modifier bug (see "In D-Flat" above), fixed in the same slice; the wait is
gone, and the tests wait only for what is on the screen.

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
- Undo (2.7) put its log in a fifth code bank, `CODE5` (about 11.8 KB), and added about 1 KB to `CODE3`.
- Arranging windows (2.8) added 6,722 bytes to `CODE5` (18,906 in use, 46,630 free), 443 to `CODE2` (59,727 in
  use, 5,809 free), 57 to `CODE3` (61,719, 3,817 free) and 97 to the data segment (42,551, 22,985 free);
  `COMMAND.816` grew by 7,963 bytes and `EDIT.HLP` by 1,220 ([dflat.md](dflat.md#arranging-windows-oodos-28)).
- `COMMAND.816` is 297 KB on the card, since every bank is stored at its full size. The whole bundle is about 350 KB.

**EDIT's own code fits in `CODE`, with room to spare.** D-Flat's banks are what is tight. Adding more of D-Flat,
such as the picture box, logging or extended selections, would need either room in `CODE` or a fifth code bank in
oocc's oodos target.

## What doesn't fit, or is left for later ##

- **Wildcards** on the command line and in the Open dialog's file name: OODOS has none.
- **Printing** and the **DOS shell**: there is no printer device and no shell to drop into.
- **FreeDOS's changes to D-Flat**: the block commands, raw tabs, the Calendar and the ASCII table. Each could be
  added later, either from its meaning in our library, or under the GPL in Edit's folder.
- **`-H`** has no meaning on the OO-2 (see the options above).

## The block commands, assessed ##

FreeDOS Edit 0.7d added three commands on a marked block: **Upcase block**, **Downcase block** and **Stats of block**
(lines, words and bytes in a message box). They were left out because FreeDOS put them in its own copy of D-Flat: the
commands' IDs in `commands.h`, the three functions in `clipbord.c` (about 60 lines of C), and their cases in
`editbox.c`'s command handling, with read-only mode refusing the first two.

They need nothing from D-Flat that ours lacks: a marked block's first and last line and column are fields of every
window (`BlkBegLine`, `BlkBegCol`, `BlkEndLine`, `BlkEndCol`), and the text is the window's to change. So they could
be done in either of two places:

- **In EDIT's own folder (GPL)**, which is the simpler choice. Their IDs would go in `edit.h` (as `ID_CLOSE` does),
  their work in `EditorProc`'s command cases (EDIT's own edit-box procedure, which already handles Search and
  Replace), and their menu items and `PrepEditMenu` lines back in. They would go in `CODE`, which has about 31 KB
  free. A rough size, by comparison with code of the same shape in `edit.c`: 1 to 1.5 KB of code and some 100 bytes
  of strings. That is no pressure on any bank.
- **In our D-Flat (MIT)**, written from the meaning, as general edit-box commands any program could use. That code
  would go in a D-Flat bank (`CODE2` has about 8 KB free, `CODE3` 5.7 KB, `CODE4` 8.9 KB), where room is tighter, and
  it would make the library differ from D-Flat 20's API.

The recommendation is the first. The commands are an editor's features, not a window library's. If the owner wants
them, they are a small slice with one test (mark a block, upcase it, check the saved bytes; Stats' message box).
