; crt0.s: stage S1's start for vbcc's 65816 code (vasm6502_oldstyle -816), and the trial's two assembly routines
; (D9: assembly in the compiler's own assembler, called from C and calling back into it).
;
; The image is linked at $010000 (link.cmd) and its first bytes are fixed:
;   $010000  JML start      the entry, called by the ROM monitor's C command (JSL, native, A, X and Y 8 bits)
;   $010004  s1_mark        an RTL alone: the harness stops at it and reads the cycles and A (the marker's id)
;
; start gives the C code a direct page at S1_DP and a stack from S1_STACK down, both in bank 0, calls main with
; A, X and Y 16 bits, and returns to the monitor with the monitor's stack, direct page, data bank and P as they
; were. vbcc's code keeps its pseudo-registers (r0-r31, btmp0-btmp3, 80 bytes) in the direct page, linked at
; offsets 0-$4F (link.cmd's zero memory) and reached through D, so they move with S1_DP.

S1_DP     = $3F00               ; the direct page: $3F00-$3FFF
S1_STACK  = $7FFF               ; the stack: $7FFF down to $4000 (the harness fills it and measures the depth)
S1_SAVESP = $3EFE               ; the monitor's stack pointer while main runs
BIOS_PUTC = $FF0008             ; the ROM's jump table: A (8 bits) to COM1 and the screen

        section "S1HEAD","acrx"
        a8
        x8
        global  _s1_mark
        jml     >start
_s1_mark:
        rtl

        section "S1TEXT","acrx"
start:
        php
        rep     #$30
        a16
        x16
        phb
        phd
        tsc
        sta     >S1_SAVESP
        lda     #S1_DP
        tcd
        lda     #S1_STACK
        tcs
        pea     #0                      ; the data bank 0 (vbcc's large data model reaches data by long addresses)
        plb
        plb
        jsl     >_main
        tay                             ; main's result, kept in Y across the switch back
        lda     >S1_SAVESP
        tcs
        pld
        plb
        plp
        rtl

; void s1_putc(int c): c in A (16 bits), by BIOS_PUTC with 8-bit registers.
        global  _s1_putc
_s1_putc:
        php
        sep     #$30
        a8
        x8
        jsl     >BIOS_PUTC
        plp
        a16
        x16
        rtl

; uint32_t s1_asm_sum(uint32_t a, uint16_t b, uint16_t c): s1_callback(a + b) + c.
; vbcc's convention: a in A (low word) and X (high word), b and c on the stack after the 3-byte return address
; (b at 4,s and c at 6,s); the result in A and X. r0-r15 are the callee's to use.
        global  _s1_asm_sum
_s1_asm_sum:
        clc
        adc     4,s
        bcc     .nocarry
        inx
.nocarry:
        jsl     >_s1_callback           ; A/X in, A/X out
        clc
        adc     6,s
        bcc     .done
        inx
.done:
        rtl

; The pseudo-registers vbcc's code and its library use, in the direct page.
        section "zpage","adrwz"
        global  r0,r1,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15
        global  r16,r17,r18,r19,r20,r21,r22,r23,r24,r25,r26,r27,r28,r29,r30,r31
        global  btmp0,btmp1,btmp2,btmp3
r0:     reserve 2
r1:     reserve 2
r2:     reserve 2
r3:     reserve 2
r4:     reserve 2
r5:     reserve 2
r6:     reserve 2
r7:     reserve 2
r8:     reserve 2
r9:     reserve 2
r10:    reserve 2
r11:    reserve 2
r12:    reserve 2
r13:    reserve 2
r14:    reserve 2
r15:    reserve 2
r16:    reserve 2
r17:    reserve 2
r18:    reserve 2
r19:    reserve 2
r20:    reserve 2
r21:    reserve 2
r22:    reserve 2
r23:    reserve 2
r24:    reserve 2
r25:    reserve 2
r26:    reserve 2
r27:    reserve 2
r28:    reserve 2
r29:    reserve 2
r30:    reserve 2
r31:    reserve 2
btmp0:  reserve 4
btmp1:  reserve 4
btmp2:  reserve 4
btmp3:  reserve 4
