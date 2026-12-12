; zdef.s: deflate's hot loops, the match search, the chains and the bit writer (zcodec.h's zd_match, zd_insert, zd_bits
; and zd_emit; OODOS 2.8: hw/future/shell-programs.md, section 5), in 65C816 assembly: zcore.c's C on the host, this on
; the OO-2, over the same globals (deflate.c's). Copyright (c) 2026 Jefferson J. Hunt (MIT).
;
;   uint16_t zd_match(uint16_t cur, uint16_t cand, uint16_t best, uint16_t max);
;   uint16_t zd_insert(uint16_t p, uint16_t n);
;   void zd_bits(uint16_t code, uint16_t n);
;   void zd_emit(void);
;
; zd_match: along the chain of positions with cur's hash (zd_prev, by a position's low 13 bits), each candidate's two
; bytes at best - 1 and best compared first (only a match longer than best is wanted), then its first, then the rest up
; to max; the longest kept, its distance in zd_dist. It stops at the window's edge (8 KB), when a distance doesn't grow
; (the chain has gone stale), after zd_chain candidates, or at a match of zd_nice. DBR is the ring's bank meanwhile,
; the ring reached by absolute indexed addressing ($0000 + X or Y, so a match may run round the ring's end), the
; chains by long addressing. zd_insert: each position's three bytes hashed and the position put at the head of its
; hash's chain, the old head kept as the next in it.
;
; The bit writer: up to 15 bits in BB (7 between calls, the first in bit 0), BC of them; a code is added 8 bits or
; fewer at a time, shifted up past those there by a jump into a run of ASLs, and each whole byte goes to zd_out.
;
; oocc's large model (its spec/abi-65816.md, sections 1-6 and 9): the first argument in A, the rest from 4,s. D is
; set to a block of the stack for the variables, D and DBR put back at the end.
        .setcpu "65816"
        .import __oocc_model_large
        .import _zd_win, _zd_head, _zd_prev, _zd_chain, _zd_nice, _zd_dist
        .import _zd_sl, _zd_sd, _zd_ns, _zd_ei, _zd_lcode, _zd_llen, _zd_dcode, _zd_dlen, _zd_lsym, _zd_dsym
        .import _zd_out, _zd_op, _zd_bb, _zd_bc
        .import _z_lbase, _z_lext, _z_dbase, _z_dext
        .export _zd_match, _zd_insert, _zd_bits, _zd_emit

WMASK  = $1FFF          ; ZD_WSIZE - 1
WSIZE  = $2000
HALF   = 2048           ; ZD_OUTBUF / 2

        .segment "CODE"
        .a16
        .i16

; ---- the match search ----

; its frame
CUR   = 1
CAND  = 3
BEST  = 5
MAX   = 7
STEPS = 9
LAST  = 11
DIS   = 13
ENDX  = 15
NICE  = 17
CW    = 19              ; the two bytes at CUR + BEST - 1, which a longer match must have too
MFRAME = 20
; the arguments, from the frame's D: 3 bytes of return, 3 pushed (D and DBR)
A_CAND = MFRAME + 7
A_BEST = MFRAME + 9
A_MAX  = MFRAME + 11

_zd_match:
        phd
        phb
        tax                     ; (cur)
        tsc
        sec
        sbc     #MFRAME
        tcs
        tcd
        stx     z:CUR
        lda     z:A_CAND
        sta     z:CAND
        lda     z:A_BEST
        sta     z:BEST
        lda     z:A_MAX
        sta     z:MAX
        lda     f:_zd_chain
        sta     z:STEPS
        lda     f:_zd_nice
        sta     z:NICE
        stz     z:LAST
        sep     #$20
        .a8
        lda     f:_zd_win+2     ; the ring's bank
        pha
        plb
        rep     #$20
        .a16
        jsr     want
        bra     next
stop:   jmp     done            ; (for the branches below, done being past their reach)

; Each candidate: its distance within the window and growing (else the chain has gone stale), then its two bytes at
; BEST - 1 and BEST against CW's, a word at once (a byte at a time where they would run past the ring's end).
next:   lda     z:CUR
        sec
        sbc     z:CAND
        cmp     z:LAST
        bcc     stop
        beq     stop
        cmp     #WSIZE
        bcs     stop
        sta     z:LAST
        lda     z:CAND          ; (carry clear)
        adc     z:BEST
        tax
        dex
        cpx     #$FFFF
        beq     wrapc
        lda     a:$0000,x
        cmp     z:CW
        bne     skip
        bra     first
