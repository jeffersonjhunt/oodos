; console.s: the kernel's console (stage S2): COM1 and the video card's text layer, each written as a character is
; printed. The 1 s timeouts its waits use are time.s's (S3: on the millisecond mirror).
;
; COM1 is the serial card's first UART, set up here afresh (19,200 baud, 8N1, the FIFOs on), its interrupt off; its
; output is polled. Its input is kbd.s's (S4's P9), which then turns its receive interrupt on into the key queue.
; Before the divisor is written the transmitter is let finish what the ROM gave it.
;
; The screen is the video card's text layer 0. The ROM leaves its console there: a palette, a font and an 80 x 30
; text surface, handles in the card's memory (hw/bios.md, "The call"). D7 has OODOS start each card itself; S2 has no
; font of its own, so it starts the card and keeps the ROM's surfaces (PROPOSED, hw/future/s2-boot.md): the video
; card found from the record's card table (a protocol card of the video class) and checked on the bus, READY waited
; for, the layer's registers read, the card reset (CTRL's RESET: the rings emptied, the registers cleared, card
; memory and its handles kept), the registers written back with the scroll at 0, then the text surface's aperture
; address asked for by MEM_HOST through the command ring, and the screen cleared. Any step that fails is said on
; COM1, and the console is COM1's alone.
;
; The screen scrolls by the layer's VSCROLL, not by copying: the top row moves down the surface, the row that comes
; to the bottom is cleared.

        .include "kernel.inc"

ATTR_K          = $07                  ; the console's colours: light grey on black
ROWS            = 30
COLS            = 80
PITCH           = COLS * 2             ; a row's bytes: a character and its attribute a cell
REPLY_TAG       = 1                    ; the kernel's tag for its one command
REGS_N          = 10                   ; the video card's registers kept across its reset (regs, below)
SAVE_CONFIG     = 3                    ;   where vb_save keeps L0_CONFIG,
SAVE_MAP        = 4                    ;   and L0_MAP,
SAVE_CTRL       = 9                    ;   and CTRL
CONFIG_TYPE     = $07                  ; CONFIG's TYPE bits (VIDEO_TEXT80 and the rest)

        .zeropage
sc_on:          .res    1              ; bit 7: the screen is up
sc_cells:       .res    3              ; the text surface's cells, at their aperture address
sc_cur:         .res    3              ; the cursor's cell
sc_row:         .res    1              ; the cursor: the screen's row, 0-29,
sc_col:         .res    1              ;   and its column, 0-79
sc_top:         .res    1              ; the surface's row at the screen's top
vb:             .res    3              ; the video card's block
vb_ptr:         .res    3              ; into its rings
vb_head:        .res    2              ; DP_CMDHEAD as the kernel last wrote it
vb_tail:        .res    2              ; DP_EVTTAIL as the kernel last wrote it
vb_rec:         .res    2              ; a record's length, aligned
vb_cmd:         .res    6              ; the command: MEM_HOST, its 2 bytes of arguments
vb_ev:          .res    16             ; the reply: its header and the first 8 bytes of its payload
vb_save:        .res    REGS_N         ; the layer's registers, kept across the reset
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

; --- the screen ----------------------------------------------------------------------------------------------------
vid_init:
        stz     sc_on
        lda     kr_hdr + RB_FLAGS
        and     #RBF_SCREEN
        bne     :+
        ldx     #.loword(s_noscreen)
        jmp     @say
:       ;  The video card: the record's entry for a protocol card of the video class.
        ldx     #0
        ldy     #0
@find:  tya
        cmp     kr_n
        bcc     :+
        ldx     #.loword(s_nocard)
        jmp     @say
:       lda     kr_cards + RC_FLAGS,x
        and     #RCF_DP
        beq     @next
        lda     kr_cards + RC_CLASS,x
        cmp     #DP_CLASS_VIDEO
        beq     @found
@next:  A16
        txa
        clc
        adc     #RC_SIZE
        tax
        A8
        iny
        bra     @find
@found: ;  On the bus, as the record says: its ID byte, DP_MAGIC and its class (the record is advice).
        lda     kr_cards + RC_MODULE,x
        asl     a
        asl     a
        asl     a
        asl     a
        sta     vb + 1
        stz     vb
        lda     #^IO_BASE
        sta     vb + 2
        lda     kr_cards + RC_ID,x
        ldy     #IO_ID
        cmp     [vb],y
        bne     @gone
        ldy     #DP_MAGIC
        lda     [vb],y
        cmp     #<DP_MAGIC_V
        bne     @gone
        iny
        lda     [vb],y
        cmp     #>DP_MAGIC_V
        bne     @gone
        ldy     #DP_CLASS
        lda     [vb],y
        cmp     #DP_CLASS_VIDEO
        beq     :+
