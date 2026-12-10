# Preemptive multitasking in OODOS 2.x #

**Status: approved by the owner, 2026-12-06 (the answers at the end). P1-P6 and P8 (its output buffered, [redir-buffer.md](redir-buffer.md)) are built, and go out in OODOS 2.3 ([release-2.3.md](release-2.3.md)); P9 is
2.4's.** The owner decided on 2026-12-06 that
OODOS 2.x gets preemptive multitasking with one kernel lock, and that the design must not stand in the way of a second
CPU. This record is that plan: what the kernel has now, what each piece becomes, the stages, the additions to the
interface, what a dual-CPU card would be asked for, and the questions still open. **Amended the same day** at the
owner's word, for the owner's idea of a cache in the north bridge (below): affinity, a migration hook, a shared or private
attribute for each page, the lock macros as the one place for a barrier, the card's seventh ask rewritten, and the
stages renamed P1-P7 (from M1-M7, which met the Mac app's and the emulator's milestones). A stage is always named
"P*n*" alone; another record's PROPOSED choice is always named with its stage ("S5's P1"). D8's text in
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
- **The owner's idea for SMP** (2026-12-06), which the plan must not prevent and should welcome: **a cache managed by
  the north bridge,** perhaps inside it, since an FPGA can hold one. **Processor affinity** keeps a CPU bound to a task,
  so the CPU runs from its cache undisturbed. **Shared memory** needs locks and the cache's lines invalidated,
  arbitrated by the north bridge. So OODOS knows which pages are shared, keeps a task on one CPU where it can, and
  has one place to flush when it moves a task or takes a lock.

- **Process limits, for a GUI's session manager** (the owner, 2026-12-06): a window or session manager must be able
  to own more than ten programs running under it. So: **`K_PROCS` 64**; **the command line out of bank 0**; **small
  stacks for GUI programs**; and two calls, **adopting orphans** (`PROC_ADOPT`) and **ending a whole tree**
  (`PROC_KILLTREE`). Question 7 is answered by it; sections 1, 6, 8 and 10 and stage P3 carry it.
- **Redirection and pipes** (the owner, 2026-12-06, added before sign-off): each process gets standard input, output
  and error streams, the console or a file, inherited by its children; the shell's `>`, `>>`, `<`, `2>` and `2>&1`
  (stage P8, in 2.3), so `PROG > LOG.TXT &` keeps a background job off the screen; and pipes, `A | B` (stage P9,
  after P6). Section 7 carries it; questions 19-23.
- **A guard under each stack** (the owner, 2026-12-06, question 18): a guard word the loader writes at the foot of
  each program's stack and each kernel stack, checked at every switch and when a process leaves; a changed word ends
  the process as a fault. Section 8 and stage P2 carry it.
- **The release is OODOS 2.3:** 2.2 went out with the shell's Tab (2026-12-06), the shell at version 4, so the
  scheduler's additions are 2.3's and its shell is version 5.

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
- **Additions, as OODOS 2.3:** the processes group (`$04`) at interface 2, with nine new calls (start without
  waiting, wait, kill, list, yield, foreground, hold, adopt orphans, end a tree); the shell at version 5 (`&`, `JOBS`,
  `FG`, `KILL`). Up to 64 processes, bank 0 permitting (section 8). No error
  codes, no `PW_` values, no layouts of 2.0 changed.
- **Per-CPU from the start:** the current process, the interrupt stack, the idle context and the switch flag live in
  a per-CPU record, CPU 0's the only one. The interrupt-off sections become a macro that becomes a spinlock on two
  CPUs.
- **Ready for a bridge's cache:** each record keeps the CPU it last ran on (`PR_AFFIN`), which the scheduler prefers;
  the switch has a migration hook (empty on one CPU) where a task that changes CPU has its lines written back; the
  allocator marks every page shared or private; and the lock macros are the one place a barrier would go.
- **Seven stages,** P1-P7, each a branch tested on ooe-6502's OO-2 kit; SMP is a later stage, after the card.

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
| `PR_SFLAGS` | 1 | `SF_KILL` (Break, `PROC_KILL` or `PROC_KILLTREE` pending), `SF_HOLD` (in a hold), `SF_INTR` (its wait can be cut short), `SF_ADOPT` (it takes its descendants' orphans: `PROC_ADOPT`) |
| `PR_SLICE` | 1 | ticks left in its slice |
| `PR_CPU` | 1 | the CPU it is on, `$FF` none (two CPUs must never resume it at once) |
| `PR_AFFIN` | 1 | its affinity: the CPU it last ran on, which the scheduler prefers; for a process never run, the CPU that loaded it (its segments were written there); `$FF` none. Set at each switch in |
| `PR_TICKS` | 4 | ticks it has run, for `PROC_LIST` |
| `PR_HOLD` | 4 | a hold's end, in milliseconds |

New states: `PS_READY` (on the run queue), `PS_SLEEP` (on a wait queue), `PS_ZOMBIE` (ended, its exit code kept until
its parent collects it). `PS_RUNNING` keeps its value 1 and means "on a CPU". `K_PROCS` rises to 64 (question 7, decided; section 8).

**SMP:** the record has no per-CPU state but `PR_CPU` and `PR_AFFIN`. A process can run on either CPU; its stack and
direct page are in bank 0, which both see. `PR_AFFIN` is where a bridge's cache comes in: a process kept on one CPU
finds its lines in that CPU's cache, and one that moves passes the migration hook first (section 3).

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
| `CON_IN` | `oscall.s:383-398` | `k_key` (`kbd.s:251`) until a key, `k_brk` checked | sleeps on the key queue; `kq_put` (`kbd.s:221`) wakes it (P3) |
| `TM_SLEEP` | `time.s:334-363` | reads the mirror until the time has passed | sleeps on the timer list until the tick before its deadline, spins with yields for the rest (P3) |
| the SD card's sectors | `sd.s:333-341` | DMA channel 0's terminal count, `SD_ERR`, 1 s each sector | sleeps; DMA's interrupt (ID 8, `DMA_IEN` bit 0) re-arms each sector and wakes it at the last or at `SD_ERR`; a timed wait for the 1 s (P5) |
| the SD card's ready and idle | `sd_ready`, `sd.s:523-545`; `sd_idle`, `sd.s:549-560` | `SD_READY` (about 50 ms after a card goes in) and `SD_BUSY` polled | `SD_READY` a timed wait that polls each tick; `SD_BUSY` by the command-done interrupt (`SD_ISR` bit 0, unused today) where it is long, else a spin (P5) |
| DMA copies | `blk.s:1346` (`k_copy`), `fload.s:184-188`, `sound.s:877-881` | `DMA_STATUS`'s bit polled | sleeps on the channel's terminal count interrupt where the copy is long (P5); block mode stops the CPU anyway |
| the protocol cards' replies and events | `dp.s:43-56` (`dp_ready`), `dp.s:78-157` (`dp_wait`) | the event ring's head polled, 1 s | sleeps on the card's `DP_IEN` event interrupt, with a lock for each card (P6) |
| `IN_READ` with `IRF_WAIT` | `input.s:636-670` | the input queue polled, `kb_poll` each turn | sleeps on the input queue (P3 yields, P6 sleeps) |
| `SIO_READ` with `SRF_WAIT` | `serial.s:347-375` | COM2's receive ring polled, `sio_poll` each turn | sleeps on the ring (P3 yields, P6 sleeps) |
| `SIO_WRITE` | `serial.s:404-440` | COM2's THRE and CTS polled | a send buffer by the transmit interrupt (S12a's deferred P9) (P6) |
| the console's output | `console.s:63-77` (`k_putc`) | COM1's THRE polled for every character | a transmit buffer by COM1's interrupt, a console lock around each `CON_WRITE` (P6) |
| the clock's I²C | `rtc.s:77` (`rt_wait`) | the bridge's BUSY | stays a spin: far under a tick |

At 19,200 baud a character takes about 0.52 ms, so a 2,000-character `CON_WRITE` holds the CPU for about a second
today. Under one lock that is a second no other process runs, which is why the console's output is a stage of its own.

### The protocol cards' rings ###

`dp.s` sends one command at a time and polls for its reply; its header says it relies on single-tasking
(`dp.s:9-12`): "the command ring is empty whenever a command is sent". Its buffers `dp_cmd` and `dp_ev` and the card
pointer `dpb` are globals (`dp.s:24-37`). The kernel's own `k_putc` reaches the sound card: BEL rings its bell
(`console.s:70-72`, `snd_bell`), so any process's output can send a sound command.

**Becomes:** under the kernel lock with polled waits (P1-P5) nothing changes: a command and its reply happen inside one
holder's call. When the waits sleep (P6), each card gets a lock that a process may sleep holding, around a command
and its reply, `dp_cmd` and `dp_ev` included. The bell takes the sound card's lock too.

**SMP:** one ring pair a card is enough while one CPU at a time sends (the card's lock). oo-2 reserves a second pair
per CPU (`hw/design.md`, "Multiple clients"); OODOS needs it only if the per-card lock ever becomes a bottleneck.

### The serial waits ###

COM2's receive is interrupt-driven into `so_rb` (`serial.s:41`, `sio_irq`), its send polled (`serial.s:419-430`).
COM1's input goes into the key queue by its interrupt (`kbd.s`); its output is polled (`console.s:65-67`).

**Becomes:** P3 makes the reads yield instead of spin; P6 makes them sleep and gives both UARTs a transmit buffer.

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

**Interrupt-safe locks: the macro.** P1 replaces each of those sections with `ILOCK name` / `IUNLOCK`, which on one
CPU expand to exactly today's `PHP` / `SEI` and `PLP`. On two CPUs they become `PHP`, `SEI`, then a `TSB` spin on
that lock word, and its `STZ` and `PLP`: the handler on the other CPU takes the same lock. **This is the SMP-ready
form, at no cost now;** writing `SEI` alone would have to be found and torn out later (flagged). One such lock is the
**scheduler's** (the run queue, the wait queues, the records' states), taken by wakes from handlers and by the
switch.

