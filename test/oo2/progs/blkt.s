; blkt.s: S5's test program (hw/future/s5-block.md, "The tests"). It serves the test: a loop that waits for `go`, makes
; the block call `op` names through the kernel's far entries (bkf_info ... bkf_unmount) with `req`, its request, puts
; A and the carry in `res` and `resc`, and clears `go`. Op 7 ends the program, exit code 0, which flushes the cache.
; The test fills `entries` with the far entries' addresses from BOOT.lbl before ^R, and writes req, op and go while
; the machine stands still between its runs. Programs never call these entries: this one stands in for S6's C.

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

        .data
go:             .word   0              ; the test's: 1, a call to make; the program's: 0, made
op:             .word   0
res:            .word   0              ; A after it
resc:           .word   0              ; the carry after it
req:            .res    16             ; the request (BR_, kernel.inc)
path:           .res    64             ; room for a path (blk_mount's BR_BUF may point here)
