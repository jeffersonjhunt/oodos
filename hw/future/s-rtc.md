# The real-time clock, and S5's write-protect point #

What the step after [S6](s6-oofs.md) built, on branch `feat/rtc-wprot` (2026-12-04; the owner approved it that day).
It has two parts. **The first is S6's P6:** a driver for the DS3231 behind the OO-2's north bridge, the time of day
kept by S3's millisecond mirror between the clock's reads, OOFS's dates from it, and two calls in group `$00`.
**The second is S5's open point** (s6-oofs.md, "Open points"): a unit whose cached writes meet the card's
write-protect switch drops them and unmounts. Each choice D1-D14 and S1-S6 didn't settle is marked **PROPOSED**,
with a recommendation; they are gathered at the end.

**The short version.**

- **`oodos2/kernel/rtc.s`** reads the DS3231 at boot (its status first, through RTCREG `$0F`, for the oscillator's
  stop flag), keeps an **anchor** (the clock's date and time and the millisecond mirror's count when it was read),
  and gives the time as the anchor plus the mirror's milliseconds since. It reads the clock again a minute after its
  anchor, or sooner if the anchor was read before the bridge's sub-second count was in step (TBCTL's SYNC).
- **The banner** says `Clock: 2026-12-04 13:45:20`, or that the clock is not set (it lost its time), or that it
  doesn't answer.
- **`$0002 OS_TIME_GET`** and **`$0003 OS_TIME_SET`**, group `$00`'s interface version 2, with a 12-byte block
  (`TMB_`) and a new error, **`E_NOTIME` (`$15`)**. C: `os_time_get` and `os_time_set`.
