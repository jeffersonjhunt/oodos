; term.s: TERM.BIN, the console's terminal (OODOS 2.11, oodos issue 90; the plan: the oocs wiki's "oodos-terminals",
; K1): the screen's side of the console, in a bank of its own, so the kernel's bank 1 keeps its room for what must be
; there. Linked with the kernel (kernel.cfg's TERM area: its own file, TERM.BIN, at TERM_BASE, bank 3), put in the
; card's FAT root beside BOOT.BIN and OOFS.BIN, loaded at boot by fs.s's term_load (bin_load, as OOFS.BIN is: its
; pages taken as the kernel's), and called by JSL through its header's entries (TE_, kernel.inc).
;
; What it does: a character, or a line (a run of bytes: CON_OUT's, CON_WRITE's line, as console.s's cw_copy hands it
; over, one call a line) drawn on the screen (CR, LF, backspace and the tab move the cursor; (2.11, oodos issue 91)
; the escape codes of group 1 act, below; the cursor's cell shown in its colours swapped); the screen scrolled, its top row kept in the scrollback first; CON_CLEAR's screen; and the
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
        .macpack longbranch

        .import __TBSS_RUN__, __TBSS_SIZE__
        ; (2.14, oodos issue 96) the sixel images' (termsx.s's)
        .import x_init, x_mine, x_wend, x_feed, x_start, x_free, x_stop, x_l1, x_scroll, x_tch, x_erase
        .import x_cprow
        .export sb_can, sb_go, sb_stop, sb_send, sb_wait, t_owned, t_ctl0, scr_lf, t_feed, t_full, t_ho, t_cellh
        .export t_nrow, t_ncol, t_ld, t_bg, t_wrap, t_bot, sb_back, sb_bad, t_c0, t_c1, t_s, t_d, t_p2
        .export i_has, i_top, i_nr, i_row

ATTR_K          = $07                  ; the console's colours: light grey on black
I_ROWS          = 160                  ; (2.14, oodos issue 96) the image ring's rows at most (termsx.s's)
T_NUMS          = 16                   ; (2.11) the numbers an escape code keeps (t_p); each held to 9,999
; (2.12, oodos issue 93) The screen's size isn't fixed: t_ncol columns and t_nrow rows, each row t_pitch bytes (a
; character and its attribute a cell), from the font's cell (te_size); 80 x 30 at the start.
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
        jml     f:te_reset             ; +40: (oodos issue 91)
        jml     f:te_size              ; +44: (2.12, oodos issue 93)
        jml     f:te_cells             ; +48
        jml     f:te_ptr               ; +52: (2.12, oodos issue 94)
        jml     f:te_pshape            ; +56: (2.13, oodos issue 140)
        jml     f:te_show              ; +60: (2.13, oodos issue 158)
        jml     f:te_open              ; +64
        jml     f:te_close             ; +68
        jml     f:te_dbg               ; +72: (2.14, oodos issue 169)
        jml     f:te_c1                ; +76: (2.14, oodos issue 159) termc1.s's; the header's last
        .assert TE_INIT = 0 && TE_PUTC = 4 && TE_WRITE = 8 && TE_CLS = 12 && TE_RUN = 16 && TE_FORGET = 20, error, "TE_"
        .assert TE_RESET = 24 && TE_SIZE = 28 && TE_CELLS = 32 && TE_PTR = 36, error, "TE_RESET"
        .assert TE_PSHAPE = 40, error, "TE_PSHAPE"
        .assert TE_SHOW = 44 && TE_OPEN = 48 && TE_CLOSE = 52, error, "TE_SHOW"
        .assert TE_DBG = 56, error, "TE_DBG"
        .assert TE_C1 = 60 && OFH_ENTRY + TE_C1 + 4 = OFH_SIZE, error, "TE_C1"

        .segment "TBSS"
t_ch:           .res    1              ; t_feed's byte
t_tmp:          .res    2              ; scr_at's
t_n:            .res    2              ; te_write's count
sb_k:           .res    1              ;   the card's replies to wait for (sb_copy's, sb_host's)
sb_bad:         .res    1              ;   bit 7: a reply refused
sb_sv:          .res    7              ;   dp.s's state while the console uses the card: dpb, dp_kind and dp_wq, k_t0
sb_sh:          .res    2              ;   sb_copy's: the source's handle and row,
sb_sr:          .res    2
sb_dh:          .res    2              ;   the destination's handle and row,
sb_dr:          .res    2
sb_nr:          .res    2              ;   the rows,
sb_w:           .res    2              ;   (2.12) and each row's bytes copied (t_pitch, or less for te_size)
sb_t:           .res    4              ;   sb_num's
sb_v:           .res    2              ;   sb_show's line (from the oldest kept), sb_push's screen row
sb_i:           .res    2              ;   sb_show's view row, sb_push's rows left
sb_x:           .res    1              ;   sb_draw's attribute
sb_z:           .res    1              ;   sb_num's: bit 7, a digit said
sb_dry:         .res    1              ;   sb_draw's: bit 7, the bar measured, not written (sb_cell)
sb_ex:          .res    1              ;   sb_draw's: the cells too many for the row, taken from the gaps
sb_g:           .res    1              ;   sb_draw's: a gap's width
t_k:            .res    1              ; a count
t_c0:           .res    1              ; scr_erase's columns, from
t_c1:           .res    1              ;   and to (not erased)
t_r0:           .res    1              ; t_rows's rows, from
t_r1:           .res    1              ;   and to (not cleared)
t_off:          .res    TZ_ROWS * 2    ;   each row of the surface's offset in it, row x t_pitch (scr_at)
tz_c:           .res    2              ; te_size's: the new columns,
tz_r:           .res    2              ;   rows,
tz_skip:        .res    2              ;   the rows taken off the top (kept in the scrollback),
tz_nh:          .res    2              ;   the new surface's handle,
tz_n:           .res    2              ;   rows left to copy
cc_col:         .res    2              ; (2.12) te_cells's: the rectangle (CCB_COL, CCB_ROW, CCB_W, CCB_H),
cc_row:         .res    2
cc_w:           .res    2
cc_h:           .res    2
cc_pit:         .res    2              ;   the buffer's pitch,
cc_n:           .res    2              ;   the bytes a row written
t_g0:           .res    1              ; t_scup's and t_scdn's rows, from
t_g1:           .res    1              ;   and to (moved),
t_gn:           .res    1              ;   and by how many
t_s:            .res    1              ; t_cprow's rows: from,
t_d:            .res    1              ;   to
t_ix:           .res    2              ; (2.13, oodos issue 132) te_write's byte being fed, from 0,
t_eix:          .res    2              ;   the last ESC's (0 if before the line: its start),
t_open:         .res    1              ;   bit 7: such a string has just begun (its ESC _ COM1's too),
t_was:          .res    1              ;   bit 7: the byte being fed is inside such a string,
t_c1x:          .res    CW_LINE        ;   and each of its bytes' flag, bit 7: (2.13, oodos issue 95) COM1's (cw_copy)
t_ans:          .res    16             ; (2.13, oodos issue 95) an answer (group 3), for kbd.s's kq_ans, (its room kbd.s's
t_ansn:         .res    2              ;   KB_SEQ) and its bytes
p_made:         .res    1              ;   bit 7: its images and sprite table made
p_tab:          .res    3              ;   the table's aperture address
p_img:          .res    3              ;   (the cursor's) the images' aperture address
c_ks:           .res    1              ;   the image drawn last: its shape ($FF: none, or its surface new),
c_kc:           .res    1              ;   its colour,
c_kw:           .res    1              ;   the cell it was drawn for
c_kh:           .res    1
c_sz:           .res    2              ;   its entry's +6: depth 3, and its size
c_ma:           .res    1              ; c_mul's: the numbers,
c_mb:           .res    1
c_mr:           .res    2              ;   the product,
c_t:            .res    2              ;   the first shifted
c_w:            .res    1              ; c_draw's: the sprite's width and height in pixels (8, 16 or 32),
c_h:            .res    1
c_r0:           .res    1              ;   the rows drawn, from
c_r1:           .res    1              ;   and to (not drawn),
c_x1:           .res    1              ;   the columns drawn (from 0)
c_r:            .res    1              ;   the row being drawn,
c_cx:           .res    1              ;   the column,
c_on:           .res    1              ;   the row's in the shape (not 0)
c_c:            .res    1              ; c_put's: the colour under the cursor
h_cur:          .res    1              ; (2.13, oodos issue 125) bit 7: the card draws the text cursor (VIDEO_F_CURSOR)
h_ptr:          .res    1              ;   (oodos issue 140) bit 7: and the mouse pointer (VIDEO_F_POINTER)
h_made:         .res    1              ;   bit 7: the busy pointer's shape made (K_H_PBUSY)
h_err:          .res    2              ;   CON_PTRSHAPE's result, for console.s: 0 or E_
hs_w:           .res    2              ;   hs_go's: the width, the height, the format,
hs_h:           .res    2
hs_f:           .res    1
hs_n:           .res    2              ;   the bytes to copy
; (2.13, oodos issue 158) What TERM.BIN keeps for TERM.BIN's own work, above, is the same whichever terminal it acts
; on; what follows, to tv_end, is a terminal's own: the loaded one's (t_ld's), each terminal's kept in tv_sv while it
; isn't loaded (t_load). The kernel's part of it, sc_cells to sc_top on the direct page and sc_ncol to sc_th in bank 1,
; is copied in and out with it (tk_dp, tk_b1).
tv_beg:
sb_back:        .res    2              ;   the lines the view is back from the screen, 0 at the end (the screen shown;
                                       ;   kbd.s reads it, and video.s's sb_off clears it, by long addressing)
sb_new:         .res    1              ;   bit 7: lines came below while looking back
sb_head:        .res    2              ; (2.10) the scrollback: the ring's next row, 0 to SB_ROWS - 1
sb_n:           .res    2              ;   the lines kept, 0 to SB_ROWS
t_st:           .res    1              ; (2.11, oodos issue 91) the parser's state (TS_)
t_osc:          .res    1              ;   bit 7: the string is ESC ]'s, which BEL ends too
t_prv:          .res    1              ;   ESC ['s private marker (< to ?), 0 none
t_bad:          .res    1              ;   bit 7: an intermediate byte, or a marker out of place: dropped at the end
t_any:          .res    1              ;   bit 7: a number or a separator read
t_np:           .res    1              ;   the number being read, 0 to T_NUMS - 1; T_NUMS past the last kept
t_end:          .res    2              ;   the numbers' bytes (2 a number), once the final byte has come
t_p:            .res    T_NUMS * 2     ;   the numbers, 0 if missing
t_fg:           .res    1              ; the colours: the foreground (the palette's 0-15),
t_bg:           .res    1              ;   the background,
t_sgr:          .res    1              ;   bit 0 bright (SGR 1), bit 1 swapped (SGR 7)
t_attr:         .res    1              ;   the characters' attribute (t_mk)
t_erase:        .res    1              ;   the erased cells'
t_sv:           .res    5              ; ESC 7's: the cursor's row and column, t_fg, t_bg and t_sgr
t_hid:          .res    1              ; bit 7: the cursor hidden (ESC [ ? 25 l)
t_shown:        .res    1              ; bit 7: the cursor's cell is shown swapped
t_wrap:         .res    1              ; bit 7: a character was written in the last column, the cursor left there
t_ncol:         .res    2              ; (2.12, oodos issue 93) the screen's columns (16 bits: the high byte 0),
t_nrow:         .res    2              ;   its rows,
t_pitch:        .res    2              ;   a row's bytes, t_ncol x 2,
t_cellh:        .res    2              ;   the cell's height in lines (VSCROLL's unit),
t_th:           .res    2              ;   the text surface's handle (K_H_TEXT, or K_H_TEXT2 after a change of size)
t_top:          .res    1              ; (2.12, oodos issue 94) the rows that scroll (ESC [ r): the first,
t_bot:          .res    1              ;   and the last (t_nrow - 1: the whole screen)
t_alt:          .res    1              ; bit 7: the second screen (ESC [ ? 1049 h); bit 6: its size changed meanwhile
m_th:           .res    2              ; the first screen's, kept while the second is shown: its handle,
m_top:          .res    1              ;   its top row on its surface,
m_cells:        .res    3              ;   its cells' aperture address,
m_ncol:         .res    2              ;   its size
m_nrow:         .res    2
t_asv:          .res    5              ;   and the cursor's place and colours (as ESC 7's t_sv)
t_apc:          .res    1              ;   bit 7: the string is ESC _'s (D-Flat's dfp_say to 2.13: COM1's),
p_on:           .res    1              ; (CON_POINTER) the pointer's shape (CPS_), 0 none
p_ctl:          .res    1              ;   CTRL's sprites bit while it is shown
p_x:            .res    2              ;   its place in pixels
p_y:            .res    2
t_cur:          .res    1              ; (2.12, the owner 2026-12-17) the cursor's shape (ESC [ n SP q): 0 its cell's
                                       ;   colours swapped; C_BLOCK, C_UNDER, C_BAR the sprite (c_put)
t_spc:          .res    1              ;   bit 7: ESC ['s intermediate a space (for ESC [ n SP q)
h_blk:          .res    1              ;   the cursor's blink (CURBLINK): H_BLINK, or 0 steady (ESC [ n SP q)
h_own:          .res    1              ;   bit 7: a program's own arrow loaded (K_H_PUSER, CON_PTRSHAPE)
h_hx:           .res    1              ;   its hotspot,
h_hy:           .res    1
h_pal:          .res    1              ;   its PTRPAL
t_ho:           .res    2              ; (2.13, oodos issue 158) the terminal's handles' offset: its number x K_H_VT
t_dn:           .res    1              ; (2.14, oodos issue 96) ESC P's number being read (0, 1: P2, 2: past it),
t_p2:           .res    2              ;   and its P2 (termsx.s's x_start)
i_has:          .res    1              ;   the terminal's sixel images (termsx.s): bit 7, its image surface made,
i_top:          .res    1              ;   the image ring's row at the screen's top,
i_nr:           .res    1              ;   the ring's rows,
i_row:          .res    I_ROWS         ;   and each ring row's flag, bit 7: image on it
tk_dp:          .res    9              ;   the kernel's sc_cells to sc_top, while another terminal is loaded
tk_b1:          .res    8              ;   and its sc_ncol to sc_th
tv_end:
TV_SIZE         = tv_end - tv_beg
tv_sv:          .res    TV_SIZE * K_VTS ; each terminal's, while it isn't loaded
tv_open:        .res    K_VTS          ; bit 7: the terminal is open (its surfaces made: te_init's, te_open's)
t_ld:           .res    1              ; the terminal loaded: the shown one's (vt_show), but inside an entry for another
t_nw:           .res    1              ; t_load's: the terminal to load
t_sw:           .res    1              ;   bit 7: the entry loaded its terminal (t_in), the shown one's again at its end
t_hide:         .res    1              ;   bit 7: the terminal loaded isn't shown: the card's registers aren't its
t_lk:           .res    1              ; bit 7: (te_show, te_open, te_close) the card's lock the caller's (sb_can)
t_offp:         .res    2              ; t_off's pitch (t_mkoff): made again when a terminal of another is loaded
tz_t:           .res    1              ; te_size's, te_open's: a terminal
tz_sh:          .res    1              ;   and the shown one

        .segment "TCODE"
        .a8
        .i16

; --- the entries --------------------------------------------------------------------------------------------------
; Each by the kernel's JSL, any widths, A, X, Y and the flags kept: on the kernel's direct page, the data bank this
; one's, A 8 bits and X and Y 16 (te_go), and back by te_ret.

; (2.13, oodos issue 158) TENTER: then terminal vt_at's state loaded (t_in), or, for a terminal not open, straight back.
.macro TENTER0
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
.macro TENTER
        .local  ok
        TENTER0
        jsr     t_in
        bcc     ok
        jmp     te_ret
ok:
.endmacro

; te_ret: (2.13, oodos issue 158) the shown terminal's state loaded again if the entry loaded another's.
te_ret:
        sep     #$20
        .a8
        bit     t_sw
        bpl     :+
        stz     t_sw
        stz     t_hide
        lda     f:vt_show
        jsr     t_load
:       rep     #$30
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

; t_in: (2.13, oodos issue 158) TENTER's: terminal vt_at's state loaded, if it isn't (t_sw, t_hide: it isn't the
; shown one); carry set, nothing loaded, if it isn't open. A8 XY16; A, X and Y kept (the entry's arguments).
t_in:
        .a8
        .i16
        pha
        lda     f:vt_at
        cmp     t_ld
        beq     @ok
        cmp     #K_VTS
        bcs     @no
        phx
        phy
        A16
        and     #$00FF
        tax
        A8
        lda     tv_open,x
        bpl     @no2
        txa
        jsr     t_load
        lda     #$80
        sta     t_sw
        sta     t_hide
        ply
        plx
@ok:    pla
        clc
        rts
@no2:   ply
        plx
@no:    pla
        sec
        rts

; t_load: terminal A's state (tv_beg to tv_end, and the kernel's part: tk_dp, tk_b1) loaded in place of t_ld's, which
; is kept in its slot of tv_sv; then t_off made again if the row's bytes differ. A8 XY16; A, X and Y changed.
t_load:
        .a8
        .i16
        sta     t_nw
        ldx     #8                     ; the kernel's part into the state
:       lda     sc_cells,x
        sta     tk_dp,x
        dex
        bpl     :-
        ldx     #7
:       lda     f:sc_ncol,x
        sta     tk_b1,x
        dex
        bpl     :-
        lda     t_ld
        jsr     t_slot
        A16
        ldx     #.loword(tv_beg)
        lda     #TV_SIZE - 1
        mvn     #^TERM_BASE, #^TERM_BASE
        A8
        lda     t_nw
        sta     t_ld
        jsr     t_slot
        A16
        tyx
        ldy     #.loword(tv_beg)
        lda     #TV_SIZE - 1
        mvn     #^TERM_BASE, #^TERM_BASE
        A8
        ldx     #8                     ; and the kernel's part out of it
:       lda     tk_dp,x
        sta     sc_cells,x
        dex
        bpl     :-
        ldx     #7
:       lda     tk_b1,x
        sta     f:sc_ncol,x
        dex
        bpl     :-
        A16
        lda     t_pitch
        cmp     t_offp
        A8
        beq     :+
        jsr     t_mkoff
:       rts
        .assert sc_cur = sc_cells + 3 && sc_row = sc_cells + 6 && sc_col = sc_cells + 7, error, "t_load: sc_cells on"
        .assert sc_top = sc_cells + 8, error, "t_load: to sc_top"
        .assert sc_nrow = sc_ncol + 2 && sc_pitch = sc_ncol + 4 && sc_th = sc_ncol + 6, error, "t_load: sc_ncol on"

; t_slot: Y terminal A's slot in tv_sv. A8 XY16; A and X changed.
t_slot:
        .a8
        .i16
        A16
        and     #$00FF
        tax
        lda     #.loword(tv_sv)
:       dex
        bmi     :+
        clc
        adc     #TV_SIZE
        bra     :-
:       tay
        A8
        rts

; te_init: the scrollback's handles made, (2.11) the default colours, then the cursor's cell shown.
te_init:
        TENTER0
        stz     t_ld                   ; ((2.13, oodos issue 158) terminal 0's, shown, open)
        stz     t_sw
        stz     t_hide
        lda     #$80
        sta     tv_open
        stz     t_ho
        stz     t_ho + 1
        jsr     h_init
        jsr     t_size0
        jsr     t_reg0
        jsr     t_dfc
        jsr     t_unsave
        jsr     sb_init
        jsr     x_init                 ; ((2.14, oodos issue 96) after the scrollback's: sixel images)
        jsr     scr_show
        lda     #DBG_COM1              ; (2.14, oodos issue 169) the debug channel's setting at the start: COM1, info
        sta     dg_dest
        lda     #DBG_INFO
        sta     dg_lvl
        lda     #$80                   ; ((2.14, oodos issue 182) the setting marker at the start: the kernel's thread's
        sta     dg_boot                ;   first df_go sends it)
        jmp     te_ret

; te_putc: A (8 bits) on the screen (t_feed), the cursor's cell moving with it.
te_putc:
        TENTER
        jsr     scr_hide
        jsr     t_feed
        jsr     scr_show
        jmp     te_ret

; te_write: X characters at [cw_p] (the kernel's direct page's: console.s's cw_copy) on the screen (t_feed), the
; cursor's cell moving with them. (2.13, oodos issue 132; oodos issue 95) Each byte's flag in t_c1x, for cw_copy:
; bit 7 if it is of an ESC _ string, which the screen reads and drops: a program's word to COM1, the debugging
; terminal (D-Flat's dfp_say to 2.13; from 2.14 it writes DBG_WRITE's lines), sent there whole, from its ESC to its ESC \, while the rest of the line is the screen's
; alone.
te_write:
        TENTER
        stx     t_n
        stz     t_open
        stz     t_eix
        stz     t_eix + 1
        jsr     x_mine                 ; ((2.14, oodos issue 96) an image's bytes, if the line is its program's)
        jsr     scr_hide
        ldy     #0
@one:   cpy     t_n
        bcs     @done
        sty     t_ix
        stz     t_was
        lda     t_st
        cmp     #TS_STR
        bcc     :+
        lda     t_apc                  ; (TS_STR or TS_STRE: inside a string)
        sta     t_was
:       lda     [cw_p],y
        jsr     x_feed
        bit     t_open
        bmi     @open
        lda     t_was
        and     #$80
        sta     t_c1x,y
        iny
        bra     @one
@open:  stz     t_open                 ; an ESC _ string's start: COM1's from its ESC (or the line's start)
        lda     #$80
        ldy     t_eix
:       sta     t_c1x,y
        cpy     t_ix
        iny
        bcc     :-
        bra     @one
@done:  jsr     x_wend
        jsr     scr_show
        jmp     te_ret
        .assert CW_LINE <= 256, error, "te_write: t_c1x's flags, a line's at most"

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

; te_forget: (2.10, CON_FORGET, interface 5) the scrollback emptied (sb_forget: the shell's CLEAR and ^L).
te_forget:
        TENTER
        jsr     sb_forget
        jmp     te_ret

; te_reset: (2.11, oodos issue 91) the foreground program ended (sched.s's k_ended): the default colours, any
; unfinished sequence ended, and the cursor shown if the program hid it.
; (2.12, oodos issue 94) Also the pointer hidden, the first screen shown again if the program left the second
; up, and the whole screen scrolling again.
te_reset:
        TENTER
        stz     t_st
        jsr     t_dfc
        jsr     scr_hide
        jsr     c_none
        jsr     p_hide
        jsr     p_free
        jsr     h_free
        jsr     hs_free
        jsr     scr_hide
        jsr     t_altl
        jsr     t_reg0
        stz     t_hid
        lda     f:vd_up                ; ((2.13) the display held or not)
        bpl     :+
        jsr     scr_show
:       jmp     te_ret

; te_size: (2.12, oodos issue 93; the plan: the oocs wiki's "oodos-terminals", T2) the font's cell tz_w x tz_h (each 4
; at least) and its font tz_font (console.s's, font.s's fn_term set them, under the card's lock and the console's):
; the screen's size worked out again, (oodos issue 92) the console's mode's width (vd_sw) / tz_w columns and its height
; (vd_sh) / tz_h rows, rounded down, at most TZ_COLS x TZ_ROWS. The same size:
; only the cell and the font change on the layer. Another: the screen laid out afresh in a new text surface (tz_go).
; tz_bad's bit 7 if the card refused it (nothing changed), its bit 6 if the size changed. Layer 0's registers are
; written only while no program holds the display (vd_owner): VID_CLOSE's con_regs writes them from the size then.
; (2.13, oodos issue 158) Every open terminal's: the shown one's first (tz_bad its result), then each other's.
te_size:
        TENTER0
        jsr     tz_go
        lda     f:tz_bad
        pha
        jsr     t_each
        pla
        sta     f:tz_bad
        jmp     te_ret

; t_each: (te_size's) tz_go for each open terminal other than the shown one (t_ld), each loaded in turn, hidden; then
; the shown one's state loaded again. A8 XY16; A, X and Y changed.
t_each:
        .a8
        .i16
        lda     t_ld
        sta     tz_sh
        stz     tz_t
@each:  lda     tz_t
        cmp     tz_sh
        beq     @next
        A16
        and     #$00FF
        tax
        A8
        lda     tv_open,x
        bpl     @next
        txa
        jsr     t_load
        lda     #$80
        sta     t_hide
        jsr     tz_go
@next:  inc     tz_t
        lda     tz_t
        cmp     #K_VTS
        bcc     @each
        stz     t_hide
        lda     tz_sh
        cmp     t_ld
        beq     :+
        jmp     t_load
:       rts

; te_show: (2.13, oodos issue 158) terminal vt_at shown in place of the one shown (vt_show, which it then is), if it
; is open and isn't shown already. The kernel's caller holds the card's lock (t_lk), and has set tz_font, tz_w and
; tz_h to the console's font and cell. The old one's: looking back ended, its cursor's cell, sprite or the card's
; cursor off. The new one's: laid out at the font's size if it isn't (tz_go: its layout, the layer's registers, its
; cursor), its pointer as it last asked, CTRL. With a program holding the display only the state is the new one's:
; VID_CLOSE's con_regs writes the layer from it. tz_bad kept.
te_show:
        TENTER0
        lda     f:vt_at
        cmp     t_ld
        beq     @ret
        cmp     #K_VTS
        bcs     @ret
        A16
        and     #$00FF
        tax
        A8
        lda     tv_open,x
        bpl     @ret
        lda     #$80
        sta     t_lk
        A16
        lda     sb_back
        beq     :+
        jsr     sb_live
:       A8
        jsr     scr_hide
        jsr     c_off
        jsr     h_off
        php                            ; (what the scrollback's keys asked of the old one: nothing now)
        sei
        lda     #0
        sta     f:sb_end
        sta     f:sb_req
        sta     f:sb_req + 1
        plp
        lda     f:vt_at
        jsr     t_load
        lda     t_ld
        sta     f:vt_show
        lda     f:tz_bad
        pha
        lda     p_on                   ; the pointer as the new one asked
        bne     :+
        jsr     p_hide
        bra     :++
:       jsr     p_redo
:       jsr     tz_go                  ; the layout, the layer and the cursor
        jsr     t_owned
        bne     :+
        jsr     x_l1                   ; ((2.14, oodos issue 96) its image, on layer 1)
        jsr     t_ctl0
        ldy     #VIDEO_CTRL - VIDEO
        sta     [vb],y
:       pla
        sta     f:tz_bad
        stz     t_lk
@ret:   jmp     te_ret

; te_open: (2.13, oodos issue 158) terminal vt_at (1 to K_VTS - 1, not open) opened, at the shown one's size: its
; state cleared (the default colours, the cursor home), its text surface made (K_H_TEXT + its t_ho), blank, held
; through the aperture, and its ring (K_H_HIST + t_ho) if the console has a scrollback. tz_bad bit 7 if the card
; refused (nothing made, the terminal not open). The kernel's caller holds the card's lock (t_lk).
te_open:
        TENTER0
        lda     #0
        sta     f:tz_bad
        lda     f:vt_at
        beq     @r0
        cmp     #K_VTS
        bcs     @r0
        sta     tz_t
        A16
        and     #$00FF
        tax
        A8
        lda     tv_open,x
        bpl     :+
@r0:    jmp     te_ret
:
        lda     #$80
        sta     t_lk
        lda     t_ld
        sta     tz_sh
        lda     tz_t                   ; its slot cleared, then loaded (the shown one's kept)
        jsr     t_slot
        ldx     #TV_SIZE
        lda     #0
:       sta     a:0,y
        iny
        dex
        bne     :-
        lda     tz_t
        jsr     t_load
        lda     #$80
        sta     t_hide
        lda     tz_sh                  ; the shown one's size
        jsr     t_slot
        A16
        lda     a:t_ncol - tv_beg,y
        sta     t_ncol
        sta     f:sc_ncol
        lda     a:t_nrow - tv_beg,y
        sta     t_nrow
        sta     f:sc_nrow
        lda     a:t_pitch - tv_beg,y
        sta     t_pitch
        sta     f:sc_pitch
        lda     a:t_cellh - tv_beg,y
        sta     t_cellh
        lda     tz_t                   ; its handles
        and     #$00FF
        xba
        asl     a
        asl     a
        asl     a
        asl     a
        sta     t_ho
        clc
        adc     #K_H_TEXT
        sta     t_th
        sta     f:sc_th
        sta     tz_nh
        lda     t_nrow
        sta     tz_r
        lda     t_pitch
        sta     sb_w
        A8
        jsr     t_mkoff
        jsr     sb_go
        jsr     to_free                ; (any left from a refusal freed first)
        ldx     tz_nh
        ldy     t_nrow
        lda     #DP_MA_MAPPABLE
        jsr     sb_salloc
        bcs     @fail
        jsr     tz_blank
        A16
        lda     t_th
        jsr     sb_hsend               ; (sc_cells)
        bcs     @free
        lda     f:sb_up
        bpl     :+
        A16
        lda     #SB_PITCH
        sta     sb_w
        A8
        ldx     #K_H_HIST
        jsr     t_xho
        ldy     #SB_ROWS
        lda     #DP_MA_CLEAR
        jsr     sb_salloc
        bcs     @free
:       jsr     sb_stop
        jsr     t_dfc
        jsr     t_unsave
        jsr     t_reg0
        lda     #H_BLINK
        sta     h_blk
        A16
        lda     tz_t
        and     #$00FF
        tax
        A8
        lda     #$80
        sta     tv_open,x
        bra     @back
@free:  jsr     to_free
@fail:  jsr     sb_stop
        lda     f:tz_bad
        ora     #$80
        sta     f:tz_bad
@back:  stz     t_hide
        stz     t_lk
        lda     tz_sh
        jsr     t_load
@ret:   jmp     te_ret
        .assert K_H_VT = $1000, error, "te_open: t_ho, the terminal's number x $1000"

; te_close: (2.13, oodos issue 158) terminal vt_at (1 to K_VTS - 1, open, not shown) closed: its surfaces freed. The
; kernel's caller holds the card's lock (t_lk).
te_close:
        TENTER0
        lda     f:vt_at
        beq     @ret
        cmp     t_ld
        beq     @ret
        cmp     #K_VTS
        bcs     @ret
        sta     tz_t
        A16
        and     #$00FF
        tax
        A8
        lda     tv_open,x
        bpl     @ret
        stz     tv_open,x
        lda     t_ld
        sta     tz_sh
        lda     tz_t
        jsr     t_load
        lda     #$80
        sta     t_hide
        sta     t_lk
        jsr     sb_go
        jsr     to_free
        jsr     sb_stop
        stz     t_hide
        stz     t_lk
        lda     tz_sh
        jsr     t_load
@ret:   jmp     te_ret

; to_free: (te_open's, te_close's) the loaded terminal's surfaces freed: its first and second screens' (both of each's
; handles), its ring and its arrow. The card in use (sb_go). A8 XY16; A, X and Y changed.
to_free:
        .a8
        .i16
        ldy     #0
:       A16
        lda     to_hs,y
        clc
        adc     t_ho
        tax
        A8
        phy
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        ply
        iny
        iny
        cpy     #to_hn * 2
        bcc     :-
        rts
to_hs:  .word   K_H_TEXT, K_H_TEXT2, K_H_ALT, K_H_ALT2, K_H_HIST, K_H_PUSER, K_H_SIX
to_hn   = (* - to_hs) / 2

; te_cells: (2.12, CON_CELLS) the block at [cw_p] (CCB_: console.s's con_cells checked its length, and that the screen
; is the console's): its rectangle of cells copied from its buffer to the screen, what falls past the screen's edges
; left out; the cursor stays where it is, its cell shown after. Under the console lock.
te_cells:
        TENTER
        jsr     scr_hide
        jsr     tc_go
        jsr     scr_show
        jmp     te_ret

; te_pshape: (2.13, oodos issue 140; CON_PTRSHAPE) the block at [cw_p] (PSB_: console.s's con_ptrshape checked its
; length, and that the screen is the console's): the program's own arrow loaded, or the card's back (hs_go); h_err the
; result.
te_pshape:
        TENTER
        jsr     hs_go
        jmp     te_ret

; te_ptr: (2.12, oodos issue 94; CON_POINTER) the block at [cw_p] (CPB_: console.s's con_pointer checked its length,
; and that the screen is the console's): the mouse's pointer shown in its shape at its place, or hidden (p_go).
te_ptr:
        TENTER
        jsr     p_go
        jmp     te_ret

; sb_forget: (2.10) the scrollback emptied: nothing asked, back at the end if looking back, and every line kept
; forgotten (CON_FORGET's, and (2.11) ESC [ 3 J's). A8 XY16; A changed.
sb_forget:
        .a8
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
        A8
        rts

; sb_init: (2.10, video.s's until 2.11) the scrollback's handles made: the ring of the lines kept (K_H_HIST, SB_ROWS
; rows, card memory alone: the card's COPY fills it and reads it), the view (K_H_VIEW, the screen's shape, the same)
; and the bar's text (K_H_BAR, cleared, so every cell is colour 0 and transparent, held through the aperture: sb_bar),
; then sb_up. (2.12) The ring and the view are I8 surfaces, the ring SB_PITCH bytes wide, the widest screen's row, the
; view the screen's (te_size makes it again); the bar is the largest screen's. A refusal leaves the console without a
; scrollback, as before 2.10. A8 XY16; A, X and Y changed.
sb_init:
        .a8
        .i16
        A16
        lda     #SB_PITCH
        sta     sb_w
        A8
        ldx     #K_H_HIST
        jsr     t_xho                  ; ((2.13, oodos issue 158) the terminal's)
        ldy     #SB_ROWS
        lda     #DP_MA_CLEAR
        jsr     sb_salloc
        bcs     @ret
        jsr     sb_vmake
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

; sb_vmake: (2.12) the view, an I8 surface of the screen's shape (t_pitch x t_nrow). Carry set if the card refused it.
; A8 XY16; A, X and Y changed.
sb_vmake:
        A16
        lda     t_pitch
        sta     sb_w
        A8
        ldx     #K_H_VIEW
        ldy     t_nrow
        lda     #0
        ; (on into sb_salloc)

; sb_salloc: (2.12) SURF_ALLOC of handle X, an I8 surface sb_w bytes wide and Y rows, flags A (DP_MA_), sent and its
; reply waited for (vd_do: nothing else may be under way). Carry set if refused. A8 XY16; A, X and Y changed.
sb_salloc:
        .a8
        .i16
        sta     f:dp_cmd + DP_CR_ARGS + 7
        A16
        txa
        sta     f:dp_cmd + DP_CR_ARGS
        lda     sb_w
        sta     f:dp_cmd + DP_CR_ARGS + 2
        tya
        sta     f:dp_cmd + DP_CR_ARGS + 4
        A8
        lda     #VIDEO_FMT_I8
        sta     f:dp_cmd + DP_CR_ARGS + 6
        lda     #VIDEO_SURF_ALLOC
        ldx     #8
        KCALL   kt_dp_hdr
        KCALL   kt_vd_do
        rts

; --- the screen ----------------------------------------------------------------------------------------------------
; (2.11, oodos issue 91; the plan: the oocs wiki's "oodos-terminals", "Escape codes", group 1) What a program writes
; goes through t_feed, a byte at a time: plain characters drawn in the current colours (t_attr); CR, LF, backspace and
; the tab moving the cursor; and the escape codes of group 1, VT220's and xterm's forms, acted on: the cursor moved, the
; screen or the line erased, the colours set (SGR), the cursor's place and colours saved and restored, the cursor shown
; or hidden, the terminal reset. Any other sequence is read to its end and dropped (the plan's "Read and dropped"); the
; parser's state is kept between calls, so a sequence may be split across writes. COM1 is sent every byte as it is, by
; the kernel (console.s's cw_copy), whatever is done here.
;
; The last column: a character written there leaves the cursor on it (t_wrap), and only the next character goes to the
; next line first; CR, LF, backspace, the tab and every move of the cursor end that, as a terminal's do.
;
; The colours: the numbers are ANSI's (1 red, 4 blue), the palette the PC's (1 blue, 4 red), so t_pc swaps bits 0 and 2.
; A cell's attribute is its foreground low, its background high. Erased cells, and the row a scroll brings in, take the
; background set and the foreground set (t_erase: not brightened by SGR 1, not swapped by SGR 7). The cursor's cell
; shows its own colours swapped (scr_show, scr_hide), while the cursor is shown.

TS_GND          = 0                    ; t_st, the parser's state: plain text,
TS_ESC          = 1                    ;   after ESC,
TS_ESCI         = 2                    ;   ESC and intermediates ($20-$2F): to the final byte, dropped,
TS_CHS          = 3                    ;   ESC ( ) * or +: the byte after, dropped,
TS_CSI          = 4                    ;   ESC [: numbers to the final byte ($40-$7E),
TS_STR          = 5                    ;   ESC P, ] ^ or _: a string, to ESC \ (ESC ]'s to BEL too), dropped,
TS_STRE         = 6                    ;   an ESC in a string
TS_DCS          = 7                    ;   (2.14, oodos issue 96) ESC P's numbers: q makes it a sixel image (t_dcs)

; t_feed: A (8 bits) through the parser, onto the screen. A8 XY16; A changed, X and Y kept.
t_feed:
        phx
        phy
        jsr     t_do
        ply
        plx
        rts

t_do:
        sta     t_ch
        lda     t_st
        bne     @seq
        lda     t_ch
        cmp     #$1B
        beq     @esc
        cmp     #' '
        bcc     :+
        jmp     t_char                 ; ($20-$FF: code page 437's, $80-$9F never controls)
:       jmp     t_ctl
@esc:   lda     #TS_ESC                ; a sequence started, or an unfinished one ended and another started
        sta     t_st
        ldx     t_ix                   ; ((2.13, oodos issue 132) where, for te_write's t_c1x)
        stx     t_eix
        rts
@seq:   lda     t_ch
        cmp     #$18                   ; CAN and SUB: an unfinished sequence ended
        beq     @end
        cmp     #$1A
        beq     @end
        lda     t_st
        cmp     #TS_DCS
        bne     :+
        jmp     t_dcs
:       cmp     #TS_STR
        bcc     @act
        cmp     #TS_STRE
        bne     @str
        lda     t_ch                   ; ESC in a string: \ ends it; another byte ends it and goes on as after ESC
        cmp     #'\'
        beq     @end
        lda     #TS_ESC
        sta     t_st
        bra     @seq
@str:   lda     t_ch
        cmp     #$1B
        bne     :+
        lda     #TS_STRE
        sta     t_st
        rts
:       cmp     #$07
        bne     @ret
        lda     f:c_bel                ; a BEL in a string isn't rung: the one a line counted (console.s's) taken back
        beq     :+
        dec     a
        sta     f:c_bel
:       bit     t_osc                  ;   and it ends ESC ]'s
        bmi     @end
        rts
@act:   lda     t_ch
        cmp     #$1B
        beq     @esc
        cmp     #' '
        bcs     :+
        jmp     t_ctl                  ; (a control inside a sequence acts, as on a terminal)
:       lda     t_st
        cmp     #TS_CSI
        bne     :+
        jmp     t_csi
:       cmp     #TS_ESC
        beq     t_esc
        cmp     #TS_CHS
        beq     @end
        lda     t_ch                   ; TS_ESCI: to the final byte
        cmp     #$30
        bcc     @ret
@end:   stz     t_st
@ret:   rts

; t_esc: the byte after ESC (t_ch).
t_esc:
        stz     t_st
        lda     t_ch
        cmp     #'['
        beq     @csi
        cmp     #'7'
        bne     :+
        jmp     t_save
:       cmp     #'8'
        bne     :+
        jmp     t_rest
:       cmp     #'c'
        bne     :+
        jmp     t_ris
:       cmp     #'D'                   ; (2.12, oodos issue 94) ESC D: down a row, scrolling at the region's last
        bne     :+
        stz     t_wrap
        jmp     scr_lf
:       cmp     #'M'                   ;   ESC M: up a row, scrolling down at its first
        bne     :+
        jmp     t_ri
:       cmp     #']'
        beq     @osc
        cmp     #'P'
        beq     @dcsp
        cmp     #'^'
        beq     @dcs
        cmp     #'_'
        beq     @apc
        ldx     #TS_CHS
        cmp     #'('
        bcc     :+
        cmp     #'+' + 1
        bcc     @st
:       ldx     #TS_ESCI
        cmp     #$30
        bcc     @st
        rts                            ; (any other: the sequence dropped)
@osc:   lda     #$80
        bra     :+
@dcs:   lda     #0
:       sta     t_osc
        stz     t_apc
@str:   ldx     #TS_STR
@st:    txa
        sta     t_st
        rts
@dcsp:  stz     t_osc                  ; ((2.14, oodos issue 96) ESC P: its numbers read, for a sixel image's q)
        stz     t_apc
        stz     t_dn
        stz     t_p2
        stz     t_p2 + 1
        lda     #TS_DCS
        sta     t_st
        rts
@apc:   stz     t_osc                  ; ((2.13, oodos issue 132) ESC _: COM1's)
        lda     #$80
        sta     t_apc
        sta     t_open
        bra     @str
@csi:   lda     #TS_CSI
        sta     t_st
        stz     t_prv
        stz     t_bad
        stz     t_spc
        stz     t_any
        stz     t_np
        ldx     #T_NUMS * 2 - 1
:       stz     t_p,x
        dex
        bpl     :-
        rts

; t_dcs: (2.14, oodos issue 96) a byte of ESC P's numbers (t_ch): digits and ; (P2, the second, kept), then q, a
; sixel image (termsx.s's x_start: its bytes go there from the next on), or, refused, or any other final byte, the
; string read to its end and dropped as before. ESC: the string's end, or another sequence.
t_dcs:
        lda     t_ch
        cmp     #'q'
        beq     @q
        cmp     #';'
        beq     @sep
        cmp     #$1B
        beq     @esc
        cmp     #'0'
        bcc     @str
        cmp     #'9' + 1
        bcs     @str
        lda     t_dn                   ; (only P2's digits kept)
        cmp     #1
        bne     @rt
        A16
        lda     t_p2
        cmp     #1000
        bcs     @r16
        asl     a
        sta     t_tmp
        asl     a
        asl     a
        adc     t_tmp                  ; x 10
        sta     t_tmp
        lda     t_ch
        and     #$000F
        adc     t_tmp
        sta     t_p2
@r16:   A8
@rt:    rts
@sep:   lda     t_dn
        cmp     #2
        bcs     @rt
        inc     t_dn
        rts
@esc:   lda     #TS_STRE
        bra     :+
@str:   lda     #TS_STR
:       sta     t_st
        rts
@q:     jsr     x_start
        bcs     @str
        stz     t_st
        rts

; t_csi: a byte of ESC ['s (t_ch): a number's digit, ; or : between numbers, a private marker (< to ?) first, an
; intermediate ($20-$2F), or the final byte, which acts (t_fin) unless the sequence is one to drop. DEL is passed over;
; a byte from $80 ends the sequence, dropped.
t_csi:
        lda     t_ch
        cmp     #$7F
        bne     :+
@rt:    rts
:       bcc     :+
        stz     t_st
        rts
:       cmp     #$40
        bcs     @final
        cmp     #$30
        bcs     :+
        cmp     #' '                   ; (2.12) an intermediate: a space kept (ESC [ n SP q),
        bne     @bad                   ;   any other: the sequence dropped at its end
        bit     t_spc
        bmi     @bad
        lda     #$80
        sta     t_spc
        rts
:
        cmp     #$3A
        bcc     @dig
        cmp     #$3C
        bcc     @sep
        bit     t_any                  ; a marker: first, and once
        bmi     @bad
        sta     t_prv
        lda     #$80
        sta     t_any
        rts
@bad:   lda     #$80
        sta     t_bad
        rts
@sep:   lda     #$80
        sta     t_any
        lda     t_np
        cmp     #T_NUMS
        bcs     @rt                    ; (past the last kept: read past)
        inc     t_np
        rts
@dig:   lda     #$80
        sta     t_any
        lda     t_np
        cmp     #T_NUMS
        bcc     :+
        rts
:       A16
        and     #$00FF
        asl     a
        tax
        lda     t_p,x
        cmp     #1000
        bcc     :+
        lda     #9999                  ; (held to 9,999)
        bra     @put
:       asl     a
        sta     t_tmp
        asl     a
        asl     a
        adc     t_tmp                  ; x 10 (carry clear: less than 10,000)
        sta     t_tmp
        lda     t_ch
        and     #$000F
        adc     t_tmp
@put:   sta     t_p,x
        A8
        rts
@final: stz     t_st
        bit     t_bad
        bmi     @ret
        lda     t_np                   ; the numbers given, 1 to T_NUMS (a missing one 0)
        cmp     #T_NUMS
        bcc     :+
        lda     #T_NUMS - 1
:       inc     a
        asl     a
        sta     t_end
        stz     t_end + 1
        bit     t_spc
        bpl     :+
        lda     t_prv                  ; (2.12) ESC [ n SP q, the cursor's shape; any other with a space dropped
        bne     @ret
        lda     t_ch
        cmp     #'q'
        bne     @ret
        jmp     c_shape
:       lda     t_prv
        beq     :+
        cmp     #'?'
        bne     @ret
        jmp     t_decm
:       ldx     #0
@find:  lda     t_fin,x
        beq     @ret                   ; (not group 1's: dropped)
        cmp     t_ch
        beq     @go
        inx
        bra     @find
@go:    A16
        txa
        asl     a
        tax
        A8
        jmp     (t_jmp,x)
@end:   stz     t_st
@ret:   rts

; t_decm: ESC [ ? n h and l: 25 shows and hides the cursor; (2.12, oodos issue 94) 1049 goes to the second screen
; and back (t_alth, t_altl); the others are dropped.
t_decm:
        ldx     #0
@next:  cpx     t_end
        bcs     @ret
        A16
        lda     t_p,x
        inx
        inx
        cmp     #1049
        beq     @alt
        cmp     #25
        A8
        bne     @next
        lda     t_ch
        cmp     #'l'
        beq     :+
        cmp     #'h'
        bne     @ret
        stz     t_hid
        bra     @next
:       lda     #$80
        sta     t_hid
        bra     @next
@alt:   A8
        phx
        lda     t_ch
        cmp     #'h'
        bne     :+
        jsr     t_alth
        bra     @altd
:       cmp     #'l'
        bne     @altd
        jsr     t_altl
@altd:  plx
        bra     @next
@ret:   rts

; --- (2.13, oodos issue 95; the plan: the oocs wiki's "oodos-terminals", group 3) the answers ---------------------
; Each made in t_ans (ESC [ and the rest) and put into terminal 0's key queue whole, as a terminal sends it back
; (kbd.s's kq_ans, by its far stub console.s's kt_kq_ans): for whoever reads the keys, the foreground. Group 3 waited
; for COM1 to be a terminal of its own: it was sent the screen's bytes, and its terminal would have answered too.

; c_dsr: ESC [ 5 n, ESC [ 0 n; ESC [ 6 n, ESC [ row ; column R, the cursor's place from 1. Any other: dropped.
c_dsr:  A16
        lda     t_p
        cmp     #5
        beq     @ok
        cmp     #6
        A8
        bne     @ret
        jsr     t_a0
        lda     sc_row
        inc     a
        jsr     t_adec
        lda     #';'
        jsr     t_aput
        lda     sc_col
        inc     a
        jsr     t_adec
        lda     #'R'
        jsr     t_aput
        jmp     t_asend
@ok:    A8
        ldx     #.loword(s_ok)
        bra     t_astr0
@ret:   rts

; c_da: ESC [ c (or ESC [ 0 c): ESC [ ? 62 ; 22 c, a VT220 with colour; (2.14, oodos issue 96) ESC [ ? 62 ; 4 ; 22 c,
; with sixel images, where the card draws them (termsx.s's x_ok). Any other: dropped.
c_da:   A16
        lda     t_p
        A8
        bne     c_rts
        ldx     #.loword(s_da)
        bit     x_ok
        bpl     t_astr0
        ldx     #.loword(s_das)
t_astr0:
        jsr     t_a0
        jsr     t_astr
        jmp     t_asend

; c_win: ESC [ 18 t: ESC [ 8 ; rows ; columns t, the screen's size. Any other: dropped.
c_win:  A16
        lda     t_p
        cmp     #18
        A8
        bne     c_rts
        jsr     t_a0
        lda     #'8'
        jsr     t_aput
        lda     #';'
        jsr     t_aput
        lda     t_nrow
        jsr     t_adec
        lda     #';'
        jsr     t_aput
        lda     t_ncol
        jsr     t_adec
        lda     #'t'
        jsr     t_aput
t_asend:
        KCALL   kt_kq_ans
c_rts:  rts

; t_a0: t_ans begun: ESC [. A changed.
t_a0:   lda     #$1B
        sta     t_ans
        lda     #'['
        sta     t_ans + 1
        lda     #2
        sta     t_ansn
        rts

; t_aput: A (8 bits) put at t_ans's end. X kept.
t_aput: phx
        ldx     t_ansn                 ; (its high byte 0)
        sta     t_ans,x
        inc     t_ansn
        plx
        rts

; t_astr: the 0-ended string at X (this bank) put at t_ans's end. A and X changed.
t_astr: lda     a:0,x
        beq     c_rts
        jsr     t_aput
        inx
        bra     t_astr

; t_adec: A (8 bits) in decimal at t_ans's end, no leading zero. A, X and Y changed.
t_adec: ldy     #0                     ; Y: a digit said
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
        ldy     #1                     ; (the units always)
        tax
@dig:   pha                            ; X the digit, unless it is a leading 0
        txa
        bne     :+
        cpy     #0
        beq     @no
:       ora     #'0'
        jsr     t_aput
        ldy     #1
@no:    pla
        rts

; The cursor's moves (t_fin's): each stops at the screen's edges, and ends a character's wait in the last column.
c_up:   A16
        jsr     t_one
        eor     #$FFFF
        inc     a
        bra     c_vrel
c_down: A16
        jsr     t_one
c_vrel: sta     t_tmp
        lda     sc_row
        and     #$00FF
        clc
        adc     t_tmp
c_vabs: ldx     t_nrow
        jsr     t_lim
        sta     sc_row
        stz     t_wrap
        rts
c_left: A16
        jsr     t_one
        eor     #$FFFF
        inc     a
        bra     c_hrel
c_right:
        A16
        jsr     t_one
c_hrel: sta     t_tmp
        lda     sc_col
        and     #$00FF
        clc
        adc     t_tmp
c_habs: ldx     t_ncol
        jsr     t_lim
        sta     sc_col
        stz     t_wrap
        rts
c_row:  A16                            ; d: to a row
        jsr     t_one
        dec     a
        bra     c_vabs
c_col:  A16                            ; G: to a column
        jsr     t_one
        dec     a
        bra     c_habs
c_pos:  A16                            ; H and f: to a row and a column
        jsr     t_one
        dec     a
        ldx     t_nrow
        jsr     t_lim
        sta     sc_row
        A16
        lda     t_p + 2
        bne     :+
        inc     a
:       dec     a
        bra     c_habs

; c_ed: ESC [ n J, the screen erased: 0 from the cursor to its end, 1 from its start to the cursor, 2 all of it (the
; rows to the cursor's kept in the scrollback first, as CON_CLEAR's; the cursor stays), 3 the scrollback.
c_ed:   .a8
        stz     t_wrap
        A16
        lda     t_p
        cmp     #4
        A8
        bcs     @ret
        cmp     #0
        beq     @end
        cmp     #1
        beq     @start
        cmp     #2
        beq     @all
        jmp     sb_forget
@all:   jsr     scr_keep
        jsr     x_free                 ; ((2.14, oodos issue 96) the images freed)
        stz     t_r0
        lda     t_nrow
        sta     t_r1
        jmp     t_rows
@end:   lda     sc_col
        sta     t_c0
        lda     t_ncol
        sta     t_c1
        jsr     scr_erase
        lda     sc_row
        inc     a
        sta     t_r0
        lda     t_nrow
        sta     t_r1
        jmp     t_rows
@start: stz     t_r0
        lda     sc_row
        sta     t_r1
        jsr     t_rows
        bra     c_el1
@ret:   rts

; c_el: ESC [ n K, the line erased: 0 from the cursor to its end, 1 from its start to the cursor, 2 all of it.
c_el:   .a8
        stz     t_wrap
        A16
        lda     t_p
        cmp     #3
        A8
        bcs     @ret
        cmp     #1
        beq     c_el1
        stz     t_c0
        cmp     #2
        beq     @to
        lda     sc_col
        sta     t_c0
@to:    lda     t_ncol
        sta     t_c1
        jmp     scr_erase
@ret:   rts
c_el1:  stz     t_c0
        lda     sc_col
        inc     a
        sta     t_c1
        jmp     scr_erase

; c_sgr: ESC [ n ; ... m, the colours: 0 the default, 1 and 22 bright on and off, 7 and 27 swapped on and off, 30-37
; and 39 the foreground, 40-47 and 49 the background, 90-97 and 100-107 the bright ones; 38's and 48's numbers (5 and
; one more, or 2 and three more) read past; the rest ignored.
c_sgr:  .a8
        ldx     #0
@next:  A8
        cpx     t_end
        bcc     :+
        jmp     t_mk
:       A16
        lda     t_p,x
        inx
        inx
        cmp     #38
        beq     :+
        cmp     #48
        bne     :++
:       jmp     @ext
:       cmp     #108
        bcs     @next
        A8                             ; (less than 108: the low byte)
        cmp     #30
        bcc     @low
        cmp     #38
        bcc     @fg
        cmp     #39
        beq     @fgd
        cmp     #48
        bcc     @bg
        cmp     #49
        beq     @bgd
        cmp     #90
        bcc     @next
        cmp     #98
        bcc     @fgb
        cmp     #100
        bcc     @next
        sbc     #100                   ; 100-107 (carry set)
        jsr     t_pcn
        ora     #8
        bra     @bgs
@bg:    sbc     #40 - 1                ; (carry clear)
        jsr     t_pcn
@bgs:   sta     t_bg
        bra     @next
@fgb:   sbc     #90 - 1
        jsr     t_pcn
        ora     #8
        bra     @fgs
@fg:    sbc     #30 - 1
        jsr     t_pcn
@fgs:   sta     t_fg
        bra     @next
@fgd:   lda     #ATTR_K
        bra     @fgs
@bgd:   lda     #0
        bra     @bgs
@low:   cmp     #0
        bne     :+
        jsr     t_dfc
        bra     @more8
:       ldy     #1
        cmp     #1
        beq     @on
        cmp     #22
        beq     @off
        ldy     #2
        cmp     #7
        beq     @on
        cmp     #27
        bne     @more8
@off:   tya
        eor     #$FF
        and     t_sgr
        bra     @sgr
@on:    tya
        ora     t_sgr
@sgr:   sta     t_sgr
@more8: jmp     @next
        .a16
@ext:   lda     t_p,x                  ; 38, 48: 5 and an index, or 2 and red, green and blue, read past
        inx
        inx
        cmp     #5
        beq     @skip1
        cmp     #2
        bne     @more
        inx
        inx
        inx
        inx
@skip1: inx
        inx
@more:  jmp     @next

; t_pcn: A (8 bits, 0-7, an ANSI colour) as the palette's, the PC's. A8 XY16; X kept.
t_pcn:  .a8
        phx
        A16
        and     #$0007
        tax
        A8
        lda     t_pc,x
        plx
        rts

; t_one: A (16 bits) the first number, 1 if it is 0 or missing. A16.
t_one:  .a16
        lda     t_p
        bne     :+
        inc     a
:       rts

; t_lim: A (16 bits, signed) held to 0 to X - 1, in A (8 bits) after. A16 in, A8 out.
t_lim:  .a16
        ora     #0
        bpl     :+
        lda     #0
:       stx     t_tmp
        cmp     t_tmp
        bcc     :+
        lda     t_tmp
        dec     a
:       A8
        rts

; t_dfc: the default colours, light grey on black, neither bright nor swapped; then t_mk. A changed.
t_dfc:  .a8
        lda     #ATTR_K
        sta     t_fg
        stz     t_bg
        stz     t_sgr
        ; (on into t_mk)

; t_mk: t_attr, the characters' attribute, and t_erase, the erased cells', from t_fg, t_bg and t_sgr. A changed.
t_mk:   .a8
        lda     t_bg
        asl     a
        asl     a
        asl     a
        asl     a
        sta     t_k
        ora     t_fg
        sta     t_erase
        lda     t_sgr
        lsr     a                      ; (bit 0: bright)
        lda     t_fg
        bcc     :+
        ora     #8
:       ora     t_k
        sta     t_attr
        lda     t_sgr
        and     #2                     ; (bit 1: swapped)
        beq     :+
        lda     t_attr
        jsr     t_swap
        sta     t_attr
:       rts

; t_swap: A's two halves swapped. A8.
t_swap: .a8
        asl     a
        adc     #$80
        rol     a
        asl     a
        adc     #$80
        rol     a
        rts

; t_save, t_rest: ESC 7 and ESC 8, the cursor's place and the colours kept, and put back (the screen's top left and
; the default colours if none were kept). t_ris: ESC c, the reset: the default colours, the cursor shown, nothing
; kept, the screen cleared (its rows kept in the scrollback first) and the cursor home.
t_save: lda     sc_row
        sta     t_sv
        lda     sc_col
        sta     t_sv + 1
        ldx     #2
:       lda     t_fg,x
        sta     t_sv + 2,x
        dex
        bpl     :-
        rts
t_rest: lda     t_sv
        sta     sc_row
        lda     t_sv + 1
        sta     sc_col
        stz     t_wrap
        ldx     #2
:       lda     t_sv + 2,x
        sta     t_fg,x
        dex
        bpl     :-
        bra     t_mk
t_ris:  stz     t_hid
        jsr     c_none                 ; ((2.12) the cursor its cell again)
        jsr     t_altl                 ; ((2.12, oodos issue 94) the first screen, the whole of it scrolling)
        jsr     t_reg0
        jsr     t_dfc
        jsr     t_unsave
        jmp     scr_home

; t_unsave: nothing kept for ESC 8: the top left, the default colours. A changed.
t_unsave:
        stz     t_sv
        stz     t_sv + 1
        lda     #ATTR_K
        sta     t_sv + 2
        stz     t_sv + 3
        stz     t_sv + 4
        rts
        .assert t_bg = t_fg + 1 && t_sgr = t_fg + 2, error, "t_save: the colours together"

; t_ctl: a control character, A: CR, LF, backspace and the tab move the cursor (each ending the last column's wait);
; the rest do nothing (BEL is rung by the kernel).
t_ctl:  cmp     #$0D
        bne     :+
        stz     t_wrap
        stz     sc_col
        rts
:       cmp     #$0A
        bne     :+
        stz     t_wrap
        jmp     scr_lf
:       cmp     #$08
        bne     :+
        stz     t_wrap
        lda     sc_col
        beq     @none
        dec     sc_col
@none:  rts
:       cmp     #$09
        bne     @none
        stz     t_wrap
        lda     sc_col                 ; (2.11, oodos#89) a tab: to the next multiple of 8,
        ora     #7
        inc     a
        cmp     t_ncol
        bcc     :+
        lda     t_ncol                 ;   or the last column, never on to the next line
        dec     a
:       sta     sc_col
        rts

; t_char: t_ch on the screen in the current colours: first on to the next line if the last character was written in
; the last column; then the cursor a column on, or, in the last column, left there.
t_char: bit     t_wrap
        bpl     :+
        stz     t_wrap
        stz     sc_col
        jsr     scr_lf
:       bit     i_has                  ; ((2.14, oodos issue 96) an image under it cleared)
        bpl     :+
        jsr     x_tch
:       jsr     scr_at
        lda     t_ch
        sta     [sc_cur]
        ldy     #1
        lda     t_attr
        sta     [sc_cur],y
        lda     sc_col
        inc     a
        cmp     t_ncol
        bcs     :+
        sta     sc_col
        rts
:       lda     #$80
        sta     t_wrap
        rts

; scr_lf: the cursor down a line; on the last, the screen scrolled, (2.10) its top row kept first (sb_push). Looking
; back, layer 0 shows the view, so its VSCROLL is left at the view's 0 (sb_live puts the screen's back). (2.12, oodos
; issue 94) On the region's last row (t_bot) the region scrolls: the whole first screen as before, by the card's
; start row; a part of it, or the second screen, by its rows moved (t_scup). Below the region, down to the last row
; and no further. A, X and Y kept.
scr_lf:
        pha
        phy
        lda     sc_row
        cmp     t_bot
        beq     @edge
        inc     a
        cmp     t_nrow
        bcs     @done                  ; (the last row, below the region: the cursor stays)
        sta     sc_row
        bra     @done
@edge:  jsr     t_full
        bcc     :+
        lda     #1                     ; (a part, or the second screen: its rows moved)
        sta     t_gn
        jsr     t_g01
        jsr     t_scup
        bra     @done
:       A16
        lda     #1
        jsr     sb_push                ; (2.10) the top row into the scrollback, before it is cleared
        A8
        lda     sc_top
        inc     a
        cmp     t_nrow
        bcc     :+
        lda     #0
:       sta     sc_top                 ;   the surface's next row at the top,
        jsr     x_scroll               ;   ((2.14, oodos issue 96) the images' ring with it)
        jsr     scr_clear_row          ;   the old top row, now the bottom, cleared
        jsr     t_owned                ;   ((2.13, oodos issue 95) a program holding the display: VID_CLOSE's
        bne     @view                  ;   con_regs writes VSCROLL from sc_top then)
        A16
        lda     sb_back
        bne     @view
        jsr     t_vs                   ;   (2.12) a row is t_cellh lines
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
@view:  A8
@done:  ply
        pla
        rts

; --- (2.12, oodos issue 94) group 2: the region, lines and characters moved, the second screen ---------------------
; (The plan: the oocs wiki's "oodos-terminals", "Escape codes", group 2.) The rows that scroll, t_top to t_bot, are
; the whole screen until ESC [ top ; bottom r sets them. The whole first screen scrolls as it always has, by the card's
; start row (sc_top), its top row kept in the scrollback; any other scroll moves the cells by the CPU (t_cprow), and
; keeps nothing. The second screen (ESC [ ? 1049 h) is a text surface of its own, made when it is asked for and freed
; when it is left: the first's cells stay as they were, and come back. Its rows are in order on its surface (sc_top
; 0), so it never scrolls by the start row.

; t_full: carry clear if a scroll at t_bot is the whole first screen's (the ring's). A changed.
t_full:
        bit     t_alt
        bmi     @no
        lda     t_top
        bne     @no
        lda     t_bot
        inc     a
        cmp     t_nrow
        bne     @no
        clc
        rts
@no:    sec
        rts

; t_g01: t_g0 and t_g1 the region's rows. A changed.
t_g01:
        lda     t_top
        sta     t_g0
        lda     t_bot
        sta     t_g1
        rts

; t_reg0: the whole screen scrolls (t_top 0, t_bot the last row). A changed.
t_reg0:
        stz     t_top
        lda     t_nrow
        dec     a
        sta     t_bot
        rts

; t_scup: the rows t_g0 to t_g1 moved up t_gn (1 or more; no more than there are), the rows it leaves at the bottom
; erased in the erased cells' colours. t_scdn: down, those at the top erased. A changed; X and Y kept.
t_scup:
        jsr     t_gfit
        lda     t_g0
        sta     t_d
@mv:    lda     t_d
        clc
        adc     t_gn
        bcs     @er
        sta     t_s
        lda     t_g1
        cmp     t_s
        bcc     @er                    ; (t_s past t_g1: all moved)
        jsr     t_cprow
        inc     t_d
        bra     @mv
@er:    lda     t_d
        sta     t_r0
        lda     t_g1
        inc     a
        sta     t_r1
        jmp     t_rows
t_scdn:
        jsr     t_gfit
        lda     t_g1
        sta     t_d
@mv:    lda     t_d
        sec
        sbc     t_gn
        bcc     @er
        sta     t_s
        cmp     t_g0
        bcc     @er                    ; (t_s above t_g0: all moved)
        jsr     t_cprow
        dec     t_d
        bra     @mv
@er:    lda     t_g0
        sta     t_r0
        lda     t_d
        inc     a
        sta     t_r1
        jmp     t_rows

; t_gfit: t_gn held to the rows t_g0 to t_g1. A changed.
t_gfit:
        lda     t_g1
        sec
        sbc     t_g0
        inc     a
        cmp     t_gn
        bcs     :+
        sta     t_gn
:       rts

; QPUSH, QPULL: cw_p (a console write's pointer, which te_write reads on from) kept on the stack while t_cprow and
; the characters' moves use it as a second pointer into the screen.
.macro QPUSH
        A16
        lda     cw_p
        pha
        A8
        lda     cw_p + 2
        pha
.endmacro
.macro QPULL
        A8
        pla
        sta     cw_p + 2
        A16
        pla
        sta     cw_p
        A8
.endmacro

; t_cprow: the screen's row t_s copied whole to its row t_d, by the CPU through the aperture. A changed; X and Y kept.
t_cprow:
        bit     i_has                  ; ((2.14, oodos issue 96) the row's image moved with it)
        bpl     :+
        jsr     x_cprow
:       phy
        lda     sc_row
        pha
        lda     sc_col
        pha
        QPUSH
        stz     sc_col
        lda     t_s
        sta     sc_row
        jsr     scr_at
        A16
        lda     sc_cur
        sta     cw_p
        A8
        lda     sc_cur + 2
        sta     cw_p + 2
        lda     t_d
        sta     sc_row
        jsr     scr_at
        A16
        ldy     #0
:       lda     [cw_p],y
        sta     [sc_cur],y
        iny
        iny
        cpy     t_pitch
        bcc     :-
        QPULL
        pla
        sta     sc_col
        pla
        sta     sc_row
        ply
        rts

; t_inreg: carry clear if the cursor's row is in the region (t_top to t_bot). A changed.
t_inreg:
        lda     sc_row
        cmp     t_top
        bcc     @no
        lda     t_bot
        cmp     sc_row
        bcc     @no
        clc
        rts
@no:    sec
        rts

; t_n8: t_gn the first number (1 if 0 or missing), held to 255. A changed.
t_n8:
        A16
        jsr     t_one
        cmp     #256
        bcc     :+
        lda     #255
:       A8
        sta     t_gn
        rts

; c_il, c_dl: ESC [ n L and M, n lines inserted or deleted at the cursor's row, the region's rows below it moved down
; or up, blank lines coming in; the cursor to the first column. Outside the region, nothing.
c_il:   jsr     t_lines
        bcs     :+
        jmp     t_scdn
:       rts
c_dl:   jsr     t_lines
        bcs     :+
        jmp     t_scup
:       rts
t_lines:
        jsr     t_inreg
        bcs     :+
        stz     t_wrap
        stz     sc_col
        jsr     t_n8
        lda     sc_row
        sta     t_g0
        lda     t_bot
        sta     t_g1
        clc
:       rts

; t_ri: ESC M, the cursor up a row; at the region's first row, the region scrolled down a row instead.
t_ri:   stz     t_wrap
        lda     sc_row
        cmp     t_top
        beq     @sc
        cmp     #0
        beq     @ret
        dec     sc_row
@ret:   rts
@sc:    lda     #1
        sta     t_gn
        jsr     t_g01
        jmp     t_scdn

; c_stbm: ESC [ top ; bottom r, the region: the rows top to bottom (from 1; 1 and the last row if missing), the
; cursor home. A region of fewer than two rows is refused, as a VT220 does.
c_stbm: A16
        jsr     t_one
        dec     a
        sta     t_tmp
        lda     t_p + 2
        beq     :+
        cmp     t_nrow
        bcc     :++
:       lda     t_nrow
:       dec     a                      ; the last row, from 0
        cmp     t_tmp
        A8
        beq     @no
        bcc     @no
        sta     t_bot
        lda     t_tmp
        sta     t_top
        stz     sc_row
        stz     sc_col
        stz     t_wrap
@no:    rts

; t_cn: t_gn the first number (1 if 0 or missing), held to the columns from the cursor's to the last. A changed.
t_cn:   jsr     t_n8
        lda     t_ncol
        sec
        sbc     sc_col
        cmp     t_gn
        bcs     :+
        sta     t_gn
:       rts

; t_cq: cw_p the cursor's cell t_gn cells on, sc_cur the cursor's own (scr_at); t_tmp the bytes of the cells from
; there to the row's end. A8 out.
t_cq:   jsr     scr_at
        A16
        lda     t_gn
        and     #$00FF
        asl     a
        clc
        adc     sc_cur
        sta     cw_p
        A8
        lda     sc_cur + 2
        adc     #0
        sta     cw_p + 2
        lda     t_ncol
        sec
        sbc     sc_col
        sec
        sbc     t_gn
        A16
        and     #$00FF
        asl     a
        sta     t_tmp
        A8
        rts

; c_dch: ESC [ n P, n characters deleted at the cursor: those to its right moved left, blanks at the row's end.
c_dch:  stz     t_wrap
        jsr     t_cn
        QPUSH
        jsr     t_cq
        A16
        ldy     #0
:       cpy     t_tmp
        bcs     :+
        lda     [cw_p],y
        sta     [sc_cur],y
        iny
        iny
        bra     :-
:       QPULL
        lda     t_ncol
        sta     t_c1
        sec
        sbc     t_gn
        sta     t_c0
        jmp     scr_erase

; c_ich: ESC [ n @, n blanks inserted at the cursor: the characters from it moved right, those past the row's end lost.
c_ich:  stz     t_wrap
        jsr     t_cn
        QPUSH
        jsr     t_cq
        A16
        ldy     t_tmp
:       cpy     #0
        beq     :+
        dey
        dey
        lda     [sc_cur],y
        sta     [cw_p],y
        bra     :-
:       QPULL
        ; (on into t_ce: the n cells from the cursor's erased)

; t_ce: the t_gn cells from the cursor's erased. A changed.
t_ce:   lda     sc_col
        sta     t_c0
        clc
        adc     t_gn
        sta     t_c1
        jmp     scr_erase

; c_ech: ESC [ n X, n characters erased from the cursor's, none moved.
c_ech:  stz     t_wrap
        jsr     t_cn
        bra     t_ce

; t_other: (te_size's) A (16 bits) the text surface's other handle, for a new layout: K_H_TEXT and K_H_TEXT2 for the
; first screen, K_H_ALT and K_H_ALT2 for the second. A16.
t_other:
        .a16
        lda     t_th
        sec                            ; ((2.13, oodos issue 158) the terminal's handles: terminal 0's + t_ho)
        sbc     t_ho
        cmp     #K_H_TEXT
        bne     :+
        lda     #K_H_TEXT2
        bra     @ho
:       cmp     #K_H_ALT
        bne     :+
        lda     #K_H_ALT2
        bra     @ho
:       cmp     #K_H_ALT2
        bne     :+
        lda     #K_H_ALT
        bra     @ho
:       lda     #K_H_TEXT
@ho:    clc
        adc     t_ho
        rts
        .a8

; t_xho: (2.13, oodos issue 158) X (a handle of terminal 0's) the terminal's: X + t_ho. Any widths, XY16; A and the
; flags kept.
t_xho:
        php
        rep     #$20
        .a16
        pha
        txa
        clc
        adc     t_ho
        tax
        pla
        plp
        rts
        .a8

; t_owned: (2.13, oodos issue 158) A (8 bits) not 0, and Z clear, if the card's registers aren't the terminal's to
; write: a program holds the display (vd_owner), or the terminal loaded isn't the one shown (t_hide). A8.
t_owned:
        .a8
        lda     f:vd_owner
        ora     t_hide
        rts

; t_show0: layer 0 shows the screen (t_th from its row sc_top), unless a program holds the display. A and Y changed.
t_show0:
        jsr     t_owned
        bne     :+
        A16
        lda     t_th
        ldy     #VIDEO_L0_MAP - VIDEO
        sta     [vb],y
        jsr     t_vs
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y
        A8
:       rts

; t_alth: ESC [ ? 1049 h: to the second screen, blank in the default colours, the cursor's place and colours kept for
; t_altl. Already there, or the card another's or refusing (no memory): nothing changes, the first screen is written
; on. The cursor's cell not shown (te_write's, te_reset's). A, X and Y changed.
t_alth:
        bit     t_alt
        bmi     @r0
        jsr     sb_can
        bcc     @go
@r0:    rts
@go:    A16
        lda     sb_back                ; (looking back: back at the end first)
        beq     :+
        jsr     sb_live
:       A8
        jsr     sb_go
        ldx     #K_H_ALT               ; (one a refused free left: freed now)
        jsr     t_xho                  ; ((2.13, oodos issue 158) the terminal's)
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        A16
        lda     #K_H_ALT               ; (vd_hcmd changes X)
        clc
        adc     t_ho
        sta     tz_nh
        lda     t_nrow
        sta     tz_r
        lda     t_pitch
        sta     sb_w
        A8
        ldx     tz_nh
        ldy     t_nrow
        lda     #DP_MA_MAPPABLE
        jsr     sb_salloc
        bcc     :+
        jmp     @stop
:       jsr     tz_blank
        ldx     #2                     ; the first screen's kept
:       lda     sc_cells,x
        sta     m_cells,x
        dex
        bpl     :-
        A16
        lda     tz_nh
        jsr     sb_hsend               ; (sc_cells the second's)
        bcc     :+
        ldx     #2                     ; (refused: the first screen's again, the second freed)
@back:  lda     m_cells,x
        sta     sc_cells,x
        dex
        bpl     @back
        ldx     tz_nh
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        bra     @stop
:       A16
        lda     t_th
        sta     m_th
        lda     t_ncol
        sta     m_ncol
        lda     t_nrow
        sta     m_nrow
        lda     tz_nh
        sta     t_th
        sta     f:sc_th
        A8
        lda     sc_top
        sta     m_top
        stz     sc_top
        lda     sc_row
        sta     t_asv
        lda     sc_col
        sta     t_asv + 1
        ldx     #2
:       lda     t_fg,x
        sta     t_asv + 2,x
        dex
        bpl     :-
        lda     #$80
        sta     t_alt
        jsr     t_reg0
        jsr     sb_stop
        jsr     x_ctl                  ; ((2.14, oodos issue 96) the first screen's image off)
        jmp     t_show0
@stop:  jsr     sb_stop
@ret:   rts

; t_altl: ESC [ ? 1049 l (and te_reset's): back to the first screen as it was, the cursor's place and colours as they
; were at t_alth; the second screen freed if the card may be used now (else at the next t_alth). If the size changed
; while the second was shown, the first is laid out again at the new size (tz_go). Not on the second: nothing. The
; cursor's cell not shown. A, X and Y changed.
t_altl:
        bit     t_alt
        bmi     :+
        rts
:       lda     t_alt
        stz     t_alt
        pha
        A16
        lda     t_th
        sta     tz_nh                  ; (the second's, to free)
        lda     m_th
        sta     t_th
        sta     f:sc_th
        lda     m_ncol
        sta     t_ncol
        sta     f:sc_ncol
        asl     a
        sta     t_pitch
        sta     f:sc_pitch
        lda     m_nrow
        sta     t_nrow
        sta     f:sc_nrow
        A8
        jsr     t_mkoff
        jsr     t_reg0
        lda     m_top
        sta     sc_top
        ldx     #2
:       lda     m_cells,x
        sta     sc_cells,x
        lda     t_asv + 2,x
        sta     t_fg,x
        dex
        bpl     :-
        jsr     t_mk
        lda     t_asv
        sta     sc_row
        lda     t_asv + 1
        sta     sc_col
        stz     t_wrap
        jsr     t_show0
        jsr     x_free                 ; ((2.14.1, oodos issue 246) the first screen's image dropped, as a clear
        jsr     x_ctl                  ;   drops it: the next picture made afresh, under the cursor)
        jsr     sb_can
        pla
        bcs     @ret
        pha
        jsr     sb_go
        ldx     tz_nh
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     sb_stop
        pla
        and     #$40
        beq     @ret
        jsr     tz_go                  ; (the size changed meanwhile: the first laid out at the new one)
@ret:   rts

; scr_cls: (2.8, CON_CLEAR) if the screen is up, scr_home, the cursor's cell hidden meanwhile. A, X and Y kept.
scr_cls:
        pha
        lda     f:vd_up                ; ((2.13, oodos issue 95) while a program holds the display too: its cells)
        bpl     @none
        jsr     scr_hide
        jsr     scr_home
        jsr     scr_show
@none:  pla
        rts

; scr_home: the screen cleared and the cursor home, the scroll left where it is (the screen's top row is still
; sc_top's); (2.10) the rows to the cursor's (its own if anything is on it) kept in the scrollback first (scr_keep), as
; they show. A changed.
scr_home:
        jsr     scr_keep
        jsr     x_free                 ; ((2.14, oodos issue 96) the images freed)
        stz     t_r0
        lda     t_nrow
        sta     t_r1
        jsr     t_rows
        stz     sc_col
        stz     sc_row
        stz     t_wrap
        rts

; scr_keep: (2.10) the rows to the cursor's (its own if anything is on it) kept in the scrollback. A changed.
scr_keep:
        lda     sc_col
        cmp     #1                     ; (carry: the cursor's row has something on it)
        lda     sc_row
        adc     #0
        beq     :+
        A16
        and     #$00FF
        jsr     sb_push
        A8
:       rts

; scr_hide, scr_show: (2.8) the cursor's cell in its own colours, or swapped, so the screen shows where the next
; character goes: (2.11) shown only while the cursor isn't hidden (ESC [ ? 25 l: t_hid), and swapped only once
; (t_shown). A, X and Y kept.
; (2.12, the owner 2026-12-17) With a shape (t_cur, ESC [ n SP q) the cursor is a sprite instead (c_put): t_shown's
; bit 6 says so. It isn't taken off around a write, only moved after it (no flicker), or put off while hidden.
; (2.13, oodos issue 125) On a card that draws the cursor itself (h_cur), the card's cursor instead (h_put), for the
; default shape, the block and the underline: t_shown's bit 6 too. The bar, which the card has no shape for, is still
; the sprite.
scr_hide:
        pha
        bit     t_shown
        bpl     scr_r
        bvc     :+
        stz     t_shown                ; (the sprite's: left where it is)
        bra     scr_r
:       stz     t_shown
        bra     scr_swap
scr_show:
        pha
        bit     t_shown
        bmi     scr_r
        bit     t_hide                 ; ((2.13, oodos issue 158) a terminal not shown: its cursor not either)
        bmi     scr_r
        jsr     c_spr
        bcs     @spr
        bit     h_cur
        bpl     @cell
        phx                            ; (2.13) the card's
        phy
        jsr     h_put
        ply
        plx
        lda     t_hid
        bmi     scr_r
        lda     #$C0
        sta     t_shown
        bra     scr_r
@spr:   jsr     h_off                  ; ((2.13) the card's cursor hidden for the bar's sprite)
        phx
        phy
        jsr     c_put
        ply
        plx
        bcs     @cell                  ; (the card refused the sprite: the cell swapped instead)
        lda     t_hid
        bmi     scr_r
        lda     #$C0
        sta     t_shown
        bra     scr_r
@cell:  lda     t_hid
        bmi     scr_r
        lda     #$80
        sta     t_shown
scr_swap:
        phy
        jsr     scr_at
        ldy     #1
        lda     [sc_cur],y
        jsr     t_swap
        sta     [sc_cur],y
        ply
scr_r:  pla
        rts

; t_rows: the screen's rows t_r0 to t_r1 - 1 cleared (scr_clear_row). sc_row kept; A changed.
t_rows:
        lda     sc_row
        pha
:       lda     t_r0
        cmp     t_r1
        bcs     :+
        sta     sc_row
        jsr     scr_clear_row
        inc     t_r0
        bra     :-
:       pla
        sta     sc_row
        rts

; scr_clear_row: the cursor's row erased (scr_erase). A, X and Y kept.
scr_clear_row:
        pha
        stz     t_c0
        lda     t_ncol
        sta     t_c1
        jsr     scr_erase
        pla
        rts

; scr_erase: the cursor's row's cells from column t_c0 to t_c1 - 1, spaces in the erased cells' colours (t_erase).
; A, X and Y kept.
scr_erase:
        bit     i_has                  ; ((2.14, oodos issue 96) an image on them cleared)
        bpl     :+
        jsr     x_erase
:       pha
        phy
        lda     sc_col
        pha
        lda     t_c0
        sta     sc_col
        jsr     scr_at
        pla
        sta     sc_col
        lda     t_c1
        sec
        sbc     t_c0
        beq     @done
        bcc     @done
        sta     t_k
        ldy     #0
:       lda     #' '
        sta     [sc_cur],y
        iny
        lda     t_erase
        sta     [sc_cur],y
        iny
        dec     t_k
        bne     :-
@done:  ply
        pla
        rts

; scr_at: sc_cur at the cursor's cell, the surface's row (sc_top + sc_row) mod t_nrow, (2.12) its offset t_off's. A,
; X and Y kept.
scr_at:
        pha
        phx
        lda     sc_top
        clc
        adc     sc_row
        cmp     t_nrow
        bcc     :+
        sbc     t_nrow
:       A16
        and     #$00FF
        asl     a
        tax
        lda     sc_col
        and     #$00FF
        asl     a
        clc
        adc     t_off,x
        clc
        adc     sc_cells
        sta     sc_cur
        A8
        lda     sc_cells + 2
        adc     #0
        sta     sc_cur + 2
        plx
        pla
        rts

; t_vs: (2.12) A (16 bits) layer 0's VSCROLL for the screen's top row: sc_top x t_cellh. A16 XY16; X and Y kept.
t_vs:
        .a16
        phx
        lda     sc_top
        and     #$00FF
        tax
        lda     #0
:       dex
        bmi     :+
        clc
        adc     t_cellh
        bra     :-
:       plx
        rts
        .a8

; t_cregs: (2.12) a text layer's CELLW, CELLH, COLS and ROWS, from register Y on: the screen's cell and size. A8
; XY16; A and Y changed.
t_cregs:
        .a8
        lda     f:sc_cw
        sta     [vb],y
        iny
        lda     f:sc_ch
        sta     [vb],y
        iny
        lda     t_ncol
        sta     [vb],y
        iny
        lda     t_nrow
        sta     [vb],y
        rts

; t_size0: (2.12, te_init) the size at the start, the kernel's (console.s: 80 x 30, 8 x 16 cells): its copies here,
; the rows' offsets. A changed; X and Y kept.
t_size0:
        A16
        lda     f:sc_ncol
        sta     t_ncol
        lda     f:sc_nrow
        sta     t_nrow
        lda     f:sc_pitch
        sta     t_pitch
        lda     f:sc_ch
        sta     t_cellh
        lda     f:sc_th
        sta     t_th
        A8
        ; (on into t_mkoff)

; t_mkoff: (2.12) t_off, each surface row's offset: row x t_pitch. A changed; X and Y kept.
t_mkoff:
        phx
        A16
        lda     t_pitch
        sta     t_offp
        ldx     #0
        lda     #0
:       sta     t_off,x
        clc
        adc     t_pitch
        inx
        inx
        cpx     #TZ_ROWS * 2
        bcc     :-
        A8
        plx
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
        bpl     :+
        bit     t_alt                  ; ((2.12, oodos issue 94) nothing to look back at from the second screen)
        bpl     @take
:       jmp     @drop                  ; (no scrollback, or the screen isn't the console's)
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
        bit     t_lk                   ; ((2.13, oodos issue 158) the card's lock the kernel's caller's)
        bmi     @yes
        lda     f:vd_lk + SL_OWN
        ora     f:vd_lk + SL_OWN + 1
        bne     @no
@yes:   plp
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

; sb_push: A (16 bits, 1 to t_nrow) rows from the screen's top kept in the scrollback, in order, if the card may be
; used (sb_can; else they aren't kept): copied on the card into the ring (sb_put), then the text surface held again
; (sb_host). Looking back, the view stays where it was, its lines that many further back (to sb_n at most), new lines
; said on the bar. A16 XY16; A changed, X and Y kept.
sb_push:
        .a16
        .i16
        phx
        phy
        sta     sb_i
        A8
        bit     t_alt                  ; ((2.12, oodos issue 94) the second screen's rows aren't kept)
        A16
        bmi     @ret
        jsr     sb_can
        bcs     @ret
        jsr     sb_go
        jsr     sb_put
        jsr     sb_host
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

; sb_put: sb_i rows from the screen's top copied on the card into the ring, in a run or two (where the screen's
; surface or the ring wraps), each run's commands sent and counted (sb_k), not waited for; the ring's place and count
; and the view's (sb_back) moved on. (2.12) A row of the ring is SB_PITCH bytes: a screen's row narrower than that
; has the rest of its ring row filled with 0 (a blank, black cell), so a wider screen later shows it blank to the
; right, and a narrower one cuts it off. The card in use (sb_go). A16 XY16; A, X and Y changed.
sb_put:
        .a16
        .i16
        lda     t_pitch
        sta     sb_w
        lda     sc_top
        and     #$00FF
        sta     sb_v                   ; the screen's top row on its surface
@run:   lda     sb_i
        bne     :+
        rts
:       lda     t_nrow                 ; a run: to the surface's end,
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
:       lda     t_th
        sta     sb_sh
        lda     sb_v
        sta     sb_sr
        lda     #K_H_HIST
        clc
        adc     t_ho
        sta     sb_dh
        lda     sb_head
        sta     sb_dr
        jsr     sb_copy
        lda     t_pitch                ; (2.12) the rest of the ring's rows: 0
        cmp     #SB_PITCH
        bcs     :+
        jsr     sb_fill
:       lda     sb_head                ; the ring on,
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
        cmp     t_nrow
        bcc     :+
        sbc     t_nrow
:       sta     sb_v
        lda     sb_i
        sec
        sbc     sb_nr
        sta     sb_i
        jmp     @run

; sb_fill: (2.12) the card's FILL of the ring's rows sb_dr to sb_dr + sb_nr - 1, from byte t_pitch to the row's end,
; with 0; sent and counted (sb_k). A16 XY16; A and X changed, Y kept.
sb_fill:
        .a16
        .i16
        lda     #K_H_HIST
        clc
        adc     t_ho
        sta     f:dp_cmd + DP_CR_ARGS    ; +0-1 the surface,
        lda     t_pitch
        sta     f:dp_cmd + DP_CR_ARGS + 2 ; +2-3 x,
        lda     sb_dr
        sta     f:dp_cmd + DP_CR_ARGS + 4 ; +4-5 y,
        lda     #SB_PITCH
        sec
        sbc     t_pitch
        sta     f:dp_cmd + DP_CR_ARGS + 6 ; +6-7 the width,
        lda     sb_nr
        sta     f:dp_cmd + DP_CR_ARGS + 8 ; +8-9 the height,
        lda     #0
        sta     f:dp_cmd + DP_CR_ARGS + 10 ; +10-11 the value
        A8
        lda     #VIDEO_FILL
        ldx     #12
        jmp     sb_send

; sb_show: the view made for sb_back (1 to sb_n): its t_nrow rows copied on the card from the ring (the lines kept) and
; from the screen (the rows after them), in runs that stop where either wraps, then the text surface held again
; (sb_host). (2.12) Each row t_pitch bytes: a line kept from a wider screen cut off, from a narrower one blank to the
; right (sb_put). Carry set if the card refused. A16 XY16; A, X and Y changed.
sb_show:
        .a16
        .i16
        lda     t_pitch
        sta     sb_w
        lda     sb_n
        sec
        sbc     sb_back
        sta     sb_v                   ; the view's top line
        stz     sb_i                   ; the view's row
@run:   lda     sb_i
        cmp     t_nrow
        bcc     :+
        jmp     sb_host
:       lda     #K_H_VIEW
        sta     sb_dh
        lda     sb_i
        sta     sb_dr
        lda     t_nrow
        sec
        sbc     sb_i
        sta     sb_nr                  ; the view's rows left, at most
        lda     sb_v
        cmp     sb_n
        bcs     @scr
        lda     #K_H_HIST              ; a line kept: no further than the last kept,
        clc
        adc     t_ho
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
@scr:   lda     t_th                   ; a row of the screen's: its surface's row,
        sta     sb_sh
        lda     sb_v
        sec
        sbc     sb_n
        sta     sb_sr
        lda     sc_top
        and     #$00FF
        clc
        adc     sb_sr
        cmp     t_nrow
        bcc     :+
        sbc     t_nrow
:       sta     sb_sr
        lda     t_nrow                 ;   no further than the surface's end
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

; sb_copy: (2.12) the card's COPY of sb_nr rows, sb_w bytes each, from surface sb_sh's row sb_sr to sb_dh's row
; sb_dr (I8 surfaces: a byte a pixel, so a rectangle sb_w wide; the two widths may differ), sent; its reply counted,
; for sb_host to wait for. A16 XY16; A and X changed, Y kept.
sb_copy:
        .a16
        .i16
        lda     sb_sh
        sta     f:dp_cmd + DP_CR_ARGS    ; +0-1 the source,
        lda     #0
        sta     f:dp_cmd + DP_CR_ARGS + 2 ; +2-3 x,
        sta     f:dp_cmd + DP_CR_ARGS + 8 ; +8-9 the destination's x,
        lda     sb_sr
        sta     f:dp_cmd + DP_CR_ARGS + 4 ; +4-5 y,
        lda     sb_dh
        sta     f:dp_cmd + DP_CR_ARGS + 6 ; +6-7 the destination,
        lda     sb_dr
        sta     f:dp_cmd + DP_CR_ARGS + 10 ; +10-11 its y,
        lda     sb_w
        sta     f:dp_cmd + DP_CR_ARGS + 12 ; +12-13 the width,
        lda     sb_nr
        sta     f:dp_cmd + DP_CR_ARGS + 14 ; +14-15 the height
        A8
        lda     #VIDEO_COPY
        ldx     #16
        ; (on into sb_send)

; sb_send: (2.12) the command A, its arguments' X bytes in dp_cmd, sent; its reply counted (sb_k), for sb_host or
; sb_wait. A8 in, A16 out; XY16; A and X changed, Y kept.
sb_send:
        .a8
        .i16
        phy
        KCALL   kt_dp_hdr
        KCALL   kt_dp_send
        ply
        inc     sb_k
        A16
        rts

; sb_host: MEM_HOST of the text surface (t_th) sent, after the copies that named it (which handed it back to the card),
; and every reply counted waited for in order, polled: the last, MEM_HOST's, gives the surface's aperture address again
; (sc_cells), and the screen may be written once it has come. Carry set if any was refused, or didn't come: the
; scrollback is given up then (sb_up clear), a card that refuses these being one it can't use. A16 XY16; A, X and Y
; changed.
sb_host:
        .a16
        .i16
        lda     t_th
        jsr     sb_hsend
        bcs     :+
        A16
        clc
        rts
        .a8
:       lda     #0
        sta     f:sb_up
        A16
        sec
        rts

; sb_hsend: (2.12) MEM_HOST of handle A (16 bits) sent, then every reply counted waited for (sb_wait), the last MEM_HOST's:
; sc_cells the address it gives. Carry set if any was refused, or didn't come. A16 in, A8 out; XY16; A, X and Y changed.
sb_hsend:
        .a16
        .i16
        sta     f:dp_cmd + DP_CR_ARGS
        A8
        lda     #DP_MEM_HOST
        ldx     #2
        jsr     sb_send
        jsr     sb_wait
        bcs     :+                     ; (MEM_HOST's carry)
        ldx     #2
@addr:  lda     f:dp_ev + DP_ER_DATA,x
        sta     sc_cells,x
        dex
        bpl     @addr
:       lda     sb_bad
        asl     a                      ; (carry: bit 7, any refused)
        rts

; sb_wait: (2.12) every reply counted (sb_k) waited for in order, polled; sb_bad bit 7 if any was refused or didn't
; come. Carry as the last one's. Any widths in; A8 out; A and X changed, Y kept.
sb_wait:
        sep     #$20
        .a8
        clc
@wait:  lda     sb_k
        beq     @ret
        lda     #DP_EV_REPLY
        KCALL   kt_dp_wait
        bcc     :+
        lda     #$80
        sta     sb_bad
:       dec     sb_k
        bra     @wait
@ret:   rts

; sb_look: layer 0 the view (VSCROLL 0: its rows in order), layer 1 the bar's text over the console's font, its
; colours the palette's second slice (PALOFS 1), then CTRL with layer 1 on. The handles and scrolls take at the next
; vertical blank, so the view and its bar come in one frame. A16 XY16; A and Y changed.
sb_look:
        .a16
        .i16
        jsr     c_off                  ; ((2.12) the cursor's sprite, if it is one, off while looking back,
        jsr     h_off                  ;   (2.13) or the card's)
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
        ldy     #VIDEO_L1_CELLW - VIDEO ; (2.12) the cells as layer 0's
        jsr     t_cregs
        lda     #1
        ldy     #VIDEO_L1_PALOFS - VIDEO
        sta     [vb],y
        lda     #VIDEO_ON_L0 | $04     ; (CTRL's bit 2: layer 1)
        ora     p_ctl                  ; ((2.12) the pointer's sprite, if shown)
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
        lda     t_th
        ldy     #VIDEO_L0_MAP - VIDEO
        sta     [vb],y
        jsr     t_vs                   ; (2.12) a row is t_cellh lines
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y
        A8
        stz     sb_new
        jsr     x_l1                   ; ((2.14, oodos issue 96) layer 1 the image's again, if there is one)
        jsr     t_ctl0                 ; (the pointer's sprite, if shown)
        ldy     #VIDEO_CTRL - VIDEO
        sta     [vb],y
        jsr     c_back                 ; ((2.12) and the cursor's again)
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
        sbc     t_pitch
        bcs     :+
        lda     #0
:       lsr     a                      ; (2 bytes a cell)
        A8
        sta     sb_ex
        plx
        jsr     @line                  ; then written
@pad:   cpy     t_pitch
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
:       cpy     t_pitch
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

; --- (2.12, oodos issue 94) the mouse's pointer (CON_POINTER) ---------------------------------------------------------
; A sprite over the screen, as a program that holds the display draws its own: sprite 0 of the console's own sprite
; table (K_H_PSPR, held through the aperture), its images in K_H_PIMG (an arrow 8 x 16, and an hourglass 16 x 16 whose
; middle is the place), both made at its first showing and kept. Its colours are the console's palette's: white 15,
; and the black of the bar's slice, 17 (0 is clear). Shown while the screen is the console's; the end of the
; foreground program hides it (te_reset).
P_BLACK         = 17
P_WHITE         = 15
P_IMG_W         = 256                  ; the images' surface: a row an image,
P_IMG_ROWS      = 8                    ;   the arrow at 0, the hourglass at 2 (an entry's image is its row), (2.12)
C_IMG           = 4                    ;   the text cursor at 4 (up to 32 x 32: rows 4 to 7)
P_SPR_SIZE      = 512                  ; the table: 64 entries of 8 bytes
P_CTL           = $08                  ; CTRL's bit 3: the sprites

; p_go: te_ptr's work: the block's place and shape read (console.s checked the shape); shown, the images and table
; made first if they aren't (refused, or the card another's: nothing shown); or hidden. A8 XY16; A, X and Y changed.
p_go:
        .a8
        .i16
        A16
        ldy     #CPB_X
        lda     [cw_p],y
        sta     p_x
        ldy     #CPB_Y
        lda     [cw_p],y
        sta     p_y
        ldy     #CPB_SHAPE
        lda     [cw_p],y
        A8
        bit     t_hide                 ; ((2.13, oodos issue 158) a terminal not shown: its shape kept, for te_show)
        bpl     :+
        sta     p_on
        stz     p_ctl
        rts
:       cmp     #0
        beq     p_hide
        sta     p_on
; p_redo: (2.13, oodos issue 158; te_show's) the pointer shown in p_on's shape (not 0) at p_x, p_y. A8 XY16; A, X and
; Y changed.
p_redo: .a8
        bit     h_ptr                  ; (2.13, oodos issue 140) the card's own pointer
        bpl     :+
        jmp     hp_go
:       bit     p_made
        bmi     :+
        jsr     p_make
        bcs     p_hide
:       jsr     p_entry
        lda     #P_CTL
        sta     p_ctl
        ; (on into p_regs)

; p_regs: the card's registers for the pointer, unless a program holds the display: the console's table and images,
; FULL (a sprite's place in the screen's pixels), and CTRL with the sprites on while it is shown (p_ctl), layer 1 on
; while looking back. A8 XY16; A and Y changed.
p_regs:
        .a8
        jsr     t_owned
        bne     @ret
        bit     p_made
        bpl     @ret
        A16
        lda     #K_H_PSPR
        ldy     #VIDEO_SPRTAB - VIDEO
        sta     [vb],y
        lda     #K_H_PIMG
        ldy     #VIDEO_SPRIMG - VIDEO
        sta     [vb],y
        A8
        lda     #1                     ; (SPRCTL's bit 0, FULL)
        ldy     #VIDEO_SPRCTL - VIDEO
        sta     [vb],y
        jsr     t_ctl0
        ldy     #VIDEO_CTRL - VIDEO
        sta     [vb],y
@ret:   rts

; t_ctl0: A (8 bits) CTRL for the console's screen: the display and layer 0, layer 1 while looking back (or, (2.14,
; oodos issue 96) on the first screen, with an image: termsx.s's), the sprites while the pointer is shown. A8.
t_ctl0:
        .a8
        lda     sb_back
        ora     sb_back + 1
        bne     @l1
        bit     t_alt
        bmi     :+
        lda     i_has
        bpl     :+
@l1:    lda     #$04                   ; (CTRL's bit 2: layer 1)
        bra     :++
:       lda     #0
:       ora     #VIDEO_ON_L0
        ora     p_ctl
        rts

; p_hide: the pointer hidden (its entry's depth 0), if it was made. A8 XY16; A and Y changed.
; (2.13) And the card's pointer hidden (PTRCTL 0), on a card that has it.
p_hide:
        .a8
        stz     p_on
        stz     p_ctl
        bit     t_hide                 ; ((2.13, oodos issue 158) a terminal not shown: nothing on the card)
        bmi     @ret
        bit     h_ptr
        bpl     :+
        lda     #0
        ldx     #VD_HW_PTR
        jsr     h_set
:       bit     p_made
        bpl     @ret
        jsr     p_at
        A16
        lda     #$4000                 ; (an entry's +6: depth 0, off)
        ldy     #6
        sta     [sc_cur],y
        A8
@ret:   rts

; p_free: (te_reset: the foreground program's end) the pointer's surfaces freed and the sprites off, if they were made
; and the card may be used now (else they stay, freed at a later end); made again at the next CON_POINTER that shows
; it. A8 XY16; A, X and Y changed.
p_free:
        .a8
        bit     t_hide                 ; ((2.13, oodos issue 158) the shown terminal's to free)
        bmi     @ret
        bit     p_made
        bpl     @ret
        jsr     sb_can
        bcs     @ret
        jsr     sb_go
        ldx     #K_H_PSPR
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        ldx     #K_H_PIMG
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        stz     p_made
        lda     #$FF
        sta     c_ks
        jsr     t_owned
        bne     :+
        jsr     t_ctl0
        ldy     #VIDEO_CTRL - VIDEO
        sta     [vb],y
:       jsr     sb_stop
@ret:   rts

; p_at: sc_cur the table's first entry (a scratch use of it: scr_at sets it afresh). A8; A changed.
p_at:
        .a8
        A16
        lda     p_tab
        sta     sc_cur
        A8
        lda     p_tab + 2
        sta     sc_cur + 2
        rts

; p_entry: sprite 0's entry written: its image (8 bits a pixel), its place (FULL), shown in front (depth 3), 8 or 16
; wide; the hourglass's middle at the place. A8 XY16; A, X and Y changed.
p_entry:
        .a8
        jsr     p_at
        A16
        ldx     p_x
        ldy     p_y
        lda     p_on
        and     #$00FF
        cmp     #CPS_BUSY
        bne     @arrow
        txa
        sec
        sbc     #7
        bcs     :+
        lda     #0
:       tax
        tya
        sec
        sbc     #7
        bcs     :+
        lda     #0
:       tay
        lda     #$400C | $1000         ; +6: depth 3, 16 wide
        pha
        lda     #2 | $8000             ; +0: image 2, 8 bits a pixel
        bra     @put
@arrow: lda     #$400C                 ; +6: depth 3, 8 wide
        pha
        lda     #0 | $8000             ; +0: image 0
@put:   phy
        ldy     #0
        sta     [sc_cur],y
        txa
        ora     #$8000                 ; +2: x, FULL
        ldy     #2
        sta     [sc_cur],y
        pla
        ldy     #4                     ; +4: y
        sta     [sc_cur],y
        pla
        ldy     #6
        sta     [sc_cur],y
        A8
        rts

; p_make: the images' surface and the table made and held, the images copied in: p_made. Carry set if the card was
; another's or refused (what was made stays, to be made again next time). A8 XY16; A, X and Y changed.
p_make:
        .a8
        .i16
        jsr     sb_can
        bcc     :+
        rts
:       jsr     sb_go
        ldx     #K_H_PIMG              ; (any left from a refusal freed first)
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        ldx     #K_H_PSPR
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        A16
        lda     #P_IMG_W
        sta     sb_w
        A8
        ldx     #K_H_PIMG
        ldy     #P_IMG_ROWS
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        jsr     sb_salloc
        bcs     @fail
        ldx     #K_H_PIMG
        KCALL   kt_vd_host
        bcs     @fail
        ldx     #2
:       lda     vd_ap,x
        sta     p_img,x
        dex
        bpl     :-
        lda     #$FF                   ; (the cursor's image drawn again: the surface is new)
        sta     c_ks
        ldy     #0
:       lda     p_arrow,y
        sta     [vd_ap],y
        iny
        cpy     #P_ARROW_SIZE
        bcc     :-
        ldx     #0
        ldy     #2 * P_IMG_W
:       lda     p_hour,x
        sta     [vd_ap],y
        inx
        iny
        cpx     #P_HOUR_SIZE
        bcc     :-
        ldx     #K_H_PSPR
        ldy     #P_SPR_SIZE
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        KCALL   kt_vd_alloc
        bcs     @fail
        ldx     #K_H_PSPR
        KCALL   kt_vd_host
        bcs     @fail
        ldx     #2
:       lda     vd_ap,x
        sta     p_tab,x
        dex
        bpl     :-
        lda     #$80
        sta     p_made
        jsr     sb_stop
        clc
        rts
@fail:  jsr     sb_stop
        sec
        rts

; --- (2.12, the owner 2026-12-17) the text cursor as a sprite: ESC [ n SP q -------------------------------------------
; A program that sets a shape (as D-Flat's port does: insert a block, overtype an underline) has its cursor drawn as
; sprite 1 of the console's sprite table (the pointer's, K_H_PSPR: made with it), at the cursor's cell, in the
; foreground colour of the cell under it (black as P_BLACK, 0 being clear), its image C_IMG in K_H_PIMG drawn again
; only when the shape, that colour or the cell changes. Shown, it is depth 3; hidden (ESC [ ? 25 l), depth 0, its
; place kept: a program blinks it by showing and hiding it in time, as the port does (the terminal has no clock of its
; own to blink by). Shape 0, the default, is the cell's colours swapped (scr_swap), as before; ESC c and the end of
; the foreground program (te_reset) go back to it. Looking back (sb_look) puts the sprite off, and the end of it
; (sb_live) back.
C_BLOCK         = 1                    ; t_cur: ESC [ 1 or 2 SP q: a block, the cell's eighths 1 to 6 (as the PC's
C_UNDER         = 2                    ;   insert shape); 3 or 4: an underline, its eighths 6 and 7;
C_BAR           = 3                    ;   5 or 6: a bar, a quarter of the cell's width (at least a pixel), its height

; c_shape: ESC [ n SP q (t_p): the cursor's shape; 0 the cell's colours swapped, 1-6 the sprite's shapes (blinking or
; steady alike: a program blinks it), others dropped. Inside a write, so the cursor isn't shown: from a sprite to
; another or to the cell, the sprite off; the write's scr_show shows the new one. A8 XY16; A changed.
; (2.13, oodos issue 125) And the card's cursor's blink: 0 and the odd shapes blink (H_BLINK), the even ones are steady,
; as a terminal's are; the card blinks it (the sprite's shapes are still a program's to blink).
c_shape:
        .a8
        lda     t_p + 1
        bne     @ret
        lda     t_p
        cmp     #7
        bcs     @ret
        pha                            ; (2.13) the blink: 0 and odd, H_BLINK; even, steady
        lsr     a
        bcs     @blink
        bne     @steady
@blink: lda     #H_BLINK
        bra     :+
@steady:
        lda     #0
:       sta     h_blk
        pla
        inc     a
        lsr     a                      ; 0 0, 1-2 1, 3-4 2, 5-6 3
        cmp     t_cur
        beq     @ret
        pha
        jsr     c_spr
        bcc     :+
        jsr     c_off
:       pla
        sta     t_cur
@ret:   rts

; c_spr: (2.13) carry set if the cursor is a sprite: a shape set (t_cur) that the card can't draw (h_cur clear, or the
; bar). A8; A changed.
c_spr:
        .a8
        lda     t_cur
        beq     @no
        cmp     #C_BAR
        beq     @yes
        bit     h_cur
        bmi     @no
@yes:   sec
        rts
@no:    clc
        rts

; c_none: the cursor its cell's colours again (ESC c, te_reset): the sprite off if it was one. Not shown when called.
; A8 XY16; A and Y changed.
c_none:
        .a8
        lda     #H_BLINK               ; ((2.13) the card's cursor blinking again)
        sta     h_blk
        jsr     c_spr
        bcc     :+
        jsr     c_off
:       stz     t_cur
        rts

; c_off: the cursor's sprite (entry 1) off, its place kept, if the table is made. Any widths, kept; carry clear; A and
; Y changed.
c_off:
        php
        sep     #$20
        .a8
        bit     t_hide                 ; ((2.13, oodos issue 158) the table the shown terminal's)
        bmi     :+
        bit     p_made
        bpl     :+
        jsr     p_at
        A16
        lda     #0
        ldy     #8 + 6
        sta     [sc_cur],y
:       plp
        clc
        rts

; c_back: (sb_live) the cursor's sprite shown again after looking back, if it is one and shown. Any widths; A, X, Y
; and the flags kept.
; (2.13) Or the card's cursor, h_put.
c_back:
        php
        sep     #$20
        .a8
        pha
        bit     t_shown
        bvc     @r
        phx
        phy
        jsr     c_spr
        bcc     :+
        jsr     c_put
        bra     :++
:       jsr     h_put
:       ply
        plx
@r:     pla
        plp
        rts

; c_put: (scr_show's, a shape set) the cursor's sprite at its cell, shown; off if it is hidden or the view looks
; back. The table and images made first if they aren't: carry set if the card refused them (or is another's), so
; scr_show swaps the cell instead. A8 XY16; A, X and Y changed.
c_put:
        .a8
        .i16
        lda     t_hid
        bmi     c_off
        lda     sb_back
        ora     sb_back + 1
        bne     c_off
        bit     p_made
        bmi     :+
        jsr     p_make
        bcc     :+
        rts
:       jsr     scr_at
        ldy     #1
        lda     [sc_cur],y
        and     #$0F
        bne     :+
        lda     #P_BLACK
:       sta     c_c
        cmp     c_kc
        bne     @draw
        lda     t_cur
        cmp     c_ks
        bne     @draw
        lda     f:sc_cw
        cmp     c_kw
        bne     @draw
        lda     f:sc_ch
        cmp     c_kh
        beq     @ent
@draw:  jsr     c_draw
@ent:   lda     sc_col
        sta     c_ma
        lda     f:sc_cw
        sta     c_mb
        jsr     c_mul
        jsr     p_at
        A16
        lda     c_mr
        ora     #$8000                 ; +2: x, FULL
        ldy     #8 + 2
        sta     [sc_cur],y
        A8
        lda     sc_row
        sta     c_ma
        lda     f:sc_ch
        sta     c_mb
        jsr     c_mul
        A16
        lda     c_mr                   ; +4: y
        ldy     #8 + 4
        sta     [sc_cur],y
        lda     #C_IMG | $8000         ; +0: its image, 8 bits a pixel
        ldy     #8
        sta     [sc_cur],y
        lda     c_sz                   ; +6: depth 3, its size
        ldy     #8 + 6
        sta     [sc_cur],y
        A8
        lda     #P_CTL
        sta     p_ctl
        jsr     p_regs
        clc
        rts

; c_draw: the cursor's image (C_IMG) drawn for t_cur, c_c and the cell (sc_cw x sc_ch, cut at 32 x 32): its rows of
; the shape in c_c, the rest clear; the sprite's size 8, 16 or 32 each way, the cell's or more (c_sz). A8 XY16; A, X
; and Y changed.
c_draw:
        .a8
        .i16
        lda     c_c
        sta     c_kc
        lda     t_cur
        sta     c_ks
        lda     f:sc_cw
        sta     c_kw
        lda     f:sc_ch
        sta     c_kh
        ldx     #0                     ; the width: 8, 16 or 32
        lda     #8
        sta     c_w
        lda     c_kw
        cmp     #9
        bcc     :+
        inx
        asl     c_w
        cmp     #17
        bcc     :+
        inx
        asl     c_w
:       txa
        asl     a
        asl     a
        asl     a
        asl     a
        sta     c_sz + 1               ; (+7's bits 4-5)
        ldx     #0                     ; the height, the same
        lda     #8
        sta     c_h
        lda     c_kh
        cmp     #9
        bcc     :+
        inx
        asl     c_h
        cmp     #17
        bcc     :+
        inx
        asl     c_h
:       txa
        lsr     a                      ; (+7's bits 6-7)
        ror     a
        ror     a
        ora     c_sz + 1
        sta     c_sz + 1
        lda     #$0C
        sta     c_sz
        lda     c_kh                   ; the rows drawn, of the cell (cut to the sprite's)
        cmp     c_h
        bcc     :+
        lda     c_h
:       sta     c_ma
        sta     c_r1
        stz     c_r0
        lda     c_kw                   ; the columns
        cmp     c_w
        bcc     :+
        lda     c_w
:       sta     c_x1
        lda     t_cur
        cmp     #C_BAR
        bne     :+
        lda     c_x1
        lsr     a
        lsr     a
        bne     @bar
        inc     a
@bar:   sta     c_x1
        bra     @img
:       cmp     #C_UNDER
        beq     @under
        lda     #1                     ; the block: eighths 1 to 6
        jsr     c_eighth
        sta     c_r0
        lda     #7
        jsr     c_eighth
        sta     c_r1
        bra     @img
@under: lda     #6                     ; the underline: eighths 6 and 7
        jsr     c_eighth
        sta     c_r0
@img:   A16
        lda     p_img
        clc
        adc     #C_IMG * 256
        sta     sc_cur
        A8
        lda     p_img + 2
        adc     #0
        sta     sc_cur + 2
        ldy     #0
        stz     c_r
@row:   lda     c_r
        cmp     c_h
        bcs     @done
        stz     c_on
        cmp     c_r0
        bcc     :+
        cmp     c_r1
        bcs     :+
        inc     c_on
:       stz     c_cx
@col:   lda     c_cx
        cmp     c_w
        bcs     @next
        lda     c_on
        beq     @clr
        lda     c_cx
        cmp     c_x1
        bcs     @clr
        lda     c_c
        bra     @put
@clr:   lda     #0
@put:   sta     [sc_cur],y
        iny
        inc     c_cx
        bra     @col
@next:  inc     c_r
        bra     @row
@done:  rts

; c_eighth: A (8 bits) the row at A eighths of the cell's height drawn (c_ma): c_ma x A / 8. A8; A changed.
c_eighth:
        .a8
        sta     c_mb
        lda     c_ma
        pha
        jsr     c_mul
        pla
        sta     c_ma
        A16
        lda     c_mr
        lsr     a
        lsr     a
        lsr     a
        A8
        rts

; c_mul: c_mr (16 bits) c_ma x c_mb (bytes; c_mb used up). A8; A changed.
c_mul:
        .a8
        A16
        stz     c_mr
        lda     c_ma
        and     #$00FF
        sta     c_t
        A8
@lp:    lda     c_mb
        beq     @done
        lsr     c_mb
        bcc     @sh
        A16
        lda     c_mr
        clc
        adc     c_t
        sta     c_mr
        A8
@sh:    A16
        asl     c_t
        A8
        bra     @lp
@done:  rts

; --- (2.13, oodos issues 125 and 140) the card's own text cursor and mouse pointer --------------------------------------
; A video card with VIDEO_F_CURSOR draws the text cursor itself (oo-2's hw/design.md, "The text cursor"), and one with
; VIDEO_F_POINTER the mouse's pointer (its "The mouse pointer"); te_init asks DP_FEATURES (h_init). With the cursor,
; the terminal gives the card its cell (CURX, and CURY the text surface's row, as scr_at's), its lines (CURTOP to CURBOT:
; the whole cell for the default shape and the block, the cell's last two for the underline), its blink (H_BLINK
; frames, or steady: ESC [ n SP q) and shown or hidden; the card draws it in the cell's colours swapped, follows the
; layer's scroll and its cell, and blinks it, so a change of font or mode draws nothing here: the next scr_show gives
; it the new cell's lines. The bar, which the card has no shape for, stays the sprite (c_put). With the pointer, the
; terminal gives the card its place, shown or hidden, and its shape: the card's own arrow (PTRIMG 0), or for CPS_BUSY
; the hourglass, an I8 surface of its own (K_H_PBUSY) in the console's colours, its middle at the place, made when it
; is first wanted and freed at the foreground program's end. Every register is written through h_set, which keeps it
; in video.s's vd_hw too: VID_OPEN hides both (oregs), and VID_CLOSE's con_regs puts them back as they were. On a card
; without the bits, the sprites as before.
H_BLINK         = 16                   ; the cursor's blink: shown 16 frames, hidden 16 (some 0.27 s each at 640 x 480)
HC_CTL          = 0                    ; vd_hw's bytes (video.s's hw_regs): CURCTL,
HC_BLINK        = 1                    ;   CURBLINK,
HC_TOP          = 2                    ;   CURTOP,
HC_BOT          = 3                    ;   CURBOT,
HC_X            = 4                    ;   CURX (2),
HC_Y            = 6                    ;   CURY (2), CURCOL at 8 (0: the cell's colours swapped)
HP_CTL          = VD_HW_PTR            ;   PTRCTL,
HP_PAL          = VD_HW_PTR + 1        ;   PTRPAL,
HP_X            = VD_HW_PTR + 2        ;   PTRX (2),
HP_Y            = VD_HW_PTR + 4        ;   PTRY (2),
HP_HOTX         = VD_HW_PTR + 6        ;   PTRHOTX,
HP_HOTY         = VD_HW_PTR + 7        ;   PTRHOTY,
HP_IMG          = VD_HW_PTR + 8        ;   PTRIMG (2)
P_HOUR_HOT      = 7                    ; the hourglass's middle, its hotspot each way

; h_init: (te_init) h_cur and h_ptr from the card's DP_FEATURES byte 2; the cursor blinking, nothing made. A8 XY16; A
; and Y changed.
h_init:
        .a8
        .i16
        stz     h_cur
        stz     h_ptr
        stz     h_made
        lda     #H_BLINK
        sta     h_blk
        ldy     #DP_FEATURES + 2
        lda     [vb],y
        and     #VIDEO_F_CURSOR
        beq     :+
        lda     #$80
        sta     h_cur
:       lda     [vb],y
        and     #VIDEO_F_POINTER
        beq     :+
        lda     #$80
        sta     h_ptr
:       rts

; h_set: A (8 bits) into vd_hw's byte X, and the card's register for it (hw_regs's), unless a program holds the
; display: con_regs writes it then. A8 XY16; A and X kept, Y changed.
h_set:
        .a8
        .i16
        bit     t_hide                 ; ((2.13, oodos issue 158) a terminal not shown: neither)
        bmi     @h
        sta     f:vd_hw,x
        pha
        jsr     t_owned
        bne     @r
        A16
        lda     f:hw_regs,x
        and     #$00FF
        tay
        A8
        lda     1,s
        sta     [vb],y
@r:     pla
@h:     rts

; h_set2: A (16 bits) into vd_hw's bytes X and X + 1 (h_set), the low byte first: a 16-bit register takes its value
; when its high byte is written. A16 in, A8 out; X one more, Y changed.
h_set2:
        .a16
        .i16
        pha
        A8
        jsr     h_set
        lda     2,s
        inx
        jsr     h_set
        pla
        pla
        rts

; h_put: (scr_show's, c_back's) the card's cursor at the cursor's cell, its shape's lines and blink, shown unless it
; is hidden (t_hid) or the view looks back. A8 XY16; A, X and Y changed.
h_put:
        .a8
        .i16
        A16
        lda     sc_col
        and     #$00FF
        ldx     #HC_X
        jsr     h_set2
        .a8
        lda     sc_top                 ; (the surface's row, as scr_at's)
        clc
        adc     sc_row
        cmp     t_nrow
        bcc     :+
        sbc     t_nrow
:       A16
        and     #$00FF
        ldx     #HC_Y
        jsr     h_set2
        .a8
        lda     f:sc_ch
        dec     a
        ldx     #HC_BOT
        jsr     h_set
        lda     t_cur
        cmp     #C_UNDER
        bne     :+
        lda     f:sc_ch                ; the underline: the cell's last two lines
        dec     a
        dec     a
        bra     :++
:       lda     #0                     ; the default and the block: the whole cell
:       ldx     #HC_TOP
        jsr     h_set
        lda     h_blk
        ldx     #HC_BLINK
        jsr     h_set
        lda     t_hid
        bmi     @off
        lda     sb_back
        ora     sb_back + 1
        bne     @off
        lda     #VIDEO_CUR_SHOW
        bra     :+
@off:   lda     #0
:       ldx     #HC_CTL                ; (last: a write to it starts the blink shown)
        jmp     h_set

; h_off: the card's cursor hidden, if the card has it (looking back, the bar's sprite). Any widths; A, X, Y and the
; flags kept.
h_off:
        php
        sep     #$20
        rep     #$10
        .a8
        .i16
        bit     h_cur
        bpl     :+
        pha
        phx
        phy
        lda     #0
        ldx     #HC_CTL
        jsr     h_set
        ply
        plx
        pla
:       plp
        rts

; hp_go: (p_go's, on a card with the pointer) the pointer shown at p_x, p_y in p_on's shape: the card's arrow, or the
; hourglass (made first if it isn't: the arrow if the card refuses it or is another's). A8 XY16; A, X and Y changed.
hp_go:
        .a8
        .i16
        lda     p_on
        cmp     #CPS_BUSY
        bne     @arrow
        bit     h_made
        bmi     :+
        jsr     hp_make
        bcs     @arrow
:       lda     #P_HOUR_HOT
        ldx     #HP_HOTX
        jsr     h_set
        inx
        jsr     h_set
        lda     #0
        ldx     #HP_PAL
        jsr     h_set
        A16
        lda     #K_H_PBUSY
        bra     @img
@arrow: .a8
        bit     h_own                  ; ((2.13) a program's own, CON_PTRSHAPE's)
        bpl     @card
        lda     h_hx
        ldx     #HP_HOTX
        jsr     h_set
        lda     h_hy
        inx
        jsr     h_set
        lda     h_pal
        ldx     #HP_PAL
        jsr     h_set
        A16
        lda     #K_H_PUSER
        clc
        adc     t_ho
        bra     @img
@card:  .a8
        lda     #0                     ; (the card's arrow has its own hotspot, its tip)
        ldx     #HP_HOTX
        jsr     h_set
        inx
        jsr     h_set
        ldx     #HP_PAL
        jsr     h_set
        A16
        lda     #0
@img:   .a16
        ldx     #HP_IMG
        jsr     h_set2
        .a8
        A16
        lda     p_x
        ldx     #HP_X
        jsr     h_set2
        .a8
        A16
        lda     p_y
        ldx     #HP_Y
        jsr     h_set2
        .a8
        lda     #VIDEO_PTR_SHOW
        ldx     #HP_CTL
        jmp     h_set

; hp_make: the hourglass's surface (K_H_PBUSY, I8 16 x 16) made and held, its pixels copied in: h_made. Carry set if
; the card was another's or refused (what was made stays, freed next time). A8 XY16; A, X and Y changed.
hp_make:
        .a8
        .i16
        jsr     sb_can
        bcc     :+
        rts
:       jsr     sb_go
        ldx     #K_H_PBUSY             ; (one left from a refusal freed first)
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        A16
        lda     #16
        sta     sb_w
        A8
        ldx     #K_H_PBUSY
        ldy     #16
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        jsr     sb_salloc
        bcs     @fail
        ldx     #K_H_PBUSY
        KCALL   kt_vd_host
        bcs     @fail
        ldy     #0
:       lda     p_hour,y
        sta     [vd_ap],y
        iny
        cpy     #P_HOUR_SIZE
        bcc     :-
        lda     #$80
        sta     h_made
        jsr     sb_stop
        clc
        rts
@fail:  jsr     sb_stop
        sec
        rts
        .assert P_HOUR_SIZE = 16 * 16, error, "hp_make: the hourglass, 16 x 16"

; h_free: (te_reset: the foreground program's end) the hourglass's surface freed, the card's pointer naming its own
; arrow first, if it was made and the card may be used now (else it stays, freed at a later end). A8 XY16; A, X and Y
; changed.
h_free:
        .a8
        .i16
        bit     t_hide                 ; ((2.13, oodos issue 158) the shown terminal's to free)
        bmi     @ret
        bit     h_made
        bpl     @ret
        jsr     sb_can
        bcs     @ret
        A16
        lda     #0
        ldx     #HP_IMG
        jsr     h_set2
        .a8
        jsr     sb_go
        ldx     #K_H_PBUSY
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        stz     h_made
        jsr     sb_stop
@ret:   rts

; --- (2.13, oodos issue 140) a program's own arrow: CON_PTRSHAPE ------------------------------------------------------
; The program's pixels copied into a surface of the console's (K_H_PUSER, of the block's size and format, held through
; the aperture), named in PTRIMG with its hotspot and PTRPAL whenever the pointer is the arrow (hp_go), until the
; program gives the card's arrow back (PSB_W 0) or ends (te_reset's hs_free). The hourglass stays the console's.

; hs_go: te_pshape's work: the block at [cw_p] read and checked; h_err 0, or E_BADARG (a size past 64 or 0 high, a
; format not I4, I8 or RGB444, a slice past 15), E_UNSUPP (no pointer of the card's), E_BUSY (the card's lock held by
; another this moment), E_NOMEM (the card refused the surface). A8 XY16; A, X and Y changed.
hs_go:
        .a8
        .i16
        A16
        stz     h_err
        ldy     #PSB_W
        lda     [cw_p],y
        bne     :+
        jsr     hs_free                ; (W 0: the card's arrow again)
        .a8
        jmp     hs_show
:       .a16
        cmp     #65
        bcs     @bad
        sta     hs_w
        ldy     #PSB_H
        lda     [cw_p],y
        beq     @bad
        cmp     #65
        bcs     @bad
        sta     hs_h
        ldy     #PSB_PAL
        lda     [cw_p],y
        cmp     #16
        bcs     @bad
        A8
        sta     h_pal
        A16
        ldy     #PSB_FMT
        lda     [cw_p],y
        cmp     #VFMT_I4
        bcc     @bad
        cmp     #VFMT_RGB444 + 1
        bcs     @bad
        A8
        sta     hs_f
        bra     @fmt
@bad:   A16
        lda     #E_BADARG
        sta     h_err
        A8
        rts
@fmt:   bit     h_ptr
        bmi     :+
        A16
        lda     #E_UNSUPP
        sta     h_err
        A8
        rts
:       ;  The bytes: a row the width x the format's bits rounded up to 16 bits, times the height.
        lda     hs_f
        cmp     #VFMT_I8
        beq     @i8
        bcs     @rgb
        A16                            ; I4: (w + 3) / 4 words
        lda     hs_w
        clc
        adc     #3
        lsr     a
        lsr     a
        asl     a
        bra     @row
@i8:    .a8
        A16                            ; I8: (w + 1) / 2 words
        lda     hs_w
        inc     a
        lsr     a
        asl     a
        bra     @row
@rgb:   .a8
        A16                            ; RGB444: w words
        lda     hs_w
        asl     a
@row:   ldx     hs_h
        jsr     hs_mul                 ; hs_n the bytes
        A8
        ldy     #PSB_HOTX
        lda     [cw_p],y
        sta     h_hx
        iny
        lda     [cw_p],y
        sta     h_hy
        ;  The card: the old shape let go of (the pointer naming the card's arrow meanwhile), the new one made.
        jsr     sb_can
        bcc     :+
        A16
        lda     #E_BUSY
        sta     h_err
        A8
        rts
:       jsr     hs_free
        jsr     sb_go
        ldx     #K_H_PUSER             ; (one left from a refusal freed first)
        jsr     t_xho
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        A16
        lda     #K_H_PUSER
        clc
        adc     t_ho
        sta     f:dp_cmd + DP_CR_ARGS
        lda     hs_w
        sta     f:dp_cmd + DP_CR_ARGS + 2
        lda     hs_h
        sta     f:dp_cmd + DP_CR_ARGS + 4
        A8
        lda     hs_f                   ; (VFMT_ are the card's formats)
        sta     f:dp_cmd + DP_CR_ARGS + 6
        lda     #DP_MA_MAPPABLE
        sta     f:dp_cmd + DP_CR_ARGS + 7
        lda     #VIDEO_SURF_ALLOC
        ldx     #8
        KCALL   kt_dp_hdr
        KCALL   kt_vd_do
        bcs     @nomem
        ldx     #K_H_PUSER
        jsr     t_xho
        KCALL   kt_vd_host
        bcs     @nomem
        ldy     #PSB_BUF               ; the program's pixels (sc_cur a scratch pointer here: scr_at sets it afresh)
        lda     [cw_p],y
        sta     sc_cur
        iny
        lda     [cw_p],y
        sta     sc_cur + 1
        iny
        lda     [cw_p],y
        sta     sc_cur + 2
        ldy     #0
:       cpy     hs_n
        bcs     :+
        lda     [sc_cur],y
        sta     [vd_ap],y
        iny
        bra     :-
:       lda     #$80
        sta     h_own
        jsr     sb_stop
        bra     hs_show
@nomem: jsr     sb_stop
        A16
        lda     #E_NOMEM
        sta     h_err
        A8
        rts
        .assert VFMT_I4 = VIDEO_FMT_I4 && VFMT_I8 = VIDEO_FMT_I8 && VFMT_RGB444 = VIDEO_FMT_RGB444, error, "hs_go: formats"

; hs_show: the arrow shown again in the shape now chosen, if it is the pointer's shape. A8 XY16; A, X and Y changed.
hs_show:
        .a8
        lda     p_on
        cmp     #CPS_ARROW
        bne     :+
        jmp     hp_go
:       rts

; hs_mul: hs_n (16 bits) A x X (16 bits each, X at most 64). A16 XY16 in, A16 out; A and X changed.
hs_mul:
        .a16
        stz     hs_n
:       cpx     #0
        beq     :+
        pha
        clc
        adc     hs_n
        sta     hs_n
        pla
        dex
        bra     :-
:       rts

; hs_free: the program's arrow let go of, if one is loaded and the card may be used now (else it stays, freed at a
; later end or load): PTRIMG the card's arrow first if it names it. Any widths in, A8 out; A, X and Y changed.
; (A shape the card can't let go of now stays on it, the pointer no longer naming it: the next load frees it first.)
hs_free:
        sep     #$20
        .a8
        .i16
        bit     h_own
        bpl     @ret
        stz     h_own
        A16
        lda     #K_H_PUSER
        clc
        adc     t_ho
        cmp     f:vd_hw + HP_IMG
        A8
        bne     :+
        A16
        lda     #0
        ldx     #HP_IMG
        jsr     h_set2
        .a8
:       jsr     sb_can
        bcs     @ret
        jsr     sb_go
        ldx     #K_H_PUSER
        jsr     t_xho
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     sb_stop
@ret:   rts

; --- (2.12, oodos issue 93) the size, and the cell block ----------------------------------------------------------

; tz_go: te_size's work (above). The new layout: the screen's rows kept from the top as they were, but when there are
; fewer rows than the cursor's row needs, those above it that don't fit are taken off the top, into the scrollback as if
; they had scrolled off; each kept row cut off at the new last column, or blank to the right of its old one (the owner,
; 2026-12-17: long lines are cut off, not wrapped again). Made in the text surface's other handle (K_H_TEXT2 for
; K_H_TEXT, and back): allocated first, so a refusal changes nothing; filled with blanks; the kept rows copied in; held
; through the aperture; then the view made again at the new shape (refused: no scrollback, as if the card had none);
; then layer 0 shown it (with the cell, the font and the size, at one vertical blank), and the old surface freed after
; that blank. The cursor keeps its place on the text, at the last column at most. A8 XY16; A, X and Y changed.
tz_go:
        .a8
        .i16
        lda     f:tz_w
        sta     t_k
        A16
        lda     f:vd_sw                ; (oodos issue 92) the console's mode's width, from the card's list
        jsr     tz_div
        cmp     #TZ_COLS + 1
        bcc     :+
        lda     #TZ_COLS
:       sta     tz_c
        A8
        lda     f:tz_h
        sta     t_k
        A16
        lda     f:vd_sh
        jsr     tz_div
        cmp     #TZ_ROWS + 1
        bcc     :+
        lda     #TZ_ROWS
:       sta     tz_r
        A8
        jsr     scr_hide
        A16
        lda     sb_back                ; (looking back: back at the end first)
        beq     :+
        jsr     sb_live
:       lda     tz_c
        cmp     t_ncol
        bne     @lay
        lda     tz_r
        cmp     t_nrow
        bne     @lay
        A8                             ; the same size: the cell and the font alone
        lda     f:tz_h                 ; ((2.14, oodos issue 96) a cell of another height: the images freed)
        cmp     t_cellh
        beq     :+
        jsr     x_stop
        jsr     x_free
:       jsr     tz_cell
        jsr     tz_regs
        jmp     scr_show
@lay:   A8
        jsr     x_stop                 ; ((2.14, oodos issue 96) the images freed: the size changes)
        jsr     x_free
        jsr     sb_go
        A16
        jsr     t_other                ; the other handle
        sta     tz_nh
        lda     tz_c
        asl     a
        sta     sb_w
        A8
        ldx     tz_nh
        ldy     tz_r
        lda     #DP_MA_MAPPABLE
        jsr     sb_salloc
        bcc     :+
        lda     f:tz_bad               ; refused: nothing changed
        ora     #$80
        sta     f:tz_bad
        jsr     sb_stop
        jmp     scr_show
:       ;  The rows taken off the top: those above the cursor's that the new rows can't hold.
        A16
        lda     sc_row
        and     #$00FF
        inc     a
        sec
        sbc     tz_r
        bcs     :+
        lda     #0
:       sta     tz_skip
        beq     :+
        sta     sb_i
        A8
        lda     t_alt                  ; ((2.12, oodos issue 94) the first screen's alone)
        eor     #$80
        and     f:sb_up
        A16
        bpl     :+
        jsr     sb_put                 ; (kept as the scrolling keeps them)
:       ;  The new surface blank (MEM_FILL, a cell's two bytes), then the kept rows copied in.
        lda     tz_c
        asl     a
        sta     sb_w                   ; (the new row's bytes: sb_put used sb_w)
        A8
        jsr     tz_blank
        A16
        lda     t_pitch                ; each row: as much as both widths have
        cmp     sb_w
        bcs     :+
        sta     sb_w
:       lda     t_th
        sta     sb_sh
        lda     tz_nh
        sta     sb_dh
        stz     sb_dr
        lda     sc_top                 ; from the screen's row tz_skip, on its surface
        and     #$00FF
        clc
        adc     tz_skip
        cmp     t_nrow
        bcc     :+
        sbc     t_nrow
:       sta     sb_sr
        lda     t_nrow                 ; the rows: the old less those taken off, the new at most
        sec
        sbc     tz_skip
        cmp     tz_r
        bcc     :+
        lda     tz_r
:       sta     tz_n
@run:   lda     tz_n
        beq     @host
        lda     t_nrow                 ; a run: to the old surface's end at most
        sec
        sbc     sb_sr
        cmp     tz_n
        bcc     :+
        lda     tz_n
:       sta     sb_nr
        jsr     sb_copy
        lda     sb_dr
        clc
        adc     sb_nr
        sta     sb_dr
        lda     tz_n
        sec
        sbc     sb_nr
        sta     tz_n
        stz     sb_sr                  ; (the next run from the surface's first row)
        bra     @run
@host:  lda     tz_nh                  ; the new surface held: sc_cells its address
        jsr     sb_hsend
        bcc     :+
        lda     f:tz_bad               ; (refused: the screen as it was, held again, the new surface freed)
        ora     #$80
        sta     f:tz_bad
        A16
        lda     t_th
        jsr     sb_hsend
        ldx     tz_nh
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     sb_stop
        jmp     scr_show
:       ;  The size now the new one: the screen's rows and the cursor.
        A16
        lda     t_th
        pha                            ; (the old surface, freed below)
        lda     tz_nh
        sta     t_th
        sta     f:sc_th
        lda     tz_c
        sta     t_ncol
        sta     f:sc_ncol
        asl     a
        sta     t_pitch
        sta     f:sc_pitch
        lda     tz_r
        sta     t_nrow
        sta     f:sc_nrow
        A8
        jsr     t_mkoff
        jsr     t_reg0                 ; ((2.12, oodos issue 94) the whole screen scrolling,
        bit     t_alt                  ;   and the second screen's size noted as changed, for t_altl)
        bpl     :+
        lda     #$C0
        sta     t_alt
:       stz     sc_top
        lda     sc_row
        sec
        sbc     tz_skip
        sta     sc_row
        lda     sc_col
        cmp     t_ncol
        bcc     :+
        lda     t_ncol                 ; cut off: the last column
        dec     a
        sta     sc_col
        stz     t_wrap
:       lda     t_sv                   ; ESC 7's place, held to the screen
        cmp     t_nrow
        bcc     :+
        lda     t_nrow
        dec     a
        sta     t_sv
:       lda     t_sv + 1
        cmp     t_ncol
        bcc     :+
        lda     t_ncol
        dec     a
        sta     t_sv + 1
:       jsr     tz_cell
        ;  The view again, at the new shape (the bar's row cleared: its old width's cells are gone): (2.13, oodos
        ;  issue 158) the shown terminal's, the view being its alone.
        bit     t_hide
        bmi     @show
        lda     f:sb_up
        bpl     @show
        ldx     #K_H_VIEW
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     sb_vmake
        bcc     :+
        lda     #0
        sta     f:sb_up
        bra     @show
:       ldy     #SB_PITCH - 1
        lda     #0
:       sta     [sb_bar],y
        dey
        bpl     :-
@show:  jsr     tz_regs                ; shown at the next vertical blank,
        lda     #VIDEO_VSYNC           ;   and the old surface freed after it
        ldx     #0
        KCALL   kt_dp_hdr
        KCALL   kt_vd_do
        plx
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     sb_stop
        lda     f:tz_bad
        ora     #$40                   ; (the size changed)
        sta     f:tz_bad
        jmp     scr_show

; tz_blank: (2.12, oodos issue 94: t_alth's too) the card's MEM_FILL of surface tz_nh, tz_r rows of sb_w bytes: spaces
; in the default colours; sent and counted (sb_k). A8 XY16; A and X changed, Y kept.
tz_blank:
        .a8
        A16
        lda     tz_nh
        sta     f:dp_cmd + DP_CR_ARGS    ; +0-1 the handle,
        lda     #0
        sta     f:dp_cmd + DP_CR_ARGS + 2 ; +2-5 the offset,
        sta     f:dp_cmd + DP_CR_ARGS + 4
        sta     f:dp_cmd + DP_CR_ARGS + 8 ; (+8-9: the length's high word)
        lda     tz_r                   ; +6-9 the length: the rows x the row's bytes (38,400 at most)
        tax
        lda     #0
:       clc
        adc     sb_w
        dex
        bne     :-
        sta     f:dp_cmd + DP_CR_ARGS + 6
        lda     #$0002 | (' ' << 8)    ; +10 the unit, 2; +11-12 the value: a space,
        sta     f:dp_cmd + DP_CR_ARGS + 10
        A8
        lda     #ATTR_K                ;   in the default colours
        sta     f:dp_cmd + DP_CR_ARGS + 12
        lda     #DP_MEM_FILL
        ldx     #13
        jsr     sb_send
        A8
        rts

; tz_cell: the cell's height kept (t_cellh) and the kernel's cell (sc_cw, sc_ch) the new one. A8 XY16; A changed.
tz_cell:
        .a8
        lda     f:tz_w
        sta     f:sc_cw
        lda     f:tz_h
        sta     f:sc_ch
        sta     t_cellh
        stz     t_cellh + 1
        rts

; tz_regs: layer 0 the screen, unless a program holds the display: its surface, the font, the cell and the size, and
; VSCROLL at its top row; all taken at the next vertical blank. A8 XY16; A and Y changed.
tz_regs:
        .a8
        .i16
        jsr     t_owned
        bne     @ret
        ldy     #VIDEO_L0_CELLW - VIDEO
        jsr     t_cregs
        A16
        lda     t_th
        ldy     #VIDEO_L0_MAP - VIDEO
        sta     [vb],y
        lda     f:tz_font
        ldy     #VIDEO_L0_TILE - VIDEO
        sta     [vb],y
        jsr     t_vs
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y
        A8
@ret:   rts

; tz_div: A (16 bits) / t_k (8 bits, not 0), rounded down, in A. A16 XY16; X changed.
tz_div:
        .a16
        .i16
        ldx     #0
        sta     t_tmp
        lda     t_k
        and     #$00FF
        sta     sb_t
        lda     t_tmp
:       cmp     sb_t
        bcc     :+
        sbc     sb_t
        inx
        bra     :-
:       txa
        rts

; tc_go: te_cells's work (above). CCB_COL, CCB_ROW, CCB_W, CCB_H and CCB_PITCH read, CCB_BUF into cw_p (the block's
; pointer no longer needed); the rectangle held to the screen; each row's cells copied by the CPU from the buffer to the
; surface (scr_at's place for it), the buffer's pointer on by its pitch a row. A8 XY16; A, X and Y changed.
tc_go:
        .a8
        .i16
        A16
        ldy     #CCB_COL
        lda     [cw_p],y
        sta     cc_col
        ldy     #CCB_ROW
        lda     [cw_p],y
        sta     cc_row
        ldy     #CCB_W
        lda     [cw_p],y
        sta     cc_w
        ldy     #CCB_H
        lda     [cw_p],y
        sta     cc_h
        ldy     #CCB_PITCH
        lda     [cw_p],y
        bne     :+
        lda     cc_w
        asl     a
:       sta     cc_pit
        ldy     #CCB_BUF + 2
        lda     [cw_p],y
        and     #$00FF
        tax
        ldy     #CCB_BUF
        lda     [cw_p],y
        sta     cw_p
        stx     cw_p + 2
        lda     cc_col                 ; held to the screen: nothing past its edges
        cmp     t_ncol
        bcs     @ret
        lda     cc_row
        cmp     t_nrow
        bcs     @ret
        lda     t_ncol
        sec
        sbc     cc_col
        cmp     cc_w
        bcs     :+
        sta     cc_w
:       lda     t_nrow
        sec
        sbc     cc_row
        cmp     cc_h
        bcs     :+
        sta     cc_h
:       lda     cc_w
        asl     a
        sta     cc_n
        beq     @ret
        A8
        lda     sc_row
        pha
        lda     sc_col
        pha
        lda     cc_col
        sta     sc_col
        lda     cc_row
        sta     sc_row
@row:   A16
        lda     cc_h
        beq     @done
        dec     cc_h
        A8
        jsr     scr_at
        ldy     #0
:       lda     [cw_p],y
        sta     [sc_cur],y
        iny
        cpy     cc_n
        bcc     :-
        inc     sc_row
        A16
        lda     cw_p
        clc
        adc     cc_pit
        sta     cw_p
        A8
        lda     cw_p + 2
        adc     #0
        sta     cw_p + 2
        bra     @row
@done:  A8
        pla
        sta     sc_col
        pla
        sta     sc_row
@ret:   A8
        rts

        .segment "TRODATA"
; (2.11, oodos issue 91) ESC ['s final bytes that act, group 1's, and what each does (t_csi).
; (2.12, oodos issue 94) Then group 2's: insert and delete lines, delete, insert and erase characters, the region.
; (2.13, oodos issue 95) Then group 3's: the answers.
t_fin:          .byte   "ABCDHfGdJKmLMP@Xrnct", 0
t_jmp:          .word   .loword(c_up), .loword(c_down), .loword(c_right), .loword(c_left), .loword(c_pos)
                .word   .loword(c_pos), .loword(c_col), .loword(c_row), .loword(c_ed), .loword(c_el), .loword(c_sgr)
                .word   .loword(c_il), .loword(c_dl), .loword(c_dch), .loword(c_ich), .loword(c_ech), .loword(c_stbm)
                .word   .loword(c_dsr), .loword(c_da), .loword(c_win)
        .assert (* - t_jmp) / 2 = 20, error, "t_jmp: one for each of t_fin's"
s_da:           .byte   "?62;22c", 0   ; (2.13) ESC [ c's answer's rest: a VT220 (62) with colour (22)
s_das:          .byte   "?62;4;22c", 0 ;   (2.14, oodos issue 96) and with sixel images (4)
s_ok:           .byte   "0n", 0        ;   ESC [ 5 n's: all is well
; The ANSI colours (0 black, 1 red, 2 green, 3 yellow, 4 blue, 5 magenta, 6 cyan, 7 white) as the palette's, the PC's
; (0 black, 1 blue, 2 green, 3 cyan, 4 red, 5 magenta, 6 brown, 7 light grey): bits 0 and 2 swapped.
t_pc:           .byte   0, 4, 2, 6, 1, 5, 3, 7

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

; (2.12, oodos issue 94) The pointer's images (p_make): the arrow, 8 x 16, and the hourglass, 16 x 16, a byte a pixel:
; 0 clear, PK the outline's black, PW white.
PK              = P_BLACK
PW              = P_WHITE
p_arrow:        .byte   PK, 0, 0, 0, 0, 0, 0, 0
                .byte   PK, PK, 0, 0, 0, 0, 0, 0
                .byte   PK, PW, PK, 0, 0, 0, 0, 0
                .byte   PK, PW, PW, PK, 0, 0, 0, 0
                .byte   PK, PW, PW, PW, PK, 0, 0, 0
                .byte   PK, PW, PW, PW, PW, PK, 0, 0
                .byte   PK, PW, PW, PW, PW, PW, PK, 0
                .byte   PK, PW, PW, PW, PW, PW, PW, PK
                .byte   PK, PW, PW, PW, PW, PK, PK, PK
                .byte   PK, PW, PK, PW, PW, PK, 0, 0
                .byte   PK, PK, 0, PK, PW, PW, PK, 0
                .byte   PK, 0, 0, PK, PW, PW, PK, 0
                .byte   0, 0, 0, 0, PK, PW, PW, PK
                .byte   0, 0, 0, 0, PK, PW, PW, PK
                .byte   0, 0, 0, 0, 0, PK, PK, 0
                .byte   0, 0, 0, 0, 0, 0, 0, 0
P_ARROW_SIZE    = * - p_arrow
p_hour:         .byte   PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK
                .byte   PK, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PK
                .byte   PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK
                .byte   0, PK, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PK, 0
                .byte   0, PK, PW, PW, PK, PK, PK, PK, PK, PK, PK, PK, PW, PW, PK, 0
                .byte   0, 0, PK, PW, PW, PK, PK, PK, PK, PK, PK, PW, PW, PK, 0, 0
                .byte   0, 0, 0, PK, PW, PW, PK, PK, PK, PK, PW, PW, PK, 0, 0, 0
                .byte   0, 0, 0, 0, PK, PW, PW, PK, PK, PW, PW, PK, 0, 0, 0, 0
                .byte   0, 0, 0, 0, PK, PW, PW, PK, PK, PW, PW, PK, 0, 0, 0, 0
                .byte   0, 0, 0, PK, PW, PW, PW, PK, PK, PW, PW, PW, PK, 0, 0, 0
                .byte   0, 0, PK, PW, PW, PW, PW, PK, PK, PW, PW, PW, PW, PK, 0, 0
                .byte   0, PK, PW, PW, PW, PK, PK, PK, PK, PK, PK, PW, PW, PW, PK, 0
                .byte   0, PK, PW, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PW, PK, 0
                .byte   PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK
                .byte   PK, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PW, PK
                .byte   PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK, PK
P_HOUR_SIZE     = * - p_hour

; --- (2.14, oodos issue 169; the design: the oocs wiki's "oodos-debug-channel") the debug channel, group $06 ---------
; DBG_WRITE's lines, DBG_LEVEL and DBG_CONFIG (console.s's dbg_h calls TE_DBG with X the function), and the kernel's
; thread's writing of a file's (sys_start calls TE_DBG with X $FFFF). Where the lines go, and the level filter, are
; the whole system's: dg_dest and dg_lvl, set by DBG_CONFIG (the shell's DEBUG), COM1 and DBG_INFO at the start.
;
; A line is made whole in dg_ob, in its destination's form (dg_form), then put whole or not at all:
;   COM1:  CR LF, the marker ESC _ d ; L ; ID ; NAME ESC \ (L the level's letter, ID the writer's process ID, NAME
;          its name: dg_name), L and a space, the level's colour (ESC [ 31 m and the rest; none for info), the text,
;          ESC [ 0 m (not for info), CR LF.
;          Into the debug ring (console.s's dr_rb, DR_RING bytes), its length first; COM1's handler sends it once
;          COM1's own ring is empty, whole once begun, and leaves out the CR LF if COM1 is at a line's start already
;          (console.s's c1_fill). While a full-screen program has COM1's terminal (dg_c1fs: termc1.s's c1_cells
;          sets it, c1_end clears it), the line goes all inside the APC string, ESC _ d ; L ; ID ; NAME ; text ESC \, so
;          the program's screen is kept.
;   COM2:  as COM1's, without the CR LF in front, straight into COM2's transmit ring (serial.s's so_tb), which its
;          handler empties at 115,200 baud: COM2 is OODOS's meanwhile (so_own OWN_KERNEL, so SIO_OPEN is E_BUSY).
;   FILE:  L, a space, the text, CR LF; into the debug ring, which the kernel's thread empties into the file (df_),
;          opened to append, written and closed each time, so nothing is open across a card change; the program
;          writing never waits for the card. A file that can't be written (a full volume, a card write-protected,
;          taken out or changed): the lines go to COM1 from then on, the kernel says so on COM1 and the screen, and
;          DBG_CONFIG's DCB_WHY says why.
; In a file and inside an APC string the text's escape codes and control characters (a TAB kept) are left out; on a
; terminal they are passed on. A line that doesn't fit is dropped, never waited for (the program being watched keeps
; its timing): counted (dg_drop, since the setting; dg_pend, not yet said), and the next line that fits is preceded by
; a warning line, W -- N debug lines dropped.
;
; (2.14, oodos issue 182) The setting marker, ESC _ s ; DEST ; L ESC \ (DEST OFF, COM1, COM2 or FILE; L the level
; filter's letter), goes on COM1 whatever the destination, so a program reading COM1 (the emulator's Debug window)
; knows the setting: once at the start (the kernel's thread's first df_go), and each time it is made (DBG_CONFIG's, and
; df_fall's). dg_smark makes it from the setting of now into console.s's ds_b, in place of one not yet sent, and
; c1_fill sends it whole, between COM1's own lines and the debug lines.
;
; DBG_WRITE and DBG_CONFIG run in the caller's call, the kernel lock held, never asleep; the file's writing runs in
; the kernel's thread and sleeps, so the two keep their own variables (dg_, df_). The ring has one writer (dg_copy,
; under the kernel lock) and one reader at a time (COM1's handler, or the thread), as dr_to says: a ring holding
; lines for one destination takes no lines for another until it is empty.

DF_COM1         = 0                    ; dg_form: COM1's, marked and coloured,
DF_COM2         = 1                    ;   COM2's (no CR LF in front),
DF_APC          = 2                    ;   COM1's while a full-screen program has it: all inside ESC _ ... ESC \,
DF_FILE         = 3                    ;   a file's (DF_APC and up: the text's escape codes left out)
DG_ROOM        = 200                  ; an entry's bytes at most: its length, then COM1's longest line (195)
DG_NAME         = 8                    ; (2.14, oodos issue 182) a marker's name's characters at most
        .assert DG_ROOM < 256 && 1 + 2 + 11 + 1 + DG_NAME + 2 + 5 + DBG_LINE + 4 + 2 <= DG_ROOM, error, "DG_ROOM"

        .segment "TBSS"
dg_dest:        .res    1              ; where the lines go: DBG_OFF, DBG_COM1, DBG_COM2 or DBG_FILE
dg_lvl:         .res    1              ; the level filter: the highest level sent
dg_drop:        .res    2              ; the lines dropped since the setting (held at $FFFF)
dg_pend:        .res    2              ;   those not yet said by a warning line
dg_why:         .res    2              ; why the file stopped: 0, or the error
dg_c1fs:        .res    1              ; bit 7: a full-screen program has COM1's terminal (termc1.s's)
dg_path:        .res    DBG_PATH_MAX + 1 ; the file's path
; the caller's (DBG_WRITE, DBG_CONFIG)
dg_a:           .res    2              ; the caller's A and Y
dg_y:           .res    2
dg_lv:          .res    1              ; the line's level
dg_form:        .res    1              ; DF_
dg_strip:       .res    1              ; bit 7: the text's escape codes left out (DF_APC, DF_FILE)
dg_res:         .res    2              ; DBG_WRITE's A
dg_si:          .res    2              ; the string's next byte
dg_last:        .res    1              ; bit 7: its last line read
dg_any:         .res    1              ; bit 7: a line put
dg_pid:         .res    1              ; the writer's process ID
dg_rec:         .res    2              ;   (2.14, oodos issue 182) and its record (k_procs's)
dg_tn:          .res    2              ; the line's text: its bytes,
dg_txt:         .res    DBG_LINE       ;   and they
dg_on:          .res    2              ; dg_ob's bytes,
dg_k:           .res    2              ;   its entries (1, or 2 with the warning line),
dg_e:           .res    2              ;   the entry being made's first byte
dg_ob:          .res    2 * DG_ROOM   ; the entries: the warning line's, then the line's, each its length then its bytes
dg_cl:          .res    1              ; dg_body's: the level,
dg_cp:          .res    1              ;   the process ID,
dg_cr:          .res    2              ;   (2.14, oodos issue 182) its record, for its name (dg_name),
dg_nx:          .res    2              ;   dg_name's: dg_ob's next byte,
dg_nn:          .res    1              ;   the name's characters left
dg_isw:         .res    1              ;   bit 7: the warning line's text
dg_n:           .res    2              ; dg_dec's number,
dg_d:           .res    1              ;   its digit,
dg_z:           .res    1              ;   bit 7: a digit said
dg_h:           .res    2              ; dg_copy's: the ring's head
dg_l:           .res    1              ;   an entry's bytes left
dg_boot:        .res    1              ; (2.14, oodos issue 182) bit 7: the setting marker of the start not yet made
dg_sm:          .res    DS_MAX         ;   dg_smark's: the marker, first byte first,
dg_smn:         .res    2              ;   its bytes
dg_qry:         .res    2              ; DBG_CONFIG's: bit 15, only told (DBG_ASK),
dg_nd:          .res    2              ;   the destination,
dg_nl:          .res    2              ;   the level,
dg_pp:          .res    4              ;   the path's pointer,
dg_np:          .res    DBG_PATH_MAX + 1 ;  and the path
; the kernel's thread's (the file)
df_path:        .res    DBG_PATH_MAX + 1 ; the file's path, for this pass
df_buf:         .res    DR_RING        ; the lines gathered, their length bytes left out
df_n:           .res    2              ;   their bytes
df_hd:          .res    2              ; the ring's head at the gathering
df_t:           .res    2              ;   and its tail once they are written
df_l:           .res    1              ; an entry's bytes left
df_h:           .res    2              ; the file's handle
df_err:         .res    2              ; the error
df_op:          .res    OPB_SIZE       ; FS_OPEN's block
df_rw:          .res    RWB_SIZE       ; FS_WRITE's

        .segment "TCODE"
        .a8
        .i16

; te_dbg: X a function of group $06: its handler (A and Y the caller's; A and the carry back, A16 XY16 in and out);
; X $FFFF: the kernel's thread's (df_go: every register and the flags kept).
te_dbg:
        cpx     #$FFFF
        bne     :+
        jmp     df_go
:       .a16
        phb
        phk
        plb
        sta     dg_a
        sty     dg_y
        txa
        sep     #$20
        .a8
        cmp     #<DBG_LEVEL
        beq     @lev
        bcs     @cfg
        jsr     dg_write
        bra     @ret
@lev:   jsr     dg_level
        bra     @ret
@cfg:   jsr     dg_config
@ret:   .a16                           ; (each back A16: the result in A and the carry)
        plb
        rtl
        .a8
        .assert DBG_WRITE = $0600 && DBG_LEVEL = $0601 && DBG_CONFIG = $0602, error, "te_dbg: group $06's order"

; dg_level: DBG_LEVEL: A the level filter, 0 if off. A8 in; A16 out, carry clear.
dg_level:
        .a8
        lda     dg_dest
        beq     :+
        lda     dg_lvl
:       rep     #$20
        .a16
        and     #$00FF
        clc
        rts
        .a8

; dg_write: DBG_WRITE: the string at dg_a, bank dg_y, a line a LF, at level dg_y's high byte. A8 in; A16 out: A
; DBG_SENT, DBG_FILTERED or DBG_DROPPED, carry clear; or E_BADARG, carry set.
dg_write:
        .a8
        lda     dg_y + 1
        beq     @bad
        cmp     #DBG_TRACE + 1
        bcs     @bad
        sta     dg_lv
        lda     dg_dest
        beq     @filt
        lda     dg_lvl
        cmp     dg_lv
        bcc     @filt
        jsr     dg_mkform
        A16
        lda     dg_a
        sta     cw_p
        lda     dg_y
        and     #$00FF
        sta     cw_p + 2
        stz     dg_res
        stz     dg_si
        lda     f:K_CUR                ; the writer's process ID, and its record
        sta     dg_rec
        tax
        A8
        lda     f:PR_ID + OS_BANK * $10000,x
        sta     dg_pid
        stz     dg_any
        lda     [cw_p]
        beq     @done                  ; (an empty string: nothing)
@line:  jsr     dg_text
        jsr     dg_put
        bit     dg_last
        bpl     @line
        bit     dg_any
        bpl     @done
        jsr     dg_kick
@done:  A16
        lda     dg_res
        clc
        rts
@filt:  A16
        lda     #DBG_FILTERED
        clc
        rts
@bad:   A16
        lda     #E_BADARG
        sec
        rts
        .a8

; dg_mkform: dg_form and dg_strip, for dg_dest (not DBG_OFF). A8; A changed.
dg_mkform:
        .a8
        lda     dg_dest
        cmp     #DBG_FILE
        beq     @set                   ; (DF_FILE)
        cmp     #DBG_COM2
        bne     @com1
        lda     #DF_COM2
        bra     @set
@com1:  lda     #DF_COM1
        bit     dg_c1fs
        bpl     @set
        lda     #DF_APC
@set:   sta     dg_form
        cmp     #DF_APC
        ror     a                      ; (carry: DF_APC or DF_FILE, to bit 7)
        sta     dg_strip
        rts
        .assert DF_FILE = DBG_FILE, error, "dg_mkform: DF_FILE"

; dg_text: the string's next line, from dg_si, into dg_txt (dg_tn bytes): to its LF or its end, CRs left out, cut at
; DBG_LINE with ~ at the cut; with dg_strip, escape codes and control characters but TAB left out. dg_si past it,
; dg_last bit 7 if the string ends with it. A8 XY16; A, X and Y changed.
dg_text:
        .a8
        ldy     dg_si
        ldx     #0
        stz     dg_last
@c:     lda     [cw_p],y
        beq     @z
        iny
        cmp     #$0A
        beq     @lf
        cmp     #$0D
        beq     @c
        cmp     #$20
        bcs     @keep
        cmp     #$09
        beq     @keep
        bit     dg_strip
        bpl     @keep
        cmp     #$1B
        bne     @c                     ; another control character: left out
        lda     [cw_p],y               ; ESC: it and the byte after left out; ESC [ to its final byte
        beq     @c
        cmp     #$0A
        beq     @c
        iny
        cmp     #'['
        bne     @c
@csi:   lda     [cw_p],y
        beq     @c
        cmp     #$0A
        beq     @c
        iny
        cmp     #$40
        bcc     @csi
        bra     @c
@keep:  cpx     #DBG_LINE
        bcs     @over
        sta     dg_txt,x
        inx
        bra     @c
@over:  lda     #'~'
        sta     dg_txt + DBG_LINE - 1
        bra     @c
@lf:    lda     [cw_p],y
        bne     @end
@z:     lda     #$80
        sta     dg_last
@end:   stx     dg_tn
        sty     dg_si
        rts

; dg_put: the line (dg_txt, at dg_lv, by dg_pid), preceded by the warning line if lines were dropped, made in dg_ob
; and put where it goes, whole; or, with no room, dropped and counted (dg_res DBG_DROPPED). A8 XY16; A, X, Y changed.
dg_put:
        .a8
        ldx     #0
        A16
        stz     dg_k
        lda     dg_pend
        A8
        beq     :+
        lda     #DBG_WARN              ; the warning line, OODOS's own (ID 1)
        sta     dg_cl
        lda     #OWN_KERNEL
        sta     dg_cp
        A16
        lda     #.loword(k_procs)      ;   (its record the first, OODOS's: proc.s's proc_init)
        sta     dg_cr
        A8
        lda     #$80
        sta     dg_isw
        jsr     dg_entry
:       lda     dg_lv
        sta     dg_cl
        lda     dg_pid
        sta     dg_cp
        A16
        lda     dg_rec
        sta     dg_cr
        A8
        stz     dg_isw
        jsr     dg_entry
        stx     dg_on
        jsr     dg_room
        bcc     @drop
        jsr     dg_copy
        A16
        stz     dg_pend
        A8
        lda     #$80
        sta     dg_any
        rts
@drop:  A16
        inc     dg_pend
        bne     :+
        dec     dg_pend
:       inc     dg_drop
        bne     :+
        dec     dg_drop
:       lda     #DBG_DROPPED
        sta     dg_res
        A8
        rts

; dg_entry: an entry made at dg_ob + X (dg_body's line, its length byte first); X past it, dg_k counted. A8 XY16; A
; and Y changed.
dg_entry:
        .a8
        stx     dg_e
        inx
        jsr     dg_body
        phx
        A16
        inc     dg_k
        txa
        clc
        sbc     dg_e                   ; (X - dg_e - 1: the bytes after the length)
        ldx     dg_e
        A8
        sta     dg_ob,x
        plx
        rts

; dg_body: a line's bytes at dg_ob + X in dg_form's form: level dg_cl, process ID dg_cp ((2.14, oodos issue 182) and
; its name, from its record dg_cr), its text dg_txt's (dg_tn bytes) or, with dg_isw, the warning's. X past them. A8
; XY16; A and Y changed.
dg_body:
        .a8
        lda     dg_form
        cmp     #DF_FILE
        beq     @file
        cmp     #DF_COM1
        bne     :+
        ldy     #.loword(s_crlf)       ; COM1's: from a line's start
        jsr     dg_s
:       ldy     #.loword(s_mark)       ; ESC _ d ;
        jsr     dg_s
        jsr     dg_let
        lda     #';'
        jsr     dg_b
        A16
        lda     dg_cp
        and     #$00FF
        sta     dg_n
        A8
        jsr     dg_dec
        lda     #';'                   ; ((2.14, oodos issue 182) ; and the name)
        jsr     dg_b
        jsr     dg_name
        lda     dg_form
        cmp     #DF_APC
        beq     @apc
        ldy     #.loword(s_st)         ; ESC \ ends the marker
        jsr     dg_s
        jsr     dg_let
        lda     #' '
        jsr     dg_b
        jsr     dg_col                 ; the level's colour
        php
        jsr     dg_tout
        plp
        bcc     @crlf
        ldy     #.loword(s_sgr0)       ; and back, then CR LF (s_sgr0 runs on into s_crlf)
        jmp     dg_s
@crlf:  ldy     #.loword(s_crlf)
        jmp     dg_s
@apc:   lda     #';'
        jsr     dg_b
        jsr     dg_tout
        ldy     #.loword(s_st)
        jmp     dg_s
@file:  jsr     dg_let
        lda     #' '
        jsr     dg_b
        jsr     dg_tout
        bra     @crlf

; dg_name: (2.14, oodos issue 182) the name of the process whose record is dg_cr at dg_ob + X: its PR_NAME (PROC_LIST's
; PLE_NAME, its file's name) to its first '.', at most DG_NAME characters, each that isn't a character from ! to ~, or
; is a ;, sent as _ (so a marker's name never holds a ; or an ESC). X past it. A8 XY16; A and Y changed.
dg_name:
        .a8
        stx     dg_nx
        ldy     dg_cr
        lda     #DG_NAME
        sta     dg_nn
@c:     tyx
        lda     f:PR_NAME + OS_BANK * $10000,x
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
@keep:  ldx     dg_nx
        sta     dg_ob,x
        inx
        stx     dg_nx
        iny
        dec     dg_nn
        bne     @c
@end:   ldx     dg_nx
        rts
        .assert DG_NAME < 16, error, "dg_name: within PR_NAME's 16 bytes"

; dg_let: dg_cl's letter at dg_ob + X. A8 XY16; A and Y changed; X past it.
dg_let:
        .a8
        A16
        lda     dg_cl
        and     #$00FF
        tay
        A8
        lda     dg_lets - 1,y
        ; (on into dg_b)

; dg_b: A at dg_ob + X, X past it. A8 XY16.
dg_b:
        .a8
        sta     dg_ob,x
        inx
        rts

; dg_s: the 0-ended string at Y (this bank) at dg_ob + X. A8 XY16; A and Y changed.
dg_s:
        .a8
:       lda     a:0,y
        beq     :+
        jsr     dg_b
        iny
        bra     :-
:       rts

; dg_col: dg_cl's colour (ESC [ n m) at dg_ob + X; carry set if one was (not for DBG_INFO). A8 XY16; A, Y changed.
dg_col:
        .a8
        A16
        lda     dg_cl
        and     #$00FF
        asl     a
        tay
        lda     dg_cols - 2,y
        tay
        A8
        beq     :+
        jsr     dg_s
        sec
        rts
:       clc
        rts

; dg_tout: the line's text at dg_ob + X: dg_txt's dg_tn bytes, or with dg_isw the warning's, "-- N debug lines
; dropped" (N dg_pend). A8 XY16; A and Y changed.
dg_tout:
        .a8
        bit     dg_isw
        bmi     @w
        ldy     #0
@t:     cpy     dg_tn
        bcs     @r
        lda     dg_txt,y
        jsr     dg_b
        iny
        bra     @t
@r:     rts
@w:     ldy     #.loword(s_dd)
        jsr     dg_s
        A16
        lda     dg_pend
        sta     dg_n
        A8
        jsr     dg_dec
        ldy     #.loword(s_dds)
        A16
        lda     dg_pend
        dec     a
        A8
        bne     :+
        ldy     #.loword(s_dd1)
:       jmp     dg_s

; dg_dec: dg_n (16 bits) in decimal at dg_ob + X, no leading zeros. A8 XY16; A and Y changed.
dg_dec:
        .a8
        stz     dg_z
        ldy     #0
@p:     lda     #'0'
        sta     dg_d
        A16
@s:     lda     dg_n
        cmp     dg_tens,y
        bcc     @put
        sbc     dg_tens,y
        sta     dg_n
        A8
        inc     dg_d
        A16
        bra     @s
@put:   A8
        lda     dg_d
        cpy     #8                     ; (the units: always said)
        beq     @say
        cmp     #'0'
        bne     @say
        bit     dg_z
        bpl     @next
@say:   jsr     dg_b
        lda     #$80
        sta     dg_z
@next:  iny
        iny
        cpy     #10
        bcc     @p
        rts

; dg_room: carry set if dg_ob's entries fit where they go: the debug ring (its lines dg_dest's, or empty: made so),
; or COM2's ring (their bytes, their length bytes left out). A8 XY16; A changed.
dg_room:
        .a8
        lda     dg_form
        cmp     #DF_COM2
        beq     @com2
        A16
        lda     f:dr_head
        cmp     f:dr_tail
        A8
        bne     :+
        lda     dg_dest                ; empty: its lines dg_dest's from now
        sta     f:dr_to
:       lda     f:dr_to
        cmp     dg_dest
        bne     @no
        A16
        lda     #DR_RING
        clc
        adc     f:dr_tail
        sec
        sbc     f:dr_head
        cmp     dg_on
        A8
        rts
@com2:  A16
        lda     #SO_RING
        clc
        adc     f:so_tt
        sec
        sbc     f:so_th
        clc
        adc     dg_k
        cmp     dg_on
        A8
        rts
@no:    clc
        rts

; dg_copy: dg_ob's entries where they go (dg_room found room): into the debug ring whole, its head moved once; or
; their bytes into COM2's ring. A8 XY16; A, X and Y changed.
dg_copy:
        .a8
        ldy     #0
        lda     dg_form
        cmp     #DF_COM2
        beq     @com2
        A16
        lda     f:dr_head
        sta     dg_h
@r:     cpy     dg_on
        bcs     @rend
        lda     dg_h
        and     #DR_RING - 1
        tax
        A8
        lda     dg_ob,y
        sta     f:dr_rb,x
        A16
        inc     dg_h
        iny
        bra     @r
@rend:  lda     dg_h
        sta     f:dr_head              ; (one store: the lines there whole for the reader)
        A8
        rts
@com2:  A16
        lda     f:so_th
        sta     dg_h
        A8
@e:     cpy     dg_on
        bcs     @cend
        lda     dg_ob,y                ; an entry's length
        iny
        sta     dg_l
@b:     lda     dg_l
        beq     @e
        dec     dg_l
        A16
        lda     dg_h
        and     #SO_RING - 1
        tax
        inc     dg_h
        A8
        lda     dg_ob,y
        iny
        sta     f:so_tb,x
        bra     @b
@cend:  A16
        lda     dg_h
        sta     f:so_th
        A8
        rts

; dg_kick: lines put: COM1's THR-empty interrupt on (if the serial card's handler is there), or COM2's, or the
; kernel's thread woken for the file. A8 XY16; A, X and Y changed.
dg_kick:
        .a8
        lda     dg_form
        cmp     #DF_FILE
        beq     @file
        cmp     #DF_COM2
        beq     @com2
        jmp     dg_c1on
@com2:  php
        sei
        lda     f:so_ier
        ora     #UART_IER_THRE
        sta     f:so_ier
        sta     f:COM2 + UART_IER
        plp
        rts
@file:  KCALL   kt_wake
        rts

; dg_c1on: COM1's THR-empty interrupt on, if the serial card's handler is there (else COM1 is polled, and its next
; byte sends what waits first). A8; A changed.
dg_c1on:
        .a8
        lda     f:kb_on
        and     #KB_COM1
        beq     @r
        php
        sei
        lda     f:c1_ier
        ora     #UART_IER_THRE
        sta     f:c1_ier
        sta     f:COM1 + UART_IER
        plp
@r:     rts

; dg_smark: (2.14, oodos issue 182) the setting marker, ESC _ s ; DEST ; L ESC \, made from the setting of now
; (dg_dest, dg_lvl) into console.s's ds_b, last byte first, in place of one not yet sent (c1_fill sends one whole, so
; none is part sent), and COM1 told. A8 XY16; A, X and Y changed.
dg_smark:
        .a8
        ldy     #0
        ldx     #.loword(s_smark)      ; ESC _ s ;
        jsr     @s
        A16
        lda     dg_dest
        and     #$00FF
        asl     a
        tax
        lda     dg_dests,x
        tax
        A8
        jsr     @s                     ; OFF, COM1, COM2 or FILE
        lda     #';'
        sta     dg_sm,y
        iny
        A16
        lda     dg_lvl
        and     #$00FF
        tax
        A8
        lda     dg_lets - 1,x
        sta     dg_sm,y
        iny
        ldx     #.loword(s_st)         ; ESC \
        jsr     @s
        sty     dg_smn
        ldx     #0
        php
        sei
@cp:    lda     dg_sm,x                ; the ith byte to ds_b's (n - 1 - i)th
        dey
        phx
        tyx
        sta     f:ds_b,x
        plx
        inx
        cpy     #0
        bne     @cp
        A16
        lda     dg_smn
        sta     f:ds_left
        A8
        plp
        jmp     dg_c1on
@s:     lda     a:0,x                  ; the 0-ended string at X (this bank) at dg_sm + Y
        beq     :+
        sta     dg_sm,y
        inx
        iny
        bra     @s
:       rts
        .assert 2 + 2 + 4 + 1 + 1 + 2 <= DS_MAX, error, "dg_smark: the longest marker fits ds_b"

; dg_config: DBG_CONFIG: the block (DCB_) at dg_a, bank dg_y. Each argument checked before anything changes. A8 in;
; A16 out: A 0, carry clear; or the error, carry set.
dg_config:
        .a8
        A16
        jsr     dg_blk
        lda     [cw_p]                 ; DCB_LEN
        cmp     #DCB_SIZE
        jcc     @bad
        stz     dg_qry
        ldy     #DCB_DEST
        lda     [cw_p],y
        cmp     #DBG_ASK
        bne     :+
        lda     #$8000
        sta     dg_qry
        jmp     @out
:       cmp     #DBG_FILE + 1
        jcs     @bad
        sta     dg_nd
        ldy     #DCB_LEVEL
        lda     [cw_p],y
        sta     dg_nl
        lda     dg_nd
        beq     @lok                   ; (DBG_OFF: the level isn't read)
        lda     dg_nl
        jeq     @bad
        cmp     #DBG_TRACE + 1
        jcs     @bad
@lok:   lda     dg_nd
        cmp     #DBG_FILE
        bne     @c2
        ldy     #DCB_PATH              ; a file: its path, or the one set before
        lda     [cw_p],y
        sta     dg_pp
        iny
        iny
        lda     [cw_p],y
        and     #$00FF
        sta     dg_pp + 2
        ora     dg_pp
        bne     @path
        A8
        lda     dg_path
        A16
        jeq     @bad
        lda     #0
        sta     dg_np
        bra     @ok
@path:  lda     dg_pp                  ; copied to dg_np: 1 to DBG_PATH_MAX characters
        sta     cw_p
        lda     dg_pp + 2
        sta     cw_p + 2
        ldy     #0
        A8
:       lda     [cw_p],y
        sta     dg_np,y
        beq     :+
        iny
        cpy     #DBG_PATH_MAX + 1
        bcc     :-
        A16
        bra     @bad
:       A16
        jsr     dg_blk
        cpy     #0
        jeq     @bad
        bra     @ok
@bad:   lda     #E_BADARG
        sec
        rts
@c2:    cmp     #DBG_COM2              ; COM2: there, and no program's
        bne     @ok
        A8
        lda     dg_dest
        cmp     #DBG_COM2
        beq     @ok8
        lda     f:SER_ID
        CARD_AT_LEAST SER_ID_V1
        A16
        bcc     :+
        lda     #E_NODEV
        sec
        rts
:       A8
        lda     f:so_own
        A16
        beq     @ok
        lda     #E_BUSY
        sec
        rts
@ok8:   A16
@ok:    A8                             ; all checked: the setting made
        lda     dg_dest
        cmp     #DBG_COM2
        bne     :+
        lda     dg_nd
        cmp     #DBG_COM2
        beq     :+
        KCALL   kt_srel                ; COM2 given back
:       lda     dg_nd
        cmp     #DBG_COM2
        bne     :+
        cmp     dg_dest
        beq     :+
        jsr     dg_com2                ; COM2 taken
:       lda     dg_nd
        cmp     #DBG_FILE
        bne     @set
        lda     dg_np
        beq     @set                   ; (the path set before)
        ldx     #DBG_PATH_MAX
:       lda     dg_np,x
        sta     dg_path,x
        dex
        bpl     :-
@set:   lda     dg_nd
        sta     dg_dest
        beq     :+
        lda     dg_nl
        sta     dg_lvl
:       jsr     dg_smark               ; ((2.14, oodos issue 182) the setting, said on COM1)
        A16
        stz     dg_drop
        stz     dg_pend
        stz     dg_why
@out:   ldy     #DCB_DEST              ; (A16) the setting, told
        lda     dg_dest
        and     #$00FF
        sta     [cw_p],y
        ldy     #DCB_LEVEL
        lda     dg_lvl
        and     #$00FF
        sta     [cw_p],y
        ldy     #DCB_DROPPED
        lda     dg_drop
        sta     [cw_p],y
        ldy     #DCB_WHY
        lda     dg_why
        sta     [cw_p],y
        ldy     #DCB_RES
        lda     #0
        sta     [cw_p],y
        lda     dg_qry                 ; only told: the path, if asked for, into the caller's room
        bpl     :+
        ldy     #DCB_PATH
        lda     [cw_p],y
        sta     dg_pp
        iny
        iny
        lda     [cw_p],y
        and     #$00FF
        sta     dg_pp + 2
        ora     dg_pp
        beq     :+
        lda     dg_pp
        sta     cw_p
        lda     dg_pp + 2
        sta     cw_p + 2
        ldy     #0
        A8
@cp:    lda     dg_path,y
        sta     [cw_p],y
        beq     @cpd
        iny
        bra     @cp
@cpd:   A16
:       lda     #0
        clc
        rts
        .a8

; dg_blk: cw_p the caller's block again (dg_a, bank dg_y). A16; A changed.
dg_blk:
        .a16
        lda     dg_a
        sta     cw_p
        lda     dg_y
        and     #$00FF
        sta     cw_p + 2
        rts
        .a8

; dg_com2: COM2 the debug channel's: its format, divisor and modem lines kept for serial.s's sio_release, then 115,200
; baud, 8-N-1, the FIFOs on and emptied, no flow control, its receive interrupt off, its transmit ring empty, so_own
; OODOS's own. A8 XY16; A changed.
dg_com2:
        .a8
        php
        sei
        lda     f:COM2 + UART_LCR
        sta     f:so_lcr
        ora     #UART_LCR_DLAB
        sta     f:COM2 + UART_LCR
        lda     f:COM2 + UART_DLL
        sta     f:so_dll
        lda     f:COM2 + UART_DLM
        sta     f:so_dlm
        lda     f:COM2 + UART_MCR
        sta     f:so_mcr
        lda     #UART_LCR_DLAB
        sta     f:COM2 + UART_LCR
        lda     #DG_DIV115200
        sta     f:COM2 + UART_DLL
        lda     #0
        sta     f:COM2 + UART_DLM
        lda     #UART_LCR_8N1
        sta     f:COM2 + UART_LCR
        lda     #UART_FCR_ON | UART_FCR_RXRST | UART_FCR_TXRST
        sta     f:COM2 + UART_FCR
        lda     #UART_MCR_DTR | UART_MCR_RTS | UART_MCR_OUT2
        sta     f:COM2 + UART_MCR
        lda     #0
        sta     f:so_flow
        sta     f:so_held
        sta     f:so_ier
        sta     f:COM2 + UART_IER
        A16
        lda     f:so_th
        sta     f:so_tt
        lda     #0
        sta     f:so_want
        A8
        lda     #OWN_KERNEL
        sta     f:so_own
        plp
        rts
DG_DIV115200    = 1                    ; 1,843,200 / 16 / 115,200

; --- the kernel's thread's: the file ---------------------------------------------------------------------------------

; df_go: (TE_DBG with X $FFFF, sys_start's) ((2.14, oodos issue 182) the first time, the setting marker of the start;)
; while the debug ring holds lines for a file: they are gathered, the file
; opened to append (made if it isn't there), written and closed, and the ring's tail moved past them; it sleeps
; meanwhile (the file lock, the card), while more lines may come. A file that can't be written: df_fall. Every
; register and the flags kept.
df_go:
        TENTER0
        bit     dg_boot                ; ((2.14, oodos issue 182) the first: the setting marker of the start)
        bpl     @go
        stz     dg_boot
        jsr     dg_smark
@go:    lda     f:dr_to
        cmp     #DBG_FILE
        bne     @done
        A16
        lda     f:dr_tail
        cmp     f:dr_head
        A8
        beq     @done
        jsr     df_gather
        ldx     #DBG_PATH_MAX          ; (the path of now: DBG_CONFIG may change it meanwhile)
:       lda     dg_path,x
        sta     df_path,x
        dex
        bpl     :-
        jsr     df_write
        bcs     @fail
        A16
        lda     df_t
        sta     f:dr_tail
        A8
        bra     @go
@fail:  jsr     df_fall
@done:  rep     #$30                   ; TENTER0's registers back, not by te_ret: no terminal's state was loaded here,
        .a16                           ;   and te_ret would load the shown one's under a TERM.BIN call asleep part way
        .i16                           ;   through a hidden terminal's write (its t_sw set)
        pld
        plb
        ply
        plx
        pla
        plp
        rtl
        .a8

; df_gather: the ring's lines (from its tail to its head now, df_hd) into df_buf, their length bytes left out: df_n
; bytes; df_t the tail past them. A8 XY16; A and X changed.
df_gather:
        .a8
        A16
        lda     f:dr_head
        sta     df_hd
        lda     f:dr_tail
        sta     df_t
        stz     df_n
@e:     lda     df_t                   ; (A16)
        cmp     df_hd
        A8
        beq     @r
        jsr     df_byte                ; an entry's length
        sta     df_l
@b:     lda     df_l
        beq     @next
        dec     df_l
        jsr     df_byte
        ldx     df_n
        sta     df_buf,x
        inx
        stx     df_n
        bra     @b
@next:  A16
        bra     @e
@r:     rts

; df_byte: A the ring's byte at df_t, df_t past it. A8 XY16; X changed.
df_byte:
        .a8
        A16
        lda     df_t
        and     #DR_RING - 1
        tax
        inc     df_t
        A8
        lda     f:dr_rb,x
        rts

; df_write: df_buf's df_n bytes appended to the file df_path names: opened (FSO_APPEND, made if it isn't there),
; written, closed. Carry set: df_err the error (a short write: E_NOSPACE). A8 XY16; A, X and Y changed.
df_write:
        .a8
        A16
        lda     #OPB_SIZE
        sta     df_op + OPB_LEN
        lda     #FSO_WRITE | FSO_CREATE | FSO_APPEND
        sta     df_op + OPB_MODE
        lda     #.loword(df_path)
        sta     df_op + OPB_PATH
        lda     #^df_path
        sta     df_op + OPB_PATH + 2
        lda     #.loword(df_op)
        ldx     #FS_OPEN & $FF
        jsr     df_call
        bcs     @err
        sta     df_h
        lda     #RWB_SIZE
        sta     df_rw + RWB_LEN
        lda     df_h
        sta     df_rw + RWB_HANDLE
        lda     #.loword(df_buf)
        sta     df_rw + RWB_BUF
        lda     #^df_buf
        sta     df_rw + RWB_BUF + 2
        lda     df_n
        sta     df_rw + RWB_COUNT
        stz     df_rw + RWB_DONE
        lda     #.loword(df_rw)
        ldx     #FS_WRITE & $FF
        jsr     df_call
        bcs     :+
        cmp     df_n
        beq     @ok
        lda     #E_NOSPACE             ; (written short: the volume full)
:       sta     df_err
        jsr     df_close
        A8
        sec
        rts
@ok:    jsr     df_close
        A8
        clc
        rts
@err:   sta     df_err
        A8
        rts

; df_close: (A16) the file closed. A, X and Y changed.
df_close:
        .a16
        lda     df_h
        ldx     #FS_CLOSE & $FF
        ; (on into df_call)

; df_call: (A16) a call of group $03, X its operation, A its block here (or its argument): fs.s's ofs_kcall by its
; far stub, under the file lock, which may sleep. Carry clear: A the call's; carry set: A the error. A, X, Y changed.
df_call:
        .a16
        ldy     #^TERM_BASE
        KCALL   kt_okc
        rts
        .a8

; df_fall: the file can't be written (df_err): its lines in the ring dropped and counted, the lines to COM1 from now,
; DCB_WHY df_err, and the kernel's message on COM1 and the screen. A8 XY16; A, X and Y changed.
df_fall:
        .a8
        A16
        lda     df_err
        sta     dg_why
        lda     f:dr_head              ; the ring's lines counted: the gathered and any after
        sta     df_hd
        lda     f:dr_tail
        sta     df_t
@e:     lda     df_t
        cmp     df_hd
        beq     @emp
        A8
        jsr     df_byte
        A16
        and     #$00FF
        clc
        adc     df_t
        sta     df_t
        inc     dg_drop
        bne     @e
        dec     dg_drop
        bra     @e
@emp:   lda     df_hd
        sta     f:dr_tail
        A8
        lda     #DBG_COM1
        sta     dg_dest
        sta     f:dr_to
        jsr     dg_smark               ; ((2.14, oodos issue 182) the setting, said on COM1)
        ldy     #.loword(s_dfile)      ; "Debug file: WHY; debug lines go to COM1"
        jsr     df_say
        ldx     #0
:       lda     df_errs,x              ; the error's words
        beq     :+
        cmp     df_err
        beq     :+
        inx
        inx
        inx
        bra     :-
:       A16
        ldy     df_errs + 1,x
        A8
        jsr     df_say
        ldy     #.loword(s_dfto)
        ; (on into df_say)

; df_say: the 0-ended string at Y (this bank) said by the kernel (k_putc: COM1 and the screen). A8 XY16; A, Y changed.
df_say:
        .a8
:       lda     a:0,y
        beq     :+
        KCALL   kt_putc
        iny
        bra     :-
:       rts

        .segment "TRODATA"
dg_lets:        .byte   "EWIDT"        ; the levels' letters, DBG_ERROR to DBG_TRACE
dg_cols:        .word   .loword(s_red), .loword(s_yel), 0, .loword(s_cyan), .loword(s_dim)
s_red:          .byte   $1B, "[31m", 0
s_yel:          .byte   $1B, "[33m", 0
s_cyan:         .byte   $1B, "[36m", 0
s_dim:          .byte   $1B, "[2m", 0
s_sgr0:         .byte   $1B, "[0m"
s_crlf:         .byte   $0D, $0A, 0
s_mark:         .byte   $1B, "_d;", 0
s_smark:        .byte   $1B, "_s;", 0   ; (2.14, oodos issue 182) the setting marker's start, and the destinations
dg_dests:       .word   .loword(s_doff), .loword(s_dcom1), .loword(s_dcom2), .loword(s_dfile2)
s_doff:         .byte   "OFF", 0
s_dcom1:        .byte   "COM1", 0
s_dcom2:        .byte   "COM2", 0
s_dfile2:       .byte   "FILE", 0
        .assert DBG_OFF = 0 && DBG_COM1 = 1 && DBG_COM2 = 2 && DBG_FILE = 3, error, "dg_dests: DBG_OFF to DBG_FILE"
s_st:           .byte   $1B, "\", 0
s_dd:           .byte   "-- ", 0
s_dds:          .byte   " debug lines dropped", 0
s_dd1:          .byte   " debug line dropped", 0
dg_tens:        .word   10000, 1000, 100, 10, 1
s_dfile:        .byte   $0D, $0A, "Debug file: ", 0
s_dfto:         .byte   "; debug lines go to COM1", $0D, $0A, 0
; the errors' words: each its code's low byte, then its words' address; the last, 0, for any other
df_errs:        .byte   <E_NOSPACE
                .word   .loword(s_efull)
                .byte   <E_WPROT
                .word   .loword(s_ewp)
                .byte   <E_NOMEDIA
                .word   .loword(s_enocard)
                .byte   <E_CHANGED
                .word   .loword(s_echg)
                .byte   0
                .word   .loword(s_eother)
s_efull:        .byte   "the volume is full", 0
s_ewp:          .byte   "the volume is write-protected", 0
s_enocard:      .byte   "the card was taken out", 0
s_echg:         .byte   "the card was changed", 0
s_eother:       .byte   "it can't be written", 0
        .assert DBG_ERROR = 1 && DBG_TRACE = 5 && DBG_INFO = 3, error, "dg_lets, dg_cols: the levels 1-5"
