# A timed input wait: IN_WAIT, the input group's interface 4

Approved by the owner on 2026-12-10, for OODOS 2.7. Branch `feat/input-wait`.

## Why

D-Flat's OO-2 port has no way to sleep until something happens. When its queue is empty, `dispatch_message` calls
the port's `dfp_idle`, which is `PROC_YIELD`: the program gives way to others but never sleeps, so EDIT, Basic 1.0
and any D-Flat program keep the CPU busy while nothing happens ([dflat.md](dflat.md), "What doesn't fit": "no
blocking wait for input with a timeout"). `IN_READ` with `IRF_WAIT` sleeps, but without a limit, and D-Flat needs to
run again by a time even if nothing comes: the cursor blinks every 270 ms, the clock ticks every second, and its own
timers (the double click, a held mouse button's repeat) count the PC's 55 ms ticks.

## The call

**`IN_WAIT`, `$1207`**: the input group's next operation (freeze-2.0.md: a new function takes the next operation of
its group).

- **Entry:** A the most milliseconds to wait, 0-65,535. 0 waits not at all: it only says what is waiting.
- **Exit:** carry clear; A the events waiting in the queue (1 or more), or 0 if the time passed and none came. The
  events stay in the queue, for `IN_READ` to take: what came is told by reading it. So a program waits with
  `IN_WAIT` and reads with `IN_READ` as it always has, and a program that waits for nothing but its queue keeps
  `IN_READ`'s `IRF_WAIT`.
- **Errors:** `E_NOTFOUND`, no program has the device open; `E_BUSY`, another has (the device groups' rule, as
  `IN_READ`).
- **Break** (or `PROC_KILL`) while it waits ends the program, as in `IN_READ`.
- **C:** `unsigned in_wait(unsigned ms, unsigned *waiting)`: 0 and the events waiting (`waiting` may be 0), or the
  error.

*Why a function and not a flag on `IN_READ`:* a timeout on `IN_READ` would need its block to grow (a new length, a
new field, a new flag) and its exit to say "timed out" by `IRB_DONE` 0, which a 2.0 program could already see.
`IN_WAIT` takes no block, changes nothing of `IN_READ`'s, and leaves the events where they were, so a program like
D-Flat's port that reads them by its own rules (a pass stopping at each change of the buttons) is not made to take
them early. It is the smaller addition.

## How it sleeps

On its own kernel stack, as `TM_SLEEP` does: the deadline (now + A, on the millisecond mirror) is kept there, not in a
global, across each wait. Each turn:

1. an end pending (Break, a kill): the program ends;
2. a source not on its interrupt is read (`kb_poll`, as `IN_READ` does);
3. an event waiting: back, A the count;
4. the deadline reached: back, A 0;
5. else asleep on `WQ_INPUT` with the deadline (`sched.s`'s `k_sleepct`), with `iq_f` as the condition, the queue
   looked at again under the input lock first, so an event put between the look and the sleep isn't lost. `iq_put`
   (an event put, from the USB card's handler or the sound card's) wakes it, as it wakes `IN_READ`; the tick wakes it
   at the first tick at or after the deadline (every 10 ms). Then the turn again.

If a source isn't on its interrupt (the USB card's handler couldn't be registered: kbd.s polls it), step 5 yields
(`k_yield`) instead of sleeping, as `IN_READ` does in that case.

So it returns at most a tick late (10 ms; the test reports what it measures). That is fine for its use: D-Flat's
timers count 55 ms ticks, and the blink and the clock are 270 ms and a second.

**The wake's cost.** `iq_put` woke a reader by `k_wakeq`, which walks all `K_PROCS` (64) records under the
scheduler's lock looking for sleepers on the tag. Before, a busy D-Flat program was never asleep, so the walk never
ran (`k_nslp` 0); now each key paid it, about 0.2 ms on EDIT's median key. Only the device's owner reads the queue,
so `iq_put` now wakes the owner's record directly when it sleeps on `WQ_INPUT` (`input.s`'s `iq_wake`: `k_rec`,
`k_wake`), and calls `k_wakeq` only if another is still counted asleep there. `k_wakeq` itself is unchanged. (A first
try ended `k_wakeq`'s walk at the tag's last sleeper, for every tag; the sleeper counts were exact, but the shorter
wakes shifted the timing of the cards' locks enough that test_oo2_wait's VID_INFO and SND_INFO case, which passes on
main, saw the sound card's load already over when its second program asked. That change was taken back, so the other
waits keep 2.6.1's timing.)

## What wakes it: the USB card's interrupt

**The card interrupts for the mouse.** oo-2's hw/design.md, the USB card's registers: `IEN`'s bit 1 is "the mouse
changed", and "any of them, with its IEN bit, pulls /IRQ (ID `0xB`)". The emulator (ooe-6502
`components/devices/usb_card.cpp`) sets `IRQ_MOUSE` in `ISR` on a move (relative or absolute), a change of the
buttons and the wheel. The kernel already turns `IEN`'s bit on for every kind the owner enabled (`input.s`'s
`in_setkinds`): keys, the mouse, the game port, the gamepads and devices each interrupt, and the handler puts the
events (`in_service`, `iq_put`), which wakes the sleeper. The sound card's events (`INK_SOUND`) come by `in_sound`
into the same queue and wake it too. **No hardware change is needed.**

