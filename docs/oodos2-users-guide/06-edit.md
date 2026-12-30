# 6. EDIT

The text editor on the OO-2's card, from OODOS 2.5: **Edit 1.0**, a full-screen editor with menus, several files open
at once, the keyboard and the mouse. It is OODOS's own fork of FreeDOS Edit 0.7d, built on Al Stevens's D-Flat window
library. It is under the GNU GPL, version 2, not the MIT licence of the rest of the system: `COPYING.TXT` and `README.TXT` in its bundle say so,
and where its source is. The port's design record is [hw/future/edit.md](https://github.com/jeffersonjhunt/oodos/blob/b24731b2773670b734373f4edb2f18006764bd3b/hw/future/edit.md).

## Starting and leaving it

EDIT is a bundle, `EDIT.APP`, in `SYSTEM:/Applications` (from OODOS 2.18; `SYSTEM:/System/Commands` until then),
which the card's `PATH` names, so it runs by name from any folder:

```
SYSTEM:/> EDIT
SYSTEM:/> EDIT notes.txt
SYSTEM:/Docs> EDIT /Docs/letter.txt
SYSTEM:/> EDIT WORK:/plan.txt -R
```

- **With no file,** it opens an empty window, "Untitled".
- **With a file,** it opens it, each in a window of its own if more than one is named. A name is looked for in the
  current folder; a path may start from the volume's root (`/Docs/letter.txt`) or name a volume (`WORK:/plan.txt`).
  A file that isn't there is made when you first save it. There are no wildcards: `*` and `?` are part of a name.
- **Alt+X**, or File, Exit, ends it. If a window holds changes not yet saved, EDIT asks first whether to save them.
  The shell's screen comes back as it was.

## Switches

A switch starts with `-`, in either case, and may come before or after the files. A word starting with `/` is always a
path, never a switch.

| Switch | What it does |
|---|---|
| `-R` | Opens the files read-only: the title says "(viewer mode)", the status line shows `R`, and typing changes nothing. |
| `-B` | Black, white and grey only, for a monochrome screen. |
| `-I` | The colours reversed. |
| `-H` | Nothing on the OO-2: the screen is the terminal's size (below). |
| `-?` | Prints how to start EDIT on the console, and ends. |

## The screen

The top line is the title, "Edit 1.0"; below it, the menu bar: **File**, **Edit**, **Search**, **Options**, **Window** and
**Help**. Each file is in a window of its own, with its name in its title. The bottom line is the status line: the
cursor's line and column, `INS` or `OVER` for insert or overtype, and `*` while the window holds unsaved changes. While
EDIT is busy, opening a file, the status line says "Loading..." and the mouse's pointer is an hourglass. The text
cursor blinks, in the colour of the text under it: a block in insert, an underline in overtype. From OODOS 2.13 the
video card draws the cursor and the mouse's pointer itself: the cursor in the colours of the text under it swapped, so
the character under a block stays readable, and the pointer in front of everything on the screen.

