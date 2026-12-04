# Stage S3: interrupts, time and memory #

What stage S3 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s3-irq-mem` (2026-12-04; the owner
said to start it that day). It builds on S2's kernel ([s2-boot.md](s2-boot.md)) and follows D3 (memory), D5
(interrupts) and D8 (scheduling), with D1 where it touches the process record. Each choice D1-D14 didn't settle is
marked **PROPOSED**, with a recommendation; they are gathered at the end.

**The short version.** The kernel now has four more parts:

- **a dispatcher** (D5): each module ID's IVBASE entry reaches a stub in bank 0 that saves the registers, moves to the
  interrupt stack and calls the handler registered for that ID, with its own direct page and data bank;
- **a time-base** (D8): the bridge's millisecond counter mirrored into bank 0 by DMA channel 7 every millisecond, and
  the tick interrupt every 10 ms, counted by a handler registered like any driver's;
- **two allocators with owners** (D3): runs of 256-byte pages for the CPU's RAM, and the bank 0 pool for stacks and
  direct pages, a page at a time;
- **a process record** (D1, D3, D8): one for the kernel, made at boot.

The banner says the memory free, the time-base and the kernel's process, and ^T on COM1 gives a status line with the
time, the ticks and the interrupts counted. An interrupt from a card no driver claims is counted, its card silenced,
and said; one the kernel can't silence is reported and halts. S2's five boot cases still hold, with five new ones on
the emulator and ten that run the allocator's own assembly in ooe-6502's 65816 core on the host.

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/sysarea.s` | the per-ID entries and the dispatcher, in the system area; the kernel's bank 0 words (the spurious count, the mirror, the tick count, the dispatcher's pointer) |
| `oodos2/kernel/irq.s` | the handler table (`k_irqh`), `irq_register` and `irq_remove`, the kernel's `irq_unclaimed`, `k_silence` (a card's interrupts off), `k_quiet` (the take-over's, now built on it), the deferred report |
| `oodos2/kernel/time.s` | `time_init` (the mirror, then the tick), the tick's handler, `k_ms_read`, and the 1 s timeouts `k_ms_start` and `k_ms_late`, moved from `console.s` onto the mirror |
| `oodos2/kernel/mem.s` | the page allocator and the bank 0 pool |
| `oodos2/kernel/proc.s` | the process table and the kernel's record |
| `oodos2/kernel/boot.s` | the take-over starts them, in order; the banner's new lines; ^T and the deferred report in the idle loop; `fault_stuck` |
| `oodos2/kernel/console.s` | `k_dec32` (a 32-bit number in decimal); `k_dec` now uses it |
| `oodos2/kernel/kernel.inc` | the layouts and names: `IH_`, `MF_`, `OWN_`, `RUN_`, `PR_`, `K_E_`; `OS_BUILD` 2 |
| `test/oo2/kernel_rig.h` | S2's `Boot` and `OneIrq`, moved out of `test_oo2_boot.cpp` so both emulator suites share them |
| `test/oo2/test_oo2_irq.cpp` | S3's cases on the emulator |
| `test/oo2/test_oo2_mem.cpp` | the allocator's cases on the host |

## The take-over, as S3 extends it ##

S2's step 4 ([s2-boot.md](s2-boot.md#what-the-kernel-does-at-start-up-in-order)) now runs, with interrupts off:

1. every source off (`k_quiet`: the mirror, every DMA channel stopped, then each ID's card silenced, as below);
2. the kernel's stack, the system area copied in, D = `$F900`, IVBASE at its table (S2's);
3. `mem_init`: both allocators empty, the RAM's size from the boot record, the fixed regions held;
4. a page of the pool for the kernel's interrupt handlers' direct page (`k_idp`; `$0000` by first fit);
5. `proc_init`: the kernel's own process record, the running one;
6. `irq_init`: every ID's entry to the kernel's `irq_unclaimed`;
7. `time_init`: the mirror on and checked, the tick's handler registered, TBDIV, MSIE;
8. `CLI`.

## The dispatcher ##

**The path of an IRQ** (D5's, as built). The bridge vectors native IRQs to IVBASE + 4 × ID (oo-2's `hw/design.md`,
"Vectored IRQs"). IVBASE's table at `$00FF80` holds:

- **entries 0-14:** a `JML` to that ID's entry in the system area's code (`$00FA00`, ten bytes each): `REP #$30`, A
  and X pushed, X = ID × 8, `JMP` to the dispatcher;
- **entry 15:** S2's spurious entry, unchanged: `k_spurious` (`$00FFC0`) counted, `RTI`.

**The dispatcher** (bank 0, `irq_disp`):

1. Y, the data bank and D pushed on the interrupted stack, which now holds everything the interrupt changed;
2. S moved to the interrupt stack's top, `$FF7F`, with the interrupted S kept there;
3. the handler's entry read from `k_irqh` (in the kernel's bank, by long addresses): its 24-bit address copied to
   `k_ijmp` (`$00FFCC`), its direct page into D, its data bank into B;
