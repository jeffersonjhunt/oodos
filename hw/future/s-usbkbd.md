# S4's P9: the USB keyboard on the console #

What the step after [S4](s4-oscall.md) built, on branch `feat/usb-keyboard` (2026-12-04; the owner approved it that
day): S4's P9, "a driver on S3's dispatcher with a key queue feeding `CON_IN` and `CON_STATUS`", a short step before
S8's shell. It follows D5 (a register driver for the USB card, the dispatcher's IRQs, Break on NMI) and keeps S4's
console group as it is: no call changed, no call added. Each choice D1-D14 and S4 didn't settle is marked
**PROPOSED**, with a recommendation; they are gathered at the end.

**The short version.**

- **A register driver** (`oodos2/kernel/kbd.s`) with two handlers on S3's dispatcher: the USB card's (ID `$B`, its
  key interrupt) and the serial card's (ID 6, COM1's receive interrupt). Both put keys into **one queue** in the
  kernel's bank.
- **`CON_IN`, `CON_STATUS` and the idle loop** read the queue, so the keyboard works at the idle prompt (echo, ^T,
  ^R) and in a program, as COM1 does. ^C is a key on both, as on COM1 before.
- **Break** stays the USB card's NMI (KBCFG isn't touched). One S4 gap closed on the way: a Break whose NMI lands
  inside an interrupt handler that interrupted a program's own code now ends the program (below).
- **The book:** the console group's introduction, `CON_IN` and `CON_STATUS` say input comes from COM1 and the USB
  keyboard; chapter 2's ^R, ^C and "While it runs" likewise.
