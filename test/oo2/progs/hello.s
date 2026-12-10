; hello.s: S4's program in assembly (hw/future/s4-oscall.md, "The test programs"), a .816 the shell runs as HELLO
; (build 9: until then an OO2P image the debugging kernel's ^R started; prog1.cfg, one segment). It writes a line
; through CON_WRITE, reads OODOS's version through OS_VERSION, makes a call with no function (E_NOFUNC), and ends by
; RTL with exit code 3. Its command line's first character makes it spin instead ("s": for a Break in its own code)
; or run BRK ("b", at brk_at); either says where first, "hello: at XXXXXX", so the test knows its bank and address.
; (P2, hw/future/sched.md's question 18) "o" and "p" overrun its stack: it says where (the address of `over`), waits
; for a key (CON_IN), then with interrupts off pushes down to its stack's lowest two bytes, the guard the loader wrote
; there, and no further, and puts S back; then "o" returns by RTL (exit code 0) and "p" runs HELLO.816 again by
; PROC_RUN, saying "hello: child code N" if that comes back. Nothing it writes after the "at" line is in its direct
; page, the page under its stack, which the test reads before the key and after the end.

        .p816
        .smart  off
        .include "os.inc"
        .export start

        .zeropage
args:   .res    4                      ; its command line: a 24-bit pointer (+3 0)
s0:     .res    2                      ; (P2) S as it started
s2:     .res    2                      ;   and S once the guard is pushed over: its stack's lowest address - 1
mode:   .res    2                      ;   'o' or 'p'

STACK   = 4096                         ; its stack: the .816's default (prog1.cfg names none)

        .segment "CODE"
; Entered by RTL: A, X and Y 16 bits, X/Y its command line, D a direct page of its own, the data bank its own.
start:
        .a16
        .i16
        stx     args
        sty     args + 2
        tsc
        sta     s0                     ; (P2) the stack's top less the 3 bytes of prog_start's return
        sec
        sbc     #STACK - 3
        sta     s2                     ;   its lowest address is s0 + 4 - STACK: S one below it at the end
        sep     #$20
        .a8
        lda     [args]
        rep     #$20
        .a16
        and     #$00FF
        ora     #$0020                 ; (either case)
        cmp     #'s'
        beq     go_spin
        cmp     #'o'
        beq     go_over
        cmp     #'p'
        beq     go_over
        cmp     #'b'
        bne     run
        lda     #.loword(brk_at)
        ldy     #^brk_at
        jsr     say_at
brk_at: brk
        .byte   $00
go_spin: lda    #.loword(spin)
        ldy     #^spin
        jsr     say_at
spin:   bra     spin
go_over: sta    mode
        lda     #.loword(over)
        ldy     #^over
        jsr     say_at
over:   ldx     #CON_IN                ; the test reads the page under the stack meanwhile
        jsl     OS_CALL
        sei                            ; no interrupt's frame under the guard
        sep     #$20
        .a8
        pha                            ; one byte, so the pairs below end on the guard's two
        rep     #$20
        .a16
        lda     #$0000                 ; (not K_GUARD)
:       pha
        tsx
        cpx     s2
        bne     :-
        lda     s0
        tcs                            ; S back
        cli
        lda     mode
        cmp     #'p'
        beq     :+
        lda     #0
        rtl                            ; "o": the end, exit code 0 (the guard makes it a fault)
:       lda     #.loword(prb)
        ldy     #^prb
        ldx     #PROC_RUN
        jsl     OS_CALL                ; "p": the switch to the child finds the guard changed first
        pha
        lda     #.loword(s_child)
        jsr     puts
        pla
        jsr     hex2
        lda     #.loword(s_eol)
        jsr     puts
        lda     #0
        rtl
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

; say_at: "hello: at " and the address A (its low word) and Y (its bank) as six hex digits, then CR LF.
say_at:
        pha
        phy
        lda     #.loword(s_at)
        jsr     puts
        pla
        jsr     hex2                   ; the bank
        lda     1,s
        xba
        jsr     hex2
        pla
        jsr     hex2
        lda     #.loword(s_eol)
        jmp     puts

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
s_at:           .byte   "hello: at ", 0
s_eol:          .byte   $0D, $0A, 0
s_child:        .byte   "hello: child code ", 0
s_path:         .byte   "SYSTEM:/System/Commands/HELLO.816", 0

        .data
ver:            .word   OSV_SIZE       ; OS_VERSION's block: its room
                .res    OSV_SIZE - 2
vword:          .word   0
prb:            .word   PRB_SIZE, 0    ; (P2) PROC_RUN's block: HELLO.816, no command line
                .faraddr s_path
                .byte   0
                .dword  0
