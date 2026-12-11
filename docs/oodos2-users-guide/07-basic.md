# 7. BASIC, the IDE

From OODOS 2.7 the card has **Basic 1.0**, an environment for writing programs in [OOBASIC](05-oobasic.md): a
full-screen editor with menus, the keyboard and the mouse, as in [EDIT](06-edit.md), that runs the program with one
key and, when it stops on an error, puts the cursor on the line that failed. It uses OOBASIC itself to run the
program, so a program behaves there just as it does at OOBASIC's own prompt. Its source and its tests are the
oobasic repository's, with OOBASIC's.

## Starting and leaving it

BASIC is a bundle, `BASIC.APP`, in `SYSTEM:/System/Commands`, beside `OOBASIC.816`, so it runs by name from any
folder:

```
SYSTEM:/> BASIC
SYSTEM:/> BASIC /Demos/FIB.BAS
SYSTEM:/Work> BASIC GAME.BAS
```

- **With no name,** it opens an empty program, "Untitled".
- **With a name,** it opens that program. A name is looked for in the current folder; a path may start from the
  volume's root or name a volume, as for any command.
- **Alt+X**, or File, Exit, ends it. If the program has changed since it was last saved, BASIC asks whether to save
  it first. The shell's screen comes back as it was. **Alt+F4**, or Close on BASIC's own system menu, asks the same.

The window holds one program, as text, each line starting with its number, as OOBASIC's `LIST` shows it. Type it as
you would in any editor; the lines needn't be in order while you work. A program is saved as plain text, each line
ended by CR and LF, which is what OOBASIC's `SAVE "name",A` writes and what `LOAD` reads. A file saved in OOBASIC's
own compact form can't be opened: load it in OOBASIC and save it again with `,A`. A name saved without a `.` gets
`.BAS`.

The program's window has EDIT's frame: a system menu, buttons to maximize and restore it, a scroll bar at the right
and one at the bottom, and it can be moved and sized. A long line stays one line and scrolls sideways. There is one
program window, so its Close (Ctrl+F4) is File, New. **Ins** switches between inserting and typing over, as in EDIT;
the status bar says `OVER` while typing over.

The status bar, at the bottom, says the last thing that happened at its left, and the BASIC line number and column
the cursor is on at its right.

## Running a program: F5

**F5** (Run, Run) runs the program. BASIC checks the lines first ([below](#the-line-tools)), then gives the screen
to OOBASIC, which runs the program on its own screen. When the program ends, OOBASIC shows "Press any key to return
to the IDE" below what it printed; the output stays until you press a key, and then BASIC is back, with the program
as you left it.

- **If the program stopped on an error,** the status bar has OOBASIC's message ("Type mismatch in 20"), and the
  cursor is on that line, at the statement that failed. **F8** (Last error) says it again and goes back there.
- **^C** stops a running program on its line, as at OOBASIC's prompt ("Break in 120"); so does `STOP`.
- **Pause (Break)** ends OOBASIC itself, not BASIC: BASIC comes back and says "Stopped by Break", with no line.
- A program that runs to its end says "Ended".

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

The Edit menu has Undo (Ctrl+Z or Alt+Backspace) and Redo (Ctrl+Y or Shift+Alt+Backspace), as in EDIT: Undo takes
back the last change, and again the one before it, typing a word at a time; Redo makes again what was undone. The
tidy, when you say Yes, and a Renumber are each one step. The Edit menu also has the clipboard (Ctrl+X, Ctrl+C and
Ctrl+V, or Shift+Del, Ctrl+Ins and Shift+Ins).

The Search menu has Find (Ctrl+F), Find next (F3) and Replace, as in EDIT, with its **Wrap around** box (Alt+W), on
at first: a search that reaches the end of the program goes on from the top, as far as where it began, and the status
bar says "Search wrapped to the top" until the next key. With Wrap around and Replace every match, every match in the
program is changed, and one Undo takes them all back.

The File menu has New (Ctrl+N), Open... (Ctrl+O), Save (Ctrl+S) and Save as....

## Help

BASIC carries its own help, `BASIC.HLP` in its bundle, written for OOBASIC on the OO-2: a page for each of OOBASIC's
statements, functions and variables, with its form, what it does, an example and how the OO-2 differs; a page for
each error message; and pages on the IDE, its keys and its menus.

- **F1** opens the page of the BASIC word at the cursor (`PRINT`, `GOSUB`, `MID$`), or the contents if the cursor
  isn't on one.
- **Shift+F1** opens the index: every page, in parts, keywords A to Z first.
- **The Help menu** has the contents, the index, the keys, the errors and the About box, which gives BASIC's version
  and its credits.
- In a help page, Tab moves to a link and Enter follows it; Alt+B goes back, and Esc closes the page. F1 in a menu or
  a dialog explains it.

## Licences

BASIC itself is the oobasic project's, under the MIT licence. OOBASIC is an altered version of Microsoft's GW-BASIC,
under Microsoft's MIT licence; D-Flat, the window library BASIC is built on, is Al Stevens's, public domain, with
its OO-2 port under oodos's MIT licence. The bundle carries their texts: `LICENSE.TXT` (oobasic's) and `DFLAT.TXT`
(D-Flat's notice and oodos's licence).