wrapc:  sep     #$20            ; (the two bytes on either side of the ring's end)
        .a8
        lda     a:$FFFF
        cmp     z:CW
        bne     skip8
        lda     a:$0000
        cmp     z:CW+1
        bne     skip8
        rep     #$20
        .a16
first:  ldx     z:CAND          ; its first byte, then the rest from the second, up to MAX
        ldy     z:CUR
        sep     #$20
        .a8
        lda     a:$0000,x
        cmp     a:$0000,y
        bne     skip8
        rep     #$20
        .a16
        txa
        clc
        adc     z:MAX
        sta     z:ENDX
        inx
        iny
        sep     #$20
        .a8
more:   cpx     z:ENDX
        beq     long
        lda     a:$0000,x
        cmp     a:$0000,y
        bne     long
        inx
        iny
        bra     more
long:   rep     #$20
        .a16
        txa                     ; its length
        sec
        sbc     z:CAND
        cmp     z:BEST
        beq     skip
        bcc     skip
        sta     z:BEST
        lda     z:LAST
        sta     f:_zd_dist
        lda     z:BEST
        cmp     z:NICE
        bcs     done
        cmp     z:MAX
        bcs     done
        jsr     want
        bra     skip
skip8:  rep     #$20
        .a16
skip:   dec     z:STEPS
        beq     done
        lda     z:CAND
        and     #WMASK
        asl     a
        tax
        lda     f:_zd_prev,x
        sta     z:CAND
        jmp     next

done:   ldy     z:BEST
        tsc
        clc
        adc     #MFRAME
        tcs
        plb
        pld
        tya
        rtl