- **OOFS's dates:** OOFS.BIN imports the kernel's time (its header's version 2, a fifth import), and `fs.c` gives it
  to liboofs's clock callback. A clock that is LOST gives none: the dates stay 0.
- **Write-protect under cached writes:** the barrier or eviction that meets `K_E_WPROT` drops the unit's dirty
  sectors (counted in `bc_lost`), makes the unit read-only, and says `K_E_WPROT` once; `FS_UNMOUNT` then drops the
  volume with `E_WPROT`. `K_E_IO` keeps S5's "owed" retry.
- **Tests:** `test_oo2_rtc` (eight cases, with `progs/clk.s`), three cases in `test_oo2_blk`, two in
  `test_oo2_fs`; S4's and S6's suites updated for the new error and group version.

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/rtc.s` | the driver: `rt_init`, `rt_anchor`, `rt_now`, the BCD and calendar helpers, `os_time_get`, `os_time_set`, `ktf_time` (OOFS.BIN's import), `rt_banner` |
| `oodos2/kernel/boot.s` | `rt_init` after `time_init`; the banner's clock line |
| `oodos2/kernel/oscall.s` | group `$00`'s two functions (4 in all), `K_E_NOTIME` mapped to `E_NOTIME` |
| `oodos2/kernel/fs.s`, `oodos2/fs/head.s` | OOFS.BIN's header version 2 (68 bytes), its import `kt_time` (version 3, 80 bytes, since S7's merge: `kt_time` stays at +64) |
| `oodos2/fs/fs.c`, `fs.h` | the clock callback `fs_clock`; `FS_UNMOUNT` dropping a write-protected volume |
| `oodos2/kernel/blk.s` | write-protect under cached writes (below) |
| `oodos2/kernel/kernel.inc`, `Makefile` | `K_E_NOTIME`, the names, `rtc.o` |
| `oodos2/include/os.inc`, `os.h`, `oodos2/lib/os.c` | `OS_TIME_GET`, `OS_TIME_SET`, `OS_IFACE_SYS` 2, `E_NOTIME`, `TMB_`, `struct os_time`, the wrappers |
| `test/oo2/` | `test_oo2_rtc.cpp`, `progs/clk.s`; the cases in `test_oo2_blk.cpp` and `test_oo2_fs.cpp`; `fstest`'s `dates`; `kernel_rig.h`'s clock helpers |
| `docs/oodos2-programmers-guide/` | chapter 1 (the group table, `E_NOTIME`), chapter 3 (`os-0002`, `os-0003`, `FS_UNMOUNT`'s `E_WPROT`), chapter 4 (the wrappers), chapter 5 ("Dates", "Write-protect") |

`OS_BUILD` isn't raised here: the merge raises it (the book says build 6), after S7's.

## The driver ##

**Reading.** The bridge reads the DS3231 over I²C for the CPU; a read of `NB_SEC` latches the rest (`NB_MIN` to
`NB_YEAR`) and the sub-second count. `rt_anchor` reads them with interrupts off, and the mirror's millisecond count
(`k_ms_read`) between `NB_SEC` and the rest, so the two are of one moment; it decodes the BCD (the 12-hour mode
too, and the century bit as 2100-2199) into its anchor. `rt_init` reads the clock's status register first, through
`NB_RTCREG` `$0F` (`NB_RTCCTL`'s LOST is brought up to date only by a status read), waiting for BUSY at most a
second: LOST (the oscillator stopped: never set, or the battery failed) and no answer each leave the clock without a
time, and say so in the banner.

**The time now** (`rt_now`) is the anchor plus the mirror's milliseconds since, carried a second at a time through
the calendar (`rt_second`: minutes, hours, days, months by `rt_mdays`, years). A minute after the anchor
(`RT_RESYNC_MS`), or at the next read if TBCTL's SYNC said the bridge's sub-second count wasn't yet in step with
the second when the anchor was read, it anchors again. So a time read
costs a few hundred cycles, not an I²C transfer, and is never more than a minute from the clock's own.

**Setting** (`os_time_set`) checks every field, works out the day of the week, writes `NB_SEC` to `NB_YEAR` in BCD
(the century bit for 21xx) and strobes `NB_RTCCTL`'s SET, which writes them to the chip and clears its stop flag;
then it waits for BUSY to clear and anchors again. A clock that was LOST has its time from then on.

## Dates in OOFS ##

liboofs asks a clock callback for the time whenever it dates an entry (`struct oofs_tm`), and packs it in FAT's
form, to two seconds, years 1980-2107. OOFS.BIN's header grows one import (version 2): `kt_time`, the kernel's
`ktf_time`, which fills an `os_time` as `OS_TIME_GET` does. `fs.c`'s `fs_clock` hands it to liboofs, or says
`OOFS_EIO` when the clock has no time, and liboofs then writes 0, as S6 did. The test reads the dates by `FS_INFO`
on the OO-2, and liboofs on the host reads the same from the image.

## Write-protect under cached writes ##

S6's P12 refused a read-write mount on a protected card. The switch turned on after writes were cached was still
open: the barrier failed, the unit's dirty sectors stayed owed, and `blk_unmount`, which writes them first, failed
for ever. Now, in `blk.s`:

- **A barrier that meets `K_E_WPROT`** (`bc_sync`) drops the unit's dirty sectors only (`bc_wplost`: each counted in
  `bc_lost`, as a card change's are), sets the unit read-only in `sd_uf` (until the card is identified again), clears
  its owed and failed bits, and returns `K_E_WPROT`.
- **An eviction that meets it** (`bc_evict`, for any unit's call) does the same but succeeds, giving its slot to the
  call that needed one; the unit's `bc_wpn` bit is set, and the unit's next barrier, write or flush returns
  `K_E_WPROT` and clears it. So the loss is said once, to the unit's own caller.
- **A read-only unit's barrier** writes nothing, not even a FLUSH; a second barrier is clean, and `blk_unmount`
  succeeds.
- **`K_E_IO`** (a time-out, a CRC error) is as S5 had it: the sectors stay dirty and the unit owed, and its next
  write or barrier tries them again first.

In the file group, `FS_UNMOUNT` whose `oofs_unmount` fails with the block layer's `K_E_WPROT` releases the unit and
drops the volume, as after a card change, and returns `E_WPROT`: the program learns its last changes were lost, and
the volume is gone.

## The tests ##

| Suite | Case | What it holds |
|---|---|---|
| `test_oo2_rtc` | the banner and `OS_TIME_GET` give the RTC's time | the banner's line within the set and now; `OS_TIME_GET` at most 5 ms behind the chip and never ahead; its weekday; nothing written past 12 bytes; two seconds on, still the chip's |
| | `OS_TIME_GET` refuses a block too short | `E_BADARG`, nothing written |
| | `OS_TIME_SET` sets the DS3231 and runs over a month's end | the chip's registers and weekday; read back; three seconds on, 1 March |
| | a leap day and the 22nd century | 2032-02-28 23:59:59 runs to the 29th; 2150 sets the century bit and reads back |
| | out of range refused | eleven bad blocks `E_BADARG`, the chip untouched; the edges 2000-01-01, 2199-12-31 and a leap day taken |
| | a LOST clock | the banner's line; `E_NOTIME`; set: the stop flag cleared, the time read back |
| | the mirror between reads | the chip moved an hour behind the kernel's back: the kernel's time moves 300 ms in 300; after 61 s, the chip's |
| | a bridge that stays BUSY | the banner's "doesn't answer" line (the kit's `fault_rtc_busy`) |
| `test_oo2_blk` | write-protect under dirty sectors | 20 sectors of `DISK.IMG`'s unit: the barrier `K_E_WPROT`, `bc_lost` up 20, the unit read-only; a second barrier clean; a write `K_E_WPROT`; the unmount succeeds; nothing reached the card |
| | write-protect met by an eviction | reads past the cache's size evict 8 dirty sectors: the reads right, `bc_lost` up 8, no writes; the next barrier `K_E_WPROT`, the one after clean |
| | an `E_IO` barrier | every write fails: `K_E_IO`, nothing lost, the unit writable and owed; the card back: the next write retries the 10 and a FLUSH first |
| `test_oo2_fs` | the switch under cached writes | `FS_SYNC` `E_WPROT`, `FS_UNMOUNT` `E_WPROT` and the volume gone; the card unchanged since the switch; liboofs on the host mounts it, reads the file, fsck clean |
| | a file's date | the clock set to 2026-12-04 13:45:20: a file's and a folder's created and modified dates between the set and now; liboofs on the host reads the same; fsck clean |

S6's other fs cases compare the OO-2's images with the host's byte for byte, and the host has no clock, so their
fixture stops the DS3231 first (LOST): their dates are 0 on both.

## The choices (PROPOSED) ##

1. **P1. The time's form:** a 12-byte block, length word first: year (a word), month, day, hour, minute, second,
   the day of the week (1 Sunday), milliseconds (a word); local time, no zone. *Recommendation:* as built: the
   fields a program prints, D1's length word for growth; a zone or UTC is a later addition at the block's end.
2. **P2. An anchor and the mirror,** the clock read again a minute after the anchor (or at once if the anchor was
   read before SYNC). *Recommendation:* as built: cheap reads, millisecond resolution, and a drift between the two clocks
   corrected within a minute.
3. **P3. The numbers:** `$0002 OS_TIME_GET`, `$0003 OS_TIME_SET` in group `$00`, its interface version 2.
   *Recommendation:* as built: the system's group, the next numbers.
4. **P4. A new error, `E_NOTIME` (`$15`),** for a clock without a time. *Recommendation:* as built: a program can
   tell "not set" from a device's failure.
5. **P5. `OS_TIME_SET` ignores the weekday and the milliseconds:** it works out the weekday, and the clock's
   second starts at the call. *Recommendation:* as built: the DS3231 has no sub-second register to set.
6. **P6. Years 2000-2199, every fourth a leap year,** as the DS3231 counts (it calls 2100 a leap year).
   *Recommendation:* as built: OODOS gives the chip's time and doesn't correct it; 2100 is a problem for its
   owner's great-grandchildren, and `OS_TIME_SET` refuses no date the chip keeps.
7. **P7. OOFS.BIN's header version 2,** one import more (`kt_time`); the kernel loads version 2 only. (S7's merge
   made it version 3, with S7's loader entry and `kf_own` at +68 beside `kt_time` at +64; the kernel loads version
   3 only: [s7-loader.md](s7-loader.md#the-loader).)
   *Recommendation:* as built: OOFS.BIN is built with the kernel.
8. **P8. S6's comparison tests run with the clock LOST,** since the host has no clock. *Recommendation:* as built;
   the dates test sets it.
9. **P9. Write-protect drops dirty sectors only,** the unit read-only until the card is identified again (a card
   change), no FLUSH to a read-only unit, the loss said once (`bc_wpn`), and `FS_UNMOUNT` drops the volume with
   `E_WPROT`. *Recommendation:* as built: the sectors can never be written, and the unmount must be able to end.
10. **P10. The banner's words:** `Clock: 2026-12-04 13:45:20`; `Clock: not set (the DS3231 lost its time): files are
    dated 0 until a program sets it`; `Clock: the DS3231 doesn't answer (the bridge stays BUSY): files are dated 0`.
    *Recommendation:* as built; S8's shell offers a `DATE` command to set it.
