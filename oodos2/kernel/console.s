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
;
; (2.11, oodos issue 90) The screen's drawing is TERM.BIN's (term.s), a file on the card the kernel loads at boot into
; bank 3 (fs.s's term_load): the characters and controls, (oodos issue 91) the escape codes and the colours, the
; scrolling, the cursor's cell, CON_CLEAR's screen and the scrollback below, its looking back drawn too. The kernel hands it a line at a time: k_putc's character, or a console
; write's line whole (cw_copy, one call). What stays here: the console's state (sc_, on the direct page), its lock and
; waits, the calls, COM1's driver (every byte still goes there unchanged), the scrollback's asking (kbd.s), and the
; plain console (scr_putc below), which draws the boot's lines before TERM.BIN is loaded and a fault's report.
;
; (2.13, oodos issue 95; the plan: the oocs wiki's "oodos-terminals", T4) More than one terminal: terminal 0, the
; main screen's (the USB keyboard's), and COM1's, T_COM1, each with its shell (run.s's sys_start), its foreground
; (sched.s's k_fg), its console lock (cl_own on, SL_SIZE bytes each, cw_lk's) and its key queue (kbd.s). A program's
; terminal is its parent's (PR_TERM), and the console group's calls act on it: a write goes to its terminal alone,
; the screen (TERM.BIN) or COM1's ring, so COM1 no longer echoes the screen. The kernel's own messages (k_putc, k_puts)
; still go to both. On the screen the line is written at once under terminal 0's lock, never waiting for COM1's ring;
; but an ESC _ string in it (a program's word for COM1, the debugging terminal: D-Flat's dfp_say to 2.13), which TERM.BIN flags
; (term.s's t_c1x), is sent to COM1 too. COM1's terminal has no cells (its own terminal keeps them): CON_CELLS,
; CON_POINTER and CON_PTRSHAPE are refused there (E_UNSUPP), CON_SIZE gives C1_COLS x C1_ROWS with no cell or font,
; and a BEL in its lines rings COM1's terminal alone. While a program holds the display (VID_OPEN), terminal 0's lines
; are still written into its cells (TERM.BIN leaves the card's registers alone meanwhile), and show when it ends.
;
; (P6b: hw/future/p6.md, sections 2 and 3) COM1's output goes through a transmit ring of C1_RING bytes in bank 2
; (FARBSS), emptied by the serial card's handler (kbd.s's ser_irq, ID 6, calling c1_tx) on COM1's THR-empty interrupt,
; which is on only while the ring holds bytes. k_putc has two ways: queued, from a process inside the kernel (the
; scheduler up, the kernel lock held, interrupts on, the handler registered): the byte into the ring, waiting there
; with interrupts on for room if it is full, which only the kernel's own messages ever do (a console write reserves
; its line's room first); polled, everywhere else (the boot, a fault's report, the leaving to the ROM, a caller with
; interrupts off): what the ring holds sent first by polling THRE with interrupts off, then the byte, so the order
; is kept whichever way a byte went. The screen is written as each byte goes (a console write's line: once its bytes
; are in the ring), so it shows the same order.
;
; CON_WRITE and CON_OUT (group $01) write a line at a time, each whole: its characters to and including an LF, at
; most CW_LINE, or to the string's end. For each line the writer takes the console lock (cl_own, a sleep lock:
; WQ_CON, interruptibly), waits holding it until the ring has room for the whole line (WQ_C1TX: c1_want, the handler's
; wake), then copies it to the ring and the screen without waiting, and drops the lock. A background writer's line
; must fit the ring less its last C1_FG bytes; the foreground's may use them, and the foreground, finding the lock
; held (its holder asleep for room, its line not begun), writes its line at once if it fits. Its progress, the
; characters written, is on its own kernel stack, and everything else is worked out again from the caller's A and Y
; after each wait (hw/future/sched.md, section 5). Break or a kill while it waits: the lock dropped, the characters
; written so far (whole lines) returned, for os_ret to end the program. A BEL in a line rings the bell once the lock
; is dropped. A caller with interrupts off, or before the scheduler, writes the polled way, as 2.0 did.
;
; (2.10: oodos issue 28, the owner's option A as amended, 2026-12-15) The scrollback: the last SB_ROWS lines that
; scrolled off the screen, kept on the video card, and looked back at with the USB keyboard's Shift+PgUp, Shift+PgDn,
; Shift+Up and Shift+Down. A text layer shows 30 rows and wraps at them (oo-2's hw/design.md, the layer types), so the
; lines aren't kept on the text surface: they go into a ring of SB_ROWS rows in a handle of their own (K_H_HIST), each
; row copied there on the card (MEM_COPY) as it scrolls off, before it is cleared (sb_push); naming the text surface in
; a command hands it back to the card, so a MEM_HOST follows, whose reply is waited for, and the screen is written
; again only after it. To look back, the 30 rows asked for are copied on the card into a view (K_H_VIEW: from the ring,
; and from the screen for the rows still on it) and layer 0 shows the view (its MAP; VSCROLL 0); a bar on layer 1's
; top row (K_H_BAR, held through the aperture; its other rows colour 0, transparent) says where. Back at the end,
; layer 0 shows the text surface again. Output meanwhile goes to the screen as ever, behind the view, which stays put:
; its lines move up the ring and the bar says new lines came. The card is the console's for this only while its lock
; is free (vd_lk: no call of the video group is under way, and nothing of another's waits in its ring), and its
; replies are waited for by polling, never asleep (dp_nosl), so a line is never cut by a sleep; a line that scrolls
; off while the card is another's isn't kept. Only while the screen is the console's (sc_on) and the console has its
; keys: a program that holds the display (VID_OPEN), or took the keys (INO_TAKE), gets its keys as ever (kbd.s's
; sb_key). The keys come in kbd.s's handler, which asks (sb_req, sb_end); the asking is done here by the main line,
; at a console call (sb_run: CON_IN, CON_STATUS, the writes, CON_CLEAR, CON_FORGET), never by a handler. (oodos issue
; 74) The mouse's wheel asks the same way, a line a step, up back and down forward, by the same rule (kbd.s's
; sb_wheel); a program that reads the mouse's events still gets the wheel in IE_Z.
;
; (P8: hw/future/sched.md, section 7, and "P8, as built") The streams: a process's output (CON_OUT, CON_WRITE), errors
; (CON_EWRITE) and input (CON_IN, CON_STATUS: oscall.s) are each the console, or a file's handle (PR_STDOUT,
; PR_STDERR, PR_STDIN: not 0). To a file, cf_put writes by FSK_STREAM (fs.s's ofs_kcall; fs.c's buffer: hw/future/redir-buffer.md) in pieces of CF_PIECE
; characters at most, each under the file lock and none under the console lock, which a write to a file never takes;
; cf_get reads a byte by FS_READ. A kill or Break is looked at between pieces, so a piece is written whole.

        .include "kernel.inc"

ATTR_K          = $07                  ; the console's colours: light grey on black

        .zeropage
sc_on:          .res    1              ; bit 7: the screen is up
sc_cells:       .res    3              ; the text surface's cells, at their aperture address
sc_cur:         .res    3              ; the cursor's cell
sc_row:         .res    1              ; the cursor: the screen's row, 0-29,
sc_col:         .res    1              ;   and its column, 0-79
sc_top:         .res    1              ; the surface's row at the screen's top
c_ch:           .res    1              ; scr_putc's character
c_dig:          .res    1              ; k_dec32's digit
k_n32:          .res    4              ; k_dec32's value
cw_p:           .res    4              ; (P6b) a console write's line (+3 0)
sb_bar:         .res    3              ; (2.10) the bar's cells, layer 1's top row, at their aperture address (term.s's)

        .bss
c1_head:        .res    2              ; (P6b) COM1's ring: bytes put, counting up (the main line's)
c1_tail:        .res    2              ;   bytes sent to THR (the handler's; the polled path's with interrupts off)
c1_ier:         .res    1              ;   COM1's IER as last written (kbd.s's receive bit, the ring's THR-empty bit)
c1_ok:          .res    1              ;   1: the room c1_want asked for came (k_sleepc's condition)
c1_want:        .res    2              ;   the free bytes the console lock's holder waits for, 0 none
c1_last:        .res    1              ;   (2.14) the last byte sent (c1_fill's, c_poll's): LF at a line's start
dr_head:        .res    2              ; (2.14, oodos issue 169) the debug ring (dr_rb): bytes put (TERM.BIN's dg_copy),
dr_tail:        .res    2              ;   bytes taken (c1_fill's, or the file's: TERM.BIN's df_ flush)
dr_left:        .res    1              ;   a debug line's bytes still to send to COM1 (c1_fill), 0 between lines
dr_to:          .res    1              ;   where the ring's lines go: DBG_COM1 or DBG_FILE (set by TERM.BIN when empty)
cl_own:         .res    2              ; (P6b) the console lock (SL_OWN): a sleep lock, WQ_CON; (2.13) terminal 0's,
cl_n:           .res    2              ;   (SL_N)
                .res    SL_SIZE * (K_TERMS - 1) ; (2.13) then each other terminal's (cw_lk)
c_b:            .res    1              ; k_putc's byte for COM1
c_bel:          .res    1              ; a console write's line's bells counted (cw_copy), rung once the lock is dropped
c_skip:         .res    1              ; (2.13, oodos issues 132 and 95) bit 7: only the bytes TERM.BIN flagged (t_c1x)
c_leave:        .res    1              ; not 0: OODOS is leaving for the ROM (oscall.s's k_leave, k_reboot): polled
cw_n:           .res    2              ; a console write's line: its characters (worked out again after each wait)
cw_h:           .res    2              ; (2.14, oodos issue 182) cw_com's: COM1's ring's head as the line is put
cw_t:           .res    2              ; (2.13) the writer's terminal (cw_lk: worked out again after each wait)
cf_rw:          .res    RWB_SIZE       ; (P8) a stream's FS_READ's or FSK_STREAM's block, and
cf_b:           .res    1              ;   the byte read: under the file lock
        .assert cl_n = cl_own + SL_N && SL_SIZE = 4, error, "cl_own: a sleep lock's layout"
sb_up:          .res    1              ; (2.10) bit 7: the scrollback's handles made (term.s's sb_init)
sb_req:         .res    2              ;   kbd.s's: the lines asked for, back (+) or forward (-), not yet done
sb_end:         .res    1              ;   kbd.s's: bit 7, the end asked for (Esc, or another key)
                                       ;   (the rest of the scrollback's state is TERM.BIN's: term.s)
; (2.12, oodos issue 93) The terminal's size, the main screen's ((2.13) every main-screen terminal's): the screen divided by the font's cell (TERM.BIN's te_size
; sets it; 80 x 30 of 8 x 16 cells at the start). Each 16 bits, the high byte 0.
sc_cw:          .res    2              ; the font's cell, its width and height in pixels (0 without a screen),
sc_ch:          .res    2
sc_ncol:        .res    2              ;   the columns,
sc_nrow:        .res    2              ;   the rows (video.s's con_regs: these four in the layer's order),
sc_pitch:       .res    2              ;   a row's bytes (a character and its attribute a cell),
sc_th:          .res    2              ;   the text surface's handle (K_H_TEXT, or K_H_TEXT2)
tz_w:           .res    1              ; TE_SIZE's (font.s's fn_term): the cell asked for,
tz_h:           .res    1
tz_font:        .res    2              ;   its font,
tz_bad:         .res    1              ;   bit 7: refused; bit 6: the size changed
; (2.13, oodos issue 158) The main screen's virtual terminals (kernel.inc's K_VTS): the one shown, and the one TERM.BIN's
; next entry acts on (set before each call). vt_req: bit 7, a switch asked for by Ctrl+Alt+F1 to F4 (kbd.s's
; handler), to terminal bits 0-6, done by the kernel's thread (run.s's vt_go). vt_back: bit 7, a hidden terminal's
; program holds the display (video.s's VID_OPEN showed its terminal): the terminal in bits 0-6 shown again at its close.
vt_show:        .res    1
vt_at:          .res    1
vt_req:         .res    1
vt_back:        .res    1
vt_old:         .res    1              ; vt_sw's: the terminal shown before
cc_op:          .res    2              ; (2.12, oodos issue 94) con_cells's: bit 15, CON_POINTER's block; (2.13) bit 14
                                       ;   alone, CON_PTRSHAPE's
cz_seq:         .res    14             ; (CNM_SIZE) the size report, ESC [ 8 ; rows ; cols t, as it is given (con_in)
cz_ans:         .res    CSB_SIZE       ; CON_SIZE's answer, before it is copied out

        .segment "FARBSS": far
c1_rb:          .res    C1_RING        ; (P6b) COM1's transmit ring
dr_rb:          .res    DR_RING        ; (2.14, oodos issue 169) the debug ring
ds_left:        .res    2              ; (2.14, oodos issue 182) DEBUG's setting marker: its bytes not yet sent (c1_fill),
ds_b:           .res    DS_MAX         ;   and they, last first (TERM.BIN's dg_smark)
        .assert DS_MAX <= UART_FIFO, error, "ds_b: a setting marker goes in one pass of c1_fill"
        .assert (DR_RING & (DR_RING - 1)) = 0, error, "dr_rb: a power of 2"
        .assert (C1_RING & (C1_RING - 1)) = 0 && C1_FG < C1_RING && CW_LINE <= C1_RING - C1_FG, error, "c1_rb: sizes"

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
        A16                            ; (2.12) the size at the start: 80 x 30, no screen yet
        lda     #80
        sta     sc_ncol
        asl     a
        sta     sc_pitch
        lda     #30
        sta     sc_nrow
        lda     #K_H_TEXT
        sta     sc_th
        A8
        rts

; --- printing ------------------------------------------------------------------------------------------------------
; k_putc: A to COM1 and, once it is up, the screen (k_scr): the kernel's own messages, (2.13, oodos issue 95) on both
; terminals. A 8 bits; A, X and Y kept.
k_putc:
        pha
        phx
        jsr     c_out
        lda     3,s
        jsr     k_scr
        plx
        pla
        rts

; k_scr: A on the screen, the shown terminal's ((2.13, oodos issue 158) vt_at set to vt_show; k_scrt: vt_at's): BEL rings the sound card's bell (S12c); TERM.BIN draws it once it is loaded
; (the cursor's cell moving with it), (2.13, oodos issue 95) into the cells while a program holds the display too; the
; plain console before it, and for a fault's report. A 8 bits; A, X and Y kept.
k_scr:
        pha
        lda     vt_show                ; ((2.13, oodos issue 158) the shown terminal's)
        sta     vt_at
        pla
k_scrt: pha                            ; ((2.13) c_tput's: terminal vt_at's)
        phx
        cmp     #$07                   ; (S12c) BEL: the sound card's bell too, as 1.x's (sound.s)
        bne     :+
        jsr     snd_bell
:       lda     vd_up
        and     term_up
        bpl     @plain
        lda     3,s
        jsl     TERM_BASE + OFH_ENTRY + TE_PUTC
        bra     @ret
@plain: bit     sc_on
        bpl     @ret
        lda     3,s
        jsr     scr_putc
@ret:   plx
        pla
        rts

; c_tput: (2.13, oodos issue 95) A to the caller's terminal, the polled way (a write before the scheduler, or with
; interrupts off): COM1's, or the screen (k_scr). A 8 bits; A and X changed, Y kept.
c_tput:
        .a8
        jsr     k_oncom
        bcs     :+
        jsr     vt_cur                 ; ((2.13, oodos issue 158) the caller's screen terminal)
        jmp     k_scrt
:       jmp     c_out

; vt_cur: (2.13, oodos issue 158) vt_at the caller's terminal (K_CUR's PR_TERM), for TERM.BIN's next entry. Any
; widths; A, X, Y and the flags kept.
vt_cur:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     K_CUR
        lda     a:PR_TERM,x
        sep     #$20
        .a8
        sta     vt_at
        rep     #$20
        .a16
        plx
        pla
        plp
        rts
        .a8

; vt_sw: (2.13, oodos issue 158) terminal A (8 bits, 0 to K_VTS - 1, open) shown in place of the one shown (TERM.BIN's
; TE_SHOW, in the console's font and cell), and the kernel's side of it (vt_kern): the keys, Break and the input
; device the new one's. The caller holds the card's lock, and no program holds the display. A8 XY16; A, X and Y
; changed.
vt_sw:
        .a8
        .i16
        pha
        lda     vt_show
        sta     vt_old
        pla
        sta     vt_at
        A16
        lda     fn_conh
        sta     tz_font
        A8
        lda     sc_cw
        sta     tz_w
        lda     sc_ch
        sta     tz_h
        jsl     TERM_BASE + OFH_ENTRY + TE_SHOW
        lda     vt_show
        cmp     vt_old
        beq     :+
        jsr     vt_kern
:       rts

; vt_kern: (vt_sw's) the shown terminal changed from vt_old to vt_show (TERM.BIN set it): the keys and Break the new
; one's foreground's (k_fgv), the USB card its owner's (input.s's in_vt), and every call parked until its terminal is
; shown woken to look again (k_vtpark's WQ_FG). A8 XY16; A, X and Y changed.
vt_kern:
        .a8
        .i16
        A16
        ILOCK   sched
        jsr     k_fgsh
        IUNLOCK sched
        A8
        lda     vt_old
        jsr     in_vt
        A16
        lda     #WQ_FG
        jsr     k_wakeq
        A8
        rts

; vt_open: (2.13, oodos issue 158; video.s's VID_OPEN, under the card's lock) a program on a main-screen terminal that
; isn't the one shown takes the display: its terminal shown first (vt_sw), the one shown before it again when the
; display is given back (vt_back, vt_unback). Any widths; A, X, Y and the flags kept.
vt_open:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        sep     #$20
        .a8
        bit     term_up
        bpl     @ret
        ldx     K_CUR
        lda     a:PR_TERM,x
        cmp     #K_VTS
        bcs     @ret
        cmp     vt_show
        beq     @ret
        pha
        lda     vt_show
        ora     #$80
        sta     vt_back
        pla
        jsr     vt_sw
@ret:   rep     #$30
        ply
        plx
        pla
        plp
        rts

; vt_unback: (2.13, oodos issue 158; video.s's vd_close, under the card's lock, the display given back) the terminal
; shown before VID_OPEN showed the holder's shown again (vt_back), if it is still open. Any widths; A, X, Y and the
; flags kept.
vt_unback:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        sep     #$20
        .a8
        lda     vt_back
        bpl     @ret
        stz     vt_back
        and     #$7F
        jsr     vt_sw
@ret:   rep     #$30
        ply
        plx
        pla
        plp
        rts

; vt_shw: (2.13, oodos issue 158) vt_at the shown terminal. Any widths; A, X, Y and the flags kept.
vt_shw:
        php
        sep     #$20
        .a8
        pha
        lda     vt_show
        sta     vt_at
        pla
        plp
        rts

; k_oncom: (2.13, oodos issue 95) carry set if the caller (K_CUR) is on COM1's terminal. Any widths; A, X and Y kept.
k_oncom:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     K_CUR
        lda     a:PR_TERM,x
        and     #$00FF
        cmp     #T_COM1
        plx
        pla
        bcs     :+
        plp
        clc
        rts
:       plp
        sec
        rts
        .a8

; c_out: A to COM1, (P6b) the queued way or the polled (above). A 8 bits; A and X changed, Y kept.
c_out:
        .a8
        sta     c_b
        jsr     c_canq
        bcc     :+
        jmp     c_put
:       jmp     c_poll

; c_canq: (P6b) carry set if k_putc goes the queued way: the scheduler up, the kernel lock held by a process (K_CUR),
; interrupts on, the serial card's handler registered, and OODOS not leaving. A changed; X and Y kept.
c_canq:
        .a8
        php
        pla
        and     #$04
        bne     @no                    ; interrupts off
        lda     c_leave
        bne     @no
        lda     k_up
        beq     @no
        KHELD                          ; ((oodos issue 251) by this CPU)
        beq     @no
        lda     kb_on
        and     #KB_COM1
        beq     @no
        A16
        lda     K_CUR
        A8
        beq     @no
        sec
        rts
@no:    clc
        rts
        .assert K_LOCKED = $8000, error, "c_canq: the lock's bit in its high byte"

; c_put: (P6b) c_b into COM1's ring, waiting with interrupts on (the handler makes room) while it is full; THR-empty's
; interrupt on. A and X changed.
c_put:
        .a8
@try:   ILOCK   com1
        A16
        lda     c1_head
        sec
        sbc     c1_tail
        cmp     #C1_RING
        bcc     @room
        A8
        IUNLOCK com1
        bra     @try
@room:  .a16
        lda     c1_head
        and     #C1_RING - 1
        tax
        inc     c1_head
        A8
        lda     c_b
        sta     f:c1_rb,x
        lda     c1_ier
        bit     #UART_IER_THRE
        bne     :+
        ora     #UART_IER_THRE         ; (the TL16C552A interrupts at once while THR is empty)
        sta     c1_ier
        sta     f:COM1 + UART_IER
:       IUNLOCK com1
        rts

; c_poll: (P6b) the polled way: with interrupts off, what COM1's ring holds sent (c1_drain), then c_b. A and X
; changed.
c_poll:
        .a8
        ILOCK   com1
        jsr     c1_drain
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_THRE
        beq     :-
        lda     c_b
        sta     f:COM1 + UART_THR
        sta     c1_last
        IUNLOCK com1
        rts

; c1_drain: (P6b) COM1's ring ((2.14) and the debug ring's lines for COM1) sent by polling THRE, interrupts off; then
; its THR-empty interrupt off. A and X changed.
c1_drain:
        .a8
@more:  lda     f:COM1 + UART_LSR
        and     #UART_LSR_THRE
        beq     @more
        jsr     c1_fill
        bcc     @more
        lda     c1_ier
        and     #<~UART_IER_THRE
        sta     c1_ier
        sta     f:COM1 + UART_IER
        rts

; c1_fill: (P6b) THR empty: up to UART_FIFO bytes of COM1's ring into it; (2.14, oodos issue 169) once it is empty,
; the debug ring's lines for COM1 (dr_to), each sent whole once begun (dr_left), so COM1's own lines and the debug
; lines never cut into each other, its CR LF at the front (TERM.BIN's) left out if COM1 is at a line's start already.
; (2.14, oodos issue 182) Before a debug line, DEBUG's setting marker if one waits (ds_left), whole, in a pass of its
; own (THR's FIFO all its), so TERM.BIN may put a new one in its place at any time; c1_last isn't changed by it.
; Carry set: nothing more to send. Interrupts off. A and X changed; Y kept.
c1_fill:
        .a8
        phy
        ldy     #UART_FIFO
@one:   lda     dr_left
        bne     @dbg
        A16
        lda     c1_tail
        cmp     c1_head
        beq     @dnew
        and     #C1_RING - 1
        tax
        inc     c1_tail
        A8
        lda     f:c1_rb,x
@put:   sta     f:COM1 + UART_THR
        sta     c1_last
        dey
        bne     @one
        clc                            ; (more may wait)
        bra     @ret
@dbg:   dec     dr_left
        jsr     dr_byte
        bra     @put
@dnew:  lda     f:ds_left              ; (A16) ((2.14, oodos issue 182) the setting marker first, if one waits)
        bne     @set
        lda     dr_tail                ; a debug line for COM1 begun, if one waits
        cmp     dr_head
        A8
        beq     @none
        lda     dr_to
        cmp     #DBG_COM1
        bne     @none
        jsr     dr_byte                ; its length
        sta     dr_left
        lda     c1_last
        cmp     #$0A
        bne     @one
        A16                            ; at a line's start: its CR LF left out
        lda     dr_tail
        and     #DR_RING - 1
        tax
        A8
        lda     f:dr_rb,x
        cmp     #$0D
        bne     @one
        A16
        inc     dr_tail
        inc     dr_tail
        A8
        dec     dr_left
        dec     dr_left
        bra     @one
@none:  sec
@ret:   ply
        rts
@set:   .a16
        cpy     #UART_FIFO             ; (A16, A its bytes) THR's FIFO all its: sent, last byte of ds_b first
        bne     @more                  ;   (some of COM1's ring's went in this pass: the next)
        tax
        lda     #0
        sta     f:ds_left
        A8
:       lda     f:ds_b - 1,x
        sta     f:COM1 + UART_THR
        dex
        bne     :-
@more:  A8
        clc
        bra     @ret

; dr_byte: (2.14) A the debug ring's next byte, taken. A8 XY16; X changed.
dr_byte:
        .a8
        A16
        lda     dr_tail
        and     #DR_RING - 1
        tax
        inc     dr_tail
        A8
        lda     f:dr_rb,x
        rts

; c1_tx: (P6b) the serial card's handler's (kbd.s's ser_irq), interrupts off: while COM1's ring holds bytes and THR
; is empty, up to UART_FIFO of them into it; the ring empty, THR-empty's interrupt off; the room the console lock's
; holder waits for come, it is woken. IIR is read first, which clears a THR-empty interrupt (so it never holds the
; card's line), then LSR: THR emptying after IIR is either seen in LSR or interrupts again, never lost. A, X and Y
; changed.
c1_tx:
        .a8
        .i16
        lda     f:COM1 + UART_IIR
        lda     c1_ier
        and     #UART_IER_THRE
        beq     @ret
        lda     f:COM1 + UART_LSR
        and     #UART_LSR_THRE
        beq     @ret
        jsr     c1_fill
        bcc     @want                  ; ((2.14) both rings' bytes for COM1 gone: carry set)
        lda     c1_ier
        and     #<~UART_IER_THRE
        sta     c1_ier
        sta     f:COM1 + UART_IER
@want:  A16
        lda     c1_want
        beq     @ret16
        lda     #C1_RING
        clc
        adc     c1_tail
        sec
        sbc     c1_head                ; the free bytes
        cmp     c1_want
        bcc     @ret16
        stz     c1_want
        A8
        lda     #1
        sta     c1_ok
        lda     #WQ_C1TX
        jsr     k_wakeq
@ret16: A8
@ret:   rts

; --- (P6b) group $01's writes: CON_OUT and CON_WRITE (oscall.s's table), by lines --------------------------------
; A, X and Y 16 bits, the kernel's D and data bank, the kernel lock held: as any handler.

; CON_OUT: A's low byte, a line of one character. A 0.
con_out:
        .a16
        .i16
        K_LEADX                        ; ((2.17) the program's streams: its leader's)
        ldy     a:PR_STDOUT,x          ; (P8) to a file?
        beq     :+
        pha                            ; the character, on the kernel stack
        tsc
        inc     a
        phy
        pea     0
        pha
        pea     1
        pea     0
        jsr     cf_put
        plx
        plx
        plx
        plx
        plx
        plx
        bra     @ret
:       jsr     sb_run                 ; (2.10) what the scrollback's keys asked for, done first
        pha                            ; the character, on the kernel stack: the line, in bank 0 (its low byte)
        A8
        jsr     c_canq
        A16
        bcs     :+
        pla
        A8
        jsr     c_tput                 ; (the polled way: (2.13) to its terminal)
        A16
        bra     @ret
:       tsc
        inc     a
        pea     0                      ; its bank
        pha                            ; its address
        pea     1                      ; one character
        pea     0                      ; written
        jsr     cw_run
        pla
        pla
        pla
        pla
        pla
@ret:   lda     #0
        clc
        rts

; CON_WRITE: the 0-ended string at A/Y (up to 65,535 characters; it may cross a bank) to the output stream. A the
; characters written. CON_EWRITE: (P8) the same, to the errors stream.
con_ewrite:
        .a16
        .i16
        pha
        ldx     K_CUR                  ; ((2.17) the program's streams: its leader's; Y the string's bank)
        lda     a:PR_LEAD,x
        tax
        lda     a:PR_STDERR,x
        bra     cw_to
con_write:
        .a16
        .i16
        pha
        ldx     K_CUR                  ; ((2.17) its leader's)
        lda     a:PR_LEAD,x
        tax
        lda     a:PR_STDOUT,x
cw_to:  tax
        pla
        cpx     #0
        beq     @con
        phx                            ; (P8) a file: its handle, the string's bank and address, a string, none written
        tax
        tya
        and     #$00FF
        pha
        phx
        pea     0
        pea     0
        jsr     cf_put
        plx
        plx
        plx
        plx
        plx
        clc
        rts
@con:   jsr     sb_run                 ; (2.10) what the scrollback's keys asked for, done first
        sta     cw_p
        tya
        and     #$00FF
        sta     cw_p + 2
        A8
        jsr     c_canq
        bcs     @lines
        ldy     #0                     ; (the polled way, as 2.0; (2.13) to its terminal)
:       lda     [cw_p],y
        beq     :+
        jsr     c_tput
        iny
        bne     :-
:       A16
        tya
        clc
        rts
@lines: A16
        pei     (cw_p + 2)             ; its bank
        pei     (cw_p)                 ; its address
        pea     0                      ; a string
        pea     0                      ; written
        jsr     cw_run
        plx
        plx
        plx
        plx
        clc
        rts

; CON_CLEAR: (2.8, interface 4) the terminal cleared, its cursor home: (2.13, oodos issue 95) on the screen (scr_cls),
; or COM1's terminal sent ESC [ H ESC [ 2 J, which a terminal takes as home and clear: as a line is written (cw_run,
; its kind $8000), under the terminal's console lock, so it never lands inside another's line. While a program holds
; the display, the screen's cells are cleared, and show when it ends; with the output stream a file, nothing. A 0.
con_clear:
        .a16
        .i16
        K_LEADX                        ; ((2.17) its leader's)
        lda     a:PR_STDOUT,x
        bne     @done                  ; a file can't be cleared
        jsr     sb_run                 ; (2.10) what the scrollback's keys asked for, done first
        A8
        jsr     c_canq
        A16
        bcs     @lines
        A8                             ; (the polled way)
        jsr     k_oncom
        bcs     :+
        jsr     vt_cur                 ; ((2.13, oodos issue 158) the caller's)
        jsr     scr_cls
        bra     @d8
:       ldx     #.loword(s_clear)      ; COM1's
:       lda     f:K_FARRO,x            ; ((2.14) FARRO's)
        beq     @d8
        phx
        jsr     c_out
        plx
        inx
        bra     :-
@d8:    A16
        bra     @done
@lines: pea     ^s_clear               ; its bank
        pea     .loword(s_clear)       ; its address
        pea     $8000                  ; a string, COM1's alone, then the screen cleared
        pea     0                      ; written
        jsr     cw_run
        plx
        plx
        plx
        plx
@done:  lda     #0
        clc
        rts

; cw_run: the console write whose frame is under the return address: 3,s the characters written so far, 5,s 1 for
; one character (CON_OUT's) or 0 for a string, 7,s the line's address, 9,s its bank. Written line by line (above),
; the frame's count kept up. A the characters written (carry clear); Break or a kill while it waited ends it early,
; for os_ret to act on; a guard changed at a wait ends the program as a fault (oscall.s's prog_guard). A16 XY16.
; A, X and Y changed.
cw_run:
        .a16
        .i16
@line:  jsr     cw_scan
        lda     cw_n
        bne     :+
        jmp     @done
:       jsr     cw_lk                  ; (2.13) X the terminal's console lock, A its tag, cw_t the terminal
        ldy     cw_t
        cpy     #T_COM1
        beq     @com1
        jsr     k_sltakei              ; (2.13) a terminal on the screen: no room to wait for
        bcc     :+
        jmp     @stop
:       jsr     cw_scan                ; (again: a wait may have come between)
        jsr     cw_lk
        jsr     cw_copy
        jsr     cw_drop
        jmp     @next
@com1:  A8                             ; ((2.14, oodos issue 96) the far end asked once first, if the line starts
        bit     term_up                ;   a DCS and nothing has asked since the boot: TC_PRE)
        A16
        bpl     :+
        phx
        ldx     #TC_PRE
        jsl     TERM_BASE + OFH_ENTRY + TE_C1
        plx
:       lda     a:SL_OWN,x
        beq     @take
        K_LEADX                        ; held: the foreground's line at once if it fits, without the lock (its holder
        cpx     k_fg + 2 * T_COM1      ;   is asleep for room, or handed it and not yet run: its own line not begun;
                                       ;   (2.17, review R266-6) the caller's program's, its leader: a worker's too)
        bne     @take
        jsr     c1_free
        cmp     cw_n
        bcc     @take
        jsr     cw_copy
        jmp     @next
@take:  jsr     cw_lk
        jsr     k_sltakei
        bcc     @room
        jmp     @stop
@room:  jsr     cw_scan                ; (again: a wait may have come between)
        ILOCK   com1
        jsr     c1_free
        K_LEADX                        ; ((2.17, review R266-6) the caller's program's: its leader)
        cpx     k_fg + 2 * T_COM1
        beq     :+
        sec                            ; a background line: the foreground's share not its
        sbc     #C1_FG
        bcs     :+
        lda     #0
:       cmp     cw_n
        bcs     @fits
        lda     cw_n
        cpx     k_fg + 2 * T_COM1
        beq     :+
        clc
        adc     #C1_FG
:       sta     c1_want
        A8
        stz     c1_ok
        A16
        IUNLOCK com1
        lda     #WQ_C1TX
        ldx     #.loword(c1_ok)
        jsr     k_sleepc
        stz     c1_want
        bcs     @guard
        ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     @room
        jsr     cw_drop                ; an end pending: what is written so far
        bra     @done
@fits:  IUNLOCK com1
        jsr     cw_lk
        jsr     cw_copy
        jsr     cw_drop
@next:  lda     3,s
        clc
        adc     cw_n
        sta     3,s
        A8
:       lda     c_bel                  ; the bells its lines held, now the lock is dropped
        beq     :+
        dec     c_bel
        jsr     snd_bell
        bra     :-
:       A16
        jmp     @line
@stop:  cmp     #0
        beq     @done                  ; an end pending, the lock not taken
        jmp     prog_guard
@guard: jsr     cw_drop
        jmp     prog_guard
@done:  lda     3,s
        clc
        rts

; cf_put: (P8) the console write whose frame is under the return address, as cw_run's, and at 11,s a file's handle: the
; characters to the file. A the characters written (carry clear): fewer than there are if the file took no more (a
; full volume, its card changed), or Break or a kill came, for os_ret to act on. A16 XY16. A, X and Y changed.
;   cw_p and cw_n are filled after the file lock is taken and used up before FSK_STREAM, which may sleep.
cf_put:
        .a16
        .i16
@piece: ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     :+
        jmp     @done
:       jsr     fk_take
        lda     7,s
        clc
        adc     3,s
        sta     cw_p
        lda     9,s
        adc     #0
        and     #$00FF
        sta     cw_p + 2
        lda     5,s
        beq     @str
        eor     3,s                    ; CON_OUT's: 1 until it is written
        sta     cw_n
        bra     @have
@str:   lda     #$FFFF                 ; no more than 65,535 in all, CF_PIECE now,
        sec
        sbc     3,s
        cmp     #CF_PIECE
        bcc     :+
        lda     #CF_PIECE
:       sta     cw_n
        lda     #0                     ;   nor past the bank's end (FSK_STREAM's buffer is in one bank)
        sec
        sbc     cw_p
        beq     @scan
        cmp     cw_n
        bcs     @scan
        sta     cw_n
@scan:  ldy     #0
        A8
:       cpy     cw_n
        bcs     @end
        lda     [cw_p],y
        beq     @end
        iny
        bra     :-
@end:   A16
        sty     cw_n
@have:  lda     cw_n
        beq     @last
        sta     cf_rw + RWB_COUNT
        lda     11,s
        sta     cf_rw + RWB_HANDLE
        lda     cw_p
        sta     cf_rw + RWB_BUF
        lda     cw_p + 2
        sta     cf_rw + RWB_BUF + 2
        ldx     #FSK_STREAM
        jsr     cf_call
        cmp     cf_rw + RWB_COUNT
        php                            ; (Z: the whole piece)
        clc
        adc     4,s
        sta     4,s
        plp
        jsr     fk_drop                ; (the flags kept)
        bne     @done
        jmp     @piece
@last:  jsr     fk_drop
@done:  lda     3,s
        clc
        rts

; cf_call: (P8) X FS_READ's operation or FSK_STREAM, on cf_rw (its handle, buffer and count set): A the bytes moved,
; an error's too. The file lock held. A16 XY16. A, X and Y changed.
cf_call:
        .a16
        .i16
        lda     #RWB_SIZE
        sta     cf_rw + RWB_LEN
        stz     cf_rw + RWB_DONE
        lda     #.loword(cf_rw)
        jsr     ofs_kcall
        lda     cf_rw + RWB_DONE
        rts

; cf_get: (P8) CON_IN from the file whose handle is Y: A its next byte, or $1A (^Z) at its end, or if it can't be read
; (question 20). A16 XY16. A, X and Y changed.
cf_get:
        .a16
        .i16
        jsr     fk_take
        sty     cf_rw + RWB_HANDLE
        lda     #.loword(cf_b)
        sta     cf_rw + RWB_BUF
        lda     #^cf_b
        sta     cf_rw + RWB_BUF + 2
        lda     #1
        sta     cf_rw + RWB_COUNT
        ldx     #FS_READ & $FF
        jsr     cf_call
        cmp     #0
        beq     @eof
        lda     cf_b
        and     #$00FF
        bra     :+
@eof:   lda     #$001A
:       jsr     fk_drop
        clc
        rts

; cw_drop: the console lock dropped: (2.13) the caller's terminal's. A, X and Y kept.
cw_drop:
        .a16
        .i16
        pha
        phx
        jsr     cw_lk
        jsr     k_sldrop
        plx
        pla
        rts

; cw_lk: (2.13, oodos issue 95) the caller's terminal (K_CUR's PR_TERM) in cw_t, X the address of its console lock and
; A its tag (WQ_CON terminal 0's, WQ_CONT + n - 1 terminal n's). A16 XY16. Y kept.
cw_lk:
        .a16
        .i16
        ldx     K_CUR
        lda     a:PR_TERM,x
        and     #$00FF
        sta     cw_t
        asl     a
        asl     a
        adc     #.loword(cl_own)       ; (carry clear: ASL of a small number)
        tax
        lda     cw_t
        beq     :+
        adc     #WQ_CONT - 1           ; (carry clear)
        rts
:       lda     #WQ_CON
        rts
        .assert SL_SIZE = 4, error, "cw_lk: a lock's 4 bytes"

; cw_scan: cw_p the line's start (the write's address and bank, plus what is written: cw_run's frame, 5,s on from
; here), and cw_n its characters: to and including an LF, at most CW_LINE, or to the string's end (CON_OUT's: 1, then
; 0), and no further than 65,535 in all. A16 XY16. A and Y changed; X kept.
cw_scan:
        .a16
        .i16
        lda     9,s
        clc
        adc     5,s
        sta     cw_p
        lda     11,s
        adc     #0
        and     #$00FF
        sta     cw_p + 2
        lda     7,s
        and     #1                     ; (CON_CLEAR's $8000: a string)
        beq     @str
        lda     5,s
        eor     #1                     ; (0 written: 1; then 0)
        and     #1
        sta     cw_n
        rts
@str:   ldy     #0
        A8
@scan:  lda     [cw_p],y
        beq     @end
        iny
        cmp     #$0A
        beq     @end
        cpy     #CW_LINE
        bcc     @scan
@end:   A16
        sty     cw_n
        lda     #$FFFF                 ; (no more than 65,535 in all)
        sec
        sbc     5,s
        cmp     cw_n
        bcs     :+
        sta     cw_n
:       rts

; cw_copy: cw_n characters from cw_p to the writer's terminal (cw_t, cw_lk's). (2.13, oodos issue 95) On the screen:
; their bells counted (c_bel: P6b, rung when the lock is dropped); (2.11, oodos issue 90) the whole line in one call of
; TERM.BIN's (TE_WRITE), then the bytes it flagged (its ESC _ strings: oodos issue 132) to COM1's ring (cw_com); the
; plain console's before TERM.BIN or without it. COM1's: every byte to its ring, the room for them there already: no
; waiting. A16 XY16. A, X and Y changed.
; (2.8) A write whose kind (cw_run's 5,s, here 7,s) has bit 15 is CON_CLEAR's: the screen cleared, or its bytes to
; COM1's terminal.
cw_copy:
        .a16
        .i16
        A8
        stz     c_skip
        lda     cw_t
        cmp     #K_VTS
        bcs     @c1                    ; COM1's: every byte (CON_CLEAR's sequence too)
        sta     vt_at                  ; ((2.13, oodos issue 158) the writer's terminal, for TERM.BIN)
        ldy     #0
@bel:   cpy     cw_n
        bcs     :+
        lda     [cw_p],y
        cmp     #$07
        bne     @nb
        inc     c_bel
@nb:    iny
        bra     @bel
:       lda     8,s                    ; (the kind's high byte)
        bpl     @scr
        jsr     scr_cls
        bra     @ret
@scr:   lda     vd_up                  ; the screen: the line handed to TERM.BIN whole, one call
        and     term_up
        bpl     @plain
        ldx     cw_n
        jsl     TERM_BASE + OFH_ENTRY + TE_WRITE
        lda     #$80                   ; then its ESC _ strings to COM1
        sta     c_skip
@com:   jsr     cw_com
        bra     @ret
@c1:    bit     term_up                ; ((2.14, oodos issue 96) but its sixel strings, if the far end has none:
        bpl     @com                   ;   TERM.BIN's TC_SIXF flags them)
        ldx     #TC_SIXF
        jsl     TERM_BASE + OFH_ENTRY + TE_C1
        bra     @com
@plain: bit     sc_on
        bpl     @ret
        ldy     #0
:       cpy     cw_n
        bcs     @ret
        lda     [cw_p],y
        jsr     scr_putc
        iny
        bra     :-
@ret:   A16
        rts

; cw_com: (2.13, oodos issues 132 and 95) cw_copy's line to COM1's ring: every byte, or with c_skip only those TERM.BIN
; flagged (t_c1x). A8 XY16. A, X and Y changed.
; (2.14, oodos issue 182: a fix to the debug channel) The queued way, with room for the line: its bytes put past the
; ring's head and the head moved once, at the end, so the line is in the ring whole when COM1's handler first sees
; it: c1_fill, which starts a waiting debug line when the ring is empty, never finds it empty part way through the
; line. (A byte at a time, the handler could empty the ring between two bytes and put a debug line there.) Without
; the room (a screen line's ESC _ bytes, whose room isn't kept), or the polled way, a byte at a time as before.
cw_com:
        .a8
        jsr     c_canq
        bcc     @slow
        A16
        jsr     c1_free
        cmp     cw_n
        A8
        bcc     @slow
        A16
        lda     c1_head
        sta     cw_h
        A8
        ldy     #0
@q:     cpy     cw_n
        bcs     @pub
        bit     c_skip
        bpl     :+
        tyx
        lda     f:t_c1x,x
        bpl     @qn
:       A16
        lda     cw_h
        and     #C1_RING - 1
        tax
        inc     cw_h
        A8
        lda     [cw_p],y
        sta     f:c1_rb,x
@qn:    iny
        bra     @q
@pub:   A16                            ; (none put, as for a screen line with no ESC _ string: nothing to do)
        lda     cw_h
        cmp     c1_head
        A8
        beq     @ret
        ILOCK   com1                   ; the line in the ring, whole; THR-empty's interrupt on
        A16
        lda     cw_h
        sta     c1_head
        A8
        lda     c1_ier
        ora     #UART_IER_THRE
        sta     c1_ier
        sta     f:COM1 + UART_IER
        IUNLOCK com1
        rts
@slow:  ldy     #0
@one:   cpy     cw_n
        bcs     @ret
        bit     c_skip
        bpl     :+
        tyx
        lda     f:t_c1x,x
        bpl     @next
:       lda     [cw_p],y
        jsr     c_out
@next:  iny
        bra     @one
@ret:   rts

; c1_free: A COM1's ring's free bytes. A16. X and Y kept.
c1_free:
        .a16
        lda     #C1_RING
        clc
        adc     c1_tail
        sec
        sbc     c1_head
        rts

; k_puts: the string at X, in this bank. A, X and Y kept.
k_puts:
        .a8
        .i16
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

; k_putf: (2.14, oodos issue 171) the string at X, in FARRO's bank (OS_FBANK, kernel.cfg): the kernel's own messages.
; A, X and Y kept.
k_putf:
        .a8
        .i16
        pha
        phx
:       lda     f:K_FARRO,x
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
        cmp     f:tens + 2,x
        bcc     @less
        bne     :+
        lda     k_n32
        cmp     f:tens,x
        bcc     @less
:       lda     k_n32
        sec
        sbc     f:tens,x
        sta     k_n32
        lda     k_n32 + 2
        sbc     f:tens + 2,x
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

; --- the screen: the plain console, and TERM.BIN's entries --------------------------------------------------------
; (2.11, oodos issue 90) Once TERM.BIN is loaded (fs.s's term_load: term_up), the screen is its: k_putc hands it each
; character, cw_copy each line, and CON_CLEAR, CON_FORGET and the scrollback's asking go to it (term.s). The plain
; console, here, draws only what comes before it and a fault's report: printable characters, CR and LF, the screen
; scrolled by VSCROLL; no cursor's cell, backspace, tab or scrollback.

; scr_putc: (the plain console) A on the screen: CR and LF move the cursor; other control characters show nothing. X
; and Y kept.
scr_putc:
        cmp     #$0D
        bne     :+
        stz     sc_col
        rts
:       cmp     #$0A
        beq     scr_lf
        cmp     #' '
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
        cmp     sc_ncol
        bcc     @none
        stz     sc_col                 ; past the last column: on to the next line
        bra     scr_lf
@none:  rts

; scr_lf: (the plain console) the cursor down a line; on the last, the screen scrolled. A, X and Y kept.
scr_lf:
        pha
        inc     sc_row
        lda     sc_row
        cmp     sc_nrow
        bcc     @done
        dec     sc_row                 ; the last row again,
        lda     sc_top
        inc     a
        cmp     sc_nrow
        bcc     :+
        lda     #0
:       sta     sc_top                 ;   the surface's next row at the top,
        jsr     scr_clear_row          ;   the old top row, now the bottom, cleared
        phy
        phx
        A16
        and     #$00FF
        ldx     sc_ch                  ; (2.12) a row is sc_ch lines
        jsr     sc_mul
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
        A8
        plx
        ply
@done:  pla
        rts

; sc_mul: (2.12) A (16 bits) times X, A small (a row: 0-119). A16 XY16; A the product, k_tmp changed, X and Y kept.
sc_mul:
        .a16
        .i16
        phx
        stx     k_tmp
        tax
        lda     #0
:       dex
        bmi     :+
        clc
        adc     k_tmp
        bra     :-
:       plx
        rts
        .a8

; scr_clear: every row cleared, the scroll at 0, the cursor home (video.s's vid_init). A, X and Y kept.
scr_clear:
        pha
        stz     sc_top
        stz     sc_col
        lda     sc_nrow
        dec     a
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
        cpy     sc_pitch
        bcc     :-
        pla
        sta     sc_col
        ply
        pla
        rts

; scr_at: sc_cur at the cursor's cell, the surface's row (sc_top + sc_row) mod sc_nrow, (2.12) sc_pitch bytes a row.
; A, X and Y kept.
scr_at:
        pha
        phx
        lda     sc_top
        clc
        adc     sc_row
        cmp     sc_nrow
        bcc     :+
        sbc     sc_nrow
:       A16
        and     #$00FF
        ldx     sc_pitch
        jsr     sc_mul
        plx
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

; scr_cls: (2.8, CON_CLEAR) the screen cleared, TERM.BIN's (TE_CLS: if the screen is the console's, the rows kept in
; the scrollback, then cleared, the cursor home). Any widths; A, X and Y kept.
scr_cls:
        bit     term_up
        bpl     :+
        jsl     TERM_BASE + OFH_ENTRY + TE_CLS
:       rts

; sb_run: (2.10) what kbd.s's handler asked of the scrollback done, TERM.BIN's (TE_RUN), by a process inside a console
; call. Any widths; A, X, Y and the flags kept.
sb_run:
        php
        bit     term_up
        bpl     :+
        jsr     vt_shw                 ; ((2.13, oodos issue 158) the shown terminal's)
        jsl     TERM_BASE + OFH_ENTRY + TE_RUN
:       plp
        rts

; sb_off: (video.s's VID_OPEN, its registers its own) not looking back, nothing asked: the display it gives back shows
; the console's screen. Any widths; A, X, Y and the flags kept.
sb_off:
        php
        sep     #$20
        .a8
        pha
        sei
        stz     sb_end
        stz     sb_req
        stz     sb_req + 1
        bit     sb_up                  ; (2.11) the view's place, TERM.BIN's: only while it is there
        bpl     :+
        lda     #0
        sta     f:sb_back
        sta     f:sb_back + 1
:       pla
        plp
        rts

; CON_FORGET: (2.10, interface 5) the scrollback emptied, TERM.BIN's (TE_FORGET). A 0.
con_forget:
        .a16
        .i16
        bit     term_up
        bpl     :+
        jsr     vt_cur                 ; ((2.13, oodos issue 158) the caller's terminal's)
        jsl     TERM_BASE + OFH_ENTRY + TE_FORGET
:       lda     #0
        clc
        rts

; kt_: (2.11) the far stubs by which TERM.BIN calls the kernel's routines (term.s's KCALL, which sets the data bank
; the kernel's first): each as the routine itself, RTL for RTS.
kt_dp_hdr:
        jsr     dp_hdr
        rtl
kt_dp_send:
        jsr     dp_send
        rtl
kt_dp_wait:
        jsr     dp_wait
        rtl
kt_vd_use:
        jsr     vd_use
        rtl
kt_vd_do:
        jsr     vd_do
        rtl
kt_vd_alloc:
        jsr     vd_alloc
        rtl
kt_vd_host:
        jsr     vd_host
        rtl
kt_vd_hcmd:                            ; (2.12)
        jsr     vd_hcmd
        rtl
kt_kq_ans:                             ; (2.13, oodos issue 95: group 3's answers)
        jsr     kq_ans
        rtl
kt_putc:                               ; (2.14, oodos issue 169: the debug file's message)
        jsr     k_putc
        rtl
kt_wake:                               ; (2.14) the kernel's thread (OODOS's own record) woken if it waits for a child:
        php                            ;   its sys_start, asleep, for the debug ring's lines for a file. Any widths.
        sei
        rep     #$30
        ldx     #.loword(k_procs)
        jsr     k_wchild
        plp
        rtl

; dbg_h: (2.14, oodos issue 169) group $06, debug: each operation TERM.BIN's (TE_DBG, X the function); without it, as
; with no debug channel: DBG_WRITE filtered out (1), DBG_LEVEL off (0), DBG_CONFIG E_NODEV. A16 XY16, as any handler.
dbg_h:
        .a16
        .i16
        ldx     oc_fn
        bit     term_up
        bpl     @no
        jsl     TERM_BASE + OFH_ENTRY + TE_DBG
        rts
@no:    txa
        and     #$00FF
        cmp     #2
        bcs     :+
        eor     #1
        rts
:       lda     #E_NODEV
        rts
kt_sleepc:                             ; (2.14, oodos issue 159: termc1.s's)
        jsr     k_sleepc
        rtl
kt_sleept:
        jsr     k_sleept
        rtl
kt_c1lk:                               ;   the caller's terminal's console lock, taken (k_sltakei's carry and A)
        jsr     cw_lk
        jsr     k_sltakei
        rtl
kt_cwdrop:
        jsr     cw_drop
        rtl
kt_msread:
        jsr     k_ms_read
        rtl
kt_malloc:
        jsr     mem_alloc
        rtl
kt_mfree:
        jsr     mem_free
        rtl

; --- (2.12, oodos issue 93) the terminal's size, its report, and the cell block ------------------------------------

; CON_SIZE: (interface 6) A/Y the caller's block, CSB_LEN its room (2 at least): the terminal's size, its cell and its
; font (CSB_), as much as fits; CSB_LEN the bytes filled. A 0. Terminal 0's: the screen's (sc_), its font font.s's
; fn_conh; without a video card its cell and font are 0. (2.13, oodos issue 95) COM1's: C1_COLS x C1_ROWS, a VT220's,
; its cell and font 0. (cw_p is a console write's, worked out again after any wait.)
con_size:
        .a16
        .i16
        sta     cw_p
        tya
        and     #$00FF
        sta     cw_p + 2
        lda     [cw_p]
        cmp     #2
        bcs     :+
        lda     #E_BADARG
        sec
        rts
:       cmp     #CSB_SIZE
        bcc     :+
        lda     #CSB_SIZE
:       sta     cz_ans + CSB_LEN
        tay
        stz     cz_ans + CSB_CELLW     ; (and CSB_CELLH)
        stz     cz_ans + CSB_FONT
        stz     cz_ans + CSB_FLAGS     ; ((2.14) the main screen's: (oodos issue 96) sixel images, if it draws them)
        jsr     k_oncom
        bcc     @scr
        lda     #C1_COLS
        sta     cz_ans + CSB_COLS
        lda     #C1_ROWS
        sta     cz_ans + CSB_ROWS
        A8
        bit     term_up                ; ((2.14, oodos issue 159) TERM.BIN's: as last known, or asked first)
        bpl     :+
        ldx     #TC_SIZE
        jsl     TERM_BASE + OFH_ENTRY + TE_C1
        bra     :+
@scr:   A8
        lda     f:x_ok
        and     term_up
        A16
        bpl     @flg
        lda     #CSF_SIXEL
        sta     cz_ans + CSB_FLAGS
@flg:   lda     sc_ncol
        sta     cz_ans + CSB_COLS
        lda     sc_nrow
        sta     cz_ans + CSB_ROWS
        A8
        bit     vd_up
        bpl     :+
        lda     sc_cw
        sta     cz_ans + CSB_CELLW
        lda     sc_ch
        sta     cz_ans + CSB_CELLH
        A16
        lda     fn_conh
        sta     cz_ans + CSB_FONT
        A8
:       dey
        bmi     :+
        lda     cz_ans,y
        sta     [cw_p],y
        bra     :-
:       A16
        lda     #0
        clc
        rts
        .assert CSB_CELLH = CSB_CELLW + 1, error, "con_size: the cell's two bytes"

; CON_CELLS: (interface 6) A/Y the caller's block (CCB_, CCB_SIZE bytes): its rectangle of cells copied to the screen
; (TERM.BIN's TE_CELLS), under the console lock, so it never lands inside another's line. E_BADARG for a shorter
; block; E_UNSUPP if the terminal has no screen to copy to: the output stream a file, no video card or no TERM.BIN, or
; a program holding the display (sc_on). A 0.
; (2.12, oodos issue 94) CON_POINTER (interface 7) the same way, its block CPB_: TERM.BIN's TE_PTR shows the mouse's
; pointer or hides it; E_BADARG for a shorter block or a shape past CPS_BUSY.
; (2.13, oodos issue 140) CON_PTRSHAPE (interface 8) the same way, its block PSB_: TERM.BIN's TE_PSHAPE loads the
; program's arrow, or gives the card's back, and says how it went in h_err (0, E_BADARG, E_UNSUPP on a card without
; its own pointer, E_NOMEM); E_BADARG for a shorter block.
con_pointer:
        .a16
        .i16
        ldx     #$FFFF
        bra     cc_go
con_ptrshape:
        .a16
        .i16
        ldx     #$4000
        bra     cc_go
con_cells:
        .a16
        .i16
        ldx     #0
cc_go:  stx     cc_op
        pha
        tya
        and     #$00FF
        pha
        K_LEADX                        ; ((2.17) its leader's)
        lda     a:PR_STDOUT,x
        bne     @uns
        jsr     k_oncom                ; (2.13, oodos issue 95) COM1's terminal has no cells here, (2.14, oodos issue
        bcc     :+                     ;   159) but CON_CELLS's: TERM.BIN's escape codes for its far end (termc1.s)
        lda     cc_op
        bne     @uns
:
        jsr     sb_run                 ; (what the scrollback's keys asked for, done first)
        jsr     cw_lk                  ; (2.13) the terminal's console lock
        jsr     k_sltakei
        bcs     @stop
        jsr     vt_cur                 ; ((2.13, oodos issue 158) TERM.BIN's for that terminal)
        pla
        sta     cw_p + 2
        pla
        sta     cw_p
        lda     [cw_p]
        bit     cc_op
        bmi     @ptr
        bvs     @shape
        cmp     #CCB_SIZE
        bcc     @bad
        jsr     k_oncom
        bcs     @c1
        jsr     cc_scr
        bpl     @uns2
        jsl     TERM_BASE + OFH_ENTRY + TE_CELLS
        bra     @ok
@ptr:   cmp     #CPB_SIZE
        bcc     @bad
        ldy     #CPB_SHAPE
        lda     [cw_p],y
        cmp     #CPS_BUSY + 1
        bcs     @bad
        jsr     cc_scr
        bpl     @uns2
        jsl     TERM_BASE + OFH_ENTRY + TE_PTR
@ok:    lda     #0
        bra     @drop
@shape: cmp     #PSB_SIZE
        bcc     @bad
        jsr     cc_scr
        bpl     @uns2
        jsl     TERM_BASE + OFH_ENTRY + TE_PSHAPE
        lda     f:h_err
        bra     @drop
@bad:   lda     #E_BADARG
        bra     @drop
@uns2:  lda     #E_UNSUPP
@drop:  jsr     cw_drop
        cmp     #1                     ; (carry: an error)
        rts
@uns:   pla
        pla
        lda     #E_UNSUPP
        sec
        rts
@stop:  plx
        plx
        cmp     #0
        bne     :+
        clc                            ; an end pending, the lock not taken: os_ret ends the program
        rts
:       jmp     prog_guard
@c1:    A8                             ; (2.14) COM1's
        bit     term_up
        A16
        bpl     @uns2
        ldx     #TC_CELLS
        jsl     TERM_BASE + OFH_ENTRY + TE_C1
        lda     f:c1_res
        bpl     @drop
        jsr     cw_drop                ; (a guard changed at a wait)
        jmp     prog_guard

; cc_scr: (con_cells's) N set if the screen is the console's and TERM.BIN is there. A16 in and out; A changed.
cc_scr:
        A8
        lda     sc_on
        and     term_up
        A16
        rts

; cz_note: (2.12, CNM_SIZE) the terminal's size changed: a report due to every process that asked for it (PR_CEV's bit
; 7), and whoever waits for a key woken, to find it. A, X and Y kept.
cz_note:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #.loword(k_procs)
@each:  lda     a:PR_TERM,x            ; ((2.13, oodos issue 95) a terminal on the screen's)
        and     #$00FF
        cmp     #K_VTS
        bcs     :+
        lda     a:PR_CMODE,x
        and     #CNM_SIZE
        beq     :+
        A8
        lda     #$80
        ora     a:PR_CEV,x
        sta     a:PR_CEV,x
        A16
:       txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @each
        sei
        phy                            ; ((2.13, oodos issue 158) every main-screen terminal's)
        ldy     #K_VTS - 1
:       jsr     k_keywakt
        dey
        bpl     :-
        ply
        plx
        pla
        plp
        rts

; cz_byte: (2.12, CNM_SIZE: oscall.s's CON_IN and CON_STATUS) X the foreground's record. With Y not 0: carry set and
; A (8 bits) its size report's next byte, taken, if one is due or under way, else carry clear. With Y 0, only asked:
; carry set if one is. The report is made (cz_make) as its first byte is taken; PR_CEV's bits 3-0 then the next byte's
; place, 0 once the last is taken. A8 XY16; A and Y changed, X kept.
cz_byte:
        .a8
        .i16
        lda     a:PR_CMODE,x
        and     #<CNM_SIZE
        beq     @no
        lda     a:PR_CEV,x
        beq     @no
        cpy     #0
        beq     @yes                   ; (only asked)
        and     #$0F
        bne     @at
        jsr     cz_make                ; the first byte: the report made, the one due taken
        lda     a:PR_CEV,x
        and     #$7F
        sta     a:PR_CEV,x
        lda     #0
@at:    A16
        and     #$00FF
        tay
        A8
        lda     cz_seq,y
        pha
        lda     cz_seq + 1,y           ; the next byte's place, or 0 at the report's end
        beq     :+
        iny
        tya
:       sta     k_tmp
        lda     a:PR_CEV,x
        and     #$80                   ; (another due meanwhile: after this one)
        ora     k_tmp
        sta     a:PR_CEV,x
        pla
@yes:   sec
        rts
@no:    clc
        rts

; cz_make: the size report, ESC [ 8 ; rows ; cols t (xterm's form), into cz_seq, 0-ended. A8 XY16; A and Y changed,
; X kept.
cz_make:
        .a8
        .i16
        phx
        ldy     #0
        ldx     #0
:       lda     f:s_csz,x              ; ESC [ 8 ;
        sta     cz_seq,y
        iny
        inx
        cpx     #4
        bcc     :-
        lda     sc_nrow
        jsr     cz_dec
        lda     #';'
        sta     cz_seq,y
        iny
        lda     sc_ncol
        jsr     cz_dec
        lda     #'t'
        sta     cz_seq,y
        iny
        lda     #0
        sta     cz_seq,y
        plx
        rts

; cz_dec: A (8 bits, 10-255: a size) in decimal into cz_seq at Y, no leading zero; Y past it. A8 XY16; A and X changed.
cz_dec:
        .a8
        ldx     #0
:       cmp     #100
        bcc     :+
        sbc     #100
        inx
        bra     :-
:       pha
        txa
        beq     :+
        ora     #'0'
        sta     cz_seq,y
        iny
:       pla
        ldx     #0
:       cmp     #10
        bcc     :+
        sbc     #10
        inx
        bra     :-
:       pha
        txa
        ora     #'0'
        sta     cz_seq,y
        iny
        pla
        ora     #'0'
        sta     cz_seq,y
        iny
        rts

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_clear:        .byte   $1B, "[H", $1B, "[2J", 0 ; (2.8) CON_CLEAR's, to COM1: home, then clear
s_csz:          .byte   $1B, "[8;"     ; (2.12) the size report's start (cz_make)
tens:           .dword  1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1
TENS_LAST       = * - tens - 4
