# GW-BASIC on OODOS 2.x: the port's plan #

**The code and its tests now live in the oobasic repository (2026-12-08), where the program is OOBASIC: what follows is
the record, its paths oodos's as they were.**

**Status: approved by the owner, 2026-12-06 (the answers at the end). Nothing here is built.** The owner asked for it on 2026-12-06. It says
how OODOS 1.x's GW-BASIC (the OO-1's 6502 translation of Microsoft's 1983 source, `oodos/gwbasic/`)
becomes a native program under OODOS 2.x on the OO-2, with its options and a recommendation for each choice, the
stages, the tests and the risks. The questions are numbered at the end ([section 10](#10-questions-for-the-owner)).
[D4](oodos2.md#d4-the-1x-box) and [D10](oodos2.md#d10-gw-basic-oolib-and-ooui-on-2x) put the port after the shell,
with a plan of its own; [freeze-2.0.md](freeze-2.0.md#d-deferred-and-dropped) lists it as deferred. This is that
plan.

**Read for it:**

- oodos `origin/main` `793b7cf` (OODOS 2.2 released, and the FMUL overflow-sign fix merged): `oodos/gwbasic/` (its
  Makefile, `gwbasic.inc`, the ledger, the tests in `test/`), [hw/oodos.md, "GW-BASIC"](../oodos.md#gw-basic) and
  phase 7's sub-phases, [the 1.x User's Guide, chapter 7](../../docs/oodos-users-guide/07-gwbasic.md),
  [oodos2.md](oodos2.md), [freeze-2.0.md](freeze-2.0.md), [the 2.x Programmer's
  Guide](../../docs/oodos2-programmers-guide/README.md) (chapters 1, 2 and 5-9), [`tools/mk816.py`](../../tools/mk816.py),
  [oocc-programs.md](oocc-programs.md) and `test/oo2/`;
- oodos branch `docs/sched-plan` `c33ebf2`: `hw/future/sched.md`, the scheduler's plan (not merged; named by branch
  here, not linked);
- the 6502 repository (archived) `4d5f962a`: the emulator's GW-BASIC suites, `emulator/test/host/test_gwbasic_*.cpp`
  and `emulator/test/host/gwbasic/`;
- ooap `origin/main` `3ca93c1`: `docs/plan.md` (the owner's answer 9), `docs/ref.md` ("Checked against real GW-BASIC
  3.22"), `docs/spec.md`, `contracts/host.md`;
- oo-2 `b5e8f56`: `hw/design.md`, "Video", "Sound", "Input and Ports";
- ooe-6502 `cc9634a`: `components/` (its `cpu65816` core);
- the owner's references, read-only and outside the repositories: Microsoft's source in `~/workspace/references/gw-basic/`
  and the IBM BASIC 3.0 manual in `~/workspace/references/ibm-basic-3.0/`. Nothing of either is quoted here.

**Measured for it** (1.x's GW-BASIC built from `793b7cf` on 2026-12-06: `make -C oodos/gwbasic` and `make test
CHECK=--timing`): the sizes and cycle counts in [section 0](#0-what-there-is). The OO-2 figures below are estimates,
each marked so.

## The owner's decisions so far (2026-12-06) ##

1. **The memory model is option 1:** a faithful port that keeps GW-BASIC's one 64 KB workspace with 16-bit pointers
   (the program, the variables, the arrays, the strings). The workspace gets a bank of its own; the interpreter's
   code and data live in other banks. About 60 KB free for BASIC, as on a PC, against 34,769 bytes on the OO-1.
   **Option 2** (arrays or strings past 64 KB, in far memory) **isn't part of this plan:** it is a possible later
   addition, the owner's separate call ([section 9](#9-deferred-and-dropped)).
2. **The port follows Microsoft's released source,** quirks included. Where the source has the code it is followed;
   a PC-BASIC difference is recorded, never "fixed". The behaviour's specification is the IBM BASIC 3.0 manual. Where
   the source has no code (the OEM layer: the screen, sound, devices), this plan says so, proposes, and asks; it
   doesn't default to PC-BASIC.
3. **Measured real GW-BASIC 3.22 behaviour wins** where it differs from the 1983 source.
4. **The OO-AP:** GW-BASIC uses the card when one is present and enabled, and does its arithmetic on the CPU when
   not. Results are identical in MBF mode, since the card's MBF mode is GW-BASIC's own steps. The card is optional,
   off by default in the emulator.

## The short version ##

- **The translation:** run the existing 6502 translation in native mode with 8-bit registers, the direct page as its
  zero page and the data bank as the workspace's bank, changing only what native mode and OODOS 2.x make change
  (option (a)). About 250 core instruction sites change, found by a build check; the OEM layer is rebuilt on 2.x's
  groups. Rewriting hot routines in 16-bit code ((c)) comes later, one routine at a time, on measurement.
- **The memory:** the workspace bank holds what the 8086's data segment held, BASIC's data and the interpreter's
  variables, as a PC's GW-BASIC has them; the code goes in two banks, split along 1.x's block lines, so the overlays
  go. **About 60,500 bytes free for BASIC** (an estimate; GW1's size gate measures it), against 34,769 on the OO-1.
  Bank 0 holds only the direct page and a 1 KB stack.
- **The OEM layer** follows 1.x's, whose behaviour the owner ruled on point by point in phase 7, re-based on 2.x's
  video, sound, input, timing, serial and file groups. What the OO-2 changes (Break, COM1, the printer, files with
  folders and long names, DEF SEG's segments, the font) is listed and asked.
- **The OO-AP** takes single precision's add, subtract, multiply and divide when it is there, at the four routines'
  entries, bit for bit with the CPU path. It needs device group `$15` (oodos's APD2) to let its holder drive the
  card's scalar registers directly, as timer 1 is driven.
- **Under the scheduler** GW-BASIC is a foreground process like any other: its waits for a key or a note sleep, and
  nothing in it depends on the scheduler.
- **The tests** carry over: 1.x's math vectors and programs on a flat 65816 image, then 1.x's emulator corpus (about
  300 programs with their `.out` and `.differ`) on the OO-2 kit; the 3.22 measurements; the OO-AP's vectors with the
  card on and off.
- **Nine stages,** GW0-GW8. The owner first sees GW-BASIC at the 2.x shell's prompt saying about 60,000 bytes free
  and running 1.x's programs, at GW2.

## 0. What there is ##

### 1.x's GW-BASIC, as built today ###

| | Bytes |
|---|---|
| The resident core's code and tables | 11,464 |
| Its fixed RAM (of which `LOWRAM` 436: the keyboard queue, OOLIB's event area, the transfer buffer, FARCALL's page table) | 2,140 |
| The loader | 979 |
| The eight blocks P1-P8, each at most 12,288 | 9,155; 5,891; 9,252; 11,085; 11,400; 11,670; 6,755; 8,347 |
| All code (the resident core and the blocks) | 75,682 |
| All read-only tables (`RODATA`) | 4,482 |
| All of the interpreter's RAM (fixed RAM, the blocks' RAM, OOLIB's) | about 5,700 |
| **Free for BASIC** (the size gate's figure; the banner says 34,773) | **34,769** |

- **The ledger:** 1,866 of the source's routines named; 1,743 translated, 56 replaced by the OO-1's own code (OEM),
  13 later, 54 dropped. The build checks it against the source's names and the links' labels.
- **The tests on the flat image** (no OODOS, the W65C02S core): `check.py`'s math vectors, bit for bit against
  `mbf.py`, and `programs.py`'s 43 programs against their `.out` and `.differ` (7 differ files): all pass.
- **The emulator's suites,** in the archived 6502 repository: `test_gwbasic_core`, `_stmts`, `_files`, `_screen`,
  `_gfx`, `_sound`, `_com` and `_demos`, 14,231 lines of C++, and `emulator/test/host/gwbasic/`, 618 files: BASIC
  programs with their `.out` and, where the source and the oracle part, `.differ`. They left oodos at the split, to
  come back with ooe-6502's test API.
- **Cycles on the OO-1** (7.16 MHz; the mean of 300 operand sets each):

| Routine | Cycles | Routine | Cycles |
|---|---|---|---|
| `$FADDS` | 366 | `$FOUT`, a single | 20,380 |
| `$FMULS` | 1,700 | `$FIN` | 28,566 |
| `$FDIVS` | 3,267 | `$SIN` | 33,455 |
| `$FCOMP` | 68 | `$EXP` | 17,792 |
| `IMULT` (small) | 904 | `$FMULD` | 14,212 |
| `I%=I%+1 : IF I%<1000 THEN 10`, a pass | 5,048 | `A=A+I%*1.5 : I%=I%+1 : IF ...`, a pass | 11,539 |

### What 2.x gives, and what it lacks ###

Everything GW-BASIC needs to start, edit, run and keep programs is frozen at 2.0: `OS_CALL`, the memory group's
blocks (a whole bank by `MAF_BANK`), the file group on OOFS and CP/M volumes, the console, the video group (surfaces,
the two layers of eight types, the palette, the aperture, the draw commands), the sound group (the card's tone
generator, note blocks and their events), the input group (keys with their HID usage and character, the game port,
gamepads), timing (`TM_MS`, `TM_SLEEP`, timer 1) and COM2.

What it lacks, for GW-BASIC (none of it needed before GW3):

| What | Where it stands | What this plan does |
|---|---|---|
| The printer port | `SIO_LPT` deferred at the freeze | LPT1: unavailable until OODOS has it ([question 9](#10-questions-for-the-owner)) |
| COM1 for a program | "lending COM1" deferred at the freeze | COM2: only ([question 8](#10-questions-for-the-owner)) |
| Break as something a program can catch | not in 2.0: Pause's NMI ends the program | ^C breaks a BASIC program; an addition asked ([question 6](#10-questions-for-the-owner)) |
| A program's own path | none ([oocc-programs.md](oocc-programs.md), its question 1) | nothing beside GWBASIC.816 is needed: the font is built in ([question 5](#10-questions-for-the-owner)) |
| The console's font for a program's layer | the console's font surface isn't a program's | GW-BASIC carries its own copy |
| Group `$15`, the OO-AP | reserved; ooap's APD2 | needed by GW6 alone ([section 4](#4-the-oo-ap)) |

### The OO-AP, today ###

ooap 0.1 (AP3): the reference model, with MBF mode as real GW-BASIC 3.22, and the first vectors. No firmware yet;
ooe-6502's model (APE1) and the kit with the card's switch (APE6, APO2) come next; OODOS's group `$15` (APD2) after
APE3. The card's `+ - * /`, conversions, STR$ (FTOA) and VAL (ATOF) are to be bit for bit with GW-BASIC; its
transcendentals are CORDIC within an ulp, so **not** GW-BASIC's digits.

## 1. How the 6502 code becomes 65816 code ##

### The options ###

| | What | Correctness | Effort | Speed and size |
|---|---|---|---|---|
| (a) | **The 6502 translation in native mode**, `SEP #$30` (A, X and Y 8 bits), D the direct page in place of the zero page, DBR the workspace's bank; only what native mode and 2.x force is changed | every routine, quirk fix and ruling of phase 7 and after carries, and the same vectors and programs check it | the core: about 250 sites found by a checker; the OEM layer's primitives rewritten on 2.x's calls | the same cycles as the OO-1, at 10.23 MHz against 7.16 (1.43 times), less the far calls (284 cycles each) and the port; code about 80 KB in two banks |
| (b) | **A fresh translation** from the 8086 source to 16-bit 65816 code | everything re-derived: phase 7's hundreds of recorded decisions re-applied by hand, each a chance to slip | about phase 7's again: 1,743 routines | estimated 1.5-2 times faster than (a) on pointer, integer and math work, and a third smaller |
| (c) | **A mix:** (a) whole, then chosen routines rewritten in 16-bit code where a measurement says it pays | (a)'s, and each rewrite held to the same vectors bit for bit | (a)'s, then a stage a rewrite | (a)'s, then faster where it counts |

**Recommended: (a) now, (c)'s rewrites later** ([question 1](#10-questions-for-the-owner)). (a) keeps everything the
OO-1's port has earned: the 1,743 routines checked by `mbf.py`'s vectors and the corpus, the IBM pass, the 3.22
fix of FMUL's overflow sign.
(b) would spend a phase 7 to reach where (a) starts. Its speed matters less on the OO-2, which is 1.43 times faster
before any change, and which has the OO-AP for single precision's worst cases. The candidates for (c), each its own
stage on the owner's word, in the order a profile would likely put them: CHRGET and the statement loop, PTRGET
(finding a variable), `$FMULS` and `$FDIVS`'s mantissa loops (the CPU path), `FNDLIN`, the string garbage collector,
`IMULT` and `IDIV`.

### What native mode changes in the 6502 code ###

The translation already keeps OODOS 1.x's 65C816 rules (`oodos/tools/rules.py`: 0 problems in every link), so it never
points a 16-bit pointer into the zero page and never walks page 1. What native mode with DBR on the workspace's bank
still changes, counted in today's source:

| What | Sites | The change |
|---|---|---|
| A table in code read by an absolute address (`LDA table,X`): DBR is the workspace's bank, not the code's | about 140 (121 `,X`, 18 `,Y`, 1 plain) | `LDA f:table,X` (a long address, a byte and a cycle more); `,Y` through X or a long pointer |
| A table in code read through a pointer (`(PTR),Y` on the math constants, the messages) | to find: the 8086 source marks these by its `CS:` overrides, which the ledger locates | the pointer read long (`[PTR],Y`, its bank byte the code's), or the table copied into the workspace bank once, whichever is smaller |
| `JMP (vector)` through a RAM vector: native mode reads the vector from bank 0 | 7 (`ERRHOOK`, `MCLJMP`, `BXVEC`, `MINUPD`, `MAXUPD`, `GOPV`, `CLADR`) | through the code bank (`JMP (table,X)` reads the program bank) or `PUSHRET` |
| `JMP (table,X)` | 23 | none: it reads the program bank, where its table is |
| `TSX`, `TXS`: the stack pointer is 16 bits and lives in a pool page, not page 1 | 12 | saved and set at 16 bits |
| FARCALL's sites (`FARFIX`'s lists) | about 256 | `JSR` within a code bank; `JSL` to a thunk across (below) |
| OODOS 1.x's BDOS calls (`JSR BDOS`) | the OEM layer's | `OS_CALL` through a wrapper: `REP #$30`, the call, `SEP #$30` |
| `zp,X` relying on the zero page's wrap at 256 | none expected | the checker looks |

**A build check makes this mechanical,** as `rules.py` did for 1.x: `native.py`, run on every link with its map, fails
on an absolute operand whose target is in a code segment, a `JMP (abs)`, a `TSX` or `TXS` outside the two macros that
handle S, and an instruction that reaches the I/O region. It is the guard on (a): a site the counts above missed is a
build failure, not a wrong answer.

**The code banks.** About 80 KB of code and tables don't fit one bank. They go in two, split along 1.x's far-call
lines, which were drawn so that no code crosses them with stack tricks (FARCALL itself pushed a frame there):

| Bank | 1.x's parts | Estimated |
|---|---|---|
| Code bank A | the resident core, P1 (math, PRINT, INPUT), P2 (entry, LIST, errors), P3 (the other statements), P4 (files), P8 | about 52 KB |
| Code bank B | P5 (graphics), P6 (the text screen and the keyboard), P7 (sound, timing, the controllers, events) | about 28 KB |

Within a bank a far call becomes a `JSR`. Across, a `JSL` to a three-instruction thunk (`JSR target`, `RTL`) made by
the build from the imports list (`ressym.lst` is that list today), so no routine needs two return conventions. A
crossing costs about 20 cycles, against FARCALL's 284. The loader, `GWBASIC.OVL`, the home block, the page table
and the far-call patching go: the `.816` loader puts the two code segments anywhere and relocates them.

**The widths.** GW-BASIC runs with A, X and Y 8 bits, as written. 16-bit code appears only in the `OS_CALL` wrapper,
the two stack macros and, later, (c)'s rewrites, each between a `REP` and a `SEP` the checker pairs.

**The toolchain:** ca65 and ld65, as the kernel uses: `.setcpu "65816"`, `.a8` and `.i8`, `f:` for long addresses;
`tools/mk816.py` makes the `.816` from three links. The source tree is [question 3](#10-questions-for-the-owner).

## 2. The memory layout ##

### Bank 0 ###

The scheduler's plan makes bank 0's pool the limit on how many processes run (branch `docs/sched-plan`'s sched.md,
section 8). GW-BASIC asks for little of it:

| What | Pages | Why |
|---|---|---|
| The direct page | 1 | GW-BASIC's pseudo-registers and the FAC, `$00-$EF` today; all 256 bytes are the program's under 2.x |
| The stack | 4 (1 KB, the header's `stack`) | return addresses only, as on the OO-1, where they fitted page 1 beside OODOS's own use; the BASIC stack is in the workspace. The deepest use is measured in GW2 and the figure set from it (sched.md's rule for GUI programs) |
| The kernel stack | 2 | sched.md's, for every process |

Seven pages, as sched.md's GUI program with a 1 KB stack: 29 such processes fit beside it.

### The workspace bank ###

GW-BASIC allocates it at start-up: `MEM_ALLOC` of 256 pages with `MAF_BANK`, a whole bank of its own. DBR holds it
while BASIC runs. Its bottom holds the interpreter's variables, at addresses fixed when GW-BASIC is linked (an
absolute address in a bank needs no relocation, whichever bank the allocator gives); the workspace runs from there to
the top: the program, the variables and arrays up, the strings down, the BASIC stack, as on the OO-1.

**Where the interpreter's own variables go** ([question 2](#10-questions-for-the-owner)):

| | What | Free for BASIC, estimated | Cost |
|---|---|---|---|
| L1 | **In the workspace bank, below the workspace,** as the 8086's data segment held them beside BASIC's data: the line buffer, the string temporaries, the FIELD and file buffers, the screen's tables, everything 1.x keeps in fixed RAM and the blocks' RAM | **about 60,500** (65,536, less about 5,000 of variables: 1.x's 5,700 without OOLIB's event area, the transfer buffer, the page table and `gxmem`'s state) | nothing more: absolute addresses stay absolute |
| L2 | **In a data bank of their own,** but for what BASIC's 16-bit pointers reach (the line buffer, the string temporaries, the FIELD buffers: about 1 KB) | about 64,500 | about 4,400 absolute references made long (a byte and a cycle each), or every workspace pointer made a long one (`[dp],Y`, with a bank byte beside each) |

**Recommended: L1.** It is the PC's own arrangement (a PC's GW-BASIC keeps its variables in its data segment, which is
why it shows about 60 KB and not 64), it changes nothing in the core's 4,400 references, and it meets decision 1's
"about 60 KB, as on a PC". It reads decision 1's "data in other banks" as the interpreter's read-only data, its
tables and constants, which do go with the code. L2 is the literal reading; its 4 KB come at the price above. Either
way, two of 1.x's cold buffers (P6's line table, about 600 bytes, and P7's COM queue, about 550) can later move out
by long addresses in their own few routines, for about 1.1 KB more, if a measurement wants it.

**The figure.** With L1, about **60,500 bytes free** at start-up. It is an estimate to within about 500 bytes; GW1's
size gate computes it from the map, as `gwsize.py` does today, and fails under the floor the owner sets
([question 2](#10-questions-for-the-owner)). The PC's own figure for comparison is read from the owner's 3.22 disk
image in GW1b, not assumed here.

**The top of the bank.** On the OO-1 no BASIC address passed `$BFFC`; here strings reach `$FFFF`. A 16-bit sum that
carries out, and a pointer compared as signed, behave differently at the top. The 8086 source was written for a
64 KB segment, so its arithmetic is right; what is checked is the translation: GW2 runs the corpus with the workspace
filled to its last bytes (strings at the top, an array to the end, `CLEAR ,&HFFFF`), and `/M:` and `CLEAR` take
values to `&HFFFF`.

### The rest ###

| Where | What |
|---|---|
| Two code segments, any banks the loader gives | the interpreter's code and its tables (section 1) |
| Card memory, on the video card | the text pages, the font, each graphics mode's surfaces, as 1.x took them (section 3) |
| The sound card's store | the note blocks for SOUND and PLAY |
| Nothing else | no overlay file, no blocks of code |

## 3. The OEM layer on 2.x ##

**The rule for this section.** The source has no code for any of it: the 152 symbols the release leaves undefined
(screen, graphics primitives, keyboard, sound, joystick, serial ports) and the file layer under DOS's calls. On the
OO-1, phase 7 wrote that layer and the owner ruled on each choice; the 1.x User's Guide's chapter 7 records the
result. **This plan proposes 1.x's behaviour as the reference for 2.x's OEM layer**, re-built on 2.x's groups, and
lists every place where the OO-2 or OODOS 2.x makes it differ. What the source has (the statements' parsing, LINE,
CIRCLE, PAINT and DRAW's algorithms, PLAY's language, the file statements' logic) carries as translated.

### Start-up and the two modes ###

- **What the source has:** start-up, the banner, the bytes free, the switches' parsing.
- **OEM:** what a mode is, and where lines come from.
- **Proposed:** as 1.x, two modes chosen at start-up.
  - **Its own screen** when `VID_OPEN` succeeds: the display, the USB keyboard through the input group (with
    `INO_TAKE`), and everything below. The console is then COM1's alone, as for any program holding the display.
  - **The console** when there is no video card or another program holds the display (`E_NODEV`, `E_BUSY`):
    `CON_IN` and `CON_WRITE`, screen statements `Advanced feature`, as 1.x. OODOS 2.x has no line-input call, so
    GW-BASIC edits a typed line itself (Backspace, ^U, ^X, Return), as the 2.x shell does.
- **The switches** `/F:`, `/S:`, `/C:`, `/M:` as 1.x, `/M:` now to `&HFFFF`. A program named on the command line runs
  as 1.x's does.
- **The banner** names the OO-2 ("GW-BASIC for the OO-2"), with Microsoft's line, as 1.x's.

### The text screen: SCREEN 0, LOCATE, COLOR, WIDTH, the editor, KEY ###

- **What the source has:** the screen editor (SCNEDT), the statements' parsing, KEY's logic.
- **OEM:** the driver (SCNDRV's primitives: a cell written and read, scroll, the cursor, the key line).
- **Proposed:** 1.x's text screen, on the video group: a text layer of the program's own (`VLT_TEXT80` or
  `VLT_TEXT40`), 25 rows in the middle of 30 or all 30 (`WIDTH n,m`), the pages as surfaces (four at 80 columns,
  eight at 40), its cells written **through the aperture** (`VID_MAP`), not a port: 1.x's 21,000 cycles for 80
  characters were the port's, and go. Scroll by `VOP_COPY`, the page then mapped again (a draw command takes a
  surface back from the aperture).
- **The font** ([question 5](#10-questions-for-the-owner)): a layer's characters come from a surface of the program's,
  and the console's font isn't one. 1.x's layer named the console's font, or a copy of it.
  - (a) **Built into GWBASIC.816:** the same 8x16 font OODOS's console uses (`oo2/font/vga8x16.bin`, CC BY-SA 4.0),
    as BOOT.BIN carries it, with its notice beside GW-BASIC's licence.
  - (b) An addition to the video group that lends a program the console's font surface.
  - (c) A font of our own.

  **Recommended: (a):** no OODOS change, the console's look, and the precedent is BOOT.BIN's.
- **COLOR, CLS n, the key line, blinking, the border** as 1.x. **PALETTE** stays Syntax error, as 1.x: it isn't in
  BASIC 3.0.
- **DEF SEG's screen page** is the page surface's own bytes, through the aperture.

### Graphics: SCREEN 1, 2, 10-13 ###

- **What the source has:** PSET, LINE, CIRCLE, PAINT, DRAW, GET and PUT, VIEW, WINDOW, PMAP over the OEM's pixel
  routines (SETC, READC, MAPXYC, the scan routines).
- **OEM:** the pixel routines, the modes, the text over the graphics.
- **Proposed:** 1.x's modes on the same layer types, which the OO-2's card keeps: SCREEN 1 a 4-bit tile layer used as
  a frame (a tile a cell), SCREEN 2 mono with each row drawn twice, 10 bitmap 256, 11 bitmap 512, 12 mono 640 x 480,
  13 bitmap 640. The text over them is the other layer. Pixels by GW-BASIC's own routines **through the aperture**
  (a 640 x 480 byte-a-pixel surface is 300 KB of the aperture's 512 KB), never the card's DRAWLINE, whose pixels
  wouldn't be the source's. CLS by `VOP_FILL`. Every choice phase 7 recorded (clipping, LINE's style, PAINT's tile,
  the default colours, SCREEN 10's fixed palette) carries.

### Sound: SOUND, PLAY, BEEP, ON PLAY ###

- **What the source has:** PLAY's language (MACLNG), SOUND's and PLAY's statements, the queue's logic.
- **OEM:** DONOTE (a note to the device), the queue's count, BEEP.
- **Proposed:** 1.x's, on the sound group. 1.x built its own note blocks for the card's music sequencer, which the
  OO-2's sound card keeps (function 82's records in their 2.x form): `SND_LOAD` with `SOP_MUSIC_LOAD`, then
  `MUSIC_PLAY`; PLAY(n) from `MUSIC_STATUS` (open to any program); ON PLAY(n) from `MUSIC_THRESH`'s event in the
  input queue (`INK_SOUND`); BEEP by `SOP_BEEP`, 800 Hz for a quarter second, as 1.x. No card: SOUND and PLAY Illegal
  function call, as 1.x.
- **When GW-BASIC holds the card** ([question 10](#10-questions-for-the-owner)): it is exclusive, and under the
  scheduler another program may want it. **Recommended:** from the first SOUND, PLAY or BEEP until SYSTEM, so that
  music in the background plays on after END, for CONT, as 1.x's does.

### The keyboard, the function keys, INKEY$ ###

- **What the source has:** the key queue's logic, the soft keys' expansion, KEY(n)'s traps.
- **OEM:** the keyboard itself.
- **Proposed:** 1.x's: the PC's codes from each key's HID usage and modifiers (1.x's table carries), the soft keys,
  KEY 15-20, Caps Lock on at start-up (by `IN_CONFIG`'s `ICW_CAPS` where the card's firmware has it; else as the card
  has it), the repeat at half a second and 30 a second (by `IN_CONFIG`, where 1.x repeated keys itself).
- **Break.** On the OO-1 ^C broke a program, and Pause went to the ROM's monitor. On 2.x Pause is Break, which ends
  the program, and here the program is GW-BASIC: the BASIC program in memory is lost. ^C still breaks a BASIC program,
  as 1.x. [Question 6](#10-questions-for-the-owner) asks for an addition that lets GW-BASIC take Pause as a PC takes
  Ctrl-Break.

### STICK and STRIG ###

- **What the source has:** the statements and STRIG's trap logic.
- **OEM:** RDSTIK and the buttons.
- **Proposed:** 1.x's: the game port's four paddles (`IN_STATUS`'s `ISB_PADDLES`, 0-255) as the PC's two joysticks'
  axes, its buttons (`ISB_GAME`, and `IEK_GAME`'s events for the latches) as STRIG's. USB gamepads aren't joysticks
  here ([question 11](#10-questions-for-the-owner)).

### COM1:, COM2:, LPT1: ###

- **What the source has:** the device code above the OEM's INICOM and the port routines; LPRINT and LLIST.
- **OEM:** the ports.
- **2.x:** a program has COM2 only (COM1 is the console's; lending it is deferred), and no printer port (`SIO_LPT`
  deferred).
- **Proposed:** `COM2:` on the serial group, with 1.x's options and errors re-mapped to `SIO_CONFIG`'s and
  `SIO_STATUS`'s; `COM1:` Device unavailable ([question 8](#10-questions-for-the-owner)); ON COM(n) by `SIO_STATUS`'s
  count at the trap poll ([section 5](#5-under-the-scheduler)); LOC the bytes waiting, LOF the room. `LPT1:`, LPRINT
  and LLIST Device unavailable until OODOS has a printer ([question 9](#10-questions-for-the-owner)).

### Files ###

- **What the source has:** the file statements over DOS's FCB calls and its name parsing.
- **OEM:** what a name is, and the calls beneath.
- **2.x:** paths and handles, no FCBs; OOFS's folders and names of up to 255 characters, compared without case; CP/M
  volumes as flat folders with 8.3 names; a volume's name may be a single letter.
- **Proposed** ([question 12](#10-questions-for-the-owner)): the manual's DOS-style paths with OOFS's names in them.
  `A:` is the volume named A (as any name), `\` and `/` both separate folders, a name keeps its length and case,
  `.BAS` is added where the manual says when the last name has no `.`. CHDIR, MKDIR and RMDIR do what the manual says,
  on `FS_CHDIR`, `FS_MKDIR` and `FS_DELETE`; FILES lists a folder by `FS_READDIR`, its patterns matched by GW-BASIC.
  The process's current volume and folder are OODOS's (inherited from the shell). Files open at once: 1.x's three,
  `/F:` read and ignored, as 1.x (OODOS's 32 handles are shared by every program).
- **Records:** `FS_SEEK` and `FS_READ`; LOF the file's length; APPEND at its end. No 32 MB cap: OOFS's. ERDEV the 2.x
  error's code, ERDEV$ the volume's name.
- **1.x's saved programs load as they are.** The tokens and the file format are the same translation's, so a `.BAS`
  saved on the OO-1 and carried on a CP/M image, mounted by the shell's `MOUNT`, loads.
- **SHELL, ENVIRON, IOCTL:** not in the 1983 source; deferred, as 1.x left them ([question 13](#10-questions-for-the-owner)).

### DEF SEG, PEEK, POKE, BLOAD, BSAVE ###

- **What the source has:** the statements, DEF SEG's segment arithmetic.
- **OEM:** what an address is.
- **2.x:** no program may read or write memory it doesn't own; there is no 1 MB to map.
- **Proposed** ([question 14](#10-questions-for-the-owner)): DEF SEG alone, and segment 0, the workspace bank (offset
  n its byte n, as 1.x's segment 0 was its own memory); segments `&H8000-&H8FFF` the current screen page, as 1.x;
  `&HB800` and `&HB000` the screen page too, as a PC's (nothing else is there on the OO-2); any other segment Illegal
  function call. BLOAD and BSAVE on the same map.

### CALL, CALLS, USR ###

- **What the source has:** the statements and their argument lists.
- **OEM:** the machine code's convention.
- **Proposed** ([question 15](#10-questions-for-the-owner)): 65816 code in the workspace bank (POKEd or BLOADed, as
  1.x's rules say), entered by `JSL` with A, X and Y 8 bits, D GW-BASIC's direct page and DBR the workspace bank;
  1.x's registers and list (A the count, X and Y the list's address in the bank); back by `RTL` with the widths as they
  came. A routine may call `OS_CALL` under the Programmer's Guide's rules. WAIT, OUT and INP stay Illegal function call.

### TIMER, DATE$, TIME$ ###

- **Proposed:** 1.x's: TIMER from the real-time clock's second and `TM_MS`; DATE$ and TIME$ by `OS_TIME_GET` and
  `OS_TIME_SET`, the same DS3231 and so the same years, 2000-2099.

### The OEM layer's open items ###

| Item | Proposed | Question |
|---|---|---|
| The text font | built into GWBASIC.816, as BOOT.BIN carries it | 5 |
| Break | ^C as 1.x; Pause ends GW-BASIC until an addition lets it catch Pause | 6 |
| The trap poll (events, ^C, COM, PLAY, TIMER) | every 8th statement, by `IN_STATUS` and the like | 7 |
| COM1: | Device unavailable; COM2: works | 8 |
| LPT1:, LPRINT, LLIST | Device unavailable until OODOS has a printer | 9 |
| The sound card | held from the first sound until SYSTEM | 10 |
| USB gamepads | not joysticks; the game port only | 11 |
| Names and folders | OOFS's names in DOS-style paths | 12 |
| SHELL, ENVIRON, IOCTL | deferred | 13 |
| DEF SEG's segments | 0 the workspace; `&H8000` and `&HB800` the screen; else refused | 14 |
| CALL and USR | 65816 code in the workspace bank, by `JSL`, 8-bit registers | 15 |

## 4. The OO-AP ##

### What goes to the card ###

Decision 4 asks for identical results. That settles what may go:

| Work | On the card? | Why |
|---|---|---|
| `$FADDS`, `$FSUBS`, `$FMULS`, `$FDIVS` (single precision) | **yes, from GW6** | the card's MBF mode is GW-BASIC's own steps (ooap's `ref.gw`, held to contract (d) and to 3.22) |
| STR$ and PRINT's free format of a single (`$FOUT`'s plain path), by FTOA | **later, a stage of its own** after contract (d) has STR$'s data (ooap's AP5) and they match bit for bit | 20,380 cycles on the CPU; PRINT USING's formats stay the CPU's |
| VAL and number input (`$FIN`) by ATOF | **no** | `$FIN` decides the type (integer, single, double) as it reads; the card returns a register |
| Doubles | **no** | the card has none in v1 (`OOAP_F_DOUBLE` reserved) |
| SIN, COS, TAN, ATN, EXP, LOG, SQR, `^` on the card's own routines | **no** | CORDIC within an ulp, not GW-BASIC's digits. They speed up anyway: GW-BASIC's polynomials are made of the four operations above, which go to the card |
| Integer arithmetic, compares, INT, FIX | **no** | already a few dozen to a thousand cycles; the bus would cost as much |

### Where the dispatch is ###

At the four routines' entries, after the operands are in GW-BASIC's registers and before its own steps: one test of a
byte in the direct page (`BIT APON`, `BMI`), 5 cycles when the card is off. The card path writes the two operands to
OPBUF in MBF32 (format 6), runs FLD, the operation and FST, and puts the result where `$ROUNS` would have:

- **Only entries whose contract is a rounded single.** An internal caller that wants the unrounded extension byte
  (a polynomial step, `$FOUT`'s scaling) keeps calling the CPU's inner routine. GW6 starts with an audit of every
  caller of the four, by the ledger.
- **The flags become GW-BASIC's own messages:** ERRCODE's OVF goes through GW-BASIC's overflow routine (the "Overflow"
  message, or ON ERROR's error 6, as the CPU path), DZ through the division-by-zero routine, UNF to the silent 0 GW-BASIC
  gives. The card's saturated values are already GW-BASIC's (its sign rules included: ref.gw follows 3.22's).
- **The mode is set once** at the open: CONTROL's ROUND 0 (MBF), SINGLE 1, IEN 0; FMT and REGSEL set once and kept.
- **Estimated cost on the card path** (16-bit stores to OPBUF, the card's 25 MHz hiding its microcycles behind the
  bus): about 120-180 CPU cycles for each of the four, against the CPU path's figures above (which on the OO-2 are the
  same cycles, or fewer after (c)). So FMUL about 10 times faster, FDIV about 15, FADD about twice. To be measured at
  GW6, not pinned.

### Presence, and the fallback ###

At start-up, and nowhere else:

1. `OS_VERSION`: group `$15`'s version, 0 if this OODOS has none: then the CPU path, silently.
2. `AP_OPEN` (group `$15`'s open): `E_NODEV` (no card, the emulator's switch off, or a card OODOS doesn't drive) or
   `E_BUSY` (another program holds it): the CPU path.
3. The card's report: DP_FWVER's major equal to the host contract's major GW-BASIC was built for (its `ooap.pin`), its
   minor at least the one built for (`>=`); STATUS's UCODE set. Anything less: close it, the CPU path.
4. **A start-up check:** a handful of fixed operands (each operation, an overflow, a divide by 0), each compared with
   the CPU path's bits. A card that differs isn't used, and GW-BASIC says so once.

The CPU path is always built in and is the same code as without a card. With the card in use, nothing a program can
see changes but time.

### What group `$15` must give (oodos's APD2) ###

GW-BASIC needs only the scalar unit:

- **An info call any program may make:** whether the card is there and enabled, its ID, DP_FWVER and DP_FWBUILD,
  DP_FEATURES, STATUS's UCODE, and **the address of its own registers** (so no program hard-codes `$F85000`).
- **An exclusive open and a close** (D10's rules): the holder is the only program that touches the scalar unit; the
  close and the holder's end, however it comes, reset the scalar unit and put CONTROL back.
- **Direct access to the scalar registers** (`+$00-$7F`: CMD, REGSEL, FMT, OPBUF, CONTROL's ROUND, SINGLE and IACK,
  STATUS, ERRCODE, TEXT) **for the holder while it holds the card,** as `TM_OPEN` gives timer 1: never the protocol's
  registers (`+$080` on) or the rings, never CONTROL's IEN. A system call for each operation would cost more than the
  CPU's own FADD, so a call-only group would leave the card useless to GW-BASIC.
- Jobs, overlays and vector memory: not needed by GW-BASIC.

GW-BASIC holds the card for its whole session when it gets it; a C program built for the card then gets `E_BUSY` and
says "OO-AP required", as ooap's answer 9 has it. [Question 16](#10-questions-for-the-owner) asks about both points.

## 5. Under the scheduler ##

The scheduler (branch `docs/sched-plan`, OODOS 2.3) isn't built. Nothing in GW-BASIC depends on it: GW2-GW5 run on
2.2 as it is, and every point below works on one CPU without it.

- **A foreground process like any other.** Run from the shell, it is the foreground: it has the console and the input
  device's keys (sched.md reads `INO_TAKE`'s "the running program" as "the foreground"). Started with `&`, `VID_OPEN`
  and `IN_OPEN` may find the devices held: it runs in the console's mode, and its `CON_IN` waits until `FG`.
- **Its devices are exclusive,** each by D10's rules: the display while on its own screen, the input device, the
  sound card from its first sound, the OO-AP if it got it, timer 1 never (it isn't used), COM2 while open.
- **Break** goes to the foreground, as now ([question 6](#10-questions-for-the-owner)).
- **Waits that sleep.** Every place GW-BASIC waits is a call that sleeps (sched.md's P3 makes them yield, P6 sleep):
  - a typed line, the editor, INPUT, LINE INPUT, INPUT$: `IN_READ` with `IRF_WAIT` (or `CON_IN` in the console's mode);
  - PLAY and SOUND in music foreground: the sound card's event through the same `IN_READ`, not a poll;
  - BEEP's quarter second, and the PC's ticks SOUND counts: `TM_SLEEP`.
- **INKEY$ with nothing waiting** ([question 17](#10-questions-for-the-owner)) returns at once, as it must. A program
  that loops on it would spin; with group `$04` at interface 2 or later, GW-BASIC calls `PROC_YIELD` when INKEY$ finds
  nothing, so the loop gives its slice away. The loop is a few hundred cycles slower when nothing else runs; measured
  at GW5.
- **The trap poll** ([question 7](#10-questions-for-the-owner)). 1.x read OOLIB's event area in memory at every
  NEWSTT, for nothing. On 2.x the events are behind `OS_CALL`, an estimated few hundred cycles (measured at GW2), which
  at every statement would cost the core loop 5-10%. Proposed: the poll (the input queue's count, COM2's bytes, the
  sound card's events, TIMER's time) every 8th statement, about 1% of the loop, with a trap or ^C seen within 8
  statements, about 4 ms. An OODOS addition could make it free (a byte in the program's memory that OODOS sets when
  something arrives); asked only if the measurement says so.
- **No hold.** GW-BASIC has no raster effects or sampled sound to time by hand, so it never asks for `PROC_HOLD`.
- **Bank 0:** seven pages ([section 2](#bank-0)).

## 6. Testing ##

**The rule:** the tests carry over and the expected outputs don't move, but for the OEM differences this plan lists,
each a named change the owner approves at its stage. Proportional testing: no mutants by default, no cycle counts or
incidental figures pinned (cycles are measurements, brought to the owner once, never guards), seeded runs repeated
on a fresh seed before a stage is presented.

| | What | Where | From |
|---|---|---|---|
| T1 | **The flat 65816 image:** every module but the OEM's, linked with a harness, run on a small runner over ooe-6502's `cpu65816` core (as `run6502.cpp` runs the 6502 image over `cpu6502`), the runner answering `OS_CALL`'s console calls as `run6502` answers the BDOS's. `check.py`'s vectors (bit for bit against `mbf.py`, at its default count and at the larger seeded counts) and `programs.py`'s 43 programs with their `.out` and `.differ`, unchanged | `oodos2/gwbasic/test/` (or the shared tree's, question 3) | GW1 |
| T2 | **The corpus on the OO-2 kit:** the 6502 repository's `emulator/test/host/gwbasic/` programs (about 300, with `.out` and `.differ`) brought into oodos, run on the kit through `test/oo2`'s rig (`type_usb`, `screen_text`, the card from `tools/mksyscard.py`), the console's mode and the own screen's | `test/oo2/test_oo2_gwbasic_*.cpp` | GW2 on |
| T3 | **1.x's emulator suites' cases** re-expressed against the 2.x rig: what each checked (the editor's keys, the screen's cells, the pixels by `RECT_READ` or the aperture, the notes the sound card was sent, COM2's bytes) | the same | GW3-GW5, each stage its area's |
| T4 | **Real GW-BASIC 3.22:** ooap's measured cases (the 10,000 random pairs and 26 special cases, the overflow signs) as a program in the corpus with 3.22's output; then the corpus run on 3.22 under DOSBox (the owner's disk image, outside the repositories, in a throwaway container), each difference from the port a finding for the owner, recorded as `.differ` when the owner rules | the corpus | GW1b |
| T5 | **The OO-AP:** contract (c)'s MBF-mode vectors and contract (d)'s GW-BASIC data through GW-BASIC's four routines, with the card off and on, the results equal bit for bit; the whole corpus run twice, the emulator's OO-AP switch off and on, every output equal; a card that fails the start-up check refused (by ooe-6502's fault injection) | T1's runner and T2's rig | GW6 |
| T6 | **The gates:** the size gate (the free bytes against the floor), the ledger (its lines naming 2.x's files and labels), `native.py`, `make -C docs check`, `tools/check.sh changed main` | every stage | GW1 on |

- **T1 stays** after GW2: it is the fast check of the core (seconds), and the core's (c) rewrites are tested by it
  first.
- **APD1's mode** (ooap's contract (d): GW-BASIC's results for ooap's operand files) runs on T1's runner too, so ooap
  can take its data from the 2.x port when it wants; the 2.x port's results must equal 1.x's, which T5 shows.
- **The expected outputs' oracle** stays the manual, then the source, with PC-BASIC a check only; T4 adds 3.22, which
  wins over the source (decision 3). A case where 3.22 and the manual disagree goes to the owner
  ([question 18](#10-questions-for-the-owner)).

## 7. Stages ##

Each is a branch in oodos, with its own gate (T6 and its stage's tests), the books changed on the same branch where it
touches them, merged on the owner's word. Names: GW, to stay clear of S (2.x's stages), P (the scheduler's), AP, APD,
APE and APO (ooap's), and C (oocc's).

| Stage | Branch | What lands | Tested by |
|---|---|---|---|
| **GW0** | `docs/gwbasic2-plan` | This plan. | `make -C docs check` |
| **GW1** | `feat/gw1-core` | The build: ca65 in 65816 mode, the source tree (question 3), the two code banks and their thunks, the native-mode changes of section 1, `native.py`, the size gate at the floor decided, the ledger on the new labels; T1's runner and harness. **No OODOS yet.** | T1 (the vectors, the 43 programs); T6 |
| **GW1b** | `test/gw1b-322` | T4's harness: the corpus and ooap's cases run on 3.22 under DOSBox, the differences listed for the owner. Runs beside GW1. | its own run; the list |
| **GW2** | `feat/gw2-console` | GWBASIC.816 on OODOS 2.2: the workspace bank, the console's mode (its own line editing), files on OOFS and CP/M volumes (paths, folders, LOAD, SAVE, OPEN and the rest), TIMER, DATE$, TIME$, SYSTEM; the stack's measured depth set in the header; the OS_CALL cost measured | T2's non-screen programs; the full-workspace runs ([section 2](#the-workspace-bank)); T1 |
| **GW3** | `feat/gw3-screen` | Its own screen: SCREEN 0, the editor, LOCATE, COLOR, WIDTH, CLS, KEY and the key line, the keyboard on the input group, INKEY$, the font, DEF SEG's screen page, the trap poll | T2's screen programs; T3's editor and screen cases |
| **GW4** | `feat/gw4-graphics` | SCREEN 1, 2, 10-13; PSET to PMAP; GET and PUT; DEF SEG's graphics pages | T3's graphics cases (pixels read back) |
| **GW5** | `feat/gw5-devices` | SOUND, PLAY, BEEP, ON PLAY; STICK, STRIG; COM2:, ON COM; ON TIMER, ON KEY's last parts; LPT1:'s refusal; INKEY$'s yield where group `$04` has it; CALL, CALLS, USR | T3's sound, COM and trap cases |
| **GW6** | `feat/gw6-ooap` | The OO-AP's dispatch, its presence and start-up check, after oodos's APD2 lands (and needing ooap's APE1, APE6 and the kit with the switch) | T5 |
| **GW7** | `release/2.x` (the next minor) | The User's Guide's GW-BASIC chapter for 2.x (written for a reader with the manual, as 1.x's), the card with GWBASIC.816 and LICENSE.TXT in `SYSTEM:/System/Commands`, the demo programs, the release record | the whole suite; `make -C docs check`; the release steps |
| **GW8** | `feat/gw8-*`, one a routine | (c)'s 16-bit rewrites, each on a profile and the owner's word; FTOA on the card after ooap's AP5 | T1's vectors bit for bit; T5 |

**What the owner sees first: GW2.** On the emulated OO-2, `GWBASIC` typed at the shell's prompt prints the banner and
about 60,000 bytes free, and runs 1.x's `FIB.BAS`, `PI.BAS` and `INTEREST.BAS` from an OOFS volume, and loads
programs saved on the OO-1 from a CP/M image. GW1's result (the vectors and programs passing on the 65816, and the
free-bytes figure from the size gate) comes before it, as a report.

**GW5, as built** (merged 2026-12-07, `feat/gw5-devices`; its suite `test_oo2_gwdev`, 13 cases). Where it differs
from the row: **ON TIMER** has no tick hook on 2.x, so it counts seconds from `TM_MS` at the trap poll (every 8th
statement while a trap is on), catching up any it missed; the VIA's timer 1 stays free for a program (`TM_OPEN`).
**Waits for the sound card's room** sleep 1 ms by `TM_SLEEP` and check Break, rather than reading its events by
`IN_READ`, which would take keys from the keyboard's path. **1800 baud** isn't an OODOS rate: Bad file name.
Judgement calls: BEEP rings the console's bell when the card can't be held; STICK A has buttons 1-2 and B button 3;
RS is accepted but RTS can't be held low; 1.5 stop bits with 5 data bits go as 2; LOF is 128 less the bytes
waiting; CALL and USR return with 8-bit registers; a refused `SIO_WRITE` is Device I/O error. INKEY$'s yield costs
about 53 µs a call. 1.x byte-identical; FRE 60,330.

**GW7, as built** (`feat/gw7`, 2026-12-08; the release itself is OODOS 2.3's):

- **The chapter:** [the 2.x User's Guide, chapter 5](../../docs/oodos2-users-guide/05-oobasic.md).
- **The card:** `make -C oodos2 card` puts GWBASIC.816 and LICENSE.TXT (`oodos/gwbasic/LICENSE`) in
  `SYSTEM:/System/Commands`, and the demos in `SYSTEM:/Demos` (`tools/mksyscard.py --text`).
- **The demos:** twelve of `basic/`'s thirteen, the OO-2's copies of two (`basic/oo2`, their remarks only). `cpi.bas`
  is left out (three points on a circle), and `oodos/demo`'s UIDEMO, which is OOUI's, 1.x's alone.
- **Fixed on the way,** each met by typing a program's name after `GWBASIC`: a `/` in its path started the switches, so
  under OODOS 2.x only `/`, a character and `:` do (a departure from the source, following answer 12); a space after the
  name, as the shell's Tab leaves, was part of it; a name in quotes wasn't taken; and a name not found, or a switch in
  error, wasn't seen on the display.
- **Left as it is:** `GWBASIC &` takes the display, where section 5 expected the console's mode, and the shell in the
  foreground goes on reading the keyboard, so a key goes to both. The chapter says to start it in the foreground.
- **The tests:** `test_oo2_gwscreen` and `test_oo2_gwgfx` each run as seven tests.

**Order with the other plans:** GW1-GW5 need nothing that isn't in OODOS 2.2. GW6 waits for APD2, which waits for
ooap's APE3. The scheduler's stages can land before, between or after; GW5's yield is used only where the group's
version says it is there.

## 8. Risks ##

- **Native mode's traps in a 6502 translation:** a table read through the wrong bank, a vector read from bank 0, a
  return address popped across a bank's thunk, S taken as 8 bits. `native.py` catches the first three by rule; T1
  and the corpus catch the rest. The far-call lines the banks follow were already free of stack tricks.
- **Pointers at the top of the bank:** the OO-1's workspace never passed `$BFFC`, so code in the translation may treat
  an address's bit 15 or a carry out of 16 bits in a way that never mattered. GW2's full-workspace runs look for it.
- **The OEM layer is most of the work.** About 36 KB of 1.x's 6502 code (P4-P7) sits on OOLIB, the W1 contract and
  function 83's port; its logic carries, its primitives don't. It is staged by area so each is tested as it lands.
- **The corpus's expected outputs** include the OO-1's own (its COM1:, its LST:, its drive letters, its DEF SEG). Each
  OO-2 difference changes an expected output, which must be the owner's approved change, not a quiet re-pin.
- **OODOS calls cost more than 1.x's memory reads** (the trap poll, the keyboard). The every-8th-statement poll bounds
  it; GW2 measures the call.
- **The OO-AP** needs a group that doesn't exist, with a direct-register contract that is new for OODOS (only timer 1
  has one), and a card whose firmware isn't written. The CPU path is complete without it, so GW6 can wait.
- **3.22 against the manual:** decision 3 makes 3.22 win over the source; where it also disagrees with the manual,
  the rule isn't set yet (question 18).
- **The scheduler** isn't built: Break's meaning, the foreground and the devices' exclusivity under several programs
  are its plan's, and may move before it lands.
- **The 1.x and 2.x ports drifting.** A fix in one (as the FMUL sign was) must reach the other; question 3's shared
  core makes that one change, a fork makes it two.
- **The corpus lives in an archived repository.** It is copied into oodos once (our own files), at GW2, by a change
  of its own.

## 9. Deferred and dropped ##

**Deferred** means after this plan, an addition on the owner's word; **dropped** means not planned, with why.

| | What | Why |
|---|---|---|
| deferred | **Option 2:** arrays and strings past 64 KB, in far memory | the owner's separate call (decision 1) |
| deferred | (c)'s 16-bit rewrites | GW8, each on a measurement |
| deferred | FTOA on the OO-AP for STR$ and PRINT | after ooap's AP5 gives contract (d) STR$'s data |
| deferred | LPT1:, LPRINT and LLIST to a printer | OODOS's `SIO_LPT` is deferred |
| deferred | COM1: | OODOS's "lending COM1" is deferred |
| deferred | Break as Ctrl-Break | an OODOS addition (question 6) |
| deferred | A free trap poll (a byte OODOS sets) | only if GW2's measurement asks (question 7) |
| deferred | SHELL, ENVIRON, ENVIRON$, IOCTL, IOCTL$ | not in the 1983 source; 1.x left them too |
| deferred | 1.x's own "not in this release" list: `DELETE 100-`, `/D` and double-precision functions, `<` and `>`, `/M:`'s second value, Ctrl-PrtSc, Alt with the keypad's digits, COM's PE | as 1.x recorded them; each still the owner's to bring in |
| deferred | USB gamepads as STICK and STRIG | question 11 |
| dropped | The overlay file, the loader, FARCALL and the home block | the `.816` loader and two code banks replace them |
| dropped | OOLIB's event area, the transfer buffer, the W1 contract's rules | OODOS 2.x has none of them |
| dropped | The card's own SIN, COS, EXP and LOG for GW-BASIC | their digits aren't GW-BASIC's (decision 4) |
| dropped | VAL and number input (`$FIN`) on the card | `$FIN` types its result as it reads |
| dropped | PEEK and POKE of memory outside the workspace and the screen | OODOS 2.x gives a program no raw memory |

## 10. Questions for the owner ##

1. **How the 6502 code becomes 65816 code** ([section 1](#1-how-the-6502-code-becomes-65816-code)).
   - (a) The 6502 translation in native mode with 8-bit registers, changing only what must change.
   - (b) A fresh 16-bit translation from the 8086 source.
   - (c) (a), then chosen routines rewritten in 16-bit code on measurement.

   **Recommended: (a) now, and (c)'s rewrites later (GW8), each on a profile and your word.** (a) carries every check
   and ruling of phase 7; the OO-2's clock and the OO-AP make (b)'s speed matter less than its cost.
2. **Where the interpreter's variables go, and the floor** ([section 2](#the-workspace-bank)).
   - L1: below the workspace in its bank, as a PC's data segment holds them: about 60,500 bytes free.
   - L2: in a bank of their own, but what BASIC's pointers reach: about 64,500 free, for about 4,400 references made
     long.

   **Recommended: L1,** reading decision 1's "data in other banks" as the tables and constants, which go with the
   code; **and a size gate floor of 60,000 bytes,** warning under 60,500, so a shortfall shows early.
3. **The source tree.**
   - (a) A shared core: 1.x's `res/` and the language and math blocks assembled for either CPU, the differences in
     macros (a table read, the stack, a far call), the OEM layers apart; a gate that 1.x's GWBASIC.COM and .OVL stay
     byte for byte as they were on every 2.x branch.
   - (b) A fork in `oodos2/gwbasic/`, copied once.

   **Recommended: (a).** A fix to the language or the math (the FMUL sign was one) is then made once for both, and
   the byte-for-byte gate keeps OODOS 1.x's binaries untouched unless a change means to touch them.
4. **The program file.** GWBASIC.816 with LICENSE.TXT beside it in `SYSTEM:/System/Commands`, run by name, or a
   bundle. **Recommended: the plain `.816`,** since nothing else need go with it (question 5).
5. **The text font** ([section 3](#the-text-screen-screen-0-locate-color-width-the-editor-key)).
   - (a) The console's 8x16 font built into GWBASIC.816, with its CC BY-SA notice, as BOOT.BIN carries it.
   - (b) A video group addition lending a program the console's font.
   - (c) A font of our own.

   **Recommended: (a).**
6. **Break.** On 2.x Pause ends the running program, so it ends GW-BASIC and the BASIC program in memory is lost.
   - (a) Leave it so; ^C breaks a BASIC program, as on the OO-1.
   - (b) (a) now, and an addition to the input group asked of OODOS: a program that opens the keyboard with a new
     flag gets Pause as an event instead, so GW-BASIC stops the BASIC program as a PC's Ctrl-Break does (a second
     Pause within a second still ending it).

   **Recommended: (b),** the addition its own small plan in OODOS, used by GW-BASIC when the group's version has it.
7. **The trap poll** ([section 5](#5-under-the-scheduler)).
   - (a) Every statement: simplest, an estimated 5-10% on the core loop.
   - (b) Every 8th statement: about 1%, traps and ^C seen within about 4 ms.
   - (c) An OODOS addition: a byte in the program's memory that OODOS sets when an event, a byte or a sound event
     arrives, read at every statement for 3 cycles.

   **Recommended: (b),** with (c) asked only if GW2's measurement of a call says (b) costs more than about 2%.
8. **COM1: and COM2:.** A program has the serial card's second port only.
   - (a) `COM2:` is that port, `COM1:` Device unavailable (the names are the hardware's).
   - (b) `COM1:` is that port, since most PC programs use COM1:.

   **Recommended: (a);** COM1: comes if OODOS ever lends the console's port.
9. **LPT1:, LPRINT, LLIST with no printer device.**
   - (a) Device unavailable.
   - (b) What is sent is dropped, as on the OO-1 with no printer connected.

   **Recommended: (a),** until OODOS's `SIO_LPT`.
10. **When GW-BASIC holds the sound card.** (a) From the first SOUND, PLAY or BEEP until SYSTEM; (b) for the whole
    session; (c) released at END, NEW and RUN. **Recommended: (a),** so music plays on after END for CONT, as on the
    OO-1, and a program that never sounds leaves the card to others.
11. **USB gamepads.** (a) STICK and STRIG read the game port only, as on the OO-1; (b) a gamepad stands in for a
    joystick. **Recommended: (a);** (b) is a mapping no one has asked for, deferred.
12. **File names** ([section 3](#files)).
    - (a) DOS-style paths with OOFS's names: `A:` a volume, `\` or `/`, names of any length kept as given, `.BAS`
      added where the manual says; CHDIR, MKDIR, RMDIR and FILES on folders.
    - (b) The source's 8.3 names, cut and upper-cased, as on the OO-1.

    **Recommended: (a).** The 8.3 rule was DOS's and CP/M's, and 2.x's own volumes have no such limit; CP/M
    volumes still refuse a long name, as Bad file name.
13. **SHELL, ENVIRON, IOCTL.** Not in the 1983 source. **Recommended: deferred,** as on the OO-1; SHELL could later
    run a program by `PROC_RUN`, on your word.
14. **DEF SEG's segments** ([section 3](#def-seg-peek-poke-bload-bsave)). **Recommended:** DEF SEG alone and
    segment 0 the workspace bank; `&H8000-&H8FFF` and `&HB800`/`&HB000` the screen page (the OO-1's programs and a
    PC's listings both run); any other segment Illegal function call.
15. **CALL and USR's code.** **Recommended:** 65816 code in the workspace bank, entered by `JSL` with A, X and Y 8
    bits, D GW-BASIC's direct page, DBR the workspace bank, back by `RTL`; 1.x's registers and list.
16. **The OO-AP** ([section 4](#4-the-oo-ap)).
    - Which operations: **recommended** the four single-precision operations from GW6, FTOA for STR$ and PRINT later
      (once ooap's contract (d) has STR$'s data and they match), nothing else.
    - What group `$15` gives: **recommended** an info call, an exclusive open and close, and direct access to the
      scalar registers for the holder, as timer 1's; asked of APD2's plan.
    - How long GW-BASIC holds the card: **recommended** the whole session, when it gets it; a program built for the
      card that finds it held says "OO-AP required".
17. **INKEY$ with nothing waiting.** (a) `PROC_YIELD` each time, when group `$04` has it; (b) never. **Recommended:
    (a),** measured at GW5.
18. **Real 3.22 against the manual.** Decision 3 makes measured 3.22 win over the 1983 source. Where 3.22 also
    differs from the IBM 3.0 manual: (a) the manual stays the specification for what it states, and 3.22 wins where
    the manual is silent; each conflict brought to you once, listed; (b) 3.22 wins everywhere. **Recommended: (a).**
19. **GW1b's 3.22 harness.** DOSBox in a throwaway container, your MS-DOS 3.30 / GW-BASIC 3.22 image read-only from
    where you keep it, the corpus run on it. **Recommended: yes,** with the image's place from you; nothing of it
    goes into a repository.

## The owner's answers ##

**The plan approved by the owner, 2026-12-06,** every question as recommended (12 answered first, below):

1. (a) now, the 6502 translation run natively with 8-bit registers; (c)'s 16-bit rewrites later (GW8), each on a
   profile and the owner's word.
2. L1, the interpreter's variables at the workspace bank's foot; the size gate's floor 60,000 bytes.
3. (a), one source tree shared with 1.x, gated so 1.x's binaries stay byte-identical.
4. A plain `GWBASIC.816` with LICENSE.TXT in `SYSTEM:/System/Commands`.
5. (a), the console's 8x16 font built in, with its CC BY-SA notice.
6. (b), ^C breaks a BASIC program now; an input-group addition, its own small OODOS plan, lets Pause act as
   Ctrl-Break when the group's version has it.
7. (b), the trap poll every 8th statement; (c), an OODOS flag, asked only if GW2 measures (b) above about 2%.
8. (a), COM2: only; COM1: Device unavailable.
9. (a), LPT1:, LPRINT and LLIST Device unavailable until OODOS has a printer.
10. (a), the sound card held from the first SOUND, PLAY or BEEP until SYSTEM.
11. (a), STICK and STRIG on the game port only; gamepads deferred.
13. SHELL, ENVIRON and IOCTL deferred.
14. DEF SEG as section 3 maps it.
15. CALL and USR: 65816 code in the workspace bank, entered by `JSL` with 8-bit registers.
16. The OO-AP's four single operations, group `$15`'s contract as section 4 gives it, the card held for the session.
17. (a), INKEY$ with nothing waiting calls `PROC_YIELD` when group `$04` has it.
18. (a), the IBM 3.0 manual where it speaks, measured 3.22 where it is silent, each conflict brought to the owner.
19. Yes: GW1b's harness runs on the owner's MS-DOS 3.30 / GW-BASIC 3.22 image, read-only, in a throwaway container
    with no network, its sha256 checked; nothing of it goes into a repository. The image's place is given to the
    builder, not written here.

12. **(a), 2026-12-06:** DOS-style paths with OOFS's names: `A:` a volume (any volume's name), `\` and `/` both
    separators, names of any length kept as given, `.BAS` added where the manual says, CHDIR, MKDIR, RMDIR and FILES
    on folders; a CP/M volume refuses a long name as Bad file name. Accepted with it, knowingly:
    - **A departure from the source.** The 1983 name parser's single drive letter and 8.3 names are replaced in the
      OEM layer; the departure is listed with the port's others, and the parser's tests cover both kinds of volume.
    - **FILES' layout** is the shell's Tab list's: columns as wide as the longest name, as many as fit the screen's
      width, one name a line when a name is wider than half the screen. Names are shown as stored (their case kept);
      matching ignores case, as OOFS does.

