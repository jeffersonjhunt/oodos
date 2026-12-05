# Stage S2: the boot #

What stage S2 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s2-boot` (2026-12-04; the owner's
"as recommended" started it). The ROM's side is oo-2's BIOS 0.7 (oo-2 `79c6233`, its `hw/bios.md`, "The OS boot"),
which loads `BOOT.BIN` from the SD card's FAT root at `$010000` and calls it with a pointer to the boot record. This
stage is OODOS's side: the kernel that the call reaches, which takes the machine, starts its console and prints a
banner. Each choice D1-D14 didn't settle is marked **PROPOSED**, with a recommendation; they are gathered at the end.

**The short version.** `BOOT.BIN` is the kernel, a ca65 image of under 5 KB that stays in bank `$01` where the ROM
put it. It reads and checks the boot record, copies what it needs, takes the machine (interrupts off, every card's
interrupt off, its own stack, bank 0's system area copied in, its IVBASE table live, interrupts on), starts COM1 and
the video card's text layer, prints its banner with the ROM's version, the RAM and the card table, and idles,
echoing COM1. A spurious IRQ is counted; any other interrupt it has no driver for, and BRK, COP, ABORT and NMI, are
reported and halt the machine. A record it can't read is refused with a message, back to the ROM. Five cases on the
emulator's kit `oo2/0.7` hold it, booting a card `tools/mkcard.py` makes.

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/` | the kernel: `kernel.inc` (the layout and the names), `sysarea.s` (bank 0's system area), `boot.s` (the start, the record, the take-over, the banner, the idle loop, the fault report), `console.s` (COM1, the screen, the timeouts), `kernel.cfg`, a `Makefile` (`make BUILD=dir`: `BOOT.BIN`, `BOOT.lbl`, `BOOT.map`) |
| `oo2/bios.inc` | the ROM's `bios.inc`, carried whole by `tools/oo2_refresh.py` for the boot record's names (`RB_`, `RC_`, `RBF_`, `RCF_`) and its width macros; `oo2/` refreshed to oo-2 `79c6233` |
| `tools/mkcard.py` | the test card: FAT16 over the whole card with files in its root (below) |
| `test/oo2/test_oo2_boot.cpp` | S2's tests; `test/oo2/CMakeLists.txt` builds the kernel and the card first, and now boots kit `oo2/0.7` with the test API at 0.10.0 or later |
| `tools/check.sh` | its build step makes `BOOT.BIN` too (ld65's warnings fatal) |

## The image ##

`BOOT.BIN` is the kernel itself (**PROPOSED, P1**). D7 left open whether `BOOT.BIN` is the system or a loader for
it; the ROM loads 1 byte to 64 KB into bank `$01` and calls its first byte. S2's kernel is far under that, so the
simplest form that fits D7 is the kernel as the file, with no reader of its own. The file, as `kernel.cfg` links it:

| In the file | At | What |
|---|---|---|
| +0 | `$010000` | `JML start`: the ROM's call lands here |
| +4 | `$010004` | the system area's image, 2 KB, linked at its bank 0 addresses `$00F800-$00FFFF`; the kernel copies it into bank 0 |
| +`$804` | `$010804` | the kernel's code and read-only data; its BSS follows in bank 1 (not in the file, zeroed at the start) |

The kernel stays in bank `$01` and runs with the data bank `$01`, so its own code and data are reached by absolute
addresses and everything else by long ones (**PROPOSED, P2**).

## What the kernel does at start-up, in order ##

The ROM's call: native mode, A, X and Y 16 bits, A the record's low word and Y its bank, X 0, D 0, the data bank
`$01`, interrupts on with the ROM's handlers live, the ROM's stack at `$00FF7F`.

1. **The BSS zeroed** (bank 1 RAM the file didn't cover), with D still 0: until it takes the machine the kernel's
   direct page is the pool's first page, `$000000`, which the ROM leaves alone.
2. **The record checked** through the pointer it was given, never `$00F000` assumed: `RB_LEN` at least the header
   (`$20`); `RB_VER` at least 1 (`>=`, never `=`); `RB_CARDSZ` at least an entry's version 1 size (`$28`);
   `RB_NCARDS` at most 15; `RB_CARDS` past the header; and the table's end inside `RB_LEN`. A record that fails is
   **refused** (**PROPOSED, P7**): the kernel says why on the ROM's console (through `BIOS_PUTC` and
   `BIOS_PUTHEX`, `SEP #$30` first), "OODOS: the boot record is refused: its version is older than 1 (length $0188,
   version $0000)", and returns by `RTL` with nothing taken; the ROM says "boot: BOOT.BIN came back" and starts its
   monitor.
3. **The record copied** into bank 1: the header's first `$20` bytes, and each entry's first `$28` bytes, stepped by
   `RB_CARDSZ` and found from `RB_CARDS`, so a later version's longer header or entries read the same. The record is
   advice (D7): the kernel checks each card it uses on the bus again.
4. **The machine taken:**
   - `SEI`;
   - every card's interrupt enable off: COM1's and COM2's IER, the VIA's IER, the USB card's IEN (its ISR cleared),
     the SD card's, the Console card's, DMA's IEN; the timebase's tick (TBCTL's MSIE) and the millisecond mirror
     (MIRCTL) off; every DMA channel stopped and its terminal count cleared; and each protocol card in the record its
     DP_IEN. A register card is written whether or not it is fitted (an empty module drops the write). The USB
     keyboard's Pause/Break stays routed to NMI, as the ROM set it;
   - its own stack, `$00F7FF` down (the record's room, now read);
   - the system area's 2 KB image copied into `$00F800-$00FFFF` by one `MVN`, then the data bank put back;
   - D = `$F900`, the kernel's direct page in the system area;
   - IVBASE written `$FF80`, its table;
   - `CLI`: only now can an interrupt come, and only to the kernel's table.
5. **The console** (below): COM1 set up afresh, then the video card's text layer.
6. **The banner,** on COM1 and the screen:

   ```text
   OODOS 2.0-dev build 1
   ROM: BIOS 0.7, boot record version 1
   RAM: 15360 KB
   Cards:
     module 6, ID $61: serial: COM1, COM2, LPT, VIA
     module 7, ID $72: SD card
     ...
     module 9, ID $93: video (protocol class 1, firmware 1.0, 128 x 64 KB)
     ...
   Idle: what comes in on COM1 is echoed.
   ```

   The title is D12's (`2.0-dev` with a build number, **PROPOSED, P8**); the ROM's version, the record's, the RAM
   (`RB_RAM` in KB) and each card (its module, its ID byte, the ROM's name for it, and for a protocol card its
   class, firmware and memory in 64 KB units) are the record's.
7. **Idle:** a byte on COM1 is echoed to the console, CR as CR LF. Nothing else runs: no tick, no driver.

## Bank 0 and the system area, as built ##

D3 gives bank 0 two parts: the pool, `$0000-$F7FF`, for every stack and direct page, and the system area,
`$F800-$FFFF`, for what must be at a fixed place. S2 lays them out so (**PROPOSED, P5**; `kernel.cfg` gives each part
of the system area its own room, so a part that outgrows it is the linker's error):

| Bank 0 | Size | What |
|---|---|---|
| `$0000-$EFFF` | 60 KB | the pool, free (S3's allocator shares it out); `$0000-$00FF` was the kernel's direct page while it read the record |
| `$F000-$F7FF` | 2 KB | the kernel's stack, from `$F7FF` down: the boot record's room (`$F000-$F3FF`) and the 1 KB above it, taken once the record is copied. S2 has no allocator, so this piece of the pool is fixed |
| `$F800-$F8FF` | 256 | `OS_CALL` (D1): a `JML` at `$F800`; until S4 every call returns carry set (**PROPOSED, P13**). The rest is room for its chain |
| `$F900-$F9FF` | 256 | the kernel's direct page (D3: "OODOS's direct page") |
| `$FA00-$FBFF` | 512 | the interrupt entries: code that must be in bank 0 |
| `$FC00-$FF7F` | 896 | the interrupt stack (D3, D5), from `$FF7F` down: the fault report runs on it now; S3's dispatcher will |
| `$FF80-$FFBF` | 64 | the IRQ vector table at IVBASE (its reset value): 16 `JML`s |
| `$FFC0-$FFDF` | 32 | the kernel's counters: `k_spurious` at `$FFC0`, the spurious IRQs since the boot (a word) |
| `$FFE0-$FFFF` | 32 | the vectors: native COP, BRK, ABORT, NMI and IRQ, then emulation mode's |

**The interrupt entries** (S2's stubs; D5's dispatcher is S3's):

- **Entry 15, the spurious one** (the bridge's when it polls and finds no card): the count incremented, `RTI`.
- **Entries 0-14:** a card is interrupting and S2 has no driver for any. Reported, "OODOS: an IRQ with no driver,
  from module n at bb:aaaa; halted" (the module from IRQWHO), and the machine halted. Every card's interrupt is off,
  so only a card the kernel didn't know to quiet gets here.
- **BRK, COP, ABORT, NMI** (native) and **every emulation-mode vector:** reported ("OODOS: NMI (Break) at
  bb:aaaa; halted", BRK and COP at their own address) and halted.
- **Halted** (**PROPOSED, P6**): interrupts off, the report on COM1 and the screen, COM1's transmitter let empty (a
  stopped CPU stops the time the UART keeps), then `STP`, which only a reset ends. The native IRQ vector's word names
  the spurious entry but is never read (the bridge answers that fetch); reset's is read through the boot shadow.

## The console ##

- **COM1** (**PROPOSED, P4**): the serial card's first UART, set up afresh as the ROM does (19,200 baud, 8N1, the
  FIFOs on, DTR and RTS) after its transmitter has sent what the ROM gave it, and **polled**: IER 0, no serial
  interrupt. `k_putc` waits for THRE.
- **The screen** (**PROPOSED, P3**): D7 has OODOS reset and start each card itself, and the record is advice. A full
  start of the video card needs a font, which S2 hasn't (the ROM's is in its flash, under its own licence, and its
  place there isn't an interface). So S2 starts the card but keeps the ROM's surfaces:
  1. the video card found from the record (a protocol card of class 1), then checked on the bus (its ID byte,
     DP_MAGIC, DP_CLASS) and the record's `RBF_SCREEN` (the ROM's console was up);
  2. READY waited for (1 s, on the bridge's millisecond counter);
  3. the registers the ROM's console uses read and kept (PAL, BORDER, layer 0's CONFIG, MAP, TILE and PALOFS,
     CTRL), and checked: the display and layer 0 on, 80-column text, a map handle;
  4. the card reset (DP_CTRL's RESET: the rings emptied, every register cleared, card memory and its handles kept),
     READY again, then the registers written back, CTRL last, with the scroll at 0;
  5. `MEM_HOST` of the layer's map handle through the command ring, its REPLY waited for: the text surface's aperture
     address;
  6. the surface cleared, the cursor home.

  Any step that fails is said on COM1 ("video: ...; the console is COM1's alone") and the kernel goes on without the
  screen. The screen scrolls by layer 0's VSCROLL (the row that comes to the bottom is cleared), not by copying.
  The handles the kernel uses are found (the layer's MAP), not assumed to be the ROM's 1-3.
- **Input:** COM1 only, polled. The USB keyboard's keys aren't read in S2 (its interrupt is off); its Pause/Break
  reaches the NMI entry.

## The test card ##

`tools/mkcard.py OUT NAME=PATH ...` writes what a PC would format (**PROPOSED, P11**): FAT16 over the whole card
(no partition table), 512-byte sectors, 4 KB clusters, two FATs, a 512-entry root with the label `OODOS` first, then
each file in one run of clusters under its 8.3 name; fixed time stamps, so the same files make the same bytes. It is
the successor, in oodos, of ooe-6502's C++ `fat_card::make_card` (its test sources, not the test API), written from
FAT's published layout. The OO-2's SD card reads it (its LIST and MOUNT), so the ROM finds `BOOT.BIN` there. The
tests' build makes it: `make -C oodos2/kernel`, then `mkcard.py card.img BOOT.BIN=.../BOOT.BIN`.

## The tests ##

`test/oo2/test_oo2_boot.cpp`, on ooe-6502's test API (0.10.0) and kit `oo2/0.7`, the test card in the slot:

| Case | What it holds |
|---|---|
| the ROM boots the kernel and its banner is on COM1 and the screen | the ROM's "called", then the title, the ROM's and the record's versions and "Cards:" on COM1; the same on `screen_text`, and none of the ROM's lines there (cleared); nothing said against the screen; the CPU native, in bank 1, the data bank 1, D `$F900` |
| the banner's RAM and cards are the machine's | "RAM: 15360 KB" (the standard machine's 15 MB); a card line for each module whose ID byte isn't `$FF`, in order, on COM1 and on the screen, each with its module and ID byte as the bus answers and, for a protocol card, its class, firmware and memory as its registers say; the SD card named as the ROM names it |
| COM1 is echoed and a spurious IRQ is counted and the kernel carries on | typed text echoed on COM1 and the screen; then one /IRQ that no card answers for: `k_spurious` (found by its label in `BOOT.lbl`) goes from 0 to 1, and the kernel still echoes, unhalted, in bank 1; then 30 lines more: the screen scrolls, the title off its top |
| Break is reported and the machine halts | the USB keyboard's Pause: "OODOS: NMI (Break) at 01:..." on COM1 and the screen, then `STP` |
| a record too short, too old, or whose table doesn't fit is refused and the ROM takes back | stopped at `$010000`, the record (where A and Y say) changed: `RB_LEN` `$10`; `RB_VER` 0; `RB_NCARDS` 15. Each: the refusal's reason on the console, the ROM's "came back", its monitor, and no banner |

**The spurious IRQ is injected by the test, not the API** (**PROPOSED, P12**): the test API has no call for an
/IRQ with no card behind it, so the test maps a one-byte device of its own through `session()` (module F's block,
no module ID, its IRQ wired), which pulls /IRQ once, the next time the CPU samples it with I clear. The bridge's
poll then finds no card and vectors to entry 15, as when a card lets go between /IRQ and the fetch. S3's row asks
for the same injection.

`test_oo2_monitor` (S0's) now boots `oo2/0.7` too, with its banner, and no card: the ROM says "boot: SD: no card"
and goes on to its monitor as before. The tests pin nothing incidental: no sizes, no cycle counts, no addresses but
the interfaces' (`$010000`, the system area's counter, bank 1).

## What D1-D14 didn't settle (PROPOSED) ##

1. **P1. `BOOT.BIN` is the kernel.** The ROM loads up to a bank; the kernel is far under it. *Recommendation:* as
   built until the kernel nears 64 KB or OODOS mounts its system volume (S6); then `BOOT.BIN` becomes a loader that
   reads `/System`'s image (D6) through the SD card's MOUNT and DMA, as the ROM reads `BOOT.BIN`, and the kernel
   proper may span banks.
2. **P2. The kernel runs in bank `$01`, where the ROM loaded it,** with the data bank `$01`. *Recommendation:* as
   built; S3's allocator marks bank 1's first 64 KB the kernel's.
3. **P3. The screen keeps the ROM's surfaces** (palette, font, text) across a reset of the card's registers. D7's
   "OODOS starts each card itself" is met for the registers and the rings, not for card memory. *Recommendation:*
   as built for now; the video class driver (S12, or sooner if S8's shell wants it) brings OODOS's own font and
   starts the card from `FREEALL`. **Done by S12b** (2026-12-04, [s12b-video.md](s12b-video.md)): the kernel starts
   the card from `FREEALL` with its own palette, font (the ROM's, carried in `BOOT.BIN` under its licence) and text.
4. **P4. COM1 polled at 19,200 baud,** no serial interrupt. *Recommendation:* as built; the serial driver with its
   interrupt and DMA channel 5 (D5) comes with S3's dispatcher or S4's console group.
5. **P5. The bank 0 layout above:** the direct page at `$F900`, the interrupt entries' 512 bytes, the interrupt stack's
   896, the counters at `$FFC0`, and the kernel's stack fixed at `$F000-$F7FF` (2 KB, in the record's room).
   *Recommendation:* as built; S3's allocator takes the kernel's stack from the pool like any other (and may make
   it larger for C, D3), and keeps the system area's parts.
6. **P6. A fault halts:** report, then `STP`. D5's Break (end the program; a second within a second to the ROM's
   monitor) and BRK (a debugger hook, else end the program) need programs, which come at S4. *Recommendation:* halt
   until S4, then D5's behaviour. See also "Leaving to the ROM" below.
7. **P7. A record the kernel can't read is refused** with its reason, by `RTL` to the ROM, which then starts its
   monitor. *Recommendation:* as built; the checks follow bios.md's rules (`>=` on the version, the table by
   `RB_CARDS`, `RB_NCARDS` and `RB_CARDSZ`).
8. **P8. The banner says "OODOS 2.0-dev build 1".** D12 asks for a build number; S2 makes it `OS_BUILD` in
   `kernel.inc`, raised by hand by each merged change to the kernel's image. *Recommendation:* as built; S4's
   function `$0000` reports the same number.
9. **P9. The kernel's assembly is ca65's, not vasm's** (D9 recommends the compiler's assembler, vasm for vbcc). S2
   has no C; `BOOT.BIN` is a flat binary; the register map and the record's names are ca65 already; and D2 names
   oocc (a cc65 fork) as the measured alternative to vbcc. A flat binary linked at a fixed place is D2's "cheap
   bridge" between linkers. *Recommendation:* keep ca65 for the kernel's assembly; when the first C comes (S3's
   allocator or S4), link the C image at a fixed address and call it through a table, or port the assembly to vasm,
   whichever D2's final answer favours.
10. **P10. 2.x's sources live under `oodos2/`** (the kernel in `oodos2/kernel/`), beside 1.x's `oodos/`.
    *Recommendation:* as built.
11. **P11. The test card is FAT16 over the whole card** (no partition table), made by `tools/mkcard.py`.
    *Recommendation:* as built; an MBR card is a flag to add when a test needs one.
12. **P12. The spurious IRQ is injected through `session()`,** a device of the test's. *Recommendation:* ask
    ooe-6502 for a test API call (a `fault_spurious_irq()`, or an /IRQ pulled by no module), which S3 needs too. **Done:** the
    test API's 0.11.0 has `spurious_irq()`, `module_irq()` and `irq_held()`, and S4's step 0 moved the tests onto them.
13. **P13. `OS_CALL` is installed but answers every call with carry set** until S4. *Recommendation:* as built.

## Leaving to the ROM: an open point for oo-2 ##

bios.md's frozen entries are how OODOS leaves: `BIOS_COLD`, `BIOS_MONITOR`, `BIOS_DIAG`, `BIOS_APPLE`. Once the
kernel has taken bank 0's system area, **`BIOS_MONITOR` isn't safe:** the ROM's `monitor_entry` resets its stack
and direct page but doesn't copy its system area's image back, so the monitor would run with OODOS's vectors and
IVBASE table, and with its own direct page overwritten (its key ring, filled by its own interrupt handlers, would
never fill). `BIOS_COLD` copies the image afresh, so it works; the diagnostics' end starts the BIOS afresh too.
S2 never leaves after the take-over (it halts), so nothing here depends on it. *Recommendation:* raise with oo-2 that
`BIOS_MONITOR` (and `BIOS_APPLE`, which uses the BIOS's direct page) copy the system area's image and set IVBASE
before they go on, so a booted system can leave by them; until then OODOS leaves by `BIOS_COLD` only.

**Answered by oo-2's BIOS 0.8** (the owner, 2026-12-04; oo-2 `63bc164`, its `hw/bios.md`, "Leaving to the ROM", and
decision 30): `BIOS_MONITOR` and `BIOS_APPLE` now copy the system area afresh, set IVBASE back, turn off the sources
the BIOS doesn't serve and set its own stack and direct page before they go on, so a booted system may leave by any
of the four entries without putting anything back. "`BIOS_COLD` only" above no longer holds from BIOS 0.8; OODOS's
guard is the ROM's version, 0.8 or later (`RB_ROMMAJ`, `RB_ROMMIN`, `>=`). The tests boot kit `oo2/0.8` since S4,
which leaves to the monitor on a second Break ([s4-oscall.md](s4-oscall.md)).

## What S3 needs to know ##

- **The IVBASE table** at `$00FF80` holds 16 `JML`s into the system area's entries at `$00FA00`. S3's dispatcher
  replaces `irq_other` (entries 0-14) with D5's stubs: save the registers 16 bits wide, the data bank and D; switch
  to the interrupt stack (`$FC00-$FF7F`, top `$FF7F`); the driver's direct page; `JSL` its handler; `RTI`. The
  spurious entry and its counter (`k_spurious`, `$00FFC0`) can stay as they are.
- **Every interrupt source is off** after the take-over (the list in step 4), the tick and the mirror among them, and
  DMA's channels idle: S3 turns on what it drives. Pause/Break still reaches the NMI entry, which halts.
- **The kernel's stack** is fixed at `$F000-$F7FF`, and its direct page is `$F900`: the allocator must hold both
  (or move the stack) before it shares out the pool `$0000-$EFFF`. The kernel's code, data and BSS are in bank `$01`
  from `$010000`.
- **The record's copy** stays in the kernel's BSS (`kr_hdr`, the header; `kr_cards`, `kr_n` entries of `$28` bytes),
  for the drivers to find their cards; the record itself is gone (its room is the stack).
- **Time** is read from the bridge's MS0 and MS1 directly (`k_ms_start`, `k_ms_late`, 1 s timeouts); S3's mirror
  (DMA channel 7, MIRCTL) can replace the reads.
- **The video card's command ring** has had one command (`MEM_HOST`, tag 1) since the kernel's reset; `console.s`
  keeps its head and tail (`vb_head`, `vb_tail`). A later driver either takes them over or resets the card again.
- **The kernel's width convention** is A 8 bits, X and Y 16 (`kernel.inc`); the stubs enter `fault` 16 bits wide.
- **Leaving to the ROM** is `BIOS_COLD` only, until oo-2 answers the point above (answered: BIOS 0.8, above).
- **Tests:** the spurious IRQ's injection is the test's own (P12); `test_oo2_boot.cpp`'s `OneIrq` is the pattern
  until the test API has a call.
