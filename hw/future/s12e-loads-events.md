# S12e: the cards loaded from files, and the sound card's events #

What part e of [stage S12](oodos2.md) built, on branch `feat/s12e-loads` (2026-12-05), off S12c's main (build 13);
it is **build 14**. The owner approved it on 2026-12-05 as the last additions before 2.0's freeze (S12d). It has
two parts. **The first is loading from a file into the sound and video cards:** one kernel mechanism that streams a
file the program has open into a card, a piece at a time through a small kernel buffer, by the card's DMA load. **The
second is the sound card's events in the input group's queue:** the card's class events (a tune's start and end, a
voice done, music's count and end, a stream's need for data, its underruns and end, the beep done, a MOD's position
and end), as a new event kind for the program that holds the card and asks. Both keep D10's common rules
([oodos2.md](oodos2.md#the-device-groups-common-rules)) and S12b's and S12c's records
([s12b-video.md](s12b-video.md), [s12c-sound.md](s12c-sound.md)); this record gives only what S12e adds. The
program's guides are the Programmer's Guide's chapters [7](../../docs/oodos2-programmers-guide/07-devices.md#input),
[8](../../docs/oodos2-programmers-guide/08-video.md#loading-from-a-file) and
[9](../../docs/oodos2-programmers-guide/09-sound.md#loading-from-a-file) ([events](../../docs/oodos2-programmers-guide/09-sound.md#events));
the entries are chapter 3's `os-100d` and `os-1106`, and group `$12`'s `os-1200`, `os-1202` and `os-1205` as
extended. Each choice the brief didn't settle is marked **PROPOSED**, with a recommendation; they are gathered at the
end.

It answers 1.x's old question 13, "load to memory by DMA" ([oolib.md](../oolib.md#open-questions)): 1.x's answer
was function 83's `DM_LOAD`; 2.x's is this mechanism, for the cards a program can't reach through memory.

**The short version.**

- **`oodos2/kernel/fload.s`**, new: the mechanism. `fl_length` checks the file (the handle the caller's, the bytes
  from its position, a length of 0 meaning the rest) by three `FS_SEEK`s, putting the position back; `fl_feed`
  reads a piece of at most 4 KB into `fl_buf` (as many `FS_READ`s as a piece takes) and moves it by the card's DMA
  channel in demand mode, each piece's terminal count waited for (1 s), until the length is moved. On a failure it
  stops the channel and ends the card's transfer (`XABORT`), taking its `XFERDONE` off the ring.
- **`fs.s`'s `ofs_kcall`**, new: a call of the file group made by the kernel for the running program, on its own
  handles (fs.c checks a handle against the process the call names, `k_cur`), with a block in the kernel's bank. So
  OOFS and CP/M volumes load alike, and a handle not the caller's is the file group's `E_NOTFOUND`.
- **`SND_FLOAD` (`$1106`)**: `SND_LOAD`'s block with `SNL_FILE` (a handle, +10-11; +12-13 reserved, 0) where
  `SNL_DATA` was; any of the card's loads. One body with `SND_LOAD` in `sound.s`; the object a failure part way
  would have made is freed. `SNL_LENGTH` out: the bytes loaded.
- **`VID_FLOAD` (`$100D`)**: a new block, `VFB_` (16 bytes: the surface, the file, flags 0, an offset in the
  surface, a length; out, the bytes loaded), by the card's `MEM_WRITE` and DMA channel 1.
- **The events:** `INK_SOUND` (`$20`) in `IN_OPEN`'s and `IN_ENABLE`'s kinds, `IEK_SOUND` (6) the event's kind. While
  the card's holder owns the input device with `INK_SOUND` on, the kernel asks the card for every class event group
  (`EVENTS` `$017C`) and turns its EVT interrupt on; a handler on the card's ID (`snd_irq`) reads the card's event
  ring into the input queue, each with its time on the kernel's clock. Otherwise `EVENTS` stays 0 and the interrupt
  off, as S12c had it.
- **`MUSIC_THRESH`** on `SND_CMD`'s allow-list.
- **Versions:** groups `$10`, `$11` and `$12` at interface version 2 (`OS_IFACE_VID`, `OS_IFACE_SND`,
  `OS_IFACE_IN`); **`OS_BUILD` 14.** No new error code; no existing call's meaning changed.

## Loading from a file ##

### The mechanism (`fload.s`) ###

A class driver calls it after checking its own block:

1. **`fl_length`** with `fl_fh` the caller's handle and `fl_left` the length asked: `FS_SEEK` by 0 from the
   position (the position, and the handle checked: `E_NOTFOUND` not the caller's, `E_ISDIR` a folder), by 0 from the
   end (the length), then back to the position. The bytes from the position on must be 1 at least and as many as
   asked; a length of 0 takes them all. Anything else is `E_BADARG`, **before the card is asked**: a short file makes
   nothing on the card.
2. The class driver sends its command (`SOUND`'s load, or `MEM_WRITE` for video), which opens the card's transfer
   for exactly that many bytes, and takes the REPLY.
3. **`fl_feed`** with `fl_reg`, `fl_ch` and `fl_card` the channel's registers, bit and `CARD` value (the card's
   module, with `DMA_WIDE` if the card's `DP_DATA` takes words): the channel aborted and cleared, `CARD`, demand mode
   out, the CPU's view, the card's `DP_CTRL` DRQ on. Then for each piece: `n` = the bytes left or `FL_BUF` (4,096),
   whichever is less; `FS_READ` into `fl_buf` until it holds `n` (a short read is read again for the rest; a read of
   0 bytes is the file ended, `E_BADARG`); `ADDR`, `COUNT`, `ENABLE`; the terminal count waited for, 1 s at most
   (`E_IO` past it). At the end DRQ off.
4. On a failure in step 3: the channel aborted, the card's `XABORT` (DRQ with it), and its `XFERDONE` (with
   `E_ABORTED`) taken off the ring by `dp_wait`, so the ring is as it was; the error is the file group's (a read
   error, `E_IO`), `E_BADARG` or `E_IO`. The class driver then frees what its command made.
5. On success the class driver waits for the card's `XFERDONE` (its check of what came), as for a load from memory.

The buffer is in the kernel's BSS in bank 1, which it can't cross (the image ends in that bank), and the CPU's view
is the kernel's own memory: the DMA reads only what the kernel just read into it. Single-tasking (D8): one load at a
time, so one buffer. Break waits for the call's end, as for any call.

### `SND_FLOAD` ###

`snd_load` and `snd_fload` are one body (`sn_load`), a flag saying which. The file's load takes the length from
`fl_length` in place of the memory load's address checks, and `fl_feed` in place of `sn_feed`, on the same channel 2;
everything else (the `lt_tab` entry, the arguments, the handle at +0, the length the kernel puts in, the `XFERDONE`
results, the slot taken only on success) is `SND_LOAD`'s. A failure of `fl_feed` frees the new object (`MEM_FREE`)
and returns `fl_feed`'s error, not a card status; a refusal by the card after every byte came (data that doesn't
parse) frees it as `SND_LOAD` does. A stream's `SOP_STREAM_DATA` from a file is a chunk a call, as from memory.

### `VID_FLOAD` ###

The display held, the block's length and flags, the surface the caller's (`vd_surf`), then `fl_length`, the card's
`MEM_WRITE` (+0-1 the surface, +2-5 the offset, +6-9 the length: the card refuses a range past the surface,
`E_BADARG`), `fl_feed` on channel 1 with `DMA_MOD_VIDEO` (and `DMA_WIDE` by `DP_FEATURES`), and the card's
`XFERDONE`. Naming the surface hands it back from the aperture, as a draw command does. A failure part way leaves the
bytes that came.

## The sound card's events ##

### Who gets them ###

The **listener** is the program that holds the sound card (`sn_owner`) and owns the input device (`in_own`) with
`INK_SOUND` among its kinds, while the card is up and the handler registered. `snd_listen` works out whether there is
one, and on a change:

- **to on:** the card's event ring read to its head and dropped (what it held from before), `EVENTS` `SN_EVMASK`
  (`$017C`: tunes, voices, music, streams, the beep, MOD), `sn_lis` set, the card's `DP_IEN` EVT on;
- **to off:** `sn_lis` cleared, `EVENTS` 0, the ring dropped, the interrupt off.

It is asked again wherever either side changes: `SND_OPEN`, `SND_CLOSE`, the card's holder's end (`snd_end`),
`IN_OPEN`, `IN_CLOSE`, `IN_ENABLE` and the input owner's end (`in_end`). So a program's end, however it comes, leaves
the card's `EVENTS` 0 and its interrupt off (`dev_end` calls `snd_end` then `in_end`). `INK_SOUND` is no USB card's
bit: `in_setkinds` keeps it out of the USB card's `IEN` and `ISR`.

### How they come ###

- **The handler**, `snd_irq`, registered at `snd_init` on the card's ID (its module), entered with interrupts off and
  the interrupt direct page: `sn_drain` reads the ring from the card's `DP_EVTTAIL` to its `DP_EVTHEAD` with long
  X-indexed addresses (`sn_x`, the card's block's offset), each event's header and its payload's first 16 bytes into
  its own buffer (`sd_ev`, apart from `dp.s`'s `dp_ev`, which the main line may be using for the video card), the
  room given back, the event delivered (`sn_deliver`). EVT is a level: the ring read to its head clears it.
- **The main line's use of the card** (every group `$11` call, through its wrapper `w_*`, and the bell) runs between
  `sn_take` (`DP_IEN` 0, `sn_hold` counted up) and `sn_give` (counted down; at 0, with a listener, `DP_IEN` EVT on
  again). The handler, entered meanwhile, turns the interrupt off and returns. So the ring has one reader at a time.
- **An event the main line passes over** (`dp_wait` waiting for its REPLY or `XFERDONE`) is handed to `sn_pass`,
  which delivers it if it is the sound card's: no event is lost to a call in flight.
- **`sn_deliver`** keeps the class's kinds (`$20`-`$EF`) and the protocol's `LOST` (`$12`, the card dropped events),
  and drops the rest (REPLY, XFERDONE and the like are never a program's). The event's time: the kernel's
  milliseconds now (`k_ms_read`) less the event's age on the card's clock (`DP_TIME` now less its stamp).
- **`in_sound`** (input.s) makes the 16-byte record and puts it in the queue (`iq_put`, interrupts off), if
  `INK_SOUND` is on.

### The record ###

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 1 | `IE_KIND` | `IEK_SOUND` (6) |
| 1 | 1 | `IE_FLAGS` | `IEF_LOST` (the queue was full before it) |
| 2 | 1 | `IES_EVENT` | the card's kind (`SEV_`, os.inc's names for the card's) |
| 3 | 1 | `IES_STATUS` | its status: 0, or the card's error |
| 4 | 4 | `IE_TIME` | when the card had it, on `TM_MS`'s clock |
| 8 | 8 | `IES_DATA` | the payload's first 8 bytes, 0 past it; a payload of 10 bytes or more has its +6-9 held to +6-7 (`$FFFF` if larger) |

The kinds and their payloads are the card's (oo-2's `hw/design.md`, "Sound"; chapter 9's table). The two payloads
longer than 8 bytes are `NEED`'s (+6-9 ms buffered, +10 urgent) and `UNDERRUN`'s and `UNDERRUN_END`'s (+6-9 a count):
their +6-9 fits +6-7 in every case a program acts on. `NEED`'s urgent byte is **dropped** (P8).

## The tests ##

`test_oo2_sound` and `test_oo2_video` boot `progcard.img`, `SNDT.816` and `VIDT.816` run from the shell by name, as
S12b's and S12c's. `progcard.img` gains S9's `BLANKR.IMG` (a blank `oodos-ram` CP/M image, cpmtools'). The programs write
their own files at run time (a MOD of one pattern, `BIG.SMP` of 80 KB, `BANDS.BIN` of 300 KB); no third-party audio.

| Case | What it checks |
|---|---|
| `a_mod_and_a_large_sample_load_from_files_on_oofs_and_cpm_and_play` | `SNDT floads`, on `WORK.IMG` mounted as `LW:` (OOFS) and `BLANKR.IMG` as `LC:` (CP/M): the MOD loaded by `SND_FLOAD` (length 0), its bytes 2,140, 1 pattern, heard (`SRC_MOD`); `BIG.SMP`, 80 KB (more than a program's bank), loaded by `SND_FLOAD`: 80 KB said, the file's position at its end, the card's object byte for byte the file (`DpCard::handle_read`), and played as an effect whose loop is its last 16 KB, heard (`SRC_EFFECTS`): only the bytes past 64 KB are in its wave table |
| `a_load_from_a_file_refuses_what_it_should_and_frees_what_the_card_refuses` | `SNDT ferrors`: a length past the file, no bytes left at the position, a closed handle (`E_NOTFOUND`), a command as a load: refused before the card is asked; junk as a MOD, refused by the card (`E_DATA`, `E_BADARG`) once every byte came: no object left on the card; then a MOD loads from its file and is heard |
| `the_cards_events_come_to_the_program_that_asked_with_their_kind_and_time_and_not_otherwise` | `SNDT events`: `IN_OPEN` with `INK_SOUND`; a MOD played for 400 ms (`MOD_PLAY`'s length): its `SEV_MOD_ENDED` comes, its MOD the one played, status 0, its time 390-480 ms after `TM_MS` before the play; `MUSIC_THRESH` allowed; a stream opened: its `SEV_NEED` (the stream's, a time between the open and the read, room for a chunk), then fed, ended, its `SEV_STREAM_ENDED`; no event of another kind; then `IN_ENABLE` 0: a MOD played to its end queues nothing (`IN_STATUS` waiting 0); at the end the card's `DP_IEN` 0 |
| `a_program_that_ends_holding_the_card_has_it_put_back` and the fault's and Break's | as S12c's, the program now also owning the input device with `INK_SOUND`: while it holds them the card's `DP_IEN` is EVT; after its end (exit, `BRK`, Break) 0, with the rest of the card back |
| `a_surface_is_filled_from_a_file_and_the_refusals_are_said` | `VIDT fload`: `BANDS.BIN` (640 x 480 bytes, four bands of entries 1-4) written to `LW:` and loaded into the shown surface by `VID_FLOAD`: 300 KB said, a pixel of each band in `video_frame()`, the surface byte for byte the file (`handle_read`); a length past the file and a range past the surface `E_BADARG`, a surface not the caller's and a closed handle `E_NOTFOUND`; the console back after |

Every `card_back()` (S12c's check that the card is as the kernel left it) also checks `DP_IEN` 0. `sndt.c` and
`vidt.c` fail to compile if `struct in_sound` or `struct vid_fload` isn't the size os.inc says. `test_oo2_call`'s
groups line takes the versions from os.h; `test_oo2_shell`'s `VER` line has `$10 2, $11 2, $12 2`; the titles say
build 14. `test_oo2_irq` finds the sound card's handler on ID `$A`; `test_oo2_dev` compares the USB card's `IEN`
and `IN_STATUS`'s kinds with the card's five kinds, since `INK_ALL` now has `INK_SOUND`. No pinned sizes or cycle
counts; no mutants (proportional testing).

**A read error part way through a load: tested since the test API 0.12.0** (the owner, 2026-12-05). Until then the
kit's `rig.fault_sd_read(lba)` failed a READ of the SD card's unit 0 only, and a volume on an image file is read
through the card's image units (1-7), so no sector of a mounted volume could be faulted. 0.12.0's
`fault_sd_read(unit, lba)` fails an image unit's sector, the sector as the unit numbers it, and oodos's tests want
0.12.0 or later (`OODOS_TEST_API_PIN`).

| Test | What it shows |
|---|---|
| `a_read_error_part_way_through_a_load_returns_it_frees_the_object_and_stops_the_channel` | `SNDT rderr`: `SND.MOD` and `BIG.SMP` written to `LW:`, then `LW:` unmounted (its cache written and dropped) and mounted again, so `BIG.SMP`'s sectors are read from the card; the test finds the sector at 41 KB (in the eleventh 4 KB piece) on the mounted unit by its bytes (`kernel_rig.h`'s `unit_sector_of`) and fails it. `SND_FLOAD` of the sample returns `E_IO`; the card holds no object (the sample freed), its transfer is ended, DMA channel 2 stopped; the file's position is 40-41 KB, where the reads stopped; then the MOD loads from its file (0) and is heard |
| `a_read_error_part_way_through_a_surface_load_returns_it_stops_the_channel_and_a_good_load_follows` | `VIDT rderr`: the same with `RDERR.BIN` (64 KB, byte i `i ^ (i >> 8)`) into the shown surface: `VID_FLOAD` returns `E_IO`, DMA channel 1 stopped, the card's handles as before, the surface the file's first 40 KB (the ten pieces that came) and its fill after them; then `GOOD.BIN` (a band of entry 2) loads (0) and is seen |

No bug found: `fl_feed`'s failure path does what P4 says.

## For ooe-6502 ##

One hook was missing (above), now added. Proposals for the kit's owner:

- **`fault_sd_read` for an image unit's sector**: done, the test API 0.12.0's `fault_sd_read(unit, lba)` (the
  owner, 2026-12-05); the tests above use it.

- **The `EVENTS` mask's accessor** on `SoundFw` (added with 0.12.0's branch as `uint8_t event_mask() const`, the mask
  being a byte): the tests see the mask's effect (events
  come, or none does) and the interrupt enable (`peek(0x0A3)`), but not the mask itself, which the kernel sets to 0
  at every listener's end.
- **A block-read count or log on the SD card** (`rig.sd_reads()`), so a test can say a file's sectors came from the
  card and not the kernel's cache before it faults one.
- S12c's `mix_level()` proposal: added with 0.12.0's branch (`SoundFw::mix_level(source)`). The read count was not.

## Deferred and dropped ##

- **Deferred (after 2.0, an addition):** streams fed by OODOS itself from a file at the card's `NEED` (a program
  feeds them, a chunk a call, from memory or by `SND_FLOAD`); a choice of which event groups come (an `EVENTS`
  allow-list entry; OODOS asks for them all, the program keeps what it wants); the video card's events (vertical
  blank, the line, collisions) in the same queue, as a kind of their own; video's `RECT_WRITE`, `RECT_READ`,
  `MEM_FILL` and reading a surface back (`MEM_READ`) to a file; a load by path (a program opens the file, so its
  volume, user area and position are its own).
- **Dropped:** `NEED`'s urgent byte (+10), since it is ms buffered under 1,000, which +6-7 says; a second kernel
  buffer to read one piece while the card takes the last, since the card takes 4 KB far faster than a read gives it,
  so it would save almost nothing and cost 4 KB of the kernel's bank.

## The PROPOSED choices ##

1. **P1. New calls, not a flag:** `SND_FLOAD` (`$1106`) and `VID_FLOAD` (`$100D`). *Alternative:* a flag in
   `SNL_OP`'s high byte (refused today, so also an addition) and a flag on a video call. *Recommendation:* as built:
   each existing call keeps its block's meaning exactly (`SNL_DATA` an address, always), a program detects the new
   call by the group's version or `E_NOFUNC`, and video had no load call to extend.
2. **P2. The file is a handle the program has open,** from its position, the length 0 meaning the rest of the file,
   the bytes counted up front. *Alternative:* a path, opened and closed by the kernel. *Recommendation:* as built:
   the program chooses the volume, the user area and the offset with the calls it has, can load several objects from
   one file, and a short file is refused before the card makes anything.
3. **P3. One 4 KB buffer in the kernel's bank, a piece at a time.** *Recommendation:* as built: the DMA moves 4 KB in
   well under a read's time, and the buffer fits the kernel's bank beside the rest.
4. **P4. A failure part way:** the card's transfer ended by `XABORT`, the new object freed, the file's position left
   where the reads stopped, a surface left with the bytes that came. *Recommendation:* as built: the same cleanup as a
   load from memory, and the position says how far it got.
5. **P5. The events come by the card's interrupt,** held off while the main line uses the card, with `dp_wait`
   passing on what it skips. *Alternative:* the ring read at each `IN_READ` (no interrupt). *Recommendation:* as
   built: the queue fills while the program computes (a stream's `NEED` can't wait for the program's next read), the
   times are the card's, and the card's ring can't fill behind a program that doesn't read.
6. **P6. No events unless the input device is open.** They are queued only while the card's holder owns the input
   device with `INK_SOUND`; otherwise the card is asked for none. *Alternative:* a hidden queue kept from `SND_OPEN`,
   handed over at `IN_OPEN`. *Recommendation:* as built: the input queue is the one place events come (D10's new
   rule), `IN_OPEN` empties it anyway, and a card that asks for nothing costs nothing.
7. **P7. Every class event group asked for** (`$017C`), the program keeping what it wants. *Recommendation:* as built
   for 2.0; a selection deferred (after 2.0, an addition), as an `SND_CMD` operation.
8. **P8. Eight payload bytes,** the longer payloads' +6-9 held to +6-7, `NEED`'s urgent byte dropped.
   *Alternative:* a second record for the rest. *Recommendation:* as built: 16 bytes is every input event's size, and
   no payload loses what a program needs.
9. **P9. The time is the card's stamp on the kernel's clock** (now less the event's age). *Recommendation:* as built:
   a MOD's end is timed where it happened, not when the kernel read it.
10. **P10. `LOST` is delivered with the class events;** the protocol's other events never are. *Recommendation:* as
    built: a program learns its picture of the card may be out of date, as `IEF_LOST` tells it for its own queue.
