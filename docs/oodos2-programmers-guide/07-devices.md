# 7. Devices

The device groups give a program the machine's devices beyond the console and the card: the USB card's keyboard,
mouse and gamepads and the game port as events (group `$12`), the clocks and the VIA's timer 1 (`$13`), COM2
(`$14`), and (OODOS 2.14) the OO-AP, the math card (`$15`). Video (`$10`, [chapter 8](08-video.md)) and sound (`$11`, [chapter 9](09-sound.md)) follow the same rules,
and the sound card's events come through the input queue. Each call has its entry in
[chapter 3](03-function-reference.md); the design records are
[hw/future/s12a-devices.md](https://github.com/jeffersonjhunt/oodos/blob/4d45093b7e96757ea378687726bd7086a0085df6/hw/future/s12a-devices.md) and, for the sound card's events and loads from a file,
[hw/future/s12e-loads-events.md](https://github.com/jeffersonjhunt/oodos/blob/059d8b4818349e99e9167eca4d20e20c40bb4d3f/hw/future/s12e-loads-events.md).

## The rules every device group shares

**A program opens a device and owns it.** The open (`IN_OPEN`, `TM_OPEN`, `SIO_OPEN`) makes the caller the device's
owner, by its process ID, the same ID its memory and its files carry. The device stays the program's until it closes
it or ends.

**An exclusive device has one owner at a time.** Another open is `E_BUSY`, the owner's own second open included.
Every device of groups `$12`-`$15` is exclusive: the input device, timer 1, COM2 and the OO-AP. A group whose device can be shared says so in its
own section.

**A call on a device the caller hasn't opened** is `E_NOTFOUND` if no program has it, `E_BUSY` if another has. A call
that only reads a state any program may see (`IN_STATUS`, `TM_INFO`) and a clock's calls (`TM_MS`, `TM_TICKS`,
`TM_SLEEP`) need no open.

**OODOS puts a device back.** The close, and the owner's end however it comes (its exit, a fault, Break), leave the
device as it was before the open: every setting the program could change is restored, the device's interrupts are as
OODOS keeps them, and what was waiting for the program (events, bytes) is thrown away. At a program's end OODOS
closes its files first, then its devices, then frees its memory, the order a program's own clean exit would take. A child that a program runs (`PROC_RUN`) owns its own devices;
they are put back at its end, the parent's stay its parent's.

**A card that isn't fitted** (or is earlier than the revision OODOS drives) is `E_NODEV`, 24, at the open.
**Every card at its revision or later** (OODOS 2.1): the USB card at `$B2` to `$BF`, the SD card at `$72` to `$7F`,
the serial card at `$61` to `$6F`, the sound card at `$A3` to `$AF`. A card's ID byte is its hardware, its board's
revision, and a later board revision keeps every register's meaning of the one before and only adds (oo-2's
`hw/design.md`), so OODOS drives it as the revision it knows, and says so at boot (the User's Guide, [chapter
1](../oodos2-users-guide/01-starting.md#the-boot)). OODOS 2.0 takes each card at its one revision.

**A card's firmware** says what it can do, beside the ID byte: a register card with firmware (the USB card) reports
its version and feature bits under its ID byte, and a protocol card in `DP_FWVER` and `DP_FEATURES`. OODOS uses an
addition only when the firmware's feature bit says it is there, never by the revision or the version: **Caps Lock**
is the USB card's firmware 1.1 feature (its feature bit 0), which firmware 1.2 doesn't have. A card or firmware newer than OODOS knows is driven with
what OODOS knows, and the boot says so. The group is there all
the same: its version in `OS_VERSION`'s table says what the calls are, not what cards the machine has.

**Each group has its own interface version** in `OS_VERSION`'s table (`OS_IFACE_IN` 2 at 2.0, 3 at 2.1, 4 at 2.7;
`OS_IFACE_TM` and `OS_IFACE_SIO` 1; `OS_IFACE_AP` 1 at 2.14, 2 at 2.18). A program tests it with `>=`, as every version ([chapter 1](01-the-system-call.md#versions)).

**The calls are the other groups' kind:** a byte or word in A, a block by a pointer in A and Y with its length word
first, the result in A with carry clear, or carry set and an error from chapter 1's one set. A block that OODOS fills
takes its room from its length word and is filled with as much as fits.

## Input

Group `$12`. The USB card's events, in a queue of the program's own, apart from the console's keys:

- **a key** pressed or released (`IEK_KEY`): its USB HID usage, the modifiers as they stand after it, and, on a press
  that makes one, the character the card made of it (`IEF_CHAR`). A key held repeats as the card repeats it: an event
  of its own with `IEF_REPEAT` and the character, and no release until the key is let go;
- **the mouse** (`IEK_MOUSE`): its movement and wheel since the last event, and its buttons; in absolute mode
  (`IN_CONFIG`) its position within the limits;
- **the game port** (`IEK_GAME`): its three buttons when they change, with the four paddles as they are;
- **a gamepad** (`IEK_PAD`): its buttons when they change, the pad's number in `IE_UNIT`;
- **a device** plugged in or out (`IEK_DEVICE`): the card's `DEVICES` and `PADS`;
- **the sound card's events** (`IEK_SOUND`, kind `INK_SOUND`): a tune's, a voice's, music's, a stream's,
  the beep's or a MOD's, for an owner that also holds the sound card ([chapter 9](09-sound.md#events)). They come
  only while both are the same program's; a program that doesn't hold the card, or doesn't ask, gets none.

A program ignores an event kind it doesn't know: a later OODOS may add kinds, each behind a kind bit the program
asks for, so an old program asks for none of them.

Each event is 16 bytes, timestamped in milliseconds by `TM_MS`'s clock (a sound card's event, when the card had it). The program chooses the kinds at the open
and changes them with `IN_ENABLE`; a kind not enabled makes no events. It reads with `IN_READ`, waiting or not,
throws away what is waiting with `IN_FLUSH`, and sees the device's state now (and who owns it) with `IN_STATUS`.
A program that has other work at set times (a cursor to blink, a clock to tick) waits with `IN_WAIT` (interface 4):
asleep until an event comes or a number of milliseconds pass, whichever is first, the events left for `IN_READ`. So it
uses no CPU while nothing happens, and polling the queue in a loop is never needed.

**The queue** holds `IN_QUEUE` events (64; a program doesn't rely on the number). When it is full the newest event is
dropped and counted (`ISB_LOST`), and the next event put carries `IEF_LOST`, so a program knows its picture of the
keys or buttons may be out of date and can ask `IN_STATUS`. A key's character goes with its press: a press dropped
takes its character with it.

**The console still has the keyboard** unless the owner says otherwise. By default every character typed also goes
to the console, as it does with no owner, so `CON_IN` and the shell's ^C work as ever. An owner that opens with
`INO_TAKE` keeps the characters typed while it is the foreground
([chapter 2](02-programs.md#programs-side-by-side)), waiting in a call or not, to itself: they come in its key events only.
A program it runs (`PROC_RUN`) has the console's keys as usual, and the close gives them back. COM1's keys are the
console's alone; they make no events. **Break** stays Pause's NMI on the USB card, whatever the owner does, and ends
the program as it always does.

**The keyboard's settings** are the owner's while it holds the device: the repeat's delay and rate, the layout the
card makes characters by, the lights, Caps Lock (interface 3), and the mouse's mode and limits (`IN_CONFIG`). They go
back at the close. Caps Lock is the keyboard's own key: the USB card's firmware 1.2 (the current card, kit
`oo2/0.14`) keeps no Caps Lock, so letters come as typed, its light is only a light, and `IN_CONFIG`'s `ICW_CAPS` is
refused with `E_NODEV`. Earlier firmware kept a Caps Lock of its own in the card, on from power-up and toggled by its
key: firmware 1.1 (its feature bit 0) lit its light from that state, and `ICW_CAPS` reads and sets it there (OODOS
2.1); on an unversioned card or firmware 1.0 its light is only a light, and `ICW_CAPS` is refused with `E_NODEV`.

## Timing

Group `$13`. Two clocks any program may read, a sleep, and a timer to own:

- **`TM_MS`**: the milliseconds since the machine started, 32 bits: the north bridge's counter, as the kernel's mirror
  holds it. Every input event's `IE_TIME` is on this clock.
- **`TM_TICKS`**: the kernel's ticks since then; a tick is `TIB_TICKMS` milliseconds (`TM_INFO`).
- **`TM_SLEEP`**: waits A milliseconds, by `TM_MS`, with interrupts on. Break ends the program, as it does while it
  waits for a key.
- **Timer 1**, the serial card's VIA's: after `TM_OPEN` the program drives it itself, writing the VIA's registers at
  `$F86040`: timer 1's counter (`T1CL`, `T1CH`) and latches (`T1LL`, `T1LH`) and `ACR`'s bits 7-6 (its mode; the rest
  of `ACR` kept as read), and polling `IFR`'s timer 1 flag, bit 6. It never writes `IER`: timer 1's interrupt stays
  off, and the program polls. `TIB_VIAHZ` is the clock the timer counts. The close, or the program's end, puts
  `ACR`'s bits 7-6 and the latches back. Timer 2, the rest of the VIA and its ports are OODOS's.

The date and the time of day are group `$00`'s (`OS_TIME_GET`). There is no periodic callback: a program that
wants a beat polls timer 1 or `TM_MS`.

## Serial

Group `$14`. COM2, the serial card's second port, for a program to own; COM1 is the console's, and `SIO_OPEN`
refuses it (`E_BUSY`).

The open sets 9,600 baud, 8 data bits, no parity, 1 stop bit and no flow control, with DTR and RTS asserted; the
program changes them with `SIO_CONFIG` (50 to 115,200 baud, 5 to 8 bits, any parity, 1 or 2 stop bits, RTS/CTS flow
control or none). From the open, **bytes received** go by COM2's interrupt into a buffer OODOS keeps for the program
(`SIO_BUFFER`, 128 bytes; a program doesn't rely on the number), which `SIO_READ` takes from, waiting or not. When the
buffer is full the rest wait in the UART's FIFO and, with flow control, RTS is dropped, so a sender that honours it
stops; nothing is lost until the FIFO itself overflows, which `SIO_STATUS` reports as `SSE_OVERRUN`. **`SIO_WRITE`**
queues every byte it is given for sending, waiting (using no CPU) while OODOS's transmit buffer is full; COM2's
interrupt sends them, with flow control only while CTS is asserted. `SIO_CONFIG`, `SIO_CLOSE` and the program's end
wait for them to go first. `SIO_STATUS` says how many bytes wait, the line errors since it was last asked (overrun,
parity, framing, break), the modem lines, and whether the buffer is full.

The close, or the owner's end, turns COM2's interrupt off, empties its FIFOs and puts its format, speed and modem
lines back as the open found them.

The serial card's printer port isn't a device in 2.0.

## The OO-AP

Group `$15` (OODOS 2.14). The OO-AP, the OO-2's math card in module 5, does floating-point and fixed-point arithmetic
in MBF (GW-BASIC's and the 6502 BASICs' formats), IEEE single and the integers, and turns numbers to text and back.
OODOS drives its **scalar unit**: one command at a time on eight registers, R0-R7. From 2.18 (interface 2) it drives
the card's other halves too, for the program holding it: its **jobs**, an operation over many elements of vector
memory sent through the card's command ring, and its **direct mode**, sixteen vector registers the program drives
itself ([the jobs and the direct mode](#the-oo-aps-jobs-and-direct-mode), below).

**One program holds the card at a time, and drives its registers itself.** `AP_OPEN` checks the card, clears it and
gives the caller the address of its registers (`$F85000`); from there the program makes no system call per
operation, which is what makes the card faster than the CPU's own arithmetic. `AP_CLOSE` gives it back. `AP_INFO`,
open to any program, says whether a card OODOS drives is fitted, its firmware, and who holds it.

**The mode** is the open's: `APM_ROUND` for nearest-even rounding (clear, MBF's, as GW-BASIC rounds), `APM_SINGLE`
for every result rounded to 24 bits. OOBASIC, from the release that uses the card, takes it in `APM_SINGLE` and keeps it for its whole session; a C
program takes it in `APM_ROUND | APM_SINGLE`. A program that finds it held (`E_BUSY`) says "OO-AP in use" and does
its arithmetic itself or ends; one that finds none (`E_NODEV`) uses the CPU's.

**What the holder may write**, as the card's host contract (ooap's `contracts/host.md`, at the release
`oodos2/ooap.pin` names) has them: `CMD`, `REGSEL`, `FMT`, `OPBUF` (8 bytes), `TEXT` (32 bytes), and `CONTROL`'s
`ROUND`, `SINGLE`, `IACK` and `RESET`, keeping `RUN` set and `IEN` and `STEP` clear: OODOS never turns the card's
interrupt on, so the holder polls `STATUS`'s `BUSY`. It never writes `UBRK` or the protocol's registers, from `+$080`.
An operation is the operand into `OPBUF` in `FMT`'s format, the command into `CMD`, `STATUS` read until `BUSY`
clears, then `ERRCODE`, and for a result `FST` and `OPBUF`.

**The open checks the card before it gives it**, and stops at the first failure: module 5's ID byte the OO-AP's
(`$51` or a later revision, driven as `$51`) and its protocol registers an OO-AP's, and its firmware's `DP_FWVER` the
host contract's major with at least its minor (else `E_NODEV`); then the firmware ready, its microcode up, `OPBUF`
holding what is written to it, a known sum and a divide by zero answered as they should be, and every command done
in time (else `E_IO`). A card that fails is never given to a program.

**The close, and the holder's end** however it comes (its exit, a fault, Break), reset the scalar unit and zero R0-R7,
`OPBUF` and `TEXT`, and leave `CONTROL` at `$02`: no number one program left reaches the next. From 2.18 they also
stop what the holder left running (a transfer, a batch, a direct-mode run), and free its vector memory, its
direct-mode programs and its overlay, and clear the vector registers, as the card's reset table has it for a close.

### The OO-AP's jobs and direct mode

From OODOS 2.18 (group `$15`'s interface 2). Every call here is the holder's alone: one from a program that doesn't
hold the card is `E_NOTFOUND` if no one does, `E_BUSY` if another does. The card's own words for what each does are
its host contract (ooap's `contracts/host.md`, at the release `oodos2/ooap.pin` names); OODOS passes the card's
records and statuses on as they are.

**Vector memory** is the card's 1 MB, in **handles**. `AP_ALLOC` gives one, zeroed, and its number (1-255);
`AP_FREE` frees it. `AP_WRITE` and `AP_READ` move bytes between the program's memory and a handle by DMA (the
controller's channel 4); `AP_FLOAD` moves an open file's bytes straight into a handle, as `VID_FLOAD` does into a
surface, so a level's data never passes through the program's memory. The numbers OODOS gives are the card's own,
so a job's record names them as they are.

**A job** is the card's `JOB` record, 44 bytes: an operation, its format and widths, a count, and three operands, each
a handle, its first element and its strides. `AP_JOB` sends one; `AP_BATCH` sends up to 16 in order, with a write
before them and a read after, as one call. Either waits for the result, or with `APJF_NOWAIT` comes back at once
and is asked again with `APJF_POLL` (A 1 while it still runs; `E_NOJOB` with nothing to poll). The results are the card's: the status (0, an
exception, or a refusal), the elements done, the first exception's element, and for a batch which record they are
from. An overlay of the card's microcode (a `.MC` file) gives jobs of its own, operations `$80` on: `AP_UCLOAD`
loads one from memory, `AP_UCFLOAD` from an open file, which may be one inside the program's own bundle
(`NAME.APP/OVERLAY.MC`). A refused overlay says why in the block: the card's status and reason.

**The direct mode** is the card's sixteen vector registers of 64 bytes, its SIMD instructions on them, and
prepared programs. `AP_PROG` defines and frees the programs; `AP_DIRECT` gives the holder the direct registers
until `AP_CLOSE`, as `AP_OPEN` gives it the scalar unit, at the same address. From there a question is the
operands written through `DIN`, an instruction issued by `DOP`'s last byte or a program by `DRUN`, `DSTAT` read
until `BUSY` clears, and the answer read through the window `DWIN`: no system call, so a small question costs a few
microseconds.

**What OODOS keeps** while a program holds the card: the **command ring**, the **event ring** and the **protocol's
registers** (from `+$080`: `DP_CTRL`, the rings' heads and tails, the doorbell). The holder never writes them; its
jobs, transfers and overlays go through the calls above, and OODOS keeps their order. The holder may write the
scalar unit's registers (above) and the direct mode's: `DIN`, `DWPTR`, `DRPTR`, `DOP`, `DRUN`, `VL` and the rest
of `$30`-`$6F` as the host contract has them.

**Threads.** OODOS's calls take turns: one of a program's threads in a group `$15` call holds the card's calls
until it returns, so two threads' commands never mix in the ring, and each gets its own results. The direct
registers are one set, and the card can't tell two threads apart, so **the program's threads take turns on them
too**: a question (the writes through `DIN`, the run, and the reads of its answer) is one thread's, with nothing
from another between. A program whose threads both ask takes a lock of its own around each question (oocc's
wrappers, when they come, take one); assembly that drives the registers itself keeps them to one thread, or takes
the same lock.

**The two paths share the card.** A direct instruction runs beside a ring job; a job a direct program names waits
for a ring job to end. A direct question sees a ring command's effects only once that command has ended: a program
that loads its data through the ring has it once the call returns.

**What a small job costs**, measured on the emulator (`test_oo2_ooap`'s `a_small_job_each_way_measured`, run with
`OODOS_MEASURE=1`; the OO-2's CPU at 10.23 MHz, ooe-6502 at oodos's pin, which runs a built-in job at once, so the
ring's figure is OODOS's own work and the card's ring), a `VADD` of 16 32-bit integers:

| Path | CPU cycles | Time |
| --- | --- | --- |
| Through the ring: `AP_JOB`, waited for (the call alone) | 3,481 | 340 µs |
| Direct: `DOP` written, `DSTAT` read until `BUSY` clears | 41 | 4.0 µs |

These are a measurement, reported and not a promise: the card's own time for a job isn't modelled yet, and the
figure moves with OODOS's code. The ring is for work over many elements, where its fixed cost is spread; the direct
mode is for small questions asked often.
