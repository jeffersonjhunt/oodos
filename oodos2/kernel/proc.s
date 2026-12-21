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
; (P1: hw/future/sched.md, section 3) k_cpu: a record for each CPU (kernel.inc's PC_ names), CPU 0's the only one,
; found by kernel.inc's KCPU. proc_init fills its number and its interrupt stack's top, which the dispatcher reads.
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
k_cpu:          .res    PC_CUR         ; (P1) the per-CPU records: CPU 0's (BSS: zeroed at the start)
k_cur:          .res    2              ; (P2) its PC_CUR, labelled
                .res    PC_PROG - PC_CUR - 2
k_prog:         .res    2              ; (P2) its PC_PROG, labelled
                .res    PC_SIZE - PC_PROG - 2
        .assert k_cur - k_cpu = PC_CUR && k_prog - k_cpu = PC_PROG, error, "proc.s: k_cur and k_prog in CPU 0's record"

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
        KCPU
        A16
        lda     #OS_ISTACK_TOP         ; (one CPU: the interrupt stack in the system area; a second's from the pool)
        sta     a:PC_ISTACK,x
        A8
        lda     #K_CPU
        sta     a:PC_ID,x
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
        lda     #K_CPU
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

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_name:         .byte   "OODOS", 0
        .assert * - s_name <= 16, error, "proc_init: the name is PR_NAME's 16 bytes at most"

