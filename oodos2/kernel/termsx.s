; termsx.s: (OODOS 2.14, oodos issue 96; the plan: the oocs wiki's "oodos-terminals", T5) sixel images on the main
; screen's terminals, part of TERM.BIN (linked into its bank as term.s and termc1.s are).
;
; A program writes an image as a sixel string, ESC P P1 ; P2 ; P3 q, then the image's bytes, then ESC \ (the string
; terminator; CAN or SUB end it too). term.s's parser reads ESC P and its numbers (t_dcs) and, at the q, asks x_start;
; from then on the string's bytes go here (x_byte) instead of the parser, until it ends.
;
;   - **Whose:** the image is the program's that wrote its q (x_own), on that terminal (x_tm). Its bytes come here only
;     in that program's own lines (x_me, set at each te_write: x_mine); another program's lines on the terminal print
;     as text meanwhile, and a sixel string of another program's while one is open is read and dropped. One image is
;     drawn at a time. An image its program leaves unfinished is closed when the program ends (termc1.s's c1_end calls
;     x_pend): what it drew stays, its last band unfinished is dropped.
;   - **Where it shows:** layer 1, as a direct-colour layer (RGB444, 4,096 colours, no palette: oo-2's hw/design.md, the
;     layer types), over the text on layer 0. Its surface, K_H_SIX (+ the terminal's t_ho), is the screen's width and a
;     whole number of text rows (i_nr) at least as high as the screen (a direct layer must be the screen's size at
;     least), taken at the terminal's first image (x_img) and kept as one per terminal. Its pixels are transparent
;     ($8000) but where an image is. The scrollback's bar has layer 1 while looking back (images aren't kept in the
;     scrollback); back at the end, layer 1 is the image's again (x_l1). Images are the first screen's: on the second
;     (ESC [ ? 1049 h) layer 1 is off, and a sixel string is read and dropped.
;   - **Scrolling with the text:** the surface is a ring of text rows, its row at the screen's top i_top, shown by layer
;     1's VSCROLL; the whole screen's scroll (term.s's scr_lf) moves it a row (x_scroll), the row that goes off the top
;     cleared on the card. A scroll of part of the screen, and lines inserted or deleted, copy the rows' images with
;     the text's (x_cprow). i_row flags each ring row that has image on it, so a row without one costs nothing more.
;   - **Erased by text:** a character written on a row that has image clears its cell's pixels (x_tch), and an erase
;     (ED, EL, ECH and the rest, term.s's scr_erase) clears the cells it erases (x_erase); a whole row's erase clears
;     the whole row and its flag.
;   - **Card memory:** the image's surface taken at the terminal's first image and freed when the screen is cleared
;     (CON_CLEAR, ESC [ 2 J, ESC c: x_free), when its size or font changes (term.s's tz_go), and when the terminal
;     closes (term.s's to_free). While an image is drawn, a band surface (K_H_SIXB, the screen's width x 6 lines,
;     held through the aperture) takes its pixels; each band ended (-, or the string's end) is copied into the image's
;     surface on the card (COPY), and the band filled again (FILL). It is freed at the image's end.
;   - **The card:** every command is sent as the scrollback's are (term.s's sb_can, sb_go, sb_send, sb_wait, sb_stop):
;     only while the card is the console's (the screen the console's, the card's lock free), its replies polled, so a
;     line is never cut by a sleep. While it isn't (a program holds the display), an image's bands are dropped and the
;     text is kept, as the scrollback drops its lines then.
;
; The decoder: the colour registers (# Pc, and # Pc ; Pu ; Px ; Py ; Pz to define one: Pu 2, RGB in percent, taken to
; 4 bits each; Pu 1, HLS, taken to the same 4 bits each by x_hls, oodos issue 181), a repeat (! Pn), back to the band's left ($), the next
; band (-), the raster attributes (" Pan ; Pad ; Ph ; Pv: Ph widens what a band covers) and the sixels themselves
; ('?' to '~', six pixels a column, the top one in bit 0). Pixels are square (P1 and the aspect ignored, as today's
; terminals do). P2 1: the pixels no sixel sets are transparent (the text shows through); else they are the terminal's
; background colour, across the band as far as a sixel reached or Ph says. The image starts at the cursor's cell;
; bands past the screen's last row scroll the screen first (the whole screen's scroll; with a region set they are cut
; off there). At the end the cursor goes to the first column of the row below the image.

        .include "kernel.inc"
        .macpack longbranch

        .import sb_can, sb_go, sb_stop, sb_send, sb_wait, t_owned, t_ctl0, scr_lf, t_feed, t_full
        .import t_ho, t_cellh, t_nrow, t_ncol, t_ld, t_bg, t_wrap, t_bot, sb_back, sb_bad, t_c0, t_c1, t_s, t_d, t_p2
        .import i_has, i_top, i_nr, i_row
        .export x_init, x_mine, x_wend, x_feed, x_start, x_free, x_stop, x_l1, x_scroll
        .export x_tch, x_erase, x_cprow, x_rowclr

I_ROWS          = 160                  ; (kernel.inc's term.s's i_row's room) the ring's rows at most
X_BAND          = 6                    ; a band's lines
X_T             = $8000                ; a transparent pixel (RGB444, bit 15)

; KCALL: as term.s's.
.macro KCALL stub
        phb
        pea     $0101
        plb
        plb
        jsl     stub
        plb
.endmacro

        .segment "TBSS"
x_ok:           .res    1              ; bit 7: the card draws images (VIDEO_F_DRAW) and the scrollback's surfaces are up
x_on:           .res    1              ; bit 7: an image is open (its string not ended)
x_go:           .res    1              ;   bit 7: and it is drawn (its band surface made); else read and dropped
x_me:           .res    1              ; bit 7: te_write's line is the image's program's, on its terminal (x_mine)
x_inw:          .res    1              ; bit 7: inside te_write: a program's line (x_start's only)
x_own:          .res    1              ; the image's program's ID,
x_tm:           .res    1              ;   its terminal
x_esc:          .res    1              ; bit 7: an ESC in the string (\ ends it)
x_cmd:          .res    1              ; the command whose numbers are being read: #, ! or ", 0 none
x_np:           .res    1              ;   the number being read, 0-4
x_p:            .res    10             ;   the numbers
x_rep:          .res    2              ; the next sixel's repeat
x_col:          .res    2              ; the colour drawn, RGB444
x_bg:           .res    2              ; the pixels no sixel sets: X_T, or the background's colour
x_x0:           .res    2              ; the image's left, in pixels
x_r0:           .res    2              ; its top's row on the screen (signed: it may scroll off the top)
x_y:            .res    2              ; the band's top line in the image
x_x:            .res    2              ; the next sixel's column in the band
x_w:            .res    2              ;   the band's room: the screen's width less x_x0
x_xm:           .res    2              ;   how far the band's sixels reached
x_ph:           .res    2              ; the raster attributes' Ph, 0 none
x_yb:           .res    2              ; the image's lines drawn (its bottom)
x_sw:           .res    2              ; the screen's width in pixels (the surfaces')
x_ro:           .res    X_BAND * 2     ; each band line's offset in the band surface: line x x_sw x 2
x_ap:           .res    3              ; the band surface's aperture address
x_t:            .res    2              ; a number
x_u:            .res    2              ;   and another
x_v:            .res    2
x_top:          .res    2              ; x_flush's: the band's top line on the screen,
x_n:            .res    2              ;   its lines,
x_bits:         .res    1              ; x_six's sixel
x_c:            .res    1              ; x_byte's byte
x_rr:           .res    1              ; a ring row
x_dg:           .res    2              ; x_dig's digit
x_m:            .res    2              ; x_mul's
x_dv:           .res    2              ; x_div's divisor
x_pal:          .res    512            ; the colour registers, RGB444
x_hh:           .res    2              ; x_hls's: the hue, 0-359,
x_lo:           .res    2              ;   the least of the three in sixths of a percent,
x_hd:           .res    2              ;   the most less the least,
x_hc:           .res    2              ;   the colour made

        .segment "TRODATA"
; The colour registers at an image's start: the VT340's sixteen, then black.
x_pal0:         .word   $0000, $033C, $0C22, $02C2, $0C2C, $02CC, $0CC2, $0777
                .word   $0444, $055A, $0A55, $05A5, $0A5A, $05AA, $0AA5, $0CCC
; The console's palette's sixteen (video.s's palette), the terminal's background as an RGB444 pixel.
x_pc:           .word   $0000, $000A, $00A0, $00AA, $0A00, $0A0A, $0A50, $0AAA
                .word   $0555, $055F, $05F5, $05FF, $0F55, $0F5F, $0FF5, $0FFF

        .segment "TCODE"
        .a8
        .i16

; --- the start and the end ---------------------------------------------------------------------------------------

; x_init: (te_init) whether the card draws images: its DP_FEATURES' draw commands, and the scrollback up (its
; surfaces made: a card that refuses those is one the console can't use for this either). A8 XY16; A and Y changed.
x_init:
        .a8
        stz     x_ok
        stz     x_on
        stz     x_go
        stz     x_me
        stz     x_inw
        stz     i_has
        ldy     #DP_FEATURES + 2
        lda     [vb],y
        and     #VIDEO_F_DRAW
        beq     :+
        lda     f:sb_up
        and     #$80
        sta     x_ok
:       rts

; x_mine: (te_write's start) x_inw; x_me if an image is open and this line is its program's, on its terminal. A8 XY16;
; A and X changed.
x_mine:
        .a8
        lda     #$80
        sta     x_inw
        stz     x_me
        bit     x_on
        bpl     @ret
        lda     x_tm
        cmp     t_ld
        bne     @ret
        jsr     x_who
        cmp     x_own
        bne     @ret
        lda     #$80
        sta     x_me
@ret:   rts

; x_wend: (te_write's end) not in a line. A kept.
x_wend:
        stz     x_inw
        stz     x_me
        rts

; x_who: A (8 bits) the caller's ID (K_CUR's record). A8 XY16; X changed.
x_who:
        .a8
        A16
        lda     f:K_CUR
        tax
        A8
        lda     f:$010000 + PR_ID,x
        rts

; x_feed: (te_write's) A (8 bits) to the image if the line is its program's (x_me), else through the parser (t_feed).
; A8 XY16; A changed, X and Y kept.
x_feed:
        bit     x_me
        bmi     :+
        jmp     t_feed
:       phx
        phy
        jsr     x_byte
        ply
        plx
        rts

; x_start: (term.s's t_dcs, at ESC P ... q) an image begun on the loaded terminal, for the program writing the line,
; P2 in t_p2: carry clear if it is, its bytes to come here (x_me); carry set if not (no card for it, the second screen
; up, another image open, or not a program's line): the string is read and dropped. Its surfaces made (x_img, x_band);
; if the card refuses them, or isn't the console's now, the image is read and dropped all the same (x_go clear). A8
; XY16; A, X and Y changed.
x_start:
        .a8
        bit     x_ok
        jpl     @no
        bit     x_inw
        jpl     @no
        bit     x_on
        jmi     @no
        bit     t_alt
        jmi     @no
        lda     #$80
        sta     x_on
        sta     x_me
        stz     x_go
        stz     x_esc
        stz     x_cmd
        lda     t_ld
        sta     x_tm
        jsr     x_who
        sta     x_own
        ldx     #31                    ; the colour registers: the VT340's sixteen, then black
:       lda     x_pal0,x
        sta     x_pal,x
        dex
        bpl     :-
        A16
        ldx     #32
        lda     #0
:       sta     x_pal,x
        inx
        inx
        cpx     #512
        bcc     :-
        lda     #1
        sta     x_rep
        stz     x_col
        stz     x_x
        stz     x_y
        stz     x_xm
        stz     x_ph
        stz     x_yb
        lda     #X_T                   ; P2 1: transparent; else the terminal's background
        ldx     t_p2
        cpx     #1
        beq     :+
        lda     t_bg
        and     #$000F
        asl     a
        tax
        lda     x_pc,x
:       sta     x_bg
        lda     f:vd_sw
        sta     x_sw
        asl     a                      ; the band's lines' offsets
        sta     x_t
        ldx     #0
        lda     #0
:       sta     x_ro,x
        clc
        adc     x_t
        inx
        inx
        cpx     #X_BAND * 2
        bcc     :-
        lda     f:sc_cw                ; the cursor's cell: the image's top left
        tax
        lda     sc_col
        and     #$00FF
        jsr     x_mul
        sta     x_x0
        lda     x_sw
        sec
        sbc     x_x0
        sta     x_w
        beq     @drop
        bcc     @drop
        lda     sc_row
        and     #$00FF
        sta     x_r0
        A8
        stz     t_wrap
        jsr     sb_can
        bcs     @ok                    ; (the card another's: read and dropped)
        jsr     x_img
        bcs     @ok
        jsr     x_band
        bcs     @ok
        lda     #$80
        sta     x_go
@ok:    clc
        rts
@drop:  A8
        clc
        rts
@no:    sec
        rts

; x_byte: A (8 bits), the open image's next byte. A8 XY16; A, X and Y changed.
x_byte:
        .a8
        bit     x_esc
        bpl     @plain
        stz     x_esc                  ; after ESC: \ ends the string; another byte ends it too, and goes on as after ESC
        cmp     #'\'
        beq     @fin
        pha
        jsr     x_end
        lda     #$1B
        jsr     t_feed
        pla
        jmp     t_feed
@fin:   jmp     x_end
@plain: cmp     #$1B
        bne     :+
        lda     #$80
        sta     x_esc
        rts
:       cmp     #$18                   ; CAN and SUB end it
        beq     @fin
        cmp     #$1A
        beq     @fin
        sta     x_c
        lda     x_cmd
        beq     @sx0
        lda     x_c
        cmp     #'0'                   ; a command's numbers: digits, and ; between
        bcc     :+
        cmp     #'9' + 1
        bcs     :+
        jmp     x_dig
:       cmp     #';'
        bne     :+
        lda     x_np
        cmp     #4
        bcs     @rt
        inc     x_np
@rt:    rts
:       pha                            ; another byte: the command done, then the byte as itself
        jsr     x_apply
        pla
        bra     @sx
@sx0:   lda     x_c
@sx:    cmp     #'?'
        bcc     :+
        cmp     #'~' + 1
        bcs     @rt
        sec
        sbc     #'?'
        jmp     x_six
:       cmp     #'#'
        beq     @cmd
        cmp     #'!'
        beq     @cmd
        cmp     #'"'
        beq     @cmd
        cmp     #'$'
        bne     :+
        stz     x_x
        stz     x_x + 1
        rts
:       cmp     #'-'
        bne     @rt
        jsr     x_flush
        A16
        lda     x_y
        clc
        adc     #X_BAND
        sta     x_y
        stz     x_x
        A8
        rts
@cmd:   sta     x_cmd
        stz     x_np
        ldx     #9
:       stz     x_p,x
        dex
        bpl     :-
        rts

; x_dig: A (8 bits) a digit of the command's number x_np, held to 9,999. A8 XY16; A and X changed.
x_dig:
        .a8
        A16
        and     #$000F
        sta     x_dg
        A8
        lda     x_np
        asl     a
        A16
        and     #$00FF
        tax
        lda     x_p,x
        cmp     #1000
        bcs     @ret
        asl     a
        sta     x_t
        asl     a
        asl     a
        adc     x_t                    ; x 10
        adc     x_dg
        sta     x_p,x
@ret:   A8
        rts

; x_apply: the command's numbers read (x_cmd): # a colour chosen or defined, ! the repeat, " the raster attributes.
; A8 XY16; A and X changed.
x_apply:
        .a8
        lda     x_cmd
        stz     x_cmd
        cmp     #'!'
        bne     :+
        A16
        lda     x_p
        bne     @rep
        inc     a
@rep:   sta     x_rep
        A8
        rts
:       cmp     #'"'
        bne     @col
        A16
        lda     x_p + 4                ; Ph
        sta     x_ph
        A8
        rts
@col:   A16                            ; #: Pc's register, defined first if more numbers came
        lda     x_p
        and     #$00FF
        asl     a
        sta     x_u
        A8
        lda     x_np
        cmp     #4
        bcc     @sel
        A16
        lda     x_p + 2                ; Pu
        cmp     #2
        beq     @rgb
        cmp     #1
        bne     @sel16
        jsr     x_hls                  ; HLS (oodos issue 181)
        bra     @set
@rgb:   lda     x_p + 4                ; RGB: each percent to 4 bits
        jsr     x_pct
        xba
        sta     x_v
        lda     x_p + 6
        jsr     x_pct
        asl     a
        asl     a
        asl     a
        asl     a
        ora     x_v
        sta     x_v
        lda     x_p + 8
        jsr     x_pct
        ora     x_v
@set:   ldx     x_u
        sta     x_pal,x
@sel16: A8
@sel:   A16
        ldx     x_u
        lda     x_pal,x
        sta     x_col
        A8
        rts

; x_pct: A (16 bits) a percent, 0-100 (more taken as 100), as 4 bits: (A x 15 + 50) / 100. A16 XY16; A changed.
x_pct:
        .a16
        phx
        cmp     #101
        bcc     :+
        lda     #100
:       sta     x_t
        asl     a
        asl     a
        asl     a
        asl     a
        sec
        sbc     x_t                    ; x 15
        clc
        adc     #50
        ldx     #0
:       cmp     #100
        bcc     :+
        sbc     #100
        inx
        bra     :-
:       txa
        plx
        rts
        .a8

; x_hls: (oodos issue 181) an HLS register's numbers (x_p + 4 the hue, 0-360, more taken round again; + 6 the
; lightness and + 8 the saturation, 0-100, more taken as 100) as A, its RGB444 colour. The hue's origin is the sixel
; standard's: 0 blue, 120 red, 240 green (the usual HSL's hue less 120). Integer only, the three in sixths of a percent
; (the most 600): the most M = L x (100 + S) / 100 with L 50 or less, else L + S - L x S / 100, the least m = 2L - M;
; each of red, green and blue by its own hue (red the hue itself, green the hue + 240, blue + 120, round again): under
; 60, m rising to M across it; 60-179, M; 180-239, M falling to m; 240 on, m. Each to 4 bits as x_pct rounds a percent,
; (v x 15 + 50) / 100, which in sixths is (v + 20) / 40. Once for each register defined, never for a pixel. A16 XY16; A
; and X changed, Y kept.
x_hls:
        .a16
        lda     x_p + 6
        cmp     #101
        bcc     :+
        lda     #100
        sta     x_p + 6
:       lda     x_p + 8
        cmp     #101
        bcc     :+
        lda     #100
        sta     x_p + 8
:       lda     x_p + 4
:       cmp     #360
        bcc     :+
        sbc     #360
        bra     :-
:       sta     x_hh
        lda     x_p + 6                ; M, in sixths: L 50 or less, (L x (100 + S) x 3 + 25) / 50
        cmp     #51
        bcs     @lhi
        lda     x_p + 8
        clc
        adc     #100
        ldx     x_p + 6
        jsr     x_mul
        jsr     @x3
        bra     @most
@lhi:   lda     x_p + 8                ; else 6 x (L + S) - (L x S x 3 + 25) / 50
        ldx     x_p + 6
        jsr     x_mul
        jsr     @x3
        sta     x_hc
        lda     x_p + 6
        clc
        adc     x_p + 8
        sta     x_t
        asl     a
        adc     x_t
        asl     a
        sec
        sbc     x_hc
@most:  sta     x_hd
        lda     x_p + 6                ; m = 12 x L - M
        asl     a
        asl     a
        sta     x_t
        asl     a
        adc     x_t
        sec
        sbc     x_hd
        sta     x_lo
        lda     x_hd                   ; M - m
        sec
        sbc     x_lo
        sta     x_hd
        lda     x_hh                   ; red
        jsr     @one
        xba
        sta     x_hc
        lda     x_hh                   ; green
        clc
        adc     #240
        jsr     @one
        asl     a
        asl     a
        asl     a
        asl     a
        ora     x_hc
        sta     x_hc
        lda     x_hh                   ; blue
        clc
        adc     #120
        jsr     @one
        ora     x_hc
        rts
; A (0-599) x 3, + 25, / 50.
@x3:    sta     x_t
        asl     a
        adc     x_t
        adc     #25
        ldx     #50
        jmp     x_div
; A a channel's hue (0-719): its 4 bits.
@one:   cmp     #360
        bcc     :+
        sbc     #360
:       cmp     #60
        bcc     @ramp
        cmp     #180
        bcc     @top
        cmp     #240
        bcs     @low
        sta     x_t                    ; 180-239: 240 less the hue across the ramp
        lda     #240
        sec
        sbc     x_t
@ramp:  tax                            ; m + ((M - m) x t + 30) / 60
        lda     x_hd
        jsr     x_mul
        clc
        adc     #30
        ldx     #60
        jsr     x_div
        clc
        adc     x_lo
        bra     @bits
@top:   lda     x_lo
        clc
        adc     x_hd
        bra     @bits
@low:   lda     x_lo
@bits:  clc
        adc     #20
        ldx     #40
        jmp     x_div
        .a8

; x_six: A (8 bits) a sixel's six bits, drawn x_rep times from column x_x in the band's colour (the band surface's
; pixels, through the aperture), as far as the band's room (x_w); x_x on by x_rep, x_rep 1 again. A8 XY16; A, X and Y
; changed. (oodos issue 195) A whole repeat at once: the columns it draws (x_u, those before the room's end) counted
; first, then each set bit one store loop across them; an empty sixel draws nothing and only moves the column on. As
; far as the sixels reached (x_xm) counts the empty columns too, as before.
x_six:
        .a8
        sta     x_bits
        A16
        lda     x_rep
        sta     x_t
        lda     #1
        sta     x_rep
        bit     x_go - 1               ; (x_go's bit 7, in the high byte)
        bpl     @on
        lda     x_w                    ; the columns drawn: the repeat, as far as the band's room
        sec
        sbc     x_x
        beq     @on
        bcc     @on                    ; (past the band's room: counted, not drawn)
        cmp     x_t
        bcc     :+
        lda     x_t
:       sta     x_u
        clc
        adc     x_x                    ; as far as the sixels reached
        cmp     x_xm
        bcc     :+
        sta     x_xm
:       lda     x_bits
        and     #$00FF
        beq     @on                    ; (an empty sixel: nothing drawn)
        sta     x_v                    ; (the bits not yet drawn)
        lda     x_x                    ; the pointer: the band's address plus 2 a column
        asl     a
        clc
        adc     x_ap
        sta     vd_ap
        A8
        lda     x_ap + 2
        adc     #0
        sta     vd_ap + 2
        A16
        ldx     #0                     ; (X 2 a line: the line's offset in the band)
@bit:   lsr     x_v
        bcc     @nx
        phx
        ldy     x_ro,x
        lda     x_col
        ldx     x_u
:       sta     [vd_ap],y
        iny
        iny
        dex
        bne     :-
        plx
@nx:    inx
        inx
        lda     x_v
        bne     @bit
@on:    lda     x_x                    ; x_x on by the whole repeat, drawn or not
        clc
        adc     x_t
        sta     x_x
        A8
        rts
        .assert x_go - 1 = x_on, error, "x_six: x_go after x_on"

; x_end: the string ended: the last band drawn, the cursor to the first column of the row below the image, the band
; surface freed; no image open. A8 XY16; A, X and Y changed.
x_end:
        .a8
        bit     x_go
        bpl     @close
        jsr     x_flush
        A16
        lda     x_yb
        beq     @close16
        lda     x_r0                   ; the row of the image's last line, signed, then the one below it
        ldx     t_cellh
        jsr     x_mul
        clc
        adc     x_yb
        dec     a
        bmi     @top
        ldx     t_cellh
        jsr     x_div
        inc     a
        bra     :+
@top:   lda     #0                     ; (all of it scrolled off the top)
:       sta     x_t
        A8
@down:  A16                            ; below the last row: the screen scrolled first
        lda     t_nrow
        cmp     x_t
        A8
        beq     :+
        bcs     @at
:       jsr     t_full
        bcs     @last
        jsr     x_up
        A16
        dec     x_t
        A8
        bra     @down
@last:  A16
        lda     t_nrow
        dec     a
        sta     x_t
        A8
@at:    lda     x_t
        sta     sc_row
        stz     sc_col
        stz     t_wrap
@close16:
        A8
@close: jsr     x_bfree
        stz     x_on
        stz     x_go
        stz     x_me
        stz     x_esc
        rts

; x_pend: (termc1.s's c1_end, a program's end, K_PROG's) the image it left open closed: what it drew stays, its band
; unfinished is dropped. A8 XY16; A, X and Y changed.
x_pend:
        .a8
        bit     x_on
        bpl     @ret
        A16
        lda     f:K_PROG
        tax
        A8
        lda     f:$010000 + PR_ID,x
        cmp     x_own
        bne     @ret
        jsr     x_bfree
        stz     x_on
        stz     x_go
        stz     x_me
@ret:   rts

; x_stop: (term.s's tz_go: the size changes) the image open on the loaded terminal no longer drawn: the rest of its
; string read and dropped. A kept.
x_stop:
        pha
        bit     x_on
        bpl     @ret
        lda     x_tm
        cmp     t_ld
        bne     @ret
        stz     x_go
@ret:   pla
        rts

; --- the band -----------------------------------------------------------------------------------------------------

; x_band: the band surface made (K_H_SIXB: the screen's width x 6 lines, RGB444, held through the aperture), filled
; with x_bg, its address x_ap. One left from before freed first. Carry set if the card refused. A8 XY16; A, X and Y
; changed.
x_band:
        .a8
        jsr     sb_go
        ldx     #K_H_SIXB
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        ldx     #K_H_SIXB
        ldy     #X_BAND
        lda     #DP_MA_MAPPABLE
        jsr     x_salloc
        bcs     @no
        jsr     x_bfill
        jsr     x_bhost
        bcs     @no
        jsr     sb_stop
        clc
        rts
@no:    jsr     sb_stop
        sec
        rts

; x_bfill: FILL of the whole band with x_bg, sent (its reply counted). The card in use (sb_go). A8 XY16; A and X
; changed.
x_bfill:
        .a8
        A16
        lda     #K_H_SIXB
        sta     x_u
        stz     x_t
        lda     x_sw
        sta     x_v
        lda     x_bg
        ldx     #0
        ldy     #X_BAND
        jmp     x_fill
        .a8

; x_bhost: MEM_HOST of the band sent, then every reply counted waited for: x_ap its address. Carry set if any was
; refused. The card in use (sb_go). A8 XY16; A, X and Y changed.
x_bhost:
        .a8
        A16
        lda     #K_H_SIXB
        sta     f:dp_cmd + DP_CR_ARGS
        A8
        lda     #DP_MEM_HOST
        ldx     #2
        jsr     sb_send
        jsr     sb_wait
        bcs     @ret
        ldx     #2
:       lda     f:dp_ev + DP_ER_DATA,x
        sta     x_ap,x
        dex
        bpl     :-
        lda     f:sb_bad
        asl     a
@ret:   rts

; x_bfree: the band surface freed, if the card may be used now (else at the next image's x_band). A8 XY16; A, X and Y
; changed.
x_bfree:
        .a8
        bit     x_go
        bpl     @ret
        jsr     sb_can
        bcs     @ret
        jsr     sb_go
        ldx     #K_H_SIXB
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     sb_stop
@ret:   rts

; x_flush: the band ended: its pixels copied into the image's surface at its place, if any sixel reached into it (or,
; the pixels no sixel sets being a colour, Ph said how wide); the screen scrolled first if the band would go past the
; last row; then the band filled afresh. Rows that get image flagged. A8 XY16; A, X and Y changed.
x_flush:
        .a8
        bit     x_go
        bmi     :+
        rts
:       A16
        lda     x_xm                   ; the band's width: as far as a sixel reached,
        ldx     x_bg
        cpx     #X_T
        beq     :+
        cmp     x_ph                   ;   or Ph, with a background
        bcs     :+
        lda     x_ph
        cmp     x_w
        bcc     :+
        lda     x_w
:       sta     x_u
        cmp     #0
        bne     :+
        A8
        rts
:       .a16                           ; (oodos issue 188: A is 16 bits here, as the branch left it, not the A8 above)
        stz     x_xm
        ;  Its top on the screen: the screen scrolled until the band fits (the whole screen's scroll only).
@fit:   lda     x_r0
        ldx     t_cellh
        jsr     x_mul
        clc
        adc     x_y
        sta     x_top
        lda     t_nrow
        ldx     t_cellh
        jsr     x_mul
        sta     x_t                    ; the screen's lines
        lda     x_top
        clc
        adc     #X_BAND
        cmp     x_t
        beq     @fits
        bcc     @fits
        A8
        jsr     t_full
        A16
        bcs     @cut
        A8
        jsr     x_up
        A16
        dec     x_r0
        bra     @fit
@cut:   lda     x_t                    ; (a region: what goes past the last row cut off)
        sec
        sbc     x_top
        jeq     @none
        jcc     @none
        bra     :+
@fits:  lda     #X_BAND
:       sta     x_n
        lda     x_y
        clc
        adc     x_n
        sta     x_yb
        A8
        jsr     sb_can
        bcc     :+
        jmp     x_bclr                 ; (the card another's: the band dropped)
:       jsr     x_img                  ; (freed by a clear meanwhile: made again)
        bcc     :+
        stz     x_go                   ; (refused: the rest dropped)
        rts
:       jsr     sb_go
        ;  The ring's line for the band's top: (i_top x t_cellh + x_top) mod the ring's lines.
        A16
        lda     i_top
        and     #$00FF
        ldx     t_cellh
        jsr     x_mul
        clc
        adc     x_top
        sta     x_v
        jsr     x_ringh
        sta     x_t
        lda     x_v
        cmp     x_t
        bcc     :+
        sbc     x_t
:       sta     x_v                    ; the line in the ring
        lda     x_t
        sec
        sbc     x_v                    ; the lines to the ring's end
        cmp     x_n
        bcc     :+
        lda     x_n
:       sta     x_t                    ; the first piece's lines
        lda     #0                     ; the band's line 0 to the ring's line x_v
        jsr     x_bcopy
        lda     x_n
        sec
        sbc     x_t
        beq     :+
        sta     x_t                    ; the rest, from the ring's top
        lda     x_n
        sec
        sbc     x_t                    ; (the band's line it starts at)
        stz     x_v
        jsr     x_bcopy
:       A8
        jsr     x_bfill
        jsr     x_bhost
        bcc     :+
        stz     x_go                   ; (refused: the rest dropped)
:       jsr     sb_stop
        ;  The rows it covers flagged.
        A16
        lda     x_top
        ldx     t_cellh
        jsr     x_div
        sta     x_v
        lda     x_top
        clc
        adc     x_n
        dec     a
        ldx     t_cellh
        jsr     x_div
        sta     x_t
        A8
:       lda     x_v
        jsr     x_ring
        lda     #$80
        sta     i_row,x
        lda     x_v
        cmp     x_t
        bcs     :+
        inc     x_v
        bra     :-
:       rts
@none:  A8
        jmp     x_bclr

; x_bcopy: the card's COPY of x_t lines of the band from its line A (16 bits) to the image's surface at x_x0 and its
; line x_v, x_u wide, sent. A16 XY16; A and X changed.
x_bcopy:
        .a16
        sta     f:dp_cmd + DP_CR_ARGS + 4 ; +4-5 y
        lda     #K_H_SIXB
        sta     f:dp_cmd + DP_CR_ARGS  ; +0-1 the source
        lda     #0
        sta     f:dp_cmd + DP_CR_ARGS + 2 ; +2-3 x
        jsr     x_himg
        sta     f:dp_cmd + DP_CR_ARGS + 6 ; +6-7 the destination
        lda     x_x0
        sta     f:dp_cmd + DP_CR_ARGS + 8
        lda     x_v
        sta     f:dp_cmd + DP_CR_ARGS + 10
        lda     x_u
        sta     f:dp_cmd + DP_CR_ARGS + 12
        lda     x_t
        sta     f:dp_cmd + DP_CR_ARGS + 14
        A8
        lda     #VIDEO_COPY
        ldx     #16
        jmp     sb_send                ; (A16 out)

; x_bclr: the band's pixels put back to x_bg by the CPU, through the aperture (the band dropped, the card another's
; now). A8 XY16; A, X and Y changed.
x_bclr:
        .a8
        A16
        lda     x_ap
        sta     vd_ap
        A8
        lda     x_ap + 2
        sta     vd_ap + 2
        A16
        lda     x_ro + (X_BAND - 1) * 2
        clc
        adc     x_sw
        adc     x_sw
        sta     x_t                    ; the band's bytes
        ldy     #0
        lda     x_bg
:       sta     [vd_ap],y
        iny
        iny
        cpy     x_t
        bcc     :-
        A8
        rts

; --- the image's surface -------------------------------------------------------------------------------------------

; x_img: the loaded terminal's image surface made, if it isn't (i_has): K_H_SIX + t_ho, RGB444, the screen's width x
; i_nr rows of t_cellh lines (i_nr the rows, or the screen's height's in rows rounded up, if more), every pixel
; transparent; the rows' flags cleared, its top row 0; then layer 1 shows it, if the terminal is shown. One left from
; a refused free freed first. Carry set if the card refused it, or the ring would have too many rows. The card free
; (sb_can). A8 XY16; A, X and Y changed.
x_img:
        .a8
        bit     i_has
        bpl     :+
        clc
        rts
:       A16
        lda     f:vd_sh                ; the screen's rows, rounded up
        clc
        adc     t_cellh
        dec     a
        ldx     t_cellh
        jsr     x_div
        cmp     t_nrow
        bcs     :+
        lda     t_nrow
:       cmp     #I_ROWS + 1
        A8
        bcc     :+
        rts                            ; (carry set)
:       sta     i_nr
        jsr     sb_go
        A16
        jsr     x_himg
        tax
        A8
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     x_ringh
        tay
        A16
        jsr     x_himg
        tax
        A8
        lda     #0
        jsr     x_salloc
        bcs     @no
        A16
        jsr     x_himg
        sta     x_u
        stz     x_t
        lda     x_sw
        sta     x_v
        jsr     x_ringh
        tay
        lda     #X_T
        ldx     #0
        jsr     x_fill
        A8
        jsr     sb_wait
        bcs     @no
        jsr     sb_stop
        ldx     #I_ROWS - 1
:       stz     i_row,x
        dex
        bpl     :-
        stz     i_top
        lda     #$80
        sta     i_has
        jsr     x_l1
        jsr     x_ctl
        clc
        rts
@no:    jsr     sb_stop
        sec
        rts

; x_free: (term.s's scr_home: CON_CLEAR and ESC c; ESC [ 2 J; tz_go) the loaded terminal's image surface freed, if
; it has one: no image on it, layer 1 off; freed on the card if it may be used now, else before the next is made
; (x_img). An image being drawn on it goes on into a new one. A, X and Y kept.
x_free:
        php
        sep     #$20
        .a8
        pha
        phx
        phy
        bit     i_has
        bpl     @ret
        stz     i_has
        jsr     x_ctl
        jsr     sb_can
        bcs     @ret
        jsr     sb_go
        A16
        jsr     x_himg
        tax
        A8
        lda     #DP_MEM_FREE
        KCALL   kt_vd_hcmd
        jsr     sb_stop
@ret:   ply
        plx
        pla
        plp
        rts

; x_himg: A (16 bits) the loaded terminal's image handle, K_H_SIX + t_ho. A16.
x_himg:
        .a16
        lda     #K_H_SIX
        clc
        adc     t_ho
        rts
        .a8

; x_ringh: A (16 bits) the ring's lines, i_nr x t_cellh. Any widths in, A16 out; X changed.
x_ringh:
        A16
        lda     i_nr
        and     #$00FF
        ldx     t_cellh
        jmp     x_mul

; x_ring: X the ring's row for the screen's row A (8 bits): (i_top + A) mod i_nr. A8 XY16; A changed.
x_ring:
        .a8
        clc
        adc     i_top
        bcs     :+
        cmp     i_nr
        bcc     :++
:       sec
        sbc     i_nr
:       A16
        and     #$00FF
        tax
        A8
        rts

; --- layer 1 ------------------------------------------------------------------------------------------------------

; x_l1: layer 1 the loaded terminal's image, if it has one, the first screen is up, the card's registers are the
; terminal's (t_owned) and it isn't looking back: direct 640 over its surface, scrolled to the ring's top row.
; x_l1f: (TC_L1: the display given back, video.s's con_regs) the same, whoever holds the display now. CTRL isn't
; written (x_ctl). A8 XY16; A and Y changed.
x_l1:
        .a8
        jsr     t_owned
        bne     x_lr
x_l1f:
        .a8
        bit     i_has
        bpl     x_lr
        bit     t_alt
        bmi     x_lr
        A16
        lda     sb_back
        bne     x_lr16
        phx
        jsr     x_himg
        ldy     #VIDEO_L1_MAP - VIDEO
        sta     [vb],y                 ; (16 bits: low, then high, which takes it)
        lda     #0
        ldy     #VIDEO_L1_TILE - VIDEO
        sta     [vb],y
        ldy     #VIDEO_L1_HSCROLL - VIDEO
        sta     [vb],y
        jsr     x_vs
        ldy     #VIDEO_L1_VSCROLL - VIDEO
        sta     [vb],y
        A8
        lda     #VIDEO_DIRECT640
        ldy     #VIDEO_L1_CONFIG - VIDEO
        sta     [vb],y
        lda     #0
        ldy     #VIDEO_L1_PALOFS - VIDEO
        sta     [vb],y
        plx
x_lr16: A8
x_lr:   rts

; x_vs: A (16 bits) layer 1's VSCROLL: i_top x t_cellh. A16 XY16; X kept.
x_vs:
        .a16
        phx
        lda     i_top
        and     #$00FF
        ldx     t_cellh
        jsr     x_mul
        plx
        rts
        .a8

; x_ctl: CTRL written from t_ctl0 (layer 1 with an image), if the card's registers are the terminal's and it isn't
; looking back. A8 XY16; A and Y changed.
x_ctl:
        .a8
        jsr     t_owned
        bne     @ret
        A16
        lda     sb_back
        A8
        bne     @ret
        jsr     t_ctl0
        ldy     #VIDEO_CTRL - VIDEO
        sta     [vb],y
@ret:   rts

; --- with the text (term.s's hooks; each only while the terminal has an image: i_has) ---------------------------

; x_scroll: (scr_lf, the whole first screen scrolled a row, sc_top moved on) the ring too: its top row, gone off the
; screen, cleared if it had image (x_rowclr), then the next its top; layer 1 scrolled with it. A, X and Y kept.
x_scroll:
        php
        sep     #$20
        .a8
        pha
        phx
        phy
        bit     i_has
        bpl     @ret
        lda     #0
        jsr     x_ring
        jsr     x_rowclr
        lda     #1
        jsr     x_ring
        txa
        sta     i_top
        jsr     t_owned
        bne     @ret
        A16
        lda     sb_back
        bne     @ret
        jsr     x_vs
        ldy     #VIDEO_L1_VSCROLL - VIDEO
        sta     [vb],y
@ret:   A8
        ply
        plx
        pla
        plp
        rts

; x_rowclr: the ring's row X cleared if it has image: its pixels transparent, its flag cleared. A8 XY16; A and Y
; changed, X kept.
x_rowclr:
        .a8
        lda     i_row,x
        bpl     @ret
        stz     i_row,x
        phx
        txa
        A16
        and     #$00FF
        stz     x_t
        ldx     x_sw
        stx     x_v
        jsr     x_rowfill
        plx
@ret:   A8
        rts

; x_rowfill: the ring's row A (16 bits) filled with transparent pixels from x_t, x_v wide, if the card may be used
; (else left: a known gap, as the scrollback's). A16 XY16 in, A8 out; A, X and Y changed.
x_rowfill:
        .a16
        ldx     t_cellh
        jsr     x_mul
        tax                            ; the row's first line
        A8
        jsr     sb_can
        bcs     @ret
        jsr     sb_go
        A16
        phx
        jsr     x_himg
        sta     x_u
        plx
        lda     #X_T
        ldy     t_cellh
        jsr     x_fill
        A8
        jsr     sb_wait
        jsr     sb_stop
@ret:   A8
        rts

; x_tch: (t_char, before a character is written in the cursor's cell) the cell's pixels cleared if its row has image.
; Not on the second screen. A, X and Y kept.
x_tch:
        php
        sep     #$20
        .a8
        pha
        phx
        phy
        bit     t_alt
        bmi     @ret
        lda     sc_row
        jsr     x_ring
        lda     i_row,x
        bpl     @ret
        phx
        A16
        lda     f:sc_cw
        sta     x_v
        tax
        lda     sc_col
        and     #$00FF
        jsr     x_mul
        sta     x_t
        pla
        jsr     x_rowfill
@ret:   A8
        ply
        plx
        pla
        plp
        rts

; x_erase: (scr_erase, the cursor's row's cells t_c0 to t_c1 - 1 erased) their pixels cleared if the row has image: the
; whole row's (and its flag) if they are all of it. Not on the second screen. A, X and Y kept.
x_erase:
        php
        sep     #$20
        .a8
        pha
        phx
        phy
        bit     t_alt
        bmi     @ret
        lda     sc_row
        jsr     x_ring
        lda     i_row,x
        bpl     @ret
        lda     t_c0
        bne     @part
        lda     t_c1
        cmp     t_ncol
        bcc     @part
        jsr     x_rowclr
        bra     @ret
@part:  lda     t_c1
        sec
        sbc     t_c0
        beq     @ret
        bcc     @ret
        sta     x_rr
        phx
        A16
        lda     f:sc_cw
        tax
        lda     x_rr
        and     #$00FF
        jsr     x_mul
        sta     x_v
        lda     f:sc_cw
        tax
        lda     t_c0
        and     #$00FF
        jsr     x_mul
        sta     x_t
        pla
        jsr     x_rowfill
@ret:   A8
        ply
        plx
        pla
        plp
        rts

; x_cprow: (t_cprow, the screen's row t_s copied to its row t_d) the image's too: the ring's row copied on the card,
; with its flag, if either has image. Not on the second screen. A, X and Y kept.
x_cprow:
        php
        sep     #$20
        .a8
        pha
        phx
        phy
        bit     t_alt
        bmi     @ret
        lda     t_d
        jsr     x_ring
        stx     x_v                    ; the destination's ring row
        lda     t_s
        jsr     x_ring
        lda     i_row,x
        ldy     x_v
        ora     i_row,y
        bpl     @ret
        lda     i_row,x
        sta     i_row,y
        jsr     sb_can
        bcs     @ret
        A16
        txa
        ldx     t_cellh
        jsr     x_mul
        sta     f:dp_cmd + DP_CR_ARGS + 4 ; the source's line
        lda     x_v
        ldx     t_cellh
        jsr     x_mul
        sta     f:dp_cmd + DP_CR_ARGS + 10 ; the destination's
        jsr     x_himg
        sta     f:dp_cmd + DP_CR_ARGS
        sta     f:dp_cmd + DP_CR_ARGS + 6
        lda     #0
        sta     f:dp_cmd + DP_CR_ARGS + 2
        sta     f:dp_cmd + DP_CR_ARGS + 8
        lda     x_sw
        sta     f:dp_cmd + DP_CR_ARGS + 12
        lda     t_cellh
        sta     f:dp_cmd + DP_CR_ARGS + 14
        A8
        jsr     sb_go
        lda     #VIDEO_COPY
        ldx     #16
        jsr     sb_send
        jsr     sb_wait
        jsr     sb_stop
@ret:   A8
        ply
        plx
        pla
        plp
        rts

; x_up: the whole screen scrolled up a row (scr_lf on the last row), the cursor's place kept. A8 XY16; A changed.
x_up:
        .a8
        lda     sc_row
        pha
        lda     t_bot
        sta     sc_row
        jsr     scr_lf
        pla
        sta     sc_row
        rts

; --- the card's commands ----------------------------------------------------------------------------------------

; x_salloc: SURF_ALLOC of handle X, an RGB444 surface x_sw wide and Y lines, flags A (DP_MA_), sent and its reply
; waited for. Carry set if refused. The card in use (sb_go). A8 XY16; A, X and Y changed.
x_salloc:
        .a8
        sta     f:dp_cmd + DP_CR_ARGS + 7
        A16
        txa
        sta     f:dp_cmd + DP_CR_ARGS
        lda     x_sw
        sta     f:dp_cmd + DP_CR_ARGS + 2
        tya
        sta     f:dp_cmd + DP_CR_ARGS + 4
        A8
        lda     #VIDEO_FMT_RGB444
        sta     f:dp_cmd + DP_CR_ARGS + 6
        lda     #VIDEO_SURF_ALLOC
        ldx     #8
        KCALL   kt_dp_hdr
        KCALL   kt_vd_do
        rts

; x_fill: FILL of surface x_u from x x_t and line X, x_v wide and Y lines, with the pixel A (16 bits), sent (its reply
; counted, for sb_wait). The card in use (sb_go). A16 XY16; A and X changed.
x_fill:
        .a16
        sta     f:dp_cmd + DP_CR_ARGS + 10
        txa
        sta     f:dp_cmd + DP_CR_ARGS + 4
        tya
        sta     f:dp_cmd + DP_CR_ARGS + 8
        lda     x_u
        sta     f:dp_cmd + DP_CR_ARGS
        lda     x_t
        sta     f:dp_cmd + DP_CR_ARGS + 2
        lda     x_v
        sta     f:dp_cmd + DP_CR_ARGS + 6
        A8
        lda     #VIDEO_FILL
        ldx     #12
        jmp     sb_send                ; (A16 out)

; --- arithmetic ---------------------------------------------------------------------------------------------------

; x_mul: A (16 bits) A x X (X 0-255), the low 16 bits. A16 XY16; A and X changed, Y kept.
x_mul:
        .a16
        phy
        sta     x_m
        txy
        lda     #0
:       cpy     #0
        beq     :+
        clc
        adc     x_m
        dey
        bra     :-
:       ply
        rts
        .a8

; x_div: A (16 bits, unsigned) / X (1-255): A the quotient. A16 XY16; A and X changed, Y kept.
x_div:
        .a16
        phy
        stx     x_dv
        ldy     #0
:       cmp     x_dv
        bcc     :+
        sbc     x_dv
        iny
        bra     :-
:       tya
        ply
        rts
        .a8
