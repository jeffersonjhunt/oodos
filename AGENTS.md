# Writing code for OODOS

Read this before writing a program, a driver or a test for OODOS on the OO-1. It is short on purpose: the books in
[docs/](docs/README.md) are the reference, and hw/ was the design record behind them. The design record and the
plans left the tree when planning moved to Gitea (2026-12-13): the code's comments still cite them by path
(`hw/oodos.md`, `hw/oolib.md`, `hw/ooui.md`, `hw/future/s4-oscall.md` and the rest), and they are on the GitHub
mirror at [the last commit that had them](https://github.com/jeffersonjhunt/oodos/tree/95825e29242bea3655b0fb0892f8e4cfeeef03b0/hw). The OODOS 2.0 freeze is [docs/oodos2-freeze.md](docs/oodos2-freeze.md).

This repository is **OODOS 1.0** (tag `v1.0`, split from the 6502 repository on 2026-12-01): OODOS, OOLIB, OOUI
and the Programmer's and User's Guides. **OODOS 1.x tags serve the OO-1. Main is OODOS 2.x, for the
OO-2: 2.18, the current release (tag `oodos-2.18`; the OO-AP's jobs and direct mode for programs, at OO-AP 0.7, a sound load that returns at once, the system card's Applications and Documents folders, and oocc 1.17.0's compiler, assembler and linker on the card, with `-muldiv` for kit 0.17's multiply and divide), 2.17 (tag `oodos-2.17`; threads in one program, up to eight, on either CPU, with locks and waits between them, C11's threads for C programs by oocc 1.15.0, and PLAY, sound files from the shell), 2.16 (tag `oodos-2.16`; two CPUs in the kernel and running programs, with new and woken programs sent to the less loaded one, BENCH, a benchmark of the whole machine, PATH alone finding programs, SET and the Environment file, paths up to 511 characters, cards of 128 MB, and EDIT and Basic finding their own bundles; 2.15 was not released, and its work is in 2.16), 2.14.1 (tag `oodos-2.14.1`; sixel pictures after a full-screen program), 2.14 (tag `oodos-2.14`; a program's own path and its environment, VIEW and pictures on the terminals as sixel images, a plate for each CPU at the boot, rectangles to and from the screen by DMA, surfaces in one bank, full-screen programs and Break on COM1, the debug channel, the OO-AP for programs, and cards that repeat byte for byte), 2.13 (tag `oodos-2.13`; virtual terminals on the main screen with Ctrl+Alt+F1 to F4, more than one terminal with COM1's own shell, the video card's text cursor and mouse pointer, MODE and FONT in the startup file, a faster EDIT, help on demand and 256 sound objects), 2.12 (tag `oodos-2.12`; screen modes and MODE with 800 x 600, the screen's size following its font, EDIT, HELP and Basic's editor on the terminal at its size, and more escape codes), 2.11 (tag `oodos-2.11`; printed tabs, escape codes and the last column on the screen, the screen's terminal in `TERM.BIN`, and the shell's line edited across the rows), 2.10 (tag `oodos-2.10`; looking back at the console's last 1,000 lines, CARDS, Shift with a cursor key going on with the mark, keys typed as a dialog opens kept, EDIT's soft-wrap mark shown, FONT's name limit and Licence column, and Basic's quiet exit), 2.9 (tag `oodos-2.9`; the font manager, group `$05`, with FONT, FONTS and nineteen fonts on the card, fonts in EDIT and Basic, EDIT's soft wrap, HELP on the whole screen, VER, INFO and STATUS tidied and the shell named OOShell), 2.8 (tag `oodos-2.8`; the shell's line editing and history, most commands as programs with patterns, TREE, MOVE, ZIP and UNZIP, HELP as text, EDIT's Tile, Cascade and Compare, Basic 2.0, the OO Term console font), 2.7 (tag `oodos-2.7`; Basic 1.0 on the card, Undo and Redo in EDIT and Basic, Search's wrap-around, IN_WAIT and an idle CPU, MOUNT's and OOBASIC's `/` switches removed), 2.6.1 (tag `oodos-2.6.1`; EDIT and D-Flat about four times faster a key, held keys that stop when let go), 2.6 (tag `oodos-2.6`; `-` switches for MOUNT and OOBASIC, faster file writes, room for 12 programs, D-Flat's fixes), 2.5.1 (tag `oodos-2.5.1`; Edit 1.0, with the mouse, the cursor and a busy pointer), 2.5 (tag `oodos-2.5`; EDIT and D-Flat), 2.4 (tag `oodos-2.4`; jobs that wait for FG, OOBASIC's native files), 2.3.1 (tag `oodos-2.3.1`; 2.3 with fast loading) and 2.3 (tag `oodos-2.3`; programs side by side, redirection, OOBASIC), and 2.2 and 2.1
(tags `oodos-2.2` and `oodos-2.1`; all add to 2.0's interfaces), and 2.0, which froze them (tag `oodos-2.0`)**; it won't run on the OO-1, and there are no tests of older OODOS.
**BASIC is the oobasic repository's** (GW-BASIC's code and tests went there, 2026-12-08): OODOS takes it at a pin,
`OOBASIC_PIN` in [test/oo2/CMakeLists.txt](test/oo2/CMakeLists.txt), and keeps one quick suite of it, `oo2_basic`.

**The OO-1's register map is [`oo1/`](oo1/MANIFEST):** a frozen copy of oo-1 v1.0's `backplane/bios/backplane.inc`
and `backplane/oohw/` (oo-1 `6fc7fdc`), what OODOS 1.x builds against. It isn't edited here; the hardware, the ROM
BIOS and the Technical Reference are the [oo-1 repository's](https://github.com/jeffersonjhunt/oo-1/tree/v1.0). OODOS 2.x takes the OO-2's
register map from oo-2, as [`oo2/`](oo2/MANIFEST) (a copy refreshed by `tools/oo2_refresh.py`).

## How work is run

- This repository follows the rules across the OOCS repositories in the oocs repository's `AGENTS.md`, and the
  **sdlc skill** (code-monkeys, 1.14.0 or later) with these settings:

  <!-- sdlc:begin -->
  tracker: gitea
  release.model: train
  roles.coordinator: claude-coord
  roles.builder: claude-builder
  skill.min_version: 1.14.0
  setup.roles: coordinated
  setup.hub: oocs
  setup.model: none
  setup.accepted: 2026-12-25
  <!-- sdlc:end -->

  `setup.hub: oocs`: what OOCS is, how its work reaches the owner and what it uses of the machine are in the
  oocs repository's `AGENTS.md`, and are not repeated here.

- **Work is tracked on the OOCS project board in Gitea:** each piece of work is an issue in the repository whose
  code it changes, a long design is a page in the oocs wiki, and the owner's decisions are quoted on the issue.
  `main` is protected: the owner merges pull requests.
- **This repository keeps what belongs with the code:** the code and its tests, the README and CHANGELOG, the
  guides and references, the specs and frozen interfaces, and this file.
- New issues use the templates in `.gitea/ISSUE_TEMPLATE/`.

## Which book

- **A program under OODOS** (a `.COM` or `.PRL` on the card): the
  [OODOS Programmer's Guide](docs/oodos-programmers-guide/README.md). Each BDOS function is an entry,
  `07-function-reference.md#bdos-N`; [docs/index/functions.json](docs/index/functions.json) lists them all with
  their anchors.
- **The BIOS, a driver, OOLIB, or code on the bare machine or in ROM:** the
  [OO-1 Technical Reference](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/docs/oo1-technical-reference/README.md), in oo-1; every
  register that an equate in [`backplane.inc`](oo1/backplane.inc) names is in its
  [docs/index/registers.json](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/docs/index/registers.json).
- **What a user types at `A>`:** the [OODOS User's Guide](docs/oodos-users-guide/README.md).
- **A native program for OODOS 2.x on the OO-2:** the
  [OODOS 2.x Programmer's Guide](docs/oodos2-programmers-guide/README.md), the reference for what OODOS 2.0 froze
  (below); what a user types at its prompt, the [OODOS 2.x User's Guide](docs/oodos2-users-guide/README.md).
- **Why something is the way it is:** [hw/oodos.md](https://github.com/jeffersonjhunt/oodos/blob/36bb1093899a2d28f4acb20d1d5f072784475411/hw/oodos.md), [hw/oolib.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/oolib.md),
  [hw/ooui.md](https://github.com/jeffersonjhunt/oodos/blob/150b955dab62f3a60d903e0b618132c74bcc095c/hw/ooui.md); for the hardware, oo-1's [hw/design.md](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/hw/design.md).

The books are written ([docs/README.md](docs/README.md#phases)). For the interfaces OODOS 1.0 froze (below), the
book is the reference: where the code and an entry differ, the entry says what the call does, and making the code do
it is a fix; an entry that is plainly a slip goes to the owner, not quietly to the code. For what the freeze doesn't
cover (OODOS.SYS's internals, system.inc, the ROM's entries, the Technical Reference's registers, the emulator,
cycle timing), go to hw/ and the code (oo-1's for the hardware), and trust the code; where an entry isn't written, [docs/tools/unwritten.txt](docs/tools/unwritten.txt) says so.

## The rules that matter most

- **Call the BDOS as [`oodos.inc`](oodos/include/oodos.inc) says:** `JSR BDOS` (`$0203`), the function in Y, a byte
  in A, a word in A (low) and X (high); the result in A, or A and X. Y isn't kept; the flags come back as they were
  before the call, with D clear, so test A, not the flags. Use oodos.inc's names (`C_WRITESTR`), not bare numbers.
- **A program is a `.COM` (or `.PRL`) file on the card, not ROM.** It starts with `OODOS_HEADER`, runs at `$0300`,
  and ends with `JMP WBOOT`. Its zero page is `$00-$EF`; `$F0-$FF` is the RSXs'.
- **Don't take over what OODOS owns:** interrupts and the vectors, the DMA channels, the north bridge's windows,
  its common hole (HOLE), its timebase (TBCTL, MS0-MS3, TBSUB, MSS, and revision 4's MIRCTL, TBDIVL-TBDIVH and the shadow's SHCTL-SHEXIT) and its random number registers (RNGST, RNGCNT,
  RNGDATA, `$19-$1B`: a program asks function 78), the sound card (revision 3, the only one OODOS drives: drive it
  through function 82 only), the VIA's IER and IFR, and its ACR but for
  timer 1's mode bits (7-6), and the serial card's UARTs (the TL16C552A's IER, MCR and FCR, and its receive, RBR,
  LSR and IIR, on both ports; the card's INTSTAT): a program reads AUX: by functions 3 and 7, and asks function 85
  for the rest (the owner, 2026-11-21). **Timer 1 is the program's, polled** (the owner, 2026-11-21): its counter,
  its latches, ACR's bits 7-6 (the rest of ACR kept as read) and its IFR flag, never its IER bit. **`$F800-$FFFF` is common memory whatever W3 holds** (OODOS 0.16's common hole, the owner,
  2026-11-22): a program never writes there, and a far-called block needs no copy of it. The one exception to the windows is OOLIB's: its linked library maps W1 itself (a video block
  or one the program allocated), under the W1 contract (OOLIB interface 4,
  [the Programmer's Guide, chapter 5](docs/oodos-programmers-guide/05-memory-and-banking.md#the-w1-contract)); a
  program draws through OOLIB, not by writing `NB_WIN1` or `NB_WIN1H` itself, and keeps its code and data out of
  `$4000-$7FFF` meanwhile. The console's video memory, units 0-12, is OODOS's. Go through OOLIB
  ([hw/oolib.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/oolib.md), phase G3) for the screen, sound, timing and input; for what it doesn't cover yet,
  ask before a program touches that hardware.
- **The system tool's exception** (the owner's, 2026-11-13:
  [oo-1's hw/diag.md, answer 1](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/hw/diag.md#the-owners-answers);
  narrowed to SYSINFO by the owner, 2026-11-14:
  [plan 2, P2-1](https://github.com/jeffersonjhunt/oo-1/blob/v1.0/hw/diag.md#plan2-questions), since the
  diagnostics are all in the ROM and `DIAG` at `A>` is OODOS's own, function 75). One program, and no other, may
  touch the hardware below directly under OODOS: `SYSINFO.COM`, built from `oodos/utils/sysinfo.s` with
  `oo1/oohw/` (the frozen copy of oo-1's `backplane/oohw/`). No other program, RSX or library may claim it, by name
  or by copying its code; anything else still asks first, as
  above. The list, cut to what SYSINFO reads and writes:
  - **Reads:** each card's ID byte (twice, CC5); `NB_STATUS`; `NB_RTCCTL`; `NB_MAP` (its AP8, to say what bank 8
    is); `VIDEO_MEMSIZE`; `USB_DEVICES`; the SD card's ID and `SD_STATUS`;
    the console card's SWR and PANEL; `NB_SEC` polled for the clock (how that meets the bridge's own I²C reads on
    real hardware is unknown, as `hwclock.s` says).
  - **The VIA's timer 2** (EE5): `T2CL` and `T2CH` written and read, for `HW_CLOCK`'s count. That changes only
    IFR's timer 2 flag (a read of `T2CL` clears it), which OODOS doesn't use; never ACR, IER or timer 1.
  - **Writes:** RTCREG, to read the DS3231's temperature through RTCDATA (an I²C read; BUSY waited for); and the SD
    card's `IDENTIFY` (UNIT 0, CTRL cleared for it and put back, CMD, then 512 bytes of DATA, its ERROR read on a
    failure).
  - **Why IDENTIFY can't collide with OODOS's driver:** OODOS drives the SD card only inside BDOS and BIOS calls,
    each command waited for until BUSY clears (`oodos/sys/bios.s`), and never from an interrupt: its SD interrupt
    stays off (`SD_IEN` 0, `irq.s`'s DEAFEN) and the dispatcher doesn't serve the card. A program runs only between
    those calls, so when SYSINFO writes CMD no command of OODOS's is under way. IDENTIFY changes nothing on the card
    (LBA and COUNT stay), SYSINFO reads DATA by the CPU with CTRL's DMA bit clear and puts CTRL back as it found it,
    and OODOS's next command writes UNIT, LBA, COUNT and CTRL afresh.
- **Keep to the 65C816 rules:** the build checks them (`oodos/tools/rules.py`) and fails a program that breaks them
  ([hw/oodos.md](https://github.com/jeffersonjhunt/oodos/blob/36bb1093899a2d28f4acb20d1d5f072784475411/hw/oodos.md#rules-for-programs-the-65c816)).
- **OODOS 1.0's interfaces are stable** (the owner, 2026-12-01; the wording agreed in
  [hw/oodos.md, "Frozen at 1.0"](https://github.com/jeffersonjhunt/oodos/blob/36bb1093899a2d28f4acb20d1d5f072784475411/hw/oodos.md#frozen-at-10-the-wording-for-agentsmd-phase-5)). From 1.0 the
  interfaces below only grow, and the books are their reference: where the code and an entry differ, the entry says
  what the call does, and making the call do it is a fix, not a change. An addition (a function, an operation, a
  flag, an endpoint or event kind, or a meaning given to a byte reserved at 1.0) comes with its version raised and
  its entry in the books. Every existing call keeps its number, registers, arguments, results, record layouts and
  meaning. A block OODOS reads or fills is never read or written past its 1.0 length; a longer one is a new
  operation. A reserved byte or bit is 0 both ways until it is given a meaning. Programs ignore event kinds and flag
  bits they don't know. A number with no function still returns A = X = `$FF`. Function 82's later groups take the
  numbers after its last. Anything that would break an existing caller, or remove anything, goes to the owner first,
  named, with why. OODOS never refuses a caller for its version: a program detects an addition by the version that
  brought it (`>=`, never `=`), or by the operation's `$FF`. The versions an addition raises are `FT_INFO`'s A
  (OOLIB's interface), function 72's +2-3 (function 50's BIOS interface), `UI_IFACE` (OOUI's calls) and `UI_BANKIF`
  (the loaded `OOUI.BNK`'s, its +4).

  **It covers:**
  - the BDOS functions 0-60, 72-85, 98-112 and 152, with the calling convention, the entries and the unassigned and
    reserved numbers;
  - OOLIB's 80, 81, 82, 83 and 85, and OODOS's 78 (the random source), with FT_INFO's fields, the OA_, FC_ and FK_
    bits, the event-area layouts 1 and 2 (2 final), the EQ_ events, the EK_ and SK_ kinds, the hook rules, the W1
    contract, the endpoints and the lent buffer;
  - function 82's records (`SN_IDENTIFY`, `SN_TSTATUS`, `SN_TINFO`, `SN_MSTATUS`, `SN_VIS`, `SN_SIDREGS`,
    `SN_LEVELS`) and the `SK_` codes, which are OODOS's interface whatever the card's firmware: a later firmware
    keeps them, or OODOS translates;
  - FARCALL's calling sequence via 72's +8-9, and `$F800-$FFFF` as OODOS's;
  - function 50's BIOS numbers 0-29, their registers and their returns: DEVTBL's table (8-byte entries ended by a 0
    name byte: a program walks to the 0 and never assumes four, and a later OODOS may add a device at the end, with
    the next vector bit down), DRVTBL's 16 words and SELDSK's DPHs (the table at `$F800` itself is OODOS's);
  - OOUI: `UI_IFACE`'s calls, ooui.inc's records, events and errors, the `OOUI.BNK` format, and OOUI's OOLIB imports;
  - OOLIB's linked library as a source API;
  - the program formats: the 16-byte header, `.PRL`, the RSX prefix and table, overlays, the base page, the zero
    page split and the 65C816 rules;
  - the error codes and modes, the SCB offsets, the control characters (BEL ringing the sound card's bell), VT52
    (ANSI on serial), the device names and vector bits, and the version reports (12, 72, 77, `FT_INFO`,
    `SN_IDENTIFY`, `OOUI.BNK`'s +4).

  **It doesn't cover:** OODOS.SYS's segments, system.inc, cycle timing, the ROM BIOS's entries, or the emulator.
- **OODOS 2.0's interfaces are stable** (the owner, 2026-12-05; the wording agreed in
  [docs/oodos2-freeze.md](docs/oodos2-freeze.md#the-agentsmd-section)). From 2.0 the interfaces below only grow,
  and the 2.x books ([Programmer's Guide](docs/oodos2-programmers-guide/README.md),
  [User's Guide](docs/oodos2-users-guide/README.md)) are their reference: where the code and an entry differ, the
  entry says what the call does, and making the call do it is a fix, not a change. An addition (a function, an
  operation, a flag, a value, an event kind, an operation on `SND_CMD`'s or `VID_DRAW`'s list, a shell command or
  switch, or a meaning given to a byte or bit reserved at 2.0) comes with its version raised (its group's interface
  version, the shell's, or the `.816` format's) and its entry in the books. Every existing function keeps its
  number, registers, arguments, results, block layout and meaning; every error code its number and meaning. A block
  grows only at its end, by its length word: OODOS reads or fills no more than the caller's length, and a block of
  its 2.0 length keeps its 2.0 meaning. A reserved byte or bit is 0 both ways until it is given a meaning. Programs
  ignore event kinds, flag bits and fields they don't know, and get an event kind only by asking for its bit. A
  number with no function returns carry set and `E_NOFUNC`; a new function takes the next operation of its group, a
  new group a number 2.0 left reserved, a new error code the next after 25 and only when none fits. The limits
  os.inc names may rise, never fall. Anything that would break an existing caller, program, card or volume, or
  remove anything, goes to the owner first, named, with why. OODOS never refuses a caller for its version: a program
  detects an addition by the version that brought it (`>=`, never `=`), in `OS_VERSION`'s table of group versions,
  or by the call's `E_NOFUNC`.

  **Deprecations:** a switch starts with `-` and `/` is always a path (the owner, 2026-12-10); the `/` switches are
  deprecated in 2.5, got their `-` forms in 2.6 and are removed in 2.7 (done: a word starting with `/` is never a
  switch), and new ones use `-` only. From 2.10 the console keeps Shift alone with Page Up, Page Down, Up and Down for
  looking back, so a console program with `CNM_KEYS` no longer gets them (the owner, 2026-12-15). From 2.11 the
  screen acts on what a program writes as a terminal does (the owner, 2026-12-16): a printed tab moves the cursor,
  escape codes act on the screen, and a character in the last column leaves the cursor there
  ([docs/oodos2-freeze.md, Deprecations](docs/oodos2-freeze.md#deprecations)).

  **It covers:**
  - `OS_CALL` (`$00F800`, `JSL`, native, A, X and Y 16 bits) and its convention: the function in X, its group high
    and its operation low; A, and Y's low byte for a pointer's bank; carry and A (and X) back; what is kept;
    interrupts;
  - the groups `$00` system, `$01` console, `$02` memory, `$03` files, `$04` processes, `$10` video, `$11` sound,
    `$12` input, `$13` timing and `$14` serial, their 80 functions by number, their values, and the reserved numbers
    (`$05`-`$0F`, `$15` on);
  - the error codes 1-25;
  - every parameter block's layout (os.inc's, os.h's structs), the 16-byte input event and its kinds `IEK_` 1-6,
    the sound card's events as `IEK_SOUND` passes them, and `SND_CMD`'s and `VID_DRAW`'s operations with their bytes
    as OODOS 2.0 allows them, whatever the card's firmware (a later firmware keeps them, or OODOS translates);
  - the device groups' common rules: owning, exclusive opens, `E_NOTFOUND`, `E_BUSY` and `E_NODEV`, a device put
    back at its close and its owner's end, files then devices then memory;
  - the `.816` format, version 1, and how a program starts, runs and ends (its registers, `PROC_RUN`'s nesting, its
    exit code and `PW_`, Break, `BRK` and `COP`);
  - OOFS's on-disk format at version 1 (oofs's tag `format-1`) and the CP/M image formats of `diskdefs`, as OODOS
    2.0 reads and writes them;
  - the card (a FAT card holding `BOOT.BIN`, `OOFS.BIN` and `SYSTEM.OOF`) and the names: `SYSTEM:`,
    `/System/SHELL.816`, `/System/Startup`, `/System/Commands`, volumes and paths, `.816` and `X816`, bundles and
    `COMMAND.816`;
  - the shell: its commands, their forms and switches, the search path, Startup's format, the line's keys and
    Break;
  - `os.h`'s C wrappers as a source API;
  - the version reports: `OS_VERSION`, `VER`, and the banner's first line.

  **It doesn't cover:** the kernel's internals (`BOOT.BIN`'s and `OOFS.BIN`'s contents, `OOFS.BIN`'s header and
  imports, kernel.inc, the system area and bank 0 but `OS_CALL`), the wording of messages, cycle timing, the
  emulator, the ROM's entries and the boot record (oo-2's own freeze), or the cards' protocol and firmware
  (oo-2's).

  The lists above are 2.0's, as frozen. What later releases added grows them: from 2.9 group `$05` (fonts) is taken
  and error 26 (`E_BADFONT`) is used, and from 2.18 error 27 (`E_NOJOB`), so a new error code is now the next after 27; os.inc and the Programmer's
  Guide's [chapter 1](docs/oodos2-programmers-guide/01-the-system-call.md) have the groups and codes as they are.
- **The sound card is revision 3 (`$A3`)**: the card OODOS 1.0 drives, and the ROM, OODOS, OOLIB and the emulator
  drive no other. A program reaches the card through function 82 alone, and writes none of its registers. (The rule
  "no support or tests for a revision that has been replaced", the owner's of 2026-11-24, ended at 1.0, the owner,
  2026-11-30: a later revision is supported as an addition behind function 82, which doesn't change.)
- **No Digital Research text or code,** in programs, tests or books. Write from the meaning, in our own words.
  The CP/M 3 Programmer's Guide and User's Guide are on the owner's machine, outside the repo and read-only, in
  `~/workspace/references/cpm3/` (PDF and text): read them for what CP/M 3 does, and never copy or closely
  paraphrase their text into the repo or the site.

## Building and testing a program

- **Includes:** [`oodos/include/oodos.inc`](oodos/include/oodos.inc) (the header, the base page, the function
  numbers), [`oodos/include/cmd.inc`](oodos/include/cmd.inc) (console helpers for commands). Hardware:
  [`oo1/backplane.inc`](oo1/backplane.inc), the OO-1's register map (frozen at oo-1 v1.0).
- **Link configs:** [`oodos/cfg/com.cfg`](oodos/cfg/com.cfg) for a `.COM`, [`oodos/cfg/prl.cfg`](oodos/cfg/prl.cfg)
  for a `.PRL`.
- **Build** with oodos's Makefile, which runs the rules gate and fails on any ld65 warning:
  `make -C oodos SRC=$PWD/myprog PROGRAMS=name BUILD=$PWD/build $PWD/build/name.com`. Name the target: without it,
  make builds `all`, which is every utility and a `.PRL` too. Don't give a program a utility's name (one of
  `oodos/utils/*.s`): the Makefile builds the utility instead. [docs/examples/](docs/examples/) does the same for
  the books' examples ([its Makefile](docs/examples/Makefile)).
- **Test** on the emulator with the rig in [`test/oodos_rig.h`](test/oodos_rig.h): `CcpRig` boots OODOS.SYS,
  `put_m()` puts a `.COM` on `M:`, and `cmd("m:name")` types it at the prompt and returns what it printed.
  [`test/test_docs_examples.cpp`](test/test_docs_examples.cpp) is the smallest suite that does this. The emulator
  is the ooe-6502 repository's: these build against its test API, as the OO-2's tests do
  ([`test/CMakeLists.txt`](test/CMakeLists.txt), the OO-1 1.0 kit's machine), and `tools/check.sh` runs them (its
  step 13, `oo1-tests`; `make -C oodos check`'s `run6502` case still isn't run here).
  The rig boots [`test/sd/oodos.sparse`](test/sd/), OODOS's own test card, with `oodos/diskdefs`, and waits on
  conditions, never a time: each key until it is echoed, the card until its STATUS says so.
- **Check** as "Testing: in proportion to the change" says, below.
- **A program in a book** goes in [docs/examples/](docs/examples/) with its expected output, and the book shows it
  with a listing marker; `make -C docs check` holds the two together ([docs/README.md](docs/README.md#examples)).

The above is OODOS 1.x's. **A native program for OODOS 2.x on the OO-2:**

- **Includes:** [`oodos2/include/os.inc`](oodos2/include/os.inc) for ca65, [`oodos2/include/os.h`](oodos2/include/os.h)
  for C; the C wrappers are `os.lib`, built from [`oodos2/lib/`](oodos2/lib/).
- **Build** with oocc at `OOCC_PIN`, by [`tools/toolchain/oocc.sh`](tools/toolchain/oocc.sh), which builds oocc
  once per machine and calls its tools by full path: `oocc.sh prog816 OUT NAME a.c ...` for a C program,
  `oocc.sh asm816 OUT.816 CFG a.s` for one in ca65 (the 2.x Programmer's Guide,
  [chapter 4](docs/oodos2-programmers-guide/04-c-wrappers.md)). `make -C oodos2 card` builds a bootable card.
- **Test** on the emulator in [`test/oo2/`](test/oo2/), against ooe-6502's test API, as README.md's
  [The OO-2's tests](README.md#the-oo-2s-tests) says: `ctest -R` runs a suite by name and `OODOS_CASE` one case.

## Where the 2.x kernel's code and data go

Bank 1, `BOOT.BIN`'s, is the kernel's tightest room ([`oodos2/kernel/kernel.cfg`](oodos2/kernel/kernel.cfg) lays the
banks out). The owner's rule (2026-12-19, oodos issue 171):

- **New kernel code and data go in TERM.BIN's bank (bank 3) or bank 2,** unless they must be in bank 1: the interrupt
  path (the handlers and what they call), the call gate (`os_entry` and the tables it reaches by `JSR (a,X)`, which
  the CPU reads in the program bank), and what runs with the data bank on 1 in a hot loop. Fixed data (messages,
  tables) goes in `.segment "FARRO"`, bank 2, read by long addresses: `f:` on each use, and a string handed on by its
  address said by `k_putf`, not `k_puts`. Buffers go in `FARBSS`, bank 2. TERM.BIN is loaded only when there is a
  screen, so only what the screen needs can live there. Bank 1's `.rodata` is for what must be in bank 1.
- **A change that grows bank 1 says by how much in its pull request:** the end of `BSS` in `BOOT.map` before and
  after (bank 1's free bytes are `$020000` less that end, less one). FARRO's image is carried in `BOOT.BIN` under
  `BSS`, so it costs bank 1 nothing while it is no larger than `BSS`.

## Testing: in proportion to the change

The owner's rule: the testing effort is what limits how fast work moves, so size it to what the change can break.

- **While building:** only the suites the change touches, run by name (`ctest -R`; `OODOS_CASE` picks one case).
- **A branch, once, at its end, the gate:** what `tools/check.sh changed` chooses. Not per commit, and not again
  after a merge of main unless what landed chooses the same suites, or a conflict was settled by hand in code.
- **The gate of record is a run on the fleet's Actions runner** (oodos issue 275): `tools/check.sh` with those
  names, on a fresh clone of the pushed commit, in this repository's own builder image
  ([tools/builder/](tools/builder/README.md): its Dockerfile is where a tool the gate needs goes), on a build host.
  **The job does not work out what changed; whoever starts the run names what it tests** (the owner, 2026-12-28).
  At a desk, with everything committed and pushed, then with the sdlc skill's `forge.py`:

      tools/check.sh changed --list     # its `chosen:` line is the names; it runs nothing
      forge.py gate start oodos --ref BRANCH --sha "$(git rev-parse HEAD)" --args "NAME..."    # prints the run
      forge.py gate wait oodos RUN --limit 1500     # 0 passed, 1 ended and did not pass, 4 still going: wait again

  `--args` is what follows `sh tools/check.sh` in the job: the names of the `chosen:` line (a step, a suite
  without its `oo2_`, `core`, `all` for every suite; `none` when it chose none: the quick steps alone); with no
  `--args`, everything runs. A name that is no step or suite fails the run. The mark `gate` on the commit, with
  the arguments in it, and the run's page are the record. The job holds the build host's gate lock shared, beside
  one other job (gate scaffold 4); it can wait many minutes before it starts, for a free runner or while a step has
  the host quiet.
  - **Not run in a job,** and the run's output says so: working out what changed (a job's clone is one commit),
    and **oobasic's `make test-oo2` on this commit**, which a change to D-Flat, its port or the shell also owes
    (the oocs repository's `AGENTS.md`). That one is oobasic's own suites from oobasic's `main`, not a step of this
    check: push an oobasic branch whose `OODOS_PIN` names this commit and gate that branch on the runner (the
    oocs repository's `AGENTS.md`).
  - **Every step of the check runs there,** the suite `cpm` too: a job has no Docker, so cpmtools is the image's
    own (`OODOS_CPMTOOLS=here`, [tools/toolchain/build.sh](tools/toolchain/build.sh)), where a desk runs it in a
    container.
  - **There is no fallback:** when the runner is out of reach, the owner is told, and the branch waits. A desk
    run of `tools/check.sh changed` (it needs Docker, for cpmtools) is a quick check, not the gate.
  - **What else stays off the runner:** the full check for a release (`tools/check.sh`, no names: it can run
    there, and has not been measured there), and anything timed by the host's clock, which asks for a quiet host
    (`--cmd '<the measuring command>' --quiet-host`, or `/gate/gate-quiet` around the timed step:
    [tools/builder/README.md](tools/builder/README.md#a-quiet-host-for-a-timed-step)). BENCH and every suite here
    time by the emulated machine's own clock, not the host's, and need no quiet host.
- **The other repositories come at pins, fetched from the forge** ([tools/toolchain/sibling.sh](tools/toolchain/sibling.sh):
  nothing is read from a checkout beside this one unless the environment names it): oocc, oofs and oobasic at
  `OOCC_PIN`, `OOFS_PIN` and `OOBASIC_PIN` in [test/oo2/CMakeLists.txt](test/oo2/CMakeLists.txt), ooap at
  [oodos2/ooap.pin](oodos2/ooap.pin), and **the emulator, ooe-6502, at the commit
  [tools/toolchain/ooe-6502.pin](tools/toolchain/ooe-6502.pin) names** (it was ooe-6502's `main`). **To move the
  emulator's pin:** put the new commit of ooe-6502's `main` (its whole id) on that file's first line, in a pull
  request of its own or with the change that needs it; the map chooses every suite and `oo1-tests` for it. To try
  an ooe-6502 commit before it merges there, give the check that build: `OOE_6502_BUILD=<its build tree>`.
- **What the gate takes today:** `tools/check.sh changed` took 9 minutes at the median of its 12 recent passing runs
  in the gate logs on 2026-12-25 (under 1 to 34, lock waits included), and oobasic's `make test-oo2` beside it 9 more.
  Reported, not pinned. Those were on the fleet's gate tool, with oocc and the emulator already built on the host; a
  job on the runner builds both each time. The release check has not been measured.
- **A release:** `tools/check.sh`, everything.
- **Main after a merge:** nothing, if the branch's check ran on that main.
- **Content** (a doc line, a demo, a plan): the docs check (`make -C docs check`), or nothing. No check.sh.
- **New tests** guard behaviour someone could plausibly break in real use. Nothing pins incidental figures (free
  bytes, counts, cycles, a demo's pixels).
- **No mutants, and no breaking the code on purpose to watch a test fail** ("must-fails"), but where a test guards
  something that matters and it isn't plain from reading it that it can fail.
- **One check on the host at a time;** its suites already run side by side.
- A new file or suite needs a rule in [`tools/test-map.txt`](tools/test-map.txt).