- **Tests:** `test_oo2_kbd`, five cases, with a small program (`progs/keys.s`); S2's and S3's suites updated for the
  idle line and the two handlers now registered.

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/kbd.s` | the driver: `kbd_init`, the handlers `usb_irq` and `ser_irq`, the queue (`kq_put`, `k_key`, `k_keyhit`), COM1's hold and resume, `kb_poll`, the banner's line |
| `oodos2/kernel/irq.s` | `irq_count` taken out of `irq_unclaimed`, for a driver's source it doesn't serve |
| `oodos2/kernel/sysarea.s` | the dispatcher takes up a Break noted while its handler ran, on its way out |
| `oodos2/kernel/oscall.s` | `CON_IN` and `CON_STATUS` read the queue |
| `oodos2/kernel/boot.s` | `kbd_init` after `con_init`; the banner's "Keys:" line; the idle loop reads the queue; ^T's "Keys: n lost to a full queue" line; the idle line shortened to fit 80 columns |
| `oodos2/kernel/console.s` | `con_init` leaves COM1's input to `kbd.s` |
| `oodos2/kernel/kernel.inc`, `Makefile` | `KQ_SIZE`, the names, `kbd.o` |
| `test/oo2/test_oo2_kbd.cpp`, `progs/keys.s` | the cases below |
| `docs/oodos2-programmers-guide/` | chapter 2, chapter 3's console group, `CON_IN` and `CON_STATUS` |

`OS_BUILD` isn't raised here: the merge raises it, after S6's.

## The driver ##

**The USB card** (oo-2's `hw/design.md`, "The USB card"): `kbd_init` checks its ID byte is the OO-2's (`$B2`, as
the ROM does), registers `usb_irq` for ID `$B`, clears the strobe (a key from before the boot isn't queued) and ISR,
and turns on IEN's key bit alone. On each interrupt `usb_irq` writes ISR back (clearing it before KEY is read, so a
key after that interrupts again), then reads KEY: with its strobe set, KEYCLR is touched and the character, bit 7
gone, is queued. A release, or a key that cooks to nothing, sets ISR with no strobe and queues nothing. The cooked
characters are the card's: its layout, repeat and Caps Lock (on from power-up, so a letter comes as a capital and
Shift undoes it). KBCFG isn't written: Pause/Break pulls /NMI as the ROM set it and S2's take-over kept, so Break is
never a key. Without the card the banner says "Keys: COM1 (no USB card: its ID isn't $B2)".

**COM1** (PROPOSED, P1): on its receive interrupt, as the ROM's own `irq_serial` is: IER's data bit and MCR's OUT2
(which lets the UART's interrupt out to the card), set by `kbd_init` after `con_init` has set the UART up with its
interrupt off. `ser_irq` moves every byte COM1's FIFO holds into the queue while it has room. ID 6 is the whole
serial card's, so the handler then asks the bridge's poll whether the card still holds the line: if it does, the
source is one no driver serves (COM2, the VIA), and it does what S3's `irq_unclaimed` did for the whole card: COM2's
and the VIA's interrupts off, the IRQ counted and said from the idle loop (`irq_count`, split out of
`irq_unclaimed`), and a card still holding the line after that is S3's stuck card (`fault_stuck`). S3's test of an
unclaimed IRQ (the VIA's timer 1) runs unchanged through this path.

**No interrupts:** with interrupts off nothing comes into the queue by itself, so `k_key` and `k_keyhit` called so
read the cards themselves (`kb_poll`, which does the handlers' work with interrupts held off). `CON_STATUS` from a
program that has turned interrupts off still sees a key. The same covers a source whose ID couldn't be registered
(not possible at boot today: the IDs are free).

## The queue (PROPOSED, P2-P3) ##

`KQ_SIZE` = 128 bytes in the kernel's bank, both sources' keys in the order they reached it. The handlers put, the
main line takes: `kq_head` and `kq_tail` are bytes that only count up, so `head - tail` is the keys waiting, each side
writes only its own, and taking a key needs no interrupts held off (the putter stores the key before it moves
`kq_head`; the taker reads it before it moves `kq_tail`).

**When it is full**, the two sources differ, because only one can be made to wait:

- **the USB keyboard's key is dropped** (the newest goes; the keys waiting keep their order) and counted in
  `k_klost`, a word that stops at `$FFFF`. KEY holds one character and a new one replaces it, so the card can't be
  held off. ^T's status says "Keys: n lost to a full queue".
- **COM1's bytes stay in its FIFO:** `ser_irq` stops at a full queue, turns COM1's receive interrupt off and marks
  it held; the first key taken turns it on again, and what waited comes in. A sender that waits for the UART (the
  test rig does; a terminal with flow control can, once RTS follows it: P4) loses nothing. S2's test that types 30
  lines at the idle loop at once found this: with the bytes dropped instead, its paste lost 102 of its 230.

## Break, and the gap it closed ##

The Pause key's NMI and its key interrupt (a press sets ISR's key bit) come together now that the key interrupt is
on. When the IRQ is taken first, the NMI finds the dispatcher's code (bank 0 or 1), not the program's, and S4's
`nmi_k` notes it (`k_brk`) for the next safe place: a call's return, `CON_IN`'s wait or the idle loop. A program
spinning in its own code reaches none of them, so it went on running: `test_oo2_call`'s Break case failed. The
dispatcher now checks `k_brk` on its way out and, if set, goes to `nmi_k` with the stack as an NMI there would leave
it (the interrupted A, then the CPU's frame): a program's own code is ended at once; anywhere else the Break is noted
again and the `RTI` goes on. An NMI between that check and the `RTI` is noted and taken up at the next interrupt's
exit, the 10 ms tick's at the latest.

## The tests ##

**`test_oo2_kbd`,** on the emulator, kit `oo2/0.8`, booted as S4's tests boot; keys by the test API's `type_usb()`
and `usb_key()` (a HID usage at a time, at the keyboard's 8 ms pace) and `type()` on COM1. `progs/keys.s` says each
key it reads in hex after `CON_STATUS` says one is waiting, or (its `mode` byte) holds, reading nothing, until the
test sets `go`, then takes and counts every key waiting.

| Case | What it holds |
|---|---|
| keys on the USB keyboard reach `CON_STATUS` and `CON_IN` | ^R typed on the USB keyboard starts the program; "aZ9 " comes as `41 7A 39 20` (Caps Lock, Shift); ^C as `03`, a key; "." ends it, exit code 0 |
| COM1's and the USB keyboard's keys interleave in the order typed | eight keys alternating sources, each waited for, in order; then both typed at once with nothing waited for: every key arrives, each source's in its own order |
| a full queue drops the USB keyboard's newest keys, counts them, and holds COM1's | the program holding, USB keys typed until the kernel counts one lost (the queue's size isn't the test's); COM1 typed into the full queue, nothing more lost; then kept + lost = typed, the count in ^T's line, the idle loop echoing |
| the USB keyboard at the idle loop echoes and gives the status | the banner's "Keys:" line; "hello" typed on USB echoed (as capitals) on COM1 and the screen; ^T on USB gives the status, "Keys: 0 lost" |
| Break on the USB keyboard still ends a program waiting in `CON_IN` | after a key read, Pause: "ended by Break, exit code 7", nothing read after the key (Break isn't queued), the keyboard echoing at the idle loop after |

**The other suites:** S2's idle line (now "Idle: keys are echoed; ^T gives the status, ^R runs 02:0000.", which
fits the screen's 80 columns); S3's handler table holds `ser_irq` at ID 6 and `usb_irq` at ID `$B`, and its
unclaimed-IRQ case (the VIA's timer 1, ID 6) passes through `ser_irq`'s path. S4's Break case in a program's own
code is the one the dispatcher's change fixed.

**Proportional:** no mutants; no sizes or cycles pinned. The overflow case types until a loss is counted, so the
queue's size can change without touching it.

## The choices (PROPOSED) ##

1. **P1. COM1 on its receive interrupt,** into the same queue, beside the USB keyboard. *Recommendation:* as built.
   It was simple (the ROM does the same) and it puts both sources in one order; polling COM1 at `CON_IN` time would
   have ordered the two by when the kernel looked, not when they were typed.
2. **P2. One queue of 128 keys,** bytes only (no scan codes, no modifiers), in the kernel's bank. *Recommendation:*
   as built for the console. S12's input events (the card's raw event FIFO, the mouse, the pads) are a separate
   path for programs that want them, not this queue.
3. **P3. A full queue drops the USB keyboard's newest key and counts it; COM1's wait in its UART.** *Recommendation:*
   as built. Dropping the newest keeps what was typed first in order; COM1 can be held off, so it is.
4. **P4. COM1's RTS doesn't follow the hold.** *Recommendation:* drop RTS while COM1 is held, when a real terminal
   needs it (the emulator's sender already waits on the FIFO); one line in `kb_com1` and `kb_resume`.
5. **P5. Keys left in the queue when a program ends stay** for the idle loop, which echoes them (a Break doesn't
   empty it either). *Recommendation:* as built until S8; the shell may want a Break to throw away type-ahead.
6. **P6. KBCFG, LEDS and REPEAT are left as the ROM set them** (Pause to NMI, US layout, the card's Caps Lock).
   *Recommendation:* as built; a call to set the layout and repeat belongs with S12's input group.
7. **P7. A Break noted during an interrupt handler is taken up at the dispatcher's exit.** *Recommendation:* as
   built; it fixes S4's P7 for a program in its own code, which the key interrupt made certain to show.