**The lock macros are the one place for a barrier.** Every take and drop of a lock goes through four macros:
`KLOCK` and `KUNLOCK` for `k_lock` (the code above), `ILOCK` and `IUNLOCK` for the interrupt-safe ones, and the
sleep locks (the file lock, the cards', the console's) are built on them. No kernel code passes data between CPUs by a
plain word outside a lock. So if a bridge's cache needs a barrier or a flush when a lock is taken (to see what the
last holder wrote) or dropped (to make what this holder wrote visible), it goes in those four macros and nowhere else.
On one CPU, and with a bridge that keeps its cache coherent, they hold no barrier and cost nothing more. The
lock-free reads that remain (the millisecond mirror, `k_ticks` read twice) are of words DMA or a handler writes, and
rest on the bridge keeping DMA and locked read-modify-writes coherent (ask 7).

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
2. the console (input queue reader, output buffer: P6 gives the output its own lock already);
3. each device group's state (each is an exclusive device, so its lock is rarely contended);
4. the process table (the scheduler's lock already covers its states; the table's allocation would move under it);
5. the file system (already its own lock: P5; finer per volume only if liboofs's per-volume contexts are made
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

**The switch, in order:** (1) the old process's S kept in its `PR_SP`; (2) its `PR_CPU` cleared, so another CPU may
take it; (3) the next process picked; (4) **the migration hook,** `k_migrate`, if the next one's `PR_AFFIN` is
neither this CPU nor `$FF`; (5) its `PR_CPU` and `PR_AFFIN` set to this CPU; (6) its `PR_SP` loaded, and the pulls and
`RTI`. The hook sits before (6) because the first thing the new CPU reads is the frame on the process's stack, which
the old CPU may still hold in its cache. It asks the bridge to write back the old CPU's lines of the process's private
pages (its stack, kernel stack, direct page, segments and blocks), and waits for the bridge to say done. With a
bridge that snoops (one shared cache, or per-CPU caches kept coherent) the hook is empty there too. **On one CPU
it is never called** (`PR_AFFIN` is always this CPU), so it costs nothing; its test (a compare with `PR_AFFIN`, about
6 cycles) is in the switch from P2, so the path the SMP stage fills is the one the stages tested.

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

**Per-CPU state, laid out per CPU from the start** (P1). A record for each CPU, `k_cpu`, CPU 0's the only one:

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

**Affinity:** the scheduler prefers a process's last CPU (`PR_AFFIN`). On one CPU that is always the one CPU, so
the single run queue is all the stages build; the field is kept from P2 so that two CPUs need no new state in the
record (section 13 describes the queues it leads to).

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

**SMP:** a run queue for each CPU (section 13): a process made ready goes to its `PR_AFFIN` CPU's queue, and a CPU
takes from another's queue only when its own is empty and it would otherwise idle. `PR_CPU` keeps a record from
running on two CPUs: the switch sets it under the lock and clears it only after the old context's S is kept.

## 5. The waits made real ##

- **`CON_IN`** (P3): sleeps on the key queue's wait while the queue is empty and the caller is the foreground. A
  background caller sleeps until it is made the foreground (question 3). `kq_put` (`kbd.s:221`), from the keys'
  handlers, wakes the queue. Break wakes the sleeper with its kill pending.
- **`TM_SLEEP`** (P3): sleeps on the timer list until the tick before its deadline, then yields in a loop until the
  mirror passes it, so it ends within about a millisecond of the time asked when the CPU is free, as now. Its
  meaning (wait A milliseconds, Break ends it) is the book's and doesn't change. S12a's P7 and the freeze's deferred
  row "`TM_SLEEP` as a real wait (same meaning)" are this.
- **The SD card's completion** (P5): S5's P1 and the freeze's deferred row. DMA channel 0's terminal count interrupt
  (ID 8, `DMA_IEN` bit 0) and the card's `SD_ISR`: the handler re-arms channel 0 for the next sector from `sr_list`,
  and wakes the waiter after the last sector or at `SD_ERR`. The 1 s timeout becomes a timed wait, so a card that
  doesn't answer is still `K_E_IO` after a second.
  *As built (P5):* the caller sleeps only when it holds the kernel lock and the file lock and the scheduler runs
  (`sd.s`'s `sd_cansleep`); the boot's reads, before the scheduler, poll as before. The sleep is uninterruptible
  (`sched.s`'s `k_sleepio`: a kill or Break acts at the call's end) and conditional on a flag the handlers set, so a
  wake between the caller's look and its sleep isn't lost; 1 s without a sector moved (the deadline renewed at each
  sector) is `K_E_IO`. `FLUSH`, `UNMOUNT` and `MOUNT`'s end wait for the command-done interrupt the same way;
  `SD_READY` is slept for a tick at a time; `IDENTIFY` by the CPU and the short `SD_BUSY` waits stay spins.
- **DMA completion** (P5): a channel's terminal count interrupt wakes its waiter. `k_copy` (channel 3) sleeps only
  above a size worth it (a few hundred bytes); below, it spins, since a switch costs about 20 µs.
  *As built (P5), two corrections:* `k_copy` is block mode (`DMA_M2M`): the CPU stops for its length, so there is no
  wait to sleep in, and it stays as it is. The loads from files (`fload.s`'s `fl_feed` for `VID_FLOAD`, `sound.s`'s
  `sn_feed`) move data into a protocol card's open transfer, whose state (`dp.s`'s `dpb`, `dp_cmd`, `dp_ev`, the
  class drivers' and `fload.s`'s globals) no lock covers until P6's card locks (section 1, "The protocol cards'
  rings": polled through P5). So `VID_FLOAD` and `SND_FLOAD` take the file lock with polled waits (`fs.s`'s
  `w_vfload`, `w_sfload`, `fk_poll`) and keep the kernel lock throughout, as before P5; their feeds sleep with P6.
- **The device groups' blocking calls:** `IN_READ` and `SIO_READ` with their wait flags yield in P3 (so they no longer
  hold the lock while they wait) and sleep in P6. `SIO_WRITE` gets its send buffer in P6. The video and sound
  groups' calls wait for their card's reply: P6 makes that a sleep under the card's lock.
- **`PROC_WAIT`** and `PROC_RUN`'s wait (P3): sleep on the parent's "child ended".

**How a waiting call resumes (P3, the rule for every handler that waits):** a call that has to wait doesn't resume
mid-handler. `os_entry` keeps the caller's A, its Y and the handler's entry (6 bytes) at the top of the program's
kernel stack; `os_wait` (or `os_yagain`, for a yield) cuts the stack back to them and sleeps, and `os_redo` starts
the handler again from its first instruction when the program wakes. The call is asked again; Break or a kill ends a
sleeper by not restarting it. While a program sleeps, others run and make calls, and any of them may change the
kernel's shared variables. So a handler that waits:

- changes nothing shared before it waits, or keeps what it needs in its own process's record or memory, never in a
  kernel global that another call may use;
- works everything out again from the original request when it restarts, and assumes nothing it set before the wait
  is still as it left it;
