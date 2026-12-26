; termc1.s: (OODOS 2.14, oodos issue 159; the design: the oocs wiki's "oodos-com1-fullscreen") COM1's terminal as a
; remote one, part of TERM.BIN (term.s's header's TE_C1, linked into its bank as term.s is): full-screen programs on
; COM1. The far end, a terminal program on the serial line, draws; OODOS keeps a copy of what it shows.
;
;   - CON_CELLS on COM1 (TC_CELLS): each cell of the rectangle that differs from the copy goes out as escape codes, the
;     cursor moved to it (or the cells between written, when that is shorter), its colours as 16-colour SGR (only what
;     changed), its character as itself, or, for code page 437's others, as UTF-8 when the far end showed it can (else
;     as the nearest ASCII); a row's blank end as ESC [ K. The bytes go into COM1's ring a piece at a time, waiting for
;     room asleep as a console write does, under COM1's console lock (console.s's con_cells holds it). The copy is
;     pages of the allocator's (the kernel's), made at the first CON_CELLS, as large as the terminal's size, and taken
;     as unknown (every cell sent) after each ask.
;   - CON_SIZE on COM1 (TC_SIZE): COM1's size as last known (80 x 24 from the boot) and CSF_REMOTE, with CSF_UTF8,
;     CSF_SIXEL and CSF_ANSWERED as the last ask found. With CSF_ASK in the caller's block the far end is asked first:
;     ESC [ 18 t (its size), the cursor sent far down and right and its place asked (ESC [ 6 n), its place asked again
;     at its line's start before and after one box character in UTF-8 (one column apart: it shows UTF-8; the line
;     cleared after it), then ESC [ c (DA1), which nearly every terminal answers, last. The answers are taken out of COM1's
;     key queue as they come, the keys typed meanwhile kept in it in order, until DA1's answer or 250 ms of TM_MS from
;     when the probe has gone (COM1's ring empty: it may hold a screen's bytes). No answer: the size known before stays.
;   - A program's end (TC_END, oscall.s's prog_end), however it ends: if it was the last to write cells on COM1, the far
;     end's screen given back (the mouse's reports off, the colours, the cursor and its shape reset, the first screen),
;     and the copy freed if it was made for it.
;   - (2.14, oodos issue 189) The far end's title: when a program other than the last starts writing cells on COM1, its
;     name goes first as an xterm title, ESC ] 2 ; NAME BEL (c1_tname: PR_NAME as the debug markers give it, term.s's
;     dg_name); when it ends having the cells, its parent's (the shell's, for a program the shell ran), after the
;     screen is given back. A terminal shows it in its window's title or status bar, or ignores it.
;
; Nothing here is COM1's own but the ring and the key queue it reads and writes: a Telnet terminal (oodos issue 98)
; would take the same translation.

        .include "kernel.inc"
        .macpack longbranch
        .import x_free                 ; ((2.14.1, oodos issue 246) termsx.s's, for TC_L1)

C1_OB           = 256                  ; c1_ob's room: the bytes made before they go to the ring
C1_ASKMS        = 250                  ; the ask's longest wait, in TM_MS's milliseconds
C1_POLL         = 4                    ;   and how often it looks at the key queue meanwhile
C1_NAME         = 8                    ; (2.14, oodos issue 189) a title's name's characters at most: term.s's DG_NAME's
B1              = $010000              ; the kernel's bank: its process records (K_CUR's), by long addressing

; KCALL: as term.s's.
.macro KCALL stub
        phb
        pea     $0101
        plb
        plb
        jsl     stub
        plb
.endmacro

        .zeropage
c1_sp:          .res    3              ; the program's cells: the row being sent
c1_cp:          .res    3              ; the copy: the same row

        .segment "TBSS"
