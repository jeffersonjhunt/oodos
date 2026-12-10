; asm816.s: S7's .816 program in assembly (hw/future/s7-loader.md, "The tests"), built by oocc's ca65 and ld65 (prog816.cfg),
; whose ld65 writes the .816: two code segments, CODE and CODE2 (a bank of its own), constants, and DATA on a
; bank's start, which the data bank is at the start. Its direct page holds its variables (ZEROPAGE, linked at 0).
;
; It says its command line (X and Y at its start), then calls across banks into CODE2, which reaches DATA by the data
; bank (absolute addresses) and by long ones, and through a table of 24-bit pointers in DATA; then by its command
; line's first character: "b" runs BRK, "s" spins (for Break), "x" and a digit ends with that exit code; anything
; else ends by RTL with exit code 3.

        .p816
        .smart  off
        .include "os.inc"
        .export start

        .zeropage
args:   .res    4                      ; its command line: a 24-bit pointer (+3 0)
p:      .res    4                      ; a pointer

        .segment "CODE"
; Entered by RTL: A, X and Y 16 bits, A its ID, X/Y its command line, D its direct page, the data bank DATA's.
start:
        .a16
        .i16
        stx     args
        sty     args + 2
        lda     #.loword(s_args)
        ldy     #^s_args
        jsr     puts
        lda     args
        ldy     args + 2
        jsr     puts
        lda     #.loword(s_close)
        ldy     #^s_close
        jsr     puts
        jsl     far_part               ; across banks
        jsl     far_part               ;   twice: the counter in DATA goes up
        sep     #$20
        .a8
        lda     [args]
        cmp     #'b'
        beq     brk_at
        cmp     #'s'
        beq     spin
        cmp     #'x'
        bne     done
        ldy     #1
        lda     [args],y
        rep     #$20
        .a16
        and     #$000F                 ; '0'-'9': the digit
        rtl
done:   rep     #$20
        lda     #3
        rtl
brk_at: brk
        .byte   0
spin:   bra     spin

; puts: the string at A/Y by CON_WRITE. A, X and Y changed.
puts:
        .a16
        .i16
        ldx     #CON_WRITE
        jsl     OS_CALL
        rts

        .segment "CODE2"
; far_part: called by JSL from CODE. The counter in DATA by the data bank (an absolute address), a word's pointer
; from DATA's table by a long one, each said: "asm: far n word".
far_part:
        .a16
        .i16
        lda     counter                ; the data bank is DATA's
        inc     a
        sta     counter
        lda     #.loword(s_far)
        ldy     #^s_far
        jsr     puts2
        lda     counter
        and     #$000F
        clc
        adc     #'0'
        ldx     #CON_OUT
        jsl     OS_CALL
        lda     #.loword(s_sp)
        ldy     #^s_sp
        jsr     puts2
        lda     counter
        dec     a
        and     #$0001
        asl     a
        asl     a                      ; its pointer's offset in words: 4 bytes each
        tax
        lda     f:words,x
        sta     p
        lda     f:words + 2,x
        sta     p + 2
        lda     p
        ldy     p + 2
        jsr     puts2
        lda     #.loword(s_crlf)
        ldy     #^s_crlf
        jsr     puts2
        rtl

; puts2: CODE2's own puts (a JSR reaches its own bank only).
puts2:
        ldx     #CON_WRITE
        jsl     OS_CALL
        rts

        .rodata
s_args:         .byte   "asm: args [", 0
s_close:        .byte   "]", $0D, $0A, 0
s_far:          .byte   "asm: far ", 0
s_sp:           .byte   " ", 0
s_crlf:         .byte   $0D, $0A, 0
w_one:          .byte   "one", 0
w_two:          .byte   "two", 0

        .data
counter:        .word   0
words:          .dword  w_one, w_two   ; 24-bit pointers in initialised data, to another segment

        .bss
room:           .res    100            ; (zeroed by the loader)
