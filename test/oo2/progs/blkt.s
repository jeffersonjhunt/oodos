; blkt.s: S5's test program (hw/future/s5-block.md, "The tests"), a .816 the shell runs as BLKT (build 9: until then
; an OO2P image the debugging kernel's ^R started; prog1.cfg: one segment, and BUF, a bank of its own for the data
; the calls move, which was the free bank $03 the test chose). It says where its variables are (say_at.inc), then
; serves the test: a loop that waits for `go`, makes the block call `op` names through the kernel's far entries
; (bkf_info ... bkf_unmount) with `req`, its request, puts A and the carry in `res` and `resc`, and clears `go`. Op 7
; ends the program, exit code 0, which flushes the cache. The test fills `entries` with the far entries' addresses
; from BOOT.lbl once it has said where it is, and writes req, op and go while the machine stands still between its
; runs. Programs never call these entries: this one stands in for S6's C.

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
        cmp     #7
        beq     done
        asl     a
        tax
        jsr     (.loword(thunks),x)
        sta     res
        lda     #0
        rol     a                      ; the carry
        sta     resc
        stz     .loword(go)
        bra     loop
done:   stz     .loword(go)
        lda     #0
        rtl

; Each thunk: A/Y the request, then the entry by its JML.
t0:     jsr     args
        jsl     e0
        rts
t1:     jsr     args
        jsl     e1
        rts
t2:     jsr     args
        jsl     e2
        rts
t3:     jsr     args
        jsl     e3
        rts
t4:     jsr     args
        jsl     e4
        rts
t5:     jsr     args
        jsl     e5
        rts
t6:     jsr     args
        jsl     e6
        rts
args:   lda     #.loword(req)
        ldy     #^req
        rts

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

; The far entries: JML, whose operands the test fills (info, read, write, barrier, flush, mount, unmount).
entries:
e0:     jml     $000000
e1:     jml     $000000
e2:     jml     $000000
e3:     jml     $000000
e4:     jml     $000000
e5:     jml     $000000
e6:     jml     $000000

        .rodata
thunks:         .word   .loword(t0), .loword(t1), .loword(t2), .loword(t3), .loword(t4), .loword(t5), .loword(t6)
at_name:        .byte   "blkt: at", 0
at_tab:         .word   .loword(n_go)
                .faraddr go
                .word   .loword(n_op)
                .faraddr op
                .word   .loword(n_res)
                .faraddr res
                .word   .loword(n_resc)
                .faraddr resc
                .word   .loword(n_req)
                .faraddr req
                .word   .loword(n_path)
                .faraddr path
                .word   .loword(n_entries)
                .faraddr entries
                .word   .loword(n_buf)
                .faraddr buf
                .word   0
n_go:           .byte   " go=", 0
n_op:           .byte   " op=", 0
n_res:          .byte   " res=", 0
n_resc:         .byte   " resc=", 0
n_req:          .byte   " req=", 0
n_path:         .byte   " path=", 0
n_entries:      .byte   " entries=", 0
n_buf:          .byte   " buf=", 0
s_eol:          .byte   $0D, $0A, 0

        .data
go:             .word   0              ; the test's: 1, a call to make; the program's: 0, made
op:             .word   0
res:            .word   0              ; A after it
resc:           .word   0              ; the carry after it
req:            .res    16             ; the request (BR_, kernel.inc)
path:           .res    64             ; room for a path (blk_mount's BR_BUF may point here)

        .segment "BUF"
buf:            .res    $8000          ; the calls' data: a bank of its own (two halves: ca65's .res is under
                .res    $8000          ; 64K)
