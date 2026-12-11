; oo2str.s: D-Flat on the OO-2 (hw/future/dflat.md). A faster strlen and strncpy for D-Flat and the programs on it,
; and two of D-Flat's own inner loops (a line's length less its colour codes, and its characters made into cells).
;
; Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (NOTICE).
;
; oocc's library strlen is PDCLib's C, about 50 cycles a byte in the large model. An edit box finds the length of
; the rest of its text on every key typed (editbox.c's KeyTyped, to open a gap for the character), so in a 2 KB file
; that was some 12 ms of each key's time. This is the same function, a byte at a time with 8-bit A through a long
; pointer: about 14 cycles a byte. strncpy likewise (each line D-Flat draws is copied by it, some of them twice).
; oo2port.h makes strlen and strncpy these under OODOS2. The inner loops were each some 70 to 200 cycles a character
; as oocc compiles them; here they are 20 to 45.
;
; The large model's convention (oocc's spec/abi-65816.md, sections 3, 4 and 9): the first argument in A (low word)
; and X (bank), the rest on the stack after the return address, the result in A (and X for a pointer). A string never
; crosses a bank (no object does), so Y indexes it.

        .setcpu "65816"
        .a16
        .i16

        .export _dfp_strlen, _dfp_strncpy, _dfp_linelength, _dfp_cells
        .forceimport __oocc_model_large ; 24-bit pointers: the large model's

r0      = $00                   ; scratch, through D
r1      = $04
r2      = $08

        .segment "CODE"

; size_t dfp_strlen(const char *s): s in A and X; the length in A.
_dfp_strlen:
        sta     r0
        stx     r0+2
        ldy     #0
        sep     #$20
        .a8
@next:  lda     [r0],y
        beq     @end
        iny
        bne     @next
@end:   rep     #$20
        .a16
        tya
        rtl

; char *dfp_strncpy(char *s1, const char *s2, size_t n): s1 in A and X, s2 at 4,s, n at 8,s; s1 returned in A and X.
; As C's: s2's characters to s1 until its 0 or n of them, then 0s to make up n.
_dfp_strncpy:
        sta     r0              ; s1
        stx     r0+2
        lda     4,s
        sta     r1              ; s2
        lda     6,s
        sta     r1+2
        lda     8,s
        sta     r2              ; n
        ldy     #0
        sep     #$20
        .a8
@copy:  cpy     r2
        beq     @done
        lda     [r1],y
        sta     [r0],y
        beq     @zero           ; s2's 0 copied: the rest 0s
        iny
        bra     @copy
@pad:   sta     [r0],y          ; A is 0
@zero:  iny
        cpy     r2
        bne     @pad
@done:  rep     #$20
        .a16
        lda     r0
        ldx     r0+2
        rtl

; int dfp_linelength(const char *s): s in A and X; window.c's LineLength: its characters but D-Flat's colour codes,
; each CHANGECOLOR (174) and the two bytes after it not counted, nor a RESETCOLOR (175). As LineLength, the bytes after
; a CHANGECOLOR are counted as characters and the 3 taken off, so the sum is the same whatever they are.
_dfp_linelength:
        sta     r0
        stx     r0+2
        ldy     #0
        ldx     #0              ; the length
        sep     #$20
        .a8
@next:  lda     [r0],y
        beq     @end
        iny
        cmp     #174
        beq     @change
        cmp     #175
        beq     @next
        inx
        bra     @next
@change:
        dex                     ; counted 1, less 3
        dex
        bra     @next
@end:   rep     #$20
        .a16
        txa
        rtl

; int dfp_cells(int *ln, const unsigned char *s, int attr): ln in A and X, s at 4,s, attr at 8,s; video.c's wputs's
; line: s's characters as cells at ln, each the character or'ed with attr (the colour, in the high byte), a 137 or 140
; (D-Flat's tab and form feed marks) as a space, up to s's 0 or a colour code (174 or 175), which is left for wputs. The
; cells written returned.
_dfp_cells:
        sta     r0              ; ln
        stx     r0+2
        lda     4,s
        sta     r1              ; s
        lda     6,s
        sta     r1+2
        lda     8,s
        sta     r2              ; attr
        ldy     #0
@next:  lda     [r1],y
        and     #$00FF
        beq     @end
        cmp     #174
        beq     @end
        cmp     #175
        beq     @end
        cmp     #137
        beq     @space
        cmp     #140
        bne     @put
@space: lda     #' '
@put:   ora     r2
        sta     [r0]
        lda     r0
        clc
        adc     #2
        sta     r0
        iny
        bra     @next
@end:   tya
        rtl
