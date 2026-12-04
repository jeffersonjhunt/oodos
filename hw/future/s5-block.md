# Stage S5: block devices and the cache #

What stage S5 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s5-block` (2026-12-04; the owner
said to start it that day). It builds on S2-S4 ([s2-boot.md](s2-boot.md), [s3-irq-mem.md](s3-irq-mem.md),
[s4-oscall.md](s4-oscall.md)) and follows D5 (drivers, DMA and the sector cache), D3 (memory) and D1 (the errors),
with [fs.md](fs.md)'s cache and barriers. Each choice D1-D14 didn't settle is marked **PROPOSED**, with a
recommendation; they are gathered at the end.

**The short version.**

- **The SD card's driver** (`sd.s`), D5's register driver: units 0 (the whole card) and 1-7 (FAT image files the
  card mounts); N sectors at a 32-bit LBA by DMA channel 0, a word a grant through DATA where the card's word port
  works (checked, not trusted), else a byte; FLUSH, MOUNT, UNMOUNT, IDENTIFY. Transfers polled with 1 s timeouts on
  the millisecond mirror; a card put in or taken out comes by interrupt (ID 7).
- **The sector cache** (`blk.s`): 512 sectors (256 KB) in DMA-only memory, the RAM under the top megabyte, through a
  new allocator for it (`mem.s`'s `dm_`, S3's P11); least recently used, write-back; every sector moved by DMA,
  never by the CPU.
- **Barriers:** per unit, every dirty sector written (in runs), then the card's FLUSH; a failure leaves the unit
  "owed", and its next write or eviction retries the barrier first. A flush is a barrier on every unit, at a
  program's end and before leaving to the ROM's monitor.
- **The block interface:** `blk_read`, `blk_write`, `blk_barrier`, `blk_flush`, `blk_info`, `blk_mount`,
  `blk_unmount`, inside the kernel by `JSR`, and the same as far entries (`bkf_*`, `JSL`) for S6's C. The drivers
  behind it by a table each (`BD_`).
- **No program calls.** Four error codes added after 8, for S6's file group to return: `E_IO`, `E_NOMEDIA`,
  `E_WPROT`, `E_CHANGED`.
- **Still all assembly;** the C bridge for S6 proposed below (S4's P14).
- **Tests:** `test_oo2_blk` (twelve cases on the emulator, one a seeded random run against a model),
  `test_oo2_mem`'s DMA-only allocator, S3's handler table with the SD card's.

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/sd.s` | the SD card's driver: `sd_init`, `sd_irq`, `sd_ident` (and the word port's check), `sd_read`, `sd_write`, `sd_flush`, `sd_mount`, `sd_unmount`, `sd_take_change`; its unit records (`sd_secs`, `sd_uf`) |
| `oodos2/kernel/blk.s` | the block layer: the calls, the cache's index and policy, the barrier (`bc_sync`), the card change (`bc_change`, `blk_idle`), the device table (`bd_call`), `k_copy` (DMA channel 3, memory to memory), the far entries (`bkf_*`), the banner's two lines |
| `oodos2/kernel/mem.s` | DMA-only memory: `dm_init`, `dm_probe`, `dm_alloc`, `dm_free`, `dm_free_owner`, `dm_avail`; `k_owner_free` frees it too |
| `oodos2/kernel/boot.s` | `blk_init` after interrupts go on; the banner's cache and SD lines; `blk_idle` in the idle loop |
| `oodos2/kernel/oscall.s` | `k_errmap` to the new codes; `k_flush` at a program's end and before the ROM's monitor |
| `oodos2/kernel/kernel.inc` | `OS_BUILD` 4; `K_E_IO` to `K_E_CHANGED`; the request (`BR_`), the cache's and DMA-only memory's sizes, the device table (`BD_`), the SD names `oo2/backplane.inc` lacks (`K_SD_`) |
| `oodos2/include/os.inc`, `os.h` | `E_IO` 9, `E_NOMEDIA` 10, `E_WPROT` 11, `E_CHANGED` 12 (`tools/os_names.py` holds the two together) |
| `docs/oodos2-programmers-guide/01-the-system-call.md` | the four codes in the errors table |
| `test/oo2/progs/blkt.s`, `test_oo2_blk.cpp` | S5's program (the block calls for the test) and its cases; `CMakeLists.txt`'s second card (`BOOT.BIN` and `DISK.IMG`) |