@gone:  ldx     #.loword(s_gone)
        jmp     @say
:       ;  READY.
        jsr     k_ms_start
:       ldy     #DP_STATUS
        lda     [vb],y
        and     #DP_ST_READY
        bne     :+
        jsr     k_ms_late
        bcc     :-
        ldx     #.loword(s_notready)
        jmp     @say
:       ;  The layer's registers kept, the card reset, the registers back with the scroll at 0.
        ldx     #0
:       jsr     reg_y
        lda     [vb],y
        sta     vb_save,x
        inx
        cpx     #REGS_N
        bcc     :-
        lda     vb_save + SAVE_CTRL    ;  The ROM's console: the display and layer 0 on, 80-column text, a map
        and     #VIDEO_ON_L0
        cmp     #VIDEO_ON_L0
        bne     @notext
        lda     vb_save + SAVE_CONFIG
        and     #CONFIG_TYPE
        cmp     #VIDEO_TEXT80
        bne     @notext
        lda     vb_save + SAVE_MAP
        ora     vb_save + SAVE_MAP + 1
        bne     :+
@notext:
        ldx     #.loword(s_notext)
        jmp     @say
:       ldy     #DP_CTRL
        lda     #DP_CTRL_RESET
        sta     [vb],y
        stz     vb_head
        stz     vb_head + 1
        stz     vb_tail
        stz     vb_tail + 1
        jsr     k_ms_start             ; READY again after the reset
:       ldy     #DP_STATUS
        lda     [vb],y
        and     #DP_ST_READY
        bne     :+
        jsr     k_ms_late
        bcc     :-
        ldx     #.loword(s_notready)
        jmp     @say
:       ldx     #0
:       jsr     reg_y
        lda     vb_save,x
        sta     [vb],y                 ; in regs' order: each 2-byte register low then high, CTRL last
        inx
        cpx     #REGS_N
        bcc     :-
        ;  The text surface's aperture address: MEM_HOST of the layer's map handle.
        lda     #DP_MEM_HOST
        sta     vb_cmd + DP_CR_OP
        lda     #2
        sta     vb_cmd + DP_CR_LEN
        lda     #REPLY_TAG
        sta     vb_cmd + DP_CR_TAG
        stz     vb_cmd + DP_CR_FLAGS
        lda     vb_save + SAVE_MAP
        sta     vb_cmd + DP_CR_ARGS
        lda     vb_save + SAVE_MAP + 1
        sta     vb_cmd + DP_CR_ARGS + 1
        jsr     dp_send
        jsr     dp_reply
        bcc     :+
        ldx     #.loword(s_nohost)
        jmp     @say
:       lda     vb_ev + DP_ER_DATA
        sta     sc_cells
        lda     vb_ev + DP_ER_DATA + 1
        sta     sc_cells + 1
        lda     vb_ev + DP_ER_DATA + 2
        sta     sc_cells + 2
        jsr     scr_clear
        lda     #$80
        sta     sc_on
        rts
@say:   ;  X: why not, on COM1.
        phx
        ldx     #.loword(s_video)
        jsr     k_puts
        plx
        jsr     k_puts
        ldx     #.loword(s_alone)
        jmp     k_puts

; reg_y: Y the offset regs holds at X (its byte, widened). A changed.
reg_y:
        A16
        lda     regs,x
        and     #$00FF
        tay
        A8
        rts

; dp_send: the command at vb_cmd (4 + its LEN bytes) into the ring at vb_head, a wrap marker first if it wouldn't
; fit before the ring's end, then DP_CMDHEAD, its high byte last: the doorbell.
dp_send:
        A16
        lda     vb_cmd + DP_CR_LEN
        and     #$00FF
        clc
        adc     #DP_CR_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        sta     vb_rec
        clc
        adc     vb_head
        cmp     #DP_CMD_SIZE + 1
        bcc     :+
        lda     #DP_CMDRING            ; no room before the end: the marker, and on from 0
        clc
        adc     vb_head
        sta     vb_ptr
        A8
        lda     vb + 2
        sta     vb_ptr + 2
        lda     #DP_WRAP
        sta     [vb_ptr]
        A16
        stz     vb_head