; want: CW, the bytes at CUR + BEST - 1 and CUR + BEST (a byte at a time: they may be either side of the ring's end).
want:   lda     z:CUR
        clc
        adc     z:BEST
        tax
        dex
        sep     #$20
        .a8
        lda     a:$0000,x
        sta     z:CW
        inx
        lda     a:$0000,x
        sta     z:CW+1
        rep     #$20
        .a16
        rts

; ---- the chains ----

; uint16_t zd_insert(uint16_t p, uint16_t n): the n positions from p (n 1 or more, each with 3 bytes read at it)
; chained under their hashes (b0 << 4 ^ b1 << 2 ^ b2: 12 bits); the position the last was chained to.

P     = 1
N     = 3
H     = 5
OLD   = 7
IFRAME = 8
A_IN  = IFRAME + 7

_zd_insert:
        phd
        phb
        tax
        tsc
        sec
        sbc     #IFRAME
        tcs
        tcd
        stx     z:P
        lda     z:A_IN
        sta     z:N
        sep     #$20
        .a8
        lda     f:_zd_win+2
        pha
        plb
        rep     #$20
        .a16
ins:    ldx     z:P             ; (X steps on round the ring by itself)
        lda     a:$0000,x       ; (a word read, its low byte kept: right at the ring's end too)
        and     #$00FF
        asl     a
        asl     a
        asl     a
        asl     a
        sta     z:H
        inx
        lda     a:$0000,x
        and     #$00FF
        asl     a
        asl     a
        eor     z:H
        sta     z:H
        inx
        lda     a:$0000,x
        and     #$00FF
        eor     z:H
        asl     a
        tax
        lda     f:_zd_head,x
        sta     z:OLD
        lda     z:P
        sta     f:_zd_head,x
        and     #WMASK
        asl     a
        tax
        lda     z:OLD
        sta     f:_zd_prev,x
        inc     z:P
        dec     z:N
        bne     ins
        tay
        tsc
        clc
        adc     #IFRAME
        tcs
        plb
        pld
        tya
        rtl

; ---- the bit writer ----

; its frame
BB    = 1
BC    = 3
OP    = 5
V     = 7               ; a code being put
K     = 9               ;   its bits
I     = 11              ; zd_emit's symbol
L     = 13              ;   its length less 3, or its literal
DD    = 15              ;   its distance
C     = 17              ;   a code's index
BFRAME = 18
A_N   = BFRAME + 7      ; zd_bits's n

; open: the frame made and the writer's state in it. close: put back.
.macro open
        phd
        phb
        tax
        tsc
        sec
        sbc     #BFRAME
        tcs
        tcd
        stx     z:V
        lda     f:_zd_bb
        sta     z:BB
        lda     f:_zd_bc
        sta     z:BC
        lda     f:_zd_op
        sta     z:OP
.endmacro

.macro close
        lda     z:BB
        sta     f:_zd_bb
        lda     #0
        sta     f:_zd_bb+2
        lda     z:BC
        sta     f:_zd_bc
        lda     z:OP
        sta     f:_zd_op
        tsc
        clc
        adc     #BFRAME
        tcs
        plb
        pld
        rtl
.endmacro

_zd_bits:
        open
        lda     z:A_N
        sta     z:K
        jsr     put
        close

; put: V's low K bits (0-16) out. put8: V's low K bits (0-8; V no wider).
put:    lda     z:K
        cmp     #9
        bcc     put8
        lda     z:V             ; more than 8: the low 8, then the rest
        pha
        and     #$00FF
        sta     z:V
        lda     z:K
        sec
        sbc     #8
        pha
        lda     #8
        sta     z:K
        jsr     put8
        pla
        sta     z:K
        pla
        xba
        and     #$00FF
        sta     z:V
put8:   lda     z:BC
        asl     a
        tax
        lda     z:V
        jsr     (shl,x)
        ora     z:BB
        sta     z:BB
        lda     z:BC
        clc
        adc     z:K
        sta     z:BC
        cmp     #8
        bcc     :+
        sbc     #8              ; (carry set) a whole byte out
        sta     z:BC
        ldx     z:OP
        sep     #$20
        .a8
        lda     z:BB
        sta     f:_zd_out,x
        rep     #$20
        .a16
        inx
        stx     z:OP
        lda     z:BB
        xba
        and     #$00FF
        sta     z:BB
:       rts

_zd_emit:
        open
        lda     f:_zd_ei
        sta     z:I
sym:    lda     z:I
        cmp     f:_zd_ns
        bcc     :+
        jmp     end
:       lda     z:OP
        cmp     #HALF
        bcc     :+
        jmp     end
:       ldx     z:I
        lda     f:_zd_sl,x
        and     #$00FF
        sta     z:L
        txa
        asl     a
        tax
        lda     f:_zd_sd,x
        sta     z:DD
        bne     match
        lda     z:L             ; a literal
        asl     a
        tax
        lda     f:_zd_lcode,x
        sta     z:V
        ldx     z:L
        lda     f:_zd_llen,x
        and     #$00FF
        sta     z:K
        jsr     put
        inc     z:I
        bra     sym
match:  ldx     z:L             ; the length's code, then its extra bits
        lda     f:_zd_lsym,x
        and     #$00FF
        sta     z:C
        clc
        adc     #257
        tax
        lda     f:_zd_llen,x
        and     #$00FF
        sta     z:K
        txa
        asl     a
        tax
        lda     f:_zd_lcode,x
        sta     z:V
        jsr     put
        ldx     z:C
        lda     f:_z_lext,x
        and     #$00FF
        beq     :+
        sta     z:K
        txa
        asl     a
        tax
        lda     z:L
        clc
        adc     #3
        sec
        sbc     f:_z_lbase,x
        sta     z:V
        jsr     put
:       lda     z:DD            ; the distance's code: by d - 1, below 256 at once, else by (d - 1) >> 7
        dec     a
        cmp     #256
        bcc     :+
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        clc
        adc     #256
:       tax
        lda     f:_zd_dsym,x
        and     #$00FF
        sta     z:C
        tax
        lda     f:_zd_dlen,x
        and     #$00FF
        sta     z:K
        txa
        asl     a
        tax
        lda     f:_zd_dcode,x
        sta     z:V
        jsr     put
        ldx     z:C             ; its extra bits
        lda     f:_z_dext,x
        and     #$00FF
        beq     :+
        sta     z:K
        txa
        asl     a
        tax
        lda     z:DD
        sec
        sbc     f:_z_dbase,x
        sta     z:V
        jsr     put
:       inc     z:I
        jmp     sym
end:    lda     z:I
        sta     f:_zd_ei
        close

; shl: A shifted up by X / 2 places (0-8), by jsr (shl,x) from this bank.
shl:    .addr   s0, s1, s2, s3, s4, s5, s6, s7, s8
s8:     asl     a
s7:     asl     a
s6:     asl     a
s5:     asl     a
s4:     asl     a
s3:     asl     a
s2:     asl     a
s1:     asl     a
s0:     rts