From OODOS 2.12 EDIT's screen is the terminal's, the size the terminal is: 80 x 30 with an 8x16 font, more with a
smaller one (106 x 43 with Gohufont 6x11, 80 x 36 with an 8x13). It needs 80 x 30 at least, and says so if the screen
is smaller. On COM1 (from OODOS 2.14, [chapter 1](01-starting.md#the-boot)) it is the size of the terminal there, 80
x 24 at least, which it asks as it starts and again on Ctrl+L. EDIT draws on the terminal's second screen, so the
lines at the prompt are there again as they were when it ends. When the size changes while EDIT runs (a font chosen in Options, Display), its windows are laid out again at
the new size: a window that filled the screen fills it still, and one that would fall off it is moved back on.

A menu opens with **Alt** and its underlined letter (Alt+F for File), with **F10** and the arrow keys, or with a click
on its name; an item runs by its letter, by Enter, or by a click. **Escape** closes a menu or a dialog. In a dialog,
**Tab** moves between its fields and buttons.

## The menus, in brief

- **File:** New (Ctrl+N), a new empty window; Open (Ctrl+O), a dialog listing the current folder's files and folders and
  the mounted volumes, to move between them and choose a file; Save (Ctrl+S); Save as, the same dialog, for a new name
  or place; Close, the window; Exit (Alt+X).
- **Edit:** Undo (Ctrl+Z) and Redo (Ctrl+Y), below; Cut (Ctrl+X), Copy (Ctrl+C) and Paste (Ctrl+V); Clear and Delete, the marked text; Paragraph
  (Alt+P), the paragraph's lines joined and broken again to fit the window.
- **Search:** Find (Ctrl+F), Next (F3), and Replace, which asks before each change; below.
- **Options:** Insert (or the Insert key) turns overtype on and off; Wrap, Off, Soft or Hard (below); Tabs, their
  width; Display, the screen's colours and its font (below); Save options, below.
- **Window:** Tile side by side (Shift+F4), Tile stacked and Cascade, which arrange the open windows (below); Compare,
  Next difference (Alt+Down), Previous difference (Alt+Up), Copy to the right (Alt+Shift+Right), Copy to the left
  (Alt+Shift+Left) and End compare, which compare two of them and merge them (below); Close all; then the open
  windows, to choose one.
- **Help:** help on EDIT's keys and menus, read from `EDIT.HLP` in its bundle, and About: Edit 1.0, where it came
  from, and its licence.

## Text and the clipboard

Text is marked by holding **Shift** while moving the cursor (Shift+End marks to the line's end), or by dragging the
mouse with its button held. Shift with a cursor key again, with the cursor at either end of the marked text, makes the
mark longer or shorter from there, whether or not Shift was let go between. Cut and Copy put the marked text on the
clipboard, and Paste puts it at the cursor, in the same window or another. A click in the text moves the cursor there.

## Wrapping long lines

**Options, Wrap** says what EDIT does with a line longer than the window is wide. It is one of three, for every window,
and starts **Off** until you save another choice:

- **Off:** each line of the file is one row; the window scrolls sideways to show a long line's end.
- **Soft:** a long line is shown folded over as many rows as it needs, broken after the last space that fits (a word
  longer than a row is cut at the edge). A `»` in the window's last column, just inside the scroll bar, marks each row that goes on below. The file
  isn't changed: the line is saved as one line. Line and Col on the status line are the file's; Up and Down move a row
  on the screen; Home and End go to the row's start and end, and pressed again to the line's. A marked block, Cut,
  Copy, Paste, Find and Replace work on the file's text across the folds. Comparing two windows with Soft on keeps
  their lines level: where one side's line takes more rows, the other side has blank rows beside it.
- **Hard:** Word wrap, as it was: typing past the window's edge moves the word that doesn't fit to a new line, and that
  line end is put in the file and saved with it.

The status line's right end says `Wrap: soft` or `Wrap: hard` while one is on.

## Find and Replace

Find looks for its text from the cursor. Its dialog and Replace's have **Wrap around**, on at first: a search that
reaches the end of the text goes on from the top, as far as where it began, and the status bar says "Search wrapped to
the top" when what it found is above where it began. Text that isn't anywhere gives "No match found". Next (F3) looks
for the same text again, wrapping the same way. With **Match upper/lower case**, the case must match too. Wrap around is
kept as you leave it, for both dialogs, until EDIT ends. What Find finds is marked, with the cursor at its start, so
Shift with a cursor key makes that mark longer or shorter; an arrow without Shift unmarks it first.

Replace asks before each change, one match at a time (F3 for the next). With **Replace every match** it changes them
all at once: with Wrap around on, every match in the text, from the cursor round to it again, and one Undo takes them
all back. What a replacement puts in is never searched again, so replacing "a" by "aa" changes each "a" once. With
Wrap around off, Find and Replace look only from the cursor to the end, as before.

## Undo and Redo

**Ctrl+Z** (or Alt+Backspace) takes back the last change, and again the one before it, and so on; **Ctrl+Y** (or
Shift+Alt+Backspace) makes it again. Typing goes back a word at a time; a run of Backspace or Del, a cut, a paste, or a
Replace of every match goes back in one step. The cursor and any marked text go back to where they were. Each window
keeps its own changes, up to 1,000 or about 64 KB of them, letting the oldest go past that. Saving keeps them: undone
back to what was saved, the window shows as unchanged (no `*`). On the Mac, ⌘Z and ⇧⌘Z (or ⌘Y) are Ctrl+Z and Ctrl+Y.
A new change ends what there is to redo.

## Arranging windows

Each file opens in a window that fills EDIT's screen, over the ones before it. The Window menu's first three items lay
them out once, so that several can be seen together:

- **Tile side by side** (**Shift+F4**) puts the windows next to one another: two or three in columns, four two by two,
  and more in a grid three across, up to twelve. The window you were in comes first, at the top left; the others
  follow from front to back. Pressed again while the windows are side by side, Shift+F4 stacks them.
- **Tile stacked** puts them one above another, each as wide as the screen: two or three in rows, five or six in two
  columns. With four, or seven or more, it tiles as side by side does.
- **Cascade** makes the windows one size and lays them over one another, each a row lower and two columns to the right
  of the one behind, with the window you were in at the front, so that every title shows.

They need two windows or more, and are dim in the menu otherwise. A minimized window stays an icon: the icons line up
along the bottom of the screen, from the right, and the tiles go above them. No tile is made smaller than 24 columns
by 4 rows of text, so past that, or past twelve windows, the rest stay behind the tiles. A window opened afterwards
fills the screen as usual; choose the command again to take it in. Maximizing a tiled window and restoring it puts it
back in its tile.

## Comparing two files

**Window, Compare...** compares the window you are in with another, line by line. Its dialog lists the other open
windows (choose one and OK), or **File...** opens a file to compare with. **Ignore blanks** treats lines that differ
only in their spaces and tabs as the same; **Ignore case**, lines that differ only in capitals.

The two windows go side by side, yours on the left, and the lines that differ are coloured and marked in the window's
left edge:

- `*`, cyan: a changed line, with its partner on the other side;
- `+`, green: a line only in this window;
- `^`: the other window has lines here, just above this one, that this one lacks.

The status bar says how many differences there are, or "Difference 2 of 5" while the cursor is in one.
**Alt+Down** goes to the next difference and **Alt+Up** to the previous one, a few rows below the top of the window,
with its marks shown reversed. The other window scrolls with the one you are in, so matching lines stay level.

You can edit either file while comparing: the marks follow each change. Undo takes a change back, its marks too.

**Copy to the right** (Alt+Shift+Right) makes the difference the cursor is in alike by putting the left window's
lines in place of the right window's; **Copy to the left** (Alt+Shift+Left) does it the other way. Where one side has
no lines (its `^`), the other side's are deleted, or put in at the `^`. With the windows one above the other, right is
the lower one. Only the window that receives the lines changes, and Undo in that window takes the whole copy back.
Into a file opened with `-R`, nothing is copied (EDIT beeps). Copying difference by difference, and saving, merges two
versions of a file into one. In the Mac app and the web page on a Mac, Option with Shift and Left or Right is Alt with
Shift and the arrow, so it copies too; if the Mac app's Settings, Keyboard has it select a word instead (Ctrl with Shift
and the arrow), use the Window menu's items.
**Compare again...** compares the two afresh (or another pair, or with other choices), and **End compare**, or closing
either window, stops. Each file may have up to 8,000 lines. Two files with many differences are matched by their
distinctive lines first, which is quick but can mark a few more lines than strictly differ.

## Saving

Save writes the window's file where it came from; Save as asks for a name. Every line, the last one too, is written
with CR LF at its end, as OODOS's text files and OOBASIC's have them; a file read with LF alone is written back with CR
LF. If the file can't be written (the volume is full, say), EDIT says so.

## Where its settings are kept

**Options, Display** chooses the colours (Color, Mono or Reverse) and the screen's **Font**: the list holds the
console's font first, marked `(console)`, then each installed font, a family's each size (`Gohufont 6x11`, `Spleen
8x16`), as `FONT` lists them. OK shows the font at once, and the screen takes the size the font gives it; a font
whose cell would leave it smaller than 80 x 30 is refused, and the font stays as it was. The console's entry follows
the console: a font set by `FONT` at the prompt shows in EDIT too. The font is the terminal's while EDIT runs; when
EDIT ends the console's font comes back (if EDIT is stopped by KILL instead, the font it chose stays, and `FONT`
sets another).

**Options, Save options** writes EDIT's settings (insert or overtype, wrap, tabs, the colours) to `Edit.cfg` in its
bundle, and the font to `OPTIONS.TXT` beside it (a line `FONT=Spleen 8x16`, or `FONT=` for the console's), and EDIT
reads them each time it starts. If the font saved has since been removed, or its file is spoilt, EDIT starts in the
console's font. The bundle is the one EDIT was run from, however it was named and whatever the current folder
(from OODOS 2.16): `SYSTEM:/Applications/EDIT.APP` for `EDIT` typed in a folder with no `EDIT.APP` of its own. A
copy of the bundle in a folder of your own therefore keeps settings of its own, whether it is run by name from that
folder or by its path from anywhere.

## What isn't there

Printing, a DOS shell, the calendar and the ASCII table of FreeDOS Edit, and its upper case, lower case and word count
of a marked block. Wildcards in names. On DOS, `-H` gave 43 or 50 lines.
