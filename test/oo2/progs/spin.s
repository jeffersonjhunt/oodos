; spin.s: (P3, hw/future/sched.md's tests) SPIN.816, a hung program: it says "spin: going" and then runs BRA * for
; ever, with interrupts on, making no call. Only the tick's preemption gives the CPU to anything else while it runs,
; and only PROC_KILL, PROC_KILLTREE or Break (if it is the foreground) ends it. (oodos issue 252, review R259-1)
; SPIN i spins with interrupts off (SEI): nothing preempts it, and on the dual-816 card's CPU 1 no IPI reaches it.

        .p816
        .smart  off
        .include "os.inc"
        .export start

        .zeropage
args:   .res    4                      ; its command line: a 24-bit pointer (+3 0)

        .segment "CODE"
; Entered by RTL: A, X and Y 16 bits, X/Y its command line, D a direct page of its own, the data bank its own.
start:
        .a16
        .i16
        stx     args
        sty     args + 2
        lda     #.loword(s_going)
        ldx     #CON_WRITE
        ldy     #^s_going
        jsl     OS_CALL
        sep     #$20
        .a8
        lda     [args]
        rep     #$20
        .a16
        and     #$00FF
        ora     #$0020                 ; (either case)
        cmp     #'i'
        bne     spin
        sei
spin:   bra     spin

        .segment "RODATA"
s_going:        .byte   "spin: going", $0D, $0A, 0
