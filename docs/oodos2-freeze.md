# S12d: OODOS 2.0's freeze #

*Moved here from `hw/future/freeze-2.0.md` on 2026-12-13, when planning moved to Gitea: it is the interface
contract, so it stays with the code. The plans it names (`oodos2.md`, `fs.md` and the stages' files) were
`hw/future/`'s; its links to them point at the GitHub mirror.*

**Frozen at 2.0 (tag `oodos-2.0`, 2026-12-05).** The owner answered [the questions](#questions-for-the-owner) and
[the open choices](#e-the-proposed-choices-still-open) on 2026-12-05, "as recommended", but for question 8 (the
memory group built before the freeze, as stage S12f, rather than deferred). The release change is the branch
`release/2.0`, off oodos main `18777bb` (S12f merged, build 15): OODOS **2.0 build 16**, `OSVF_DEV` clear, the
banner's first line "OODOS 2.0 build 16", OOFS format version 1 (oofs's tag `format-1`), and AGENTS.md's section
"OODOS 2.0's interfaces are stable" ([below](#the-agentsmd-section)); [the release steps](#g-the-release-steps-after-the-owners-word)
say where each stands. The tag `oodos-2.0` was made on 2026-12-05, on the merge of `release/2.0` into main. Written 2026-12-05 as a proposal on
branch `docs/freeze-2.0`, off oodos main `b4ad2d7` (S12e merged, build 14), and brought up to S12f on `release/2.0`.

**The scope** is D13's ([oodos2.md](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#d13-what-the-first-20-is)): stages S0-S9 and S12 (S12a-c, S12e and,
by the owner's decision 8, S12f, [s12f-memory.md](https://github.com/jeffersonjhunt/oodos/blob/0b1c053f2ab60c67aa9040d9a4ba202337044434/hw/future/s12f-memory.md)), with the two steps between them (the USB
keyboard, [s-usbkbd.md](https://github.com/jeffersonjhunt/oodos/blob/c4655f27526ee379b9446e67b4a25fdcdf181cd2/hw/future/s-usbkbd.md); the real-time clock, [s-rtc.md](https://github.com/jeffersonjhunt/oodos/blob/0b51372bc01807cc7f36d6b724ff12d26a3c1387/hw/future/s-rtc.md)). S8b (a native compiler) isn't in
it and 2.0 doesn't wait for it. The two pieces of test-only work that were in progress beside this (the branch
`test/fload-read-error`, and ooe-6502's test API 0.12.0 with `fault_sd_read` on any unit) have merged; the tests pin
the test API 0.12.0. Neither changed an interface.

**The model** is 1.0's freeze: AGENTS.md's section "OODOS 1.0's interfaces are stable", its agreed wording in
[hw/oodos.md, "Frozen at 1.0"](https://github.com/jeffersonjhunt/oodos/blob/36bb1093899a2d28f4acb20d1d5f072784475411/hw/oodos.md#frozen-at-10-the-wording-for-agentsmd-phase-5), and the docs README's
phases. 2.x differs from 1.x in three ways that shape the wording: functions are a group and an operation, each group
with its own interface version; every block has a length word first, so a block grows at its end instead of "a
longer one is a new operation"; and the error is carry with a code in A, so "no function" is `E_NOFUNC`, not
A = X = `$FF`.

**The short version.**

- **Covered:** 80 functions in 10 groups, 25 error codes, 34 parameter blocks and the 16-byte event record (6
  kinds), the device groups' rules, `.816` version 1, OOFS's on-disk format, the card's three files and the names
  the user sees, the shell's 19 commands and Startup, `os.h` as a source API, and the version reports.
- **Not covered:** the kernel's internals, the ROM's entries and the boot record (oo-2's), the cards' protocol
  (oo-2's), cycle timing, the emulator, messages' wording.
- **Deferred after 2.0:** 51 items, and 12 dropped ([d](#d-deferred-and-dropped)).
- **Decided:** the 11 questions this proposal raised ([below](#questions-for-the-owner)), OOFS's format version
  among them (version 1, oofs's tag `format-1`); and the 161 PROPOSED choices that were open of the stages' 192
  (S12f's 13 among them), 111 of them part of what freezes (the other 50 internal), all as their stages recommend
  (the owner, 2026-12-05; [e](#e-the-proposed-choices-still-open)).
- **Audit:** every function has its entry, every built-in its entry, every error code its line; 21 documentation
  gaps found and fixed on this branch, 4 left for the owner, 3 of them done since ([f](#f-the-audit)).

## Questions for the owner ##

Raised by preparing the freeze. Each has a recommendation.

**Decided (the owner, 2026-12-05, "as recommended on the freeze decisions"):**

- **1:** as recommended. oofs freezes format version 1 (version 0's layout, the header's `version` 1, tag
  `format-1`) before the tag, and `OOFS_PIN` moves to it.
- **2, 3, 4, 5, 6, 9, 10, 11:** as recommended.
- **7:** every open PROPOSED choice in [e](#e-the-proposed-choices-still-open) is decided as recommended. The 100 that
  touch the interface freeze as built.
- **8, overriding the recommendation below:** the memory group is **not** deferred. It is built before the freeze, as
  stage **S12f**: allocate, free and info for pages and banks, owned by the caller's ID over the kernel's allocator,
  and freed at the program's end. It is part of 2.0.
- **The table's "0 without `OOFS.BIN`"** is removed (see [`OOFS.BIN`](#oofsbin)).
- **Since, for the release** (`release/2.0`): S12f merged as build 15, so the release is **build 16**, not the 15
  question 5 names; group `$02` is at version 1 with its three calls (decision 8); the tests pin the test API
  0.12.0 (question 11's work merged); oofs's `format-1` is tagged at its merge `2e75c89`, and `OOFS_PIN` names that
  commit; S12f's own 13 PROPOSED choices are decided as recommended, with the rest (question 7; the owner,
  2026-12-05).

1. **OOFS's on-disk format is still version 0, "a working draft",** whose own rule says "Version 1 is the first
   frozen one, before OODOS 2.x's driver ships" and "images made to version 0 are disposable" (oofs
   `spec/format.md`, "The version rule", at oofs `78042e5`, the commit OODOS's tests pin). OODOS 2.0 can't freeze a
   format its own repository calls disposable. *Recommendation:* before the tag, oofs freezes **format version 1**
   as its own step: version 0's layout unchanged, the header's `version` 1, "The version rule" rewritten for
   version 1 (what a later version may add, and that a reader refuses a version above its own), a golden image of
   version 1, and an oofs tag (`format-1`). OODOS's `OOFS_PIN` moves to it, `E_BADFS` refuses version 0, and the
   freeze names "OOFS format version 1, oofs tag `format-1`". OOFS keeps its own version, apart from OODOS's: a
   later OODOS that reads a format 2 says so in the books and by the file group's interface version.
2. **The cards' own commands through `SND_CMD`, `SND_LOAD`, `SND_FLOAD` and `VID_DRAW`.** These pass the card's
   opcodes, arguments and results "as the card has them" (oo-2's device protocol). 1.0 promised that function 82's
   records "are OODOS's interface whatever the card's firmware: a later firmware keeps them, or OODOS translates".
   *Recommendation:* the same promise for 2.0's allow-lists: the `SOP_` and `VOP_` operations OODOS 2.0 allows,
   their argument and result bytes as at the firmware OODOS 2.0 drives, and the `SNR_` sizes, are frozen; a later
   firmware that changed one is translated by OODOS. The protocol itself, and any command OODOS doesn't allow, stay
   oo-2's.
3. **`OOFS.BIN`'s header and imports.** Only OODOS builds it, from oofs's library and `oodos2/fs`, and the kernel
   loads exactly its own header version (3) ([s6-oofs.md](https://github.com/jeffersonjhunt/oodos/blob/dd33f9813d166f236aaac80e2c6134e8dec27a6b/hw/future/s6-oofs.md#oofsbin-and-the-shim)); nothing a third
   party writes would be loaded. *Recommendation:* internal, not covered. What is covered is that the card holds a
   file of that name.
4. **The ROM's side.** D7 decided "freeze (b)": the five ROM entries OODOS uses frozen at 2.0, the rest oo-2's.
   OODOS 2.0 calls only two of them (`BIOS_COLD` for `OS_REBOOT`, `BIOS_MONITOR` for a double Break and
   `OS_MONITOR`); it reads the ROM's version from the boot record, not `BIOS_VERSION`, and has no `DIAG` or `APPLE`
   yet ([d](#d-deferred-and-dropped)). *Recommendation:* at the tag, ask oo-2 to freeze `BIOS_COLD`,
   `BIOS_MONITOR`, `BIOS_DIAG`, `BIOS_APPLE` and `BIOS_VERSION` (its jump table's PROVISIONAL mark on those five
   lifted), the boot record's layout version 1, and "the ROM loads `BOOT.BIN` from the FAT root at `$010000` and
   calls it with the record". Those are oo-2's freeze, named in its `hw/bios.md`; OODOS's freeze refers to them.
5. **The version numbers at the freeze.** *Recommendation:* OODOS **2.0**, build **15** (the release is a change to
   the kernel's image, and the build keeps counting as it has since S2), `OSVF_DEV` clear. Each group keeps the
   interface version it has (`$00` 4, `$01` 1, `$03` 2, `$04` 1, `$10` 2, `$11` 2, `$12` 2, `$13` 1, `$14` 1): a
   program built during the development series already tests them with `>=`, and resetting them to 1 would gain
   nothing. After 2.0, a release with an addition raises OODOS's minor (2.1, 2.2, ...) and the group's version; a
   fix raises the build alone.
6. **The books' "Since" lines.** 77 function entries and 20 command entries say "Since OODOS 2.0-dev build N".
   *Recommendation (the brief's):* every one becomes "OODOS 2.0" at the freeze, the build numbers of the
   development series collapsing, since nothing before 2.0 was a release; later additions say "OODOS 2.1" and so on.
   The chapters' running history ("build 14 added ...", "stage S12e") goes too, except in hw/future, which keeps
   the history.
7. **The stages' PROPOSED choices.** None of the stage records' choice lists has been answered as a set (the merges
   approved the stages, not their P-lists), apart from the few listed as decided or done in
   [e](#e-the-proposed-choices-still-open). *Recommendation:* "as recommended" for every open one, which freezes the
   100 that touch the interface as built.
8. **No memory group in 2.0.** Group `$02` has no functions: S4 deferred them ("S7's loader needs them first") and no
   stage built them. A program's memory is its `.816` segments (16 at most, 64 KB each, BSS zeroed) and nothing
   more at run time. *Recommendation:* confirm 2.0 ships so; the memory group (allocate and free pages by the
   caller's ID, over the kernel's allocator) is the first 2.1 addition, and the hosted C library's `malloc` needs it.
9. **The shell has no words for errors 24 and 25** (`E_NODEV`, `E_APERTURE`): `err_word` stops at 23 and says
   "error 24". The User's Guide now says so. *Recommendation:* add the two words in the release change (two lines in
   `shell.c`; a message, not an interface, so the shell's version stays 3).
10. **The limits os.inc names** (`FS_HANDLES` 32, `FS_VOLUMES` 8, `VID_SURFACES` 32, `SND_OBJECTS` 32,
    `IN_QUEUE` 64, `SIO_BUFFER` 128, seven programs, `PROC_ARGMAX` 255, `FS_NAME_MAX` 255, `FS_VOLNAME_MAX` 31).
    *Recommendation:* frozen as minimums: a later OODOS may raise one, never lower it, and a program doesn't rely on
    the exact number (as os.inc already says of two). `PROC_ARGMAX`, `FS_NAME_MAX` and `FS_VOLNAME_MAX` are
    exact, since names and lines made under them must stay valid both ways.
    *Raised since:* `SND_OBJECTS` to 256 in 2.13, handles `$0100`-`$01FF` (oodos#150; the sound group's interface 3).
11. **When the tag waits for the test-only work** (`test/fload-read-error`, the test API 0.12.0). *Recommendation:*
    it doesn't: neither changes an interface; they merge when ready, before or after the tag.

## (a) What the freeze covers ##

Everything here only grows from 2.0 ([c](#c-the-growth-rules-for-2x)). The books are the reference for each:
the [OODOS 2.x Programmer's Guide](oodos2-programmers-guide/README.md) and the
[OODOS 2.x User's Guide](oodos2-users-guide/README.md); `oodos2/include/os.inc` and `os.h` are their
names, held together by `tools/os_names.py`.

### The system call ###

[Chapter 1](oodos2-programmers-guide/01-the-system-call.md). `JSL OS_CALL`, `$00F800`, in native mode with
A, X and Y 16 bits. The function in X: its group in the high byte, its operation in the low. A 16-bit argument in A,
or a 24-bit pointer with its low word in A and its bank in Y's low byte. Back with A, X and Y 16 bits: carry clear
and the result in A (A and X for 32 bits), or carry set and the error in A. Y isn't kept, nor X without a 32-bit
result; D, the data bank, the stack and every other flag are. Interrupts as the caller had them, but across a wait,
which turns them on. Any direct page, data bank and bank 0 stack; OODOS's state never on the caller's stack. A
number with no function: carry set, `E_NOFUNC`.

### The groups and their functions ###

80 functions in 10 groups. The version is the group's interface version in `OS_VERSION`'s table at 2.0
(question 5).

| Group | What | Functions | Version |
|---|---|---|---|
| `$00` | the system | `$0000 OS_VERSION`, `$0001 OS_EXIT`, `$0002 OS_TIME_GET`, `$0003 OS_TIME_SET`, `$0004 OS_STATUS`, `$0005 OS_NOTICE`, `$0006 OS_MONITOR`, `$0007 OS_REBOOT` (8) | 4 |
| `$01` | the console | `$0100 CON_OUT`, `$0101 CON_IN`, `$0102 CON_STATUS`, `$0103 CON_WRITE` (4) | 1 |
| `$02` | memory: blocks of whole pages, the caller's ([s12f-memory.md](https://github.com/jeffersonjhunt/oodos/blob/0b1c053f2ab60c67aa9040d9a4ba202337044434/hw/future/s12f-memory.md)) | `$0200 MEM_ALLOC`, `$0201 MEM_FREE`, `$0202 MEM_INFO` (3) | 1 |
| `$03` | files, OOFS and CP/M volumes | `$0300 FS_MOUNT` ... `$0314 FS_ANEXT` (21: mount, unmount, volinfo, sync, open, close, read, write, seek, truncate, info, setinfo, readdir, mkdir, delete, rename, chdir, and the attribute stream's aget, aset, adel, anext) | 2 |
| `$04` | processes | `$0400 PROC_RUN`, `$0401 PROC_ARGS`, `$0402 PROC_SELF`, `$0403 PROC_CWD` (4) | 1 |
| `$05`-`$0F` | reserved | | 0 |
| `$10` | video | `$1000 VID_INFO` ... `$100D VID_FLOAD` (14: info, open, close, alloc, free, map, unmap, palset, palget, layer, display, sprites, draw, fload) | 2 |
| `$11` | sound | `$1100 SND_INFO` ... `$1106 SND_FLOAD` (7: info, open, close, load, free, cmd, fload) | 2 |
| `$12` | input | `$1200 IN_OPEN` ... `$1206 IN_CONFIG` (7: open, close, read, flush, status, enable, config) | 2 |
| `$13` | timing | `$1300 TM_OPEN` ... `$1305 TM_INFO` (6: open, close, ms, ticks, sleep, info) | 1 |
| `$14` | serial, COM2 | `$1400 SIO_OPEN` ... `$1405 SIO_STATUS` (6: open, close, config, read, write, status) | 1 |
| `$15` on | reserved | | (not in the table) |

Each function's number, registers, block, results, errors and meaning are its entry's in
[chapter 3](oodos2-programmers-guide/03-function-reference.md). With each group: its values (os.inc's
`FSM_`, `FSO_`, `FSS_`, `FSK_`, `FSF_`, `FSW_`, `FSV_`, `PW_`, `INK_`, `INO_`, `IEK_`, `IEF_`, `IRF_`, `ISF_`,
`ICW_`, `TM_T1`, `SIO_`, `SRF_`, `SSE_`, `SSF_`, `VFMT_`, `VSF_`, `VLT_`, `VCF_`, `VLW_`, `VLF_`, `VDW_`, `VDF_`,
`VIF_`, (from 2.14) `VFE_`, `VOP_`, `SNF_`, `SOP_`, `STF_`, `SMF_`, `SSRC_`, `SEV_`, `MAF_`, and the memory group's unit and bank,
`MEM_PAGE` and `MEM_BANK`), surfaces' and objects' numbering
(`VID_SURF_FIRST`, `SND_OBJ_FIRST`), and the limits (question 10).

**The console group's interface 6, from 2.12** (an addition: oodos#93, the plan's T2, the owner's "long lines are cut
off", 2026-12-17). The screen's terminal takes its size from its font: the screen (640 x 480 at the start), divided by
the font's cell, never under 80 x 30 in 640 x 480. Added: [`$0109 CON_SIZE`](oodos2-programmers-guide/03-function-reference.md#os-0109), the
terminal's size, cell and font, into a block (os.inc's `CSB_`, os.h's `struct con_size`);
[`$010A CON_FONT`](oodos2-programmers-guide/03-function-reference.md#os-010a), the terminal's font, of any cell from
4 x 4 to 8 x 16; [`$010B CON_CELLS`](oodos2-programmers-guide/03-function-reference.md#os-010b), a rectangle of cells
written to the screen (`CCB_`, `struct con_cells`);
[`$010C CON_SCREEN`](oodos2-programmers-guide/03-function-reference.md#os-010c) (oodos#121), the terminal's screen mode,
an index into the video card's list, its size following the mode and the font (the shell's `MODE`); and `CON_MODE`'s
bit 1, `CNM_SIZE` (reserved until now), a size report, `ESC [ 8 ; rows ; cols t`, in the caller's input when the size
changes; with their C wrappers `con_size`, `con_font`, `con_cells` and `con_screen`. **What stays:** every existing call's numbers, registers, results and errors.
[`FNT_CONSOLE`](oodos2-programmers-guide/03-function-reference.md#os-0504) sets only a font 8 wide, and its answer, and
`FNT_INFO`'s `FNI_CONSOLE`, are always a font 8 wide (the built-in if the terminal's is narrower), so a program that
draws in the console's font in 8 x 16 cells, as DRAWTEXT's font 0 does, still can; a font it sets now sets the rows
too (OO Term 8 x 14: 80 x 34, where to 2.11 it showed 30 rows with a gap under each). A program that takes the display
(`VID_OPEN`) gets the 80 x 30 text layer of 2.11, whatever the console's font.

**The console group's interface 7, from 2.12** (an addition: oodos#94, the plan's T3, EDIT and HELP on the terminal;
the owner's decisions of 2026-12-17). Added: [`$010D CON_POINTER`](oodos2-programmers-guide/03-function-reference.md#os-010d),
the mouse's pointer drawn by the terminal, an arrow or an hourglass, or hidden, at a place in pixels (os.inc's `CPB_`
and `CPS_`, os.h's `struct con_pointer`), with its C wrapper `con_pointer`; and to the
[escape codes](oodos2-programmers-guide/03-function-reference.md#escape-codes) the scrolling region (`ESC [ t ; b r`),
`ESC D` and `ESC M`, rows put in and taken out (`ESC [ n L`, `M`), characters put in, taken out and erased
(`ESC [ n @`, `P`, `X`), the second screen (`ESC [ ? 1049 h`, `l`), and the cursor's shape (`ESC [ n SP q`, a
sprite; 0 the cell's colours swapped, the default), each of which 2.11 read and dropped.
**What stays:** every existing call's numbers, registers, results and errors; the foreground program's end resets
the region, the second screen and the cursor's shape with the colours, and hides the pointer.

**The console group's interface 8, from 2.13** (an addition: oodos#140, the owner's decisions of 2026-12-18). Added:
[`$010E CON_PTRSHAPE`](oodos2-programmers-guide/03-function-reference.md#os-010e), a program's own arrow for the
pointer on a video card that draws the pointer itself (oo-2's `VIDEO_F_POINTER`), or the card's own arrow back
(os.inc's `PSB_`, os.h's `struct con_ptrshape`), with its C wrapper `con_ptrshape`. On such a card, and on one that
draws the text cursor (`VIDEO_F_CURSOR`), the terminal has the card draw them: `ESC [ n SP q`'s 0 and odd numbers then
blink and its even ones are steady (oodos#125). **What stays:** every existing call's numbers, registers, results and
errors; `CON_POINTER`'s shapes and place; the sprites on a card without the bits.

**The console group's interface 9, from 2.13** (oodos#95, the plan's T4, the owner's decisions of 2026-12-19; its
changes to what was frozen are [below](#deprecations)). OODOS has more than one terminal: terminal 0, the main
screen's, with the USB keyboard, and COM1's, each with its own shell, foreground program, keys and output. A
program's terminal is the one it was started on (its parent's), and the console group's calls act on it. Added: the
[escape codes](oodos2-programmers-guide/03-function-reference.md#escape-codes)' answers (the plan's group 3), which the
screen's terminal puts among the foreground program's keys as a terminal sends them back: `ESC [ 5 n` (`ESC [ 0 n`),
`ESC [ 6 n` (the cursor's place, `ESC [ row ; column R`, from 1), `ESC [ c` (`ESC [ ? 62 ; 22 c`; from 2.14, `ESC [ ? 62 ; 4 ; 22 c` where the screen draws sixel images, interface 11 below) and `ESC [ 18 t`
(the size, `ESC [ 8 ; rows ; cols t`). On COM1's terminal, whose cells are its own terminal's:
`CON_CELLS`, `CON_FONT`, `CON_SCREEN`, `CON_POINTER` and `CON_PTRSHAPE` are refused with `E_UNSUPP`, and `CON_SIZE`
gives 80 x 24 with its cell and font 0, as with no video card. **What stays:** every call's numbers, registers,
results and errors on the main screen's terminal; the kernel's own messages (the boot's, a fault's report) go to both.
Extended in 2.13 by the main screen's virtual terminals (oodos#158, the owner's decisions of 2026-12-19), as interface
9 still: the main screen has four terminals, shown one at a time (Ctrl+Alt+F1 to Ctrl+Alt+F4), each with its own
cells, scrollback, shell, foreground program and input queue. A program's terminal is still the one it was started
on, and the console and input calls act on it whether it is shown or not: what it prints goes to its own cells;
`CON_SIZE` gives the shared size (a font or a mode is every main-screen terminal's); `IN_OPEN` and `IN_CONFIG` from a
terminal not shown wait until it is shown, and its events come only while it is; `VID_OPEN` from one shows it, and the
screen goes back to the terminal shown before when the display is given back; switching waits while a program holds
the display. `CON_FORGET` from COM1's terminal does nothing. **What stays:** every call's numbers, registers, results
and errors; terminal 1 is the main screen's terminal of before, the one OODOS starts and Startup runs on.

**The console group's interface 10, from 2.14** (an addition: oodos#159, the design the owner accepted on 2026-12-19,
the oocs wiki's "oodos-com1-fullscreen"). A full-screen program runs on COM1's terminal: [`CON_CELLS`](oodos2-programmers-guide/03-function-reference.md#os-010b)
there sends the cells to the terminal at the other end as escape codes, only those that differ from what it was sent
before, and the far end's screen is put back when the program that wrote them ends; the far end is told the
program's name as an xterm title (`ESC ] 2 ; NAME BEL`), and its parent's when it ends (oodos#189). [`CON_SIZE`](oodos2-programmers-guide/03-function-reference.md#os-0109)'s
block grows at its end by `CSB_FLAGS` (`CSB_SIZE` 12): in, `CSF_ASK`, the remote terminal asked its size first (250 ms
of `TM_MS` at most, its answers taken out of the keys); out, `CSF_REMOTE`, `CSF_UTF8`, `CSF_SIXEL` and
`CSF_ANSWERED`. **What stays:** every call on the main screen; a 10-byte `CON_SIZE` block filled as before; COM1's
size 80 x 24 until a program asks; `CON_FONT`, `CON_SCREEN`, `CON_POINTER` and `CON_PTRSHAPE` refused on COM1 as in
2.13. The one change to a result: `CON_CELLS` on COM1 succeeds where 2.13 gave `E_UNSUPP`, which a program built for
2.13 read as "no screen" and stopped; such a program still stops, at its own check of `CSB_CELLW`.

**Break on COM1, from 2.14** (an addition: oodos#174, the owner's word of 2026-12-19). A break condition received on
COM1's line is Break for COM1's terminal: its foreground program ends as Break ends one (`E_BREAK`, `PW_BREAK`, its
keys typed ahead thrown away), and at its prompt its shell is run again. No call, value or version changes: a
program sees only the end it would see from Break or `PROC_KILL`. **What stays:** Break on the main screen, the
USB keyboard's, and its second Break within a second for the ROM's monitor, which a break on COM1 neither makes nor
counts toward; ^C is a key on both terminals.

**The console group's interface 11, from 2.14** (an addition: oodos#96, the plan the owner approved on 2026-12-19,
the oocs wiki's "oodos-terminals", T5). The main screen's terminals draw [sixel images](oodos2-programmers-guide/03-function-reference.md#sixel-images)
(`ESC P` ... `q` ... `ESC \`) on a video card that draws (`VIDEO_F_DRAW`), on the card's layer 1; COM1's terminal
sends them on to its far end only when that end's `ESC [ c` answer has 4. On such a card `ESC [ c`'s answer gains `;4`
(`ESC [ ? 62 ; 4 ; 22 c`), and `CON_SIZE`'s `CSF_SIXEL` is set on the main screen's terminals too. **What stays:**
every call's numbers, registers, results and errors; `ESC [ c`'s answer without a card that draws; the escape codes
and text of before, on both terminals; a `ESC P` string was never shown before and still isn't, unless it is sixel.
The one change to a result: `ESC [ c`'s answer, which a program that compared it whole to 2.13's no longer matches.

**Group `$15`, the OO-AP, interface 1, from 2.14** (an addition: oodos#13, the plan the owner accepted on
2026-12-19, the oocs wiki's "oodos-ooap-group15"). A new group in a number 2.0 left reserved: [`AP_INFO`](oodos2-programmers-guide/03-function-reference.md#os-1500),
[`AP_OPEN`](oodos2-programmers-guide/03-function-reference.md#os-1501) and [`AP_CLOSE`](oodos2-programmers-guide/03-function-reference.md#os-1502),
the block `APB_` (26 bytes), the modes `APM_ROUND` and `APM_SINGLE`, the flags `APF_CARD`, `APF_HELD` and
`APF_MINE`, and `OS_IFACE_AP`. The card is exclusive, by the device groups' rules; there is no call per operation:
the holder drives the card's scalar registers itself, as ooap's host contract, at the release `oodos2/ooap.pin` names,
has them ([chapter 7](oodos2-programmers-guide/07-devices.md#the-oo-ap)). `OS_GROUPS` becomes `$16`, so
`OS_VERSION`'s table grows at its end by one entry (`OSV_SIZE` 58). **What stays:** every other group, call and
block; a program that sized its `OS_VERSION` block for `$00`-`$14` gets those 56 bytes as before; `$16` on stay
reserved.

**Group `$15`'s interface 2, from 2.18** (an addition: oodos#272, the oocs wiki's OO-AP design pass, section 4).
Added: [`AP_ALLOC`](oodos2-programmers-guide/03-function-reference.md#os-1503) to
[`AP_DIRECT`](oodos2-programmers-guide/03-function-reference.md#os-150d), `$1503`-`$150D`, the card's jobs and its
direct mode for the program holding it; the blocks `APA_`, `APX_`, `APU_`, `APJ_`, `APQ_`, `APL_` and `APP_`, the flags
`APU_EMPTY`, `APJF_NOWAIT`, `APJF_POLL` and `APPF_FREE`, `AP_HANDLES`, `AP_BATCH_MAX` and `AP_JOBLEN`, and error 27,
`E_NOJOB` (a poll with nothing to poll; `E_NOTFOUND` stays "no one holds the card"). `OS_IFACE_AP` becomes 2.
`AP_INFO`'s `APB_HOST` says 0.4, the host contract the OO-AP 0.7 card speaks, and `AP_OPEN` takes a card at 0.4 or later. **One change to what a call does:** `AP_CLOSE`, and the holder's end, now also free the holder's vector
memory, its direct-mode programs and its overlay, and clear the vector registers (the card's reset table); a
program of 2.14's that used none of them sees nothing different. **What stays:** `AP_INFO`, `AP_OPEN` and their
blocks, but `APB_HOST`'s value; every other group.

**The video group's interface 4, from 2.12** (an addition: oodos#92, the plan's V2; the card's side is oo-2 issue 17,
the owner's "software never assumes a resolution", 2026-12-17). The card lists its own screen modes and a program
chooses one. Added: a meaning for [`VID_OPEN`](oodos2-programmers-guide/03-function-reference.md#os-1001)'s A,
reserved and 0 until now: the screen mode, an index into the card's list, whose entry 0 is the card's default
(640 x 480), or `VSM_CURRENT` (`$FFFF`), the mode shown now; anything else is `E_BADARG`.
[`$100E VID_MODE`](oodos2-programmers-guide/03-function-reference.md#os-100e), an entry of the list into a block
(os.inc's `VMB_`, os.h's `struct vid_mode`: the list's size and the mode shown, then the card's 32-byte entry), open
to any program; [`$100F VID_SCREEN`](oodos2-programmers-guide/03-function-reference.md#os-100f), the mode changed
while the caller holds the display; the values `VSM_CURRENT`, `VMF_HPOS` and `VMF_VPOS`; and the C wrappers
`vid_openm`, `vid_mode` and `vid_screen`. `VID_CLOSE` and a program's end put the console's own mode back with its
screen. **What stays:** every existing call's numbers, registers, results and errors; `vid_open()` opens in mode 0,
so a program that passes 0, as every program before 2.12 did, gets 640 x 480 as before.

**The video group's interface 5, from 2.14** (an addition: oodos#192, the owner's decisions of 2026-12-20 and
2026-12-21; the card's side is oo-2 issue 36, the video firmware 1.1's BANK and WIDE256). Added: the flag
[`VID_ALLOC`](oodos2-programmers-guide/03-function-reference.md#os-1003)'s `VSF_BANK` (4), reserved until now (a flag
OODOS didn't know was `E_BADARG`): the surface is mapped at a 64 KB bank's start of the aperture whenever its program
holds it, so one of 64 KB or less lies in one bank; it implies `VSF_MAPPABLE`; with no bank's start free,
[`VID_MAP`](oodos2-programmers-guide/03-function-reference.md#os-1005) is `E_APERTURE` and the surface is never placed
elsewhere; on a card without the feature (the OO-2 video card's firmware 1.0) `VID_ALLOC` with it is `E_UNSUPP` and
makes nothing. The values `VCF_WIDE` (`$08`, bitmap 256's CONFIG bit, the card's WIDE: 320 across doubled to 640,
which `VID_LAYER` passes to the card as it passes the rest of CONFIG) and `VFE_WIDE256` and `VFE_BANK` (`$40` and
`$80`, `VIN_FEATURES`' video byte, the card's own bits, named). **The pitch is promised:** a surface's row is exactly
its width times its format's bits, rounded up to 16 bits, never padded, and its size the pitch times its height; this
was how OODOS and the card worked from 2.0, and is now a guarantee of both. **What stays:** every existing call's
numbers, registers, results and errors; a surface without `VSF_BANK` is placed as before.

**The video group's interface 6, from 2.14** (an addition: oodos#198, the owner's decisions of 2026-12-21 on the
OOGS work packet, its O1). Added: [`$1010 VID_WRITE`](oodos2-programmers-guide/03-function-reference.md#os-1010) and
[`$1011 VID_READ`](oodos2-programmers-guide/03-function-reference.md#os-1011), a rectangle of one of the caller's
surfaces written from, or read into, the caller's own memory by DMA (the card's RECT_WRITE and RECT_READ through
DP_DATA), the caller waiting until every byte has moved; their block (os.inc's `VRB_`, os.h's `struct vid_rect`, 18
bytes: the surface, flags reserved and 0, x, y, the width and height, and the memory's address, the rows one after
another there with no gap); and the C wrappers `vid_write` and `vid_read`. **What stays:** every existing call's
numbers, registers, results and errors; `$1012` on stay unassigned (`E_NOFUNC`).

**The system group's interface 7, from 2.14** (an addition: oodos#186, the owner's decision of 2026-12-21). Added:
[`OS_STATUS`](oodos2-programmers-guide/03-function-reference.md#os-0004)'s block grows by `STB_CPUS` at its end (os.inc's
`STB_CPUS`, os.h's `struct os_status`'s `cpus`), the CPUs OODOS brought up, and `STB_SIZE` is 30; the banner's first
line ends with the same count (`, 1 CPU`), after the title and build that `VER` says; and the shell's `LOGO`
(OOShell 19), with `LOGO OFF` and `LOGO ON` for the Startup file, and its plates drawn at the boot from
`SYSTEM:/System/LOGO.SIX`. **What stays:** every existing call's numbers, registers, results and errors; a block of
28 bytes or less is filled as before; the banner's first line starts with the title and build as before.

**The processes group's interface 4, from 2.14** (an addition: oodos#40, the design the owner accepted on
2026-12-22, with `ENV_MAX` 4,096). Added: [`$040F PROC_PATH`](oodos2-programmers-guide/03-function-reference.md#os-040f),
a process's program file as a full path (a bundle's `COMMAND.816`), and a program's environment, inherited as a copy
by `PROC_RUN` and `PROC_START`, with [`$0410 PROC_ENVGET`](oodos2-programmers-guide/03-function-reference.md#os-0410),
[`$0411 PROC_ENVSET`](oodos2-programmers-guide/03-function-reference.md#os-0411) and
[`$0412 PROC_ENVLIST`](oodos2-programmers-guide/03-function-reference.md#os-0412); their blocks (os.inc's `PPB_` and
`EVB_`, os.h's `struct proc_path` and `struct proc_env`; `PROC_ENVLIST` takes `PROC_CWD`'s `CWB_`); the limits
`ENV_MAX` (4,096), `ENV_NAME_MAX` (31) and `ENV_VALUE_MAX` (511), which may rise; names compared without case; and the
C wrappers `proc_path`, `proc_envget`, `proc_envset` and `proc_envlist`. The environment's format in memory is the
kernel's own, not part of the interface. **What stays:** every existing call's numbers, registers, results and errors;
the command line and a program's start (its registers) are as they were, so a program that doesn't ask notices
nothing; `$0413` on stay unassigned (`E_NOFUNC`).

**The processes group's interface 5, from 2.17** (an addition: oodos#264, the oocs wiki's "OODOS threads and OOGS
jobs", which the owner accepted). Added: threads in one program, [`$0413 TH_START`](oodos2-programmers-guide/03-function-reference.md#os-0413),
[`$0414 TH_EXIT`](oodos2-programmers-guide/03-function-reference.md#os-0414),
[`$0415 TH_JOIN`](oodos2-programmers-guide/03-function-reference.md#os-0415),
[`$0416 TH_SELF`](oodos2-programmers-guide/03-function-reference.md#os-0416),
[`$0417 TH_WAIT`](oodos2-programmers-guide/03-function-reference.md#os-0417) and
[`$0418 TH_WAKE`](oodos2-programmers-guide/03-function-reference.md#os-0418); their blocks and values (os.inc's
`THB_`, `THF_`, `TJF_`, `TWB_`, `TWF_` and `TWH_`, os.h's `struct th_start` and `struct th_wait`); the limit
`TH_MAX` (8 threads a program, the main one counted); and the C wrappers `th_start`, `th_startb`, `th_exit`,
`th_join`, `th_self`, `th_wait` and `th_wake`, with the locks in os.lib's own code, `th_lock`, `th_trylock`,
`th_timedlock`, `th_unlock`, `th_claim` and `th_count_down` (`struct th_lock`, 2 bytes, 0 to start). **What it
means for what was there:** a thread's record takes a place in the process table, so a new program's ID may skip one
and `E_FULL` counts threads (the table's last place stays COM1's shell's); `PROC_LIST`, `OS_STATUS`'s `STB_PROCS`,
`STATUS` and the `PROC_` calls see programs, not threads (`PROC_KILL` and `PROC_FG` of a thread's ID are
`E_NOTFOUND`, and a program's `PLE_TICKS` includes its threads'); `OS_EXIT` from any thread ends the program, as a
fault in any thread, Break or a kill does; and the foreground is the program's. **What stays:** every existing call's
numbers, registers, results and errors; a program that starts no thread notices nothing; `$0419` on stay unassigned
(`E_NOFUNC`).

**The sound group's interface 4, from 2.18** (an addition: oodos#285 and oodos#284, the design the owner accepted on
2026-12-31, for One Off Doom's music). Added: [`SND_FLOAD`](oodos2-programmers-guide/03-function-reference.md#os-1106)'s
`SNL_FLAGS` (its +12-13, reserved and 0 to 2.17) with `SLF_NOWAIT`, a load that returns once it has begun, its end
an `IEK_SOUND` event of OODOS's own, `SEV_LOADED` (`$10`, the protocol's XFERDONE number, which no card event uses),
whose status is OODOS's error; and the C wrappers `snd_fstart` (that load) and `snd_stream_open` (`SOP_STREAM_OPEN`
with its handle given back). **What it means for what was there:** while such a load moves, a call of the holder's
that would meet it (another load, `SND_FREE` of its object, a command naming it, `SOP_PLAY` during a sample's load,
`SND_CLOSE`, `FS_CLOSE` of its file) waits for its end, and the load counts as one of the program's threads
(`TH_MAX`). **What stays:** every existing call's numbers, registers, results and errors; a program that doesn't set
the flag notices nothing; `$1107` on stay unassigned (`E_NOFUNC`).

**The shell's `SET` and `SYSTEM:/System/Environment`, from 2.16** (an addition: oodos#212, step 2 of the design for
oodos#40). Added: the built-in [`SET`](oodos2-users-guide/03-commands.md#sh-set) (OOShell 21), which lists, says, sets
and removes the shell's variables; and the card's `SYSTEM:/System/Environment`, `NAME=VALUE` a line with Startup's line
rules but for a line's length, which may be a variable's (a name, `=` and a value: 543 characters, oodos#224), read by
every shell OODOS starts, before Startup
([the User's Guide, chapter 2](oodos2-users-guide/02-volumes-and-programs.md#environment)). The shell doesn't put a
variable's value into a line. **What stays:** every existing command, its forms and its output; Startup's format and
when it runs. (From 2.16's `PATH`, below: a card with no Environment file boots with `PATH` empty, and its shells say
so.)

**`PATH` alone finds programs, from 2.16** (the owner, 2026-12-22, oodos#214: the design, the oocs wiki's "oodos-path").
Added: the variable `PATH`, the folders the shell looks in for a program typed by name, in order, separated by `;`, each
a path to a folder, a relative one read from the current folder when the shell looks
([the User's Guide, chapter 2](oodos2-users-guide/02-volumes-and-programs.md#path)); the card's
`SYSTEM:/System/Environment` sets `PATH=.;SYSTEM:/System/Commands` (from 2.18 with `;SYSTEM:/Applications` after
it, below); the built-in
[`WHICH`](oodos2-users-guide/03-commands.md#sh-which) (OOShell 22), which says what a name runs and lists `PATH`'s
entries. A change to what 2.0 froze, the shell's search path (S8's choice 4, below), and to 2.8's rule that the commands
that are programs are looked for in `SYSTEM:/System/Commands` first (the owner, 2026-12-12), chosen as an exception to
"only grow" above. **What changed:** no folder is built into the search: the shell looks only in `PATH`'s entries, in
order, and with `PATH` unset or empty only a path runs, the shell saying
`NAME: no such command or program (PATH is empty)`; the commands-first rule is gone, so `PATH`'s order alone decides
(with the card's `PATH`, a `DIR.816` in the current folder runs for `DIR`); Tab's command names and HELP's bundles'
books have no folders of their own either (they were the current folder and `SYSTEM:/System/Commands`): they follow
`PATH`, so with `PATH` empty Tab offers no program's name and HELP finds no bundle's book; a shell OODOS starts with no
Environment file says `shell: SYSTEM:/System/Environment: not found, so PATH is empty` and goes on. **What didn't:**
with the card's `PATH` a name is found where it was before, in the same three tries in each folder (as typed, with
`.816`, with `.APP`), and Tab and HELP read the same folders as before; a name with a `:` or a `/` is a path, as before;
the built-ins run whatever `PATH` holds; the kernel doesn't search (`PROC_RUN` and `PROC_START` load the path they are
given). Why: where programs are found is the user's to say, in one place, not a folder the shell knows; and the card's
`PATH` keeps every card working as it did. 2.16 is the release that brought the Environment file, so no released card
has one without `PATH`.

**The card's folders, from 2.18** (the owner, 2026-12-30, oodos#291). **Added:** the card's default `PATH` gains a
third entry, `PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications`; `SYSTEM:/Applications`, the applications'
folder, on every card `tools/mksyscard.py` makes (its `--app NAME=DIR`); `/System/Library`, oocc's headers, libraries
and link configs, and oocc's `CC65.816`, `CA65.816` and `LD65.816` in `/System/Commands`; `/Documents/Music`, sample
music. **Changed** (the card's contents, by the owner's word): `EDIT.APP` and `BASIC.APP` move from `/System/Commands`
to `/Applications`; OOBASIC's licence, `LICENSE.TXT` beside `OOBASIC.816`, goes into `BASIC.APP` as `OOBASIC.TXT`,
beside the bundle's own `LICENSE.TXT`; the BASIC demos move from `/Demos` to `/Documents/Demos`, and `PICTURE.SIX`
from the root to `/Documents/Pictures`. **What didn't:** `OOBASIC.816` and the commands stay in `/System/Commands`,
`NOTICE.TXT` at the root; `EDIT` and `BASIC` still run by name from any folder, through the new entry; a program
that finds its bundle by its own path (`PROC_PATH`, as EDIT and Basic do from 2.16) finds it where it is. A card made
before 2.18 keeps its own Environment, and its `EDIT.APP` and `BASIC.APP` where they were, and works as it did. A
script or BASIC program that names `/Demos` or `/System/Commands/EDIT.APP` by its path has to say the new one.

**The shell's `PLAY`, from 2.17** (an addition: oodos#269, the owner, 2026-12-27: "yes file and start PLAY"). Added:
[`PLAY`](oodos2-users-guide/03-commands.md#sh-play) (OOShell 24), a program in `SYSTEM:/System/Commands` that plays a
SID tune, a WAV, an MP3 or a MOD on the sound card through group `$11`'s calls, with its switch `-s`. Changed, on the
owner's word (the review of pull request 273, 2026-12-27): on the main screen, the shell's "`NAME: ended by Break`"
starts a new line first when the terminal's cursor isn't at a line's start, for any program. **What stays:** every
other command, its forms and its output; no system call is added.

**The shell's `BENCH`, from 2.16** (an addition: oodos#261, the plan the owner agreed on 2026-12-27, the oocs wiki's
"OODOS BENCH (benchmark command)"). Added: [`BENCH`](oodos2-users-guide/03-commands.md#sh-bench) (OOShell 23), a
program in `SYSTEM:/System/Commands` that runs seven kernels, checks each one's answer and scores each against one CPU
of the OO-2 revision 5 as 100, and with two CPUs in two copies at once, with its switches `-1`, `-AP` and `-K=`, and
its exit code (0, or 1 after a `WRONG` or an error). `-W=` is BENCH's own internal switch, by which its first copy
starts its second: it is not part of the interface and may change with any BENCH. Its kernels, their answers and their reference
times are BENCH's own, versioned with it (BENCH 1.0): a change to them is a new BENCH version, not a change to the
shell. **What stays:** every other command, its forms and its output; no system call is added. (2.18, oodos#264,
step B1 of the oocs wiki's "OODOS threads and OOGS jobs") BENCH's output is unchanged; only its way of running two
cores changed: its two copies are two threads of the one program, not two programs, and `-W=` (never part of the
interface) is gone. Its kernels, answers, reference times and switches are unchanged: BENCH 1.0 still. (2.18,
oodos#287, an addition) A 2-core row whose two halves didn't overlap says `not at once` in place of its score, isn't in
the 2-core BENCH score, and gives exit code 1; every line it had before is as it was.

**The debug group, `$06`, interface 1, from 2.14** (an addition: oodos#169, the design the owner accepted on
2026-12-19). A group 2.0 left reserved (version 0 before 2.14) now has three functions:
[`$0600 DBG_WRITE`](oodos2-programmers-guide/03-function-reference.md#os-0600), a line for a program's developer,
sent at once to where the user chose; [`$0601 DBG_LEVEL`](oodos2-programmers-guide/03-function-reference.md#os-0601),
the level sent; and [`$0602 DBG_CONFIG`](oodos2-programmers-guide/03-function-reference.md#os-0602), where the lines go
and the level (os.inc's `DCB_` block, os.h's `struct dbg_config`); the values `DBG_` (the levels, the destinations,
`DBG_WRITE`'s answers, `DBG_LINE`, `DBG_ASK`, `DBG_PATH_MAX`); the C wrappers `dbg_write`, `dbg_level`, `dbg_printf`
and `dbg_config`; and the shell's `DEBUG` (OOShell 18). The lines' format on COM1 and COM2 is the group's too: the
marker `ESC _ d ; L ; pid ; name ESC \` (inside the string, `... ; name ; text ESC \`, while a full-screen program has
COM1), and the setting marker `ESC _ s ; dest ; L ESC \` on COM1 at the start and at each setting (oodos#182).
**A meaning given to Y's high byte**, which the system call
left 0 (chapter 1): `DBG_WRITE`'s level. Every other function still has it 0. While the channel is `DEBUG COM2`,
[`SIO_OPEN`](oodos2-programmers-guide/03-function-reference.md#os-1400) of COM2 is `E_BUSY`, as when another program
has it. **What stays:** every existing call's numbers, registers, results and errors; an `ESC _` string a program
writes to the console reaches COM1 as before.

### The errors ###

[Chapter 1, "Errors"](oodos2-programmers-guide/01-the-system-call.md#errors). One set of 16-bit codes,
carry set and the code in A; 0 is never an error. 7 and 8 are exit codes, not a call's errors.

| | | | | |
|---|---|---|---|---|
| 1 `E_NOFUNC` | 2 `E_BADARG` | 3 `E_NOMEM` | 4 `E_NOTFOUND` | 5 `E_FULL` |
| 6 `E_BUSY` | 7 `E_BREAK` | 8 `E_FAULT` | 9 `E_IO` | 10 `E_NOMEDIA` |
| 11 `E_WPROT` | 12 `E_CHANGED` | 13 `E_EXISTS` | 14 `E_NOTEMPTY` | 15 `E_NOTDIR` |
| 16 `E_ISDIR` | 17 `E_BADNAME` | 18 `E_NOSPACE` | 19 `E_BADFS` | 20 `E_DAMAGED` |
| 21 `E_NOTIME` | 22 `E_BADPROG` | 23 `E_UNSUPP` | 24 `E_NODEV` | 25 `E_APERTURE` |

### The blocks ###

Every block is little-endian, word-aligned, with a length word first; OODOS reads or fills no more than it says, and
a block may not cross a bank. 34 blocks, their offsets os.inc's (and os.h's structs, byte for byte):

| Block | Calls | Bytes at 2.0 |
|---|---|---|
| `OSV_` | `OS_VERSION` | 56 (14, then 2 a group for `$00`-`$14`) |
| `TMB_` | `OS_TIME_GET`, `OS_TIME_SET` | 12 |
| `STB_` | `OS_STATUS` | 28 |
| `MAB_` | `MEM_ALLOC` | 8 |
| `MIB_` | `MEM_INFO` | 18 |
| `MTB_` | `FS_MOUNT` | 18 (12 without the CP/M fields) |
| `VIB_` | `FS_VOLINFO` | 144 (128 without them) |
| `OPB_` | `FS_OPEN` | 8 |
| `RWB_` | `FS_READ`, `FS_WRITE` | 12 |
| `SKB_` | `FS_SEEK` | 10 |
| `TRB_` | `FS_TRUNCATE` | 8 |
| `FIB_` | `FS_INFO`, `FS_SETINFO`, `FS_READDIR` | 350 (12 at least) |
| `RNB_` | `FS_RENAME` | 12 |
| `ATB_` | `FS_AGET`, `FS_ASET`, `FS_ADEL`, `FS_ANEXT` | 24 |
| `PRB_` | `PROC_RUN` | 12 |
| `CWB_` | `PROC_CWD` | 8 |
| `VIN_` | `VID_INFO` | 24 |
| `VSB_` | `VID_ALLOC` | 16 |
| `VPB_` | `VID_PALSET`, `VID_PALGET` | 10 |
| `VLB_` | `VID_LAYER` | 20 |
| `VDB_` | `VID_DISPLAY` | 10 |
| `VSP_` | `VID_SPRITES` | 10 |
| `VWB_` | `VID_DRAW` | 10 |
| `VFB_` | `VID_FLOAD` | 16 |
| `SNI_` | `SND_INFO` | 32 |
| `SNL_` | `SND_LOAD`, `SND_FLOAD` | 26 |
| `SNC_` | `SND_CMD` | 16 |
| `IRB_` | `IN_READ` | 12 |
| `ISB_` | `IN_STATUS` | 20 |
| `ICB_` | `IN_CONFIG` | 12 |
| `TIB_` | `TM_INFO` | 10 |
| `SCB_` | `SIO_CONFIG` | 12 |
| `SRB_` | `SIO_READ`, `SIO_WRITE` | 14 |
| `SSB_` | `SIO_STATUS` | 10 |

Beside them, records that aren't parameter blocks: the input event (`IE_`, 16 bytes, below); the ten sound reply
records whose sizes os.inc gives (`SNR_TSTATUS` 18, `SNR_TINFO` 104, `SNR_MSTATUS` 24, `SNR_SSTATUS` 21,
`SNR_MODSTATUS` 16, `SNR_MODINFO` 28, `SNR_VIS` 98, `SNR_SIDREGS` 50, `SNR_LEVELS` 10, `SNR_INFO` 16: question 2);
a program's command line (0-ended, 255 characters at most); and the `.816` file's own records (below).

### The event record and its kinds ###

[Chapter 7, "Input"](oodos2-programmers-guide/07-devices.md#input). One queue a program owns, events of 16
bytes (`IE_KIND`, `IE_FLAGS`, `IE_UNIT`, `IE_MODS`, `IE_TIME` in `TM_MS`'s milliseconds, `IE_CODE`, `IE_X`,
`IE_Y`, `IE_Z`, `IE_CHAR`); the kinds `IEK_KEY` 1, `IEK_MOUSE` 2, `IEK_GAME` 3, `IEK_DEVICE` 4, `IEK_PAD` 5 and
`IEK_SOUND` 6, each asked for by its bit (`INK_KEY` `$01` ... `INK_SOUND` `$20`); the flags `IEF_UP`, `IEF_REPEAT`,
`IEF_CHAR`, `IEF_LOST`. `IEK_SOUND`'s record (`IES_EVENT`, `IES_STATUS`, `IES_DATA`'s eight bytes) and the card's
event kinds as OODOS passes them (`SEV_LOST` and `SEV_TUNE_STARTED` ... `SEV_MOD_ENDED`, 18), delivered only to a
program that holds the sound card and owns the input device with `INK_SOUND`
([chapter 9, "Events"](oodos2-programmers-guide/09-sound.md#events)). A program ignores a kind it
doesn't know.

### The device rules ###

D10's common rules ([oodos2.md](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#the-device-groups-common-rules);
[chapter 7](oodos2-programmers-guide/07-devices.md#the-rules-every-device-group-shares)): a program opens
a device and owns it by its process ID until it closes it or ends; an exclusive device has one owner, a second open
(its own included) `E_BUSY`; a call on a device the caller hasn't opened is `E_NOTFOUND` (no one has it) or `E_BUSY`
(another has); a card that isn't fitted, or isn't a revision OODOS drives, is `E_NODEV` at the open; the close, and
the owner's end however it comes, put the device back as before the open; at a program's end, its files are closed,
then its devices put back, then its memory freed; a child owns its own devices. Which devices are exclusive at 2.0:
all of them (the input device, timer 1, COM2, the display, the sound card). The calls that only read shared state
and are open to any program: `IN_STATUS`, `TM_INFO`, `TM_MS`, `TM_TICKS`, `TM_SLEEP`, `VID_INFO`, `SND_INFO`, and
`SND_CMD`'s status and report commands. The events of more than one device come through the input queue (S12e). The
aperture's contract ([chapter 8, "The aperture"](oodos2-programmers-guide/08-video.md#the-aperture)) and
timer 1's (its registers the owner's after `TM_OPEN`, never its `IER` bit) are part of it.

### Programs: the `.816` format and how a program runs ###

[Chapter 6](oodos2-programmers-guide/06-the-816-format.md) and
[chapter 2](oodos2-programmers-guide/02-programs.md). The format at **version 1**: the 32-byte header
(`O816`, its length, the version, flags 0, the CPU 1, 1-16 segments, the entry's and the data bank's segments, the
entry, the stack and direct page sizes, the relocations), the 16-byte segment entries (kinds 1-4, "one bank", the
alignment, the sizes), the 4-byte relocations (kinds 1 high, 2 bank, 3 long), every reserved field and flag 0 and a
loader that refuses one that isn't, and `E_BADPROG` for any refusal. A program's start (native, 16-bit, A its
process ID, X and Y its command line, D its direct page, S its stack with a return that ends it, the data bank its
data segment's, interrupts on) and its end (`OS_EXIT` or `RTL`, Break `E_BREAK`, `BRK` or `COP` `E_FAULT`; `PW_`
for its parent), one program at a time, a child nesting under its parent's `PROC_RUN` and starting in its current
volume and folder, seven deep. Break: it ends the running program; a second within a second leaves for the ROM's
monitor; it throws away the keys typed ahead. ^C is a key like any other.

### OOFS's on-disk format, and CP/M's ###

OOFS is its own repository with its own format version. **The freeze refers to it by that version** (question 1):
OODOS 2.0 reads and writes OOFS **format version 1** exactly as oofs's `spec/format.md`, `order.md` and the
registry's codes define it at the oofs tag `format-1`, including the writer field OODOS puts in the header (`OOD2`,
S6's P7) and the dates it writes (from the real-time clock, FAT's packed form at the call). Changing that format
is oofs's, by its version rule; OODOS taking a new format version is an addition to the file group, with its version
raised. **CP/M volumes:** the image formats in oodos's `diskdefs` (oodos-8m, oodos-32m, oodos-ram) and cpmtools's own apple-do, found
by size or named by `/F:`, one user area a mount, and what the driver keeps and drops (fs.md's table, decided
2026-12-04), as S9 built it ([chapter 5, "CP/M volumes"](oodos2-programmers-guide/05-files.md#cpm-volumes)).

### `OOFS.BIN` ###

**Internal** (question 3): its header (version 3, 80 bytes, at 2.0; its version has moved since, to 6 in 2.17), its entries and its imports are the kernel's and
built with it (and, from 2.11, where it loads: bank `$04` up, `$03` being `TERM.BIN`'s, [below](#the-card-the-boot-and-the-names)). Covered only as a file on the card. Without it the kernel boots to its own console and says "no
OOFS.BIN on the card: no file calls"; with no loader, no program runs, so groups `$03` and `$04` are always present
(at versions 2 and 1) for any program that does (the owner, 2026-12-05: the table's "0 without `OOFS.BIN`" removed).

### The card, the boot and the names ###

[The User's Guide, chapters 1 and 4](oodos2-users-guide/04-making-a-card.md). The SD card is a **FAT
card** any PC formats, holding in its root `BOOT.BIN` (the kernel the ROM loads), `OOFS.BIN` and `SYSTEM.OOF`, an
OOFS volume in a file, mounted at boot as **`SYSTEM:`**; further OOFS (and CP/M) image files beside them are volumes
for Startup or `MOUNT`. On `SYSTEM:`: `/System/SHELL.816`, the shell; `/System/Startup`, its first command line;
`/System/Commands`, the system's commands, the second entry of the card's `PATH` (from 2.16); (from 2.18)
`/Applications`, the applications, its third. The names a user sees: volumes by name (`NAME:`, a single letter
a name too, 1-31 characters), paths `VOLUME:/folder/name`, `folder/name` and `..`; programs as `.816` files or files
of type `X816`; **bundles** as folders flagged `FSF_BUNDLE`, run by their `COMMAND.816`, found with `.APP` after the
name. What the ROM does to reach `BOOT.BIN`, and the boot record it passes, are oo-2's (question 4).

**`TERM.BIN`, from 2.11** (an addition: the owner, 2026-12-16, oodos#90, bank `$03` "yes to A", and "TERM.BIN is part
of the system, like BOOT.BIN and OOFS.BIN; a card without it is a broken card"). The card's root holds a fourth
file, `TERM.BIN`, the screen's terminal: the console's drawing, scrolling and scrollback, which the kernel loads at
boot into bank `$03` as it loads `OOFS.BIN`. Like `OOFS.BIN` it is covered only as a file on the card: its header,
entries and contents are the kernel's internals, and it is made by the kernel's own link, so a `TERM.BIN` goes with
the `BOOT.BIN` built beside it and the kernel refuses another build's. Missing or refused, the kernel says why, as it
does for `OOFS.BIN` ("no TERM.BIN on the card: the console is COM1's alone"), and the console goes on at COM1 alone.
`OOFS.BIN` moved up a bank with it, to `$04` (an internal address; the boot line says `04:0000`). Nothing a program
calls changed, nor what the screen shows.

### The shell ###

[The User's Guide, chapters 1-3](oodos2-users-guide/03-commands.md). Its 19 built-ins and their forms:
`CD [path]`, `COPY from to`, `DATE [yyyy-mm-dd [hh:mm[:ss]]]`, `DELETE path`, `DIR [path]`, `ECHO text`,
`EXIT [code]`, `HELP`, `INFO path`, `MKDIR path`, `MONITOR`, `MOUNT` (alone the list; `NAME: FILE` with `/RO`,
`/U:n`, `/F:format` in any order; `NAME: /D`), `REBOOT`, `RENAME from to`, `SETTYPE path TYPE [CREATOR]`,
`STATUS`, `TIME [hh:mm[:ss]]`, `TYPE path`, `VER`. A command's name in either case; a word with spaces in double
quotes; `;` at a line's start or after a space a comment. The search (from 2.16): `PATH`'s entries in order,
relative ones from the current folder; in each, as typed, with `.816`, with `.APP`; a name with `:` or `/` a path;
with `PATH` empty, only paths. The card's Environment sets `PATH=.;SYSTEM:/System/Commands` (from 2.18,
`PATH=.;SYSTEM:/System/Commands;SYSTEM:/Applications`). A program's
command line: the rest of the line. **Startup's format:** one command a line as typed, `;` comments, blank lines
ignored, CR, LF or both, 255 characters a line, the first 4095 bytes read, run once a boot. The line editor's keys
(Backspace, ^U/^X, ^P/^N and the arrows over 8 lines, ^T, ^C, Return) and Break's. The prompt's form
(`VOLUME:/path> `). The console: COM1 at 19,200 baud, 8-N-1, and the screen.

### The C wrappers ###

[Chapter 4](oodos2-programmers-guide/04-c-wrappers.md): `os.h` as a **source API**, as 1.0 froze
OOLIB's linked library: every wrapper's name, arguments and return (83 of them: one a function, `os_call` the raw call,
and `vid_fill` and `vid_vsync` over `VID_DRAW`), its structs (byte for byte os.inc's blocks) and its names. Not the
binary convention between a C program and the wrappers, which is the compiler's (D1: a change of compiler changes
no program's contract with OODOS), nor how `tools/toolchain/build.sh` builds.

### The version reports ###

`OS_VERSION`: A `$0200` and its record (OODOS's major 2 and minor 0, the build, `OSVF_DEV` clear in a release, the
ROM's version and the boot record's, `OSV_NGROUPS` and each group's version). The shell's `VER`: "OODOS 2.0 build
16; ROM BIOS m.n; the shell 3" and the interfaces line (question 5). The banner's first line ("OODOS 2.0 build 16").
The shell's version (3) and the `.816` format's (1).

**A change approved (the owner, 2026-12-12), in 2.9:** the shell's `VER` takes the layout of
[command-output.md](https://github.com/jeffersonjhunt/oodos/blob/15b9a1c2e0504aba1cdbd8d8bf1be8f64b0e7285/hw/future/command-output.md): the version, the ROM and the shell on lines of their own, the shell named
"OOShell", and the interfaces named, in two columns. Why: VER is for a person to read, and the one-line form doesn't say
what the groups are. No program is known to read VER's text; programs read `OS_VERSION`, which doesn't change. The
banner's first line doesn't change. **Built in 2.9, OOShell 12:** VER says OODOS's version and build, then
`ROM BIOS m.n` and `OOShell 12` on lines of their own, a blank line, `Interfaces:`, and the groups there two to a
line, each `$nn Name v` (the [User's Guide's entry](oodos2-users-guide/03-commands.md#sh-ver)). The same release
adds `STATUS -v`, a switch, which is growth (OOShell's version raised to 12).

### Help files: the `.HLP` format (from 2.8) ###

**Frozen in 2.8** (the owner, 2026-12-12, [help-system.md](https://github.com/jeffersonjhunt/oodos/blob/fe6774dc7ab96bf1c8fcda8c18d063dcccdf6f34/hw/future/help-system.md) question 10), the release that ships HELP,
so that anyone can write a book that HELP, EDIT's and Basic's help boxes all read. The format is as
[`oodos2/dflat/mkhelp.py`](../oodos2/dflat/mkhelp.py) describes it at the `oodos-2.8` tag:

- **The file:** D-Flat's, as its help box reads it: the Huffman tree, the compressed text, the page table, and the
  table's offset in the last 4 bytes.
- **The extension block, at version 1:** after the page table, the book's name, its first page, each page's place
  and title, and the words that find a page, bucketed by first capital; then the block's offset and the mark
  `HELP`, 8 bytes from the end. A file without the block is still a book: its name the file's, its first page the
  first, each page found by its name.
- **The text it is made from:** `<name>` pages, `[<<]` and `[>>]`, `[*]` comments, `[=]` words, `[..text]<name>`
  links and `[**text]<name>` definitions, `{WORD}` and `{text|NAME}` links, `;` comments and `<end>`; and the help
  box's limits, which mkhelp.py checks (a name of 29 characters, 50 links a page, a line of 158 characters with its
  marks and 70 shown).
- **Where books are found:** an app's in its bundle, the system's in `SYSTEM:/System/Help`.

It only grows from here: a new header line or a later block version is an addition, and a reader of version 1 still
reads every file made to it. Links between books (`<BOOK/name>`) are HELP's from 2.9 (milestone 3), not yet part of
the freeze.

## (b) What isn't covered ##

- **The kernel's internals:** `BOOT.BIN`'s and `OOFS.BIN`'s contents and layout, `OOFS.BIN`'s header and imports,
  `kernel.inc`, the system area and bank 0's layout (but `OS_CALL`'s address), the IVBASE table and the handlers,
  the allocator, the sector cache, the process records, the kernel's `K_E_` codes, its stacks and direct pages,
  `fs.h`, the shim, `dpcall.py` and `dpfix.s`. Programs don't touch them: everything goes through `OS_CALL`.
- **The ROM's entries and the boot record,** which are oo-2's: its own freeze of the five entries OODOS uses
  (D7, question 4), with the boot record's layout and the way the ROM loads `BOOT.BIN`.
- **The cards' own protocol and firmware** (the rings, tags, transfers, the classes' commands beyond what OODOS
  allows, the flash): oo-2's device protocol, versioned by its own rule (question 2).
- **Cycle timing,** a call's speed, and the times a card takes.
- **The emulator,** its test API and kits (ooe-6502's), and the tests.
- **Messages' wording:** the banner past its first line, the kernel's console, and the shell's sentences, which a
  program doesn't read. (The shell's error words are listed in the User's Guide; their numbers are the frozen part.)
- **The toolchain:** vbcc (oocc from [D2-switch](https://github.com/jeffersonjhunt/oodos/blob/435b8e614f2558bd55cc0f9f60e6b3da73b7de9a/hw/future/d2-switch.md)), its options, `build.sh`, `mk816.py`'s command line (but the `.816` it writes is covered).

## (c) The growth rules for 2.x ##

Adapted from 1.0's. They are the AGENTS.md text [below](#the-agentsmd-section), in prose:

- **Only grow.** From 2.0 the covered interfaces only grow, and the books are their reference: where the code and
  an entry differ, the entry says what the call does, and making the code do it is a fix, not a change.
- **An addition** (a function, an operation, a flag, an event kind, a value, an `SND_CMD` or `VID_DRAW` operation
  on the allow-list, a shell command or switch, a meaning given to a byte or bit reserved at 2.0) comes with the
  version it belongs to raised (the group's interface version; the shell's, for a command; the `.816` format's, for
  the file) and its entry in the books, and with OODOS's minor at its release.
- **Numbers kept.** Every function keeps its number, registers, arguments, results, block layout and meaning; every
  error code its number and meaning; every value and event kind its number.
- **Blocks grow at their end, by their length word.** OODOS reads or fills no more than the caller's length; a block
  of its 2.0 length keeps its 2.0 meaning; a field added at the end of a block that OODOS reads has a meaning for 0
  that is 2.0's behaviour.
- **Reserved is 0 both ways** until it is given a meaning: a caller writes 0, OODOS refuses (`E_BADARG`) or ignores
  as the entry says, and returns 0.
- **Programs ignore** event kinds, flag bits and fields they don't know, and ask for an event kind by its bit, so an
  old program gets none of a new kind.
- **New numbers:** a new function takes the next operation in its group; a new group a number 2.0 leaves reserved
  (`$05`-`$0F`; a device group `$15` on); a new error code the next after 25, only when none fits.
  Since 2.0, groups `$05` (2.9), `$06` and `$15` (2.14) are taken, and errors 26 (`E_BADFONT`, 2.9) and 27
  (`E_NOJOB`, 2.18) used: the reserved groups are now `$07`-`$0F` and `$16` on, and a new error code is the next
  after 27.
  A number with no function returns carry set and `E_NOFUNC`.
- **Detection:** OODOS never refuses a caller for its version. A program detects an addition by the version that
  brought it, `>=`, never `=` (`OS_VERSION`'s group table, or OODOS's version for what isn't a group's), or by the
  call's `E_NOFUNC`.
- **Limits** os.inc names are minimums, but the names' and the command line's lengths (question 10).
- **Anything that would break** an existing caller or program, card or volume, or remove anything, goes to the owner
  first, named, with why. The changes decided so far are [below](#deprecations).

## Deprecations ##

**Switches start with `-`; `/` is always a path** (the owner, 2026-12-10: "switches everywhere, change EDIT in 2.5.
Mark mount and anything legacy using / instead of - as deprecated, add - in 2.6 for them then in 2.7 remove
support."). OODOS's paths start from a volume's root with `/`, so a `/` switch, as DOS has them, can't be told from a
path.

| Release | What changes |
|---|---|
| 2.5 | EDIT takes `-R`, `-B`, `-I`, `-H` and `-?`, and a word starting with `/` is a file (EDIT was new in 2.5, so nothing that worked before is lost). Every other `/` switch is marked deprecated in the books. Nothing else in the code changes. |
| 2.6 | Each deprecated switch gets its `-` form beside the `/` one, with the shell's version raised for the shell's commands. **Done for MOUNT** (branch `feat/dash-switches`): `-RO`, `-U:n`, `-F:format` and `-D`, in either case, the shell 6; the `/` forms work as before. **Done for OOBASIC:** `-F:n`, `-S:n`, `-C:n` and `-M:n`, made in oobasic's repository and on the card with `OOBASIC_PIN` at oobasic main dd611cb; chapter 5 of the User's Guide shows them. No other `/` switch was found on the card: the shell's other commands take none, and EDIT has only `-` ones. |
| 2.7 | The `/` forms are removed. **Done for MOUNT** (branch `chore/drop-slash-switches`): a word starting with `/` is never a switch, as `/` starts a path; after `FILE` it is refused as an unknown word (`MOUNT: /RO? (-RO, -U:n, -F:format, or -D alone)`, nothing mounted), and in `FILE`'s place it is the file's path (`MOUNT X: /D` with `X:` mounted says `MOUNT: /D: the name is taken` and unmounts nothing; with no `X:`, `MOUNT: /D: not found`), the shell 7; the `-` forms work as in 2.6. **Done for OOBASIC:** made in oobasic's repository (branch `chore/drop-slash-switches`) and on the card with `OOBASIC_PIN` at oobasic main 9bd535f; before the first switch a `/` is part of the program's name (`OOBASIC X.BAS /F:3` says `File not found`, `OOBASIC /F:3` `Bad file name`), after one it is `Error detected in command line`. Chapters 3 and 5 of the User's Guide say so. |

The deprecated `/` switches (2.5), removed in 2.7, each marked in the [User's Guide](oodos2-users-guide/README.md):

- the shell's `MOUNT`: `/RO`, `/U:n`, `/F:format` and `/D`;
- `OOBASIC` on the system card: `/F:n`, `/S:n`, `/C:n` and `/M:n` (oobasic's repository makes the change; OODOS
  takes it at its pin).

**The removal in 2.7 is a breaking change the owner chose,** with this notice period of two releases, as an exception
to "only grow" above: a Startup, a script or a habit that types `MOUNT X: A.IMG /RO` works through 2.6 and fails
from 2.7. Nothing else is removed by it.

**New commands and programs use `-` only,** from 2.5: no new `/` switch is added anywhere.

**The console keeps Shift's four scrollback keys, from 2.10** (the owner, 2026-12-15, oodos#28, option 1: the console
keeps those four keys for looking back, the way a terminal window keeps Shift+Page Up). A change to what 2.8 froze,
[`CON_MODE`](oodos2-programmers-guide/03-function-reference.md#os-0107)'s `CNM_KEYS`, chosen as an exception to "only
grow" above. **What changed:** Shift alone (no Ctrl, Alt or GUI held with it) with Page Up, Page Down, Up or Down on the
USB keyboard is the console's scrollback's while the screen is the console's: no program holds the display (`VID_OPEN`)
and no foreground program took the input device (`IN_OPEN` with `INO_TAKE`). There those four keys reach no program: a
console program with `CNM_KEYS` no longer receives `ESC [ 5 ; 2 ~`, `ESC [ 6 ; 2 ~`, `ESC [ 1 ; 2 A` or `ESC [ 1 ; 2 B`,
and one without it no longer receives the card's character for Shift+Up or Shift+Down. Esc pressed while the user looks
back is taken too, to go back to the end. **What didn't:** every other key and modifier arrives as before (Shift with
any other key; the four with Ctrl, Alt or GUI, Shift held or not), a program that holds the display or took the keys
(EDIT, Basic) gets all of them, and COM1's bytes are never changed. Why: a console that keeps what scrolls off needs
keys to look back with, and these are the ones a terminal uses. At the shell's prompt Shift+Up and Shift+Down are
looking back, which settles Shift for the history keys with a modifier held (oodos#27).

**A printed tab moves the screen's cursor, from 2.11** (the owner, 2026-12-16, oodos#89: "a printed tab moves the
cursor; it shows nothing today"). A change to what 2.0 froze, the console's control characters
([the Programmer's Guide](oodos2-programmers-guide/03-function-reference.md#group-01-the-console)), chosen as an
exception to "only grow" above. **What changed:** a tab (`$09`) written to the console moves the screen's cursor on to
the next column that is a multiple of 8, or to the last column, never to the next line; the cells it passes keep what
they show. To 2.10 a tab showed nothing and left the cursor where it was. **What didn't:** COM1 is sent every byte as
it is, as before, so a terminal there shows tabs as it always did; the Tab key, the shell's completion, and the other
control characters are as they were. Why: a file with tabs, typed with `TYPE`, now lines up on the screen as it does on
a terminal.

**Escape codes act on the screen, from 2.11** (the owner, 2026-12-16, oodos#91: "yes to all three", the plan's
escape codes as listed and its two changes to the freeze). A change to what 2.0 froze, the console's control
characters ([the Programmer's Guide](oodos2-programmers-guide/03-function-reference.md#escape-codes)), chosen as an
exception to "only grow" above. **What changed:** an escape sequence a program writes to the console is acted on by
the screen, in the forms VT220 and xterm use: the cursor's moves, erasing in the screen and the line, the colours, the
cursor's place and colours kept and put back, the cursor shown and hidden, and the reset (group 1 of the plan, the
Programmer's Guide's list); any other sequence is read to its end and shows nothing. To 2.10 the screen showed the
bytes after `ESC` as characters (`ESC [ 2 J` as `[2J`). The colours and an unfinished sequence are reset when the
foreground program ends. **What didn't:** COM1 is sent every byte as it is, as before, so a terminal there acts on the
codes as it always did; plain text shows as it did, in light grey on black; the kernel's own console for its boot lines
and a fault's report is as it was. Why: a program can then draw on the screen as it does on a terminal, with one
stream for both.

**A character in the last column leaves the cursor there, from 2.11** (the owner, 2026-12-16, oodos#91: "a character in
the last column leaves the cursor there, and the next character goes to the next line"). A change to what 2.0 froze,
the console's screen ([the Programmer's Guide](oodos2-programmers-guide/03-function-reference.md#group-01-the-console)),
chosen as an exception to "only grow" above. **What changed:** a character written in the 80th column leaves the
cursor on that column, and the next character goes to the start of the next line first; CR, LF, backspace, the tab and
the cursor's moves act from the 80th column (backspace goes to the 79th). To 2.10 the cursor went to the next line at
once, so a line of exactly 80 characters followed by CR and LF left a blank row after it. **What didn't:** COM1, and a
line shorter or longer than 80 characters, which shows as before. Why: VT220 and xterm do it so, and a program that
writes a full row then CR and LF, as one does on a terminal, gets one row, not two.

**COM1 is a terminal of its own, from 2.13** (the owner, 2026-12-19, oodos#95, the plan's T4). Changes to what 2.0
and later releases froze, the console's and the devices' rules, chosen as exceptions to "only grow" above:

- **COM1 no longer echoes the main screen, nor shares its keys.** COM1 and the USB keyboard no longer share one input
  queue: each terminal has its own, and its own shell, which OODOS starts for it and starts again when it ends.
  `CON_OUT` and `CON_WRITE` (and `CON_EWRITE`, `CON_CLEAR`) go to the program's own terminal, the screen or COM1,
  not to both; a program's `ESC _` strings, which the screen never shows, still reach COM1 from the screen (D-Flat's
  `dfp_say`, in 2.13; from 2.14 it writes to the debug channel, as the function reference's group `$01` has it). The kernel's own messages go to both, as before.
- **`VID_OPEN` and `IN_OPEN` work only from the main screen's terminals:** from COM1's they are refused with
  `E_UNSUPP`, `IN_OPEN`'s sound events too. A program that takes the display has it and the keys until it gives it
  back or ends: if it was in the background it becomes terminal 0's foreground meanwhile, and the foreground before
  it has the keys back then. EDIT, Basic's editor and HELP's full screen, which need the cells (`CON_CELLS`), say why
  and don't start on COM1 in 2.13; from 2.14 a full-screen program runs there (the console group's interface 10,
  above).
- **Text printed while a program has exclusive access is kept in the terminal's cells,** and shows when the display
  is given back. To 2.12 it went to COM1 alone and the screen never showed it.

**What didn't:** a program on the main screen calls the console as before, and sees its text, its keys and its size
as before; a terminal on COM1 shows a shell, as it always did, but its own. Why: a terminal of its own on COM1 lets
two people, or a person and a script, use the machine at once, and the screen's full-screen programs no longer jumble
COM1's text.

**A folder's whole path stays within 511 characters, from 2.16** (the owner, 2026-12-23, oodos#228: the issue filed, its
check recorded here as a change). A change to what 2.0 froze,
[`FS_MKDIR`](oodos2-programmers-guide/03-function-reference.md#os-030d),
[`FS_CHDIR`](oodos2-programmers-guide/03-function-reference.md#os-0310) and
[`FS_RENAME`](oodos2-programmers-guide/03-function-reference.md#os-030f), chosen as an exception to "only grow" above:
each now refuses what it used to accept. **What changed:** `FS_MKDIR` and `FS_CHDIR` return `E_BADNAME` for a folder
whose whole path, `NAME:/a/b` as `PROC_CWD` says it, would be longer than 511 characters, OODOS's limit for a path
(`OPB_PATH`); a relative path from a deep current folder could make one. `FS_RENAME` does the same for a folder whose
own new path would be. To 2.14 such a folder was made, or became the current folder, and then no path could name it and
`PROC_CWD` was `E_BADARG` there. **What didn't:** `E_BADNAME`'s number and meaning (a name or path the rules refuse);
every path of 511 or less; a file's path, made by `FS_OPEN` or `FS_RENAME`, which isn't checked; and the folders inside
a folder renamed or moved, or on a volume mounted under a longer name, which aren't walked for their paths and may pass
511, reached only by relative paths, as before. Why: a folder that no path can name can't be gone back to, listed by its
path, or said by `PROC_CWD`, and the commands had each to guard against it.

## (d) Deferred and dropped ##

**Deferred** means after 2.0, as an addition under (c); **dropped** means not planned, with why. One list, by
where it was recorded. 51 deferred, 12 dropped, as at the freeze; rows updated since say so (2026-12-06: the hosted C library planned, oocc measured, the assembly routines, Caps Lock; 2026-12-08: what 2.3 built). (S12f's fifth deferral, a C library `malloc`, is the hosted C
library's row.)

| | Item | Recorded in |
|---|---|---|
| deferred | **The environment** (variables a program inherits): not built | S4 |
| deferred | **Exec**, a call that replaces the caller: not built (S7 nests) | S7 P2, open points |
| deferred | **Modules** (previews, translators, drivers) as callable: the loader loads them, no call does; not built | D3, S7 open points |
| deferred | **Drivers as loaded modules** with an entry table, and `irq_register` for them: not built (the kernel's are built in) | D5, S3 P1, P3 |
| deferred | **An `OS_CALL` chain** for an extension that sees every call (the RSXs' successor): not built; rules to write with it | D1, D3 |
| deferred | **A debugger hook** for `BRK` (now it ends the program) and a use for `COP`: not built | D5, S4 P8 |
| built after 2.0 | **Background helpers** (D8's (b)) **and a scheduler:** OODOS 2.3 ([sched.md](https://github.com/jeffersonjhunt/oodos/blob/560d3d3d202c2ab5a06bb7abb1a4f65462e27b43/hw/future/sched.md), P1-P6): preemption, the process calls (group `$04`'s interface 2), the shell's `&`, which Startup can use | D6, D8 |
| deferred | **A periodic tick callback:** not built (the scheduler it waited for came in 2.3) | S12a P6 |
| built after 2.0 | **`TM_SLEEP` as a real wait** (same meaning): OODOS 2.3 (P3) | S12a P7 |
| built after 2.0 | **A block device's completion interrupt** letting another process run: OODOS 2.3 (P5) | S5 P1 |
| deferred | **A raw block group** for privileged tools (a native mkfs or fsck): not built | S5 P7 |
| deferred | **The partition map** for raw media: the owner, 2026-12-04 | fs.md, D6 |
| deferred | **Raw CP/M partitions** (`SD0:P2`, `FSM_CARD` offered by `MOUNT`): blocked by the partition map | fs.md, S9, S8 P14 |
| deferred | **A CP/M image inside an OOFS volume** (an OOFS file as a block unit): not built | S9 P3 |
| deferred | **A CP/M file with no extent 0 listed** by its lowest extent: not built, only if one turns up | S9 P17 |
| deferred | **A SATA card** as a second block device: blocked by hardware (oo-2 Open Questions 7) | D5 |
| deferred | **The sector cache's hot part in CPU RAM** (OOFS's upper nodes): not built, only if measured | S5 P3 |
| deferred | **A per-process handle table** past the shared 32: only if needed | S6 P3 |
| deferred | **Running Startup again after a card change:** not built, if wanted | S8 P10 |
| deferred | **Larger commands as programs** in `/System/Commands` (`FIND`, `FORMAT`): not built | S8 P13 |
| deferred | **In-line editing** in the shell: blocked by OOUI's text fields | S8 P16 |
| deferred | **Reading a bundle's manifest** (`INFO`'s `COMMAND` and the rest): not built; 2.0 runs `COMMAND.816` | S7 P9, S8 P15, fs.md |
| deferred | **The Finder and the desktop database:** blocked by OOUI's 2.x form | D6, fs.md |
| deferred | **OOUI's 2.x form:** not designed | D10 |
| deferred | **A native OOLIB** (a linked graphics library over surfaces): not designed | D10 |
| built after 2.0 | **GW-BASIC's native port:** OODOS 2.3, as OOBASIC, from the oobasic repository ([gwbasic2.md](https://github.com/jeffersonjhunt/oodos/blob/8029a99b0b9814687c6a024a46f9597677a0aab5/hw/future/gwbasic2.md)) | D4, D10 |
| deferred | **OO-Amp's port** to the device groups: its own project's | D4, D10 |
| planned | **The hosted C library** (stdio, `malloc` over the memory group, `argv`, time) for 2.x programs: oocc's own library with an OODOS back end, built in oocc after its C4 (the owner, 2026-12-06: [oocc-programs.md](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oocc-programs.md)) | D14, S8b, S12f |
| deferred | **A native compiler** (S8b): parked; expected from oocc's stage C5, not vbcc | D13, D14 |
| done | **oocc measured against vbcc** by S1's trial: oocc's C2 and C3 (2026-12-05). After C3, liboofs's code 3.5% smaller than vbcc `-O0`'s and the whole trial 8% slower; by 2026-12-06 (oocc's figures) the small model is under vbcc on every figure, and the large model, the one OODOS programs use, 33-34% behind, which oocc's speed work is aimed at; D2 stayed "keep vbcc for now and revisit", revisited after oocc programs run under OODOS ([oocc-programs.md](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oocc-programs.md#order)); **D2 changed to oocc** (the owner, 2026-12-07): vbcc's build kept until a release passes on oocc; the switch planned in [d2-switch.md](https://github.com/jeffersonjhunt/oodos/blob/435b8e614f2558bd55cc0f9f60e6b3da73b7de9a/hw/future/d2-switch.md) | D2 |
| built after 2.0, in part | **memcpy, memset and CRC-32C in assembly** for OOFS's speed: OODOS 2.3 has oocc's `memcpy`, `memmove`, `memset` and `memcmp`, in assembly ([d2-switch.md](https://github.com/jeffersonjhunt/oodos/blob/435b8e614f2558bd55cc0f9f60e6b3da73b7de9a/hw/future/d2-switch.md)); CRC-32C's is still deferred | S1 open point 6 |
| deferred | **`DIAG` and `APPLE` from OODOS** (through `BIOS_DIAG`, `BIOS_APPLE`): not built; the ROM's monitor reaches both | D4, D7 |
| deferred | **The printer port** as port 3 of the serial group (`SIO_LPT`): not built | S12a P10, S3 P15 |
| deferred | **Lending COM1** to a program when the console is elsewhere: not built | S12a P8 |
| built after 2.0 | **A send buffer** by the transmit interrupt (same call): OODOS 2.3 (P6b) | S12a P9 |
| deferred | **COM1's RTS** following the console's hold: not built, until a real terminal needs it | s-usbkbd P4 |
| built after 2.0 | **Setting Caps Lock:** OODOS 2.1, build 19 (2026-12-05): the input group's interface 3 (`IN_CONFIG`'s `ICW_CAPS` and `ICB_CAPS`). It is the USB card's firmware 1.1, found by `FWFEAT` bit 0 and set through `LOCKS`; the card stays `$B2` (kit `oo2/0.11`). The first build, 18, used a card revision `$B3` on kit `oo2/0.10`; it was never tagged, and the revision was withdrawn: a firmware feature never spends a card's ID revision ([release-2.1.md](https://github.com/jeffersonjhunt/oodos/blob/f0cb684165fe63b6c9e9ecfac0c997d1452ffba4/hw/future/release-2.1.md), [caps-lock.md](https://github.com/jeffersonjhunt/oodos/blob/6e3eec8605b8b838b2893f4bab1bff1af9c4cd31/hw/future/caps-lock.md)) | S12a P13 |
| deferred | **A time zone or UTC** at `TMB_`'s end: not built | s-rtc P1 |
| deferred | **Surfaces without the display held:** not built | S12b P3 |
| built after 2.0, in part | **Video's `RECT_WRITE`, `RECT_READ` and `MEM_FILL`**, and a surface read back (`MEM_READ`) to a file: OODOS 2.14 has `RECT_WRITE` and `RECT_READ` from and into a program's memory, `VID_WRITE` and `VID_READ` (the video group's interface 6, oodos#198); `MEM_FILL` and a surface read back to a file are still deferred | S12b P9, S12e |
| deferred | **The video card's events** (vertical blank, the line, collisions) in the input queue: not built | S12b P11, S12e |
| deferred | **Text on a program's surface beyond `VOP_TEXT`, and the video card's Apple II mode** for programs: not built | chapter 8 |
| deferred | **Streams fed by OODOS from a file** at the card's `NEED`: not built (a program feeds them) | S12e |
| deferred | **Choosing the sound card's event groups** (an `SND_CMD` operation): not built (OODOS asks for all) | S12e P7 |
| deferred | **A load by path** (the kernel opening the file): not built (`SND_FLOAD` and `VID_FLOAD` take a handle) | S12c P5, S12e |
| deferred | **The sound card's flash** (its firmware, the boot sound) from a program: not built | chapter 9 |
| deferred | **A console volume** for the bell (the close setting it again after the reset): not built | S12c P4 |
| deferred | **A flag to clear a block** (an `MAF_` bit, OODOS zeroing it): not built; a program clears what it needs, and the reserved bits are refused now so one can be given | S12f P6 |
| deferred | **Growing or shrinking a block in place** (a `MEM_RESIZE`): not built; runs never move, and the hosted library's `realloc` is its user | S12f |
| deferred | **Blocks of bank 0's pool for programs** (a second direct page, stacks for helpers): not built (D8's helpers came in 2.3) | S12f P8 |
| deferred | **Giving a block to another process** (ownership changed, or shared): not built; a parent lends its child a block by its address | S12f P12 |
| dropped | **The 1.x box** (stages S10 and S11, `RUN1`): the OO-2 runs no OO-1 software (the owner, 2026-12-04) | D4 |
| dropped | **IOVIEW, SYSRO and ABORT** in EMUCTL: they existed for 1.x programs; oo-2 removed them | D4, oodos2.md's table |
| dropped | **RSXs:** none in 2.0, and none planned in 1.x's form; an `OS_CALL` chain is the room left (above) | D3 |
| dropped | **A native vbcc on the OO-2:** its licence needs the author's consent and its back end lacks 64-bit conversions; oocc instead | D14 |
| dropped | **S4's `OO2P` image, ^R and the debugging kernel** (`K_DEBUG`): replaced by `.816` programs on a card (build 9) | S8 P2 |
| dropped | **S7's `/START.816` on the first volume:** replaced by `SYSTEM:` and the shell | S7 P5, S8 |
| dropped | **`E_NOTOPEN`:** D10's common rules use `E_NOTFOUND` and `E_BUSY` instead | S12b P7 |
| dropped | **A shared sound card** (per-program objects and mix): the card's mix, EQ and tone generator are global | S12c P1 |
| dropped | **`NEED`'s urgent byte** (+10): ms buffered under 1,000 says it | S12e |
| dropped | **A second kernel buffer** for loads: the card takes 4 KB far faster than a read gives it | S12e |
| dropped | **DMA-only memory for programs** (the RAM under the top megabyte): D3 never hands it to a program as a pointer, since the CPU can't address it; a RAM disk would be a different design, by a handle and DMA | S12f, D3 |
| dropped | **A flag for "below `$F00000`"** in `MEM_ALLOC`: every block is, by the machine's map, so it would mean nothing | S12f P9 |

**Asks of other repositories,** not OODOS features: oo-2, the SD card's names `K_SD_` made for itself (S5) and the
Caps Lock bit (above); ooe-6502, `SdCard` counting sectors and FLUSHes (S5); oofs, liboofs's one `-O0` warning (S6)
and a 16-bit-`int` host build (S1); vbcc's author, S1's bug list (the owner's to send, if at all).

## (e) The PROPOSED choices still open ##

Every choice the stage records mark PROPOSED, with the stage's recommendation (in short), and where it stands.
**Freezes** means it is part of what (a) covers: if the owner says nothing else, it freezes as built.
**Internal** means it is in the kernel, the build or the tests, which the freeze doesn't cover: it stays the code's
to change. **Done**, **decided**, **superseded** and **deferred** are as their records say. The decisions D1-D14 and
fs.md's four CP/M proposals were decided by the owner on 2026-12-04 ("as recommended"). **Every open choice below,
S12f's 13 among them, was decided as recommended by the owner on 2026-12-05** (question 7): those marked
**freezes** froze as built.

Counts: 192 choices; 161 that were open, now decided (111 **freeze**, 50 internal, some of those partly overtaken),
16 superseded, 7 done, 3 decided before, 4 deferred into (d), 1 not a choice.

### S2, the boot ([s2-boot.md](https://github.com/jeffersonjhunt/oodos/blob/2ca339765b8b4c90b0650880a84f21a685e61eef/hw/future/s2-boot.md#what-d1-d14-didnt-settle-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | `BOOT.BIN` is the kernel, not a loader | as built until near 64 KB | internal (S8 kept it) |
| 2 | the kernel runs in bank `$01` | as built | internal |
| 3 | the screen keeps the ROM's surfaces | OODOS's own start | done (S12b) |
| 4 | COM1 polled at 19,200 | serial driver later | superseded (s-usbkbd P1); 19,200 freezes as the console's speed |
| 5 | bank 0's layout | as built | internal; superseded in part (S3, S4) |
| 6 | a fault halts | until S4 | superseded (S4 P7, P8) |
| 7 | a record the kernel can't read refused, back to the ROM | as built | internal (boot) |
| 8 | the banner "OODOS 2.0-dev build N", `OS_BUILD` by hand | as built | freezes as question 5 changes it |
| 9 | the kernel in ca65 | keep | internal |
| 10 | sources under `oodos2/` | as built | internal |
| 11 | the test card FAT16, no partition table | as built | internal (tests) |
| 12 | the spurious IRQ through the test's device | a test API call | done (test API 0.11.0) |
| 13 | `OS_CALL` answers carry set until S4 | as built | superseded (S4) |

### S3, interrupts, time and memory ([s3-irq-mem.md](https://github.com/jeffersonjhunt/oodos/blob/881afe3b31eb5caff1716a2d7788f705164f5136/hw/future/s3-irq-mem.md#what-d1-d14-didnt-settle-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | an unclaimed IRQ counted, silenced, said | as built | internal (said by `OS_NOTICE`, which freezes) |
| 2 | a handler's entry | as built | internal |
| 3 | registration by `JSR`, one handler an ID | as built | internal |
| 4 | the tick 10 ms; the mirror's and count's places | as built; not an interface | internal (the tick's period is `TM_INFO`'s) |
| 5 | the kernel's bank 0 words | as built | internal |
| 6 | owners a byte: 0, 1 the kernel, 2-254 processes | as built | internal (a process ID is a word in the calls) |
| 7 | the page allocator's table of 512 runs, first fit | as built | internal |
| 8 | the bank 0 pool, the kernel's stack | as built | internal |
| 9 | the process record's fields, four records | as built | internal; four superseded (S7 P3: eight) |
| 10 | the kernel's `K_E_` codes mapped | as built | internal |
| 11 | DMA-only memory, a third class | with S5 | done (S5) |
| 12 | ^T and the report at the idle loop | until S8 | superseded (S8: `STATUS`, `OS_NOTICE`) |
| 13 | timeouts read the mirror | as built | internal |
| 14 | the allocator's tests on the host | as built | internal (tests) |
| 15 | the LPT's interrupt not silenced | the serial driver owns it | internal; the port deferred (d) |

### S4, the system call and the console ([s4-oscall.md](https://github.com/jeffersonjhunt/oodos/blob/0b1c053f2ab60c67aa9040d9a4ba202337044434/hw/future/s4-oscall.md#what-d1-d14-didnt-settle-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | the program at `$020000`, the `OO2P` header | until S7 | superseded (dropped, build 9) |
| 2 | ^R at the idle loop | until S8 | superseded (dropped, build 9) |
| 3 | a program's registers at its start | keep for `.816` | **freezes** (chapter 2, 6) |
| 4 | one program, ID 2 | until S7 | superseded (S7 P3) |
| 5 | the C runtime takes all of bank 2 | until S7 | superseded (`.816`) |
| 6 | vbcc's pointer calls rewritten by `dpcall.py` | as built | internal (toolchain) |
| 7 | Break: ends a program; pending in the kernel; twice the monitor | as built | **freezes** |
| 8 | `BRK` and `COP` end a program with `E_FAULT` | as built | **freezes** |
| 9 | no USB keyboard yet | its own step | done (s-usbkbd) |
| 10 | the group numbers and the version block | as built | decided (the owner, 2026-12-04) |
| 11 | error codes 1-8, 7 and 8 exit codes only | as built | **freezes** |
| 12 | the kernel's stack 8 KB | as built | internal |
| 13 | ^T and the report at the idle loop | until S8 | superseded (S8) |
| 14 | the kernel's C bridge | with S5/S6 | superseded (S5 P9) |

### S5, block devices and the cache ([s5-block.md](https://github.com/jeffersonjhunt/oodos/blob/5c23aba1b4ab748cadc11320fe0837ba8e24194d/hw/future/s5-block.md#what-d1-d14-didnt-settle-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | transfers polled, 1 s timeouts | as built | internal; the interrupt deferred (d) |
| 2 | the word port checked by IDENTIFY twice | as built | internal |
| 3 | the whole cache in DMA-only memory | as built | internal |
| 4 | no write-back by time: barriers, flushes, a program's end, the shell's prompt | as built | **freezes** (chapter 5's "when data reaches the card") |
| 5 | the barrier per unit, owed on failure | as built | internal (`E_WPROT` changed by s-rtc P9) |
| 6 | a card change drops the cache, `E_CHANGED` once | as built | **freezes** |
| 7 | no program block calls | none until later | **freezes** as an absence; the group deferred (d) |
| 8 | error codes 9-12 | as built | **freezes** |
| 9 | the kernel ca65, OOFS's C a second image | as described | internal |
| 10 | runs of 16 sectors | as built | internal |
| 11 | 128 sectors a request at most | as built | internal |
| 12 | the device table, units by eight | as built | internal |

### S6, OOFS mounted ([s6-oofs.md](https://github.com/jeffersonjhunt/oodos/blob/dd33f9813d166f236aaac80e2c6134e8dec27a6b/hw/future/s6-oofs.md#what-d1-d14-didnt-settle-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | liboofs as `OOFS.BIN`, loaded from the FAT root | as built | decided for the card (D6's `SYSTEM:`); the image internal |
| 2 | volumes are the system's, mounted until `FS_UNMOUNT` | as built | **freezes** |
| 3 | 32 handles and 8 volumes, shared | as built | **freezes** as minimums (question 10) |
| 4 | a program's end syncs every volume | as built | **freezes** |
| 5 | a card change drops the volume; no automatic remount | as built | **freezes** (the shell remounts `SYSTEM:`, S8 P10) |
| 6 | no clock | the RTC | done (s-rtc) |
| 7 | the header's writer `OOD2` | as built | **freezes** (with the format) |
| 8 | a rename across volumes `E_BADARG` | as built | **freezes** |
| 9 | Break waits for the file call | as built | **freezes** |
| 10 | a block, or a buffer, may not cross a bank | as built | **freezes** |
| 11 | `dpfix.s` for libvc's two routines | as built | internal (toolchain) |
| 12 | an image unit read-only under the card's switch | as built | **freezes** |

### S7, the loader and `.816` ([s7-loader.md](https://github.com/jeffersonjhunt/oodos/blob/0b51372bc01807cc7f36d6b724ff12d26a3c1387/hw/future/s7-loader.md#what-d1-d14-didnt-settle-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | relocations by linking and comparing | keep | internal (the tool; the format freezes) |
| 2 | a child nests; the parent waits in `PROC_RUN` | nest | **freezes**; exec deferred (d) |
| 3 | seven programs, an ID by its record | enough for 2.0 | **freezes** as a minimum |
| 4 | the command line: 255, in a page, unparsed | keep | **freezes** |
| 5 | ^R and `/START.816` | until S8 | superseded (S8) |
| 6 | the loader in `OOFS.BIN`'s C | keep | internal |
| 7 | the file's type not checked | keep | **freezes** |
| 8 | a child starts in its parent's folder | keep | **freezes** |
| 9 | a bundle runs `COMMAND.816`; its manifest unread | keep | **freezes**; the manifest deferred (d) |
| 10 | one error, `E_BADPROG` | keep | **freezes** |
| 11 | reserved fields refused; entries checked before memory | keep | **freezes** |
| 12 | only an idle-started program's end said | keep | superseded (S8: the kernel says none) |
| 13 | vbcc's lost bank on `return far_ptrs[i]` | recorded | not a choice (S1's list) |
| 14 | bank alignment the build's | keep | **freezes** (format: alignment 16) |
| 15 | an empty segment left out | keep | internal (the tool) |

### S8, the shell ([s8-shell.md](https://github.com/jeffersonjhunt/oodos/blob/a6404e9b7d788962a1b49dbe3af94ade737aaff6/hw/future/s8-shell.md#choices-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | with no system, the kernel's console (Return, ^T, Break twice) | keep | **freezes** |
| 2 | ^R and OO2P in a debugging kernel | until 2.0 | done (dropped, build 9) |
| 3 | the shell an ordinary program, run again; Startup its first command line | keep | **freezes** |
| 4 | the search path | keep | changed: `PATH` alone (the owner, 2026-12-22, oodos#214) |
| 5 | Break throws away type-ahead | keep | **freezes** |
| 6 | Break at the prompt ends the shell; twice the monitor | keep | **freezes** |
| 7 | the kernel speaks for the shell only on Break and a fault | keep | **freezes** |
| 8 | `OS_STATUS`, `OS_NOTICE`, `OS_MONITOR` in group `$00` | keep | **freezes** |
| 9 | the shell syncs before each prompt | keep | **freezes** |
| 10 | the shell mounts `SYSTEM.OOF` again after a card change | keep | **freezes** |
| 11 | `DATE` and `TIME` in ISO forms | keep | **freezes** |
| 12 | no `REBOOT` | ask oo-2 | done (`REBOOT`, `OS_REBOOT`, build 9) |
| 13 | every command a built-in | keep for 2.0 | **freezes** (the 19) |
| 14 | `MOUNT` as fs.md proposed; no `FSM_CARD` | keep | **freezes** (the syntax decided; the card deferred) |
| 15 | a bundle runs `COMMAND.816` | as S7's | **freezes** (S7 P9) |
| 16 | the line editor | keep for 2.0 | **freezes**; in-line editing deferred (d) |

### S9, CP/M volumes ([s9-cpm.md](https://github.com/jeffersonjhunt/oodos/blob/3b02ccaa0614211ef2b5ff68e5864e5c3bfcaf51/hw/future/s9-cpm.md#choices-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | the driver inside `OOFS.BIN` | keep | internal |
| 2 | the file group dispatches by volume | keep | internal |
| 3 | no CP/M image inside an OOFS volume | after 2.0 | deferred (d) |
| 4 | `FS_MOUNT` and `FS_VOLINFO` grown at their ends; interface 2 | keep | **freezes** |
| 5 | `E_UNSUPP` (23) | keep | **freezes** |
| 6 | `MOUNT` tries OOFS, then CP/M user 0 | keep | **freezes** |
| 7 | a format by exact size; `/F:` at least its size | keep | **freezes** |
| 8 | a CP/M volume named by its label by default | keep | **freezes** |
| 9 | the directory in memory, written at syncs; freed blocks held | keep | **freezes** (what a crash leaves) |
| 10 | first fit; part-written blocks zeroed; no holes | keep | **freezes** |
| 11 | a mount checks every block pointer: `E_DAMAGED` | keep | **freezes** |
| 12 | stamps as the label asks | keep | **freezes** |
| 13 | R/O as `FSF_LOCKED`; a write clears ARC | keep | **freezes** |
| 14 | an XFCB goes with its file | keep | **freezes** |
| 15 | f1'-f4' as the item `CPMF` | keep | **freezes** |
| 16 | names 8 + 3, capitals, any case found | keep | **freezes** |
| 17 | a file's ID its first entry's index + 2 | keep | **freezes** |
| 18 | one user area mounted once | keep | **freezes** |
| 19 | cpmtools in Docker at test time | keep | internal (tests) |
| 20 | the shell's words for `E_BADFS`, `E_UNSUPP`; shell version 3 | keep | **freezes** (the version) |
| 21 | a Break's time is its press's | keep | internal (a fix) |

### S12a, input, timing, serial ([s12a-devices.md](https://github.com/jeffersonjhunt/oodos/blob/4d45093b7e96757ea378687726bd7086a0085df6/hw/future/s12a-devices.md#choices-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | the owner is the process ID; files, devices, memory in that order | keep | **freezes** |
| 2 | every S12a device exclusive | keep | **freezes** |
| 3 | the console keeps the keyboard unless `INO_TAKE` | keep | **freezes** |
| 4 | one queue of 64 events, the newest dropped, `IEF_LOST` | keep | **freezes** (64 a minimum) |
| 5 | timer 1 by its registers after `TM_OPEN` | keep | **freezes** |
| 6 | no periodic callback | not in 2.0 | **freezes** as an absence; deferred (d) |
| 7 | `TM_SLEEP` a loop, Break ends it | keep | **freezes** (its meaning) |
| 8 | COM1 refused, `E_BUSY` | keep for 2.0 | **freezes** |
| 9 | COM2's defaults, 128-byte buffer, send polled | keep | **freezes** |
| 10 | no printer port | after 2.0 | deferred (d) |
| 11 | `E_NODEV` (24) | keep | **freezes** |
| 12 | `OS_GROUPS` `$15`; `VER` lists the groups there | keep | **freezes** |
| 13 | Caps Lock can't be set | raise with oo-2 | deferred (d), blocked by the card; **built after 2.0** (2026-12-05: the card's revision 3, interface 3, [caps-lock.md](https://github.com/jeffersonjhunt/oodos/blob/6e3eec8605b8b838b2893f4bab1bff1af9c4cd31/hw/future/caps-lock.md)) |

### S12b, video ([s12b-video.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/future/s12b-video.md#the-proposed-choices)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | the kernel's handles `$40`-`$44` | as built | internal |
| 2 | a surface's number is the card's handle, 32 | as built | **freezes** (32 a minimum) |
| 3 | every call but `VID_INFO`, `VID_OPEN` needs the display | as built | **freezes** |
| 4 | the open blanks the screen, the palette a copy of the console's | as built | **freezes** |
| 5 | the console COM1's alone while the display is held | as built | **freezes** |
| 6 | `VID_CLOSE` keeps the surfaces, unmapped | as built | **freezes** |
| 7 | `E_APERTURE` (25) | as built | **freezes** |
| 8 | `VOP_TEXT`'s font 0 the console's | as built | **freezes** |
| 9 | no rectangle transfers or `MEM_FILL` | after 2.0 | **freezes** as built; `MEM_WRITE` brought into S12e; the rest deferred (d) |
| 10 | the font carried as `oo2/font/` | as built | internal |
| 11 | replies polled | as built | **freezes** as built; video events deferred (d) |
| 12 | `VER` lists the groups there, in hex | as built | **freezes** |

### S12c, sound ([s12c-sound.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/future/s12c-sound.md#the-proposed-choices)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | the card exclusive | as built | **freezes** |
| 2 | no class events | as built | superseded (S12e) |
| 3 | the bell rings while a program holds the card | as built | **freezes** |
| 4 | the restore is the card's RESET | as built | **freezes** (the mix as at boot after a close) |
| 5 | no load from a file | as built | superseded (S12e's `SND_FLOAD`) |
| 6 | the card's DATA, STATE, KIND as `E_BADARG` | as built | **freezes** |
| 7 | objects the card's handles, 32 | as built | **freezes** (32 a minimum; 256 from 2.13) |
| 8 | `SND_CMD` an allow-list | as built | **freezes** (question 2) |
| 9 | `dp.s` reads the rings' places each command | as built | internal |

### S12e, loads and events ([s12e-loads-events.md](https://github.com/jeffersonjhunt/oodos/blob/059d8b4818349e99e9167eca4d20e20c40bb4d3f/hw/future/s12e-loads-events.md#the-proposed-choices)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | new calls, `SND_FLOAD` and `VID_FLOAD`, not a flag | as built | **freezes** |
| 2 | the file a handle the program has open, from its position | as built | **freezes** |
| 3 | one 4 KB kernel buffer | as built | internal |
| 4 | a failure part way: the object freed, the position where reads stopped | as built | **freezes** |
| 5 | the events by the card's interrupt | as built | **freezes** (their timing: the queue fills while the program computes) |
| 6 | no events unless the input device is open with `INK_SOUND` | as built | **freezes** |
| 7 | every class event group asked for | as built for 2.0 | **freezes**; a selection deferred (d) |
| 8 | eight payload bytes | as built | **freezes** |
| 9 | the time the card's stamp on the kernel's clock | as built | **freezes** |
| 10 | `LOST` delivered with the class events | as built | **freezes** |

### S12f, the memory group ([s12f-memory.md](https://github.com/jeffersonjhunt/oodos/blob/0b1c053f2ab60c67aa9040d9a4ba202337044434/hw/future/s12f-memory.md#what-d1-d14-and-the-brief-didnt-settle-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | the unit the allocator's page, 256 bytes; a block whole pages on a page's start | as built | **freezes** (`MEM_PAGE`) |
| 2 | within one bank unless `MAF_CROSS`; `MAF_BANK` a bank's start; `MAF_INBANK` a named bank | as built | **freezes** |
| 3 | `MEM_ALLOC` a block, the address in A and X; `MEM_FREE` the address; `MEM_INFO` filled to its room | as built | **freezes** |
| 4 | `MEM_FREE` frees only what `MEM_ALLOC` gave | as built | **freezes** |
| 5 | `E_BADARG`, `E_NOTFOUND`, `E_NOMEM`, `E_FULL`; no new code | as built | **freezes** |
| 6 | blocks not cleared | as built | **freezes**; a clearing flag deferred (d) |
| 7 | no limit a program | as built | **freezes** (one program at a time, D8) |
| 8 | nothing of bank 0's pool for programs | as built for 2.0 | **freezes** as an absence; deferred (d) |
| 9 | no "DMA-reachable" flag: every block below `$F00000` | as built | **freezes** (the book's guarantee); the flag dropped (d) |
| 10 | `MEM_INFO`'s figures in pages | as built | **freezes** |
| 11 | the run table's room the kernel's (`K_RUNS`), met as `E_FULL` | as built | internal |
| 12 | a block lent, not given: a child uses its parent's, can't free it | as built | **freezes** |
| 13 | the book's section is chapter 2's "Memory while it runs" | as built | internal (the book's layout) |

### The real-time clock ([s-rtc.md](https://github.com/jeffersonjhunt/oodos/blob/0b51372bc01807cc7f36d6b724ff12d26a3c1387/hw/future/s-rtc.md#the-choices-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | the time's 12-byte block, local, no zone | as built | **freezes**; a zone deferred (d) |
| 2 | an anchor and the mirror | as built | internal |
| 3 | `$0002`, `$0003` in group `$00` | as built | **freezes** |
| 4 | `E_NOTIME` (21) | as built | **freezes** |
| 5 | `OS_TIME_SET` ignores the weekday and milliseconds | as built | **freezes** |
| 6 | years 2000-2199, every fourth a leap year | as built | **freezes** |
| 7 | `OOFS.BIN`'s header version | as built | internal (question 3) |
| 8 | S6's comparison tests with the clock lost | as built | internal (tests) |
| 9 | write-protect drops dirty sectors; read-only until the card is identified again | as built | **freezes** |
| 10 | the banner's words for the clock | as built | internal (messages) |

### The USB keyboard ([s-usbkbd.md](https://github.com/jeffersonjhunt/oodos/blob/c4655f27526ee379b9446e67b4a25fdcdf181cd2/hw/future/s-usbkbd.md#the-choices-proposed)) ###

| P | Choice | Recommendation | Stands |
|---|---|---|---|
| 1 | COM1 on its receive interrupt, one queue with the keyboard | as built | **freezes** (keys from both in the order typed) |
| 2 | one queue of 128 keys, bytes only | as built | internal (the size) |
| 3 | a full queue drops the keyboard's newest key; COM1 waits | as built | **freezes** (`STB_KLOST` counts them) |
| 4 | COM1's RTS doesn't follow the hold | later | deferred (d) |
| 5 | keys left at a program's end stay | until S8 | superseded (S8 P5) |
| 6 | KBCFG, LEDS, REPEAT as the ROM set them | with S12 | superseded (S12a's `IN_CONFIG`) |
| 7 | a Break noted in a handler taken at the dispatcher's exit | as built | internal |

**Also proposed, not stage choices:** fs.md's bundle layout (`INFO`, the executable, `ICONS`, `RES/`) and its plain
text manifest, which oofs F7 built as its `spec/single.md` with the executable named `COMMAND.816`. OODOS 2.0
freezes only `FSF_BUNDLE` and `COMMAND.816`; the rest is oofs's spec and the Finder's, deferred.

## (f) The audit ##

Run on this branch (a script in the session's scratchpad, not kept; `make -C docs check` holds the first two of
these on every change):

- **Every function in os.inc has its chapter 3 entry, and every entry a function:** 77 and 77 (check_docs's guard,
  and the script). Every function is also in chapter 1's group table: **4 weren't** (`$0004`-`$0007`).
- **Every shell built-in has its User's Guide entry, and every entry a built-in:** 19 and 19 (check_docs's guard).
- **Every error code is described in chapter 1:** 25 of 25.
- **Every wrapper in os.h is in chapter 4's table:** **21 weren't.**
- **Each group's version in chapter 1 is os.inc's:** **group `$00`'s wasn't** (2, not 4).

**Gaps found, and fixed on this branch** (book text only; no interface changed):

1. Chapter 1's group table: group `$00` listed `$0000`-`$0003` at version 2; now its eight functions at version 4.
   `$05`-`$0F` said "devices and the rest come with later stages" (devices are `$10` on) and `$15` on "not yet":
   now "reserved".
2. Chapter 3, `OS_VERSION`: the group table's row gave 0 for group `$11` (sound has been 2 since build 14) and
   named "build 12's 21 groups"; now `OS_IFACE_VID` to `OS_IFACE_SIO` for `$10`-`$14`.
3. Chapter 3, `OS_EXIT`: said the kernel prints "OODOS: program 2 ended, exit code n" (S4's, gone since S7 and S8);
   now the parent's `PROC_RUN` returns the code and the shell reports it; its side effects the files closed, the
   devices put back and the memory freed.
4. Chapter 4's wrapper table lacked `os_status`, `os_notice`, `os_monitor`, `os_reboot` and every input, timing and
   serial wrapper (21); added.
5. The User's Guide's error table stops at 23, as the shell's words do: it now says 24 and 25 come as `error 24` and
   `error 25` (question 9 for the words).
6. The User's Guide never said COM1's settings: now 19,200 baud, 8-N-1 (chapter 1).
7. The Programmer's Guide's README didn't mention S12e, and said memory "comes with the stage that builds it": now
   S12e's additions, and that group `$02` has no calls in 2.0; chapters 8 and 9's rows name loads from a file and
   the sound card's events.
8. docs/README.md's phases didn't mention the 2.x books: a line for them, pointing here.
9. Chapters 8 and 9 said the video and sound groups' versions "stay 1" with no card: they stay as they are (2).
10. Chapter 3's tables named `VIB_BSIZE` and `FIB_ALENGTH`; os.inc's names are `VIB_BLKSIZE` and `FIB_ATTRLEN`.
11. The User's Guide said `APPS:` alone is "the current folder that the volume had last (each volume keeps its
    own)"; no folder is kept per volume: it is the root, or the current folder if `APPS:` is current (as chapter 5
    and `fs.c` say).
12. `PROC_CWD`'s errors still named "an S4 program" (gone since build 9).
13. `E_UNSUPP` is also a command the sound card doesn't know (chapter 1).
14. Chapter 4's "What is linked" lacked `dpfix.s`.
15. `VID_OPEN`'s errors lacked `E_APERTURE` (its palette and sprite table are mapped).
16. `MOUNT`'s entry: the `, read-only` in its report with `/RO`, and `NAME: not found` when unmounting a name not
    mounted.
17. `DIR` of a file gives its name and length (not "that file's line", which has a type).
18. Chapter 4 of the User's Guide: `mksyscard.py`'s `--sysoof`.

(Items 9-18 were found by a second, independent read of the books against the code; 1-8 by the script and by
hand. Counting the README's two rows and chapter 3's two names apart, 21 changes.)

**Left for the owner** (not book text), and where each stands on `release/2.0`:

- The shell's words for 24 and 25 (question 9): **done** in the release change.
- Chapter 2 still says "(S8, PROPOSED)" of Break throwing away type-ahead: it goes at the freeze with the rest of
  the development series' marks (step 4 below): **done** in the release change.
- **The `.816` header's reserved +28-31** (**done** by S12f, build 15: the loader and `mk816.py` refuse them): chapter 6 says a loader refuses a reserved field that isn't 0, but
  neither the loader (`ld.c`) nor `mk816.py --dump` checks the header's last four bytes (the segment entries' are
  checked). The book is the reference once frozen, so *recommendation:* a fix in the release change, the loader
  refusing them with `E_BADPROG` (a file `mk816.py` wrote always has 0 there).
- Chapter 6 doesn't say `mk816.py`'s defaults (`--entry` the first code segment's start, `--dbr` the first data
  segment's, an empty `--seg` left out): a sentence, minor, with the release's book pass. **Not done** in the
  release change (the tool's command line isn't covered, (b)); deferred to a later book pass.

## (g) The release steps after the owner's word ##

In order, each a commit on a branch `release/2.0`, gated before the merge. Where each stands is marked: build 15
below became **16** (S12f took 15).

1. **oofs first** (question 1): oofs's own branch freezes format version 1 and tags `format-1`; oodos's
   `test/oo2/CMakeLists.txt` moves `OOFS_PIN` to it, and the tests' and the card's volumes are made afresh.
   **Done:** oofs's `format-1` at its merge `2e75c89`; `OOFS_PIN` that commit's full hash; the golden images `v1-*`,
   and the version 0 empty image kept as a case, `E_BADFS`.
2. **Done, as build 16.** **The kernel and the shell:** `kernel.inc`'s `OS_TITLE` "OODOS 2.0" and `OS_BUILD` 15; `oscall.s` no longer sets
   `OSVF_DEV` in `OS_VERSION`'s flags; the shell's words for 24 and 25 (question 9); the loader refusing a
   non-zero header +28-31 (f). The banner's first line then
   reads **`OODOS 2.0 build 15`**, `OS_VERSION` returns A `$0200` with `OSV_MAJOR` 2, `OSV_MINOR` 0, `OSV_BUILD`
   15 and `OSV_FLAGS` 0, and `VER` says **`OODOS 2.0 build 15; ROM BIOS 0.8; the shell 3`** (with the ROM it
   finds) and its interfaces line as now. The tests that read the banner or the flag (`test_oo2_boot`,
   `kernel_rig.h`, `test_oo2_shell`, `test_oo2_call`, `test_oo2_video`, `progs/ctest.c`) follow, once the
   test-only branches in progress have merged.
3. **Done.** **os.inc and os.h:** their headers' "free to change until 2.0 freezes them" becomes "frozen at 2.0: only grow
   (AGENTS.md)"; `OSVF_DEV`'s comment "a development build (2.0-dev)" stays, its meaning for a later dev series.
4. **Done** (80 entries and 19 commands; check_docs now refuses a 2.x Since in the development series' form).
   **The books:** every "Since OODOS 2.0-dev build N" becomes "OODOS 2.0" (77 entries and 20 commands, the
   additions inside one entry too: "build 10 (interface 2)" goes with it); the READMEs' "OODOS is in 2.0's
   development series" paragraphs become "the reference for what OODOS 2.0 froze"; chapter 1's "What may change"
   becomes the growth rules (c); chapter 2's "(S8, PROPOSED)" goes; the running "build N added" history in chapters
   5, 7, 8 and 9 goes, or becomes "since 2.0"; `OSVF_DEV`'s row says it is clear in a release; docs/README.md's
   phase line says 2.0 froze them.
5. **Done, the date left for the owner's word.** **AGENTS.md:** [the section below](#the-agentsmd-section) added after 1.0's, with the owner's date; the "Which
   book" bullet for 2.x loses "its interface is 2.0's development series' and may change until 2.0"; the
   repository's description at its top says main is OODOS 2.x, 2.0 tagged.
6. **Done.** **hw/future:** oodos2.md's D13 and S12 rows say 2.0 froze (S12d done), with the date; this file says it was
   answered, and how.
7. **The gate:** `tools/check.sh` in full, `OOE_6502_BUILD` an ooe-6502 build with the test API 0.12.0 (the pin) or later,
   under the gate lock; every step, nothing skipped.
8. **Made, not published.** **The card:** `make -C oodos2 card OUT=build/card-2.0` makes `oodos2.img` (`BOOT.BIN`, `OOFS.BIN`,
   `SYSTEM.OOF` with the shell and the default Startup). It is published in S3, where the project's binaries go
   (the owner, 2026-12-05): `https://assets.oneoffendeavors.com/oo-2/oodos/2.0/oodos2-2.0.img.gz`, with
   `oodos2-2.0.sha256` beside it (the image's sha256 `94abe02b…2419`, and the gzip's), outside the catalog's
   `oo-1/catalogs/` prefix. It goes in the disk catalog as `oodos-2.0-card` when the site has an OO-2 to boot it.
9. **Done, 2026-12-05** (annotated "OODOS 2.0 (build 16): the interfaces frozen (the owner, 2026-12-05)."). **The tag:** `oodos-2.0` on the merge commit on main, annotated "OODOS 2.0: the 2.x interfaces frozen (the owner,
   date)", pushed to origin (Gitea). 1.0's two tags (`v1.0`, `oodos-1.0`) suggest a `v2.0` beside it; *proposed:*
   `oodos-2.0` alone, as the brief says, since `v1.0` came from the split.
10. **Waits for the tag.** **oo-2** (question 4): its jump table's five entries, the boot record version 1 and the `BOOT.BIN` load marked
    frozen in its `hw/bios.md`, on its own branch, with the date of OODOS 2.0's tag.

## The AGENTS.md section ##

For the owner to approve word for word. It goes into oodos's AGENTS.md as a bullet of "The rules that matter most",
after "OODOS 1.0's interfaces are stable", at step 5. The 1.x bullets stay as they are: they are the OO-1's. Updated
on `release/2.0` for S12f only (the groups name `$02` memory, 80 functions, and the reserved numbers lose `$02`); it
is in AGENTS.md as it stands here, the date the owner's word.

> **OODOS 2.0's interfaces are stable** (the owner, 2026-12-05; the wording agreed in
> [docs/oodos2-freeze.md](#the-agentsmd-section)). From 2.0 the interfaces below only grow,
> and the 2.x books ([Programmer's Guide](oodos2-programmers-guide/README.md),
> [User's Guide](oodos2-users-guide/README.md)) are their reference: where the code and an entry differ, the
> entry says what the call does, and making the call do it is a fix, not a change. An addition (a function, an
> operation, a flag, a value, an event kind, an operation on `SND_CMD`'s or `VID_DRAW`'s list, a shell command or
> switch, or a meaning given to a byte or bit reserved at 2.0) comes with its version raised (its group's interface
> version, the shell's, or the `.816` format's) and its entry in the books. Every existing function keeps its
> number, registers, arguments, results, block layout and meaning; every error code its number and meaning. A block
> grows only at its end, by its length word: OODOS reads or fills no more than the caller's length, and a block of
> its 2.0 length keeps its 2.0 meaning. A reserved byte or bit is 0 both ways until it is given a meaning. Programs
> ignore event kinds, flag bits and fields they don't know, and get an event kind only by asking for its bit. A
> number with no function returns carry set and `E_NOFUNC`; a new function takes the next operation of its group, a
> new group a number 2.0 left reserved, a new error code the next after 25 and only when none fits. The limits
> os.inc names may rise, never fall. Anything that would break an existing caller, program, card or volume, or
> remove anything, goes to the owner first, named, with why. OODOS never refuses a caller for its version: a program
> detects an addition by the version that brought it (`>=`, never `=`), in `OS_VERSION`'s table of group versions,
> or by the call's `E_NOFUNC`.
>
> **Deprecations:** a switch starts with `-` and `/` is always a path (the owner, 2026-12-10); the `/` switches are
> deprecated in 2.5, got their `-` forms in 2.6 and are removed in 2.7 (done: a word starting with `/` is never a
> switch), and new ones use `-` only. From 2.10 the console keeps Shift alone with Page Up, Page Down, Up and Down for
> looking back, so a console program with `CNM_KEYS` no longer gets them (the owner, 2026-12-15). From 2.11 the
> screen acts on what a program writes as a terminal does (the owner, 2026-12-16): a printed tab moves the cursor,
> escape codes act on the screen, and a character in the last column leaves the cursor there
> ([docs/oodos2-freeze.md, Deprecations](#deprecations)).
>
> **It covers:**
> - `OS_CALL` (`$00F800`, `JSL`, native, A, X and Y 16 bits) and its convention: the function in X, its group high
>   and its operation low; A, and Y's low byte for a pointer's bank; carry and A (and X) back; what is kept;
>   interrupts;
> - the groups `$00` system, `$01` console, `$02` memory, `$03` files, `$04` processes, `$10` video, `$11` sound,
>   `$12` input, `$13` timing and `$14` serial, their 80 functions by number, their values, and the reserved numbers
>   (`$05`-`$0F`, `$15` on);
> - the error codes 1-25;
> - every parameter block's layout (os.inc's, os.h's structs), the 16-byte input event and its kinds `IEK_` 1-6,
>   the sound card's events as `IEK_SOUND` passes them, and `SND_CMD`'s and `VID_DRAW`'s operations with their bytes
>   as OODOS 2.0 allows them, whatever the card's firmware (a later firmware keeps them, or OODOS translates);
> - the device groups' common rules: owning, exclusive opens, `E_NOTFOUND`, `E_BUSY` and `E_NODEV`, a device put
>   back at its close and its owner's end, files then devices then memory;
> - the `.816` format, version 1, and how a program starts, runs and ends (its registers, `PROC_RUN`'s nesting, its
>   exit code and `PW_`, Break, `BRK` and `COP`);
> - OOFS's on-disk format at version 1 (oofs's tag `format-1`) and the CP/M image formats of `diskdefs`, as OODOS
>   2.0 reads and writes them;
> - the card (a FAT card holding `BOOT.BIN`, `OOFS.BIN` and `SYSTEM.OOF`) and the names: `SYSTEM:`,
>   `/System/SHELL.816`, `/System/Startup`, `/System/Commands`, volumes and paths, `.816` and `X816`, bundles and
>   `COMMAND.816`;
> - the shell: its commands, their forms and switches, the search path, Startup's format, the line's keys and
>   Break;
> - `os.h`'s C wrappers as a source API;
> - the version reports: `OS_VERSION`, `VER`, and the banner's first line.
>
> **It doesn't cover:** the kernel's internals (`BOOT.BIN`'s and `OOFS.BIN`'s contents, `OOFS.BIN`'s header and
> imports, kernel.inc, the system area and bank 0 but `OS_CALL`), the wording of messages, cycle timing, the
> emulator, the ROM's entries and the boot record (oo-2's own freeze), or the cards' protocol and firmware
> (oo-2's).
>
> The lists above are 2.0's, as frozen. What later releases added grows them: from 2.9 group `$05` (fonts) is taken
> and error 26 (`E_BADFONT`) is used, and from 2.18 error 27 (`E_NOJOB`), so a new error code is now the next after 27; os.inc and the Programmer's
> Guide's [chapter 1](oodos2-programmers-guide/01-the-system-call.md) have the groups and codes as they are.
