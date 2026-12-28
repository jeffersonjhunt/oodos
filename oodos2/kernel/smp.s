; smp.s: (oodos issue 252, the dual-816 CPU card's K2) CPU 1 started, and the IPI between the two CPUs.
;
; On the north bridge's revision 6 (proc.s's k_nbrev) the boot starts CPU 1 (cpu1_start, before the banner) as the
; design page's section 7 says: its record and stacks made (proc.s's cpu1_init), the IPI's handler in ID 0 (review
; R259-8: before CPU 1 runs), every card's interrupt sent to CPU 0 (ROUTE 0), the ILOCKs' helpers on (k_smp), then
; START1 (sysarea.s's cpu1_entry) and RUN1. If SEEN stays 0 for a millisecond, no CPU 1 is fitted (an empty socket
; and the emulator's switch off look the same): RUN1 cleared, k_smp 0 again, the handler taken off, its record's
; stacks given back, and OODOS runs on one CPU as before. Once started, CPU 1 (cpu1_main) sets its own IVBASE,
; acknowledges an IPI the BIOS may have left pending (oo-2's R1 review, R59-4) before it takes interrupts, turns on
; its own tick, says it runs (k_c1up) and becomes its idle context (sched.s's k_idle), which takes processes from
; either run queue. The boot waits for that word (10 ms at most, else CPU 1 is held in reset again, as above) and
; counts two CPUs (k_ncpus: the banner, OS_STATUS's STB_CPUS, the boot's plates, ^T's line).
;
; The IPI (ID 0, the highest priority; it stays pending until IPIACK): sched.s sends it when it makes a process ready
; while the other CPU idles (k_kick), when the foreground is woken on the other CPU's queue, and when it marks a
; process running on the other CPU to end (k_mark). Its handler (ipi_h) acknowledges it and sets its CPU's switch
; flag, so the dispatcher's exit (sched.s's k_iexit) looks again: an idle CPU takes the process, a busy one ends a
; marked process at once if it is in its own code. On CPU 0 it also carries CPU 1's requests (k_ipireq): a fault in
; the kernel on CPU 1 stops CPU 0 (IPQ_HALT, boot.s's f_solo), and leaving to the ROM from CPU 1 (oscall.s's
; k_romgo) has CPU 0 hold CPU 1 in reset and make the jump, so CPU 1 never runs the ROM's monitor or cold start
; (R59-6: the ROM's own entries don't look at CPUID). Device interrupts stay on CPU 0.
;
; Bank 2 (FARCODE): reached by JSL from the boot and by the dispatcher's RTL (the handler's 24-bit address); the
; kernel's data bank 1 throughout, so bank 1's words are read by absolute addresses. cpu1_init, irq_register and
; k_ms_read are bank 1's, reached by the JSL stubs in proc.s.

        .include "kernel.inc"
        .macpack longbranch

        .bss
s_rec:          .res    IH_REC         ; the IPI handler's record, for irq_register
s_t0:           .res    2              ; cpu1_start's wait: the milliseconds' low word at its start

        .segment "FARCODE"

; cpu1_start: CPU 1 started if one is fitted, as above. The boot's (JSL): A8 XY16, interrupts on, the kernel lock
; held, D the kernel's, the data bank 1. A, X and Y changed.
cpu1_start:
        .a8
        .i16
        lda     k_nbrev
        cmp     #6
        bcs     :+
        rtl                            ; revision 5: one CPU
:       jsl     k_c1init_l             ; its record and stacks
        bcc     :+
        rtl                            ; (no pool for them: one CPU)
:       A16                            ; (review R259-8) the IPI's handler (ID 0) before CPU 1 runs: an IPI sent it
        lda     #.loword(ipi_h)        ;   from its first WAI on finds its handler
        sta     s_rec + IH_CODE
        lda     #^ipi_h
        sta     s_rec + IH_CODE + 2
        lda     k_idp
        sta     s_rec + IH_DP
        A8
        lda     #OS_BANK
        sta     s_rec + IH_DBR
        lda     #0
        ldx     #.loword(s_rec)
        jsl     k_irqreg_l
        lda     #0
        sta     f:NB_ROUTEL            ; every card's interrupt to CPU 0
        sta     f:NB_ROUTEH
        lda     #<cpu1_entry
        sta     f:NB_START1L
        lda     #>cpu1_entry
        sta     f:NB_START1H
        php                            ; the ILOCKs' helpers on, outside every section (interrupts off: no handler is in
        sei                            ;   one either)
        A16
        lda     #$8080
        sta     k_smp
        A8
        plp
        lda     #NB_CPU_RUN1
        sta     f:NB_CPUCTL
        jsl     k_msread_l             ; SEEN within a millisecond (two counts: one whole at least)
        stx     s_t0
@seen:  lda     f:NB_CPUCTL
        and     #NB_CPU_SEEN
        bne     @up
        jsr     @gone
        cmp     #2
        bcc     @seen
        bra     @none
@up:    jsl     k_msread_l             ; started: until it says it runs, 10 ms at most
        stx     s_t0
@run:   lda     k_c1up
        bne     @done
        jsr     @gone
        cmp     #10
        bcc     @run
@none:  lda     #0
        sta     f:NB_CPUCTL            ; held in reset: one CPU
        php
        sei
        A16
        stz     k_smp
        A8
        plp
        lda     #0                     ; the IPI's handler off again
        jsl     k_irqrem_l
        jsl     k_c1free_l
        rtl
@done:  lda     #2
        sta     f:k_ncpus
        rtl
; @gone: A (8 bits, the low byte; carry as a compare's) the milliseconds since s_t0, at most 255. X and Y changed.
@gone:  jsl     k_msread_l
        A16
        txa
        sec
        sbc     s_t0
        cmp     #$0100
        bcc     :+
        lda     #$00FF
:       A8
        rts

; cpu1_main: CPU 1, from sysarea.s's cpu1_entry: native mode, A16 XY16, its idle stack, D and the data bank the
; kernel's, interrupts off. Its own IVBASE; (R59-4) its IPI acknowledged before it takes interrupts (the BIOS's CPU 1
; test may have left one pending); its own tick (TBCTL's flags and MSIE are each CPU's); said to the boot; then its
; idle context (k_idle turns interrupts on).
cpu1_main:
        .a16
        .i16
        A8
        lda     #<OS_IVT
        sta     f:NB_IVBASEL
        lda     #>OS_IVT
        sta     f:NB_IVBASEH
        sta     f:NB_IPIACK            ; (any write)
        lda     #NB_TB_MSF | NB_TB_OVR | NB_TB_MSIE
        sta     f:NB_TBCTL
        lda     #1
        sta     k_c1up
        jml     k_idle

; ipi_h: the IPI's handler (ID 0), on either CPU: A8 XY16, A the ID, D the handlers' page, the data bank 1, interrupts
; off. Acknowledged, then this CPU's switch flag, so the dispatcher's exit looks again; on CPU 0, a request of CPU 1's
; first (k_ipireq): IPQ_HALT, CPU 0 stopped (said in k_c0halt, for f_solo's wait); IPQ_MON or IPQ_COLD, CPU 1 held in
; reset and the ROM's monitor or cold start, never back.
ipi_h:
        .a8
        .i16
        sta     f:NB_IPIACK
        lda     K_CPUN
        bne     @c1
        lda     k_ipireq
        bne     @req
        bra     @flag
@c1:    lda     #0                     ; (review R259-1) CPU 1 took it: c1_watch has nothing to do
        sta     k_c1ipi
@flag:  lda     #1
        sta     K_RESCHED
        rtl
@req:   cmp     #IPQ_HALT
        bne     @rom
        lda     #1
        sta     k_c0halt
        stp
@rom:   pha
        lda     #0
        sta     f:NB_CPUCTL            ; CPU 1 held in reset first
        pla
        AXY8
        cmp     #IPQ_MON
        bne     :+
        jsl     ROM_MONITOR            ; never back
:       jsl     ROM_COLD               ; never back
        stp

; k_romgo: (oodos issue 252) the ROM's monitor (A IPQ_MON) or its cold start (IPQ_COLD), never back. Interrupts off,
; A 8 bits. The ROM's entries don't look at CPUID (oo-2's R1 review, R59-6), so only CPU 0 makes the jump: on CPU 0,
; CPU 1 is held in reset first (CPUCTL 0; nothing on one CPU); on CPU 1, CPU 0 is asked by the IPI (k_ipireq: smp.s's
; ipi_h holds CPU 1 in reset, then jumps), and CPU 1 stops here until it does. Bank 2's: by JML from oscall.s's
; k_leave and k_reboot.
k_romgo:
        .a8
        tax                            ; (the request, while CPUID is read)
        lda     f:k_smp
        bpl     @go
        lda     f:NB_CPUID
        bne     @ask
        lda     #0
        sta     f:NB_CPUCTL
@go:    txa
        AXY8
        cmp     #IPQ_MON
        bne     :+
        jsl     ROM_MONITOR            ; never back
:       jsl     ROM_COLD               ; never back
        XY16
        jml     k_halt
@ask:   lda     #0                     ; (review R259-4) the kernel lock dropped first (the file lock kept), so a CPU 0
        sta     f:k_lock               ;   spinning on it with interrupts off gets it, turns them on and takes the IPI
        sta     f:k_lock + 1
        txa
        sta     f:k_ipireq
        lda     #NB_IPI_CPU0
        sta     f:NB_IPI
        stp

; c1_watch: (review R259-1) CPU 0's tick, while k_c1kw counts down (k_mark set it, sending CPU 1 the IPI to end a
; process running there: Break, ^C, KILL). NMI goes to CPU 0 alone and the IPI can be masked, so a program on CPU 1
; spinning in its own code with interrupts off never takes it. At the count's end, if CPU 1 still hasn't (k_c1ipi),
; the process still runs there, and CPU 1 holds no lock (no interrupt-safe lock, PC_ILKN 0; neither its mark nor its
; bit in the kernel lock: a lock it holds or waits for it gets to and drops soon, and is waited for, a tick at a
; time): CPU 1 is held in reset, which frees the bridge's LOCKn and memory lock; the process is made ready on CPU 0's
; queue to end at its switch-in, its frame dropped (SF_PREEMPT and SF_KILL, as sched.s's k_switch_away ends one
; preempted with an end pending); CPU 1's record is idle again; and CPU 1 is started again from START1 into its idle
; context, as at the boot. CPU 0's switch flag is set, so its dispatcher's exit ends the process at once. The tick
; handler's (time.s, by JSL): A8 XY16, the kernel's data bank, interrupts off. A, X and Y changed. (2.17, oodos issue
; 264) "The process" is whatever record CPU 1 runs then (PC_CUR) if it is marked to end (SF_KILL): a thread of a
; program that is ending is watched as the program itself is.
c1_watch:
        .a8
        .i16
        dec     k_c1kw
        beq     :+
        rtl
:       lda     k_c1ipi
        bne     :+
        rtl                            ; (taken: CPU 1 ends it itself)
:       ITAKE   sched
        A16
        lda     f:k_cpu1 + PC_CUR      ; ((2.17, oodos issue 264) whatever record CPU 1 runs, if it is marked to end:
        tax                            ;   a program's thread as much as the program, not only the one k_mark named)
        jeq     @gone0
        A8
        lda     a:PR_STATE,x
        cmp     #PS_RUNNING
        jne     @gone
        lda     a:PR_CPU,x
        cmp     #1
        jne     @gone
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        jeq     @gone
        lda     f:k_cpu1 + PC_ILKN
        ora     f:k_cpu1 + PC_ILKN + 1
        bne     @later
        lda     k_lock
        cmp     f:k_cpu1 + PC_LOCKB
        beq     @later
        lda     k_lock + 1
        and     f:k_cpu1 + PC_LOCKB
        bne     @later
        lda     #0
        sta     f:NB_CPUCTL            ; CPU 1 held in reset
        sta     k_c1up
        sta     k_c1ipi
        lda     f:k_cpu1 + PC_LOCKB
        trb     k_idlemask
        lda     a:PR_SFLAGS,x          ; the process: to end at its switch-in
        ora     #SF_PREEMPT | SF_KILL
        sta     a:PR_SFLAGS,x
        lda     #$FF
        sta     a:PR_CPU,x
        lda     #0
        sta     a:PR_AFFIN,x           ; (CPU 0's queue)
        A16
        lda     a:PR_KSTK,x
        clc
        adc     #K_KSTK_SIZE - 1
        sta     a:PR_SP,x              ; (any stack will do: prog_end moves to its kernel stack)
        lda     #0
        sta     f:k_cpu1 + PC_CUR      ; CPU 1's record idle again
        sta     k_rqcur + RQ_SIZE      ; (oodos issue 260: k_place's)
        sta     f:k_cpu1 + PC_PROG
        sta     f:k_cpu1 + PC_RESCHED  ; (and PC_BRK)
        sta     f:k_cpu1 + PC_ILKN
        jsl     k_ready_l
        A8
        lda     #NB_CPU_RUN1
        sta     f:NB_CPUCTL            ; started again: sysarea.s's cpu1_entry, its idle context
        lda     #1
        sta     K_RESCHED              ; CPU 0 ends the process now
@gone0: A8
@gone:  lda     #0
        sta     k_c1ipi
@drop:  IDROP   sched
        rtl
@later: lda     #1                     ; a tick on
        sta     k_c1kw
        bra     @drop
        .assert PC_BRK = PC_RESCHED + 1, error, "c1_watch: the two flags one word"

; k_place: (oodos issue 260) record X, new (sched.s's k_start) or woken (k_wake), given to the less loaded CPU: its
; affinity (PR_AFFIN; none, this CPU) kept unless the other CPU has fewer processes ready and running, its run queue's
; length and 1 if it runs one (k_rqcur), when PR_AFFIN is made the other's, so k_rqof gives its queue. A tie keeps the
; affinity, so on an even load a process stays where it was (and a new one on the CPU that loaded it). Stealing when
; idle is k_switch_away's still (review RK1-5). On one CPU (k_ncpus 1) nothing is counted. A process moved this way
; doesn't pass the migration hook at its switch-in (PR_AFFIN its new CPU already), which needs nothing on the dual-816
; card's one coherent store (sched.s's k_migrate). (Review R262-5) Both queues are walked under the scheduler's lock,
; interrupts off and the other CPU spinning on it, up to K_PROCS records (64; a few today): if that is ever measured to
; matter, a count a queue kept by k_ready, k_wake, k_rqtake and k_unready replaces the walk. (Review R262-6) The
; caller's CPU counts the caller as running even when it is about to sleep, so a hand-off pair (the shell and its
; foreground program, a pipe's two ends) is split across the CPUs with the other idle: a hand-off is an IPI and a wake
; from WAI rather than a local switch. Accepted: the card's IPI is cheap and there is no cache to lose; the pair then
; stays put (on the way back the first CPU is idle, so it wins). The scheduler's lock held; the kernel's data bank.
; A16 XY16. X and Y kept; A changed.
k_place:
        .a16
        .i16
        lda     f:k_ncpus
        and     #$00FF
        cmp     #2
        bcc     @ret
        phy
        lda     a:PR_AFFIN,x
        and     #$00FF
        cmp     #K_CPUS
        bcc     :+
        lda     K_CPUN                 ; ($FF: none)
:       asl     a
        asl     a
        pha                            ; 3,s: its queue's offset
        tay
        jsr     @load
        pha                            ; 1,s: its CPU's load
        lda     3,s
        eor     #RQ_SIZE               ; (two CPUs: the other's)
        tay
        jsr     @load
        cmp     1,s
        bcs     @keep                  ; not fewer
        lda     3,s
        eor     #RQ_SIZE
        lsr     a
        lsr     a
        A8
        sta     a:PR_AFFIN,x
        A16
@keep:  pla
        pla
        ply
@ret:   rtl
; A: the processes ready on the queue at Y and running on its CPU. X kept; Y changed.
@load:  phx
        ldx     #0
        lda     k_rqcur,y
        beq     :+
        inx
:       lda     k_rqh,y
@walk:  beq     @n
        inx
        tay
        lda     a:PR_LINK,y
        bra     @walk
@n:     txa
        plx
        rts
        .assert K_CPUS = 2 && RQ_SIZE = 4, error, "k_place: two CPUs, a run queue 4 bytes"

