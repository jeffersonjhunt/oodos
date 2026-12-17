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
; (P6b: hw/future/p6.md, sections 2 and 3) COM1's output goes through a transmit ring of C1_RING bytes in bank 2
; (FARBSS), emptied by the serial card's handler (kbd.s's ser_irq, ID 6, calling c1_tx) on COM1's THR-empty interrupt,
; which is on only while the ring holds bytes. k_putc has two ways: queued, from a process inside the kernel (the
; scheduler up, the kernel lock held, interrupts on, the handler registered): the byte into the ring, waiting there
; with interrupts on for room if it is full, which only the kernel's own messages ever do (a console write reserves
; its line's room first); polled, everywhere else (the boot, a fault's report, the leaving to the ROM, a caller with
; interrupts off): what the ring holds sent first by polling THRE with interrupts off, then the byte, so the order
; is kept whichever way a byte went. The screen is written as each byte goes, so it shows the same order.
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
ATTR_CUR        = $70                  ; (2.8) the cursor's cell: the colours swapped
ROWS            = 30
COLS            = 80
PITCH           = COLS * 2             ; a row's bytes: a character and its attribute a cell
ATTR_BAR        = $31                  ; the bar's colours: black on cyan, by layer 1's PALOFS 1 (video.s's palette's
ATTR_KEY        = $34                  ;   second slice: 1 black, 3 cyan, 4 red), the keys red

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
cw_p:           .res    4              ; (P6b) a console write's line (+3 0)
sb_bar:         .res    3              ; (2.10) the bar's cells, layer 1's top row, at their aperture address

        .bss