- waits before it has done any of its work, or records its progress where a restart finds it (its process's record,
  the caller's block), or returns what it has done so far and lets the caller ask for the rest. A read that took 40
  bytes of 100 and then waits must not start again at 0.

Every wait in P3 (`CON_IN`, `TM_SLEEP`, `PROC_WAIT`, `PROC_RUN`'s wait, the yields of `IN_READ` and `SIO_READ`)
waits before it has done anything. The calls that can block part way through come later and must follow this
deliberately: `SIO_WRITE`'s send buffer and the card groups' replies (P6), and the pipes' reads and writes (P9).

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
| `$0407` | `PROC_LIST` | A/Y a `PLB_` block: its length the room | the block: a count, then a 24-byte entry for each process: ID, parent, state (ready, running, waiting, ended), flags (foreground, holding, the kernel's, adopts orphans), name (16), ticks run (4) | filled to its room; A the processes there are |
| `$0408` | `PROC_YIELD` | | A 0 | gives up the rest of the caller's slice. For a program that polls (a game reading `TM_MS` in a loop) |
| `$0409` | `PROC_FG` | A an ID | A the ID that had it | gives the console (its keys and Break) to that process. Only the foreground itself may give it: `E_BUSY` otherwise (question 10) |
| `$040A` | `PROC_HOLD` | A milliseconds, 0 to end a hold | A the milliseconds granted | section 9 |
| `$040B` | `PROC_ADOPT` | A 1 to take, 0 to stop | A the setting it had | the caller takes the orphans of its descendants: when a process ends, its children that still run go to its nearest living ancestor that has asked, and only without one to the kernel's process (ID 1). The new parent collects them with `PROC_WAIT` as its own. For a session or window manager, so that a helper a program started doesn't escape the session when the program quits |
| `$040C` | `PROC_KILLTREE` | A an ID, or 0 for the caller's descendants | A how many were marked | ends that process and every descendant of it, as `PROC_KILL` does each (`E_BREAK`, `PW_BREAK`), at each one's next safe point; doesn't wait. All are marked under the scheduler's lock in one pass, and a marked process can't start a child (`PROC_START` and `PROC_RUN` return `E_BREAK`), so none escapes by starting one meanwhile. `E_NOTFOUND` for no such process; `E_BADARG` for the kernel's (1), or a tree that holds the caller (0 is how the caller ends all below it) |

**`PROC_RUN` keeps its meaning,** registers and results: it runs the child and waits for it, the child gets the
console if the caller had it, and the caller goes on with its exit code and how it ended. Inside, it is `PROC_START`
and `PROC_WAIT` with the console passed.

**Exit codes** stay `PR_EXIT` and `PR_WHY`, now kept in the zombie record until the parent collects them (by
`PROC_WAIT`, or `PROC_RUN`'s own wait). The book's "its process record keeps its exit code until the next program"
is kept in a stronger form: until its parent collects it.

**Orphans** (question 5): when a parent ends, its children that still run are given to its nearest living ancestor
that has set `PROC_ADOPT`, or, with none, to the kernel's process (ID 1), which collects each as it ends and throws
its code away. They keep running and their devices stay theirs. The shell doesn't set `PROC_ADOPT`, so a job it
started still outlives an `EXIT` from it (question 5's reason).

**A session manager** (the owner's case, 2026-12-06): a GUI's session or window manager sets `PROC_ADOPT`, starts its
programs with `PROC_START`, collects them with `PROC_WAIT`, lists them with `PROC_LIST`, and at logout ends
everything under it with `PROC_KILLTREE` 0. With 64 records and small stacks (section 8) about 30 to 50 programs fit
under it.

**The block layouts:** `PWB_` and `PLB_` follow the house's rule: a length word first, grown only at the end. Their
names go in `os.inc` and `os.h`, with a C wrapper each (`proc_start`, `proc_wait`, `proc_kill`, `proc_list`,
`proc_yield`, `proc_fg`, `proc_hold`, `proc_adopt`, `proc_killtree`).

## 7. The console and devices ##

**Who gets keys: the foreground.** One process at a time holds the console: the shell at boot, a program the shell
runs by `PROC_RUN`, and back to the shell when it ends, exactly as now. Its `CON_IN` gets the keys; Break ends it.
Everything else is in the background:

- **Background input:** `CON_IN` (and `CON_STATUS`, which says 0) from a background process waits until it is made the
  foreground (question 3).
- **Background output:** `CON_OUT` and `CON_WRITE` go to the console, interleaved with the foreground's at the call
  (question 2). From P6 a console lock keeps each line whole (to its LF, 256 characters at most), so lines don't break into each other ([p6.md](p6.md), question 3, the owner's answer of 2026-12-07).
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

**The shell:** its version goes from 4 to 5 (`shell.h:14`). Four additions, each an entry in the User's Guide:

- **`&` at a line's end** runs the program with `PROC_START`, says `[n] NAME` (its ID) and gives the prompt back.
- **`JOBS`** lists the processes (`PROC_LIST`): ID, state, name, and which is the foreground.
- **`FG [n]`** gives the console to process n (the last started, without n), then waits for it as `PROC_RUN` would.
- **`KILL n`** ends process n (`PROC_KILL`).

Before each prompt the shell collects its ended children (`PROC_WAIT` with `PWF_NOHANG`) and says how each ended, as
it does now for the one it waited for.

### Redirection and pipes ###

Added at the owner's word (2026-12-06), so that a background job's output can go to a file instead of the screen
(`PROG > LOG.TXT &`), and one program's output can feed another's input. Today a program's console calls always reach
the console, and oocc's plan maps C's `stdin`, `stdout` and `stderr` onto them
([oocc-programs.md](oocc-programs.md)). Two parts of different sizes: **redirection** (stage P8) needs no preemption;
**pipes** (stage P9) need two programs running at once and real waits, so they come after P6.

**Standard streams.** Each process record gets three: input, output and errors, each either the console or a file
handle. A child gets its parent's at `PROC_RUN` and `PROC_START`, as it inherits the current folder. The console
calls follow them; a program that doesn't know of them sees nothing different:

- **`CON_OUT` and `CON_WRITE`** write to the output stream: the console, or the file by `FS_WRITE`. `CON_WRITE`'s A
  is the characters written, as now, so a full volume shows as a short count.
- **`CON_IN`** reads a byte from the input stream; at the file's end it returns `$1A` (^Z, DOS's and CP/M's end of
  file) on every call (question 20). **`CON_STATUS`** says 1 while the file has bytes or is at its end, so a program
  polling it never hangs.
- **The error stream** is new: `CON_EWRITE` (`$0104`), a 0-ended string to the errors stream, the console unless
  redirected (question 21). oocc's `stderr` uses it where the console group's version has it, else `CON_WRITE`.
- **`PROC_STDIO`** (`$040D`) gets or sets the caller's own three streams (a `SIB_` block: length, flags, three
  handles, `$FFFF` for the console). The shell sets its streams, runs or starts the child, and puts its own back.
- **Handles shared by inheritance:** the handle table counts the processes that use an entry, and closes it at the
  last one's end or `FS_CLOSE`; the 32 handles, every program's together, stay the limit.
- **What can't be redirected:** a program that draws to the screen itself (OOLIB, `VID_` surfaces, GW-BASIC's own
  screen, GUI programs) writes nothing through the console calls, so redirecting it captures nothing. The User's
  Guide says so.

**The shell's syntax** (outside double quotes, so a name with `<`, `>` or `|` in it is quoted): `> PATH` (made or
emptied), `>> PATH` (appended, `FSO_APPEND`), `< PATH`, `2> PATH`, `2>> PATH`, and `2>&1` (errors to wherever output
goes). The shell's own commands (`DIR`, `TYPE` and the rest) write through the same streams, so `DIR > LIST.TXT`
works. With `&`, `PROG > LOG.TXT &` runs in the background with nothing on the screen.

**Pipes** (P9, question 22). `FS_PIPE` (`$0315`) gives two handles, a read end and a write end, over a buffer in the
kernel's bank (1 KB, from the kernel's pages). A reader with nothing to read sleeps; a writer to a full pipe sleeps;
a read when every writer has closed returns 0 bytes, the end. A write when every reader has closed fails with a new
`E_PIPE` (`$001A`, "the other end of the pipe is closed"), so a writer stops (question 23). The shell's `A | B`
starts both with `PROC_START`, A's output the write end and B's input the read end, and waits for both; B is the
foreground and gets Break; A, its reader gone, ends at its next write. A chain `A | B | C` is two pipes. Without
preemption the two couldn't run together, so pipes aren't offered before P9, not even as a temporary file.

### P8, as built ###

Build 36, 2026-12-08, to the plan above and questions 19-21. What it decided or found:

- **The streams are three words of the process record** (`PR_STDIN`, `PR_STDOUT`, `PR_STDERR`): a handle, or 0 for the
  console. With all three 0 nothing is different but the test of a word at each console call's start.
- **The handle table keeps which processes use a handle** (a bit for each of the 64), not a count: `FS_CLOSE` and a
  process's end each take only their own use off, and a handle inherited is usable by its number. The bit is set at a
  load's very end, so a failed load leaves none behind; a child undone before it ran (its parent found to have
  overrun its kernel stack, in `k_runwait`) has its uses dropped there.
- **Locks:** a write to a file takes the file lock, and never the console lock, so the two are never held together by
  it. It goes in pieces of 4,096 characters, one `FS_WRITE` and one taking of the lock each.
- **Break and a kill** are looked at between pieces: a piece is written whole, the next not begun, and the program ends
  as it leaves the call; its handles are dropped as at any end.
- **In the background** a program reads its redirected input at once; only the console's keys wait for `FG`.
- **`PROC_STDIO`'s `SIB_FLAGS` are the streams to set** (`SIF_`), and the block comes back with the streams as they
  were, so the same block undoes it. A stream's handle closed by its process is the console again, for that process.
- **The shell** takes the redirections off the line, makes the files its own streams while a built-in runs or a
  program is loaded and waited for, and then puts its own back. Its error messages go to the errors stream.
  A shell whose own input is a file ends at the file's end (it would read `$1A` for ever).
- **What changes for a line typed:** an unquoted `<` or `>` was an ordinary character (`ECHO a > b`) and no longer is.
- **`CON_OUT` to a file was one `FS_WRITE` a character**, so a program that writes a character at a time was slow to a
  file. Buffered from build 38: "Redirected output buffered", below.
- **Versions:** `OS_IFACE_CON` 2; `OS_IFACE_PROC` stays 2 and `SH_VERSION` 5, neither released yet.
- **Room:** 759 bytes of bank 1 (10,347 free to 9,588): 362 of code and tables, 397 of data, 384 of that the streams.
- **For P9:** a pipe's end is a handle like another, "every writer has closed" is its users' bits empty; `cf_put` and
  `cf_get` go through group `$03`'s own calls, so a pipe's handle works there, but they hold the file lock over the
  call: a pipe's sleep has to let it go. A write that fails is a short count to the console calls, not an error code.

### Redirected output buffered, as built (`feat/redir-buffer`, build 38, 2026-12-08) ###

The owner asked for it; the design is [redir-buffer.md](redir-buffer.md). What it came to:

- **In OOFS.BIN, by the handle**, under the file lock a stream's write already took: no new lock. The kernel's side is one
  operation of its own (`FSK_STREAM`) in place of `FS_WRITE`.
- **A process's end needed nothing new:** every end already closed its handles from `prog_end`, where the file system can
  be entered. Only the error is kept, in the ended record's `PR_OUTERR` (`PR_STDOUT`'s word), for `PROC_WAIT`.
- **A failed write stops the handle's output for good**, and whoever lets go of the handle last is told (`FS_CLOSE`,
  `PWB_OUT`). P8's shell said it for its own commands only, by `CON_WRITE`'s count.
