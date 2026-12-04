; dpfix.s: memcpy and ___fmvn for OODOS's C, in place of vbcc's libvc's (stage S6; vasm, oldstyle, -816;
; hw/future/s6-oofs.md, "vbcc's library and the direct page").
;
; libvc's memcpy and ___fmvn (the helper vbcc calls for a structure's copy) each put an address in the direct page
; and then jump through it by JML [abs], which reads it in bank 0 at the address it has in the direct page as linked:
; right only when D is 0. OODOS's C never runs with D 0 (a program's direct page is its own, OOFS.BIN's the kernel's
; pool page), so each jumped to whatever bank 0 held there. dpcall.py mends the compiler's own calls through a
; pointer in the same way; these two are in the library, already assembled, so they are written again here and
; linked before libvc, which then isn't asked for them. libvc's other routines OODOS links (memmove, memset,
; memcmp, the multiplies and divides) reach the direct page through D and are kept.
;
; Both are reentrant enough for OODOS: one CPU, and neither is called from an interrupt handler.

        zpage   r30                     ; (crt0.s's or head.s's, in the direct page: not an absolute address)

        section "text","acrx"
        a16
        x16

; void *memcpy(void *dst, const void *src, size_t n): dst in A/X, src at 4,s (4 bytes), n at 8,s; back dst in
; A/X. By MVN, its two banks written into the instruction (this code is in RAM). Y not kept; the data bank kept.
        global  _memcpy
_memcpy:
        pha                             ; dst (now: dst at 3,s, its bank at 1,s; src at 8,s, 10,s; n at 12,s)
        phx
        sep     #$20
        txa
        sta     >mc_op+1                ; MVN's first operand: the destination's bank
        lda     10,s
        sta     >mc_op+2                ; its second: the source's
        rep     #$20
        lda     12,s
        beq     mc_done
        lda     3,s
        tay                             ; Y the destination
        lda     8,s
        tax                             ; X the source
        lda     12,s
        dec     a                       ; A the count less 1
        phb
mc_op:  byte    $54,0,0                 ; MVN (destination bank, source bank): patched above
        plb
mc_done: plx
        pla
        rtl

; ___fmvn: vbcc's structure copy. Its caller has put an MVN and an RTL on its stack and set A, X and Y for it; this
; runs that code, in bank 0 at S + 7 as it finds S, with A as it came, and returns with A and the data bank as they
; were. The jump is JML [abs] through a pointer in the direct page, its operand patched to where D has the
; pointer (D + $3C, r30, as libvc's has it) instead of the link address.
        global  ___fmvn
___fmvn:
        pha
        phb
        tsc
        clc
        adc     #7
        sta     r30                     ; the code's address (S + 7), bank 0 (r30: the direct page's $3C)
        stz     r30+2
        tdc
        clc
        adc     #$3C
        sta     >fm_op+1                ; JML [D + $3C]
        jsl     >fm_go
        plb
        pla
        rtl
fm_go:  lda     5,s                     ; A as the caller gave it
fm_op:  byte    $DC,0,0                 ; JML [abs]: patched above
