; sched.s: (P2) the kernel stacks' switch, the run queue, the idle context and a process's start, wait and end
; (hw/future/sched.md, sections 1, 3 and 8, stage P2).
;
; Each process has its own kernel stack (kernel.inc's K_KSTK_PAGES, PR_KSTK). A context not on the CPU is a frame on
; its own stack, in the dispatcher's order (kernel.inc's K_FRAME, K_FRAME_SIZE bytes), its S kept in its record's
; PR_SP; the idle context's in its CPU's PC_IDLE_SP. The switch keeps the outgoing S, takes the run queue's head (or
; the idle context, when the queue is empty), passes the migration hook's test, makes the incoming the CPU's running
; process (PC_CUR, PC_PROG, PR_CPU, PR_AFFIN) and takes up its frame by the dispatcher's own pulls and RTI
; (K_RESUME). A frame is pushed by a wait (k_sleep), by the idle context (k_idle) and, for a process never run, by its
; start (k_start: on its kernel stack, resuming at k_first); P3 adds the interrupt's, already the same shape.
;
; P2 switches at two places only, so OODOS behaves as 2.1 did: a parent's wait for its child (k_runwait, PROC_RUN's
; and the kernel's for the shell), and a child's end (oscall.s's prog_end, which makes its record a zombie, wakes the
; parent and leaves for good: k_switch_away). The parent collects it (k_collect): its kernel stack freed, never by
; itself (on two CPUs the pages could be taken while it still ran on them), its record free with its exit code and
; how it ended kept. The reaper (k_reap, the kernel's thread's) collects a zombie no parent will: none in P2, where a
; parent always outlives its child; P3's orphans are its work.
;
; The kernel lock is dropped by whoever switches away (k_sleep, prog_end, the boot as it becomes idle) and taken again
; by whoever is resumed (k_sleep's return, k_first); the idle context holds none. The scheduler's own lock (ILOCK
; sched: interrupts off on one CPU) covers the queue and the records' states from the wait's or the end's decision to
; the incoming frame's RTI, which drops it with the P it restores.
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
; last CPU isn't this one passes k_migrate (empty: never called on one CPU) before its frame is read.

        .include "kernel.inc"

        .bss
k_rqh:          .res    2              ; the run queue's head record, 0 empty (PR_LINK onward)
k_rqt:          .res    2              ;   and its tail
k_why:          .res    2              ; the switch's reason (TR_), set by whoever switches, under the scheduler's lock
k_tri:          .res    2              ; the trace ring's next entry, 0 to K_TRACE_N - 1
k_nsw:          .res    4              ; the switches since the boot
k_trace:        .res    K_TRACE_N * K_TRACE_SIZE
ks_q:           .res    2              ; k_sleep: what it waits on
ks_t:           .res    2              ; k_unready: the record taken off,
ks_p:           .res    2              ;   and the one before it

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
        lda     #K_CPU
        sta     a:PR_AFFIN,x
        lda     #$FF
        sta     a:PR_CPU,x
        A16
        ILOCK   sched
        jsr     k_ready
        IUNLOCK sched
        rts

; k_first: a process's first instructions, from the frame k_start built: A, X and Y 16 bits, the kernel's D and data
; bank, the switch having made it the running process. The kernel lock taken; the kernel's own process to its thread
; (boot.s's k_main), a program to its entry (oscall.s's prog_start).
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
; own record ("a child ended") until the child is a zombie; then collected (k_collect). Carry clear: X the record,
; free now, its PR_EXIT and PR_WHY as the child ended. Carry set: the caller's guard was found changed at the switch
; (k_sleep): the child, never run, taken off the run queue and freed (everything its ID holds, its kernel stack, its
; record), for the caller to end as a fault (oscall.s's prog_guard). A16 XY16, the kernel's D and data bank, the lock
; held. A and Y changed.
k_runwait:
        .a16
        .i16
        phx
        jsr     k_start
@wait:  lda     1,s
        tax
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        beq     @done
        lda     K_CUR                  ; on its own record: P2 wakes it only at its child's end
        jsr     k_sleep
        bcc     @wait
        plx                            ; (the first wait, so the child is ready and has never run)
        ILOCK   sched
        jsr     k_unready
        IUNLOCK sched
        phx
        A8
        lda     a:PR_ID,x
        jsr     k_owner_free
        A16
        plx
        jsr     k_collect
        sec
        rts
@done:  plx
        jsr     k_collect
        clc
        rts

; k_collect: X a zombie's record (or one never run): its kernel stack freed, the record free, its PR_EXIT and PR_WHY
; kept for whoever reads them next. A16 XY16. X kept; A and Y changed.
k_collect:
        .a16
        .i16
        phx
        lda     a:PR_KSTK,x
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
        rts

; k_reap: the reaper, the kernel's thread's (boot.s's console loop, run.s's sys_start): each zombie whose parent is
; no longer there to collect it, collected. None in P2, where a parent always waits for its child; P3's orphans.
; Any widths in and out, the kernel's D and data bank. A, X and Y changed.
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
        phx
        A8
        lda     a:PR_PARENT,x
        jsr     k_rec                  ; X: its parent's
        lda     a:PR_STATE,x
        A16
        plx
        and     #$00FF
        beq     @reap                  ; the parent gone (PS_FREE) or ended (PS_ZOMBIE): no one waits for it
        cmp     #PS_ZOMBIE
        bne     @next
@reap:  jsr     k_collect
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

; k_ready: record X ready, at the run queue's tail. A16 XY16. X kept; A and Y changed.
k_ready:
        .a16
        .i16
        stz     a:PR_LINK,x
        ldy     k_rqt
        beq     @empty
        txa
        sta     a:PR_LINK,y
        bra     @tail
@empty: stx     k_rqh
@tail:  stx     k_rqt
        A8
        lda     #PS_READY
        sta     a:PR_STATE,x
        A16
        rts

; k_wake: record X, if it sleeps, woken: ready at the run queue's head (sched.md, section 4: one woken by its event
; goes first). A16 XY16. X kept; A changed.
k_wake:
        .a16
        .i16
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        bne     @ret
        stz     a:PR_WAITQ,x
        lda     k_rqh
        sta     a:PR_LINK,x
        bne     :+
        stx     k_rqt
:       stx     k_rqh
        A8
        lda     #PS_READY
        sta     a:PR_STATE,x
        A16
@ret:   rts

; k_unready: record X taken off the run queue, if it is on it. A16 XY16. X kept; A and Y changed.
k_unready:
        .a16
        .i16
        stx     ks_t
        stz     ks_p
        ldy     k_rqh
@walk:  cpy     #0
        beq     @ret
        cpy     ks_t
        beq     @found
        sty     ks_p
        lda     a:PR_LINK,y
        tay
        bra     @walk
@found: lda     a:PR_LINK,y            ; the one after it
        ldx     ks_p
        beq     @head
        sta     a:PR_LINK,x
        bra     @tail
@head:  sta     k_rqh
@tail:  cpy     k_rqt
        bne     @ret
        stx     k_rqt                  ; (the one before it, 0 if none)
@ret:   ldx     ks_t
        rts

; --- the wait and the switch -------------------------------------------------------------------------------------

; k_sleep: the running process waits on A (PR_WAITQ: P2's waits are a parent's, on its own record) until k_wake makes
; it ready and the switch comes back to it: its guards checked first (the switch's check, before anything is
; committed), its frame pushed (the scheduler's lock taken with it), its state PS_SLEEP, the kernel lock dropped, the
; switch. Back with the kernel lock taken again and carry clear. Carry set: not slept, a guard changed, for the caller
; to end the program as a fault; the kernel's own process's is said and halted (k_guardhalt). A16 XY16, the kernel's
; D and data bank, the kernel lock held. A, X and Y changed.
k_sleep:
        .a16
        .i16
        sta     ks_q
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
        ldx     K_CUR
        lda     ks_q
        sta     a:PR_WAITQ,x
        A8
        lda     #PS_SLEEP
        sta     a:PR_STATE,x
        A16
        lda     #TR_WAIT
        sta     k_why
        KUNLOCK
        jmp     k_switch
ks_back:                               ; resumed (K_RESUME): A16 XY16, as the frame's P was pushed
        .a16
        .i16
        KLOCK
        clc
        rts

; k_switch: the outgoing context's frame at S (K_FRAME's), the scheduler's lock held, k_why set: its S kept (the
; idle context's in PC_IDLE_SP), then on into k_switch_away. A16 XY16, the kernel's D and data bank.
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
; state running, the CPU's PC_CUR and PC_PROG, its S, and its frame taken up by the dispatcher's pulls and RTI, which
; drops the scheduler's lock. Never back. A16 XY16, the kernel's D and data bank, the scheduler's lock held.
k_switch_away:
        .a16
        .i16
        ldy     K_CUR
        beq     @next
        A8
        lda     #$FF
        sta     a:PR_CPU,y             ; (after its S is kept: on two CPUs another may resume it from here)
        A16
@next:  ldy     k_rqh                  ; Y: the next, the queue's head, or 0 (idle)
        beq     :+
        lda     a:PR_LINK,y
        sta     k_rqh
        bne     :+
        stz     k_rqt
:       jsr     k_tr
        cpy     #0
        beq     @idle
        A8
        lda     a:PR_AFFIN,y           ; the migration hook's test: last on another CPU?
        cmp     #$FF
        beq     :+
        cmp     #K_CPU
        beq     :+
        jsr     k_migrate              ; (never, on one CPU)
:       lda     #K_CPU
        sta     a:PR_CPU,y
        sta     a:PR_AFFIN,y
        lda     #PS_RUNNING
        sta     a:PR_STATE,y
        A16
        sty     K_CUR
        sty     K_PROG
        lda     a:PR_FLAGS,y
        and     #PF_KERNEL
        beq     :+
        stz     K_PROG                 ; (the kernel's own process: no program)
:       lda     a:PR_SP,y
        tcs
        K_RESUME
@idle:  stz     K_CUR
        stz     K_PROG
        KCPU
        lda     a:PC_IDLE_SP,x
        tcs
        K_RESUME

; k_migrate: (sched.md, sections 3 and 13) the migration hook: a process whose last CPU was another passes here before
; its frame is read, for a bridge's cache to write back the old CPU's lines of its private pages. Empty: on one CPU
; it is never called, and no bridge has asked for anything.
k_migrate:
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
        lda     #K_CPU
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

; --- the idle context ----------------------------------------------------------------------------------------------

; k_idle: the boot's end (boot.s), CPU 0's idle context from here, on the boot's stack from its top: no process, no
; lock held. While the run queue is empty it waits for an interrupt (WAI, with interrupts off, so one that comes
; between the check and the WAI still ends it, and is taken at the IUNLOCK); when a process is ready it switches to
; it, its own frame kept (PC_IDLE_SP), coming back here when the queue is empty again. Any widths in.
k_idle:
        rep     #$30
        .a16
        .i16
        lda     #OS_KSTACK_TOP
        tcs
        cli
k_idle_loop:
        .a16
        .i16
        ILOCK   sched
        lda     k_rqh
        bne     @go
        wai
        IUNLOCK sched
        bra     k_idle_loop
@go:    IUNLOCK sched
        K_FRAME k_idle_loop, sched
        lda     #TR_IDLE
        sta     k_why
        jmp     k_switch