:       lda     #DP_CMDRING
        clc
        adc     vb_head
        clc
        adc     vb                     ; (a block's offsets never carry into its bank)
        sta     vb_ptr
        A8
        lda     vb + 2
        sta     vb_ptr + 2
        ldx     #0
:       lda     vb_cmd,x               ; (X: the direct page's indexed mode)
        txy
        sta     [vb_ptr],y
        inx
        cpx     #DP_CR_HDR + 2
        bcc     :-
        A16
        lda     vb_head
        clc
        adc     vb_rec
        and     #DP_CMD_SIZE - 1
        sta     vb_head
        A8
        ldy     #DP_CMDHEAD
        lda     vb_head
        sta     [vb],y
        iny
        lda     vb_head + 1
        sta     [vb],y                 ; the doorbell
        rts

; dp_reply: events read until the REPLY tagged REPLY_TAG, each copied (its first 16 bytes) into vb_ev and the
; tail moved past it. Carry clear: it came, status 0. Carry set: it failed, or nothing came within 1 s.
dp_reply:
        jsr     k_ms_start
@poll:  ldy     #DP_EVTHEAD
        lda     [vb],y                 ; the low byte latches the high
        cmp     vb_tail
        bne     @got
        iny
        lda     [vb],y
        cmp     vb_tail + 1
        bne     @got
        jsr     k_ms_late
        bcc     @poll
        rts                            ; (carry set)
@got:   A16
        lda     #DP_EVTRING
        clc
        adc     vb_tail
        clc
        adc     vb
        sta     vb_ptr
        A8
        lda     vb + 2
        sta     vb_ptr + 2
        lda     [vb_ptr]
        cmp     #DP_WRAP
        bne     :+
        stz     vb_tail                ; the wrap marker: on from 0
        stz     vb_tail + 1
        bra     @poll
:       ldy     #0
:       lda     [vb_ptr],y
        tyx
        sta     vb_ev,x                ; (X: the direct page's indexed mode)
        iny
        cpy     #16
        bcc     :-
        A16
        lda     vb_ev + DP_ER_LEN
        and     #$00FF
        clc
        adc     #DP_ER_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        clc
        adc     vb_tail
        and     #DP_EVT_SIZE - 1
        sta     vb_tail
        A8
        ldy     #DP_EVTTAIL
        lda     vb_tail
        sta     [vb],y
        iny
        lda     vb_tail + 1
        sta     [vb],y                 ; the room given back
        lda     vb_ev + DP_ER_KIND
        cmp     #DP_EV_REPLY
        bne     @poll                  ; another event: not the one waited for
        lda     vb_ev + DP_ER_TAG
        cmp     #REPLY_TAG
        bne     @poll
        lda     vb_ev + DP_ER_STATUS
        cmp     #1                     ; carry set for any status but 0
        rts

; --- printing ------------------------------------------------------------------------------------------------------
; k_putc: A to COM1 and, once it is up, the screen. A, X and Y kept.
k_putc:
        pha
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_THRE
        beq     :-
        lda     1,s
        sta     f:COM1 + UART_THR
        bit     sc_on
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
; The video card's registers kept across its reset, as offsets into its block, in the order they are written back:
; each 2-byte register low then high (the high byte takes it), the scroll's 0s, CTRL last.
regs:           .byte   VIDEO_PAL - VIDEO, VIDEO_PAL - VIDEO + 1, VIDEO_BORDER - VIDEO
                .byte   VIDEO_L0_CONFIG - VIDEO
                .byte   VIDEO_L0_MAP - VIDEO, VIDEO_L0_MAP - VIDEO + 1
                .byte   VIDEO_L0_TILE - VIDEO, VIDEO_L0_TILE - VIDEO + 1
                .byte   VIDEO_L0_PALOFS - VIDEO
                .byte   VIDEO_CTRL - VIDEO
        .assert * - regs = REGS_N, error, "regs: REGS_N is its length"
tens:           .dword  1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1
TENS_LAST       = * - tens - 4

s_video:        .byte   "video: ", 0
s_alone:        .byte   "; the console is COM1's alone", $0D, $0A, 0
s_noscreen:     .byte   "the ROM's screen isn't up", 0
s_nocard:       .byte   "the boot record names no video card", 0
s_gone:         .byte   "the card isn't the one the boot record names", 0
s_notready:     .byte   "the card's firmware isn't up", 0
s_notext:       .byte   "the ROM's text layer isn't showing", 0
s_nohost:       .byte   "the card didn't give the text surface's address", 0
