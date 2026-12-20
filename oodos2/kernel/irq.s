; irq.s: the interrupt handlers' table, their registration, and what the kernel does with an IRQ no driver has
; claimed (stage S3, D5: hw/future/s3-irq-mem.md, "The dispatcher").
;
; sysarea.s's dispatcher reads k_irqh, one IH_SIZE entry for each module ID 0-14: the handler's 24-bit address, its
; direct page and its data bank. irq_init points every entry at irq_unclaimed; irq_register gives one ID to a
; driver's handler, irq_remove gives it back. Both are the kernel's (a driver asks through the kernel), called with
; JSR from bank 1, A 8 bits, X and Y 16, any interrupt state: they change the entry with interrupts off.
;
; A handler is entered by JSL with interrupts off (it never turns them on), A 8 bits holding its ID, X and Y 16 bits,
; D and the data bank as registered, on the interrupt stack (sysarea.s, 896 bytes shared by every handler). It may
; change A, X, Y and the flags, and returns by RTL. Before it returns it clears its card's cause, or turns the
; card's interrupt off: the line is a level, and the bridge vectors again at once while a card holds it.
;
; An IRQ from an ID no driver has claimed (irq_unclaimed, PROPOSED P1 in s3-irq-mem.md): counted (k_unclaimed, a
; word an ID, and k_unc_total), its card silenced (k_silence: every interrupt enable the kernel knows the card
; to have, turned off), and said later, from the idle loop (irq_report), not from the handler. If the card still
; interrupts after that (the poll still finds the ID), nothing the kernel knows will stop it: that is reported and
; the machine halted (boot.s's fault_stuck), as S2 did for every such IRQ.

        .include "kernel.inc"

        .zeropage
ir_mask:        .res    2              ; irq_report: the IDs to say
ir_i:           .res    1              ;   and the one it is at

        .bss
k_irqh:         .res    K_IRQ_IDS * IH_SIZE ; the handlers, an entry an ID
k_idp:          .res    2              ; the kernel's own handlers' direct page (a page of the pool: boot.s)
k_unclaimed:    .res    K_IRQ_IDS * 2  ; unclaimed IRQs, a word an ID
k_unc_total:    .res    2              ;   and all of them
k_unc_new:      .res    2              ; bit n: ID n came unclaimed and was silenced, not yet said
iu_id:          .res    1              ; irq_unclaimed's ID (the handler's; never the main line's)

        .code
        .a8
        .i16

; irq_init: every ID's entry the kernel's irq_unclaimed, with k_idp and the kernel's bank. Interrupts off.
irq_init:
        .a8
        .i16
        ldy     #0
:       jsr     ih_default
        A16
        tya
        clc
        adc     #IH_SIZE
        tay
        A8
        cpy     #K_IRQ_IDS * IH_SIZE
        bcc     :-
        rts

; ih_default: entry Y back to irq_unclaimed, unclaimed. A changed.
ih_default:
        A16
        lda     #.loword(irq_unclaimed)
        sta     k_irqh + IH_CODE,y
        lda     #^irq_unclaimed        ; the bank, and the 0 above it
        sta     k_irqh + IH_CODE + 2,y
        lda     k_idp
        sta     k_irqh + IH_DP,y
        lda     #OS_BANK               ; the data bank, and no IHF_CLAIMED
        sta     k_irqh + IH_DBR,y
        A8
        rts

; ih_off: Y the entry of ID A (0-14). A changed.
ih_off:
        A16
        and     #$000F
        asl     a
        asl     a
        asl     a
        tay
        A8
        rts
        .assert IH_SIZE = 8, error, "ih_off: an entry is 8 bytes"

; irq_register: ID A (0-14) given to the handler in the record at X (this bank: IH_REC bytes, IH_CODE, IH_DP and
; IH_DBR). Carry clear: done. Carry set, A the error: K_E_BADARG (no such ID), K_E_BUSY (a handler has it).
; A and Y changed.
irq_register:
        .a8
        .i16
        cmp     #K_IRQ_IDS
        bcs     @bad
        jsr     ih_off
        lda     k_irqh + IH_FLAGS,y
        bmi     @busy
        ILOCK   irq
        A16
        lda     a:IH_CODE,x
        sta     k_irqh + IH_CODE,y
        lda     a:IH_CODE + 2,x
        and     #$00FF
        sta     k_irqh + IH_CODE + 2,y
        lda     a:IH_DP,x
        sta     k_irqh + IH_DP,y
        lda     a:IH_DBR,x
        and     #$00FF
        ora     #IHF_CLAIMED << 8
        sta     k_irqh + IH_DBR,y      ; the data bank and IH_FLAGS
        A8
        IUNLOCK irq
        clc
        rts
@bad:   lda     #K_E_BADARG
        sec
        rts
@busy:  lda     #K_E_BUSY
        sec
        rts

; irq_remove: ID A (0-14) back to the kernel, unclaimed. The driver has turned its card's interrupt off first.
; Carry clear: done. Carry set, A the error: K_E_BADARG (no such ID), K_E_NOTFOUND (no handler had it). A and Y
; changed.
irq_remove:
        .a8
        .i16
        cmp     #K_IRQ_IDS
        bcs     @bad
        jsr     ih_off
        lda     k_irqh + IH_FLAGS,y
        bpl     @none
        ILOCK   irq
        jsr     ih_default
        IUNLOCK irq
        clc
        rts
@bad:   lda     #K_E_BADARG
        sec
        rts
@none:  lda     #K_E_NOTFOUND
        sec
        rts

; --- an IRQ no driver claimed ----------------------------------------------------------------------------------------
; The handler for every unclaimed ID (the dispatcher's call: A the ID, D k_idp, the data bank the kernel's).
irq_unclaimed:
        .a8
        .i16
        sta     iu_id
        jsr     irq_count              ; counted, and said by irq_report from the idle loop
        lda     iu_id
        jsr     k_silence
        lda     iu_id
        jsr     k_polled
        bcs     @stuck
        rtl
@stuck: lda     iu_id
        jml     fault_stuck            ; reported, halted: no return

; irq_count: ID A (0-14) counted as an IRQ no driver serves (k_unclaimed, k_unc_total) and marked for irq_report
; (k_unc_new). From a handler, interrupts off: irq_unclaimed's, and a driver's for a source on its card it doesn't
; serve (kbd.s's ser_irq: the serial card's VIA and COM2). A and X changed.
irq_count:
        .a8
        .i16
        A16
        and     #$000F
        asl     a
        tax
        inc     k_unclaimed,x
        inc     k_unc_total
        lda     id_bit,x
        tsb     k_unc_new
        A8
        rts

; k_polled: carry set while ID A (0-14) interrupts, by the bridge's poll (IRQL or IRQH, an 8-bit read each: one poll
; cycle). A and X changed.
k_polled:
        .a8
        .i16
        cmp     #8
        A16
        php
        and     #$0007
        tax
        plp
        A8
        bcs     @high
        lda     f:NB_IRQL
        bra     @test
