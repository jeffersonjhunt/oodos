; crt0.s: an S4 program's start in C (stage S4; vasm, oldstyle, -816; hw/future/s4-oscall.md).
;
; The OO2P header S4's kernel starts a program by (os.inc's PH_), then the start: the BSS zeroed, main called, its
; result given to os_exit. The kernel enters by RTL with A, X and Y 16 bits, D the program's own direct page (a page
; of the bank 0 pool, wherever it is), S its stack, the data bank $02. vbcc's pseudo-registers are in the direct
; page, linked at offset 0 (prog.cmd), so they are wherever D is; dpcall.py makes vbcc's calls through a pointer
; read them through D too.

        section "OSHEAD","acrx"
        byte    "OO2P"
        word    16                      ; the header's length
        word    256                     ; pages: all of bank $02, for the image, its data, its BSS
        word    0                       ; the stack: the kernel's default
        word    0
        word    $0010                   ; the entry: _start, just after the header (prog.cmd puts it first)
        byte    $02, 0

        a16
        x16
        global  _start
_start:
        ldx     #bss_lo                 ; the BSS, as offsets in bank $02 (prog.cmd), the data bank
        lda     #0
.zero:  cpx     #bss_hi
        bcs     .main
        sta     !0,x
        inx
        inx
        bra     .zero
.main:  jsl     >_main
        jsl     >_os_exit               ; main's result, in A: os_exit's argument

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
