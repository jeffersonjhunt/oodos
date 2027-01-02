# 2. Volumes and programs

## Volumes and paths

<!-- help: VOLUMES, PATHS -->

A **volume** is an OOFS file system, held in a file on the card, with a name: `SYSTEM` for the system volume, and
whatever name it was mounted with for the others. Up to 8 are mounted at once; [`MOUNT`](03-commands.md#sh-mount)
lists them, mounts one and unmounts one. Volumes hold **folders** and **files**; a name is found in either case
([the Programmer's Guide, chapter 5](../oodos2-programmers-guide/05-files.md) has the rules for names).

A **path** names a file or folder:

| Path | Names |
|---|---|
| `SYSTEM:/System/Startup` | on the volume `SYSTEM:`, from its root |
| `/System/Startup` | on the current volume, from its root |
| `System/Startup`, `Startup` | from the current folder |
| `..` | the folder above (`../Other`) |
| `.` | the current folder |
| `APPS:` | `APPS:`'s root, or the current folder if `APPS:` is the current volume |

The **current folder** is the prompt's. [`CD`](03-commands.md#sh-cd) changes it; so does a volume's name alone,
typed as a command: `APPS:` is `CD APPS:`. A program the shell runs starts in the shell's current folder.

A path is **511 characters at most**, its volume's name and every folder's counted; a name is 255 at most. A line is
255 (as [chapter 1](01-starting.md#typing-a-line) says), so a folder whose path is longer than a line is reached a
level at a time, with `CD` and names from the current folder. From OODOS 2.16 the prompt says the whole path there,
and these commands work there as anywhere: `DIR`, `TREE`, `COPY`, `MOVE`, `DELETE`, `INFO`, `ZIP` and `UNZIP`, and
those that go down through folders follow them to paths of 511. A path a command would make longer than that is refused by name,
`COPY: NAME: a name the rules refuse`, and never cut short to name something else; `DELETE`'s count says a folder
whose contents it can't count for that. `CD` won't go into a folder whose path would be longer than 511
(`CD: NAME: the folder's path would be longer than 511 characters`), from 2.16 `MKDIR` won't make one
(`MKDIR: NAME: the folder's path would be longer than 511 characters`), and if the current folder's path grows past 511
(a folder above it renamed longer), the prompt says so in place of the path, and `CD` to another folder goes on.
(Until 2.16 the commands stopped at 255, and the shell took a current folder longer than that for none, and went back
to `SYSTEM:/`.)

The FAT side of the card isn't a volume: its files are named only by `MOUNT`, which takes the name of an image file
there (`MOUNT WORK: WORK.OOF`).

## Programs

A command that isn't a built-in is a **program**: a `.816` file, or a **bundle** (a folder flagged as one, holding
its program as `COMMAND.816`). Most of the commands of [chapter 3](03-commands.md) are programs too, in
`SYSTEM:/System/Commands` (from OODOS 2.8: `COPY`, `DATE`, `DELETE`, `DIR`, `HELP`, `INFO`, `KILL`, `MKDIR`, `MOUNT`, `MOVE`, `RENAME`, `SETTYPE`, `TIME`, `TREE`, `TYPE`, `UNZIP`, `ZIP`; from 2.9, `FONT`; from 2.10, `CARDS`; from 2.12, `MODE`; from 2.14, `DEBUG` and `VIEW`; from 2.16, `BENCH`; from 2.17, `PLAY`). A built-in is always
the shell's own, whatever programs there are.

<a id="path"></a>
From OODOS 2.16 the shell looks for a program only in the folders the variable **`PATH`** names
([Environment](#environment), [`SET`](03-commands.md#sh-set)), in the order it names them, separated by `;`. The
card's `SYSTEM:/System/Environment` sets

```
PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications
```

so the shell looks

1. in the **current folder** (`.`), then
2. in **`SYSTEM:/System/Commands`**, the commands, then
3. in **`SYSTEM:/Applications`**, the applications, `EDIT.APP` and `BASIC.APP` (from OODOS 2.18; until then they
   were in `SYSTEM:/System/Commands`, and `PATH` had no third entry),

and in each, as the name typed, then with `.816` added, then with `.APP` added; the first that is a program is run.
`ASM` finds `ASM.816`; `TOOL` finds the bundle `TOOL.APP`, or a bundle named `TOOL`. A file is a program if its name
ends in `.816` or its type is `X816`; a folder, only if it is a bundle. A name with a `:` or a `/` in it is a path,
and is run as it is (with `.816` or `.APP` tried after it), not searched for: `APPS:/BIN/TWO.816`, `/BIN/TWO`.
[`WHICH`](03-commands.md#sh-which) says what a name runs, and where the shell looks.

**An entry of `PATH`** names a folder, as any path does, and is read from the current folder each time the shell
looks:

| Entry | For `FOO`, the shell tries |
|---|---|
| `.` | `FOO`: the current folder |
| `BIN`, `../BIN` | `BIN/FOO`, `../BIN/FOO`: from the current folder |
| `/BIN` | `/BIN/FOO`: from the current volume's root |
| `TOOLS:BIN`, `TOOLS:` | `TOOLS:BIN/FOO`, `TOOLS:FOO`: from `TOOLS:`'s root, or its current folder if `TOOLS:` is the current volume |
| `TOOLS:/BIN`, `TOOLS:/BIN/` | `TOOLS:/BIN/FOO` |

An entry the shell can't use is passed over without a word, and the next is tried: an empty one (`;;`, or a `;` at the
start or the end), a folder that isn't there or a volume that isn't mounted (Startup may mount it later), a file, a
folder that can't be read, and one so long that a name won't fit after it in a path of 511 characters, OODOS's longest
(it is never cut short). `WHICH` alone shows each entry and why one is passed over.

Write `PATH` with no spaces: a `;` after a space starts a comment, so `SET PATH=A:/BIN ;B:/BIN` sets only `A:/BIN`.
Its order is the only order: with `.` first, a `DIR.816` in the current folder runs in place of the system's `DIR`,
as any name does. To have the system's commands found first (and found a little sooner), put `.` after them:
`SET PATH=SYSTEM:/System/Commands;SYSTEM:/Applications;.`.

With **`PATH` empty** (not set, or with no entry that isn't empty) only a path runs: `DIR` says
`DIR: no such command or program (PATH is empty)`, and `SYSTEM:/System/Commands/DIR` still runs. The built-ins
work whatever `PATH` holds, so `SET PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications` at the prompt puts it right. (Until OODOS 2.14
the shell looked in the current folder and `SYSTEM:/System/Commands`, with no `PATH`, and from 2.8 looked for its
own commands in `SYSTEM:/System/Commands` first.)

A program found through a relative entry runs with its full path as its own (the 2.x Programmer's Guide,
`PROC_PATH`), as any program does.

The rest of the line, after the name and its spaces, is the program's **command line**: `ASM x4 and more` gives
`ASM.816` the line `x4 and more`. The shell waits for the program to end before its next prompt; the program has
the keyboard, and Break ends it. It may run others in turn.

A program not found is said: `FROB: no such command or program`, with ` (PATH is empty)` after it when `PATH` has no
entry to look in. One found that OODOS won't run is said with the reason, in words:
`MAGIC.816: not a program OODOS runs`.

## How a program ended

When a program ends, the shell says how, unless it ended well:

| The program | The shell says |
|---|---|
| ended with exit code 0 | nothing |
| ended with another exit code | `NAME: exit code n` |
| was stopped by Break | `NAME: ended by Break` |
| ran into `BRK` or `COP` (a fault) | `NAME: ended by a fault (BRK or COP)` |

`NAME` is the name as typed. Whichever way it ended, its files are closed and its memory freed; the shell goes on.

<a id="jobs"></a>
## Jobs: programs in the background

<!-- help: BACKGROUND -->

A program typed with **`&`** at the line's end runs **in the background**, beside the shell: the shell says its
process ID and name, `[n] NAME`, and gives the prompt back at once (OODOS 2.3, OOShell 5). Such a
program is a **job**. Several may run at once, each with its share of the CPU, and the shell and the program in the
foreground go on as before. A job reading or writing files leaves the CPU to the others while the SD card moves its
data, so a large copy in the background slows the foreground little.

```
SYSTEM:/> SPIN &
[3] SPIN
SYSTEM:/>
```

- The `&` is a word of its own, at the end: `SPIN &`, not `SPIN&`. In double quotes it is part of an argument.
  Only a program runs in the background; a built-in with `&` is refused:
  `VER: a built-in command runs in the shell, not in the background`. The commands that are programs (from OODOS
  2.8: `COPY`, `DATE`, `DELETE`, `DIR`, `HELP`, `INFO`, `KILL`, `MKDIR`, `MOUNT`, `MOVE`, `RENAME`, `SETTYPE`, `TIME`, `TREE`, `TYPE`, `UNZIP`, `ZIP`; from 2.9, `FONT`; from 2.10, `CARDS`; from 2.12, `MODE`; from 2.14, `DEBUG` and `VIEW`; from 2.16, `BENCH`; from 2.17, `PLAY`; [chapter 3](03-commands.md)) run there as any program does.
- **The keyboard and Break** stay with the foreground: the shell at its prompt, or the program it runs and waits for.
- **A job that needs you waits for `FG`** (from OODOS 2.4, for the screen too). A program that only prints runs on in
  the background. One that reads a key, uses the mouse or a gamepad, or takes the screen for itself (OOBASIC, a game,
  another shell) stops at that point: it uses no CPU and leaves the screen and the keys alone until
  [`FG`](03-commands.md#sh-fg) brings it to the foreground, where it goes on as if it had just been run. When it ends,
  the shell is back. What it printed before it stopped is on the screen already. Input from a file (`<`,
  [below](#redirection)) isn't the keyboard, so reading it stops nothing.

  ```
  SYSTEM:/> OOBASIC &
  [3] OOBASIC
  SYSTEM:/> JOBS
   ID  PARENT  STATE    NAME
    1       -  waiting  OODOS (OODOS's own)
    2       1  running  SHELL.816 (the foreground)
    3       2  waiting  OOBASIC.816 (until FG)
  SYSTEM:/> FG
  ```

- **Its output** comes to the screen as it prints, among the foreground's.
- [`JOBS`](03-commands.md#sh-jobs) lists every process; [`KILL`](03-commands.md#sh-kill) ends one, as Break would.
- A job outlives the shell: after `EXIT` or a Break at the prompt it runs on, or waits on, and `JOBS`, `KILL n` and
  `FG n` still reach it, but its end isn't said.
- `&` works in Startup too: a line `HELPER &` starts a program that runs beside the shell from the boot.

**Before each prompt** the shell says each of its jobs that has ended, once, by its ID and the name typed:

| The job | The shell says |
|---|---|
| ended with exit code 0 | `[n] NAME: done` |
| ended with another exit code | `[n] NAME: exit code n` |
| was ended by `KILL` | `[n] NAME: ended by Break` |
| ran into `BRK` or `COP` (a fault) | `[n] NAME: ended by a fault (BRK or COP)` |

A job brought to the foreground with `FG` is waited for there, and its end is said as a program's is (above).

<a id="redirection"></a>
## Redirection: output to a file, input from one

What a command says can go to a file instead of the screen, and what it reads can come from one (OODOS 2.3):

| On the line | What |
|---|---|
| `> file` | its output to the file, made, or emptied if it was there |
| `>> file` | its output added at the file's end (made if it wasn't there) |
| `< file` | its input from the file |
| `2> file`, `2>> file` | its error messages to the file, as `>` and `>>` |
| `2>&1` | its error messages to wherever its output goes |

```
SYSTEM:/> DIR > LIST.TXT
SYSTEM:/> ECHO and more >> LIST.TXT
SYSTEM:/> SORT < LIST.TXT > SORTED.TXT
SYSTEM:/> BUILD > LOG.TXT 2>&1 &
[3] BUILD
```

- It works for the shell's own commands and for programs, and, with `&` at the end, for a job: the last line above runs
  with nothing on the screen.
- The space before the file's name may be left out. A name with a space, `<` or `>` in it goes in double quotes; in
  double quotes, `<` and `>` are ordinary characters, so `ECHO "a > b"` says it.
- Error messages still come to the screen when only the output is sent to a file. A program's own go where its author
  sent them: an older program's are part of its output.
- **The output is gathered** and written to the file 4 KB at a time, and the rest when the command ends, however it ends:
  by Break or `KILL` too. You needn't wait for that to look: `TYPE`, `DIR` or any other use of the file finds everything
  printed so far. Only switching off or resetting the machine loses what hasn't been written yet, at most the last 4 KB.
  [`BUFFER`](03-commands.md#sh-buffer) changes the size.
- **The volume full, or the card taken out:** when the command ends, the shell says so:
  `NAME: not all of its output was written: the volume is full`. For a job it says it before the next prompt, with the
  job's end.
- **What can't be redirected:** a program that draws the screen itself (a game, OOBASIC, anything with windows or
  pictures) writes nothing this way, so the file stays empty.

## Startup

At boot the shell runs **`SYSTEM:/System/Startup`**, a text file, before its first prompt: each line as if typed,
in order. Its format:

- one command a line, as typed at the prompt: a built-in or a program, with its arguments;
- a line that starts with `;`, or the rest of a line after a space and a `;`, is a comment;
- blank lines are ignored; lines end with CR, LF or both; a line is 255 characters at most (a longer one is said
  and skipped);
- only the first 4095 bytes are read.

The usual use is mounting the card's other volumes:

```
; Startup: mount the work volume
MOUNT WORK: WORK.OOF
CD WORK:/
```

It is also where the console's look is set for every start: a font and (OODOS 2.12) a screen mode, each a line
([`FONT`](03-commands.md#sh-font), [`MODE`](03-commands.md#sh-mode)):

```
; Startup: the console in 800 x 600, in Gohufont
MODE 800x600
FONT Gohufont
```

And (OODOS 2.14) where programs' debug lines go, and which ([`DEBUG`](03-commands.md#sh-debug)): a developer's
card might have

```
; Startup: every debug line, to COM1
DEBUG COM1 TRACE
```

A line that fails says so and the next runs. `EXIT` in Startup ends the shell, which OODOS then starts again
without Startup. Startup runs once a boot; when the shell is started again (after Break or `EXIT`), it doesn't.
Change it with any program that writes files, or on a PC with the `oofs` tool ([chapter 4](04-making-a-card.md)).

### Environment

From OODOS 2.16 the shell has variables, a name and a value each, which [`SET`](03-commands.md#sh-set) lists, sets
and removes. Each program the shell runs gets a copy of them, its environment, and a program's children get a copy of
its own, and reads it by the system's calls (the 2.x Programmer's Guide, `PROC_ENVGET`). A program's changes never reach the program that ran
it, so a variable set inside a program is gone when it ends, and one set at the prompt lasts until that shell ends.

The variables every shell should have go in **`SYSTEM:/System/Environment`**, a text file. Every shell OODOS starts
reads it, before Startup: terminal 1's at the boot, COM1's, terminals 2 to 4's, and each shell OODOS starts again
after `EXIT` or Break, though only terminal 1's first runs Startup. A shell run by a program, or typed by name at a
prompt (`SYSTEM:/System/SHELL.816`), gets its parent's variables instead, as any program does. Its format:

- `NAME=VALUE` a line: the value is the rest of the line after `=`, but for the spaces at its end; a name is letters,
  digits and `_`, at most 31, not starting with a digit, the same name in either case;
- a line that starts with `;`, or the rest of a line after a space and a `;`, is a comment;
- blank lines are ignored; lines end with CR, LF or both;
- (OODOS 2.16) a line may be as long as a variable can be: a name of 31 characters, `=` and a value of 511, 543 in
  all, counted as the line is in the file, its comment and its spaces too, so a value of 511 leaves no room for a
  comment on its line. So a long `PATH` can be set here, though not typed: a line typed, and a line of
  Startup, which are commands, are 255 at most;
- only the first 4095 bytes are read.

```
; Environment: where the work is
WORK=WORK:/Projects
```

A line that is wrong is said, with its number, and the rest are read:
`shell: SYSTEM:/System/Environment: line 4: not NAME=VALUE`, or the name and what is wrong with it, as `SET` says it,
or `line 4: too long`.

A card made by OODOS 2.16's tools has the file, with comments and one line, the folders the shell looks in for a
program ([Programs](#path)); from 2.18, with the applications' folder after the commands':

```
; Where the shell looks for a program typed by name, in order: the current folder, the system's commands, then
; the applications.
PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications
```

A card without the file still starts, and each shell OODOS starts says so, before Startup:
`shell: SYSTEM:/System/Environment: not found, so PATH is empty`. Then only paths and the built-ins run, so a
program in Startup fails (`MODE: no such command or program (PATH is empty)`) until `SET PATH=...` is typed, or the
file is put back. A file with no `PATH` line says nothing at the start; each program not found says `(PATH is empty)`.

## Before each prompt

Before each prompt the shell:

- lets OODOS say what it kept to say: an interrupt from a card with no driver, or a card change;
- says the jobs that have ended ([above](#jobs));
- writes everything waiting to the card (so a card taken out at the prompt has all that was written);
- mounts `SYSTEM.OOF` again as `SYSTEM:` if a card change dropped it, saying
  `shell: SYSTEM.OOF mounted again as SYSTEM:` (or, once, why not); a folder on a volume that went with the card is
  left for `SYSTEM:/`.

Other volumes a card change dropped are mounted again by `MOUNT`.

## Errors

The shell says an error in words, after what failed: `TYPE: NOPE: not found`. The words, and OODOS's numbers for
them (the kernel's console says the number):

| Number | Words |
|---|---|
| 1 | no such function |
| 2 | an argument is out of range |
| 3 | not enough memory |
| 4 | not found |
| 5 | too many open (a table is full) |
| 6 | in use |
| 7 | ended by Break |
| 8 | ended by a fault |
| 9 | the device failed |
| 10 | no card in the slot |
| 11 | write-protected or read-only |
| 12 | the card was changed |
| 13 | the name is taken |
| 14 | the folder isn't empty |
| 15 | not a folder |
| 16 | a folder |
| 17 | a name the rules refuse |
| 18 | the volume is full |
| 19 | not an OOFS or CP/M volume OODOS reads |
| 20 | the volume is damaged (fsck.oofs it) |
| 21 | the clock isn't set |
| 22 | not a program OODOS runs |
| 23 | the volume can't do that (a folder on a CP/M volume, say) |
| 24 | no such device (its card isn't fitted) |
| 25 | no room in the video card's aperture |
| 26 | not a font OODOS loads |
| 27 | no OO-AP job to poll |

24 and 25 are the device groups' and come only from programs; 26 is the font manager's (`FONT`'s, and programs'); 27 the OO-AP's, from programs (OODOS 2.18). A number past these is said as `error n`. The
Programmer's Guide names each: `E_NOTFOUND` is 4
([chapter 1](../oodos2-programmers-guide/01-the-system-call.md#errors)).
