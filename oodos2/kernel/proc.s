; proc.s: the process record (stage S3; D1, D3, D8: hw/future/s3-irq-mem.md, "The process record").
;
; D8 has OODOS 2.0 single-tasking, built so that background helpers are an addition: a record for each process
; from the first stage, holding its owner ID (what its memory, and later its handles, are tagged with), its own bank
; 0 stack and direct page, and its current volume and folder; system calls made on behalf of the current one. The
; layout is kernel.inc's PR_ names, PR_SIZE bytes, its length first so that it grows only at its end.
;
; k_procs holds K_PROCS records; k_cur is the running one's address (in bank 1). At S3 one process runs, the kernel
; itself: proc_init makes its record at boot, ID OWN_KERNEL, with its stack (S4: the pool's pages boot.s took for it,
; k_kstk and k_kstksz) and its direct page OS_DP. S4's OS_CALL saves a caller's S, D and data bank in the current record (PR_SAVES-PR_SAVEB);
; S7's loader makes a program's record, and its end frees what its ID holds (k_owner_free).
;
; (P1: hw/future/sched.md, section 3) k_cpu: a record for each CPU (kernel.inc's PC_ names), CPU 0's the only one,
; found by kernel.inc's KCPU. proc_init fills its number and its interrupt stack's top, which the dispatcher reads.

        .include "kernel.inc"

        .bss
k_procs:        .res    K_PROCS * PR_SIZE
k_cur:          .res    2              ; the running process's record
k_kstk:         .res    2              ; the kernel's stack: its lowest address (boot.s sets it before proc_init)
k_kstksz:       .res    2              ;   and its size
k_cpu:          .res    PC_SIZE        ; (P1) the per-CPU records: CPU 0's (BSS: zeroed at the start)

        .code
        .a8
        .i16

; proc_init: the table empty, then the kernel's record, the running one; (P1) this CPU's record. A and X changed.
proc_init:
        KCPU
        A16
        lda     #OS_ISTACK_TOP         ; (one CPU: the interrupt stack in the system area; a second's from the pool)
        sta     a:PC_ISTACK,x
        A8
        lda     #K_CPU
        sta     a:PC_ID,x
        ldx     #0
:       stz     k_procs,x
        inx
        cpx     #K_PROCS * PR_SIZE
        bcc     :-
        A16
        lda     #PR_SIZE
        sta     k_procs + PR_LEN
        lda     k_kstk
        sta     k_procs + PR_STACK
        lda     k_kstksz
        sta     k_procs + PR_STKSZ
        lda     #OS_DP
        sta     k_procs + PR_DP
        lda     #.loword(start)
        sta     k_procs + PR_ENTRY
        lda     #.loword(k_procs)
        sta     k_cur
        A8
        lda     #^start
        sta     k_procs + PR_ENTRY + 2
        lda     #OWN_KERNEL
        sta     k_procs + PR_ID
        lda     #PS_RUNNING
        sta     k_procs + PR_STATE
        lda     #PF_KERNEL
        sta     k_procs + PR_FLAGS
        ldx     #0
:       lda     s_name,x
        sta     k_procs + PR_NAME,x
        beq     :+
        inx
        bra     :-
:       rts

        .rodata
s_name:         .byte   "OODOS", 0
        .assert * - s_name <= 16, error, "proc_init: the name is PR_NAME's 16 bytes at most"

        .import start
