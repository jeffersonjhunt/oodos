# 1. Starting

## The card

OODOS 2.x starts from the SD card. The card is an ordinary FAT card, as a PC formats it, and holds three files
([chapter 4](04-making-a-card.md) makes one):

- `BOOT.BIN`, the kernel, which the ROM loads and runs;
- `OOFS.BIN`, the file system's code, which the kernel loads;
- `SYSTEM.OOF`, an OOFS volume in a file: the **system volume**, which holds the shell and its commands.

Further OOFS volumes in files may sit beside them; the shell mounts them (Startup, [chapter 2](02-volumes-and-programs.md#startup)).

## The boot

At power-up the ROM tests the machine, shows its splash and, if the card is in, loads `BOOT.BIN` (a key while it
says "a key for the monitor" stays in the ROM's monitor instead). The kernel then says what it finds, a line each:
its version, the ROM's, the memory, the cards, the clock, the SD card, the keyboard, `OOFS.BIN`. If a card, or its
firmware, is newer than this OODOS knows, it says so in a line of its own and goes on, driving the card as the one
it knows:

```
sound card revision 4: this OODOS drives revision 3
USB card firmware 1.2: features $02 need a later OODOS
```

The first is a later board: everything this OODOS uses is on it. The second is firmware with something new (its
feature bits, `$02` here) that a later OODOS would offer; the card works without it. Then:

```
System: SYSTEM.OOF mounted as SYSTEM:
```

and it runs the shell, `SYSTEM:/System/SHELL.816`. The shell runs the lines of `SYSTEM:/System/Startup` first, then
shows its prompt:

```
SYSTEM:/> 
```

Everything is said on COM1 and on the screen alike, and a key may come from either: the USB keyboard or a terminal
on COM1, set to 19,200 baud, 8 data bits, no parity and 1 stop bit.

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
| Page Up, Page Down | the oldest of the last 10 lines, or the newest |
| ^L | clears the screen, then shows the prompt and the line again at its top (as [`CLS`](03-commands.md#sh-cls)) |
| ^T | the status (as [`STATUS`](03-commands.md#sh-status) says it), then the prompt and the line again |
| ^C | drops the line, and gives a new prompt |
| Tab | completes the last word: a command's name, a volume's, a folder's or a file's (below) |
| Return | runs the line, wherever the cursor is |

The keys work on the OO-2's own keyboard and from a terminal on COM1 alike (a terminal's arrows, Home, End and the
rest send the sequences a VT220 or an xterm does, which the shell reads). The screen shows the cursor as a cell in
the colours swapped. In the Mac app, Command with the arrows gives Home, End, Page Up and Page Down, and Option with
Left and Right gives Ctrl+Left and Ctrl+Right, for a Mac keyboard without those keys. A line longer than the screen
is wide goes on at the next row; Backspace and Left don't go back up to the row before.

On the USB keyboard **Caps Lock is on from power-up**: letters come as capitals unless Shift is held, until the
Caps Lock key turns it off (a program may set it too). On a USB card whose firmware has Caps Lock (firmware 1.1) its
light shows it. Names are taken
in either case.

A word with spaces in it, a name, goes in double quotes: `TYPE "My notes"`. A `;` that starts a line, or follows a
space, starts a comment: the rest of the line is ignored.

### Tab

**Tab** finishes the word the line ends with, from what is there to choose:

- **the first word**, the command: the built-ins, the volumes' names, and the programs the shell would find in the
  current folder and in `SYSTEM:/System/Commands`, named as you may type them, without `.816` or `.APP` (type the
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
Tab came in OODOS 2.2, with the shell's version 4 (`VER`).

## Break

**Break** (Pause/Break on the USB keyboard) stops the program that has the console, at once; jobs in the background
([chapter 2](02-volumes-and-programs.md#jobs-programs-in-the-background)) go on:

- in a program, the program ends, the shell says so ("`NAME: ended by Break`") and gives its prompt again;
- at the prompt, or in a built-in command (not one of the commands that are programs, such as `DIR`), the shell
  itself ends: OODOS says
  "`OODOS: Break (another within a second: the ROM's monitor)`" and starts the shell again, in the folder it was in,
  without Startup.

Either way, the keys typed ahead are thrown away. **Break twice within a second leaves OODOS for the ROM's
monitor**, with the volumes synced first: the same as the [`MONITOR`](03-commands.md#sh-monitor) command. From the
monitor, a reset boots the card again.

## When there is no shell

If the kernel can't mount `SYSTEM.OOF` or can't run the shell, it says why, then waits at its own **console**:

```
OODOS: no SYSTEM.OOF on the card: no system volume and no shell; error 4
OODOS: no shell. Return tries again, ^T gives the status, Break twice the monitor.
```

Other reasons it gives: no `OOFS.BIN` on the card ("no file calls"), `SYSTEM.OOF` there but not a volume OODOS
reads ("can't be mounted as SYSTEM:: error n"), or `SHELL.816` missing or refused ("can't be run: error n"); and
"the shell faulted" if the shell itself ran into `BRK` or `COP`. The error numbers are chapter 2's
([Errors](02-volumes-and-programs.md#errors)).

At the console the keys typed are echoed and do nothing else, but for three: **Return** tries the system volume and
the shell again (put the right card in first: a card change is taken), **^T** says the status, and **Break twice**
within a second goes to the ROM's monitor.
