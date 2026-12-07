; oscall-vbcc.s: os_call, the one routine of OODOS 2.x's C wrappers in assembly (stage S4; os.h; vasm, oldstyle,
; -816), vbcc's (Makefile.vbcc), kept until DS5 (hw/future/d2-switch.md); oscall.s is oocc's, the same routine.
;
; unsigned os_call(unsigned fn, unsigned a, unsigned y, struct os_regs *r)
;
; vbcc's convention (D2, hw/future/s1-toolchain.md): fn in A; a, y and r on the stack after the JSL's 3 bytes (a at
; 4,s, y at 6,s, r's 4 bytes at 8,s); the result in A; r0-r15 the callee's to use. OS_CALL's (D1): the function in
; X, A and Y as given; back with carry clear and A (and X), or carry set and the error in A. So: 0, *r filled (if r
; isn't 0), or the error.

OS_CALL = $00F800

; The pseudo-registers are crt0.s's, in the direct page: said so here, as vbcc says it in its own output, or vasm
; takes them for absolute addresses in the data bank (as S4's os_call did, unseen until S6: hw/future/s6-oofs.md).
        zpage   r0,r1,r2,r3

        section "text","acrx"
        a16
        x16
        global  _os_call
_os_call:
        tax                             ; the function
        lda     6,s
        tay                             ; Y: a pointer's bank
        lda     4,s                     ; A
        jsl     >OS_CALL
        bcs     .err
        sta     r2                      ; the result: A, X
        stx     r3
        lda     8,s
        sta     r0
        lda     10,s
        sta     r1                      ; r: the caller's struct, 24 bits through r0
        ora     r0
        beq     .ok
        lda     r2
        sta     [r0]
        ldy     #2
        lda     r3
        sta     [r0],y
.ok:    lda     #0
.err:   rtl