4. A 8 bits, the ID in A; `JSL` to `JML [k_ijmp]`;
5. on the handler's `RTL`: 16 bits again, the interrupted S back, D, the data bank, Y, X and A pulled, `RTI`.

No interrupt nests: the CPU sets I on the way in, and a handler never clears it. So the interrupt stack is always
entered at its top, and `k_ijmp` is the dispatcher's alone.

**What it costs** (counted from the instructions, not measured, and not held by any test): about 120 cycles from the
interrupt to the handler's first instruction (the CPU's 8 and the bridge's wait state, the table's `JML`, the
entry's 17, the dispatcher's 90 or so), and about 50 back to the interrupted code: some 17 µs a round trip at
10.23 MHz. The tick at 100 Hz costs about 0.2% of the CPU. The cheaper forms (a `JSL` written into each ID's
entry at registration, so no pointer is copied; or no stack switch) were set aside for a clearer path; they are there
if a card's interrupt rate ever needs them.

**A handler** (**PROPOSED, P2**) is entered by `JSL`, interrupts off, A 8 bits holding its ID, X and Y 16 bits, D
and the data bank as registered, on the interrupt stack (896 bytes, shared by every handler, one at a time). It may
change A, X, Y and the flags, and returns by `RTL`. Before it returns it clears its card's cause or turns its
interrupt off: the line is a level, and the bridge vectors again at once while any card holds it.

**Registration** (**PROPOSED, P3**), the kernel's own calls, by `JSR` from bank 1 with the kernel's widths:

| Call | In | Out |
|---|---|---|
| `irq_register` | A the ID (0-14); X a 7-byte record in the kernel's bank: the handler's 24-bit address, a 0, its direct page, its data bank (`IH_CODE`, `IH_DP`, `IH_DBR`) | carry clear; or carry set, A `K_E_BADARG` (no such ID) or `K_E_BUSY` (a handler has it) |
| `irq_remove` | A the ID; the driver has turned its card's interrupt off first | carry clear; or carry set, A `K_E_BADARG` or `K_E_NOTFOUND` (no handler had it) |

Each changes the entry with interrupts off. One handler an ID: a card is one module, and one driver owns it (the
serial card's UARTs and VIA share ID 6, and D5's register driver for "serial with the VIA" is that one driver).

### An IRQ no driver claims ###

D5 says the spurious entry returns, and doesn't say what an ID with no handler does. **PROPOSED, P1:** the kernel's
`irq_unclaimed`, every unclaimed ID's handler:

