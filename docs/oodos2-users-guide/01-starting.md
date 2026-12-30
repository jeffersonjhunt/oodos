# 1. Starting

## The card

OODOS 2.x starts from the SD card. The card is an ordinary FAT card, as a PC formats it, and holds four files (three
before OODOS 2.11) ([chapter 4](04-making-a-card.md) makes one):

- `BOOT.BIN`, the kernel, which the ROM loads and runs;
- `TERM.BIN` (OODOS 2.11), the screen's terminal: its drawing and its look back, which the kernel loads; it is made
  with `BOOT.BIN`, and the two go together;
- `OOFS.BIN`, the file system's code, which the kernel loads;
- `SYSTEM.OOF`, an OOFS volume in a file: the **system volume**, which holds OOShell, the shell, and its commands.

Further OOFS volumes in files may sit beside them; the shell mounts them (Startup, [chapter 2](02-volumes-and-programs.md#startup)).

## The boot

At power-up the ROM tests the machine, shows its splash and, if the card is in, loads `BOOT.BIN` (a key while it
says "a key for the monitor" stays in the ROM's monitor instead). The kernel then says what it finds, a line each:
its version, the ROM's, the memory, the cards, the clock, the SD card, the keyboard, `OOFS.BIN` (`TERM.BIN` is loaded
just before it, and says nothing unless it can't be). If a card, or its
firmware, is newer than this OODOS knows, it says so in a line of its own and goes on, driving the card as the one
it knows:

```
sound card revision 4: this OODOS drives revision 3
USB card firmware 1.2: features $02 need a later OODOS
```

The first is a later board: everything this OODOS uses is on it. The second is firmware with something new (its
feature bits, `$02` here) that a later OODOS would offer; the card works without it. The OO-AP, the math card, is one
of the cards OODOS knows from OODOS 2.14: fitted, it says nothing at the boot, and the programs that use it
find it there. Then:

```
System: SYSTEM.OOF mounted as SYSTEM:
```

and it runs the shell, `SYSTEM:/System/SHELL.816`. From OODOS 2.16 the shell first sets the variables in
`SYSTEM:/System/Environment` ([chapter 2](02-volumes-and-programs.md#environment)). It runs the lines of
`SYSTEM:/System/Startup` next. From
OODOS 2.14 it then draws a row of OO-2 plates at the screen's top left, one for each CPU OODOS started (the version
line, the boot's first, ends with how many: `, 1 CPU`), and moves the boot's lines down below them; `LOGO OFF` in the
Startup file leaves them out ([`LOGO`](03-commands.md#sh-logo)). Then it shows its prompt:

```
SYSTEM:/> 
```

The screen and the USB keyboard are one terminal, the main screen. A terminal on COM1, set to 19,200 baud, 8 data
bits, no parity and 1 stop bit, is another, with a shell of its own (from OODOS 2.13): each has its own prompt, its
own current folder, its own programs and jobs, and its own keys, and what a program prints goes to the terminal it
was started on alone. Two people can use the OO-2 at once, one at its screen and one on COM1. What OODOS itself says,
as it starts and when something goes wrong, goes to both. To OODOS 2.12 COM1 showed what the screen showed, and a key
from either went to the same program.

From OODOS 2.14 EDIT, HELP's full screen and Basic's editor run on COM1 too, drawn by the terminal there, when it is
one that xterm's escape codes work on (most are: xterm, a Mac's or Windows's terminal, PuTTY), 80 x 24 or larger.
They ask the terminal its size as they start; after making its window larger or smaller, press **Ctrl+L** to have
them ask again and draw the whole screen afresh. The keys, Alt (a terminal's Meta, or Esc then the key) and the
function keys work as on the USB keyboard, and so does the mouse, where the terminal sends its clicks. A terminal
that shows UTF-8 gets the frames' lines and the other characters as they are on the screen; another gets them in
plain ASCII (`+ - |`). On a line at 19,200 baud a whole screen takes about a second and a half to draw; a key typed
changes only what it changes. `MODE` on COM1 asks the terminal and says its size. When the program ends, however it
ends, the terminal's screen is as it was before. The terminal is told the program's name (`EDIT`) as its title, and
the shell's (`SHELL`) when the program ends: most show it in the window's title bar, and the Mac app's and the web
page's COM1 Terminal in its status bar.

### Terminals

From OODOS 2.13 the main screen has four terminals, shown one at a time. **Ctrl+Alt+F1** to **Ctrl+Alt+F4** on the
USB keyboard show terminal 1 to 4 (on a Mac, Ctrl+Option with the F keys, with Fn if the F keys are set to the Mac's
own uses). Terminal 1 is the one the OO-2 starts on, and Startup runs there alone; terminals 2 to 4 start, each with
a new shell in the root of `SYSTEM:`, the first time they are shown. Each keeps its own screen, its own lines to look
back at, its own programs and its own keys: a program on a terminal not shown goes on running, what it prints goes on
that terminal's screen for when you come back to it, and the keys go to the terminal shown alone. A font or a screen
mode chosen on one ([`FONT`](03-commands.md#sh-font), [`MODE`](03-commands.md#sh-mode)) is every terminal's.

**Pictures** (from OODOS 2.14): a terminal on the main screen shows sixel images, the pictures a terminal draws from
text that tools such as `img2sixel` write. `TYPE /Documents/Pictures/PICTURE.SIX` shows one at the cursor, and the prompt comes back below
it; [`VIEW`](03-commands.md#sh-view) does the same, and shows a BMP too. It scrolls with the text, text written over it
clears it there, and `CLS` takes it away. Each terminal keeps its own while you look at another. On COM1, a picture is
sent on only if the terminal there draws them (it says so when asked); otherwise it is left out, and the text around it
still comes.

[`EXIT`](03-commands.md#sh-exit), or **^D** on an empty line, closes terminal 2, 3 or 4: the screen goes back to
terminal 1, and showing the terminal again starts it afresh with a new shell. (^D with text on the line does nothing.)
On terminal 1, and on COM1, the shell starts again at once instead.

While a program has the whole display for itself (a game drawing on the screen), Ctrl+Alt with an F key does nothing
until it gives the display back. Alt+F4 alone is EDIT's and Basic's, as before.

## The prompt

The prompt is the current folder, the volume's name, a colon and the folder's path, then `> `. `SYSTEM:/` is the
system volume's root; `APPS:/BIN> ` would be the folder `BIN` on the volume `APPS:`. Type a command and Return:
a built-in ([chapter 3](03-commands.md)), or the name of a program ([chapter 2](02-volumes-and-programs.md#programs)).

## Typing a line

<!-- help: KEYS, EDITING -->

A line is 255 characters at most.

| Key | What it does |
|---|---|
| Left, Right | move the cursor along the line; what you type goes in at the cursor |
| Home, End | to the line's start, or its end |
| Ctrl+Left, Ctrl+Right | a word back, or on to the next word |
| Backspace | takes back the character before the cursor |
| Delete | takes back the character under the cursor (on a terminal whose Backspace key sends `$7F`, that key is Backspace) |
| Insert | typing overtypes the line, or inserts again: one and the other in turn (each line starts inserting) |
| ^U or ^X, or Esc | takes back the whole line |
| Up, or ^P | the line before, from the last 10 typed; again for the one before that |
| Down, or ^N | the next line back toward the newest; past it, an empty line |
| Ctrl or Alt with Up or Down | nothing: the lines kept are stepped through by Up and Down alone |
| Page Up, Page Down | the oldest of the last 10 lines, or the newest |
| ^L | clears the screen and the lines kept to look back at, then shows the prompt and the line again at its top (as [`CLEAR`](03-commands.md#sh-clear)) |
| ^T | the status (as [`STATUS`](03-commands.md#sh-status) says it), then the prompt and the line again |
| ^D | on an empty line, ends the shell: on the main screen's terminals 2 to 4 the terminal closes ([Terminals](#terminals)); elsewhere the shell starts again. With text on the line, nothing |
| ^C | drops the line, and gives a new prompt |
| Tab | completes the last word: a command's name, a volume's, a folder's or a file's (below) |
| Return | runs the line, wherever the cursor is |

The keys work on the OO-2's own keyboard and from a terminal on COM1 alike (a terminal's arrows, Home, End and the
rest send the sequences a VT220 or an xterm does, which the shell reads). The screen shows the cursor as a cell in
the colours swapped; from OODOS 2.13 the video card draws it itself, and it blinks. In the Mac app, Command with the arrows gives Home, End, Page Up and Page Down, and Option with
Left and Right gives Ctrl+Left and Ctrl+Right, for a Mac keyboard without those keys. A line longer than the screen
is wide goes on at the next row, and from OODOS 2.11 the line is edited right across the rows: Backspace and the
cursor keys go back up to the row before, and the history, Esc and Tab take in every row of it.

On the USB keyboard letters come as you type them, capitals with Shift: Caps Lock is the keyboard's own key, and
OODOS keeps no Caps Lock of its own. Names are taken
in either case.

A word with spaces in it, a name, goes in double quotes: `TYPE "My notes"`. A `;` that starts a line, or follows a
space, starts a comment: the rest of the line is ignored.

### Tab

**Tab** finishes the word the line ends with, from what is there to choose:

- **the first word**, the command: the built-ins, the volumes' names, and the programs the shell would find in the
  folders `PATH` names (from OODOS 2.16; on the card, the current folder, `SYSTEM:/System/Commands` and, from
  2.18, `SYSTEM:/Applications`: [chapter 2](02-volumes-and-programs.md#path)), named as you may type them, without `.816` or `.APP` (type the
  dot and Tab offers the whole name);
- **any later word**, a path: the volumes' names, and the files and folders in the current folder, or in the folder
  the word names so far (`SYSTEM:/System/`, `../`, `APPS:`).

What you typed is matched in either case, and the name is filled in as the volume keeps it: `/system/st` becomes
`/system/Startup`. When **one** name fits, the whole of it goes in, then a `/` after a folder (Tab again goes on
inside it), a space after a file or a command, and nothing after a volume's name, which ends with its `:`. When
**several** fit, Tab fills in as much as they all share; Tab a second time lists them under the line, in columns,
then shows the prompt and the line again to go on with. When **none** fits, or there is nothing more to add, the
bell rings and the line stays as it was.

A name with a space in it is put in double quotes, as a command reads it back: `TYPE My` and Tab gives
`TYPE "My notes/`, and the quote is closed after the file's name. A command's own name can't have a space, so such a
program isn't offered as the first word.

```
SYSTEM:/> TYPE /System/S          (Tab: SHELL.816 and Startup share only "S"; the bell)
SYSTEM:/> TYPE /System/S          (Tab again)
SHELL.816  Startup
SYSTEM:/> TYPE /System/St         ("t", then Tab)
SYSTEM:/> TYPE /System/Startup 
```

On a CP/M volume the names are the disk's, in capitals: `TYPE A:/hel` and Tab gives `TYPE A:/HELLO.TXT `.
Tab came in OODOS 2.2, with OOShell 4 (`VER`).

## Looking back

<!-- help: SCROLLBACK -->

The screen keeps the last 1,000 lines that scrolled off its top, and on the OO-2's USB keyboard you can look back at
them whenever the console is showing: at the prompt, and while a program prints to it or waits for a line.

| Key | What it does |
|---|---|
| Shift+Page Up, Shift+Page Down | back a screen, or forward one |
| Shift+Up, Shift+Down | back a line, or forward one |
| Esc | back to the end, the screen as it is now; nothing else (the line you were typing stays) |
| any other key | back to the end, and the key does what it always does (a letter is typed) |

The mouse's wheel looks back too, a line a step: roll it up to go back, down to come forward again. On the emulator
(the Mac app or the web page) a trackpad's two-finger scroll does the same.

While you look back, a bar across the top says how far back you are (`28 of 72 lines back`, after an arrow up)
and which keys move you; at the start of what is kept it says `the oldest line kept (up to 1,000)`. What a program
prints in the meantime doesn't move what you are looking at: it goes on the screen as usual, out of sight, and the
bar says `new lines below`, after an arrow down, until you go back to the end.

[`CLS`](03-commands.md#sh-cls) clears the screen but keeps what was on it to look back at;
[`CLEAR`](03-commands.md#sh-clear) and ^L clear both. Looking back is the console's alone: a program that takes the
screen or the keyboard for itself, as EDIT and Basic do, gets Shift with Page Up, Page Down, Up and Down, and the
mouse's wheel, as it always has, and the lines it shows are not kept. A terminal on COM1 has its own scrollback. Looking back came in OODOS 2.10.

## Using help

[`HELP`](03-commands.md#sh-help) shows the help on the whole screen: the system's book, made from this book's
chapters 1-4, EDIT's and Basic's books, and the book of any program that brings one. `HELP` alone opens the index;
`HELP DIR` goes straight to DIR's page; a word that several books have (`HELP DELETE`) gives a short list to choose
from, the system's book first; `HELP BASIC/DELETE` names the book and never asks.

**The index** has two panes. On the left, the books, then Words A to Z (every book's words, each with its book)
and Using help (this page). On the right, the chosen book's pages: its topics, then its commands or keywords in
columns. Up and Down move in a pane, Tab goes to the other one, Enter opens; typing a word's first letters jumps to
the first page that starts with them. The system's book's first page, its contents (`HELP OODOS`), is laid out the
same way: the topics by chapter, as links, then every command's name (`HELP name` shows one).

**A page** fills the screen, at the terminal's size; on a screen wider than 80 columns its paragraphs are filled to
the width, its tables and examples as they are. The top row names its book and its title, and on the right how far down the page is,
and the pages before and after it when its book chains them (Basic's keywords, A to Z); the bottom row shows the
keys.

| Key | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End | scroll the page |
| Tab, Shift+Tab | choose the next link, or the one before |
| Enter | follow the chosen link; a definition opens in a box until a key |
| Backspace, or Alt+B | back to the page before, in any book, up to 100 pages back |
| Alt+P, Alt+N | the page before or after, in the book's own chain |
| I | the index |
| / | find: the words and titles that start with what you type, listed as you type; Up and Down choose, Enter opens, Esc goes back |
| F1 | this page |
| Esc | leave HELP |

A page of a program's book ends with links to that book's contents and to the index. A click follows a link,
scrolls with the bar at the right, or, on the top row, opens the page before or after.

HELP takes the whole screen only when its input and output are both the console, it isn't a job in the background,
and there is a video card. Otherwise it writes the page as text, as it does with `-T`; on COM1 it says first that
its full screen needs the main screen.

## Break

**Break** (Pause/Break on the USB keyboard) stops the program that has the console, at once; jobs in the background
([chapter 2](02-volumes-and-programs.md#jobs-programs-in-the-background)) go on:

- in a program, the program ends, the shell says so ("`NAME: ended by Break`", on a line of its own on the main
  screen, from OODOS 2.17, even when the program had left one unfinished) and gives its prompt again;
- at the prompt, or in a built-in command (not one of the commands that are programs, such as `DIR`), the shell
  itself ends: OODOS says
  "`OODOS: Break (another within a second: the ROM's monitor)`" and starts the shell again, in the folder it was in,
  without Startup.

Either way, the keys typed ahead are thrown away. **Break twice within a second leaves OODOS for the ROM's
monitor**, with the volumes synced first: the same as the [`MONITOR`](03-commands.md#sh-monitor) command. From the
monitor, a reset boots the card again.

### COM1 and Break

On COM1 (from OODOS 2.14), Break is the terminal's **break**: most terminal programs have a command that sends one,
often called "Send Break"; the emulator's COM1 window sends it with Command and period, the same keys as the
main screen's Break. It stops the program that has COM1's terminal, as Break does on the main screen: the shell says
so ("`NAME: ended by Break`") and gives its prompt again, and the keys typed ahead on COM1 are thrown away. A
full-screen program (EDIT, HELP, Basic's editor) leaves the terminal's screen as it was. At the prompt, the shell
starts again at once, on a new line, saying nothing, as after [`EXIT`](03-commands.md#sh-exit) on COM1.

Break on COM1 never leaves for the ROM's monitor, however often it comes: that is the main screen's alone. ^C on
COM1 is a key like any other, for the program: EDIT's Copy, Basic's own break.

## When there is no shell

If the kernel can't mount `SYSTEM.OOF` or can't run the shell, it says why, then waits at its own **console**:

```
OODOS: no SYSTEM.OOF on the card: no system volume and no shell; error 4
OODOS: no shell. Return tries again, ^T gives the status, Break twice the monitor.
```

Without `TERM.BIN`, or with one from another build of OODOS, the kernel says so ("no TERM.BIN on the card: the
console is COM1's alone", or "TERM.BIN isn't an image this kernel loads: ..."), and from then the screen keeps what
it shows: the console goes on at COM1 alone, as it does with no video card. Other reasons it gives: no `OOFS.BIN` on
the card ("no file calls"), `SYSTEM.OOF` there but not a volume OODOS
reads ("can't be mounted as SYSTEM:: error n"), or `SHELL.816` missing or refused ("can't be run: error n"); and
"the shell faulted" if the shell itself ran into `BRK` or `COP`. The error numbers are chapter 2's
([Errors](02-volumes-and-programs.md#errors)).

At the console the keys typed are echoed and do nothing else, but for three: **Return** tries the system volume and
the shell again (put the right card in first: a card change is taken), **^T** says the status, and **Break twice**
within a second goes to the ROM's monitor.
