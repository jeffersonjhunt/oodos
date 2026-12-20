; kbd.s: the console's input (S4's P9, hw/future/s-usbkbd.md): the USB card's keyboard and COM1, each on its
; interrupt by S3's dispatcher, (2.13, oodos issue 95) each feeding its own terminal's key queue: the USB keyboard
; terminal 0's (the main screen's), COM1 its own terminal's (T_COM1), which CON_IN, CON_STATUS and the kernel's
; console read for the caller's terminal (PR_TERM; k_key's and k_keyhit's Y).
;
; A register driver (D5): kbd_init registers two handlers, one an ID.
;
;   - ID $B, the USB card (usb_irq): its key interrupt (IEN's USB_IRQ_KEY) on, and (2.10) its mouse's, for the
;     wheel's lines back and forward in the scrollback (kb_mouse, sb_wheel); on each, ISR cleared, then KEY read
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
; A queue (PROPOSED, s-usbkbd.md): KQ_SIZE bytes, (2.13) its source's keys in the order they came; the interrupt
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
;
; (2.8: hw/future/shell-programs.md, section 2) The editing keys as a terminal sends them. KEY's character follows the
; Apple's conventions (up $0B, down $0A, right $15, left $08), which a line editor can't tell from LF, ^U and
; Backspace, and Home, End and the page keys make none. So every pass also reads the card's raw events (kb_event:
; input.s's in_service hands it each one while a program holds the device; kb_usb reads them itself otherwise),
; keeping the modifiers and the key the card repeats. While the foreground asked for it (CON_MODE's CNM_KEYS, its
; record's PR_CMODE) and the console has its keys (no owner took them with INO_TAKE), a press of one of the ten
; editing keys queues the VT220's and xterm's sequence instead of the card's character (kb_ktab): up ESC [ A, down
; ESC [ B, right ESC [ C, left ESC [ D, Home ESC [ H, End ESC [ F, Insert ESC [ 2 ~, Delete ESC [ 3 ~, Page Up
; ESC [ 5 ~, Page Down ESC [ 6 ~; with Shift, Alt, Ctrl or the GUI key held, xterm's modified form, a parameter
; 1 + Shift + 2 Alt + 4 Ctrl + 8 GUI (Ctrl with left ESC [ 1 ; 5 D). The card's repeat of a held arrow or Delete (a
; character with no press in its pass) sends the sequence again. A sequence goes into the queue whole or, with no room
; for all of it, not at all (one key counted lost). Ctrl with Delete is the card's Reset: never sent. Every other
; process, and the foreground without the mode, gets KEY's characters as before.
;
; With interrupts off, nothing comes into the queue by itself, so k_key and k_keyhit, called so, read the cards
; themselves (kb_poll) before they look: CON_STATUS from a program that has turned interrupts off still sees a key.
; The same is done for a source whose handler couldn't be registered (its ID taken: not at boot today).

        .include "kernel.inc"

KB_SEQ          = 16                   ; (2.13) kb_seq's room: an answer of TERM.BIN's (t_ans), ESC [ 8 ; rows ; cols t

        .bss
kq_head:        .res    K_TERMS        ; keys put, counting up (mod 256): the next one's slot, masked; (2.13) a
                                       ;   terminal each, terminal 0's (the USB keyboard's) first
kq_tail:        .res    K_TERMS        ; keys taken, likewise
k_klost:        .res    2              ; keys dropped for a full queue; stops at $FFFF
kb_have:        .res    1              ; KB_ bits: the sources there
kb_on:          .res    1              ; KB_ bits: the sources on their interrupt
kb_held:        .res    1              ; KB_COM1: COM1's interrupt turned off for a full queue
kb_rec:         .res    IH_REC         ; a handler's record, for irq_register (which copies it)
kb_mods:        .res    1              ; (2.8) the modifiers held, from the card's events (MODS's bit order)
kb_last:        .res    1              ;   the pass's last press that may have made KEY's character, 0 none
kb_lastx:       .res    1              ;   bit 7: kb_last's sequence was queued, so its character isn't
kb_rep:         .res    1              ;   the key the card repeats (the last press that made a character), 0 none
kb_drop:        .res    1              ;   (2.13, oodos issue 158) bit 7: kb_event took this event, a terminal's switch
                                       ;   (vt_key): no owner's event either (input.s's in_service)
kb_vtk:         .res    1              ;   the F-key that switched, its release taken too; 0 none
kb_u:           .res    1              ;   kb_event's usage
kb_i:           .res    2              ;   an editing key's index in kb_ktab
kb_sn:          .res    2              ;   the sequence's length
kb_seq:         .res    KB_SEQ         ;   the sequence: at most ESC [ 6 ; 1 6 ~; (2.13) or an answer (kq_ans)
kb_t:           .res    1              ;   (2.13, oodos issue 158) kq_putnt's terminal
kb_j:           .res    2              ;   and its place in the sequence
c1_brec:        .res    2              ; (2.14, oodos issue 174) the record a break on COM1 marked to end, 0 none

        .segment "FARBSS": far
kq_buf:         .res    KQ_SIZE * K_TERMS ; (2.13) the keys: each terminal's KQ_SIZE (kq_at)

        .bss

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
        lda     f:USB_MODS             ; (2.8) the modifiers held now; the events keep them from here
        sta     kb_mods
        lda     f:USB_KEYCLR           ; (any access clears the strobe: a key from before the boot isn't queued)
        lda     f:USB_MX               ; (2.10) the latch: the mouse's movement and wheel from before the boot gone
        lda     #USB_IRQ_ALL
        sta     f:USB_ISR
        lda     #KB_USBIEN             ; (2.10) the key's, and the mouse's for the wheel (sb_wheel)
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
        jsr     k_putf
        lda     kb_have
        and     #KB_USB
        bne     :+
        ldx     #.loword(s_nousb)
        bra     :++
:       ldx     #.loword(s_usb)
:       jsr     k_putf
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
        phy
        ldy     #T_COM1                ; (2.13) COM1's terminal's queue
@next:  lda     kq_head + T_COM1
        sec
        sbc     kq_tail + T_COM1
        cmp     #KQ_SIZE
        bcs     @full
        lda     f:COM1 + UART_LSR
        bit     #UART_LSR_BI           ; (2.14, oodos issue 174) a break: its 0 byte read and dropped, Break for COM1
        bne     @brk
        and     #UART_LSR_DR
        beq     @done
        lda     f:COM1 + UART_RBR
        jsr     kq_putt
        bra     @next
@brk:   lda     f:COM1 + UART_RBR
        jsr     c1_brk
        bra     @next
@full:  lda     c1_ier                 ; (P6b: the transmit ring's bit kept)
        and     #<~UART_IER_DATA
        sta     c1_ier
        sta     f:COM1 + UART_IER      ; (the line let go: the bytes wait in the FIFO)
        lda     #KB_COM1
        tsb     kb_held
@done:  ply
        rts

; c1_brk: (2.14, oodos issue 174) a break received on COM1 (a terminal's "Send Break"): Break for COM1's foreground
; (k_fg's T_COM1 entry), which is marked to end as KILL marks it (SF_KILL alone: E_BREAK and PW_BREAK, "NAME: ended by
; Break", but no Break's note, so never twice for the monitor, which stays the main screen's). The switch flag set, so
; a program in its own code ends at this interrupt's exit (sched.s's k_iexit); in a call, at its return or wait. Its
; record kept (c1_brec) for prog_end to throw away COM1's keys typed ahead (c1_kend). OODOS's own (no shell on COM1):
; nothing. Interrupts off. A changed; X and Y kept.
c1_brk:
        .a8
        .i16
        phx
        A16
        ldx     k_fg + 2 * T_COM1
        lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        bne     @ret
        stx     c1_brec
        lda     #SF_KILL
        jsr     k_mark
        A8
        lda     #1
        sta     K_RESCHED
@ret:   A8
        plx
        rts

; c1_kend: (2.14, oodos issue 174) a program's end (prog_end, record X): if a break on COM1 marked it (c1_brec, and its
; SF_KILL: not a record the break came too late for, used again since), COM1's keys typed ahead thrown away, as Break's
; are on the main screen, so what was typed for it doesn't reach the shell. A8 XY16; A changed, X and Y kept.
c1_kend:
        .a8
        .i16
        cpx     c1_brec
        bne     @ret
        ILOCK   kbd
        A16
        stz     c1_brec
        A8
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     @drop
        lda     kq_head + T_COM1
        sta     kq_tail + T_COM1
@drop:  IUNLOCK kbd
        lda     kb_held
        beq     @ret
        jsr     kb_resume              ; (room again: COM1's interrupt back on)
@ret:   rts

; kb_usb: the card's pass: ISR cleared (1s written back, before anything is read: an event after it interrupts
; again); (2.10) the mouse's wheel for the scrollback, when no owner's events take the mouse (kb_mouse); (S12a) while
; a program holds the input device, its events (input.s's in_service, which hands each key event to kb_event), else
; (2.8) the card's events read here for kb_event alone; then KEY's character, if its strobe is set: the strobe
; cleared, the character the owner's events' (in_char) and, unless it took the console's keys, queued for the console
; (kb_char: or its key's sequence instead). Interrupts off. A, X and Y changed.
kb_usb:
        .a8
        .i16
        stz     kb_last
        lda     f:USB_ISR
        sta     f:USB_ISR
        jsr     kb_mouse               ; (2.10) the wheel, when the mouse isn't the owner's events' (A kept)
        pha
        jsr     in_sown                ; ((2.13, oodos issue 158) the shown terminal's owner)
        beq     :+
        pla
        jsr     in_service             ; (A ISR's bits)
        bra     @key
:       pla
@evs:   lda     f:USB_EVCOUNT          ; (2.8) no owner: the events, for the modifiers and the editing keys
        cmp     #2
        bcc     @key
        lda     f:USB_EVENT
        sta     kb_u
        lda     f:USB_EVENT
        asl     a                      ; (the release bit into the carry)
        lda     kb_u
        jsr     kb_event
        bra     @evs
@key:   lda     f:USB_KEY
        bpl     @done                  ; no strobe: a release, or nothing new
        sta     f:USB_KEYCLR           ; any access clears it
        and     #$7F
        pha
        jsr     in_char
        pla
        bcs     @took                  ; the owner's alone
        jmp     kb_char
@took:  lda     kb_last                ; (the key the card repeats, all the same)
        beq     @done
        sta     kb_rep
@done:  rts

; --- (2.8) the editing keys ---------------------------------------------------------------------------------------
; kb_event: A (8 bits) a key event's usage, carry set for a release (the card's FIFO's, in order; input.s's in_service
; or kb_usb, interrupts off). The modifiers kept; a press noted as the pass's last (kb_last) unless it makes no
; character; an editing key's press queued as its sequence for a foreground that asked (kb_send). A changed; X and Y
; kept.
kb_event:
        .a8
        .i16
        phx
        phy
        stz     kb_drop
        sta     kb_u
        bcs     @up
        cmp     #$E0
        bcs     @modon
        jsr     vt_key                 ; ((2.13, oodos issue 158) Ctrl+Alt+F1 to F4: the terminals' switch)
        bcs     @done
        jsr     sb_key                 ; (2.10) the console's scrollback's keys
        bcc     @key
        cmp     #KB_ESC                ; taken: Up's, Down's and Esc's character with it, in this pass (and the
        beq     :+                     ;   card's repeat of Up and Down, kb_char's)
        jsr     kb_find
        bcc     @done
        lda     kb_kchr,x
        beq     @done
:       lda     kb_u
        sta     kb_last
        lda     #$80
        sta     kb_lastx
        bra     @done
@key:   jsr     kb_find
        bcs     @edit
        lda     kb_u                   ; any other key: it may make a character
        sta     kb_last
        stz     kb_lastx
        bra     @done
@edit:  lda     kb_kchr,x
        beq     :+                     ; Home, End, Insert and the page keys make none
        lda     kb_u
        sta     kb_last
        stz     kb_lastx
:       jsr     kb_send
        bcc     @done
        ldx     kb_i
        lda     kb_kchr,x
        beq     @done
        lda     #$80                   ; its character, coming in this pass, isn't the console's
        sta     kb_lastx
        bra     @done
@up:    cmp     #$E0
        bcs     @modoff
        cmp     kb_vtk                 ; ((2.13) the switch's F-key let go: taken too)
        bne     :+
        stz     kb_vtk
        lda     #$80
        sta     kb_drop
        bra     @done
:       cmp     kb_rep
        bne     @done
        stz     kb_rep                 ; the key that repeats let go
        bra     @done
@modon: jsr     kb_mod
        tsb     kb_mods
        bra     @done
@modoff:
        jsr     kb_mod
        trb     kb_mods
@done:  ply
        plx
        rts

; vt_key: (2.13, oodos issue 158) A (8 bits) a press's usage: Ctrl+Alt+F1 to F4 (either Ctrl, either Alt) asks the
; kernel's thread to show terminal 0 to 3 (console.s's vt_req; run.s's vt_go does it), and the event is taken (kb_drop:
; no program's, no character the console's), carry set; unless a program holds the display (VID_OPEN: the keys are
; its) or TERM.BIN isn't up. Else carry clear. Interrupts off. A kept; X and Y changed.
vt_key:
        .a8
        .i16
        cmp     #KB_F1
        bcc     @no
        cmp     #KB_F1 + K_VTS
        bcs     @no
        pha
        lda     kb_mods
        and     #KB_CTRLS
        beq     @no1
        lda     kb_mods
        and     #KB_ALTS
        beq     @no1
        lda     vd_owner
        bne     @no1
        bit     term_up
        bpl     @no1
        lda     1,s
        sta     kb_vtk
        sta     kb_last                ; (its character, if any, not the console's)
        sec
        sbc     #KB_F1
        ora     #$80
        sta     vt_req
        lda     #$80
        sta     kb_drop
        sta     kb_lastx
        A16                            ; the kernel's thread woken (it waits on its own record)
        ILOCK   sched
        ldx     #.loword(k_procs)
        jsr     k_wchild
        IUNLOCK sched
        A8
        pla
        sec
        rts
@no1:   pla
@no:    clc
        rts

; kb_mod: A (8 bits) a modifier's usage, $E0-$E7: A its bit in MODS's order. X changed.
kb_mod:
        .a8
        .i16
        A16
        and     #$0007
        tax
        A8
        lda     kb_mbit,x
        rts

; kb_char: A (8 bits) KEY's character, the console's (in_char said so). Its press in this pass: the key the card
; repeats from now, and the character queued unless its sequence was (kb_lastx). No press: the card's repeat of
; kb_rep, queued as its sequence if it is an editing key and the foreground asked, else as it is. A, X and Y changed.
kb_char:
        .a8
        .i16
        pha
        lda     kb_last
        beq     @rep
        sta     kb_rep
        bit     kb_lastx
        bmi     @drop
        bra     @put
@rep:   lda     kb_rep
        beq     @put
        jsr     sb_key                 ; (2.10) held with Shift, the scrollback's still
        bcs     @drop
        jsr     kb_find
        bcc     @put
        jsr     kb_send
        bcs     @drop
@put:   pla
        jmp     kq_put
@drop:  pla
        rts

; sb_key: (2.10) A (8 bits) a key's usage, pressed or repeated by the card (interrupts off): the console's
; scrollback's keys taken while the screen is the console's (sc_on: no program holds the display) and the console has
; its keys (kb_mine: no foreground took them with INO_TAKE), its scrollback up. Shift alone held with Page Up, Page
; Down, Up or Down: a page (the screen's rows less one) or a line back or forward asked of console.s (sb_req, done by the next console call's
; sb_run), and carry set: the key goes no further, to the queue or as its sequence. Looking back (or asked to), Esc
; asks for the end and is taken too; any other key asks for the end and goes on as ever (carry clear). Else carry
; clear, nothing done. A, X and Y kept.
sb_key:
        .a8
        .i16
        pha
        phx
        bit     sb_up
        bpl     @no
        lda     f:OS_DP + sc_on        ; (the kernel's direct page's: a handler runs on k_idp's)
        bpl     @no
        jsr     kb_mine
        bcc     @no
        lda     kb_mods
        and     #KB_SHIFTS
        beq     @other
        lda     kb_mods
        and     #<~KB_SHIFTS
        bne     @other                 ; (Shift with Ctrl, Alt or GUI: not the scrollback's)
        lda     3,s                    ; the usage
        ldx     #0
:       cmp     sb_ktab,x
        beq     @move
        inx
        inx
        inx
        cpx     #SB_KEYS * 3
        bcc     :-
@other: A16                            ; another key: looking back (or asked to), the end asked for
        lda     sb_req
        bne     @end
        lda     f:sb_back              ; (2.11) TERM.BIN's (term.s), there while sb_up is
        beq     @no16
        A8
        bit     sb_end
        A16
        bmi     @no16                  ; (the end asked for already: this key is the program's)
@end:   stz     sb_req
        A8
        lda     #$80
        sta     sb_end
        jsr     k_keywake
        lda     3,s
        cmp     #KB_ESC
        bne     @no
        bra     @yes                   ; Esc: taken
@move:  A16
        lda     sb_kdel,x              ; the lines asked for, added to what is asked already: (2.12, oodos issue 94)
        cpx     #2 * 3                 ;   a page is the screen's rows less the bar's, back (+) or forward (-)
        bcs     :+
        lda     sc_nrow
        dec     a
        cpx     #0
        beq     :+
        eor     #$FFFF
        inc     a
:       clc
        adc     sb_req
        sta     sb_req
        A8
        jsr     k_keywake              ; (P3) whoever sleeps for a key woken: the console call that does it
@yes:   plx
        pla
        sec
        rts
@no16:  A8
@no:    plx
        pla
        clc
        rts

; kb_mouse: (2.10, oodos issue 74) A (8 bits) ISR's bits, from kb_usb's pass (interrupts off). The mouse's
; interrupt is on whoever holds the input (KB_USBIEN), for the wheel: if it came and no owner's events take the mouse
; (no owner, or one without INK_MOUSE), MX latched here, its movement let go as before, and MWHEEL handed to sb_wheel.
; An owner with INK_MOUSE latches it itself (input.s's in_service), its IEK_MOUSE event as ever, and hands the wheel on
; the same way. A, X and Y kept.
kb_mouse:
        .a8
        .i16
        pha
        and     #USB_IRQ_MOUSE
        beq     @ret
        jsr     in_sown                ; ((2.13, oodos issue 158) the shown terminal's)
        beq     :+
        jsr     in_skinds
        and     #INK_MOUSE
        bne     @ret                   ; (the owner's events': in_service's)
:       lda     f:USB_MX               ; the latch
        lda     f:USB_MWHEEL
        jsr     sb_wheel
@ret:   pla
        rts

; sb_wheel: (2.10, oodos issue 74) A (8 bits) the wheel's steps since the last latch (MWHEEL, signed: less than 0
; up, toward the top), from the card's pass (interrupts off): a step a line, up back and down forward, asked of
; console.s as Shift+Up and Shift+Down ask (sb_req, done by the next console call's sb_run), when sb_key would take
; those: the scrollback up, the screen the console's (sc_on) and the console has its keys (kb_mine). Else nothing:
; the wheel is the program's alone. Nothing is taken from an owner's events: its IEK_MOUSE keeps its IE_Z either way.
; A, X and Y kept.
sb_wheel:
        .a8
        .i16
        pha
        cmp     #0
        beq     @no
        bit     sb_up
        bpl     @no
        lda     f:OS_DP + sc_on        ; (the kernel's direct page's: a handler runs on k_idp's)
        bpl     @no
        jsr     kb_mine
        bcc     @no
        lda     1,s                    ; the steps, made a word
        A16
        and     #$00FF
        cmp     #$0080
        bcc     :+
        ora     #$FF00                 ; (less than 0)
:       eor     #$FFFF                 ; negated: up (less than 0) is lines back (more than 0)
        inc     a
        clc
        adc     sb_req                 ; added to what is asked already
        sta     sb_req
        A8
        jsr     k_keywake              ; whoever sleeps for a key woken: the console call that does it
@no:    pla
        rts

; kb_mine: carry set if the console has its keys: no owner of the input device that took them with INO_TAKE is the
; foreground (kb_want's second half). A changed; X and Y kept.
kb_mine:
        .a8
        .i16
        jsr     in_takes               ; ((2.13, oodos issue 158) the shown terminal's)
        bcs     @no
        sec
        rts
@no:    clc
        rts

; kb_find: A (8 bits) a usage: carry set and X its index in kb_ktab if it is one of the editing keys, else carry
; clear. A kept.
kb_find:
        .a8
        .i16
        ldx     #0
:       cmp     kb_ktab,x
        beq     @yes
        inx
        cpx     #KB_KEYS
        bcc     :-
        clc
        rts
@yes:   stx     kb_i
        sec
        rts

; kb_send: the editing key kb_i pressed (or repeated): if the foreground asked for CNM_KEYS and the console has its
; keys, its sequence queued whole (or, without room, counted as one key lost) and carry set; else carry clear and
; nothing done. A, X and Y changed.
kb_send:
        .a8
        .i16
        jsr     kb_want
        bcs     :+
        rts
:       lda     kb_mods
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        ora     kb_mods
        A16
        and     #$000F                 ; bit 0 Ctrl, 1 Shift, 2 Alt, 3 GUI (left or right)
        tay
        A8
        ldx     kb_i
        lda     kb_ktab,x
        cmp     #$4C                   ; Ctrl with Delete: the card's Reset, no key
        bne     :+
        tya
        lsr     a
        bcc     :+
        clc                            ; (Ctrl) not sent
        rts
:       lda     #$1B
        sta     kb_seq
        lda     #'['
        sta     kb_seq + 1
        ldx     kb_i
        lda     kb_knum,x              ; ESC [ n ~, or ESC [ X
        ldx     #2
        cmp     #0
        beq     :+
        sta     kb_seq,x
        inx
        bra     @mods
:       lda     kb_mtab,y
        beq     @fin                   ; no modifier: ESC [ X
        lda     #'1'
        sta     kb_seq,x
        inx
@mods:  lda     kb_mtab,y              ; ; and 1 + the modifiers, if any
        beq     @fin
        lda     #';'
        sta     kb_seq,x
        inx
        lda     kb_mtab,y
        inc     a
        cmp     #10
        bcc     :+
        sbc     #10
        pha
        lda     #'1'
        sta     kb_seq,x
        inx
        pla
:       ora     #'0'
        sta     kb_seq,x
        inx
@fin:   phx
        ldx     kb_i
        lda     kb_kfin,x
        plx
        sta     kb_seq,x
        inx
        stx     kb_sn
        jsr     kq_putn
        sec
        rts

; kb_want: carry set if the foreground (on the CPU or asleep) asked for CNM_KEYS and the console has its keys (no
; owner of the input device that took them with INO_TAKE is the foreground). A and X changed.
kb_want:
        .a8
        .i16
        ldx     k_fgv                  ; ((2.13, oodos issue 158) the shown terminal's foreground)
        lda     a:PR_CMODE,x
        and     #<CNM_KEYS
        beq     @no
        jsr     in_takes
        bcs     @no
        sec
        rts
@no:    clc
        rts

; kq_putn: kb_sn bytes of kb_seq into the shown terminal's queue ((2.13, oodos issue 158) vt_show's: the USB keyboard's; (2.13) and TERM.BIN's answers, kq_ans),
; all of them, or (no room for all) none and one key counted lost. Interrupts off. A, X and Y changed.
kq_putn:
        .a8
        .i16
        lda     vt_show                ; ((2.13, oodos issue 158) the shown terminal's)
        sta     kb_t
kq_putnt:                              ; ((2.13) kq_ans's: terminal kb_t's)
        A16
        lda     kb_t
        and     #$00FF
        tay
        A8
        lda     kq_head,y
        sec
        sbc     kq_tail,y
        clc
        adc     kb_sn
        cmp     #KQ_SIZE + 1
        bcs     @full
        stz     kb_j
        stz     kb_j + 1
:       lda     kq_head,y
        jsr     kq_at
        phy
        ldy     kb_j
        lda     kb_seq,y
        ply
        sta     f:kq_buf,x
        lda     kq_head,y              ; each put after it is in its slot: the taker reads kq_head first
        inc     a
        sta     kq_head,y
        inc     kb_j
        lda     kb_j
        cmp     kb_sn
        bcc     :-
        jmp     k_keywakt
@full:  A16
        lda     k_klost
        inc     a
        beq     :+                     ; stops at $FFFF
        sta     k_klost
:       A8
        rts

; kq_put: A into the shown terminal's queue (vt_show's: the USB keyboard's); (2.13) kq_putt: into terminal Y's (16 bits). Dropped and
; counted if it is full. Only with interrupts off (a handler, or kb_poll). A and X changed; Y kept.
kq_put:
        .a8
        .i16
        phy
        pha
        A16
        lda     vt_show                ; ((2.13, oodos issue 158) the shown terminal's)
        and     #$00FF
        tay
        A8
        pla
        jsr     kq_putt
        ply
        rts
kq_putt:
        .a8
        .i16
        pha
        lda     kq_head,y
        sec
        sbc     kq_tail,y
        cmp     #KQ_SIZE
        bcs     @full
        lda     kq_head,y
        jsr     kq_at
        pla
        sta     f:kq_buf,x
        lda     kq_head,y
        inc     a
        sta     kq_head,y              ; put after the key is in its slot: the taker reads kq_head first
        jmp     k_keywakt              ; (P3) whoever sleeps for a key woken (sched.s): (2.13) for terminal Y's
@full:  pla
        A16
        lda     k_klost
        inc     a
        beq     :+                     ; stops at $FFFF
        sta     k_klost
:       A8
        rts
        .assert KQ_SIZE <= 128 && (KQ_SIZE & (KQ_SIZE - 1)) = 0, error, "kq_put: KQ_SIZE a power of 2, 128 at most"

; kq_at: (2.13) X the slot in kq_buf of terminal Y's (16 bits) count A (8 bits: its head or its tail): Y x KQ_SIZE + A
; mod KQ_SIZE, made without a variable, so a handler and the main line may both use it. A changed; Y kept.
kq_at:
        .a8
        .i16
        and     #KQ_SIZE - 1
        xba                            ; (the count, the high byte's for now)
        tya
        lsr     a                      ; Y x 128's high byte; its low byte's bit 7 in the carry
        xba
        bcc     :+
        ora     #$80
:       tax                            ; (all 16 bits: X is 16)
        rts
        .assert KQ_SIZE = 128, error, "kq_at: Y x KQ_SIZE as Y x 128"

; kq_ans: (2.13, oodos issue 95) TERM.BIN's answer (group 3 of the escape codes), t_ansn bytes of t_ans, put into
; terminal 0's queue whole as kq_putn puts a key's sequence. From the main line (TERM.BIN, by its KCALL of the far
; stub console.s's kt_kq_ans). A, X and Y changed.
kq_ans:
        .a8
        .i16
        ILOCK   kbd
        lda     f:t_ansn
        sta     kb_sn
        stz     kb_sn + 1
        ldx     #0
:       cpx     kb_sn
        bcs     :+
        lda     f:t_ans,x
        sta     kb_seq,x
        inx
        bra     :-
:       lda     vt_at                  ; ((2.13, oodos issue 158) the terminal TERM.BIN answers for)
        sta     kb_t
        jsr     kq_putnt
        IUNLOCK kbd
        rts

; --- taking keys (the main line) ---------------------------------------------------------------------------------
; k_key: carry set and A the next key (8 bits) of (2.13) terminal Y's (16 bits) queue, taken; carry clear, none
; waiting. X and Y kept.
k_key:
        .a8
        .i16
        jsr     kb_poll
        lda     kq_tail,y
        cmp     kq_head,y
        beq     @none
        phx
        jsr     kq_at
        lda     f:kq_buf,x
        pha
        lda     kq_tail,y
        inc     a
        sta     kq_tail,y              ; taken after it is read: the slot is the putter's again
        pla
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

; k_kflush: (S8) the keys waiting thrown away (a Break's: S4's P5, hw/future/s8-shell.md): (2.13) the shown terminal's,
; the USB keyboard's, Break's own. A changed; X and Y kept.
k_kflush:
        .a8
        .i16
        ILOCK   kbd
        phy
        A16
        lda     vt_show                ; ((2.13, oodos issue 158) the shown terminal's)
        and     #$00FF
        tay
        A8
        lda     kq_head,y
        sta     kq_tail,y
        ply
        IUNLOCK kbd
        rts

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

; k_keyhit: carry set if a key is waiting in (2.13) terminal Y's queue; it stays there. A changed; X and Y kept.
k_keyhit:
        .a8
        .i16
        jsr     kb_poll
        lda     kq_tail,y
        cmp     kq_head,y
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
; IO_FW_NONE and USB_FWFEAT has USB_FW_CAPS (firmware 1.1; not 1.2, which keeps none: oo-2's hw/design.md, "The USB
; card's firmware"). Caps Lock is then LOCKS's bit 0, read and set, and the card lights it. A changed; X and Y kept.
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
; (2.8) The editing keys: their HID usages, whether the card makes a character for them (and so repeats them), the
; number of their ESC [ n ~ form (0: ESC [ X), and their final character.
KB_KEYS         = 10
kb_ktab:        .byte   $52, $51, $4F, $50, $4A, $4D, $49, $4C, $4B, $4E
kb_kchr:        .byte   1,   1,   1,   1,   0,   0,   0,   1,   0,   0
kb_knum:        .byte   0,   0,   0,   0,   0,   0,   '2', '3', '5', '6'
kb_kfin:        .byte   'A', 'B', 'C', 'D', 'H', 'F', '~', '~', '~', '~'
; xterm's modifier parameter less 1, for kb_send's bits (Ctrl 1, Shift 2, Alt 4, GUI 8): Shift 1, Alt 2, Ctrl 4, GUI 8.
kb_mtab:        .byte   0, 4, 1, 5, 2, 6, 3, 7, 8, 12, 9, 13, 10, 14, 11, 15
kb_mbit:        .byte   $01, $02, $04, $08, $10, $20, $40, $80 ; a modifier's usage ($E0-$E7) as its MODS bit
; (2.10) The scrollback's keys with Shift (sb_key): a usage, then the lines asked for (+ back, - forward), a word;
; (2.12) Page Up and Page Down first, their lines the screen's rows less one (sb_key), the words here unused.
KB_ESC          = $29                  ; Esc's usage
KB_SHIFTS       = $22                  ; MODS's left and right Shift
KB_CTRLS        = $11                  ; (2.13, oodos issue 158) MODS's left and right Ctrl,
KB_ALTS         = $44                  ;   and Alt
KB_F1           = $3A                  ;   F1's usage (F2 to F4 after it)
sb_ktab:        .byte   $4B
                .word   0              ; Page Up
                .byte   $4E
                .word   0              ; Page Down
                .byte   $52
                .word   1              ; Up
                .byte   $51
                .word   .loword(-1)    ; Down
SB_KEYS         = (* - sb_ktab) / 3
sb_kdel         = sb_ktab + 1
        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_keys:         .byte   "Keys: COM1", 0        ; (2.13: each its own terminal's)
s_usb:          .byte   " and the USB keyboard, by their interrupts, each to its terminal", $0D, $0A, 0
s_nousb:        .byte   " (no USB card: its ID isn't $B2 to $BF)", $0D, $0A, 0