- **Added:** `PROC_OUTBUF` (`$040E`), `PWB_OUT`, `BUFFER`; no version raised, as group `$04`'s 2 and the shell's 5 aren't
  released.
- **Times** (the load included, 1.5 s): 200 characters by `CON_OUT`, 30.8 s to 2.1; `TYPE` of 4 KB, 5.9 s to 0.9.
- **Room:** fs.c grew 4.4 KB, so OOFS.BIN's `file.c` went from bank 3 to bank 6.

### The keys' and the serial card's fixes, as built (`fix/keys-serial`, build 37, 2026-12-08) ###

Found preparing 2.3:

- **`INO_TAKE`** went by the process on the CPU when a key came, so an owner asleep in a call (P3, P6b) had its keys go
  to the console too, and to the shell when it ended. It goes by the foreground now (`k_fg`), as section 7 has it. It
  was the only test of the running program left in an interrupt's path; the devices' other owners are told by the
  caller of a system call.
- **`ser_irq`** took a byte that came after it had emptied COM1, or a FIFO that emptied, for an interrupt with no
  driver ("module 6; its card silenced"), and a second for a stuck card, which halts. It serves its own sources again,
  up to eight times, before it says so (`ser_serve`).
- **`c1_tx` and `so_tx`** read IIR after LSR, so THR emptying between the two lost its interrupt and the ring stopped,
  until the card's next interrupt (a key on COM1, say). No tick or timeout would have started it again. They read IIR first.

### Jobs that park, as built (`feat/bg-park`, build 42, 2026-12-08) ###

For 2.4, the owner's word of 2026-12-08: `OOBASIC &` waits, doing nothing, until `FG` brings it up, as `vi &` does on
Unix. In 2.3 only `CON_IN` waited (question 3), so OOBASIC took the screen, and its keys went to the shell too.