## Without a USB card, and under redirection

- **No USB card** (its ID isn't `$B2`-`$BF`): `IN_OPEN` fails with `E_NODEV`, so no one owns the device and `IN_WAIT`
  gives `E_NOTFOUND`, as every other input call does. A program with nothing to wait on but the time uses
  `TM_SLEEP`. D-Flat's port, with no device open, yields as before.
- **Redirection** (`<`, `>`, `PROC_STDIO`) is the standard streams', and the input device is not a stream: `IN_WAIT`
  waits on the owner's queue whatever its streams are, as `IN_READ` does. A job not in the foreground can't own the
  keys and the mouse (`IN_OPEN` parks it until `FG`), so it never waits on the person's input.
- **COM1's keys** (a serial terminal) go to the console's queue, not the input group's: `IN_WAIT` doesn't wake on
  them, as `IN_READ` doesn't read them.

## Its place in the frozen interface

An addition under freeze-2.0.md's rules: a new function (the group's next number), with **the input group's
interface version raised from 3 to 4** (`OS_IFACE_IN` in os.inc and os.h; `VER` shows `$12 4`), its entry in the
Programmer's Guide and its C wrapper in os.h. Nothing existing changes: every call keeps its number, registers,
blocks and meaning; no error code is added. A program detects it by `OS_IFACE_IN >= 4` in `OS_VERSION`'s table, or
by `IN_WAIT`'s `E_NOFUNC` on an older OODOS. OODOS's own version is not changed here, nor `OS_BUILD`
(the banner's build, which the version tests pin): 2.7's release raises them.

## D-Flat's port

Only the port's idle changes (`port/oo2input.c`), with one helper in the port's own part of `message.c`:

- **`dfp_idle`** waits with `IN_WAIT` until the soonest of: the cursor's next blink (`oo2screen.c`'s `dfp_blink_ms`,
  none while the cursor is hidden), D-Flat's soonest timer (`message.c`'s `dfp_timer_ticks`: the clock, the double
  click, a held button's repeat), and a second at most. A key, a move or a click ends it at once.
- It doesn't wait, but yields as before, while anything is still held on the port's side for D-Flat (events read but
  not yet passed, keys queued), when the device isn't open, or on an OODOS without `IN_WAIT` (its `E_NOFUNC`).
- **`message.c`** gains one function, beside `counttimers` in its `#ifdef OODOS2` part, the port's already: the ticks
  until the soonest of its three timers runs out, or 0 in a `handshake` (a busy caller letting messages flow: EDIT's
  load does one every 16 lines), so that pass only yields and the load isn't slowed by sleeps (found by
  test_oo2_dflat's loading cases). Its timers are its own statics, so this is the least that tells the
  port. (The undo work changes other lines of `message.c`; this touches none of them.)

## Tests, and what they measured (2026-12-10)

- **The kernel** (`test_oo2_wait.cpp`): `IN_WAIT` returns on a key, on a mouse move and on a button, with the
  events still queued; on its timeout with 0, the time it took reported, not pinned; asleep on `WQ_INPUT` meanwhile
  (switched out by a wait, not a yield), beside a program that spins; Break while it waits ends the program;
  `E_NOTFOUND` with no device open. Measured: 300 ms came back after 310, 50 after 58; a key, a move or a button
  some 200 ms into a 5 s wait ended it at 203.
- **EDIT idle** (`test_oo2_dflat.cpp`): EDIT left alone 2 s, the CPU sampled every 250 us: its idle context ran
  **98.2%** of the time (origin/main, the same test: **0.0%**, which the test fails). The cursor changed 7 times and the
  clock's colon twice, as before.
- **Typing latency**, EDIT on LIFE.BAS by the emulator harness, origin/main then this branch, medians: a character
  14.9 and 14.9 ms, Down 8.0 and 7.9, Right 7.7 and 7.6, a scrolling Down 26.2 and 26.1; a held key stops within
  10 ms of its release in both. Over 200 characters at spacings that move against EDIT's own timers: median 15.92
  and 16.01 ms, mean 16.05 and 16.16, slow keys (+5 to +11 ms) 2 and 4. A slow key is one that comes while EDIT is in
  its own pass for the blink or the clock, which both have, at different moments. Loading the 640-line tabs.txt
  takes 3,320 ms in both, and a character typed at its top 54.6 ms (54.8 on main).
