# 9. Sound

The OO-2's sound card from a program: group `$11`'s calls ([chapter 3](03-function-reference.md#group-11-sound)),
which hand the card to the program in the card's own terms. OODOS adds no sound library: a tune is the card's tune
(a `.sid` file as it came), a MOD is a `.mod` file, a sample, an effect, a note block and a stream are the card's,
and playing, stopping, the volumes, the mix and the EQ are its commands, with its arguments and its result records.
What OODOS adds is ownership: one program holds the card at a time, every object it loads is its own, and the card
is put back when it is done, however it ends. The card's book is oo-2's `hw/design.md`, "Sound"; this chapter gives
what a program needs of it. The design records are
[hw/future/s12c-sound.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/future/s12c-sound.md) and, for loading from a file and the card's events in the
input queue, [hw/future/s12e-loads-events.md](https://github.com/jeffersonjhunt/oodos/blob/059d8b4818349e99e9167eca4d20e20c40bb4d3f/hw/future/s12e-loads-events.md). The sound group keeps the rules every device group shares
([chapter 7](07-devices.md#the-rules-every-device-group-shares)): what follows is what is its own.

## The card at boot

OODOS starts the sound card itself: it resets it (every sound stopped, both master volumes and every source's level
at unity, the EQ off and flat) and frees whatever the ROM left in card memory, the splash's sound among it. OODOS
keeps nothing of its own on the card: its **bell** is the card's own (the card's BELL, an 880 Hz tone of 120 ms from
its flash), rung whenever the console is sent a BEL (7), by any program or by OODOS, whoever holds the card. With no
sound card, or one earlier than revision 3 or that doesn't answer, OODOS says so on the console at boot and there is no
sound, not even the bell (BEL still goes to COM1); the sound group's version stays as it is (4), `SND_OPEN` returns `E_NODEV`,
and so does every command that reads the card's state.

[`SND_INFO`](03-function-reference.md#os-1100) says what there is: whether the card is up, who holds it, its ID
byte, its firmware, its store's size and what is free, its feature bytes, and the card's own report (its voices,
oscillators, SID models and MOD channels). Any program may ask.

## Holding the card

[`SND_OPEN`](03-function-reference.md#os-1101) takes the card. It is **exclusive**: while one program holds it, any
other's `SND_OPEN` (and the holder's own second one) is `E_BUSY`; a program run by the holder (`PROC_RUN`) can't take
it either. Loading, freeing and every command that changes what the card does need the caller to hold the card, and
are `E_NOTFOUND` if no one holds it, `E_BUSY` if another program does. The commands that only **read the card's
state** (a tune's, music's or a MOD's status, the vis page, the SIDs' registers, the levels, the card's report) are
open to any program, held or not, so a player's display can run beside the program that plays.

The **bell is OODOS's**, not the holder's: a BEL rings it while a program holds the card, and, since the card has one
tone generator, it takes the place of a beep the program had sounding (`SOP_BEEP`).

[`SND_CLOSE`](03-function-reference.md#os-1102) gives the card back as OODOS's start left it: every sound stopped
(tunes, music, effects, streams, the beep, the MOD), both master volumes and every source's level at unity again,
the EQ off and flat, and each object the program loaded freed. A program that ends holding the card gets the same,
**however it ends**: `OS_EXIT`, `RTL` from its start, Break, a `BRK` or a `COP`.

## Objects

An **object** is a thing in the card's store that a program loaded: a tune, a sample, a table of effects, a note
block, a MOD, or a stream's ring. It is named by its **handle**, `$0100`-`$01FF` (`SND_OBJ_FIRST` up), which OODOS
chooses and the card uses: `SND_OBJECTS`, 256, at once (`E_FULL` past them; 32 to OODOS 2.12, the sound group's
interface 2). An object is the program's that made it, and is freed by
[`SND_FREE`](03-function-reference.md#os-1104) (the card stops it first if it plays), or at the close or the
program's end. A command naming a handle that isn't one of the card's objects is `E_NOTFOUND`.

A few of the card's commands free an object themselves: `SOP_STREAM_CLOSE` (OODOS frees its handle with it), and
`SOP_BANK_FREE` and a `SOP_MUSIC_PLAY` that asks for its block to be freed at its end (OODOS isn't told: the handle
stays the program's until `SND_FREE`, which then returns 0, or the close).

## Loading

[`SND_LOAD`](03-function-reference.md#os-1103) is how bytes reach the card: one of the card's loads, with the bytes
from the program's memory. The loads are the card's: `SOP_TUNE_LOAD` (a `.sid` file, whole), `SOP_SAMPLE_LOAD` (a
sample), `SOP_EFFECT_LOAD` (a table of effect definitions), `SOP_MUSIC_LOAD` (a note block), `SOP_MOD_LOAD` (a
`.mod` file, whole) and `SOP_STREAM_DATA` (a chunk into an open stream). Their arguments are the card's, but for the
handle at +0 of a new object, which OODOS chooses, and the length, which OODOS puts in from the block's. The bytes
may be anywhere in the program's own memory below `$F00000`, across banks (OODOS 2.18: another program's, or
OODOS's, is `E_BADARG`); OODOS moves them by DMA and waits for the card's check of what came. What the card reports
of the load (a tune's songs and clock, a MOD's samples, positions, patterns and restart) comes back in the block's
`SNL_RESULT`. A load the card can't parse is `E_BADARG`; the object isn't made.

```c
/* A MOD file already read into `buf`, `len` bytes: loaded, then played from its first position, looping. */
unsigned h, e;
uint8_t r[8], a[11] = { 0 };

e = snd_open();
if (!e)
    e = snd_load(SOP_MOD_LOAD, 0, 0, buf, len, &h, r);  /* r[0] samples, r[1] positions, r[2] patterns */
if (!e) {
    a[0] = (uint8_t)h;
    a[1] = (uint8_t)(h >> 8);
    a[3] = SMF_LOOP;
    e = snd_cmd(SOP_MOD_PLAY, a, sizeof a, 0, 0);
}
```

## Loading from a file

[`SND_FLOAD`](03-function-reference.md#os-1106) is `SND_LOAD` with its bytes from a file the program has
open ([chapter 5](05-files.md)), on any volume, OOFS or CP/M: the same loads, the same arguments, the same results.
The block names the file's handle where `SND_LOAD`'s names the bytes, and the length counts from the file's
position, 0 meaning the rest of the file. OODOS reads the file a piece at a time into a buffer of its own and moves
each piece to the card by DMA, so the program never holds the whole of it: a sample or a MOD larger than the
program's memory loads as easily as a small one. On success the block's `SNL_LENGTH` is the bytes loaded and the
file's position is past them; a stream's chunks can come from one file, a call each.

OODOS checks the file before it asks the card: a handle not open, no bytes from the position, or a length past the
end are refused with nothing made. A read error part way, or a load the card refuses once its bytes have come,
frees the object the load would have made; the file's position is then wherever the reads stopped.

```c
/* A sample of any size, from SAMPLES:DRUMS.RAW: signed, 16,000 Hz, no loop. */
unsigned fh, h, e;
unsigned long n;
uint8_t a[18] = { 0 };

a[6] = 1;                               /* signed */
a[8] = (uint8_t)16000u;
a[9] = (uint8_t)(16000u >> 8);
e = fs_open("SAMPLES:DRUMS.RAW", FSO_READ, &fh);
if (!e) {
    e = snd_fload(SOP_SAMPLE_LOAD, a, sizeof a, fh, 0, &h, 0, &n);   /* 0: the whole file; n the bytes */
    fs_close(fh);
}
```

### A load that returns at once

(OODOS 2.18, the group's interface 4) `SND_FLOAD` waits until the card has every byte, which for a song of 128 KB is
a long while in a game's frame. With `SNL_FLAGS`'s `SLF_NOWAIT` (the C wrapper `snd_fstart`) it returns as soon as
the card has taken the load: A the object, `SNL_LENGTH` the bytes it will load. OODOS moves the bytes while the
program goes on, and says when they have all come, or why not, by a `SEV_LOADED` event ([Events](#events)): status 0
or the error `SND_FLOAD` would have given, +0-1 the object, +2-5 the bytes loaded, +6-7 the first two bytes of the
card's results (a MOD's samples and positions). On a failure the object is already freed when the event comes. The
event comes only if the program listens for the card's events; the load runs all the same.

One such load moves at a time: another with the flag is `E_BUSY` until its event. While it moves, the program's
other calls of the group run at once (a frame's effects play, volumes change, another stream is fed), but for the
ones that would meet the load, which wait for its end and then go on: another load, `SND_FREE` of the loading
object, a command naming it (a stream's `STREAM_NEXT` by either handle), `SOP_PLAY` while a sample is loading (its
effect may use it), and `FS_CLOSE` of the file. The program's own reads and seeks of the file go through and don't
change what is loaded: the load keeps its own place, and the position stays the program's, so a seek then a read
in two calls reads where the program sought, and after the load the position is where the program left it (where
the load began, if it didn't move it), not past the bytes loaded. The load counts
as one of the program's threads while it moves (`TH_MAX`; `E_FULL` with all taken). `SND_CLOSE` and the program's
end stop it within a piece of the file, free its object and send no event.

```c
/* A song's MOD, 128 KB, loaded while the game runs; played when it has come. */
unsigned fh, h, e;
unsigned long n;
struct in_sound ev;
unsigned got;

in_open(INK_SOUND, 0);
e = fs_open("GAME:MUSIC.MOD", FSO_READ, &fh);
if (!e)
    e = snd_fstart(SOP_MOD_LOAD, 0, 0, fh, 0, &h, &n);
/* ... frames, each with its effects, reading the input queue ... */
in_read((struct in_event *)&ev, 1, 0, &got);
if (got && ev.kind == IEK_SOUND && ev.event == SEV_LOADED && !ev.status) {
    fs_close(fh);
    /* ... the MOD played ... */
}
```

## Commands

[`SND_CMD`](03-function-reference.md#os-1105) sends one of the card's commands, its arguments as the card takes them,
and gives back the card's reply: as many of its bytes as the block's room holds. The commands, by what they do:

| | The card's commands (`SOP_`) | Needs the card held |
|---|---|---|
| Everything | `STOP` | yes |
| Tunes (`.sid`, on the 6510 and the SIDs) | `TUNE_PLAY`, `TUNE_STOP`, `TUNE_PAUSE`, `TUNE_RESUME`, `TUNE_INFO` | yes |
| | `TUNE_STATUS` | no |
| The sound bank (the ES5503) | `EFFECT_DEF`, `PLAY`, `VOICE_STOP`, `BANK_FREE` | yes |
| Music (note blocks) | `MUSIC_PLAY`, `MUSIC_STOP`, `MUSIC_PAUSE`, `MUSIC_RESUME`, `MUSIC_THRESH` | yes |
| | `MUSIC_STATUS` | no |
| Streams | `STREAM_OPEN` (OODOS's handle, in A), `STREAM_END`, `STREAM_NEXT`, `STREAM_PAUSE`, `STREAM_RESUME`, `STREAM_FLUSH`, `STREAM_STATUS`, `STREAM_CLOSE` | yes |
| The tone generator | `BEEP` | yes |
| The mix | `VOLUME`, `MIX`, `EQ`, `EQ_ALL`, `EQ_ON` | yes |
| | `VIS`, `SIDREGS`, `LEVELS` | no |
| MOD | `MOD_PLAY`, `MOD_STOP`, `MOD_PAUSE`, `MOD_RESUME`, `MOD_INFO` | yes |
| | `MOD_STATUS` | no |
| The card | `INFO` | no |

Any other opcode is `E_BADARG`: the loads are `SND_LOAD`'s and `SND_FLOAD`'s, the bell is the console's, the boot
sound is the ROM's, and the card's memory, firmware and event commands are OODOS's. `MUSIC_THRESH` (+0 the
threshold, 0 off) asks for a `SEV_MUSIC_COUNT` event when the notes waiting fall below it: an event a program sees
only as the next section says.

**Status records.** A program reads a player's state by its status command, whether or not it takes the card's
events. The records are 1.x's SN_ records in the OO-2's form, their lengths os.inc's `SNR_`:

| 1.x's (OODOS 1.0, function 82) | The OO-2's command | Its bytes |
|---|---|---|
| `SN_IDENTIFY` | `SND_INFO` (the card, the store, the holder), and `SOP_INFO`'s report in it | 32; 16 |
| `SN_TSTATUS` | `SOP_TUNE_STATUS` | 18 |
| `SN_TINFO` | `SOP_TUNE_INFO` | 104 |
| `SN_MSTATUS` | `SOP_MUSIC_STATUS` | 24 |
| `SN_LEVELS` | `SOP_LEVELS` | 10 |
| `SN_VIS` | `SOP_VIS` | 98 |
| `SN_SIDREGS` | `SOP_SIDREGS` | 50 |
| (none) | `SOP_STREAM_STATUS`, `SOP_MOD_STATUS`, `SOP_MOD_INFO` | 21, 16, 28 |

Each record's fields are the card's (oo-2's `hw/design.md`, "Sound", "The replies' results"). A MOD's status, for
example: +0 the state (0 stopped, 1 playing, 2 paused, 3 ended), +2-3 the MOD, +4 the position, +5 its pattern, +6
the row, +7 the speed, +8 the tempo, +10-13 the milliseconds played.

```c
uint8_t st[SNR_MODSTATUS];
unsigned n = sizeof st;

if (!snd_cmd(SOP_MOD_STATUS, 0, 0, st, &n) && st[0] == 1)
    /* playing: position st[4], row st[6] */;
```

**A beep** is the card's tone generator, `SOP_BEEP`: +0-1 the pitch in Hz (20-20,000), +2-3 the length in ms, +4 the
volume (0: the card's default). A second beep, or the bell, takes its place.

## Events

The card's own events (a tune started or ended, a voice done, music's count and end, a stream's need
for data, its underruns and end, the beep done, a MOD's position and end) come to the program that holds the card,
in the **input queue** ([chapter 7](07-devices.md#input)), if it asks: it owns the input device too
([`IN_OPEN`](03-function-reference.md#os-1200)) with `INK_SOUND` (`$20`) among its kinds. Each is an `IEK_SOUND`
(6) event, 16 bytes as every input event is, read by [`IN_READ`](03-function-reference.md#os-1202) with the keys
and the mouse, in the order they came:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 1 | `IE_KIND` | `IEK_SOUND` |
| 1 | 1 | `IE_FLAGS` | `IEF_LOST` (the queue was full before it) |
| 2 | 1 | `IES_EVENT` | the card's kind, `SEV_` |
| 3 | 1 | `IES_STATUS` | 0, or the card's error |
| 4 | 4 | `IE_TIME` | when the card had it, in `TM_MS`'s milliseconds |
| 8 | 8 | `IES_DATA` | the card's payload, its first 8 bytes |

| `SEV_` | | `IES_DATA` |
|---|---|---|
| `TUNE_STARTED` | `$20` | +0-1 the tune, +2-3 the song |
| `TUNE_STALL` | `$21` | +0-1 the tune, +2-5 ms since its last play call |
| `TUNE_JAM` | `$22` | +0-1 the tune, +2-3 the 6510's address |
| `TUNE_ENDED` | `$23` | +0-1 the tune, +2-5 ms played |
| `VOICE_DONE` | `$30` | +0 the voice, +1 the effect |
| `VOICE_STOLEN` | `$31` | +0 the voice, +1 the effect, +2 the priority that took it |
| `MUSIC_MARK` | `$40` | +0 the voice, +1 the marker, +2-3 the block |
| `MUSIC_COUNT` | `$41` | +0-1 the notes waiting, +2 the threshold (`MUSIC_THRESH`'s) |
| `MUSIC_DONE` | `$42` | +0-1 the last block, +2-5 ms played |
| `NEED` | `$50` | +0-1 the stream, +2-5 its room in bytes, +6-7 ms buffered (`$FFFF`: more) |
| `UNDERRUN` | `$51` | +0-1 the stream, +2-5 the frame position, +6-7 the underruns so far |
| `UNDERRUN_END` | `$52` | +0-1 the stream, +2-5 the frame position, +6-7 the frames missed |
| `TRACK` | `$53` | +0-1 the stream playing now, +2-3 the one that ended |
| `STREAM_ENDED` | `$54` | +0-1 the stream, +2-5 the frames played |
| `BEEP_DONE` | `$60` | |
| `MOD_POSITION` | `$80` | +0-1 the MOD, +2 the position, +3 its pattern |
| `MOD_ENDED` | `$81` | +0-1 the MOD, +2-5 ms played |
| `LOST` | `$12` | the card dropped events to a full ring: +0-1 how many |
| `LOADED` | `$10` | (OODOS 2.18) OODOS's, not the card's: [a load that returned at once](#a-load-that-returns-at-once) has ended; `IES_STATUS` 0 or OODOS's error (`E_`), +0-1 the object, +2-5 the bytes loaded, +6-7 the card's results' first two bytes |

A payload longer than 8 bytes keeps its +6-9 at +6-7, `$FFFF` if it doesn't fit (`NEED`'s ms buffered;
`UNDERRUN`'s counts). A kind not listed is a later card's: a program ignores it, as it ignores any event kind it
doesn't know. The events come only while both hold: the card and the input device are the same program's, and
`INK_SOUND` is on. Otherwise OODOS doesn't ask the card for them and none is queued, so the bell rung for another
program, or a card held by a program that doesn't listen, puts nothing in anyone's queue. Turning `INK_SOUND` on
throws away what the card had before; the input queue's 64 events are shared with the other kinds (`IEF_LOST` marks
the next one after a loss).

```c
/* A MOD played once, to its end: the program waits for the card to say so. */
struct in_sound ev;
unsigned got;

in_open(INK_SOUND, 0);
/* ... the MOD loaded and played without SMF_LOOP ... */
do
    in_read((struct in_event *)&ev, 1, IRF_WAIT, &got);
while (ev.kind != IEK_SOUND || ev.event != SEV_MOD_ENDED);
```

## Errors

The sound group's: `E_NODEV` (no sound card, at `SND_OPEN` and the commands that read its state), `E_NOTFOUND` (no
one holds the card, or an object not the caller's), `E_BUSY` (another holds it), `E_FULL` (256 objects), `E_BADARG`
(a block's length, an operation not listed, arguments over 252 bytes, a load's length 0 or its bytes reaching
`$F00000`). The card's own refusals become:

| The card's status | The error |
|---|---|
| unknown command | `E_UNSUPP` |
| a parameter, a length, a range, data that doesn't parse, a state the command can't be given in, a handle of the wrong kind | `E_BADARG` |
| no such handle | `E_NOTFOUND` |
| no room in the store | `E_NOMEM` |
| busy (the chips a tune needs held by music) | `E_BUSY` |
| no answer within a second, a load whose bytes stopped coming, or anything else | `E_IO` |

## Not in 2.0

Deferred (after 2.0, an addition): streams fed by OODOS itself from a file at the card's `NEED` (a program feeds
them a chunk a call, from memory or by `SND_FLOAD`); choosing which of the card's event groups come (OODOS asks for
them all, the program keeps what it wants); and the card's flash (its firmware, the boot sound).