c1_res:         .res    2              ; TC_CELLS's result, for console.s
c1_cols:        .res    2              ; COM1's size, 0 until an ask found one (C1_COLS x C1_ROWS)
c1_rows:        .res    2
c1_fl:          .res    2              ; what the last ask found: CSF_UTF8, CSF_SIXEL, CSF_ANSWERED
c1_asked:       .res    1              ; (2.14, oodos issue 96) bit 7: the far end has been asked since the boot
f_st:           .res    1              ; (2.14, oodos issue 96) TC_SIXF's state (F_): COM1's sixel strings
f_own:          .res    1              ;   the ID of the program whose string it is in
f_beg:          .res    2              ;   the ESC P's place in the line (0: in an earlier line)
f_b:            .res    1              ;   the byte looked at
f_n:            .res    2              ;   the line's bytes
c1_who:         .res    1              ; the ID of the program that last wrote cells on COM1, 0 none
c1_tpend:       .res    1              ; (2.14, oodos issue 189) bit 7: c1_who changed, its title not yet sent
c1_tn:          .res    1              ;   c1_tname's characters left
c1_tb:          .res    4 + C1_NAME + 2 ;  the title, ESC ] 2 ; NAME BEL, 0-ended
c1_own:         .res    1              ; the ID the copy was last used for, 0 none
c1_cpg:         .res    2              ; the copy: its first page,
c1_cn:          .res    2              ;   its pages, 0 none
c1_inv:         .res    1              ;   bit 7: unknown, filled with $FF before its next use
c1_stop:        .res    1              ; bit 7: an end pending, or (bit 6 too) a guard changed, at a wait: no more sent
c1_on:          .res    2              ; c1_ob's bytes
c1_ob:          .res    C1_OB
c1_sv:          .res    4              ; cw_p, kept across a wait (another's console call uses it meanwhile)
c1_zl:          .res    2              ; cz_ans's CSB_LEN, kept likewise
c1_fr:          .res    1              ; the far end's cursor: its row and column, $FF unknown
c1_fc:          .res    1
c1_fa:          .res    2              ;   and its colours, an attribute, $FFFF unknown
c1_at:          .res    1              ; the cell being sent: its attribute
c1_x:           .res    2              ; the rectangle: its left column, top row, width and height, held to the size,
c1_y:           .res    2
c1_w:           .res    2
c1_h:           .res    2
c1_pit:         .res    2              ;   the program's pitch,
c1_cpit:        .res    2              ;   the copy's (the columns x 2)
c1_c:           .res    2              ; the column being sent (from the rectangle's left, x 2: Y)
c1_t:           .res    2              ; a number
a_n:            .res    2              ; the ask: the key queue's bytes looked at,
a_k:            .res    2              ;   those kept,
a_buf:          .res    KQ_SIZE        ;   and they
a_i:            .res    2              ;   the byte being read, and the sequence's first
a_j:            .res    2
a_pv:           .res    1              ;   bit 7: ESC [ ? (a private answer)
a_np:           .res    2              ;   the numbers read, and the one being read
a_cur:          .res    2
a_p:            .res    6              ;   the first three
a_got:          .res    1              ;   A_ bits: what came
a_sr:           .res    2              ;   ESC [ 8 ; rows ; cols t's
a_sc:           .res    2
a_r1:           .res    2              ;   the first cursor report's (the size)
a_c1:           .res    2
a_c2:           .res    2              ;   the second's and the third's columns (UTF-8)
a_c3:           .res    2
a_six:          .res    1              ;   bit 7: DA1 had 4
a_dl:           .res    4              ;   the deadline
A_SZ            = $01
A_R1            = $02
A_R2            = $04
A_R3            = $08
A_DA            = $10

        .segment "TCODE"
        .a8
        .i16

; te_c1: the entry (kernel.inc's TE_C1): X the operation (TC_). As every entry, on the kernel's direct page with this
; bank's data bank, A, X, Y and the flags kept. COM1 has no state of term.s's: no terminal is loaded.
te_c1:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        phb
        phd
        pea     OS_DP
        pld
        phk
        plb
        sep     #$20
        .a8
        jsr     (c1_ops,x)
        rep     #$30
        .a16
        pld
        plb
        ply
        plx
        pla
        plp
        rtl
        .a8
c1_ops: .word   .loword(c1_cells), .loword(c1_size), .loword(c1_end), .loword(c1_pre), .loword(c1_sixf)
        .word   .loword(c1_l1)
        .assert TC_CELLS = 0 && TC_SIZE = 2 && TC_END = 4 && TC_PRE = 6 && TC_SIXF = 8 && TC_L1 = 10, error, "c1_ops"

; c1_me: A (8 bits) the caller's ID (K_CUR's record). A8 XY16; X changed.
c1_me:
        .a8
        A16
        lda     f:K_CUR
        tax
        A8
        lda     f:B1 + PR_ID,x
        rts

; c1_kill: carry set if an end is pending for the caller (SF_KILL). A8 XY16; A and X changed.
c1_kill:
        .a8
        A16
        lda     f:K_CUR
        tax
        A8
        lda     f:B1 + PR_SFLAGS,x
        lsr     a                      ; (SF_KILL, bit 0, into the carry)
        rts
        .assert SF_KILL = $01, error, "c1_kill: SF_KILL bit 0"

; c1_keep, c1_back: cw_p kept across a wait, and put back. A8; A changed.
c1_keep:
        A16
        lda     cw_p
        sta     c1_sv
        lda     cw_p + 2
        sta     c1_sv + 2
        A8
        rts
c1_back:
        A16
        lda     c1_sv
        sta     cw_p
        lda     c1_sv + 2
        sta     cw_p + 2
        A8
        rts

; --- the bytes out ------------------------------------------------------------------------------------------------

; c1_put: A (8 bits) into c1_ob; full, sent (c1_flush). A8 XY16; A changed, X changed, Y kept.
c1_put:
        .a8
        ldx     c1_on
        sta     c1_ob,x
        inx
        stx     c1_on
        cpx     #C1_OB
        bcc     :+
        phy
        jsr     c1_flush
        ply
:       rts

; c1_str: the 0-ended string at X (this bank) into c1_ob. A8 XY16; A and X changed, Y kept.
c1_str:
        .a8
:       lda     a:0,x
        beq     :+
        phx
        jsr     c1_put
        plx
        inx
        bra     :-
:       rts

; c1_dec: A (8 bits) into c1_ob in decimal, no leading zero. A8 XY16; A and X changed, Y kept.
c1_dec:
        .a8
        phy
        ldy     #0                     ; (Y: a digit said)
        ldx     #0
:       cmp     #100
        bcc     :+
        sbc     #100
        inx
        bra     :-
:       jsr     @dig
        ldx     #0
:       cmp     #10
        bcc     :+
        sbc     #10
        inx
        bra     :-
:       jsr     @dig
        tax
        ldy     #1
        jsr     @dig
        ply
        rts
@dig:   pha                            ; X a digit: said unless it is a leading 0; A kept
        txa
        bne     :+
        cpy     #0
        beq     :++
:       ora     #'0'
        jsr     c1_put
        ldy     #1
:       pla
        rts

; c1_flush: c1_ob into COM1's ring, as console.s's c_put puts a byte (THR-empty's interrupt on), once the ring has
; room for all of it: until then asleep on WQ_C1TX (c1_want, as a console write waits), cw_p kept; with an end
; pending, or a guard changed, nothing sent (c1_stop). A8 XY16; A, X and Y changed.
c1_flush:
        .a8
        bit     c1_stop
        bmi     @drop
        ldy     c1_on
        beq     @ret
@try:   php
        sei
        A16
        lda     #C1_RING
        clc
        adc     f:c1_tail
        sec
        sbc     f:c1_head              ; the free bytes
        cmp     c1_on
        bcs     @room
        lda     c1_on
        sta     f:c1_want
        A8
        lda     #0
        sta     f:c1_ok
        plp
        jsr     c1_keep
        A16
        lda     #WQ_C1TX
        ldx     #.loword(c1_ok)
        KCALL   kt_sleepc
        php
        lda     #0
        sta     f:c1_want
        plp
        A8
        jsr     c1_back
        bcs     @guard
        jsr     c1_kill
        bcc     @try
        lda     #$80
        bra     @stop
@guard: lda     #$C0
@stop:  sta     c1_stop
@drop:  ldx     #0
        stx     c1_on
@ret:   rts
@room:  .a16
        ldy     #0                     ; (interrupts off: the handler's c1_tail only grows)
:       lda     f:c1_head
        and     #C1_RING - 1
        tax
        A8
        lda     c1_ob,y
        sta     f:c1_rb,x
        A16
        lda     f:c1_head
        inc     a
        sta     f:c1_head
        iny
        cpy     c1_on
        bcc     :-
        A8
        lda     f:c1_ier
        bit     #UART_IER_THRE
        bne     :+
        ora     #UART_IER_THRE
        sta     f:c1_ier
        sta     f:COM1 + UART_IER
:       plp
        ldx     #0
        stx     c1_on
        rts

; --- CON_SIZE (TC_SIZE) ---------------------------------------------------------------------------------------------

; c1_size: cz_ans filled for COM1 (its CSB_LEN as console.s's con_size set it), the far end asked first if the caller's
; block has room for CSB_FLAGS and asks.
c1_size:
        .a8
        A16
        lda     f:cz_ans + CSB_LEN
        sta     c1_zl
        cmp     #CSB_SIZE
        bcc     @fill
        ldy     #CSB_FLAGS
        lda     [cw_p],y
        and     #CSF_ASK
        beq     @fill
        A8
        jsr     c1_keep
        jsr     c1_ask
        jsr     c1_back
        A16
@fill:  lda     c1_zl
        sta     f:cz_ans + CSB_LEN
        jsr     c1_size2
        txa
        sta     f:cz_ans + CSB_COLS
        tya
        sta     f:cz_ans + CSB_ROWS
        lda     #0
        sta     f:cz_ans + CSB_CELLW   ; (and CSB_CELLH: no cells of OODOS's)
        sta     f:cz_ans + CSB_FONT
        lda     c1_fl
        ora     #CSF_REMOTE
        sta     f:cz_ans + CSB_FLAGS
        A8
        rts

; c1_size2: X COM1's columns and Y its rows, as last known. A16 XY16; X and Y changed.
c1_size2:
        .a16
        ldx     c1_cols
        ldy     c1_rows
        bne     :+
        ldx     #C1_COLS
        ldy     #C1_ROWS
:       rts
        .a8

; c1_ask: the far end asked (the head says how), COM1's console lock taken for it so that nothing else is written
; between, the answers taken out of COM1's key queue (c1_scan). A8 XY16; A, X and Y changed.
c1_ask:
        .a8
        A16
        KCALL   kt_c1lk
        A8
        bcc     :+
        rts                            ; (an end pending: nothing asked)
:       stz     c1_stop
        stz     a_got
        stz     a_six
        ldx     #.loword(s_probe)
        jsr     c1_str
        jsr     c1_flush
        bit     c1_stop
        bmi     @drop
@sent:  A16                            ; the wait begins once the probe has gone: the ring may hold a screen's bytes
        lda     f:c1_head              ; still, which take longer than the wait at COM1's speed
        cmp     f:c1_tail
        A8
        beq     @go
        jsr     @nap
        bcs     @done
        jsr     c1_kill
        bcc     @sent
        bra     @done
@go:    KCALL   kt_msread
        A16
        txa
        clc
        adc     #C1_ASKMS
        sta     a_dl
        tya
        adc     #0
        sta     a_dl + 2
        A8
@look:  jsr     c1_scan
        lda     a_got
        and     #A_DA
        bne     @done
        KCALL   kt_msread
        A16
        txa
        sec
        sbc     a_dl
        tya
        sbc     a_dl + 2
        bpl     @done16                ; (the deadline past)
        A8
        jsr     @nap
        bcs     @done                  ; (a guard changed: the caller's call ends it)
        jsr     c1_kill
        bcc     @look
        bra     @done
@done16:
        A8
@done:  jsr     c1_scan                ; (what came last)
        jsr     c1_found
@drop:  A16
        KCALL   kt_cwdrop
        A8
        rts
; @nap: asleep C1_POLL ms of TM_MS; carry set if a guard changed. A8 XY16; A, X and Y changed.
@nap:   KCALL   kt_msread
        A16
        txa
        clc
        adc     #C1_POLL
        sta     f:k_dl
        tya
        adc     #0
        sta     f:k_dl + 2
        jsr     c1_keep8
        lda     #WQ_TIME
        KCALL   kt_sleept
        php
        jsr     c1_back16
        plp
        A8
        rts

c1_keep8:
        .a16
        A8
        jsr     c1_keep
        A16
        rts
c1_back16:
        .a16
        A8
        jsr     c1_back
        A16
        rts
        .a8

; c1_found: what the ask's answers say made COM1's: the size (ESC [ 8 ; rows ; cols t's, else the first cursor
; report's), held to C1_MAXC x C1_MAXR; UTF-8 if the box character took one column; sixel if DA1 had 4; answered if
; anything came. Nothing: the size stays, the rest cleared. The copy is unknown from now. A8 XY16; A, X and Y changed.
c1_found:
        .a8
        lda     #$80
        sta     c1_inv
        sta     c1_asked               ; ((2.14, oodos issue 96) asked: TC_PRE's once is done)
        A16
        stz     c1_fl
        A8
        lda     a_got
        bne     :+
        rts
:       A16
        lda     #CSF_ANSWERED
        sta     c1_fl
        A8
        lda     a_got
        and     #A_R2 | A_R3
        cmp     #A_R2 | A_R3
        bne     @six
        A16
        lda     a_c2
        inc     a
        cmp     a_c3
        bne     @six16
        lda     #CSF_UTF8
        tsb     c1_fl
@six16: A8
@six:   bit     a_six
        bpl     :+
        A16
        lda     #CSF_SIXEL
        tsb     c1_fl
        A8
:       A16
        ldx     a_sc
        ldy     a_sr
        lda     a_got
        and     #A_SZ
        bne     :+
        ldx     a_c1
        ldy     a_r1
        lda     a_got
        and     #A_R1
        beq     @ret
:       cpx     #1
        bcc     @ret
        cpy     #1
        bcc     @ret
        cpx     #C1_MAXC + 1
        bcc     :+
        ldx     #C1_MAXC
:       cpy     #C1_MAXR + 1
        bcc     :+
        ldy     #C1_MAXR
:       stx     c1_cols
        sty     c1_rows
@ret:   A8
        rts

; c1_scan: COM1's key queue looked at, interrupts off: each answer the ask waits for (ESC [ 8 ; r ; c t, ESC [ r ; c
; R, ESC [ ? ... c) taken out and noted (a_got and the rest), every other byte kept in its order, and a sequence not yet
; whole kept as it is, for the next look. A8 XY16; A, X and Y changed.
c1_scan:
        .a8
        php
        sei
        lda     f:kq_head + T_COM1
        sec
        sbc     f:kq_tail + T_COM1
        A16
        and     #$00FF
        sta     a_n
        A8
        ldy     #0                     ; the bytes, into a_buf
@in:    cpy     a_n
        bcs     @parse
        tya
        clc
        adc     f:kq_tail + T_COM1
        jsr     c1_slot
        lda     f:kq_buf,x
        sta     a_buf,y
        iny
        bra     @in
@parse: ldy     #0                     ; Y the byte being read, a_k those kept
        sty     a_k
@next:  cpy     a_n
        bcs     @out
        lda     a_buf,y
        cmp     #$1B
        bne     @keep1
        sty     a_i
        jsr     c1_seq                 ; carry clear: an answer, Y past it; set: Y past what isn't one; V: unfinished
        bvs     @rest
        bcc     @next
        ldx     a_i                    ; not an answer: its bytes kept
:       lda     a_buf,x
        phy
        ldy     a_k
        sta     a_buf,y
        iny
        sty     a_k
        ply
        inx
        stx     a_j
        cpy     a_j
        bne     :-
        bra     @next
@keep1: phy
        ldy     a_k
        sta     a_buf,y
        iny
        sty     a_k
        ply
        iny
        bra     @next
@rest:  ldy     a_i                    ; unfinished: kept, and what follows
:       cpy     a_n
        bcs     @out
        lda     a_buf,y
        phy
        ldy     a_k
        sta     a_buf,y
        iny
        sty     a_k
        ply
        iny
        bra     :-
@out:   lda     f:kq_head + T_COM1     ; the kept bytes back, ending where the queue ends
        sec
        sbc     a_k
        sta     f:kq_tail + T_COM1
        ldy     #0
:       cpy     a_k
        bcs     :+
        tya
        clc
        adc     f:kq_tail + T_COM1
        jsr     c1_slot
        lda     a_buf,y
        sta     f:kq_buf,x
        iny
        bra     :-
:       plp
        rts

; c1_slot: X the place in kq_buf of COM1's count A (8 bits). A8 XY16; A changed.
c1_slot:
        .a8
        A16
        and     #KQ_SIZE - 1
        clc
        adc     #T_COM1 * KQ_SIZE
        tax
        A8
        rts

; c1_seq: the sequence at a_buf's Y (its ESC) read: an answer noted, carry clear, Y past it; not one, carry set (V
; clear), Y past it; unfinished (a_n reached), V set. A8 XY16; A and X changed.
c1_seq:
        .a8
        iny
        cpy     a_n
        bcc     :+
        jmp     @unf
:
        lda     a_buf,y
        cmp     #'['
        beq     :+
        sec                            ; ESC and the byte after it, not an answer: the ESC alone kept; Y at that byte
        clv
        rts
:       stz     a_pv
        ldx     #0
        stx     a_np
        stx     a_cur
        stx     a_p
        stx     a_p + 2
        stx     a_p + 4
        iny
        cpy     a_n
        bcs     @unf
        lda     a_buf,y
        cmp     #'?'
        bne     @num
        lda     #$80
        sta     a_pv
        iny
@num:   cpy     a_n
        bcs     @unf
        lda     a_buf,y
        iny
        cmp     #';'
        beq     @sep
        cmp     #'0'
        bcc     @fin
        cmp     #'9' + 1
        bcs     @fin
        A16                            ; a digit: a_cur x 10 + it
        and     #$000F
        pha
        lda     a_cur
        asl     a
        sta     a_cur
        asl     a
        asl     a
        clc
        adc     a_cur
        sta     a_cur
        pla
        clc
        adc     a_cur
        sta     a_cur
        A8
        bra     @num
@sep:   jsr     @store
        bra     @num
@fin:   pha
        jsr     @store
        pla
        cmp     #'t'
        beq     @t
        cmp     #'R'
        beq     @r
        cmp     #'c'
        beq     @c
@not:   sec
        clv
        rts
@unf:   sep     #$40                   ; (V set)
        rts
@t:     bit     a_pv
        bmi     @not
        ldx     a_np
        cpx     #3
        bne     @not
        ldx     a_p
        cpx     #8
        bne     @not
        ldx     a_p + 2
        stx     a_sr
        ldx     a_p + 4
        stx     a_sc
        lda     #A_SZ
        bra     @got
@r:     bit     a_pv
        bmi     @not
        ldx     a_np
        cpx     #2
        bne     @not
        lda     a_got
        and     #A_R1
        bne     :+
        ldx     a_p
        stx     a_r1
        ldx     a_p + 2
        stx     a_c1
        lda     #A_R1
        bra     @got
:       lda     a_got
        and     #A_R2
        bne     :+
        ldx     a_p + 2
        stx     a_c2
        lda     #A_R2
        bra     @got
:       ldx     a_p + 2
        stx     a_c3
        lda     #A_R3
        bra     @got
@c:     bit     a_pv
        bpl     @not
        lda     #A_DA
@got:   tsb     a_got
        clc
        clv
        rts
; @store: the number read kept (the first three), sixel's 4 noted in a private answer; the next begun.
@store: ldx     a_np
        cpx     #3
        bcs     :+
        A16
        txa
        asl     a
        tax
        lda     a_cur
        sta     a_p,x
        A8
:       bit     a_pv
        bpl     :+
        ldx     a_cur
        cpx     #4
        bne     :+
        lda     #$80
        sta     a_six
:       ldx     a_np
        inx
        stx     a_np
        ldx     #0
        stx     a_cur
        rts

; --- CON_CELLS (TC_CELLS) -------------------------------------------------------------------------------------------

; c1_cells: the block at [cw_p] (CCB_, its length checked) sent as the head says; c1_res the result. The caller is
; the program whose cells COM1 now shows (c1_who).
c1_cells:
        .a8
        ldx     #0
        stx     c1_res
        stx     c1_on
        stz     c1_stop
        jsr     c1_me
        cmp     c1_who                 ; ((2.14, oodos issue 189) another program's cells: its title due, sent before
        beq     :+                     ;   its first cells that go)
        sta     c1_who
        lda     #$80
        sta     c1_tpend
:       lda     #$80                   ; (2.14, oodos issue 169) the debug channel's lines on COM1 inside the APC string
        tsb     dg_c1fs                ;   while a program's cells are COM1's (term.s's dg_c1fs; cleared by c1_end)
        A16
        ldy     #CCB_COL
        lda     [cw_p],y
        sta     c1_x
        ldy     #CCB_ROW
        lda     [cw_p],y
        sta     c1_y
        ldy     #CCB_W
        lda     [cw_p],y
        sta     c1_w
        ldy     #CCB_H
        lda     [cw_p],y
        sta     c1_h
        ldy     #CCB_PITCH
        lda     [cw_p],y
        bne     :+
        lda     c1_w
        asl     a
:       sta     c1_pit
        ldy     #CCB_BUF
        lda     [cw_p],y
        sta     c1_sp
        ldy     #CCB_BUF + 2
        lda     [cw_p],y
        A8
        sta     c1_sp + 2
        jsr     c1_mem
        bcc     :+
        ldx     #E_NOMEM
        stx     c1_res
        rts
:       A16
        jsr     c1_size2               ; held to the size: nothing past its edges
        stx     c1_t
        txa
        asl     a
        sta     c1_cpit
        lda     c1_x
        cmp     c1_t
        bcs     @out16
        tya
        cmp     c1_y
        beq     @out16
        bcs     :+
@out16: A8
        rts
:       .a16
        sec
        sbc     c1_y
        cmp     c1_h
        bcs     :+
        sta     c1_h
:       lda     c1_t
        sec
        sbc     c1_x
        cmp     c1_w
        bcs     :+
        sta     c1_w
:       lda     c1_w
        jeq     @ret16
        lda     c1_cpg                 ; the copy's row: its start + row x pitch + column x 2
        xba
        and     #$FF00
        sta     c1_cp
        lda     c1_cpg
        xba
        A8
        sta     c1_cp + 2
        A16
        ldx     c1_y
:       dex
        bmi     :+
        lda     c1_cp
        clc
        adc     c1_cpit
        sta     c1_cp
        bra     :-
:       lda     c1_x
        asl     a
        clc
        adc     c1_cp
        sta     c1_cp
        A8
        bit     c1_tpend               ; ((2.14, oodos issue 189) the title, if due: ahead of the cells, in c1_ob)
        bpl     :+
        stz     c1_tpend
        A16
        lda     f:K_CUR
        tax
        A8
        jsr     c1_tname
        ldx     #.loword(c1_tb)
        jsr     c1_str
:       A16
        lda     #$FFFF                 ; the far end's cursor and colours unknown: what a program writes itself between
        sta     c1_fa                  ;   isn't known here
        A8
        sta     c1_fr
@row:   A16
        lda     c1_h
        beq     @end16
        A8
        jsr     c1_row
        bit     c1_stop
        bmi     @end
        A16
        dec     c1_h
        inc     c1_y
        lda     c1_sp
        clc
        adc     c1_pit
        sta     c1_sp
        A8
        lda     c1_sp + 2
        adc     #0
        sta     c1_sp + 2
        A16
        lda     c1_cp
        clc
        adc     c1_cpit
        sta     c1_cp
        bra     @row
@ret16: A8
        rts
@end16: A8
@end:   jsr     c1_flush
        bit     c1_stop
        bvc     :+
        ldx     #$8000                 ; (a guard changed: console.s ends the program as a fault)
        stx     c1_res
:       rts

; c1_row: row c1_y's cells, c1_w of them from column c1_x: each that differs from the copy sent, and written there.
; A8 XY16; A, X and Y changed.
c1_row:
        .a8
        ldy     #0
@cell:  A16
        lda     [c1_sp],y
        cmp     [c1_cp],y
        beq     @same
        A8
        xba
        sta     c1_at
        sty     c1_c
        jsr     c1_eol                 ; the rest of the row blank in one colour, to the screen's edge: ESC [ K
        bcc     @done
        jsr     c1_go
        lda     c1_at
        jsr     c1_sgr
        ldy     c1_c
        lda     [c1_sp],y
        jsr     c1_char
        ldy     c1_c
        A16
        lda     [c1_sp],y
        sta     [c1_cp],y
        A8
        A16                            ; the far end's cursor past it, unknown at the screen's edge (its wrap)
        tya
        lsr     a
        clc
        adc     c1_x
        inc     a
        A8
        sta     c1_fc
        cmp     c1_t
        bcc     @same
        lda     #$FF
        sta     c1_fr
@same:  A8
        iny
        iny
        A16
        tya
        lsr     a
        cmp     c1_w
        A8
        bcc     @cell
@done:  rts

; c1_eol: (the cell at c1_c differs) if it and every cell after it in the rectangle are blank in its colours and the
; rectangle reaches the screen's right edge, at least 4 of them: the cursor there, the colours, ESC [ K, the copy
; written, carry clear. Else carry set. A8 XY16; A, X and Y changed.
c1_eol:
        .a8
        A16
        lda     c1_x
        clc
        adc     c1_w
        cmp     c1_t
        bne     @no
        lda     c1_w
        asl     a
        sec
        sbc     c1_c
        cmp     #8
        bcc     @no
        ldy     c1_c
        lda     [c1_sp],y
        and     #$00FF
        cmp     #' '
        bne     @no
        lda     [c1_sp],y
        sta     c1_t + 0               ; (the blank cell; c1_t's columns again below)
:       iny
        iny
        tya
        lsr     a
        cmp     c1_w
        bcs     @yes
        lda     [c1_sp],y
        cmp     c1_t
        beq     :-
        jsr     c1_cols16
        bra     @no
@yes:   jsr     c1_cols16
        A8
        jsr     c1_go
        lda     c1_at
        jsr     c1_sgr
        ldx     #.loword(s_el)
        jsr     c1_str
        ldy     c1_c
        A16
:       lda     [c1_sp],y
        sta     [c1_cp],y
        iny
        iny
        tya
        lsr     a
        cmp     c1_w
        bcc     :-
        A8
        clc
        rts
@no:    A8
        sec
        rts

; c1_cols16: c1_t the columns again. A16; A changed, X and Y kept.
c1_cols16:
        .a16
        phx
        phy
        jsr     c1_size2
        stx     c1_t
        ply
        plx
        rts
        .a8

; c1_go: the far end's cursor to the cell at c1_c (row c1_y, column c1_x + c1_c / 2): nothing if it is there; on its
; row and up to 3 cells right, those cells written again if they are plain characters in the colours the far end has;
; further right on its row, ESC [ n C; else ESC [ row ; col H. A8 XY16; A, X and Y changed.
c1_go:
        .a8
        A16
        lda     c1_c
        lsr     a
        clc
        adc     c1_x
        A8
        sta     c1_t + 1               ; (the column: c1_t's high byte is free, the columns at most 200)
        lda     c1_fr
        cmp     c1_y
        bne     @cup
        lda     c1_t + 1
        sec
        sbc     c1_fc
        bne     :+
        jmp     @ret
:       bcc     @cup
        cmp     #4
        bcs     @cuf
        ; up to 3 cells between: written again if each is a plain character in the far end's colours
        sta     a_j
        lda     c1_fc
        sec
        sbc     c1_x
        A16
        and     #$00FF
        asl     a
        tay
        sty     a_i
        A8
        ldx     a_j
:       A16
        lda     [c1_cp],y
        A8
        cmp     #' '
        bcc     @cuf
        cmp     #$7F
        bcs     @cuf
        xba
        cmp     c1_fa
        bne     @cuf
        lda     c1_fa + 1
        bne     @cuf                   ; (unknown)
        iny
        iny
        dex
        bne     :-
        ldy     a_i
        ldx     a_j
:       lda     [c1_cp],y
        phx
        jsr     c1_put
        plx
        iny
        iny
        dex
        bne     :-
        bra     @at
@cuf:   lda     #$1B
        jsr     c1_put
        lda     #'['
        jsr     c1_put
        lda     c1_t + 1
        sec
        sbc     c1_fc
        jsr     c1_dec
        lda     #'C'
        jsr     c1_put
        bra     @at
@cup:   lda     #$1B
        jsr     c1_put
        lda     #'['
        jsr     c1_put
        lda     c1_y
        inc     a
        jsr     c1_dec
        lda     #';'
        jsr     c1_put
        lda     c1_t + 1
        inc     a
        jsr     c1_dec
        lda     #'H'
        jsr     c1_put
@at:    lda     c1_y
        sta     c1_fr
        lda     c1_t + 1
        sta     c1_fc
@ret:   jsr     c1_cols16x
        rts

; c1_cols16x: c1_t the columns again, from A8. A8; X and Y kept.
c1_cols16x:
        A16
        jsr     c1_cols16
        A8
        rts

; c1_sgr: the far end's colours made attribute A's (8 bits: foreground low, background high, each 0-15, the PC's
; order): all of them if they are unknown, else only the part that changed, as 16-colour SGR. A8 XY16; A, X changed.
c1_sgr:
        .a8
        sta     c1_at
        ldx     c1_fa
        cpx     #$FFFF
        beq     @all
        cmp     c1_fa
        bne     :+
        rts
:       jsr     @csi
        lda     c1_at
        eor     c1_fa
        and     #$0F
        beq     @bg
        jsr     @fg
        lda     c1_at
        eor     c1_fa
        and     #$F0
        beq     @end
        lda     #';'
        jsr     c1_put
@bg:    jsr     @bgc
@end:   lda     #'m'
        jsr     c1_put
        lda     c1_at
        sta     c1_fa
        stz     c1_fa + 1
        rts
@all:   jsr     @csi
        lda     #'0'
        jsr     c1_put
        lda     #';'
        jsr     c1_put
        jsr     @fg
        lda     #';'
        jsr     c1_put
        bra     @bg
@csi:   lda     #$1B
        jsr     c1_put
        lda     #'['
        jmp     c1_put
@fg:    lda     c1_at
        and     #$08
        beq     :+
        lda     #'9'
        bra     :++
:       lda     #'3'
:       jsr     c1_put
        lda     c1_at
        A16                            ; (TAX takes B too: the colour's index cleared to 16 bits)
        and     #$0007
        tax
        A8
        lda     pc_ansi,x
        jmp     c1_put
@bgc:   lda     c1_at
        bpl     :+
        lda     #'1'
        jsr     c1_put
        lda     #'0'
        bra     :++
:       lda     #'4'
:       jsr     c1_put
        lda     c1_at
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        A16
        and     #$0007
        tax
        A8
        lda     pc_ansi,x
        jmp     c1_put

; c1_char: character A (code page 437) to the far end: $20-$7E as itself; the rest as its UTF-8 (CSF_UTF8) or its
; nearest ASCII (c1_u8, c1_as). A8 XY16; A, X changed, Y kept.
c1_char:
        .a8
        cmp     #' '
        bcc     @tab
        cmp     #$7F
        bcs     :+
        jmp     c1_put
:       sbc     #$7F - $20             ; (carry set) $7F-$FF: entries $20-$A0
@tab:   A16
        and     #$00FF
        tax
        lda     c1_fl
        and     #CSF_UTF8
        A8
        bne     :+
        lda     c1_as,x
        jmp     c1_put
:       A16
        txa
        sta     c1_t + 0               ; (x 3: the entry's)
        asl     a
        clc
        adc     c1_t
        tax
        A8
        jsr     c1_cols16x             ; (c1_t again)
        lda     c1_u8,x
        phx
        jsr     c1_put
        plx
        lda     c1_u8 + 1,x
        beq     @ret
        phx
        jsr     c1_put
        plx
        lda     c1_u8 + 2,x
        beq     @ret
        jmp     c1_put
@ret:   rts

; c1_mem: the copy, as large as COM1's size, made if there is none or the one there is too small (the one there freed
; first), the program it is used for noted (c1_own); filled with $FF (every cell unknown) if it is new or unknown.
; Carry set if no memory. A8 XY16; A, X and Y changed.
c1_mem:
        .a8
        jsr     c1_me
        sta     c1_own
        A16
        jsr     c1_size2               ; the pages: columns x rows x 2, rounded up
        stx     c1_t
        lda     #0
:       clc
        adc     c1_t
        dey
        bne     :-
        clc
        adc     #127                   ; (x 2 / 256, rounded up: + 127, / 128)
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     c1_t
        cmp     c1_cn
        beq     @have
        bcc     @have
        ldx     c1_cn
        beq     @new
        A8
        lda     #0
        sta     c1_cn
        sta     c1_cn + 1
        lda     #OWN_KERNEL
        ldx     c1_cpg
        KCALL   kt_mfree
@new:   A8
        lda     #OWN_KERNEL
        ldx     c1_t
        ldy     #MF_NOCROSS
        KCALL   kt_malloc
        bcc     :+
        rts
:       stx     c1_cpg
        ldx     c1_t
        stx     c1_cn
        lda     #$80
        sta     c1_inv
@have:  A8
        bit     c1_inv
        bpl     @ok
        stz     c1_inv
        A16
        lda     c1_cpg
        xba
        and     #$FF00
        sta     c1_cp
        lda     c1_cpg
        xba
        A8
        sta     c1_cp + 2
        A16
        lda     c1_cn                  ; (its bytes: within one bank, fewer than 65,536)
        xba
        and     #$FF00
        sta     a_j
        A8
        lda     #$FF
        ldy     #0
:       sta     [c1_cp],y
        iny
        cpy     a_j
        bne     :-
@ok:    clc
        rts

; c1_spin: (2.14, oodos issue 189: c1_end's loop made a routine) the 0-ended string at X (this bank) into COM1's
; ring byte by byte as room comes, never asleep (a program is ending). A8 XY16; A, X and Y changed.
c1_spin:
        .a8
        txy
@byte:  lda     a:0,y
        beq     @ret
:       php
        sei
        A16
        lda     #C1_RING
        clc
        adc     f:c1_tail
        sec
        sbc     f:c1_head
        bne     :+
        A8
        plp                            ; (full: the handler empties it, interrupts on)
        bra     :-
:       .a16
        lda     f:c1_head
        and     #C1_RING - 1
        tax
        lda     f:c1_head
        inc     a
        sta     f:c1_head
        A8
        lda     a:0,y
        sta     f:c1_rb,x
        lda     f:c1_ier
        ora     #UART_IER_THRE
        sta     f:c1_ier
        sta     f:COM1 + UART_IER
        plp
        iny
        bra     @byte
@ret:   rts

; c1_tname: (2.14, oodos issue 189) c1_tb made the title of the process whose record is X (bank 1's): ESC ] 2 ; its
; PR_NAME to its first '.', at most C1_NAME characters, each that isn't a character from ! to ~, or is a ;, as _ (as
; term.s's dg_name gives a debug marker's name, so the two agree), then BEL, 0-ended. A8 XY16; A, X and Y changed.
c1_tname:
        .a8
        ldy     #0
:       lda     s_title,y
        sta     c1_tb,y
        iny
        cpy     #4
        bcc     :-
        lda     #C1_NAME
        sta     c1_tn
@c:     lda     f:B1 + PR_NAME,x
        beq     @end
        cmp     #'.'
        beq     @end
        cmp     #'!'
        bcc     @sub
        cmp     #'~' + 1
        bcs     @sub
        cmp     #';'
        bne     @keep
@sub:   lda     #'_'
@keep:  sta     c1_tb,y
        iny
        inx
        dec     c1_tn
        bne     @c
@end:   lda     #$07
        sta     c1_tb,y
        lda     #0
        sta     c1_tb + 1,y
        rts
        .assert C1_NAME < 16, error, "c1_tname: within PR_NAME's 16 bytes"

; --- a program's end (TC_END) ---------------------------------------------------------------------------------------

; c1_end: K_PROG, ending: if it wrote the cells COM1 shows, s_reset to the far end (byte by byte as room comes, never
; asleep: the program is ending), the copy unknown; if the copy was last used for it and no one holds COM1's console
; lock (no one in the middle of using it), the copy freed.
c1_end:
        .a8
        jsr     x_pend                 ; ((2.14, oodos issue 96) a sixel image it left open on the main screen closed)
        A16
        lda     f:K_PROG
        tax
        A8
        lda     f:B1 + PR_ID,x
        sta     c1_t
        cmp     c1_who
        bne     @own
        stz     c1_who
        stz     c1_tpend
        lda     #$80
        trb     dg_c1fs                ; ((2.14, oodos issue 169) the debug channel's lines on COM1 plain again)
        sta     c1_inv
        ldx     #.loword(s_reset)
        jsr     c1_spin
        A16                            ; ((2.14, oodos issue 189) then its parent's title: what COM1 goes back to,
        lda     f:K_PROG               ;   the shell for a program it ran; none for a program of OODOS's own)
        tax
        A8
        lda     f:B1 + PR_PARENT,x
        cmp     #OWN_KERNEL + 1
        bcc     @own
        A16
        and     #$00FF
        tay
        ldx     #.loword(k_procs)      ; (its record: ID n is the nth, as sched.s's k_rec finds it)
:       dey
        beq     :+
        txa
        clc
        adc     #PR_SIZE
        tax
        bra     :-
:       A8
        jsr     c1_tname
        ldx     #.loword(c1_tb)
        jsr     c1_spin
@own:   lda     c1_t
        cmp     c1_own
        bne     @ret
        stz     c1_own
        A16
        lda     f:cl_own + SL_SIZE * T_COM1 + SL_OWN
        bne     @ret16
        ldx     c1_cn
        beq     @ret16
        stz     c1_cn
        A8
        lda     #OWN_KERNEL
        ldx     c1_cpg
        KCALL   kt_mfree
@ret16: A8
@ret:   rts

        .segment "TRODATA"
; The ask (the head): the size, the cursor far down and right and its place, its place before and after a box
; character in UTF-8 (U+2500), back where it was with what it wrote erased, then DA1 last.
; (The character's test at the line's start, CR first: a cursor left at the last column, as a full screen leaves it,
; wouldn't move there for any character. The line is cleared after it, then the cursor put back.)
s_probe:        .byte   $1B, "[18t", $1B, "7", $1B, "[999;999H", $1B, "[6n", $1B, "8", $0D, $1B, "[6n"
                .byte   $E2, $94, $80, $1B, "[6n", $0D, $1B, "[K", $1B, "8", $1B, "[c", 0
; At a program's end: the mouse's reports off, the colours, the cursor shown in the terminal's own shape, the first
; screen.
s_reset:        .byte   $1B, "[?1006l", $1B, "[?1002l", $1B, "[0m", $1B, "[0 q", $1B, "[?25h", $1B, "[?1049l", 0
s_el:           .byte   $1B, "[K", 0
s_title:        .byte   $1B, "]2;"    ; (2.14, oodos issue 189) an xterm title's start (c1_tname's 4 bytes)
pc_ansi:        .byte   "04261537"     ; the PC's colours 0-7 as ANSI's (1 blue in the PC's, red in ANSI's)
; Code page 437's $00-$1F and $7F-$FF, in that order (161 entries): each as UTF-8 (3 bytes, 0s after a shorter one),
; and as the nearest ASCII (a frame's lines + - |, shades and blocks #, arrows < > ^ v, a letter without its accent).
c1_u8:
        .byte   $20, $00, $00, $E2, $98, $BA, $E2, $98, $BB, $E2, $99, $A5, $E2, $99, $A6, $E2, $99, $A3, $E2, $99
        .byte   $A0, $E2, $80, $A2
        .byte   $E2, $97, $98, $E2, $97, $8B, $E2, $97, $99, $E2, $99, $82, $E2, $99, $80, $E2, $99, $AA, $E2, $99
        .byte   $AB, $E2, $98, $BC
        .byte   $E2, $96, $BA, $E2, $97, $84, $E2, $86, $95, $E2, $80, $BC, $C2, $B6, $00, $C2, $A7, $00, $E2, $96
        .byte   $AC, $E2, $86, $A8
        .byte   $E2, $86, $91, $E2, $86, $93, $E2, $86, $92, $E2, $86, $90, $E2, $88, $9F, $E2, $86, $94, $E2, $96
        .byte   $B2, $E2, $96, $BC
        .byte   $E2, $8C, $82, $C3, $87, $00, $C3, $BC, $00, $C3, $A9, $00, $C3, $A2, $00, $C3, $A4, $00, $C3, $A0
        .byte   $00, $C3, $A5, $00
        .byte   $C3, $A7, $00, $C3, $AA, $00, $C3, $AB, $00, $C3, $A8, $00, $C3, $AF, $00, $C3, $AE, $00, $C3, $AC
        .byte   $00, $C3, $84, $00
        .byte   $C3, $85, $00, $C3, $89, $00, $C3, $A6, $00, $C3, $86, $00, $C3, $B4, $00, $C3, $B6, $00, $C3, $B2
        .byte   $00, $C3, $BB, $00
        .byte   $C3, $B9, $00, $C3, $BF, $00, $C3, $96, $00, $C3, $9C, $00, $C2, $A2, $00, $C2, $A3, $00, $C2, $A5
        .byte   $00, $E2, $82, $A7
        .byte   $C6, $92, $00, $C3, $A1, $00, $C3, $AD, $00, $C3, $B3, $00, $C3, $BA, $00, $C3, $B1, $00, $C3, $91
        .byte   $00, $C2, $AA, $00
        .byte   $C2, $BA, $00, $C2, $BF, $00, $E2, $8C, $90, $C2, $AC, $00, $C2, $BD, $00, $C2, $BC, $00, $C2, $A1
        .byte   $00, $C2, $AB, $00
        .byte   $C2, $BB, $00, $E2, $96, $91, $E2, $96, $92, $E2, $96, $93, $E2, $94, $82, $E2, $94, $A4, $E2, $95
        .byte   $A1, $E2, $95, $A2
        .byte   $E2, $95, $96, $E2, $95, $95, $E2, $95, $A3, $E2, $95, $91, $E2, $95, $97, $E2, $95, $9D, $E2, $95
        .byte   $9C, $E2, $95, $9B
        .byte   $E2, $94, $90, $E2, $94, $94, $E2, $94, $B4, $E2, $94, $AC, $E2, $94, $9C, $E2, $94, $80, $E2, $94
        .byte   $BC, $E2, $95, $9E
        .byte   $E2, $95, $9F, $E2, $95, $9A, $E2, $95, $94, $E2, $95, $A9, $E2, $95, $A6, $E2, $95, $A0, $E2, $95
        .byte   $90, $E2, $95, $AC
        .byte   $E2, $95, $A7, $E2, $95, $A8, $E2, $95, $A4, $E2, $95, $A5, $E2, $95, $99, $E2, $95, $98, $E2, $95
        .byte   $92, $E2, $95, $93
        .byte   $E2, $95, $AB, $E2, $95, $AA, $E2, $94, $98, $E2, $94, $8C, $E2, $96, $88, $E2, $96, $84, $E2, $96
        .byte   $8C, $E2, $96, $90
        .byte   $E2, $96, $80, $CE, $B1, $00, $C3, $9F, $00, $CE, $93, $00, $CF, $80, $00, $CE, $A3, $00, $CF, $83
        .byte   $00, $C2, $B5, $00
        .byte   $CF, $84, $00, $CE, $A6, $00, $CE, $98, $00, $CE, $A9, $00, $CE, $B4, $00, $E2, $88, $9E, $CF, $86
        .byte   $00, $CE, $B5, $00
        .byte   $E2, $88, $A9, $E2, $89, $A1, $C2, $B1, $00, $E2, $89, $A5, $E2, $89, $A4, $E2, $8C, $A0, $E2, $8C
        .byte   $A1, $C3, $B7, $00
        .byte   $E2, $89, $88, $C2, $B0, $00, $E2, $88, $99, $C2, $B7, $00, $E2, $88, $9A, $E2, $81, $BF, $C2, $B2
        .byte   $00, $E2, $96, $A0
        .byte   $C2, $A0, $00
c1_as:
        .byte   $20, $3A, $3A, $76, $2A, $2A, $2A, $6F, $6F, $6F, $6F, $2A, $2A, $64, $64, $2A
        .byte   $3E, $3C, $7C, $21, $50, $53, $23, $7C, $5E, $76, $3E, $3C, $4C, $2D, $5E, $76
        .byte   $5E, $43, $75, $65, $61, $61, $61, $61, $63, $65, $65, $65, $69, $69, $69, $41
        .byte   $41, $45, $61, $41, $6F, $6F, $6F, $75, $75, $79, $4F, $55, $63, $4C, $59, $50
        .byte   $66, $61, $69, $6F, $75, $6E, $4E, $61, $6F, $3F, $2D, $2D, $32, $34, $21, $3C
        .byte   $3E, $23, $23, $23, $7C, $2B, $2B, $2B, $2B, $2B, $2B, $7C, $2B, $2B, $2B, $2B
        .byte   $2B, $2B, $2B, $2B, $2B, $2D, $2B, $2B, $2B, $2B, $2B, $2B, $2B, $2B, $2D, $2B
        .byte   $2B, $2B, $2B, $2B, $2B, $2B, $2B, $2B, $2B, $2B, $2B, $2B, $23, $23, $23, $23
        .byte   $23, $61, $73, $47, $70, $53, $73, $75, $74, $46, $4F, $4F, $64, $38, $66, $65
        .byte   $6E, $3D, $2B, $3E, $3C, $7C, $7C, $2F, $7E, $6F, $6F, $6F, $76, $6E, $32, $23
        .byte   $20

; --- (2.14, oodos issue 96) sixel images on COM1 (TC_PRE, TC_SIXF), and layer 1 (TC_L1) ----------------------------
; A sixel string (ESC P ... q ... ESC \) a program writes on COM1 goes to the far end as it is when the far end's last
; ask found it draws sixel images (its answer to ESC [ c had 4: CSF_SIXEL); otherwise it is not sent, from its ESC to
; its ESC \, and the rest of the line is. If nothing has asked since the boot, the first line that starts a DCS asks
; first (TC_PRE, before COM1's console lock is taken: c1_ask takes it), once: the answer is kept until COM1's next ask.
; A DCS whose q comes in a later line than its ESC P has its start sent already. A string is the program's that began
; it (f_own): another program's lines meanwhile go as they are. Without TERM.BIN every byte is sent, as before.

F_GND           = 0                    ; f_st: plain,
F_ESC           = 1                    ;   after ESC,
F_DCS           = 2                    ;   ESC P's numbers,
F_SIX           = 3                    ;   in a sixel string, dropped,
F_SIXE          = 4                    ;   an ESC in it

; c1_pre: TC_PRE. A8 XY16; A, X and Y changed.
c1_pre:
        .a8
        bit     c1_asked
        bmi     @ret
        A16
        lda     f:cw_n
        sta     f_n
        A8
        ldy     #0
@look:  iny
        cpy     f_n
        bcs     @ret
        lda     [cw_p],y
        cmp     #'P'
        bne     @look
        dey
        lda     [cw_p],y
        iny
        cmp     #$1B
        bne     @look
        jsr     c1_keep
        jsr     c1_ask
        jmp     c1_back
@ret:   rts

; c1_sixf: TC_SIXF: each byte of the line (cw_n at [cw_p]) flagged in t_c1x, bit 7 sent, and c_skip's bit 7 set, if
; any is dropped; nothing flagged (c_skip as it was, every byte sent) if none is. A8 XY16; A, X and Y changed.
c1_sixf:
        .a8
        lda     c1_fl
        and     #CSF_SIXEL
        jne     @ret                   ; (the far end draws them: every byte as it is)
        lda     f_st
        cmp     #F_DCS
        bcc     :+
        jsr     c1_me                  ; (inside another's string: this line as it is)
        cmp     f_own
        jne     @ret
:       A16
        lda     f:cw_n
        sta     f_n
        A8
        stz     c1_t                   ; (bit 7: a byte dropped)
        ldy     #0
@one:   cpy     f_n
        jcs     @done
        tyx
        lda     #$80
        sta     f:t_c1x,x              ; (sent, unless found otherwise)
        lda     [cw_p],y
        sta     f_b
        lda     f_st
        cmp     #F_SIX
        bcs     @in
        cmp     #F_DCS
        beq     @dcs
        cmp     #F_ESC
        beq     @esc
        lda     f_b                    ; plain
        cmp     #$1B
        jne     @next
@esc1:  lda     #F_ESC
        sta     f_st
        sty     f_beg
        jmp     @next
@esc:   lda     f_b
        cmp     #'P'
        bne     :+
        lda     #F_DCS
        sta     f_st
        bra     @next
:       cmp     #$1B
        beq     @esc1
        stz     f_st
        bra     @next
@dcs:   lda     f_b
        cmp     #'q'
        beq     @six
        cmp     #';'
        beq     @next
        cmp     #'0'
        bcc     :+
        cmp     #'9' + 1
        bcc     @next
:       stz     f_st                   ; (another DCS: sent as it is)
        cmp     #$1B
        beq     @esc1
        bra     @next
@six:   lda     #F_SIX                 ; a sixel string: dropped from its ESC (in this line) on
        sta     f_st
        jsr     c1_me
        sta     f_own
        ldx     f_beg
        sty     c1_c
:       cpx     c1_c
        bcs     @drop
        lda     #0
        sta     f:t_c1x,x
        inx
        bra     :-
@in:    cmp     #F_SIXE
        beq     @inesc
        lda     f_b
        cmp     #$1B
        bne     :+
        lda     #F_SIXE
        sta     f_st
        bra     @drop
:       cmp     #$18                   ; CAN and SUB end it
        beq     @end
        cmp     #$1A
        beq     @end
        bra     @drop
@inesc: lda     f_b
        cmp     #'\'
        beq     @end
        lda     #F_SIX                 ; (an ESC and another byte inside it: still the string's)
        sta     f_st
        bra     @drop
@end:   stz     f_st
@drop:  tyx
        lda     #0
        sta     f:t_c1x,x
        lda     #$80
        sta     c1_t
@next:  iny
        jmp     @one
@done:  stz     f_beg                  ; (an ESC P begun in an earlier line: its start the line's)
        stz     f_beg + 1
        bit     c1_t
        bpl     @ret
        lda     #$80
        sta     f:c_skip
@ret:   rts

; c1_l1: TC_L1: (video.s's con_regs, the display given back) the shown terminal's CTRL again (x_ctl: its sprites, and
; layer 1 off). The shown terminal is the one loaded (no entry is under way for another). (2.14.1, oodos issue 246) The
; image kept from before the program is dropped, as a clear drops it (x_free): kept, the next picture went on from its
; rows and scrolled the screen away. With no image left, layer 1 has nothing to show (2.14's x_l1f here is gone). A8
; XY16; A and Y changed.
c1_l1:
        .a8
        jsr     x_free
        jsr     x_ctl
        rts
