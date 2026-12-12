# The help system #

A design for OODOS 2.x's help: one format for every help file, the system's and the programs', and a `HELP` that
works like a manual reader. The owner asked for it on 2026-12-12: today `HELP` runs off the screen, the console
has no scrollback, and the list only grows; `HELP` alone should open an index you move around in; `HELP DIR` should
go straight to DIR's page when only one page matches; the help in EDIT and Basic should be the format for all help,
so the same data serves twice; apps keep their help in their bundles, and the shell's lives in a help area on the
system volume. **Decided** (the owner, 2026-12-12): every recommendation below is taken; see
[the owner's answers](#the-owners-answers-2026-12-12). Each section gives its recommendation first; the questions are at the end
([section 9](#9-questions-for-the-owner)). Milestone 1 is built: [as built](#milestone-1-as-built-feathelp-text).

**This note replaces the HELP part of [shell-programs.md](shell-programs.md#help)** (its section 4's "HELP" and
question 9's answer: a plain-text `NAME.HELP` beside each command, `HELP` listing their first lines). That part
belongs to shell-programs' milestone 3, which isn't built. If the owner takes this note, milestone 3 goes ahead
without HELP (TREE, DATE, TIME and the rest as planned), and HELP is built by this note's milestones instead. One
rule of shell-programs stays as it was: the system's help is made from the User's Guide when the card is built, so
the book and the help never differ.

Written 2026-12-12 against oodos `main` at `c6a2ea5` (the shell 9, D-Flat in `oodos2/dflat`, EDIT in
`oodos2/edit`), oobasic `main` at `cba9da4` (the card's `OOBASIC_PIN`; the IDE's help in `ide/help.txt` and
`ide/help.py`), oocc at the test pin `6a497e2` and ooe-6502 at `7fe583e4e` (the gate's build, the kit `oo2/0.11`).
The figures marked as measured were measured on builds in a scratch place and on the emulator, nothing committed
([how](#how-the-figures-were-measured)); an estimate says so. Memory is given as **in use** (the whole pages the
loader gives a running program).

**The short version.**

- **One format: D-Flat's.** Its text form (`NAME.TXT`) and its compressed file (`NAME.HLP`, made on the host by
  `oodos2/dflat/mkhelp.py`) are the standard for every help file. It already has pages, titles, links, Back, Prev
  and Next. It lacks what a manual reader needs: a word list so `HELP DIR` finds a page, the pages' titles without
  decompressing them, and a book's name. **mkhelp.py adds them in a block that today's readers never look at,** so
  EDIT's and Basic's files and their help windows keep working as they are.
- **Where help lives:** a bundle's in the bundle (`EDIT.APP/EDIT.HLP`, as now); the system's in
  **`SYSTEM:/System/Help`**, one file a book, not one a command: **`OODOS.HLP`**, made from the User's Guide's
  chapters 1-4 (a prototype: 28,410 bytes, 43 pages, measured). A program that isn't a bundle puts its `NAME.HLP`
  there too. HELP finds books where the shell finds programs, and in the help area, each time it runs: no index
  file to go stale.
- **HELP is a program,** `HELP.816`, full screen: an index of every book found, pages with links, Back, scrolling
  and a find line. `HELP DIR` opens DIR's page straight away when one page matches, a short pick list when several
  do (`HELP DELETE`: the shell's command and Basic's statement), and a plain message when none does. EDIT's and
  Basic's pages open in it like any other book.
- **HELP's viewer is its own, small, not D-Flat.** A D-Flat program is about 300 KB and takes about 0.9 s to show
  its first screen; even `EDIT -? > FILE`, which never starts D-Flat, takes 0.82 s against DIR's 0.29 s (all
  measured). A viewer of our own on D-Flat's port layer, the same keys and colours as D-Flat's help box, is about
  35-50 KB and about 0.5 s to its first page (estimates).
- **Without the full screen** (output to a file, a background job, no video card, or `-T`) HELP writes the page as
  plain text. On the console, in that case, it stops after each screenful as `DIR -P` does. It needs nothing the
  shell 9's console lacks.
- **Made from the book:** a host tool turns chapters 1-4 into `OODOS.TXT`; mkhelp.py compresses it. The docs check
  already holds every command to an entry; the tool makes a page of every entry or fails.
- **EDIT and Basic:** F1 works as now. Their help box gets faster: a quarter of a page's opening time is the box
  adding the page a line at a time (measured), which a small fix in `helpbox.c` removes. Each Help menu gains
  "All help...", which runs HELP.
- **Three milestones,** each ending with a candidate the owner tries in the Mac app: (1) the format's additions,
  `OODOS.HLP` and HELP in text; (2) the full-screen viewer; (3) EDIT and Basic.

## Today ##

- **The shell's HELP** (`oodos2/shell/cmds.c`, `help()`) prints each command a line, from two tables (the 20
  built-ins and the 6 commands that are programs), then three lines about programs, `&` and redirection. Some lines
  are wider than 80 columns, so it takes **about 32 rows** of the 30-row screen (counted from the tables' strings),
  and the top lines scroll off before they can be read. The console keeps no scrollback (shell-programs leaves it
  for later), so they are gone. The list grows with every command.
- **EDIT** (`oodos2/edit`) carries `EDIT.HLP` in its bundle, made by `mkhelp.py` from `edit.txt`: **31,174 bytes, 132
  pages** (measured). F1 and the Help menu open it in D-Flat's help box. Its pages are named after menu commands
  and dialogs (`ID_SAVE`, `FileOpen`), since F1 on a menu item looks the item up by its command's name.
- **Basic** (oobasic's `ide/`) carries `BASIC.HLP`: **111,511 bytes, 309 pages** (172 keyword pages, 52 error pages,
  8 index parts; measured). Its source, `help.txt`, adds two things to D-Flat's text that oobasic's `help.py`
  expands before mkhelp.py runs: `{WORD}` and `{text|NAME}` links, and a generated index in parts. help.py also
  checks the pages against OOBASIC's own word and error tables and the IDE's menus.
- **Neither help can be read outside its program,** and the system's commands have no help but the list above
  (and the User's Guide, off the machine).
- **D-Flat's help box** (`oodos2/dflat/helpbox.c`, the decoder `decomp.c`) holds one help file at a time: its page
  table, its Huffman tree and its name are static. A page is shown in a dialog box at most 20 rows of text high
  (`SCREENHEIGHT - 10`), with Back, Prev, Next and Close buttons; Tab picks a link and Enter follows it.

## 1. One format ##

**Recommended: D-Flat's help format, as mkhelp.py reads and writes it, is the format for all help on OODOS. Its
additions go into the text as new header lines and into the file as a block after its page table, where today's
help box never reads. A file made the new way opens in EDIT's and Basic's help box; a file made the old way opens
in HELP.**

### What it can express ###

Read from `mkhelp.py`, `helpbox.c` and `decomp.c`:

| In the text | In the file | Meaning |
|---|---|---|
| `<name>` | the page table: the name, where its text starts (byte and bit), its height and width | a page. Names are matched without case, and `?` in a name is a wild card (`FindHelp`); EDIT has `ID_TAB?` |
| the line after the header lines | the first line at the page's place | the page's title, shown on the box's frame |
| `[<<]<name>`, `[>>]<name>` | the previous and next page's numbers | Prev and Next |
| `[*]text` | the page's comment | a line D-Flat can show for a menu item (`HelpComment`); neither EDIT nor Basic uses it |
| `[..text]<name>` in the text | (in the compressed text) | a link: `text` highlighted; Enter goes to `name` |
| `[**text]<name>` | (in the compressed text) | a definition: `name`'s text shown in a small box until a key (EDIT has 11) |
| `;` at a line's start | an empty line | a comment |
| `<end>` | | the end |

The file: a Huffman tree, the text compressed (each line's place recorded), the page table, and the table's offset
in the last 4 bytes. EDIT's text compresses to 63% (43,123 bytes to 27,121), Basic's to 65% (159,559 to 103,407).

**The limits the help box sets** (helpbox.c): 50 links a page (`MAXHELPKEYWORDS`), Back 100 deep, a line of 159
characters with its links' markup (`hline[160]`), a name of 29 characters (`FixedHelp[30]`), 20 rows shown before
the box scrolls. Basic's help.py checks these for its own file, and keeps a line to 70 characters shown so the box
fits the screen; mkhelp.py checks none of them.

### What is missing for a manual reader ###

- **Words that find a page.** `HELP DIR` needs to know which page is DIR's. A page's name is chosen for its program
  (EDIT's Copy page is `ID_COPY`), and some words have pages in several books (DELETE is the shell's command and
  Basic's statement).
- **Titles without decoding.** An index of every book lists every page's title, and a title is only in the
  compressed text. Decoding is slow (below).
- **A book's own name and its first page.** EDIT's first page is "Application Window"; Basic's contents are the page
  `BASIC`; neither file says which page to start at, or what to call the book.
- **Links between books.** `<name>` names a page in the same file.
- **"See also"** needs nothing new: Basic's pages end with a line of links, written as text. That stays a habit of
  the writing, not the format.

### The additions ###

- **`[=]` lines:** the words that find the page, after `<name>` with the other header lines:
  `[=]DIR, DIRECTORY`. mkhelp.py keeps them out of the compressed text, so they cost nothing there. A page with
  none is found by its name. (Today's mkhelp.py would take an unknown `[` line as the title, so it learns `[=]`
  before any source uses it; the files are always made by the pin's mkhelp.py, so nothing old meets one.)
- **The book's name and first page** come from mkhelp.py's command line (`--book EDIT --start HelpIndex`), so a
  source needs no new line for them.
- **The extension block**, version 1, written after the page table: the book's name, its first page's number, each
  page's title, and the words with their pages. The file then ends with the block's offset and four letters that
  mark it, then the page table's offset as before. Today's help box reads the last 4 bytes, then the table, and
  never past the table's last page, so it never sees the block. HELP finds the block by the mark; a file without
  one (any made today, or a third party's made with an old mkhelp.py) is still read: its name is the book's, its
  first page the first, its pages' names the words. In a file without the block, the 4 bytes where the mark would
  be are its last page's Next and Prev numbers, which can't spell four capital letters in any file of fewer than
  16,000 pages. Milestone 1 fixes the layout exactly.
- **Links between books:** `<BOOK/name>`, for HELP. In EDIT's or Basic's help box such a link must do nothing:
  today a link whose page isn't found leaves its target empty, and Enter on it would follow a null pointer (read
  from `KeyboardMsg`, not tried). Milestone 3 makes the box ignore it; until then only `OODOS.HLP`, which only HELP
  reads, uses them.
- **Basic's `{WORD}` and `{text|NAME}` links move into mkhelp.py,** so every source may use them; help.py keeps its
  checks against OOBASIC's tables and its index, and stops expanding links (oobasic's change, on its own branch, on
  the owner's word).
- **mkhelp.py checks the help box's limits** (above) and the 70 characters, as help.py does for Basic's file, so a
  file that one reader takes, every reader takes.

The extension block costs per book about the titles' bytes plus the words': the titles are 2,589 bytes for EDIT,
5,431 for Basic and 1,068 for the `OODOS.HLP` prototype (measured); the words a few KB more (estimate).

**Licences:** mkhelp.py and HELP are ours (MIT). A book keeps its own licence: `EDIT.HLP` is made from FreeDOS Edit's
GPL text and stays in EDIT's bundle beside `COPYING.TXT`; HELP only reads it, as data.

## 2. Where help lives ##

**Recommended: a bundle's help is `NAME.HLP` inside it, beside its `COMMAND.816` (as EDIT and Basic have it). The
system's help, and any program that isn't a bundle, has its `NAME.HLP` in `SYSTEM:/System/Help`. One file is one
book; the system ships one book, `OODOS.HLP`, not a file a command.**

- **HELP looks for books where the shell looks for programs, and in the help area:** the current folder's bundles,
  `SYSTEM:/System/Commands`'s bundles, and `SYSTEM:/System/Help/*.HLP`. A bundle's book is the `.HLP` named after
  the bundle (`EDIT.APP/EDIT.HLP`). A book is known by its name (`--book`, or the file's name); two books of one
  name are both listed, each with its place.
- **One book for the system, not one file a command.** Measured on a prototype: DIR's entry alone makes a 1,488-byte
  file, 278 bytes of it the Huffman tree every file carries. The 26 commands as 26 files are 19,902 bytes in 32 of
  `SYSTEM.OOF`'s 1 KB blocks (`mksyscard.py`); as one file, 14,550 bytes in 15. One file also means one open for
  HELP's index, and links between commands that EDIT's help box could follow too.
- **The book is the User's Guide's chapters 1-4** (starting, volumes and programs, the commands, making a card):
  the commands' pages and the topics they point to (patterns, redirection, jobs). Chapters 5-7 are OOBASIC's,
  EDIT's and Basic's, whose own help is in their bundles.
- **A third party** ships a `.HLP` made by mkhelp.py from the SDK: inside its bundle, or in `SYSTEM:/System/Help`
  beside a plain `.816` in `/System/Commands`. Its book is in HELP's index from then on, with nothing to register.
  A bundle kept elsewhere (`APPS:/TOOLS/X.APP`) is found when its folder is the current one, as the shell finds
  it, and its own F1 works wherever it is.

## 3. HELP, the program ##

**Recommended: `HELP.816` in `SYSTEM:/System/Commands`, a small program of its own with a full-screen viewer built
on D-Flat's port layer (`oo2screen.c`, `oo2input.c`: the text surface, the font, the keys and the mouse), not on
D-Flat's windows. It reads every book's extension block at its start, shows pages with the keys and colours of
D-Flat's help box, and adds what a manual reader needs: the whole screen, scrolling, an index of every book, and a
find line.**

### Why not D-Flat ###

| | HELP on D-Flat | HELP's own viewer |
|---|---|---|
| The program on the card | about 297 KB (DFDEMO, D-Flat with nothing of its own, measured) | about 35-50 KB (estimate: DIR is 18,851 bytes; the port is 9-13 KB of code; the viewer, the decoder and the lookup about 15 KB) |
| In use while it runs | about 1,066 pages, 267 KB (DFDEMO's segments, measured) | about 40-60 KB with its page and index (estimate) |
| Return to its first screen | about 0.9 s (DFDEMO and EDIT, measured: 880 ms each) | about 0.5 s (estimate: DIR's 288 ms for 18.8 KB, about 1.7 ms a KB more, and the port's 167 ms font copy until 2.9's font manager) |
| `HELP DIR > FILE` | about 0.8 s before any work (`EDIT -? > Q.TXT` measured 816-832 ms) | about 0.3 s (estimate, as DIR) |
| A page's text up | 0.5-0.8 s in today's help box (measured; faster after the fix in section 7) | under 0.2 s (estimate: the page decoded once and drawn once, no dialog box) |
| Look and keys | D-Flat's help box exactly | the same colours and keys, on the whole screen; the mouse on links |
| Code to write | the least | a viewer of a few hundred lines |

D-Flat's help box would bring its dialog, buttons and mouse for nothing, but every HELP would pay for loading all of
D-Flat: D-Flat and its port are 211,622 bytes of EDIT's 261,983 bytes of code (81%) and of Basic's 292,161 (72%),
measured from their maps; the help box itself is only 13,054 bytes of it (`helpbox.c` 12,006, `decomp.c` 1,048).
`classes.h` builds one table of every window class, so a D-Flat program links all of them. The help box stays
EDIT's and Basic's; HELP reads the same files.

### The screen ###

- Row 0: the book and the page's title. Rows 1-28: the page, 28 rows (the help box shows 20). Row 29: the keys.
- Links in the help box's link colour; the chosen one in its selection colour. A definition opens in a small box
  until a key, as in the help box.

### The keys ###

| Key | Does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End | scroll the page |
| Tab, Shift+Tab | the next and the previous link |
| Enter, or a click on a link | follow it |
| Backspace, or Alt+B | back to the page before (100 deep, as the help box) |
| Alt+P, Alt+N | the page's Prev and Next (the help box's chains: Basic's keywords A to Z) |
| I | the index |
| `/` | the find line: a word, then Enter, looked up as `HELP word` is |
| F1 | HELP's own page, "Using help", in `OODOS.HLP` |
| Esc | leave HELP (from a pick list or the find line: back to the page) |

### What it opens ###

- **`HELP`** opens the index: each book found, the system's first, each with its contents (its first page) and its
  pages by title; then every book's words, A to Z, as links.
- **`HELP word`** looks the word up in every book's words (in either case). **One page:** HELP opens it. **Several:**
  a pick list, one line each, the system's book first: `DELETE   OODOS   delete a file, a folder or a pattern's
  matches` and `DELETE   BASIC   DELETE statement`; Enter opens one, Esc leaves HELP. **None:** HELP looks in the
  titles; still none: `HELP: FROB: no help found (HELP alone shows every book)`, and the prompt. A book's name is
  a word for its first page: `HELP EDIT` opens EDIT's contents.
- **`HELP book/word`** names the book too, and never asks: `HELP BASIC/DELETE`.
- **Across books:** EDIT's and Basic's pages are pages like any other: their links work, Back works across books.
- **Find** covers the words and the titles. Searching every page's text is **left for later**: it decodes every
  book, and decoding was a tenth of a page's opening time in the help box for one screenful (measured, below); a
  search of Basic's 160 KB of text needs measuring before it is offered.

## 4. Without the full screen ##

**Recommended: HELP uses the full screen only when its input and output are both the console, it has the
foreground, and the video card is there. Otherwise it writes the page as plain text. When the console is both its
input and its output, it stops after each screenful (29 lines) until a key, and `^C` ends it, as `DIR -P` does.
`-T` asks for text whatever the console.**

- **Output to a file** (`HELP DIR > DIR.TXT`) or a **background job** (`HELP DIR &`): the page, its title first,
  links shown as their text, no stops. HELP alone gives the system book's contents (the commands, a line each, as
  today's list) and then the books' names. A pick list is written as lines of `book/word` forms, so the next line
  typed can name one.
- **A terminal on COM1:** the console is the same for the screen and COM1, and HELP can't tell where the person is.
  On a machine with no video card, HELP uses text by itself. With one, a person at a terminal types `HELP -T DIR`;
  the full screen would be on the OO-2's screen, as EDIT's is today.
- **The pager needs nothing new:** it prints lines and reads a key, with the shell 9's console (`CON_WRITE`,
  `CON_IN`). The streams are told by `PROC_STDIO`, as `DIR -P` tells them (`oodos2/cmds/files.c`'s `in_file` and
  `out_file`), and the foreground by `PROC_LIST`'s `PLF_FG`; the pager can share DIR's code for the stop.
- Lines are at most 70 characters (section 1), so a page fits an 80-column screen and a terminal without wrapping.

## 5. Making the help ##

**Recommended: `tools/ug2help.py` (ours, MIT, Python 3's standard library) makes `OODOS.TXT` from the User's Guide's
chapters 1-4 when the card is built; mkhelp.py makes `OODOS.HLP`; `mksyscard.py` puts it in `SYSTEM:/System/Help`.
The book is the one source, as shell-programs decided.**

- **A command's page** from its chapter 3 entry: the name (DIR), the title (the entry's heading, "DIR: a folder's
  entries"), the words (the command's name, and any second name: CLEAR, RENAME), then Forms, Output, Errors, Since
  and Examples as text. Status is left out. Tables become columns of text within 70 characters; examples stay as
  they are. A link to another entry (`[DIR](#sh-dir)`) becomes a link to its page.
- **A topic's page** from each `##` section of chapters 1, 2 and 4 (Patterns, Redirection, Jobs, Typing a line), its
  words from its anchor and its heading. Further words can be given in the book by a marker the docs check learns,
  `<!-- help: WILDCARD -->`.
- **The contents page** lists the commands a line each (today's `HELP` list, made from the book) and the topics.
- **Every command has a page:** `check_docs.py` already holds every command in `cmds.c`'s tables to an entry, and
  every entry to a command; ug2help.py makes a page of every entry or fails, saying which and why (an entry it can't
  lay out in 70 characters, a link to nothing). A host test of ug2help.py runs beside `test_check_docs.py`.
- **The size, measured on a prototype** (a scratch converter, rougher than the tool: tables not laid out): chapters
  1-4 make a 43,110-byte text and a **28,410-byte `OODOS.HLP`, 43 pages**; chapter 3 alone 14,550 bytes, 26 pages.
- Writing help for EDIT and Basic stays as now: `edit.txt` in oodos, `help.txt` in oobasic, each adding `[=]` words
  where a page should be found by HELP.

## 6. Size and speed ##

**Recommended: HELP reads each book's extension block each time it starts, and keeps no index file. The block is
small, read without decoding anything, and always matches its book.**

### The program and the files ###

| What | Size | Source |
|---|---|---|
| `HELP.816` | about 35-50 KB on the card, 40-60 KB in use | estimate (section 3) |
| `OODOS.HLP` | about 28 KB, 43 pages | measured, prototype (section 5) |
| The extension blocks | about 4-8 KB a book: titles 1-5.4 KB, words a few KB | titles measured, words estimated |
| `EDIT.HLP`, `BASIC.HLP` | 31,174 and 111,511 bytes, already on the card | measured |
| Compared: HELP on D-Flat | about 297 KB | measured (DFDEMO) |

So the help system adds **about 75-100 KB** to `SYSTEM.OOF` (estimate), which holds about 1.1 MB of its 2 MB
(shell-programs, milestone 2). Shell-programs planned about 25 KB for HELP and its `.HELP` files.

### The time ###

- **To HELP's first page:** about 0.5 s to start (section 3), about 0.1-0.2 s to find the books and read their blocks
  (estimate: three books today; opening a file and reading its head took 30-36 ms in the font manager's measurement,
  and listing `/System/Commands` is about 30 entries), and the page itself, under 0.2 s (estimate): about **0.7-0.9 s
  for `HELP DIR`** (estimate), against about 1.5-1.7 s for a D-Flat HELP (0.9 s measured, plus a page measured at
  0.5-0.8 s).
- **Many books:** each adds one open and a few KB read, about 40 ms (estimate). Twenty books would still be under a
  second to the index. If that ever matters, HELP can keep what it read in a file, checked against each book's date;
  not needed now.
- **Precomputed at the card's build** was the other choice: one index file for every book on the card. It goes
  stale as soon as a bundle is copied on or deleted, and it can't know a third party's book. Rejected.

### Where a page's time goes today ###

Measured on EDIT's Help, Help for help: 0.54 s from the key to the first screenful of text, 155 ms of that to the
help box's frame. The program counter sampled every 500 cycles (12,000 samples, 587 ms), by function:

| Share | What | Mostly |
|---|---|---|
| about 24% | the help box adding the page to its text box a line at a time: the whole text copied and its line table rebuilt for each line | `BuildTextPointers` 7.1%, `strcat` 6.2%, `realloc` 4.4%, the port's `dfp_strlen` and `dfp_strncpy` 5.8% |
| about 26% | drawing the box and its text | `video.c`, `window.c`, the port's cells |
| 11% | decoding the compressed text a bit at a time | `GetHelpLine` 9.3%, `fgetc` 2.1% |
| 11% | OODOS (the kernel and OOFS) | |
| 7% | the port's input | |
| the rest | D-Flat's messages, the dialog box, multiplications (`n816_mul16` 4.2%) | |

The first row is a fix in `helpbox.c` (section 7). HELP's own viewer decodes a page once into a buffer and draws the
screen once, so it pays neither the first row nor most of the second.

## 7. EDIT and Basic ##

**Recommended: F1 and the Help menus work as they do now, on their own files. Three changes, all small: the help box
builds a page's text once (faster in both), ignores a link to another book, and each Help menu gains "All help...",
which runs HELP.**

- **The help box's speed:** `ReadHelp` adds each line with `PutItemText`, and the text box copies its whole text and
  rebuilds its line table each time. Reading the page into one buffer and setting it once removes about a quarter
  of a page's time (measured share, above). The pages open today in 0.54-0.71 s in EDIT and 0.68-0.77 s in Basic
  (measured).
- **A link to another book** (`<BOOK/name>`) is shown as plain text and does nothing in the help box.
- **"All help..."** at the Help menu's end runs `HELP` as a child, as Basic runs OOBASIC: the program gives up the
  screen and gets it back when HELP ends (EDIT's return from a child repaints in about 160 ms:
  [release-2.7.md](release-2.7.md)).
- **Words for HELP:** `[=]` lines in `edit.txt` and `help.txt` where a page should be found from the prompt
  (`HELP EDIT`, `HELP UNDO`, `HELP TILE`). Basic's keyword pages are already named by their keywords, so they are
  found as they are.
- **mkhelp.py's `--book` and `--start`** in each Makefile: `EDIT` starting at `HelpIndex`, `BASIC` at `BASIC`.
- **Basic's change is oobasic's,** on its own branch, on the owner's word, then the pin.

## 8. Milestones ##

Each ends with a candidate card the owner tries (oocs `docs/releases.md`, step 0: run first in the real Mac app); the
next starts after the owner has tried it, and the merge is on the owner's word. Each runs only the suites it touches
while it is built, and `tools/check.sh changed` at its end.

| # | Branch | What | Candidate: what to try |
|---|---|---|---|
| 1 | `feat/help-text` | mkhelp.py: `[=]`, `{}` links, `--book` and `--start`, the extension block, the limits checked; `tools/ug2help.py` and `OODOS.HLP` in `/System/Help`; `HELP.816` in text: `HELP`, `HELP word`, `HELP book/word`, `-T`, the pick list as lines, the pager; HELP out of the shell's built-ins; chapter 3's HELP entry; tests | `HELP` (nothing lost off the top), `HELP DIR`, `HELP DELETE`, `HELP -T MOUNT` a screenful at a time, `HELP DIR > D.TXT`, `HELP FROB` |
| 2 | `feat/help-viewer` | the full-screen viewer: the index of every book, scrolling, links, Back, Prev and Next, definitions, the find line, the pick list, the mouse; EDIT's and Basic's books in it | `HELP`, into EDIT's and Basic's pages and back; `HELP DIR` straight to its page; `/` and a word |
| 3 | `feat/help-apps` | helpbox.c: the page built once, links to other books ignored; EDIT's "All help..." and `[=]` words; Basic's the same in oobasic, then the pin | F1 in EDIT and Basic (the page's time before and after, measured); Help, All help... and back |

Milestone 1 is the first usable form: HELP that no longer runs off the screen, so the owner sees it alone first.
Milestone 3 depends only on milestone 1's mkhelp.py; its helpbox.c fix could go first, alone, if the owner wants
EDIT's and Basic's help faster sooner.

**Tests:** mkhelp.py's and ug2help.py's on the host (a file with and without the block read back; every chapter 3
entry a page); on the rig, HELP's text forms against the card's `OODOS.HLP`, the full screen's cells as
`test_oo2_dflat` reads D-Flat's, and EDIT's and Basic's help boxes opening a file with the block. **The freeze:**
`HELP` keeps its form; `HELP word`, `HELP book/word` and `-T` are additions, with the shell's version raised. What
`HELP` alone shows changes, but the wording of messages isn't frozen; `HELP > FILE` still gives the list as text.

### Milestone 1, as built (`feat/help-text`) ###

What differs from the design above, and what was measured. Built against oodos `main` at `a38424b`, oobasic `main`
at `cba9da4` (the pin), ooe-6502 `7fe583e4e` (the kit `oo2/0.11`).

- **The extension block's layout** (section 1 left it to this milestone; `oodos2/dflat/mkhelp.py`'s doc has it
  byte by byte). Besides the name, first page, titles and words of section 1, it has an offset for each first
  letter of the words (29 of them) and a record for each page (its text's place and height, its title's offset), so
  HELP reads a book's head when it starts and seeks straight to what a lookup needs: no title or table is walked to
  find a word or show a page. A first layout that walked them took HELP DIR 0.78 s to its first line on the card,
  HELP PRINT 1.05 s; this one 0.57 s each (below). The block is 2,635 bytes in `OODOS.HLP`, 6,576 in `EDIT.HLP`
  (31,174 bytes became 37,746) and 13,628 in `BASIC.HLP` (111,511 became 125,135). Both files are what they were up
  to the table's end, byte for byte, and end with the table's offset as before (checked on the files built from
  `main` and from this branch).
- **mkhelp.py** takes `[=]` lines, `{WORD}` and `{text|NAME}` (help.py's forms, a line's width what it shows), and
  `--book` and `--start`; it fails on a link to no page, a page's name over 29 characters, over 50 links on a page,
  a word over 29 characters or with a `/`, and a line over 158 characters or showing over 70 (blanks at its end not
  counted: help.py pads lines to their width). It has a reader too, `read()`, for the tests. Basic's `help.py` still
  expands its own `{}` links, so nothing reaches mkhelp.py from it; its change is milestone 3's, in oobasic.
- **ug2help.py** (`tools/`) makes 47 pages: the contents (the commands, a line each with what its heading says,
  then the topics by chapter), the 26 commands, and 20 topics. A topic's words are its anchor's, its heading's before
  any `:`, and a marker's, `<!-- help: WORD, WORD -->`, never a command's name; three markers were added (Typing a
  line: `KEYS`, `EDITING`; Jobs: `BACKGROUND`; Volumes and paths: `VOLUMES`, `PATHS`). A phrase is a word too
  (`HELP volumes and paths`): HELP joins its words with spaces. `OODOS.TXT` is 50,734 bytes, `OODOS.HLP` 35,432.
- **HELP** (`oodos2/cmds/help.c`, with `files.c` and `pager.c`, DIR's stop after a screenful moved out of `dir.c` for
  both): `HELP.816`, 24,385
  bytes, in the shell's programs table (commands first), out of its built-ins. The books: `/System/Help/OODOS.HLP`
  first, the other `.HLP` files there, then each bundle's `NAME.HLP` in `/System/Commands` and in the current
  folder. A word is looked up in every book's words, then as a book's name (its first page), then in the titles,
  as a whole word. Several pages: a line each, the system's book first, `book/word` and the title; a page the word
  can't reach in its book (a book's first page, or a second page there) is listed by its page's name, which
  `HELP book/name` finds (`HELP EDIT` on the card: `BASIC/EDIT`, `EDIT/Application`, `EDIT/Edit`). `-T` is
  accepted and changes nothing yet.
- **The shell** lost HELP and the built-ins' one-line descriptions, which only HELP used (the book says what each
  does now): `SHELL.816` 42,893 bytes became 40,539. Its version stays 9, as in shell-programs' milestone 2: the
  shell 9 is in no release yet, so `HELP word`, `HELP book/word` and `-T` come with it in 2.8, not as a 10. (Section
  8's "the shell's version raised" was written for a release after 2.8.)
- **The docs check** holds every command of `cmds.c`'s tables to a page ug2help.py makes, fails if it can't make
  the book, and holds a help marker to its form and to chapters 1-4.
- **Tests:** `tools/test_help.py` (check.sh's new step `help`: mkhelp.py's additions made and read back, the block
  after the table, a file without the block read by its names, three of the limits, every command a page);
  `test_oo2_shell`'s HELP case (the contents and the stop, to a file, a command, a topic, book/word, the pager on a
  long page, the errors, a bundle's book in the current folder and the pick list); `test_oo2_basic`'s (BASIC.APP's
  book beside the system's: `HELP DELETE`'s list, `HELP basic/delete`, `HELP PRINT`); test_check_docs's cases for
  the markers and the book. EDIT's F1 on the new `EDIT.HLP` is `test_oo2_dflat`'s help cases; Basic's F1 on the new
  `BASIC.HLP` is oobasic's `test_ide` (`make test-oo2`), run against this branch.
- **Found on the way:** oobasic's `ide/Makefile` makes `BASIC.HLP` again only when `BASIC.TXT` changes, not when
  mkhelp.py does, so a build tree kept from before keeps the old file (a fresh build is right). Its fix is oobasic's.

**The sizes:** on the card `make -C oodos2 card` makes, `SYSTEM.OOF` in use went from 1,245 KB to 1,325 KB (80 KB:
`HELP.816` 24,385 bytes, `OODOS.HLP` 35,432, the blocks in `EDIT.HLP` and `BASIC.HLP` 20,204), against section 6's
estimate of 75-100 KB.

**The times** (that card, on the emulator, from Return; the median of 4, each within 25 ms of it):

| Typed | First line | To the prompt, or the stop after a screenful |
|---|---|---|
| `HELP` | 453 ms | 1,023 ms (the stop); `main`'s built-in list: 925 ms to the prompt, its first line at 5 ms |
| `HELP DIR` | 566 ms | 1,225 ms (the stop) |
| `HELP MKDIR` | 521 ms | 639 ms |
| `HELP DELETE` (the list) | 522 ms | 646 ms |
| `HELP PRINT` (Basic's book) | 573 ms | 1,057 ms |
| `HELP FROB` (every title read) | 1,253 ms | 1,286 ms |

Before the first line: about 0.12 s to start the program, and most of the rest finding the books (listing
`/System/Commands` and opening each book). After it, a screenful takes as long as any program's: about 20 ms a line
to the console, as `TYPE` of the same page shows. Section 6 estimated 0.7-0.9 s for `HELP DIR`'s page.

How: `test/oo2` built in a scratch place with a scratch case (not committed) that boots the card's image, types
each line on COM1 and runs the machine 0.1 ms at a time until the first byte after the line's echo, then until the
prompt or the pager's stop; the time is the CPU's cycles between, at the kit's clock. `SYSTEM.OOF`'s free space is
MOUNT's, on the card built from `main` and from this branch. A measurement, reported, not pinned.

## 9. Questions for the owner ##

1. **Replace shell-programs' HELP** (a `NAME.HELP` a command, its question 9) with this design, and take HELP out of
   shell-programs' milestone 3? *Recommended: yes; the built-in HELP stays as it is until milestone 1 here.*
2. **One format:** D-Flat's text and `.HLP`, with `[=]` words, `{}` links, a book's name and first page, and an
   extension block today's help box never reads? *Recommended: yes.*
3. **HELP's viewer:** its own, on D-Flat's port layer, about 35-50 KB and 0.5 s to start (estimates), rather than a
   D-Flat program of about 297 KB that takes 0.9 s (measured)? *Recommended: its own.*
4. **Where:** bundles' `NAME.HLP` inside them; the system's book and plain programs' `NAME.HLP` in
   `SYSTEM:/System/Help`; HELP looking where the shell looks for programs and in the help area, each run, with no
   index file? *Recommended: yes.*
5. **The system's book:** one `OODOS.HLP` from the User's Guide's chapters 1-4, made at the card's build, rather
   than a file a command? *Recommended: one book.*
6. **Several pages for one word:** a pick list, the system's book first, and `HELP book/word` to name one?
   *Recommended: yes.*
7. **Text:** full screen only with the console both ways, the foreground and a video card; plain text otherwise; a
   pager as `DIR -P`'s on the console; `-T` for a terminal? *Recommended: yes.*
8. **Find:** words and titles now; searching every page's text left for later, after it is measured?
   *Recommended: yes.*
9. **EDIT and Basic:** the help box's speed fix, links to other books ignored, "All help..." in each Help menu, and
   help.py's `{}` links moved into mkhelp.py (oobasic's change, on its own branch)? *Recommended: yes.*
10. **The `.HLP` format as an interface:** freeze it, with the extension block at version 1, in the release that
    ships HELP, so third parties can rely on it (it only grows after)? *Recommended: yes.*
11. **The release:** 2.9, beside the font manager, with 2.8 keeping the built-in list? *Recommended: 2.9; milestone
    1 could still go into 2.8 if you want HELP off the scroll sooner.*
12. **Milestones:** the three of section 8, each with a candidate you try in the Mac app before the next starts?
    *Recommended: yes.*

### The owner's answers (2026-12-12) ###

All twelve as recommended, with one change to 11: **milestone 1 (the format additions, `OODOS.HLP`, and HELP as
text with the pager) goes into 2.8**, so HELP no longer runs off the screen; milestones 2 and 3 (the full-screen
viewer, and EDIT's and Basic's changes) follow in 2.9. The `.HLP` format, with its extension block at version 1, is
frozen in the release that ships milestone 1.

### How the figures were measured ###

- **The help files:** `EDIT.HLP` from `oodos2/edit`'s Makefile at `c6a2ea5`; `BASIC.HLP` from oobasic `cba9da4`'s
  `help.txt` by its `help.py` and this tree's mkhelp.py ("309 pages (172 keywords, 52 errors, 8 index parts)"); both
  read back by a scratch script that walks mkhelp.py's layout (the tree, the compressed text, the table). Titles
  counted from the text forms. Not committed.
- **`OODOS.HLP`'s prototype:** a scratch converter (about 50 lines, not committed) made each `###` entry of chapter
  3, and each `##` section of chapters 1, 2 and 4, a page, Markdown's marks dropped, lines wrapped at 68, tables'
  cells joined on one line, links between entries kept; mkhelp.py compressed it. The real tool lays tables out, so
  its file will differ a little.
- **The programs' sizes:** EDIT, DFDEMO and Basic's IDE built by oocc at the test pin (EDIT by its Makefile; DFDEMO
  and BASIC.APP by `test/oo2`'s build), their maps' module lists summed by library: D-Flat's own modules, the port
  (`oo2*.o`), the C library (`oodos.lib`), `os.lib`, and the program's own. Pages in use: each segment group rounded
  up to 256 bytes, as the loader gives them.
- **The times:** scratch cases (not committed) on the oo2 rig, `test/oo2` built against ooe-6502 `7fe583e4e` (the
  kit `oo2/0.11`) with `OODOS_OUTSIDE` adding them, on `dflatcard.img` and `basiccard.img` as the tests make them.
  A key pressed on the USB keyboard, then the machine run a millisecond at a time until the screen's cells showed
  the page's title, then a line of its text; the time is the CPU's cycles between, at the kit's clock. Each was run
  three times, the same within 2 ms. EDIT's and DFDEMO's starts are the tests' own "typed to its screen up" lines
  (880 ms each); EDIT's status bar showed 100 ms later; Basic's IDE took 1,696 ms to its title. `EDIT -? > Q.TXT` and
  `DIR -? > Q.TXT` were typed at the prompt and timed from Return to the next prompt: 1,024 ms the first time (the
  card's blocks not yet cached), then 816 and 832; DIR 288 each time. The emulator's card isn't timed as a real SD
  card is, so the times are the emulator's.
- **The profile:** the same rig, EDIT's Help, Help for help; the program counter read every 500 cycles from the key
  until the text showed; the program's code segments found in the machine's memory by matching their bytes from
  `COMMAND.816`, and each sample given to its module and the nearest exported name in `EDIT.map`. A static
  function is counted under the exported name before it, so the shares by function are approximate; by module they
  are exact.

A measurement, reported, not pinned.
