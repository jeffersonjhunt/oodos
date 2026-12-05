; clk.s: the real-time clock's test program (hw/future/s-rtc.md, "The tests"), a .816 the shell runs as CLK (build 9:
; until then an OO2P image the debugging kernel's ^R started; prog1.cfg, one segment). It says where its variables
; are (say_at.inc), then serves the test: a loop that waits for `go`, makes the call `op` names with `tm`, the block,
; puts A and the carry in `res` and `resc`, and clears `go`. Op 0 OS_TIME_GET, op 1 OS_TIME_SET (both with A/Y tm,
; whose length word the test sets), op 2 ends the program. The test writes tm, op and go while the machine stands
; still between its runs.

        .p816
        .smart  off
        .include "os.inc"
        .export start

        .zeropage
at_i:   .res    2

        .segment "CODE"
start:
        .a16
        .i16
        jsr     say_at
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

        .include "say_at.inc"

; puts: the string at A (this bank) by CON_WRITE.
puts:
        ldy     #^at_name
        ldx     #CON_WRITE
        jsl     OS_CALL
        rts

; hex2: A's low byte as two hex digits, by CON_OUT.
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
        ldx     #CON_OUT
        jsl     OS_CALL
        rts

        .rodata
at_name:        .byte   "clk: at", 0
at_tab:         .word   .loword(n_go)
                .faraddr go
                .word   .loword(n_op)
                .faraddr op
                .word   .loword(n_res)
                .faraddr res
                .word   .loword(n_resc)
                .faraddr resc
                .word   .loword(n_tm)
                .faraddr tm
                .word   0
n_go:           .byte   " go=", 0
n_op:           .byte   " op=", 0
n_res:          .byte   " res=", 0
n_resc:         .byte   " resc=", 0
n_tm:           .byte   " tm=", 0
s_eol:          .byte   $0D, $0A, 0

        .data
go:             .word   0              ; the test's: 1, a call to make; the program's: 0, made
op:             .word   0
res:            .word   0              ; A after it
resc:           .word   0              ; the carry after it
tm:             .res    TMB_SIZE + 4   ; the block (TMB_), and room past it that the call mustn't write
