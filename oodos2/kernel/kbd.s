; kbd.s: the console's input (S4's P9, hw/future/s-usbkbd.md): the USB card's keyboard and COM1, each on its
; interrupt by S3's dispatcher, feeding one key queue that CON_IN, CON_STATUS and the idle loop read.
;
; A register driver (D5): kbd_init registers two handlers, one an ID.
;
;   - ID $B, the USB card (usb_irq): its key interrupt (IEN's USB_IRQ_KEY) on; on each, ISR cleared, then KEY read
;     and, if its strobe is set, KEYCLR touched and the character (bit 7 gone) queued. A release or a key that
;     cooks to nothing sets ISR with no strobe: nothing queued. KBCFG isn't touched: Pause/Break stays the NMI the
;     ROM routed and S2's take-over kept, so Break is oscall.s's nmi_k, never a key. The card's ID byte must be a
;     revision OODOS drives (kb_usbid: revision 2, $B2, or any later one, $B3 to $BF); without it the keyboard isn't
;     read and the banner says so. Caps Lock is a feature of the card's firmware (kb_usbcaps: firmware 1.1's
;     USB_FW_CAPS, read and set in LOCKS; OODOS 2.1), never of its revision.
;   - ID 6, the serial card (ser_irq): COM1's receive interrupt (IER's UART_IER_DATA, and OUT2 to let it out); on
;     each, every byte COM1's FIFO holds is queued while the queue has room. The card's other sources (the VIA, the LPT,
;     COM2 with no owner) aren't served: if the line is still held once ours are (ser_serve), COM2's and the VIA's interrupts are turned off and the IRQ is
;     counted and said as one no driver claims (irq.s's irq_count), as S3 did for the whole card; one still held
;     after that is irq.s's stuck card.
;
; The queue (PROPOSED, s-usbkbd.md): KQ_SIZE bytes, both sources' keys in the order they came; the interrupt
; handlers put, the main line (CON_IN, CON_STATUS, the idle loop) takes. (P3) A put wakes whoever sleeps for a key
; (sched.s's k_keywake: CON_IN's foreground, the kernel's console). kq_head and kq_tail are bytes that only
; count up (put and taken), so their difference is the keys waiting and neither side writes the other's; no
; interrupt need be held off to take a key. When it is full:
;
;   - the USB keyboard's key is dropped (the newest goes, the keys waiting stay in order) and counted in k_klost, a
;     word that stops at $FFFF; ^T says it. KEY holds one character and a new one replaces it, so the card can't be
;     made to wait;
;   - COM1's bytes are left in its FIFO and its receive interrupt turned off (kb_held), so the sender waits as the
;     UART fills (and a sender with flow control by RTS, later, can be told to); the first key taken turns it on
;     again. COM1 loses nothing to a full queue: a paste longer than the queue is echoed whole at the idle loop.
;
; With interrupts off, nothing comes into the queue by itself, so k_key and k_keyhit, called so, read the cards
; themselves (kb_poll) before they look: CON_STATUS from a program that has turned interrupts off still sees a key.
; The same is done for a source whose handler couldn't be registered (its ID taken: not at boot today).

        .include "kernel.inc"

        .bss
kq_buf:         .res    KQ_SIZE        ; the keys
kq_head:        .res    1              ; keys put, counting up (mod 256): the next one's slot, masked
kq_tail:        .res    1              ; keys taken, likewise
k_klost:        .res    2              ; keys dropped for a full queue; stops at $FFFF
kb_have:        .res    1              ; KB_ bits: the sources there
kb_on:          .res    1              ; KB_ bits: the sources on their interrupt
kb_held:        .res    1              ; KB_COM1: COM1's interrupt turned off for a full queue
kb_rec:         .res    IH_REC         ; a handler's record, for irq_register (which copies it)

        .code
        .a8
        .i16

; kbd_init: at boot, after con_init (COM1 set up, its interrupt off), interrupts on. COM1's and the USB card's
; handlers registered and their interrupts on. A, X and Y changed.
kbd_init:
        .a8
        .i16
        lda     #KB_COM1
        sta     kb_have
        stz     kb_on
        stz     kb_held
        ;  COM1: its receive interrupt, and OUT2, which lets the UART's interrupt out to the card.
        A16
        lda     #.loword(ser_irq)
        ldx     #^ser_irq
        jsr     kb_record
        .a8                            ; (kb_record's return)
        lda     #$06                   ; the serial card's ID
        ldx     #.loword(kb_rec)
        jsr     irq_register
        bcs     :+                     ; (taken: COM1 stays polled, by k_key)
        lda     #UART_IER_DATA
        sta     c1_ier                 ; (P6b) beside the transmit ring's THR-empty bit (console.s)
        sta     f:COM1 + UART_IER
        lda     #UART_MCR_DTR | UART_MCR_RTS | UART_MCR_OUT2
        sta     f:COM1 + UART_MCR
        lda     #KB_COM1
        tsb     kb_on
:       ;  The USB card, if it is the OO-2's: its key interrupt, what was pending and the strobe cleared first.
        jsr     kb_usbid
        bne     @done
        lda     #KB_USB
        tsb     kb_have
        A16
        lda     #.loword(usb_irq)
        ldx     #^usb_irq
        jsr     kb_record
        .a8                            ; (kb_record's return)
        lda     #$0B                   ; the USB card's ID
        ldx     #.loword(kb_rec)
        jsr     irq_register
        bcs     @done                  ; (taken: the keyboard polled, by k_key)
        lda     f:USB_KEYCLR           ; (any access clears the strobe: a key from before the boot isn't queued)
        lda     #USB_IRQ_ALL
        sta     f:USB_ISR
        lda     #USB_IRQ_KEY
        sta     f:USB_IEN
        lda     #KB_USB
        tsb     kb_on
@done:  rts

; kb_record: kb_rec for the handler at A (its low word, A 16 bits) and X (its bank): the kernel's handlers' direct
; page and data bank. Back with A 8 bits.
kb_record:
        .a16
        .i16
        sta     kb_rec + IH_CODE
        stx     kb_rec + IH_CODE + 2   ; the bank, and the 0 above it
        lda     k_idp
        sta     kb_rec + IH_DP
        A8
        lda     #OS_BANK
        sta     kb_rec + IH_DBR
        rts

; kbd_banner: the banner's line: where keys come from. A and X kept.
kbd_banner:
        .a8
        .i16
        pha
        phx
        ldx     #.loword(s_keys)
        jsr     k_puts
        lda     kb_have
        and     #KB_USB
        bne     :+
        ldx     #.loword(s_nousb)
        bra     :++
:       ldx     #.loword(s_usb)
:       jsr     k_puts
        plx
        pla
        rts

; --- the handlers (the dispatcher's: A the ID, D k_idp, the data bank the kernel's, interrupts off) -------------
; usb_irq: the card read (kb_usb).
usb_irq:
        .a8
        .i16
        jsr     kb_usb
        rtl

; ser_irq: the card's own sources served (ser_serve). If it still holds the line, it is a source no driver serves:
; COM2's and the VIA's interrupts off, the IRQ counted and said as irq_unclaimed's are; still held after serving it
; again, the card is stuck (fault_stuck).
ser_irq:
        .a8
        .i16
        jsr     ser_serve
        bcc     @done
        lda     so_own                 ; (S12a) COM2's interrupt is its owner's: left on
        bne     :+
        sta     f:COM2 + UART_IER
:       lda     #VIA_IRQ_T1 | VIA_IRQ_OTHERS
        sta     f:VIA_IER              ; bit 7 clear: these turned off
        lda     #$06
        jsr     irq_count
        jsr     ser_serve
        bcc     @done
        lda     #$06
        jml     fault_stuck            ; reported, halted: no return
@done:  rtl

; ser_serve: COM1's bytes queued, its transmit ring's sent (P6b), and COM2's the same while a program holds it (S12a),
; until the card lets the line go: carry clear. A byte that comes, or a FIFO that empties, after its source was looked
; at holds the line again, so it is looked at again: carry set only if it is held after SER_TRIES passes. A source
; served stays quiet for a character's time, several passes, so ours can't hold it that long. Interrupts off. A, X and
; Y changed.
SER_TRIES       = 8
ser_serve:
        .a8
        .i16
        lda     #SER_TRIES
        pha
@pass:  jsr     kb_com1
        jsr     c1_tx
        jsr     sio_irq
        lda     #$06
        jsr     k_polled
        bcc     @done
        lda     1,s
        dec     a
        sta     1,s
        bne     @pass
        sec
@done:  pla                            ; (the carry kept)
        rts

; kb_com1: every byte COM1's receive FIFO holds, queued, while the queue has room. Full: the rest stay in the FIFO,
; COM1's receive interrupt off and kb_held set, for k_key to turn it on again. Interrupts off. A and X changed.
kb_com1:
        .a8
        .i16
@next:  lda     kq_head
        sec
        sbc     kq_tail
        cmp     #KQ_SIZE
        bcs     @full
        lda     f:COM1 + UART_LSR
        and     #UART_LSR_DR
        beq     @done
        lda     f:COM1 + UART_RBR
        jsr     kq_put
        bra     @next
@full:  lda     c1_ier                 ; (P6b: the transmit ring's bit kept)
        and     #<~UART_IER_DATA
        sta     c1_ier
        sta     f:COM1 + UART_IER      ; (the line let go: the bytes wait in the FIFO)
        lda     #KB_COM1
        tsb     kb_held
@done:  rts

; kb_usb: the card's pass: ISR cleared (1s written back, before anything is read: an event after it interrupts
; again); (S12a) while a program holds the input device, its events (input.s's in_service); then KEY's character, if
; its strobe is set: the strobe cleared, the character the owner's events' (in_char) and, unless it took the
; console's keys, queued for the console. Interrupts off. A, X and Y changed.
kb_usb:
        .a8
        .i16
        lda     f:USB_ISR
        sta     f:USB_ISR
        pha
        lda     in_own
        beq     :+
        pla
        jsr     in_service
        pha
:       pla
        lda     f:USB_KEY
        bpl     :+                     ; no strobe: a release, or nothing new
        sta     f:USB_KEYCLR           ; any access clears it
        and     #$7F
        pha
        jsr     in_char
        pla
        bcs     :+                     ; the owner's alone
        jsr     kq_put
:       rts

; kq_put: A into the queue; dropped and counted if it is full. Only with interrupts off (a handler, or kb_poll).
; A and X changed.
kq_put:
        .a8
        .i16
        pha
        lda     kq_head
        sec
        sbc     kq_tail
        cmp     #KQ_SIZE
        bcs     @full
        A16
        lda     kq_head                ; (kq_tail above it: masked off)
        and     #KQ_SIZE - 1
        tax
        A8
        pla
        sta     kq_buf,x
        inc     kq_head                ; put after the key is in its slot: the taker reads kq_head first
        jmp     k_keywake              ; (P3) whoever sleeps for a key woken (sched.s)
@full:  pla
        A16
        lda     k_klost
        inc     a
        beq     :+                     ; stops at $FFFF
        sta     k_klost
:       A8
        rts
        .assert KQ_SIZE <= 128 && (KQ_SIZE & (KQ_SIZE - 1)) = 0, error, "kq_put: KQ_SIZE a power of 2, 128 at most"

; --- taking keys (the main line) ---------------------------------------------------------------------------------
; k_key: carry set and A the next key (8 bits), taken; carry clear, none waiting. X and Y kept.
k_key:
        .a8
        .i16
        jsr     kb_poll
        lda     kq_tail
        cmp     kq_head
        beq     @none
        phx
        A16
        lda     kq_tail                ; (kq_head above it: masked off)
        and     #KQ_SIZE - 1
        tax
        A8
        lda     kq_buf,x
        inc     kq_tail                ; taken after it is read: the slot is the putter's again
        plx
        pha
        lda     kb_held
        beq     :+
        jsr     kb_resume              ; room again: COM1's interrupt back on
:       pla
        sec
        rts
@none:  clc
        rts

; k_kflush: (S8) the keys waiting thrown away (a Break's: S4's P5, hw/future/s8-shell.md), COM1's interrupt back on
; if a full queue had held it. A changed; X and Y kept.
k_kflush:
        .a8
        .i16
        ILOCK   kbd
        lda     kq_head
        sta     kq_tail
        IUNLOCK kbd
        lda     kb_held
        beq     :+
        jsr     kb_resume
:       rts

; kb_resume: kb_held cleared and, if COM1 is on its interrupt, its receive interrupt turned on again (what waited in
; its FIFO then comes in). A changed.
kb_resume:
        .a8
        .i16
        ILOCK   kbd
        stz     kb_held
        lda     kb_on
        and     #KB_COM1
        beq     :+
        lda     c1_ier                 ; (P6b: the transmit ring's bit kept)
        ora     #UART_IER_DATA
        sta     c1_ier
        sta     f:COM1 + UART_IER
:       IUNLOCK kbd
        rts

; k_keyhit: carry set if a key is waiting; it stays in the queue. A changed; X and Y kept.
k_keyhit:
        .a8
        .i16
        jsr     kb_poll
        lda     kq_tail
        cmp     kq_head
        beq     :+
        sec
        rts
:       clc
        rts

; kb_usbid: A (8 bits) the USB card's ID byte, and Z set if it is a revision OODOS drives: 2 ($B2) or any later one,
; $B3 to $BF (module B, revision 2 to 15). A board revision keeps its registers' meanings and only adds (oo-2's
; hw/design.md, "The ID byte is the hardware", the owner, 2026-12-05), so a later one needs no new OODOS: it is
; driven as the revision 2 it extends (and boot.s's cards_new says so). What the card's firmware adds is found by its
; feature bits, never by the ID (kb_usbcaps). X and Y kept.
USB_ID_LAST     = USB_ID_V2 | $0F      ; $BF: module B's last revision
kb_usbid:
        .a8
        lda     f:USB_ID
        cmp     #USB_ID_V2
        bcc     @no                    ; below revision 2 (or another module)
        cmp     #USB_ID_LAST
        beq     @yes
        bcs     @no                    ; past module B
@yes:   sep     #$02                   ; Z set
        rts
@no:    rep     #$02                   ; Z clear
        rts

; kb_usbcaps: Z set if the USB card is one OODOS drives (kb_usbid) and its firmware has Caps Lock: USB_FWMAJ isn't
; IO_FW_NONE and USB_FWFEAT has USB_FW_CAPS (firmware 1.1 on: oo-2's hw/design.md, "The USB card's firmware"). Caps
; Lock is then LOCKS's bit 0, read and set, and the card lights it. A changed; X and Y kept.
kb_usbcaps:
        .a8
        jsr     kb_usbid
        bne     @no
        lda     f:USB_FWMAJ
        cmp     #IO_FW_NONE
        beq     @no                    ; no version registers: no features
        lda     f:USB_FWFEAT
        and     #USB_FW_CAPS
        beq     @no
        sep     #$02                   ; Z set
        rts
@no:    rep     #$02                   ; Z clear
        rts

; kb_poll: the cards read here, with interrupts held off, for each source that is there but not on its interrupt,
; or for both if the caller has interrupts off (then nothing comes in by itself). A changed; X and Y kept.
kb_poll:
        .a8
        .i16
        php                            ; the caller's P, put back at the end
        pla
        pha
        and     #$04                   ; the caller's I
        beq     :+
        lda     kb_have                ; off: every source there
        bra     :++
:       lda     kb_on
        eor     #KB_COM1 | KB_USB
        and     kb_have                ; on: those not on their interrupt
:       beq     @none
        phx
        ILOCK   kbd
        pha
        and     #KB_COM1
        beq     :+
        jsr     kb_com1
:       pla
        and     #KB_USB
        beq     :+
        jsr     kb_usb
:       IUNLOCK kbd
        plx
@none:  plp
        rts

        .rodata
s_keys:         .byte   "Keys: COM1", 0
s_usb:          .byte   " and the USB keyboard, by their interrupts, into one queue", $0D, $0A, 0
s_nousb:        .byte   " (no USB card: its ID isn't $B2 to $BF)", $0D, $0A, 0