- **The rule:** a job waits until it is the foreground at the first call that needs the person: `CON_IN` (as before),
  `VID_OPEN`, and `IN_OPEN` or `IN_ENABLE` for the keys, the mouse, the game port, the gamepads or with `INO_TAKE`. It
  is a sleep on `WQ_FG` before the call has done anything (`oscall.s`'s `k_park`), so a kill ends it there, and once it
  is the foreground the call starts again. OOBASIC opens the display before it says anything, so nothing shows before.
- **`CON_STATUS` doesn't park.** Its entry says it never waits, and is 0 in the background; a Unix program that polls
  isn't stopped either; and a long job that looks for a key to stop early should run on. The cost: a program that polls
  for a key it must have uses its slices in the background.
- **Only what `&` starts:** 2.3 let a background program open the display, and a program that starts such a child and
  waits for it (`PROC_WAIT`) would never go on if the child parked. So it is asked for, by the bit `PRF_PARK` of
  `PROC_START`'s reserved flags, which the shell's `&` sets. `SF_PARK` marks the process, and what it runs or starts
  has it too, until it is first the foreground (`k_setfg`).
- **`FG` of a script in the background** (a second shell, say) that waits in `PROC_RUN` for a program that parks:
  `k_runwait` passes the console on to that program.
- **`JOBS`** marks a process asleep on `WQ_FG` `(until FG)`, by `PROC_LIST`'s `PLF_PARKED`.
- **`CON_FG` (`$0105`)** waits the same way and does nothing else: the shell's, before its prompt, so that a second
  shell started by `&` doesn't print one over the first's.
- **The shell ending** leaves a parked job parked, OODOS's own child, for the next shell's `FG n` or `KILL n`, as any job.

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
cheapest first; **1-3 decided** (the owner, 2026-12-06, for a GUI's session manager with more than ten programs):

1. **`K_PROCS` from 8 to 64** (question 7, decided): the record is 76 bytes with the new fields, in the kernel's
   bank, not bank 0, so 64 cost about 4.75 KB there. A limit the book names ("seven deep") only rises. Bank 0, not
   the table, is then what limits the count.
2. **The command line out of bank 0** (decided): the book promises "a page of its own" and a 24-bit pointer, not
   bank 0 (`02-programs.md`, "How it starts"), so the page allocator gives it from memory beyond bank 0. One pool
   page a process saved.
3. **Smaller stacks for small programs** (decided, for GUI programs): the header already asks, and the books say
   what a program's stack must hold (OODOS's calls run on the kernel stack, so a call costs the program's stack only
   its `JSL`'s three bytes and what the caller pushes). The default stays 4 KB for a program that doesn't ask. The
   GUI's toolkit, when it comes to 2.x, builds its programs with 1 KB by default, and less where a program is
   measured to need less. P2 and P4 measure the shell's and the samples' deepest use, so the figure is a measurement.
4. **A kernel stack of one page** if P2's measurements show 256 bytes is ample (the file stack takes the deep C).
5. **A guard below each stack** (question 18, **decided (a)**, the owner, 2026-12-06): bank 0's pool puts one program's stack beside another's direct
   page or stack, so an overrun today writes into another process unseen. The guard: when a stack is taken, the
   loader writes a guard word in its lowest two bytes; the switch checks the outgoing process's guard and ends a
   process whose word has changed, as a fault (2.0's `PW_FAULT`, A `E_FAULT`, as BRK and COP are: no new value),
   before the next process runs. About 10 cycles a switch. It catches an overrun at the next switch, not the write
   itself; a write that jumps over the guard (a large local array) is missed, so the books still say what a stack
   must hold. A compiler may add its own check (oocc's, if it gives one), which this doesn't replace.
6. **Not proposed:** copying a sleeping process's stack out of bank 0 and back. It works on this CPU, but costs a
   copy at each switch and pins the design to one CPU's view of bank 0.

With the command line out of bank 0, a process takes its direct page (1 page), its stack and its kernel stack (2, or
1 with option 4). The kernel's process takes its own kernel stack, so 204 pages are left for programs:

| Programs' stacks | Pages each (kernel stack 2) | Programs that fit | Pages each (kernel stack 1) | Programs that fit |
|---|---|---|---|---|
| 4 KB (the default) | 19 | 10 | 18 | 11 |
| 2 KB | 11 | 18 | 10 | 20 |
| 1 KB (GUI programs) | 7 | 29 | 6 | 34 |
| 512 bytes | 5 | 40 | 4 | 51 |

The shell is among them. A program's other memory (its code, data and what it allocates) is outside bank 0 and
doesn't count here. A load that finds no room in bank 0 fails as today (`E_NOMEM`); `PROC_LIST` and `MEM_INFO`
show what's left.

### The pool for 2.6, as built (`fix/kernel-pool`, 2026-12-10) ###

The owner's decision (2026-12-10): the file stack from 8 KB to 2 KB and the shell's header stack to 1 KB, each from
its measured deepest use, and P6c's stress back to the eleven programs it was first written with.

**Where the pool stood** (main at 2.5.1, measured headless): 248 pages of bank 0. The kernel held 8 for the boot's
stack, 1 for its handlers' direct page, 32 for the file stack (8 KB), 1 for `OOFS.BIN`'s direct page and 1 for its own
process's kernel stack: 205 pages free. A program at the default stack takes 18 (its 16-page stack, its direct page
and its one-page kernel stack), the shell too, so 205 held 11 processes: the shell, a launcher and 9 programs. No leak
and no fragmentation: 14 SPINs started, killed and waited for, three rounds, and the pool came back to 187 pages free
(the shell's 18 taken) each time. P6c's stress (`3ed619f`) was cut to one CARDW for this, a tenth program's start
being `E_NOMEM`; its message's reason, STRESS's children taking pages, was wrong: STRESS starts none.

**The measurements** (a scratch build, not committed: the kernel painted the file stack at boot and each program's
stack at its load with `$C3`, and the rig read back how far down the paint was gone when each case ended):

| Stack | Measured under | Deepest use | Its new size |
|---|---|---|---|
| The file stack (`OOFS.BIN`'s C) | every oo2 suite, 23: `test_oo2_fs`'s scripts (deep paths, long names, the volume checks), `test_oo2_io`'s copies and file stress, `test_oo2_redir`, `test_oo2_cpm` and the rest | 843 bytes (`test_oo2_redir`; `test_oo2_fs` 793, `test_oo2_io` 752) | 2,048 bytes: 41% used, 1,205 spare |
| The shell's (`SHELL.816`) | every oo2 suite, and a scratch case: three shells deep (a script running `SHELL.816` with a script that runs another), a 255-character line, a line of about 120 words redirected, every built-in but those that end the shell (which the suites run), Tab's lists, 40 lines of history and ^T | 189 bytes (`test_oo2_run`; the scratch case 184) | 1,024 bytes: 18% used, 835 spare |

The shell's figure is small because its large tables are static (the line, the script's buffer, Tab's pool,
`PROC_LIST`'s block), and an `OS_CALL` costs a program's stack only its `JSL`'s three bytes and what the caller
pushed (the call runs on the kernel stack). 512 bytes would hold it too; 1 KB, the owner's figure, keeps more than
four times the deepest use for a shell that grows.

**What changed:** `kernel.inc`'s `OS_KSTACK_PAGES` 32 to 8; the shell linked with `--stack-size 1024`
(`oodos2/Makefile`'s `SHELL_STACK`, which `test/oo2/CMakeLists.txt` reads; `oocc.sh prog816`'s `-stack`, passed to
`oodos2/lib`'s Makefile as `STACK`). Both guards stay: the file stack's lowest word, checked at each return from the
C (a new case, `test_oo2_call`'s `a_file_call_that_overran_the_file_stacks_guard_is_said_and_the_machine_halts`,
changes the word at the prompt and sees the next file call halt the kernel with "OOFS.BIN overran the file stack's
guard"), and the shell's, checked at each switch and call's return (P2's cases). Nothing frozen changed: `os.inc`,
`os.h` and the `.816` format are as they were (a header's stack of 0 is still 4,096 bytes); the file stack is the
kernel's own.

**The pool now** (bank 0's):

| | Pages | Bytes |
|---|---|---|
| In use by the kernel: the boot's stack 8, its handlers' direct page 1, the file stack 8, `OOFS.BIN`'s direct page 1, its process's kernel stack 1 | 19 (43 before) | 4,864 |
| Free at boot | 229 (205 before: **24 freed**) | 58,624 |
| In use by the shell: its stack 4, its direct page 1, its kernel stack 1 | 6 (18 before: **12 freed**) | 1,536 |
| Free at the shell's prompt | 223 (187 before: **36 freed**) | 57,088 |

So at the default stack 12 programs run beside the shell (216 pages; 10 before), or 11 beside the shell and a
launcher (P6c's stress: CARDW V and S beside its nine, 7 pages to spare). At 2 KB a program takes 10 pages (22 fit),
at 1 KB 6 (37). The Programmer's Guide (chapter 2, "Programs side by side") says that the pool, not the 64 IDs, is
the limit, with these figures as 2.6's.

**Memory beyond bank 0:** unchanged. Pages and blocks carry the owner's ID, and a program's end frees them. One
program can still take all the free memory (`MEM_ALLOC` has no limit a program, frozen at 2.0 as "one program at a
time"): a second program then gets `E_NOMEM`. A quota is an addition if wanted; none is proposed now.

**Shared or private, for each page** (P2). The allocator marks every page it hands out as one or the other, so a
bridge's cache can later know which pages need coherence:

- **Shared:** the kernel's own pages (`OWN_KERNEL` and `OWN_FIXED`: its data, the file stack, `OOFS.BIN`, the
  handlers' direct page, the system area); the kernel's DMA buffers (`fl_buf` in the kernel's bank, which is shared
  anyway); a block a program allocates for lending to a child that runs beside it (`MAF_SHARED`, below).
- **Private:** everything one process owns alone: its segments, its blocks, its stack, its direct page, its command
  line's page, and its kernel stack.
- **Where the bit lives:** the page allocator's run already has a flags byte (`RUN_FLAGS`, `kernel.inc:86`) with spare
  bits: `MF_SHARED` there costs no memory and about 4 cycles an allocation. The bank 0 pool keeps a byte a page for
  its owner (`b0_own`); a bitmap beside it, `b0_shr`, costs 31 bytes (248 pages) and about 10 cycles an allocation.
  The DMA-only memory under the top megabyte isn't the CPU's, so it has no attribute.
- **Who reads it:** nothing, until a bridge does. Then OODOS gives the bridge the table, or writes the bridge's copy
  at each allocation and free. A bitmap of the CPU's 15 MB at 256 bytes a page is 7,680 bytes, built from the runs
  when the bridge wants it; at 4 KB, 480 bytes (question 16).
- **A block lent to a child** (S12f's P12): today a parent hands a child a block's address, and the parent is asleep
  in `PROC_RUN` while the child uses it, so the parent's lines are written back when the child starts elsewhere (the
  migration hook covers it: the child, never run, carries the loading CPU's `PR_AFFIN`). With `PROC_START` the two run
  at once, so a block meant for both is allocated shared: **`MAF_SHARED`,** a meaning given to a bit `MEM_ALLOC`
  reserves (an addition, the memory group at interface 2, P3). On one CPU it only sets the bit.
- **Giving a block to another process** (deferred at the freeze) becomes, when built: flush the giver's lines, then
  mark it shared (or the receiver's private).
- **Freeing a private page** drops its lines from every CPU's cache before the page can be handed out again (the same
  hook, its other half), so a stale dirty line can never be written over the next owner's data.

**DMA buffers:** the channels are fixed by device (D5), so two processes never share one except channel 3, the
kernel's copies, which runs under the lock of whoever asked (the file lock for the loads, a card's lock for its
transfers). The sector cache is in DMA-only memory under the file lock; `fload.s`'s one kernel buffer (`fl_buf`,
`fload.s:34`) is under the file lock and the card's. A DMA into or out of a program's private block (a file read
copied by channel 3, a sample loaded from memory) relies on the bridge keeping DMA coherent with its cache (ask 7).
If a bridge can't, the kernel writes back or drops the lines of the transfer's range before it arms the channel:
one macro, `DMA_SYNC`, at each place a channel is armed (`k_copy`, `sd_xfer`'s `sd_arm`, `fload.s`, the cards'
loads), empty until then.

## 9. Timing-sensitive programs ##

A program holding the display or the sound card may need a stretch without being preempted: a raster effect timed by
timer 1, a sample fed by hand. **`PROC_HOLD`** (`$040A`): A milliseconds; while the hold lasts, the tick doesn't
preempt the caller. It ends at its time, at the caller's next wait (a call that sleeps), or by `PROC_HOLD` 0. The
limits:

- **Who:** the foreground, or the holder of the display or the sound card. Anyone else gets `E_BUSY`.
- **How long:** at most 50 ms a hold (`PROC_HOLD_MAX`, a limit in `os.inc`, so it may rise). A larger A is cut to it,
  and A says what was granted.
- **How often:** after a hold, the next is granted only after every other ready process has had a slice, unless
  the process has since waited at least as long as the hold lasted (the owner, 2026-12-08: [p6.md](p6.md), question 6).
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
| `PROC_START` `$0404`, `PROC_WAIT` `$0405`, `PROC_KILL` `$0406`, `PROC_LIST` `$0407`, `PROC_YIELD` `$0408`, `PROC_FG` `$0409` | group `$04` | `OS_IFACE_PROC` 1 → 2 | P3 |
| `PROC_HOLD` `$040A`, `PROC_HOLD_MAX` | group `$04` | `OS_IFACE_PROC` 2 → 3 (or 2, if it lands in the same release) | P6 |
| `PROC_ADOPT` `$040B`, `PROC_KILLTREE` `$040C`; `PLE_`'s "adopts orphans" flag | group `$04` | with P3's, `OS_IFACE_PROC` 1 → 2 | P3 |
| `PWB_`, `PWF_NOHANG`; `PLB_`, `PLE_`, their states and flags | `os.inc`, `os.h` | with their calls | P3 |
| C wrappers for each call | `os.h`, `oodos2/lib/os.c` | with their calls | P3, P6 |
| (optional) `OS_STATUS`'s block grown at its end: switches, the idle time | group `$00` | `OS_IFACE_SYS` 4 → 5 | P3 |
| `MAF_SHARED` (`$0008`, a bit `MAB_FLAGS` reserves): the block is shared with another process running at the same time | group `$02` | `OS_IFACE_MEM` 1 → 2 | P3 |
| the shell: `&`, `JOBS`, `FG`, `KILL` | the shell | `SH_VERSION` 4 → 5 | P4 |
| Standard streams in the process record; `PROC_STDIO` `$040D`, `SIB_` | group `$04` | `OS_IFACE_PROC`, with P3's or the next | P8 |
| `CON_EWRITE` `$0104`, the error stream; `CON_OUT`, `CON_WRITE`, `CON_IN` and `CON_STATUS` following the streams | group `$01` | `OS_IFACE_CON` 1 → 2 | P8 |
| the shell: `>`, `>>`, `<`, `2>`, `2>>`, `2>&1` | the shell | `SH_VERSION` with P4's 5, or 6 | P8 |
| `FS_PIPE` `$0315`; `E_PIPE` `$001A` | group `$03` | `OS_IFACE_FS` 2 → 3 | P9 |
| the shell: `|` | the shell | `SH_VERSION` with P8's, or the next | P9 |
| OODOS's version | `OS_VERSION`, the banner | 2.2 → 2.3 at the release | P7 |

**`MAF_SHARED` changes nothing on one CPU** but the page's attribute; it is there so programs mark what they share before a cache makes it matter (question 17). **One new error code, for pipes only:** `E_PIPE` (P9, question 23); for the rest, `E_NOTFOUND`, `E_BUSY` and `E_BADARG` say everything the calls need. **No new `PW_` value:**
a killed process ends as by Break (question 6). **No layout of 2.0 changes:** `PRB_` is reused as it is by
`PROC_START`; its reserved `PRB_FLAGS` stays 0.

**Meanings widened, which the owner should confirm** (question 1). The freeze's (a) describes "one program at a time,
a child nesting under its parent's `PROC_RUN`", and the book's chapter 2 says "One program runs at a time". For a
program that uses none of the additions and is run in the foreground, nothing it can see changes: its parent waits,
it gets the keys, Break ends it, its children nest. What it can notice is time (cycle timing isn't covered), counts
that were never promised constant (`OS_STATUS`'s programs, `MEM_INFO`'s free pages, the IDs it is given), and a
background program's output on the console if the user started one. The proposed wording for chapter 2: "A program
runs as if it were alone: its parent waits in `PROC_RUN` until it ends, and it has the console. Other programs may run
beside it in the background (OODOS 2.3: `PROC_START`, the shell's `&`); it can't see them but by `PROC_LIST`, and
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
  Until P5 that is a file call with polled SD transfers (up to tens of milliseconds for a large read); until P6 a
  long `CON_WRITE` (about half a millisecond a character). Block-mode DMA stops every CPU for its length (64 KB is
  about 6 ms), as today.
- **liboofs isn't reentrant**, and `fs.c` keeps the call's state in statics (`fs.c:82-113`) with one direct page
  (`ofs_dp`). The file lock (P5) is held for every entry to `OOFS.BIN` (`ofs_enter`), including the loader and a
  program's end (`ofs_end`), and covers the block layer and the cache under it. Until P5 the kernel lock is enough,
  because nothing in a file call waits with the lock given up. The risk is a path into the cache or the SD driver
  that doesn't come through `ofs_enter` (`k_flush`, `blk_idle`, `k_reboot`): each takes the file lock too.
  *As built (P5):* `fs.s`'s `fk_take` and `fk_drop` (a holder's record and a depth; a waiter sleeps on `WQ_FILE`,
  uninterruptibly), taken by `fs_h`, `ofs_kcall`, `ofs_end`, `ofs_enter` (nested), the loader's calls (`PROC_RUN`,
  `PROC_START`, `PROC_CWD`, the shell's start) before they fill `rn_` and `ld_args`, `k_flush`, `blk_idle` (when a
  card change is pending), and `k_leave` and `k_reboot`, which take it first and never drop it (on one CPU that is
  their "stop the scheduler": no file call starts after it). `prog_end` no longer keeps the ending program's ID or a
  fault's place in globals across `ofs_end` and `k_flush`, which may sleep now, and `trap_k` tells the kernel's own
  BRK by the kernel lock, not `ofs_busy` (a file call asleep in the C leaves `ofs_busy` set while others run).
- **The ROM's entries aren't reentrant** (8-bit, their own direct page and state), and OODOS calls them only to leave
  (`ROM_MONITOR`, `ROM_COLD`). `k_leave` and `k_reboot` stop the scheduler and park a second CPU first. A program
  that calls the ROM's console entries under OODOS was never supported (D7), and with other processes running it
  meets theirs.
- **DMA channel sharing:** none between devices (fixed channels, D5). Channel 3 is the kernel's, used by whoever holds
  the lock its caller needs. The mirror (channel 7) needs nothing.
- **What a bridge's cache would add** (none of it on one CPU, or with a bridge that keeps everything coherent):
  - **A page marked wrong.** A shared block marked private (a program that lends a block to a child it started with
    `PROC_START`, without `MAF_SHARED`) is read stale on the other CPU, silently. The default for a program's blocks is
    private, so the program must ask; the book says so with `PROC_START`.
  - **Writes the kernel makes into a private page from the wrong CPU.** A call runs on its caller's CPU, so the kernel's
    writes into the caller's buffers land in the caller's cache; the exceptions are the loader (it writes a child's
    segments and command line on the parent's CPU: the child's first `PR_AFFIN` covers it) and anything that would
    write another process's memory later (none in the plan).
  - **Stale lines on reuse:** freed private pages must be dropped from the caches before reuse (above).
  - **DMA and the cache:** a transfer into a page a CPU has cached; ask 7, or `DMA_SYNC`.
  - **The cost of moving:** a migration writes back a whole cache's worth of a process's lines in the worst case;
    affinity keeps it rare, and stealing (an idle CPU taking work) is where it happens.
  - **A barrier in every lock** would make every `OS_CALL` and every queue section slower; ask 7 asks the bridge to
    say which model it has, so the macros hold one only if it is needed.
  - **Debugging:** a coherence bug shows only on the real cache. The emulator's model of the bridge would need the
    cache too, or an option that drops lines at random, to make such bugs show in tests.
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
  and P2's tests resume each kind.
- **Kernel code outside bank 1.** `nmi_k` and `trap_k` decide "a program's own code" by the interrupted bank being 2
  or more and `ofs_busy` clear (`oscall.s:759-768`, `783-791`). Drivers loaded as modules (D5, deferred) would be
  kernel code in a program's banks. The per-CPU "holds a lock" test, which P3 adds, is the right one; the bank test
  stays only as a second check.

## 12. The stages ##

Each stage is a branch, builds, and is tested on ooe-6502's OO-2 kit through the rig (`test/oo2`, `kernel_rig.h`),
with a raised `OS_BUILD`. Proportional testing: no mutants, no cycle counts or incidental figures pinned. Each stage
runs the suites its change touches, then the branch gate (`tools/check.sh changed main`). New test programs go in
`test/oo2/progs/` and on `progcard.img`; seeded tests take `OODOS_SEED`, and are run on a fresh seed before the stage
is presented.

| Stage | What | Tested by |
|---|---|---|
| **P1. The lock and the per-CPU record** (`feat/p1-lock`) | `k_cpu` (CPU 0's), the macro that finds it; `k_lock` taken and dropped by `TSB`/`STZ` in `os_entry` and `os_ret`, reordered; the held-at-entry fault; `ILOCK`/`IUNLOCK` in place of the main line's `SEI` sections, and `KLOCK`/`KUNLOCK` for `k_lock`: the four macros every lock goes through; the dispatcher without `k_ijmp`, its stack top from `k_cpu`; `k_ticks` read twice instead of under `SEI`. **No behaviour changes.** | every oo2 suite unchanged; a case that breaks inside a call (`break_at_long` on a handler) and finds `k_lock` held, and free at the prompt; the dispatcher's suite (`test_oo2_irq`) |
| **P2. Kernel stacks and the switch, no preemption** (`feat/p2-switch`) | a kernel stack for each process; the file stack for `OOFS.BIN`; the frame macro, `PR_SP`, the switch, the idle context with `WAI`; `PROC_RUN` as start + wait; `prog_end` as zombie + wake; the kernel's process as a thread that starts the shell; the reaper; `PR_AFFIN` set at each switch in, and the migration hook's test (the hook empty); the shared or private attribute (`MF_SHARED` in the runs, `b0_shr` for the pool), set by every allocation; the stack guard (question 18), written by the loader, checked at each switch and when a process leaves. Switches happen only at `PROC_RUN`'s wait and a child's end. **Same behaviour as 2.1.** | `test_oo2_run` (seven deep, exit codes, a fault, everything freed, now the kernel stacks too), `test_oo2_call`, `test_oo2_shell` (Break in a child, Break twice); new: the trace ring shows a parent's switch out and back; the stack canaries intact after the run suite; a program that overruns its stack ended as a fault, its neighbour's direct page unchanged; on the host (`test_oo2_mem`'s harness), the kernel's allocations marked shared and a program's segments, stack, direct page, command line and kernel stack private, and the marks gone with their pages |
| **P3. Preemption and the process calls** (`feat/p3-preempt`) | the tick's slice, the run queue, the switch at the dispatcher's exit, the switch flag in `os_ret`; the foreground; Break to the foreground; `CON_IN`, `TM_SLEEP` and `PROC_WAIT` as sleeps; `IN_READ`, `SIO_READ` yielding; `PROC_START`, `PROC_WAIT`, `PROC_KILL`, `PROC_LIST`, `PROC_YIELD`, `PROC_FG`, `PROC_ADOPT`, `PROC_KILLTREE`; orphans to the nearest adopting ancestor or the kernel; `K_PROCS` 64 and the command line out of bank 0; `MAF_SHARED` (group `$02` interface 2); the book's entries; group `$04` interface 2 | **two programs printing interleaved:** a launcher starts `LETTER.816 A` and `LETTER.816 B` (each prints its letter 200 times with a busy loop between, no waits) and waits for both: both finish, each letter 200 times, and the output changes letter at least 10 times; **a hung program doesn't stop the other:** a launcher starts `SPIN.816` (`BRA *`) and then runs `LETTER.816 C` in the foreground, which finishes in under twice its time alone; `PROC_KILL` ends `SPIN`, `PROC_WAIT` gets `PW_BREAK`, and everything its ID held is freed; Break while the foreground sleeps in `CON_IN`, and while it is preempted; `TM_SLEEP` within its time with a spinner beside it; `PROC_WAIT`'s `E_NOTFOUND` and `PWF_NOHANG`; an orphan collected; **a first kernel-lock stress** (below) without files |
| **P4. The shell's jobs** (`feat/p4-jobs`) | `&`, `JOBS`, `FG`, `KILL`; the ended children said before each prompt; `SH_VERSION` 5; the User's Guide's entries | typed through `type_usb`, read by `screen_text`: `SPIN &` then `DIR` answered; `JOBS` lists `SPIN`; `KILL n` and the next prompt says it ended by Break; `FG` of a job that reads a key gets the typed key; a background `CON_IN` waits until `FG` |
| **P5. The file lock and interrupt-driven transfers** (`feat/p5-io`) | the file lock round `ofs_enter`, `k_flush`, `blk_idle`; the SD card's transfers and the long DMA copies by their interrupts, with timed waits; the 1 s timeouts kept | `test_oo2_blk` with its fault hooks (a read error, DATAW swapped, a card that doesn't answer: still `E_IO` after 1 s); two programs each copying a large file on the same volume, both finishing with the right bytes, `fsck.oofs` clean; a `LETTER` in the foreground keeps printing while a background program reads; **the kernel-lock stress** with files (below) |
| **P6. The console, the devices' waits, and holds** (`feat/p6-devwait`; planned in [p6.md](p6.md) as four branches, P6a-P6d, the room in the kernel's bank first; built, 2026-12-07: its "as built" notes) | COM1's and COM2's transmit buffers by interrupt; the console lock round each `CON_WRITE`; `IN_READ`, `SIO_READ` and `SIO_WRITE` sleeping; each protocol card's lock, `dp_wait` on the card's event interrupt, the bell under the sound card's lock; `PROC_HOLD` | `test_oo2_dev`, `test_oo2_video`, `test_oo2_sound`, `test_oo2_kbd` unchanged; two programs writing long lines: every line whole; a background program printing doesn't slow the foreground's echo of a typed key past a slice; `PROC_HOLD`'s refusals (not the foreground, too long), its cap, and a spinner beside a holder getting no slice during the hold and one after |
| **P8. Redirection** (`feat/p8-redirect`; after P4, needs no preemption; built, 2026-12-08: "P8, as built" in section 7) | the three streams in the process record, inherited; `PROC_STDIO`; the console calls following them; `CON_EWRITE`; the handle table's count; the shell's `>`, `>>`, `<`, `2>`, `2>>`, `2>&1`, its own commands through the streams; the User's Guide's and Programmer's Guide's entries | through the rig: `DIR > LIST.TXT` read back; a program's `CON_WRITE` and `CON_EWRITE` split by `2>`; `< IN.TXT` read to its end, `$1A` at the end and `CON_STATUS` 1; `>>` appends; a background `PROG > LOG.TXT &` leaves the screen unchanged and the file whole; a child inherits and the parent's streams are back after; a full volume gives a short count |
| **P9. Pipes** (`feat/p9-pipes`; after P6, question 22) | `FS_PIPE`, the pipe's buffer and its two sleeps, the end at the last writer's close, `E_PIPE`; the shell's `|` and chains; the entries | `TYPE BIG.TXT \| COUNT` (a test program) gives the file's length for a file larger than the buffer; a writer whose reader ends gets `E_PIPE` and ends; Break in a pipeline ends the foreground and the writer follows; no handle or page left after |
| **P7. OODOS 2.3** (`release/2.3`; prepared 2026-12-08, [release-2.3.md](release-2.3.md)) | the books (chapter 2's wording, chapter 3's entries, chapter 7's foreground), `freeze-2.0.md`'s deferred rows marked built, the version, the release record | the whole oo2 suite; `make -C docs check`; the release steps as 2.1's |

**The kernel-lock stress** (P3 in its first form, P5 in full): `STRESS.816 n seed` makes calls in a random order for
5 s of machine time: `CON_WRITE` of a short line, `MEM_ALLOC` and `MEM_FREE` of random sizes (writing a pattern and
checking it), `PROC_SELF`, `TM_MS`, `TM_SLEEP` of 0-3 ms, `PROC_YIELD`, and from P5 `FS_OPEN`, `FS_READ` and
`FS_CLOSE` of its own file with its contents checked. Four of them run at once with a `SPIN` beside them. It holds:
each ends with exit code 0 (its own checks passed); `k_lock` free and the run queue's records all ready, running or
free at the end; the pages and the pool back at their figures before the run; the trace ring shows switches both from
the tick and from waits; no fault report on the console; from P5, `fsck.oofs` clean. Run on six seeds when it is
written, then on one fresh seed before each stage is presented.

**Not in these stages:** the tick callback (S12a's P6, deferred at the freeze): with a scheduler it can be an event in
the input queue rather than code at interrupt level, its own small plan. Helpers started by Startup (D6, the
manifest's background helpers): `&` in Startup is the first form, P4's.

## 13. SMP ##

### Each stage, for two CPUs ###

- **P1.** Already right: the lock is a `TSB` spinlock; the interrupt-off sections are `ILOCK`s; the per-CPU record and
  the macro that finds it; the dispatcher writes no global. For two CPUs: the macro reads the CPU ID register (ask 1);
  `ILOCK` expands to its spin; a second `k_cpu` entry; a second interrupt stack from the pool.
- **P2.** Already right: the context is on the process's own stack, so a process resumes on either CPU; the idle
  context is per CPU; a zombie's kernel stack is freed by its collector. For two CPUs: CPU 1's start (ask 5) goes to
  its idle context and takes processes from the run queues; `PR_CPU` keeps a record from being resumed twice, cleared
  only after its S is kept; `PR_AFFIN` and the migration hook's place are there, and the hook is filled once a bridge
  says what it needs; the pages' attribute is kept, ready to give the bridge.
- **P3.** Already right: wakes from handlers take the scheduler's lock; the "holds a lock" test is per CPU; a block for
  lending is asked for shared (`MAF_SHARED`). For two CPUs: **a run queue for each CPU** (below), and a wake that makes a process ready while the other CPU idles sends it an
  inter-processor interrupt (ask 3) to leave `WAI`; each CPU needs its own tick for its slices (ask 4); Break's NMI to
  CPU 0 (ask 2), which marks the foreground as on one CPU.
- **P4.** Nothing changes: the shell's jobs are processes.
- **P5.** Already right: the file lock is a lock a process sleeps on, not tied to a CPU. For two CPUs: DMA's and the SD
  card's interrupts go to CPU 0 (ask 2); a waiter on CPU 1 is woken through the scheduler's lock like any other.
- **P6.** Already right: each card's lock and the console's lock are sleep locks. For two CPUs: one ring pair a card
  is enough under the card's lock; the second pair oo-2 reserves would let two CPUs send without it, only if
  measured worth it. `PROC_HOLD` already means "not preempted", never "alone".
- **The first SMP stage** (after the card exists and the emulator has a second CPU): the CPU ID read, a second
  `k_cpu`, `ILOCK`'s spin, the IPI and the second tick, CPU 1's start, and every device interrupt routed to CPU 0, so
  the handlers' shared direct page (`k_idp`) and their queues' other side stay as they are. The big lock stays. Its
  tests: the stress on two CPUs; two `LETTER`s finishing in about half the time of one after the other; the lock's
  watchdog quiet.
- **The run queues on two CPUs.** Each CPU has its own run queue, in its `k_cpu` record, under the scheduler's lock
  (a lock for each queue later, if measured). A process made ready goes to the queue of its `PR_AFFIN` CPU; a wake
  that readies a process for the other CPU while that CPU idles sends it an IPI. **Stealing only when idle:** a CPU
  whose own queue is empty, about to run its idle context, takes the process at the other queue's tail (the one that
  waited longest there), which then passes the migration hook. A busy CPU never takes from another, so a process
  stays on its CPU and in its cache as long as that CPU has time for it. The foreground follows the same rule; if
  the owner wants it never to wait behind a busy CPU while the other idles, stealing already gives that.
- **Later, if measured:** the allocator's own lock, device interrupts to either CPU (each handler's direct page per
  CPU), a lock for each run queue, an affinity a program can ask for (pinning) as an addition.

### What would have had to be torn out, and its SMP-ready form ###

| A one-CPU shortcut | Why it would be torn out | The SMP-ready form | Its cost now |
|---|---|---|---|
| the kernel run with interrupts off as its lock | locks nothing between CPUs; holds off interrupts for whole file calls | `k_lock` by `TSB` (P1) | about 20 cycles a call |
| `SEI` sections for the queues a handler shares | the other CPU's handler isn't held off | `ILOCK`/`IUNLOCK` (P1) | none: the same instructions on one CPU |
| `k_ijmp`, the dispatcher's one global pointer (`sysarea.s:108`) | two CPUs in the dispatcher at once overwrite it | push the handler's address and `RTL` (P1) | about 2 cycles |
| one interrupt stack at a fixed place | two CPUs' interrupts would share it | its top in `k_cpu` (P1) | a load |
| `k_cur` and `k_prog` as globals | each CPU has its own current process | `PC_CUR` through the macro (P1, P2) | a load, or none on one CPU |
| `k_ticks` read with `SEI` (`oscall.s:263-269`, `time.s:324-330`) | the other CPU's tick can change it meanwhile | read twice until it agrees, as `k_ms_read` does | a few cycles |
| a dying process freeing its own kernel stack | the other CPU could take the pages while it still runs on them | its collector frees it (P2) | 2 pages a zombie, until collected |
| "is it a program's code" by its bank (`oscall.s:762-768`) | another CPU may hold the lock while this one runs a program | "this CPU holds no lock" (P3) | none |
| `PROC_HOLD` meaning "nothing else runs" | can't hold on two CPUs without stopping the other | "not preempted" (P6), said so in the book | none |
| one run queue, any CPU takes the head | a task would hop between CPUs and lose its cache each time | `PR_AFFIN` kept (P2); a queue a CPU, stealing only when idle, in the SMP stage | a byte a record, a store a switch |
| a switch with no place for a migration's write-back | the new CPU would read the frame from memory while the old CPU's cache still held it | the hook between picking the next process and loading its S (P2), empty | a compare a switch, about 6 cycles |
| pages handed out with no mark of who shares them | a bridge couldn't tell which pages need coherence; every page would have to be treated as shared, losing what affinity gains | `MF_SHARED` in the runs and `b0_shr` for the pool (P2) | no bytes in the runs, 31 for the pool; a few cycles an allocation |
| kernel data and one process's data in the same page | a page can be only shared or private: the process's data would have to be shared, or the kernel's private and wrong | the kernel's data only in its own pages (its bank, the system area, `OWN_KERNEL` pages); a process's things each in pages of their own (the pool and the allocator already give whole pages); a per-CPU record in a page of its own when there are two | none now: already so; kept so by review |
| the kernel writing a process's private data from another CPU (the loader writing a child's segments) | the child, run on another CPU, would read memory the loader's CPU still held | the child's first `PR_AFFIN` is the loading CPU, so its first run passes the hook (P2) | none |
| a lent block used by two processes at once | private to the lender, so stale on the other CPU | `MAF_SHARED` at allocation (P3); `PROC_RUN`'s lending covered by the hook | none: a bit |
| a private page freed and handed out again as it is | another CPU's stale dirty line could be written over the new owner's data | freeing a private page drops its lines first (the hook's other half), empty now | none now |
| a DMA armed over memory a CPU has cached | the device reads stale memory, or the CPU reads stale lines after | the bridge keeps DMA coherent (ask 7); else `DMA_SYNC` where each channel is armed, empty now | none now |
| a barrier written inline wherever data passes between CPUs | each would have to be found when a cache came | barriers only in `KLOCK`/`KUNLOCK`/`ILOCK`/`IUNLOCK` (P1); no data passed by a plain word outside a lock | none |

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
7. **The north bridge's cache** (the owner's idea, 2026-12-06). OODOS welcomes a cache the bridge manages, perhaps in
   its FPGA, with each CPU bound to its tasks by affinity. What OODOS would ask of it:
   - **it may cache;** OODOS doesn't assume memory is uncached;
   - **it says its coherence model,** in a register OODOS reads at boot: one cache both CPUs share; a cache for each CPU
     that the bridge snoops and keeps coherent; or caches that aren't coherent, which OODOS keeps right by flushes;
   - **it takes a shared or private attribute for each page from OODOS,** at the allocator's 256-byte page or a size
     the bridge chooses (question 16), as a table OODOS hands it or a copy OODOS writes;
   - **it has a write-back (flush) and a drop (invalidate) operation** for a CPU's lines of a range of pages, with a
     way to know when it is done, for the migration hook and for freed pages;
   - **it keeps locked read-modify-writes (MLB) and DMA coherent** with whatever it caches, so a `TSB` lock word, the
     millisecond mirror and a DMA buffer are always seen as memory holds them; if it can't for DMA, it says so, and
     OODOS flushes around each transfer (`DMA_SYNC`);
   - **if it needs a barrier** at a lock's take or drop, an operation for it, which OODOS puts in its lock macros.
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
2. **A background program's output:** (a) to the console, interleaved with the foreground's, each line whole
   from P6 (each `CON_WRITE` at first; lines by p6.md's question 3, 2026-12-07); (b) held until it is made the foreground; (c) thrown away. *Recommendation:* (a): it is what a user
   expects of `&`, and (b) can hang a program that only prints.
3. **A background program's `CON_IN`:** (a) waits until it is made the foreground; (b) `E_BUSY` at once; (c) shares
   the keys. *Recommendation:* (a): no error a 2.0 program doesn't know, and `FG` resolves it.
4. **The foreground's share:** (a) equal slices; (b) two slices to a background one's one, and the front of the queue
   when a key wakes it; (c) strict priority (a busy foreground stops the background). *Recommendation:* (b).
5. **Orphans:** (a) given to the kernel's process, running on, collected when they end; (b) ended with their parent;
   (c) given to the shell. *Recommendation:* (a): a job the shell started outlives an `EXIT` from the shell, which
   the kernel restarts, and `JOBS` and `KILL` still reach it. **Amended (the owner, 2026-12-06):** to the nearest
   ancestor that has set `PROC_ADOPT`, and only without one to the kernel's process; the shell doesn't set it.
6. **How `PROC_KILL`'s end is reported:** (a) as Break (`PW_BREAK`, `E_BREAK`); (b) a new `PW_KILL` value. *Recommendation:*
   (a): a 2.0 parent (the 2.0 shell among them) already knows it, and a new value would reach callers that don't.
7. **How many processes:** (a) `K_PROCS` 16, the command line out of bank 0, kernel stacks of 512 bytes; (b) 32; (c)
   keep 8. *Recommendation:* (a): the pool allows about ten at the default stack, more with smaller ones, and 16
   records cost under 1.5 KB. **Decided (the owner, 2026-12-06): `K_PROCS` 64,** the command line out of bank 0,
   small stacks for GUI programs, and `PROC_ADOPT` and `PROC_KILLTREE`, so a GUI's session manager can run more than
   ten programs under it (section 8's table).
8. **IDs:** (a) the lowest free, as 2.0 gives them; (b) the next after the last given, round to 2, so an ID is reused
   as late as possible. *Recommendation:* (a) for compatibility with what the book says ("the next free one") and the
   tests, with zombies keeping their ID until collected so `PROC_WAIT` can't meet a reused one; (b) only if `KILL` by
   a stale ID turns out to matter.
9. **Timing-sensitive programs:** (a) `PROC_HOLD`, capped at 50 ms, for the foreground and the holders of the display
   and sound cards; (b) a priority class; (c) nothing: a program sets I. *Recommendation:* (a).
10. **Who may change the foreground (which process gets the keys and Break; output isn't affected, question 2) and kill:** (a) `PROC_FG` only by the foreground itself, `PROC_KILL` by anyone but on
    the kernel's process; (b) both only by an ancestor; (c) anyone. *Recommendation:* (a): there is no protection
    anyway, and (b) stops the shell from reaching an orphan.
11. **The file lock's reach:** (a) one lock for `OOFS.BIN`, the block layer, the cache and the SD driver; (b) a lock a
    volume. *Recommendation:* (a): `fs.c`'s statics and its one direct page make (b) a rewrite of the file group.
12. **The first SMP step:** (a) the one kernel lock, every device interrupt to CPU 0; (b) finer locks first.
    *Recommendation:* (a).
13. **The release:** (a) OODOS 2.3 after P6 (P7), the stages merged one by one with no release between; (b) a release
    after P3 with the process calls, P4-P6 in 2.4. *Recommendation:* (a): until P5 a file call holds the CPU for its
    length and until P6 a long `CON_WRITE` does, and a release in between would show both. P8, redirection, is in
    2.3 (question 19); P9, pipes, as question 22 says.
14. **Break with background jobs:** (a) it ends the foreground only; a second within a second leaves for the ROM's
    monitor as now; (b) it ends every process. *Recommendation:* (a): `KILL` is for the rest.
15. **The asks of the dual-CPU card** (section 13): (a) sent to oo-2 now as a note on "Two CPUs, reserved", for when
    the card is designed; (b) kept here until then. *Recommendation:* (a), as a note only: oo-2 decides.
16. **The shared or private attribute's granularity:** (a) the allocator's 256-byte page; (b) 4 KB; (c) a bank (64 KB).
    In bank 0 every stack, direct page and command line is a run of 256-byte pages, many processes' side by side, so
    at 4 KB or a bank most of bank 0 would be shared, and the bank 0 pool is where a process's hottest data (its stack
    and direct page) lives. *Recommendation:* (a) in OODOS always: it keeps the attribute at its own 256-byte page,
    which is exact and costs almost nothing. The bridge chooses its own size; OODOS gives it a table at that size,
    where a granule is private only if every page in it is private to one process, else shared. Ask the bridge for
    256 bytes in bank 0 at least (32 bytes of table), and accept a coarser size above it; when the bridge's size is
    known, the allocator can round a program's private runs to it, so they don't share a granule with another's.
17. **`MAF_SHARED`** for a block meant for a child that runs beside its parent: (a) at P3, with `PROC_START`, the memory
    group at interface 2, the book saying that a block two running processes use must be allocated with it; (b) later,
    with the SMP stage. *Recommendation:* (a): programs written for 2.3 then already mark what they share, and nothing
    needs changing when a cache comes.
18. **A stack guard** (section 8, item 5): (a) a guard word under each process's stack, written by the loader and
    checked at every switch, a changed word ending the process as a fault; also checked when a process leaves, so a
    single-tasking overrun is reported; (b) none, as today: the books say what a stack must hold, and an overrun
    corrupts its neighbour unseen. *Recommendation:* (a): about 10 cycles a switch, it protects every program, C or
    assembly, from P2, and the smaller stacks decided for GUI programs make an overrun likelier. The kernel stacks
    get the same guard, checked on each call's return. **Decided (the owner, 2026-12-06): (a).** It reports 2.0's
    `PW_FAULT` with `E_FAULT`, so no caller sees a new value.

19. **Redirection in 2.3** (section 7, stage P8): (a) yes, P8 after P4, in 2.3; (b) later, a release of its own.
    *Recommendation:* (a): it's small, needs no preemption, and is what makes `&` usable for a job that prints.
20. **`CON_IN` at a redirected input's end:** (a) `$1A` (^Z) on every call, `CON_STATUS` 1; (b) a new error, which a
    2.0 program wouldn't know. *Recommendation:* (a): DOS's and CP/M's end of file, which GW-BASIC and CP/M programs
    already know; oocc's library turns it into `EOF`.
21. **An error stream:** (a) `CON_EWRITE`, a new call, redirected by `2>`; (b) none, errors to the output stream.
    *Recommendation:* (a): `PROG > OUT.TXT` should still show its errors, and C's `stderr` needs somewhere to go.
22. **Pipes:** (a) P9 in 2.3; (b) P9 in 2.4, so 2.3 isn't held for it. *Recommendation:* (b): P9 waits on P6's waits
    and is the largest of the additions here; redirection alone already gives a background job a file.
23. **A write to a pipe no one reads:** (a) the write fails with a new `E_PIPE`, so the writer stops; (b) the bytes
    are thrown away and the writer runs on. *Recommendation:* (a): a writer that ran on would never end (`TYPE
    HUGE.TXT | MORE`, MORE quit).

## The owner's answers (2026-12-06) ##

**Signed off by the owner, 2026-12-06: every question as recommended,** with the amendments and decisions recorded at
each question:

- 1 (a), 2 (a), 3 (a), 4 (b), 5 (a) as amended (`PROC_ADOPT`), 6 (a), 7 decided (`K_PROCS` 64, the command line out
  of bank 0, small stacks for GUI programs, `PROC_ADOPT` and `PROC_KILLTREE`), 8 (a), 9 (a), 10 (a), 11 (a), 12 (a),
  13 (a) with P8 in 2.3, 14 (a), 15 (a), 16 (a), 17 (a), 18 (a) (decided), 19 (a), 20 (a), 21 (a), 22 (b), 23 (a).
- **Question 15's note** goes to oo-2 as a note on `hw/design.md`'s "Two CPUs, reserved": section 13's asks, for when
  the card is designed; oo-2 decides.
- **Next:** stage P1, on the owner's word.

