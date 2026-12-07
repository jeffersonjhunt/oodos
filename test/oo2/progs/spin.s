; spin.s: (P3, hw/future/sched.md's tests) SPIN.816, a hung program: it says "spin: going" and then runs BRA * for
; ever, with interrupts on, making no call. Only the tick's preemption gives the CPU to anything else while it runs,
; and only PROC_KILL, PROC_KILLTREE or Break (if it is the foreground) ends it.

        .p816
        .smart  off
        .include "os.inc"
        .export start

        .segment "CODE"
; Entered by RTL: A, X and Y 16 bits, the data bank its own.
start:
        .a16
        .i16
        lda     #.loword(s_going)
        ldx     #CON_WRITE
        ldy     #^s_going
        jsl     OS_CALL
spin:   bra     spin

        .segment "RODATA"
s_going:        .byte   "spin: going", $0D, $0A, 0
