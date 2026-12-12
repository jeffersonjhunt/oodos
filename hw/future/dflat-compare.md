# Arranging windows and comparing files in D-Flat #

A design for arranging document windows (tiled side by side, stacked, cascaded) and for comparing two texts line by
line, in D-Flat on the OO-2, for EDIT and Basic 2.0 in OODOS 2.8. The owner asked for it on 2026-12-11: several
documents open at once, side-by-side views and diffs. **Decided** (the owner, 2026-12-11: every recommendation, [section 9](#9-questions-for-the-owner)); for OODOS 2.8. Each
section gives its recommendation first; the questions are at the end ([section 9](#9-questions-for-the-owner)).

Written 2026-12-11 against oodos `main` at `e865f25` (D-Flat in `oodos2/dflat`, EDIT in `oodos2/edit`, undo and the
search's wrap merged), oobasic `main` at `0426ba8` (Basic 1.x's IDE in `ide/basic.c`; Basic 2.0's design in
`docs/basic-ide-2.8.md`, decided the same day) and oocc at the test pin `6a497e2`. The times were measured on a
scratch bench, not committed ([section 4](#how-the-figures-were-measured)); what is an estimate says so.
oobasic's `docs/basic-ide-2.8.md` should link this note once it is decided; this branch links it only from
[dflat.md](dflat.md).

**The short version.**

- **Arrange:** Window, Tile side by side; Tile stacked; Cascade. In D-Flat, so EDIT and Basic both get them with a
  few menu lines each. Tiling makes the windows fill the application's client area (78 x 27 cells) in a grid that
  never makes a window smaller than 24 x 4 cells of text; minimized windows stay icons in a row along the bottom.
  **Shift+F4** tiles side by side, and again, stacked.
- **Compare:** Window, Compare... picks another window or a file; the two are tiled side by side and scroll
  together. Lines that differ are coloured (green: only on this side; cyan: changed) and marked in the window's left
  frame (`+`, `*`, and `^` where the other side has lines this side lacks). **Alt+Down** and **Alt+Up** go to the
  next and previous difference; **Alt+Shift+Right** and **Alt+Shift+Left** copy the difference at the cursor across,
  one Undo step in the window that receives it (Alt+Right and Alt+Left at first; changed by the owner, 2026-12-12:
  [section 12](#12-milestone-c-as-built-featdflat-merge)). Options: ignore blanks, ignore case; in Basic, match lines **by line number**.
- **How lines are matched:** each line becomes a number (a 16-bit hash, confirmed byte by byte), the common head and
  tail are set aside, then Myers's O(ND) diff, allowed up to 128 differing lines; past that, the lines unique on both
  sides anchor the match (the "patience" method) and Myers works in the gaps between them. Two 64 KB texts of 2,000
  lines each are compared in **under 0.2 s to 1.7 s** of matching, measured in C on the 65816, plus **about 2 s**
  turning the lines into numbers in C (**about 0.8 s** estimated with that loop in assembly). Myers alone took
  16 s to over 4 minutes on texts that differ a lot.
- **Editing while comparing** stays in compare: after each step, the region around the change is matched again
  (milliseconds); Window, Compare again matches the whole.
- **Linked scrolling on its own:** not recommended; Compare's linked scrolling is the useful kind.
- **Code:** two new D-Flat files, `arrange.c` and `compare.c`, about 11 KB in `CODE5` (D-Flat's own segment, with
  41 KB free in both programs after them); a few hundred bytes in the full banks. **Memory while comparing:** about
  17-25 KB kept, and about 33 KB more for the moment of a full compare, for two 64 KB texts.
- **Milestones:** three in oodos (arrange; compare; copy across), each ending with an EDIT candidate the owner tries,
  then one in Basic between its milestones 1 and 5.

## Today ##

- **D-Flat's multi-window code is on** in our port (`INCLUDE_MULTI_WINDOWS`, `INCLUDE_MINIMIZE`, `INCLUDE_MAXIMIZE`,
  `INCLUDE_RESTORE`, `dflat.h`) and linked into both programs (`applicat.c`, in `CODE2`). Each document window can be
  moved, sized, minimized to a 10 x 3 icon, maximized and restored, by its system menu (Alt+Space) or the mouse.
  There is no command that places several windows at once.
- **The Window menu** (`applicat.c`'s `PrepWindowMenu`, the program's menu table) is Close all, a separator, the first
  nine document windows by title, then More Windows... `PrepWindowMenu` fills those slots by their **positions**
  (`Selections + 2`, `+ 13`) and `ChooseWindow` takes the chosen window as `CurrentMenuSelection - 2`, so an item put
  above them today would put every choice out of step.
- **EDIT** opens each document maximized (`edit.c`, a `MAXIMIZE` after `CreateWindow`), so all its windows lie on
  top of one another, and Alt+F6 or the Window menu moves between them. **Basic 1.x** has one window; Basic 2.0's
  milestone 1 makes it EDIT's way (`basic-ide-2.8.md`, section 1).
- **No compare** exists in either program, nor in D-Flat or FreeDOS Edit.
- **The screen:** 80 x 30 cells. The application window's title is row 0, its menu bar row 1, its status bar row 29,
  and its frame columns 0 and 79, so documents live in **78 x 27 cells** (rows 2-28, columns 1-78). A document
  window's frame takes a column each side and a row above and below (its scroll bars are in the right and bottom
  frame), so its text is 2 narrower and 2 shorter than the window.

## 1. Arranging windows ##

### The commands ###

**Recommended: three commands in D-Flat, in the Window menu of both programs, above Close all:**

| Item | Key | Does |
|---|---|---|
| Tile ~side by side | Shift+F4 | the open document windows in columns, then a grid (below); pressed again while they are so, stacked |
| Tile s~tacked | | the windows in rows, then a grid |
| ~Cascade | (none) | the windows overlapping, each a row lower and two columns right of the one behind it |
| Co~mpare... | | [section 2](#2-comparing-two-texts); while comparing, the compare's own items below it |

They are one-shot: they move and size the windows once, and nothing is kept as a mode. A window opened afterwards
opens maximized as it does today, over the others; the user tiles again to take it in. A mode that tiled every new
window would move windows the user had placed, and the commands work the same whatever came before.

**The order:** the active window first (top left, or top), then the others from front to back. In a compare, the
window Compare was chosen from is first.

### What happens with 1, 2, 3 and n windows ###

The client area is 78 x 27. Columns share the width, rows the height; a remainder goes to the last column or row.

**Tile side by side** (columns first):

| Windows | Layout | Each window | Its text |
|---|---|---|---|
| 1 | the whole client area, not maximized | 78 x 27 | 76 x 25 |
| 2 | 2 columns | 39 x 27 | 37 x 25 |
| 3 | 3 columns | 26 x 27 | 24 x 25 |
| 4 | 2 x 2 | 39 x 13 (top), 14 | 37 x 11, 12 |
| 5, 6 | 3 columns, 2 rows; with 5 the second row's two are 39 wide | 26 x 13, 14 | 24 x 11, 12 |
| 7-9 | 3 x 3 (a short last row widened) | 26 x 9 | 24 x 7 |
| 10-12 | 3 columns, 4 rows | 26 x 6, 7 | 24 x 4, 5 |
| more than 12 | the 12 frontmost as for 12; the others left as they are, behind, reached by the Window menu | | |

**Tile stacked** (rows first):

| Windows | Layout | Each window | Its text |
|---|---|---|---|
| 1 | as side by side | 78 x 27 | 76 x 25 |
| 2 | 2 rows | 78 x 13, 14 | 76 x 11, 12 |
| 3 | 3 rows | 78 x 9 | 76 x 7 |
| 4 | 2 x 2, as side by side | | |
| 5, 6 | 2 columns, 3 rows | 39 x 9 | 37 x 7 |
| 7 on | as side by side | | |

The smallest text a tile gets is **24 columns by 4 rows**; past 12 windows it would be smaller than a window can
usefully show, so the rest stay behind. Two side by side give 37 columns each, enough for most BASIC lines and for
reading two versions of a program together; stacked gives the full 76 columns for long lines at 11 rows each. That is
why both are offered.

**Cascade:** the windows all the same size, each a row down and two columns right of the one behind it, the active
one in front: with n windows each is (78 - 2(n - 1)) x (27 - (n - 1)), less a column and a row for its shadow; past
8 windows the series starts again at the top left, so no window is smaller than 63 x 19. Cascade is offered for
completeness and has no key: on a screen of 80 x 30 it shows little more than maximized windows do.

**If the application window isn't full screen** (EDIT's and Basic's can be restored and sized), the commands use its
client area as it is, and the grid's rule (never under 24 x 4 of text) decides how many windows are tiled.

### Minimized and maximized windows ###

- **Minimized windows stay minimized: recommended.** They are lined up as icons along the bottom of the client area,
  right to left, seven to a row (10 columns each), and the tiles use the rows above them (24 rows with one row of
  icons). Restoring them all would undo what the user chose. The icons are put in order by the same command, which
  also mends an overlap D-Flat has today ([section 8](#8-found-on-the-way)).
- **Maximized windows are restored first,** then placed. A tiled or cascaded window's restored place becomes its tile,
  so Maximize then Restore brings it back to its tile (D-Flat keeps `RestoredRC` this way already).
- **Shadows:** tiled windows have none, as a maximized window has none (`MaximizeMsg` takes the `SHADOW` attribute
  away and `RestoreMsg` gives it back), so neighbours don't overlap; cascaded windows keep theirs.
- **Maximizing a tiled window** covers the others, as now; Restore or tiling again puts it back.

### Keys ###

**Recommended: Shift+F4 for Tile side by side, pressed again for stacked; Cascade and Tile stacked by the menu.**
Shift+F4 is the key Windows 3 gave Tile. It is free in both programs, and a toggle gives both layouts one key.

Checked in the code at the commits above, every key this note proposes against what EDIT, Basic 1.x, Basic 2.0's
design, D-Flat and the port already use:

| Key | Proposed for | Used today |
|---|---|---|
| Shift+F4 | Tile | nothing (no menu, no class takes it) |
| Alt+Down, Alt+Up | next, previous difference | nothing (by reading): the port gives the plain arrow with the Alt flag, which the edit box passes up and nothing takes |
| Alt+Shift+Right, Alt+Shift+Left | copy the difference across (the owner, 2026-12-12; [section 12](#12-milestone-c-as-built-featdflat-merge)) | nothing: the port gave them Alt+Right's and Alt+Left's codes, which nothing takes |

Alt+Right and Alt+Left were proposed for copying at first, and aren't used: the Mac app and the web page on a Mac send
Option with Left and Right as Ctrl with them (a word left and right), so on a Mac they never reach the machine as Alt
(the owner, 2026-12-12).

Already taken, so not proposed: F1 and Shift+F1 (help), F3 (Find next), F5 (Basic's Run), F7 (Basic's Check lines;
also the key most diff viewers use for the next difference), F8 (Basic's Last error), F10 (the menu bar), Ctrl+F4
(close a window), Alt+F4 (exit), Alt+F6 (next window), Alt+P (EDIT's Paragraph), Alt with each menu's letter, Ctrl
with N, O, S, F, G, Z, Y, X, C and V, Ins, Del, Shift+Del, Ctrl+Ins and Shift+Ins. Shift+F5 was considered for
Cascade (Windows 3's key) and not proposed: in QuickBASIC it started a program, and a Basic user's hand may still
go there.

Two changes make these keys reach the menus:

- **The edit box passes Shift+F2 to Shift+F10 up** (`editbox.c`'s `KeyboardMsg`, a few bytes in `CODE3`), as it
  passes F1-F10 today. Without this, Shift+F4 typed in a document never reaches the menu bar: by reading the code,
  the edit box sends a key it doesn't know to `DoKeyStroke`, which, if a block is marked, **deletes the block** before
  `KeyTyped` drops the key. So Shift+F2-F10 delete a marked block in EDIT today (by reading, not tried;
  [section 8](#8-found-on-the-way)).
- **The port gives Alt with the four arrows codes of their own** (`keys.h`'s `ALT_UP`, `ALT_DN`, `ALT_LEFT`,
  `ALT_RIGHT`, from values no key gives, as `CTRL_DN` was made; `keys.c` labels them). They can't be the BIOS's codes
  by D-Flat's rule: Alt+Up's (`0x98`) is Alt+O's and Alt+Down's (`0xA0`) Alt+D's. The edit box already passes Alt keys
  up.

**The Mac app** must pass Option with an arrow as Alt with it. macOS gives Option+arrow a meaning of its own in text
fields (a word left or right), so the app's UI test (oocs `docs/releases.md`, step 6) is where this is shown. If it
can't be, F9 and Shift+F9 (free in both programs) would be next and previous difference instead, and the copy keys
menu-only; that is a question for the owner only if the app shows a problem.

### Where it lives ###

**In D-Flat (`oodos2/dflat`, MIT): recommended,** so both programs get it with a few lines of menu each.

- **`arrange.c`, new,** in `CODE5`: the grid, cascade, the icon row; called by `applicat.c` for the three commands.
- **`applicat.c`** (`CODE2`): `PrepWindowMenu` and `ChooseWindow` find the document slots by their command
  (`ID_WINDOW`, the first one) rather than by position, so a program may put items above them; the new commands'
  cases; Shift+F4.
- **`commands.h`:** `ID_TILESIDE`, `ID_TILESTACK`, `ID_CASCADE`, `ID_COMPARE` and the compare commands, numbered on
  after `ID_WRAPAROUND` (so `ID_INPUTTEXT + 66` on), clear of the programs' own (EDIT's and Basic's from `+ 1`, Basic 2.0's past
  `+ 12`).
- **`editbox.c`** (`CODE3`): Shift+F2-F10 passed up. **The port:** the Alt+arrow codes.
- **EDIT (`menus.c`, GPL):** the items in its Window menu; its help (`edit.txt`) a page for each. **Basic
  (`basic.c`, MIT):** the same items in Basic 2.0's Window menu; its help. Neither program has other code for it: the
  commands reach the application window's procedure, which is D-Flat's.

## 2. Comparing two texts ##

### The command ###

**Window, Compare...** opens a dialog:

- "Compare *NAME* with:" and a list of the other open document windows by title (the next one preselected; with two
  windows open, the only other one), and a **File...** button that opens D-Flat's Open dialog;
- **Ignore blanks** and **Ignore case** check boxes (below);
- in Basic, **Match lines by number**, on at first ([below](#in-basic-by-line-number-or-by-text));
- OK and Cancel. The choices are kept for the session, as Find's Match case is.

**A file chosen is opened as an ordinary window,** as File, Open opens it (in Basic, an open file's own window is
used), so it can be edited, saved and merged into, and closing it is closing any window. Recommended over a hidden,
read-only copy, which would need a second way to see and save it.

On OK, the pointer is busy ("Comparing..." in the status bar) while the lines are matched; then the two windows are
**restored and tiled side by side** (the first on the left), the other windows left behind them, and the status bar
says how many differences there are, or "No differences". Compare mode starts either way, so that edits show
differences as they are made.

### How lines are matched ###

**Recommended: lines to numbers; the common head and tail set aside; Myers's O(ND) diff, allowed to find up to 128
differing lines; if it needs more, anchors first (the lines unique on both sides, in their longest increasing chain)
and Myers again in each gap between anchors; a gap still too far apart is shown as one changed block.**

1. **Lines to numbers.** Each line is hashed to 16 bits (with blanks and case left out if asked), and a hash table
   gives each distinct line one number, confirming an equal hash by comparing the bytes, so two lines get one number
   only if they are equal. From then on the matching compares 16-bit numbers, never text. D-Flat already keeps each
   window's line starts (`TextPointers`), so the lines are found for nothing.
2. **The common head and tail** are skipped first: for most comparisons of two versions of one file, this leaves a
   small middle.
3. **Myers's diff** (Eugene Myers, "An O(ND) Difference Algorithm and Its Variations", 1986), the linear-space form
   that finds the "middle snake" and recurses on each half, finds the fewest lines to delete and insert. Its time grows
   with the length times the number of differences (N times D), so it is fast when two texts are alike and slow when
   they aren't: allowed up to 64 steps from each end (D up to 128), it stops otherwise.
4. **Anchors** ("patience" matching): the lines that occur exactly once in each text are paired, the longest chain of
   pairs in order in both is kept (by patience sorting, in N log N), and each gap between two anchors is matched by
   steps 2-4 again. Its time grows with N, not with the differences, and its anchors are the distinctive lines (a
   program's `GOSUB 1000` or `DEF FN`), not the blank lines and `RETURN`s that Myers may line up for want of better.
5. **A gap with no anchor** that Myers can't match within 128 is one changed block: the two sides there have little
   in common, and saying so is what a user can act on.

Why not Myers alone: measured on the 65816 (below), Myers alone took 16 s on two 2,000-line texts with a fifth of
their lines changed, and over 4 minutes on two that share nothing. Why not anchors alone: they cost about 0.5 s more
than Myers on texts with a few differences, the usual case. The combination keeps the best of both: under 0.2 s for a
few differences, under 2 s at worst.

**Times, measured** (CPU cycles on ooe-6502's 65816 core, oocc's code at `-O`, the large model, as D-Flat is built; at
the OO-2's 10.23 MHz, no wait states counted). Two texts of 2,000 lines each, every line distinct, as a program's
lines nearly are:

| The two texts | Myers alone | **Recommended** (Myers to 128, then anchors) |
|---|---|---|
| the same | 0.03 s | **0.03 s** (the head and tail alone) |
| 10 lines changed | 0.16 s | **0.16 s** (Myers) |
| 100 lines changed | 1.6 s | **1.3 s** (0.27 s of Myers stopping, 1.0 s anchors) |
| 50 places with 1-3 lines inserted, deleted or changed | 1.4 s | **1.3 s** |
| a fifth of the lines changed | 15.8 s | **1.5 s** |
| every other line changed | 119 s | **1.7 s** |
| nothing in common | over 4 minutes | **0.7 s** (one changed block) |

**Lines to numbers, measured:** 155 cycles a byte in C (the hash, the table and the confirming compare), 200 with
blanks and case ignored. For two texts of 64 KB, D-Flat's most (`MAXTEXTLEN`, 65,000 bytes), that is **2.0 s** (2.6
ignoring blanks and case); for two programs of 10 KB, 0.3 s. The hash loop alone is 125 cycles a byte, as oocc
compiles it. **Recommended: the hash loop in the port's assembly** (`port/oo2str.s`, beside `strlen` and the line
scans moved there in 2.6.1): about a dozen instructions a byte, some 30-40 cycles (an **estimate**, by counting the
loop, not measured), which would bring the two 64 KB texts to **about 0.8 s** with the table's per-line work left in C
(also an estimate).

**Altogether** for the largest case: about 2-4 s in C, about 1-2.5 s with the assembly loop; for two programs of
10 KB, under half a second in C. For scale, EDIT took 1.3 s to load an 18 KB file in 2.5.1 (`edit.md`), so comparing
two of D-Flat's largest texts takes less than loading them did.

**Memory and the 64 KB objects:** every array is a heap object of its own, none over oocc's 65,529 bytes (Basic's
8,000-line limit gives the largest, a 16,384-slot hash table, as two 32 KB arrays). Figures in
[section 4](#memory-while-comparing).

### Ignoring blanks or case ###

**Recommended: both, as check boxes, off at first, in both programs.**

- **Ignore blanks:** spaces and tabs anywhere in a line are left out when lines are matched, so a line re-indented,
  or `PRINT A` against `PRINT  A`, counts as the same; a line of only blanks matches an empty one. Blank lines
  themselves are still lines (ignoring whole blank lines would make the two windows' line counts disagree with what
  the user sees).
- **Ignore case:** letters are matched without their case (`print` and `PRINT` the same). Characters above 127, code
  page 437's, are matched as they are.
- Both are applied when a line is hashed and confirmed, so they cost only the 45 cycles a byte measured above; lines
  equal under them are shown as the same, in their own text on each side.

### In Basic: by line number or by text ###

**Recommended: by line number, on at first, with "by text" the other choice.**

A BASIC line's number is its identity: typing a line with a number replaces that line, `MERGE` combines two programs
by number, and the user thinks "line 120 changed". So in Basic, lines with the **same number** on both sides are
paired: equal, they are the same; otherwise **changed**, as one line against one. A number on one side only is a line
only on that side. The numbers are the anchors of step 4 (a key the program gives, below), so a tidy program, its
numbers in order, is matched in one pass, about as fast as the anchors above (an estimate from them: under 1.5 s for
2,000 lines a side, besides the lines to numbers). Lines without a number (allowed while editing in Basic 2.0, until
the tidy question) are matched by text in the gaps between numbers. An untidy program's numbers that are out of order
are anchors only as far as their longest increasing chain allows; the rest are matched by text.

| | **By line number** | By text |
|---|---|---|
| Line 120 edited | one changed line, against line 120 | the same, if nothing else matches it better; Myers or the anchors may pair its old text with a like line elsewhere |
| A line moved to a new number | deleted at the old number, inserted at the new | possibly matched as unmoved text, the numbers differing |
| After `RENUM` | nearly every line changed: the numbers moved | every line differs too, by its number, unless numbers are set aside (below) |
| Speed | one pass | as for EDIT |

**By text, in Basic, sets the leading line number aside** when hashing, so two programs that differ only by a
renumbering match line for line, and the lines whose `GOTO` and `GOSUB` targets changed show as changed, which they
are. That is the choice for a renumbered copy; by line number is the choice for everything else.

**How Basic tells D-Flat:** `compare.c` takes, from the program, a key for a line (Basic's: the line's number, or
none) and a label for the check box. EDIT gives none, so the box isn't there. D-Flat knows nothing of BASIC. (As built: `CompareKeyed`, after
milestone C, [section 13](#13-the-key-for-basic-as-built-featdflat-compare-key).)

### How differences are shown ###

**Recommended: colours on the lines, and marks in the left frame.**

**Colours,** from D-Flat's 16, in the default colour scheme (the edit box's text is black on light grey, a marked block
light grey on black):

| Line | Colour |
|---|---|
| the same on both sides | as now, black on light grey |
| **only on this side** (inserted here, or deleted from the other) | black on **green** |
| **changed** (in a difference that has lines on both sides) | black on **cyan** |
| a marked block, in any of them | as now, light grey on black |

Green and cyan are among the 8 background colours the schemes already use, and black on each reads well. Red is kept
out: black on red is hard to read, and a "deleted" colour has nothing to colour, since the deleted lines aren't on
this side. In the monochrome and reverse schemes (EDIT's `-B` and `-I`), where colours don't carry, a difference's
lines take the scheme's highlight colour and the marks (below) say which kind.

**Marks in the left frame.** The window's left frame column, a line today, carries a mark on each row whose line
differs:

| Mark | Meaning |
|---|---|
| `+` | this line is only on this side |
| `*` | this line is changed |
| `^` | the other side has lines here, between this line and the one above |

The **current difference** (the one Alt+Down or Alt+Up went to, or the one the cursor is in) has its marks in reverse
(the frame's colours swapped), so the eye finds it after a jump. The status bar says "Difference 3 of 12" while the
cursor is in one, and "12 differences" elsewhere. (Basic paints its own status message, so Basic shows these itself,
as it does its line and column.)

Why marks as well as colours: they work in every scheme, show where the other side has lines this one lacks (which
no colour on this side can), and cost one cell a row that is already there. Aligning the two sides with blank filler
lines, as some diff viewers do, is **not recommended**: D-Flat's edit box shows its text's own lines, and filler
lines would have to be faked in its line table, its cursor moves, its marking and its undo, all in `CODE3`, the
fullest bank, for a view the linked scrolling below gives nearly as well.

**Where the code hooks:** `textbox.c`'s `WriteTextLine` sets each line's main colour by `SetStandardColor`; in a
compared window it asks `compare.c` for that line's colour instead (a few bytes in `CODE3`). `window.c`'s frame
painting calls `compare.c` for the left column's marks (`CODE2`). Each asks by a binary search of the list of
differences, some 1,000 cycles a line (an estimate), about 3 ms more for a window's 25 lines against the 26 ms a
scroll takes now (`dflat.md`, "Speed").

### Moving between differences ###

**Alt+Down** puts the cursor on the first line of the next difference, **Alt+Up** on the previous one's, in the
active window, scrolling it so the difference is a few rows below the top; the other window follows (below). At the
last difference Alt+Down beeps and stays (no wrapping: the count in the status bar says where the user is). Also in the
Window menu as Next difference and Previous difference.

### Scrolling together, and what ends compare ###

**The two windows scroll together, the active one leading: recommended.** Whenever the active window's top line,
its left column or its cursor's line changes (a key, the mouse, the scroll bars), the other is scrolled so that the
line matching the cursor's line is on the same screen row, and to the same left column. A line inside a difference
matches the line at the same distance into the other side's part of it, or that part's last line if it is shorter,
or, if the other side has none, the line after the place where it would be. Switching windows (Alt+F6, a click)
makes the other one lead.

This needs one check in D-Flat's `message.c` (`CODE2`): after a window's procedure has handled a message, if the
window is in a compare and its top line, left column or current line changed, `compare.c` moves the other. That is a
few cycles a message outside a compare. The other window's scroll is the cost of a scroll, about 26 ms (`dflat.md`),
so a scroll in a compare takes about twice as long as one outside it.

**While comparing, the Window menu** shows Compare again... in place of Compare..., and enables Next difference,
Previous difference, Copy to the right, Copy to the left and End compare, which are dim otherwise (D-Flat's prepare
function sets them). **Compare ends** by Window, End compare, by closing either window, or by starting a compare of
another pair. The windows keep their places and their texts; the colours and marks go.
Maximizing or minimizing one of the two doesn't end it; the colours stay, and the other follows when it can be seen.
One compare at a time: the code keeps one pair.

### Editing while comparing ###

**Recommended: editing stays in compare, and the region around each change is matched again at once.**

| | **Re-match the region (recommended)** | Re-match all | Leave compare |
|---|---|---|---|
| What the user sees | the colours follow the edit | the same | the colours go at the first key |
| Cost a step | milliseconds: the lines between the nearest unchanged lines around the change, on both sides | up to the full compare's seconds, after each step or each pause | none |
| Merging by hand | works: edit one side until the difference goes | works, slowly on large texts | the user must compare again after every change |

D-Flat already tells undo of every change, before it is made (`undo.c`'s `UndoChange`, called from every path that
changes text, [undo.md](undo.md)). `compare.c` takes the same call: it notes the lines touched, and at the end of the
event (the step undo counts) hashes only those lines again, moves the line numbers of the differences below by the
lines added or removed, and re-matches from the last unchanged line before the change to the first unchanged line
after it, on both sides. A whole-text change (Basic's sort on Save and Run and its Renumber, by `UndoSetText`; a
`SETTEXT`) is matched again whole. Re-matching a region can't see a better match far away, so **Window, Compare
again...** (the dialog, its choices kept, OK matching the same pair) matches the whole again.

### Copying a difference across ###

**Recommended: in, as its own milestone after the compare** ([section 6](#6-milestones)). It is what makes compare a
merge: two versions of a program, the good lines of each taken into one.

- **Alt+Shift+Right** replaces the right window's lines in the current difference (the one the cursor is in, or the
  last one moved to) with the left window's; **Alt+Shift+Left** the other way (Alt+Right and Alt+Left in the first
  version of this note). With the windows stacked, Right is down. Also in
  the Window menu as Copy to the right and Copy to the left. A difference with nothing on the copying side deletes the
  other side's lines; nothing on the other side inserts them at the place the `^` marks.
- **Undo:** the copy is **one step in the window that receives it**, through D-Flat's own paths (the lines selected and
  replaced within one event, which undo counts as one step), so Ctrl+Z in that window takes it back, and the
  difference reappears by the re-matching above. The window copied from doesn't change, and its history doesn't
  either. There is no step across both windows: undo is each document's own (undo.md, "Per document").
- **Read-only** (EDIT's `-R`): copying into it beeps.

Deferring it would leave compare a viewer: the user would select the lines in one window, copy, switch, find the
place, select the old lines, and paste, for each difference. It costs about 1 KB of code (an estimate).

## 3. Linked scrolling on its own ##

**Recommended: not built.** "Scroll together" for any two windows, without a compare, would keep them a fixed number of
lines apart. For two versions of one text, Compare's linked scrolling is better in every way, since it keeps matching
lines level through insertions and deletions, where a fixed offset drifts at the first one. For two unrelated texts (a
program and its notes), keeping them a fixed distance apart has no meaning to keep. Its cost would be small (some
0.5 KB, an estimate, with compare's scrolling there to share), so it can come later if the owner finds a use.

## 4. Sizes ##

### Code: which bank ###

Each figure is **added**, unless it says **in use** (what is there today). The bank's room is from EDIT's map
(`edit.md`, `dflat.md`) and Basic's (`basic-ide-2.8.md` section 7, oobasic `94acad2`).

| What | Segment | Bytes **added** | **In use** today, EDIT / Basic (of 65,536) |
|---|---|---|---|
| `compare.c`: lines to numbers, Myers, anchors | `CODE5` | **3,549**, measured (the bench's functions, compiled by oocc at the pin, `-t oodos -O`) | 11.8 KB / 12,184 (`undo.c`) |
| `compare.c`: the dialog, the list of differences, colours and marks, linked scrolling, next and previous, re-matching, End compare | `CODE5` | about 5,000-6,000 (an estimate, at the 14-17 bytes a line of C the bench and `basic.c` show) | (as above) |
| `compare.c`: copying across | `CODE5` | about 1,000 (estimate) | (as above) |
| `arrange.c`: tiling, cascade, the icon row | `CODE5` | about 1,500 (estimate, about 90 lines of C) | (as above) |
| the hash loop | `CODE` (the port's `oo2str.s`) | about 60 (estimate) | 33.0 KB / 52,313 |
| the Alt+arrow codes and labels | `CODE` (the port), `keys.c`'s table in data | about 60 | (as above) |
| `applicat.c`: the menu's slots by command, the commands, Shift+F4 | `CODE2` | about 250 (estimate) | 55.9 KB / 59,284 |
| `message.c`'s check; `window.c`'s marks | `CODE2` | about 100 (estimate) | (as above) |
| `textbox.c`'s colour; `editbox.c`'s Shift+F-keys | `CODE3` | about 80 (estimate) | 61.7 KB / 61,662 (3,874 free in each) |
| `undo.c`'s call to compare | `CODE5` | about 30 | (as above) |
| the Compare dialog, its strings | data | about 600 (estimate) | 40.4 KB / 40,597 |
| the Window menu's new items | data (the program's menu table) | about 400 (EDIT), about 400 (Basic) | (as above) |
| Basic's line-number key and its compare items | Basic's `CODE` | about 300 (estimate) | 52,313 (about 15 KB free after Basic 2.0, `basic-ide-2.8.md`) |

**After it:** `CODE5` about 23.3 KB in use in EDIT and 23.7 KB in Basic, some **41 KB free** in each. `CODE2` and
`CODE3` grow by a few hundred bytes and under 100: `CODE3` keeps about 3.8 KB free in both programs, `CODE2` about
7.7 KB in EDIT and 5.9 KB in Basic. Basic's own banks: its `CODE` takes about 0.3 KB of the 15 KB Basic 2.0 leaves; the
data segment about 1 KB of the some 19 KB Basic 2.0 leaves (45.9 KB in use after it).

**Why `CODE5`:** it is D-Flat's own segment (`undo.c` there), with room in both programs, and new code in it costs the
card its bytes and memory only its own pages. Basic's banks are what is getting full (its `CODE` at 52 KB today,
`CODE3` with 3.9 KB): nothing of compare goes in them but the few hundred bytes of hooks and Basic's key. Basic 2.0
puts its own new code in `CODE6`; D-Flat stays out of that, so the two never compete.

**On the card:** `COMMAND.816` grows by about 13 KB in each program (code and its relocations, about 13% more), and
each help file by some 3-5 KB of pages (Window's new items, the Compare dialog, a "Comparing" topic).

### Memory while comparing ###

The heap (OODOS's memory, banks 3 on; a program has about 15 MB), for two 64 KB texts of 2,000 lines each:

| What | **Added** | Kept |
|---|---|---|
| each line's number, both sides | 8 KB (2 bytes a line) | while comparing (re-matching uses it) |
| each line's hash, both sides | 8 KB | while comparing (an edited line is hashed alone) |
| the list of differences | 8 bytes a difference: under 1 KB usually, 8 KB at the worst (1,000) | while comparing |
| the hash table | 32 KB (8,192 slots of 4 bytes) | during a full compare only |
| the anchors: counts and places by line number, the pairs and piles | about 32 KB | during a full compare only |
| Myers's two arrays | about 0.5 KB (to 64 steps) | during a full compare only |
| the compare's own state, the dialog's choices | about 100 bytes | while comparing; the choices for the session |

So about **17-25 KB kept** and about **33 KB more at the moment of a full compare** (the table, then the anchors' arrays, one after the other), freed after. **In use already:**
each text (up to 65,000 bytes), its line table (2 bytes a line), its undo log (up to 65,529 bytes), as now; nothing of
theirs is copied. At Basic's 8,000-line limit the per-line arrays are four times as large (about 70 KB kept, some
130 KB more during a full compare, in objects of at most 32 KB). Nothing is added while not comparing but the code.

Arranging adds no memory.

### How the figures were measured ###

A scratch bench in C (not committed): the line hash with and without blanks and case, the hash table with the
confirming compare, the linear-space Myers with a step limit, and the anchors with their longest chain and the gaps
matched again, written as `compare.c` would have them (static arrays, indexes rather than pointers, oocc's limits
kept). Compiled by oocc at the pin (`cl65 -O --data-model large`), linked for run816 (oocc's runner, on ooe-6502's
65816 core, at the commit oocc pins), and timed by run816's count of cycles, each phase against the same run doing
nothing but its setup.

- **Lines to numbers:** 1,000 BASIC-like lines (29,336 bytes) hashed as one side and again as the other (every line
  then confirmed equal), 58,672 bytes in all: 7,359,091 cycles for the hash alone, 9,108,912 with the table, 11,756,528
  ignoring blanks and case. Scaled to two 64 KB texts.
- **Matching:** two sequences of 2,000 line numbers, every line distinct, changed as the table says (random places,
  one seed). Cycles, from which the times: Myers alone 0.29 M (the same), 1.59 M (10 changed), 16.6 M (100), 14.4 M
  (50 places), 161.6 M (a fifth), 1,215 M (every other line), and for nothing in common 2,532 M in a first version
  with no step limit; Myers stopping at 64 steps, 2.71 M (at 128, 10.2 M; at 256, 39.9 M); the anchors 0.38 M,
  6.63 M, 10.2 M, 10.7 M, 12.1 M, 14.1 M and 4.0 M.
- **Code size:** the bench's matching functions alone, compiled for OODOS (`cl65 -t oodos -O -c`): 3,549 bytes of
  `CODE`.

What isn't measured: the assembly hash loop, the display hooks, re-matching a region, and everything else marked as
an estimate. A measurement, reported, not pinned.

## 5. Tests ##

**Headless,** in the suites that drive these programs:

- **A host test of the matching** (in `test_oo2_dflat`, built for the host from `compare.c` as undo's is from `undo.c`): seeded random pairs of texts; the differences, applied
  to the first, give the second, line for line; on small cases the count of differing lines is the fewest, against a
  plain table method; with blanks and case ignored, the lines matched are equal under the rule; by key (numbers), equal
  numbers are paired. The seed printed.
- **`test_oo2_dflat`, EDIT:** two, three and five windows tiled side by side and stacked, and cascaded, by the menu
  and by Shift+F4 (each window's frame corners on the screen); a minimized window stays an icon and the tiles stop
  above it; two icons and a third don't overlap; a maximized window restored and tiled. Compare of two files with a
  line changed, one inserted and one deleted: the cells' colours and the frame's marks; Alt+Down and Alt+Up and the
  status bar's count; scrolling one scrolls the other to the matching line; ignore case; a line typed in a difference
  that makes it equal: its colour goes; Alt+Shift+Right copies, Ctrl+Z in that window brings the difference back; End
  compare; closing one window ends it. Shift+F4 with a block marked leaves the block.
- **oobasic's `ob_ide`:** two programs by line number: line 120 changed shows one changed line against 120; a line only
  in one; by text with a renumbered copy, the lines matched; Basic's status bar's count.

**In the Mac app (oocs `docs/releases.md`, step 6):** Shift+F4, Option with each arrow reaching the machine as Alt with
it, the mouse scrolling a compared window; each timed against a key's limit. Then the owner tries it.

## 6. Milestones ##

Each ends with a candidate the owner tries (oocs `docs/releases.md`, step 0: a card on the assets site's candidates
folder with what to try, run first in the real Mac app); the next starts after the owner has tried it, and the merge is
on the owner's word.

| # | Branch | What | Repo | Candidate |
|---|---|---|---|---|
| A | `feat/dflat-arrange` | `arrange.c`; the Window menu's slots by command; Tile side by side, stacked, Cascade; the icon row (the overlap mended); Shift+F4 and the edit box's Shift+F-keys; EDIT's items and help; `dflat.md`, `edit.md`, the user's guide's EDIT chapter | oodos | EDIT: open four files, tile them each way |
| B | `feat/dflat-compare` | `compare.c` (matching, the dialog, colours, marks, linked scrolling, next and previous, re-matching, End compare); the hash loop in `oo2str.s`; the Alt+arrow codes; EDIT's items and help; the host test | oodos | EDIT: compare two versions of a file, edit one, step through the differences |
| C | `feat/dflat-merge` | copying across with Alt+Shift+Right and Alt+Shift+Left (the owner, 2026-12-12), Undo; EDIT's items and help | oodos | EDIT: merge two versions into one |
| D | `feat/ide-compare` | Basic: the Window menu's arrange and compare items, the line-number key, its status bar's count, help | oobasic, after its `OODOS_PIN` moves to an oodos with A-C and the line-key hook (`CompareKeyed`, the count for the program: [section 13](#13-the-key-for-basic-as-built-featdflat-compare-key)) | Basic: compare two programs by number and by text, merge them |

**With Basic 2.0's five milestones** (`basic-ide-2.8.md`, section 5): A can be built in oodos while Basic's milestone 1
(several programs) is built, both after OODOS 2.7's release. B and C follow in oodos. D needs Basic's milestone 1 (it
compares Basic's windows) and oodos with A-C under Basic's pin; it can go in any order with Basic's 2-4, which depend
only on 1, and must come **before Basic's 5**, which moves oodos's `OOBASIC_PIN` and names the version. If D isn't
ready by then, Basic 2.0 can ship with arrange alone (its menu items, at no cost of Basic's own) and take compare at
its next pin. B is the first usable compare, so it is where the owner first sees it (oocs `docs/releases.md`: anything
new is seen at its first usable milestone).

B and C could be one branch; two keep the first candidate smaller and let the owner judge the view before the merge.

## 7. Licence ##

- **D-Flat (`oodos2/dflat`, MIT):** `arrange.c` and `compare.c` are new files of ours, MIT, as the port's are; the
  hooks in `applicat.c`, `message.c`, `window.c`, `textbox.c`, `editbox.c` and `undo.c`, the commands in
  `commands.h`, and the port's codes (`keys.h`, `keys.c`, `port/oo2input.c`, `port/oo2str.s`) are the port's changes,
  marked as the others are. All of the compare's logic is here.
- **EDIT (`oodos2/edit`, GPL v2):** only its menu table's items (`menus.c`) and its help pages (`edit.txt`), marked as
  the port's changes. No compare logic in EDIT, so none of it becomes GPL-only.
- **Basic (oobasic, MIT):** its menu items, its line-number key and status message, its help pages, in `basic.c`
  and `help.txt`.
- **Our own words and code.** The methods are published algorithms, used from what they do (Myers's paper; the
  patience method's idea of unique lines as anchors), written here from that meaning. No code is taken from any diff
  program (GNU diff's is GPL, git's xdiff LGPL), and no text from any third-party manual. The help pages are written
  new.

## 8. Found on the way ##

Not changed by this note; each is mended in milestone A if a look on the machine confirms it:

- **Shift+F2 to Shift+F10 delete a marked block** in the edit box (by reading `editbox.c`, not tried): the edit box
  passes F1-F10 up but not their Shift forms, so `DoKeyStroke` deletes a marked block before `KeyTyped` drops the key.
  The same change that lets Shift+F4 through mends it.
- **A third minimized window's icon lies on the second's** (by reading `normal.c`'s `PositionIcon`, not tried): it
  moves past the first icon it finds in the place it wants, then stops looking, so the place it moves to is never
  checked. The icon row of section 1 replaces it.

## 9. Questions for the owner ##

1. **Arrange:** Tile side by side, Tile stacked and Cascade in D-Flat (`arrange.c` in `CODE5`, the Window menu's slots
   found by command in `applicat.c`), for EDIT and Basic, one-shot, the grid of section 1? *Recommended: yes.*
2. **Minimized and maximized:** minimized windows stay icons, lined up along the bottom, the tiles above them;
   maximized ones restored and placed; new windows still open maximized? *Recommended: yes.*
3. **Keys for arranging:** Shift+F4 tiles side by side and, again, stacked; Cascade and Tile stacked by the menu
   only; the edit box passes Shift+F2-F10 up? *Recommended: yes.*
4. **Compare's command:** Window, Compare..., with another window or a file opened as an ordinary window, the two then
   tiled side by side? *Recommended: yes.*
5. **The matching:** lines to numbers, Myers up to 128 differing lines, then unique-line anchors with Myers in the
   gaps, a gap too far apart one changed block; the hash loop in the port's assembly? *Recommended: yes.*
6. **Options:** Ignore blanks and Ignore case in both programs; in Basic, Match lines by number on at first, and by
   text with the leading number set aside? *Recommended: yes.*
7. **Showing differences:** green and cyan lines, `+`, `*` and `^` in the left frame, the current difference's marks
   reversed, no filler lines? *Recommended: yes.*
8. **Keys for comparing:** Alt+Down and Alt+Up for next and previous, Alt+Right and Alt+Left to copy across, the port
   giving Alt with the arrows codes of their own? *Recommended: yes; F9 and Shift+F9 instead only if the Mac app can't
   pass Option with the arrows.*
9. **Scrolling together and ending:** the active window leading, lines and columns; End compare, closing either
   window, or a new compare ends it? *Recommended: yes.*
10. **Editing while comparing:** stays in compare, the region around each change matched again, Compare again for the
    whole? *Recommended: yes.*
11. **Copying across:** in, as milestone C, one Undo step in the window that receives it? *Recommended: yes.*
12. **Linked scrolling on its own:** not built? *Recommended: not built.*
13. **Code and memory:** `compare.c` and `arrange.c` in `CODE5` (about 11 KB), hooks of a few hundred bytes in the full
    banks, about 17-25 KB of heap kept while comparing? *Recommended: yes.*
14. **Milestones:** A, B and C in oodos for OODOS 2.8, each with an EDIT candidate; D in oobasic after Basic's
    milestone 1 and before its 5? *Recommended: yes.*
15. **Found on the way** (section 8): mended in milestone A after a look on the machine? *Recommended: yes.*

### The owner's answers (2026-12-11) ###

The owner took every recommendation above as the answer: questions 1-11 and 13-15 yes as recommended, and question 12
(linked scrolling on its own) not built. The work is in OODOS 2.8, by the milestones of section 6, each ending with a
candidate the owner tries before the next starts.

## 10. Milestone A, as built (`feat/dflat-arrange`) ##

Section 1 as designed, in D-Flat ([dflat.md](dflat.md#arranging-windows-oodos-28) has the code, the tests and the
sizes), with these choices made in the building, for the owner to judge at the candidate:

- **One window:** Tile side by side, Tile stacked and Cascade are dim in the menu with fewer than two document windows
  (minimized ones count), and Shift+F4 then beeps and changes nothing. Section 1's table gives one window the whole
  client area, unmaximized; with a single window that is only a smaller maximize, so the commands wait for a second.
- **Cascade's letter is A** (`C~ascade`), not C: D-Flat takes a menu's letters first come first served, so `~Cascade`
  above Close all would have taken Close all's C.
- **Shift+F4 toggles only as a key:** chosen from the menu, Tile side by side is always side by side; Shift+F4 pressed
  while the Window menu is open is the menu's shortcut, so side by side too.
- **Cascade gives each window a shadow** (both programs make their document windows with one), and tiling takes it
  away, as section 1 says.
- **Sizes:** `arrange.c` is 6,722 bytes of `CODE5`, not the 1,500 guessed; the hooks in `CODE2` 443 bytes, not 250.
  Both banks keep the room section 4 counts on for compare.

## 11. Milestone B, as built (`feat/dflat-compare`) ##

Section 2 as designed, without copying across (milestone C) and without Basic (D), in D-Flat
([dflat.md](dflat.md#comparing-two-windows-oodos-28) has the code, the tests, the sizes and the times). Choices made in
the building, for the owner to judge at the candidate:

- **Keys:** Alt+Down and Alt+Up, as decided (question 8), in the Window menu as Next difference and Previous
  difference. Alt+Left and Alt+Right have their codes from the port, for milestone C, and do nothing yet.
- **One window:** Compare... is enabled with one window, since its dialog's File... opens the second; Next, Previous
  and End compare are dim except while comparing. While comparing, the first item reads Compare again....
- **The dialog's first choice:** while comparing, the window being compared with; otherwise the window after the
  active one in the Window menu's list (after the last, the first). File... is File, Open's own dialog; the window it
  opens is compared at once, and Cancel there compares nothing.
- **Which is left:** the window Compare was chosen from, as section 2 says; it keeps the focus.
- **Next and Previous** put the cursor on the difference's first line, three rows below the window's top (less near
  the text's end), in column 1. For a difference with lines only on the other side, that is the line below the `^`.
  They work from the window the cursor is in, and the other follows. At either end they beep and stay.
- **Following:** the other window takes the leader's row for the matching line and the leader's left column, and its
  cursor goes to that line too (so switching windows starts from the same place). When the leader's cursor is out of
  sight (scrolled by the scroll bar), its top line is matched instead.
- **Colours in the other schemes:** monochrome (`-B`) shows a difference's lines in bright text, reverse (`-I`) on a
  bright ground; the marks say which kind.
- **Ignore blanks** leaves out spaces, tabs and D-Flat's two tab marks (EDIT's expanded tabs); Ignore case folds
  `a`-`z` only, as section 2 says.
- **What's kept:** each line's hash only, not its number (section 4 counted both): a region is numbered again when it
  is matched, which costs little and saves 2 bytes a line.
- **Myers's form:** forward, keeping each step's diagonals for the way back (16.8 KB at 128 steps), not the
  linear-space form; the same differences within 128, simpler code.
- **The limit:** past 8,000 lines on either side (Basic's limit, which sizes the arrays) Compare says so and doesn't
  start; EDIT's texts stop well short of it.
- **Alike after an edit:** a region matched again can mark more lines than a whole compare would (it can't see a better
  match beyond the unchanged lines around it). The random test says how often (on its small, repetitive texts, after
  about a third of the edits; on texts of distinct lines, seldom). Compare again matches the whole.

**Sizes:** `compare.c` is 20,757 bytes of `CODE5` (section 4 guessed about 9,000-10,000 with copying), leaving
24,820 free in EDIT; `COMMAND.816` grows by 30,142 bytes (guessed 13 KB). The hooks in the full banks are as guessed:
138 bytes in `CODE2`, 33 in `CODE3`.

**Times:** from OK to the count shown, 1.5 s for two 2,000-line texts with 10 lines changed, 3.0 s with 100, 2.7 s
with every other line, 3.3 s for two of 61,440 bytes (section 2 estimated the matching alone at 0.16 s, 1.3 s and
1.7 s; the figures here include hashing, tiling and drawing both windows, about 1 s of each).

**Found on the way:** **EDIT loads only the first 61,440 bytes of a larger file** (`edit.c`'s `LoadWhole` asks for
4 KB more than `LOAD_MAX`, 65,520, allows, and stops), saying nothing, though it accepts files to 64,000 bytes: a file
of 61,441-64,000 bytes is cut short, and saved so. Seen on the emulator with a 64,000-byte file; not changed here.
Fixed for 2.8 ([edit.md](edit.md), "What the port changed").

## 12. Milestone C, as built (`feat/dflat-merge`) ##

Section 2's "Copying a difference across", in D-Flat (`compare.c`'s `copyacross`; [dflat.md](dflat.md#copying-a-difference-across-oodos-28)
has the code, the tests and the sizes), with the owner's change of keys and these choices made in the building:

- **Keys** (the owner, 2026-12-12): **Alt+Shift+Right** copies the current difference from the left window to the
  right, **Alt+Shift+Left** from the right to the left; Window, Copy to the right and Copy to the left (between
  Previous difference and End compare). The port gives Alt and Shift with Left and Right codes of their own
  (`ALT_SHIFT_LEFT`, `ALT_SHIFT_RIGHT`, from values no key gives); Alt+Right and Alt+Left keep the codes milestone B
  gave them, and nothing takes them.
- **How the keys arrive:** on the OO-2's own USB keyboard as Alt+Shift+Right and Left (the port reads the USB
  modifiers; tested on the emulator's USB keyboard), and on the web page on Windows and Linux the same (it sends Alt,
  Shift and the arrow as they are and keeps the browser from acting on them; by reading `usb-keyboard.ts` and
  `main.ts`, not tried; on Windows with two input languages, Alt+Shift is also the system's key for switching them). **In
  the Mac app, and on the web page on a Mac, Option+Shift+Left and Right don't reach the machine as Alt+Shift**: with
  Settings ▸ Keyboard's Option-arrows on (the default) the app sends Option with Left and Right as Ctrl with them, and
  passes Shift through, so the machine gets Ctrl+Shift+Left and Right, which select a word in EDIT (seen in the real
  Mac app; the web page's code does the same, by reading, and has no switch). With the two switches off, Option+Shift
  with the arrows arrives as Alt+Shift with them, and copies (seen in the real Mac app). Option+Up and Down aren't
  mapped, so Next and Previous difference work on a Mac as they are. Until ooe-6502 changes, a Mac user copies by the
  Window menu; the User's Guide says so. The smallest change there, for the owner to decide: Option with Shift and
  Left or Right passed to the machine as Alt+Shift with the arrow, not turned into Ctrl+Shift (in the Mac app,
  `ArrowKeyMap.press` in `apps/mac/Kit/CommandKeys.swift` skipping the Option chords when Shift is held; on the web
  page, `arrowPress` in `apps/web/ui/src/crt/usb-keyboard.ts` returning null for Alt with Shift). What a Mac user
  gives up by it: Option+Shift+Left and Right selecting a word (Ctrl+Shift with the arrows), which has no other Mac
  key.
- **Which side is right:** the window further right on the screen, or, with the two level (stacked, or both maximized),
  the lower one; with both at the same place, the window Compare was chosen from is left. By the windows' places, not
  the order Compare gave them, so it stays true after the user tiles the two again (Tile stacked puts the active one on
  top).
- **The current difference:** the one the cursor is in, in the window with the focus, or the one Next or Previous
  difference went to; elsewhere both keys beep, as they do outside a compare (their menu items are dim then).
- **The copy** replaces the receiving window's lines in the difference with the other's, as one change through
  `UndoChange`, so Undo in that window takes it back in one step and the compare matches the region again after the
  event, as for any edit. A copy at the end of a text whose last line has no LF puts one before the lines; a last line
  without an LF copied into the middle of a text gets one. The receiving window's marked block is let go, and its
  cursor goes to the lines' place (its partner follows, as in any compare). Into a read-only window (EDIT's `-R`), or
  one the lines would take past its limit: a beep, and nothing changes.
- **Found in the building, and mended:** Shift let go before Alt, after Alt+Shift+Right, opened the menu bar, as a tap
  of Alt does: D-Flat noted Alt as newly pressed at every change of the shift keys while Alt was held (`message.c`) and
  again when the application window took the change (`applicat.c`). Now it is noted only when Alt goes down. Alt alone,
  pressed and let go, still opens the menu bar.
- **The Window menu** now has 25 items in EDIT: `MAXSELECTIONS` is 26 (milestone B's 24 had no room for the two, with
  Close all's separator and the eleven window slots).

**Sizes:** the copying is 2,380 bytes of `CODE5` (section 4 guessed about 1,000), leaving 22,440 free in EDIT; the
hooks 34 bytes of `CODE2` (the Alt fix in `message.c` and `applicat.c`, the commands' cases), 28 of `CODE` (the port's
codes), `CODE3` unchanged; the data bank 1,005 bytes more (most of it `MAXSELECTIONS`' two more slots in every menu
table). `COMMAND.816` grows by 3,659 bytes, `EDIT.HLP` by 1,224.

## 13. The key for Basic, as built (`feat/dflat-compare-key`) ##

Found when milestone D began in oobasic: milestone B built neither section 2's key for a line nor a way for Basic to
show the count itself (`CompareStatus` cut Basic's status text to 50 characters, losing its line and column). Both
are D-Flat's, so they came first, on their own branch ([dflat.md](dflat.md#comparing-by-a-programs-key-oodos-28) has the
code, the tests and the sizes):

- **`CompareKeyed(key, label)`**: the program's key for a line (or none) and the characters it takes, and the label of
  the dialog's box. The box (`ID_COMPAREKEY`) shows only with a key, on at first, kept for the session: on, lines
  are paired by key first (`CF_KEY`), as section 2 says; off, by text with the key's characters set aside
  (`CF_SKIPKEY`). EDIT gives none and is unchanged.
- **`CompareWhere(wnd, &count)`** and **`CompareOwnStatus`**: the current difference and the count for a program that
  lays out its status line itself; with the switch set, `CompareStatus` adds nothing.
- **One thing section 2 says that the marks can't:** "a number on one side only is a line only on that side". A
  difference is a block between alike lines, so a line only on one side next to a changed line, or next to a line only
  on the other side, joins it in one block marked changed (`*`) on both sides. Showing them apart would need blocks
  that touch, which the stepping, the following and the copying all assume never happen; not done.

**Sizes:** `CODE5` 2,630 bytes more in EDIT (section 4 guessed Basic's key at about 300 bytes of Basic's own: the
pairing by key is D-Flat's, 2.6 KB), the data bank 28; `COMMAND.816` 3,180 more.
