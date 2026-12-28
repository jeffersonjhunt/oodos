; proc.s: the process record (stage S3; D1, D3, D8: hw/future/s3-irq-mem.md, "The process record").
;
; D8 has OODOS 2.0 single-tasking, built so that background helpers are an addition: a record for each process
; from the first stage, holding its owner ID (what its memory, and later its handles, are tagged with), its own bank
; 0 stack and direct page, and its current volume and folder; system calls made on behalf of the current one. The
; layout is kernel.inc's PR_ names, PR_SIZE bytes, its length first so that it grows only at its end.
;
; k_procs holds K_PROCS records; k_cur is the running one's address (in bank 1: P2, its CPU's PC_CUR, 0 while the
; CPU is idle). proc_init makes the kernel's own record at boot, ID OWN_KERNEL, with its stack (P2: its own kernel
; stack, K_KSTK_PAGES from the pool, guarded; the stack boot.s took at S4 is the file stack now) and its direct page
; OS_DP; boot.s starts it as a thread (sched.s's k_start) that runs the shell. S4's OS_CALL saves a caller's S, D and data bank in the current record (PR_SAVES-PR_SAVEB);
; S7's loader makes a program's record, and its end frees what its ID holds (k_owner_free).
;
; (P1: hw/future/sched.md, section 3) k_cpu: a record for each CPU (kernel.inc's PC_ names), found by kernel.inc's
; KCPU. proc_init fills CPU 0's: its number, its interrupt stack's top, which the dispatcher reads, and (oodos issue
; 251) its lock values, its run queues and its idle stack's top. (oodos issue 251, the owner's Q1 (a)) The record is
; in the private page (kernel.cfg's PRIV, $01FE00): on the dual-816 card's north bridge (revision 6) proc_init turns
; PRIVPG on for that page, so CPU 1's cycles to it go to the next one, where cpu1_init fills CPU 1's record (k_cpu1,
; its real address) with an interrupt stack and an idle stack from the pool, for CPU 1's start (oodos issue 252,
; K2: smp.s's cpu1_start). With one CPU PRIVPG changes nothing (CPU 0's cycles are never moved), and on revision 5
; the page is ordinary memory.
;
; (oodos issue 251) The interrupt-safe locks' helpers (kernel.inc's ILOCK, IUNLOCK, ITAKE, IDROP and IFREE), used
; only while a second CPU runs (k_smp): each lock's 4 bytes are in the system area (k_ilk, OS_ILK + 4 x its ILK_
; number), reached by the direct page so that a TSB can take it whatever the caller's data bank. As k_lock's
; (kernel.inc, review RK1-1 and RK1-2): +0 the holder byte (its CPU's mark, PC_LOCKB's low byte), +1 the lock's
; byte (taken by an 8-bit TSB of PC_LOCKV; a CPU spinning for it has its bit there until the holder's drop clears
; the word), +2 how deeply the holder nests (a word). Each CPU counts the locks it holds (PC_ILKN), which ilf_sched
; checks where the CPU resumes a frame. The memory is the dual-816 card's one coherent store (MEMMODEL 1), so no
; barrier.
;
; (P2: sched.md, sections 1 and 8) k_cur and k_prog are CPU 0's PC_CUR and PC_PROG, labelled: the kernel reads them as
; K_CUR and K_PROG. Each process has a kernel stack of its own (PR_KSTK, K_KSTK_PAGES of the pool, OWN_KERNEL's but
; private: the kernel's own process's taken here), and what was the kernel's stack is the file stack (k_fstk, 2 KB:
; OOFS.BIN's C runs on it). The kernel's own process is a thread (boot.s's k_main) on its kernel stack, which is its
; only stack: its PR_STACK and PR_STKSZ name it too.

        .include "kernel.inc"

        .bss
k_procs:        .res    K_PROCS * PR_SIZE
k_fstk:         .res    2              ; (P2) the file stack: its lowest address (boot.s sets it before proc_init),
k_fstop:        .res    2              ;   and its top, S's start there
k_smp:          .res    2              ; (oodos issue 251) $8080 while a second CPU runs, else 0: the ILOCKs' look (a
                                       ;   BIT, so each byte's bit 7, for either width). Changed only by CPU 0, outside
                                       ;   every interrupt-safe lock's section, with CPU 1 stopped (K2)
k_nbrev:        .res    1              ; (oodos issue 251) the north bridge's revision, NB_ID's low digit (5; 6 on the
                                       ;   dual-816 card): proc_init's
k_idlemask:     .res    1              ; (oodos issue 252) bit n (PC_LOCKB's, NB_IPI's) set while CPU n runs its idle
                                       ;   context: set and cleared under the scheduler's lock (sched.s), so a CPU that
                                       ;   makes a process ready knows to send the other the IPI (k_kick)
k_ipireq:       .res    1              ; (oodos issue 252) CPU 1's request of CPU 0 (IPQ_), with the IPI (smp.s)
k_c1up:         .res    1              ; (oodos issue 252) CPU 1 says it runs (smp.s's cpu1_main, for cpu1_start)
k_c0halt:       .res    1              ; (oodos issue 252) CPU 0 has stopped at CPU 1's IPQ_HALT (for f_solo)
k_freport:      .res    1              ; (review R259-2) the CPU saying a fault, its number + 1 (f_solo), else 0
k_c1kr:         .res    2              ; (review R259-1) the process k_mark sent CPU 1 the IPI to end (smp.s's c1_watch)
k_c1kw:         .res    1              ;   CPU 0's ticks left for CPU 1 to take it, 0 none
k_c1ipi:        .res    1              ;   1 until CPU 1 takes the IPI (ipi_h)

        .segment "PRIVATE"             ; (oodos issue 251) the private page (kernel.cfg's PRIV), zeroed at the start
k_cpu:          .res    PC_CUR         ; (P1) this CPU's record, at one address for each CPU (CPU 0's real one)
k_cur:          .res    2              ; (P2) its PC_CUR, labelled
                .res    PC_PROG - PC_CUR - 2
k_prog:         .res    2              ; (P2) its PC_PROG, labelled
                .res    PC_SIZE - PC_PROG - 2
                .res    $100 - PC_SIZE
k_cpu1:         .res    PC_SIZE        ; CPU 1's record at its real address: CPU 0 fills it (cpu1_init)
                .res    $100 - PC_SIZE
        .assert k_cur - k_cpu = PC_CUR && k_prog - k_cpu = PC_PROG, error, "proc.s: k_cur and k_prog in CPU 0's record"
        .assert (k_cpu & $1FF) = 0 && k_cpu1 = k_cpu + $100, error, "proc.s: the private page even, CPU 1's next"
        .assert ^k_cpu = OS_BANK, error, "proc.s: the private page in the kernel's bank"

        .segment "ILKS"                ; (oodos issue 251) the interrupt-safe locks' words, OS_ILK (kernel.cfg's S_ILK)
k_ilk:          .res    4 * ILK_N
        .assert k_ilk = .loword(OS_ILK), error, "proc.s: k_ilk at OS_ILK"

        .segment "FARBSS": far         ; (bank 2, by long addressing)
k_ncpus:        .res    1              ; (2.14, oodos issue 186) the CPUs OODOS brought up: proc_init's 1, the boot's;
                                       ;   a CPU started later adds one. The banner's version line and OS_STATUS's
                                       ;   STB_CPUS say it, and the shell draws a plate for each at boot

        .code
        .a8
        .i16

; proc_init: the table empty, then the kernel's record, the running one; (P1) this CPU's record; (P2) the kernel's
; process's kernel stack, its guard written. Carry set: no pool for it (it can't be: the pool is all but empty). A, X
; and Y changed.
proc_init:
        lda     f:NB_ID                ; (oodos issue 251) the bridge's revision
        and     #$0F
        sta     k_nbrev
        cmp     #6
        bcc     :+
        lda     #>.loword(k_cpu) | NB_PRIVPG_ON ; revision 6: the private page on (CPU 1's cycles to the next page)
        sta     f:NB_PRIVPGL
        lda     #^k_cpu
        sta     f:NB_PRIVPGH
:       KCPU
        A16
        lda     #OS_ISTACK_TOP         ; (CPU 0: the interrupt stack in the system area; CPU 1's from the pool)
        sta     a:PC_ISTACK,x
        lda     #OS_KSTACK_TOP         ; (oodos issue 251) its idle context's stack: the boot's
        sta     a:PC_IDLE_TOP,x
        lda     #0
        jsr     pc_fill                ; its number, lock values and run queues
        A8
        lda     #1                     ; ((2.14, oodos issue 186) this CPU, the boot's: brought up)
        sta     f:k_ncpus
        ldx     #0
:       stz     k_procs,x
        inx
        cpx     #K_PROCS * PR_SIZE
        bcc     :-
        lda     #OWN_KERNEL            ; (P2) its kernel stack: its only stack, private
        ldx     #K_KSTK_PAGES
        jsr     b0_alloc_priv
        bcc     :+
        rts
:       A16
        stx     k_procs + PR_KSTK
        stx     k_procs + PR_STACK
        lda     #K_GUARD               ;   its guard
        sta     f:$000000,x            ;   (in bank 0)
        lda     #K_KSTK_SIZE
        sta     k_procs + PR_STKSZ
        lda     #PR_SIZE
        sta     k_procs + PR_LEN
        lda     #.loword(k_procs)      ; ((2.17) its own leader)
        sta     k_procs + PR_LEAD
        lda     #OS_DP
        sta     k_procs + PR_DP
        lda     #.loword(k_main)       ; (P2) its thread's start
        sta     k_procs + PR_ENTRY
        lda     #.loword(k_procs)
        ldx     #2 * K_TERMS - 2
:       sta     k_fg,x                 ; (P3) the foreground: OODOS's own until it starts the shell ((2.13) each
        dex                            ;   terminal's)
        dex
        bpl     :-
        sta     k_fgv                  ; ((2.13, oodos issue 158) the shown terminal's, terminal 0's)
        sta     K_CUR                  ; the running process while the boot runs (P2: at its end the boot becomes
        A8                             ;   the idle context, which switches to the kernel's thread: boot.s)
        lda     #^k_main
        sta     k_procs + PR_ENTRY + 2
        lda     #$FF
        sta     k_procs + PR_CPU       ; (P2) not on a CPU until the switch puts it there
        lda     K_CPUN
        sta     k_procs + PR_AFFIN     ;   which prefers this one
        lda     #OWN_KERNEL
        sta     k_procs + PR_ID
        lda     #PS_RUNNING
        sta     k_procs + PR_STATE
        lda     #PF_KERNEL | PF_FG
        sta     k_procs + PR_FLAGS
        ldx     #0
:       lda     f:s_name,x
        sta     k_procs + PR_NAME,x
        beq     :+
        inx
        bra     :-
:       clc
        rts

; pc_fill: (oodos issue 251) the record at X (this bank) filled for CPU A (16 bits, 0 or 1): its number, its lock
; values (PC_LOCKV, PC_LOCKB), no interrupt-safe lock held (PC_ILKN) and its run queues (PC_RQ, PC_RQO). A16 XY16.
; X kept; A and Y changed.
pc_fill:
        .a16
        .i16
        sta     a:PC_ID,x              ; (and the reserved byte above it, 0)
        tay
        asl     a
        asl     a                      ; (RQ_SIZE 4)
        sta     a:PC_RQ,x
        eor     #RQ_SIZE
        sta     a:PC_RQO,x
        stz     a:PC_ILKN,x
        lda     #1
        cpy     #0
        beq     :+
        asl     a
:       ora     #>K_LOCKED             ; $80 and 1 << its number: the take's
        sta     a:PC_LOCKV,x
        and     #$0003
        sta     a:PC_LOCKB,x
        xba
        ora     a:PC_LOCKB,x           ; its bit in both bytes
        sta     a:PC_LOCKB,x
        rts
        .assert RQ_SIZE = 4 && K_CPUS = 2, error, "pc_fill: two CPUs, a run queue 4 bytes"

; cpu1_init: (oodos issue 251) CPU 1's record, at its real address (k_cpu1: CPU 0's cycles are never moved), made
; for its start (oodos issue 252, K2): its number, lock values and run queues, and from the pool its interrupt stack
; (K_ISTK1_PAGES, private: only CPU 1 uses it) and its idle context's stack (a page). Carry set: no pool for them
; (any taken freed again). CPU 0, the kernel lock held, CPU 1 stopped. A8 XY16; A, X and Y changed.
K_ISTK1_PAGES   = 4                    ; CPU 1's interrupt stack: 1 KB (CPU 0's, the system area's, is 896 bytes)
cpu1_init:
        .a8
        .i16
        lda     #OWN_KERNEL
        ldx     #K_ISTK1_PAGES
        jsr     b0_alloc_priv
        bcs     @ret
        A16
        txa
        clc
        adc     #K_ISTK1_PAGES * $100 - 1
        sta     k_cpu1 + PC_ISTACK
        A8
        lda     #OWN_KERNEL
        ldx     #1
        jsr     b0_alloc_priv
        bcc     :+
        A16
        lda     k_cpu1 + PC_ISTACK     ; no page for the idle stack: the interrupt stack given back
        sec
        sbc     #K_ISTK1_PAGES * $100 - 1
        tax
        A8
        lda     #OWN_KERNEL
        jsr     b0_free
        sec
        rts
:       A16
        txa
        clc
        adc     #$100 - 1
        sta     k_cpu1 + PC_IDLE_TOP
        ldx     #.loword(k_cpu1)
        lda     #1
        jsr     pc_fill
        stz     k_cpu1 + PC_CUR        ; (idle until its idle context takes a process)
        stz     k_cpu1 + PC_PROG
        stz     k_cpu1 + PC_RESCHED    ; (and PC_BRK)
        A8
        clc
@ret:   rts

; cpu1_free: (oodos issue 252) cpu1_init's stacks given back (CPU 1 not fitted: smp.s's cpu1_start). A8 XY16; A, X
; and Y changed.
cpu1_free:
        .a8
        .i16
        A16
        lda     k_cpu1 + PC_ISTACK
        sec
        sbc     #K_ISTK1_PAGES * $100 - 1
        tax
        A8
        lda     #OWN_KERNEL
        jsr     b0_free
        A16
        lda     k_cpu1 + PC_IDLE_TOP
        sec
        sbc     #$100 - 1
        tax
        stz     k_cpu1 + PC_ISTACK
        stz     k_cpu1 + PC_IDLE_TOP
        A8
        lda     #OWN_KERNEL
        jmp     b0_free