1. **counts** it: `k_unclaimed` (a word an ID) and `k_unc_total`;
2. **silences** the card (`k_silence`): every interrupt enable the kernel knows that module to have, turned off;
3. **checks** the bridge's poll (IRQL or IRQH, one 8-bit read): if the ID still interrupts, nothing the kernel knows
   will stop it, and the bridge would vector there again at once. That is reported ("OODOS: an IRQ with no driver,
   from module 4 at 01:1234: not silenced; halted") and the machine halted, as S2 did for every such IRQ;
4. else marks it for the idle loop, which says "OODOS: an IRQ with no driver, from module 6; its card silenced". It
   isn't said from the handler: printing waits on COM1 for milliseconds, and would meet a line the main line is
   halfway through.

`k_silence`'s knowledge, by module (a write to an empty module goes nowhere, so each is written whether fitted or not):

| ID | What is turned off |
|---|---|
| 6, serial | COM1's and COM2's IER; the VIA's IER, every source. Not the LPT's (**P15**) |
| 7, SD | `SD_IEN` |
| 8, DMA | `DMA_IEN` |
| B, USB | `USB_IEN`, its `ISR` cleared |
| D, the bridge | TBCTL's MSIE, MSF and OVR cleared |
| E, Console | `CONSOLE_IEN` |
| any, if the bus shows `DP_MAGIC` there | the protocol card's `DP_IEN`; for the video class its own `VIDEO_IEN` too |

The take-over's `k_quiet` is now this for every ID, after the mirror is off and every DMA channel stopped, so the two
can't drift apart.

## The time-base ##

D8: "the bridge's millisecond counter, mirrored by DMA channel 7 into a RAM word for side-effect-free reads, with the
tick interrupt (MSIE, TBDIV) only for timeouts and hooks". As built (**PROPOSED, P4** for the figures and places):

- **The mirror:** channel 7 programmed whole (memory side `$00FFC4`, the CPU's view; COUNT 4; MODE `DMA_MIRROR`,
  block, to memory, AUTO; CARD the bridge's line, `$0D`; its IEN bit off), the controller's master enable on, then
  MIRCTL's MIRE. Each tick the bridge's four bytes land at `k_ms` (`$00FFC4`). `time_init` waits up to 4 ms (by MS0
  and MS1 directly) for it to move; if it doesn't, the banner says "the millisecond mirror isn't moving: the bridge
  is read" and `k_ms_read` reads MS0-MS3 instead (`t_flags` bit 7 clear).
- **Reading it:** `k_ms_read` gives the 32-bit count in X (low) and Y (high). DMA can write between a 16-bit load's
  two bytes, and every write changes the low word, so it reads the low word, the high word, then the low word again,
  until the two lows agree.
- **The tick:** TBDIV = 10 (`OS_TICK_MS`), so MSF comes every 10th millisecond; MSIE on; ID `$D`'s handler `tick`,
  registered through `irq_register` like any driver's, clears MSF and OVR (writing MSIE back) and counts `k_ticks`
  (`$00FFC8`, 32 bits). An OVR (a tick that found the last one unserved) is counted in `k_tick_late`. The tick has
  no hooks yet: it is where S4 on hangs timeouts that wait with interrupts on, and the hooks D8 names.
- **The timeouts:** S2's `k_ms_start` and `k_ms_late` (1 s, the video card's waits) now read the mirror through
  `k_ms_read`; they moved from `console.s` to `time.s`. Nothing in the kernel reads MS0 any more but `time_init`'s
  check and the fallback.

The tick is 10 ms because nothing yet needs finer: the mirror gives the millisecond, and the tick only paces things
that wait. At 10 ms the dispatcher's cost is about 0.2% of the CPU; at 1 ms it would be about 2%.

## The allocator ##

D3: "pages of 256 bytes with owners and attributes, plus a small bank 0 sub-allocator for stacks and direct pages".
Both are `mem.s`, in assembly (D9; no C yet), called by `JSR` from bank 1 with the kernel's widths, from the main line
only (never a handler). Each call returns carry clear, or carry set with the error in A.

**Owners** (**PROPOSED, P6**) are a byte: 0 no one (free); `OWN_KERNEL` (1) the kernel's own allocations; 2-254 a
process's ID (the process record's `PR_ID`); `OWN_FIXED` (`$FF`) the kernel's fixed regions. Every call refuses an
owner of 0 or `OWN_FIXED` (`K_E_BADARG`), so no call can free a fixed region.

