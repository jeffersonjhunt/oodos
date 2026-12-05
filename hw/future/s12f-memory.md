# S12f: the memory group #

What part f of [stage S12](oodos2.md) built, on branch `feat/s12f-memory` (2026-12-05), off S12e's main (build 14);
it is **build 15**. The owner decided on 2026-12-05 that the memory group is part of 2.0, built before the freeze,
rather than deferred to 2.1 as the freeze's item 8 recommended (`hw/future/freeze-2.0.md` on branch
`docs/freeze-2.0`, "Decided", item 8): "allocate, free and info for pages and banks, owned by the caller's ID over the
kernel's allocator, and freed at the program's end". It fills D1's group `$02` ([oodos2.md](oodos2.md#d1-the-interface-how-a-native-program-calls-oodos)),
reserved for memory since S4, over S3's page allocator ([s3-irq-mem.md](s3-irq-mem.md#the-allocator)), D3's
option (a) ([oodos2.md](oodos2.md#d3-memory-the-program-format-and-the-loader)), with D10's common rule of ownership
by the process ID and the order of a program's end ([oodos2.md](oodos2.md#the-device-groups-common-rules)). The
program's guide is the Programmer's Guide's [chapter 2, "Memory while it runs"](../../docs/oodos2-programmers-guide/02-programs.md#memory-while-it-runs);
the entries are chapter 3's `os-0200` to `os-0202`. Each choice the brief didn't settle is marked **PROPOSED**, with
a recommendation; they are gathered at the end.

**The build number and the freeze.** This stage raises `OS_BUILD` to 15, so **the 2.0 release will be build 16**,
not the 15 `freeze-2.0.md` names (its item 5); that document is being corrected on its own branch.

**The short version.**

- **Three calls,** group `$02`, interface version 1 (`OS_IFACE_MEM`):
  - `MEM_ALLOC` (`$0200`), A/Y a block (`MAB_`, 8 bytes: its length, `MAF_` flags, the pages, a bank): a block of
    whole pages, the caller's; A the address's low word and X its bank. Within one bank unless `MAF_CROSS`;
    `MAF_BANK` from a bank's start; `MAF_INBANK` in the bank `MAB_BANK` names.
  - `MEM_FREE` (`$0201`), A/Y the block's address: frees a block `MEM_ALLOC` gave the caller, and nothing else.
  - `MEM_INFO` (`$0202`), A/Y a block (`MIB_`, 18 bytes, its length word the room): the RAM, the pages free, the
    longest free run (across banks, and within one), and what the caller holds (its pages, its blocks and their
    pages, its pool pages).
- **The unit is the allocator's page, 256 bytes.** A block is at most 256 pages (a whole bank) within one bank; with
  `MAF_CROSS`, as long as the longest free run. Every block is in the CPU's RAM, below `$F00000` (DMA reaches it), and
  never in banks 0 and 1 (OODOS's: `mem_init` holds them).
- **Ownership:** each block is a run of S3's table owned by the caller's process ID (`PR_ID`), marked with a new run
  flag, `MF_PROG`, the memory group's. `prog_end` already freed everything the ID holds last (files, then devices,
  then `k_owner_free`), so a program's unfreed blocks go at its end by exit, `RTL`, a fault or Break, with nothing
  new in the end's path. A child's blocks are its own ID's.
- **The kernel:** `memgrp.s`, new (the group's handlers and table); `mem.s` gains `mem_alloc_in` (a run within a
  given bank), `mem_free_prog` (frees only an `MF_PROG` run), `mem_largest` and `mem_held` (for `MEM_INFO`).
- **The `.816` header's reserved bytes** (+28 to +31) are now refused unless 0, by the loader and by `mk816.py`, as
  [chapter 6](../../docs/oodos2-programmers-guide/06-the-816-format.md#the-header) already said (the owner's
  approval in the same decisions).
- **`OS_BUILD` 15;** group `$02` at version 1 in `OS_VERSION`'s table and the shell's `VER`. No new error code; no
  existing call's meaning changed.

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/memgrp.s` | new: `MEM_ALLOC`, `MEM_FREE` and `MEM_INFO`'s handlers, the group's table `g_mem` |
| `oodos2/kernel/mem.s` | `mem_alloc_in` (a bank's window in `fit`), `mem_free_prog` (`mem_free` with the flags the run must have), `mem_largest`, `mem_held` |
| `oodos2/kernel/kernel.inc` | `MF_PROG`; the new routines' names; `OS_BUILD` 15 |
| `oodos2/kernel/oscall.s` | group `$02` in `grp_n`, `grp_tab` and `grp_ver` (`MEM_OPS`, `OS_IFACE_MEM`) |
| `oodos2/kernel/Makefile` | `memgrp.o` |
| `oodos2/include/os.inc`, `os.h` | `MEM_ALLOC`, `MEM_FREE`, `MEM_INFO`, `OS_IFACE_MEM`, `MEM_PAGE`, `MEM_BANK`, `MAF_`, `MAB_`, `MIB_`; `struct mem_block`, `struct mem_info`, the wrappers' prototypes |
| `oodos2/lib/os.c` | `mem_alloc`, `mem_free`, `mem_info` |
| `tools/os_names.py` | `MEM_` and `MAF_` compared |
| `oodos2/fs/ld.c`, `tools/mk816.py` | the header's reserved bytes refused unless 0 |
| `test/oo2/progs/memt.c`, `test_oo2_memory.cpp` | the group's tests (below) |
| `test/oo2/progs/mkapps.py`, `test_oo2_run.cpp`, `tools/test_mk816.py` | a `.816` with a reserved header byte set, refused |
| `test/oo2/kernel_rig.h`, `test_oo2_call.cpp`, `test_oo2_shell.cpp` | build 15; group `$02`'s version 1 |
| the Programmer's Guide | chapter 1's group table; chapter 2's "Memory while it runs"; chapter 3's group `$02` (`os-0200` to `os-0202`) and `OSV_GROUPS`; chapter 4's wrappers; the README; `docs/index/functions2.json` |
| the User's Guide | `VER`'s example (build 15, `$02 1`) |

## The calls ##

Every handler takes the owner from the running process's record (`k_cur`'s `PR_ID`), so a call is always the
caller's own: a program can't name another owner.

**`MEM_ALLOC`** reads its block (`MAB_LEN` 8 or more), turns the flags into the allocator's: always `MF_PROG`;
`MF_NOCROSS` unless `MAF_CROSS` (and then 256 pages at most); `MF_BANK` for `MAF_BANK`. With `MAF_INBANK` the bank
goes to `mem_alloc_in`, which sets a window for `fit`: the run starts no lower than the bank's first page and ends by
its last, first fit within it as anywhere else. The run's first page comes back as the address: A its low byte
times 256 (the address in its bank), X its bank. Refusals: `E_BADARG` (the block short, an unknown flag bit, 0 pages,
more than 256 without `MAF_CROSS`, `MAF_INBANK` with `MAF_CROSS` or with bank 0, 1 or a bank past the RAM, a
`MAB_BANK` not 0 without `MAF_INBANK`); the allocator's own, through `k_oserr`: `E_NOMEM` (no run that long, where
asked), `E_FULL` (S3's table of runs full).

**`MEM_FREE`** turns the address into a page: `E_BADARG` if it isn't on a page's start, is in bank 0 or 1, or is past
the RAM's end. Then `mem_free_prog`: the run starting at that page, the caller's, with `MF_PROG`; anything else is
`E_NOTFOUND` (no run starts there, another's run, the caller's own segment, OODOS's). Only a block's first page frees
it: the middle of one is `E_NOTFOUND`.

**`MEM_INFO`** fills its record from the allocator: `m_pages` (the RAM), `mem_avail` (the free pages),
`mem_largest` (one walk of the gaps between runs: the longest gap, and the longest piece of one within a bank, each
gap cut at the bank boundaries it crosses), `mem_held` (the caller's runs: pages, `MF_PROG` runs and their pages) and
a count of the pool's owner bytes. It copies as much as the caller's room holds, as `OS_VERSION` and `OS_STATUS` do.

## The tests ##

**`test_oo2_memory`,** on the emulator, kit `oo2/0.8`, booted to the shell from `progcard.img` like S12a's and
S12b's; `progs/memt.c` is a C program the shell runs as `MEMT`, with a script on its command line, saying what each
call did. The test holds what the program is told against the allocator's own records, read through the rig by the
kernel's labels (`m_runs`, `m_n`, `m_pages`, `m_used`, `b0_own`), each read while the program waits at a `sync` so
nothing moves under it.

| Case | What it holds |
|---|---|
| blocks are allocated where asked, written, read back and freed by their owner | 1, 16 pages; a whole bank (256, `MAF_BANK`: its address `bb:0000`); 300 pages with `MAF_CROSS`; 4 in the bank the program's variables are in (`MAF_INBANK`); each on a page, not in banks 0 and 1, below `$F00000`, the one-bank ones within a bank, none overlapping; each written with a pattern and read back whole; `MEM_INFO`'s figures at each step against the kernel's (the RAM, the free pages, the caller's pages, blocks and pool pages), the free less and the held more by exactly the pages given, `OS_STATUS`'s free bytes the same; each block a run of the program's ID, its pages, `MF_PROG`, `MF_NOCROSS` but for the crossing one, `MF_BANK` for the bank's; each freed, the figures back as they were |
| running out of pages or of the allocator's table is refused and everything comes back | whole banks until refused, then the longest piece in a bank until refused: `E_NOMEM`; `MEM_INFO` 0 free, 0 longest; every free page the program's; a page more, within a bank or across, `E_NOMEM`; after its end, nothing of its ID's and the allocator's used pages as before it ran. Then a page at a time until `E_FULL`; one freed and one taken again; after its end, the same |
| bad arguments and blocks not the caller's are refused | `MEM_ALLOC`'s nine `E_BADARG`s (0 pages, 257 in a bank, an unknown flag, `MAF_CROSS` with `MAF_INBANK`, banks 0, 1 and past the RAM, `MAB_BANK` without `MAF_INBANK`, a short block); `MEM_FREE`: a block's middle and a block freed twice `E_NOTFOUND`, an address off a page, in bank 0, in bank 1 and past the RAM `E_BADARG`, `OOFS.BIN`'s pages at `03:0000` (the kernel's) `E_NOTFOUND`, one of the program's own segments (its address from the rig) `E_NOTFOUND`; `MEM_INFO` with 1 byte of room `E_BADARG` and nothing written, with 4 bytes its length and total only; the allocator's table after it ended as before it ran, OODOS's runs among it |
| a child can't free its parent's block, and its own are freed at its end | the parent's block's address given to a child (`MEMT` by `PROC_RUN`): `E_NOTFOUND`; the child's own ID, and its two blocks its ID's, marked; the parent's block still the parent's; the child's exit code 9; after it, nothing of the child's ID's, the parent's figures as before, its block its own to free |
| every block is freed at the program's end by exit, by a fault and by Break | four blocks (one-bank, a bank, across banks, in its bank) held, then `OS_EXIT` (exit code 3), `BRK` and Break (the USB keyboard's Pause) in turn: each time nothing of its ID's left, in the allocator's table or the pool's owner bytes, and the used pages as before |

**`test_oo2_run`'s** refusals gain `RESERVED.816` (`mkapps.py`: ASM.816 with +28 set to 1, first refused by
`mk816.read816`): `E_BADPROG`, nothing taken. **`tools/test_mk816.py`** refuses each of +28 to +31 set.
**`test_oo2_call`** and **`test_oo2_shell`** say build 15 and group `$02` at 1; `kernel_rig.h`'s title is build 15.

**Proportional:** no mutants; no sizes or cycles pinned. The RAM, the free pages and the banks taken are read from
the kernel and compared, never written in; the run table's size isn't pinned (the `E_FULL` case counts what it got).

**The gate:** `tools/check.sh` with `OOE_6502_BUILD`, every step, under the shared `GATE.lock`; and a fresh
`cmake --build -j 8` of `test/oo2` from an empty build tree.

## What D1-D14 and the brief didn't settle (PROPOSED) ##

1. **P1. The unit is the allocator's page, 256 bytes.** A block is whole pages on a page's start. *Recommendation:*
   as built: it is the unit the loader gives segments in and the allocator keeps; a 4 KB unit would waste up to
   4 KB a block and gain nothing the allocator needs.
2. **P2. A block is within one bank unless the caller asks for `MAF_CROSS`;** `MAF_BANK` for a bank's start (256
   pages: a whole bank); `MAF_INBANK` for a named bank (2 or more). *Recommendation:* as built. vbcc's objects never
   cross a bank (D2), and 16-bit addressing reaches a block only within one, so the safe form is the default; a
   program asks for the rest by name.
3. **P3. The calls' form:** `MEM_ALLOC` takes a block (`MAB_`, its length word first, D1's rule for more than one
   value) and returns the address in A and X as `VID_MAP` does, writing nothing back; `MEM_FREE` takes the address as
   D1's pointer (A and Y's low byte); `MEM_INFO` fills a block to its room. *Recommendation:* as built.
4. **P4. `MEM_FREE` frees only what `MEM_ALLOC` gave** (the run flag `MF_PROG`): never the program's own segments,
   which only its end frees, nor another's or OODOS's. *Recommendation:* as built: a program that freed its own code
   would run in memory another could be given.
5. **P5. The refusals:** `E_BADARG` for an argument or an address no block can have (off a page, banks 0 and 1, past
   the RAM); `E_NOTFOUND` for a block that isn't the caller's to free; `E_NOMEM` and `E_FULL` as the allocator says.
   No new error code. *Recommendation:* as built.
6. **P6. Blocks aren't cleared:** a block holds what its last owner left. *Recommendation:* as built; a program clears
   what it needs (the loader still zeroes BSS). A flag to have OODOS clear a block is an addition if wanted (below).
7. **P7. No limit a program:** one program may take every free page (`E_NOMEM` then meets its own children, whose
   loads fail). *Recommendation:* as built: OODOS 2.0 runs one program at a time (D8), and what it takes is freed at
   its end.
8. **P8. Nothing of bank 0's pool for programs:** a block is never in bank 0, so a program can't have a second
   direct page or a stack for its own use from this group. *Recommendation:* as built for 2.0 (deferred, below).
9. **P9. No "DMA-reachable" flag:** every block is below `$F00000`, since the CPU's RAM ends there
   (`K_PAGES_MAX`), so DMA reaches any block. *Recommendation:* as built; the guarantee is the book's.
10. **P10. `MEM_INFO`'s figures are pages,** 16 bits each (the RAM is `$F000` pages at most). *Recommendation:* as
    built; bytes are `OS_STATUS`'s.
11. **P11. The run table's room is the kernel's** (`K_RUNS`, 512, every owner's runs together), not a figure the
    book promises: a program meets it as `E_FULL`. *Recommendation:* as built; a larger table if programs meet it.
12. **P12. A block can be lent, not given:** a parent may hand a block's address to its child, which can use it but
    not free it; the parent's end frees it. *Recommendation:* as built.
13. **P13. The book's section is chapter 2's "Memory while it runs",** beside how a program starts and ends and what
    its ID owns, rather than in chapter 5 (files) or 6 (the `.816` format), which the brief offered.
    *Recommendation:* as built.

## Deferred and dropped ##

Each **deferred** item is an addition after 2.0 (a new flag, a new operation, or a field at a block's end, the
group's version raised), so 2.0's calls don't change for it:

- **A flag to clear a block** (`MAF_` with OODOS zeroing it). Deferred: a program clears what it needs, and C's
  `calloc` is the hosted library's, outside OODOS; the reserved flag bits are refused now so one can be given later.
- **Growing or shrinking a block in place** (a `MEM_RESIZE`). Deferred: runs never move, so it can only grow into
  a free gap; the hosted C library's `realloc` is its user, and that library comes after 2.0.
- **Blocks of bank 0's pool for programs** (a second direct page, stacks for helpers). Deferred: the pool is 248
  pages shared by every program's stack and direct page, up to seven deep; D8's helpers, which would want it, come
  after 2.0.
- **Giving a block to another process** (ownership changed, or shared). Deferred: one program runs at a time (D8),
  and a parent can already lend its child a block by its address.
- **A C library `malloc`** over these calls. Deferred: the hosted C library is its own work after 2.0 (it is what
  the freeze's item 8 named as needing the group); OODOS's interface is the three calls.

**Dropped:**

- **DMA-only memory (the RAM under the top megabyte) for programs.** D3 decided it is "never handed to a program as a
  pointer": the CPU can't address it. If a program ever needs it (a RAM disk), it would be by a handle and DMA
  calls, a different design, not this group's pointers.
- **A flag for "below `$F00000`".** Every block already is, by the machine's map, so the flag would mean nothing.
