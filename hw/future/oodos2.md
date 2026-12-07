# OODOS 2.x: the first decisions #

The design record for OODOS 2.x, the OO-2's operating system: the decisions it needs before any code, each set out
with its options and a recommendation for the owner to decide point by point, then a staged build plan. The owner
asked for it on 2026-12-04 ("start the OODOS 2.x planning"). This is roadmap phase E1, "the 2.x interface policy",
widened to the other choices that have to be made with it.

Nothing here is built yet. **All fourteen decisions are decided** (the owner, 2026-12-04): D4 and D14 as their
entries say, and D1-D3 and D5-D13 **as recommended**, so each recommendation below is the decision. D2's choice of
vbcc stood subject to S1's measured trial, as it says; **D2 is now oocc** (the owner, 2026-12-07; the switch planned
in [d2-switch.md](d2-switch.md)). The file system has its own record, [fs.md](fs.md), which
this one leans on and doesn't repeat; [OOFS](https://github.com/jeffersonjhunt/oofs) is its library.

The sources read for it: this repository's [hw/oodos.md](../oodos.md) (OODOS 1.x), [fs.md](fs.md),
[hw/oolib.md](../oolib.md), [hw/ooui.md](../ooui.md), [hw/roadmap-memory.md](../roadmap-memory.md) and
[AGENTS.md](../../AGENTS.md); oo-2's `hw/kickoff.md`, `hw/design.md` and `hw/bios.md` (main `524a24c`); oofs's
README, `spec/format.md`, `spec/single.md` and `include/oofs.h` (main `117e134`); ooe-6502's kits `oo2/0.1`-`0.5` and
its test API, version 0.9.0 (main `51b1f40`). The compiler survey's sources are listed with it
([D2](#d2-the-c-compiler-and-the-c-abi)).

## What is already fixed ##

The decisions OODOS 2.x starts from. Each is the owner's; this record only collects them.

| What | Decided | Where |
|---|---|---|
| OODOS 2.x runs on the 65C816 only, the OO-2's CPU; OODOS 1.x stays the OO-1's, frozen at 1.0 | the owner, 2026-11-29 | [fs.md, "The CPUs"](fs.md#the-cpus) |
| The CPU is a W65C816S in native mode at 10.23 MHz, with 16 MB of RAM, the top megabyte set aside for ROM, I/O and the video aperture, so 15 MB for the CPU | the owner, 2026-12-02 (kickoff 1-3, 14) | oo-2 `hw/kickoff.md` |
| OODOS 2.x's own interface policy is oodos's phase E1. The same decision had 2.x run 1.x's `.COM` programs in emulation mode in a 64 KB bank: **reversed,** the OO-2 doesn't run OO-1 software, and 1.x programs are ported, not run | the owner, 2026-12-02 (kickoff 12); reversed by the owner, 2026-12-04 | oo-2 `hw/kickoff.md`; [D4](#d4-the-1x-box) |
| Bank 0's top 2 KB (`$00F800-$00FFFF`) is the system's (the same decision put one 1.x program at a time in bank 0, which the reversal above makes moot) | the owner, 2026-12-02 (spec batch 1) | oo-2 `hw/design.md`, "Bank 0" |
| EMUCTL's IOVIEW, SYSRO and ABORT, which existed for 1.x programs, go with them: oo-2 is removing them from its spec, ROM and emulator | the owner, 2026-12-02 (batch 2); removal 2026-12-04 | oo-2 `hw/design.md` |
| One device protocol for the smart cards (video, sound, later Ethernet and the OO-AP); OODOS owns the cards and their handles | the owner, 2026-12-02 (kickoff 13a, batch 3) | oo-2 `hw/design.md`, "The device protocol" |
| Interrupts are vectored: the bridge gives IVBASE + 4 × ID in native mode; emulation-mode code reads IRQWHO | the owner, 2026-12-02 (kickoff 6, batch 2) | oo-2 `hw/design.md`, "Interrupts" |
| The ROM's jump table is PROVISIONAL until OODOS 2.x's interface policy freezes it | the owner, 2026-12-03 (BIOS R0-R1, decision 3) | oo-2 `hw/bios.md`, "The jump table" |
| A native file system with directories and metadata, for a GUI; the GUI needs a 65C816; applications are bundles with a declarative manifest | the owner, 2026-11-21 | [fs.md](fs.md#why) |
| No FCB interface in 2.x: a path and handle file API, the only one 2.x programs have; function numbers set by E1 | the owner, 2026-11-29 | [fs.md, "The OODOS file API"](fs.md#the-oodos-file-api) |
| Named volumes, no drive letters; a CP/M volume mounted one user area at a time | the owner, 2026-11-29 | [fs.md, "CP/M volumes"](fs.md#cpm-volumes) |
| The native file system is OOFS, in its own repository; one implementation in C99; the CP/M driver and the sector cache are OODOS 2.x's | the owner, 2026-12-03 | [fs.md, "Where it lives"](fs.md#where-it-lives) |
| CP/M volumes: MOUNT's syntax (`/U:n`, `/F:format`, `/D`), the formats from oodos's `diskdefs` found by the image's size unless `/F:` names one, one driver instance an image shared by its mounts, the keep/drop table; image files only for 2.0, raw partitions after it | the owner, 2026-12-04 (fs.md's four CP/M proposals, as written) | [fs.md, "CP/M volumes"](fs.md#cpm-volumes); built in S9, [s9-cpm.md](s9-cpm.md) |
| Background helpers are reserved in the manifest, "depending on what OODOS's scheduler becomes" | the owner, 2026-11-21 (the manifest) | [fs.md, "The manifest"](fs.md#the-manifest) |
| OODOS 2.x gets preemptive multitasking with one kernel lock, designed so as not to hinder a second CPU (D8 corrected) | the owner, 2026-12-06 | [D8](#d8-scheduling); [sched.md](sched.md) |
| A SATA SSD is future work if the SD card's durability proves an issue; it would be a register card with DMA | the owner, 2026-12-03 | oo-2 `hw/design.md`, Open Questions 7 |
| What OODOS 2.x needs of OOFS's F7: the archive walk and the UTF-8 names moved into the library, bounded and without recursion; the registry's codes as a file on the card | the owner, 2026-12-04 (point 63) | oofs `spec/format.md` |

What 2.x inherits as a **practice** rather than a decision: "interfaces only grow" (AGENTS.md's frozen-at-1.0 rule,
and the device protocol's own versioning, `>=` never `=`), our own words with no Digital Research text, ca65 for the
ROM (bios.md's decision 2), and the house's way of answering ("as recommended").

## The decisions ##

### D1. The interface: how a native program calls OODOS ###

**Already decided:** that 2.x has its own numbers and convention (the kickoff's 12; fs.md, 2026-11-29), and since
2026-12-04 that it is the only interface OODOS 2.x has (no 1.x box: [D4](#d4-the-1x-box)). Nothing about the form.

**The question:** how a 65C816 program enters OODOS, in what mode and register widths, how results and errors come
back, how functions are numbered, and how the interface is versioned and frozen.

**How to enter.** The options:

| | How | For | Against |
|---|---|---|---|
| a | `JSL` to a fixed long address in bank 0's system area, which holds a `JML` into OODOS | the cheapest call (8 cycles in, 6 out, plus the JML's 4); position-free for the caller; an extension can chain by rewriting the `JML`, as 1.x's RSXs chained on `$0203`; the same shape as the ROM's jump table | one address frozen for good; a chain is only as safe as every link in it |
| b | `COP` with a signature byte | no address to freeze; the CPU pushes the bank, so the caller can be anywhere; the signature can carry a group | slower: the interrupt entry, a long read of the signature through the stacked address, `RTI`; COP's vector is bank 0's anyway, so chaining needs the same `JML` trick as (a); debuggers must tell COP from an IRQ |
| c | `JSL` to a table of entries, one a group (as the ROM's jump table) | each group's entry can move to its own code | many addresses to freeze; a group added later needs a new slot |
| d | a vector read from a fixed place (`JSL [OSVEC]` style, through a pointer the program loads) | relocatable OODOS | every call pays an indirect, and every program carries the load |

The Apple IIgs did the same as (a) (a single long entry in its system bank, with the function in X), which is
evidence it works on this CPU, nothing more.

**Registers.** Native mode always: with no 1.x box ([D4](#d4-the-1x-box)), OODOS has no emulation-mode callers. The
options: 8-bit A, X and Y as the ROM's entries take them; or 16-bit A and index, which is what C
code runs in and what a 24-bit pointer needs.

**Errors.** Carry set with a code in A (the 65C816 tests it in one branch, and C wrappers turn it into a return
value); or 1.x's A = X = `$FF` with the code in X (no flags kept, as 1.x keeps none); or a code always returned, 0 for
success.

**Numbering.** A flat number, as 1.x's; or a group and an operation (a group in the high byte, the operation in the
low), which is what 1.x's later rule already said ("a new group is one function with operations").

**Recommendation.**

- **Enter by `JSL OS_CALL`,** a fixed address in bank 0's system area (`$00F800` is the obvious one, the area's first
  bytes), holding `JML` to OODOS. An extension that has to see every call (the RSXs' successor, if any) chains there
  under rules written with it; 2.0 has none.
- **Native mode, 16-bit A and index (`REP #$30`) on entry and on exit;** any D and data bank: OODOS sets its own and
  puts the caller's back. Interrupts stay as the caller had them, except across a wait, which enables them.
- **The function in X: group in the high byte, operation in the low.** Arguments: a 16-bit value in A, or a 24-bit
  pointer to a parameter block with its low 16 bits in A and its bank in Y's low byte. A call with more than that
  takes a parameter block; blocks are little-endian, word-aligned, with a length word first so that a block can grow
  at its end (the device protocol's rule, which 1.x lacked and paid for with "a longer one is a new operation").
- **Results:** carry clear and a 16-bit result in A (and X for a 32-bit one), or carry set and the error in A. Y
  isn't kept; D, the data bank and the other flags are. A number with no function: carry set, `E_NOFUNC`.
- **Error codes:** one 16-bit set for every group, OOFS's return codes mapped into it once in the file group's
  driver layer (fs.md: "OODOS into its own").
- **The group numbers (decided, the owner, 2026-12-04, S4's P10):** `$00` system, `$01` console, `$02` memory,
  `$03` files, `$04` processes; the device groups from `$10` (D10). A number not in this list is reserved until a
  stage assigns it here.
- **Versions:** group `$00`, operation `$00` returns OODOS's version and a table of each group's interface version.
  A program tests a group's version with `>=`, never `=`, as 1.x and the device protocol do.
- **The freeze:** the interface is free while OODOS is 2.0's development series (versions `0.x` of 2.x, or
  "2.0-dev"); at 2.0 it is frozen with 1.0's wording, "interfaces only grow", carried with the parameter blocks'
  length word as the way a block grows. This is roadmap E1's "what's free to change before 2.0".
- **C programs never see the convention:** a small library of C wrappers (`os.h`) is what C calls, so the
  compiler's own calling convention ([D2](#d2-the-c-compiler-and-the-c-abi)) never becomes OODOS's interface, and a
  change of compiler changes no program's binary contract.

**What it blocks:** the first system call (stage S4), the C wrappers, the books' first chapter for 2.x.

### D2. The C compiler and the C ABI ###

**Already decided:** that OOFS's library is C99 (fs.md, "Rules for the C", 2026-11-21 onward) and runs in OODOS 2.x
compiled for the 65C816; that the CP/M driver is in C to the same rules (2026-12-03); that code size is watched per
module "once a 65C816 C compiler is chosen". No compiler is chosen.

**What OOFS needs of a compiler** (read from oofs `include/oofs.h`, `lib/` and the README's rules):

- C99: `stdint.h` types throughout, mixed declarations; only `<string.h>` from the C library (`memcpy`, `memset`,
  `memcmp`); one GCC attribute behind a macro (`OOFS_NOINLINE` in `lib/oofs_int.h`), which a port defines away;
- **32-bit arithmetic everywhere** (block numbers, lengths, CRC-32C) and **no 64-bit** (no `uint64_t` or `long long`
  in `lib/`), no floating point, no recursion, no `malloc`;
- **function pointers** (the block device's read, write and barrier, and the clock), which must be 24-bit: the
  callbacks are OODOS's, in any bank;
- **24-bit data pointers:** the context (about 5.6 KB on the host, `struct oofs`) and two node buffers of 4 KB live
  wherever OODOS puts them, and the buffers a file call reads into are the program's, in any bank. A small data
  model (bank 0 only) can't hold them;
- **code over 64 KB:** the library's objects are 79,175 bytes on x86-64 at `-Os` (F6c's figure), and 65C816 code
  from C is larger, so it spans banks: the compiler must call across banks (`JSL`/`RTL`);
- a stack of at most 256 bytes a function (`-Wstack-usage=256` on the host), so a call chain of ten deep is a few KB.

**The survey** (read 2026-12-04; each fact from its project's own pages or manual, the sources below; "not found"
means the manual read didn't say):

| | Calypsi 65816 | vbcc 65816 | ORCA/C | WDC816CC | llvm-mos | cc65 |
|---|---|---|---|---|---|---|
| Latest | 5.18, 2026-07-17 | "Release 2", 2025-10-22 | 2.3.0 B1 (beta), 2026-07-13 | WDCTools 2.1 (page updated 2021-01-05) | no 65816 C upstream; a one-person fork (`wbniv/llvm-mos-65816`), preview builds | V2.19, 2020-11-20 |
| C | C99, `long long`, IEEE float | C89 and most of C99; **no `long long`**; no IEEE float on the 65816 | nearly C17, `long long` | C89 ("full ANSI") | the fork: 16-bit A and index, 32-bit ints, far pointers | **no 65816 code generation** (ca65 assembles 65816) |
| Models | code small, compact or large (24-bit, the default; a function within a bank); data small (the default), medium, large, huge | code large only (the default); data tiny, large (the default) or huge | IIgs's | small to large; large has 32-bit pointers | far pointers by value unfinished | |
| Direct page | fixed, set before `main`; 32 bytes of pseudo-registers; `__saveds` sets D and the data bank at an OS entry | fixed; about 80 bytes of pseudo-registers, mapped at link time | not read | **moved every function** to its frame | | |
| Objects, output | ELF objects; its linker writes ELF, HEX, S-records, raw; nothing found on relocatable executables | vasm and vlink; **vlink writes `o65-816`, a relocatable executable format** | IIgs OMF | its own `.OBJ` | ELF | |
| Host | Linux x86-64 packages, macOS, Windows; **no arm64 Linux build** | Linux x86 static binaries, Windows; the source is distributed | runs on a IIgs; elsewhere through Golden Gate, which is sold | Windows only | Linux x86-64 `.deb` | any |
| Licence | closed; free for hobby use | redistribution unchanged, non-commercial use | source-available, no redistribution | free, WDC parts only | Apache (LLVM's) | zlib |

Others found and not fit: 816-tcc (PVSnesLib's, pointers that can't cross a bank and no optimiser of its own),
lcc-816 (last change 2018), JCC816 (experimental), SDCC (6502 family, not the 65816). No maintained GCC port.

**What the survey says, plainly.**

- **Only two are live, general and on Linux: Calypsi and vbcc.** ORCA/C is the best C but is the IIgs's, needs a
  paid layer off the IIgs, and can't be redistributed. WDC's runs on Windows only and moves the direct page in every
  function. llvm-mos's 65816 work is a single person's preview. cc65, our 6502 compiler, has none.
- **Neither of the two is free software.** Calypsi is closed and free for hobby use; vbcc's source is distributed but
  its licence is non-commercial. Both are fine for a hobby project whose own code is MIT (a compiler's licence
  doesn't pass to what it compiles), but the build then rests on one person's tool in each case.
- **The machines here are arm64** (this container is `aarch64`): Calypsi has no arm64 Linux build, so it would run
  on an x86 host or under emulation; vbcc's binaries are x86 too, but its source is distributed. *To check:* whether
  vbcc's 65816 back end builds from that source on arm64.
- **vbcc lacks `long long`, which OOFS doesn't use;** Calypsi has it. vbcc's vlink writes a relocatable executable
  format, which bears on [D3](#d3-memory-the-program-format-and-the-loader); Calypsi's manual says nothing of one,
  so its programs would be linked twice and diffed, as 1.x's `.PRL`s are.
- **Neither assembles ca65's syntax.** The ROM is ca65. OODOS's assembly would be in the compiler's assembler
  (Calypsi's, or vasm), or ca65 objects would need a bridge into the other linker, which neither offers; a flat
  binary from one linked at a fixed place into the other is the only cheap bridge.
- **A home-grown compiler** (a 65816 back end for a small C compiler such as cproc with QBE, or our own) is possible
  and would be ours, but it is months of work before the first line of OODOS, and its bugs would be found in OODOS.

**The C ABI between C and OODOS,** whichever compiler:

- **The direct page and the stack are per context.** OODOS's kernel, its interrupt handlers, and each program have
  their own direct page (the compiler's pseudo-registers in it) and their own stack, all in bank 0, as the 65C816
  requires. Every entry into OODOS saves the caller's D and S and loads its own; an interrupt switches to the
  interrupt stack ([D5](#d5-drivers-interrupts-dma-and-the-sector-cache)). A compiler with a fixed direct page (both
  candidates) fits this; one that moves D every function (WDC's) would need the kernel's stack to be its direct page
  too, and is set aside for that.
- **The compiler's calling convention stays inside OODOS** (C to C, and the C wrappers of D1). OODOS's assembly
  calls C through a short shim written once for the chosen compiler.
- **Large code, large data:** 24-bit code and data pointers; an object never crosses a bank (both candidates' rule
  for their large data model), which OODOS's allocator honours ([D3](#d3-memory-the-program-format-and-the-loader)).
- **No C library beyond `string.h`'s three, and the integer helpers** the compiler needs (32-bit multiply, divide,
  shifts). OODOS's own C has the same rules as OOFS's.

**Options:** (a) Calypsi; (b) vbcc; (c) both, the library built by each in CI to keep it portable, one chosen for
OODOS; (d) a home-grown compiler; (e) no C: OOFS translated to assembly by hand.

**Decided (the owner, 2026-12-04, after S1): vbcc, on three conditions.** (1) OODOS's C is built at `-O0` only:
S1 found vbcc's optimiser wrong on 32-bit `~` and negation. (2) S1's trial, liboofs compared byte for byte with the
host library on the emulated OO-2, is the guard on every compiler update, and the S1 regressions (32-bit `~`,
negation, masking a 32-bit value to a byte) stay in it. (3) Bug reports to vbcc's author come from the owner, if
sent, not from an agent. Calypsi stays the fallback. The interim choice: oocc (the owner's cc65 fork with a 65816
back end, its own repo, started 2026-12-04) is to be measured against vbcc by the same trial when it can build
liboofs, and D2 is reopened then. Still open from S1: the indirect-call helper that reads its pointer through D
(vbcc's goes through `JMP [abs]`, bank 0), and pointers in initialised data, which vlink's `o65-816` refuses to
relocate (D3).

**Recommendation: (b) vbcc as OODOS 2.x's compiler, decided by a measured trial (stage S1) that builds liboofs with
both Calypsi and vbcc,** and goes back to the owner if vbcc fails it. Why vbcc first: its source is distributed (so
arm64 is possible and the tool can't vanish), its relocatable `o65-816` output suits a loader, it has no 64-bit types
that OOFS needs, and its direct page is fixed. Calypsi is the stronger compiler on paper (full C99, a debugger) and
is the fallback; the trial's numbers (code size, a 4 KB node insert's cycles, the stack's depth) decide between them.
Not (e): fs.md's reason for C, a B-tree's bugs found by a fuzzer on Linux, holds.

**What it blocks:** every C stage (S1 on), the program format's toolchain (D3), where OODOS's assembly is written
(D9), and the code size figures fs.md asks for.

**The survey's sources,** all read 2026-12-04:

- cc65: <https://cc65.github.io/doc/cc65.html>, <https://cc65.github.io/doc/ca65.html>,
  <https://api.github.com/repos/cc65/cc65>
- Calypsi: <https://www.calypsi.cc/>, <https://github.com/hth313/Calypsi-tool-chains>,
  <https://api.github.com/repos/hth313/Calypsi-tool-chains/releases>, the 5.18 guide
  <https://github.com/hth313/Calypsi-tool-chains/releases/download/5.18/Calypsi65816Guide.pdf> (sections 4.4, 5.1,
  20.3, 23.11)
- WDC: <https://www.westerndesigncenter.com/wdc/tools.php>, <https://wdc65xx.com/65xxtools-2/wdc816cc-with-optimizer/>,
  <https://www.westerndesigncenter.com/wdc/datasheets/816cc.pdf> (pp. 21-23)
- llvm-mos: <https://github.com/llvm-mos/llvm-mos/issues/32>, <https://github.com/wbniv/llvm-mos-65816>,
  <https://api.github.com/repos/llvm-mos/llvm-mos-sdk>, <https://github.com/llvm-mos/llvm-mos/issues/284>
- vbcc: <http://www.compilers.de/vbcc.html>, <http://www.ibaug.de/vbcc/vbcc65816_r2.zip> (its README, `vbcc.pdf`
  chapter 12 and section 1.2, `vlink.pdf` section 2), <https://www.applefritter.com/node/34204>
- ORCA/C: <https://github.com/byteworksinc/ORCA-C>, <https://github.com/byteworksinc/ORCA-C/releases>,
  <https://raw.githubusercontent.com/byteworksinc/ORCA-C/master/LICENSE>, <https://goldengate.gitlab.io>
- Others: <https://github.com/alekmaul/pvsneslib>, <https://github.com/alekmaul/pvsneslib/wiki/Tips-and-Bugs>,
  <https://git.applefritter.com/6502/tcc-65816>, <https://github.com/lcc-816/lcc-816>,
  <https://github.com/Iacon1/JCC816>, <https://sdcc.sourceforge.net/>

**Uncertain:** WDC's exact version (the download says 2.1; the manual is dated 2013); ORCA/C's memory models and
calling convention (its manual wasn't read); vbcc on arm64 (above); whether vbcc's `o65-816` carries bank-byte
relocations the way D3 wants (to check at S1); Calypsi's relocation (nothing found, which isn't the same as none).

**S1's trial (2026-12-04): [s1-toolchain.md](s1-toolchain.md).** It reports and doesn't change the decision above,
which waits for the owner. In short: vbcc builds on arm64 and builds liboofs, and the trial on the emulated OO-2 is
right, its RAM device byte for byte the host's, **at `-O0` only**. Its optimiser is wrong at `-O1` and `-O2`, and one
bug at `-O0` needed a workaround. oofs needed a fix for a 16-bit `int`, which any 65C816 compiler would need.
vbcc's `long long` is partial (contrary to the table above: the arithmetic is there, the conversions aren't). Its
`o65-816` output refuses only pointers stored in data. Calypsi's results are the owner's alone, under its licence.

**oocc's trial (2026-12-05), and D2 kept (the owner, 2026-12-05): "Keep vbcc for now and revisit."** oocc built
S1's trial (its stage C2, merged as oocc d5dfd27e3; oocc's `plans/c2-oo2.md`), and the trial is right on the
emulated OO-2 (kit oo2/0.8): COM1's lines and the RAM device byte for byte the host's, liboofs and S1's shared
sources unchanged. Against vbcc `-O0` on the same kit (whose figures on 0.8 are its figures on 0.5, exactly):

| S1 trial, kit 0.8 | vbcc `-O0` | oocc | oocc / vbcc |
|---|---|---|---|
| liboofs's code | 123,749 bytes | 154,360 | 1.25 |
| liboofs's constants | 11,183 | 11,007 | 0.98 |
| mkfs | 2,987,480 cycles | 7,466,658 | 2.50 |
| a 4 KB create (median of 120) | 5,431,967 | 9,574,665 | 1.76 |
| a lookup (median of 120) | 184,967 | 275,129 | 1.49 |
| the stack | 581 bytes | 427 | 0.73 |

oocc has no optimiser yet (its stage C3), and its programs can't run under OODOS yet: its data pointers reach bank 0
only, and the loader puts a program's data in any bank ([D3](#d3-memory-the-program-format-and-the-loader)), so it
needs a loader change or oocc's far data (its stage C4) first. So vbcc stays OODOS's compiler, on the three
conditions above, and D2 is revisited after oocc's C3.

**D2 changed: oocc (the owner, 2026-12-07): "switch D2 to oocc and plan D2-switch".** oocc, the owner, 2026-12-07;
vbcc's build kept until a release passes on oocc; the switch planned in [d2-switch.md](d2-switch.md). By then oocc's
large data model (its C4 and C4(e)) gave a program its own data bank, and its C6 ran oocc's C suites as `.816`
programs on the published card, the condition this entry set. On S1's trial the large model is 8.8% slower than vbcc
`-O0` over the whole run, its code 28.3% larger and its stack 50 bytes shallower; the small model is ahead of vbcc on
every figure but can't hold OOFS's buffers (d2-switch.md, section 2). Until the switch's stages land, OODOS's C is
built by vbcc on the three conditions above.

### D3. Memory, the program format and the loader ###

**Already decided:** the flat 24-bit map, 15 MB for the CPU, the top megabyte's RAM by DMA only, bank 0's system area
(oo-2, 2026-12-02); bundles hold "one build" of a 65C816 executable, `COMMAND.816`, of type `X816`, and modules for
previews and translators loaded "into a bank of their own and called by `JSL`" (fs.md, 2026-11-21 and 2026-11-29;
oofs `spec/single.md`). fs.md defers the executable format to here.

**Bank 0.** The 65C816 keeps every stack and every direct page in bank 0, in both modes. So bank 0 holds what every
running thing needs at once, and must be shared out. With no 1.x program in it ([D4](#d4-the-1x-box)), all of it
but the system area is OODOS's to share, and the system area holds only what must be at fixed addresses:

| Bank 0 | Use |
|---|---|
| `$0000-$F7FF` | the bank 0 pool: stacks and direct pages for programs, helpers, drivers and OODOS's kernel |
| `$F800-$FFFF` | the system area: `OS_CALL`, the interrupt entries, the IRQ table at IVBASE, the vectors, OODOS's direct page and the interrupt stack |

The kernel's stack comes from the pool like any other, so it can be as deep as OODOS's C needs (OOFS allows up to 256
bytes a function); the system area no longer has to hold it.

**The allocator.** The options:

| | What | For | Against |
|---|---|---|---|
| a | **fixed blocks with owners:** memory in pages of 256 bytes, each run tagged with its owner (a program, a driver, OODOS) and attributes (bank 0, "don't cross a bank", aligned, DMA-only); a program's runs freed when it ends | simple; nothing moves, so a 24-bit pointer stays good; 1.x's "a program leaves nothing behind" kept | fragmentation over a long session |
| b | **handles** that OODOS may move or purge (the classic Mac's and the IIgs's) | no fragmentation; purgeable caches | every access through a double indirection, locked while used; programs written in C fight it |
| c | 1.x's CP/M-86 functions widened | familiar | 16 KB granularity; paragraphs name 1 MB, not 16 |

**The program format.** The options:

| | What | For | Against |
|---|---|---|---|
| a | **ours:** 1.x's header idea grown to segments: a header (magic, version, flags, the CPU), then segments (code, read-only data, data, BSS) each with size, alignment and "within one bank", an entry, the bank 0 stack and direct page it wants, and a relocation table (offset, kind, target segment; kinds: a 16-bit address's high byte, a bank byte, a 24-bit address) | it says exactly what the loader needs; made by linking twice or three times and diffing, as `mkprl.py` makes `.PRL`s, so it doesn't care which linker; documented in our books | a tool to write and keep |
| b | **o65** (the 6502 community's relocatable format, with a 65816 mode), which vbcc's vlink writes | an existing, openly documented format and a writer for it | its 65816 relocations are to check against what we need (bank bytes); a format we don't own |
| c | **IIgs OMF** | proven for exactly this on this CPU | large and complex; tied to Apple's documents, which we would have to write around in our own words |
| d | **ELF** from the toolchain | the linkers already write it | a big format for a small loader; Calypsi's and vbcc's ELF would differ |

**Recommendation.**

- **The allocator: (a),** pages of 256 bytes with owners and attributes, plus a small bank 0 sub-allocator for
  stacks and direct pages. DMA-only memory (the RAM under the top megabyte) is a class of its own, for the sector
  cache's cold half, a RAM disk and the like, never handed to a program as a pointer.
- **The format: (a), ours, `.816`,** with (b) as the toolchain's intermediate if vbcc is chosen and its `o65-816`
  carries what (a) needs: a small tool converts and checks, as `mkprl.py` checks `.PRL`s. **Segments are loaded on a
  page boundary and never cross a bank,** so a 16-bit address's low byte never moves and the relocations are bytes,
  as 1.x's were. A program may have several code segments (code over 64 KB), each in a bank of its own.
- **The loader** is OODOS's, in C; it loads programs, bundle executables and modules alike. A module (a preview, a
  translator, a driver) is the same format with a fixed entry table at its start ([fs.md's](fs.md#the-manifest) "a
  fixed entry table and a time budget").
- **RSXs:** none in 2.0. What they did in 1.x (GET, PUT, SUBMIT, a debugger) is the shell's or a later design's; the
  `OS_CALL` chain of D1 is the room left.

**What it blocks:** the loader and the shell (S7, S8), bundles, modules, and the toolchain's last step.

### D4. The 1.x box ###

**Decided (the owner, 2026-12-04): no 1.x box. The OO-2 doesn't run OO-1 software.** This reverses the kickoff's
decision 12 (2026-12-02), "OODOS 2.x runs OODOS 1.x's `.COM` programs". The owner's reason: "there really isnt any
software for the oo-1 besides the ooamp. all the tooling gw-basic, etc... and ooamp can be ported to be native on the
oo-2 without all the baggage."

What it means:

- **1.x programs are ported, not run.** 2.x carries none of 1.x's interface: its own
  ([D1](#d1-the-interface-how-a-native-program-calls-oodos)) is the only one.
- **GW-BASIC** becomes a native 2.x port, with its own plan after the shell (S8).
- **OOLIB and OOUI** become 2.x's device groups ([D10](#d10-gw-basic-oolib-and-ooui-on-2x)).
- **OO-Amp** is its own project's to port to those groups.
- **Kept:** Apple IIe mode (the ROM's `BIOS_APPLE`, [D7](#d7-the-roms-jump-table-and-the-boot-hand-off)), and the
  CP/M driver (S9) as data exchange: 1.x's disk images and card partitions are read and written as files, their
  programs not run.
- **Unaffected:** the emulator keeps running the OO-1, and OODOS 1.0 stays frozen on the OO-1.

The box this section proposed on 2026-12-04 (its stages S10 and S11, and `RUN1` in the shell) is dropped; it is in
this record's history (`a1e2236`).

### D5. Drivers, interrupts, DMA and the sector cache ###

**Already decided:** one device protocol, one driver shape for the smart cards, OODOS owns the cards and their
handles, splits command tags between a program's calls and handlers, and sizes DMA pieces by the piece rule; the SD,
USB, serial and console cards stay register cards (oo-2 batch 3's 1); vectored IRQs with the table at IVBASE; DMA's
channels are "OODOS's to give", with reset values 0 the SD card, 1 video, 2 sound (oo-2, 2026-12-02); the sector
cache is OODOS's, one for every local driver (fs.md, 2026-12-03); the VIA's two timers are free for programs, the
system's tick the bridge's timebase (oo-2 batch 5).

**Recommendation:**

- **Two driver shapes:** a **protocol driver** (one, generic: the rings, tags, replies, events, transfers, handles,
  firmware status, the reset and READY) with a **class layer** for each card (video, sound, later the network and the
  OO-AP); and a **register driver** for each simple card (SD, USB, serial with the VIA, the console). Each driver is a
  module ([D3](#d3-memory-the-program-format-and-the-loader)) with an entry table: init, the interrupt handler, its
  calls.
- **Interrupts:** the IVBASE table's entry for each ID is a `JML` to a stub in the system area that saves the
  registers (16-bit), the data bank and D, switches to the interrupt stack in the system area, loads the driver's
  direct page, `JSL`s the driver's handler anywhere in memory, and returns by `RTI`. The spurious entry (15) returns.
  NMI (Break) goes to OODOS: it ends the running program, as ^C does, and a second Break within a second goes to
  the ROM's monitor. BRK goes to a debugger hook, else ends the program.
- **DMA's channels:** 0 the SD card (and a later SATA card), 1 video, 2 sound, 3 OODOS's memory-to-memory copies, 4 the
  OO-AP, 5 the serial card, 6 the network card, 7 the millisecond mirror. Programs never write the controller: they
  ask OODOS for a copy, as 1.x's function 83 offered.
- **The sector cache:** one cache of 512-byte sectors over every block device, least recently used, write-back, with
  1.x's rule kept (a failed write stays marked dirty, so a later close never points at a sector never written),
  sized by memory (256 KB to start, so 512 sectors), the CPU's RAM for the hot part. A barrier from OOFS
  (`barrier` in `struct oofs_dev`) writes every dirty sector in order, then asks the device for its own barrier. It
  also keeps the trees' upper nodes that OOFS's README says a caller's cache should hold.
- **Block devices:** read or write N sectors at a 32-bit LBA by DMA, a barrier, and the size. The SD card first: its
  raw card, and its FAT image units 1-7, which serve OOFS and CP/M volumes as image files before a partition map is
  decided ([fs.md](fs.md#what-gets-built) already plans this); a SATA card later is one more block driver, which OOFS
  needs no change for (oo-2, Open Questions 7).

**What it blocks:** S3 and S5 on, and the card drivers' stages.

### D6. The shell, the loader and the user's view ###

**Already decided:** named volumes, a single letter being a name too; `/` separates a path's names and `:` ends a
volume's name (`WORK:`); MOUNT's form proposed in fs.md; bundles run by name, by their `COMMAND`; a Finder with a
desktop database in each volume's system folder; the native file system as OOFS (fs.md, 2026-11-21 to 2026-12-03).

**The question:** the CCP's successor, how paths are written and searched, what the system folder holds, and when the
Finder and OOUI come.

**Recommendation:**

- **Paths:** `VOLUME:/folder/name` absolute; `folder/name` relative to the current folder; `VOLUME:` alone that
  volume's current folder; `..` the parent. A current volume and a current folder for each program, inherited from
  the shell.
- **The shell,** a native program in C (not resident), started at boot and after each program: built-in commands
  for the everyday (DIR, TYPE, COPY, RENAME, DELETE, MKDIR, CD, MOUNT, INFO, SETTYPE), and every other name looked
  up as a program on a search path: the current folder, then `SYSTEM:/System/Commands` (corrected from
  `SYSTEM:/Commands`: the owner's confirmation, 2026-12-04). A bundle runs by its `COMMAND`. A
  1.x `.COM` on a CP/M mount is a file like any other, to copy or read, not to run ([D4](#d4-the-1x-box)).
- **The system volume and folder:** the volume the system booted from is also called `SYSTEM:`; its `/System` folder
  holds OODOS's image, the drivers, the shell, `/System/Commands` and the desktop database; `/System/Startup` (a
  text file) mounts volumes and starts helpers, as `DRIVES.TXT` did.
- **The Finder and OOUI:** not in 2.0's first stages. The shell comes first; OOUI's 2.x form is
  [D10](#d10-gw-basic-oolib-and-ooui-on-2x)'s; the Finder is its own design once OOUI's is decided.

**What it blocks:** S8 and the User's Guide for 2.x.

**Decided (the owner, 2026-12-04): what `SYSTEM:` physically is, for 2.0.**

- The SD card stays a **FAT card**, formattable on any PC. It holds `BOOT.BIN`, `OOFS.BIN` and one OOFS image file,
  **`SYSTEM.OOF`**.
- At boot the kernel mounts `SYSTEM.OOF` as `SYSTEM:`. It holds `/System`: the shell, `/System/Commands`,
  `/System/Startup`, and later the drivers.
- Further OOFS image files on the card become further volumes, mounted by Startup.
- The partition map waits until after 2.0 ([fs.md's open questions](fs.md#open-questions)); nothing a program sees
  changes.
- `SYSTEM.OOF` is built on a host by `mkfs.oofs` and `oofs cp`; a tool builds a bootable card image.

Built by S8 ([s8-shell.md](s8-shell.md)): `make -C oodos2 card`, `tools/mksyscard.py`. The search path is the
current folder, then `SYSTEM:/System/Commands`, as the decision puts `Commands` in `/System` (S8's P4; the owner
confirmed it, 2026-12-04, and the search path above was corrected to it).

### D7. The ROM's jump table and the boot hand-off ###

**Already decided:** the jump table is PROVISIONAL until OODOS 2.x's interface policy freezes it; `BIOS_DIAG` is the
hand-off OODOS 2.x's `DIAG` uses; `BIOS_APPLE` is how OODOS reaches Apple IIe mode; the entries are called by `JSL` in
native mode with 8-bit registers (oo-2 `hw/bios.md`, 2026-12-03). The ROM reads the SD card's LBA 0 with `B`, and
has no OS boot (R1's decision 4). A FAT reader in the ROM waits for OODOS 2.x's file system (bios.md's open point 1,
decided 2026-12-03).

**What OODOS uses of the ROM.** After the boot, OODOS drives every card itself; it needs the ROM only to leave:
`BIOS_COLD`, `BIOS_MONITOR`, `BIOS_DIAG`, `BIOS_APPLE`, and `BIOS_VERSION` to report it. The console entries
(`BIOS_PUTC`, `GETC`, `KEYHIT`, `PUTHEX`), the far call and `BEEP`/`STOP` are for programs the monitor runs.

**The options for the freeze:** (a) freeze the whole table at OODOS 2.0; (b) **freeze the five OODOS uses at 2.0
and leave the rest the ROM's,** frozen or not as oo-2 chooses; (c) freeze nothing, and have OODOS reach the ROM only
through a boot record's addresses.

**The options for the boot:** (a) the ROM reads a boot sector (LBA 0) and jumps to it; (b) **the ROM loads a file,
`BOOT.BIN`, from the SD card's FAT card** through the card's MOUNT and LIST, as the OO-1's ROM booted OOLDR, which
then loads OODOS from the system volume; (c) the ROM reads OOFS itself.

**Recommendation: freeze (b), boot (b),** with a **boot record**: the ROM calls the loader with a 24-bit pointer to
a record of a fixed, versioned layout (a length word first): the ROM's version, the machine's RAM size, the card
table the ROM built (each card's module, ID, name, and for a protocol card its class, firmware version and memory),
the boot device and unit, the Console card's switches, and whether the screen is up. OODOS then resets and starts each
card itself; the record is advice, not state to adopt. A boot sector (a) costs the ROM nothing more than `B` does,
but every OS image would be a raw-sector loader; (c) puts a large reader in ROM. The ROM's side is oo-2's work: a
boot step after the banner, which a key skips to the monitor, as the OO-1's did.

**What it blocks:** S2, and oo-2's next ROM step (its "OS boot").

### D8. Scheduling ###

**Already decided:** background helpers are reserved in the manifest (2026-11-21); a second CPU is reserved on a
dual-CPU card (kickoff 19).

**The options:** (a) single-tasking, one program at a time with drivers and hooks on interrupts, as 1.x; (b) one
foreground program and **background helpers,** each with its own bank 0 stack and direct page, run cooperatively (at
the foreground's system calls and when it waits) or by the tick; (c) preemptive multitasking among programs.

**Against (c), as weighed for 2.0 (corrected 2026-12-06).** The 65C816 has no MMU, so nothing stops one program from
writing another's memory or OODOS's: there is no protection between tasks. That limits how safe tasks are, not
whether they can switch: the CPU saves and restores a task's registers on an interrupt as on any machine, and a
switch is a stack pointer swapped. The real barriers were the kernel's reentrancy: one kernel stack, which every call
ran on and `PROC_RUN` nested on; liboofs's contexts per volume and the file group's C, with its state in statics and
one direct page; and the drivers' shared state (the key queue's reader, the SD card's transfer, the protocol cards'
one command at a time), written for one caller at a time. One kernel lock answers them: a process holds it from its
call's entry to its return and gives it up only where it waits, and the file system and each card get a lock a
process may wait holding. **For leaving room:** helpers are what a Finder's previews, a print spooler or the network
card's servers want.

**Decided (the owner, 2026-12-06): (c), preemptive multitasking among programs in 2.x, with one kernel lock,** after
a comparison with cooperative scheduling: 2.0's frozen interface has no yield call and its programs assume they own
the machine; the kernel work is nearly the same either way; and a switch costs about 100-200 cycles against a 10 ms
slice of 102,300 cycles at 10.23 MHz. **The design must not hinder a second CPU** (SMP is a goal for future machines).
The plan, for the owner's review: [sched.md](sched.md). The recommendation below was 2.0's, as built.

**Recommendation (2.0, as built): (a) for 2.0, built so that (b) is an addition:** a process record from the first stage (an owner
ID for memory and handles, its own bank 0 stack and direct page, its current volume and folder); system calls made
on behalf of the current process; OODOS's own state never on a program's stack. The tick: the bridge's millisecond
counter, mirrored by DMA channel 7 into a RAM word for side-effect-free reads, with the tick interrupt (MSIE, TBDIV)
only for timeouts and hooks; both VIA timers the program's.

**What it blocks:** S3 (the process record) and the helpers' design later.

### D9. OODOS's own languages ###

**Missing from the list; found while reading.** OODOS 1.x is all ca65 assembly; the ROM is ca65; OOFS and the CP/M
driver are C. The options: (a) OODOS 2.x all in assembly but OOFS; (b) **a mixed kernel:** assembly for the entry,
the interrupt stubs and the hot paths of drivers; C for the file systems, the cache, the loader, the
allocator, the shell; (c) all C but a thin entry.

**Recommendation: (b),** with the assembly in the chosen compiler's assembler (vasm for vbcc), since neither
compiler's linker takes ca65's objects ([D2](#d2-the-c-compiler-and-the-c-abi)). The OO-2's register map is
ca65's `backplane.inc` (roadmap E2); a generated copy in the other assembler's syntax (and a C header) is made by a
script and checked, as 1.x's `oodos.h` is made from `oodos.inc`.

**What it blocks:** S1's build, S2 on.

### D10. GW-BASIC, OOLIB and OOUI on 2.x ###

**Already decided (the owner, 2026-12-04, [D4](#d4-the-1x-box)):** none of them runs on the OO-2 as 1.x built it.
GW-BASIC becomes a native 2.x port, with its own plan after the shell (S8), which answers the roadmap's E5 ("carry,
rework or retire"): a port; its disk I/O uses 2.x's file API, as fs.md assumed. OOLIB's and OOUI's services
become 2.x's device groups. OO-Amp is its own project's to port to them.

**Recommendation:** reserve the groups in the interface now: **devices** (video surfaces and the aperture's
contract, sound with function 82's records as the native form, input events, timing, serial), so that OOLIB's
services have a 2.x home from the first freeze. A native OOLIB (a linked graphics library drawing into surfaces, 13b's
contract) and OOUI's 2.x form are their own designs; GW-BASIC's port and OO-Amp's wait for them.

#### The device groups' common rules ####

Written at S12a (2026-12-04, [s12a-devices.md](s12a-devices.md)), for every device group: S12a's input (`$12`),
timing (`$13`) and serial (`$14`), and S12b's video (`$10`) and S12c's sound (`$11`). The book's form is
[the Programmer's Guide, chapter 7](../../docs/oodos2-programmers-guide/07-devices.md#the-rules-every-device-group-shares).

- **Owning a device.** A program opens a device and owns it, by its process ID (S3's owner byte, the ID its memory
  and files carry), until it closes it or ends. At its end, however it comes (exit, fault, Break), `prog_end` closes
  its files (`ofs_end`), then its devices (`dev_end`), then frees its memory (`k_owner_free`); each device's close
  puts it back as it was before the open: every setting the owner could change restored, the device's interrupts as
  OODOS runs them, what was queued for the owner thrown away. A child's devices are its own.
- **Exclusive devices.** An exclusive device has one owner; another open, the owner's second included, is `E_BUSY`.
  Which devices are exclusive is each group's choice, marked PROPOSED in its stage's record (S12a: all three).
- **Calls on a device.** One not opened by the caller is `E_NOTFOUND` (no one holds it) or `E_BUSY` (another does). A
  call that only reads shared state may be open to any program, and says so.
- **Versions.** Each group has its own interface version in `OS_VERSION`'s table, reported whether or not its card is
  fitted; a program tests it with `>=`.
- **Errors.** D1's one set. A device group adds a code only when none fits, after the last (S12a added 24,
  `E_NODEV`: the card isn't fitted, or isn't a revision OODOS drives, at the open).
- **The calls' style** is the frozen groups': a byte or word in A, a block by A/Y with its length word first (a
  filled block filled to its room), the result in A, carry for an error; `os.inc` and `os.h` in step
  (`tools/os_names.py`); a C wrapper for each call; an entry for each in the book's chapter 3.
- **Events of more than one device** (S12e, [s12e-loads-events.md](s12e-loads-events.md)): the input group's queue
  is the one place a program's events come; another device's events join it as a kind of their own (`IEK_SOUND`),
  each behind a kind bit (`INK_SOUND`) the program asks for at `IN_OPEN` or `IN_ENABLE`, and only while the program
  owns that device too. A program ignores a kind it doesn't know.

### D11. Where OODOS 2.x's tests live ###

**Missing from the list.** OODOS's emulator tests went to ooe-6502 at the split and "come back when oodos takes
ooe-6502's test API" (README, roadmap E4). The OO-2 ROM's tests live in ooe-6502 against its kits (oo-2's decision 6,
2026-12-03).

**The options:** (a) OODOS 2.x's tests in ooe-6502, as the ROM's are; (b) **in oodos, built against ooe-6502's test
API from a pinned checkout** (a submodule or a tag), running the newest kit (`oo2/0.5` today) with OODOS's card image
inserted by `insert_sd`; (c) both.

**Recommendation: (b).** OODOS's tests change with OODOS, many times a day; in another repository each change is two
branches. The test API (0.9.0) already has what S0-S5 need: `load_kit`, `insert_sd`, `write_physical`, `wait_for`,
`screen_text`, `type_usb`, `regs816`, `break_at_long`, the protocol cards' calls and fault injection. Host-side C
tests (the allocator, the cache, the CP/M driver) run on Linux without the emulator, as OOFS's do.

**What it blocks:** S0.

### D12. Versions, branches and the 1.x line ###

**Missing from the list.** AGENTS.md: 1.x tags serve the OO-1, 2.x develops on main. The question is only what main
calls itself until 2.0. **Recommendation:** `2.0-dev` with a build number in the banner and in function `$0000`, and
the books for 2.x started at S4 in folders of their own under `docs/`, so 1.x's books stay as they are on main.

### D13. What the first 2.0 is ###

**Missing from the list.** A freeze needs a scope. **Recommendation:** OODOS 2.0 is S0-S9 and S12 below, plus S8b
after the shell: the shell, OOFS volumes, CP/M volumes for data exchange, native programs, and the device groups'
first forms. The native compiler ([D14](#d14-a-native-compiler-on-the-oo-2)) isn't part of it: **2.0 doesn't wait
for S8b** (the owner, 2026-12-04), which ships when it is ready, before or after the freeze. The Finder, OOUI, GW-BASIC's
native port and helpers are 2.x additions after it.

**Frozen (S12d done, the owner's decisions of 2026-12-05; the tag pending his final word).** OODOS 2.0 is S0-S9 and
S12 (S12a-c, S12e and S12f, the memory group, which the owner brought into 2.0 that day), with the USB keyboard and
the real-time clock: 80 functions in 10 groups, OOFS format version 1 (oofs's tag `format-1`), released as **OODOS
2.0 build 16** on branch `release/2.0`, tag `oodos-2.0`. What froze, what didn't, the growth rules and what was
deferred or dropped are [freeze-2.0.md](freeze-2.0.md); AGENTS.md's "OODOS 2.0's interfaces are stable" is its
wording.

### D14. A native compiler on the OO-2 ###

**Parked (the owner, 2026-12-04, after S1).** S1's self-compile stopped at the 64-bit gap (the back end's CONVERT
lacks 64-bit integer conversions; 11 of vbcc's 26 objects compile), and the licence needs the author's written consent
to distribute a ported vbcc, with vasm's and vlink's sources sent only on request. Asking is the owner's to do, if
at all. A native compiler is now expected from oocc, the owner's cc65 fork (zlib), whose brief carries it as its
stage C5. The text below is the decision as it was.

**Decided (the owner, 2026-12-04): a goal, after S8.** OODOS is built by cross-compiling (D2), and stays so; a
native vbcc on the OO-2, compiling its own programs, is a stated goal for after the shell, as stage S8b.

- **Why vbcc can:** it was written on 68000 Amigas and still runs natively on them in a few megabytes; the OO-2's
  16 MB and its CPU are in that class. vasm and vlink are portable C too.
- **What it needs of 2.x:** a hosted C library (D2's "nothing beyond `string.h`" holds for OODOS's own code, not for
  programs like this), the loader's large code model across banks (D3), and S6-S8.
- **The unknowns, checked at S1:** whether vbcc's constant arithmetic needs 64-bit integers, which the 65C816 back
  end lacks (a patch or a configuration if so); and vbcc's licence, which as remembered allows non-commercial use
  but wants its author's permission to distribute a modified or ported build (to read and, if so, to ask).
- **What to expect:** compiles several times slower than a 68020 Amiga's (24-bit pointers and 32-bit arithmetic are
  the 65C816's weak spots): seconds to a minute for a small program, minutes for liboofs. Compiling vbcc itself is a
  hard test of the back end; expect some compiler bugs to find.
- **Effort:** about two stages after S8: the C library (about S6's size) and the port (about one stage, plus an
  uncertain share for the 64-bit question and compiler bugs).

## The staged plan ##

Each stage is a branch, buildable and testable on ooe-6502's OO-2 kit through its test API, with fsck after any stage
that writes a volume. "Needs" names the decisions it waits for. The roadmap's items are E2 (the register map), E3
(the port, here S2-S12: a new system, not 1.x's layers carried over), E4 (the tests, here S0) and E5 (GW-BASIC, D10).

There is no S10 or S11: they were the 1.x box's two stages, dropped with it (the owner, 2026-12-04, D4). The numbers
aren't closed up, because the stages are named by number elsewhere (S12 in D10 and D13, S8b after S8) and in the
answers given so far; a gap is cheaper than a renaming.

| Stage | What | Tested by | Needs |
|---|---|---|---|
| **S0** | **The rig and the register map.** oodos takes ooe-6502's test API (D11) and the OO-2's register map from oo-2 (roadmap E2: `oo2/` beside `oo1/`, with a MANIFEST of the commit). A first test boots kit `oo2/0.5` to its monitor from oodos's tree. | the rig: the banner on COM1, the monitor's prompt | D11 |
| **S1** | **The toolchain trial.** The compiler(s) in the build container; liboofs and a C smoke test compiled for the 65C816 (both candidates, D2); loaded by `write_physical` and run by the monitor's `C`, results on COM1. Reports each module's code size, the stack's depth, and a 4 KB node insert's cycles. Also two cheap checks for the native compiler (D14): vbcc's own source compiled with its 65C816 back end (its code size, and whether its constant arithmetic needs 64-bit integers the back end lacks), and vbcc's licence terms for a port read. Ends with the compiler confirmed or a note to the owner. | the rig; a RAM device in RAM, OOFS's own mkfs and lookups run on the emulator, compared byte for byte with the host's | D2, D9 |
| **S2** | **The boot.** The ROM's boot step (oo-2's side), `BOOT.BIN`, the boot record, OODOS's kernel image: native mode, the system area, the IVBASE table and stubs, its own console on COM1 and the video card's text surface, a banner. **Built 2026-12-04** (branch `feat/s2-boot`; the ROM's side is oo-2's BIOS 0.7): [s2-boot.md](s2-boot.md), its choices not settled by D1-D14 marked PROPOSED. | a test card made by `make_card`'s successor; the banner on COM1 and `screen_text` | D7, D3 (bank 0), D9 |
| **S3** | **Interrupts, time and memory.** The dispatcher, the tick and the mirror, the allocator with owners and the bank 0 pool, the process record. **Built 2026-12-04** (branch `feat/s3-irq-mem`): [s3-irq-mem.md](s3-irq-mem.md), its choices not settled by D1-D14 marked PROPOSED. | host tests of the allocator; on the emulator, the tick's count and a fault-injected spurious IRQ | D5, D8, D3 |
| **S4** | **The system call and the console.** `OS_CALL`, group 0 (versions, exit), the console group; the C wrappers; a native test program placed by `write_physical` and started by OODOS. The 2.x books begin. **Built 2026-12-04** (branch `feat/s4-oscall`; kit `oo2/0.8`): [s4-oscall.md](s4-oscall.md), its choices not settled by D1-D14 marked PROPOSED; the book is [docs/oodos2-programmers-guide](../../docs/oodos2-programmers-guide/README.md). Its P9, the USB keyboard on the console (a driver on S3's dispatcher, one key queue for it and COM1 feeding `CON_IN` and `CON_STATUS`), **built 2026-12-04** (branch `feat/usb-keyboard`): [s-usbkbd.md](s-usbkbd.md). | the program's output; a bad function number's `E_NOFUNC` | D1, D12 |
| **S5** | **Block devices and the cache.** The SD driver (DMA, the word port, units), the sector cache, barriers. **Built 2026-12-04** (branch `feat/s5-block`): [s5-block.md](s5-block.md), its choices not settled by D1-D14 marked PROPOSED. | images by `insert_sd`; the SD fault hooks (a read error, DATAW swapped) | D5 |
| **S6** | **OOFS mounted.** liboofs over the cache; volumes; the file group (open, read, write, close, seek, truncate, readdir, info, rename, delete, folders, the attribute stream). Read-only first, then read-write. **Built 2026-12-04** (branch `feat/s6-oofs`): [s6-oofs.md](s6-oofs.md), its choices not settled by D1-D14 marked PROPOSED. Its P6 (the real-time clock: the DS3231's driver, `OS_TIME_GET` and `OS_TIME_SET`, OOFS's dates) and S5's open point (write-protect under cached writes) **done 2026-12-04** (branch `feat/rtc-wprot`): [s-rtc.md](s-rtc.md). | oofs's golden images read; the model test's sequences run volume for volume against the host library; `fsck.oofs` on the image after each run | S5, D1 |
| **S7** | **The loader and `.816`.** The format's tool, the loader, a program run from a path, its memory freed at its end. **Built 2026-12-04** (branch `feat/s7-loader`): [s7-loader.md](s7-loader.md), its choices not settled by D1-D14 marked PROPOSED. | programs with two code segments and cross-bank data; a refused bad header | D3 |
| **S8** | **The shell.** Boot to the prompt; built-ins; programs and bundles by name; `SYSTEM:`. **Built 2026-12-04** (branch `feat/s8-shell`): [s8-shell.md](s8-shell.md), its choices not settled by D1-D14 marked PROPOSED; the user's book is [docs/oodos2-users-guide](../../docs/oodos2-users-guide/README.md). | typed commands through `type_usb`, their output by `screen_text` | D6 |
| **S9** | **The CP/M driver, for data exchange.** CP/M mounts by user area, MOUNT, the formats from `diskdefs`: 1.x's disk images read and written as files (card partitions after 2.0: the owner, 2026-12-04); their programs aren't run (D4). **Built 2026-12-04** (branch `feat/s9-cpm`): [s9-cpm.md](s9-cpm.md), its choices not settled by D1-D14 and fs.md's decisions marked PROPOSED. | images made by cpmtools, and 1.x's test cards, read and written; cpmtools' `fsck.cpm` after | fs.md's proposals on CP/M: decided by the owner, 2026-12-04 |
| S8b | **A native compiler (D14). Parked 2026-12-04 (see D14); expected from oocc instead.** A hosted C library for 2.x programs (stdio over the file group, `malloc` over the allocator, `argv`, `exit`, time); vbcc, vasm and vlink built for the 65C816 by the cross-compiler, large code model across banks; then vbcc compiling a test program, and itself, on the OO-2. Not on 2.0's critical path. | the C library's own tests; programs compiled natively and by the cross-compiler, run with the same output; vbcc rebuilt natively | S1's two checks clean; S8; the licence's answer |
| S12 | **The device groups.** Video surfaces, sound with 82's records, input events and timing for native programs. Then 2.0's freeze (D13). S12a, **input, timing and serial and the rules every device group shares, built 2026-12-04** (branch `feat/s12a-devices`): [s12a-devices.md](s12a-devices.md), its choices marked PROPOSED; the rules in [D10](#the-device-groups-common-rules). **S12b, video (group `$10`), built 2026-12-04** (branch `feat/s12b-video`): [s12b-video.md](s12b-video.md), with S2's P3 (the kernel starts the card from `FREEALL` with its own font), under D10's common rules; its choices not settled marked PROPOSED. **S12c, sound (group `$11`), built 2026-12-04** (branch `feat/s12c-sound`, build 13): [s12c-sound.md](s12c-sound.md): the kernel starts the card (RESET, `FREEALL`), BEL rings its bell, the card held by one program and put back at its end, loads from memory by DMA, the card's commands and 82's records in their OO-2 form; the protocol's host side shared by video and sound (`dp.s`); its choices marked PROPOSED. **S12e, loads from files and the sound card's events, built 2026-12-05** (branch `feat/s12e-loads`, build 14; the owner's last additions before the freeze, S12d): [s12e-loads-events.md](s12e-loads-events.md): `VID_FLOAD` and `SND_FLOAD` stream an open file into the card through a kernel buffer by DMA, on OOFS and CP/M volumes; the sound card's class events in the input queue (`INK_SOUND`, `IEK_SOUND`) for the holder that asks; `MUSIC_THRESH` allowed; groups `$10`, `$11` and `$12` at version 2; its choices marked PROPOSED. **S12f, the memory group (`$02`), built 2026-12-05** (branch `feat/s12f-memory`, build 15; the owner decided that day that it is part of 2.0, built before the freeze, not deferred to 2.1): [s12f-memory.md](s12f-memory.md): `MEM_ALLOC`, `MEM_FREE` and `MEM_INFO`, blocks of 256-byte pages owned by the caller's ID over S3's allocator, within one bank unless asked, freed at the program's end; the `.816` header's reserved bytes refused; its choices marked PROPOSED. **S12d, 2.0's freeze, done 2026-12-05** ([freeze-2.0.md](freeze-2.0.md)): the owner's decisions that day, every stage's PROPOSED choices as recommended; the release change on `release/2.0`, OODOS 2.0 build 16, the tag `oodos-2.0` pending the owner's final word. | the protocol cards' calls in the test API | D10 |

**What can start once the owner answers:** **S0** at once (it needs D11 alone), and **S1** as soon as D2 and D9 are
answered; S1's result is also the check on D2. S2 needs oo-2's ROM boot step, so D7 should be raised with oo-2 when
it is answered.

## Contradictions and loose ends in the records ##

Found while reading for this; none is changed here. D4's decision (the owner, 2026-12-04: no 1.x box) resolves
items 1, 2, 6 and 7; the others stand.

1. **Resolved by D4.** *IOVIEW exposed the OO-2's bridge and DMA controller to 1.x programs* at the OO-1's
   addresses, where the OO-2's registers are different (`$C681` is IVBASEH, `$C683` EMUCTL, `$C685` MODE). With no
   1.x program to run, IOVIEW has no use, and oo-2 is removing EMUCTL (2026-12-04).
2. **Resolved by D4.** *1.0's freeze covers OOLIB's W1 contract and function 83's video operations,* which the box
   couldn't keep on the OO-2, so the kickoff's 12 promised more than the box could keep. The promise is withdrawn:
   1.0's freeze is the OO-1's, and 2.x keeps none of 1.x's interface.
3. **oolib.md's hardware table still says "Timer 1 is OODOS's system tick; timer 2 is the program's",** while
   AGENTS.md (the owner, 2026-11-21) gives timer 1 to the program, polled, since OODOS 0.16 moved the tick to the
   bridge. oolib.md's early sections are the 2026-10-30 draft and weren't updated.
4. **The kickoff's 18 mounts NFS "as an OODOS drive (OODOS 2.x's drive layer)",** while fs.md (2026-11-29) says
   drive letters aren't 2.x's ideas: the system has volumes. A wording slip in the kickoff, read here as "a volume".
5. **Roadmap E3 says "port the BIOS/BDOS/OOLIB/OOUI layers to the OO-2",** written before fs.md's 2026-11-29
   decision of no FCBs; 2.x is a new system, not a port of 1.x's layers, and since D4 runs no 1.x program at all.
6. **Resolved by D4.** *Bank 0's system area was too small:* oo-2's `design.md` ("Bank 0") has it hold "the native
   stack and direct page while a 1.x program runs" in under 2 KB with the vectors and the IRQ table, where OODOS's C
   may need more. With no 1.x program in bank 0, the kernel's stack comes from the bank 0 pool (D3), and the system
   area holds only what must be at fixed addresses.
7. **Resolved by D4.** *The kickoff's 12 named `.COM` programs only,* while 1.0's freeze also covers `.PRL`s, RSXs
   and overlays. No 1.x program of any kind runs on the OO-2.
8. **bios.md's jump table convention** (8-bit registers) differs from what D1 recommends for OODOS (16-bit). Not a
   conflict (they are two interfaces), but a program that calls both changes widths between them.
