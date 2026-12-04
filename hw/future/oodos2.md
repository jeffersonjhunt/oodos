# OODOS 2.x: the first decisions #

The design record for OODOS 2.x, the OO-2's operating system: the decisions it needs before any code, each set out
with its options and a recommendation for the owner to decide point by point, then a staged build plan. The owner
asked for it on 2026-12-04 ("start the OODOS 2.x planning"). This is roadmap phase E1, "the 2.x interface policy",
widened to the other choices that have to be made with it.

Nothing here is built, and nothing here is decided unless it says **decided** with the owner's name and date. Every
**recommendation** is a proposal. The decisions are numbered **D1-D13**; an answer can be given point by point
("D1 as recommended, D2 vbcc"). The file system has its own record, [fs.md](fs.md), which this one leans on and
doesn't repeat; [OOFS](https://github.com/jeffersonjhunt/oofs) is its library.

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
| OODOS 2.x runs 1.x's `.COM` programs in emulation mode in a 64 KB bank; its own interface policy is oodos's phase E1 | the owner, 2026-12-02 (kickoff 12) | oo-2 `hw/kickoff.md` |
| That bank is bank 0; one 1.x program at a time; bank 0's top 2 KB (`$00F800-$00FFFF`) is the system's | the owner, 2026-12-02 (spec batch 1) | oo-2 `hw/design.md`, "Bank 0" |
| EMUCTL's IOVIEW, SYSRO and ABORT exist in the north bridge; whether and when OODOS sets them is E1's | the owner, 2026-12-02 (batch 2) | oo-2 `hw/design.md`, "Emulation mode" and Open Questions 3 |
| One device protocol for the smart cards (video, sound, later Ethernet and the OO-AP); OODOS owns the cards and their handles | the owner, 2026-12-02 (kickoff 13a, batch 3) | oo-2 `hw/design.md`, "The device protocol" |
| Interrupts are vectored: the bridge gives IVBASE + 4 × ID in native mode; emulation-mode code reads IRQWHO | the owner, 2026-12-02 (kickoff 6, batch 2) | oo-2 `hw/design.md`, "Interrupts" |
| The ROM's jump table is PROVISIONAL until OODOS 2.x's interface policy freezes it | the owner, 2026-12-03 (BIOS R0-R1, decision 3) | oo-2 `hw/bios.md`, "The jump table" |
| A native file system with directories and metadata, for a GUI; the GUI needs a 65C816; applications are bundles with a declarative manifest | the owner, 2026-11-21 | [fs.md](fs.md#why) |
| No FCB interface in 2.x: a path and handle file API, the only one 2.x programs have; function numbers set by E1 | the owner, 2026-11-29 | [fs.md, "The OODOS file API"](fs.md#the-oodos-file-api) |
| Named volumes, no drive letters; a CP/M volume mounted one user area at a time | the owner, 2026-11-29 | [fs.md, "CP/M volumes"](fs.md#cpm-volumes) |
| The native file system is OOFS, in its own repository; one implementation in C99; the CP/M driver and the sector cache are OODOS 2.x's | the owner, 2026-12-03 | [fs.md, "Where it lives"](fs.md#where-it-lives) |
| Background helpers are reserved in the manifest, "depending on what OODOS's scheduler becomes" | the owner, 2026-11-21 (the manifest) | [fs.md, "The manifest"](fs.md#the-manifest) |
| A SATA SSD is future work if the SD card's durability proves an issue; it would be a register card with DMA | the owner, 2026-12-03 | oo-2 `hw/design.md`, Open Questions 7 |
| What OODOS 2.x needs of OOFS's F7: the archive walk and the UTF-8 names moved into the library, bounded and without recursion; the registry's codes as a file on the card | the owner, 2026-12-04 (point 63) | oofs `spec/format.md` |

What 2.x inherits as a **practice** rather than a decision: "interfaces only grow" (AGENTS.md's frozen-at-1.0 rule,
and the device protocol's own versioning, `>=` never `=`), our own words with no Digital Research text, ca65 for the
ROM (bios.md's decision 2), and the house's way of answering ("as recommended").

## The decisions ##

### D1. The interface: how a native program calls OODOS ###

**Already decided:** that 2.x has its own numbers and convention (the kickoff's 12; fs.md, 2026-11-29). Nothing about
the form.

**The question:** how a 65C816 program enters OODOS, in what mode and register widths, how results and errors come
back, how functions are numbered, and how the interface is versioned and frozen.

**How to enter.** The options:

| | How | For | Against |
|---|---|---|---|
| a | `JSL` to a fixed long address in bank 0's system area, which holds a `JML` into OODOS | the cheapest call (8 cycles in, 6 out, plus the JML's 4); position-free for the caller; an extension can chain by rewriting the `JML`, as 1.x's RSXs chained on `$0203`; the same shape as the ROM's jump table | one address frozen for good; a chain is only as safe as every link in it |
| b | `COP` with a signature byte | no address to freeze; the CPU pushes the bank, so the caller can be anywhere; the signature can carry a group | slower: the interrupt entry, a long read of the signature through the stacked address, `RTI`; COP's vector is bank 0's anyway, so chaining needs the same `JML` trick as (a); debuggers and the 1.x box's interrupt entry must tell COP from an IRQ |
| c | `JSL` to a table of entries, one a group (as the ROM's jump table) | each group's entry can move to its own code | many addresses to freeze; a group added later needs a new slot |
| d | a vector read from a fixed place (`JSL [OSVEC]` style, through a pointer the program loads) | relocatable OODOS | every call pays an indirect, and every program carries the load |

The Apple IIgs did the same as (a) (a single long entry in its system bank, with the function in X), which is
evidence it works on this CPU, nothing more.

**Registers.** Native mode always; emulation-mode callers are the 1.x box's ([D4](#d4-the-1x-box)) and go through
1.x's `$0203`. The options: 8-bit A, X and Y as the ROM's entries take them; or 16-bit A and index, which is what C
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

### D3. Memory, the program format and the loader ###

**Already decided:** the flat 24-bit map, 15 MB for the CPU, the top megabyte's RAM by DMA only, bank 0's system area
(oo-2, 2026-12-02); bundles hold "one build" of a 65C816 executable, `COMMAND.816`, of type `X816`, and modules for
previews and translators loaded "into a bank of their own and called by `JSL`" (fs.md, 2026-11-21 and 2026-11-29;
oofs `spec/single.md`). fs.md defers the executable format to here.

**Bank 0.** The 65C816 keeps every stack and every direct page in bank 0, in both modes. So bank 0 holds what every
running thing needs at once, and must be shared out:

| Bank 0 | Native (no 1.x program) | While a 1.x program runs |
|---|---|---|
| `$0000-$BFFF` | the bank 0 pool: stacks and direct pages for programs, helpers and drivers | the 1.x program: zero page, stack, base page, TPA |
| `$C000-$C7FF` | the pool | OODOS's kernel stack while it serves the program (it was the I/O hole on the OO-1, so no 1.x program uses it), unless IOVIEW is on ([D4](#d4-the-1x-box)) |
| `$C800-$F7FF` | the pool | the 1.x far-call window, if the box keeps FARCALL ([D4](#d4-the-1x-box)); else the kernel's |
| `$F800-$FFFF` | the system area: `OS_CALL`, the interrupt entries, the IRQ table at IVBASE, the vectors, OODOS's direct page and the interrupt stack | the same; SYSRO guards it against the program |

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

**Already decided:** 1.x `.COM` programs run in emulation mode in bank 0, one at a time (kickoff 12, batch 1);
2.x has no FCBs (2026-11-29). fs.md proposes the box: 1.x's BDOS, FCBs included, as a layer over 2.x's file API,
seeing only CP/M mounts named by one letter. Its open question asks whether this reconciles the two decisions.

**How it runs.** The program's world is bank 0 as the OO-1 showed it: zero page `$00-$EF` (the RSXs' `$F0-$FF`),
stack in page 1, base page at `$0200`, `JSR $0203` to the BDOS, the TPA from `$0300`. `$0203`'s `JMP` goes to a stub
in the system area, which goes native, saves the program's S and D, takes the kernel's stack and direct page, and
calls the box's BDOS (native, in another bank). Interrupts reach the emulation-mode vector, enter the system area,
go native, read IRQWHO and run the same handlers as native code, then return to emulation mode by `RTI`.

**Recommended: the box's own world is the first megabyte, `$000000-$0FFFFF`.** 1.x's memory functions (51-58) name
1 MB in paragraphs, and function 73 turns a program address into a physical one. With the box's world the OO-2's
first megabyte, a paragraph is a real physical address, function 73 is the identity for bank 0, the blocks 53-58 hand
out are in banks `$01-$0F`, and banks 9-B, the 1.x program's "unmanaged RAM" (the interface audit, Q4), are real RAM.
OODOS 2.x's own code and data then start at `$100000`.

**What of 1.0's frozen interface it can keep, honestly:**

| 1.0's | In the box | Why |
|---|---|---|
| BDOS 0-48, 98-112, 152: console, files on FCBs, the SCB, dates, labels | **kept,** over the CP/M driver's mounts (drives `A:`-`P:` are mounts named by a letter) | fs.md's design; the CP/M driver is OODOS 2.x's anyway |
| Function 50, BIOS 0-29, DEVTBL, DRVTBL, the DPHs | **kept,** the tables built in bank 0 where a program can read them | the device names and the four devices map to the OO-2's console, COM1, COM2 and the LPT |
| 51-58 memory, 73 | **kept,** in the first megabyte (above) | |
| 59 overlays, 60 RSX calls, `.PRL`s, RSXs, GENCOM | **kept in a later box stage** (the loader's work); `.COM` first | the kickoff names `.COM`; the rest is the same loader |
| 72, 12, 77 versions | **kept:** 72 reports OODOS 1.x's interface (the box's), 77 the OO-2 ROM's version | a program tests `>=`; nothing refuses |
| 74 MOUNT | **kept** for images, as a mount by letter | |
| 75 leave for the ROM | **kept:** A = 0 the monitor (`BIOS_MONITOR`), 1 Apple IIe mode (`BIOS_APPLE`), 2 the diagnostics (`BIOS_DIAG`) | the ROM's hand-off entries ([D7](#d7-the-roms-jump-table-and-the-boot-hand-off)) |
| 76 DOS 3.3 sectors on the Disk II | **not kept** | the OO-2's Disk II is Apple IIe mode's only (oo-2, batch 5) |
| 78 the random source | **kept** | the bridge carries it unchanged |
| 80 timing, 81 input, 85 serial, the event areas, the hooks | **kept, in a second box stage:** handlers write the event area in bank 0; hooks are called in emulation mode | the hardware is there; the rules are the box's to keep |
| 82, sound | **kept:** its records translated onto the OO-2 sound card's protocol | 1.0 says 82's records are OODOS's interface "whatever the card's firmware: a later firmware keeps them, or OODOS translates"; the OO-2 card is revision 3 on the protocol |
| 83's DMA moves within memory | **kept** | |
| 83's video operations, OOLIB's graphics, **the W1 contract**, the video card's port | **not kept** | the OO-2 has no windows and a different video card (surfaces in a 512 KB aperture); OOLIB's linked library writes `NB_WIN1`, which on the OO-2 is another register (below) |
| OOUI and `OOUI.BNK` | **not kept** | OOUI draws through OOLIB's graphics and FARCALL |
| FARCALL (72's +8-9) | **options below** | |
| The VIA's timer 1, polled at `$C344` | **only with IOVIEW, which has a hazard (below)** | |
| SYSINFO | **not kept** | it reads the OO-1's hardware by name; a native SYSINFO is 2.x's |
| `$F800-$FFFF` as OODOS's | **kept, by hardware:** SYSRO drops a write; ABORT ends the program | |

So the box runs 1.x's text programs, its utilities and file tools, CP/M-style programs, sound through 82, and input
and timing through 80 and 81. It doesn't run 1.x's graphics programs (GW-BASIC's graphics screens, OO-Amp, anything
on OOLIB's `gx` or OOUI). That is a loss of 1.0 programs, named here, for the owner.

**FARCALL.** 1.x maps a 16 KB block into `$C800-$F7FF` by a window; the OO-2 has no windows. The options: (a) not
kept (72's +8-9 points at a routine that ends the program with a message); (b) **a one-block cache:** the window is
RAM in bank 0, and a far call to a block that isn't there copies the one there back (if written) and the new one in,
by DMA (12 KB each way is about 1.2 ms memory to memory, WIDE); (c) run the block in its own bank with the program bank
set to it and the data bank 0 (only for code-only blocks, and an emulation-mode interrupt loses the program bank,
so the box's interrupt return must put it back). Recommended: **(b), measured** on 1.x's GW-BASIC at the second box
stage; if far calls between blocks thrash, GW-BASIC 1.x is named too slow in the box and GW-BASIC on 2.x is native
([D10](#d10-gw-basic-oolib-and-ooui-on-2x)).

**IOVIEW's hazard** (found writing this). IOVIEW maps `$00C000 + n × $80 + r` to module *n*'s first 128 bytes for
all sixteen modules, the north bridge's (module D) and the DMA controller's (module 8) among them. The OO-2's bridge
keeps few of the OO-1's offsets: a 1.x program's `NB_WIN1` (`$C681`, which OOLIB's W1 contract writes) reaches the
OO-2's IVBASEH and moves every native interrupt; `$C683` (the OO-1's `NB_WIN3`) is EMUCTL, so a program could turn
its own guard off; `$C685` is MODE, whose bit 0 enters Apple IIe mode. 1.0's rules forbid programs these registers
but for OOLIB's W1 contract, and the box can't tell an OOLIB program before it runs. The options: (a) IOVIEW off,
and timer 1 polled at `$C344` not kept; (b) IOVIEW on and accept the risk; (c) **ask oo-2 for IOVIEW to pass only
some modules** (a mask, or at least never module D or 8), a small bridge change while the OO-2 is still in the
emulator. Recommended: **(c), raised with oo-2; (a) until it is answered.**

**What it blocks:** the box's stages (S10, S11); whether bank 0's `$C000-$C7FF` is the kernel's; whether GW-BASIC
1.x runs on the OO-2.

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
  Emulation-mode interrupts (the box) reach the same stubs through IRQWHO. NMI (Break) goes to OODOS: it ends the
  running program, as ^C does, and a second Break within a second goes to the ROM's monitor. BRK goes to a debugger
  hook, else ends the program. ABORT is the box's guard.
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
  for the everyday (DIR, TYPE, COPY, RENAME, DELETE, MKDIR, CD, MOUNT, INFO, SETTYPE, RUN1 for a 1.x program), and
  every other name looked up as a program on a search path: the current folder, then `SYSTEM:/Commands`. A bundle
  runs by its `COMMAND`. A 1.x `.COM` runs in the box when named with its extension or by `RUN1`, from a CP/M mount.
- **The system volume and folder:** the volume the system booted from is also called `SYSTEM:`; its `/System` folder
  holds OODOS's image, the drivers, the shell, `/System/Commands` and the desktop database; `/System/Startup` (a
  text file) mounts volumes and starts helpers, as `DRIVES.TXT` did.
- **The Finder and OOUI:** not in 2.0's first stages. The shell comes first; OOUI's 2.x form is
  [D10](#d10-gw-basic-oolib-and-ooui-on-2x)'s; the Finder is its own design once OOUI's is decided.

**What it blocks:** S8 and the User's Guide for 2.x.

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

**Already decided:** background helpers are reserved in the manifest (2026-11-21); one 1.x program at a time
(2026-12-02); a second CPU is reserved on a dual-CPU card (kickoff 19).

**The options:** (a) single-tasking, one program at a time with drivers and hooks on interrupts, as 1.x; (b) one
foreground program and **background helpers,** each with its own bank 0 stack and direct page, run cooperatively (at
the foreground's system calls and when it waits) or by the tick; (c) preemptive multitasking among programs.

**Against (c) now:** no memory protection (the 65C816 has no MMU), the file system library holds one context per
volume and isn't reentrant, and every driver would need locks. **For leaving room:** helpers are what a Finder's
previews, a print spooler or the network card's servers want.

**Recommendation: (a) for 2.0, built so that (b) is an addition:** a process record from the first stage (an owner
ID for memory and handles, its own bank 0 stack and direct page, its current volume and folder); system calls made
on behalf of the current process; OODOS's own state never on a program's stack. The tick: the bridge's millisecond
counter, mirrored by DMA channel 7 into a RAM word for side-effect-free reads, with the tick interrupt (MSIE, TBDIV)
only for timeouts and hooks; both VIA timers the program's.

**What it blocks:** S3 (the process record) and the helpers' design later.

### D9. OODOS's own languages ###

**Missing from the list; found while reading.** OODOS 1.x is all ca65 assembly; the ROM is ca65; OOFS and the CP/M
driver are C. The options: (a) OODOS 2.x all in assembly but OOFS; (b) **a mixed kernel:** assembly for the entry,
the interrupt stubs, the box and the hot paths of drivers; C for the file systems, the cache, the loader, the
allocator, the shell; (c) all C but a thin entry.

**Recommendation: (b),** with the assembly in the chosen compiler's assembler (vasm for vbcc), since neither
compiler's linker takes ca65's objects ([D2](#d2-the-c-compiler-and-the-c-abi)). The OO-2's register map is
ca65's `backplane.inc` (roadmap E2); a generated copy in the other assembler's syntax (and a C header) is made by a
script and checked, as 1.x's `oodos.h` is made from `oodos.inc`.

**What it blocks:** S1's build, S2 on.

### D10. GW-BASIC, OOLIB and OOUI on 2.x ###

**Missing from the list as such; the roadmap has GW-BASIC as E5 ("carry, rework or retire").** fs.md assumes
GW-BASIC's disk I/O uses 2.x's file API, which means a native GW-BASIC. OOLIB and OOUI are 1.x libraries built on the
OO-1's windows and video card.

**Recommendation:** decide after the shell (S8), not now: none of it blocks E1. For the interface, reserve the groups
now: **devices** (video surfaces and the aperture's contract, sound with function 82's records as the native form,
input events, timing, serial), so that OOLIB's services have a 2.x home. A native OOLIB (a linked graphics library
drawing into surfaces, 13b's contract) and OOUI's 2.x form are their own designs; GW-BASIC's native port waits for
them.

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

**Missing from the list.** A freeze needs a scope. **Recommendation:** OODOS 2.0 is S0-S11 below: the shell, OOFS and
CP/M volumes, native programs, the 1.x box with sound and input, and the device groups' first forms; the Finder,
OOUI, GW-BASIC native and helpers are 2.x additions after it.

### D14. A native compiler on the OO-2 ###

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
(the port, here S2-S12), E4 (the tests, here S0) and E5 (GW-BASIC, D10).

| Stage | What | Tested by | Needs |
|---|---|---|---|
| **S0** | **The rig and the register map.** oodos takes ooe-6502's test API (D11) and the OO-2's register map from oo-2 (roadmap E2: `oo2/` beside `oo1/`, with a MANIFEST of the commit). A first test boots kit `oo2/0.5` to its monitor from oodos's tree. | the rig: the banner on COM1, the monitor's prompt | D11 |
| **S1** | **The toolchain trial.** The compiler(s) in the build container; liboofs and a C smoke test compiled for the 65C816 (both candidates, D2); loaded by `write_physical` and run by the monitor's `C`, results on COM1. Reports each module's code size, the stack's depth, and a 4 KB node insert's cycles. Also two cheap checks for the native compiler (D14): vbcc's own source compiled with its 65C816 back end (its code size, and whether its constant arithmetic needs 64-bit integers the back end lacks), and vbcc's licence terms for a port read. Ends with the compiler confirmed or a note to the owner. | the rig; a RAM device in RAM, OOFS's own mkfs and lookups run on the emulator, compared byte for byte with the host's | D2, D9 |
| S2 | **The boot.** The ROM's boot step (oo-2's side), `BOOT.BIN`, the boot record, OODOS's kernel image: native mode, the system area, the IVBASE table and stubs, its own console on COM1 and the video card's text surface, a banner. | a test card made by `make_card`'s successor; the banner on COM1 and `screen_text` | D7, D3 (bank 0), D9 |
| S3 | **Interrupts, time and memory.** The dispatcher, the tick and the mirror, the allocator with owners and the bank 0 pool, the process record. | host tests of the allocator; on the emulator, the tick's count and a fault-injected spurious IRQ | D5, D8, D3 |
| S4 | **The system call and the console.** `OS_CALL`, group 0 (versions, exit), the console group; the C wrappers; a native test program placed by `write_physical` and started by OODOS. The 2.x books begin. | the program's output; a bad function number's `E_NOFUNC` | D1, D12 |
| S5 | **Block devices and the cache.** The SD driver (DMA, the word port, units), the sector cache, barriers. | images by `insert_sd`; the SD fault hooks (a read error, DATAW swapped) | D5 |
| S6 | **OOFS mounted.** liboofs over the cache; volumes; the file group (open, read, write, close, seek, truncate, readdir, info, rename, delete, folders, the attribute stream). Read-only first, then read-write. | oofs's golden images read; the model test's sequences run volume for volume against the host library; `fsck.oofs` on the image after each run | S5, D1 |
| S7 | **The loader and `.816`.** The format's tool, the loader, a program run from a path, its memory freed at its end. | programs with two code segments and cross-bank data; a refused bad header | D3 |
| S8 | **The shell.** Boot to the prompt; built-ins; programs and bundles by name; `SYSTEM:`. | typed commands through `type_usb`, their output by `screen_text` | D6 |
| S9 | **The CP/M driver.** CP/M mounts by user area, MOUNT, the formats from `diskdefs`. | images made by cpmtools, and 1.x's test cards, read and written; cpmtools' `fsck.cpm` after | fs.md's proposals on CP/M (to decide with it) |
| S10 | **The 1.x box, first.** Emulation mode in bank 0, the BDOS's console and file functions over CP/M mounts, 50, 51-58, 72, 74, 75, 77, 78; SYSRO and ABORT on. | 1.x's own `docs/examples` programs run in the box with their expected output; a write to `$F800` ends its program | D4 |
| S11 | **The box, second.** 80, 81, 82, 83's moves, 85, the event areas and hooks; FARCALL's cache, measured on GW-BASIC 1.x; `.PRL`s, RSXs, 59 and 60; IOVIEW if oo-2 has answered. | 1.x's sound and input tests carried; GW-BASIC 1.x's text programs | D4 |
| S8b | **A native compiler (D14).** A hosted C library for 2.x programs (stdio over the file group, `malloc` over the allocator, `argv`, `exit`, time); vbcc, vasm and vlink built for the 65C816 by the cross-compiler, large code model across banks; then vbcc compiling a test program, and itself, on the OO-2. Not on 2.0's critical path. | the C library's own tests; programs compiled natively and by the cross-compiler, run with the same output; vbcc rebuilt natively | S1's two checks clean; S8; the licence's answer |
| S12 | **The device groups.** Video surfaces, sound with 82's records, input events and timing for native programs. Then 2.0's freeze (D13). | the protocol cards' calls in the test API | D10 |

**What can start once the owner answers:** **S0** at once (it needs D11 alone), and **S1** as soon as D2 and D9 are
answered; S1's result is also the check on D2. S2 needs oo-2's ROM boot step, so D7 should be raised with oo-2 when
it is answered.

## Contradictions and loose ends in the records ##

Found while reading for this; none is changed here.

1. **IOVIEW exposes the OO-2's bridge and DMA controller to 1.x programs** at the OO-1's addresses, where the OO-2's
   registers are different (`$C681` is IVBASEH, `$C683` EMUCTL, `$C685` MODE). oo-2's `design.md` describes IOVIEW
   as covering all sixteen modules and doesn't note it. Raised in [D4](#d4-the-1x-box) as a question for oo-2.
2. **1.0's freeze covers OOLIB's W1 contract and function 83's video operations,** which the 1.x box can't keep on
   the OO-2; the kickoff's 12 reads as if every 1.x `.COM` runs. Not a contradiction in the records, but the promise
   is narrower than it reads: named in D4 for the owner.
3. **oolib.md's hardware table still says "Timer 1 is OODOS's system tick; timer 2 is the program's",** while
   AGENTS.md (the owner, 2026-11-21) gives timer 1 to the program, polled, since OODOS 0.16 moved the tick to the
   bridge. oolib.md's early sections are the 2026-10-30 draft and weren't updated.
4. **The kickoff's 18 mounts NFS "as an OODOS drive (OODOS 2.x's drive layer)",** while fs.md (2026-11-29) says
   drive letters aren't 2.x's ideas: the system has volumes. A wording slip in the kickoff, read here as "a volume".
5. **Roadmap E3 says "port the BIOS/BDOS/OOLIB/OOUI layers to the OO-2",** written before fs.md's 2026-11-29
   decision of no FCBs; 2.x is a new system with a 1.x box, not a port of 1.x's layers.
6. **Bank 0's system area is described as holding "the native stack and direct page while a 1.x program runs"**
   (oo-2 `design.md`, "Bank 0"), in under 2 KB with the vectors and the IRQ table; OODOS's C (OOFS at up to 256 bytes
   a function) may need more. D3 proposes `$C000-$C7FF` for the kernel's stack in the box, which works only with
   IOVIEW off (D4), so the two answers depend on each other.
7. **The kickoff's 12 names `.COM` programs only;** 1.0's freeze also covers `.PRL`s, RSXs and overlays. D4 keeps
   them in a later box stage; the owner may prefer to drop them.
8. **bios.md's jump table convention** (8-bit registers) differs from what D1 recommends for OODOS (16-bit). Not a
   conflict (they are two interfaces), but a program that calls both changes widths between them.
