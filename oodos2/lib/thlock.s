; thlock.s (ca65): (OODOS 2.17, oodos issue 264, step T3) the threads' locks in the program's own code, for programs
; built by oocc's large model (os.h; the oocs wiki's "OODOS threads and OOGS jobs", sections 4 and 6), in os.lib
; beside oscall.s. Assembly, so that they can use the card's locked TSB, TRB and DEC (8 bits only); no system call
; unless a thread must sleep (TH_WAIT, by os.c's osl_lockw) or one waits (TH_WAKE). An object of its own, apart from
; oscall.s's os_call, so that a program that takes no lock links none of it.
;
; void th_lock(struct th_lock *l)               unsigned th_trylock(struct th_lock *l)
; void th_unlock(struct th_lock *l)             unsigned th_claim(volatile unsigned char *flag)
; unsigned th_count_down(volatile unsigned char *n)
;
; The lock's byte: bit 0 held, bit 1 a thread may wait (section 4). Take: TSB of bit 0. Drop: TRB of bit 0, then if
; bit 1 was set, its TRB and a TH_WAKE of one. th_claim: TSB of bit 7. th_count_down: DEC.
;
; oocc's convention (its spec/abi-65816.md, sections 3 to 5 and 9): the pointer in A (low) and X (its bank); the
; result in A; DBR the data bank and D the program's direct page, both kept; r0 and r1 (at D) the callee's to use.
; TSB and TRB have neither a long nor an indexed mode, so the byte is reached by absolute address through the data
; bank: the instruction (its opcode, the address's two bytes, then RTL) is put on the caller's stack, in bank 0, and
; run there with DBR the byte's bank (tl_rmw). A stack is the thread's own, so no other thread sees the copy.

        .setcpu "65816"
        .import __oocc_model_large      ; (the large model's: spec 9.1)
        .import _osl_lockw, _th_wake     ; (os.c) the waits

r0      = $00                           ; oocc's pseudo-registers, through D (spec section 5)
r1      = $04

OP_TSB  = $0C                           ; TSB abs
OP_TRB  = $1C                           ; TRB abs
OP_RTL  = $6B

        .segment "CODE"
        .a16
        .i16

; th_trylock: 1 if the lock was taken, else 0 (no wait).
        .export _th_trylock
_th_trylock:
        sta     r0
        stx     r0+2
        ldy     #OP_TSB * $100 + $01
        jsr     tl_rmw
        eor     #1
        rtl

; th_claim: 1 for the one caller that set the flag's bit 7.
        .export _th_claim
_th_claim:
        sta     r0
        stx     r0+2
        ldy     #OP_TSB * $100 + $80
        jsr     tl_rmw
        eor     #1
        rtl

; th_lock: taken at once if it is free; else os.c's osl_lockw spins (on two CPUs) and sleeps.
        .export _th_lock
_th_lock:
        sta     r0
        stx     r0+2
        ldy     #OP_TSB * $100 + $01
        jsr     tl_rmw
        bne     :+
        rtl
:       pea     0                       ; osl_lockw(l, 0, 0): no time limit
        pea     0
        lda     r0
        ldx     r0+2
        jsl     _osl_lockw
        pla
        pla
        rtl

; th_unlock: dropped; one waiter woken if one may wait.
        .export _th_unlock
_th_unlock:
        sta     r0
        stx     r0+2
        ldy     #OP_TRB * $100 + $01
        jsr     tl_rmw
        lda     [r0]
        and     #$0002
        beq     @done
        ldy     #OP_TRB * $100 + $02
        jsr     tl_rmw
        pea     0                       ; th_wake(l, 1, 0)
        pea     0
        pea     1
        lda     r0
        ldx     r0+2
        jsl     _th_wake
        pla
        pla
        pla
@done:  rtl

; osl_tsb(b, mask): (os.c's osl_lockw) the mask's bits set in the byte by the locked TSB: 1 if any was set before.
        .export _osl_tsb
_osl_tsb:
        sta     r0
        stx     r0+2
        lda     4,s
        and     #$00FF
        ora     #OP_TSB * $100
        tay
        jsr     tl_rmw
        rtl

; th_count_down: 1 for the one caller that brought the byte to 0. DEC has an indexed mode: by X through DBR.
        .export _th_count_down
_th_count_down:
        sta     r0
        phb
        sep     #$20
        .a8
        txa
        pha
        plb
        ldx     r0
        dec     a:0,x
        beq     @zero
        lda     #0
        bra     @back
@zero:  lda     #1
@back:  rep     #$20
        .a16
        and     #$00FF
        plb
        rtl

; tl_rmw: the byte at r0 (24 bits) changed by the locked TSB or TRB, Y's high byte the opcode and its low byte the
; mask: the instruction run from the stack, with DBR the byte's bank. A 1 if any of the mask's bits was set before,
; else 0, and Z as A. X changed; Y and r0 kept; r1 changed.
tl_rmw:
        .a16
        phb
        sep     #$20
        .a8
        lda     r0+2
        pha
        plb
        rep     #$20
        .a16
        lda     r0+1                    ; the code, its last bytes first: the address's high byte, RTL
        and     #$00FF
        ora     #OP_RTL * $100
        pha
        lda     r0                      ; then the opcode and the address's low byte
        xba
        and     #$FF00
        sta     r1
        tya
        xba
        and     #$00FF
        ora     r1
        pha
        phk                             ; the code's RTL comes back to @back
        per     @back - 1
        sep     #$20
        .a8
        lda     #0                      ; and this RTL goes to the code, in bank 0: its address less 1
        pha
        rep     #$20
        .a16
        tsc
        clc
        adc     #4
        pha
        sep     #$20
        .a8
        tya                             ; A: the mask
        rtl
@back:  beq     @clr                    ; (Z: TSB's or TRB's, the byte AND the mask before)
        lda     #1
        bra     :+
@clr:   lda     #0
:       rep     #$20
        .a16
        and     #$00FF
        plx                             ; the code taken off the stack
        plx
        plb
        tax                             ; (Z as A)
        rts
