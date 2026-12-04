; keys.s: the key queue's program (S4's P9, hw/future/s-usbkbd.md): it reads keys through CON_STATUS and CON_IN and
; says each in hex, so the tests see every byte, control characters among them.
;
; `mode`, a byte the tests may change before ^R:
;   0: "keys: ready", then for each key: CON_STATUS asked until it says one is waiting, then CON_IN, the key said as
;      two hex digits and a space; "." ends it, with exit code 0.
;   1: "keys: holding", then it spins, reading nothing, until the tests set `go`; then every key waiting is taken
;      (CON_STATUS, CON_IN) and counted, "drained n" said, and exit code 0.

        .p816
        .smart  off
        .include "os.inc"

        .segment "HEADER"
        .byte   "OO2P"
        .word   PH_SIZE                ; the header's length
        .word   4                      ; pages: 1 KB from $020000
        .word   0                      ; the stack: the default
        .word   0
        .faraddr start
        .byte   0

        .segment "CODE"
; Entered by RTL: A, X and Y 16 bits, D a direct page of its own, the data bank $02.
start:
        .a16
        .i16
        lda     mode
        and     #$00FF
        bne     hold
        lda     #.loword(s_ready)
        jsr     puts
echo:   ldx     #CON_STATUS
        jsl     OS_CALL
        cmp     #0
        beq     echo                   ; nothing yet
        ldx     #CON_IN
        jsl     OS_CALL
        and     #$00FF
        pha
        jsr     hex2
        lda     #' '
        jsr     putc
        pla
        cmp     #'.'
        bne     echo
        lda     #.loword(s_end)
        jsr     puts
        lda     #0
        rtl

hold:   lda     #.loword(s_hold)
        jsr     puts
:       lda     go
        and     #$00FF
        beq     :-
        stz     count
:       ldx     #CON_STATUS
        jsl     OS_CALL
        cmp     #0
        beq     :+
        ldx     #CON_IN
        jsl     OS_CALL
        inc     count
        bra     :-
:       lda     #.loword(s_drained)
        jsr     puts
        jsr     dec16
        lda     #.loword(s_eol)
        jsr     puts
        lda     #0
        rtl

; puts: the string at A (this bank) by CON_WRITE.
puts:
        ldy     #^s_ready
        ldx     #CON_WRITE
        jsl     OS_CALL
        rts

; putc: A's low byte by CON_OUT.
putc:
        ldx     #CON_OUT
        jsl     OS_CALL
        rts

; hex2: A's low byte as two hex digits.
hex2:
        and     #$00FF
        pha
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        jsr     digit
        pla
        and     #$000F
digit:  cmp     #10
        bcc     :+
        adc     #'A' - '0' - 10 - 1    ; carry set: A-F
:       adc     #'0'
        jmp     putc

; dec16: count in decimal, no leading zeros.
dec16:
        lda     count
        ldy     #0                     ; Y: the digits pushed
:       ldx     #0                     ; X: the quotient, by subtracting 10
:       cmp     #10
        bcc     :+
        sbc     #10
        inx
        bra     :-
:       pha                            ; the digit
        iny
        txa
        bne     :---
:       pla
        clc
        adc     #'0'
        phy
        jsr     putc
        ply
        dey
        bne     :-
        rts

        .rodata
s_ready:        .byte   "keys: ready", $0D, $0A, 0
s_hold:         .byte   "keys: holding", $0D, $0A, 0
s_end:          .byte   $0D, $0A, "keys: end", $0D, $0A, 0
s_drained:      .byte   "drained ", 0
s_eol:          .byte   $0D, $0A, 0

        .data
mode:           .byte   0              ; 0 echo, 1 hold until `go`
go:             .byte   0
count:          .word   0
