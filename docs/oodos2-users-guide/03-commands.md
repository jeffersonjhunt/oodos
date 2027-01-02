# 3. Commands

An entry for each of the shell's commands, in alphabetical order, from [the template](../templates/shell-command.md).
A command's name is taken in either case; its arguments are words, split at spaces, and a word in double quotes may
hold spaces. `[ ]` in a form marks what may be left out, and a switch starts with `-`, its letters in either case.
`>` and `<` send any command's output to a file or its input from one
([chapter 2](02-volumes-and-programs.md#redirection)). An error is said as the command's name, what it failed on and
the error in words ([chapter 2](02-volumes-and-programs.md#errors)).

**Built in, or a program.** Until OODOS 2.7 every command here was built into the shell. From OODOS 2.8 only those
that change or report the shell's own state, or must work with no program to load, are: `BUFFER`, `CD`, `CLS` (and
`CLEAR`), `ECHO`, `EXIT`, `FG`, `JOBS`, `LOGO` (from OODOS 2.14), `MONITOR`, `REBOOT`, `SET` (from OODOS 2.16), `STATUS`,
`VER` and `WHICH` (from OODOS 2.16). The rest, `BENCH`, `CARDS`, `COPY`,
`DATE`, `DEBUG`, `DELETE`, `DIR`, `FONT`, `HELP`, `INFO`, `KILL`, `MKDIR`, `MODE`, `MOUNT`, `MOVE`, `PLAY`, `RENAME`, `SETTYPE`,
`TIME`, `TREE`, `TYPE`, `UNZIP`, `VIEW` and `ZIP`, are programs in `SYSTEM:/System/Commands`, with the same names,
forms and output as when they were built in (HELP's grew: [`HELP`](#sh-help); `TREE`, `UNZIP` and `ZIP` are new,
from OODOS 2.9 `FONT`, from OODOS 2.10 `CARDS`, from OODOS 2.12 `MODE`, from OODOS 2.14 `DEBUG` and `VIEW`, and from
OODOS 2.16 `BENCH`, and from OODOS 2.17 `PLAY`): the
shell finds them as it finds any program, in the folders `PATH` names, which on the card are the current folder,
then `SYSTEM:/System/Commands`, then (from OODOS 2.18) `SYSTEM:/Applications` ([chapter 2](02-volumes-and-programs.md#path)), so they need `SYSTEM:` (without
it, the shell says `DIR: no such command or program (SYSTEM: isn't mounted)` until the card is back, which it mounts
again by itself at the next prompt), they can run in the background with `&` at the line's end
([chapter 2](02-volumes-and-programs.md#jobs)), and Break ends one of them, not the shell. A built-in can't run in
the background. Any other name is a program too.

<a id="patterns"></a>
**Patterns.** Where `COPY`, `DELETE`, `DIR`, `INFO`, `MOVE` and `TYPE` take a path, its last name may be a pattern: `*` stands for any
run of characters (none too) and `?` for one, letters in either case, so `WORK:/Notes/*.TXT` is every name in
`WORK:/Notes` ending in `.TXT`. A pattern ending in `.*` also matches a name with no dot, so `*.*` is every name.
Only the last name may have them (`WORK:/*/A.TXT` isn't one). As a name may hold `*` and `?`, a word is a pattern
only if no entry has exactly that name, and a word in double quotes is never one. A pattern that matches nothing is
`not found`, as a missing name is.

| Command | What |
|---|---|
| [`BENCH`](#sh-bench) | measure the whole machine, against one CPU of the OO-2 (a program) |
| [`BUFFER`](#sh-buffer) | the buffer for output sent to a file |
| [`CARDS`](#sh-cards) | the cards fitted, and their firmware (a program) |
| [`CD`](#sh-cd) | the current folder |
| [`CLEAR`](#sh-clear) | clear the screen and the lines kept to look back at |
| [`CLS`](#sh-cls) | clear the screen |
| [`COPY`](#sh-copy) | copy a file, a folder or a pattern's matches (a program) |
| [`DATE`](#sh-date) | the date and time, or set them (a program) |
| [`DEBUG`](#sh-debug) | where programs' debug lines go, and which (a program) |
| [`DELETE`](#sh-delete) | delete a file, a folder or a pattern's matches (a program) |
| [`DIR`](#sh-dir) | a folder's entries (a program) |
| [`ECHO`](#sh-echo) | say the rest of the line |
| [`EXIT`](#sh-exit) | end this shell |
| [`FG`](#sh-fg) | bring a job to the foreground |
| [`FONT`](#sh-font) | the fonts installed (a program) |
| [`HELP`](#sh-help) | the help: the commands, the topics, and programs' books (a program) |
| [`INFO`](#sh-info) | a file's or folder's details (a program) |
| [`JOBS`](#sh-jobs) | the processes |
| [`KILL`](#sh-kill) | end a process (a program) |
| [`LOGO`](#sh-logo) | the plates at the boot, or none |
| [`MKDIR`](#sh-mkdir) | make a folder (a program) |
| [`MODE`](#sh-mode) | the screen modes, and the console's (a program) |
| [`MONITOR`](#sh-monitor) | leave OODOS for the ROM's monitor |
| [`MOUNT`](#sh-mount) | the volumes, and mount or unmount one (a program) |
| [`MOVE`](#sh-move) | move or rename a file, a folder or a pattern's matches (a program) |
| [`PLAY`](#sh-play) | play a sound file: a SID tune, a WAV, an MP3 or a MOD (a program) |
| [`REBOOT`](#sh-reboot) | start the machine again |
| [`RENAME`](#sh-rename) | rename or move: `MOVE`'s second name (a program) |
| [`SET`](#sh-set) | the shell's variables: list, say, set or remove one |
| [`SETTYPE`](#sh-settype) | a file's type and creator (a program) |
| [`STATUS`](#sh-status) | the system's counts |
| [`TIME`](#sh-time) | the time, or set it: `DATE`'s second name (a program) |
| [`TREE`](#sh-tree) | the folders below a folder, drawn as a tree (a program) |
| [`TYPE`](#sh-type) | show a text file (a program) |
| [`UNZIP`](#sh-unzip) | expand a ZIP archive, or list it (a program) |
| [`VER`](#sh-ver) | the versions |
| [`VIEW`](#sh-view) | show a picture: a sixel image or a BMP (a program) |
| [`WHICH`](#sh-which) | what a name runs, and where the shell looks for programs |
| [`ZIP`](#sh-zip) | make a ZIP archive of files and folders (a program) |

<a id="sh-bench"></a>
### BENCH: measure the whole machine, against one CPU of the OO-2

#### Forms

```
BENCH
BENCH -1
BENCH -AP
BENCH -K=kernel[,kernel...]
```

#### Output

BENCH runs seven pieces of work, its kernels, one after another, times each by the machine's own clock and checks each
one's answer. Each stands for a kind of work programs on the OO-2 do:

| Kernel | What it does | Stands for |
|---|---|---|
| `int` | a small interpreter running a program of loops, calls and branches on 16-bit numbers | general programs, the shell, Basic |
| `mem` | fills and copies of 4 KB to 32 KB, by the CPU | loading, buffers, screens |
| `sort` | 4,000 records sorted by their 16-bit keys | handling data |
| `str` | a text of made-up words searched, compared and built from | text tools, the editor |
| `fix` | turns and projections in 16.16 fixed point, with tables | games |
| `float` | sums, products, square roots and sines of single-precision numbers | science, Basic's arithmetic |
| `frame` | a game's frame: walls turned in fixed point, their spans sorted by depth and drawn into a bitmap | a whole game frame |

In BENCH 1.0 `mem` is the CPU's alone: it has no DMA half, since OODOS has no DMA call that copies a program's memory
to its own memory (the video card's DMA needs the display held).

A line for each kernel says its score and its time. **The score is 100 for one CPU of the OO-2 revision 5 without the
OO-AP**: twice as fast is 200, 5% slower is 95. It is the kernel's time on that machine over its time now, so a
fixed amount of work is measured, not instructions. The times on that machine are BENCH's own, kept in it: BENCH 1.0's
were measured on the emulator's OO-2 (kit `oo2/0.15`), whose clock is the machine's, whatever the computer running it.
Then the **BENCH score**: the kernels' times on that machine together over their times now, again 100 for it.

**Every kernel checks its answer** against the one known in advance. A wrong answer shows `WRONG` in place of the
score, and then there is no BENCH score (`none: a kernel's answer was WRONG`): a machine that is fast but wrong (a part
failing, a fault in OODOS) fails the benchmark rather than scoring well. `mem` and `frame` check every byte of their
memory and their bitmap after each pass, not a sample, outside the time they are scored by. BENCH's exit code is then 1 (the shell says `BENCH: exit code 1`), so a script
can tell.

**The OO-AP:** with the math card fitted, `float` and `frame` run again on it, as `float (OO-AP)` and `frame (OO-AP)`:
`float` with its arithmetic on the card, `frame` with its fixed-point multiplies there. Their scores are against the
same kernels' times without the card, so they say how much faster the card makes that work, and `BENCH (OO-AP)` is the
BENCH score with them in place of the two. Without the card the line `float, frame    no OO-AP` says so.

**Two cores:** on a machine with two CPUs (the dual-816 CPU card), BENCH then runs each kernel in two copies at once:
for each row it starts a second copy of the kernel beside the first, each with its own memory and its own work, and
the two start the kernel together (the second waits, started, for the first to say go). From OODOS 2.18 the two
copies are two threads of the one BENCH program; in 2.16 and 2.17 they were two BENCH programs. A row's score is the
two copies' own scores added, against the same reference, which counts their work at once because they run at the
same time: two CPUs that each keep up score 200 (on one CPU the two share it and score about 100 together); its
`Scaling` is that over the 1-core score (2.00 is twice the work). The last line says which CPU each copy ran on,
`Copy 1 ran on CPU 0, copy 2 on CPU 1`, and a run where both ran on one CPU is said plainly, `Both copies ran on CPU 0
alone: the 2-core scores are one CPU's`. The OO-AP is held by one program at a time, so with two cores the first copy
runs `float (OO-AP)` and `frame (OO-AP)` on the card and the second in software, as BENCH says. From OODOS 2.18 BENCH
also checks that a row's two copies really ran at once: a row where one started only after the other had ended says
`not at once` in place of its score. On a machine with one CPU the `2 cores:` line says so, and with `-1` on a machine with two it says `2 cores: not run (-1)`.

BENCH prints only between its kernels, never while one is timed, and leaves the screen and everything else running as
it would in real use. The whole run takes about 50 seconds on one CPU and about 2 minutes with two; the last line says
how long it took, `Run:`.

`-1` runs on one CPU only (one copy). `-AP` runs only the kernels that use the OO-AP, on the card. `-K=` runs only the kernels
named, separated by commas, in either case (`-K=int,fix`), with their OO-AP lines too if they are `float` or `frame`;
the BENCH score is then over those alone. Break stops BENCH, both its copies at once.

#### Errors

`BENCH: word? (BENCH, BENCH -1, BENCH -AP or BENCH -K=kernel,...)` (a word it doesn't take); `BENCH: name: no such kernel
(int, mem, sort, str, fix, float, frame)`; `BENCH: not enough memory` (it needs about 200 KB for its work, and its
second copy as much again); `BENCH: 2 cores: not enough memory` (the second copy's memory, after the 1-core rows);
`BENCH: its second copy: why` (the second copy of a 2-core run couldn't be started, or ended in error); a 2-core
row's `not at once` (its two copies didn't overlap: no score for it, and it isn't in the 2-core BENCH score; with no
2-core row scored, there's no 2-core BENCH score line). Each of these, and a `WRONG`, gives exit code 1. A kernel on
the OO-AP whose card is held by another program shows `not run: in use` in place of its score. `BENCH -AP` with no
OO-AP says so and stops.

#### Since

OODOS 2.16 (OOShell 23); its two copies are two threads of one program from OODOS 2.18

#### Status

**built**

#### Examples

```
SYSTEM:/> BENCH
BENCH 1.0  OO-2, 1 CPU, OO-AP fitted
100 is one CPU of the OO-2 revision 5 without the OO-AP
1 core: one copy
                   Score      Time
int                  100      3933 ms
mem                  100      4019 ms
sort                 100      3319 ms
str                  100      4021 ms
fix                  100      3929 ms
float                100      4016 ms
frame                100      3928 ms
float (OO-AP)       1445       278 ms
frame (OO-AP)        109      3608 ms
BENCH score          100
BENCH (OO-AP)        118
Ran on CPU 0
2 cores: this machine has 1 CPU
Run: 54 s
```

On the dual-816 card, two CPUs:

```
SYSTEM:/> BENCH -K=int,str
BENCH 1.0  OO-2, 2 CPUs, no OO-AP
100 is one CPU of the OO-2 revision 5 without the OO-AP
1 core: one copy
                   Score      Time
int                   99      3953 ms
str                   99      4042 ms
BENCH score           99
Ran on CPU 0
2 cores: two copies at once
                   Score   Scaling
int                  199      2.00
str                  199      2.00
BENCH score          199      2.00
Copy 1 ran on CPU 0, copy 2 on CPU 1
Run: 16 s
```

<a id="sh-buffer"></a>
### BUFFER: the buffer for output sent to a file

#### Forms

```
BUFFER
BUFFER bytes
```

#### Output

With no size, the size now (`Output sent to a file: no buffer` after `BUFFER 0`). With one, nothing: output sent to a file (`>`, `>>`, `2>`) from then on gathers in a buffer of that many bytes before it is written ([chapter 2](02-volumes-and-programs.md#redirection)). It is 4096 at the boot, and may be 512 to 16384, rounded up to whole blocks of the file's volume; a larger one is faster for long output. `BUFFER 0` is none: everything is written as it is printed, which is slow. The size lasts until the machine restarts: to keep it, put the line in [Startup](02-volumes-and-programs.md#startup).

#### Errors

`BUFFER: a size is 512 to 16384 bytes, or 0 for none`.

#### Since

OODOS 2.3

#### Status

**built**

#### Examples

```
SYSTEM:/> BUFFER
Output sent to a file: 4096 bytes of buffer
SYSTEM:/> BUFFER 16384
```

<a id="sh-cards"></a>
### CARDS: the cards fitted, and their firmware

#### Forms

```
CARDS
CARDS -v
```

#### Output

A line for each card in the machine, in module order, under a heading: its module in hex (where its registers are);
its name; its board's revision; its firmware's version, or `none` for a card with no firmware of its own (the serial
card, the Disk II, the Console card, and the CPU card's DMA controller and north bridge, which are the CPU card's
logic); and what OODOS knows of its features by name: a protocol card's memory and protocol version (the video and
sound cards: `8 MB, protocol 1`), and the USB card's `Caps Lock` (its firmware 1.1's; the current card's firmware 1.2
has none). Then the count: `9 cards`.

`-v` adds, before the count, a line or two for each card with firmware: its ID byte in hex and its version as the card
reports it, with a protocol card's build, protocol version and memory, then its feature bits as they are, in hex (64
of them, as four groups of four hex digits: bits 15-0, the protocol's, first, then the card's own); a register card's
feature bits in hex with each set bit named, `bit 0 Caps Lock`, or numbered alone, `bit 6`, when OODOS doesn't know it
yet. The SD card's version comes from what it says of itself when OODOS starts it (its IDENTIFY sector), as its
firmware has no version registers yet, and `-v` says so.

The versions are there to show and to report; a program asks for a feature by its bit, never by a version. A program
reads the same from [`OS_CARDS`](../oodos2-programmers-guide/03-function-reference.md#os-0008), not from CARDS's lines.

#### Errors

`CARDS: word? (-v)` (a word it doesn't take).

#### Since

OODOS 2.10 (OOShell 14)

#### Status

**built**

#### Examples

```
SYSTEM:/> CARDS
Module  Card          Board  Firmware  Features
  $6    Serial        1      none
  $7    SD            2      0.2
  $8    DMA           4      none
  $9    Video         3      1.0       8 MB, protocol 1
  $A    Sound         3      1.0       8 MB, protocol 1
  $B    USB           2      1.2
  $C    Disk II       1      none
  $D    North bridge  5      none
  $E    Console       2      none
9 cards
SYSTEM:/> CARDS -v
Module  Card          Board  Firmware  Features
  $6    Serial        1      none
  $7    SD            2      0.2
  $8    DMA           4      none
  $9    Video         3      1.0       8 MB, protocol 1
  $A    Sound         3      1.0       8 MB, protocol 1
  $B    USB           2      1.2
  $C    Disk II       1      none
  $D    North bridge  5      none
  $E    Console       2      none
$7 SD:     firmware 0.2 (from its IDENTIFY sector; version registers come
           with its next firmware)
$9 Video:  ID $93, firmware 1.0 build 1, protocol 1, 8 MB
           features $001F 0003 0000 0000
$A Sound:  ID $A3, firmware 1.0 build 1, protocol 1, 8 MB
           features $0015 0FFF 0000 0000
$B USB:    ID $B2, firmware 1.2, features $00
9 cards
```

<a id="sh-cd"></a>
### CD: the current folder

#### Forms

```
CD
CD path
```

#### Output

With no path, the current folder, as the prompt shows it, on a line. With a path, nothing: the prompt shows the new folder. A volume's name alone, typed as a command, is the same as `CD` to it: `APPS:`.

#### Errors

`CD: path: not found` (no such folder), `CD: path: not a folder`, (OODOS 2.16) `CD: path: the folder's path would be
longer than 511 characters` (the current folder kept), and the other errors of
[chapter 2](02-volumes-and-programs.md#errors).

#### Since

OODOS 2.0

#### Status

**built**

#### Examples

```
SYSTEM:/> CD APPS:/BIN
APPS:/BIN> CD ..
APPS:/> CD
APPS:/
```

<a id="sh-clear"></a>
### CLEAR: clear the screen and the lines kept

#### Forms

```
CLEAR
```

#### Output

As [`CLS`](#sh-cls), and the lines kept to look back at ([chapter 1](01-starting.md#looking-back)) are thrown away
too (OODOS 2.10; before, `CLEAR` was only `CLS`'s second name, for those used to Unix). ^L at the prompt does the
same.

#### Errors

`CLEAR: takes no argument`.

#### Since

OODOS 2.8 (OOShell 8)

#### Status

**built**

<a id="sh-cls"></a>
### CLS: clear the screen

#### Forms

```
CLS
```

#### Output

None: the screen is cleared and the prompt comes back at its top. On COM1 the terminal there is cleared instead (it is
sent `ESC [ H ESC [ 2 J`). With its output sent to a file (`>`), nothing is cleared and nothing written. What the screen
showed is kept with the lines to look back at (Shift+Page Up, [chapter 1](01-starting.md#looking-back)); `CLEAR`
throws those away too.

#### Errors

`CLS: takes no argument`.

#### Since

OODOS 2.8 (OOShell 8)

#### Status

**built**

<a id="sh-copy"></a>
### COPY: copy a file, a folder or a pattern's matches

#### Forms

```
COPY from to
```

#### Output

- **A file:** `n bytes copied to PATH`. If `to` is a folder, the copy goes in it under the same name; a file of that name there is replaced.
- **A folder:** copied whole, everything in it, as a Mac's Finder copies one: into `to` under its own name if `to` is a folder (`COPY WORK:/Notes SYSTEM:/Backup` makes `Backup/Notes`), else as `to` itself. A line for each file, then `n files, n bytes copied`. A bundle stays a bundle.
- **A [pattern](#patterns):** every match into the folder `to`, a line for each file, then `n files, n bytes copied`.

A copy takes everything that goes with a file or folder: its type and creator, its flags, its dates, its Finder information and its attribute stream. A CP/M volume keeps none of these: there they are left behind without a word.

#### Errors

`COPY: from: a folder can't be copied into itself`, `COPY: path: can't be copied onto itself` (a file to itself), `COPY: to: not a folder` (a pattern's matches go into a folder), `COPY: what? (HELP says how)` (a path left out), `COPY: path: not found`, `COPY: path: the volume is full`, `COPY: path: write-protected or read-only`. Copying a folder stops at its first error.

#### Since

OODOS 2.0; folders, patterns and what goes with a file in OODOS 2.8, when it became a program

#### Status

**built**

#### Examples

```
SYSTEM:/> COPY /System/Startup APPS:/
133 bytes copied to APPS:/Startup
SYSTEM:/> COPY APPS:/Notes SYSTEM:/Backup
211 bytes copied to SYSTEM:/Backup/Notes/A.TXT
96 bytes copied to SYSTEM:/Backup/Notes/Old/B.TXT
2 files, 307 bytes copied
```

<a id="sh-date"></a>
### DATE: the date and time, or set them

#### Forms

```
DATE
DATE yyyy-mm-dd
DATE yyyy-mm-dd hh:mm
DATE yyyy-mm-dd hh:mm:ss
```

#### Output

`yyyy-mm-dd hh:mm:ss Weekday`, from the real-time clock: after setting it too. A date given alone keeps the clock's time of day (midnight, if the clock had none). The clock keeps the time with the power off, on its battery; files are dated from it.

#### Errors

`DATE: the clock isn't set` (it lost its time: set it), `DATE: an argument is out of range` (no such date, or a year outside 2000-2199), `DATE: yyyy-mm-dd, then hh:mm or hh:mm:ss if the time too` (not a date).

#### Since

OODOS 2.0; a program from OODOS 2.8 (`DATE.816`, and `TIME.816` the same program again)

#### Status

**built**

#### Examples

```
SYSTEM:/> DATE 2027-03-04 05:06
2027-03-04 05:06:00 Thursday
```

<a id="sh-debug"></a>
### DEBUG: where programs' debug lines go, and which

#### Forms

```
DEBUG
DEBUG COM1 [level]
DEBUG COM2 [level]
DEBUG FILE name [level]
DEBUG OFF
DEBUG level
```

#### Output

`DEBUG` alone says where the debug lines go and the level, `Debug lines go to COM1, INFO and above`; then, if any were
dropped, how many since the setting was made; then, if a file failed, why, the file's path, and that the lines went
to COM1 instead. The other forms say nothing when they work.

A program may send **debug lines**, meant for its developer, beside what it shows its user
([the Programmer's Guide, chapter 2](../oodos2-programmers-guide/02-programs.md#debugging-a-program)). Each has a
**level**: `ERROR`, `WARNING`, `INFO`, `DEBUG` or `TRACE`, from the most important to the least; a level is typed as
its word or its first letter, in either case, and `WARN` for `WARNING`. Lines at the level set and above it are sent,
the rest not: at the start, `INFO`, to COM1. `DEBUG COM1` sends them to COM1, `DEBUG COM2` to COM2 (at 115,200 baud,
8 bits, no parity, 1 stop bit), and `DEBUG FILE name` adds them to the end of the file (made if it isn't there; a
name with no volume is in the current folder; its whole path, from the volume, 255 characters at most). With a level, that level too; without one, the level stays. `DEBUG
level` changes the level alone (after `DEBUG OFF` it also sends the lines again, to COM1); `DEBUG OFF` sends nothing.

On COM1 and COM2 a line is its level's letter, a space and the text, coloured by its level (errors red, warnings
yellow, debug lines cyan, trace lines dim), on a line of its own. Before it is a short code that a terminal doesn't
show, which the emulator's Debug pane reads. In a file a line is the letter, a space and the text, with no colour.
A program that sends lines faster than they can go has some dropped, and a line says how many:
`W -- 12 debug lines dropped`. While `DEBUG COM2` is set, COM2 is OODOS's: a program can't open it. If a file can't
be written (its volume full, say), OODOS says so, `Debug file: the volume is full; debug lines go to COM1`, and
the lines go to COM1 from then on.

The setting lasts until the machine restarts. To have it at every start, put the line in `/System/Startup`
([chapter 2](02-volumes-and-programs.md#startup)): `DEBUG COM1 TRACE`.

#### Errors

`DEBUG: word? (COM1, COM2, FILE name, OFF, or a level: ERROR, WARNING, INFO, DEBUG, TRACE)` (a word it doesn't know);
`DEBUG: word? (a level: ERROR, WARNING, INFO, DEBUG or TRACE)` (not a level after the destination); `DEBUG: FILE
needs a file's name`; `DEBUG: word? (DEBUG, DEBUG COM1, COM2 or FILE name, each with a level, DEBUG OFF, DEBUG level)`
(a word too many); `DEBUG: name: error` (the file can't be made or written, or (OODOS 2.16) its whole path would be
longer than 255 characters, `a name the rules refuse`: nothing changed); `DEBUG: COM2 is in use
by a program: nothing changed`; `DEBUG: no such device (its card isn't fitted)` (`DEBUG COM2` with no serial card).

#### Since

OODOS 2.14 (OOShell 18)

#### Status

**built**

#### Examples

```
SYSTEM:/> DEBUG
Debug lines go to COM1, INFO and above
SYSTEM:/> DEBUG FILE WORK:/debug.txt trace
SYSTEM:/> DEBUG
Debug lines go to the file WORK:/debug.txt, TRACE and above
SYSTEM:/> DEBUG OFF
```

<a id="sh-delete"></a>
### DELETE: delete a file, a folder or a pattern's matches

#### Forms

```
DELETE path
DELETE path -Y
```

#### Output

A file or an empty folder: nothing; it goes. A folder with anything in it, or a [pattern](#patterns) that matches more than one entry: DELETE says what it would delete and asks, `Delete 12 files and 3 folders in WORK:/Old? (Y/N)`; `Y` deletes it all, any other key nothing. `-Y` deletes without asking, for scripts and Startup. With its input from a file (`<`), DELETE without `-Y` refuses rather than take the file's next character as the answer. An entry that can't be deleted (a locked one) is said and left, and the rest go.

#### Errors

`DELETE: path: not found`, `DELETE: path: write-protected or read-only` (a read-only volume, or a locked file), `DELETE: path: the folder isn't empty: -Y deletes it and everything in it` (input from a file, no `-Y`), `DELETE: path: matches more than one entry: -Y deletes them without asking` (likewise), `DELETE: -X? (-Y)` (a switch it hasn't), `DELETE: what? (HELP says how)`, (OODOS 2.16) `DELETE: name: its path would be longer than 511 characters: what is in it isn't counted` (a folder inside the one being counted for the question).

#### Since

OODOS 2.0; folders with what is in them, patterns and `-Y` in OODOS 2.8, when it became a program

#### Status

**built**

#### Examples

```
SYSTEM:/> DELETE WORK:/Old
Delete 12 files and 3 folders in WORK:/Old? (Y/N) Y
SYSTEM:/> DELETE WORK:/*.BAK -Y
```

<a id="sh-dir"></a>
### DIR: a folder's entries

#### Forms

```
DIR [path] [-W] [-O:N|S|D|T] [-D] [-S] [-P]
```

#### Output

Each entry on a line: a folder as `NAME/` (and `bundle` if it is one), a file as its name, its length and its type; then the count: `n files, n bytes; n folders`. With no path, the current folder's. A path to a file gives that file's name and length. A [pattern](#patterns) lists only the entries that match, and the count counts them. The entries come in the volume's order: an OOFS folder keeps its entries in name order; a CP/M volume's are in its directory's order. The switches, in any order, their letters in either case:

| Switch | What |
|---|---|
| `-W` | names only, in columns across the screen (as wide as the terminal is), a folder's ending in `/` |
| `-O:N` | sorted by name |
| `-O:S` | sorted by size, the largest first (folders, which have none, last) |
| `-O:D` | sorted by the date modified, the newest first |
| `-O:T` | sorted by type, then name (folders first) |
| `-D` | a column of the date modified |
| `-S` | the folders inside too, all the way down: each folder's entries under its path, then the count of them all |
| `-P` | a stop after each screenful (the screen's rows less one: 29 at 80 x 30) until a key; `^C` there ends it. Only when DIR's input and output are both the console |

To sort, DIR keeps the entries in memory (19 bytes each and its name); past what it can have, it says so and lists them in the folder's order.

#### Errors

`DIR: path: not found`, `DIR: -X? (-W, -O:N, -O:S, -O:D, -O:T, -D, -S or -P)` (a switch it hasn't), `DIR: too many entries to sort in the memory there is: in the folder's order`, and the other errors of [chapter 2](02-volumes-and-programs.md#errors).

#### Since

OODOS 2.0; patterns and the switches in OODOS 2.8, when it became a program; `-W` and `-P` the terminal's size in OODOS 2.12

#### Status

**built**

#### Examples

```
APPS:/BIN> DIR
ASM.816                         424  X816
PLAIN/
TOOL/                           bundle
TWO.816                         5781  X816
2 files, 6205 bytes; 2 folders
APPS:/BIN> DIR -W -O:S
TWO.816  ASM.816  PLAIN/   TOOL/
2 files, 6205 bytes; 2 folders
```

<a id="sh-echo"></a>
### ECHO: say the rest of the line

#### Forms

```
ECHO text
```

#### Output

The text, as typed (but a comment, a ` ;` and after), on a line. For Startup's messages.

#### Errors

None.

#### Since

OODOS 2.0

#### Status

**built**

<a id="sh-exit"></a>
### EXIT: end this shell

#### Forms

```
EXIT
EXIT code
```

#### Output

Nothing. The shell ends with the exit code (0 if none is given, 0-65535). On the main screen's terminals 2 to 4 (from OODOS 2.13, [chapter 1](01-starting.md#terminals)) the terminal closes and the screen goes back to terminal 1. Otherwise the shell OODOS started is started again, without Startup, in the same folder (on COM1, from OODOS 2.13, in the folder the main screen's shell last ended in, or the root of SYSTEM: if it hasn't); a shell run as a program (`SYSTEM:/System/SHELL.816`) goes back to the program that ran it, which says the code.

#### Errors

`EXIT: a code is 0 to 65535`.

#### Since

OODOS 2.0

#### Status

**built**

<a id="sh-fg"></a>
### FG: bring a job to the foreground

#### Forms

```
FG
FG n
```

#### Output

The console (the keyboard and Break) goes to process `n`, or with no `n` to the last job started with `&` that hasn't ended, and the shell waits for it as it waits for a program run in the foreground: a job waiting for a key gets the next one typed, one waiting for the screen takes it (OODOS 2.4), Break ends it, and its end is said as a program's is ([chapter 2](02-volumes-and-programs.md#how-a-program-ended)), nothing for exit code 0. Then the prompt, the console back with the shell. A process that isn't one of the shell's jobs (one a program started, say) is given the console and waited for until it ends. If the process is a script waiting for a program it ran, that program is the one brought forward (OODOS 2.4).

#### Errors

`FG: no job (a program started with &) to bring back` (no `n`, and no job running); `FG: n: not found` (no such process running); `FG: n: an argument is out of range` (OODOS's own, ID 1); `FG: n? (a process ID, as JOBS lists it)`.

#### Since

OODOS 2.3

#### Status

**built**

#### Examples

```
SYSTEM:/> LETTER F 1 k &
[3] LETTER
SYSTEM:/> FG
letter F: key q
F
letter F: done
SYSTEM:/>
```

<a id="sh-font"></a>
### FONT: the fonts, and the console's

#### Forms

```
FONT
FONT family [WxH]
FONT -L
FONT -P family [WxH]
FONT -C [kilobytes]
FONT -I file family [licence-file]
FONT -R family [WxH]
```

#### Output

`FONT` alone lists the fonts in `SYSTEM:/System/Fonts`, a line a family, in name order (letters in either case): the
family's name, its sizes, narrowest first, and its licence; then how many families and fonts. A family is a folder
there, and each of its fonts a file named for its cell, `<W>x<H>.PSF` (8x16.PSF: 8 pixels wide and 16 high), a PC
Screen Font (PSF2) of code page 437's 256 characters, its size read from the file itself. The console's font is marked
`(console)`, and a `*` follows each size the video card holds now. The licence is the one the family's `ABOUT.TXT`
names, on its line that starts `Licence:`; the licence's own text is beside the fonts, in `LICENSE.TXT` (or
`OFL.TXT`; the list shows the first 39 characters of the licence's words), and `ABOUT.TXT` says where the font came from and what was done to it. A family with no `ABOUT.TXT`, as
one installed by `FONT -I` with its licence's file, shows `see` and that file's name (`see LICENSE.TXT`), and one with
no licence beside it at all, `none given`. Fonts are made on another computer
by OODOS's font tool, `tools/oo2font.py`, from BDF, PCF, OTB or PSF fonts
([chapter 4](04-making-a-card.md#adding-commands-and-volumes)). A family with more sizes than its line holds goes
on over the next, its sizes under its first. The list holds 64 families and 16 sizes a family: one past that is said and left out. The card carries OO Term (6x12, 8x14 and 8x16, the console's font, from
Terminus), VGA (8x16, the IBM PC's, the console's to OODOS 2.7), Spleen (8x16), Unifont (8x16), Gohufont (6x11 and
8x14), Cozette (8x13) and Fixed (ten sizes from 4x6 to 8x13).

`FONT family [WxH]` makes that font the **console's**: the screen changes at once, every character in it. A family's
name is 1-31 characters and may hold spaces (`FONT OO Term`); the last word, if it is a size (each number 1 to 99), is the size. A folder in
`SYSTEM:/System/Fonts` named longer is said, and left out of the list. With no size, the family's 8x16,
or if it hasn't one its tallest 8 wide (`FONT Gohufont` is Gohufont 8x14). From OODOS 2.12 the font may be any size
on the card, and the **screen's size follows it**: a smaller font gives more columns and rows. Gohufont 6x11 gives 106
columns and 43 rows, Fixed 8x13 80 by 36, OO Term 8x14 80 by 34; the built-in 8x16 gives 80 by 30. The lines on the
screen stay, from the bottom up, as many as fit; with a wider font a line longer than the screen is cut off at its
edge. `FONT OO Term` puts the built-in font back. The choice lasts until the machine restarts: to keep it, put the line in
`/System/Startup` ([chapter 2](02-volumes-and-programs.md#startup)). A program that takes the whole screen gives it back in the console's
font.

The video card keeps each font it has been given, so a font used once is quick to use again (some 40 ms the first
time). `FONT -L` lists the fonts on the card: the number, family, size and how many programs have each open, and
which is the console's and the built-in one; then the card memory they hold and the **cache**, what the fonts no
program is using may hold of it; with no video card it says `No fonts: no video card`. `FONT -P family [WxH]` puts a font on the card now, unused, for a program to find
there (a line for `/System/Startup`). `FONT -C` says the cache's size and `FONT -C kilobytes` sets it, 0 to 2,048 (512
at each start), each saying the size as `Font cache: 512 KB`: past it, the fonts used longest ago are let go, and a program that needs the card's memory always
comes first.

`FONT -I file family` **installs** a font: the file, a PSF2 font (one made on another computer by the font tool,
`tools/oo2font.py`, say), is copied into the family's folder as `<W>x<H>.PSF`, its size read from the file. The file is checked as the
system checks a font it loads, and refused if it isn't one. A family new to the card needs its licence: give the
licence's file after the family (`FONT -I MYFONT.PSF My Font LICENSE.TXT`), and it is copied beside the font under its
own name; the last word is taken as the licence's file when it holds a `.`, `/` or `:`, which a family's name doesn't.
A font already installed at that size is replaced, and the next program to open it reads the new file. `FONT -R
family WxH` **removes** that size, and `FONT -R family` the whole family, its folder and every file in it. Neither
touches a font in use: the console's, one a program has open, or the built-in OO Term 8x16 is refused, left as it
was (`FONT OO Term` first, to remove the console's).

#### Errors

`FONT: SYSTEM:/System/Fonts: not found` (the card has no fonts); `FONT: path: not a PSF2 font` (a `.PSF` file that
isn't one of 256 characters or more: it is left out of the list); `FONT: family WxH: not installed (FONT lists the
fonts)`; `FONT: family WxH: too small for the screen's cells, 4x4 at least`; `FONT: family WxH: not a font OODOS loads` (a file the
system refuses); `FONT: family WxH: larger than the card's text cell, 8x16`; `FONT: family WxH: no such device (its
card isn't fitted)` (no video card); `FONT: -C takes a size in KB, 0-2048`; `FONT: file: not a font OODOS loads`
(`-I` given a file that isn't a font); `FONT: family: a new family needs its licence (FONT -I file family
licence-file)`; `FONT: name: not a family's name`, with `(a family's name is 1-31 characters, with no / or :)` on
the line under it (a longer name, or one with a `/` or `:` given to `-I`; a name past 31 characters is said to its
31st and `...`); `FONT: name...: not listed` and the same line under it (a family's folder named longer); `FONT: family WxH: in use`, with `(the console's, a program's or the built-in); not removed` (or
`not replaced`) on the line under it; `FONT: COM1's terminal has no screen fonts` (`FONT family` typed on COM1, from
OODOS 2.14: the console's font is the main screen's); `FONT: word? (-L, -P, -C, -I or -R)`; `FONT: word? (the size comes last)` (a word after the size); `FONT: a family? (FONT alone lists them)` (no family given); `FONT: -I takes a font's file and a family (FONT -I file family [licence])`; `FONT: -I takes its size from the file: FONT -I file family [licence]` (a size given to `-I`); `FONT: -L takes nothing more`; `FONT: path: more sizes than are listed` and `FONT: name: more families than are listed` (past the list's 16 sizes a family and 64 families).

#### Since

OODOS 2.9

#### Status

**built**

#### Examples

```
SYSTEM:/> FONT Gohufont
SYSTEM:/> FONT
Family    Sizes                                              Licence
Cozette   8x13                                               MIT
Fixed     4x6  5x7  5x8  6x9  6x10  6x12  6x13  7x13  7x14   Public domain
          8x13
Gohufont  6x11  8x14 (console)*                              WTFPL
OO Term   6x12  8x14  8x16*                                  OFL-1.1 (Terminus)
Spleen    8x16                                               BSD-2-Clause
Unifont   8x16                                               OFL-1.1
VGA       8x16                                               CC-BY-SA-4.0
7 families, 19 fonts; * on the card
SYSTEM:/> FONT -L
Font   Family                            Size  Users
$0200  OO Term                           8x16  0 built-in
$0201  Gohufont                          8x14  0 console
2 fonts, 8 KB of card memory; 1 in use; the cache keeps 512 KB unused
SYSTEM:/> FONT OO Term
SYSTEM:/> FONT -I MYFONT.PSF My Font LICENSE.TXT
Installed My Font 8x16
SYSTEM:/> FONT -R My Font
Removed My Font
```

<a id="sh-help"></a>
### HELP: the help

#### Forms

```
HELP [-T]
HELP word [-T]
HELP book/word [-T]
```

#### Output

The help is in **books**, each a `.HLP` file: the system's, `SYSTEM:/System/Help/OODOS.HLP`, made from this book's
chapters 1-4 when the card is made, so the two never differ; any other `.HLP` in `SYSTEM:/System/Help`; and each
bundle's own (`EDIT.APP/EDIT.HLP`, `BASIC.APP/BASIC.HLP`, the ones `F1` opens in EDIT and Basic), in the folders `PATH`
names, in its order, where the shell finds programs (from OODOS 2.16; on the card, the current folder,
`SYSTEM:/System/Commands` and, from 2.18, `SYSTEM:/Applications`, where `EDIT.APP` and `BASIC.APP` are: [chapter 2](02-volumes-and-programs.md#path)). An entry written twice is read once, and so is
`.` when `PATH` also writes the current folder in full; one folder written two ways (`BIN` and `APPS:/BIN`) is read for
each. HELP looks for them each time it runs, and takes the first 24 books it finds; a word finds 24 pages at most.

`HELP` alone shows the index of every book. `HELP word` shows the page the word finds, in any book, in either case: a
command's name (`HELP DIR`), a topic's (`HELP PATTERNS`, `HELP REDIRECTION`), a Basic keyword (`HELP PRINT`), or a
book's name for its first page (`HELP EDIT`). When the word finds pages in several books, HELP lists them, the
system's book first, to choose one from. `HELP book/word` looks in that book only, and shows the first page the word
finds there (or the page of that name), never asking. A word that finds no page is looked for in the pages' titles,
as a whole word.

**On the screen.** When HELP's input and output are both the console, it isn't a job in the background and there is
a video card, HELP takes the whole screen: the index in two panes, the books and the chosen one's pages; a page with
its links, scrolled a screenful (the rows between the top and bottom lines) at a time; Back across books; a find line;
the mouse. [Using help](01-starting.md#using-help) has its keys, and is the page `F1` shows. `Esc` leaves HELP, and
the console is as it was. From OODOS 2.14 it does the same on COM1, drawn by the terminal there (80 x 24 at least:
[chapter 1](01-starting.md#the-boot)). From OODOS 2.12 the screen is the terminal's, the size it is (80 x 30 at least): on a wider
one, a page's paragraphs are filled again to its width, its tables and examples left as they are; when the size
changes while HELP is open, the page is laid out again.

**As text** (to a file, `HELP DIR > D.TXT`; in the background; with no video card; on COM1 before OODOS 2.14; or with `-T`), a page is its title, an empty line, then its text,
a link as its words. `HELP` alone writes the system's book's first page, its contents, on one screen: its title,
then the topics of chapters 1-4 by chapter and every command's name, in columns; then the books found, on one line
(`Books: OODOS, BASIC, EDIT`, and how to look in them). A word in
several books gives a line each: its `book/word` and its title, so that `HELP BASIC/DELETE` shows that one. When the
console is both its input and its output it stops after each screenful (the screen's rows less one) until a key, as
[`DIR -P`](#sh-dir) does; `^C` there ends it.

#### Errors

`HELP: word: no help found (HELP alone shows every book)` (no page, by its words or its title);
`HELP: SYSTEM:/System/Help: no help found (no books there or in the bundles)` (HELP alone, and no book found);
`HELP: -X? (-T)` (a switch it hasn't); `HELP: path: not a help file` (a book whose page can't be read as one);
`HELP: path: not found` (a book that can't be opened again for its page).

#### Since

OODOS 2.0; a program from OODOS 2.8, with the books, `HELP word`, `HELP book/word` and `-T`; the whole screen in
OODOS 2.9; the terminal's size in OODOS 2.12

#### Status

**built**

#### Examples

```
SYSTEM:/> HELP -T MKDIR
MKDIR: make a folder

Forms
  MKDIR path
...
SYSTEM:/> HELP -T DELETE
DELETE: several pages; HELP book/word for one:
  OODOS/DELETE  DELETE: delete a file, a folder or a pattern's matches
  BASIC/DELETE  DELETE statement
SYSTEM:/> HELP FROB
HELP: FROB: no help found (HELP alone shows every book)
```

<a id="sh-info"></a>
### INFO: a file's or folder's details

#### Forms

```
INFO path
INFO pattern
```

#### Output

The entry's name and a colon (a volume's root is named as the volume, `SYSTEM:/`), then a line for each of its
details, a label and its value, the labels indented two spaces and the values lined up in one column:

- `Kind:` `file`, `folder` or `bundle` (a folder the system runs as a program);
- `Size:` a file's length in bytes, or `Entries:` how many entries a folder or bundle holds;
- `Type:` and `Creator:` a file's or bundle's four-letter codes, `none` when not set;
- `Flags:` those set, with commas between: `locked`, `hidden`, `system`, `bundle`, `custom icon`, `archived`; or
  `none`;
- `Created:` and `Modified:` the dates, `yyyy-mm-dd hh:mm:ss`, `none` when not set;
- `Attributes:` only when the entry has any: one line an item of its attribute stream (the extra data a program may
  keep beside a file), its tag, the system's name for it if it is one of the system's own (`ICON` custom icon, `CMNT`
  comment, `PREV` preview, `BKUP` backup date, `CPMF` CP/M bits), and the size of its value.

A [pattern](#patterns): the same for each entry that matches, in the folder's order, a blank line between them.
Every line is plain text, so the screen, COM1 and a file the output is sent to (`>`) get the same.

#### Errors

`INFO: path: not found` (a pattern that matches nothing too), `INFO: what? (HELP says how)`.

#### Since

OODOS 2.0; a program from OODOS 2.8, with patterns; its lines as they are now from OODOS 2.9

#### Status

**built**

#### Examples

```
SYSTEM:/> INFO WORK/LETTER.TXT
LETTER.TXT:
  Kind:        file
  Size:        2310 bytes
  Type:        TEXT
  Creator:     OOED
  Flags:       locked, archived
  Created:     2026-12-11 13:39:56
  Modified:    2026-12-12 09:02:14
  Attributes:  BKUP  backup date   4 bytes
               CMNT  comment      31 bytes
               edit                6 bytes
SYSTEM:/> INFO WORK
WORK:
  Kind:        folder
  Entries:     3
  Flags:       none
  Created:     2026-12-11 13:40:02
  Modified:    2026-12-12 09:02:14
```

<a id="sh-jobs"></a>
### JOBS: the processes

#### Forms

```
JOBS
```

#### Output

A heading, then a line for each process, in ID order: its ID, its parent's ID (`-` for OODOS's own), its state, and its name (its program's file name). The states: `running` (on the CPU: the shell, as it lists), `ready` (waiting for the CPU), `waiting` (for a key, a time or a program to end), `ended` (its end not yet collected by its parent). OODOS's own process, ID 1, is marked `(OODOS's own)`, and the one with the console `(the foreground)`. From OODOS 2.4 one that is waiting to be brought to the foreground ([chapter 2](02-volumes-and-programs.md#jobs)) is marked `(until FG)`.

#### Errors

None.

#### Since

OODOS 2.3

#### Status

**built**

#### Examples

```
SYSTEM:/> SPIN &
[3] SPIN
SYSTEM:/> JOBS
 ID  PARENT  STATE    NAME
  1       -  waiting  OODOS (OODOS's own)
  2       1  running  SHELL.816 (the foreground)
  3       2  ready    SPIN.816
```

<a id="sh-kill"></a>
### KILL: end a process

#### Forms

```
KILL n
```

#### Output

Nothing. Process `n` is ended as Break would end it, at the next moment it safely can (at once, for a program in its own code). The shell waits a second at most for it to end, so a job's end is said before the next prompt: `[n] NAME: ended by Break`. A process that isn't one of the shell's jobs is ended the same way, and its parent is told.

#### Errors

`KILL: what? (HELP says how)` (no `n`); `KILL: n: not found` (no such process running); `KILL: n: an argument is out of range` (OODOS's own, ID 1, or the shell that runs `KILL`: `EXIT` ends the shell); `KILL: n? (a process ID, as JOBS lists it)`.

#### Since

OODOS 2.3; a program from OODOS 2.8

#### Status

**built**

#### Examples

```
SYSTEM:/> KILL 3
[3] SPIN: ended by Break
SYSTEM:/>
```

<a id="sh-logo"></a>
### LOGO: the plates at the boot, or none

#### Forms

```
LOGO OFF
LOGO ON
LOGO
```

#### Output

`LOGO OFF` and `LOGO ON` say nothing. At the boot, once the Startup file has run and before the first prompt, the
shell draws a row of OO-2 plates at the top left of the screen, one for each CPU OODOS started, and moves the boot's
messages down below them; the boot's first line ends with how many CPUs there are (`, 1 CPU`). The
plates are a picture, as one [`TYPE`](#sh-type) shows: they scroll away with the text, and `CLS`, `MODE` and `FONT`
clear them. `LOGO OFF` in the Startup file leaves the boot's messages alone, with no plates; `LOGO ON` puts them back
(as when the Startup file says neither). The shell on COM1 reads the Startup file's `LOGO` line too, and draws the
plates on the terminal there only if that terminal says it draws pictures (sixel images). The plates come from
`SYSTEM:/System/LOGO.SIX` on the card: without it there are none. `LOGO` alone says which it is, `LOGO ON` or
`LOGO OFF`; typed at the prompt, `LOGO OFF` and `LOGO ON` change nothing until the next boot.

#### Errors

`LOGO: ON or OFF` (another word).

#### Since

OODOS 2.14 (OOShell 19)

#### Status

**built**

#### Examples

In the Startup file (`SYSTEM:/System/Startup`):

```
; No plates at the boot
LOGO OFF
```

<a id="sh-mkdir"></a>
### MKDIR: make a folder

#### Forms

```
MKDIR path
```

#### Output

Nothing.

#### Errors

`MKDIR: path: the name is taken`, `MKDIR: path: not found` (the folder above isn't there), `MKDIR: path: write-protected or read-only`, `MKDIR: path: a name the rules refuse`, `MKDIR: what? (HELP says how)`, (OODOS 2.16) `MKDIR: path: the folder's path would be longer than 511 characters`.

#### Since

OODOS 2.0; a program from OODOS 2.8

#### Status

**built**

<a id="sh-mode"></a>
### MODE: the screen modes, and the console's

#### Forms

```
MODE
MODE n
MODE WxH
```

#### Output

`MODE` alone lists the video card's screen modes, a line each in the card's own order: the mode's number, its size in
pixels and how many times a second the screen is drawn; `(console)` follows the console's mode. Then how many modes
there are, and the console's columns and rows. The list is the card's: OODOS names no size of its own. The OO-2's card
has two, 640x480 (mode 0, the one the console starts in) and 800x600.

`MODE n` puts the console in mode `n`, and `MODE WxH` in the mode of that size (`MODE 800x600`); the screen changes at
once. The console's size follows the mode and its font ([`FONT`](#sh-font)): the built-in 8x16 font gives 80 columns
by 30 rows in 640x480 and 100 by 37 in 800x600, and a smaller font more. The lines on the screen stay, from the bottom
up, as many as fit; in a narrower mode a line longer than the screen is cut off at its edge. `MODE` with the mode the
console is in already changes nothing. A program that takes the whole screen may choose a mode of its own, and gives
the screen back in the console's.

The choice lasts until the machine restarts. To have it at every start, put the line in `/System/Startup`
([chapter 2](02-volumes-and-programs.md#startup)), beside a `FONT` line if you like: `MODE 800x600`. Run from Startup,
`MODE` asks nothing; a mode the card hasn't is said in one line and the Startup's next line runs.

#### Errors

`MODE: word: not one of the card's modes (MODE lists them)` (a number past the list, or a size the card hasn't);
`MODE: word? (MODE, MODE n or MODE WxH)` (more than one word); `MODE: no such device (its card isn't fitted)` (no video
card); `MODE: n: not enough memory` (the card's memory couldn't hold the new screen: nothing changed); `MODE: COM1's
terminal has no screen modes` (typed on COM1, from OODOS 2.14: the modes are the main screen's, so `MODE` there lists
nothing and changes nothing). `MODE` alone on COM1 then asks the terminal there its size and says it on a line of its
own, `COM1's terminal: 100 x 40, UTF-8` (or `ASCII`), or the size known before with `(it didn't answer)`.

#### Since

OODOS 2.12 (OOShell 15)

#### Status

**built**

#### Examples

```
SYSTEM:/> MODE
Mode  Screen     Refresh
0     640x480    59.94 Hz  (console)
1     800x600    60.32 Hz
2 modes; the console 80 x 30
SYSTEM:/> MODE 800x600
SYSTEM:/> MODE
Mode  Screen     Refresh
0     640x480    59.94 Hz
1     800x600    60.32 Hz  (console)
2 modes; the console 100 x 37
SYSTEM:/> MODE 0
```

<a id="sh-monitor"></a>
### MONITOR: leave OODOS for the ROM's monitor

#### Forms

```
MONITOR
```

#### Output

`OODOS: to the ROM's monitor`, after the volumes are written to the card; then the ROM's monitor's prompt. OODOS doesn't come back: a reset boots the card again. Break twice within a second does the same.

#### Errors

`MONITOR: no such function`: the ROM is older than BIOS 0.8, which can't be gone back to safely; OODOS stays.

#### Since

OODOS 2.0

#### Status

**built**

<a id="sh-mount"></a>
### MOUNT: the volumes, and mount or unmount one

#### Forms

```
MOUNT
MOUNT NAME: FILE
MOUNT NAME: FILE -RO
MOUNT NAME: FILE -U:n
MOUNT NAME: FILE -F:format
MOUNT NAME: -D
```

The switches after `FILE` go in any order, their letters in either case: `MOUNT OLD: A.IMG -U:3 -F:oodos-8m -RO`.
`FILE` is always the word after the name, so a file whose name starts with `-` is given as it is (`MOUNT X: -X.IMG`),
but for one named `-D`, which is given from the card's root: `MOUNT X: /-D`.

**Removed in 2.7: `/RO`, `/U:n`, `/F:format` and `/D`,** the `/` forms of the switches, deprecated since 2.5. On OODOS
a switch starts with `-` and `/` starts a path ([oodos2-freeze.md, Deprecations](../oodos2-freeze.md#deprecations)),
so a word starting with `/` is never a switch: after `FILE` it is refused (`MOUNT X: A.IMG /RO` says
`MOUNT: /RO? (-RO, -U:n, -F:format, or -D alone)` and mounts nothing), and in `FILE`'s place it is a file's path
(`MOUNT X: /D` is a file `D` in the card's root to mount as `X:`; with `X:` mounted it says
`MOUNT: /D: the name is taken` and `X:` stays mounted). A Startup that mounts with one of them is changed to the `-`
form.

#### Output

Alone: each volume mounted, a line each: its name, its size and free space, its files and folders, for a CP/M image its user area and format, `read-only` if it is, and its label. With a name and a file: the image `FILE` on the card's FAT side mounted as `NAME:`, said as `NAME: mounted (FILE)`; `-RO` mounts it read-only (said with `, read-only` before the closing bracket). An OOFS image is mounted as itself; any other is taken for a **CP/M image** (an OODOS 1.x drive, or an Apple II CP/M disk) and its user area 0 mounted, its format found by its size, said as `NAME: mounted (FILE, CP/M user 0, oodos-8m)`. `-U:n` mounts the CP/M image's user area `n` (0-15) instead; `-F:format` names its format (`oodos-8m`, `oodos-32m`, `oodos-ram` or `apple-do`), for an image whose size doesn't say. Two user areas of one image may be mounted at once, under two names. A CP/M volume is one folder of files with CP/M's names (8 characters, a dot, 3 more): `MKDIR` on it says `the volume can't do that`, and its programs, 1.x's, aren't run, only copied and read. With `-D`: the volume unmounted, after what was waiting is written; nothing said. The colon after the name may be left out.

#### Errors

`MOUNT: FILE: not found` (no such file on the card), `MOUNT: FILE: not an OOFS or CP/M volume OODOS reads` (neither, or a CP/M image of no format's size: name it with `-F:`), `MOUNT: FILE: the name is taken` (a volume of that name is mounted), `MOUNT: FILE: in use` (that file, or that user area of it, is mounted already), `MOUNT: FILE: an argument is out of range` (a format OODOS doesn't know), `MOUNT: FILE: too many open (a table is full)` (8 are mounted), `MOUNT: NAME: in use` (to unmount: a file open on it), `MOUNT: NAME: not found` (to unmount: no volume of that name), `MOUNT: -U:16? (a user area is 0-15)`, `MOUNT: -X? (-RO, -U:n, -F:format, or -D alone)`, `MOUNT: what? (HELP says how)` (a name with no file).

#### Since

OODOS 2.0; the `-` forms of its switches in 2.6 (OOShell 6), the `/` forms deprecated in 2.5 and removed in 2.7
(OOShell 7); a program from OODOS 2.8, so it needs `SYSTEM:` mounted (Startup's `MOUNT` lines run
once `SYSTEM:` is)

#### Status

**built**

#### Examples

```
SYSTEM:/> MOUNT APPS: APPS.OOF
APPS: mounted (APPS.OOF)
SYSTEM:/> MOUNT
SYSTEM:   16384 KB, 16267 KB free; 4 files, 3 folders; "System"
APPS:     512 KB, 408 KB free; 8 files, 4 folders; "Apps"
SYSTEM:/> MOUNT OLD: A.IMG
OLD: mounted (A.IMG, CP/M user 0, oodos-8m)
SYSTEM:/> MOUNT OLD3: A.IMG -U:3
OLD3: mounted (A.IMG, CP/M user 3, oodos-8m)
SYSTEM:/> COPY OLD:/README.TXT APPS:/readme.txt
```

<a id="sh-move"></a>
### MOVE: move or rename a file, a folder or a pattern's matches

#### Forms

```
MOVE from to
```

#### Output

- **Within a volume:** nothing; the file or folder (all of it) is renamed or moved in place, at once. If `to` is a folder, it goes in it under the same name.
- **To another volume:** it is copied as [`COPY`](#sh-copy) copies it, with everything that goes with it; each copy is checked closed without an error, and then the source is deleted: `n bytes moved to PATH`. If a copy fails, the part copied is deleted and the source stays. Nothing is copied from a read-only volume or a locked entry, which couldn't then be deleted, nor onto an entry that is there.
- **A [pattern](#patterns):** every match into the folder `to`.

`RENAME` is the same program by its second name: its messages say `RENAME`.

#### Errors

`MOVE: from: not found`, `MOVE: from: the name is taken` (`to` is there, within a volume), `MOVE: to: the name is taken` (across volumes), `MOVE: path: write-protected or read-only`, `MOVE: path: the volume is full`, `MOVE: to: not a folder` (a pattern's matches go into a folder), `MOVE: what? (HELP says how)`.

#### Since

OODOS 2.8

#### Status

**built**

#### Examples

```
SYSTEM:/> MOVE WORK:/Notes SYSTEM:/Notes
2187 bytes moved to SYSTEM:/Notes
SYSTEM:/> MOVE Notes/A.TXT Notes/B.TXT
```

<a id="sh-play"></a>
### PLAY: play a sound file: a SID tune, a WAV, an MP3 or a MOD

#### Forms

```
PLAY [-s song] path
```

#### Output

The file played on the sound card, and one line that says what is playing, rewritten in place as it plays:

```
PLAY: SONG.MP3, MP3, 44100 Hz stereo   1:23   Space pause, Esc stop
PLAY: TUNE.SID, "Title" by Author, song 2 of 3   0:41   Space pause, Esc stop
```

The time is how much has played, as the card counts it. `PLAY` knows the file's kind by its contents, not its name:

- **A SID tune** (a `.SID`, PSID or RSID: a Commodore 64's music) plays on the card's own 6510 and two SIDs. A tune
  may hold several songs: `-s song` plays that one (from 1), else the one the file names as its first. The line says
  the tune's title and author, as the file has them. A tune plays until it is stopped.
- **A WAV** of PCM, 8 or 16 bits, mono or stereo, at 8,000 to 48,000 Hz, plays to its end.
- **An MP3** (MPEG audio, Layer III, after an ID3 tag if it has one) plays to its end.
- **A MOD** (an Amiga tracker's four-channel module: `M.K.` and its kin) plays its song once, to its end.

The keys, while `PLAY` runs in the foreground: **Space** pauses and plays on (`paused` takes the time's place), and
**Esc** (or `^C`) stops. Break ends it too, and not the shell. At the end the line stays, with `ended` (the file played out) or
`stopped` (Esc) in place of the keys. However `PLAY` ends, the sound card is free again for any program.

`PLAY path &` plays in the background ([chapter 2](02-volumes-and-programs.md#jobs)), with no keys, and leaves the
keyboard and mouse to the programs that need them, so `EDIT`, `HELP` or a game can run while the music plays: the line
is said when it starts and when it ends, and `KILL`, or `FG` then Esc, stops it. With its output sent to a file, the
line goes there, once at the start and once at the end; with its input from a file, no keys are read. On COM1 it plays
the same; the keys are COM1's.

A title too long for the line is cut short, marked `...`. A control character in a tune's or a MOD's title shows as
`?`.

#### Errors

`PLAY: not a sound file PLAY knows: path`; `PLAY: path: WAV format the sound card can't play (24-bit)` (and `32-bit`,
`compressed`, a number of `channels` past 2, or a rate in `Hz` outside 8,000 to 48,000); `PLAY: path: a damaged WAV
(no data chunk)` (and `(its format)`, `(its data before its format)`, `(a chunk runs past its end)`); `PLAY: path: a
damaged SID tune (the sound card can't read it)`, and the same for `a damaged MOD`; `PLAY: path: no song n (it has 1 to
n)`;
`PLAY: path: -s is a SID tune's song` (with a file that isn't one); `PLAY: path: the tune stopped (its 6510 met a JAM)`;
`PLAY: path: the sound card can't decode it (no MP3 frames it plays)`; `PLAY: path: the sound card can't play it` (a WAV the card refuses); `PLAY: the sound card: in use` (another program
holds it); `PLAY: path: not found` and the rest of the file errors; `PLAY: what? (HELP says how)`; `PLAY: word? (PLAY
[-s song] path)`; `PLAY: -s word? (a song's number, from 1)` (`-s` with no number after it, or 0). After any of them the shell says `PLAY: exit code n`: 23 for a file `PLAY` doesn't play, else the
error's own code.

#### Since

OODOS 2.17 (OOShell 24)

#### Status

**built**

#### Examples

```
SYSTEM:/> PLAY WORK:/Music/SONG.MP3
SYSTEM:/> PLAY -s 3 WORK:/Music/TUNE.SID
SYSTEM:/> PLAY WORK:/Music/SPACE.MOD &
SYSTEM:/> PLAY NOTICE.TXT
PLAY: not a sound file PLAY knows: NOTICE.TXT
PLAY: exit code 23
```

<a id="sh-reboot"></a>
### REBOOT: start the machine again

#### Forms

```
REBOOT
```

#### Output

`OODOS: to the ROM's cold boot`, once every file is closed and every volume written to the card and unmounted; then
the machine starts again as at a reset: the ROM's banner, OODOS's, `SYSTEM.OOF` mounted again and the prompt, with
Startup run as at any boot. Volumes Startup doesn't mount are mounted again by `MOUNT`.

#### Errors

None: REBOOT doesn't come back. A volume that can't be unmounted (a card taken out) is left as it is; what was
written to it before is on the card.

#### Since

OODOS 2.0

#### Status

**built**

<a id="sh-rename"></a>
### RENAME: rename or move

#### Forms

```
RENAME from to
```

#### Output

`MOVE`'s second name: the same program, its messages saying `RENAME` ([`MOVE`](#sh-move)). Within a volume, nothing, as always; from OODOS 2.8 it also moves to another volume (`n bytes moved to PATH`), and into a folder that `to` names.

#### Errors

`RENAME: from: not found`, `RENAME: from: the name is taken` (`to` is there), `RENAME: what? (HELP says how)`, and `MOVE`'s.

#### Since

OODOS 2.0; a program, `MOVE`'s second name, from OODOS 2.8

#### Status

**built**

<a id="sh-set"></a>
### SET: the shell's variables

#### Forms

```
SET
SET NAME
SET NAME=VALUE
SET NAME=
```

#### Output

`SET` alone lists every variable, `NAME=VALUE` a line, in the order they were set. `SET NAME` says that one,
`NAME=VALUE`. `SET NAME=VALUE` sets it and says nothing: the value is the rest of the line after `=`, as typed,
spaces and all, but for the spaces at the line's end. `SET NAME=`, with nothing after the `=`, removes it, and says
nothing (nor when it wasn't set).

A name is letters, digits and `_`, at most 31 characters, not starting with a digit. Names are the same in either
case (`Work` and `WORK` are one variable), and a variable keeps the case it was first set in, and its place in the
list. A value is at most 511 characters, and all the variables together, their names, values and an `=` and an end
each, at most 4,096 bytes.

The variables are the shell's environment: each program it runs gets a copy of them (from OODOS 2.14 a program asks
for one by `PROC_ENVGET`, and oocc's C programs by `getenv`). A program's own changes stay its own and its children's,
so `SET` is built in: a program can't change the shell's. The shell doesn't put a variable's value into a line
(`%NAME%` is just those characters). As on any line, a `;` after a space starts a comment, and `>` and `<` redirect
([chapter 2](02-volumes-and-programs.md#redirection)), so a value can't hold them; `SET > VARS.TXT` writes the list to
a file. Variables set at the prompt last until the shell ends; for every shell from the boot, put them in
`SYSTEM:/System/Environment` ([chapter 2](02-volumes-and-programs.md#environment)).

One variable is the shell's own: **`PATH`**, the folders it looks in for a program typed by name, in order, separated
by `;` ([chapter 2](02-volumes-and-programs.md#path)). The card sets `PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications` (from
OODOS 2.18; until then without `SYSTEM:/Applications`). A change takes effect from the next command:
`SET PATH=SYSTEM:/System/Commands;SYSTEM:/Applications;.` has the system's commands found before the current
folder's programs, and `SET PATH=` leaves only paths and the built-ins to run.

#### Errors

`SET: NAME: not set` (`SET NAME`, for one that isn't); `SET: NAME: a name is letters, digits and _, at most 31, not
starting with a digit`; `SET: NAME: a value is at most 511 characters`; `SET: NAME: the environment is full` (it
would pass 4,096 bytes: the variables are as they were); `SET: NAME: not enough memory`.

#### Since

OODOS 2.16 (OOShell 21)

#### Status

**built**

#### Examples

```
SYSTEM:/> SET WORK=WORK:/Projects
SYSTEM:/> SET Editor=EDIT
SYSTEM:/> SET
WORK=WORK:/Projects
Editor=EDIT
SYSTEM:/> SET editor
Editor=EDIT
SYSTEM:/> SET EDITOR=
SYSTEM:/> SET EDITOR
SET: EDITOR: not set
```

<a id="sh-settype"></a>
### SETTYPE: a file's type and creator

#### Forms

```
SETTYPE path TYPE
SETTYPE path TYPE CREATOR
```

#### Output

Nothing. The type, and the creator if given, each 1 to 4 characters, padded with spaces to 4. `X816` marks a program; `TEXT` a text file.

#### Errors

`SETTYPE: a type or creator is 1 to 4 characters`, `SETTYPE: path: not found`, `SETTYPE: what? (HELP says how)`.

#### Since

OODOS 2.0; a program from OODOS 2.8

#### Status

**built**

<a id="sh-status"></a>
### STATUS: the system's counts

#### Forms

```
STATUS
STATUS -v
```

#### Output

Four lines, a label and its value, the values lined up: `Status:` how long OODOS has been up, as hours and minutes
(`up 0:05`), and from a day the days before them (`up 1 day, 13:14`, `up 12 days, 4:05`); `Programs:` the programs
running (the shell counts as one); `CPUs:` the CPUs running programs (2 with the dual-816 card's second CPU fitted and
switched on, else 1); `Memory:` the memory free, in KB, and bank 0's pool free, in bytes. ^T at the prompt says the
same four lines.

`-v` adds the uptime's seconds (`up 1 day, 13:14:07`), then, after a blank line, the counts for finding a fault:
`IRQs:` the interrupts that came with no cause (spurious) and from a card with no driver (unclaimed), and `Keys:`
the keys lost to a full queue.

#### Errors

None.

#### Since

OODOS 2.0; `-v`, and its lines as they are now, from OODOS 2.9 (OOShell 12); `CPUs:` from OODOS 2.16

#### Status

**built**

#### Examples

```
SYSTEM:/> STATUS
Status:    up 1 day, 13:14
Programs:  1 running
CPUs:      2 running
Memory:    14849 KB free; bank 0's pool 57088 bytes free
SYSTEM:/> STATUS -v
Status:    up 1 day, 13:14:07
Programs:  1 running
CPUs:      2 running
Memory:    14849 KB free; bank 0's pool 57088 bytes free

IRQs:      0 spurious, 0 unclaimed
Keys:      0 lost to a full queue
```

<a id="sh-time"></a>
### TIME: the time, or set it

#### Forms

```
TIME
TIME hh:mm
TIME hh:mm:ss
```

#### Output

`hh:mm:ss`, from the real-time clock: after setting it too. The date is kept.

#### Errors

`TIME: the clock isn't set` and `TIME: set the date with it first: DATE yyyy-mm-dd hh:mm` (a clock with no date takes `DATE`), `TIME: hh:mm or hh:mm:ss`, `TIME: an argument is out of range`.

#### Since

OODOS 2.0; a program from OODOS 2.8: `DATE`'s, by its second name (`TIME.816`)

#### Status

**built**

<a id="sh-tree"></a>
### TREE: the folders below a folder, drawn as a tree

#### Forms

```
TREE [path] [-F]
```

#### Output

The folder's whole path, then each folder below it, all the way down, a line each in the volume's order, drawn in
plain ASCII so that a terminal on COM1 shows it as the screen does: `+-- ` before a folder, `\-- ` before the last in
its folder, and a level down four columns further in, with `|   ` below a folder that has more after it. A folder's
name ends in `/`; a bundle is drawn as the folder it is, with what it holds. `path` is the current folder if left
out. `-F` draws each folder's files too, among its folders, each with its length: `+-- NOTES.TXT (211 bytes)`. A
folder more than 24 levels below `path` is said and left out: `TREE` it on its own.

#### Errors

`TREE: path: not found`, `TREE: path: not a folder`, `TREE: path: too many levels down to draw here (TREE it alone)`
(a folder past 24 levels: its line is drawn, what is in it isn't), `TREE: -X? (-F)` (a switch it hasn't).

#### Since

OODOS 2.8

#### Status

**built**

#### Examples

```
SYSTEM:/> TREE
SYSTEM:/
+-- Applications/
|   +-- BASIC.APP/
|   \-- EDIT.APP/
+-- Documents/
|   +-- Demos/
|   +-- Music/
|   \-- Pictures/
\-- System/
    +-- Commands/
    +-- Fonts/
    |   +-- Cozette/
    |   +-- Fixed/
    |   +-- Gohufont/
    |   +-- OO Term/
    |   +-- Spleen/
    |   +-- Unifont/
    |   \-- VGA/
    +-- Help/
    \-- Library/
        +-- asminc/
        +-- cfg/
        +-- include/
        |   +-- arpa/
        |   +-- Foundation/
        |   +-- objc/
        |   +-- ooap/
        |   +-- oocc/
        |   +-- ooclib/
        |   \-- sys/
        \-- lib/
SYSTEM:/> TREE APPS:/Notes -F
APPS:/Notes/
+-- A.TXT (211 bytes)
\-- Old/
    \-- B.TXT (96 bytes)
```

<a id="sh-type"></a>
### TYPE: show a text file

#### Forms

```
TYPE path
TYPE pattern
```

#### Output

The file's bytes, as they are, on the console; a line ended by LF alone is shown as a line. ^C stops it (checked between each 4 KB); another key is ignored. Break ends it too, and not the shell. A [pattern](#patterns): each file that matches, in the folder's order, under its path, a line of its own; the folders it matches are passed over.

#### Errors

`TYPE: path: not found` (a pattern that matches nothing too), `TYPE: path: a folder`, `TYPE: what? (HELP says how)`.

#### Since

OODOS 2.0; a program from OODOS 2.8, with patterns

#### Status

**built**

<a id="sh-unzip"></a>
### UNZIP: expand a ZIP archive, or list it

#### Forms

```
UNZIP archive [folder] [-L] [-Y]
```

#### Output

Each file in the archive expanded into `folder` (the current folder if left out, made if it isn't there), under its
path in the archive, the folders on that path made too, and a line for each: `5000 bytes unzipped to
WORK:/Docs/READ.ME`; then the count: `7 files, 12010 bytes unzipped`. `archive` is tried
as it is, then, if it isn't found and its last name has no dot, with `.ZIP`. A file that is there already is replaced only after a question,
`Replace WORK:/Docs/READ.ME? (Y/N)`, a key's answer (with the input from a file, it is said and left as it is); `-Y`
replaces without asking.

A file keeps the date and time in the archive. An archive made on an OO-2 brings back each file's type, creator and
flags, and a bundle (an `.APP` folder) is a bundle again; from another system, a file read-only there is locked
here, and hidden is hidden. A name written in UTF-8 (as a Mac, Windows or Linux writes one) becomes OODOS's Latin-1,
a letter and its accent written apart (as a Mac does) taken together, and a character Latin-1 hasn't becomes `_`; a
name not marked as UTF-8 is still read as UTF-8 if it is UTF-8 and came from a system other than MS-DOS (a Mac's
`ditto` doesn't mark its names), else as the PC's old character set. A Mac's `__MACOSX` folder (its own copies of
details OODOS doesn't keep) is passed over.

For safety, an entry whose path starts with `/`, names a volume (`SYSTEM:X.TXT`) or goes up out of `folder` with `..`
is not expanded, and said; the rest of the archive is. An entry whose check (its CRC) or length is wrong is expanded
as it came, and said, and counted at the end: `..., 1 damaged`.

`-L` lists the archive instead and expands nothing: each entry's size, its size in the archive, its date and its
path, a line each, and the totals.

#### Errors

`UNZIP: archive: not found`, `UNZIP: archive: not a ZIP archive (no end to its directory)`,
`UNZIP: archive: a ZIP64 or many-disk archive, which UNZIP doesn't read`, and for an entry (the rest still expanded):
`UNZIP: name: starts at a volume's root: not unzipped`, `UNZIP: name: names a volume: not unzipped`,
`UNZIP: name: goes up out of the folder: not unzipped`, `UNZIP: name: encrypted: not unzipped`,
`UNZIP: name: compressed in a way UNZIP doesn't know: not unzipped`, `UNZIP: name: too large (ZIP64): not unzipped`,
`UNZIP: name: damaged in the archive (its CRC or length is wrong): unzipped as it came`; `UNZIP: -X? (-L, -Y)` (a switch it
hasn't), `UNZIP: word? (one archive and one folder)`.

#### Since

OODOS 2.8

#### Status

**built**

#### Examples

```
SYSTEM:/> UNZIP WORK:/DOCS -L
      Size      Packed  Date                 Name
         0           0  2021-03-04 05:06:08  Docs/
      5000        2311  2021-03-04 05:06:08  Docs/READ.ME
        10          10  2021-03-04 05:06:08  Docs/NOTES.TXT
----------  ----------
      5010        2321  3 entries
SYSTEM:/> UNZIP WORK:/DOCS WORK:/Back
5000 bytes unzipped to WORK:/Back/Docs/READ.ME
10 bytes unzipped to WORK:/Back/Docs/NOTES.TXT
2 files, 5010 bytes unzipped
```

<a id="sh-ver"></a>
### VER: the versions

#### Forms

```
VER
```

#### Output

OODOS's version and build on the first line, as the banner says it at the boot (without the banner's count of CPUs,
from OODOS 2.14; "beta" after the version in a build made for trying before that version's release); the ROM BIOS's version; OOShell's, the shell's own. Then, after a
blank line, the interfaces: each group of the system's calls that is there, its number in hex, its name and its
interface version (the Programmer's Guide's `OSV_GROUPS`), the core groups on the left and the device groups on the
right. A group's version goes up each time it gains a call, a flag or a field; a group whose version is 0 isn't
there and isn't listed. A program reads the versions from `OS_VERSION`, not from VER's lines.

#### Errors

None.

#### Since

OODOS 2.0; its lines as they are now, and the shell named OOShell, from OODOS 2.9 (OOShell 12)

#### Status

**built**

#### Examples

```
SYSTEM:/> VER
OODOS 2.19 beta build 120
ROM BIOS 0.17
OOShell 24

Interfaces:
  $00 System     7      $10 Video      6
  $01 Console   11      $11 Sound      4
  $02 Memory     2      $12 Input      4
  $03 Files      2      $13 Timing     1
  $04 Processes  5      $14 Serial     1
  $05 Fonts      1      $15 OO-AP      2
  $06 Debug      1
```

<a id="sh-view"></a>
### VIEW: show a picture: a sixel image or a BMP

#### Forms

```
VIEW path
```

#### Output

The picture in the file, drawn at the cursor as a sixel image (chapter 1's [pictures](01-starting.md#terminals)), and
the prompt below it. `VIEW` knows the file's kind by its first bytes, not its name:

- **A sixel image** (a `.SIX`, as `img2sixel` writes one) is sent to the terminal as it is, as `TYPE` sends it.
- **A BMP** is turned into a sixel image on the OO-2 and drawn: uncompressed, at 1, 4, 8, 24 or 32 bits a pixel, its
  rows stored bottom-up or top-down (as Windows, a Mac's Preview and most programs save one). A picture of 1, 4 or 8
  bits keeps its own colours; one of 24 or 32 bits is given up to 256, chosen from its own, so a picture of 256 colours
  or fewer keeps them all. The screen shows each colour at 4 bits a channel (4,096 colours).

A BMP larger than the terminal is **scaled down to fit** it: to the terminal's width, and its height less a row (for the
prompt below), its shape kept, by leaving out rows and columns (nothing smoothed). On COM1, whose terminal says its
size in characters, a character is taken as 8 by 16 pixels. A sixel image is drawn as it is, whatever its size: the
screen cuts it at its right edge and scrolls for its height.

`VIEW` doesn't read PNG, JPEG or other kinds: convert one on another computer, to a sixel image (`img2sixel`) or a BMP,
and copy it to the card. ^C stops a picture between its bands of six rows (what was drawn stays); another key is
ignored. Break ends it too, and not the shell.

With its output sent to a file (`VIEW PIC.BMP > PIC.SIX`), `VIEW` writes the sixel image there instead, at the BMP's
own size, whatever the terminal: a sixel image to keep, for `TYPE` or `VIEW` to show later.

#### Errors

`VIEW: this terminal doesn't draw sixel images` (on COM1, when the terminal there doesn't say it draws them: nothing is
sent); `VIEW: path: not a picture VIEW shows (a sixel image or a BMP)`; `VIEW: path: a kind of BMP VIEW doesn't show (it
shows 1, 4, 8, 24 and 32 bits a pixel, not compressed)` (a compressed BMP, or one of 16 bits a pixel); `VIEW: path: a
damaged picture (it ends too soon)`, `VIEW: path: a damaged picture (its header)`; `VIEW: path: too large (65,535 pixels
each way at most, a row at most 64 KB)`; `VIEW: path: too wide to convert (10,921 pixels at most)` (to a file: the BMP
isn't scaled down there); `VIEW: path: not found`, `VIEW: path: a folder`, `VIEW: path: not enough memory`; `VIEW: what?
(HELP says how)`; `VIEW: word? (VIEW path)` (more than one word).

#### Since

OODOS 2.14 (OOShell 20)

#### Status

**built**

#### Examples

```
SYSTEM:/> VIEW /Documents/Pictures/PICTURE.SIX
SYSTEM:/> VIEW WORK:/Photos/BOAT.BMP
SYSTEM:/> VIEW WORK:/Photos/BOAT.BMP > WORK:/Photos/BOAT.SIX
SYSTEM:/> VIEW NOTICE.TXT
VIEW: NOTICE.TXT: not a picture VIEW shows (a sixel image or a BMP)
```

<a id="sh-which"></a>
### WHICH: what a name runs, and where the shell looks

#### Forms

```
WHICH NAME
WHICH
```

#### Output

`WHICH NAME` says what the shell would run for `NAME`, by the shell's own search
([chapter 2](02-volumes-and-programs.md#path)), so the two always agree: `NAME: built in` for a built-in;
`NAME:: a change of volume` for a volume's name alone (`WHICH APPS:`), which the shell takes as a change to that volume;
the program's path, in full, for a program (a bundle as the bundle, `EDIT.APP`), its name as the volume keeps it, and a
path found through a relative entry of `PATH` from the root, its `.` and `..` worked out; or, when there is none, the
line the shell would say.

`WHICH` alone lists `PATH`'s entries in order, one a line: each as written, then ` is ` and the folder it names now
when that isn't the same (a relative entry, read from the current folder), then why the shell passes it over, if it
does: `(empty)`, `(not found)` (a folder that isn't there, or a volume that isn't mounted), `(not a folder)` or
`(too long)`. With no entry to look in, it says `PATH is empty`.

#### Errors

`NAME: no such command or program`, with ` (PATH is empty)` or ` (SYSTEM: isn't mounted)` when that is why, as the shell
says it, and `NAME: not enough memory` when there was no room to read `PATH`, as the shell says that too;
`WHICH: one name, or none` (more than one word); `WHICH: not enough memory` (no room for WHICH's own work, or, for
`WHICH` alone, to read `PATH`).

#### Since

OODOS 2.16 (OOShell 22)

#### Status

**built**

#### Examples

```
APPS:/> WHICH DIR
SYSTEM:/System/Commands/DIR.816
APPS:/> WHICH ECHO
ECHO: built in
APPS:/> SET PATH=.;BIN;TOOLS:/OOCC/BIN;SYSTEM:/System/Commands
APPS:/> WHICH TWO
APPS:/BIN/TWO.816
APPS:/> WHICH
. is APPS:/
BIN is APPS:/BIN
TOOLS:/OOCC/BIN (not found)
SYSTEM:/System/Commands
```

<a id="sh-zip"></a>
### ZIP: make a ZIP archive of files and folders

#### Forms

```
ZIP archive path... [-0] [-Y]
```

#### Output

`archive` made (`.ZIP` added if its last name has no dot), holding each path: a file, or a folder with everything in
it, under the folder's own name; a [pattern](#patterns) too. A line for each file, `Notes/A.TXT: 3000 bytes, deflated
to 1210` (or `stored`, kept as it is when deflating doesn't make it smaller); then the count:
`3 files, 11592 bytes, zipped into WORK:/NOTES.ZIP (10318 bytes)`. `-0` stores every file without deflating, which is
quicker. An archive that is there already is replaced only after a question, `Replace WORK:/NOTES.ZIP? (Y/N)`, a key's
answer (with the input from a file, it is said and left as it is); `-Y` replaces without asking. The archive itself
is left out if it is in a folder being zipped.

The archive is an ordinary one, which a Mac, Windows or Linux opens: each file deflated, its date and time kept, a
name with a character from `$80` up written in UTF-8 and marked so. A file's type, creator and flags go in a field of
OODOS's own that other systems pass over, so `UNZIP` on an OO-2 brings them back, and a bundle is a bundle again;
locked, hidden and a folder are also written as a PC's read-only, hidden and folder marks. If `ZIP` fails part way,
the archive it was making is deleted.

#### Errors

`ZIP: path: not found` (a pattern that matches nothing too; the other paths are still zipped),
`ZIP: archive: a folder`, `ZIP: archive: is there: -Y replaces it` (asked from a file), `ZIP: -X? (-0, -Y)` (a switch
it hasn't), `ZIP: what? (HELP says how)`, and a volume's errors (`the volume is full`).

#### Since

OODOS 2.8

#### Status

**built**

#### Examples

```
SYSTEM:/> ZIP WORK:/NOTES WORK:/Notes
Notes/A.TXT: 3000 bytes, deflated to 1210
Notes/Old/B.TXT: 400 bytes, deflated to 251
Notes/NOISE.BIN: 8192 bytes, stored
3 files, 11592 bytes, zipped into WORK:/NOTES.ZIP (10318 bytes)
```