**The page allocator** (**PROPOSED, P7** for its form). The CPU's RAM is pages: page n is the 256 bytes at n × 256,
so page `$0123` is `$012300`, in bank `$01`. Its size is the boot record's `RB_RAM` / 256, at most `$F000` (15 MB: the
top megabyte isn't the CPU's RAM). The allocations are a table of runs, sorted by first page: each 8 bytes (first
page, pages, owner, the flags it was asked with), 512 of them (4 KB of the kernel's BSS). A run never moves, so a
24-bit pointer into it stays good. The free space is the gaps between runs; allocation is first fit.

| Call | In | Out |
|---|---|---|
| `mem_alloc` | A the owner; X the pages (1 or more); Y the flags: `MF_NOCROSS` (within one 64 KB bank, 256 pages at most: D2's "an object never crosses a bank"), `MF_BANK` (on a bank boundary) | X the first page; or `K_E_BADARG`, `K_E_FULL` (the table), `K_E_NOMEM` |
| `mem_free` | A the owner; X a run's first page | done; or `K_E_BADARG`, `K_E_NOTFOUND` (no run starts there, or it isn't that owner's) |
| `mem_free_owner` | A the owner | X the pages freed; or `K_E_BADARG` |
| `mem_avail` | | X the free pages (some in gaps too small for a given request) |

**The fixed regions,** held at `mem_init`, owner `OWN_FIXED`:

- **bank 0,** pages `$0000-$00FF`: the pool and the system area, which the page allocator never hands out;
- **bank 1,** pages `$0100-$01FF`: the kernel's code, data and BSS (S2's P2: "S3's allocator marks bank 1's first
  64 KB the kernel's");
- **in the pool,** the kernel's stack, `$F000-$F7FF` (S2's place).

So on the standard machine 15,232 KB of 15,360 are free at the banner.

**The bank 0 pool** (**PROPOSED, P8**): `$0000-$F7FF`, 248 pages, a byte a page for its owner (`b0_own`) and, at a
run's first page, the run's length (`b0_len`). First fit from `$0000`. The system area above it is never the pool's.

| Call | In | Out |
|---|---|---|
| `b0_alloc` | A the owner; X the pages (1-248) | X the address (page-aligned, in bank 0); or `K_E_BADARG`, `K_E_NOMEM` |
| `b0_free` | A the owner; X a run's address | done; or `K_E_BADARG`, `K_E_NOTFOUND` |
| `b0_free_owner` | A the owner | X the pages freed |
| `b0_avail` | | X the free pages |

**Free by owner, in both:** `k_owner_free` (A the owner) frees everything that owner holds in each: X the page
allocator's pages, Y the pool's. It is what a program's end does (S7), as 1.x's "a program leaves nothing behind".

**Not yet:** the DMA-only memory under the top megabyte, D3's class of its own (**P11**).

**The errors** (**PROPOSED, P10**) are the kernel's own for now: `K_E_BADARG` 1, `K_E_NOMEM` 2, `K_E_NOTFOUND` 3,
`K_E_FULL` 4, `K_E_BUSY` 5. S4 maps them into D1's one 16-bit set.

## The process record ##

D8: "a process record from the first stage (an owner ID for memory and handles, its own bank 0 stack and direct page,
its current volume and folder)"; D1: OODOS "sets its own [D and data bank] and puts the caller's back". As built
(**PROPOSED, P9** for every field the plan doesn't name), `PR_SIZE` 46 bytes, little-endian, its length first so it
grows only at its end:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `PR_LEN` | the record's length |
| 2 | 1 | `PR_ID` | its owner ID: what its memory, and later its handles, are tagged with |
| 3 | 1 | `PR_STATE` | 0 free, 1 running |
| 4 | 1 | `PR_PARENT` | the parent's ID, 0 none |
| 5 | 1 | `PR_FLAGS` | bit 0: the kernel's own |
| 6 | 2 | `PR_STACK` | its bank 0 stack's lowest address |
| 8 | 2 | `PR_STKSZ` | the stack's size |
| 10 | 2 | `PR_DP` | its direct page |
| 12 | 2 | `PR_SAVES` | its S, kept while OODOS runs for it (D1's entry, S4) |
| 14 | 2 | `PR_SAVED` | its D, likewise |
| 16 | 1 | `PR_SAVEB` | its data bank, likewise; 17 reserved, 0 |
| 18 | 2 | `PR_EXIT` | its exit code, once ended |
| 20 | 3 | `PR_ENTRY` | where it started; 23 reserved, 0 |
| 24 | 2 | `PR_VOLUME` | its current volume (S6: a handle; 0 none yet) |
| 26 | 4 | `PR_FOLDER` | its current folder (S6: OOFS's node; 0 the root) |
| 30 | 16 | `PR_NAME` | its name, 0-padded |

`k_procs` holds four (`K_PROCS`: the kernel's, and room for D8's helpers later); `k_cur` is the running one's address
in bank 1. At S3 the one record is the kernel's: ID 1, running, its stack `$F000` for `$0800` bytes, its direct page
`$F900`, its entry `start`, named "OODOS". The banner says "Process 1: OODOS, its stack $F000-$F7FF, its direct page
$F900".

## Bank 0, as S3 leaves it ##

S2's layout ([s2-boot.md](s2-boot.md#bank-0-and-the-system-area-as-built)) stands, with these changes:

| Bank 0 | What changed |
|---|---|
| `$0000-$EFFF` | the pool's free pages, but `$0000-$00FF`, the kernel's interrupt handlers' direct page (first fit) |
| `$F000-$F7FF` | the kernel's stack, now held in the pool's map (`OWN_FIXED`) rather than only by convention |
| `$FA00-$FBFF` | the 15 per-ID entries and the dispatcher, beside the spurious entry and the fault stubs (S2's `irq_other` is gone) |
| `$FFC0-$FFDF` | the kernel's bank 0 words (**PROPOSED, P5**): `$FFC0` `k_spurious` (S2's), `$FFC2` reserved, `$FFC4` `k_ms` (the mirror), `$FFC8` `k_ticks`, `$FFCC` `k_ijmp` (the dispatcher's pointer), `$FFD0-$FFDF` free |

## The banner and the status line ##

The banner gains three lines after the cards:

```text
Memory: 15232 KB free; bank 0's pool 61184 bytes free
Time: the tick every 10 ms, the millisecond mirror on
Process 1: OODOS, its stack $F000-$F7FF, its direct page $F900
Idle: what comes in on COM1 is echoed; ^T gives the status.
```

^T on COM1 (**PROPOSED, P12**) gives two lines, so the tests (and a person) can see the tick running:

```text
Status: up 6507 ms, 142 ticks; IRQs: 0 spurious, 0 unclaimed
Memory: 15232 KB free; bank 0's pool 61184 bytes free
```

The milliseconds are the mirror's, since the machine started; the ticks since `time_init`.

## The tests ##

**`test_oo2_irq`,** on the emulator, kit `oo2/0.7`, the test card booted as S2's (`kernel_rig.h`):

| Case | What it holds |
|---|---|
| the banner says the memory free, the time-base and the kernel's process | the Memory line is the RAM less banks 0 and 1, and the pool less the kernel's stack and its handlers' page; the Time and Process lines; the record in memory (its ID, state, stack, direct page, name; `k_cur` it); the handler table: ID `$D` claimed, every other ID `irq_unclaimed`'s, each with the kernel's data bank and a direct page the pool holds for the kernel |
| the tick and the mirror keep the machine's time | over 1 s of the machine's (by its cycles): the mirror moves 1000 ± 2 ms, the tick 100 ± 1; the mirror is the machine's milliseconds since power-on, ± 2; two ^T status lines agree, the ticks a tenth of the milliseconds ± 1 |
| a spurious IRQ is counted while the tick has its handler | S2's injected /IRQ with no card (`OneIrq`; the test API's `spurious_irq()` since S4): `k_spurious` 1, the tick still served, nothing unclaimed, ^T says "1 spurious", nothing said |
| an IRQ from a card with no driver is counted, its card silenced and said | the VIA's timer 1 turned on by the Console card's DEP (`Rig::dep`, the test API's): the report for module 6 on COM1, `k_unclaimed[6]` 1, the VIA's IER 0, the kernel echoing and ticking after, ^T "1 unclaimed", once |
| a card the kernel can't silence is reported and the machine halts | ID 4's poll line stuck low (`fault_poll_low`, a fault a board can have): the tick's next interrupt goes to entry 4, the report "... from module 4 at 01:...: not silenced; halted" on COM1 and the screen, `k_unclaimed[4]` 1, STP |

**`test_oo2_mem`,** on the host (**PROPOSED, P14**): BOOT.BIN loaded at `$010000` into a flat 16 MB, its
allocator's routines run in ooe-6502's `Cpu65816` (the test API's package, `ooe::emu_cpu65816`) by a `JSR` from a stub,
with the kernel's widths, D and data bank, the boot record's RAM put where `mem_init` reads it. The routines are found
by `BOOT.lbl`. Its ten cases: the RAM from the record (15 MB, 1 MB, and a record claiming 16 MB cut to 15) and the
fixed regions held; a run allocated and freed by its owner only; the flags; the refusals; exhaustion (every free page
handed out, none of the fixed ones, at 15 MB and 1 MB); free by owner; the run table full and a free making room; a
seeded random sequence of 400 calls held to a model's free count, the flags and no overlap (`OODOS_SEED` to change
the seed; run on six seeds before this was written); the bank 0 pool (its refusals, exhaustion below the kernel's
stack, a run needing its pages together, free by owner); `k_owner_free` across both.

**Why the host, not the rig:** the shipping code is assembly (D9: no C model may stand in for it), and the two ways
to test it are on the booted emulator, through a test entry the kernel would have to carry, or in the 65816 core by
itself. The core is cheaper: no machine, card or ROM, no test entry in the kernel, the inputs set directly (any RAM
size, any order of calls), and the ten cases run in a tenth of a second. The package already exports the core and
its `Bus`; the test supplies a flat one.

**S2's suite** keeps its five cases, its title and idle line updated (build 2, the ^T line). **Proportional:** no
mutants; no cycle counts or sizes pinned. The figures checked are the design's (the RAM less two banks, the pool
less the stack and a page, a tick every 10 ms), not incidental ones.

## What D1-D14 didn't settle (PROPOSED) ##

1. **P1. An unclaimed IRQ** is counted, its card silenced by what the kernel knows, and said from the idle loop; if
   the poll still shows the ID, reported and halted. *Recommendation:* as built. When drivers are modules (D5), a
   loaded driver's `irq_register` takes the ID; `k_silence`'s table stays the kernel's for cards with no driver.
2. **P2. A handler's entry:** `JSL`, A 8 bits with the ID, X and Y 16, D and the data bank as registered,
   interrupts off, the shared 896-byte interrupt stack, `RTL`; A, X, Y and the flags free. *Recommendation:* as
   built; a C handler (vbcc's, D2) gets a shim that sets 16-bit widths and its compiler's direct page.
3. **P3. Registration** is the kernel's, by `JSR` in bank 1, with a 7-byte record; one handler an ID, no sharing or
   chaining. *Recommendation:* as built; S5's first driver module adds `JSL` entries for modules in other banks.
4. **P4. The time-base's figures and places:** the tick every 10 ms; the mirror at `$00FFC4` and the tick count at
   `$00FFC8`, in the system area. *Recommendation:* as built. These addresses are the kernel's, not an interface:
   programs get the time from a call (S4's group 0 or S12's timing group), so the places can move.
5. **P5. The kernel's bank 0 words** (`$FFC0-$FFDF`, S2's "counters") hold the mirror, the tick count and the
   dispatcher's `JML [k_ijmp]` pointer, which must be in bank 0. *Recommendation:* as built.
6. **P6. Owners are a byte:** 0 free, 1 the kernel, 2-254 processes, `$FF` the fixed regions. *Recommendation:* as
   built; S6's handles carry the same byte, so `k_owner_free` grows to close them.
7. **P7. The page allocator's form:** a sorted table of 512 runs, first fit, no merging (each allocation its own
   run), banks 0 and 1 held whole. *Recommendation:* as built; a larger table (or one that allocates its own room) if
   S6 or S7 meets `K_E_FULL`; a different fit only if fragmentation shows in a long session.
8. **P8. The pool:** a byte a page, first fit from `$0000`; the kernel's stack held `OWN_FIXED` at S2's place (2 KB);
   the kernel's handlers' direct page from the pool. *Recommendation:* as built for S3. When the kernel's C wants a
   deeper stack (S4 on), allocate it from the pool as `OWN_KERNEL` and move S to it after `mem_init`, freeing
   nothing fixed; the 2 KB at `$F000` stays the boot's.
9. **P9. The process record's fields** beyond D8's (the parent, flags, the saved S, D and data bank, the exit code,
   the entry, a 16-byte name) and four records. *Recommendation:* as built; S4 fills the saves, S7 makes programs'
   records with IDs from 2 up.
10. **P10. The kernel's error codes** (`K_E_` 1-5), carry set and A. *Recommendation:* as built; S4 maps them into
    D1's set.
11. **P11. DMA-only memory** (the RAM under the top megabyte) has no allocator yet. *Recommendation:* a third class
    with S5's sector cache, its first user, never handed to a program as a pointer (D3).
12. **P12. ^T's status line,** and the unclaimed IRQ's report, are the idle loop's. *Recommendation:* as built until
    the console group (S4) and the shell (S8): then the report goes where the console's output goes between calls,
    and the status is a shell command.
13. **P13. The timeouts read the mirror,** with the bridge read if the mirror never moves. *Recommendation:* as built.
14. **P14. The allocator's tests run its assembly on the host** in ooe-6502's 65816 core. *Recommendation:* as
    built; the same harness for the other parts of the kernel that are pure memory work (the sector cache's index, the
    loader's relocation).
15. **P15. The LPT's interrupt isn't silenced:** its enable bit shares the control register with the printer's
    STROBE, INIT and SELECT IN, so writing it blind could strobe or reset a printer. The kernel never turns it on, and
    reset leaves it off; if it ever interrupts unclaimed, that is P1's "not silenced", and the machine halts.
    *Recommendation:* the serial driver owns it (D5's register driver for the serial card).

## What S4 needs to know ##

- **`OS_CALL`** (`$00F800`) is still S2's `os_call_none`. Its entry saves the caller's S, D and data bank in the
  running process's record (`k_cur`, `PR_SAVES`-`PR_SAVEB`), and calls are made on behalf of that process: memory
  calls take `PR_ID` as the owner.
- **Widths:** the kernel's are A 8 bits, X and Y 16; D1's call is 16 and 16. The entry changes them. **Every routine
  states its widths** (`.a8`/`.i16`): S3 found twice that a routine assembled in the widths the code above it left
  (S2's `quiet` removed, the banner's `LDA #'.'` became three bytes, whose `$00` ran as a `BRK`). ca65 can't see
  through a `JSR`.
- **Memory for programs:** the group's calls wrap `mem_alloc` and the rest with the caller's ID; a 24-bit pointer is
  page × 256; `MF_NOCROSS` is what a C object needs (D2). The kernel's own stack is 2 KB at `$F000` (P8).
- **Interrupts:** a driver registers with `irq_register`; the handler's rules are P2's. The interrupt stack is 896
  bytes for every handler; a C handler's frames must fit in it.
- **Time:** `k_ms_read` for milliseconds; `k_ticks` counts every 10 ms. A timeout that waits with interrupts on can
  hang from the tick's handler (it has no hooks yet).
- **The console** is still polled COM1 and the video card's text layer; the idle loop is where ^T and the unclaimed
  report live (P12). When a program runs, the idle loop doesn't, so the report needs another home.
- **Faults:** NMI, BRK, COP and ABORT still halt (S2's P6); D5's Break and BRK come with programs.
- **The C bridge** (S2's P9) is still open: the kernel is ca65; the allocator's interface above is small enough to wrap
  for C either way.
- **Tests:** `kernel_rig.h` boots the kernel; `test_oo2_mem.cpp`'s `Kernel` runs any kernel routine on the host by
  its label, which the console group's pure parts (number formatting, a line editor) can use too.
