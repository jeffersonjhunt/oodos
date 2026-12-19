; oo2str.s: D-Flat on the OO-2 (hw/future/dflat.md). A faster strlen and strncpy for D-Flat and the programs on it,
; two of D-Flat's own inner loops (a line's length less its colour codes, and its characters made into cells), and a
; text's lines with CR LF for a program writing them to a file (EDIT's save), and a line's hash and a line compared with
; another, for comparing two texts (compare.c, hw/future/dflat-compare.md), and a run of words each moved by the same
; amount (an edit box's line offsets).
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

        .export _dfp_strlen, _dfp_strncpy, _dfp_linelength, _dfp_cells, _dfp_crlf
        .export _dfp_linehash, _dfp_lineeq, _dfp_addwords, _dfp_plainlen
        .forceimport __oocc_model_large ; 24-bit pointers: the large model's

r0      = $00                   ; scratch, through D
r1      = $04
r2      = $08
r3      = $0C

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

; int dfp_plainlen(const char *s, unsigned max): s in A and X, max at 4,s; s's characters up to its LF, its 0 or max of
; them, or -1 if a colour code (174 or 175) is among them. (oodos#142) A text box's line, to be painted straight from
; the text when it is plain (textbox.c's WriteTextLine): some 27 cycles a character.
_dfp_plainlen:
        sta     r0
        stx     r0+2
        lda     4,s
        sta     r1              ; max
        ldy     #0
        sep     #$20
        .a8
@next:  cpy     r1
        beq     @end
        lda     [r0],y
        beq     @end
        cmp     #10
        beq     @end
        cmp     #174
        bcs     @high
@ok:    iny
        bra     @next
@high:  cmp     #176
        bcs     @ok
        rep     #$20            ; a colour code
        .a16
        lda     #$FFFF
        rtl
@end:   rep     #$20
        .a16
        tya
        rtl

; int dfp_cells(int *ln, const unsigned char *s, int attr): ln in A and X, s at 4,s, attr at 8,s; video.c's wputs's
; line: s's characters as cells at ln, each the character or'ed with attr (the colour, in the high byte), a 137 or 140
; (D-Flat's tab and form feed marks) as a space, up to s's 0 or a colour code (174 or 175), which is left for wputs. The
; cells written returned. (oodos#144) The four are all 137 or more, so a character below that (all of plain text) is
; told from them by one compare, and the cell stored by its index: 42 cycles a cell, where four compares and the cells'
; pointer moved by an add took 63.
_dfp_cells:
        sta     r0              ; ln
        stx     r0+2
        lda     4,s
        sta     r1              ; s, moved on a character at a time (a string never crosses a bank)
        lda     6,s
        sta     r1+2
        lda     8,s
        sta     r2              ; attr
        ldy     #0              ; the next cell's offset
@next:  lda     [r1]
        and     #$00FF
        beq     @end
        cmp     #137
        bcs     @high
@put:   ora     r2
        sta     [r0],y
        inc     r1
        iny
        iny
        bra     @next
@high:  beq     @space          ; 137
        cmp     #140
        beq     @space
        cmp     #174
        beq     @end
        cmp     #175
        bne     @put
@end:   tya
        lsr     a
        rtl
@space: lda     #' '
        bra     @put

; void dfp_addwords(unsigned *p, unsigned n, int v): p in A and X, n at 4,s, v at 6,s; v added to each of the n words
; at p. (oodos#146) editbox.c's ModTextPointers: every later line's offset moved by each key typed or taken away, 600
; of them at the top of a 600-line file. 31 cycles a word, where its loop in C was some 90. Y runs over 64 KB into the
; next bank, for an array of any length.
_dfp_addwords:
        sta     r0              ; p
        stx     r0+2
        lda     6,s
        sta     r1              ; v
        lda     4,s
        beq     @end
        tax                     ; the words left
        ldy     #0
@next:  lda     [r0],y
        clc
        adc     r1
        sta     [r0],y
        iny
        iny
        beq     @bank
@more:  dex
        bne     @next
@end:   rtl
@bank:  inc     r0+2            ; (past 64 KB: the next bank's)
        bra     @more

; unsigned long dfp_crlf(char *dst, const char *src, unsigned room): dst in A and X, src at 4,s, room at 8,s (2 or
; more); a text's lines as a file holds them: src's characters copied to dst, each LF as CR LF, up to src's 0 or until
; dst holds room - 1 bytes or more, so a line's end always fits. The bytes written in A, the characters taken in X.
; Some 40 cycles a character, where a loop in C was some 280 and fwrite, a byte at a time, some 500. A character is
; stored as a word, its 0 high byte overwritten by the next: with room - 2 or fewer written before it, the word stays
; in room.
_dfp_crlf:
        sta     r0              ; dst
        stx     r0+2
        lda     4,s
        sta     r1              ; src
        lda     6,s
        sta     r1+2
        lda     8,s
        dec     a
        sta     r2              ; room - 1
        ldy     #0              ; written
        ldx     #0              ; taken
@next:  cpy     r2
        bcs     @end
        lda     [r1]
        and     #$00FF
        beq     @end
        inc     r1              ; (a string never crosses a bank)
        inx
        cmp     #10
        beq     @lf
        sta     [r0],y
        iny
        bra     @next
@lf:    lda     #$0A0D          ; CR, then LF
        sta     [r0],y
        iny
        iny
        bra     @next
@end:   tya
        rtl

; Comparing two texts (compare.c, hw/future/dflat-compare.md): a line is its characters up to its LF or the text's 0.
; With flags 1 (blanks left out), a space, a tab and D-Flat's tab marks (137, 140) don't count; with flags 2 (case
; left out), a-z count as A-Z. Characters above 127 count as they are.

; unsigned dfp_linehash(const char *s, unsigned flags): s in A and X, flags at 4,s; the line's hash, 16 bits: h =
; h * 33 + c for each character that counts, from 0. Some 40 cycles a character (C's was 125), 60 with flags.
_dfp_linehash:
        sta     r0
        stx     r0+2
        lda     4,s
        sta     r1              ; the flags
        stz     r2              ; the hash
        ldy     #0
        lda     r1
        bne     @slow
@fast:  lda     [r0],y
        and     #$00FF
        beq     @end
        cmp     #10
        beq     @end
        sta     r3              ; the character
        lda     r2
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     r2
        clc
        adc     r3
        sta     r2
        iny
        bra     @fast
@end:   lda     r2
        rtl
@slow:  lda     [r0],y
        and     #$00FF
        beq     @end
        cmp     #10
        beq     @end
        iny
        jsr     counts
        bcs     @slow           ; a blank left out
        sta     r3
        lda     r2
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     r2
        clc
        adc     r3
        sta     r2
        bra     @slow

; The character in A (not 0 or LF) as it counts under the flags in r1: carry set if it is a blank left out, else
; carry clear and A the character, its case folded if asked. (A near subroutine: these functions' own.)
counts:
        pha
        lda     r1
        lsr     a
        pla
        bcc     @case
        cmp     #' '
        beq     @blank
        cmp     #9
        beq     @blank
        cmp     #137
        beq     @blank
        cmp     #140
        beq     @blank
@case:  pha
        lda     r1
        and     #2
        beq     @as
        pla
        cmp     #'a'
        bcc     @kept
        cmp     #'z'+1
        bcs     @kept
        sec
        sbc     #$20
@kept:  clc
        rts
@as:    pla
        clc
        rts
@blank: sec
        rts

; int dfp_lineeq(const char *p, const char *q, unsigned flags): p in A and X, q at 4,s, flags at 8,s; 1 if the two
; lines are the same under the flags, else 0. Some 30 cycles a character without flags.
_dfp_lineeq:
        sta     r0              ; p
        stx     r0+2
        lda     4,s
        sta     r2              ; q
        lda     6,s
        sta     r2+2
        lda     8,s
        sta     r1              ; the flags
        ldy     #0
        lda     r1
        bne     @slow
@fast:  lda     [r0],y
        and     #$00FF
        cmp     #10
        bne     @f1
        lda     #0
@f1:    sta     r3
        lda     [r2],y
        and     #$00FF
        cmp     #10
        bne     @f2
        lda     #0
@f2:    cmp     r3
        bne     @no
        cmp     #0
        beq     @yes
        iny
        bra     @fast
@yes:   lda     #1
        rtl
@no:    lda     #0
        rtl
        ; with flags: each pointer moved on by itself (a line never crosses a bank), Y kept 0
@slow:  lda     [r0]
        and     #$00FF
        beq     @s1
        cmp     #10
        beq     @s0
        inc     r0
        jsr     counts
        bcs     @slow
        bra     @s1
@s0:    lda     #0
@s1:    sta     r3
@sq:    lda     [r2]
        and     #$00FF
        beq     @s3
        cmp     #10
        beq     @s2
        inc     r2
        jsr     counts
        bcs     @sq
        bra     @s3
@s2:    lda     #0
@s3:    cmp     r3
        bne     @no
        cmp     #0
        beq     @yes
        bra     @slow
