# 7. BASIC, the IDE

From OODOS 2.8 the card has **Basic 2.0**, an environment for writing programs in [OOBASIC](05-oobasic.md): a
full-screen editor with menus, the keyboard and the mouse, as in [EDIT](06-edit.md), that holds several programs at
once, runs one with one key and, when it stops on an error, puts the cursor on the line that failed. It uses OOBASIC
itself to run the program, so a program behaves there just as it does at OOBASIC's own prompt. Its source and its
tests are the oobasic repository's, with OOBASIC's. OODOS 2.7 had Basic 1.0, with one program in one window.

## Starting and leaving it

BASIC is a bundle, `BASIC.APP`, in `SYSTEM:/Applications` (from OODOS 2.18; until then in `SYSTEM:/System/Commands`,
beside `OOBASIC.816`, which stays there), which the card's `PATH` names, so it runs by name from any folder:

```
SYSTEM:/> BASIC
SYSTEM:/> BASIC /Documents/Demos/FIB.BAS
SYSTEM:/Work> BASIC GAME.BAS TUNE.BAS
```

- **With no name,** it opens an empty program, "Untitled".
- **With names,** it opens each program in a window of its own, the last one in front. A name is looked for in the
  current folder; a path may start from the volume's root or name a volume, as for any command.
- **Alt+X**, or File, Exit, ends it. For each program that has changed since it was last saved, BASIC asks whether
  to save it first; **Cancel** at any of them keeps BASIC running. The shell's screen comes back as it was. **Alt+F4**,
  or Close on BASIC's own system menu, asks the same.

## The screen

