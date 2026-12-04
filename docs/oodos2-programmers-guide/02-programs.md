# 2. Programs

How OODOS starts a native program and how the program ends. **Since stage S7 a program is a `.816` file on an OOFS
volume** ([chapter 6](06-the-816-format.md)), run by its path through
[`$0400 PROC_RUN`](03-function-reference.md#os-0400): since stage S8, by the shell, when its name is typed at the
prompt ([the OODOS 2.x User's Guide](../oodos2-users-guide/02-volumes-and-programs.md#programs)), or by another
program. S4's way, a program put in memory at `$020000` by whoever is testing it and started by ^R, is kept for the
tests in the **debugging kernel** only (below). The ways a program ends, and its memory freed by its owner, are the
same for both.

## Programs from a path

A `.816` program starts as [chapter 6](06-the-816-format.md#how-a-program-starts) says: its segments wherever OODOS
put them, A its process ID, **X and Y its command line**, D its own direct page, S its stack, the data bank its data
segment's. **One program runs at a time**: one that runs another waits in `PROC_RUN` until the child ends, gets its
exit code and how it ended, and goes on. The child starts with its parent's current volume and folder, and its
own process ID (the next free one: a program's parent is the one that ran it, [`PROC_SELF`](03-function-reference.md#os-0402)).
Programs nest up to seven deep.

**The shell is a program too** (stage S8, [hw/future/s8-shell.md](../../hw/future/s8-shell.md)). At boot the
kernel mounts the card's `SYSTEM.OOF` as `SYSTEM:` and runs `SYSTEM:/System/SHELL.816` as process 2, with the path
of `SYSTEM:/System/Startup` as its command line; whenever the shell ends (`EXIT`, Break at its prompt), the kernel
runs it again, with none, in the folder it was in. Every program typed at the prompt is the shell's child, through
`PROC_RUN`, so it is process 3 or more, its parent 2, and the shell says how it ended. With no `SYSTEM.OOF` or no
shell the kernel says why and waits at its **console**: Return tries again, ^T gives the status, Break twice leaves
for the ROM's monitor ([the User's Guide](../oodos2-users-guide/01-starting.md#when-there-is-no-shell)).

A volume is mounted by a program ([`FS_MOUNT`](03-function-reference.md#os-0300)), the shell's `MOUNT` among them,
and stays mounted after it ends.

## S4's program header

An S4 program is linked to run at `$020000` (bank `$02`), and starts with a 16-byte header, little-endian
([`os.inc`](../../oodos2/include/os.inc)'s `PH_` names):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 4 | `PH_MAGIC` | `OO2P` |
| 4 | 2 | `PH_LEN` | the header's length: `PH_SIZE` (16) or more |
| 6 | 2 | `PH_PAGES` | the 256-byte pages the program takes from `$020000`, 1-256: its code, its data, its BSS and any room it wants |
| 8 | 2 | `PH_STACK` | its stack in bytes, 0 for the default 4096; at most 16384; rounded up to pages |
| 10 | 2 | `PH_FLAGS` | reserved, 0 |
| 12 | 3 | `PH_ENTRY` | where it starts: an address in bank `$02` inside its pages, past the header |
| 15 | 1 | | reserved, 0 |

The C runtime's start ([chapter 4](04-c-wrappers.md#how-a-c-program-is-built)) writes it for a C program; an
assembly program writes its own.

## How it starts

**Only the debugging kernel** (`make -C oodos2/kernel DEBUG=1`, which the tests of stages S2-S7 boot) keeps ^R.
There, at the kernel's console, **^R**, on COM1 or the USB keyboard, starts the program at `$020000` if its `OO2P`
header is there; without one it says "OODOS: no OO2P image at 02:0000". (S7's `START.816`, which ^R ran when there
was no header, went with S8: the shell runs programs by name.) The kernel reads the header and refuses one it can't
run, saying why:

- "OODOS: the program's header at 02:0000 isn't one S4 runs" (a length, pages, stack or entry out of range);
- "OODOS: the program's pages at 02:0000 aren't free", or "OODOS: no memory for the program".

Otherwise it makes the program a process, **ID 2**, and gives it, each owned by that ID:

- its pages from `$020000`, `PH_PAGES` of them, as one run of the page allocator;
- a direct page of its own, a page of bank 0's pool;
- its stack, `PH_STACK` rounded up to pages, from the same pool.

The program starts at `PH_ENTRY` with:

- native mode, **A, X and Y 16 bits**, decimal clear, **interrupts on**;
- **A** its process ID; X and Y a pointer to an empty command line (S7: as a `.816` program's, X the address and Y
  the bank);
- **D** its direct page (wherever the pool put it: a program never assumes its address);
- **S** its stack's top, with a return address on it that ends the program (below);
- **the data bank** `$02`, its own.

## How a program ends

The kernel speaks for a program it started itself, S4's by ^R; for a program the shell or another program ran, it says
nothing, and the parent reports the end (the shell's words are in
[the User's Guide](../oodos2-users-guide/02-volumes-and-programs.md#how-a-program-ended)). What the kernel says for
S4's:

| How | Its exit code | The kernel says |
|---|---|---|
| [`$0001 OS_EXIT`](03-function-reference.md#os-0001) | A | "OODOS: program 2 ended, exit code n" |
| `RTL` from its entry, with the stack as it started | A | the same |
| Break (the USB keyboard's Pause), while it runs | `E_BREAK` (7) | "OODOS: program 2 ended by Break, exit code 7" |
| `BRK` or `COP` in its code | `E_FAULT` (8) | "OODOS: program 2 ended by BRK at bb:aaaa, exit code 8" (or COP), the instruction's address |

Whichever way it ends, **its files are closed and then everything its ID holds is freed**: its segments or pages,
its direct page, its stack and its command line, and in later stages whatever else it allocated. Its process record
keeps its exit code until the next program. Then, for a program another ran, its parent's `PROC_RUN` returns the
code and how it ended (`PW_EXIT`, `PW_BREAK` or `PW_FAULT`), and the kernel says nothing: the end is the parent's to
report. Break and a fault end only the running program, never its parent.

**Break** while the program runs its own code ends it at once. While it is inside a call, OODOS ends it when the
call returns, or while the call waits (a program waiting in [`CON_IN`](03-function-reference.md#os-0101) for a key
is ended by Break). **Break throws away the keys typed ahead**, in the console's queue, so that what was typed for
the program stopped doesn't reach the shell (S8, PROPOSED). Break at the shell's prompt ends the shell, like any
program: the kernel says so ("OODOS: Break (another within a second: the ROM's monitor)") and runs the shell again.
**A second Break within a second of the first leaves OODOS for the ROM's monitor**, whatever each one stopped, with
a ROM of BIOS 0.8 or later (older ones couldn't be left safely; OODOS then stays and says so). OODOS syncs its
volumes first. [`$0006 OS_MONITOR`](03-function-reference.md#os-0006) does the same for a program (the shell's
`MONITOR`).

**^C** isn't read by OODOS: it is a key like any other, for the program to read, from COM1 or the USB keyboard.

## While it runs

The console's input is the program's: OODOS reads no control keys of its own while a program runs (the shell reads
^T at its prompt, by [`$0004 OS_STATUS`](03-function-reference.md#os-0004)). Keys typed while the program runs (on
COM1 or the USB keyboard) wait in the console's queue for its [`CON_IN`](03-function-reference.md#os-0101); any it
leaves are the next reader's when it ends (the shell's), unless it ended by Break. An interrupt from a card no driver
claims is still counted and its card silenced, but the report waits until a program asks for it,
[`$0005 OS_NOTICE`](03-function-reference.md#os-0005), as the shell does before each prompt.