; (oodos issue 252) smp.s's ways into bank 1's routines, by JSL: each as its routine's comment says.
k_c1init_l:
        jsr     cpu1_init
        rtl
k_c1free_l:
        jsr     cpu1_free
        rtl
k_irqreg_l:
        jsr     irq_register
        rtl
k_irqrem_l:
        jsr     irq_remove
        rtl
k_ready_l:
        jsr     k_ready                ; (A16 XY16, as k_ready's)
        rtl
k_msread_l:
        jsr     k_ms_read
        rtl

; --- (oodos issue 251) the interrupt-safe locks' helpers, while a second CPU runs ---------------------------------
; ilt_name takes lock name for this CPU (or nests in it), ilu_name drops it a level, ilf_name lets go of it whole
; (the scheduler's alone: at a resume or a switch) and checks this CPU holds no other. JSL'd by kernel.inc's macros
; with interrupts off: any widths, any data bank and direct page; registers, widths and flags kept. Each stub keeps
; P, A and D, and points D at the lock. (Review RK1-6) In bank 2: they are reached only by JSL.
        .segment "FARCODE"
.macro ILK_STUB kind, name, body
.ident(.concat(kind, .string(name))):
        php
        rep     #$30
        pha
        phd
        pea     .loword(OS_ILK) + 4 * .ident(.concat("ILK_", .string(name)))
        pld
        jmp     body
.endmacro
.macro ILK_PAIR name
        ILK_STUB "ilt_", name, ilk_take
        ILK_STUB "ilu_", name, ilk_drop
.endmacro
        ILK_PAIR irq
        ILK_PAIR kbd
        ILK_PAIR input
        ILK_PAIR time
        ILK_PAIR rtc
        ILK_PAIR sd
        ILK_PAIR sound
        ILK_PAIR serial
        ILK_PAIR com1
        ILK_PAIR dma
        ILK_PAIR sched
        ILK_STUB "ilf_", sched, ilk_free
        .assert ILK_N * 4 <= $40, error, "proc.s: the locks' words fit OS_ILK's room"

; The helpers' bodies: A16 XY16, D the lock (+0 the holder byte, +1 the lock's byte, +2 the depth); then P, A and D
; put back. (SEP and REP leave Z as it was.)
ilk_take:
        .a16
        .i16
        sep     #$20
        .a8
        lda     $00
        cmp     f:K_LOCKB
        beq     @nest                  ; this CPU's mark: it holds it already, deeper
@try:   lda     f:K_LOCKV
        tsb     $01
        beq     @got                   ; the lock's byte was clear: ours now
@spin:  lda     $01                    ; another CPU's (this one's bit set too now): until its drop clears the word
        bmi     @spin
        bra     @try
