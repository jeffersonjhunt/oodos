; oo2cell.s: D-Flat on the OO-2 (hw/future/dflat.md). (oodos issue 126) A cell of the screen's copy read and written, and
; a cell written marked as changed, for port/oo2screen.c, whose data these are (its comments say what each holds).
;
; Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's, public domain (NOTICE).
;
; D-Flat writes a window's frame a cell at a time (video.c's wputch and PutVideoChar), so a frame moved or sized by the
; keyboard is some hundreds of cells, each written and marked, and as oocc compiled them in C those were about 500
; cycles a cell for the write and 500 more for the mark: some 15 ms of a large window's step. Here they are some 60
; and 50 to 120. Built into dflat.lib, and linked by HELP (oodos2/cmds/helpview.c), which uses the port alone.
;
; The large model's convention (oocc's spec/abi-65816.md, as port/oo2str.s says): the first argument in A, the rest on
; the stack after the return address, the result in A. The data bank is the program's data's, which C reads by
; absolute addresses as these do.

        .setcpu "65816"
        .a16
        .i16

        .export _dfp_getcell, _dfp_putcell, _dfp_mark_row
        .import _dfp_cellp, _dfp_cellbytes, _dfp_rowoff, _dfp_rowat
        .import _dfp_rx0, _dfp_rx1, _dfp_sx0, _dfp_sx1, _dfp_dlo, _dfp_dhi, _dfp_near
        .forceimport __oocc_model_large

r0      = $00                   ; scratch, through D

; oo2screen.c's dfp_near: two runs of a row this close are kept as one (NEAR, 40; (2.14) on a remote terminal 4)
; (the row of a byte offset: oo2screen.c's dfp_rowat, a byte for each 128 bytes, PIECE 7)

        .segment "CODE"

; unsigned dfp_getcell(unsigned off): off in A; the cell at byte offset off (the character low, the attribute high),
; or a blank ($0720) past the cells.
_dfp_getcell:
        cmp     a:_dfp_cellbytes
        bcs     @blank
        tay
        lda     a:_dfp_cellp
        sta     r0
        lda     a:_dfp_cellp+2
        sta     r0+2
        lda     [r0],y
        rtl
@blank: lda     #$0720
        rtl

; void dfp_putcell(unsigned off, unsigned c): off in A, c at 4,s. The cell at byte offset off written, nothing past
; the cells; and its row's runs of changes given it (dfp_mark_row), unless it is in one already.
_dfp_putcell:
        cmp     a:_dfp_cellbytes
        bcs     @ret
        tay
        lda     a:_dfp_cellp
        sta     r0
        lda     a:_dfp_cellp+2
        sta     r0+2
        lda     4,s
        sta     [r0],y
        tya
        sta     r0              ; off (the pointer no longer needed)
        lsr     a               ; off >> 7: its piece
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        tax
        lda     a:_dfp_rowat,x  ; the row the piece starts in
        and     #$00FF
        asl     a
        tax                     ; X: the row's index into the word tables
        lda     r0
        cmp     a:_dfp_rowoff+2,x
        bcc     :+
        inx                     ; past the next row's start: that row (the last row's next is DFP_NOWHERE)
        inx
:       sec
        sbc     a:_dfp_rowoff,x
        lsr     a               ; the column
        cmp     a:_dfp_rx0,x    ; in the first run (an empty one has rx0 > rx1)?
        bcc     @two
        cmp     a:_dfp_rx1,x
        bcc     @ret
        beq     @ret
@two:   cmp     a:_dfp_sx0,x    ; in the second?
        bcc     @mark
        cmp     a:_dfp_sx1,x
        bcc     @ret
        beq     @ret
@mark:  pha                     ; dfp_mark_row(row, column, column)
        pha
        txa
        lsr     a
        jsl     _dfp_mark_row
        ply
        ply
@ret:   rtl

; void dfp_mark_row(unsigned y, unsigned x0, unsigned x1): y in A, x0 at 4,s, x1 at 6,s. Row y's columns x0 to x1
; changed: dfp_dlo and dfp_dhi take the row in; the cells go in the row's first run if it is empty, or they are in or
; near it; else in a second run to its right (the first moved there, if they are left of it); else the second run
; takes them if they are right of the first, the first if left of it; and the two runs become one if they meet.
_dfp_mark_row:
        cmp     a:_dfp_dlo
        bcs     :+
        sta     a:_dfp_dlo
:       cmp     a:_dfp_dhi
        bcc     :+
        sta     a:_dfp_dhi
:       asl     a
        tax                     ; X: the row's index into the word tables
        lda     a:_dfp_rx1,x
        cmp     a:_dfp_rx0,x
        bcs     @some
        lda     4,s             ; the row's first: the first run
        sta     a:_dfp_rx0,x
        lda     6,s
        sta     a:_dfp_rx1,x
        rtl
@some:  clc                     ; in or near the first run: x0 <= a1 + NEAR and x1 + NEAR >= a0
        adc     a:_dfp_near     ; (A is a1)
        cmp     4,s
        bcc     @far
        lda     6,s
        clc
        adc     a:_dfp_near
        cmp     a:_dfp_rx0,x
        bcc     @far
        lda     4,s             ; the first takes them
        cmp     a:_dfp_rx0,x
        bcs     :+
        sta     a:_dfp_rx0,x
:       lda     6,s
        cmp     a:_dfp_rx1,x
        bcc     @meet
        sta     a:_dfp_rx1,x
        bra     @meet
@far:   lda     4,s
        cmp     a:_dfp_rx1,x
        bcc     @left           ; (far, so x0 > a1, or x1 < a0)
        lda     a:_dfp_sx1,x    ; right of the first: a second run, or the second takes them
        cmp     a:_dfp_sx0,x
        bcs     @right
        lda     4,s
        sta     a:_dfp_sx0,x
        lda     6,s
        sta     a:_dfp_sx1,x
        rtl
@right: lda     4,s
        cmp     a:_dfp_sx0,x
        bcs     :+
        sta     a:_dfp_sx0,x
:       lda     6,s
        cmp     a:_dfp_sx1,x
        bcc     @meet
        sta     a:_dfp_sx1,x
        bra     @meet
@left:  lda     a:_dfp_sx1,x    ; left of the first: with no second, the first moves there and they are the first
        cmp     a:_dfp_sx0,x
        bcs     @wider
        lda     a:_dfp_rx0,x
        sta     a:_dfp_sx0,x
        lda     a:_dfp_rx1,x
        sta     a:_dfp_sx1,x
        lda     4,s
        sta     a:_dfp_rx0,x
        lda     6,s
        sta     a:_dfp_rx1,x
        rtl
@wider: lda     4,s             ; else the first takes them
        sta     a:_dfp_rx0,x
@meet:  lda     a:_dfp_sx1,x    ; a second run that the first now meets (b0 <= a1 + NEAR): one
        cmp     a:_dfp_sx0,x
        bcc     @ret
        lda     a:_dfp_rx1,x
        clc
        adc     a:_dfp_near
        cmp     a:_dfp_sx0,x
        bcc     @ret
        lda     a:_dfp_sx1,x
        cmp     a:_dfp_rx1,x
        bcc     :+
        sta     a:_dfp_rx1,x
:       lda     #1
        sta     a:_dfp_sx0,x
        lda     #0
        sta     a:_dfp_sx1,x
@ret:   rtl
