; clk.s: the real-time clock's test program (hw/future/s-rtc.md, "The tests"). It serves the test: a loop that waits
; for `go`, makes the call `op` names with `tm`, the block, puts A and the carry in `res` and `resc`, and clears `go`.
; Op 0 OS_TIME_GET, op 1 OS_TIME_SET (both with A/Y tm, whose length word the test sets), op 2 ends the program. The
; test writes tm, op and go while the machine stands still between its runs.

        .p816
        .smart  off
        .include "os.inc"

        .segment "HEADER"
        .byte   "OO2P"
        .word   PH_SIZE
        .word   4                      ; pages: 1 KB from $020000
        .word   0
        .word   0
        .faraddr start
        .byte   0

        .segment "CODE"
start:
        .a16
        .i16
loop:   lda     go
        beq     loop
        lda     op
        cmp     #2
        beq     done
        ldx     #OS_TIME_GET
        cmp     #0
        beq     :+
        ldx     #OS_TIME_SET
:       lda     #.loword(tm)
        ldy     #^tm
        jsl     OS_CALL
        sta     res
        lda     #0
        rol     a                      ; the carry
        sta     resc
        stz     .loword(go)
        bra     loop
done:   stz     .loword(go)
        lda     #0
        rtl

        .data
go:             .word   0              ; the test's: 1, a call to make; the program's: 0, made
op:             .word   0
res:            .word   0              ; A after it
resc:           .word   0              ; the carry after it
tm:             .res    TMB_SIZE + 4   ; the block (TMB_), and room past it that the call mustn't write
