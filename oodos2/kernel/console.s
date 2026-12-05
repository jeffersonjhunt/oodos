; console.s: the kernel's console (stage S2): COM1 and the video card's text layer, each written as a character is
; printed. The 1 s timeouts its waits use are time.s's (S3: on the millisecond mirror).
;
; COM1 is the serial card's first UART, set up here afresh (19,200 baud, 8N1, the FIFOs on), its interrupt off; its
; output is polled. Its input is kbd.s's (S4's P9), which then turns its receive interrupt on into the key queue.
; Before the divisor is written the transmitter is let finish what the ROM gave it.
;
; The screen is the video card's text layer 0, which video.s starts (S12b: the kernel's own palette, font and 80 x 30
; text surface, from FREEALL; S2 kept the ROM's) and whose cells it holds through the aperture (sc_cells). sc_on's
; bit 7 says the screen is the console's: clear with no card, and (S12b) while a program holds the display
; (VID_OPEN), when the console is COM1's alone; the text stays as it was, and comes back on the screen when the
; display is given back.
;
; The screen scrolls by the layer's VSCROLL, not by copying: the top row moves down the surface, the row that comes
; to the bottom is cleared.

        .include "kernel.inc"

ATTR_K          = $07                  ; the console's colours: light grey on black
ROWS            = 30
COLS            = 80
PITCH           = COLS * 2             ; a row's bytes: a character and its attribute a cell

        .zeropage
sc_on:          .res    1              ; bit 7: the screen is up
sc_cells:       .res    3              ; the text surface's cells, at their aperture address
sc_cur:         .res    3              ; the cursor's cell
sc_row:         .res    1              ; the cursor: the screen's row, 0-29,
sc_col:         .res    1              ;   and its column, 0-79
sc_top:         .res    1              ; the surface's row at the screen's top
c_ch:           .res    1              ; k_putc's character
c_dig:          .res    1              ; k_dec32's digit
k_n32:          .res    4              ; k_dec32's value

        .code
        .a8
        .i16

; --- COM1 ----------------------------------------------------------------------------------------------------------
con_init:
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_TEMT
        beq     :-                     ; what the ROM gave it, sent
        lda     #UART_LCR_DLAB
        sta     f:COM1 + UART_LCR
        lda     #UART_DIV19200
        sta     f:COM1 + UART_DLL
        lda     #0
        sta     f:COM1 + UART_DLM
        lda     #UART_LCR_8N1
        sta     f:COM1 + UART_LCR
        lda     #0
        sta     f:COM1 + UART_IER      ; polled
        lda     #UART_FCR_ON
        sta     f:COM1 + UART_FCR
        lda     #UART_MCR_DTR | UART_MCR_RTS
        sta     f:COM1 + UART_MCR
        stz     sc_on
        rts

; --- printing ------------------------------------------------------------------------------------------------------
; k_putc: A to COM1 and, once it is up, the screen; BEL rings the sound card's bell (S12c). A, X and Y kept.
k_putc:
        pha
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_THRE
        beq     :-
        lda     1,s
        sta     f:COM1 + UART_THR
        cmp     #$07                   ; (S12c) BEL: the sound card's bell too, as 1.x's (sound.s)
        bne     :+
        jsr     snd_bell
:       bit     sc_on
        bpl     :+
        jsr     scr_putc
:       pla
        rts

; k_puts: the string at X, in this bank. A, X and Y kept.
k_puts:
        pha
        phx
:       lda     a:0,x
        beq     :+
        jsr     k_putc
        inx
        bra     :-
:       plx
        pla
        rts

k_crlf:
        pha
        lda     #$0D
        jsr     k_putc
        lda     #$0A
        jsr     k_putc
        pla
        rts

; k_hex: A as two hex digits. A, X and Y kept.
k_hex:
        pha
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        jsr     @digit
        lda     1,s
        jsr     @digit
        pla
        rts
@digit: and     #$0F
        cmp     #10
        bcc     :+
        adc     #'A' - '0' - 10 - 1    ; carry set: A-F
:       adc     #'0'
        jmp     k_putc

; k_dec: k_num (16 bits) in decimal, no leading zeros. X and Y kept; k_num and k_n32 changed.
k_dec:
        pha
        A16
        lda     k_num
        sta     k_n32
        stz     k_n32 + 2
        A8
        pla
        ; (on into k_dec32)

; k_dec32: k_n32 (32 bits) in decimal, no leading zeros. A, X and Y kept; k_n32 changed.
k_dec32:
        pha
        phx
        phy
        ldy     #0                     ; Y: a digit printed yet
        ldx     #0                     ; X: the power of ten's offset in tens
@power: stz     c_dig                  ; the digit
@sub:   A16
        lda     k_n32 + 2              ; k_n32 >= the power?
        cmp     tens + 2,x
        bcc     @less
        bne     :+
        lda     k_n32
        cmp     tens,x
        bcc     @less
:       lda     k_n32
        sec
        sbc     tens,x
        sta     k_n32
        lda     k_n32 + 2
        sbc     tens + 2,x
        sta     k_n32 + 2
        A8
        inc     c_dig
        bra     @sub
@less:  A8
        lda     c_dig
        bne     @put
        cpy     #0
        bne     @put
        cpx     #TENS_LAST             ; the units always
        bne     @skip
@put:   ora     #'0'
        jsr     k_putc
        ldy     #1
@skip:  inx
        inx
        inx
        inx
        cpx     #TENS_LAST + 4
        bcc     @power
        ply
        plx
        pla
        rts

; --- the screen ----------------------------------------------------------------------------------------------------
; scr_putc: A on the screen: CR, LF and backspace move the cursor, other control characters show nothing. A, X and
; Y kept.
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
:       cmp     #' '
        bcc     @none
        phy
        sta     c_ch
        jsr     scr_at
        lda     c_ch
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

; scr_lf: the cursor down a line; on the last, the screen scrolled. A, X and Y kept.
scr_lf:
        pha
        phy
        inc     sc_row
        lda     sc_row
        cmp     #ROWS
        bcc     @done
        dec     sc_row                 ; the last row again,
        lda     sc_top
        inc     a
        cmp     #ROWS
        bcc     :+
        lda     #0
:       sta     sc_top                 ;   the surface's next row at the top,
        jsr     scr_clear_row          ;   the old top row, now the bottom, cleared
        A16
        lda     sc_top
        and     #$00FF
        asl     a
        asl     a
        asl     a
        asl     a                      ; 16 lines a row
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
        A8
@done:  ply
        pla
        rts

; scr_clear: every row cleared, the scroll at 0, the cursor home. A, X and Y kept.
scr_clear:
        pha
        stz     sc_top
        stz     sc_col
        lda     #ROWS - 1
        sta     sc_row
:       jsr     scr_clear_row
        dec     sc_row
        bpl     :-
        stz     sc_row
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
        sta     k_tmp
        asl     a
        asl     a                      ; x 128
        clc
        adc     k_tmp                  ; x 160, a row's bytes
        sta     k_tmp
        lda     sc_col
        and     #$00FF
        asl     a
        clc
        adc     k_tmp
        clc
        adc     sc_cells
        sta     sc_cur
        A8
        lda     sc_cells + 2
        adc     #0
        sta     sc_cur + 2
        pla
        rts

        .rodata
tens:           .dword  1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1
TENS_LAST       = * - tens - 4