@got:   lda     f:K_LOCKB              ; the mark, then this CPU's bit out of the lock's byte
        sta     $00
        trb     $01
        rep     #$20
        .a16
        lda     f:K_ILKN               ; one more held
        inc     a
        sta     f:K_ILKN
@nest:  rep     #$20
        inc     $02
ilk_ret:
        pld
        pla
        plp
        rtl
ilk_drop:
        .a16
        .i16
        sep     #$20
        .a8
        lda     $00
        cmp     f:K_LOCKB
        rep     #$20
        .a16
        bne     ilk_ret                ; not this CPU's (let go of whole at a switch): nothing
        dec     $02
        bne     ilk_ret
        stz     $00                    ; the last level: free
        lda     f:K_ILKN               ; one fewer held
        dec     a
        sta     f:K_ILKN
        bra     ilk_ret
ilk_free:
        .a16
        .i16
        sep     #$20
        .a8
        lda     $00
        cmp     f:K_LOCKB
        rep     #$20
        .a16
        bne     @look
        stz     $02
        stz     $00
        lda     f:K_ILKN
        dec     a
        sta     f:K_ILKN
@look:  lda     f:K_ILKN               ; (review RK1-2) none held now: else a drop lost, the fault at this JSL
        beq     ilk_ret
        pld
        pla
        plp
        jml     k_ilkheld

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_name:         .byte   "OODOS", 0
        .assert * - s_name <= 16, error, "proc_init: the name is PR_NAME's 16 bytes at most"

