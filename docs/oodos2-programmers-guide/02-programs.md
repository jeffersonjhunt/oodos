# 2. Programs

How OODOS starts a native program and how the program ends, **as stage S4 has it**. S4 has no loader and no file
system yet: a program is put in memory by whoever is testing it, and the kernel starts it from a key at its idle
loop. Stage S7's loader replaces the start (a program run from a path, in the `.816` format) and keeps the rest:
the registers a program starts with, the ways it ends, and its memory freed by its owner.

## The program header

A program is linked to run at `$020000` (bank `$02`), and starts with a 16-byte header, little-endian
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

At the kernel's idle loop (after its banner, the line "Idle: ... ^R runs 02:0000."), **^R**, on COM1 or the USB
keyboard, starts the program at `$020000`. The kernel reads its header and refuses one it can't run, saying why:

- "OODOS: no program at 02:0000 (no OO2P header)";
- "OODOS: the program's header at 02:0000 isn't one S4 runs" (a length, pages, stack or entry out of range);
- "OODOS: the program's pages at 02:0000 aren't free", or "OODOS: no memory for the program".

Otherwise it makes the program a process, **ID 2**, and gives it, each owned by that ID:

- its pages from `$020000`, `PH_PAGES` of them, as one run of the page allocator;
- a direct page of its own, a page of bank 0's pool;
- its stack, `PH_STACK` rounded up to pages, from the same pool.

The program starts at `PH_ENTRY` with:

- native mode, **A, X and Y 16 bits**, decimal clear, **interrupts on**;
- **A** its process ID; X and Y 0;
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

Whichever way it ends, **everything its ID holds is freed**: its pages, its direct page and its stack, and in later
stages whatever else it allocated. Its process record keeps its exit code until the next program. Then the kernel's
idle loop goes on.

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
