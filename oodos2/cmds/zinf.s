; zinf.s: inflate's hot loop, a block's codes (zcodec.h's zi_codes; OODOS 2.8: hw/future/shell-programs.md, section
; 5), in 65C816 assembly: zcore.c's C on the host, this on the OO-2, over the same globals (inflate.c's). Copyright (c)
; 2026 Jefferson J. Hunt (MIT).
;
;   unsigned zi_codes(void);    ZC_END (the block's end), ZC_INPUT (zi_ip reached zi_lim), ZC_FLUSH (32 KB not yet
;                               written out), ZC_BAD (a code no table has, or a distance before the start)
;
; Each symbol: its code's next 9 bits index its table (symbol | length << 9), or a longer code is read a bit at a time
; against each length's limit; a literal is stored in the window, a length and its distance (each with its extra
; bits) copied from back in it by MVN. The window is a whole bank, so a position is 16 bits and wraps round it by
; itself: MVN's X and Y wrap the same way. DBR is the window's bank meanwhile, the window reached by absolute indexed
; addressing ($0000 + X or Y, never past the bank); the tables and the input are reached by long addressing.
;
; The bit buffer: up to 16 bits in BB, the first in bit 0, BC of them; a byte is added above them while fewer than
; wanted, shifted up by a jump into a run of ASLs (shl), and bits are taken off by a jump into a run of LSRs (shr).
; At most 9 bits are wanted at once (a table's index), so a byte is never shifted past bit 15.
;
; MVN takes its banks in its own bytes, so they are written there (the window's bank, both) at each call: the only
; code here that changes code. The frame: D is set to a block of the stack for this routine's variables (spec,
; section 5: r0-r3 alone would not hold them), D and DBR put back at the end.
        .setcpu "65816"
        .import __oocc_model_large
        .import _zi_lh, _zi_dh, _zi_in, _zi_ip, _zi_lim, _zi_bb, _zi_bc, _zi_win, _zi_wp, _zi_fp, _zi_full
        .import _z_lbase, _z_lext, _z_dbase, _z_dext
        .export _zi_codes

; struct zhuff's fields
H_TAB = 0
H_LIM = 1024
H_DLT = 1056
H_SYM = 1088

; the frame, at D (1 on: D is S, whose own byte is free)
BB   = 1        ; the bits
BC   = 3        ; how many
IP   = 5        ; zi_ip
WP   = 7        ; zi_wp
LIM  = 9        ; zi_lim
FP   = 11       ; zi_fp
FULL = 13       ; zi_full
E    = 15       ; a table entry
LEN  = 17       ; a match's length
DIST = 19       ; its distance
T    = 21       ; scratch
CODE = 23       ; a long code, read so far
N    = 25       ; its length so far; bits wanted
INP  = 27       ; a long pointer to zi_in (3 bytes, and 1)
RET  = 31       ; the result
FRAME = 32

        .segment "CODE"
        .a16
        .i16

; addbyte: zi_in's next byte added above the BC bits in BB (BC 0-8), BC += 8.
.macro addbyte
        lda     z:BC
        asl     a
        tax
        ldy     z:IP
        lda     [INP],y
        and     #$00FF
        jsr     (shl,x)
        ora     z:BB
        sta     z:BB
        iny
        sty     z:IP
        lda     z:BC
        clc
        adc     #8
        sta     z:BC
.endmacro

; drop: A (1-16) bits taken off BB.
.macro drop
        .local x1
        sta     z:T
        asl     a
        tax
        lda     z:BB
        jsr     (shr,x)
        sta     z:BB
        lda     z:BC
        sec
        sbc     z:T
        sta     z:BC
.endmacro

; decode: the next symbol of the code at h, into A (or to bad).
.macro decode h
        .local need, have, slow, next, found, got, more
need:   lda     z:BC
        cmp     #9
        bcs     have
        addbyte
        bra     need
have:   lda     z:BB
        and     #$01FF
        asl     a
        tax
        lda     f:h+H_TAB,x
        sta     z:E
        xba
        lsr     a
        and     #$000F          ; its length
        beq     slow
        drop
        lda     z:E
        and     #$01FF
        bra     got
slow:   stz     z:CODE          ; a code longer than 9 bits: a bit at a time
        lda     #1
        sta     z:N
next:   lda     z:BC
        bne     more
        addbyte
more:   lsr     z:BB            ; the next bit, into carry
        dec     z:BC
        rol     z:CODE
        lda     z:N
        asl     a
        tax
        lda     z:CODE
        cmp     f:h+H_LIM,x
        bcc     found
        inc     z:N
        lda     z:N
        cmp     #16
        bcc     next
        jmp     bad
found:  clc
        adc     f:h+H_DLT,x
        asl     a
        tax
        lda     f:h+H_SYM,x
got:
.endmacro

; extra: A (0-8) more bits, their value in A.
.macro extra
        .local have, none, done
        sta     z:N
        cmp     #0
        beq     none
        lda     z:BC
        cmp     z:N
        bcs     have
        addbyte
have:   lda     z:N
        asl     a
        tax
        lda     z:BB
        and     f:mask,x
        pha
        lda     z:N
        drop
        pla
        bra     done
none:   lda     #0
done:
.endmacro

_zi_codes:
        phd
        phb
        tsc
        sec
        sbc     #FRAME
        tcs
        tcd
        phb                     ; (the C's data bank: zi_in's; twice, pulled as a word)
        phb
        pla
        and     #$00FF
        sta     z:INP+2
        lda     #.loword(_zi_in)
        sta     z:INP
        lda     f:_zi_bb
        sta     z:BB
        lda     f:_zi_bc
        sta     z:BC
        lda     f:_zi_ip
        sta     z:IP
        lda     f:_zi_wp
        sta     z:WP
        lda     f:_zi_lim
        sta     z:LIM
        lda     f:_zi_fp
        sta     z:FP
        lda     f:_zi_full
        sta     z:FULL
        sep     #$20
        .a8
        lda     f:_zi_win+2     ; the window's bank: DBR, and MVN's two
        sta     f:mvn_op+1
        sta     f:mvn_op+2
        pha
        plb
        rep     #$20
        .a16

loop:   lda     z:IP
        cmp     z:LIM
        bcc     :+
        lda     #1              ; ZC_INPUT
        jmp     out
:       lda     z:WP
        sec
        sbc     z:FP
        cmp     #$8000
        bcc     :+
        lda     #2              ; ZC_FLUSH
        jmp     out
:       decode  _zi_lh
        cmp     #256
        bcs     notlit
        sep     #$20            ; a literal
        .a8
        ldy     z:WP
        sta     a:$0000,y
        rep     #$20
        .a16
        iny
        sty     z:WP
        jmp     loop
notlit: bne     :+
        lda     #0              ; ZC_END
        jmp     out
:       sec
        sbc     #257
        cmp     #29
        bcc     :+
        jmp     bad
:       asl     a               ; the length: its base and extra bits
        tax
        lda     f:_z_lbase,x
        sta     z:LEN
        txa
        lsr     a
        tax
        lda     f:_z_lext,x
        and     #$00FF
        extra
        clc
        adc     z:LEN
        sta     z:LEN
        decode  _zi_dh          ; the distance
        cmp     #30
        bcc     :+
        jmp     bad
:       asl     a
        tax
        lda     f:_z_dbase,x
        sta     z:DIST
        txa
        lsr     a
        tax
        lda     f:_z_dext,x
        and     #$00FF
        cmp     #9
        bcs     big
        extra                   ; 8 or fewer
        clc
        adc     z:DIST
        sta     z:DIST
        jmp     check
big:    sbc     #8              ; (carry set) more than 8: 8, then the rest above them
        sta     z:E
        lda     #8
        extra
        clc
        adc     z:DIST
        sta     z:DIST
        lda     z:E
        extra
        xba                     ; (its bits from bit 8 up)
        clc
        adc     z:DIST
        sta     z:DIST
check:  lda     z:FULL          ; before the start of what was written?
        bne     copy
        lda     z:DIST
        cmp     z:WP
        beq     copy
        bcc     copy
        jmp     bad
copy:   lda     z:WP            ; MVN: from WP - DIST to WP, LEN bytes, one at a time in order
        tay
        sec
        sbc     z:DIST
        tax
        lda     z:LEN
        dec     a
mvn_op: mvn     $00, $00        ; (both banks written at the start: the window's)
        sty     z:WP
        jmp     loop

bad:    lda     #3              ; ZC_BAD
out:    sta     z:RET
        lda     z:BB
        sta     f:_zi_bb
        lda     z:BC
        sta     f:_zi_bc
        lda     z:IP
        sta     f:_zi_ip
        lda     z:WP
        sta     f:_zi_wp
        ldy     z:RET
        tsc
        clc
        adc     #FRAME
        tcs
        plb
        pld
        tya
        rtl

; shl: A shifted up by X / 2 places (0-8); shr: down by X / 2 (0-16). jsr (shl,x) or (shr,x), from this bank.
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

shr:    .addr   r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13, r14, r15, r16
r16:    lsr     a
r15:    lsr     a
r14:    lsr     a
r13:    lsr     a
r12:    lsr     a
r11:    lsr     a
r10:    lsr     a
r9:     lsr     a
r8:     lsr     a
r7:     lsr     a
r6:     lsr     a
r5:     lsr     a
r4:     lsr     a
r3:     lsr     a
r2:     lsr     a
r1:     lsr     a
r0:     rts

; the low n bits, by n * 2
mask:   .word   $0000, $0001, $0003, $0007, $000F, $001F, $003F, $007F, $00FF
