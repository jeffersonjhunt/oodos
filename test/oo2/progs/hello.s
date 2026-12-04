; hello.s: S4's program in assembly (hw/future/s4-oscall.md, "The test programs"). It writes a line through
; CON_WRITE, reads OODOS's version through OS_VERSION, makes a call with no function (E_NOFUNC), and ends by RTL with
; exit code 3. `mode`, a byte the tests may change before ^R, makes it spin instead (1: for a Break in its own code)
; or run BRK (2, at `brk_at`).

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
        sep     #$20
        .a8
        lda     mode
        rep     #$20
        .a16
        and     #$00FF
        cmp     #1
        beq     spin
        cmp     #2
        bne     run
brk_at: brk
        .byte   $00
spin:   bra     spin
run:
        lda     #.loword(s_hello)
        jsr     puts
        lda     #.loword(ver)
        ldy     #^ver
        ldx     #OS_VERSION
        jsl     OS_CALL
        bcs     fail
        sta     vword
        lda     #.loword(s_ver)
        jsr     puts
        lda     vword
        xba
        jsr     hex2                   ; the major
        lda     #'.'
        jsr     putc
        lda     vword
        jsr     hex2                   ; the minor
        lda     #.loword(s_bad)
        jsr     puts
        ldx     #$7F00                 ; group $7F: none
        jsl     OS_CALL
        bcc     fail
        cmp     #E_NOFUNC
        bne     fail
        lda     #.loword(s_nofunc)
        jsr     puts
        lda     #3
        rtl                            ; the end: exit code 3
fail:   lda     #.loword(s_fail)
        jsr     puts
        lda     #1
        rtl

; puts: the string at A (this bank) by CON_WRITE.
puts:
        ldy     #^s_hello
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

        .rodata
s_hello:        .byte   "Hello from assembly", $0D, $0A, 0
s_ver:          .byte   "OS_VERSION: ", 0
s_bad:          .byte   $0D, $0A, "function $7F00: ", 0
s_nofunc:       .byte   "E_NOFUNC", $0D, $0A, 0
s_fail:         .byte   "unexpected", $0D, $0A, 0

        .data
mode:           .byte   0              ; 0 run, 1 spin, 2 BRK
ver:            .word   OSV_SIZE       ; OS_VERSION's block: its room
                .res    OSV_SIZE - 2
vword:          .word   0
