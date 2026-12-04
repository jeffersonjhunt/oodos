; crt816.s: a .816 program's start in C (stage S7; vasm, oldstyle, -816; hw/future/s7-loader.md).
;
; The loader (oodos2/fs/ld.c) has read and relocated the program and zeroed its BSS; the kernel enters _start by RTL
; with A, X and Y 16 bits, A the program's process ID, X and Y its command line (a 24-bit pointer, X the address and
; Y the bank: proc_args() gives it too), D its own direct page, S its stack, the data bank its data segment's. vbcc's
; pseudo-registers are in the direct page, linked at offset 0 (prog816.cmd), so they are wherever D is. main's
; result goes to os_exit.

        section "o816mark","adr"
        byte    $4F                     ; prog816.cmd's first section, outside the program (vlink's -multifile names
                                        ; the first section's file by -o alone; the segments' have their names)

        section "text","acrx"
        a16
        x16
        global  _start
_start:
        jsl     >_main
        jsl     >_os_exit               ; main's result, in A: os_exit's argument

        section "bss","aurw"
crt_pad:        reserve 2               ; (so that a program always has a BSS segment)

        section "data","adrw"
crt_dpad:       word    1               ; (S8: and a data segment, which the Makefile's --dbr names, for a
                                        ; program, the shell, whose own data is all constants and BSS)

; The pseudo-registers vbcc's code and its library use: in the direct page, from offset 0.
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
