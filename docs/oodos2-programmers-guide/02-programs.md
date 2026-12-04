# 2. Programs

How OODOS starts a native program and how the program ends. **Since stage S7 a program is a `.816` file on an OOFS
volume** ([chapter 6](06-the-816-format.md)), run by its path: by another program through
[`$0400 PROC_RUN`](03-function-reference.md#os-0400), or by ^R at the kernel's idle loop, which runs `START.816`
(below). S4's way, a program put in memory at `$020000` by whoever is testing it, is kept for the tests, and comes
first for ^R. The ways a program ends, and its memory freed by its owner, are the same for both.

## Programs from a path

A `.816` program starts as [chapter 6](06-the-816-format.md#how-a-program-starts) says: its segments wherever OODOS
put them, A its process ID, **X and Y its command line**, D its own direct page, S its stack, the data bank its data
segment's. **One program runs at a time**: one that runs another waits in `PROC_RUN` until the child ends, gets its
exit code and how it ended, and goes on. The child starts with its parent's current volume and folder, and its
own process ID (the next free one: a program's parent is the one that ran it, [`PROC_SELF`](03-function-reference.md#os-0402)).
Programs nest up to seven deep.

**^R** at the idle loop (after the banner, the line "Idle: ... ^R runs 02:0000 or START.816.") runs, in order:

1. the S4 program at `$020000`, if an `OO2P` header is there (below);
2. otherwise **`/START.816` on the first mounted volume**, with no command line, as process 2. With no volume
   mounted, or no such file, or one the loader refuses, OODOS says why: "OODOS: no OO2P image at 02:0000, and
   /START.816 on the first volume can't be run: error n" (the code is [chapter 1](01-the-system-call.md#errors)'s),
   or, without `OOFS.BIN`, "OODOS: no program: no OO2P image at 02:0000, and no file calls for START.816".

A volume is mounted by a program ([`FS_MOUNT`](03-function-reference.md#os-0300)) and stays mounted after it ends;
the shell (stage S8) will mount the boot volume and run programs by name.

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

At the kernel's idle loop, **^R**, on COM1 or the USB keyboard, starts the program at `$020000` if its `OO2P` header
is there (otherwise `START.816`, above). The kernel reads its header and refuses one it can't run, saying why:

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

| How | Its exit code | The kernel says |
|---|---|---|
| [`$0001 OS_EXIT`](03-function-reference.md#os-0001) | A | "OODOS: program 2 ended, exit code n" |
| `RTL` from its entry, with the stack as it started | A | the same |
| Break (the USB keyboard's Pause), while it runs | `E_BREAK` (7) | "OODOS: program 2 ended by Break, exit code 7" |
| `BRK` or `COP` in its code | `E_FAULT` (8) | "OODOS: program 2 ended by BRK at bb:aaaa, exit code 8" (or COP), the instruction's address |

Whichever way it ends, **its files are closed and then everything its ID holds is freed**: its segments or pages,
its direct page, its stack and its command line, and in later stages whatever else it allocated. Its process record
keeps its exit code until the next program. Then the kernel's idle loop goes on, or, for a program another ran, its
parent's `PROC_RUN` returns the code and how it ended (`PW_EXIT`, `PW_BREAK` or `PW_FAULT`), and the kernel says
nothing: the end is the parent's to report. Break and a fault end only the running program, never its parent.

**Break** while the program runs its own code ends it at once. While it is inside a call, OODOS ends it when the
call returns, or while the call waits (a program waiting in [`CON_IN`](03-function-reference.md#os-0101) for a key
is ended by Break). With no program running, Break is said ("OODOS: Break (another within a second: the ROM's
monitor)"), and **a second Break within a second leaves OODOS for the ROM's monitor**, with a ROM of BIOS 0.8 or later
(older ones couldn't be left safely; OODOS then stays and says so).

**^C** isn't read by OODOS: it is a key like any other, for the program to read, from COM1 or the USB keyboard.

## While it runs

The console's input is the program's: OODOS's idle loop, which reads ^T and ^R, doesn't run. Keys typed while the
program runs (on COM1 or the USB keyboard) wait in the console's queue for its
[`CON_IN`](03-function-reference.md#os-0101); any it leaves are the idle loop's when it ends. An interrupt from a
card no driver claims is still counted and its card silenced, but the report waits for the program's end.
