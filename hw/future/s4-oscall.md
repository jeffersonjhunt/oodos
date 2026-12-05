# Stage S4: the system call and the console #

What stage S4 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s4-oscall` (2026-12-04; the owner
said to start it that day). It builds on S2's kernel and S3's interrupts, time and memory ([s2-boot.md](s2-boot.md),
[s3-irq-mem.md](s3-irq-mem.md)) and follows D1 (the interface), D2 (C), D5 (Break and BRK) and D12 (the books).
Each choice D1-D14 didn't settle is marked **PROPOSED**, with a recommendation; they are gathered at the end.

**The short version.**

- **`OS_CALL`** at `$00F800` works as D1 says: `JSL`, 16-bit registers, the function in X (group high, operation
  low), A and Y the argument, carry and A back. The caller's S, D and data bank are kept in its process record.
- **Two groups:** `$00` the system (`OS_VERSION`, `OS_EXIT`) and `$01` the console (`CON_OUT`, `CON_IN`,
  `CON_STATUS`, `CON_WRITE`). Any other number is `E_NOFUNC`.
- **A program** at `$020000` with a 16-byte `OO2P` header is started by ^R at the kernel's idle loop, as process 2,
  its memory owned by its ID. It ends by `OS_EXIT`, by `RTL`, by Break or by `BRK`/`COP`; its memory is freed by
  owner and the kernel says its exit code.
- **C:** `oodos2/include/os.h` and wrappers in `oodos2/lib/`, built by S1's vbcc image in Docker with a small C
  runtime and a rewrite of vbcc's one direct-page-absolute instruction pattern (calls through a pointer).
- **The books:** the [OODOS 2.x Programmer's Guide](../../docs/oodos2-programmers-guide/README.md), chapters 1-4,
  its entries checked against `os.inc` by `make -C docs check`.
- **Tests:** a C program and an assembly program run on the emulator, five cases; Break at idle changed (S2's halt
  is gone: a second Break leaves to the ROM's monitor); `k_oserr` on the host.

Step 0, its own commit (881afe3): oodos's OO-2 tests moved to ooe-6502 main 5a43ce7, kit `oo2/0.8` (BIOS 0.8) and
the test API 0.11.0; S3's `OneIrq` replaced by the test API's `spurious_irq()` and `irq_held()`.

## What was built ##

| Where | What |
|---|---|
| `oodos2/include/os.inc` | the interface for ca65: `OS_CALL`, the function numbers, the groups' versions, the `E_` codes, `OS_VERSION`'s block (`OSV_`), the program header (`PH_`) |
| `oodos2/include/os.h` | the same for C, with `struct os_version` and the wrappers' prototypes |
| `oodos2/kernel/oscall.s` | `os_entry`/`os_ret`, the dispatch tables, the six handlers, `k_oserr`, the program's start and end (`prog_run`, `prog_ret`, `prog_exit`, `prog_break`, `prog_end`), the NMI and BRK/COP handlers (`nmi_k`, `trap_k`), Break at idle (`brk_idle`) |
| `oodos2/kernel/sysarea.s` | `$00F800` is `JML os_entry`; NMI, BRK and COP go to the kernel in bank 1 instead of halting |
| `oodos2/kernel/boot.s`, `proc.s` | the kernel's stack from the pool (S3's P8: 32 pages, `OWN_KERNEL`); the idle loop reads ^R and acts on a pending Break; `os_call_none` gone |
| `oodos2/kernel/kernel.inc` | `OS_BUILD` 3, `OS_MAJOR`/`OS_MINOR`, `OS_KSTACK_PAGES`, `ROM_MONITOR` |
| `oodos2/lib/` | the C runtime (`crt0.s`), `os_call` (`oscall.s`), the wrappers (`os.c`), the link script (`prog.cmd`), `dpcall.py`, its Makefile |
| `tools/toolchain/build.sh` | `prog OUT NAME a.c ...`: a program built in the vbcc image, `--network none`, the sources streamed in by tar |
| `tools/os_names.py` | os.inc and os.h held to the same names and values; a step of `tools/check.sh` |
| `test/oo2/progs/` | `ctest.c` (vbcc), `hello.s` (ca65) and its link config |
| `test/oo2/test_oo2_call.cpp` | S4's cases on the emulator |
| `docs/oodos2-programmers-guide/`, `docs/templates/os-function.md`, `docs/index/functions2.json` | the book, its entry template and its index |
| `docs/tools/check_docs.py`, `test_check_docs.py` | the check extended to the 2.x book (below) |

## The call ##

`JSL $00F800` lands on a `JML os_entry` in bank 1. The entry:

1. pushes the caller's P (under the `JSL`'s return address), sets 16-bit registers and clears decimal;
2. keeps A, X (the function), Y, D and S by long addresses, then moves to the kernel's direct page (`OS_DP`) and
   data bank, keeping the caller's data bank;
3. stores the caller's S, D and data bank in the running process's record (`k_cur`: `PR_SAVES`, `PR_SAVED`,
   `PR_SAVEB`), as S3 left room for;
4. when a program runs, moves S to the kernel's stack (`k_ksp`, the kernel's S when it started the program), so
   nothing of the kernel's is on the caller's stack;
5. looks up the group (X's high byte) in `grp_n`/`grp_tab` and the operation (its low byte) in the group's table,
   and calls the handler by `JSR (tab,X)`; a group or operation past the table's end returns `E_NOFUNC`.

A handler is entered with 16-bit registers, A and Y the caller's, and returns carry clear and A (and X), or carry
set and the error. `os_ret` puts the caller's S, D and data bank back from the record, writes the carry into the P
the entry pushed, restores A and X and returns by `PLB`, `PLP`, `RTL`. So D, the data bank and every flag but the
carry are the caller's; Y isn't kept. Interrupts are as the caller had them: the entry doesn't touch I, and the one
wait (`CON_IN`) turns them on and the `PLP` puts them back.

**Re-entry:** none. The kernel's interrupt handlers never call `OS_CALL`, and a program can't call it while in a
call. The call's scratch (`oc_`) is in the kernel's BSS.

## The groups as built ##

| Function | Name | In | Out | Errors |
|---|---|---|---|---|
| `$0000` | `OS_VERSION` | A/Y a block, its first word its room | A `$0200`; the block filled to min(room, 18), its length word set | `E_BADARG` if the room is under 2 |
| `$0001` | `OS_EXIT` | A the exit code | doesn't return | `E_BADARG` with no program running |
| `$0100` | `CON_OUT` | A's low byte | A 0 | none |
| `$0101` | `CON_IN` | | A the character (COM1, polled, interrupts on) | none; Break while waiting ends the program |
| `$0102` | `CON_STATUS` | | A 1 if a key is waiting, else 0 | none |
| `$0103` | `CON_WRITE` | A/Y a 0-ended string | A the characters written | none |

`OS_VERSION`'s record: its length, OODOS's major and minor (2.0), the build (3), flags (`OSVF_DEV`: a development
build), the ROM's major and minor (from the boot record), the boot record's version, the number of groups and each
group's interface version (both 1). Its layout is in the book's [entry](../../docs/oodos2-programmers-guide/03-function-reference.md#os-0000).

**Deferred from group 0** (each with its stage): the time (milliseconds, the date: with S12's timing group or a
group 0 addition once the RTC is read), memory calls (allocate and free by the caller's ID over `mem_alloc` and
`b0_alloc`: S7's loader needs them first, S6's handles after; **built in S12f (the owner, 2026-12-05)**, over
`mem_alloc`: [s12f-memory.md](s12f-memory.md)), a process's own ID and its parent's, the
command line and environment (S7 and S8), and a call to run another program (S7/S8).

**The console** writes through the kernel's `k_putc`: COM1, and the video card's text layer when it is up.
Control characters go to COM1 as bytes; on the screen CR, LF and backspace act and the others show nothing (as
the S2 console did). Input is COM1 only. **The USB keyboard isn't read** (PROPOSED, P9): the USB card's keys reach
the kernel only as Break (its NMI). Recommendation: its own step before S8's shell, a driver on S3's dispatcher
(the card's IRQ, a key queue) feeding `CON_IN`/`CON_STATUS` beside COM1, the queue shared by both sources. **Done**
(the owner approved the step, 2026-12-04): [s-usbkbd.md](s-usbkbd.md), COM1 on its receive interrupt too.

## The error mapping ##

D1's codes, one set for every group (`os.inc`): 1 `E_NOFUNC`, 2 `E_BADARG`, 3 `E_NOMEM`, 4 `E_NOTFOUND`,
5 `E_FULL`, 6 `E_BUSY`, 7 `E_BREAK` and 8 `E_FAULT` (the last two exit codes, not a call's errors). `k_oserr`
maps the kernel's `K_E_` codes into them: `K_E_BADARG` (1) → `E_BADARG`, `K_E_NOMEM` (2) → `E_NOMEM`,
`K_E_NOTFOUND` (3) → `E_NOTFOUND`, `K_E_FULL` (4) → `E_FULL`, `K_E_BUSY` (5) → `E_BUSY`; 0 or a code it doesn't know →
`E_BADARG`. No S4 handler wraps an allocator call yet (`prog_run` reports in words), so it is held by the host test
for the memory group to use.

## C ##

`os.h` is the interface: the numbers (`tools/os_names.py` holds them to os.inc's), `struct os_version`, and the
wrappers. `os_call(fn, a, y, &regs)` is the one wrapper in assembly (`oodos2/lib/oscall.s`): vbcc passes `fn` in A
and the rest on the stack (`4,s`...), it moves them into X, A and Y, makes the `JSL`, and turns the carry into a
return value. The others are C over it (`os.c`). So vbcc's convention never becomes OODOS's (D1).

**The build** (`tools/toolchain/build.sh prog OUT NAME a.c ...`): `docker run --rm -i --network none
oodos-s1-vbcc:dev`, `oodos2/include`, `oodos2/lib` and the sources streamed in by tar, the image (and its map)
streamed out; no bind mounts; vbcc's files stay in the image. Inside, `oodos2/lib/Makefile`: `vc +s816 -c99 -O0
-near-threshold=0 -S` (a warning fails the build), `dpcall.py`, `vasm6502_oldstyle -816`, `vlink` by `prog.cmd`
with `-lvc` for vbcc's integer helpers. The image is raw bank `$02`: the header (from `crt0.s`), code, constants,
data, then the BSS (`NOLOAD`), which `crt0.s` zeroes. `crt0.s`'s header asks for all 256 pages, so the BSS and any
heap fit with no work by the program (PROPOSED, P5).

**The direct page** (PROPOSED, P6): vbcc's pseudo-registers (`r0`-`r31`, `btmp0`-`btmp3`, 80 bytes) are reached
through D, linked at offset 0, so they are wherever the kernel gives the program its direct page. One pattern of
vbcc's escapes D: a call through a pointer goes by a stub `JMP [btmp3]`, an absolute indirect jump reading bank 0
at the link address. `dpcall.py` rewrites each such stub, in vbcc's assembly output, to read the pointer through D
and jump by pushing it and `RTL`, keeping A and X; the build fails on a `JMP [` it can't read. The test program
calls through a pointer with its direct page from the pool (not 0); with the rewrite left out, the program goes
wrong at that call and the case fails (checked once by hand while building; not a standing mutant).

## How a program is started (PROPOSED, P1-P4) ##

S4 has no loader (S7) or files (S6), so the brief's "placed by `write_physical` and started by OODOS" is:

- **the place:** `$020000`, bank 2, fixed; the image starts with a 16-byte header: `OO2P`, its length, the pages it
  takes (1-256), its stack (0 = 4 KB, at most 16 KB), flags (0) and a 24-bit entry in bank 2 past the header;
- **the start:** ^R at the kernel's idle loop (`prog_run`), which checks the header, takes the pages from
  `$020000` as one run for ID 2 (`mem_alloc` with `MF_BANK|MF_NOCROSS`, which must land at `$0200`), a direct page
  and the stack from the bank 0 pool for ID 2, fills the second process record (ID 2, "PROGRAM", parent 1), and
  starts the program by `RTL` with 16-bit registers, A its ID, X = Y = 0, D its direct page, S its stack, the data
  bank 2, interrupts on, and the return address of `prog_ret` under it;
- **the end:** `OS_EXIT` or `RTL` (A the exit code), Break (`E_BREAK`) or `BRK`/`COP` (`E_FAULT`, its address
  said). `prog_end` goes back to the kernel's stack, frees everything ID 2 holds by `k_owner_free`, says "OODOS:
  program 2 ended[ by ...], exit code n" on the console, keeps the code in the record (`PR_EXIT`), marks the record
  free and returns to the idle loop.

One program at a time; the kernel doesn't run while it runs but in calls and interrupts. ^R with no header, a
header out of range, or the pages taken says so and stays idle.

## Break, BRK and COP (PROPOSED, P7-P8) ##

S2 halted on NMI, BRK and COP (its P6). S4:

- **Break in a program's own code** (the NMI's frame shows a bank of 2 or more while a program runs) ends it.
- **Break in the kernel's code** sets `k_brk` and returns; it is acted on where it is safe: `os_ret` (the program
  ends instead of getting its result), `CON_IN`'s wait, or the idle loop.
- **At idle**, Break is said; **a second within a second** (by `k_ms_read`) drains COM1 and leaves to the ROM's
  monitor by `JSL BIOS_MONITOR` (`$FF0004`, safe after the take-over since BIOS 0.8, s2-boot.md's answered P12).
  With a ROM older than 0.8 the kernel says so and stays.
- **`BRK`/`COP` in a program** ends it with `E_FAULT` and the instruction's address; in the kernel they still halt
  (`fault`), as do ABORT and anything in emulation mode.

## Bank 0, as S4 leaves it ##

S3's map, with the kernel's own stack moved from the boot's 2 KB at `$F000` (still held, `OWN_FIXED`, the boot's)
to 32 pages from the pool, `OWN_KERNEL`, at the pool's foot (`$0100-$20FF` on the test card's boot; the address is
the allocator's, not fixed). A program's direct page and stack follow it in the pool. The interrupt stack and the
system area are S3's.

## The books ##

The [OODOS 2.x Programmer's Guide](../../docs/oodos2-programmers-guide/README.md), a book of its own beside 1.x's
(D12): README, 1 the system call (registers, numbers and groups, parameter blocks, errors, versions, what may
change), 2 programs (the header, the start, the end, Break), 3 the function reference (six entries), 4 the C
wrappers (os.h, the build, the direct page, the rules for C). Its entries use a new template,
[`docs/templates/os-function.md`](../../docs/templates/os-function.md): Entry, Exit, Errors, Side effects, C,
Since, Status, the anchor `os-XXXX`. docs/README.md and AGENTS.md name the book.

**`check_docs.py`, extended minimally:** `os-[0-9a-f]{4}` entries are allowed, only in the 2.x book's chapter 3,
with the heading `### $XXXX NAME: what`; every function between os.inc's `; --- functions` and `; (end of the
functions)` lines must have one, with os.inc's name, and every entry must be one of them; a line there it can't
read fails; a built entry's Since is `OODOS 2.0-dev build n` or `OODOS 2.n`; `docs/index/functions2.json` is
generated from them. `test_check_docs.py` has five new cases (a function with no entry, a renamed one, an unreadable
line, a missing heading, no functions found). The names in os.inc aren't held to the book as code spans (1.x's
guard D4): `os_names.py` holds os.inc to os.h, and the entries name the functions; a 2.x guard D4 can come with 2.0.

## The tests ##

**`test_oo2_call`,** on the emulator, kit `oo2/0.8`, booted as S2's test boots (`kernel_rig.h`); the programs put
at `$020000` by `write_physical` once the kernel idles, and started by ^R:

| Case | What it holds |
|---|---|
| a C program runs through the call and the console, and its memory is freed when it ends | `ctest.c`'s lines on COM1 in order: its versions (OODOS 2.0-dev build 3, ROM 0.8, record 1, two groups at 1), a full block filled to 18, a 4-byte block filled to 4 and no further, three numbers with no function giving `E_NOFUNC`, a call through a pointer, control characters sent as bytes, the status 0 with no key; the screen shows the lines with the controls acted on ("controls: ABD"); waiting in `CON_IN`, the record holds its S (in its stack), D (its direct page, not 0) and data bank 2, and ID 2 holds bank 2's 256 pages and its pool pages; two keys typed on COM1 ("got k then z"); exit code 42 said, on the screen and in `PR_EXIT`; nothing held by ID 2 after, ^T's memory line as before, the kernel idle |
| an assembly program calls `OS_CALL` itself and ends by `RTL` with its exit code | `hello.s`: its line, the version 02.00, `E_NOFUNC`; exit code 3; memory freed; run twice |
| Break ends a program in its own code and in a call's wait | `hello.s` spinning (its `mode` byte poked): "ended by Break, exit code 7", memory freed, the idle loop echoing; `ctest.c` waiting in `CON_IN`: the same, no "got" |
| `BRK` ends the program that ran it | "ended by BRK at 02:aaaa, exit code 8", the address `hello.s`'s `brk_at` label, memory freed, the machine running |
| no program, or a header S4 doesn't run, is refused | ^R with nothing there, then with `PH_PAGES` 0: each said, nothing allocated, the idle loop echoing |

**S2's suite:** its Break case replaced: Break at idle is said, said again after more than a second, and a second
within a second reaches the ROM's monitor, which answers `?`. Its title and idle line updated (build 3, ^R).
**S3's suites:** the pool's free bytes less the kernel's 8 KB stack; the kernel's record, the banner's Process line
and S checked against the stack the pool gave (`OWN_KERNEL`); `test_oo2_mem` gains `k_oserr`'s mapping.

**Proportional:** no mutants; no sizes or cycles pinned. The figures checked are the interface's (exit codes, `E_`
codes, versions, the block's 18 bytes) and the design's (ID 2, `$020000`, bank 2's 256 pages), the memory compared
with itself before the run.

## What D1-D14 didn't settle (PROPOSED) ##

1. **P1. The program's place and header:** `$020000`, a 16-byte `OO2P` header (pages, stack, entry).
   *Recommendation:* as built for S4-S6 only; S7's `.816` format and loader replace both, and the header goes.
2. **P2. The start:** ^R at the idle loop. *Recommendation:* as built until S8's shell; then a typed command. The
   test API's `write_physical` plus ^R is all the tests need.
3. **P3. The program's registers at its start:** 16-bit, A its ID, D its own direct page, the data bank 2,
   interrupts on, S with a return that ends it. *Recommendation:* keep for `.816` (S7), with the data bank its
   data segment's and a pointer to its command line in X/Y.
4. **P4. One program, ID 2, the second process record.** *Recommendation:* as built until S7/S8 run a program
   from another (then IDs from the free records, the parent the caller).
5. **P5. The C runtime asks for all of bank 2.** *Recommendation:* as built; S7's loader sizes a C program from
   its segments and gives its heap by a memory call.
6. **P6. vbcc's calls through a pointer rewritten by `dpcall.py`,** vbcc's direct page linked at 0.
   *Recommendation:* as built. The alternative, the program's direct page always at a fixed bank 0 address, would
   cost one fixed page per program and break with two programs. If vbcc's back end is ever changed (oocc), make it
   emit the D-relative form itself and drop the script.
7. **P7. Break:** ends a program; pending in the kernel until the call's return, its wait or the idle loop; at idle
   a second within a second leaves to the ROM's monitor. *Recommendation:* as built; when the USB keyboard is read
   (P9), ^C can be the program's to read as a key, as the book says, and Break stays the NMI.
8. **P8. `BRK` and `COP` in a program end it with `E_FAULT`** and its address said; in the kernel they halt.
   *Recommendation:* as built. `COP` is free for a debugger or a later call gate; nothing uses it.
9. **P9. No USB keyboard input yet.** *Recommendation:* its own step before S8 (above). **Done:**
   [s-usbkbd.md](s-usbkbd.md).
10. **P10. Group numbers and the version block:** `$00` the system, `$01` the console; the block length-first with
    a group table. *Recommendation:* as built; the next groups by stage: `$02` memory, `$03` files (S6), `$04`
    processes (S7), devices from `$10` (S12), so numbers needn't follow the stages' order.
11. **P11. Error codes 1-8, with 7 and 8 as exit codes only.** *Recommendation:* as built; OOFS's codes join after 8
    when S6 maps them.
12. **P12. The kernel's stack is 32 pool pages (8 KB).** *Recommendation:* as built; fourteen times S1's measured
    581 bytes for liboofs's deepest path; revisit with S6's measured depth.
13. **P13. ^T and the unclaimed IRQ's report stay at the idle loop** (S3's P12): while a program runs, the report
    waits. *Recommendation:* as built until S8.
14. **P14. The kernel's C bridge** (S2's P9) isn't needed yet: programs reach the kernel only by `OS_CALL`.
    *Recommendation:* settle it with S5/S6, the first kernel C.

## What S5 needs to know ##

- **The call:** a group is a table in `oscall.s` (`grp_n`, `grp_tab`); a handler gets A and Y, returns carry and A
  (X). A handler that waits must turn interrupts on and check `k_brk` (as `CON_IN` does), or a program can't be
  broken out of it. A block device's calls (if programs get any) map `K_E_` by `k_oserr`.
- **Memory:** a program's allocations are by its ID (`PR_ID` of `k_cur`); `k_owner_free` at its end frees what the
  allocators hold. The sector cache's buffers (DMA-only memory, S3's P11) are the kernel's, never a program's.
- **Interrupts:** the SD driver registers on S3's dispatcher. Programs run with interrupts on, so its DMA completion
  interrupt can come while a program runs, on the interrupt stack.
- **Stacks:** the kernel's is 8 KB from the pool (P12), the program's from its header. A driver's work in a call
  runs on the kernel's stack.
- **C in the kernel:** `oodos2/lib`'s build is a program's (bank 2, its own direct page). The kernel's C needs its
  own link (bank 1 or higher, the kernel's direct page) and the bridge (P14); `dpcall.py` applies the same way.
- **Tests:** `test_oo2_call.cpp`'s `Run` puts a program and starts it; a test program can exercise a new group, and
  the host harness (`test_oo2_mem`'s `Kernel`) can run the cache's pure routines.
