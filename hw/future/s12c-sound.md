# S12c: the sound group, and the kernel's own start of the card #

What part c of [stage S12](oodos2.md) built, on branch `feat/s12c-sound` (2026-12-04), off S12b's main (build 12);
it is **build 13**. It has two parts. **The first is the kernel's own start of the OO-2's sound card** at boot, as
S12b's is of the video card, with the console's bell on it. **The second is group `$11`, sound:** the calls a native
program makes to play, in the card's own terms, with the card held by one program at a time and put back however the
program ends. It keeps the rules every device group shares: [D10, "The device groups' common
rules"](oodos2.md#the-device-groups-common-rules), and the Programmer's Guide's
[chapter 7](../../docs/oodos2-programmers-guide/07-devices.md#the-rules-every-device-group-shares); this record gives
only what is sound's own. The program's guide is the Programmer's Guide's
[chapter 9](../../docs/oodos2-programmers-guide/09-sound.md); the entries are chapter 3's `os-1100`-`os-1105`. Each
choice D1-D14 and the plan didn't settle is marked **PROPOSED**, with a recommendation; they are gathered at the end.

**The short version.**

- **`oodos2/kernel/dp.s`**, new: the device protocol's host side, moved out of `video.s` so both class drivers share
  it (a command into a card's ring, its reply or another event read back, by polling). It keeps no copy of a ring's
  place: it reads the card's own `DP_CMDHEAD` and `DP_EVTTAIL` at each command, so two cards need nothing apart.
- **`oodos2/kernel/sound.s`**, new: the sound card's class driver: the start at boot, the bell, the program's end
  (`snd_end`, from `dev.s`'s `dev_end`), and the group's six calls.
- **The start:** the card found and checked, READY, CTRL's RESET, READY, **`FREEALL`**, `EVENTS` 0. The kernel holds
  no handle on the card.
- **The bell:** `k_putc` sends the card's `BELL` on a BEL (7), after COM1, whoever holds the card.
- **The group:** `SND_INFO`, `SND_OPEN`, `SND_CLOSE`, `SND_LOAD` (one of the card's loads, its bytes from memory by
  DMA channel 2), `SND_FREE` and `SND_CMD` (one of the card's commands from an allow-list, its reply's bytes back).
- **The close and the end:** DMA channel 2 stopped, CTRL's RESET, READY, `EVENTS` 0, then `MEM_FREE` for each of the
  holder's objects.
- **`OS_BUILD` 13;** group `$11`'s version 1 (`OS_IFACE_SND`), listed by `VER` and `OS_VERSION`.

## The kernel's own start of the card ##

`snd_init` runs in `boot.s` after `vid_init` (so a failure line shows on the screen too):

1. **Found:** the boot record's card table, the first entry with `RCF_DP` and class `DP_CLASS_SOUND`.
2. **Checked:** the record's ID is `SOUND_ID_V3` (`$A3`, the revision OODOS drives), and on the bus the card's ID byte,
   `DP_MAGIC` and `DP_CLASS` agree (the record is advice).
3. **READY** (1 s), **CTRL's RESET** (every sound stopped, both master volumes and every source's level at 255, the EQ
   off and flat, the rings emptied, card memory kept), **READY** again.
4. **`FREEALL`:** what the ROM left is freed: the splash's sound (the ROM's `BOOT_LOAD`, handle 1), stopped by the
   reset already. As video's start cuts the ROM's splash, the kernel's start cuts its sound.
5. **`EVENTS` 0:** none of the class's events (the protocol's own, REPLY and XFERDONE, always come).
6. Whether `DP_DATA` takes words (`DP_FEATURES` byte 0's `DP_F_WIDE`), for the transfers' `DMA_WIDE`.

On a failure there is no sound: a line on COM1 (and the screen) says why, `sound: ` then one of "the boot record
names no sound card", "the card isn't revision 3, the one OODOS drives", "the card isn't the one the boot record
names", "the card's firmware isn't up" or "the card refused the kernel's start", then "; no sound, not even the
bell". The console works; the group's version stays 1; `SND_OPEN` is `E_NODEV`.

**The bell.** `console.s`'s `k_putc` writes the byte to COM1, then on a BEL calls `snd_bell`: if the card is up, the
card's `BELL` (`$61`, its 880 Hz, 120 ms tone from its flash: no handle), its reply waited for. A, X and Y are kept.
It rings whoever holds the card (**PROPOSED, P3**). 1.x's BEL rang the sound card's bell the same way.

## The protocol's host side (`dp.s`) ##

`video.s`'s ring code moved here unchanged in what it does: `dp_hdr` (a command's header, the kernel's one tag
`DP_TAG`), `dp_send` (the record into the command ring at its head, a wrap marker first if it wouldn't fit, then the
doorbell), `dp_wait` (events read until one of a kind with the kernel's tag, each copied into `dp_ev` and its room
given back; others passed over), `dp_do` (send, then wait for the REPLY), `dp_ready`. The card in use is `dpb`'s,
which each class driver sets before a command (`vd_use`, `sn_use`). What changed: the head and tail are read from the
card's registers at each command (they read back as written, 0 after a reset), not kept by the kernel, so the two
cards share the code and `vid_init` no longer zeroes a copy after its reset. Video's behaviour is unchanged; its
tests pass as they were.

## The group's calls ##

| Number | Name | Who | What |
|---|---|---|---|
| `$1100` | `SND_INFO` | anyone | a block (`SNI_`, 32 bytes) filled to its room: the flags (`SNF_CARD`, `SNF_OPEN`), the holder, the ID byte, the flash slot, the firmware and its build, the store's size, the class's feature bytes, the store's bytes free and in all (`MEM_INFO`), and the card's `INFO` report's first 8 bytes. With no card, 0s |
| `$1101` | `SND_OPEN` | | exclusive: `E_BUSY` if held (the caller too); `E_NODEV` with no card |
| `$1102` | `SND_CLOSE` | the holder | the card put back (below) |
| `$1103` | `SND_LOAD` | the holder | a block (`SNL_`, 26 bytes): one of the card's loads, its arguments the card's but the handle and the length, which the kernel fills; the bytes from RAM below `$F00000` by DMA; the card's XFERDONE results back in `SNL_RESULT`; A the new object |
| `$1104` | `SND_FREE` | the holder | an object of the caller's freed (`MEM_FREE`: the card stops it first); its slot free even if the card had freed it itself |
| `$1105` | `SND_CMD` | the holder, or anyone for a state read | a block (`SNC_`, 16 bytes): one of the card's commands, its arguments as the card takes them, the reply's bytes back into `SNC_RES` as its room holds; A 0, or `STREAM_OPEN`'s new stream |

**`SND_LOAD`'s loads** (the kernel's table: the opcode, the argument bytes it fills up to, the length's offset, and
whether +0 is a new object or the caller's):

| Load | Op | Args filled to | Length at | +0-1 |
|---|---|---|---|---|
| `TUNE_LOAD` | `$20` | 6 | +2 | a new object's handle (the kernel's) |
| `SAMPLE_LOAD` | `$30` | 6 | +2 | a new object's handle |
| `EFFECT_LOAD` | `$32` | 5 | +1 | (+0 the first effect: the caller's) |
| `MUSIC_LOAD` | `$40` | 6 | +2 | a new object's handle |
| `STREAM_DATA` | `$51` | 6 | +2 | the caller's stream |
| `MOD_LOAD` | `$80` | 6 | +2 | a new object's handle |

The record's arguments are the caller's, zero-filled to the table's length, then the handle and the length put in.
The transfer: DMA channel 2 (sound's from reset, D5), demand mode, memory to the card, the CPU's view, `DMA_WIDE` if
the card takes words; `DP_CTRL`'s DRQ on; pieces of 64 KB at most (COUNT is 16 bits), each awaited for 1 s; then DRQ
off and the card's XFERDONE (its status the card's check of the data). A piece that never ends: the channel
aborted, the card's `XABORT`, its XFERDONE taken off the ring, `E_IO`. On any failure after the kernel chose a new
object's handle, the kernel sends `MEM_FREE` for it (whatever the card says), and the object isn't made.

**`SND_CMD`'s allow-list** (`ct_tab`):

- **Anyone** (with a card: `E_NODEV` without): `TUNE_STATUS`, `MUSIC_STATUS`, `VIS`, `SIDREGS`, `LEVELS`,
  `MOD_STATUS`, `INFO`.
- **The holder:** `STOP` (`$02`, the protocol's), `TUNE_PLAY`/`STOP`/`PAUSE`/`RESUME`, `TUNE_INFO`, `EFFECT_DEF`,
  `PLAY`, `VOICE_STOP`, `BANK_FREE`, `MUSIC_PLAY`/`STOP`/`PAUSE`/`RESUME`, `STREAM_OPEN` (its +0 the kernel's new
  handle, A it), `STREAM_END`/`NEXT`/`PAUSE`/`RESUME`/`FLUSH`, `STREAM_STATUS`, `STREAM_CLOSE` (its handle's slot
  freed), `BEEP`, `VOLUME`, `MIX`, `EQ`, `EQ_ALL`, `EQ_ON`, `MOD_PLAY`/`STOP`/`PAUSE`/`RESUME`, `MOD_INFO`.
- **Left out:** the loads (`SND_LOAD`'s), `BELL` (the console's), `BOOTSOUND` and `BOOT_LOAD` (the ROM's),
  `MUSIC_THRESH` (it sets only an event, which isn't delivered), and the protocol's memory, firmware and control
  commands (the kernel's). Anything else is `E_BADARG`.

A handle in a command's arguments is checked by the card (`E_HANDLE`, `E_NOTFOUND`); under exclusivity every
object on the card is the holder's, since the kernel keeps none.

**Objects:** handles `$0100`-`$011F` (`SND_OBJ_FIRST`, 32: `E_FULL` past them), the kernel's choice, one slot each
in `sh_used`. The card frees some objects itself (`STREAM_CLOSE`, which the kernel follows; `BANK_FREE`, and
`MUSIC_PLAY`'s free-at-the-end bit, which it doesn't see): such a slot stays the program's until `SND_FREE` (which
then returns 0) or the close, when its `MEM_FREE` is refused harmlessly.

**1.x's records** (function 82's `SN_`) map to the card's replies, which are their OO-2 form:

| 1.x | 2.x | Bytes |
|---|---|---|
| `SN_IDENTIFY` | `SND_INFO`'s block (word-aligned, with the holder), and `SOP_INFO`'s report in its `SNI_CLASS` | 32; 16 |
| `SN_TSTATUS` | `SOP_TUNE_STATUS`'s reply | 18 |
| `SN_TINFO` | `SOP_TUNE_INFO`'s | 104 |
| `SN_MSTATUS` | `SOP_MUSIC_STATUS`'s | 24 |
| `SN_LEVELS` | `SOP_LEVELS`'s | 10 |
| `SN_VIS` | `SOP_VIS`'s | 98 |
| `SN_SIDREGS` | `SOP_SIDREGS`'s | 50 |
| (new) | `SOP_STREAM_STATUS`, `SOP_MOD_STATUS`, `SOP_MOD_INFO` | 21, 16, 28 |

os.inc's `SNR_` give the lengths; the fields are the card's book's ("The replies' results"), not restated.

**The card's refusals** (`sn_cerr`): UNKNOWN `E_UNSUPP`; PARAM, LENGTH, RANGE, DATA, STATE and KIND `E_BADARG`;
HANDLE `E_NOTFOUND`; MEMORY `E_NOMEM`; BUSY `E_BUSY`; anything else, a time-out among them, `E_IO`. No new error code.

## The card put back ##

`SND_CLOSE`, and the holder's end however it comes (`OS_EXIT`, `RTL`, Break, `BRK`, `COP`: `prog_end` → `dev_end` →
`snd_end`, after the files and before the memory, the rules' order), do `sn_close`:

1. DMA channel 2 aborted (a load Break could not have interrupted, since Break waits for the call's end; kept for
   safety).
2. **CTRL's RESET:** every sound stopped (tunes, music, effects, streams, the beep, the MOD), both master volumes
   and every source's MIX level at 255, the EQ off and flat, an open transfer abandoned, the rings emptied. Card
   memory and its handles are kept. This is exactly the state the kernel's start left, so it is the restore
   (**PROPOSED, P4**).
3. READY, then `EVENTS` 0 again (a reset sets the mask to all ones).
4. `MEM_FREE` for each of the holder's slots (never `FREEALL`, which would take a future kernel object too).
5. The holder cleared.

## The tests ##

`test_oo2_sound` boots `progcard.img` (the shell; `SNDT.816` in `/System/Commands`), the program run by name. The
card's output is the test API's tap (`SoundFw::set_tap`: 48 kHz frames after the EQ and the volumes, or one source
alone); the card's objects by `DpCard::handles()`; the MOD player's state, the volumes and the EQ by `SoundFw`'s
accessors. The music is the program's own, made at run time: a ProTracker `M.K.` file of one pattern, one 32-byte
looped square wave struck on two channels. No third-party audio.

| Case | What it checks |
|---|---|
| `the_kernel_starts_the_card_with_freeall_and_holds_nothing_on_it` | after boot: no `sound:` line; no handles on the card (the ROM's boot sound freed); nothing playing; the volumes 255; the EQ off; the output silent |
| `bel_rings_the_cards_bell` | `SNDT bell`: a BEL on the console; the tone generator's source (the tap's `SRC_BEEP`) is heard |
| `identify_says_the_card_and_no_one_holds_it` | `SNDT info`: `SND_INFO`'s 32 bytes, `SNF_CARD`, ID `$A3`, 128 units of store, free within the store, 4 MOD channels; a 4-byte room filled to 4; an open and a close |
| `with_no_sound_card_the_kernel_says_so_and_the_console_works` | the kit's machine file less its `dpsound` line: the kernel's line, the prompt; `SND_INFO` flags 0, `SND_OPEN` `E_NODEV`; a BEL with no card |
| `a_mod_loaded_from_memory_plays_is_heard_advances_and_stops` | `SNDT play`: the load's results (31 samples, 1 position, 1 pattern), the handle `$0100`, one object on the card, the player playing, the output heard; `MOD_STATUS` playing and its milliseconds advancing; `VOLUME` 100, 50 seen by the card; `LEVELS` 10 bytes; stopped; at the close the card back |
| `the_card_is_exclusive_and_the_calls_refuse_what_they_should` | `SNDT checks`: `E_NOTFOUND` before the open and after the close; a status read needing no open; a second open, a child's open and a child's `VOLUME` `E_BUSY`, the child's status read 0; `BELL` and a load through `SND_CMD`, a command through `SND_LOAD`, a load of 0 bytes, junk as a MOD (the card's `E_DATA`) `E_BADARG`; objects not the caller's, a freed object, and a bad handle (the card's `E_HANDLE`) `E_NOTFOUND`; a playing MOD freed; a stream opened (the kernel's handle, reusing a freed slot), fed by `SND_LOAD`, ended, its status (21 bytes), closed and gone |
| `a_program_that_ends_holding_the_card_has_it_put_back` | `SNDT exit`: holding the card with the volume 80, the MOD's MIX source 0 (silent while it plays) and the MOD playing, it ends with code 5: no handles, nothing playing, the volumes 255, the EQ off, silence; then `SNDT play` is heard again, so the MIX level is back too |
| `a_program_that_faults_holding_the_card_has_it_put_back` | `SNDT fault`: the same, ended by `BRK` |
| `break_in_a_program_holding_the_card_has_it_put_back` | `SNDT spin`: the same, ended by Break |

`sndt.c` fails to compile if `os.h`'s structs aren't `os.inc`'s sizes. `test_oo2_call`'s groups line and
`test_oo2_shell`'s `VER` line gain `$11 1`; the titles say build 13. No pinned sizes or cycle counts; no mutants
(proportional testing).

## For ooe-6502 ##

Nothing was missing for these tests. Proposals for the kit's owner:

- **A MIX-level accessor** on `SoundFw` (its `mix_` is private): the test can check the volumes and the EQ after a
  program's end directly, but the MIX levels only by ear (muted while held, heard after). `uint8_t mix_level(unsigned
  source) const` would make that check direct.
- As S12b noted, reading a protocol card's rings by name (not by `peek` offsets) would help when a ring goes wrong.
  Not needed here.

## The PROPOSED choices ##

1. **P1. The card is exclusive.** One holder; a child can't take it. *Alternative:* shared, with per-program objects
   and a per-program mix. *Recommendation:* as built: the card's mix, EQ, tone generator and chip sharing are global,
   so two programs at once would fight over them; exclusive matches video and 1.x's single program. State reads stay
   open to anyone, so a status display can run beside a player.
2. **P2. No class events in 2.0** (`EVENTS` 0 after every reset); a program polls the status records. *Recommendation:*
   as built (single-tasking, D8; S12b's P11). The card's events (a tune's start or jam, a stream's NEED, a MOD's
   position) as a program's events come with an event group after 2.0, as an addition; `MUSIC_THRESH` with them.
   **Brought forward into S12e (the owner, 2026-12-05):** the card's class events come in the input group's queue as
   `IEK_SOUND` events, for the holder that owns the input device with `INK_SOUND`; `MUSIC_THRESH` is on the
   allow-list ([s12e-loads-events.md](s12e-loads-events.md)).
3. **P3. The bell rings while a program holds the card,** and takes the place of the holder's beep (the card has one
   tone generator). *Alternative:* the holder's card is silent to BEL. *Recommendation:* as built: BEL is the
   console's, as in 1.x, and a program that minds can keep BEL out of what it prints.
4. **P4. The restore is CTRL's RESET,** not a read-back of what the program changed: the card can't report its MIX
   levels or EQ gains, and the kernel's start left them at the reset's values, so the reset is the exact restore.
   *Recommendation:* as built. If a later kernel sets its own mix (a console volume), the close sets it again after
   the reset.
5. **P5. Loading from a file is not a call in 2.0:** a program reads the file into memory (15 MB of RAM) and gives
   `SND_LOAD` the address. *Alternative:* `SND_LOADFILE` by path, the kernel reading through OOFS.BIN into the card.
   *Recommendation:* as built for 2.0; add it later as an operation if a program needs a file bigger than its memory
   (a stream's file is fed in chunks already). **Brought forward into S12e (the owner, 2026-12-05):** `SND_FLOAD`,
   from a file handle the program has open rather than by path ([s12e-loads-events.md](s12e-loads-events.md)).
6. **P6. The card's statuses DATA, STATE and KIND are `E_BADARG`;** no new error. *Recommendation:* as built: each is
   the caller's argument wrong for the object or its state; a new code is added only when none fits (D10).
7. **P7. Objects are the card's handles `$0100`-`$011F`,** 32, the kernel's choice. *Recommendation:* as built, as
   video's surfaces (S12b's P2).
8. **P8. `SND_CMD` is an allow-list of the card's commands** with their own arguments (the VID_DRAW pattern), not a
   call per command. *Recommendation:* as built: faithful to the card, one entry to keep, and a later firmware's
   command an addition to the list.
9. **P9. `dp.s` reads the rings' places from the card each command.** *Recommendation:* as built: no state to keep
   in step across a reset or between two cards.
