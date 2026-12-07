; oscall.s (oocc's, ca65): os_call, the one routine of OODOS 2.x's C wrappers in assembly, for programs built by
; oocc's large model (hw/future/d2-switch.md, stages DS1 and DS3; os.h), in os.lib with os.c (Makefile).
; oscall-vbcc.s is vbcc's, the same routine, kept until DS5.
;
; unsigned os_call(unsigned fn, unsigned a, unsigned y, struct os_regs *r)
;
; oocc's convention (its spec/abi-65816.md, sections 3-5 and 9): fn in A; a, y and r on the stack after the JSL's 3
; bytes (a at 4,s, y at 6,s, r's 4 bytes at 8,s, the caller's to pop); the result in A; DBR the data bank and D the
; program's direct page, both kept; r0-r3 (4 bytes each, at D) the callee's to use. OS_CALL's (D1): the function in
; X, A and Y as given; back with carry clear and A (and X), or carry set and the error in A, D and DBR kept. So: 0,
; *r filled (if r isn't 0), or the error.

        .setcpu "65816"
        .import __oocc_model_large      ; (the large model's: spec 9.1)

OS_CALL = $00F800
r0      = $00                           ; oocc's pseudo-registers, through D (spec section 5)
r1      = $04

        .segment "CODE"
        .a16
        .i16
        .export _os_call
_os_call:
        tax                             ; the function
        lda     6,s
        tay                             ; Y: a pointer's bank
        lda     4,s                     ; A
        jsl     OS_CALL
        bcs     @err
        sta     r1                      ; the result: A, X
        stx     r1+2
        lda     8,s
        sta     r0
        lda     10,s
        sta     r0+2                    ; r: the caller's struct, 24 bits through r0
        ora     r0
        beq     @ok
        lda     r1
        sta     [r0]
        ldy     #2
        lda     r1+2
        sta     [r0],y
@ok:    lda     #0
@err:   rtl