c1_head:        .res    2              ; (P6b) COM1's ring: bytes put, counting up (the main line's)
c1_tail:        .res    2              ;   bytes sent to THR (the handler's; the polled path's with interrupts off)
c1_ier:         .res    1              ;   COM1's IER as last written (kbd.s's receive bit, the ring's THR-empty bit)
c1_ok:          .res    1              ;   1: the room c1_want asked for came (k_sleepc's condition)
c1_want:        .res    2              ;   the free bytes the console lock's holder waits for, 0 none
cl_own:         .res    2              ; (P6b) the console lock (SL_OWN): a sleep lock, WQ_CON
cl_n:           .res    2              ;   (SL_N)
c_b:            .res    1              ; k_putc's byte for COM1
c_inl:          .res    1              ; bit 7: a console write's line being copied: a BEL is counted, not rung
c_bel:          .res    1              ;   the bells counted, rung once the lock is dropped
c_leave:        .res    1              ; not 0: OODOS is leaving for the ROM (oscall.s's k_leave, k_reboot): polled
c_noscr:        .res    1              ; (2.8) bit 7: k_putc's bytes to COM1 alone (CON_CLEAR's sequence)
cw_n:           .res    2              ; a console write's line: its characters (worked out again after each wait)
cf_rw:          .res    RWB_SIZE       ; (P8) a stream's FS_READ's or FSK_STREAM's block, and
cf_b:           .res    1              ;   the byte read: under the file lock
        .assert cl_n = cl_own + SL_N && SL_SIZE = 4, error, "cl_own: a sleep lock's layout"
sb_up:          .res    1              ; (2.10) bit 7: the scrollback's handles made (sb_init)
sb_head:        .res    2              ;   the ring's next row, 0 to SB_ROWS - 1
sb_n:           .res    2              ;   the lines kept, 0 to SB_ROWS
sb_back:        .res    2              ;   the lines the view is back from the screen, 0 at the end (the screen shown)
sb_new:         .res    1              ;   bit 7: lines came below while looking back
sb_req:         .res    2              ;   kbd.s's: the lines asked for, back (+) or forward (-), not yet done
sb_end:         .res    1              ;   kbd.s's: bit 7, the end asked for (Esc, or another key)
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

        .segment "FARBSS": far
c1_rb:          .res    C1_RING        ; (P6b) COM1's transmit ring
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
        rts

; --- printing ------------------------------------------------------------------------------------------------------
; k_putc: A to COM1 and, once it is up, the screen; BEL rings the sound card's bell (S12c; P6b: counted instead in a
; console write's line, rung when its lock is dropped). (P6b) COM1 the queued way or the polled (above). A 8 bits; A,
; X and Y kept.
k_putc:
        pha
        phx
        sta     c_b
        jsr     c_canq
        bcc     @poll
        jsr     c_put
        bra     @bel
@poll:  jsr     c_poll
@bel:   lda     3,s
        cmp     #$07                   ; (S12c) BEL: the sound card's bell too, as 1.x's (sound.s)
        bne     @scr
        bit     c_inl
        bpl     :+
        inc     c_bel                  ; (P6b) in a line: rung after it
        bra     @scr
:       jsr     snd_bell
@scr:   bit     sc_on
        bpl     :+
        bit     c_noscr
        bmi     :+
        jsr     scr_hide               ; (2.8) the cursor's cell moves with it
        lda     3,s
        jsr     scr_putc
        jsr     scr_show
:       plx
        pla
        rts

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
        lda     k_lock + 1             ; (K_LOCKED's bit)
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
        IUNLOCK com1
        rts

; c1_drain: (P6b) COM1's ring sent by polling THRE, interrupts off; then its THR-empty interrupt off. A and X changed.
c1_drain:
        .a8
@more:  A16
        lda     c1_tail
        cmp     c1_head
        A8
        beq     @off
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_THRE
        beq     :-
        jsr     c1_fill
        bra     @more
@off:   lda     c1_ier
        and     #<~UART_IER_THRE
        sta     c1_ier
        sta     f:COM1 + UART_IER
        rts

; c1_fill: (P6b) THR empty: up to UART_FIFO bytes of COM1's ring into it. Interrupts off. A and X changed; Y kept.
c1_fill:
        .a8
        phy
        ldy     #UART_FIFO
@one:   A16
        lda     c1_tail
        cmp     c1_head
        beq     @done
        and     #C1_RING - 1
        tax
        inc     c1_tail
        A8
        lda     f:c1_rb,x
        sta     f:COM1 + UART_THR
        dey
        bne     @one
@done:  A8
        ply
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
        A16
        lda     c1_tail
        cmp     c1_head
        A8
        bne     @want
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
        ldx     K_CUR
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
        jsr     k_putc                 ; (the polled way)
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
        ldx     K_CUR
        lda     a:PR_STDERR,x
        bra     cw_to
con_write:
        .a16
        .i16
        pha
        ldx     K_CUR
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
        ldy     #0                     ; (the polled way, as 2.0)
:       lda     [cw_p],y
        beq     :+
        jsr     k_putc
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

; CON_CLEAR: (2.8, interface 4) the screen cleared, its cursor home, and COM1 sent ESC [ H ESC [ 2 J, which a
; terminal takes as home and clear: as a line is written (cw_run, its kind $8000: the sequence to COM1 alone, then
; scr_cls, under the console lock), so it never lands inside another's line. While a program holds the display only
; COM1's terminal is cleared (the screen isn't the console's: sc_on); with the output stream a file, nothing. A 0.
con_clear:
        .a16
        .i16
        ldx     K_CUR
        lda     a:PR_STDOUT,x
        bne     @done                  ; a file can't be cleared
        jsr     sb_run                 ; (2.10) what the scrollback's keys asked for, done first
        A8
        jsr     c_canq
        A16
        bcs     @lines
        A8                             ; (the polled way)
        lda     #$80
        sta     c_noscr
        ldx     #.loword(s_clear)
        jsr     k_puts
        stz     c_noscr
        jsr     scr_cls
        A16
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
:       lda     cl_own
        beq     @take
        ldx     K_CUR                  ; held: the foreground's line at once if it fits, without the lock (its holder
        cpx     k_fg                   ;   is asleep for room, or handed it and not yet run: its own line not begun)
        bne     @take
        jsr     c1_free
        cmp     cw_n
        bcc     @take
        jsr     cw_copy
        bra     @next
@take:  ldx     #.loword(cl_own)
        lda     #WQ_CON
        jsr     k_sltakei
        bcs     @stop
@room:  jsr     cw_scan                ; (again: a wait may have come between)
        ILOCK   com1
        jsr     c1_free
        ldx     K_CUR
        cpx     k_fg
        beq     :+
        sec                            ; a background line: the foreground's share not its
        sbc     #C1_FG
        bcs     :+
        lda     #0
:       cmp     cw_n
        bcs     @fits
        lda     cw_n
        cpx     k_fg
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

; cw_drop: the console lock dropped. A, X and Y kept.
cw_drop:
        .a16
        .i16
        pha
        phx
        ldx     #.loword(cl_own)
        lda     #WQ_CON
        jsr     k_sldrop
        plx
        pla
        rts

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

; cw_copy: cw_n characters from cw_p to COM1's ring and the screen (k_putc), the room for them there already: no
; waiting. A16 XY16. A and Y changed.
; (2.8) A write whose kind (cw_run's 5,s, here 7,s) has bit 15 is CON_CLEAR's: its bytes to COM1 alone, then the
; screen cleared.
cw_copy:
        .a16
        .i16
        A8
        lda     #$80
        sta     c_inl
        lda     8,s                    ; (the kind's high byte)
        and     #$80
        sta     c_noscr
        ldy     #0
:       cpy     cw_n
        bcs     :+
        lda     [cw_p],y
        jsr     k_putc
        iny
        bra     :-
:       stz     c_inl
        bit     c_noscr
        bpl     :+
        stz     c_noscr
        jsr     scr_cls
:       A16
        rts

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
        jsr     scr_show               ; (2.8)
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

; --- (2.10) the scrollback ------------------------------------------------------------------------------------------
; (The head of this file says how it works.) The lines kept are numbered from the oldest, 0 to sb_n - 1, in the ring
; from row sb_head - sb_n (mod SB_ROWS); the screen's rows follow them, sb_n to sb_n + 29. Looking back sb_back lines,
; the view's top row is line sb_n - sb_back.

; sb_run: what kbd.s's handler asked of the scrollback done (sb_req, sb_end), by a process inside a console call: the
; end first, then the lines back or forward, sb_back kept from 0 to sb_n. A move that needs the card while it is
; another's is left asked for, for the next call. Nothing asked while the screen isn't the console's. Any widths; A, X,
; Y and the flags kept.
sb_run:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        A8
        lda     sb_req
        ora     sb_req + 1
        ora     sb_end
        bne     :+
        jmp     @ret
:       lda     sb_up
        and     sc_on
        bmi     @take
        jmp     @drop                  ; (no scrollback, or the screen isn't the console's)
@take:  php                            ; what was asked, taken with the handler held off
        sei
        lda     sb_end
        stz     sb_end
        A16
        ldx     sb_req
        stz     sb_req
        A8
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
        adc     sb_req
        sta     sb_req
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
        stz     sb_end
        stz     sb_req
        stz     sb_req + 1
        plp
@ret:   A16
        ply
        plx
        pla
        plp
        rts

; sb_off: (video.s's VID_OPEN, its registers its own) not looking back, nothing asked: the display it gives back shows
; the console's screen. Any widths; A, X, Y and the flags kept.
sb_off:
        php
        sep     #$20
        .a8
        sei
        stz     sb_end
        stz     sb_req
        stz     sb_req + 1
        stz     sb_new
        stz     sb_back
        stz     sb_back + 1
        plp
        rts

; CON_FORGET: (2.10, interface 5) the scrollback emptied: back at the end if looking back, and every line kept
; forgotten (the shell's CLEAR and ^L). A 0.
con_forget:
        .a16
        .i16
        A8
        php
        sei
        stz     sb_end
        stz     sb_req
        stz     sb_req + 1
        plp
        A16
        lda     sb_back
        beq     :+
        jsr     sb_live
:       stz     sb_n
        stz     sb_head
        lda     #0
        clc
        rts

; sb_can: carry clear if the console may use the video card now: its scrollback up, the screen the console's, and the
; card's lock free (no call of the video group under way, so nothing waits in its ring). Any widths; A changed.
sb_can:
        php
        sep     #$20
        .a8
        bit     sb_up
        bpl     @no
        bit     sc_on
        bpl     @no
        lda     vd_lk + SL_OWN
        ora     vd_lk + SL_OWN + 1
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
        lda     dp_kind
        sta     sb_sv + 3
        lda     dp_wq
        sta     sb_sv + 4
        lda     k_t0
        sta     sb_sv + 5
        lda     k_t0 + 1
        sta     sb_sv + 6
        lda     #$80
        sta     dp_nosl
        stz     sb_k
        stz     sb_bad
        jsr     vd_use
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
        sta     dp_kind
        lda     sb_sv + 4
        sta     dp_wq
        lda     sb_sv + 5
        sta     k_t0
        lda     sb_sv + 6
        sta     k_t0 + 1
        stz     dp_nosl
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
        sta     dp_cmd + DP_CR_ARGS    ; +0-1 the source,
        lda     sb_sr
        jsr     sb_mul
        lda     sb_t
        sta     dp_cmd + DP_CR_ARGS + 2 ; +2-5 its offset,
        lda     sb_t + 2
        sta     dp_cmd + DP_CR_ARGS + 4
        lda     sb_dh
        sta     dp_cmd + DP_CR_ARGS + 6 ; +6-7 the destination,
        lda     sb_dr
        jsr     sb_mul
        lda     sb_t
        sta     dp_cmd + DP_CR_ARGS + 8 ; +8-11 its offset,
        lda     sb_t + 2
        sta     dp_cmd + DP_CR_ARGS + 10
        lda     sb_nr
        jsr     sb_mul
        lda     sb_t
        sta     dp_cmd + DP_CR_ARGS + 12 ; +12-15 the bytes
        lda     sb_t + 2
        sta     dp_cmd + DP_CR_ARGS + 14
        A8
        phy
        lda     #DP_MEM_COPY
        ldx     #16
        jsr     dp_hdr
        jsr     dp_send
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
        A8
        ldx     #K_H_TEXT
        stx     dp_cmd + DP_CR_ARGS
        lda     #DP_MEM_HOST
        ldx     #2
        jsr     dp_hdr
        jsr     dp_send
        inc     sb_k
@wait:  lda     #DP_EV_REPLY
        jsr     dp_wait
        bcc     :+
        lda     #$80
        sta     sb_bad
:       dec     sb_k
        bne     @wait
        bcs     :+                     ; (MEM_HOST's carry)
        ldx     #2
@addr:  lda     dp_ev + DP_ER_DATA,x
        sta     sc_cells,x
        dex
        bpl     @addr
:       bit     sb_bad
        bmi     :+
        A16
        clc
        rts
        .a8
:       stz     sb_up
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
        lda     fn_conh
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

        .rodata
s_clear:        .byte   $1B, "[H", $1B, "[2J", 0 ; (2.8) CON_CLEAR's, to COM1: home, then clear
tens:           .dword  1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1
TENS_LAST       = * - tens - 4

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
