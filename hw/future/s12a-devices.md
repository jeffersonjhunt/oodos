# Stage S12a: the device groups for input, timing and serial #

What part S12a of [stage S12](oodos2.md#the-staged-plan) built, on branch `feat/s12a-devices` (2026-12-04; the owner
approved it that day): three device groups, `$12` input, `$13` timing and `$14` serial, and the rules every device
group shares ([D10's common rules](oodos2.md#the-device-groups-common-rules)), which S12b (video, `$10`) and S12c
(sound, `$11`) follow. Each choice D1-D14 didn't settle is marked **PROPOSED**, with a recommendation; they are
gathered at the end. The book is [the Programmer's Guide, chapter 7](../../docs/oodos2-programmers-guide/07-devices.md),
with an entry for each call in chapter 3.

**The short version.**

- **The shared rules** in one file, `oodos2/kernel/dev.s`: a device's owner byte holds its program's process ID (S3's
  owner); `dv_claim` (`E_BUSY` if held), `dv_mine` (`E_NOTFOUND` none, `E_BUSY` another's), the block and buffer
  helpers; and `dev_end`, which `prog_end` calls after `ofs_end` and before `k_owner_free`, so a program's devices
  are put back however it ends.
- **Input** (`input.s`, over `kbd.s`'s USB driver): seven calls, 16-byte events in a 64-event queue apart from the
  console's key queue. One driver reads the card: its handler hands the ISR bits to `in_service` while a program
  owns the device, then the key's character to `in_char`, which says whether the console has it too.
- **Timing** (`time.s`): six calls; timer 1 opened exclusively and driven by the program's own register writes; the
  kernel restores `ACR`'s bits 7-6 and the latches.
- **Serial** (`serial.s`): six calls; COM2 by its receive interrupt (on the serial card's handler, ID 6, beside COM1's)
  into a 128-byte ring; send polled; COM1 refused.
- **One new error,** `E_NODEV` (24): a device's card isn't fitted. `OS_GROUPS` goes from 5 to `$15` (21): `$05`-`$11`
  have version 0 until their stages; `$12`-`$14` version 1. The shell's `VER` lists the groups whose version isn't 0,
  their numbers in hex.
- **Tests:** `test_oo2_dev`, twelve cases, with one C program (`progs/devt.c`, `DEVT` on the program card) that runs a
  script of calls from its command line. S4's and S8's tests follow the larger group table.

## What was built ##

| Part | Where |
|---|---|
| the shared rules | `oodos2/kernel/dev.s`; `oscall.s`'s `prog_end` (`dev_end` after `ofs_end`) and its group tables |
| input | `oodos2/kernel/input.s`; `kbd.s`'s USB handler split into `kb_usb`, which calls `in_service` and `in_char` |
| timing | the end of `oodos2/kernel/time.s` |
| serial | `oodos2/kernel/serial.s`; `kbd.s`'s serial handler calls `sio_irq` and leaves COM2's interrupt on while a program owns it |
| the names | `os.inc` and `os.h` (`tools/os_names.py` holds them together; its pattern takes the new prefixes) |
| the C wrappers | `oodos2/lib/os.c`: `in_*`, `tm_*`, `sio_*` |
| the shell | `VER`: only groups with a version, in hex |
| the books | the Programmer's Guide's chapter 7 (new), chapter 3's 19 entries, chapter 1's groups and errors, chapter 2's end of a program; the User's Guide's `VER` |
| the tests | `test/oo2/test_oo2_dev.cpp`, `test/oo2/progs/devt.c`; `test_oo2_call.cpp` and `test_oo2_shell.cpp` follow `OS_GROUPS` |

The entries say "Since OODOS 2.0-dev build 11": `OS_BUILD` is left at 10 on the branch (S12b builds beside it), and
the merge that lands the kernel's image raises it.

## The shared rules ##

Written once in [D10's common rules](oodos2.md#the-device-groups-common-rules) and in the book's
[chapter 7](../../docs/oodos2-programmers-guide/07-devices.md#the-rules-every-device-group-shares). In the kernel:

- **An owner byte a device,** in the kernel's bank, holding the process ID of the program that opened it (the ID
  `k_cur`'s record carries, S3's and S6's owner). 0 is free.
- **Close at the end:** `prog_end` runs `ofs_end` (files), then `dev_end` (devices), then `k_owner_free` (memory),
  for the ending program's ID. `dev_end` calls each group's `*_end` with the ID; each compares it with its owner
  byte and, if it matches, does what the group's close does. A fault's and Break's ends come through the same path.
- **The device is put back,** not just released: every register the owner could change is restored from what the
  open saved, the device's interrupts are as OODOS runs them without an owner, and what was queued for the owner is
  thrown away.
- **Errors:** chapter 1's set; `E_BUSY` for a device someone holds (the owner's second open included), `E_NOTFOUND`
  for a call on a device no one holds, and one new code, `E_NODEV`, at an open whose card isn't there.

## Input ##

**One driver.** `kbd.s` stays the card's only reader. Its handler (`kb_usb`, from the dispatcher's ID `$B` or
`kb_poll`) reads `ISR` and writes it back; with an owner, `in_service` drains the FIFO and the other sources for the
enabled kinds; then the `KEY` strobe, if set, is taken and its character goes to `in_char`, and to the console's queue
unless `in_char` says it is taken. With no owner the path is S4's P9's, unchanged.

**The keys.** Each FIFO pair (usage, flags) is an event, its modifiers tracked from the FIFO's own `$E0`-`$E7`
events so each carries the modifiers of its moment. The card makes a press's character in the same moment as its
FIFO event, so `in_char` puts the character into the pass's last non-modifier press (`IEF_CHAR`); a character with
no press in the pass is the card's repeat, an event of its own (`IEF_REPEAT`) with the usage held. A press dropped
for a full queue marks itself so its character is dropped with it, not turned into a repeat.

**The other kinds.** The mouse: `MX`'s low byte latches `MX`, `MY` and `MWHEEL`, one event a pass with `MBTN`. The
game port: an event when its buttons change, with the four paddles. The gamepads: an event for each pad whose buttons
changed, the changed bits in `IE_X`. A device plugged or unplugged: `DEVICES` and `PADS`. A kind enabled has its state
taken at that moment (`in_setkinds`), so its first event is a change, and the card's interrupt for it is turned on;
the keyboard's interrupt stays on always (the console's).

**The settings** (`IN_CONFIG`): `REPEAT`, `KBCFG`'s layout bits (bit 7, Pause's NMI, kept), `LEDS`, `MCTRL`, `MAXX`
and `MAXY`. The open saves them (`LEDS` can't be read: the kernel keeps what it last wrote); the close puts them
back.

**The test API drives it all:** `usb_key` and `type_usb` for keys, `pad` for a gamepad, and the USB card's own
`mouse_move`, `mouse_buttons`, `set_paddle` and `set_game_buttons` through `session().usb()`; `peek_io` reads the
card's registers back. Nothing was missing.

## Timing ##

`TM_MS` reads the millisecond mirror (`k_ms_read`), `TM_TICKS` the tick count; `TM_SLEEP` loops on `k_ms_read` with
interrupts on, checking Break as `CON_IN` does. `TM_OPEN` checks the serial card, claims timer 1, saves `ACR`'s
bits 7-6 and the latches and turns timer 1's interrupt off; the program then writes the registers itself (P5).
`TM_CLOSE` and the owner's end restore them, clear the flag (a read of `T1CL`) and keep the interrupt off.

## Serial ##

`SIO_OPEN` saves COM2's `LCR`, divisor and `MCR`, then sets 9,600 8-N-1, the FIFOs on and emptied, DTR, RTS and OUT2,
and the receive interrupt. The serial card's handler (`ser_irq`, ID 6) already serves COM1; it now calls `sio_irq`,
which drains COM2's FIFO into the ring while there is room, gathering `LSR`'s error bits. A full ring turns COM2's
receive interrupt off and, with flow control, drops RTS (`so_held`); the next read turns both back on. `SIO_WRITE`
waits for `THRE` (and CTS with flow control) and puts up to 16 bytes at a time. `SIO_CONFIG` checks every field first
and sets nothing if one is out of range. The close restores the saved registers.

The test API's `SerialCard` (`session().device("serial")`) gives COM2's far end: `send_paced` (honouring RTS),
`receive` with line errors, `on_transmit`, `set_cts`, and the UART's `divisor`, `lcr`, `mcr` and `ier`. Nothing was
missing.

## The tests ##

`test_oo2_dev` (twelve cases) boots the program card to the shell and runs `DEVT` with a script; each line it prints
is read back, and the machine is driven and read by the test API.

| Case | What it holds |
|---|---|
| key events | Shift and A down and up: four events, the modifiers of each moment, the press's character, timestamps between the machine's own readings of the mirror and rising; the console still gets the character |
| repeat and `INO_TAKE` | a key held past the delay repeats (`IEF_REPEAT`, the character each time); with `INO_TAKE` the console gets nothing, and after the close it gets keys again |
| mouse, gamepad, game port | each kind's event from the card's model: the mouse's movement and button, pad 0's button and its plug-in, the game port's button and paddle; `IN_STATUS` agrees |
| a full queue | 80 events into the queue: the kept and the lost add up to what was typed, the oldest kept in order, and the next event carries `IEF_LOST` |
| the settings | `IN_CONFIG` sets the card's registers (read back by `peek_io`), refuses a value out of range, and the close puts every one back |
| one owner | the owner's second open, a child's open and its calls on the parent's device are `E_BUSY`; a call on a device no one holds `E_NOTFOUND`; COM1 `E_BUSY`; the child's timer and COM2 are free to the parent once it ends |
| a fault and Break | a program holding all three devices, with every setting changed, ended by `BRK` and then by Break: every register as before, the keyboard the shell's again |
| the clocks | `TM_MS` is the mirror's; a 500 ms sleep takes 500-520 ms by `TM_MS` and by the machine's own cycle count; the ticks keep pace; `TM_INFO`'s VIA clock is the CPU's |
| Break asleep | Break ends a 60-second sleep at once |
| timer 1 | the program sets timer 1 free-running at 1 ms from `TIB_VIAHZ` and counts 200 periods by `IFR`: 195-205 ms by `TM_MS`; the close restores `ACR` and the latches |
| COM2 | configured (the UART's divisor and `LCR` read back), "hello" sent and seen at the far end, "world" received; refused configurations change nothing; the close restores the UART |
| errors, flow, a full buffer | a parity error reported once; with flow control nothing is sent while CTS is low; 256 bytes from a sender that honours RTS: RTS drops when the buffer fills, `SSF_HELD` says so, and every byte arrives, in order, with no overrun |

Proportional: no sizes or cycle counts are pinned; times are held to the machine's clock with the slack of the
program's own calls. The cases were written against the brief; their failures on the way were the kernel's (an
ownership test that `plx` broke, a dropped press's character turned into a repeat) or the test program's (vbcc drops a
`(void)` read of a volatile register).

## Choices (PROPOSED) ##

1. **P1. The owner is the process ID, and devices close between files and memory** (`prog_end`: `ofs_end`,
   `dev_end`, `k_owner_free`). *Recommendation:* keep: one tag for everything a program holds, and the same order
   as a clean exit.
2. **P2. Every S12a device is exclusive,** the owner's second open included (`E_BUSY`); a call on a device the caller
   doesn't hold is `E_NOTFOUND` (no one) or `E_BUSY` (another). *Recommendation:* keep: one keyboard event stream, one
   timer, one port; sharing any of them needs arbitration nothing has asked for.
3. **P3. Input: the console keeps the keyboard unless the owner takes it** (`INO_TAKE`), and then only while the owner
   is the running program; a child has the console's keys. *Recommendation:* keep fed-by-default: a program that only
   wants the mouse or gamepads loses nothing, ^C and the shell keep working, and a game that wants every key says so.
4. **P4. Input: one queue of 64 16-byte events, the newest dropped when full,** with `IEF_LOST` on the next and a
   count in `IN_STATUS`; COM1's keys make no events; `IN_STATUS` open to anyone. *Recommendation:* keep.
5. **P5. Timing: timer 1 by direct register access** after `TM_OPEN` (the counter, latches, `ACR`'s bits 7-6, the
   `IFR` flag; never `IER`), as 1.x's rule had it, rather than calls to set and read it. *Recommendation:* keep:
   a timer is used in tight loops, where a call costs more than the period, and the close restores what it could
   change.
6. **P6. No periodic tick callback in 2.0.** A callback would run in the interrupt's context, on the kernel's stack,
   with the kernel not reentrant and a program's fault there taking the kernel with it; doing it safely needs D8's
   scheduler. *Recommendation:* not in 2.0; a program polls timer 1 or `TM_MS`.
7. **P7. `TM_SLEEP` waits in a loop with interrupts on,** Break ending the program; there is no scheduler to give the
   time to (D8). *Recommendation:* keep; it becomes a real wait when the scheduler comes, with the same meaning.
8. **P8. Serial: COM1 refused** (`E_BUSY`: the console's). *Recommendation:* keep for 2.0: the console, Break's
   alternative and the shell are on it; a later version may lend it when the console is elsewhere.
9. **P9. Serial: the open's defaults** (9,600 8-N-1, no flow control, DTR and RTS asserted), **a 128-byte buffer by
   interrupt, send polled.** *Recommendation:* keep; a send buffer by the transmit interrupt can come later as the
   same call.
10. **P10. No printer port in 2.0.** Its enable shares a register with the printer lines (P15), and nothing uses it
    yet. *Recommendation:* add it after 2.0 as port 3 of the same group (`SIO_LPT`), an addition.
11. **P11. `E_NODEV` (24), one new error,** at an open whose card isn't fitted or isn't the revision OODOS drives;
    the group's version is reported all the same. *Recommendation:* keep: "no such device" is neither a bad argument
    nor a busy one.
12. **P12. `OS_GROUPS` is `$15`,** the table dense with zeros for `$05`-`$11`; `VER` shows only the groups that are
    there, in hex. *Recommendation:* keep; S12b and S12c fill `$10` and `$11` without moving anything.
13. **P13. Caps Lock can't be set.** The USB card keeps Caps Lock's state itself, and `LEDS` (write-only) lights the
    lamps without changing it, so `IN_CONFIG` sets the lamps only. *Recommendation:* raise with oo-2 (the card's
    owner): a `KBCFG` bit, or `LEDS` setting the state, would let a program set it; the call has room for it
    (`ICB_LEDS`'s bit 1). **(2026-12-05: built after 2.0 as an addition, [caps-lock.md](caps-lock.md): the card's revision 3,
    `KBCFG`'s bit 6, and `IN_CONFIG`'s own `ICB_CAPS`, the input group's interface 3; `ICB_LEDS` unchanged.)**

## For ooe-6502 ##

Nothing was missing from the test API for S12a: the keyboard, mouse, gamepads, game port and COM2's far end are all
reachable through it, so there is nothing to propose.
