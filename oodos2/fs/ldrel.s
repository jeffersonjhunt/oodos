; ldrel.s: the loader's relocations applied (ca65; ld.c's relocate, the .816 format: the OODOS 2.x Programmer's Guide,
; chapter 6). A large program has thousands.
        .setcpu "65816"
        .import _rl_nseg, _rl_lo, _rl_bank, _rl_fit, _rl_last1, _rl_last3
        .export _ld_apply

; oocc's scratch at D (its spec/abi-65816.md, section 5): the whole of what this uses
rel     = $00                           ; r0: the relocation at hand
at      = $04                           ; r1: the address it changes
off     = $08                           ; r2: its offset in its segment,
what    = $0A                           ;   its segment (low byte), its kind and target (bits 15-14 and 13-8)
count   = $0C                           ; r3: the relocations left

        .segment "CODE2"
        .a16
        .i16

; unsigned ld_apply(const uint8_t *p, uint16_t n): n (1 or more) relocations at p (in A/X), within a bank: each
; checked, then applied. A 0, or 1 at the first that is bad, with those before it applied. DBR is the data bank, the
; tables ld.c's. A segment is within one bank, so an address in it carries into none.
bad:    lda     #1
        rtl
_ld_apply:
        sta     rel
        stx     rel + 2
        lda     4,s
        sta     count
next:   lda     [rel]
        sta     off
        ldy     #2
        lda     [rel],y
        sta     what
        and     #$00FF                  ; X its segment, Y its target (x 2)
        cmp     a:.loword(_rl_nseg)
        bcs     bad
        asl     a
        tax
        lda     what
        xba
        and     #$003F
        cmp     a:.loword(_rl_nseg)
        bcs     bad
        asl     a
        tay
        lda     a:.loword(_rl_fit),x
        beq     bad                     ; no bytes there
        lda     a:.loword(_rl_lo),x
        clc
        adc     off
        sta     at
        lda     a:.loword(_rl_bank),x
        sta     at + 2
        bit     what                    ; N and V: the kind's two bits
        bmi     @bl
        bvc     bad                     ; 0: none
        lda     a:.loword(_rl_last1),x  ; 1, XR_HIGH
        cmp     off
        bcc     bad
        sep     #$20
        .a8
        lda     a:.loword(_rl_lo) + 1,y
@byte:  clc
        adc     [at]
        sta     [at]
        rep     #$20
        .a16
@done:  lda     rel
        clc
        adc     #4
        sta     rel
        dec     count
        bne     next
        lda     #0
        rtl
@bl:    bvs     @long
        lda     a:.loword(_rl_last1),x  ; 2, XR_BANK
        cmp     off
        bcc     bad2
        sep     #$20
        .a8
        lda     a:.loword(_rl_bank),y
        bra     @byte
        .a16
@long:  lda     a:.loword(_rl_fit),x    ; 3, XR_LONG
        cmp     #2
        bcc     bad2
        lda     a:.loword(_rl_last3),x
        cmp     off
        bcc     bad2
        lda     [at]
        clc
        adc     a:.loword(_rl_lo),y
        sta     [at]
        inc     at                      ; (the carry kept)
        inc     at
        sep     #$20
        .a8
        lda     [at]
        adc     a:.loword(_rl_bank),y
        sta     [at]
        rep     #$20
        .a16
        bra     @done
bad2:   lda     #1
        rtl
