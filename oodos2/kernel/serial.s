; serial.s: group $14, serial (stage S12a: hw/future/s12a-devices.md): COM2, the serial card's second UART, for a
; program to own. COM1 is the console's (kbd.s, console.s): SIO_OPEN refuses it (PROPOSED, P8).
;
; Receive is by COM2's interrupt, on the serial card's handler (kbd.s's ser_irq, ID 6, which calls sio_irq), into a
; ring of SIO_BUFFER bytes in the kernel's bank, as COM1's keys go into the console's queue: the handler puts, the
; main line takes, so_rh and so_rt counting up. A full ring leaves the rest in the UART's FIFO with COM2's receive
; interrupt off (so_held) and, with RTS/CTS flow control, RTS dropped; the first read turns both on again. The
; UART's line errors (overrun, parity, framing, break) are gathered in so_err as the bytes are read, for SIO_STATUS.
; (P6b: hw/future/p6.md, sections 2 and 4) Send is through a transmit ring of SO_RING bytes in bank 2 (FARBSS), so_th
; and so_tt counting up: SIO_WRITE puts, the handler (so_tx) takes, up to the FIFO's 16 bytes each time COM2's
; THR-empty interrupt comes, and with flow control only while CTS is asserted; held off, THR-empty's interrupt is off
; and the modem-status interrupt on, so CTS's return starts it again. SIO_WRITE returns once every byte is in the
; ring, sleeping in place for room (WQ_SIOTX) when it is full, its count on its kernel stack and its block checked
; again from the caller's A and Y after each wait. SIO_CONFIG and SIO_CLOSE first wait, interruptibly, until the ring
; and the transmitter are empty; a program's end (sio_end) waits the same way, but uninterruptibly, giving up after
; 1 s with nothing sent (CTS held off for ever) and dropping the rest. SIO_READ with SRF_WAIT sleeps on WQ_SIORX
; (sio_rx wakes it) and starts again. A wait ends the program on Break, as CON_IN's does.
;
; The open saves COM2's format and divisor and its modem lines, and sets 9,600 baud, 8-N-1, no flow control, the
; FIFOs on and emptied, DTR and RTS asserted, and the receive interrupt (with OUT2) on (PROPOSED, P9). The close, or
; the owner's end (sio_end, from dev_end), turns the interrupt off, empties the FIFOs and puts the format, divisor
; and modem lines back.

        .include "kernel.inc"
        .macpack longbranch

        .bss
so_own:         .res    1              ; COM2's owner's process ID, 0 for none
so_flow:        .res    1              ; bit 7: RTS/CTS flow control
so_held:        .res    1              ; bit 7: the ring was full: COM2's receive interrupt off (and RTS dropped)
so_err:         .res    1              ; line errors since the last SIO_STATUS: LSR's OE, PE, FE, BI
so_rb:          .res    SIO_BUFFER     ; the bytes received
so_rh:          .res    1              ; bytes put, counting up
so_rt:          .res    1              ; bytes taken
so_lcr:         .res    1              ; saved at the open: LCR,
so_dll:         .res    1              ;   the divisor,
so_dlm:         .res    1
so_mcr:         .res    1              ;   MCR
so_n:           .res    2              ; a count
so_t:           .res    2              ; SIO_CONFIG: the rate's low word; (P6b) SIO_WRITE: a piece's bytes left,
so_k:           .res    2              ;   and its bytes
so_blk:         .res    SSB_SIZE       ; SIO_STATUS's block, made here and copied
so_th:          .res    2              ; (P6b) the transmit ring: bytes put (SIO_WRITE's),
so_tt:          .res    2              ;   bytes sent to THR (the handler's)
so_ier:         .res    1              ;   COM2's IER as last written: receive, THR-empty, modem status
so_ok:          .res    1              ;   1: the room so_want asked for came (k_sleepc's condition)
so_want:        .res    2              ;   the free bytes a writer or a drain waits for, 0 none
so_rxf:         .res    1              ;   1: a byte came since SIO_READ found the ring empty (os_waitc's condition)

        .segment "FARBSS": far
so_tb:          .res    SO_RING        ; (P6b) COM2's transmit ring
        .assert (SO_RING & (SO_RING - 1)) = 0, error, "so_tb: a power of 2"
        .bss
        .assert SIO_BUFFER <= 128 && (SIO_BUFFER & (SIO_BUFFER - 1)) = 0, error, "SIO_BUFFER: a power of 2, 128 at most"

        .code

; --- the handler's side (interrupts off; any D) ------------------------------------------------------------------
; sio_irq: (ser_irq, the serial card's handler) COM2's bytes into the ring, and (P6b) its transmit ring's into THR,
; when a program holds it. A, X and Y changed.
sio_irq:
        .a8
        .i16
        lda     so_own
        beq     sio_done
        jsr     sio_rx
        jmp     so_tx

; sio_rx: every byte COM2's FIFO holds into the ring while it has room, its line errors gathered. Full: the rest stay
; in the FIFO, COM2's receive interrupt off (and RTS dropped, with flow control). Interrupts off. A, X changed.
sio_rx:
        .a8
        .i16
        lda     so_rh
        pha                            ; (P6b) the count before, to see whether any came
        jsr     @next
        pla
        cmp     so_rh
        beq     sio_done
        lda     #1                     ; (P6b) a reader asleep for a byte woken (SIO_READ's SRF_WAIT)
        sta     so_rxf
        lda     #WQ_SIORX
        jmp     k_wakeq
@next:  lda     so_rh
        sec
        sbc     so_rt
        cmp     #SIO_BUFFER
        bcs     @full
        lda     f:COM2 + UART_LSR
        pha
        and     #UART_LSR_ERR
        tsb     so_err
        pla
        and     #UART_LSR_DR
        beq     sio_done
        A16
        lda     so_rh
        and     #SIO_BUFFER - 1
        tax
        A8
        lda     f:COM2 + UART_RBR
        sta     so_rb,x
        inc     so_rh                  ; put after the byte is in its slot
        bra     @next
@full:  lda     so_ier                 ; (P6b: the transmit ring's bits kept)
        and     #<~UART_IER_DATA
        sta     so_ier
        sta     f:COM2 + UART_IER
        lda     #$80
        sta     so_held
        bit     so_flow
        bpl     sio_done
        lda     f:COM2 + UART_MCR
        and     #<~UART_MCR_RTS
        sta     f:COM2 + UART_MCR
sio_done:
        rts

; sio_poll: sio_rx with interrupts held off, from the main line. A, X changed.
sio_poll:
        .a8
        .i16
        ILOCK   serial
        jsr     sio_rx
        IUNLOCK serial
        rts

; sio_resume: the ring has room again: if it was full, COM2's receive interrupt back on (and RTS, with flow
; control). A changed.
sio_resume:
        .a8
        .i16
        bit     so_held
        bpl     @ret
        ILOCK   serial
        stz     so_held
        lda     so_ier                 ; (P6b: the transmit ring's bits kept)
        ora     #UART_IER_DATA
        sta     so_ier
        sta     f:COM2 + UART_IER
        bit     so_flow
        bpl     :+
        lda     f:COM2 + UART_MCR
        ora     #UART_MCR_RTS
        sta     f:COM2 + UART_MCR
:       IUNLOCK serial
@ret:   rts

; sio_release: COM2 given back: its interrupt off, the FIFOs emptied, its format, divisor and modem lines as the
; open found them, no owner. Interrupts off. A changed.
sio_release:
        .a8
        .i16
        lda     #0
        sta     so_ier
        sta     f:COM2 + UART_IER
        A16
        lda     so_th                  ; (P6b) what the transmit ring still holds dropped (an end that gave up)
        sta     so_tt
        stz     so_want
        A8
        lda     #UART_FCR_ON | UART_FCR_RXRST | UART_FCR_TXRST
        sta     f:COM2 + UART_FCR
        lda     #UART_LCR_DLAB
        sta     f:COM2 + UART_LCR
        lda     so_dll
        sta     f:COM2 + UART_DLL
        lda     so_dlm
        sta     f:COM2 + UART_DLM
        lda     so_lcr
        sta     f:COM2 + UART_LCR
        lda     so_mcr
        sta     f:COM2 + UART_MCR
        stz     so_held
        stz     so_flow
        lda     so_rh
        sta     so_rt
        stz     so_own
        rts

; kt_srel: (2.14, oodos issue 169) sio_release for TERM.BIN, by JSL: COM2 given back by the debug channel. A8 XY16;
; A changed.
kt_srel:
        php
        sei
        jsr     sio_release
        plp
        rtl

; sio_end: (dev_end) A (8 bits) the ID of a program that has ended: COM2 given back if it held it, (P6b) once what
; its transmit ring holds has gone (so_drain, giving up after 1 s with nothing sent). A, X, Y changed.
sio_end:
        .a8
        .i16
        cmp     so_own
        bne     :+
        A16
        ldy     #1
        jsr     so_drain
        A8
        ILOCK   serial
        jsr     sio_release
        IUNLOCK serial
:       rts

; so_tx: (P6b) the handler's side of the transmit ring, interrupts off: with bytes waiting, (under flow control, CTS
; read: held off, THR-empty's interrupt off and the modem status's on, for CTS's return) up to UART_FIFO of them into
; THR while it is empty; the ring empty, both interrupts off; the room a writer or a drain waits for come, it is woken.
; IIR is read first, which clears a THR-empty interrupt, then LSR: THR emptying after IIR is either seen in LSR or
; interrupts again, never lost. A, X and Y changed.
so_tx:
        .a8
        .i16
        lda     f:COM2 + UART_IIR
        lda     so_ier
        and     #UART_IER_THRE | UART_IER_MODEM
        jeq     @ret
        A16
        lda     so_th
        cmp     so_tt
        A8
        beq     @off
        bit     so_flow
        bpl     @go
        lda     f:COM2 + UART_MSR      ; (clears the modem-status interrupt)
        and     #UART_MSR_CTS
        bne     @go
        lda     so_ier                 ; held off: CTS's return interrupts
        and     #<~UART_IER_THRE
        ora     #UART_IER_MODEM
        bra     @ier
@go:    lda     f:COM2 + UART_LSR
        and     #UART_LSR_THRE
        beq     @on
        ldy     #UART_FIFO
@one:   A16
        lda     so_tt
        cmp     so_th
        beq     @empty
        and     #SO_RING - 1
        tax
        inc     so_tt
        A8
        lda     f:so_tb,x
        sta     f:COM2 + UART_THR
        dey
        bne     @one
@on:    lda     so_ier                 ; more to come: THR-empty's interrupt on (with flow control, the modem
        ora     #UART_IER_THRE         ;   status's too, for CTS's fall)
        and     #<~UART_IER_MODEM
        bit     so_flow
        bpl     @ier
        ora     #UART_IER_MODEM
        bra     @ier
@empty: A8
@off:   lda     so_ier
        and     #<~(UART_IER_THRE | UART_IER_MODEM)
@ier:   sta     so_ier
        sta     f:COM2 + UART_IER
@want:  A16
        lda     so_want
        beq     @ret16
        jsr     so_free
        cmp     so_want
        bcc     @ret16
        stz     so_want
        A8
        lda     #1
        sta     so_ok
        lda     #WQ_SIOTX
        jsr     k_wakeq
@ret16: A8
@ret:   rts

; so_free: (P6b) A the transmit ring's free bytes. A16. X and Y kept.
so_free:
        .a16
        lda     #SO_RING
        clc
        adc     so_tt
        sec
        sbc     so_th
        rts

; so_kick: (P6b) bytes put in the transmit ring: THR-empty's interrupt on (and, with flow control, the modem
; status's), so the handler sends them, or waits for CTS. The serial lock held. A changed.
so_kick:
        .a8
        lda     so_ier
        ora     #UART_IER_THRE
        bit     so_flow
        bpl     :+
        ora     #UART_IER_MODEM
:       sta     so_ier
        sta     f:COM2 + UART_IER
        rts

; so_drain: (P6b) COM2's transmit ring and its transmitter empty, waited for: Y 0 interruptibly (SIO_CONFIG,
; SIO_CLOSE), carry set if cut short by an end pending; Y 1 for a program's end, uninterruptibly, giving up (the rest
; left for sio_release to drop) after 1 s with nothing sent, or once the ring is empty, after 1 s more for the
; transmitter. A16 XY16, the kernel lock held. A, X and Y changed.
so_drain:
        .a16
        .i16
        phy                            ; 5,s: the end's (1) or not
        pea     100                    ; 3,s: ticks left for the transmitter, at the end
        lda     so_tt
        pha                            ; 1,s: the ring's progress
@loop:  ILOCK   serial
        lda     so_th
        cmp     so_tt
        beq     @ring0
        lda     #SO_RING               ; woken once it has all gone
        sta     so_want
        A8
        stz     so_ok
        A16
        IUNLOCK serial
        lda     5,s
        bne     @end
        lda     #WQ_SIOTX
        ldx     #.loword(so_ok)
        jsr     k_sleepc
        bcs     @guard
        bra     @look
@end:   lda     #1000
        jsr     k_dlin
        lda     #WQ_SIOTX
        ldx     #.loword(so_ok)
        jsr     k_sleepio
        lda     so_tt                  ; nothing sent in the second: given up
        cmp     1,s
        beq     @done
        sta     1,s
        bra     @loop
@look:  stz     so_want
        ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        bne     @cut
        bra     @loop
@ring0: IUNLOCK serial
        A8
        lda     f:COM2 + UART_LSR
        A16
        and     #UART_LSR_TEMT
        bne     @done
        lda     #OS_TICK_MS            ; the FIFO's last bytes going: a tick at a time
        jsr     k_dlin
        lda     5,s
        bne     @tend
        lda     #WQ_TIME
        jsr     k_sleept
        bcs     @guard
        bra     @look
@tend:  lda     3,s
        dec     a
        sta     3,s
        beq     @done
        lda     #WQ_TIME
        ldx     #0
        jsr     k_sleepio
        jmp     @loop
@done:  stz     so_want
        pla
        pla
        pla
        clc
        rts
@cut:   stz     so_want
        pla
        pla
        pla
        sec
        rts
@guard: stz     so_want                ; the caller's guard changed at the wait: a fault (prog_end's stack afresh)
        jmp     prog_guard

; --- the calls (A, X and Y 16 bits, the kernel's D and data bank) -------------------------------------------------

; so_port: A a port: carry clear if it is COM2 and the caller holds it; else carry set and A the error: E_BUSY for
; COM1 (the console's) or COM2 held by another, E_NOTFOUND for COM2 not open, E_BADARG for any other number.
so_port:
        .a16
        .i16
        cmp     #SIO_COM2
        beq     :+
        cmp     #SIO_COM1
        bne     so_bad
        lda     #E_BUSY
        sec
        rts
:       ldx     #.loword(so_own)
        jmp     dv_mine
so_bad: lda     #E_BADARG
        sec
        rts

; SIO_OPEN: A the port (SIO_COM2). A 0.
sio_open:
        .a16
        .i16
        cmp     #SIO_COM2
        beq     :+
        cmp     #SIO_COM1
        bne     so_bad
        lda     #E_BUSY                ; the console's
        sec
        rts
:       A8
        lda     f:SER_ID
        CARD_AT_LEAST SER_ID_V1        ; (2.1) revision 1 or later
        A16
        bcc     :+
        lda     #E_NODEV
        sec
        rts
:       ldx     #.loword(so_own)
        jsr     dv_claim
        bcs     @ret
        ILOCK   serial
        A8
        lda     f:COM2 + UART_LCR
        sta     so_lcr
        ora     #UART_LCR_DLAB
        sta     f:COM2 + UART_LCR
        lda     f:COM2 + UART_DLL
        sta     so_dll
        lda     f:COM2 + UART_DLM
        sta     so_dlm
        lda     f:COM2 + UART_MCR
        sta     so_mcr
        lda     #UART_LCR_DLAB         ; 9,600 baud, 8-N-1
        sta     f:COM2 + UART_LCR
        lda     #<SO_DIV9600
        sta     f:COM2 + UART_DLL
        lda     #>SO_DIV9600
        sta     f:COM2 + UART_DLM
        lda     #UART_LCR_8N1
        sta     f:COM2 + UART_LCR
        lda     #UART_FCR_ON | UART_FCR_RXRST | UART_FCR_TXRST
        sta     f:COM2 + UART_FCR
        lda     #UART_MCR_DTR | UART_MCR_RTS | UART_MCR_OUT2
        sta     f:COM2 + UART_MCR
        stz     so_flow
        stz     so_held
        stz     so_err
        lda     so_rh
        sta     so_rt
        A16
        lda     so_th                  ; (P6b) the transmit ring empty
        sta     so_tt
        stz     so_want
        A8
        lda     #UART_IER_DATA
        sta     so_ier
        sta     f:COM2 + UART_IER
        IUNLOCK serial
        A16
        lda     #0
        clc
@ret:   rts
SO_DIV9600      = 12                   ; 1,843,200 / 16 / 9,600

; SIO_CLOSE: A the port. A 0.
sio_close:
        .a16
        .i16
        jsr     so_port
        bcs     :+
        ldy     #0                     ; (P6b) what was written sent first; Break meanwhile: the end's to give back
        jsr     so_drain
        bcs     @cut
        ILOCK   serial
        A8
        jsr     sio_release
        IUNLOCK serial
        A16
@cut:   lda     #0
        clc
:       rts

; SIO_CONFIG: A/Y a block (SCB_): the port's speed, format and flow control, each checked first (nothing set if one is
; out of range). A 0.
sio_config:
        .a16
        .i16
        ldx     #SCB_SIZE              ; (P6b) the port, and what was written sent before anything changes
        jsr     dv_block
        bcs     @r0
        ldy     #SCB_PORT
        lda     [dv_p],y
        jsr     so_port
        bcs     @r0
        ldy     #0
        jsr     so_drain
        bcc     :+
        lda     #0                     ; (an end pending: nothing set; os_ret ends it)
        clc
@r0:    rts
:       lda     5,s                    ; the block again from the caller's A and Y: the wait let other calls run
        tay
        lda     7,s
        ldx     #SCB_SIZE
        jsr     dv_block
        jcs     @ret
        ldy     #SCB_PORT
        lda     [dv_p],y
        jsr     so_port
        jcs     @ret
        ldy     #SCB_BAUD + 2          ; the rate: one of the table's
        lda     [dv_p],y
        sta     so_n
        ldy     #SCB_BAUD
        lda     [dv_p],y
        sta     so_t
        ldx     #0
@find:  lda     f:so_rates,x
        cmp     so_t
        bne     @next
        lda     f:so_rates + 2,x
        cmp     so_n
        beq     @rate
@next:  txa
        clc
        adc     #6
        tax
        cpx     #so_rates_end - so_rates
        bcc     @find
        jmp     @bad
@rate:  lda     f:so_rates + 4,x
        sta     so_n                   ; the divisor
        A8
        ldy     #SCB_BITS              ; the format: LCR's bits
        lda     [dv_p],y
        sec
        sbc     #5
        cmp     #4
        bcs     @bad8                  ; (5-8)
        sta     so_blk
        ldy     #SCB_STOP
        lda     [dv_p],y
        cmp     #1
        beq     :+
        cmp     #2
        bne     @bad8
        lda     #$04                   ; two stop bits
        tsb     so_blk
:       ldy     #SCB_PARITY
        lda     [dv_p],y
        cmp     #SIO_PAR_SPACE + 1
        bcs     @bad8
        A16
        and     #$00FF
        tax
        A8
        lda     f:so_parity,x
        tsb     so_blk
        ldy     #SCB_FLOW
        lda     [dv_p],y
        cmp     #SIO_FLOW_RTS + 1
        bcs     @bad8
        ILOCK   serial
        lsr     a
        ror     a                      ; 1 to bit 7
        sta     so_flow
        lda     #UART_LCR_DLAB
        sta     f:COM2 + UART_LCR
        lda     so_n
        sta     f:COM2 + UART_DLL
        lda     so_n + 1
        sta     f:COM2 + UART_DLM
        lda     so_blk
        sta     f:COM2 + UART_LCR
        lda     #UART_MCR_DTR | UART_MCR_OUT2 ; RTS asserted but while the ring is full with flow control
        bit     so_flow
        bpl     :+
        bit     so_held
        bmi     :++
:       ora     #UART_MCR_RTS
:       sta     f:COM2 + UART_MCR
        IUNLOCK serial
        A16
        lda     #0
        clc
@ret:   rts
@bad8:  A16
@bad:   lda     #E_BADARG
        sec
        rts

; SIO_READ: A/Y a block (SRB_): up to SRB_COUNT bytes received into SRB_BUF, the oldest first; with SRF_WAIT, waits
; (interrupts on) until there is one. A and SRB_DONE the bytes read.
sio_read:
        .a16
        .i16
        jsr     so_rw
        jcs     @ret
        ldy     #SRB_FLAGS
        lda     [dv_p],y
        bit     #$FFFF ^ SRF_WAIT
        beq     :+
        lda     #E_BADARG
        sec
        rts
:       A8
        jsr     sio_poll
@look:  lda     so_rt
        cmp     so_rh
        bne     @take
        lda     so_n                   ; nothing asked for: nothing to wait for
        ora     so_n + 1
        beq     @take
        ldy     #SRB_FLAGS
        lda     [dv_p],y
        and     #<SRF_WAIT
        beq     @take
        cli                            ; waiting: the handler fills it (and in case it can't, COM2 is read by sio_poll at
        lda     kb_on                  ;   the call's top)
        and     #KB_COM1
        bne     :+
        A16                            ; (no handler on the card: polled, so yielded as P3 did)
        jmp     os_yagain              ; (P3: hw/future/sched.md, section 5) the CPU yielded, then the call again
:       ILOCK   serial                 ; (P6b) asleep until sio_rx puts a byte (so_rxf), then the call again
        lda     so_rt
        cmp     so_rh
        bne     @came
        stz     so_rxf
        IUNLOCK serial
        A16
        lda     #WQ_SIORX
        ldx     #.loword(so_rxf)
        jmp     os_waitc
@came:  IUNLOCK serial                 ; (one came meanwhile)
        jmp     @take
@take:  ldy     #0
@one:   cpy     so_n
        bcs     @done
        lda     so_rt
        cmp     so_rh
        beq     @done
        A16
        lda     so_rt
        and     #SIO_BUFFER - 1
        tax
        A8
        lda     so_rb,x
        sta     [dv_q],y
        inc     so_rt
        iny
        bra     @one
@done:  jsr     sio_resume
        A16
        tya
        ldy     #SRB_DONE
        sta     [dv_p],y
        clc
@ret:   rts

; SIO_WRITE: A/Y a block (SRB_, its flags 0): SRB_COUNT bytes from SRB_BUF queued for sending (P6b: into the
; transmit ring, sleeping in place for room; the handler sends them, with flow control while CTS is asserted). A and
; SRB_DONE the bytes queued: all of them, or (Break or a kill while it waited) those queued before, for os_ret to end
; the program.
sio_write:
        .a16
        .i16
        jsr     so_rw
        bcs     @ret
        ldy     #SRB_FLAGS
        lda     [dv_p],y
        beq     :+
        lda     #E_BADARG
        sec
@ret:   rts
:       pea     0                      ; 1,s: the bytes queued (7,s the caller's Y, 9,s its A: os_entry's)
@more:  lda     1,s
        cmp     so_n
        jcs     @done
        ILOCK   serial
        jsr     so_free
        bne     @room
        lda     so_n                   ; full: woken when there is room for the rest, or half the ring
        sec
        sbc     2,s                    ; (the count, under ILOCK's byte)
        cmp     #SO_RING / 2 + 1
        bcc     :+
        lda     #SO_RING / 2
:       sta     so_want
        A8
        stz     so_ok
        A16
        IUNLOCK serial
        lda     #WQ_SIOTX
        ldx     #.loword(so_ok)
        jsr     k_sleepc
        jcs     @guard
        stz     so_want
        lda     9,s                    ; the block again, from the caller's A and Y
        tax
        lda     7,s
        tay
        txa
        jsr     so_rw
        bcs     @err
        ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     @more
        bra     @done                  ; an end pending: what is queued so far
@room:  IUNLOCK serial                 ; A: the room (it only grows meanwhile)
        sta     so_t
        lda     so_n
        sec
        sbc     1,s                    ; the rest
        cmp     so_t
        bcs     :+
        sta     so_t                   ; so_t: what goes in now
:       lda     so_t
        sta     so_k
        lda     so_th
        and     #SO_RING - 1
        tax
        lda     1,s
        tay
@copy:  A8                             ; (past the head: the handler reads only up to it)
        lda     [dv_q],y
        sta     f:so_tb,x
        A16
        iny
        inx
        cpx     #SO_RING
        bcc     :+
        ldx     #0
:       dec     so_t
        bne     @copy
        ILOCK   serial
        lda     so_th
        clc
        adc     so_k
        sta     so_th
        A8
        jsr     so_kick
        A16
        IUNLOCK serial
        lda     1,s
        clc
        adc     so_k
        sta     1,s
        jmp     @more
@done:  pla
        ldy     #SRB_DONE
        sta     [dv_p],y
        clc
        rts
@err:   plx
        sec
        rts
@guard: stz     so_want
        jmp     prog_guard

; so_rw: SIO_READ's and SIO_WRITE's block (A/Y) checked: its length, the port (held by the caller); dv_q its buffer,
; so_n its count. Carry set and A the error, else clear.
so_rw:
        .a16
        .i16
        ldx     #SRB_SIZE
        jsr     dv_block
        bcs     @ret
        ldy     #SRB_PORT
        lda     [dv_p],y
        jsr     so_port
        bcs     @ret
        ldy     #SRB_COUNT
        lda     [dv_p],y
        sta     so_n
        ldy     #SRB_BUF
        jsr     dv_buf
        clc
@ret:   rts

; SIO_STATUS: A/Y a block (SSB_), its length the room (SSB_PORT's 4 bytes at least): the port's bytes waiting, its
; line errors since the last SIO_STATUS (then cleared), its modem lines and line now, and whether the ring is full.
; Filled with as much as fits. A 0.
sio_status:
        .a16
        .i16
        ldx     #SSB_PORT + 2
        jsr     dv_block
        bcs     @ret
        cmp     #SSB_SIZE
        bcc     :+
        lda     #SSB_SIZE
:       sta     so_n
        ldy     #SSB_PORT
        lda     [dv_p],y
        jsr     so_port
        bcs     @ret
        A8
        jsr     sio_poll
        ILOCK   serial
        lda     so_rh
        sec
        sbc     so_rt
        sta     so_blk + SSB_WAITING
        stz     so_blk + SSB_WAITING + 1
        lda     f:COM2 + UART_LSR
        sta     so_blk + SSB_LSR
        and     #UART_LSR_ERR          ; (a read of LSR clears them: kept)
        ora     so_err
        sta     so_blk + SSB_ERRORS
        stz     so_err
        lda     f:COM2 + UART_MSR
        sta     so_blk + SSB_MSR
        lda     so_held
        asl     a
        rol     a
        and     #SSF_HELD
        sta     so_blk + SSB_FLAGS
        IUNLOCK serial
        ldy     #SSB_WAITING           ; (its length and port as the caller gave them)
:       cpy     so_n
        bcs     :+
        lda     so_blk,y
        sta     [dv_p],y
        iny
        bra     :-
:       A16
        lda     so_n
        sta     [dv_p]
        lda     #0
        clc
@ret:   rts

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
; The rates SIO_CONFIG takes: each the baud rate (4 bytes) and its divisor (1,843,200 / 16 / rate).
so_rates:       .dword  50
                .word   2304
                .dword  75
                .word   1536
                .dword  110
                .word   1047
                .dword  150
                .word   768
                .dword  300
                .word   384
                .dword  600
                .word   192
                .dword  1200
                .word   96
                .dword  2400
                .word   48
                .dword  4800
                .word   24
                .dword  9600
                .word   12
                .dword  19200
                .word   6
                .dword  38400
                .word   3
                .dword  57600
                .word   2
                .dword  115200
                .word   1
so_rates_end:
; LCR's parity bits for SIO_PAR_NONE, ODD, EVEN, MARK and SPACE.
so_parity:      .byte   $00, $08, $18, $28, $38
