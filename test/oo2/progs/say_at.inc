; say_at.inc: (build 9) for the test programs in ca65 made .816s (prog1.cfg): say_at says, on one line, where the
; program's variables are, so that its test can write and read them wherever the loader put the program:
; "NAME: at go=XXXXXX op=XXXXXX ...", each address as six hex digits. The including program defines at_name (its
; "NAME: at" string), at_tab (for each variable: .word .loword of its " name=" string, then .faraddr of it; a .word 0
; ends the table), a ZEROPAGE word at_i, puts (the string at A, in this bank), hex2 (A's low byte in hex) and
; s_eol. Called with A, X and Y 16 bits; A, X and Y changed.

say_at:
        .a16
        .i16
        lda     #.loword(at_name)
        jsr     puts
        ldx     #0
@next:  stx     at_i
        lda     at_tab,x
        beq     @end
        jsr     puts                   ; " name="
        ldx     at_i
        lda     at_tab + 4,x
        jsr     hex2                   ; its bank
        ldx     at_i
        lda     at_tab + 3,x
        jsr     hex2
        ldx     at_i
        lda     at_tab + 2,x
        jsr     hex2
        lda     at_i
        clc
        adc     #5
        tax
        bra     @next
@end:   lda     #.loword(s_eol)
        jmp     puts