The top line is the title, "Basic 2.0"; below it, the menu bar: **File**, **Edit**, **Search**, **Run**,
**Utilities**, **Options**, **Window** and **Help**. A menu opens with **Alt** and its underlined letter, with **F10**
and the arrow keys, or with a click, as in EDIT. From OODOS 2.14 Basic runs on COM1 too, drawn by the terminal
there, as EDIT does ([chapter 1](01-starting.md#the-boot)).

Each program is text, each line starting with its number, as OOBASIC's `LIST` shows it. Type it as you would in any
editor; the lines needn't be in order while you work. A program is saved as plain text, each line ended by CR and LF,
which is what OOBASIC's `SAVE "name",A` writes and what `LOAD` reads. A file saved in OOBASIC's own compact form can't
be opened: load it in OOBASIC and save it again with `,A`. A name saved without a `.` gets `.BAS`.

Each window has EDIT's frame: a system menu, buttons to maximize and restore it, a scroll bar at the right and one at
the bottom, and it can be moved and sized. A long line stays one line and scrolls sideways. **Ins** switches between
inserting and typing over, in every window.

The status bar, at the bottom, says the last thing that happened at its left; at its right, `*` if the program in
front has changed since it was saved, `OVER` while typing over, and the BASIC line number and column the cursor is on.
While two programs are compared, it also says how many differences there are ([below](#comparing-two-programs)).

## Several programs

Each program is in a window of its own. **File, New** (Ctrl+N) opens a new, untitled one; **File, Open...** (Ctrl+O)
opens a program in a new window, or in the untitled one if nothing has been typed there. A program that is open
already has its window brought to the front. The status bar gives the whole path of the file opened.

The window in front is the one F5 runs, Save saves, and the Edit, Search and Run menus work on. **Alt+F6** goes to the
next window, and the Window menu lists them in the order they were opened, to choose one (with more than nine, **More
windows...** lists them all). Each window keeps its own Undo and Redo, its own `*`, and its own last error for F8.

**File, Close** (Ctrl+F4) closes the window in front, asking first whether to save its program if it has changed.
**Window, Close all** closes them all, asking so for each changed program; Cancel at any of them closes none. Closing
the last window leaves a new, untitled one, so there is always a program to type into.

## Running a program: F5

**F5** (Run, Run) runs the program in the window in front. BASIC checks the lines first
([below](#the-line-tools)), then gives the screen to OOBASIC, which runs the program on its own screen. When the
program ends, OOBASIC shows "Press any key to return to the IDE" below what it printed; the output stays until you
press a key, and then BASIC is back, with every program as you left it.

- **If the program stopped on an error,** the status bar has OOBASIC's message ("Type mismatch in 20"), and the
  cursor is on that line, at the statement that failed. **F8** (Last error) says it again and goes back there.
- **^C** stops a running program on its line, as at OOBASIC's prompt ("Break in 120"); so does `STOP`.
- **Pause (Break)** ends OOBASIC itself, not BASIC: BASIC comes back and says "Stopped by Break", with no line.
- A program that runs to its end says "Ended".

A program runs in its own file's folder, so `OPEN "DATA.TXT"` finds the file beside it, wherever the Open dialog
went last; an untitled program runs in the current folder. `CHAIN` and `MERGE` read a program from the card, not
from a window: save a program before another chains to it.

A run doesn't write your file, and doesn't change the program in the window. BASIC writes the program to `RUN.BAS`
in its own bundle, in line-number order and without blank lines, and runs that, so a program can be run before it has
a name, and `RUN.BAS` keeps the last program run (a second run of an unchanged program leaves it as it is, which is
quicker). Save your work with **Ctrl+S**. Each run starts afresh: `CONT` can't carry on from where one stopped.

## The line tools

Each line must start with a line number from 0 to 65529, be at most 255 characters long, and have a number no other
line has. **Save** and **Run** check this first: the first fault is named on the status bar ("Line 40 appears
twice"), the cursor is put on it, and nothing is saved or run.

OOBASIC holds a program in line-number order, without blank lines or lines with only a number. BASIC never makes the
text so without asking: if the program has any of these, or lines out of order, Save and Run first ask whether to
**tidy** it in the window too. **Yes** (Y or Enter) tidies it, then saves or runs; **No** (N) saves exactly the text
as it is, or runs the tidy copy and leaves the text alone, and isn't asked again until the program is changed or
another is opened; **Cancel** (Esc) does neither. A Renumber tidies the text first without asking.

| Tool | Key | What it does |
|---|---|---|
| Run, Check lines | F7 | the same checks alone, changing nothing; "No faults in N lines" if there are none |
| Run, Renumber... | | asks for the new first number, the line to start from and the step, and renumbers as OOBASIC's `RENUM` does, every `GOTO`, `GOSUB`, `THEN`, `RESTORE`, `RESUME` and the like following; a reference to a line that isn't there is left as it is and named on the status bar |
| Run, Auto numbers | | when on (a check mark beside it), Enter at the end of a numbered line starts the next with a number: the last one plus the step, or half way to the next line's if that is nearer |
| Search, Go to line... | Ctrl+G | asks for a BASIC line number, and puts the cursor at that line |

## Editing

The Edit menu has **Undo** (Ctrl+Z or Alt+Backspace) and **Redo** (Ctrl+Y or Shift+Alt+Backspace), as in EDIT: Undo
takes back the last change, and again the one before it, typing a word at a time; Redo makes again what was undone.
Each window keeps its own. The tidy, when you say Yes, a Renumber, an Upcase and a copy in a compare are each one
step. The Edit menu also has the clipboard (Ctrl+X, Ctrl+C and Ctrl+V, or Shift+Del, Ctrl+Ins and Shift+Ins), which
works between windows too.

- **Edit, Upcase** puts the marked lines, or the cursor's line if nothing is marked, in upper case as OOBASIC lists a
  program: keywords and names in capitals, and strings, remarks (after `REM` or `'`) and `DATA`'s items left as typed.
  The status bar says how many letters it changed.
- **Edit, Statistics...** counts, for the whole program or the marked lines: the lines, the bytes they take in the
  file as Save writes them (each line and its CR LF), and the first and last line numbers. The bytes help judge what
  fits in OOBASIC's program space.

The Search menu has Find (Ctrl+F), Find next (F3) and Replace, as in EDIT, with its **Wrap around** box (Alt+W), on
at first: a search that reaches the end of the program goes on from the top, as far as where it began, and the status
bar says "Search wrapped to the top" until the next key. With Wrap around and Replace every match, every match in the
program is changed, and one Undo takes them all back.

## Arranging windows

The Window menu's first three items lay the windows out once, as in EDIT ([chapter 6](06-edit.md#arranging-windows)):

- **Tile side by side** (**Shift+F4**) puts them next to one another, the window you were in first, at the left.
  Pressed again, Shift+F4 stacks them.
- **Tile stacked** puts them one above another, each as wide as the screen.
- **Cascade** lays them over one another, each a row lower and two columns to the right, so that every title shows.

They need two windows or more, and are dim in the menu otherwise.

## Comparing two programs

**Window, Compare...** compares the program in front with another, line by line. Its dialog lists the other open
windows (choose one and OK), or **File...** opens a program to compare with. **Match lines by number**, on at first,
pairs lines by their line numbers, as BASIC knows them: line 120 changed is one changed line, and a number on one
side only is a line put in or taken out. Off, lines are matched by their text with the numbers left out, so a
renumbered copy matches line for line. **Ignore blanks** and **Ignore case** are as in EDIT. The choices stay until
BASIC ends.

The two windows go side by side, yours on the left, and scroll together. A line that differs is coloured and marked in
the window's left edge, as in EDIT: `*` changed, `+` only on this side, `^` lines on the other side that this one
lacks. The status bar says "Difference 2 of 5" while the cursor is in one, or how many there are.

- **Next difference** (**Alt+Down**) and **Previous difference** (**Alt+Up**) go from one to the next.
- **Copy to the right** (**Alt+Shift+Right**) makes the difference the cursor is in alike by putting the left
  window's lines in place of the right window's; **Copy to the left** (**Alt+Shift+Left**) does it the other way.
  Only the window that receives the lines changes, and one Undo there takes the copy back. With the windows one above
  the other, right is the lower one.
- **Compare again...** compares the two afresh; **End compare**, or closing either window, stops.

You can edit either program while comparing: the marks follow each change. In the Mac app and the web page on a Mac,
Option is Alt: Option with Down or Up goes to a difference, and Option with Shift and Left or Right copies one; if
the Mac app's Settings, Keyboard has Option with Shift and an arrow select a word instead (Ctrl with Shift and the
arrow), use the Window menu's items.

## Options

The Options menu holds what is set for BASIC as a whole, for every window:

| Item | What it does |
|---|---|
| Display... | the colours: Color, the usual one; Mono, light grey on black; or Reverse, black on light grey; and, from OODOS 2.9, the screen's **Font**, from the installed fonts, as in EDIT ([chapter 6](06-edit.md#where-its-settings-are-kept)) |
| Insert (Ins) | inserting or typing over (`OVER` on the status bar) |
| Tabs | how far the Tab key moves: every 2, 4, 6 or 8 columns (4 at first); Tab types blanks, never a tab character |
| Save options | keeps them for the next time BASIC starts |

An option changed holds until BASIC ends. **Save options** writes them, with Auto numbers and Renumber's step from
the Run menu, to `OPTIONS.TXT` in BASIC's bundle, and BASIC reads it each time it starts; the status bar says "Options
saved". The bundle is the one BASIC was run from, however it was named and whatever the current folder (from OODOS
2.16): `SYSTEM:/Applications/BASIC.APP` for `BASIC` typed in a folder with no `BASIC.APP` of its own. A copy of the
bundle in a folder of your own therefore keeps options of its own, whether it is run by name from that folder or by its
path from anywhere. `OPTIONS.TXT` is plain text, one `NAME=value` a line (`FONT=` is the console's
font, `FONT=Spleen 8x16` another):

```
COLORS=COLOR
FONT=
INSERT=1
TABS=4
AUTONUMBERS=0
STEP=10
```

A line BASIC doesn't know is passed over, and a name left out keeps its first value. BASIC's options are its own, not
EDIT's. A new card brings a new `BASIC.APP`, without the options saved in the old one.

## The OODOS shell

**File, OODOS shell** gives OODOS's prompt for a while, with BASIC waiting, every window as it is. BASIC says "Type
EXIT to return to Basic." and the shell starts in BASIC's current folder, the one the Open and Save as dialogs went to
last. Type commands as at any prompt (`DIR`, `COPY`, `EDIT`, another program); **`EXIT`** comes back, to every
program, its cursor and its Undo as they were. `EXIT N` ends the shell with the code N, which the status bar says, and
Pause (Break) at the prompt ends the shell alone.

Nothing is saved first: a program changed in BASIC isn't on the card yet, so save it before another program reads it,
and before `REBOOT` or `MONITOR`, which leave BASIC too.

Back from the shell, BASIC looks at each window's file. One that was changed on the card meanwhile (by EDIT, `COPY`,
or a program) is brought to the front with the question "NAME was changed outside Basic. Load it again?":

- **Yes** loads the file again into the window; Ctrl+Z gives back what the window had, unsaved changes too.
- **No** (or Esc) keeps the window's text, marked `*` as changed, so Save writes it over the file.

A file deleted in the shell is said in a message, and its text kept, so Save writes it again.

## The ASCII table

**Utilities, ASCII table...** shows the 256 characters, 16 rows of 16, as OOBASIC's screen shows them (the OO-2's
code page 437), and below them the one chosen, as `65  &H41  CHR$(65)`. The arrows, Home and End, PgUp and PgDn, a key
typed, or a click choose a character; **Enter**, or a double click, puts `CHR$(n)` in at the cursor, one step of Undo;
**Esc** closes it, putting nothing in. It opens on the character chosen last. `PRINT` shows each character as the table
does, but acts on some of the first 32 instead: 7 sounds the bell, and 9 to 13 and 28 to 31 move the cursor or clear
the screen.

## Help

BASIC carries its own help, `BASIC.HLP` in its bundle, written for OOBASIC on the OO-2: a page for each of OOBASIC's
statements, functions and variables, with its form, what it does, an example and how the OO-2 differs; a page for
each error message; and pages on BASIC itself, its keys, its menus, several programs, comparing, the options, the
OODOS shell and the ASCII table.

- **F1** opens the page of the BASIC word at the cursor (`PRINT`, `GOSUB`, `MID$`), or the contents if the cursor
  isn't on one.
- **Shift+F1** opens the index: every page, in parts, keywords A to Z first.
- **The Help menu** has the contents, the index, the keys, the errors, Using help, The IDE (a page about BASIC
  itself) and the About box, which gives BASIC's version and its credits.
- In a help page, Tab moves to a link and Enter follows it; Alt+B goes back, and Esc closes the page. F1 in a menu or
  a dialog explains it.

## What isn't there

EDIT's Clear, Paragraph and Word wrap: a BASIC line is never wrapped or joined, which would leave a line without its
number. Printing, as OODOS 2.x has no printer.

## Licences

BASIC itself is the oobasic project's, under the MIT licence. OOBASIC is an altered version of Microsoft's GW-BASIC,
under Microsoft's MIT licence; D-Flat, the window library BASIC is built on, is Al Stevens's, public domain, with
its OO-2 port under oodos's MIT licence. The bundle carries their texts: `LICENSE.TXT` (oobasic's) and `DFLAT.TXT`
(D-Flat's notice and oodos's licence).