`BOOT.BIN` is 13.3 KB; the kernel's BSS (in bank 1, not in the file) about 15 KB, 7.5 KB of
it the cache's index.

## The SD driver ##

**Start-up.** `sd_init` (from `blk_init`) checks the card module's ID (`$72`, revision 2, the OO-2's; anything else
is no SD driver), registers `sd_irq` for ID 7 on S3's dispatcher with the handlers' direct page, clears the card's
pending causes, enables only "a card put in or taken out" (ISR bit 1), and identifies the card.

**Identifying** (`sd_ident`): the card started up (READY, about 50 ms after it goes in; 1 s at most), IDENTIFY's
sector read by the CPU through DATA: unit 0's size and write-protect switch, and units 1-7 from its table (mounted,
read-only, sectors). Then **the word port** (PROPOSED, P2): IDENTIFY's flag says DATAW and word grants work; the
driver reads IDENTIFY a second time by DMA with WIDE and compares. The two differ if the lanes are swapped (bytes 4
and 5 are the card's type, 1-3, and its flags with bit 2 set, so they always differ), and then the driver moves
bytes (`sd_wide` 0) and says so (`sd_swapped`, the banner's "its word port disagrees with DATA"). It runs at boot
and at the first block call after every card change: the only times the card is new.

**A transfer** (`sd_xfer`, PROPOSED, P1): channel 0 armed for the first sector (demand mode, in or out; `CARD` the
card's module, with WIDE as `sd_wide` says); UNIT, LBA, COUNT and CMD written; then CTRL's DMA bit, so the card's
/DREQ follows its buffers. Each sector ends at the channel's terminal count, and the channel is armed again for the
next sector's address: a run's sectors needn't be together in memory, which the cache's slots aren't. After the
last, the card idle and ERR checked. Every wait gives up after 1 s on the mirror (`k_ms_start`, `k_ms_late`); a
failed command (ERR) ends the wait at once and the channel is aborted. A wait that runs out resets the card
(CTRL's RESET) and says `K_E_IO`.

**Errors** (`sd_failed`): the card's ERROR in the kernel's codes: no card `K_E_NOMEDIA`; range `K_E_BADARG`;
write-protected `K_E_WPROT`; no such unit, or a file not found, `K_E_NOTFOUND`; CRC, a time-out, no FAT volume and
the rest `K_E_IO`. `k_oserr` maps them on to D1's set.

**A card put in or taken out:** `sd_irq` clears the cause and sets `sd_chg`. The block layer takes it at its next
call (or the idle loop's `blk_idle`): every slot of the SD card's units dropped, a dirty one counted lost
(`bc_lost`), no unit owed, and each unit's next call returns `K_E_CHANGED` once; then the card is identified
afresh. The idle loop says "OODOS: the SD card was changed: its cache dropped" (and how many unwritten sectors were
lost). The card itself unmounts units 1-7 when it goes, so they must be mounted again.

**Mount and unmount:** MOUNT's sector (the unit, the read-only flag, the path) written by the CPU through DATA;
then the card identified again for the unit's size. Unmounting writes the unit's dirty sectors first and drops its
slots.

## The cache ##

**Where** (PROPOSED, P3): `BC_SLOTS` 512 sectors, 256 KB, as D5 sized it, all in DMA-only memory (64 units of 4 KB
from `dm_alloc`, owner `OWN_KERNEL`); in the CPU's RAM (1,024 pages from the page allocator, on a bank boundary)
only if that memory isn't there. D5 said "the CPU's RAM for the hot part": S5 has no hot part, because nothing
reads a slot with the CPU. Every consumer gets a copy (OOFS's callbacks take a buffer; so will CP/M's driver), and
every copy is DMA (`k_copy`, channel 3, words where the two addresses' parities agree). The index is in bank 1:
seven words a slot (its LBA, unit, flags, hash chain, and its two neighbours in the recency list) and 256 hash
chains (the LBA's low byte with the unit), about 7.5 KB.

**DMA-only memory** (S3's P11): `dm_` in `mem.s`, the bank 0 pool's form: 256 units of 4 KB over `$F00000-$FFFFFF`,
an owner byte a unit and a length at a run's first, first fit. `dm_probe` finds whether the RAM is there by writing
a word by DMA (/TOPRAM) to its first and last units and reading them back, since the boot record counts only the
CPU's RAM. A program's end frees its units with the rest (`k_owner_free`), though no call gives it any yet.

**Policy:**

- **A read** takes each sector from its slot (a hit moves it to the front of the list). A run of sectors not cached
  (up to `BLK_RUN`, 16, and the request's end) is read from the card in one command into slots taken for it, then
  cached and copied out. A failed read caches none of them.
- **A write** goes into the sector's slot (or a slot taken for it), marked dirty; nothing goes to the card.
- **Taking a slot** takes the list's tail, the least recently used. A dirty tail is written first, alone; if that
  fails the write (or read) that needed the slot fails, and the tail stays dirty, moved to the front so the next try
  takes another.
- **Dirty sectors reach the card** at a barrier, a flush, or their slot's eviction; never by time (PROPOSED, P4).

**The barrier** (`blk_barrier`, `bc_sync`, PROPOSED, P5): for one unit, every dirty slot written, in runs of
consecutive LBAs (up to 16 a command; passes repeat until nothing of the unit is dirty), then the card's FLUSH, and
only then does the call return. So every write before the barrier is on the card, durable, before any write after
it can be: a later write stays in the cache until its own barrier, a flush or its eviction. That is OOFS's
`barrier` ("returns when every write before it is durable") and fs.md's ordered writes. If any of it fails, the
unwritten slots stay dirty (1.x's rule) and the unit is **owed**: before its next write or the eviction of one of
its dirty slots, the barrier is tried again whole, so no later write can reach the card ahead of an earlier one.
**A flush** (`blk_flush`) is a barrier on every unit with something dirty or written since its last FLUSH; it is
run at every program's end (`prog_end`) and before a second Break leaves to the ROM's monitor (`brk_idle`), and a
failure is said on the console.

## The block interface ##

Inside the kernel: `JSR` in bank 1, A 8 bits, X and Y 16, D `OS_DP`, the data bank the kernel's, X a request in
bank 1; carry clear, or carry set and a `K_E_` code in A. The main line only (never an interrupt handler), no
re-entry; interrupts are left as they are.

The request (`BR_`, 16 bytes): `+0` the unit, `+1` flags (`BRF_TOP`: the buffer is in DMA-only memory; `BRF_RO`:
mount read-only, or `blk_info`'s answer), `+2` the LBA (32 bits; `blk_info`'s answer, the unit's sectors), `+6` the
count (1-128), `+8` the buffer (24 bits; for `blk_mount`, the path), `+11-15` 0.

| Call | What |
|---|---|
| `blk_read` | the count's sectors from the LBA into the buffer |
| `blk_write` | the same, from the buffer, written back |
| `blk_barrier` | the unit's writes on the card, durable, then back |
| `blk_flush` | every unit's, as a barrier each |
| `blk_info` | the unit's sectors, and `BRF_RO` if it is read-only |
| `blk_mount` | unit 1-7 the FAT file at the buffer (`BRF_RO` read-only); one mounted there already replaced |
| `blk_unmount` | unit 1-7 detached, its dirty sectors written first |

Errors: `K_E_BADARG` (a unit past 7, a count of 0 or over 128, sectors past the unit's end, unit 0 to mount),
`K_E_NOTFOUND` (a unit not mounted, a file not there), `K_E_NOMEDIA`, `K_E_IO`, `K_E_WPROT`, `K_E_CHANGED`,
`K_E_NOMEM` (no memory for the cache at all).

**The far entries** (`bkf_info`, `bkf_read`, `bkf_write`, `bkf_barrier`, `bkf_flush`, `bkf_mount`, `bkf_unmount`)
are the same calls for code in another bank: `JSL`, A, X and Y 16 bits, A and Y the request's 24-bit address (as
`OS_CALL` takes a block), any D and data bank; back by `RTL` with carry and A (0, or the code), the request copied
back, D, the data bank and the interrupt flag as they were. They are what S6's C calls (`struct oofs_dev`'s
`read`, `write` and `barrier` are thin wrappers over them).

**The device table** (`BD_`): the block layer reaches its driver only through `bd_call`, a table of the driver's
entries (read, write, flush, identify, change, mount, unmount) and the unit records the driver fills (sectors and
flags). The SD card is device 0, units 0-7; a second block device (a SATA card) is a second table and units 8-15.
S9's CP/M driver and S6's OOFS sit on the block calls, not on a driver, so neither cares which.

## Program calls and error codes ##

**No program calls in S5** (PROPOSED, P7). D1's programs' interface is files (S6's group `$03`), and D5 says
programs never touch the controllers; nothing in the plan gives a program raw sectors before then. The tests reach
the block layer through the far entries instead (below), which are the interface S6 needs anyway.

**Four error codes** (PROPOSED, P8), in `os.inc`, `os.h` and the book's table, though no call returns them yet,
so S6's mapping has them: `E_IO` 9 (a device failed), `E_NOMEDIA` 10 (no card), `E_WPROT` 11 (write-protected or
read-only), `E_CHANGED` 12 (the card was changed; what was cached is gone).

## C in the kernel (PROPOSED, P9) ##

S5 stays in ca65: a driver is register and DMA work on the I/O path, and nothing in it is worth C's cost. S6 is the
first C (liboofs), and it can't go in `BOOT.BIN`: the ROM loads 64 KB at most, and S1 measured liboofs at 124 KB of
code under vbcc `-O0`. **The bridge, for S6:**

1. **A second image,** `OOFS.BIN` (liboofs, S6's glue and vbcc's runtime), linked by vlink at a fixed address
   (bank 3 and up, a whole number of banks), with a table of entries at its start (`init`, `mount`, the file
   group's handlers).
2. **Loaded by the kernel** at boot through the new block layer: the card's FAT root read by the kernel itself, or
   (simpler) the file mounted as a unit by the card's MOUNT and read in by `blk_read`, its banks held by the page
   allocator (`OWN_KERNEL`, or `OWN_FIXED`).
3. **Called through a shim** in the kernel: `JSL` to an entry with the C calling convention (vbcc's: arguments on
   the stack, the result in its registers), the shim setting vbcc's direct page (its 80 bytes of pseudo-registers,
   a page of the bank 0 pool the kernel holds) and the image's data bank, on the kernel's stack (S4's 8 KB, P12);
   `dpcall.py` applies to the image as to a program.
4. **C calls the kernel back** through the far entries: `struct oofs_dev`'s callbacks are C functions that call
   `bkf_read`, `bkf_write` and `bkf_barrier` (a few lines of assembly in the image's runtime, as `oodos2/lib`'s
   `os_call` is).

*Recommendation:* this; S2's P9 (ca65 for the kernel) stands.

## The tests ##

**`test_oo2_blk`,** on the emulator, kit `oo2/0.8`, booted as S2's test boots (`kernel_rig.h`, a new `Boot`
taking a media), from a second test card (`BOOT.BIN` and `DISK.IMG`, 256 KB of a pattern) held in a `MemoryMedia`
that logs each sector written and each FLUSH, in order: what the card saw. `progs/blkt.s`, started by ^R, loops
making the block call the test names through the far entries (their addresses patched in from `BOOT.lbl`).

| Case | What it holds |
|---|---|
| the banner says where the cache is and what the SD card holds | "Cache: n sectors (n/2 KB), in the RAM under the top megabyte" (n read from `bc_n`); the card's sectors as the image's; "DMA by words" |
| reads of the whole card match its image in multi-sector commands, and a hit never reaches the card | 2,048 sectors and the last 128, against the image; commands between a sixteenth and an eighth of the sectors; the last read again into DMA-only memory (`BRF_TOP`) with no command; `blk_info`'s size; a unit past 7, a count of 0, a range past the end refused |
| a read error is said and nothing of its run is cached | `fault_sd_read` on the run's sixth sector: `K_E_IO`; after it, its first sector and the failed one each a command, and right |
| DATAW swapped is found after a card change and the driver moves bytes | words at boot; `fault_sd_dataw_swapped`, the card out and in: `K_E_CHANGED` once, then `sd_wide` 0 and `sd_swapped` 1, a read right and a write and barrier right on the card |
| a card change is said once, the cache dropped, and the new card read | a cached read, a dirty write, a new card with those sectors changed: `K_E_CHANGED`, then the new card's bytes; `bc_lost` up by the three; nothing written to the new card |
| the idle loop says a card change | the card out at idle: the line |
| writes are held until a barrier, which puts them on the card before its flush | 40 sectors written: nothing on the card, read back from the cache; the barrier: all 40 on the card, the log ending in a FLUSH, in fewer commands than half the sectors; an empty barrier writes nothing |
| no write after a barrier reaches the card before one before it | three epochs, each sector tagged with its epoch, the second larger than the cache: every write of epoch e comes after exactly e - 1 FLUSHes |
| a program's end flushes the cache | dirty sectors, the program's exit: on the card, the log ending in a FLUSH |
| under pressure the least recently used goes first, and a dirty one is written as it goes | `bc_n` + 16 sectors read: the newest a hit, the oldest a command; `bc_n` + 32 written with no barrier: the oldest on the card already, no FLUSH; the flush: all of it |
| an image file mounted as a unit is read and written where the file is | `DISK.IMG` as unit 2: its size, its bytes, a write and barrier landing at the file's place in the card; read-only as unit 3: `K_E_WPROT`; unmounted: `K_E_NOTFOUND`; a missing file `K_E_NOTFOUND`; unit 0 `K_E_BADARG` |
| a random run of reads, writes and barriers agrees with a model | 300 operations over 2,048 sectors, seeded (`OODOS_SEED` repeats one): every read against the model, the card against it after each barrier and flush, the epochs in order in the log |

**S3's suites:** the handler table now has ID 7 claimed by `sd_irq`; `test_oo2_mem` gains the DMA-only allocator
(runs, first fit, freed by run and by owner, `k_owner_free`) and the new codes in `k_oserr`. **S2's and S4's:** the
title's build 4.

**Proportional:** no mutants; no sizes or cycles pinned. The cache's size is read from the kernel, the card's from
the image, the error codes are `kernel.inc`'s; the command counts are bounds that hold for any run length from 8 to
16 and fail for a command a sector.

## What D1-D14 didn't settle (PROPOSED) ##

1. **P1. Transfers polled, 1 s timeouts; only the card change by interrupt.** A block call waits for its transfer
   anyway, so a completion interrupt would only add a handler, and the mirror gives the timeout. *Recommendation:*
   as built; when processes can wait (S7 and on), the completion interrupt (ISR bit 0) lets another run meanwhile.
2. **P2. The word port checked by IDENTIFY read twice,** at boot and after each card change; bytes if they differ.
   *Recommendation:* as built.
3. **P3. The whole cache in DMA-only memory** (CPU RAM only if it isn't there), D5's "hot part in the CPU's RAM"
   left out, since nothing reads a slot with the CPU. *Recommendation:* as built; if S6 measures that liboofs
   re-reads upper tree nodes (D5's last point), keep those in a small CPU-RAM area of OOFS's own.
4. **P4. No write-back by time:** dirty sectors wait for a barrier, a flush, an eviction, a program's end or the
   ROM's monitor. OOFS barriers its own transactions, so nothing it relies on waits. *Recommendation:* as built;
   S8's shell flushes at its prompt.
5. **P5. The barrier per unit; owed on failure.** *Recommendation:* as built. (A `K_E_WPROT` failure now drops the
   unit's dirty sectors instead and makes it read-only: [s-rtc.md](s-rtc.md#write-protect-under-cached-writes).)
6. **P6. A card change drops the SD card's whole cache and says `K_E_CHANGED` once per unit;** dirty sectors are
   lost and counted. *Recommendation:* as built; S6 turns `E_CHANGED` into the volume's unmount.
7. **P7. No program calls.** *Recommendation:* none until S6's files; later, a raw block group among the devices'
   (`$10` on) for privileged tools (a native mkfs or fsck), mapping errors by `k_oserr`.
8. **P8. Error codes 9-12** (`E_IO`, `E_NOMEDIA`, `E_WPROT`, `E_CHANGED`) now. *Recommendation:* as built.
9. **P9. The kernel stays in ca65; S6's C a second image** loaded from the card and called through a shim (above).
   *Recommendation:* as described.
10. **P10. Runs of 16 sectors a command** (`BLK_RUN`). The card's first sector costs 100 µs and each next 25 µs, so
    16 reaches 84% of its stream rate. *Recommendation:* as built.
11. **P11. The request's count is 128 sectors at most** (64 KB, one DMA count). *Recommendation:* as built.
12. **P12. The device table and units by eight.** *Recommendation:* as built; a SATA card is device 1.

## For other repositories ##

- **oo-2** (`backplane.inc`): names the S5 driver had to make itself (`kernel.inc`'s `K_SD_`): the WRITE (`$30`),
  FLUSH (`$E7`) and UNMOUNT (`$A1`) commands, STATUS's WP bit (`$10`), IEN/ISR's bits (done `$01`, card `$02`), the
  ERROR codes past `SD_NOT_FOUND` and `SD_NO_FAT` (1 no card, 2 range, 3 CRC, 4 time-out, 5 write-protected, 6 unit,
  7 command), and IDENTIFY's offsets (size, flags, the unit table at `$40`, 32 bytes an entry). Proposed for its
  next register map.
- **ooe-6502:** nothing was missing. A wish: `SdCard` (or the test API) counting sectors moved and FLUSHes, so a test
  needn't wrap the media to see them.

## What S6 needs to know ##

- **The calls:** `blk_*` from assembly in bank 1, `bkf_*` from C (above); a request of 16 bytes; 128 sectors a
  call at most. `blk_barrier` is OOFS's `barrier`; `blk_info` gives `sectors`.
- **Units:** an OOFS volume is a unit: 0 the raw card, 1-7 image files mounted by `blk_mount` (the card forgets
  them when it is changed; mount again after `K_E_CHANGED`).
- **Errors:** `K_E_` codes; `k_oserr` maps them, and `E_IO`-`E_CHANGED` are ready for the file group.
- **Interrupts and time:** the block calls poll; a call can take a second before `K_E_IO`; Break is pending through
  it. They never run in an interrupt handler.
- **Memory:** DMA-only memory has an allocator now (`dm_alloc`): buffers that only DMA touches (a big read-ahead,
  OOFS's node buffers if they go by copies) can live there; a program never gets a pointer into it (D3).
- **C:** the bridge above. The kernel's stack is 8 KB (S4's P12); liboofs measured 581 bytes deep in S1.
- **Tests:** `test_oo2_blk`'s `Blk` boots a logging card and runs `blkt.s`; S6's tests can boot an OOFS image the
  same way and compare it, after a flush, with what liboofs on the host makes.
