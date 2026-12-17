; term.s: TERM.BIN, the console's terminal (OODOS 2.11, oodos issue 90; the plan: the oocs wiki's "oodos-terminals",
; K1): the screen's side of the console, in a bank of its own, so the kernel's bank 1 keeps its room for what must be
; there. Linked with the kernel (kernel.cfg's TERM area: its own file, TERM.BIN, at TERM_BASE, bank 3), put in the
; card's FAT root beside BOOT.BIN and OOFS.BIN, loaded at boot by fs.s's term_load (bin_load, as OOFS.BIN is: its
; pages taken as the kernel's), and called by JSL through its header's entries (TE_, kernel.inc).
;
; What it does: a character, or a line (a run of bytes: CON_OUT's, CON_WRITE's line, as console.s's cw_copy hands it
; over, one call a line) drawn on the screen (CR, LF, backspace and the tab move the cursor; the cursor's cell shown in
; the cursor's colours); the screen scrolled, its top row kept in the scrollback first; CON_CLEAR's screen; and the
; scrollback (console.s's head says how it works): its handles made at the start (TE_INIT), and what kbd.s's handler
; asked of it done, the view and its bar drawn (TE_RUN). The kernel keeps the rest: the console's state (sc_ on its
; direct page), its lock and waits, the calls, COM1's driver (every byte still goes there), the scrollback's keys
; (kbd.s: sb_up, sb_req, sb_end), and the plain console (console.s's scr_putc), which draws the boot's lines before
; TERM.BIN is loaded and a fault's report.
;
; How it reaches the kernel: its entries run on the kernel's direct page (D = OS_DP, set here; the console's state is
; there) with its own data bank (bank 3, its variables and constants: TBSS, TRODATA); the kernel's variables in bank 1
; by long addressing (f:); the kernel's routines by KCALL, a JSL to a far stub (console.s's kt_) with the data bank the
; kernel's, never by JSR. Linked with the kernel, it is the kernel's build's alone: its header's +6 is the build's
; stamp (tools/termstamp.py), which the kernel's tm_desc carries too, and another build's TERM.BIN is refused.
;
; Its state is in its bank, not the direct page; a terminal's cells, when there are more than the console's, will come
; from the page allocator.

        .include "kernel.inc"

        .import __TBSS_RUN__, __TBSS_SIZE__

ATTR_K          = $07                  ; the console's colours: light grey on black
ATTR_CUR        = $70                  ; (2.8) the cursor's cell: the colours swapped
ROWS            = 30
COLS            = 80
PITCH           = COLS * 2             ; a row's bytes: a character and its attribute a cell
ATTR_BAR        = $31                  ; the bar's colours: black on cyan, by layer 1's PALOFS 1 (video.s's palette's
ATTR_KEY        = $34                  ;   second slice: 1 black, 3 cyan, 4 red), the keys red

; KCALL: a kernel routine (its far stub, console.s's kt_) called with the kernel's data bank; this one's back after.
; Its registers as the routine takes and gives them; the carry kept (PLB changes N and Z only).
.macro KCALL stub
        phb
        pea     $0101                  ; (the kernel's bank, twice: both pulled)
        plb
        plb
        jsl     stub
        plb
.endmacro

        .segment "TERMHEAD"
        .byte   "TERM"                 ; +0
        .word   OFH_SIZE               ; +4: the header's length (OOFS.BIN's layout)
        .word   0                      ; +6: the build's stamp, written by tools/termstamp.py (kernel.inc)
        .word   TERM_BASE >> 8         ; +8: the page it is linked at
        .word   .loword((__TBSS_RUN__ + __TBSS_SIZE__ - TERM_BASE + 255) / 256) ; +10: every page it takes, the BSS's
        .word   .loword((__TBSS_RUN__ - TERM_BASE) / 256) ; +12: the BSS's first page (kernel.cfg aligns it)
        .word   ^TERM_BASE             ; +14: its data bank, its own
        jml     f:te_init              ; +16: the entries (TE_)
        jml     f:te_putc              ; +20
        jml     f:te_write             ; +24
        jml     f:te_cls               ; +28
        jml     f:te_run               ; +32
        jml     f:te_forget            ; +36
        .res    OFH_SIZE - 40, 0       ; +40: reserved
        .assert TE_INIT = 0 && TE_PUTC = 4 && TE_WRITE = 8 && TE_CLS = 12 && TE_RUN = 16 && TE_FORGET = 20, error, "TE_"

        .segment "TBSS"
t_ch:           .res    1              ; scr_putc's character
t_tmp:          .res    2              ; scr_at's
t_n:            .res    2              ; te_write's count
sb_head:        .res    2              ; (2.10) the scrollback: the ring's next row, 0 to SB_ROWS - 1
sb_n:           .res    2              ;   the lines kept, 0 to SB_ROWS
sb_back:        .res    2              ;   the lines the view is back from the screen, 0 at the end (the screen shown;
                                       ;   kbd.s reads it, and video.s's sb_off clears it, by long addressing)
sb_new:         .res    1              ;   bit 7: lines came below while looking back
sb_k:           .res    1              ;   the card's replies to wait for (sb_copy's, sb_host's)
sb_bad:         .res    1              ;   bit 7: a reply refused
sb_sv:          .res    7              ;   dp.s's state while the console uses the card: dpb, dp_kind and dp_wq, k_t0
sb_sh:          .res    2              ;   sb_copy's: the source's handle and row,
sb_sr:          .res    2
sb_dh:          .res    2              ;   the destination's handle and row,
sb_dr:          .res    2
sb_nr:          .res    2              ;   the rows
sb_t:           .res    4              ;   sb_mul's product
sb_v:           .res    2              ;   sb_show's line (from the oldest kept), sb_push's screen row
sb_i:           .res    2              ;   sb_show's view row, sb_push's rows left
sb_x:           .res    1              ;   sb_draw's attribute
sb_z:           .res    1              ;   sb_num's: bit 7, a digit said
sb_dry:         .res    1              ;   sb_draw's: bit 7, the bar measured, not written (sb_cell)
sb_ex:          .res    1              ;   sb_draw's: the cells too many for the row, taken from the gaps
sb_g:           .res    1              ;   sb_draw's: a gap's width

        .segment "TCODE"
        .a8
        .i16

; --- the entries --------------------------------------------------------------------------------------------------
; Each by the kernel's JSL, any widths, A, X, Y and the flags kept: on the kernel's direct page, the data bank this
; one's, A 8 bits and X and Y 16 (te_go), and back by te_ret.

.macro TENTER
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
.endmacro

te_ret:
        rep     #$30
        .a16
        .i16
        pld
        plb
        ply
        plx
        pla
        plp
        rtl
        .a8

; te_init: the scrollback's handles made, then the cursor's cell shown.
te_init:
        TENTER
        jsr     sb_init
        jsr     scr_show
        jmp     te_ret

; te_putc: A (8 bits) on the screen, the cursor's cell moving with it.
te_putc:
        TENTER
        jsr     scr_hide
        jsr     scr_putc
        jsr     scr_show
        jmp     te_ret

; te_write: X characters at [cw_p] (the kernel's direct page's: console.s's cw_copy) on the screen, the cursor's cell
; moving with them.
te_write:
        TENTER
        stx     t_n
        jsr     scr_hide
        ldy     #0
:       cpy     t_n
        bcs     :+
        lda     [cw_p],y
        jsr     scr_putc
        iny
        bra     :-
:       jsr     scr_show
        jmp     te_ret

; te_cls: CON_CLEAR's screen (scr_cls).
te_cls:
        TENTER
        jsr     scr_cls
        jmp     te_ret

; te_run: what kbd.s's handler asked of the scrollback, done (sb_do).
te_run:
        TENTER
        jsr     sb_do
        jmp     te_ret

; te_forget: (2.10, CON_FORGET, interface 5) the scrollback emptied: nothing asked, back at the end if looking back,
; and every line kept forgotten (the shell's CLEAR and ^L).
te_forget:
        TENTER
        php
        sei
        lda     #0
        sta     f:sb_end
        sta     f:sb_req
        sta     f:sb_req + 1
        plp
        A16
        lda     sb_back
        beq     :+
        jsr     sb_live
:       stz     sb_n
        stz     sb_head
        jmp     te_ret

; sb_init: (2.10, video.s's until 2.11) the scrollback's handles made: the ring of the lines kept (K_H_HIST, SB_ROWS
; rows, card memory alone: MEM_COPY fills it and reads it), the view (K_H_VIEW, 30 rows, the same) and the bar's text
; (K_H_BAR, cleared, so every cell is colour 0 and transparent, held through the aperture: sb_bar), then sb_up. A
; refusal leaves the console without a scrollback, as before 2.10. A8 XY16; A, X and Y changed.
sb_init:
        .a8
        .i16
        A16
        lda     #K_H_HIST              ; MEM_ALLOC by hand: the ring is past 64 KB
        sta     f:dp_cmd + DP_CR_ARGS
        lda     #.loword(SB_ROWS * 160)
        sta     f:dp_cmd + DP_CR_ARGS + 2
        lda     #.hiword(SB_ROWS * 160)
        sta     f:dp_cmd + DP_CR_ARGS + 4
        lda     #0
        sta     f:dp_cmd + DP_CR_ARGS + 6 ; (no flags, +7 0)
        A8
        lda     #DP_MEM_ALLOC
        ldx     #8
        KCALL   kt_dp_hdr
        KCALL   kt_vd_do
        bcs     @ret
        ldx     #K_H_VIEW
        ldy     #SB_TEXT_SIZE
        lda     #0
        KCALL   kt_vd_alloc
        bcs     @ret
        ldx     #K_H_BAR
        ldy     #SB_TEXT_SIZE
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        KCALL   kt_vd_alloc
        bcs     @ret
        ldx     #K_H_BAR
        KCALL   kt_vd_host
        bcs     @ret
        ldx     #2
:       lda     vd_ap,x
        sta     sb_bar,x
        dex
        bpl     :-
        lda     #$80
        sta     f:sb_up
@ret:   rts

; --- the screen ----------------------------------------------------------------------------------------------------
; scr_putc: A on the screen: CR, LF and backspace move the cursor, (2.11, oodos#89) and a tab to the next multiple of
; 8, stopping at the last column, the cells it passes left as they are; other control characters show nothing. X and
; Y kept, and A but for backspace.
scr_putc:
        cmp     #$0D
        bne     :+
        stz     sc_col
        rts
:       cmp     #$0A
        beq     scr_lf
        cmp     #$08
        bne     :+
        lda     sc_col
        beq     @none
        dec     sc_col
@none:  rts
:       cmp     #$09
        bne     :+
        lda     sc_col                 ; (2.11) a tab: to the next multiple of 8,
        ora     #7
        inc     a
        cmp     #COLS
        bcc     @tab
        lda     #COLS - 1              ;   or the last column, never on to the next line
@tab:   sta     sc_col
        lda     #$09
        rts
:       cmp     #' '
        bcc     @none
        phy
        sta     t_ch
        jsr     scr_at
        lda     t_ch
        sta     [sc_cur]
        ldy     #1
        lda     #ATTR_K
        sta     [sc_cur],y
        ply
        inc     sc_col
        lda     sc_col
        cmp     #COLS
        bcc     @none
        stz     sc_col                 ; past the last column: on to the next line
        ; (on into scr_lf)

; scr_lf: the cursor down a line; on the last, the screen scrolled, (2.10) its top row kept first (sb_push). Looking
; back, layer 0 shows the view, so its VSCROLL is left at the view's 0 (sb_live puts the screen's back). A, X and Y
; kept.
scr_lf:
        pha
        phy
        inc     sc_row
        lda     sc_row
        cmp     #ROWS
        bcc     @done
        dec     sc_row                 ; the last row again,
        A16
        lda     #1
        jsr     sb_push                ; (2.10) the top row into the scrollback, before it is cleared
        A8
        lda     sc_top
        inc     a
        cmp     #ROWS
        bcc     :+
        lda     #0
:       sta     sc_top                 ;   the surface's next row at the top,
        jsr     scr_clear_row          ;   the old top row, now the bottom, cleared
        A16
        lda     sb_back
        bne     @view
        lda     sc_top
        and     #$00FF
        asl     a
        asl     a
        asl     a
        asl     a                      ; 16 lines a row
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
@view:  A8
@done:  ply
        pla
        rts

; scr_cls: (2.8, CON_CLEAR) if the screen is up, every row cleared and the cursor home, the scroll left where it is
; (the screen's top row is still sc_top's). (2.10) The rows to the cursor's (its own if anything is on it) kept in the
; scrollback first, as they show, the cursor's cell plain. A, X and Y kept.
scr_cls:
        bit     sc_on
        bpl     @none
        pha
        jsr     scr_hide
        lda     sc_col
        cmp     #1                     ; (carry: the cursor's row has something on it)
        lda     sc_row
        adc     #0
        beq     :+
        A16
        and     #$00FF
        jsr     sb_push
        A8
:       stz     sc_col
        lda     #ROWS - 1
        sta     sc_row
:       jsr     scr_clear_row
        dec     sc_row
        bpl     :-
        stz     sc_row
        jsr     scr_show
        pla
@none:  rts

; scr_hide, scr_show: (2.8) the cursor's cell in the console's colours, or in the cursor's (swapped), so the screen
; shows where the next character goes. A, X and Y kept.
scr_hide:
        pha
        lda     #ATTR_K
        bra     scr_attr
scr_show:
        pha
        lda     #ATTR_CUR
scr_attr:
        phy
        pha
        jsr     scr_at
        pla
        ldy     #1
        sta     [sc_cur],y
        ply
        pla
        rts

; scr_clear_row: the cursor's row, spaces in the console's colours. A, X and Y kept.
scr_clear_row:
        pha
        phy
        lda     sc_col
        pha
        stz     sc_col
        jsr     scr_at
        ldy     #0
:       lda     #' '
        sta     [sc_cur],y
        iny
        lda     #ATTR_K
        sta     [sc_cur],y
        iny
        cpy     #PITCH
        bcc     :-
        pla
        sta     sc_col
        ply
        pla
        rts

; scr_at: sc_cur at the cursor's cell, the surface's row (sc_top + sc_row) mod 30. A, X and Y kept.
scr_at:
        pha
        lda     sc_top
        clc
        adc     sc_row
        cmp     #ROWS
        bcc     :+
        sbc     #ROWS
:       A16
        and     #$00FF
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a                      ; x 32
        sta     t_tmp
        asl     a
        asl     a                      ; x 128
        clc
        adc     t_tmp                  ; x 160, a row's bytes
        sta     t_tmp
        lda     sc_col
        and     #$00FF
        asl     a
        clc
        adc     t_tmp
        clc
        adc     sc_cells
        sta     sc_cur
        A8
        lda     sc_cells + 2
        adc     #0
        sta     sc_cur + 2
        pla
        rts

; --- (2.10) the scrollback ------------------------------------------------------------------------------------------
; (The head of this file says how it works.) The lines kept are numbered from the oldest, 0 to sb_n - 1, in the ring
; from row sb_head - sb_n (mod SB_ROWS); the screen's rows follow them, sb_n to sb_n + 29. Looking back sb_back lines,
; the view's top row is line sb_n - sb_back.

; sb_do: what kbd.s's handler asked of the scrollback done (sb_req, sb_end), by a process inside a console call: the
; end first, then the lines back or forward, sb_back kept from 0 to sb_n. A move that needs the card while it is
; another's is left asked for, for the next call. Nothing asked while the screen isn't the console's. Any widths; A, X,
; Y and the flags kept.
sb_do:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        A8
        lda     f:sb_req
        ora     f:sb_req + 1
        ora     f:sb_end
        bne     :+
        jmp     @ret
:       lda     f:sb_up
        and     sc_on
        bmi     @take
        jmp     @drop                  ; (no scrollback, or the screen isn't the console's)
@take:  php                            ; what was asked, taken with the handler held off
        sei
        A16
        lda     f:sb_req
        tax
        lda     #0
        sta     f:sb_req
        A8
        lda     f:sb_end
        pha
        lda     #0
        sta     f:sb_end
        pla
        plp
        asl     a
        bcc     @move                  ; (bit 7: the end)
        A16
        lda     sb_back
        beq     @move
        jsr     sb_live
@move:  A16
        txa
        beq     @ret
        clc
        adc     sb_back                ; the line asked for: 0 at least,
        bpl     :+
        lda     #0
:       cmp     sb_n                   ;   sb_n at most
        bcc     :+
        lda     sb_n
:       cmp     sb_back
        beq     @ret
        cmp     #0
        bne     @back
        jsr     sb_live                ; forward to the end
        bra     @ret
@back:  pha
        jsr     sb_can
        pla
        bcc     :+
        A8                             ; the card another's: asked again, for the next call
        php
        sei
        A16
        txa
        clc
        adc     f:sb_req
        sta     f:sb_req
        A8
        plp
        A16
        bra     @ret
:       ldy     sb_back
        sta     sb_back
        cpy     #0
        bne     :+
        A8
        stz     sb_new                 ; (from the end: no new lines yet)
        A16
:       jsr     sb_go
        jsr     sb_show
        bcs     @fail
        jsr     sb_draw
        jsr     sb_look
        jsr     sb_stop
        bra     @ret
@fail:  jsr     sb_stop
        jsr     sb_live
        bra     @ret
@drop:  php
        sei
        lda     #0
        sta     f:sb_end
        sta     f:sb_req
        sta     f:sb_req + 1
        plp
@ret:   A16
        ply
        plx
        pla
        plp
        rts

; sb_can: carry clear if the console may use the video card now: its scrollback up, the screen the console's, and the
; card's lock free (no call of the video group under way, so nothing waits in its ring). Any widths; A changed.
sb_can:
        php
        sep     #$20
        .a8
        lda     f:sb_up
        bpl     @no
        bit     sc_on
        bpl     @no
        lda     f:vd_lk + SL_OWN
        ora     f:vd_lk + SL_OWN + 1
        bne     @no
        plp
        clc
        rts
@no:    plp
        sec
        rts

; sb_go: dp.s's state for a wait (dpb, dp_kind and dp_wq, k_t0) kept, since a process asleep in its own wait has
; them on its stack and may be the one interrupted only by a fault's report; then the video card the card in use, its
; waits polled (dp_nosl). sb_stop: put back. Any widths; A, X, Y and the flags kept.
sb_go:
        php
        sep     #$20
        .a8
        pha
        lda     dpb
        sta     sb_sv
        lda     dpb + 1
        sta     sb_sv + 1
        lda     dpb + 2
        sta     sb_sv + 2
        lda     f:dp_kind
        sta     sb_sv + 3
        lda     f:dp_wq
        sta     sb_sv + 4
        lda     k_t0
        sta     sb_sv + 5
        lda     k_t0 + 1
        sta     sb_sv + 6
        lda     #$80
        sta     f:dp_nosl
        stz     sb_k
        stz     sb_bad
        KCALL   kt_vd_use
        pla
        plp
        rts
sb_stop:
        php
        sep     #$20
        .a8
        pha
        lda     sb_sv
        sta     dpb
        lda     sb_sv + 1
        sta     dpb + 1
        lda     sb_sv + 2
        sta     dpb + 2
        lda     sb_sv + 3
        sta     f:dp_kind
        lda     sb_sv + 4
        sta     f:dp_wq
        lda     sb_sv + 5
        sta     k_t0
        lda     sb_sv + 6
        sta     k_t0 + 1
        lda     #0
        sta     f:dp_nosl
        pla
        plp
        rts

; sb_push: A (16 bits, 1 to 30) rows from the screen's top kept in the scrollback, in order, if the card may be used
; (sb_can; else they aren't kept): copied on the card into the ring, in a run or two (where the screen's surface or
; the ring wraps), then the text surface held again (sb_host). Looking back, the view stays where it was, its lines
; that many further back (to sb_n at most), new lines said on the bar. A16 XY16; A changed, X and Y kept.
sb_push:
        .a16
        .i16
        phx
        phy
        sta     sb_i
        jsr     sb_can
        bcc     :+
        jmp     @ret
:       jsr     sb_go
        lda     sc_top
        and     #$00FF
        sta     sb_v                   ; the screen's top row on its surface
@run:   lda     sb_i
        bne     :+
        jmp     @host
:       lda     #ROWS                  ; a run: to the surface's end,
        sec
        sbc     sb_v
        cmp     sb_i
        bcc     :+
        lda     sb_i                   ;   the rows left,
:       sta     sb_nr
        lda     #SB_ROWS               ;   the ring's end
        sec
        sbc     sb_head
        cmp     sb_nr
        bcs     :+
        sta     sb_nr
:       lda     #K_H_TEXT
        sta     sb_sh
        lda     sb_v
        sta     sb_sr
        lda     #K_H_HIST
        sta     sb_dh
        lda     sb_head
        sta     sb_dr
        jsr     sb_copy
        lda     sb_head                ; the ring on,
        clc
        adc     sb_nr
        cmp     #SB_ROWS
        bcc     :+
        sbc     #SB_ROWS
:       sta     sb_head
        lda     sb_n                   ;   the lines kept, SB_ROWS at most,
        clc
        adc     sb_nr
        cmp     #SB_ROWS
        bcc     :+
        lda     #SB_ROWS
:       sta     sb_n
        lda     sb_back                ;   the view as far back as it was
        beq     @next
        clc
        adc     sb_nr
        cmp     sb_n
        bcc     :+
        lda     sb_n
:       sta     sb_back
        A8
        lda     #$80
        sta     sb_new
        A16
@next:  lda     sb_v
        clc
        adc     sb_nr
        cmp     #ROWS
        bcc     :+
        sbc     #ROWS
:       sta     sb_v
        lda     sb_i
        sec
        sbc     sb_nr
        sta     sb_i
        jmp     @run
@host:  jsr     sb_host
        bcs     @fail
        lda     sb_back
        beq     :+
        jsr     sb_draw                ; (the bar's count and its new lines)
:       jsr     sb_stop
        bra     @ret
@fail:  jsr     sb_stop
        jsr     sb_live
@ret:   ply
        plx
        rts

; sb_show: the view made for sb_back (1 to sb_n): its 30 rows copied on the card from the ring (the lines kept) and
; from the screen (the rows after them), in runs that stop where either wraps, then the text surface held again
; (sb_host). Carry set if the card refused. A16 XY16; A, X and Y changed.
sb_show:
        .a16
        .i16
        lda     sb_n
        sec
        sbc     sb_back
        sta     sb_v                   ; the view's top line
        stz     sb_i                   ; the view's row
@run:   lda     sb_i
        cmp     #ROWS
        bcc     :+
        jmp     sb_host
:       lda     #K_H_VIEW
        sta     sb_dh
        lda     sb_i
        sta     sb_dr
        lda     #ROWS
        sec
        sbc     sb_i
        sta     sb_nr                  ; the view's rows left, at most
        lda     sb_v
        cmp     sb_n
        bcs     @scr
        lda     #K_H_HIST              ; a line kept: no further than the last kept,
        sta     sb_sh
        lda     sb_n
        sec
        sbc     sb_v
        cmp     sb_nr
        bcs     :+
        sta     sb_nr
:       lda     sb_head                ;   its ring row, sb_head - sb_n + the line (mod SB_ROWS),
        clc
        adc     sb_v
        sec
        sbc     sb_n
        bcs     :+
        adc     #SB_ROWS
:       sta     sb_sr
        lda     #SB_ROWS               ;   and no further than the ring's end
        sec
        sbc     sb_sr
        bra     @fit
@scr:   lda     #K_H_TEXT              ; a row of the screen's: its surface's row,
        sta     sb_sh
        lda     sb_v
        sec
        sbc     sb_n
        sta     sb_sr
        lda     sc_top
        and     #$00FF
        clc
        adc     sb_sr
        cmp     #ROWS
        bcc     :+
        sbc     #ROWS
:       sta     sb_sr
        lda     #ROWS                  ;   no further than the surface's end
        sec
        sbc     sb_sr
@fit:   cmp     sb_nr
        bcs     :+
        sta     sb_nr
:       jsr     sb_copy
        lda     sb_i
        clc
        adc     sb_nr
        sta     sb_i
        lda     sb_v
        clc
        adc     sb_nr
        sta     sb_v
        jmp     @run

; sb_copy: MEM_COPY of sb_nr rows from handle sb_sh's row sb_sr to sb_dh's row sb_dr, sent; its reply counted, for
; sb_host to wait for. A16 XY16; A and X changed, Y kept.
sb_copy:
        .a16
        .i16
        lda     sb_sh
        sta     f:dp_cmd + DP_CR_ARGS    ; +0-1 the source,
        lda     sb_sr
        jsr     sb_mul
        lda     sb_t
        sta     f:dp_cmd + DP_CR_ARGS + 2 ; +2-5 its offset,
        lda     sb_t + 2
        sta     f:dp_cmd + DP_CR_ARGS + 4
        lda     sb_dh
        sta     f:dp_cmd + DP_CR_ARGS + 6 ; +6-7 the destination,
        lda     sb_dr
        jsr     sb_mul
        lda     sb_t
        sta     f:dp_cmd + DP_CR_ARGS + 8 ; +8-11 its offset,
        lda     sb_t + 2
        sta     f:dp_cmd + DP_CR_ARGS + 10
        lda     sb_nr
        jsr     sb_mul
        lda     sb_t
        sta     f:dp_cmd + DP_CR_ARGS + 12 ; +12-15 the bytes
        lda     sb_t + 2
        sta     f:dp_cmd + DP_CR_ARGS + 14
        A8
        phy
        lda     #DP_MEM_COPY
        ldx     #16
        KCALL   kt_dp_hdr
        KCALL   kt_dp_send
        ply
        inc     sb_k
        A16
        rts

; sb_host: MEM_HOST of the text surface sent, after the copies that named it (which handed it back to the card), and
; every reply counted waited for in order, polled: the last, MEM_HOST's, gives the surface's aperture address again
; (sc_cells), and the screen may be written once it has come. Carry set if any was refused, or didn't come: the
; scrollback is given up then (sb_up clear), a card that refuses these being one it can't use. A16 XY16; A, X and Y
; changed.
sb_host:
        .a16
        .i16
        lda     #K_H_TEXT
        sta     f:dp_cmd + DP_CR_ARGS
        A8
        lda     #DP_MEM_HOST
        ldx     #2
        KCALL   kt_dp_hdr
        KCALL   kt_dp_send
        inc     sb_k
@wait:  lda     #DP_EV_REPLY
        KCALL   kt_dp_wait
        bcc     :+
        lda     #$80
        sta     sb_bad
:       dec     sb_k
        bne     @wait
        bcs     :+                     ; (MEM_HOST's carry)
        ldx     #2
@addr:  lda     f:dp_ev + DP_ER_DATA,x
        sta     sc_cells,x
        dex
        bpl     @addr
:       bit     sb_bad
        bmi     :+
        A16
        clc
        rts
        .a8
:       lda     #0
        sta     f:sb_up
        A16
        sec
        rts

; sb_mul: sb_t (32 bits) A rows' bytes, A x 160. A16 XY16; A and X changed.
sb_mul:
        .a16
        .i16
        sta     sb_t
        stz     sb_t + 2
        ldx     #5
:       asl     sb_t
        rol     sb_t + 2
        dex
        bne     :-                     ; x 32
        lda     sb_t + 2
        pha
        lda     sb_t
        pha
        asl     sb_t
        rol     sb_t + 2
        asl     sb_t
        rol     sb_t + 2               ; x 128
        pla
        clc
        adc     sb_t
        sta     sb_t
        pla
        adc     sb_t + 2
        sta     sb_t + 2               ; x 160
        rts

; sb_look: layer 0 the view (VSCROLL 0: its rows in order), layer 1 the bar's text over the console's font, its
; colours the palette's second slice (PALOFS 1), then CTRL with layer 1 on. The handles and scrolls take at the next
; vertical blank, so the view and its bar come in one frame. A16 XY16; A and Y changed.
sb_look:
        .a16
        .i16
        lda     #K_H_VIEW
        ldy     #VIDEO_L0_MAP - VIDEO
        sta     [vb],y                 ; (16 bits: low, then high, which takes it)
        lda     #0
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y
        ldy     #VIDEO_L1_HSCROLL - VIDEO
        sta     [vb],y
        ldy     #VIDEO_L1_VSCROLL - VIDEO
        sta     [vb],y
        lda     #K_H_BAR
        ldy     #VIDEO_L1_MAP - VIDEO
        sta     [vb],y
        lda     f:fn_conh
        ldy     #VIDEO_L1_TILE - VIDEO
        sta     [vb],y
        A8
        lda     #VIDEO_TEXT80
        ldy     #VIDEO_L1_CONFIG - VIDEO
        sta     [vb],y
        lda     #1
        ldy     #VIDEO_L1_PALOFS - VIDEO
        sta     [vb],y
        lda     #VIDEO_ON_L0 | $04     ; (CTRL's bit 2: layer 1)
        ldy     #VIDEO_CTRL - VIDEO
        sta     [vb],y
        A16
        rts

; sb_live: back at the end: layer 0 the screen again, scrolled to its top row, layer 1 off; not looking back (sb_back
; 0). Only while the screen is the console's. Any widths; A, X, Y and the flags kept.
sb_live:
        php
        rep     #$30
        .a16
        .i16
        pha
        phy
        stz     sb_back
        lda     #K_H_TEXT
        ldy     #VIDEO_L0_MAP - VIDEO
        sta     [vb],y
        lda     sc_top
        and     #$00FF
        asl     a
        asl     a
        asl     a
        asl     a                      ; 16 lines a row
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y
        A8
        stz     sb_new
        lda     #VIDEO_ON_L0
        ldy     #VIDEO_CTRL - VIDEO
        sta     [vb],y
        A16
        ply
        pla
        plp
        rts

; sb_draw: the bar, layer 1's top row, written through the aperture: where the view is (sb_back of sb_n lines back),
; or that it is at the oldest line kept, or that new lines came below (sb_new); the keys in red; the rest of the row
; the bar's colours. Measured first: the words' gaps (SBC_GAP) narrowed, none below two spaces, by what the numbers
; take past the row ("1,000 of 1,000" is six cells more than "28 of 72"). Any widths; A, X, Y and the flags kept.
sb_draw:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        A8
        ldx     #.loword(s_bar_new)
        bit     sb_new
        bmi     @have
        ldx     #.loword(s_bar_back)
        A16
        lda     sb_back
        cmp     sb_n
        A8
        bcc     @have
        ldx     #.loword(s_bar_old)
@have:  phx
        lda     #$80                   ; measured: its cells past the row's, sb_ex
        sta     sb_dry
        stz     sb_ex
        jsr     @line
        stz     sb_dry
        A16
        tya
        sec
        sbc     #PITCH
        bcs     :+
        lda     #0
:       lsr     a                      ; (2 bytes a cell)
        A8
        sta     sb_ex
        plx
        jsr     @line                  ; then written
@pad:   cpy     #PITCH
        bcs     @done
        lda     #' '
        jsr     sb_cell
        bra     @pad
@done:  A16
        ply
        plx
        pla
        plp
        rts

; (sb_draw's) the words at X on the bar, from its first cell; Y past the last. A8 XY16; A and X changed.
        .a8                            ; (@line's: entered A8)
@line:  ldy     #0
        lda     #ATTR_BAR
        sta     sb_x
@next:  lda     a:0,x
        bne     :+
        rts
:       inx
        cmp     #SBC_KEY
        bne     :+
        lda     #ATTR_KEY
        sta     sb_x
        bra     @next
:       cmp     #SBC_TEXT
        bne     :+
        lda     #ATTR_BAR
        sta     sb_x
        bra     @next
:       cmp     #SBC_WHERE
        bne     :+
        A16
        lda     sb_back
        jsr     sb_num
        A8
        phx
        ldx     #.loword(s_bar_of)
        jsr     sb_str
        plx
        A16
        lda     sb_n
        jsr     sb_num
        A8
        bra     @next
:       cmp     #SBC_ROWS
        bne     :+
        A16
        lda     #SB_ROWS
        jsr     sb_num
        A8
        bra     @next
:       cmp     #SBC_GAP
        bne     @cell
        lda     a:0,x                  ; a gap: its width, less what is too many (down to 2)
        inx
        sta     sb_g
@nar:   lda     sb_g
        cmp     #3
        bcc     @gap
        lda     sb_ex
        beq     @gap
        dec     sb_ex
        dec     sb_g
        bra     @nar
@gap:   lda     #' '
        jsr     sb_cell
        dec     sb_g
        bne     @gap
        jmp     @next
@cell:  jsr     sb_cell
        jmp     @next

; sb_str: the 0-ended string at X, in this bank, on the bar (sb_cell). A8 XY16; A and X changed.
sb_str:
        .a8
        .i16
:       lda     a:0,x
        beq     :+
        jsr     sb_cell
        inx
        bra     :-
:       rts

; sb_cell: A on the bar at Y (a cell's offset in its row), in sb_x's colours; Y the next cell's. Past the row's end,
; nothing; while sb_draw measures (sb_dry), only Y moved, past the row's end too. A8 XY16; A kept.
sb_cell:
        .a8
        .i16
        bit     sb_dry
        bpl     :+
        iny
        iny
        rts
:       cpy     #PITCH
        bcs     :+
        sta     [sb_bar],y
        iny
        pha
        lda     sb_x
        sta     [sb_bar],y
        pla
        iny
:       rts

; sb_num: A (16 bits) on the bar in decimal, no leading zeros, a comma before the thousands. A16 XY16; A changed, X
; kept.
sb_num:
        .a16
        .i16
        phx
        sta     sb_t
        A8
        stz     sb_z
        A16
        ldx     #0                     ; the power of ten's offset in sb_tens
@pow:   stz     sb_t + 2               ; its digit
@sub:   lda     sb_t
        cmp     sb_tens,x
        bcc     @dig
        sbc     sb_tens,x
        sta     sb_t
        inc     sb_t + 2
        bra     @sub
@dig:   lda     sb_t + 2
        bne     @say
        cpx     #(SB_DIGITS - 1) * 2   ; the units always
        beq     @say
        A8
        bit     sb_z
        A16
        bpl     @skip
@say:   A8
        lda     sb_t + 2
        ora     #'0'
        jsr     sb_cell
        lda     #$80
        sta     sb_z
        cpx     #2                     ; the thousands' digit: a comma after it
        bne     :+
        lda     #','
        jsr     sb_cell
:       A16
@skip:  inx
        inx
        cpx     #SB_DIGITS * 2
        bcc     @pow
        plx
        rts

        .segment "TRODATA"
; (2.10) The scrollback's bar (sb_draw): its words, with SBC_KEY and SBC_TEXT for the keys' colours and back,
; SBC_WHERE for "N of M", SBC_ROWS for SB_ROWS, SBC_GAP and a width for a gap that narrows when the row is too
; short for the words (sb_draw); code page 437's arrows ($1E up, $1F down, $18 and $19 the small ones).
SBC_KEY         = 1
SBC_TEXT        = 2
SBC_WHERE       = 3
SBC_ROWS        = 4
SBC_GAP         = 5
s_bar_back:     .byte   " ", $1E, " ", SBC_WHERE, " lines back", SBC_GAP, 4, SBC_KEY, "Shift+PgUp", SBC_TEXT, "/"
                .byte   SBC_KEY, "PgDn", SBC_TEXT, " page", SBC_GAP, 3, SBC_KEY, "Shift+", $18, $19, SBC_TEXT, " line"
                .byte   SBC_GAP, 3, SBC_KEY, "Esc", SBC_TEXT, " the end", 0
s_bar_old:      .byte   " ", $1E, " the oldest line kept (up to ", SBC_ROWS, ")", SBC_GAP, 4, SBC_KEY, "Shift+PgDn"
                .byte   SBC_TEXT, " forward", SBC_GAP, 3, SBC_KEY, "Esc", SBC_TEXT, " the end", 0
s_bar_new:      .byte   " ", $1E, " ", SBC_WHERE, " lines back", SBC_GAP, 4, $1F, " new lines below", SBC_GAP, 4
                .byte   SBC_KEY, "Shift+PgDn", SBC_TEXT, " forward", SBC_GAP, 3, SBC_KEY, "Esc", SBC_TEXT, " the end", 0
s_bar_of:       .byte   " of ", 0
sb_tens:        .word   10000, 1000, 100, 10, 1
SB_DIGITS       = (* - sb_tens) / 2
