; sched.s: (P2) the kernel stacks' switch, the run queue, the idle context and a process's start, wait and end
; (hw/future/sched.md, sections 1, 3 and 8, stage P2); (P3) preemption, the foreground, the sleeps, orphans and
; Break to the foreground (sections 4, 5, 6 and 7, stage P3).
;
; Each process has its own kernel stack (kernel.inc's K_KSTK_PAGES, PR_KSTK: one page from P3). A context not on the
; CPU is a frame on its own stack, in the dispatcher's order (kernel.inc's K_FRAME, K_FRAME_SIZE bytes), its S kept in
; its record's PR_SP; the idle context's in its CPU's PC_IDLE_SP. The switch keeps the outgoing S, takes the run
; queue's head (or the idle context, when the queue is empty), passes the migration hook's test, makes the incoming
; the CPU's running process (PC_CUR, PC_PROG, PR_CPU, PR_AFFIN), gives it its slice and takes up its frame by the
; dispatcher's own pulls and RTI (K_RESUME). A frame is pushed by a wait (k_sleep), a yield (k_yield), the idle context
; (k_idle), a process never run (k_start: on its kernel stack, resuming at k_first), and (P3) an interrupt, already the
; same shape: the dispatcher's exit (k_iexit) switches a process it interrupted where it held no lock.
;
; (P3) The scheduler (sched.md, section 4): one run queue, round robin, no priorities. A slice is a count of ticks,
; K_SLICE_FG (2, 20 ms) for the foreground, K_SLICE_BG (1) for the rest, set at each switch in; the tick (k_tick)
; counts it down and at 0 sets the CPU's switch flag (PC_RESCHED). The dispatcher's exit takes the flag if the
; interrupted context holds no lock (k_lock not held by this CPU, KHELD: the kernel lock is held only by the context on
; the CPU, from its call's entry to its return); else os_ret or the next wait takes it (oscall.s). A process made ready
; goes to the queue's tail; one woken by its event (k_wake: a key, its time, its child's end, a kill) to its head, and
; the foreground woken wants the CPU at once (the flag set). The kernel is never preempted: a call runs to its return or
; its wait.
;
; (P3) The waits (section 5): k_sleep on a tag (kernel.inc's WQ_, or the record's own address for "a child ended"),
; k_sleept with a deadline too (PR_WAKE, SF_TIMED: the tick wakes it, k_twake). Every wait in P3 is cut short by a kill
; (k_mark wakes the sleeper; its caller sees SF_KILL and ends it). A wait on a key checks the queue again under the
; scheduler's lock, so a key that comes between the caller's look and the sleep wakes it.
;
; (P3) The foreground (section 7): k_fg, the record that holds the console (its keys and Break). PROC_RUN and the
; kernel's start of the shell pass it to the child (k_runwait) if the caller had it; it comes back to the parent when
; the child's tree ends (k_ended); PROC_FG gives it (run.s). Break (oscall.s's nmi_k) ends the foreground at once in its
; own code; else it is marked here at the next interrupt's exit (k_brkgo): SF_KILL and SF_BRK, the sleeper woken.
;
; (P3) Orphans (section 6, question 5 as amended): at a process's end (k_ended), its children go to its nearest living
; ancestor that has asked (SF_ADOPT, PROC_ADOPT), else to OODOS's own process, whose thread collects them as they end
; (k_reap) and throws their codes away.
;
; (P6d: hw/future/p6.md, section 6) A hold (PROC_HOLD, run.s: SF_HOLD, PR_HOLD): its process isn't preempted. The tick
; doesn't count its slice, and ends the hold at the first tick at or after its time, as a slice used up; the
; dispatcher's exit and the calls that yield for the switch flag (k_giveup: os_ret, fl_feed) leave the flag set
; meanwhile. Any switch away from the holder (a wait, a yield, its end: k_switch_away) ends the hold, and so does a
; yield with no other ready. Handlers, wakes, kills and Break are as ever. After a hold its process owes the others a
; round before its next (SF_HOLDOFF), unless it has slept since for as long as the hold lasted (the owner, 2026-12-08):
; PR_HOLD the milliseconds still to sleep, the hold's, rounded up (k_unhold), less each sleep's, rounded down (k_wake,
; from when it left the CPU, PR_HOLDT: k_switch_away), so no run of short holds and sleeps gains by the rounding.
;
; The kernel lock is dropped by whoever switches away (k_sleep, k_yield, prog_end, the boot as it becomes idle) and
; taken again by whoever is resumed (ks_back, k_first; a preempted context held none); the idle context holds none. The
; scheduler's own lock (ILOCK sched: interrupts off on one CPU; the dispatcher's exit runs with them off) covers the
; queue and the records' states and scheduler fields from the decision to the incoming frame's RTI, which drops it with
; the P it restores.
;
; The stack guard (sched.md's question 18, decided (a)): K_GUARD in the lowest word of each program's stack and each
; kernel stack, written by the loader (run.s's run_load; proc_init for the kernel's own). k_guard checks a record's two;
; the switch from a wait checks the outgoing's first (k_sleep), a process's end checks its own as it leaves (prog_end),
; and each call's return checks the caller's kernel stack's (oscall.s's os_ret). A changed guard ends a program as a
; fault (PW_FAULT, E_FAULT: no new value); the kernel's own process's is the kernel's bug, said and halted (FK_GUARD).
;
; The trace ring (sched.md, section 11): the last K_TRACE_N switches, each from, to, why, the CPU and the tick, read
; by the tests by label and by a person with the front panel. k_tri is the next entry, k_nsw the switches since boot.
;
; SMP (sched.md, section 13): the context is on the process's own stack, so it resumes on either CPU; PR_CPU says
; which CPU has a record, cleared only after its S is kept; PR_AFFIN is set at each switch in, and a process whose
; PR_AFFIN isn't this CPU passes k_migrate (empty: never called on one CPU) before its frame is read. (oodos issue 260)
; PR_AFFIN is also set by k_place, so a process it moved to another CPU doesn't pass the hook there (k_migrate's
; comment). The switch flag
; and Break's are per CPU (K_RESCHED, K_BRKP); wakes from handlers take the scheduler's lock (k_keywake, k_tick).
; (oodos issue 251, the dual-816 card) A run queue for each CPU (k_rqh's table, a pair a CPU): a process made ready goes
; to the queue of its affinity's CPU (k_rqof), a new or woken one placed first on the less loaded CPU (oodos issue
; 260: smp.s's k_place), and a CPU takes from its own; only when its own is empty and it would
; idle does it take from the other's, at its head, the one that has waited longest (k_rqtake; review RK1-5), so a
; process stays on its CPU while that CPU has time for it. On one CPU the other queue is never used. "The interrupted
; context holds the kernel lock" is this CPU's hold (KHELD), and the scheduler's lock is a word too while a second CPU
; runs (kernel.inc's ILOCK, ITAKE and IFREE): the dispatcher's exit and the tick take it, every frame's resume lets it
; go (K_RESUME), and a context that takes the kernel lock with interrupts off lets it go first (IFREE), so no CPU spins
; on the kernel lock holding the scheduler's. Starting CPU 1, and the IPI that tells an idle CPU of a wake for its
; queue, are K2's (oodos issue 252).

        .include "kernel.inc"
        .macpack longbranch

        .bss
k_rqh:          .res    2              ; the run queue's head record, 0 empty (PR_LINK onward): CPU 0's
k_rqt:          .res    2              ;   and its tail
                .res    RQ_SIZE * (K_CPUS - 1) ; (oodos issue 251) CPU 1's: a pair a CPU, at k_rqh + its PC_RQ
k_rqcur:        .res    RQ_SIZE * K_CPUS ; (oodos issue 260) the record each CPU runs, 0 idle, at its PC_RQ (its first
                                       ;   word; the CPU's PC_CUR, where the other CPU can read it: smp.s's k_place)
ks_rq:          .res    2              ; (oodos issue 251) k_unready: the queue walked (its PC_RQ)
k_why:          .res    2              ; the switch's reason (TR_), set by whoever switches, under the scheduler's lock
k_tri:          .res    2              ; the trace ring's next entry, 0 to K_TRACE_N - 1
k_nsw:          .res    4              ; the switches since the boot
k_trace:        .res    K_TRACE_N * K_TRACE_SIZE
ks_q:           .res    2              ; k_sleep: what it waits on
ks_cond:        .res    2              ;   (P5) k_sleepio's condition: a byte's address (0 none), not 0 when met
ks_unint:       .res    2              ;   (P5) 1: k_sleepu's or k_sleepio's: no kill cuts it short, no guard check
k_up:           .res    2              ; (P5) 1: the scheduler runs (the boot is CPU 0's idle context): a wait may sleep
k_nslp:         .res    2 * WQ_N       ; (P6b) the records asleep on each WQ_ tag (k_wakeq walks the table only then)
ks_t:           .res    2              ; k_unready: the record taken off,
ks_p:           .res    2              ;   and the one before it
k_fg:           .res    2 * K_TERMS    ; (P3) the foreground: the record that has the console (proc_init: OODOS's own);
                                       ;   (2.13, oodos issue 95) one a terminal, terminal 0's first (k_fg itself: the
                                       ;   USB keyboard's and Break's), and PF_FG set in each record that is one
k_fgv:          .res    2              ; (2.13, oodos issue 158) the shown terminal's (vt_show's) foreground: the USB
                                       ;   keyboard's and Break's (k_fgsh keeps it)
ks_old:         .res    2              ; k_setfg's: the foreground before
k_dl:           .res    4              ; (P3) k_sleept's deadline, in the mirror's milliseconds (set by its caller)
kd_timed:       .res    2              ;   k_sleep: 1 for k_sleept's
k_tnext:        .res    4              ; (P3) the soonest deadline of the timed sleepers, while k_tany is 1
k_tany:         .res    2              ;   1: some sleeper may have a deadline (the tick looks at k_tnext)
kt_now:         .res    4              ;   k_twake: the time now
kd_y:           .res    2              ; k_desc: the root
ke_rec:         .res    2              ; k_ended: the record ending,
ke_t:           .res    2              ;   (2.13) its terminal,
ke_new:         .res    2              ;   its orphans' new parent's record,
ke_id:          .res    1              ;   the ending one's ID,
ke_nid:         .res    1              ;   and the new parent's
k_slseq:        .res    4              ; (oodos issue 75) k_slq: the next place in a sleep lock's line
kh_lk:          .res    2              ;   k_sldrop: the lock,
kh_tag:         .res    2              ;   its tag,
kh_rec:         .res    2              ;   and the waiter it goes to, 0 none yet

        .code

; --- a process started, waited for, collected --------------------------------------------------------------------

; k_start: X a record never run (filled by the loader: run.s's run_load; or the kernel's own, proc_init's), made ready:
; its first frame built on its kernel stack's empty top, resuming at k_first, PR_SP its top; its affinity this CPU, the
; one that loaded it (so its first run on another would pass the migration hook: sched.md, section 13); on no CPU yet;
; at the run queue's tail. A16 XY16, the kernel's D and data bank. X kept; A and Y changed.
k_start:
        .a16
        .i16
        tsc
        tay                            ; Y: this S
        lda     a:PR_KSTK,x
        clc
        adc     #K_KSTK_SIZE - 1
        tcs                            ; its kernel stack, for a moment
        K_FRAME k_first                ; (the P here: k_first and prog_start set what they need)
        tsc
        sta     a:PR_SP,x
        tya
        tcs                            ; this stack again
        A8
        lda     K_CPUN
        sta     a:PR_AFFIN,x
        lda     #$FF
        sta     a:PR_CPU,x
        A16
        ILOCK   sched
        jsl     k_place                ; (oodos issue 260) or the other CPU, if it has fewer
        jsr     k_ready
        IUNLOCK sched
        rts

; k_first: a process's first instructions, from the frame k_start built: A, X and Y 16 bits, the kernel's D and data
; bank, the switch having made it the running process. The kernel lock taken; the kernel's own process to its thread
; (boot.s's k_main), a program to its entry (oscall.s's prog_start, which ends it at once if a kill came first).
k_first:
        .a16
        .i16
        KLOCK
        ldx     K_CUR
        lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        beq     :+
        A8
        cli
        jmp     k_main
:       jmp     prog_start

; k_runwait: X a record the loader filled (PS_LOADING), started (k_start) and waited for, the caller asleep on its
; own record ("a child ended") until the child is a zombie; then collected (k_collect). (P3) The child gets the console
; if the caller had it (a Break given to OODOS's own process meanwhile goes with it, so the shell started after a
; Break is ended by it, as a call's return did before P3); OODOS's own thread collects its orphans while it waits
; (k_reap). Carry clear: X the record, free now, its PR_EXIT and PR_WHY as the child ended. Carry set, A 0: the
; caller's guard was found changed at a switch (k_sleep), for the caller to end as a fault (oscall.s's prog_guard): at
; the first wait the child, never run, is taken off the run queue and freed (everything its ID holds, its kernel stack,
; its record) and the console comes back; later it runs on, and is an orphan at the caller's end. Carry set, A 1: (P3)
; the caller is to end (a kill or Break: SF_KILL), its child running on. A16 XY16, the kernel's D and data bank, the
; lock held. A and Y changed.
k_runwait:
        .a16
        .i16
        phx                            ; 3,s: the child
        A8                             ; ((2.17, review R266-1) its runner's alone: no PROC_WAIT of another thread of
        lda     a:PR_TFLAGS,x          ;   the program takes it)
        ora     #TF_RUNW
        sta     a:PR_TFLAGS,x
        A16
        jsr     k_start
        ldx     K_CUR                  ; (P3) the console passed, if the caller had it ((2.13) its terminal's)
        lda     a:PR_FLAGS,x
        and     #PF_FG
        beq     @first
        lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        beq     @pass
        A8
        bit     k_brk                  ; a Break the kernel was given (no program had the console): the child's
        A16
        bpl     @pass
        A8
        stz     k_brk
        A16
        lda     1,s
        tax
        lda     #SF_KILL | SF_BRK
        jsr     k_mark
@pass:  lda     1,s
        tax
        jsr     k_setfg
@first: pea     1                      ; 1,s: 1 at the first wait (the child hasn't run), else 0
@wait:  lda     3,s
        tax
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        jeq     @done
        ldx     K_CUR
        lda     a:PR_SFLAGS,x          ; (P3) to end: the caller's caller acts on it
        and     #SF_KILL
        jne     @killed
        lda     a:PR_FLAGS,x           ; (build 42) a job brought to the foreground while the program it runs parks, or
        and     #PF_FG                 ;   may: that one the foreground
        beq     @mine
        lda     3,s
        tax
        lda     a:PR_SFLAGS,x
        and     #SF_PARK
        beq     :+
        jsr     k_setfg
:       ldx     K_CUR
@mine:  lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        beq     :+
        jsr     k_reap                 ; (P3) OODOS's own thread: its orphans that ended, collected
:       lda     K_CUR                  ; on its own record: woken at a child's end (k_ended), or by a kill
        jsr     k_sleep
        bcs     @guard
        lda     #0
        sta     1,s
        bra     @wait
@guard: pla
        plx
        cmp     #0
        bne     :+
        jsr     kr_free                ; (not the first wait: the child has run, and runs on, anyone's to collect)
        bra     @gret
:
        ILOCK   sched
        jsr     k_unready
        IUNLOCK sched
        lda     a:PR_FLAGS,x           ; (P3) the console back, if it was passed
        and     #PF_FG
        beq     :+
        phx
        ldx     K_CUR
        jsr     k_setfg
        plx
:       phx
        A8
        lda     a:PR_ID,x
        pha
        jsr     ofs_end                ; (P8) the handles of its streams
        pla
        jsr     k_owner_free
        A16
        plx
        jsr     k_collect
@gret:  lda     #0
        sec
        rts
@killed:
        pla
        plx
        jsr     kr_free                ; (the child runs on, anyone's to collect)
        lda     #1
        sec
        rts
@done:  pla
        plx
        jsr     k_collect
        clc
        rts

; kr_free: (2.17, review R266-1) child X's runner no longer waits for it: TF_RUNW cleared, so PROC_WAIT (its
; adopter's, after the runner's end) collects it. A16 XY16. X and Y kept; A changed.
kr_free:
        .a16
        .i16
        A8
        lda     a:PR_TFLAGS,x
        and     #<~TF_RUNW
        sta     a:PR_TFLAGS,x
        A16
        rts

; k_collect: X a zombie's record (or one never run): its kernel stack freed, the record free, its PR_EXIT and PR_WHY
; kept for whoever reads them next. A16 XY16. X kept; A and Y changed.
k_collect:
        .a16
        .i16
        ILOCK   sched                  ; (review R259-3) a zombie's CPU holds this from its end until it has left the
        phx                            ;   zombie's kernel stack (its next context's RTI): the stack and record
        lda     a:PR_KSTK,x            ;   freed only after
        beq     :+
        tax
        A8
        lda     #OWN_KERNEL
        jsr     b0_free
        A16
:       plx
        stz     a:PR_KSTK,x
        A8
        lda     #PS_FREE
        sta     a:PR_STATE,x
        A16
        IUNLOCK sched
        rts

; k_reap: the reaper, the kernel's thread's (k_runwait's wait for the shell, boot.s's console loop): (P3) each zombie
; whose parent is OODOS's own process collected, but the shell, which run.s's sys_start collects itself: an orphan
; that ended (k_ended gave it to the kernel), its code thrown away. Any widths in and out, the kernel's D and data
; bank. A, X and Y changed.
k_reap:
        php
        rep     #$30
        .a16
        .i16
        ldx     #.loword(k_procs) + PR_SIZE
@rec:   lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        bne     @next
        lda     a:PR_PARENT,x
        and     #$00FF
        cmp     #OWN_KERNEL
        bne     @next
        lda     a:PR_FLAGS,x
        and     #PF_SHELL | PF_THREAD  ; ((2.17) a thread is its program's to collect)
        bne     @next
        jsr     k_outsay               ; (its redirected output's bytes lost: no program is left to be told)
        jsr     k_collect
@next:  txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @rec
        plp
        rts

; k_rec: A's low byte a process ID (1 to K_PROCS): X its record (the ID is its place in k_procs). Any widths, X and Y
; 16 bits. A and Y kept.
k_rec:
        php
        rep     #$30
        .a16
        .i16
        phy
        pha
        and     #$00FF
        tay
        ldx     #.loword(k_procs)
@n:     dey
        beq     @got
        txa
        clc
        adc     #PR_SIZE
        tax
        bra     @n
@got:   pla
        ply
        plp
        rts

; k_live: (P3) carry set if record X is a living process: running, ready or asleep (not free, loading or ended). A16
; XY16. X and Y kept; A changed.
k_live:
        .a16
        .i16
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_RUNNING
        beq     @yes
        cmp     #PS_READY
        bcc     @no                    ; (free, loading)
        cmp     #PS_ZOMBIE
        bcs     @no
@yes:   sec
        rts
@no:    clc
        rts

; k_desc: (P3) carry set if record X is record Y or one of its descendants (X's parents walked up to OODOS's own).
; A16 XY16. X and Y kept; A changed.
k_desc:
        .a16
        .i16
        phx
        sty     kd_y
@up:    cpx     kd_y
        beq     @yes
        lda     a:PR_PARENT,x
        and     #$00FF
        beq     @no                    ; (OODOS's own: no parent)
        jsr     k_rec
        bra     @up
@yes:   plx
        sec
        rts
@no:    plx
        clc
        rts

; k_guard: carry set if either guard of record X is changed: the lowest word of its stack (PR_STACK) or of its kernel
; stack (PR_KSTK). Any widths, X and Y 16 bits. X and Y kept; A changed.
k_guard:
        php
        rep     #$20
        .a16
        phx
        lda     a:PR_STACK,x
        tax
        lda     f:$000000,x
        plx
        cmp     #K_GUARD
        bne     @bad
        phx
        lda     a:PR_KSTK,x
        tax
        lda     f:$000000,x
        plx
        cmp     #K_GUARD
        bne     @bad
        plp
        clc
        rts
@bad:   plp
        sec
        rts

; --- the run queue (the scheduler's lock held) --------------------------------------------------------------------

; k_ready: record X ready, at the tail of its CPU's run queue (k_rqof); (oodos issue 252) the other CPU, if it idles,
; told by the IPI (k_kick), so it takes it. A16 XY16. X kept; A and Y changed.
k_ready:
        .a16
        .i16
        stz     a:PR_LINK,x
        jsr     k_rqof                 ; Y: its queue
        lda     k_rqt,y
        beq     @empty
        phy
        tay
        txa
        sta     a:PR_LINK,y
        ply
        bra     @tail
@empty: txa
        sta     k_rqh,y
@tail:  txa
        sta     k_rqt,y
        A8
        lda     #PS_READY
        sta     a:PR_STATE,x
        A16
        jmp     k_kick                 ; (oodos issue 252) the other CPU told, if it idles

; k_wake: record X, if it sleeps, woken: ready at the head of its CPU's run queue (sched.md, section 4: one woken by
; its event goes first; (oodos issue 251) section 13: its CPU's, k_rqof), its wait's tag and deadline gone. (P3) The
; foreground woken wants the CPU at once (the switch flag), and so does any woken while the CPU idles; (oodos issue
; 251) this CPU's flag, for one on its own queue or while it idles (an idle CPU takes from the other's: k_switch_away).
; (oodos issue 252) The other CPU told by the IPI while it idles (k_kick), and, for the foreground on its queue, while
; it is busy too (k_ipicpu): its flag, set by the IPI's handler. A16 XY16. X and Y kept; A changed.
k_wake:
        .a16
        .i16
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        jne     @ret
        lda     a:PR_WAITQ,x           ; (P6b) its tag's sleepers counted down (a child's wait, its own record, isn't
        cmp     #WQ_N                  ;   counted)
        bcs     :+
        phx
        asl     a
        tax
        dec     k_nslp,x
        plx
:       stz     a:PR_WAITQ,x
        lda     a:PR_SFLAGS,x          ; (P6d) owing a round after a hold: the time it slept, a millisecond cut, off what
        and     #SF_HOLDOFF            ;   it has to sleep; all of it slept, nothing owed
        beq     @slept
        jsr     k_mslow
        sec
        sbc     a:PR_HOLDT,x
        beq     @slept
        dec     a
        eor     #$FFFF
        sec
        adc     a:PR_HOLD,x            ; PR_HOLD less it
        bcc     @even
        sta     a:PR_HOLD,x
        bne     @slept
@even:  lda     a:PR_SFLAGS,x          ; (and PR_SLICE above it, as it was)
        and     #.loword(~SF_HOLDOFF)
        sta     a:PR_SFLAGS,x
@slept: A8
        lda     a:PR_SFLAGS,x
        and     #<~SF_TIMED
        sta     a:PR_SFLAGS,x
        A16
        phy
        jsl     k_place                ; (oodos issue 260) its CPU's, or the other if it has fewer
        jsr     k_rqof                 ; (oodos issue 251) Y: its CPU's queue
        lda     k_rqh,y
        sta     a:PR_LINK,x
        bne     :+
        txa
        sta     k_rqt,y
:       txa
        sta     k_rqh,y
        A8
        lda     #PS_READY
        sta     a:PR_STATE,x
        A16
        jsr     k_kick                 ; (oodos issue 252) the other CPU, if it idles
        lda     K_CUR
        beq     @want8                 ; this CPU idles: it wants it, whichever queue
        A8
        lda     a:PR_FLAGS,x           ; ((2.13) a terminal's foreground)
        and     #PF_FG
        beq     @ply8
        cpy     K_RQ
        beq     @want8
        tya                            ; (oodos issue 252) the other CPU's queue: it wants it, by the IPI
        lsr     a
        lsr     a                      ; (RQ_SIZE 4: its number)
        jsr     k_ipicpu
        bra     @ply8
@want8: A8
        lda     #1
        sta     K_RESCHED
@ply8:  A16
@ply:   ply
@ret:   rts

; k_rqof: (oodos issue 251) Y the run queue of record X's CPU, its offset in k_rqh's table: its affinity's
; (PR_AFFIN: the CPU it last ran on, or the one k_place gave it), or this CPU's if it has none. A16
; XY16. X kept; A changed.
k_rqof:
        .a16
        .i16
        lda     a:PR_AFFIN,x
        and     #$00FF
        cmp     #K_CPUS
        bcc     :+
        lda     K_CPUN                 ; ($FF: none)
:       asl     a
        asl     a
        tay
        rts
        .assert RQ_SIZE = 4, error, "k_rqof: a run queue 4 bytes"

; k_unready: record X taken off its CPU's run queue (k_rqof), if it is on it. A16 XY16. X kept; A and Y changed.
k_unready:
        .a16
        .i16
        stx     ks_t
        stz     ks_p
        jsr     k_rqof
        sty     ks_rq
        lda     k_rqh,y
        tay
@walk:  cpy     #0
        beq     @ret
        cpy     ks_t
        beq     @found
        sty     ks_p
        lda     a:PR_LINK,y
        tay
        bra     @walk
@found: lda     a:PR_LINK,y            ; the one after it
        ldx     ks_rq
        pha
        lda     ks_p
        bne     @mid
        pla
        sta     k_rqh,x
        bra     @tail
@mid:   txy                            ; Y: the queue (ks_t is the one taken off)
        tax
        pla
        sta     a:PR_LINK,x
        tyx
@tail:  lda     ks_t
        cmp     k_rqt,x
        bne     @ret
        lda     ks_p
        sta     k_rqt,x                ; (the one before it, 0 if none)
@ret:   ldx     ks_t
        rts

; --- (P3) the foreground, kills, the keys' wake and a process's end ------------------------------------------------

; k_setfg: record X made the foreground (it gets the keys and Break), and woken if it waits for that (WQ_FG: CON_IN
; from the background). (Build 42) It parks no more (SF_PARK); if it did, and waits for a child, it is woken too, for
; PROC_RUN's wait to pass the console on (k_runwait). Any widths, X and Y 16 bits. A, X and Y kept.
; (2.13, oodos issue 95) The foreground of its terminal (PR_TERM); k_setft: of terminal A (16 bits) instead (OODOS's
; own, for a terminal whose shell has ended). PF_FG kept (k_fgbit): set in the new, cleared in the old unless it is
; another terminal's still. (2.17, oodos issue 264, review RT-4) X's leader is what is made the foreground, never a
; thread record (VID_OPEN and k_runwait pass K_CUR, a worker's among them): k_fg and k_fgv hold only main records, so
; a worker collected later leaves neither naming a free record; X is given back as it came.
k_setfg:
        php
        rep     #$30
        .a16
        .i16
        pha
        lda     a:PR_TERM,x
        and     #$00FF
        bra     ksf_go
k_setft:
        php
        rep     #$30
        .a16
        .i16
        pha
ksf_go: phy
        phx
        tay
        lda     a:PR_LEAD,x            ; ((2.17, review R266-14) the program's: its leader)
        tax
        tya
        asl     a
        tay
        ILOCK   sched
        lda     k_fg,y
        sta     ks_old
        txa
        sta     k_fg,y
        jsr     k_fgsh                 ; ((2.13, oodos issue 158) k_fgv)
        jsr     k_fgbit
        phx
        ldx     ks_old
        beq     :+
        jsr     k_fgbit
:       plx
        lda     a:PR_SFLAGS,x          ; (and PR_SLICE above it, as it was)
        bit     #SF_PARK
        beq     :+
        and     #.loword(~SF_PARK)
        sta     a:PR_SFLAGS,x
        jsr     k_wchild               ; (woken for nothing, it looks and sleeps again)
:       lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        bne     :+
        lda     a:PR_WAITQ,x
        cmp     #WQ_FG
        bne     :+
        jsr     k_wake
:       phx                            ; ((2.17, review R266-3) its program's threads too: a worker's CON_IN or CON_FG
@thr:   lda     a:PR_TNEXT,x           ;   from the background, or its call that parks (k_park reads the leader's
        beq     @thd                   ;   SF_PARK), asleep on WQ_FG)
        tax
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        bne     @thr
        lda     a:PR_WAITQ,x
        cmp     #WQ_FG
        bne     @thr
        jsr     k_wake
        bra     @thr
@thd:   plx
        IUNLOCK sched
        plx
        ply
        pla
        plp
        rts

; k_fgsh: (2.13, oodos issue 158) k_fgv the shown terminal's foreground (k_fg's entry vt_show): after a change of
; either. A16 XY16; A changed, X and Y kept.
k_fgsh:
        .a16
        .i16
        phy
        lda     vt_show
        and     #$00FF
        asl     a
        tay
        lda     k_fg,y
        sta     k_fgv
        ply
        rts

; k_fgbit: (2.13, oodos issue 95) record X's PF_FG set if it is a terminal's foreground, else cleared; (2.13, oodos
; issue 158) a closed terminal's (run.s's tr_cl: OODOS's own, kept there) not counted. A16 XY16. X and Y kept; A
; changed. (2.17, oodos issue 264) X a main record: the same bit then set or cleared in every thread record of its
; program (PR_TNEXT's list, the scheduler's lock held), so a thread's PF_FG is never a stale copy, and the sites that
; test the running record's (k_switch_away's slice, k_park, PROC_FG, PROC_HOLD, k_runwait) need no leader read.
k_fgbit:
        .a16
        .i16
        phy
        ldy     #0
:       txa
        cmp     k_fg,y
        bne     @nx
        phy
        tya
        lsr     a
        tay
        A8
        lda     tr_cl,y
        asl     a                      ; (carry: closed)
        A16
        ply
        bcc     @set
@nx:    iny
        iny
        cpy     #2 * K_TERMS
        bcc     :-
        A8
        lda     a:PR_FLAGS,x
        and     #<~PF_FG
        bra     @put
@set:   A8
        lda     a:PR_FLAGS,x
        ora     #PF_FG
@put:   sta     a:PR_FLAGS,x
        A16
        and     #PF_FG
        tay                            ; (Y: the bit, 0 or PF_FG)
        phx
@thr:   lda     a:PR_TNEXT,x
        beq     @thd
        tax
        A8
        lda     a:PR_FLAGS,x
        and     #<~PF_FG
        sta     a:PR_FLAGS,x
        tya
        ora     a:PR_FLAGS,x
        sta     a:PR_FLAGS,x
        A16
        bra     @thr
@thd:   plx
        ply
        rts

; k_mark: record X to end (sched.md, section 6): A's SF_ bits (SF_KILL, and SF_BRK for Break's) set, and woken if it
; sleeps, so its wait sees them (every wait in P3 is cut short so). It ends at its next safe point: a call's return
; or wait (oscall.s), its first instruction (prog_start), or its switch in from a preemption (k_switch_away). A16 XY16.
; X and Y kept; A changed.
k_mark:
        .a16
        .i16
        ILOCK   sched
        A8
        ora     a:PR_SFLAGS,x
        sta     a:PR_SFLAGS,x
        A16
        jsr     k_wake
        A8                             ; (oodos issue 252) running on the other CPU: told by the IPI, so its
        lda     a:PR_STATE,x           ;   dispatcher's exit ends it if it is in its own code (k_iexit)
        cmp     #PS_RUNNING
        bne     :+
        lda     a:PR_CPU,x
        cmp     K_CPUN
        beq     :+
        cmp     #K_CPUS
        bcs     :+
        cmp     #1                     ; (review R259-1) to CPU 1: watched on CPU 0's tick until it takes the IPI
        bne     @ipi                   ;   (smp.s's c1_watch)
        lda     #1                     ; ((2.17) c1_watch watches whatever CPU 1 runs that is marked)
        sta     k_c1ipi
        lda     #K_C1WAIT
        sta     k_c1kw
        lda     #1
@ipi:   jsr     k_ipicpu
:       A16
        IUNLOCK sched
        rts

; k_kick: (oodos issue 252) the other CPU, if it idles (k_idlemask), told by the IPI that a process is ready: it
; looks again, and takes it from either queue. Nothing on one CPU (only this CPU's bit is ever set). The scheduler's
; lock held. A16 XY16. A changed.
k_kick:
        .a16
        .i16
        A8
        lda     K_LOCKB
        eor     #$FF
        and     k_idlemask
        beq     :+
        sta     f:NB_IPI
:       A16
        rts

; k_ipicpu: (oodos issue 252) CPU A (8 bits, 0 or 1; another than this one) interrupted by the IPI: its handler
; (smp.s's ipi_h) sets its switch flag. A8 at the call; A changed, the widths kept.
k_ipicpu:
        .a8
        cmp     #0
        beq     :+
        lda     #NB_IPI_CPU1
        bra     :++
:       lda     #NB_IPI_CPU0
:       sta     f:NB_IPI
        rts

; k_keywake: (P3) kbd.s's kq_put, a key put: every record asleep on WQ_KEY woken (the foreground's CON_IN, the kernel's
; console). From an interrupt handler or a section with interrupts off. Any widths. A, X and Y kept. (2.13, oodos
; issue 95) Terminal 0's; k_keywakt: terminal Y's (16 bits), WQ_KEY or WQ_KEYT + Y - 1.
k_keywake:
        php
        rep     #$30
        .a16
        .i16
        pha
        lda     vt_show                ; ((2.13, oodos issue 158) the shown terminal's)
        and     #$00FF
        bne     :+
        lda     #WQ_KEY
        bra     kw_tag
:       clc
        adc     #WQ_KEYT - 1
        bra     kw_tag
k_keywakt:
        php
        rep     #$30
        .a16
        .i16
        pha
        tya
        beq     :+
        clc
        adc     #WQ_KEYT - 1
        bra     kw_tag
:       lda     #WQ_KEY
        bra     kw_tag
; k_wakeq: (P5; P6b, any tag) every record asleep on the WQ_ tag in A's low byte woken, if any is (k_nslp, counted
; as they sleep): a sleep lock's drop (k_sldrop), a handler's event (the input queue, COM2's rings, COM1's room). From
; the main line or a handler. Any widths, X and Y 16 bits; A, X and Y kept.
k_wakeq:
        php
        rep     #$30
        .a16
        .i16
        pha
        and     #$00FF
kw_tag: phx
        asl     a
        tax
        lda     k_nslp,x
        beq     kw_none                ; no one asleep on it: nothing walked
        txa
        lsr     a
        pha                            ; the tag
        ILOCK   sched
        ldx     #.loword(k_procs)
@rec:   lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        bne     @next
        lda     a:PR_WAITQ,x
        cmp     2,s                    ; (the tag, under ILOCK's P)
        bne     @next
        jsr     k_wake
@next:  txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @rec
        IUNLOCK sched
        pla
kw_none:
        plx
        pla
        plp
        rts

; k_ended: (P3) record X, a program whose end prog_end has made (PS_ZOMBIE): the console, if it or a descendant had it,
; back to its parent (to the shell, if the parent is OODOS's own and the shell runs: the kernel's thread reads no
; keys while it waits for the shell); its children, ended or not, given to its nearest living ancestor that takes
; orphans (SF_ADOPT), else to OODOS's own process, which is woken if one has ended already and it waits for a child;
; then its parent woken if it waits for a child. The scheduler's lock and the kernel lock held. A16 XY16. X kept;
; A and Y changed.
k_ended:
        .a16
        .i16
        stx     ke_rec
        ;  The console: (2.13, oodos issue 95) its terminal's.
        lda     a:PR_TERM,x
        and     #$00FF
        sta     ke_t
        asl     a
        tay
        lda     k_fg,y
        tay
        txa
        tyx
        tay                            ; Y the ending one, X its terminal's foreground
        jsr     k_desc
        bcc     @orph
        ldx     ke_rec
        lda     a:PR_PARENT,x
        jsr     k_rec                  ; X: its parent
        lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        beq     @give
        ldy     #.loword(k_procs) + PR_SIZE
@sh:    lda     a:PR_FLAGS,y           ; OODOS's own: the terminal's shell instead, if it runs (and isn't the one ending)
        and     #PF_SHELL
        beq     @shn
        cpy     ke_rec
        beq     @shn
        lda     a:PR_TERM,y
        and     #$00FF
        cmp     ke_t
        bne     @shn
        phx
        tyx
        jsr     k_live
        plx
        bcc     @shn
        tyx
        bra     @give
@shn:   tya
        clc
        adc     #PR_SIZE
        tay
        cpy     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @sh
        lda     ke_t                   ; (OODOS's own, of this terminal)
        jsr     k_setft
        bra     @rst
@give:  jsr     k_setfg
@rst:   lda     ke_t                   ; ((2.13) a terminal on the main screen)
        cmp     #K_VTS
        bcs     @orph
        bit     term_up                ; (2.11, oodos issue 91) the screen's colours and an unfinished escape code
        bpl     @orph                  ;   reset (TERM.BIN's)
        A8
        sta     vt_at                  ; ((2.13, oodos issue 158) that terminal's)
        A16
        jsl     TERM_BASE + OFH_ENTRY + TE_RESET
@orph:  ;  The orphans' new parent: the nearest living ancestor that takes them, else OODOS's own.
        ldx     ke_rec
@anc:   lda     a:PR_PARENT,x
        jsr     k_rec
        lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        bne     @got
        lda     a:PR_SFLAGS,x
        and     #SF_ADOPT
        beq     @anc
@got:   stx     ke_new
        A8
        lda     a:PR_ID,x
        sta     ke_nid
        ldx     ke_rec
        lda     a:PR_ID,x
        sta     ke_id
        A16
        ldy     #.loword(k_procs) + PR_SIZE
@each:  lda     a:PR_STATE,y
        and     #$00FF
        beq     @nx                    ; (free)
        lda     a:PR_FLAGS,y           ; ((2.17) a thread is no one's child)
        and     #PF_THREAD
        bne     @nx
        A8
        lda     a:PR_PARENT,y
        cmp     ke_id
        bne     @nx8
        lda     ke_nid
        sta     a:PR_PARENT,y
        lda     a:PR_STATE,y
        cmp     #PS_ZOMBIE
        bne     @nx8
        A16
        ldx     ke_new
        jsr     k_wchild
@nx8:   A16
@nx:    tya
        clc
        adc     #PR_SIZE
        tay
        cpy     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @each
        ;  Its parent, to collect it: (2.17, review RT-2) every record of the parent program asleep on its own record,
        ;  so a thread's PROC_RUN or PROC_WAIT sees the end too (its list from the leader, the thread records).
        ldx     ke_rec
        lda     a:PR_PARENT,x
        jsr     k_rec
:       jsr     k_wchild
        lda     a:PR_TNEXT,x
        tax
        bne     :-
        ldx     ke_rec
        rts

; k_wchild: record X woken if it waits for a child (asleep on its own record). A16 XY16. X and Y kept; A changed.
k_wchild:
        .a16
        .i16
        txa
        cmp     a:PR_WAITQ,x
        bne     :+
        jsr     k_wake
:       rts

; --- the wait, the yield and the switch ---------------------------------------------------------------------------

; k_sleep: the running process waits on A (PR_WAITQ: a WQ_ tag, or its own record for a child) until k_wake makes it
; ready and the switch comes back to it: its guards checked first (the switch's check, before anything is
; committed), its frame pushed (the scheduler's lock taken with it), its state PS_SLEEP, the kernel lock dropped, the
; switch. (P3) Not slept, but back at once, if a kill is pending (SF_KILL) or, for WQ_KEY, a key has come. k_sleept:
; the same with a deadline, k_dl (PR_WAKE, SF_TIMED): the tick wakes it then if nothing has before. Back with the
; kernel lock taken again and carry clear; the caller looks again at what it waited for (and at SF_KILL). Carry set:
; not slept, a guard changed, for the caller to end the program as a fault; the kernel's own process's is said and
; halted (k_guardhalt). A16 XY16, the kernel's D and data bank, the kernel lock held. A, X and Y changed.
k_sleep:
        .a16
        .i16
        ldx     #0
k_sleepc:                              ; (P6b) interruptible, with a condition: X a byte's address (0 none), as k_sleepio's
        ldy     #0
        sty     kd_timed
        bra     ks_go
k_sleept:
        .a16
        .i16
        ldx     #0
k_sleepct:                             ; (P6b) the same with a deadline
        ldy     #1
        sty     kd_timed
ks_go:  sta     ks_q
        stx     ks_cond
        stz     ks_unint
        ldx     K_CUR
        jsr     k_guard
        bcc     :+
        lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        beq     @prog
        jsl     k_guardhalt            ; (never back)
@prog:  sec
        rts
:       K_FRAME ks_back, sched
ks_body:
        ldx     K_CUR
        lda     ks_unint               ; (P5) an I/O wait: no kill cuts it short (its caller's call ends first)
        bne     @cond
        lda     a:PR_SFLAGS,x          ; (P3) an end pending: no sleep
        and     #SF_KILL
        bne     @met0
@cond:  ldy     ks_cond                ; (P5) k_sleepio's condition met already (its interrupt came): no sleep
        beq     :+
        lda     a:0,y
        and     #$00FF
        beq     :+
@met0:  jmp     @met
:       lda     ks_q
        cmp     #WQ_ADDR               ; ((2.17, oodos issue 264, step T3) TH_WAIT's: the value at its address looked at
        bne     @key                   ;   again under this lock, so a TH_WAKE after the caller's own look is never lost)
        ldy     a:PR_WADDR,x
        A8
        lda     a:PR_WFL,x             ; its width, read while the data bank is the kernel's
        and     #TWL_BYTE
        pha
        phb
        lda     a:PR_WADDR + 2,x       ; (the program's bank, or bank 0)
        pha
        plb
        lda     2,s                    ; (1,s the kernel's bank, 2,s the width)
        beq     @word
        lda     a:0,y                  ; (review R274-5) a byte's wait reads the byte alone, as TH_WAIT's check allowed
        A16
        and     #$00FF
        bra     @val
@word:  A16
        lda     a:0,y
@val:   tay
        plb
        A8
        pla                            ; (the width)
        A16
        tya
        cmp     a:PR_WVAL,x
        beq     @sleep
        A8                             ; changed: no sleep
        lda     a:PR_WFL,x
        ora     #TWL_CHG
        sta     a:PR_WFL,x
        A16
        jmp     @met
@key:   cmp     #WQ_KEY
        beq     :+
        cmp     #WQ_KEYT               ; ((2.13) or another terminal's key queue)
        bcc     @sleep
        cmp     #WQ_KEYT + K_TERMS - 1
        bcs     @sleep
:       lda     a:PR_TERM,x            ; ((2.13, oodos issue 95) its terminal's queue)
        and     #$00FF
        tay
        A8
        lda     kq_tail,y              ; a key came since the caller looked: no sleep
        cmp     kq_head,y
        bne     @sbq
        lda     sb_req                 ; (2.10) nor if the scrollback was asked for something (kbd.s's sb_key)
        ora     sb_req + 1
        ora     sb_end
@sbq:   A16
        bne     @met
@sleep: lda     ks_q
        cmp     #WQ_N                  ; (P6b) its tag's sleepers counted, for k_wakeq
        bcs     :+
        phx
        asl     a
        tax
        inc     k_nslp,x
        plx
:       lda     ks_q
        sta     a:PR_WAITQ,x
        A8
        lda     #PS_SLEEP
        sta     a:PR_STATE,x
        A16
        lda     kd_timed
        beq     @go
        lda     k_dl                   ; (P3) the deadline
        sta     a:PR_WAKE,x
        lda     k_dl + 2
        sta     a:PR_WAKE + 2,x
        A8
        lda     a:PR_SFLAGS,x
        ora     #SF_TIMED
        sta     a:PR_SFLAGS,x
        A16
        lda     k_tany                 ;   the tick's next look: the soonest
        beq     @soon
        lda     k_dl
        sec
        sbc     k_tnext
        lda     k_dl + 2
        sbc     k_tnext + 2
        bpl     @go
@soon:  lda     k_dl
        sta     k_tnext
        lda     k_dl + 2
        sta     k_tnext + 2
        lda     #1
        sta     k_tany
@go:    lda     #TR_WAIT
        sta     k_why
        KUNLOCK
        jmp     k_switch
@met:   KUNLOCK                        ; the frame taken up at once, as a switch back would (the lock taken again)
        K_RESUME
ks_back:                               ; resumed (K_RESUME): A16 XY16, as the frame's P was pushed
        .a16
        .i16
        KLOCK
        clc
        rts

; k_sleepu: (P5: hw/future/sched.md, sections 2 and 5) the running process waits on A (WQ_FILE: the file lock) until
; woken, as k_sleep does, but uninterruptibly: a kill or Break pending neither stops the sleep nor cuts it short (the
; caller is inside a call that ends first, where the end is acted on), and no guard is checked (the caller may be the
; ending program's own prog_end; os_ret and prog_end check them). k_sleepio: the same with a deadline (k_dl, as
; k_sleept's) and a condition, X a byte's address in this bank (0 none): if it isn't 0 when the scheduler's lock is
; taken, it isn't slept, so a handler that sets it and then wakes the sleeper (sd.s's, at a transfer's interrupt)
; can't fall between the caller's look and the sleep. Woken early by anything (a kill's k_mark among them), the
; caller looks again. Back with the kernel lock taken again and carry clear. A16 XY16, the kernel's D and data bank,
; the kernel lock held. A, X and Y changed.
k_sleepu:
        .a16
        .i16
        ldx     #0
        stx     kd_timed
        bra     ks_io
k_sleepio:
        .a16
        .i16
        ldy     #1
        sty     kd_timed
ks_io:  sta     ks_q
        stx     ks_cond
        ldx     #1
        stx     ks_unint
        php                            ; the caller's P, and the frame's with interrupts off: resumed, nothing comes
        sei                            ;   before the kernel lock is ours again, so k_iexit can't end it (SF_KILL) or
        K_FRAME ksi_back, sched        ;   switch away while it holds the file lock and none other
        jmp     ks_body
ksi_back:                              ; resumed: interrupts off, A16 XY16
        .a16
        .i16
        KLOCK
        plp                            ; the caller's P: its interrupts as they were
        clc
        rts

; --- (P6b: hw/future/p6.md, sections 3 and 4) the sleep locks, and a deadline ---------------------------------------

; k_sltake: a sleep lock (X its address in this bank: SL_OWN, SL_N), its WQ_ tag in A, taken for the running process,
; nested if it holds it already; held by another, the process takes its place in the lock's line (k_slq) and sleeps
; on the tag uninterruptibly (k_sleepu) until the lock is handed to it, then looks again. The file lock (fs.s's
; fk_take) is one. k_sltakei: the same, interruptibly (k_sleep): carry clear, taken; carry set, not taken, A 0 for an
; end pending (SF_KILL: the caller returns what it has done, for os_ret to end it) or 1 for its guard found changed
; (the caller ends it as a fault: oscall.s's prog_guard). Taken and dropped only with the kernel lock held, never by
; a handler. A16 XY16, the kernel's D and data bank. k_sltake keeps A, X and Y; k_sltakei keeps X, and changes A and
; Y.
;   (oodos issue 75) A lock dropped while others wait for it is handed to the first of them (k_sldrop), so it is
; theirs before its holder can take it again: a waiter woken finds it its own (SL_OWN its record, SL_N 0) and takes
; it by the nested path. A waiter's place is taken once a take, and kept if it is woken for anything else.
k_sltake:
        .a16
        .i16
        pha
        phx
        phy
        lda     a:SL_OWN,x
        beq     @take
        cmp     K_CUR
        beq     @nest
        jsr     k_slq
@wait:  lda     5,s                    ; the tag
        jsr     k_sleepu
        lda     3,s
        tax
        lda     a:SL_OWN,x
        beq     @take                  ; (free: no one was asleep on it when it was dropped)
        cmp     K_CUR
        bne     @wait
        bra     @nest                  ; (handed to it)
@take:  lda     K_CUR
        sta     a:SL_OWN,x
@nest:  inc     a:SL_N,x
        ply
        plx
        pla
        rts
k_sltakei:
        .a16
        .i16
        phx
        pha                            ; 1,s: the tag; 3,s: the lock
        lda     a:SL_OWN,x
        beq     @take
        cmp     K_CUR
        beq     @nest
        jsr     k_slq
@try:   ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        bne     @kill
        lda     1,s
        jsr     k_sleep
        bcs     @guard
        lda     3,s
        tax
        lda     a:SL_OWN,x
        beq     @take                  ; (free: no one was asleep on it when it was dropped)
        cmp     K_CUR
        bne     @try
        bra     @nest                  ; (handed to it: taken, even with an end pending, which os_ret acts on)
@take:  lda     K_CUR
        sta     a:SL_OWN,x
@nest:  inc     a:SL_N,x
        pla
        plx
        clc
        rts
@kill:  lda     #0
        bra     :+
@guard: lda     #1
:       ply
        plx
        sec
        rts

; k_slq: (oodos issue 75) the running process's place in a sleep lock's line: the next number (k_slseq), in its
; PR_WAKE, which only a timed wait uses (SF_TIMED), and a lock's waiters never have one. A16 XY16. X kept; A and Y
; changed.
k_slq:
        .a16
        .i16
        ldy     K_CUR
        lda     k_slseq
        sta     a:PR_WAKE,y
        lda     k_slseq + 2
        sta     a:PR_WAKE + 2,y
        inc     k_slseq
        bne     :+
        inc     k_slseq + 2
:       rts

; k_sldrop: the sleep lock at X, its tag in A, dropped once (a take undone). At the last, (oodos issue 75) handed to
; the process that has waited for it longest (asleep on its tag: the least PR_WAKE, k_slq's), which alone is woken,
; or else free. A16 XY16, the kernel lock held. A, X and Y kept.
k_sldrop:
        .a16
        .i16
        dec     a:SL_N,x
        beq     :+
        rts
:       pha
        phx
        phy
        ILOCK   sched
        stx     kh_lk
        and     #$00FF
        sta     kh_tag
        stz     kh_rec
        asl     a
        tax
        lda     k_nslp,x
        beq     @give                  ; no one asleep on it: nothing walked
        ldy     #.loword(k_procs)
@rec:   lda     a:PR_STATE,y
        and     #$00FF
        cmp     #PS_SLEEP
        bne     @next
        lda     a:PR_WAITQ,y
        cmp     kh_tag
        bne     @next
        ldx     kh_rec
        beq     @pick
        lda     a:PR_WAKE,y            ; waited longer than kh_rec's: its number less (by the difference's sign, so
        sec                            ;   the count may wrap)
        sbc     a:PR_WAKE,x
        lda     a:PR_WAKE + 2,y
        sbc     a:PR_WAKE + 2,x
        bpl     @next
@pick:  sty     kh_rec
@next:  tya
        clc
        adc     #PR_SIZE
        tay
        cpy     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @rec
@give:  ldx     kh_lk
        lda     kh_rec
        sta     a:SL_OWN,x             ; (0: free)
        beq     :+
        tax
        jsr     k_wake
:       IUNLOCK sched
        ply
        plx
        pla
        rts

; k_dlin: k_dl (k_sleept's, k_sleepct's and k_sleepio's deadline) A milliseconds from now. A16 XY16. A, X and Y
; changed.
k_dlin:
        .a16
        .i16
        pha
        A8
        jsr     k_ms_read              ; X, Y: now
        A16
        txa
        clc
        adc     1,s
        sta     k_dl
        tya
        adc     #0
        sta     k_dl + 2
        pla
        rts

; k_unhold: (P6d) record Y's hold, if it is in one, ended: SF_HOLD clear, SF_HOLDOFF set (a hold's grant clears that,
; or enough sleep), PR_HOLD the milliseconds it lasted, rounded up.
; Interrupts off (the scheduler's lock). A16 XY16, the kernel's data bank. X and Y kept; A changed.
k_unhold:
        .a16
        .i16
        lda     a:PR_SFLAGS,y          ; (and PR_SLICE above it, written back as it was: interrupts are off)
        bit     #SF_HOLD
        beq     :+
        eor     #SF_HOLD | SF_HOLDOFF
        sta     a:PR_SFLAGS,y
        jsr     k_mslow
        sec
        sbc     a:PR_HOLDT,y
        inc     a                      ; (the mirror's count, and the part of one each end may have cut)
        sta     a:PR_HOLD,y
:       rts

; k_mslow: (P6d) A the mirror's low word. A16 XY16, the kernel's data bank, any D. X and Y kept.
k_mslow:
        .a16
        .i16
        phx
        phy
        A8
        jsr     k_ms_read
        A16
        txa
        ply
        plx
        rts

; k_giveup: (P6d) the switch flag found set inside a call (os_ret, fload.s's fl_feed): k_yield, unless the running
; process is in a hold, when the flag is left set for the hold's end. As k_yield.
k_giveup:
        .a16
        .i16
        ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_HOLD
        beq     k_yield
        rts

; k_yield: (P3) the running process gives up the CPU inside a call (os_ret's switch flag, PROC_YIELD, a polled wait):
; at the run queue's tail, its frame pushed, the kernel lock dropped, the switch; back when its turn comes, the lock
; taken again. With no other process ready, back at once (the switch flag cleared, and (P6d) a hold ended). A16 XY16, the kernel's D and data
; bank, the kernel lock held. A, X and Y changed.
k_yield:
        .a16
        .i16
        ldy     K_RQ                   ; (oodos issue 251) another on this CPU's queue
        lda     k_rqh,y
        bne     :+
        ILOCK   sched
        ldy     K_CUR
        jsr     k_unhold               ; (P6d)
        IUNLOCK sched
        A8
        stz     K_RESCHED
        A16
        rts
:       K_FRAME ks_back, sched
        ldx     K_CUR
        jsr     k_ready
        lda     #TR_YIELD
        sta     k_why
        KUNLOCK
        jmp     k_switch

; k_switch: the outgoing context's frame at S (K_FRAME's), the scheduler's lock held, k_why set: its S kept (the
; idle context's in PC_IDLE_SP), then on into k_switch_away. A16 XY16, the kernel's data bank.
k_switch:
        .a16
        .i16
        tsc
        ldy     K_CUR
        bne     :+
        KCPU
        sta     a:PC_IDLE_SP,x
        bra     k_switch_away
:       sta     a:PR_SP,y
        ; (on)

; k_switch_away: the outgoing context (K_CUR: a process whose S k_switch kept, a zombie that never resumes, or 0, the
; idle context) leaves the CPU: on no CPU now; the run queue's head comes on (the idle context if the queue is empty):
; the trace ring told, the migration hook's test (sched.md, section 3, step 4), its CPU and affinity this one, its
; state running, (P3) its slice, the switch flag cleared, the CPU's PC_CUR and PC_PROG, its S, and its frame taken up by
; the dispatcher's pulls and RTI, which drops the scheduler's lock. (P3) One that was preempted (SF_PREEMPT) with an
; end pending ends here instead, its frame dropped: its own code never runs again. Never back. A16 XY16, the kernel's
; data bank, the scheduler's lock held.
k_switch_away:
        .a16
        .i16
        ldy     K_CUR
        beq     @next
        jsr     k_unhold               ; (P6d) a hold ends where its process leaves the CPU
        lda     a:PR_SFLAGS,y          ;   (one owing a round: when it left, for k_wake)
        and     #SF_HOLDOFF
        beq     :+
        jsr     k_mslow
        sta     a:PR_HOLDT,y
:       A8
        lda     #$FF
        sta     a:PR_CPU,y             ; (after its S is kept: on two CPUs another may resume it from here)
        A16
@next:  ldx     K_RQ                   ; Y: the next, this CPU's queue's head, or (oodos issue 251) about to idle,
        jsr     k_rqtake               ;   the other CPU's head, its longest waiter (stealing only when idle; review
        bne     :+                     ;   RK1-5), or 0 (idle)
        ldx     K_RQO
        jsr     k_rqtake
:       jsr     k_tr
        A8
        stz     K_RESCHED              ; (P3) a switch is made: what was wanted is done
        A16
        cpy     #0
        jeq     @idle
        A8
        lda     K_LOCKB                ; (oodos issue 252) this CPU no longer idles (k_kick's)
        trb     k_idlemask
        lda     a:PR_AFFIN,y           ; the migration hook's test: last on another CPU?
        cmp     #$FF
        beq     :+
        cmp     K_CPUN
        beq     :+
        jsr     k_migrate              ; (never, on one CPU)
:       lda     K_CPUN
        sta     a:PR_CPU,y
        sta     a:PR_AFFIN,y
        lda     #PS_RUNNING
        sta     a:PR_STATE,y
        lda     a:PR_FLAGS,y           ; (P3) its slice ((2.13) any terminal's foreground's the longer)
        and     #PF_FG
        beq     :+
        lda     #K_SLICE_FG - K_SLICE_BG
:       clc
        adc     #K_SLICE_BG
        sta     a:PR_SLICE,y
        A16
        sty     K_CUR
        sty     K_PROG
        tya
        ldx     K_RQ                   ; (oodos issue 260) for the other CPU's k_place
        sta     k_rqcur,x
        lda     a:PR_FLAGS,y
        and     #PF_KERNEL
        beq     :+
        stz     K_PROG                 ; (the kernel's own process: no program)
:       lda     a:PR_SP,y
        tcs
        A8
        lda     a:PR_SFLAGS,y          ; (P3) preempted?
        bit     #SF_PREEMPT
        beq     @resume
        and     #<~SF_PREEMPT
        sta     a:PR_SFLAGS,y
        and     #SF_KILL
        beq     @resume
        A16                            ; to end: its frame dropped (prog_end moves to its kernel stack)
        lda     #OS_DP
        tcd
        IFREE   sched                  ; ((oodos issue 251) no spin on the kernel lock holding the scheduler's)
        KLOCK
        jmp     prog_killed
@resume:
        K_RESUME
@idle:  stz     K_CUR
        stz     K_PROG
        ldx     K_RQ                   ; (oodos issue 260)
        stz     k_rqcur,x
        KCPU
        lda     a:PC_IDLE_SP,x
        tcs
        K_RESUME

; k_migrate: (sched.md, sections 3 and 13) the migration hook: a process whose last CPU was another passes here before
; its frame is read, for a bridge's cache to write back the old CPU's lines of its private pages. Empty: on one CPU
; it is never called, and (oodos issue 251) the dual-816 card's memory is one coherent store with no cache (its
; MEMMODEL 1), which needs nothing here, nor the pages' shared marks (MF_SHARED, b0_shr) given to it, nor a DMA_SYNC
; where a channel is armed. (oodos issue 260, review R262-1) A process smp.s's k_place moved to the other CPU when it
; was started or woken doesn't pass here (its PR_AFFIN is that CPU already): a bridge with a cache would need its last
; CPU kept apart from the one it goes to (a byte set at the switch in, tested here).
k_migrate:
        rts

; k_rqtake: (oodos issue 251) Y the head of the run queue at X (its offset in k_rqh's table), taken off it; Z set
; and Y 0 if it is empty. A16 XY16. X kept; A changed.
k_rqtake:
        .a16
        .i16
        ldy     k_rqh,x
        beq     @ret
        lda     a:PR_LINK,y
        sta     k_rqh,x
        bne     @ret
        stz     k_rqt,x
@ret:   cpy     #0
        rts

; k_anyrdy: (oodos issue 251) A not 0 (Z clear) if a process is ready for this CPU: on its own run queue, or, when it
; idles (K_CUR 0), on the other's, which it takes from then; (oodos issue 252) the idle context finding none marks
; this CPU idle (k_idlemask). The scheduler's lock held. A16 XY16. X kept; A and Y changed.
k_anyrdy:
        .a16
        .i16
        ldy     K_RQ
        lda     k_rqh,y
        bne     @ret
        lda     K_CUR
        bne     @no
        ldy     K_RQO
        lda     k_rqh,y
        bne     @ret
        A8                             ; (oodos issue 252) the idle context with nothing ready: this CPU idles, so a
        lda     K_LOCKB                ;   process made ready on the other is told to it by the IPI (k_kick), which
        tsb     k_idlemask             ;   ends its WAI (k_switch_away clears it)
        A16
        lda     #0
@ret:   rts
@no:    lda     #0
        rts

; k_tr: the switch told to the trace ring: from K_CUR's ID (0 the idle context), to Y's (0 idle), k_why, this CPU,
; and the tick. A16 XY16. Y kept; A and X changed.
k_tr:
        .a16
        .i16
        lda     k_tri
        asl     a
        asl     a
        asl     a
        tax                            ; X: the entry (K_TRACE_SIZE 8)
        A8
        phy
        lda     #0
        ldy     K_CUR
        beq     :+
        lda     a:PR_ID,y
:       sta     k_trace,x
        ply
        lda     #0
        cpy     #0
        beq     :+
        lda     a:PR_ID,y
:       sta     k_trace + 1,x
        lda     k_why
        sta     k_trace + 2,x
        lda     K_CPUN
        sta     k_trace + 3,x
        A16
        phy
        phx
        jsr     k_ticks_read           ; X, Y: the tick (time.s; widths kept)
        txa
        plx
        sta     k_trace + 4,x
        tya
        sta     k_trace + 6,x
        ply
        lda     k_tri
        inc     a
        and     #K_TRACE_N - 1
        sta     k_tri
        inc     k_nsw
        bne     :+
        inc     k_nsw + 2
:       rts
        .assert K_TRACE_SIZE = 8, error, "k_tr: an entry is 8 bytes"
        .assert (K_TRACE_N & (K_TRACE_N - 1)) = 0, error, "k_tr: K_TRACE_N a power of 2"

; --- (P3) the tick, and the dispatcher's exit -------------------------------------------------------------------

; k_tick: time.s's tick handler's, each tick (interrupts off: the scheduler's lock): the CPU's ticks and the running
; process's counted (PC_TICKS, PR_TICKS); its slice counted down, and at 0 the switch flag set (the dispatcher's exit,
; os_ret or the next wait takes it); (P6d) for a process in a hold, its slice isn't counted, but once the hold's time
; has come the hold ends and the switch flag is set; the timed sleepers whose time has come woken (one comparison when none has). Any
; widths, X and Y 16 bits, the kernel's data bank. A, X and Y kept.
k_tick:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        ITAKE   sched                  ; ((oodos issue 251) its word, while a second CPU runs)
        KCPU
        inc     a:PC_TICKS,x
        bne     :+
        inc     a:PC_TICKS + 2,x
:       ldy     K_CUR
        beq     @time                  ; (the idle context: no slice)
        lda     a:PR_TICKS,y
        inc     a
        sta     a:PR_TICKS,y
        bne     :+
        lda     a:PR_TICKS + 2,y
        inc     a
        sta     a:PR_TICKS + 2,y
:       lda     a:PR_SFLAGS,y          ; (P6d) in a hold?
        and     #SF_HOLD
        beq     @slice
        jsr     k_mslow                ; the milliseconds since it began, against those granted
        sec
        sbc     a:PR_HOLDT,y
        cmp     a:PR_HOLD,y
        bcc     @time                  ; its time hasn't come: not preempted
        jsr     k_unhold
        A8
        bra     @want
        .a16
@slice: A8
        lda     a:PR_SLICE,y
        beq     @want
        dec     a
        sta     a:PR_SLICE,y
        bne     @time8
@want:  lda     #1
        sta     K_RESCHED
@time8: A16
@time:  lda     k_tany
        beq     @done
        A8
        jsr     k_ms_read              ; X, Y: now (widths kept)
        A16
        txa
        sec
        sbc     k_tnext
        tya
        sbc     k_tnext + 2
        bmi     @done
        jsr     k_twake
@done:  IDROP   sched
        ply
        plx
        pla
        plp
        rts

; k_twake: X (low) and Y (high) the time now: every timed sleeper whose deadline has come woken, and the soonest of the
; rest kept for the tick (k_tnext, k_tany). Interrupts off. A16 XY16. A, X and Y changed.
k_twake:
        .a16
        .i16
        stx     kt_now
        sty     kt_now + 2
        stz     k_tany
        ldx     #.loword(k_procs)
@rec:   lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        bne     @next
        lda     a:PR_SFLAGS,x
        and     #SF_TIMED
        beq     @next
        lda     kt_now
        sec
        sbc     a:PR_WAKE,x
        lda     kt_now + 2
        sbc     a:PR_WAKE + 2,x
        bmi     @later
        jsr     k_wake
        bra     @next
@later: lda     k_tany
        beq     @set
        lda     a:PR_WAKE,x
        sec
        sbc     k_tnext
        lda     a:PR_WAKE + 2,x
        sbc     k_tnext + 2
        bpl     @next
@set:   lda     a:PR_WAKE,x
        sta     k_tnext
        lda     a:PR_WAKE + 2,x
        sta     k_tnext + 2
        lda     #1
        sta     k_tany
@next:  txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @rec
        rts

; k_iexit: the dispatcher's exit when its CPU's switch flag or Break's is set (sysarea.s's irq_disp, by JML): A16 XY16,
; S on the interrupt stack with the interrupted S on its top, interrupts off (the scheduler's lock: (oodos issue 251)
; its word taken here while a second CPU runs, let go at the RTI, K_RESUME), any D and data bank. In order:
;   - a Break pending (K_BRKP, nmi_k's) given to the foreground (k_brkgo), whatever the interrupted context holds;
;   - if the interrupted context holds the kernel lock (KHELD: this CPU's hold, not another's), it is resumed as it
;     was: os_ret or its next wait takes the flag;
;   - the running process with an end pending (SF_KILL) ends now, its frame dropped: it holds no lock, so nothing it
;     shares is half done;
;   - (P6d) the running process in a hold (SF_HOLD) is resumed as it was;
;   - the switch flag: the running process to the run queue's tail (SF_PREEMPT, its frame where the interrupt left it),
;     or the idle context left, and the switch (TR_TICK, TR_IDLE); with no other process ready, its slice afresh;
;   - else, or after, the interrupted frame taken up as the dispatcher would (K_RESUME).
k_iexit:
        .a16
        .i16
        phk
        plb
        pla
        tcs                            ; the interrupted stack: its frame (K_FRAME's shape) at S
        ITAKE   sched
        A8
        lda     K_BRKP
        A16
        bpl     :+
        jsr     k_brkgo
:       KHELD
        jne     @resume                ; in the kernel: the flag waits for os_ret or the next wait
        ldy     K_CUR
        beq     @sw
        lda     a:PR_SFLAGS,y
        bit     #SF_KILL
        bne     @kill
        and     #SF_HOLD               ; (P6d) in a hold: resumed, the flag left set for the hold's end
        bne     @resume
        bra     @sw
@kill:  lda     #OS_DP                 ; to end, now: from here as from its own code (the kernel's own process never
        tcd                            ;   has SF_KILL)
        IFREE   sched                  ; ((oodos issue 251) no spin on the kernel lock holding the scheduler's)
        KLOCK
        jmp     prog_killed
@sw:    A8
        lda     K_RESCHED
        A16
        beq     @resume
        jsr     k_anyrdy               ; ((oodos issue 251) on this CPU's queue, or the other's if it idles)
        beq     @again                 ; no other is ready
        lda     #TR_IDLE
        ldy     K_CUR
        beq     @go                    ; the idle context left (its S kept in PC_IDLE_SP)
        tyx
        jsr     k_ready                ; preempted: the queue's tail
        A8
        lda     a:PR_SFLAGS,x
        ora     #SF_PREEMPT
        sta     a:PR_SFLAGS,x
        A16
        lda     #TR_TICK
@go:    sta     k_why
        jmp     k_switch
@again: A8
        stz     K_RESCHED
        ldy     K_CUR
        beq     @resume8
        lda     a:PR_FLAGS,y           ; its slice afresh
        and     #PF_FG
        beq     :+
        lda     #K_SLICE_FG - K_SLICE_BG
:       clc
        adc     #K_SLICE_BG
        sta     a:PR_SLICE,y
@resume8:
        A16
@resume:
        K_RESUME

; k_brkgo: (P3) a Break nmi_k couldn't act on at once, given to the foreground (sched.md, section 7, question 14 (a)):
; a program is marked to end as by Break (SF_KILL, SF_BRK) and woken if it sleeps; OODOS's own process (no program has
; the console) gets it as k_brk, for its console (oscall.s's brk_idle) or the next child it starts (k_runwait), and
; is woken if its console waits for a key. Interrupts off. A16 XY16. A, X and Y changed.
k_brkgo:
        .a16
        .i16
        A8
        stz     K_BRKP
        A16
        ldx     k_fgv                  ; ((2.13, oodos issue 158) the shown terminal's)
        lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        beq     @prog
        A8
        lda     #$80
        sta     k_brk
        A16
        lda     a:PR_WAITQ,x
        cmp     #WQ_KEY
        bne     @ret
        jmp     k_wake
@prog:  lda     #SF_KILL | SF_BRK
        jmp     k_mark
@ret:   rts

; --- the idle context ----------------------------------------------------------------------------------------------

; k_idle: the boot's end (boot.s), CPU 0's idle context from here, on the boot's stack from its top ((oodos issue 251)
; its record's PC_IDLE_TOP: CPU 1's start comes here too, on its own, K2): no process, no lock held. While no process
; is ready for it (k_anyrdy: its own run queue, or the other CPU's) it waits for an interrupt (WAI, with interrupts
; off, so one that comes between the check and the WAI still ends it, and is taken at the PLP; (oodos issue 251) the
; scheduler's word is dropped before the WAI, so the other CPU never waits on an idle one, and its wake reaches this
; one by an IPI, K2's, which stays pending until taken); when a process is ready it switches to it, its own frame kept
; (PC_IDLE_SP), coming back here when the queue is empty again. (P3) The dispatcher's exit may switch away from it
; too, at an interrupt that made a process ready. Any widths in; the kernel's data bank.
k_idle:
        rep     #$30
        .a16
        .i16
        lda     K_IDLETOP
        tcs
        lda     #1                     ; (P5) the scheduler runs: a wait may sleep from here (sd.s's sd_cansleep)
        sta     k_up
        cli
k_idle_loop:
        .a16
        .i16
        ILOCK   sched
        jsr     k_anyrdy
        bne     @go
        IDROP   sched
        wai
        plp                            ; (ILOCK's P: the interrupt taken here)
        bra     k_idle_loop
@go:    IUNLOCK sched
        K_FRAME k_idle_loop, sched
        lda     #TR_IDLE
        sta     k_why
        jmp     k_switch
