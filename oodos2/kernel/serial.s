; serial.s: group $14, serial (stage S12a: hw/future/s12a-devices.md): COM2, the serial card's second UART, for a
; program to own. COM1 is the console's (kbd.s, console.s): SIO_OPEN refuses it (PROPOSED, P8).
;
; Receive is by COM2's interrupt, on the serial card's handler (kbd.s's ser_irq, ID 6, which calls sio_irq), into a
; ring of SIO_BUFFER bytes in the kernel's bank, as COM1's keys go into the console's queue: the handler puts, the
; main line takes, so_rh and so_rt counting up. A full ring leaves the rest in the UART's FIFO with COM2's receive
; interrupt off (so_held) and, with RTS/CTS flow control, RTS dropped; the first read turns both on again. The
; UART's line errors (overrun, parity, framing, break) are gathered in so_err as the bytes are read, for SIO_STATUS.
; Send is polled: up to the FIFO's 16 bytes each time the transmitter is empty, and with flow control only while CTS
; is asserted. A wait (a read's, a write's) ends the program on Break, as CON_IN's does.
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
so_t:           .res    2              ; SIO_CONFIG: the rate's low word
so_blk:         .res    SSB_SIZE       ; SIO_STATUS's block, made here and copied
        .assert SIO_BUFFER <= 128 && (SIO_BUFFER & (SIO_BUFFER - 1)) = 0, error, "SIO_BUFFER: a power of 2, 128 at most"

        .code

; --- the handler's side (interrupts off; any D) ------------------------------------------------------------------
; sio_irq: (ser_irq, the serial card's handler) COM2's bytes into the ring, when a program holds it. A, X changed.
sio_irq:
        .a8
        .i16
        lda     so_own
        beq     sio_done
        ; (on into sio_rx)

; sio_rx: every byte COM2's FIFO holds into the ring while it has room, its line errors gathered. Full: the rest stay
; in the FIFO, COM2's receive interrupt off (and RTS dropped, with flow control). Interrupts off. A, X changed.
sio_rx:
        .a8
        .i16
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
@full:  lda     #0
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
        lda     #UART_IER_DATA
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
        sta     f:COM2 + UART_IER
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

; sio_end: (dev_end) A (8 bits) the ID of a program that has ended: COM2 given back if it held it. A, X, Y changed.
sio_end:
        .a8
        .i16
        cmp     so_own
        bne     :+
        ILOCK   serial
        jsr     sio_release
        IUNLOCK serial
:       rts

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
        lda     #UART_IER_DATA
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
        ILOCK   serial
        A8
        jsr     sio_release
        IUNLOCK serial
        A16
        lda     #0
        clc
:       rts

; SIO_CONFIG: A/Y a block (SCB_): the port's speed, format and flow control, each checked first (nothing set if one is
; out of range). A 0.
sio_config:
        .a16
        .i16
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
@find:  lda     so_rates,x
        cmp     so_t
        bne     @next
        lda     so_rates + 2,x
        cmp     so_n
        beq     @rate
@next:  txa
        clc
        adc     #6
        tax
        cpx     #so_rates_end - so_rates
        bcc     @find
        jmp     @bad
@rate:  lda     so_rates + 4,x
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
        lda     so_parity,x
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
        bcs     @ret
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
        A16                            ;   the call's top)
        jmp     os_yagain              ; (P3: hw/future/sched.md, section 5) the CPU yielded, then the call again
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

; SIO_WRITE: A/Y a block (SRB_, its flags 0): SRB_COUNT bytes from SRB_BUF sent, waiting for the transmitter (and,
; with flow control, for CTS). A and SRB_DONE the bytes written.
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
        rts
:       ldy     #0
        A8
@chunk: cpy     so_n
        bcs     @done
@wait:  lda     f:COM2 + UART_LSR      ; the transmit FIFO empty: room for UART_FIFO bytes
        and     #UART_LSR_THRE
        beq     @brk
        bit     so_flow
        bpl     @send
        lda     f:COM2 + UART_MSR
        and     #UART_MSR_CTS
        bne     @send
@brk:   ldx     K_CUR                  ; waiting: Break ends the program (P3: an end pending, SF_KILL)
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     @wait
        A16
        jmp     prog_killed
@send:  ldx     #UART_FIFO
:       lda     [dv_q],y
        sta     f:COM2 + UART_THR
        iny
        cpy     so_n
        bcs     @done
        dex
        bne     :-
        bra     @chunk
@done:  A16
        tya
        ldy     #SRB_DONE
        sta     [dv_p],y
        clc
@ret:   rts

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

        .rodata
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
