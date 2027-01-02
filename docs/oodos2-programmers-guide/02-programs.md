# 2. Programs

How OODOS starts a native program and how the program ends. **A program is a `.816` file on an OOFS
volume** ([chapter 6](06-the-816-format.md)), run by its path through
[`$0400 PROC_RUN`](03-function-reference.md#os-0400): by the shell, when its name is typed at the
prompt ([the OODOS 2.x User's Guide](../oodos2-users-guide/02-volumes-and-programs.md#programs)), or by another
program.

## Programs from a path

A `.816` program starts as [chapter 6](06-the-816-format.md#how-a-program-starts) says: its segments wherever OODOS
put them, A its process ID, **X and Y its command line**, D its own direct page, S its stack, the data bank its data
segment's. **A program runs as if it were alone**: its parent waits in `PROC_RUN` until it ends, and it has the
console. Other programs may run beside it in the background (OODOS 2.3: [`PROC_START`](03-function-reference.md#os-0404),
and below); it can't see them but by [`PROC_LIST`](03-function-reference.md#os-0407), and shares the CPU with them.
One that runs another waits in `PROC_RUN` until the child ends, gets its exit code and how it ended, and goes on.
The child starts with its parent's current volume and folder, and its own process ID (the lowest one free, up to 64:
a program's parent is the one that ran it, [`PROC_SELF`](03-function-reference.md#os-0402)).

**The shell is a program too** ([hw/future/s8-shell.md](https://github.com/jeffersonjhunt/oodos/blob/a6404e9b7d788962a1b49dbe3af94ade737aaff6/hw/future/s8-shell.md)). At boot the
kernel mounts the card's `SYSTEM.OOF` as `SYSTEM:` and runs `SYSTEM:/System/SHELL.816`, with the path
of `SYSTEM:/System/Startup` as its command line. From OODOS 2.13 there is a shell on each terminal: that one on the main
screen's first terminal, one on each of its other terminals when it is first shown, and COM1's, whose process ID is the last (from OODOS 2.14, COM1's shell the first time with `-BOOT`, so that
it draws the boot's plates there: the User's Guide's [`LOGO`](../oodos2-users-guide/03-commands.md#sh-logo)); whenever
the shell ends (`EXIT`, Break at its prompt), the kernel runs it again, with none, in the folder it was in. Every program typed at the prompt is the child of its terminal's shell, through
`PROC_RUN`, and the shell says how it ended. A program doesn't take its parent, or the shell, to be process 2: with a shell on each terminal it may be another. With no `SYSTEM.OOF` or no
shell the kernel says why and waits at its **console**: Return tries again, ^T gives the status, Break twice leaves
for the ROM's monitor ([the User's Guide](../oodos2-users-guide/01-starting.md#when-there-is-no-shell)).

A volume is mounted by a program ([`FS_MOUNT`](03-function-reference.md#os-0300)), the shell's `MOUNT` among them,
and stays mounted after it ends.

## How it starts

A program starts as [chapter 6](06-the-816-format.md#how-a-program-starts) says. It is a process with an ID of its
own, and that ID owns, each freed when it ends:

- its segments, wherever the loader put them;
- a direct page of its own, a page of bank 0's pool;
- its stack, from the same pool;
- its command line, in a page of its own (from OODOS 2.3 outside bank 0: X and Y are a 24-bit pointer, Y its bank).

It starts in native mode, **A, X and Y 16 bits**, decimal clear, **interrupts on**; **A** its process ID, **X and Y**
its command line, **D** its direct page (wherever the pool put it: a program never assumes its address), **S** its
stack's top, with a return address on it that ends the program (below), and **the data bank** its data segment's.

## Memory while it runs

A program's memory is its segments, as the loader gave them ([chapter 6](06-the-816-format.md#segments)), and its
direct page and stack in bank 0. For more, it asks group `$02`
([hw/future/s12f-memory.md](https://github.com/jeffersonjhunt/oodos/blob/0b1c053f2ab60c67aa9040d9a4ba202337044434/hw/future/s12f-memory.md)) for **blocks**:

- **The unit is a page**, 256 bytes; a block is whole pages and starts on one. That is the kernel's own unit, the one
  the loader gives segments in, so nothing is rounded twice.
- **A block is within one bank unless the program asks otherwise.** A C object never crosses a bank
  ([chapter 4](04-c-wrappers.md#rules-for-c)), and code reaches a block by 16-bit addresses only if it is in one bank,
  so that is the default: up to 256 pages, a whole bank. `MAF_BANK` puts a block on a bank's start (with 256 pages,
  the bank is the program's); `MAF_INBANK` puts it in a bank the program names, its data segment's for instance, so
  that its absolute addresses reach the block with the data bank as it is; `MAF_CROSS` lets a block go on across
  banks, to be reached by 24-bit addresses (`[dp],Y`, a C buffer handled a bank at a time).
- **Every block is DMA's to reach:** the CPU's RAM ends below `$F00000`, where the cards' windows and the video
  aperture begin, so a block can be a sound card's load ([`SND_LOAD`](03-function-reference.md#os-1103)) or any
  other DMA's buffer. Banks 0 and 1 are never a block's: bank 0 is the pool and the system area, bank 1 OODOS.
  Nor is bank 2 (OODOS 2.3): it holds OODOS's buffers, so `MAF_INBANK` naming it gets `E_NOMEM`. The banks OODOS
  loads at boot are its own too: `$03`, `TERM.BIN`'s (OODOS 2.11), and from `$04` up, as far as it reaches,
  `OOFS.BIN`'s (from `$03` up before 2.11); a block starts after them.
- **A block is the program's own,** by its process ID, as its segments are.
  [`MEM_FREE`](03-function-reference.md#os-0201) frees a block [`MEM_ALLOC`](03-function-reference.md#os-0200)
  gave the caller, and nothing else: not another program's, not OODOS's, not the caller's own segments. What it
  hasn't freed is freed at its end, with everything else it holds. A child's blocks are the child's, freed at its
  end; neither parent nor child can free the other's. A program may hand a block's address to its child to use; it
  stays the parent's.
- **Nothing moves.** A block's address is good until it is freed: OODOS never moves memory, so there are no handles
  to lock. The price is fragmentation over a long session, which [`MEM_INFO`](03-function-reference.md#os-0202)
  shows: the free pages, and the longest run free (across banks, and within one).

```
        ; 16 pages within one bank, A, X and Y 16 bits; mab (8 bytes) and blk (4) in the data bank
        lda     #MAB_SIZE
        sta     mab + MAB_LEN
        stz     mab + MAB_FLAGS        ; within one bank
        lda     #16
        sta     mab + MAB_PAGES
        stz     mab + MAB_BANK
        lda     #.loword(mab)          ; the parameter block's address,
        ldy     #^mab                  ;   and its bank (a bank relocation)
        ldx     #MEM_ALLOC
        jsl     OS_CALL
        bcs     nomem                  ; E_NOMEM, E_FULL or E_BADARG in A
        sta     blk                    ; A the address in its bank,
        stx     blk + 2                ;   X the bank
```

## How a program ends

The kernel says nothing when a program ends: its parent reports the end (the shell's words are in
[the User's Guide](../oodos2-users-guide/02-volumes-and-programs.md#how-a-program-ended)).

| How | Its exit code | `PROC_RUN`'s how |
|---|---|---|
| [`$0001 OS_EXIT`](03-function-reference.md#os-0001) | A | `PW_EXIT` |
| `RTL` from its entry, with the stack as it started | A | `PW_EXIT` |
| Break (the USB keyboard's Pause; on COM1, a break on the line), while it runs | `E_BREAK` (7) | `PW_BREAK` |
| `BRK` or `COP` in its code | `E_FAULT` (8) | `PW_FAULT` |
| its stack's guard changed (OODOS 2.3, below) | `E_FAULT` (8) | `PW_FAULT` |

Whichever way it ends, **its files are closed, then its devices are put back as they were before it opened them
([chapter 7](07-devices.md#the-rules-every-device-group-shares)), and then everything its ID holds is freed**: its segments or pages,
its direct page, its stack and its command line, and the blocks it allocated and didn't free. Its process record
keeps its exit code until its parent collects it: its parent's `PROC_RUN` returns the code and how it ended
(`PW_EXIT`, `PW_BREAK` or `PW_FAULT`), or, for a program started by `PROC_START`, its parent's
[`PROC_WAIT`](03-function-reference.md#os-0405) does: the end is the parent's to report. Break and a fault end only
the program, never its parent. [`PROC_KILL`](03-function-reference.md#os-0406) ends a program as Break would
(`E_BREAK`, `PW_BREAK`).

**The stack's guard** (OODOS 2.3): the lowest word of a program's stack is OODOS's, a value it checks when the program
waits in a call and when it ends. A program whose stack has reached it ends as a fault: it has run out of stack, and
may have written over another's memory. A program asks for the stack it needs, and a little more
([chapter 6](06-the-816-format.md)).

**Break** is the foreground's (below): while the program that has the console runs its own code, Break ends it at
once. While it is inside a call, OODOS ends it when the
call returns, or while the call waits (a program waiting in [`CON_IN`](03-function-reference.md#os-0101) for a key
is ended by Break). **Break throws away the keys typed ahead**, in the console's queue, so that what was typed for
the program stopped doesn't reach the shell. Break at the shell's prompt ends the shell, like any
program: the kernel says so ("OODOS: Break (another within a second: the ROM's monitor)") and runs the shell again.
**A second Break within a second of the first leaves OODOS for the ROM's monitor**, whatever each one stopped, with
a ROM of BIOS 0.8 or later (older ones couldn't be left safely; OODOS then stays and says so). OODOS syncs its
volumes first. [`$0006 OS_MONITOR`](03-function-reference.md#os-0006) does the same for a program (the shell's
`MONITOR`).

**Break on COM1** (OODOS 2.14): COM1's terminal has its own Break, a break received on its line (a terminal's "Send
Break"). It ends COM1's foreground program as Break ends the main screen's, in its own code at once and in a call when
the call returns or while it waits, and throws away COM1's keys typed ahead; at COM1's prompt the shell ends and the
kernel runs it again, saying nothing. It is never counted toward the main screen's second Break: only the USB
keyboard's leaves OODOS for the monitor. The program sees nothing of the break itself: no byte comes for it.

**^C** isn't read by OODOS: it is a key like any other, for the program to read, from COM1 or the USB keyboard.

## Programs side by side

From OODOS 2.3 a program can start another without waiting for it, by
[`$0404 PROC_START`](03-function-reference.md#os-0404), and collect its end later by
[`$0405 PROC_WAIT`](03-function-reference.md#os-0405). The programs running then **share the CPU**: each runs for a
slice of the tick (10 ms) at a time, the foreground for two ticks to a background program's one, and is put aside
for the next one ready when its slice is used, wherever it is in its own code. A program waiting in a call (for a key
in `CON_IN`, a time in [`TM_SLEEP`](03-function-reference.md#os-1304), a child in `PROC_WAIT`, the SD card in a file
call) uses no CPU until what it waits for comes; one that polls should give up the rest of its slice between looks,
[`$0408 PROC_YIELD`](03-function-reference.md#os-0408). A program that never makes a call still gets only its share:
a hung one doesn't stop the others, and [`PROC_KILL`](03-function-reference.md#os-0406) ends it. The foreground, or
the program holding the display or the sound card, can ask to keep the CPU for up to 50 ms, for a stretch that must
not be broken into: [`$040A PROC_HOLD`](03-function-reference.md#os-040a).

**Files are one call at a time.** The file calls (group `$03`, and the loader's: `PROC_RUN`, `PROC_START`,
`PROC_CWD`) run one at a time, across every program: a file call made while another program's is under way waits
for it to end, then goes on, its results as if it had been made alone. While a file call waits for the SD card to
move its data, the CPU is the other programs', so a program that computes or draws goes on beside one that reads or
writes a large file. [`VID_FLOAD`](03-function-reference.md#os-100d) and
[`SND_FLOAD`](03-function-reference.md#os-1106) read their file a piece at a time the same way, so other programs'
file calls go on between the pieces. Likewise each card's calls (group `$10` for the video card, `$11` for the sound
card) run one at a time across every program, and while one waits for its card (a vertical blank, a load's piece, a
slow reply) the CPU is the other programs'. Break and
[`PROC_KILL`](03-function-reference.md#os-0406) end a program in a file call when the call ends, never in the
middle of it, so a volume is never left part way through a change.

**The console is the foreground's.** One process at a time has it: it gets the keys and Break ends it. A program run
by `PROC_RUN` from the foreground has it until it ends; one started by `PROC_START` is in the background, where
`CON_IN` waits until it is given the console ([`$0409 PROC_FG`](03-function-reference.md#os-0409)) and
[`CON_STATUS`](03-function-reference.md#os-0102) says no key. Its output still goes to the console. When the
foreground ends, the console goes back to its parent. Each line a program writes to the console (up to 256
characters, to and including its LF) appears whole; another program's lines may come between the lines of one
[`CON_WRITE`](03-function-reference.md#os-0103).

**A job parks until it is the foreground** (OODOS 2.4). A program the shell starts with `&`
([`PROC_START`](03-function-reference.md#os-0404) with `PRF_PARK`, for a shell of your own) waits, using no CPU, at
the first call that needs the person, until it is given the console; the call then goes on as it would have:

- `CON_IN`, as from any background program, unless the input stream is a file;
- [`VID_OPEN`](03-function-reference.md#os-1001);
- [`IN_OPEN`](03-function-reference.md#os-1200) or [`IN_ENABLE`](03-function-reference.md#os-1205) asking for the
  keys, the mouse, the game port or the gamepads, or with `INO_TAKE`. The sound card's events alone
  don't park it, so music plays on in the background.

`CON_STATUS` doesn't park it: it never waits, and a long job that only looks for a key to stop early should run on.
So a program that polls in a loop for a key it must have uses its share of the CPU in the background for nothing:
wait in `CON_IN` instead. What a program prints before it parks is on the screen before `FG`; one that greets the
person first can call [`CON_FG`](03-function-reference.md#os-0105) before it does. Once it has been the
foreground, a program parks no more: that is, only `CON_IN` and `CON_FG` wait for it to be the foreground again. What
it runs or starts before then parks as it does.

**A program's children outlive it.** If it ends while a child it started is still running, the child goes to its
nearest ancestor that asked for orphans ([`$040B PROC_ADOPT`](03-function-reference.md#os-040b)), which can collect
it, or, with none, to OODOS, which collects it when it ends.
[`$040C PROC_KILLTREE`](03-function-reference.md#os-040c) ends a process and everything it started.

**Bank 0's pool, not the 64 process IDs, limits how many programs run at once.** Every program running, waiting for
a child or in the background holds its pages of the pool until it ends: its stack (the header's, 4 KB if it doesn't
ask: 16 pages of 256 bytes), its direct page (1 page) and a page OODOS keeps for its calls, 18 pages at the default
stack. In OODOS 2.6, with the shell at its prompt, the pool has 223 pages free (57,088 bytes): room for **12 programs
at the default stack** beside the shell. A program that knows its deepest stack use can ask for less, in its header
([chapter 6](06-the-816-format.md#the-header); in C, `cl65 --stack-size`, [chapter 4](04-c-wrappers.md)), and more
then fit: at 2 KB a program takes 10 pages, and 22 fit; at 1 KB 6 pages, and 37 fit. The shell asks for 1 KB. A start
that finds no room gets `E_NOMEM`. These figures are OODOS 2.6's, not a promise:
[`OS_STATUS`](03-function-reference.md#os-0004)'s `STB_POOL`, and `STATUS` at the prompt, say what is free.

## Threads

From OODOS 2.17 a program can run more than one **thread** of control, up to 8, its main one counted, by
[`$0413 TH_START`](03-function-reference.md#os-0413); on a card with two CPUs they run side by side, and on one they
share its slices as programs do. The threads share everything the program has: its memory, files, devices, current
folder, environment, streams and console. Each has only its own registers, stack and direct page, from bank 0's
pool (1 KB of stack unless it asks). A thread ends by returning from its entry or by
[`$0414 TH_EXIT`](03-function-reference.md#os-0414), and the main thread collects it, with its exit code, by
[`$0415 TH_JOIN`](03-function-reference.md#os-0415), or starts it detached, freed at its end.

**A thread is not a process.** It has no process ID of its own: its calls are its program's, what it allocates is
the program's, `PROC_LIST`, `STATUS` and `OS_STATUS` count programs, not threads, and `PROC_KILL` and `PROC_FG` don't
know a thread's ID. A thread's ID is its place in the process table, so the next program's ID may skip it.

**The program ends as a whole.** `OS_EXIT` from any thread, the main thread's return from `main`, a fault in any
thread, Break or a kill ends every thread first and only then frees the program's memory, so no thread runs on in
memory given back. Its parent's `PROC_WAIT` sees one end.

**Taking turns.** Threads that change the same memory take a lock first. The locks are in the program's own code
(`th_lock` and the rest, [chapter 4](04-c-wrappers.md#locks-between-threads)) and call OODOS only to sleep: a thread
that finds a lock held sleeps in [`$0417 TH_WAIT`](03-function-reference.md#os-0417), and the holder's drop wakes it by
[`$0418 TH_WAKE`](03-function-reference.md#os-0418). The two calls serve any wait of your own on a value in the
program's memory too: `TH_WAIT` sleeps while the value is what the caller saw, and OODOS looks at it again as it
takes the sleep, so a wake that comes between the caller's look and its call is never lost. A woken thread looks
again, since another may have come first. Shared values one thread reads while another writes should be bytes, or
be read and written under a lock.

## Standard streams

From OODOS 2.3 a program has three **streams**: its **input**, which [`CON_IN`](03-function-reference.md#os-0101) and
[`CON_STATUS`](03-function-reference.md#os-0102) read; its **output**, written by
[`CON_OUT`](03-function-reference.md#os-0100) and [`CON_WRITE`](03-function-reference.md#os-0103); and its **errors**,
written by [`CON_EWRITE`](03-function-reference.md#os-0104). Each is the console or an open file, and a program
normally doesn't know or ask which: the shell's `>`, `<` and `2>` choose
([the User's Guide, chapter 2](../oodos2-users-guide/02-volumes-and-programs.md#redirection)).

- **A child gets its parent's streams** when it is run or started, and is another user of their handles
  ([chapter 5](05-files.md#handles)). A program sends a child's output to a file by opening it, setting its own stream
  with [`PROC_STDIO`](03-function-reference.md#os-040d), running the child, then putting its own back and closing it.
- **Input from a file** ends with `$1A` (^Z) on every `CON_IN`, and is read in the background as in the foreground.
- **Output to a file** gathers in a buffer of the handle's, 4,096 bytes unless
  [`PROC_OUTBUF`](03-function-reference.md#os-040e) changed it, and reaches the file a bufferful at a time, so printing
  a character at a time is fast there too. The buffer is written when it is full, when a program using the handle closes
  it or ends in any way (Break, a kill and a fault too), and before anything reads, writes, opens or lists the file. So
  no program sees a file without what was printed to it, and everything printed is in the order it was printed, by the
  program, its children, and its output and errors streams if they are one handle. Only the power going, or a reset,
  loses what is still in the buffer.
- **A full volume, or a card taken out,** may stop the output some time after the calls that printed it. From then on
  the file takes no more: `CON_WRITE`'s count is short, usually 0. A count that isn't short only says the characters
  were taken. Whether they all reached the file is told when the handle is let go of for the last time: by
  [`FS_CLOSE`](03-function-reference.md#os-0305), or, when that is a program's end, by its parent's
  [`PROC_WAIT`](03-function-reference.md#os-0405) (`PWB_OUT`; `PROC_RUN` doesn't tell it). The shell tells the person.
- **Break and `PROC_KILL`** end a program between pieces of its output, 4,096 characters at most, never in the middle of
  one.
- **Messages for the person** (what failed, how it is used) go to the errors stream.

## Debugging a program

From OODOS 2.14 a program has a **debug channel** for lines meant for its developer, not its user: the debug group,
[`$06`](03-function-reference.md#group-06-debug). A debug line is sent at once, apart from the program's own output,
wherever the program runs: on a terminal that isn't shown, in the background, with its output sent to a file, or
while it holds the display, when nothing it prints shows until it gives the display back
([chapter 8](08-video.md#holding-the-display)). Where the lines go is the user's to choose, with the shell's
[`DEBUG`](../oodos2-users-guide/03-commands.md#sh-debug): COM1 (the start), COM2, a file, or nowhere.

In C, [`os.h`](04-c-wrappers.md) gives three calls:

```c
#include "os.h"

dbg_printf(DBG_DEBUG, "loaded %u entries from %s", n, path);    /* formatted, like printf, one line */
dbg_write(DBG_ERROR, "the table is full");                       /* a string as it is */
if (dbg_level() >= DBG_TRACE)                                    /* a costly line only when it is wanted */
    dump_table();
```

Each line has a **level**: `DBG_ERROR`, `DBG_WARN`, `DBG_INFO`, `DBG_DEBUG` or `DBG_TRACE`, from the most to the
least important. OODOS sends only those at or above the level set, `DBG_INFO` at the start, so lines for a developer's
eyes go at `DBG_DEBUG` or `DBG_TRACE` and cost a user nothing: `dbg_printf` asks the level first and doesn't format a
line that won't be sent. The developer turns them on at the prompt, `DEBUG DEBUG` or `DEBUG TRACE`, or for every start
with that line in `/System/Startup`. A line is at most 160 characters (more is cut, with a `~`); a string with LFs in
it is a line each.

On COM1 each line comes as the level's letter and the text, coloured by its level (errors red, warnings yellow, debug
cyan, trace dim), on a line of its own between the shell's, never inside one. Before it, invisible on a terminal,
is a marker with its level, the program's process ID and its name, `ESC _ d ; L ; pid ; name ESC \`, by which the
emulator's Debug window takes the debug lines out of COM1's and shows which program sent each. COM1 also gets the
setting, `ESC _ s ; dest ; L ESC \`, as OODOS starts and each time `DEBUG` sets it, so the Debug window can show it
([the function reference](03-function-reference.md#group-06-debug) has both formats). In a file each line is the
letter, a space and the text, nothing else.

**Debug lines never slow the program.** They wait in a ring of 2 KB for their place, and one that doesn't fit is
dropped and counted: COM1 sends about 1,900 bytes a second, so a program that writes trace lines in a loop loses some,
and a line `W -- N debug lines dropped` says how many before the next that fits. `DEBUG` alone says the total. A
program that needs every line writes fewer of them, or pauses between bursts.

In assembly, [`DBG_WRITE`](03-function-reference.md#os-0600) takes the string's pointer as any call does, and the
level in Y's high byte:

```asm
        lda     #.loword(msg)
        ldy     #(DBG_DEBUG << 8) | ^msg ; the level in Y's high byte, the bank in its low
        ldx     #DBG_WRITE
        jsl     OS_CALL                  ; A: DBG_SENT, DBG_FILTERED or DBG_DROPPED
```

A program that must also run on OODOS before 2.14 needs nothing more: there the calls are `E_NOFUNC`, which
`dbg_write` and `dbg_level` take as filtered out and `dbg_printf` as nothing to do. Before 2.14 the only way was
an `ESC _ ... ESC \` string written to the console; it still works as it did, but it is console output, not a debug
line: it has no level, waits behind the program's other output, and `DEBUG` doesn't send it anywhere.

## While it runs

The console's input is the program's: OODOS reads no control keys of its own while a program runs (the shell reads
^T at its prompt, by [`$0004 OS_STATUS`](03-function-reference.md#os-0004)), but for the keys for looking back:
from OODOS 2.10 the console keeps Shift with Page Up, Page Down, Up or Down, and Esc while the user looks back
([group `$01`](03-function-reference.md#group-01-the-console)). Keys typed while the program runs (on
COM1 or the USB keyboard) wait in the console's queue for its [`CON_IN`](03-function-reference.md#os-0101); any it
leaves are the next reader's when it ends (the shell's), unless it ended by Break. An interrupt from a card no driver
claims is still counted and its card silenced, but the report waits until a program asks for it,
[`$0005 OS_NOTICE`](03-function-reference.md#os-0005), as the shell does before each prompt.