@high:  lda     f:NB_IRQH
@test:  and     bit8,x
        bne     :+                     ; the line high: not interrupting
        sec
        rts
:       clc
        rts

; k_silence: ID A's (0-14) interrupts off, as far as the kernel knows its card: the register cards' enables, by
; module (a write to an empty module goes nowhere), then any protocol card on the bus there (DP_MAGIC): its DP_IEN,
; and for the video class its own registers' VIDEO_IEN. Long addresses only, so any D does. A and X changed.
k_silence:
        .a8
        .i16
        pha
        cmp     #$06                   ; the serial card: both UARTs and the VIA (the LPT's stays as reset left it)
        bne     :+
        lda     #0
        sta     f:COM1 + UART_IER
        sta     f:COM2 + UART_IER
        lda     #VIA_IRQ_T1 | VIA_IRQ_OTHERS
        sta     f:VIA_IER              ; bit 7 clear: these turned off
        bra     @dp
:       cmp     #$07                   ; the SD card
        bne     :+
        lda     #0
        sta     f:SD_IEN
        bra     @dp
:       cmp     #$08                   ; DMA's terminal counts
        bne     :+
        lda     #0
        sta     f:DMA_IEN
        bra     @dp
:       cmp     #$0B                   ; the USB card
        bne     :+
        lda     #0
        sta     f:USB_IEN
        lda     #USB_IRQ_ALL
        sta     f:USB_ISR
        bra     @dp
:       cmp     #$0D                   ; the bridge's tick: MSIE off, its flags cleared
        bne     :+
        lda     #NB_TB_MSF | NB_TB_OVR
        sta     f:NB_TBCTL
        bra     @dp
:       cmp     #$0E                   ; the Console card
        bne     @dp
        lda     #0
        sta     f:CONSOLE_IEN
@dp:    pla
        A16
        and     #$000F
        xba
        asl     a
        asl     a
        asl     a
        asl     a                      ; x IO_BLOCK
        tax
        lda     f:IO_BASE + DP_MAGIC,x ; (no side effect: two constant bytes)
        cmp     #DP_MAGIC_V
        A8
        bne     @done
        lda     #0
        sta     f:IO_BASE + DP_IEN,x
        lda     f:IO_BASE + DP_CLASS,x
        cmp     #DP_CLASS_VIDEO
        bne     @done
        lda     #0
        sta     f:IO_BASE + VIDEO_IEN - VIDEO,x
@done:  rts
        .assert IO_BLOCK = $1000, error, "k_silence: a block is $1000"

; k_quiet: every interrupt source off, for the take-over (boot.s): the mirror, every DMA channel stopped and its
; terminal count cleared, then each ID's card silenced. A and X changed.
k_quiet:
        .a8
        .i16
        lda     #0
        sta     f:NB_MIRCTL            ; the millisecond mirror off (DMA channel 7's)
        lda     #DMA_ALL
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        lda     #0
:       pha
        jsr     k_silence
        pla
        inc     a
        cmp     #K_IRQ_IDS
        bcc     :-
        rts

; irq_report: from the idle loop: each ID irq_unclaimed silenced since the last call, said on the console. A and X
; changed.
irq_report:
        .a8
        .i16
        ILOCK   irq
        ldx     k_unc_new
        ldy     #0
        sty     k_unc_new
        IUNLOCK irq
        stx     ir_mask
        stz     ir_i
@id:    A16
        lsr     ir_mask
        A8
        bcc     @next
        ldx     #.loword(s_unc)
        jsr     k_putf
        lda     ir_i
        ora     #'0'
        cmp     #'9' + 1
        bcc     :+
        adc     #'A' - '9' - 2         ; carry set: A-E
:       jsr     k_putc
        ldx     #.loword(s_unc2)
        jsr     k_putf
@next:  inc     ir_i
        lda     ir_i
        cmp     #K_IRQ_IDS
        bcc     @id
        rts

        .rodata
bit8:           .byte   $01, $02, $04, $08, $10, $20, $40, $80
id_bit:         .word   $0001, $0002, $0004, $0008, $0010, $0020, $0040, $0080
                .word   $0100, $0200, $0400, $0800, $1000, $2000, $4000
        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_unc:          .byte   "OODOS: an IRQ with no driver, from module ", 0
s_unc2:         .byte   "; its card silenced", $0D, $0A, 0
