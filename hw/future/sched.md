# Preemptive multitasking in OODOS 2.x #

**Status: a plan for the owner to review (2026-12-06). Nothing here is built.** The owner decided on 2026-12-06 that
OODOS 2.x gets preemptive multitasking with one kernel lock, and that the design must not stand in the way of a second
CPU. This record is that plan: what the kernel has now, what each piece becomes, the stages, the additions to the
interface, what a dual-CPU card would be asked for, and the questions still open. D8's text in
[oodos2.md](oodos2.md#d8-scheduling) is corrected with it.

The sources read: this repository at `origin/main` `a6db636` (the kernel in `oodos2/kernel/`, the shell, `oodos2/fs/`,
the Programmer's Guide's chapters 1, 2 and 7, D1-D14, the stage records S3-S12f and [freeze-2.0.md](freeze-2.0.md));
oo-2's `hw/design.md` and `hw/kickoff.md` at `origin/main` `b5e8f56` (the kickoff's 19; "Two CPUs, reserved"; MLB;
the north bridge's `$40-$4F`; the protocol cards' second ring pair; the bus grant outside a CPU's lock). File and
line references are to `a6db636`.

## The owner's decisions (2026-12-06) ##

- **Preemptive, with one kernel lock,** chosen after a comparison with cooperative scheduling. What decided it:
  - OODOS 2.0's frozen interface has no yield call, and its programs assume they own the machine, so a cooperative
    scheduler would only switch at their calls;
  - the kernel work is nearly the same either way (a stack for each process, real waits, a lock or its equivalent);
  - a switch costs about 100-200 cycles, against a 10 ms slice of 102,300 cycles at 10.23 MHz.
- **Nothing in the plan may hinder a second CPU later.** SMP is a goal for future machines. Each choice below says
  how it carries to two CPUs. Anything that would have to be torn out for SMP is flagged, with the SMP-ready
  alternative and what it costs now.

## The short version ##

- **Each process gets its own kernel stack** (512 bytes of bank 0's pool). A call runs on it, and a wait leaves its
  frames there. `PROC_RUN`'s nesting on the one kernel stack goes; `PROC_RUN` becomes "start, then wait for the
  child", with the same meaning.
- **One kernel lock**, a word taken by `TSB` at `OS_CALL`'s entry and dropped at its return. A process gives it up
  only when it waits. Interrupt handlers never take it. On one CPU it is never found held (a check that catches
  kernel bugs); on two it is a spinlock, held through the 65C816's MLB.
- **A context is saved on its own stack.** An interrupt has already pushed everything the dispatcher restores; a
  switch keeps the stack pointer in the process record and loads another's. A wait in the kernel pushes the same
  frame by hand, so there is one way back.
- **The scheduler:** one run queue, round robin, no priorities. A 10 ms slice (the tick's period), 20 ms for the
  foreground. A process woken by its event goes to the queue's front. An idle context per CPU runs `WAI`.
- **The kernel isn't preempted.** The tick switches only a process interrupted outside the kernel. Inside, it marks
  the switch, and the kernel takes it at the call's return or its next wait. So kernel paths that run long without
  waiting (the polled SD card, COM1's output) are where latency lives, and the stages make them wait instead.
- **A file lock** (a lock a process may sleep holding) covers `OOFS.BIN`, the block layer, the sector cache and the
  SD driver, since liboofs and the file group's C aren't reentrant. Other device locks come as their waits do.
- **Additions, as OODOS 2.2:** the processes group (`$04`) at interface 2, with seven new calls (start without
  waiting, wait, kill, list, yield, foreground, hold); the shell at version 4 (`&`, `JOBS`, `FG`, `KILL`). No error
  codes, no `PW_` values, no layouts of 2.0 changed.
- **Per-CPU from the start:** the current process, the interrupt stack, the idle context and the switch flag live in
  a per-CPU record, CPU 0's the only one. The interrupt-off sections become a macro that becomes a spinlock on two
  CPUs.
- **Seven stages,** M1-M7, each a branch tested on ooe-6502's OO-2 kit; SMP is a later stage, after the card.

## 1. What exists today, and what each piece becomes ##

### The process record ###

`PR_*` in `kernel.inc:210-239`: 52 bytes, length first. `K_PROCS` is 8 (`kernel.inc:238`): the kernel's record and
seven programs, "seven deep", since each program waits in its parent's `PROC_RUN`. `k_procs` and `k_cur` are in
`proc.s:16-17`. The ID is the record's place in the table (`run.s:197-216`): the second record is ID 2. States
(`kernel.inc:232-234`): free, running, loading.

**Becomes:** the record grows at its end (it is the kernel's, not an interface, but the rule costs nothing). New
fields:

| Field | Size | What |
|---|---|---|
| `PR_KSTK` | 2 | its kernel stack's lowest address (2 pool pages) |
| `PR_SP` | 2 | its saved S while it isn't on a CPU: the top of the frame the switch left |
| `PR_LINK` | 2 | the next record on the queue it is on (run or wait); 0 the end |
| `PR_WAITQ` | 2 | the wait queue it sleeps on, 0 none |
| `PR_WAKE` | 4 | a timed wait's deadline, in the mirror's milliseconds |
| `PR_SFLAGS` | 1 | `SF_KILL` (Break or `PROC_KILL` pending), `SF_HOLD` (in a hold), `SF_INTR` (its wait can be cut short) |
| `PR_SLICE` | 1 | ticks left in its slice |
| `PR_CPU` | 1 | the CPU it is on, `$FF` none (two CPUs must never resume it at once) |
| `PR_TICKS` | 4 | ticks it has run, for `PROC_LIST` |
| `PR_HOLD` | 4 | a hold's end, in milliseconds |

New states: `PS_READY` (on the run queue), `PS_SLEEP` (on a wait queue), `PS_ZOMBIE` (ended, its exit code kept until
its parent collects it). `PS_RUNNING` keeps its value 1 and means "on a CPU". `K_PROCS` rises (question 7).

**SMP:** the record has no per-CPU state but `PR_CPU`. A process can run on either CPU; its stack and direct page are
in bank 0, which both see.

### `k_cur`, `k_prog` and the kernel's stack ###

`k_cur` (`proc.s:17`) is the running record; `k_prog` (`oscall.s:54`) the running program's, 0 for none; `k_ksp`
(`oscall.s:53`) the kernel's stack "below `prog_go`'s frames". The kernel's stack is 32 pool pages, 8 KB
(`kernel.inc:51`, taken at `boot.s:185-198`); `OOFS.BIN`'s C runs on it (`fs.s:13-16`).

**Becomes:**

- `k_cur` and `k_prog` merge into **the per-CPU record's current process** (`PC_CUR`, below). Every use (`k_cur` 23
  times in 8 files, `k_prog` 24 times in 5) reads it through one macro, which on one CPU is a load from a fixed place.
- **A kernel stack for each process**, 512 bytes of the pool, made with its record. A call starts on its empty top:
  `os_entry`'s `lda k_ksp; tcs` (`oscall.s:106-107`) becomes the current record's `PR_KSTK` + 511.
- **The 8 KB stack becomes the file stack:** `ofs_enter` (`fs.s:291`) moves S to it after taking the file lock, so
  liboofs's deep C frames (S1 measured 581 bytes at the deepest) never land on a 512-byte stack. One is enough: only
  the file lock's holder runs that C.
- The boot's 2 KB at `$F000` (`kernel.inc:46-48`) becomes **CPU 0's idle stack**.

**SMP:** the file stack stays one, since the file lock is one. A second idle stack and a second interrupt stack come
from the pool when a second CPU starts.

### How `OS_CALL` saves and restores ###

`os_entry` (`oscall.s:72-131`): `PHP` on the caller's stack, then A, X, Y, D and S into the globals `oc_a`, `oc_fn`,
`oc_y`, `oc_d`, `oc_s` by long addresses, then D and the data bank the kernel's, then S, D and B into the current
record (`PR_SAVES`-`PR_SAVEB`), then the kernel's stack and the handler by table. `os_ret` (`oscall.s:134-167`) puts
the caller's stack back from the record, its carry into the P it pushed, its D, and then reads `oc_x` and `oc_a`
**by long addresses after the caller's D is back** (`oscall.s:162-164`), then `PLB`, `PLP`, `RTL`.

**Becomes:**

- **The lock is taken first.** The globals `oc_*` are shared, so nothing may touch them before the lock is held. The
  entry pushes D and B on the caller's stack (the "three bytes the entry uses for a moment" the book already allows
  for), sets the kernel's data bank, then `TSB`s the lock word (below). Only then the rest, as now.
- **The lock is dropped last.** `os_ret` reads `oc_x` and `oc_a` into registers, then `STZ`s the lock (with the
  kernel's data bank still set), then `PLB`, `PLP`, `RTL`. The order is the whole of the change.
- **A switch that was wanted** (the tick found the slice used, or a wake asked for it) is taken in `os_ret`, before the
  lock is dropped: the process yields as if it waited, and returns to its caller when it next runs.
- **A kill that is pending** (`SF_KILL`) is acted on in `os_ret`, as `k_brk` is today (`oscall.s:143-147`).
- **What a call's handler leaves in globals across a wait** must not be there. The rule for every wait: **a handler
  that waits starts again from its top when it wakes,** with the caller's A and Y, which it keeps on its own kernel
  stack. So `dv_p`, `dv_q`, `in_n`, `so_n` and the rest are worked out afresh after each wake, and another process's
  call between can't leave them wrong. `TM_SLEEP`'s `tm_t0` and `tm_ms` (`time.s:212-213`) become the record's
  `PR_WAKE`. `oc_fn` is read by `fs_h` before any wait, into `of_args`, which the file lock covers.

### The interrupt entry and the stacks ###

`sysarea.s:116-170`: IVBASE's entry n is a `JML` to a 10-byte stub that pushes A and X and goes to `irq_disp`, which
pushes Y, B and D on the **interrupted** stack, moves S to the one interrupt stack (`$FC00-$FF7F`, top
`OS_ISTACK_TOP`, `kernel.inc:39`), keeps the interrupted S there, copies the handler's address into `k_ijmp`
(`$00FFCC`, a global in bank 0: `sysarea.s:108`, `140-143`) and `JSL`s `JML [k_ijmp]`. On the way out it pulls the
interrupted S, then D, B, Y, X, checks `k_brk` and `RTI`s. No interrupt nests: a handler never clears I. NMI
(`nmi_n`, `sysarea.s:198`), BRK and COP push A and go to `oscall.s`.

**Becomes:**

- **The switch point is the dispatcher's exit.** Between the handler's `RTL` and the pulls, it checks the per-CPU
  switch flag. If it is set and the interrupted context holds no lock on this CPU, it saves the interrupted S (the
  word already on the interrupt stack's top) in the current record's `PR_SP`, picks the next process, and puts that
  one's `PR_SP` in the word instead. The pulls and the `RTI` then resume the new process. Nothing else moves: the
  interrupted state is already on the interrupted stack.
- **`k_ijmp` goes** (flagged: SMP-unsafe as it is). The dispatcher pushes its return and the handler's address minus
  one and `RTL`s into the handler; no global is written. Same cycles, give or take two.
- **The interrupt stack's top comes from the per-CPU record**, CPU 0's being today's `$FF7F`.
- **The program's stack needs no more room than today.** The book already asks for "an interrupt's frame"; a switch
  adds nothing to it.

**SMP:** both CPUs fetch the same vectors and IVBASE table. With `k_ijmp` gone and the stack top per CPU, the
dispatcher is safe on both. The handlers' direct page `k_idp` (`boot.s:181-184`) is shared, which is safe only while
one CPU takes the device interrupts (the first SMP step routes them all to CPU 0: [section 13](#13-smp)).

### `PROC_RUN`'s nesting ###

`proc_run` (`run.s:49-95`) loads the child (`run_load`) and calls `prog_go` (`oscall.s:522-573`), which pushes
`k_ksp`, `k_prog` and `k_cur` on the kernel's stack, sets the child current, builds an `RTL` frame on its stack and
enters it. The parent's call frames stay on the one kernel stack under the child's. `prog_end` (`oscall.s:631-711`)
frees the child's things, pops the three words and `RTS`s into the parent's `PROC_RUN`, which reads `PR_EXIT` and
`PR_WHY` from the freed record (`run.s:86-94`). The shell (`sys_start`, `run.s:400-469`) is started the same way by
the kernel's console loop (`boot.s:226-246`).

**Becomes:**

- **`PROC_RUN` = start + wait.** The child is made ready with its own kernel stack and a first frame shaped as the
  dispatcher's (so it starts by the dispatcher's `RTI`, at its entry, with A its ID and X/Y its command line as now).
  The parent then sleeps on its own kernel stack until the child ends, collects the exit code and how, and returns
  them. **Its meaning, registers and results don't change.** The child gets the console if the parent had it.
- **`prog_end` no longer returns to a parent's frames.** It frees what the ID holds, makes the record a zombie
  (exit code and how kept), wakes the parent, gives the console back to the parent if the child had it, and switches
  away for good. **Its kernel stack is freed by whoever collects it** (the parent's wait, or the kernel's reaper),
  never by itself: on two CPUs the pages could be taken while it still runs on them.
- **The shell's start** (`sys_start`) becomes the kernel's process (ID 1) doing the same start + wait, as a kernel
  thread on its own stack; the console loop (`boot.s:226`) stays its fallback.
- **Nesting seven deep** stays possible: each waiting parent is a sleeping record. The book's "seven deep" is a
  limit, and limits only rise.

### What spins today ###

Every wait is a loop with interrupts on, re-checking a flag, with a 1 s timeout on the mirror where a card might not
answer:

| Wait | Where | How it waits | Becomes |
|---|---|---|---|
| `CON_IN` | `oscall.s:383-398` | `k_key` (`kbd.s:251`) until a key, `k_brk` checked | sleeps on the key queue; `kq_put` (`kbd.s:221`) wakes it (M3) |
| `TM_SLEEP` | `time.s:334-363` | reads the mirror until the time has passed | sleeps on the timer list until the tick before its deadline, spins with yields for the rest (M3) |
| the SD card's sectors | `sd.s:333-341` | DMA channel 0's terminal count, `SD_ERR`, 1 s each sector | sleeps; DMA's interrupt (ID 8, `DMA_IEN` bit 0) re-arms each sector and wakes it at the last or at `SD_ERR`; a timed wait for the 1 s (M5) |
| the SD card's ready and idle | `sd_ready`, `sd.s:523-545`; `sd_idle`, `sd.s:549-560` | `SD_READY` (about 50 ms after a card goes in) and `SD_BUSY` polled | `SD_READY` a timed wait that polls each tick; `SD_BUSY` by the command-done interrupt (`SD_ISR` bit 0, unused today) where it is long, else a spin (M5) |
| DMA copies | `blk.s:1346` (`k_copy`), `fload.s:184-188`, `sound.s:877-881` | `DMA_STATUS`'s bit polled | sleeps on the channel's terminal count interrupt where the copy is long (M5); block mode stops the CPU anyway |
| the protocol cards' replies and events | `dp.s:43-56` (`dp_ready`), `dp.s:78-157` (`dp_wait`) | the event ring's head polled, 1 s | sleeps on the card's `DP_IEN` event interrupt, with a lock for each card (M6) |
| `IN_READ` with `IRF_WAIT` | `input.s:636-670` | the input queue polled, `kb_poll` each turn | sleeps on the input queue (M3 yields, M6 sleeps) |
| `SIO_READ` with `SRF_WAIT` | `serial.s:347-375` | COM2's receive ring polled, `sio_poll` each turn | sleeps on the ring (M3 yields, M6 sleeps) |
| `SIO_WRITE` | `serial.s:404-440` | COM2's THRE and CTS polled | a send buffer by the transmit interrupt (S12a's deferred P9) (M6) |
| the console's output | `console.s:63-77` (`k_putc`) | COM1's THRE polled for every character | a transmit buffer by COM1's interrupt, a console lock around each `CON_WRITE` (M6) |
| the clock's I²C | `rtc.s:77` (`rt_wait`) | the bridge's BUSY | stays a spin: far under a tick |

At 19,200 baud a character takes about 0.52 ms, so a 2,000-character `CON_WRITE` holds the CPU for about a second
today. Under one lock that is a second no other process runs, which is why the console's output is a stage of its own.

### The protocol cards' rings ###

`dp.s` sends one command at a time and polls for its reply; its header says it relies on single-tasking
(`dp.s:9-12`): "the command ring is empty whenever a command is sent". Its buffers `dp_cmd` and `dp_ev` and the card
pointer `dpb` are globals (`dp.s:24-37`). The kernel's own `k_putc` reaches the sound card: BEL rings its bell
(`console.s:70-72`, `snd_bell`), so any process's output can send a sound command.

**Becomes:** under the kernel lock with polled waits (M1-M5) nothing changes: a command and its reply happen inside one
holder's call. When the waits sleep (M6), each card gets a lock that a process may sleep holding, around a command
and its reply, `dp_cmd` and `dp_ev` included. The bell takes the sound card's lock too.

**SMP:** one ring pair a card is enough while one CPU at a time sends (the card's lock). oo-2 reserves a second pair
per CPU (`hw/design.md`, "Multiple clients"); OODOS needs it only if the per-card lock ever becomes a bottleneck.

### The serial waits ###

COM2's receive is interrupt-driven into `so_rb` (`serial.s:41`, `sio_irq`), its send polled (`serial.s:419-430`).
COM1's input goes into the key queue by its interrupt (`kbd.s`); its output is polled (`console.s:65-67`).

**Becomes:** M3 makes the reads yield instead of spin; M6 makes them sleep and gives both UARTs a transmit buffer.

## 2. The kernel lock ##

**What it is:** one 16-bit word in the kernel's bank, `k_lock`: 0 free; else the holder's CPU number + 1 in its low
byte (for the reports). Taken with `TSB`, dropped with `STZ`.

```text
take:   lda  #cpu+1          ; 3 cycles
        tsb  k_lock          ; 8 (16-bit memory)
        bne  spin            ; 2: Z set means it was 0, and is ours now
drop:   stz  k_lock          ; 5
```

About 20 cycles a call, against a call's path of 150 or more today.

**Where it is taken and dropped:**

- **Taken** at `OS_CALL`'s entry, before the first shared global is touched (above).
- **Dropped** at `os_ret`, after the last.
- **Dropped while waiting:** `k_sleep` drops it before it switches, and takes it again when the process runs. A
  wakeup never hands the lock over; the woken process competes for it like a new call.
- **Held by the kernel's own threads** (ID 1's `sys_start`, the reaper) while they run kernel code, the same way.
- **Never taken by an interrupt handler.** A handler interrupts whatever runs on its CPU, the lock's holder
  included; taking it there would deadlock on one CPU.

**What runs at interrupt level without it:** the handlers (the tick, the keys, COM2's ring, the SD card's change and
completion, DMA's terminal counts, the sound card's events) and the dispatcher's switch. They touch only their own
queues and the scheduler's state. The main line's side of each queue is today guarded by `PHP` / `SEI` / `PLP`
(36 `SEI`s in `kbd.s`, `input.s`, `serial.s`, `sound.s`, `time.s`, `sd.s`, `rtc.s`, `irq.s`, `oscall.s` and
`boot.s`; all but the boot's and the leaving's guard such a section).

**Interrupt-safe locks: the macro.** M1 replaces each of those sections with `ILOCK name` / `IUNLOCK`, which on one
CPU expand to exactly today's `PHP` / `SEI` and `PLP`. On two CPUs they become `PHP`, `SEI`, then a `TSB` spin on
that lock word, and its `STZ` and `PLP`: the handler on the other CPU takes the same lock. **This is the SMP-ready
form, at no cost now;** writing `SEI` alone would have to be found and torn out later (flagged). One such lock is the
**scheduler's** (the run queue, the wait queues, the records' states), taken by wakes from handlers and by the
switch.

**How waits release it:**

1. `ILOCK sched`; the condition checked again (a key in the queue?); if met, `IUNLOCK` and go on.
2. Else the record put on the wait queue, `PS_SLEEP`, `PR_WAITQ` set.
3. `k_lock` dropped (`STZ`).
4. The switch: the frame pushed, `PR_SP` kept, the next process loaded; its `RTI` restores its own P, and with it
   its interrupt flag (so the `ILOCK`'s `SEI` ends there for this CPU, and the scheduler's lock word is dropped in the
   switch itself).
5. On wake: `k_lock` taken again, the handler starts from its top.

The condition is checked under the scheduler's lock, and the handler that makes it true takes the same lock to wake,
so a wakeup can't fall between the check and the sleep.

**On two CPUs** the take becomes a real spin. A CPU that finds it held spins on `TSB`, which the W65C816S runs with
MLB low through its read-modify-write, so the dual card's arbiter gives the bus to no other CPU or master between the
read and the write (oo-2 `hw/design.md:159`, `4159-4163`). That makes `TSB` an atomic test-and-set across the CPUs
and DMA.

**What needs finer locks later, for SMP:** in the order they would matter:

1. the allocator (`mem.s`: the page runs, the pool, DMA-only memory), called by the loader, the memory group and
   every program's end;
2. the console (input queue reader, output buffer: M6 gives the output its own lock already);
3. each device group's state (each is an exclusive device, so its lock is rarely contended);
4. the process table (the scheduler's lock already covers its states; the table's allocation would move under it);
5. the file system (already its own lock: M5; finer per volume only if liboofs's per-volume contexts are made
   reentrant, and `fs.c`'s statics, `fs.c:82-113`, moved into them).

**Is one big lock acceptable as the first SMP step?** Yes. Programs spend most of their time in their own code,
which takes no lock, so two CPUs run two compute-bound programs at full speed; only calls serialize. Two systems took
the same first step: Linux's first SMP kernels had one lock round the whole kernel, dropped whenever a task slept,
then broke it up over years; FreeBSD's first SMP releases ran most of the kernel under one mutex, "Giant", and took
subsystems out from under it one at a time. Both found the one lock correct from the start and slow only under
kernel-heavy loads. OODOS's loads (a shell, a few programs, a game) are light in the kernel.

## 3. The context switch on the 65C816 ##

**What is saved:** every register a process can see.

| Register | How |
|---|---|
| PC, PBR, P (with M and X, the widths) | pushed by the CPU's native interrupt, restored by `RTI` |
| A, X, Y (16 bits each) | pushed by the stub and the dispatcher, 16 bits wide whatever the widths |
| D, DBR | pushed by the dispatcher |
| S | kept in the record's `PR_SP` |
| the emulation flag | not saved: always 0. The kernel never runs in emulation mode, and a program that switches to it meets the emulation vectors, which halt (`FK_EMU`, `sysarea.s:195`). The book already says programs run native |

**Where:** on the process's own stack, not in the record. The interrupt has already put the frame there; copying it
into the record would cost about 60 cycles a switch for nothing. The record keeps one word.

- **Preempted in its own code:** the frame is on the program's stack, where the interrupt left it.
- **Waiting in the kernel:** the frame is on its kernel stack, where `k_sleep` pushed it (`PHK`, a return address,
  `PHP`, then A, X, Y, B, D in the dispatcher's order).
- **Never run:** its first frame is built on its kernel stack by the start, with P native and 16-bit, I clear, and a
  return to `prog_go`'s last instructions, which set D, B, A, X and Y and `RTL` into the program as today.

**From the tick:** the tick's handler counts the slice down (`PR_SLICE`) and sets the per-CPU switch flag at 0. The
dispatcher's exit, if the flag is set and the interrupted context holds no lock on this CPU, switches. If the
context holds the kernel lock, the flag stays set; `os_ret` or `k_sleep` takes it.

**From a wait:** `k_sleep` pushes the frame and joins the same code as the dispatcher's exit, so a process that waited
resumes by the same pulls and `RTI` as one that was preempted.

**Cycles** (counted from the instructions, not measured; no test holds them):

| Path | Cycles | Time at 10.23 MHz |
|---|---|---|
| today's tick: in, handler, out (S3's figures) | about 120 + 60 + 50 | about 23 µs |
| the exit's check, every interrupt | about 10 | 1 µs |
| a switch at the exit: S kept, the next picked, its S loaded, the slice set | about 110 | 11 µs |
| a tick with a switch, all told | about 350 | 34 µs: 0.34% of a 10 ms slice |
| a switch from a wait: the frame pushed (30), the switch (110), the lock (20), the pulls and `RTI` (31) | about 190 | 19 µs |
| `OS_CALL`'s lock, taken and dropped | about 20 | 2 µs |

The owner's figure of 100-200 cycles holds.

**Per-CPU state, laid out per CPU from the start** (M1). A record for each CPU, `k_cpu`, CPU 0's the only one:

| Field | What |
|---|---|
| `PC_ID` | the CPU's number |
| `PC_CUR` | its current process's record (today's `k_cur`), or its idle context |
| `PC_RESCHED` | the switch flag |
| `PC_ISTACK` | its interrupt stack's top (CPU 0's `$FF7F`) |
| `PC_IDLE_SP` | its idle context's saved S |
| `PC_TICKS` | ticks it has served |

The kernel finds its CPU's record through one macro: on one CPU a constant; on two a read of the card's CPU ID
register (ask 1, [section 13](#13-smp)). Nothing in the kernel names CPU 0's record directly.

**The idle context** is not a process: it has no ID and owns nothing. It runs `CLI` then `WAI` in a loop with no lock
held. `WAI` stops the CPU until an interrupt, which costs nothing and wakes in a cycle. When a handler wakes a
process, the dispatcher's exit switches away from idle.

**Not chosen:** running the kernel with interrupts off as its lock. It is common in small kernels and costs nothing
to take, but every file call would hold off the keys, the tick and the SD card's change for its whole length, and on
two CPUs it locks nothing. It would have to be torn out for SMP.

## 4. The scheduler ##

**The run queue:** one, a linked list through `PR_LINK`, under the scheduler's lock. A process made ready goes to
its tail; one woken by its event (a key, its transfer done, its child ended) goes to its head. The switch takes the
head.

**Priorities:** none, in the first build. Every process is round robin. `PROC_HOLD` (section 9) is the only exception
and is capped. A record byte is left for a priority if one is ever wanted.

**The slice:** the tick's period, 10 ms (`OS_TICK_MS`, `kernel.inc:69`), for a background process; two ticks, 20 ms,
for the foreground (question 4). A slice is a count of ticks, so a process that started its slice just before a tick
gets a little less; over many slices it evens out.

**The idle context** runs when the run queue is empty (above).

**The foreground boost:** the console's holder (the foreground, section 7) gets the longer slice and, when a key
wakes it, the front of the queue and an immediate switch at that interrupt's exit if the CPU was running a background
process outside the kernel. Typing stays quick whatever runs behind.

**Sleep and wake:** each wait is a queue head (a word) in the kernel's bank: the key queue, the input queue, COM2's
rings, the file lock, each card's lock, each DMA channel's completion, the SD card's transfer, the timer list, and
"a child ended" for each parent (a parent waits on its own record). `k_sleep q` and `k_wake q` (all, or the first)
are the only ways on and off. A handler calls `k_wake` with the scheduler's lock taken by its `ILOCK`.

**Timed waits:** `PR_WAKE` holds the deadline; the timer list is kept in deadline order, and the tick wakes every
record at its head whose time has come (one comparison when none has). The SD card's 1 s timeouts become timed waits
on the same list.

**Fairness:** round robin gives each ready process one slice a round; the foreground two. A process that waits often
uses less than its share and gets the front when it wakes, which suits interactive programs.

**Starvation:** none is possible without priorities: every ready process is reached within one round. `PROC_HOLD`'s
cap and its "a slice for others before the next hold" keep it so. A process with interrupts off (`SEI` in its own
code) stops the tick on its CPU, as it does today; that is section 11's first risk.

**SMP:** one run queue for both CPUs, under the scheduler's lock, is the first step: simple, and with a handful of
processes its contention is low. Per-CPU queues with stealing come only if measured. `PR_CPU` keeps a record from
running on two CPUs: the switch sets it under the lock and clears it only after the old context's S is kept.

## 5. The waits made real ##

- **`CON_IN`** (M3): sleeps on the key queue's wait while the queue is empty and the caller is the foreground. A
  background caller sleeps until it is made the foreground (question 3). `kq_put` (`kbd.s:221`), from the keys'
  handlers, wakes the queue. Break wakes the sleeper with its kill pending.
- **`TM_SLEEP`** (M3): sleeps on the timer list until the tick before its deadline, then yields in a loop until the
  mirror passes it, so it ends within about a millisecond of the time asked when the CPU is free, as now. Its
  meaning (wait A milliseconds, Break ends it) is the book's and doesn't change. S12a's P7 and the freeze's deferred
  row "`TM_SLEEP` as a real wait (same meaning)" are this.
- **The SD card's completion** (M5): S5's P1 and the freeze's deferred row. DMA channel 0's terminal count interrupt
  (ID 8, `DMA_IEN` bit 0) and the card's `SD_ISR`: the handler re-arms channel 0 for the next sector from `sr_list`,
  and wakes the waiter after the last sector or at `SD_ERR`. The 1 s timeout becomes a timed wait, so a card that
  doesn't answer is still `K_E_IO` after a second.
- **DMA completion** (M5): a channel's terminal count interrupt wakes its waiter. `k_copy` (channel 3) sleeps only
  above a size worth it (a few hundred bytes); below, it spins, since a switch costs about 20 µs.
- **The device groups' blocking calls:** `IN_READ` and `SIO_READ` with their wait flags yield in M3 (so they no longer
  hold the lock while they wait) and sleep in M6. `SIO_WRITE` gets its send buffer in M6. The video and sound
  groups' calls wait for their card's reply: M6 makes that a sleep under the card's lock.
- **`PROC_WAIT`** and `PROC_RUN`'s wait (M3): sleep on the parent's "child ended".

**What still must spin, and why:**

- **Waits shorter than a switch pair** (about 40 µs): the clock's I²C (`rt_wait`), `sd_idle` after a transfer, a
  card's READY after its reset, a short `k_copy`. Sleeping would cost more than the wait.
- **Waits in handlers:** a handler never sleeps.
- **Waits with an interrupt-safe lock held:** none may sleep.
- **Before the scheduler runs:** the boot's waits (`time_init`'s check of the mirror, `con_init`'s drain) are before
  any process exists.
- **Leaving to the ROM** (`k_leave`, `k_reboot`, `oscall.s:873`, `909`): the scheduler is stopped first (the tick
  off, interrupts off, a second CPU parked), then COM1 is drained by polling.

## 6. Process calls, as additions ##

Each is a new operation of group `$04`, whose interface version goes from 1 to 2. Their numbers follow `PROC_CWD`
(`$0403`). A program detects them by `OS_VERSION`'s table (`>= 2`) or by `E_NOFUNC`.

| Number | Name | In | Out | What |
|---|---|---|---|---|
| `$0404` | `PROC_START` | A/Y a `PRB_` block, as `PROC_RUN`'s | A the child's ID | runs the program beside the caller; the caller doesn't wait. The child is in the background: it doesn't get the console's keys |
| `$0405` | `PROC_WAIT` | A/Y a `PWB_` block: length, flags (`PWF_NOHANG`), the child's ID (0 any child) | the block: the ID, its exit code, how it ended (`PW_`); A the ID | waits for a child of the caller to end and collects it. `E_NOTFOUND` for no such child (or none at all), `E_BUSY` with `PWF_NOHANG` if it hasn't ended |
| `$0406` | `PROC_KILL` | A an ID | A 0 | ends that process as Break would (`E_BREAK`, `PW_BREAK`), at its next safe point; doesn't wait. `E_NOTFOUND` for no such process, `E_BADARG` for the kernel's (1) or the caller itself (`OS_EXIT` is that) |
| `$0407` | `PROC_LIST` | A/Y a `PLB_` block: its length the room | the block: a count, then a 24-byte entry for each process: ID, parent, state (ready, running, waiting, ended), flags (foreground, holding, the kernel's), name (16), ticks run (4) | filled to its room; A the processes there are |
| `$0408` | `PROC_YIELD` | | A 0 | gives up the rest of the caller's slice. For a program that polls (a game reading `TM_MS` in a loop) |
| `$0409` | `PROC_FG` | A an ID | A the ID that had it | gives the console (its keys and Break) to that process. Only the foreground itself may give it: `E_BUSY` otherwise (question 10) |
| `$040A` | `PROC_HOLD` | A milliseconds, 0 to end a hold | A the milliseconds granted | section 9 |

**`PROC_RUN` keeps its meaning,** registers and results: it runs the child and waits for it, the child gets the
console if the caller had it, and the caller goes on with its exit code and how it ended. Inside, it is `PROC_START`
and `PROC_WAIT` with the console passed.

**Exit codes** stay `PR_EXIT` and `PR_WHY`, now kept in the zombie record until the parent collects them (by
`PROC_WAIT`, or `PROC_RUN`'s own wait). The book's "its process record keeps its exit code until the next program"
is kept in a stronger form: until its parent collects it.

**Orphans** (question 5): when a parent ends, its children that still run are given to the kernel's process (ID 1),
which collects each as it ends and throws its code away. They keep running and their devices stay theirs.

**The block layouts:** `PWB_` and `PLB_` follow the house's rule: a length word first, grown only at the end. Their
names go in `os.inc` and `os.h`, with a C wrapper each (`proc_start`, `proc_wait`, `proc_kill`, `proc_list`,
`proc_yield`, `proc_fg`, `proc_hold`).

## 7. The console and devices ##

**Who gets keys: the foreground.** One process at a time holds the console: the shell at boot, a program the shell
runs by `PROC_RUN`, and back to the shell when it ends, exactly as now. Its `CON_IN` gets the keys; Break ends it.
Everything else is in the background:

- **Background input:** `CON_IN` (and `CON_STATUS`, which says 0) from a background process waits until it is made the
  foreground (question 3).
- **Background output:** `CON_OUT` and `CON_WRITE` go to the console, interleaved with the foreground's at the call
  (question 2). From M6 a console lock keeps each `CON_WRITE` whole, so lines don't break into each other.
- **Break** goes to the foreground only, as "the running program" does today. It ends it at once if it is on the CPU
  in its own code; otherwise it is marked (`SF_KILL`) and woken if it waits, and ends at its next safe point. A
  second Break within a second still leaves for the ROM's monitor (`brk_note`, `oscall.s:837`).
- The NMI can't take the scheduler's lock (it isn't maskable, and could interrupt the lock's holder). So `nmi_k`
  only marks: the foreground's `SF_KILL`, and a per-CPU "Break pending" that the next interrupt's exit or the tick
  acts on, within 10 ms. Today's test of the interrupted bank (`oscall.s:762-768`) stays only for "is it this
  process's own code", together with "this CPU holds no lock".

**D10's exclusive devices** don't change: one owner at a time, `E_BUSY` for another, put back at the owner's end.
With several programs at once they are what keeps them apart: a background program can hold the sound card and play
while the foreground uses the console; a second program asking for it gets `E_BUSY`, as a program's own second open
does now. Two meanings need a word in the book:

- `IN_OPEN`'s `INO_TAKE` (`input.s:22-25`): "the running program" becomes "the foreground", which is the same thing
  when one program runs.
- `VID_OPEN` takes the screen from the console (`console.s:8-12`): if a background program holds the display, the
  console is COM1's alone for every process, as it is today for the program that holds it.

**Timer 1 and the VIA:** timer 1 stays the program's, polled, through `TM_OPEN` (exclusive, `time.s:251`). A program
that polls it while preempted sees the time pass; the counter keeps counting. A program that needs the gap closed
asks for a hold (section 9). The VIA's IER, IFR and the rest of ACR stay OODOS's; nothing new touches them.

**The shell:** its version goes from 3 to 4 (`shell.h:14`). Four additions, each an entry in the User's Guide:

- **`&` at a line's end** runs the program with `PROC_START`, says `[n] NAME` (its ID) and gives the prompt back.
- **`JOBS`** lists the processes (`PROC_LIST`): ID, state, name, and which is the foreground.
- **`FG [n]`** gives the console to process n (the last started, without n), then waits for it as `PROC_RUN` would.
- **`KILL n`** ends process n (`PROC_KILL`).

Before each prompt the shell collects its ended children (`PROC_WAIT` with `PWF_NOHANG`) and says how each ended, as
it does now for the one it waited for.

## 8. Memory ##

**Bank 0's pool limits how many processes fit.** The pool is `$0000-$F7FF`, 248 pages (`kernel.inc:81`). Today the
kernel holds the boot's 8 pages at `$F000`, its handlers' direct page (1), its 8 KB stack (32) and `OOFS.BIN`'s direct
page (1): 206 pages are left. A program takes (`run.s:268-299`) its direct page (1 page), its stack (the header's;
`mk816.py`'s default 4 KB, 16 pages; at most 16 KB) and its command line (1). Multitasking adds its kernel stack
(2), and the kernel's process its own (2).

| Programs' stacks | Pages each | Programs that fit (the shell among them) |
|---|---|---|
| 4 KB (the default) | 20 | 10 |
| 2 KB | 12 | 17 |
| 1 KB | 8 | 25 |

So with the default stack the pool allows about ten processes, more than eight records. The options to raise it,
cheapest first:

1. **`K_PROCS` from 8 to 16** (question 7): the table is 52 bytes a record (plus the new fields) in the kernel's
   bank, so 16 cost under 1.5 KB. A limit the book names ("seven deep") only rises.
2. **The command line out of bank 0:** the book promises "a page of its own" and a 24-bit pointer, not bank 0
   (`02-programs.md`, "How it starts"), so the page allocator can give it. One pool page a process.
3. **Smaller stacks for small programs:** the header already asks; the books can say what a program's stack must
   hold.
4. **A kernel stack of one page** if M2's measurements show 256 bytes is ample (the file stack takes the deep C).
5. **Not proposed:** copying a sleeping process's stack out of bank 0 and back. It works on this CPU, but costs a
   copy at each switch and pins the design to one CPU's view of bank 0.

**Memory beyond bank 0:** unchanged. Pages and blocks carry the owner's ID, and a program's end frees them. One
program can still take all the free memory (`MEM_ALLOC` has no limit a program, frozen at 2.0 as "one program at a
time"): a second program then gets `E_NOMEM`. A quota is an addition if wanted; none is proposed now.

**DMA buffers:** the channels are fixed by device (D5), so two processes never share one except channel 3, the
kernel's copies, which runs under the lock of whoever asked (the file lock for the loads, a card's lock for its
transfers). The sector cache is in DMA-only memory under the file lock; `fload.s`'s one kernel buffer (`fl_buf`,
`fload.s:34`) is under the file lock and the card's.

## 9. Timing-sensitive programs ##

A program holding the display or the sound card may need a stretch without being preempted: a raster effect timed by
timer 1, a sample fed by hand. **`PROC_HOLD`** (`$040A`): A milliseconds; while the hold lasts, the tick doesn't
preempt the caller. It ends at its time, at the caller's next wait (a call that sleeps), or by `PROC_HOLD` 0. The
limits:

- **Who:** the foreground, or the holder of the display or the sound card. Anyone else gets `E_BUSY`.
- **How long:** at most 50 ms a hold (`PROC_HOLD_MAX`, a limit in `os.inc`, so it may rise). A larger A is cut to it,
  and A says what was granted.
- **How often:** after a hold, the next is granted only after every other ready process has had a slice.
- **What it isn't:** a hold means "my CPU isn't taken from me". It never means "nothing else runs": on two CPUs the
  other CPU runs other processes meanwhile. The book says so from the start, so no program is written to the
  stronger meaning.
- **Interrupts** still come: handlers run as before. Break still ends the holder.

The alternative is a priority class for timing programs. It needs a priority scheduler, and a program at the top class
that loops starves the rest; the hold's cap is simpler to reason about (question 9). A program can always set I and
hold the CPU without asking, as now; that is a risk the hold doesn't remove (section 11).

## 10. Interface additions ##

Every addition below comes with its version raised and its entry in the books, under the growth rules
([freeze-2.0.md, (c)](freeze-2.0.md#c-the-growth-rules-for-2x)). Nothing frozen changes: every function keeps its
number, registers, arguments, results, block layout and meaning.

| What | Where | Version raised | Stage |
|---|---|---|---|
| `PROC_START` `$0404`, `PROC_WAIT` `$0405`, `PROC_KILL` `$0406`, `PROC_LIST` `$0407`, `PROC_YIELD` `$0408`, `PROC_FG` `$0409` | group `$04` | `OS_IFACE_PROC` 1 → 2 | M3 |
| `PROC_HOLD` `$040A`, `PROC_HOLD_MAX` | group `$04` | `OS_IFACE_PROC` 2 → 3 (or 2, if it lands in the same release) | M6 |
| `PWB_`, `PWF_NOHANG`; `PLB_`, `PLE_`, their states and flags | `os.inc`, `os.h` | with their calls | M3 |
| C wrappers for each call | `os.h`, `oodos2/lib/os.c` | with their calls | M3, M6 |
| (optional) `OS_STATUS`'s block grown at its end: switches, the idle time | group `$00` | `OS_IFACE_SYS` 4 → 5 | M3 |
| the shell: `&`, `JOBS`, `FG`, `KILL` | the shell | `SH_VERSION` 3 → 4 | M4 |
| OODOS's version | `OS_VERSION`, the banner | 2.1 → 2.2 at the release | M7 |

**No new error codes:** `E_NOTFOUND`, `E_BUSY` and `E_BADARG` say everything the calls need. **No new `PW_` value:**
a killed process ends as by Break (question 6). **No layout of 2.0 changes:** `PRB_` is reused as it is by
`PROC_START`; its reserved `PRB_FLAGS` stays 0.

**Meanings widened, which the owner should confirm** (question 1). The freeze's (a) describes "one program at a time,
a child nesting under its parent's `PROC_RUN`", and the book's chapter 2 says "One program runs at a time". For a
program that uses none of the additions and is run in the foreground, nothing it can see changes: its parent waits,
it gets the keys, Break ends it, its children nest. What it can notice is time (cycle timing isn't covered), counts
that were never promised constant (`OS_STATUS`'s programs, `MEM_INFO`'s free pages, the IDs it is given), and a
background program's output on the console if the user started one. The proposed wording for chapter 2: "A program
runs as if it were alone: its parent waits in `PROC_RUN` until it ends, and it has the console. Other programs may run
beside it in the background (OODOS 2.2: `PROC_START`, the shell's `&`); it can't see them but by `PROC_LIST`, and
shares the CPU with them."

## 11. Risks ##

- **Programs that poll hardware, or hold assumptions.**
  - A program that sets I (`SEI`) stops the tick on its CPU and so the scheduler, as it stops the keys and the tick
    today. Nothing can prevent it without an MMU. Break (an NMI) still ends it, so the user can always get the
    machine back. The book should say: don't run with interrupts off for more than a moment.
  - A program polling timer 1, the mirror's time or `CON_STATUS` in a loop wastes its slice but harms no one else;
    `PROC_YIELD` and `TM_SLEEP` are the better ways.
  - A program that assumes the free memory doesn't change between `MEM_INFO` and `MEM_ALLOC` can meet `E_NOMEM`; it
    could already, by its own allocations.
  - `SEI` as a lock between a parent and a child that share a lent block (S12f's P12) works on one CPU and not on
    two. The book should offer `TSB` on a word for that, which works on both.
- **Interrupt latency.** Handlers run as now; the exit adds about 10 cycles, a switch about 110. The new
  interrupt-off sections (the scheduler's lock) are short, about 50-100 cycles. What grows is the time a woken process
  waits to run: a process inside the kernel isn't preempted, so the longest kernel path that doesn't wait bounds it.
  Until M5 that is a file call with polled SD transfers (up to tens of milliseconds for a large read); until M6 a
  long `CON_WRITE` (about half a millisecond a character). Block-mode DMA stops every CPU for its length (64 KB is
  about 6 ms), as today.
- **liboofs isn't reentrant**, and `fs.c` keeps the call's state in statics (`fs.c:82-113`) with one direct page
  (`ofs_dp`). The file lock (M5) is held for every entry to `OOFS.BIN` (`ofs_enter`), including the loader and a
  program's end (`ofs_end`), and covers the block layer and the cache under it. Until M5 the kernel lock is enough,
  because nothing in a file call waits with the lock given up. The risk is a path into the cache or the SD driver
  that doesn't come through `ofs_enter` (`k_flush`, `blk_idle`, `k_reboot`): each takes the file lock too.
- **The ROM's entries aren't reentrant** (8-bit, their own direct page and state), and OODOS calls them only to leave
  (`ROM_MONITOR`, `ROM_COLD`). `k_leave` and `k_reboot` stop the scheduler and park a second CPU first. A program
  that calls the ROM's console entries under OODOS was never supported (D7), and with other processes running it
  meets theirs.
- **DMA channel sharing:** none between devices (fixed channels, D5). Channel 3 is the kernel's, used by whoever holds
  the lock its caller needs. The mirror (channel 7) needs nothing.
- **Debugging.** A bug that shows only when two processes interleave is hard to repeat. What the plan adds for it:
  - the lock word names its holder; on one CPU, finding it held at `OS_CALL` is a kernel fault, reported and halted
    with the holder, which catches a lock not dropped;
  - a watchdog in the tick: the lock held for more than a second is reported once on the console;
  - each kernel stack's lowest word a known value, checked at each switch: a stack that overran is reported;
  - a trace ring in the kernel's BSS (the last 64 switches: from, to, why, the tick) that the tests read by label and
    a person reads with the front panel;
  - `PROC_LIST` and `JOBS` for the user; ^T's status line with the switches;
  - the emulator's `regs816` and `break_at_long` for the tests.
- **The switch's frame shapes must match.** A frame pushed by `k_sleep`, by the dispatcher and by a new process's
  start must be the same bytes in the same order, or a resume restores the wrong registers. One macro builds all three,
  and M2's tests resume each kind.
- **Kernel code outside bank 1.** `nmi_k` and `trap_k` decide "a program's own code" by the interrupted bank being 2
  or more and `ofs_busy` clear (`oscall.s:759-768`, `783-791`). Drivers loaded as modules (D5, deferred) would be
  kernel code in a program's banks. The per-CPU "holds a lock" test, which M3 adds, is the right one; the bank test
  stays only as a second check.

## 12. The stages ##

Each stage is a branch, builds, and is tested on ooe-6502's OO-2 kit through the rig (`test/oo2`, `kernel_rig.h`),
with a raised `OS_BUILD`. Proportional testing: no mutants, no cycle counts or incidental figures pinned. Each stage
runs the suites its change touches, then the branch gate (`tools/check.sh changed main`). New test programs go in
`test/oo2/progs/` and on `progcard.img`; seeded tests take `OODOS_SEED`, and are run on a fresh seed before the stage
is presented.

| Stage | What | Tested by |
|---|---|---|
| **M1. The lock and the per-CPU record** (`feat/m1-lock`) | `k_cpu` (CPU 0's), the macro that finds it; `k_lock` taken and dropped by `TSB`/`STZ` in `os_entry` and `os_ret`, reordered; the held-at-entry fault; `ILOCK`/`IUNLOCK` in place of the main line's `SEI` sections; the dispatcher without `k_ijmp`, its stack top from `k_cpu`; `k_ticks` read twice instead of under `SEI`. **No behaviour changes.** | every oo2 suite unchanged; a case that breaks inside a call (`break_at_long` on a handler) and finds `k_lock` held, and free at the prompt; the dispatcher's suite (`test_oo2_irq`) |
| **M2. Kernel stacks and the switch, no preemption** (`feat/m2-switch`) | a kernel stack for each process; the file stack for `OOFS.BIN`; the frame macro, `PR_SP`, the switch, the idle context with `WAI`; `PROC_RUN` as start + wait; `prog_end` as zombie + wake; the kernel's process as a thread that starts the shell; the reaper. Switches happen only at `PROC_RUN`'s wait and a child's end. **Same behaviour as 2.1.** | `test_oo2_run` (seven deep, exit codes, a fault, everything freed, now the kernel stacks too), `test_oo2_call`, `test_oo2_shell` (Break in a child, Break twice); new: the trace ring shows a parent's switch out and back; the stack canaries intact after the run suite |
| **M3. Preemption and the process calls** (`feat/m3-preempt`) | the tick's slice, the run queue, the switch at the dispatcher's exit, the switch flag in `os_ret`; the foreground; Break to the foreground; `CON_IN`, `TM_SLEEP` and `PROC_WAIT` as sleeps; `IN_READ`, `SIO_READ` yielding; `PROC_START`, `PROC_WAIT`, `PROC_KILL`, `PROC_LIST`, `PROC_YIELD`, `PROC_FG`; orphans to the kernel; the book's entries; group `$04` interface 2 | **two programs printing interleaved:** a launcher starts `LETTER.816 A` and `LETTER.816 B` (each prints its letter 200 times with a busy loop between, no waits) and waits for both: both finish, each letter 200 times, and the output changes letter at least 10 times; **a hung program doesn't stop the other:** a launcher starts `SPIN.816` (`BRA *`) and then runs `LETTER.816 C` in the foreground, which finishes in under twice its time alone; `PROC_KILL` ends `SPIN`, `PROC_WAIT` gets `PW_BREAK`, and everything its ID held is freed; Break while the foreground sleeps in `CON_IN`, and while it is preempted; `TM_SLEEP` within its time with a spinner beside it; `PROC_WAIT`'s `E_NOTFOUND` and `PWF_NOHANG`; an orphan collected; **a first kernel-lock stress** (below) without files |
| **M4. The shell's jobs** (`feat/m4-jobs`) | `&`, `JOBS`, `FG`, `KILL`; the ended children said before each prompt; `SH_VERSION` 4; the User's Guide's entries | typed through `type_usb`, read by `screen_text`: `SPIN &` then `DIR` answered; `JOBS` lists `SPIN`; `KILL n` and the next prompt says it ended by Break; `FG` of a job that reads a key gets the typed key; a background `CON_IN` waits until `FG` |
| **M5. The file lock and interrupt-driven transfers** (`feat/m5-io`) | the file lock round `ofs_enter`, `k_flush`, `blk_idle`; the SD card's transfers and the long DMA copies by their interrupts, with timed waits; the 1 s timeouts kept | `test_oo2_blk` with its fault hooks (a read error, DATAW swapped, a card that doesn't answer: still `E_IO` after 1 s); two programs each copying a large file on the same volume, both finishing with the right bytes, `fsck.oofs` clean; a `LETTER` in the foreground keeps printing while a background program reads; **the kernel-lock stress** with files (below) |
| **M6. The console, the devices' waits, and holds** (`feat/m6-devwait`) | COM1's and COM2's transmit buffers by interrupt; the console lock round each `CON_WRITE`; `IN_READ`, `SIO_READ` and `SIO_WRITE` sleeping; each protocol card's lock, `dp_wait` on the card's event interrupt, the bell under the sound card's lock; `PROC_HOLD` | `test_oo2_dev`, `test_oo2_video`, `test_oo2_sound`, `test_oo2_kbd` unchanged; two programs writing long lines: every line whole; a background program printing doesn't slow the foreground's echo of a typed key past a slice; `PROC_HOLD`'s refusals (not the foreground, too long), its cap, and a spinner beside a holder getting no slice during the hold and one after |
| **M7. OODOS 2.2** (`release/2.2`) | the books (chapter 2's wording, chapter 3's entries, chapter 7's foreground), `freeze-2.0.md`'s deferred rows marked built, the version, the release record | the whole oo2 suite; `make -C docs check`; the release steps as 2.1's |

**The kernel-lock stress** (M3 in its first form, M5 in full): `STRESS.816 n seed` makes calls in a random order for
5 s of machine time: `CON_WRITE` of a short line, `MEM_ALLOC` and `MEM_FREE` of random sizes (writing a pattern and
checking it), `PROC_SELF`, `TM_MS`, `TM_SLEEP` of 0-3 ms, `PROC_YIELD`, and from M5 `FS_OPEN`, `FS_READ` and
`FS_CLOSE` of its own file with its contents checked. Four of them run at once with a `SPIN` beside them. It holds:
each ends with exit code 0 (its own checks passed); `k_lock` free and the run queue's records all ready, running or
free at the end; the pages and the pool back at their figures before the run; the trace ring shows switches both from
the tick and from waits; no fault report on the console; from M5, `fsck.oofs` clean. Run on six seeds when it is
written, then on one fresh seed before each stage is presented.

**Not in these stages:** the tick callback (S12a's P6, deferred at the freeze): with a scheduler it can be an event in
the input queue rather than code at interrupt level, its own small plan. Helpers started by Startup (D6, the
manifest's background helpers): `&` in Startup is the first form, M4's.

## 13. SMP ##

### Each stage, for two CPUs ###

- **M1.** Already right: the lock is a `TSB` spinlock; the interrupt-off sections are `ILOCK`s; the per-CPU record and
  the macro that finds it; the dispatcher writes no global. For two CPUs: the macro reads the CPU ID register (ask 1);
  `ILOCK` expands to its spin; a second `k_cpu` entry; a second interrupt stack from the pool.
- **M2.** Already right: the context is on the process's own stack, so a process resumes on either CPU; the idle
  context is per CPU; a zombie's kernel stack is freed by its collector. For two CPUs: CPU 1's start (ask 5) goes to
  its idle context and takes processes from the run queue; `PR_CPU` keeps a record from being resumed twice, cleared
  only after its S is kept.
- **M3.** Already right: one run queue under the scheduler's lock; wakes from handlers take that lock; the "holds a
  lock" test is per CPU. For two CPUs: a wake that makes a process ready while the other CPU idles sends it an
  inter-processor interrupt (ask 3) to leave `WAI`; each CPU needs its own tick for its slices (ask 4); Break's NMI to
  CPU 0 (ask 2), which marks the foreground as on one CPU.
- **M4.** Nothing changes: the shell's jobs are processes.
- **M5.** Already right: the file lock is a lock a process sleeps on, not tied to a CPU. For two CPUs: DMA's and the SD
  card's interrupts go to CPU 0 (ask 2); a waiter on CPU 1 is woken through the scheduler's lock like any other.
- **M6.** Already right: each card's lock and the console's lock are sleep locks. For two CPUs: one ring pair a card
  is enough under the card's lock; the second pair oo-2 reserves would let two CPUs send without it, only if
  measured worth it. `PROC_HOLD` already means "not preempted", never "alone".
- **The first SMP stage** (after the card exists and the emulator has a second CPU): the CPU ID read, a second
  `k_cpu`, `ILOCK`'s spin, the IPI and the second tick, CPU 1's start, and every device interrupt routed to CPU 0, so
  the handlers' shared direct page (`k_idp`) and their queues' other side stay as they are. The big lock stays. Its
  tests: the stress on two CPUs; two `LETTER`s finishing in about half the time of one after the other; the lock's
  watchdog quiet.
- **Later, if measured:** the allocator's own lock, device interrupts to either CPU (each handler's direct page per
  CPU), per-CPU run queues.

### What would have had to be torn out, and its SMP-ready form ###

| A one-CPU shortcut | Why it would be torn out | The SMP-ready form | Its cost now |
|---|---|---|---|
| the kernel run with interrupts off as its lock | locks nothing between CPUs; holds off interrupts for whole file calls | `k_lock` by `TSB` (M1) | about 20 cycles a call |
| `SEI` sections for the queues a handler shares | the other CPU's handler isn't held off | `ILOCK`/`IUNLOCK` (M1) | none: the same instructions on one CPU |
| `k_ijmp`, the dispatcher's one global pointer (`sysarea.s:108`) | two CPUs in the dispatcher at once overwrite it | push the handler's address and `RTL` (M1) | about 2 cycles |
| one interrupt stack at a fixed place | two CPUs' interrupts would share it | its top in `k_cpu` (M1) | a load |
| `k_cur` and `k_prog` as globals | each CPU has its own current process | `PC_CUR` through the macro (M1, M2) | a load, or none on one CPU |
| `k_ticks` read with `SEI` (`oscall.s:263-269`, `time.s:324-330`) | the other CPU's tick can change it meanwhile | read twice until it agrees, as `k_ms_read` does | a few cycles |
| a dying process freeing its own kernel stack | the other CPU could take the pages while it still runs on them | its collector frees it (M2) | 2 pages a zombie, until collected |
| "is it a program's code" by its bank (`oscall.s:762-768`) | another CPU may hold the lock while this one runs a program | "this CPU holds no lock" (M3) | none |
| `PROC_HOLD` meaning "nothing else runs" | can't hold on two CPUs without stopping the other | "not preempted" (M6), said so in the book | none |

### The asks of the future dual-CPU card ###

What OODOS would ask of the card (oo-2's kickoff 19, "Two CPUs, reserved"; the north bridge's `$40-$4F`). These are
asks for oo-2's design to answer, not a design.

1. **A CPU ID register** each CPU reads as its own number (0 or 1), in one read with no side effect. The kernel finds
   its per-CPU record by it.
2. **Interrupt routing by module ID,** each ID to CPU 0, CPU 1 or both, with every ID to CPU 0 at reset. NMI (Break)
   to CPU 0 only, or a choice.
3. **An inter-processor interrupt:** a write that raises an IRQ on the other CPU, on a vector of its own (or a bit the
   dispatcher can read), cleared by the receiver. It must wake a CPU in `WAI`.
4. **A tick for each CPU:** the bridge's timebase interrupt (ID `$D`) delivered to both, each acknowledging its own,
   or a timer for each CPU on the card. Without it, CPU 0's tick would have to send CPU 1 an IPI every 10 ms.
5. **Starting and parking the second CPU:** held (in reset or stopped) until CPU 0 writes where it starts, so it never
   runs the ROM's cold start; and a way to stop it again, for leaving to the ROM's monitor or a cold boot.
6. **MLB's lock confirmed for 16-bit read-modify-writes:** `TSB`, `TRB`, `INC` and `DEC` on a word hold MLB through
   both bytes' read and write, and the arbiter grants no DMA take or external master inside it (as `hw/design.md`
   says for the bus grant, 4308-4338).
7. **No caches or write buffers between the CPUs** that would let one see its own write before the other: memory is
   in order for both. If the card ever adds one, a barrier the kernel can issue.
8. **The locks at `$40-$4F`**, if built: a read that takes and a write that drops, so a CPU can take one before it has
   a stack (CPU 1's start). With MLB, `TSB` on RAM does everything else; these are optional.
9. **Of ooe-6502:** the second CPU domain in the 65C816 core and the test API (`regs816` and breaks for each CPU), so
   the first SMP stage is tested as the others are.

## 14. D8's correction ##

D8 ([oodos2.md](oodos2.md#d8-scheduling)) said, against preemptive multitasking (c): "no memory protection (the 65C816
has no MMU), the file system library holds one context per volume and isn't reentrant, and every driver would need
locks." The corrected wording, applied there:

> **Against (c), as weighed for 2.0 (corrected 2026-12-06).** The 65C816 has no MMU, so nothing stops one program
> from writing another's memory or OODOS's: there is no protection between tasks. That limits how safe tasks are, not
> whether they can switch: the CPU saves and restores a task's registers on an interrupt as on any machine, and a
> switch is a stack pointer swapped. The real barriers were the kernel's reentrancy: one kernel stack, which every
> call ran on and `PROC_RUN` nested on; liboofs's contexts per volume and the file group's C, with its state in
> statics and one direct page; and the drivers' shared state (the key queue's reader, the SD card's transfer, the
> protocol cards' one command at a time), written for one caller at a time. One kernel lock answers them: a process
> holds it from its call's entry to its return and gives it up only where it waits, and the file system and each
> card get a lock a process may wait holding.
>
> **Decided (the owner, 2026-12-06): (c), preemptive multitasking among programs in 2.x, with one kernel lock,** after
> a comparison with cooperative scheduling: 2.0's frozen interface has no yield call and its programs assume they own
> the machine; the kernel work is nearly the same either way; and a switch costs about 100-200 cycles against a
> 10 ms slice of 102,300 cycles at 10.23 MHz. **The design must not hinder a second CPU** (SMP is a goal for future
> machines). The plan, for the owner's review: [sched.md](sched.md). The recommendation below was 2.0's, as built.

D8's 2.0 recommendation stays in the record, headed "Recommendation (2.0, as built)", and a row for the decision is
added to its table of what is already fixed.

## 15. Questions for the owner ##

1. **Is a background program an addition, not a break?** The freeze lists "one program at a time" among the things a
   program relies on. (a) Yes: for a program that uses none of the additions nothing it can see changes but time and
   counts never promised; reword chapter 2 as section 10 says. (b) No: multitasking is OODOS 3.0. *Recommendation:*
   (a).
2. **A background program's output:** (a) to the console, interleaved with the foreground's, each `CON_WRITE` whole
   from M6; (b) held until it is made the foreground; (c) thrown away. *Recommendation:* (a): it is what a user
   expects of `&`, and (b) can hang a program that only prints.
3. **A background program's `CON_IN`:** (a) waits until it is made the foreground; (b) `E_BUSY` at once; (c) shares
   the keys. *Recommendation:* (a): no error a 2.0 program doesn't know, and `FG` resolves it.
4. **The foreground's share:** (a) equal slices; (b) two slices to a background one's one, and the front of the queue
   when a key wakes it; (c) strict priority (a busy foreground stops the background). *Recommendation:* (b).
5. **Orphans:** (a) given to the kernel's process, running on, collected when they end; (b) ended with their parent;
   (c) given to the shell. *Recommendation:* (a): a job the shell started outlives an `EXIT` from the shell, which
   the kernel restarts, and `JOBS` and `KILL` still reach it.
6. **How `PROC_KILL`'s end is reported:** (a) as Break (`PW_BREAK`, `E_BREAK`); (b) a new `PW_KILL` value. *Recommendation:*
   (a): a 2.0 parent (the 2.0 shell among them) already knows it, and a new value would reach callers that don't.
7. **How many processes:** (a) `K_PROCS` 16, the command line out of bank 0, kernel stacks of 512 bytes; (b) 32; (c)
   keep 8. *Recommendation:* (a): the pool allows about ten at the default stack, more with smaller ones, and 16
   records cost under 1.5 KB.
8. **IDs:** (a) the lowest free, as 2.0 gives them; (b) the next after the last given, round to 2, so an ID is reused
   as late as possible. *Recommendation:* (a) for compatibility with what the book says ("the next free one") and the
   tests, with zombies keeping their ID until collected so `PROC_WAIT` can't meet a reused one; (b) only if `KILL` by
   a stale ID turns out to matter.
9. **Timing-sensitive programs:** (a) `PROC_HOLD`, capped at 50 ms, for the foreground and the holders of the display
   and sound cards; (b) a priority class; (c) nothing: a program sets I. *Recommendation:* (a).
10. **Who may move the console and kill:** (a) `PROC_FG` only by the foreground itself, `PROC_KILL` by anyone but on
    the kernel's process; (b) both only by an ancestor; (c) anyone. *Recommendation:* (a): there is no protection
    anyway, and (b) stops the shell from reaching an orphan.
11. **The file lock's reach:** (a) one lock for `OOFS.BIN`, the block layer, the cache and the SD driver; (b) a lock a
    volume. *Recommendation:* (a): `fs.c`'s statics and its one direct page make (b) a rewrite of the file group.
12. **The first SMP step:** (a) the one kernel lock, every device interrupt to CPU 0; (b) finer locks first.
    *Recommendation:* (a).
13. **The release:** (a) OODOS 2.2 after M6 (M7), the stages merged one by one with no release between; (b) a release
    after M3 with the process calls, M4-M6 in 2.3. *Recommendation:* (a): until M5 a file call holds the CPU for its
    length and until M6 a long `CON_WRITE` does, and a release in between would show both.
14. **Break with background jobs:** (a) it ends the foreground only; a second within a second leaves for the ROM's
    monitor as now; (b) it ends every process. *Recommendation:* (a): `KILL` is for the rest.
15. **The asks of the dual-CPU card** (section 13): (a) sent to oo-2 now as a note on "Two CPUs, reserved", for when
    the card is designed; (b) kept here until then. *Recommendation:* (a), as a note only: oo-2 decides.
