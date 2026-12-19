; input.s: group $12, input (stage S12a: hw/future/s12a-devices.md): the USB card's raw key events, its mouse, its
; gamepads and the game port, as fixed-size event records (os.inc's IE_) in a queue of their own, apart from the
; console's key queue (S4's P9's P2: "S12's raw events are a separate path").
;
; The card is kbd.s's: its handler (usb_irq, or kb_poll with interrupts off) calls in_service with ISR's bits while a
; program holds the device (each key event handed to kbd.s's kb_event too: 2.8's editing keys), then in_char with KEY's character, if there is one. So one driver reads the card, and the
; console's keys and the events come from the same pass:
;
;   - the keys: every event in the card's FIFO (a HID usage, then its flags: bit 7 a release) becomes an IEK_KEY
;     event with the modifiers as they stand after it (kept here from the FIFO's own $E0-$E7 events, so each event's
;     are those of its moment, not of the pass), and KEY's character, made by the card in the same moment as the
;     press, is put in the pass's last press (IEF_CHAR). A character with no press in its pass is the card's repeat:
;     an IEK_KEY event of its own, IEF_REPEAT, with the usage held;
;   - the mouse (ISR's mouse bit): MX latched, with MY and MWHEEL, and MBTN: one IEK_MOUSE event;
;   - the game port (its bit): the buttons, if they changed, with the four paddles as they are;
;   - the gamepads (their bit): each pad whose buttons changed, its number in IE_UNIT and the bits that changed in IE_X;
;   - a device plugged in or out (its bit): DEVICES and PADS.
;
; Each event's time is the millisecond mirror's at the pass (k_ms_read). A kind not enabled (IN_ENABLE) makes no
; event, and its interrupt is off. The queue: IN_QUEUE records of IE_SIZE bytes; iq_head and iq_tail count up as
; kbd.s's do, the handler puts, the main line takes. A full queue drops the newest event and counts it (iq_lost); the
; next event put carries IEF_LOST.
;
; The console's keys (PROPOSED, P3): the card's character still goes to the console's queue, as it does with no
; owner, unless the owner opened with INO_TAKE and it is the foreground (k_fg): then the character is in its events
; only. A child it runs (PROC_RUN) has the console's keys as usual. Break stays the card's NMI (KBCFG's bit 7 isn't
; touched).
;
; The open saves what the owner may change (REPEAT, KBCFG, MCTRL, MAXX, MAXY; LEDS, which can't be read, as the
; kernel last wrote it); the close, or the owner's end (in_end, from dev_end), puts them back, turns the card's
; interrupts back to the key's alone and empties the queue.
;
; Caps Lock (interface 3, OODOS 2.1; hw/future/caps-lock.md): on a USB card whose firmware has Caps Lock (kb_usbcaps:
; feature bit 0, USB_FW_CAPS, firmware 1.1 on), Caps Lock is LOCKS's bit 0, read and set there, and the card drives
; its light. The open saves LOCKS beside KBCFG, and the close puts it back, so the owner's Caps Lock goes back with
; the rest (KBCFG is saved and put back whole, as 2.0 does: Caps Lock isn't in it). IN_CONFIG's ICW_CAPS sets it from
; ICB_CAPS (a block of 14 bytes), and the fill gives it (ICC_ON). ICB_LEDS stays 2.0's, what was last set: its bit 1
; still goes to LEDS, which such a card ignores for the light. Without the feature (an unversioned card, or firmware
; 1.0) the card neither reads nor sets Caps Lock: ICW_CAPS is refused with E_NODEV, nothing set, and the fill gives
; ICC_NONE.
;
; S12e (hw/future/s12e-loads-events.md): one more kind, INK_SOUND, the sound card's events (IEK_SOUND), for an owner
; that holds the sound card too. They come from sound.s (its handler, or the main line's dp_wait) by in_sound, into
; the same queue; sound.s asks the card for them while snd_listen says someone is listening, which the open, the
; close, IN_ENABLE and the end here ask it again. INK_SOUND is no USB card's bit: it is kept out of IEN and ISR.

        .include "kernel.inc"
        .macpack longbranch

IN_PERSON       = INO_TAKE | INK_KEY | INK_MOUSE | INK_GAME | INK_PAD ; (build 42) what only the foreground's person can do

        .bss
in_own:         .res    1              ; the owner's process ID, 0 for none
in_flags:       .res    1              ; bit 7: INO_TAKE
in_kinds:       .res    1              ; INK_ bits enabled
in_mods:        .res    1              ; the modifiers, from the events
in_held:        .res    1              ; the usage the card repeats: the last press that made a character, 0 none
in_game:        .res    1              ; the game port's buttons last seen
in_pads:        .res    8              ; each gamepad's buttons last seen
in_isr:         .res    1              ; in_service: ISR's bits
in_ev:          .res    2              ;   the FIFO's event: its usage, then its flags
in_n:           .res    2              ;   a count
in_leds:        .res    1              ; LEDS as the kernel last wrote it (0 from the boot: the card's reset)
sv_repeat:      .res    1              ; saved at the open
sv_kbcfg:       .res    1
sv_locks:       .res    1              ; LOCKS at the open, with the Caps Lock feature; $FF without it
sv_mctrl:       .res    1
sv_leds:        .res    1
sv_maxx:        .res    2
sv_maxy:        .res    2
iq_buf:         .res    IN_QUEUE * IE_SIZE
iq_head:        .res    1              ; events put, counting up
iq_tail:        .res    1              ; events taken
iq_lost:        .res    2              ; events dropped for a full queue since the open; stops at $FFFF
iq_lostf:       .res    1              ; bit 7: one was dropped since the last put
iq_f:           .res    1              ; (P6b) 1: an event put since IN_READ found the queue empty (os_waitc's condition)
iq_press:       .res    2              ; the pass's last press's slot in iq_buf, $FFFF none, $FFFE dropped (full)
ie_rec:         .res    IE_SIZE        ; the event being made
ie_now:         .res    4              ; the pass's time
in_blk:         .res    ISB_SIZE       ; IN_STATUS's and IN_CONFIG's block, made here and copied
is_n:           .res    2              ; (S12e) in_sound's: the card's payload's bytes
        .assert ISB_SIZE >= ICB_SIZE, error, "in_blk: room for IN_CONFIG's block"
        .assert IN_QUEUE * IE_SIZE <= $FFFF && (IN_QUEUE & (IN_QUEUE - 1)) = 0 && IN_QUEUE <= 128, error, "IN_QUEUE"

        .code

; --- the handler's side (interrupts off; any D: absolute addresses only) ----------------------------------------
; in_service: A (8 bits) ISR's bits, already cleared on the card; a program holds the device. Every event the card
; has for the kinds enabled, queued. A, X and Y changed.
in_service:
        .a8
        .i16
        sta     in_isr
        jsr     k_ms_read
        stx     ie_now
        sty     ie_now + 2
        ldx     #$FFFF
        stx     iq_press
        ;  The keys: the FIFO's pairs (never split: the card drops a whole event when it is full).
@key:   lda     f:USB_EVCOUNT
        cmp     #2
        bcs     :+
        jmp     @mouse
:       lda     f:USB_EVENT
        sta     in_ev
        lda     f:USB_EVENT
        sta     in_ev + 1
        asl     a                      ; (2.8) kbd.s's too: the modifiers and the editing keys (the release bit the
        lda     in_ev                  ;   carry)
        jsr     kb_event
        lda     in_ev
        cmp     #$E0
        bcc     @plain
        A16
        and     #$0007                 ; a modifier: its bit in in_mods
        tax
        A8
        lda     mod_bit,x
        bit     in_ev + 1
        bmi     :+
        tsb     in_mods
        bra     @event
:       trb     in_mods
        bra     @event
@plain: bit     in_ev + 1
        bpl     @event
        cmp     in_held                ; the key that repeats let go
        bne     @event
        stz     in_held
@event: lda     in_kinds
        and     #INK_KEY
        beq     @key
        jsr     ie_start
        lda     #IEK_KEY
        sta     ie_rec + IE_KIND
        lda     in_ev
        sta     ie_rec + IE_CODE
        bit     in_ev + 1
        bpl     :+
        lda     #IEF_UP
        sta     ie_rec + IE_FLAGS
:       jsr     iq_put
        bit     in_ev + 1              ; a press that isn't a modifier: the character, if any, is its
        bmi     @key
        lda     in_ev
        cmp     #$E0
        bcs     @key
        sta     in_held                ; the key the card repeats
        cpx     #$FFFF
        bne     :+
        dex                            ; dropped: its character goes with it ($FFFE)
:       stx     iq_press
        jmp     @key
        ;  The mouse: MX's low byte latches MX, MY and MWHEEL.
@mouse: lda     in_isr
        and     in_kinds
        and     #USB_IRQ_MOUSE
        beq     @game
        jsr     ie_start
        lda     #IEK_MOUSE
        sta     ie_rec + IE_KIND
        lda     f:USB_MX
        sta     ie_rec + IE_X
        lda     f:USB_MX + 1
        sta     ie_rec + IE_X + 1
        lda     f:USB_MY
        sta     ie_rec + IE_Y
        lda     f:USB_MY + 1
        sta     ie_rec + IE_Y + 1
        lda     f:USB_MWHEEL
        sta     ie_rec + IE_Z
        jsr     sb_wheel               ; (2.10) the console's scrollback's too, at the console (kbd.s; A, X, Y kept)
        lda     f:USB_MBTN
        sta     ie_rec + IE_CODE
        jsr     iq_put
        ;  The game port's buttons, when they changed, with the paddles.
@game:  lda     in_isr
        and     in_kinds
        and     #USB_IRQ_GAME
        beq     @pads
        jsr     game_now
        cmp     in_game
        beq     @pads
        sta     in_game
        jsr     ie_start
        lda     in_game
        sta     ie_rec + IE_CODE
        lda     #IEK_GAME
        sta     ie_rec + IE_KIND
        lda     f:USB_PADDLE0
        sta     ie_rec + IE_X
        lda     f:USB_PADDLE1
        sta     ie_rec + IE_X + 1
        lda     f:USB_PADDLE2
        sta     ie_rec + IE_Y
        lda     f:USB_PADDLE3
        sta     ie_rec + IE_Y + 1
        jsr     iq_put
        ;  The gamepads: each one whose buttons changed.
@pads:  lda     in_isr
        and     in_kinds
        and     #USB_IRQ_PAD
        beq     @dev
        ldx     #0
@pad:   stx     in_n
        jsr     pad_now                ; in_ev: pad X/2's buttons now
        ldx     in_n
        A16
        lda     in_ev
        cmp     in_pads,x
        A8
        beq     @nextpad
        jsr     ie_start
        lda     #IEK_PAD
        sta     ie_rec + IE_KIND
        A16
        lda     in_n
        lsr     a
        A8
        sta     ie_rec + IE_UNIT
        ldx     in_n
        A16
        lda     in_ev
        sta     ie_rec + IE_CODE
        eor     in_pads,x
        sta     ie_rec + IE_X
        lda     in_ev
        sta     in_pads,x
        A8
        jsr     iq_put
@nextpad:
        ldx     in_n
        inx
        inx
        cpx     #8
        bcc     @pad
        ;  A device plugged in or out.
@dev:   lda     in_isr
        and     in_kinds
        and     #USB_IRQ_DEVICE
        beq     @done
        jsr     ie_start
        lda     #IEK_DEVICE
        sta     ie_rec + IE_KIND
        lda     f:USB_DEVICES
        sta     ie_rec + IE_CODE
        lda     f:USB_PADS
        sta     ie_rec + IE_CODE + 1
        jsr     iq_put
@done:  rts

; in_char: A (8 bits) KEY's character (bit 7 gone), the strobe cleared, after in_service's pass (or with no owner).
; Put in the pass's last press, or (none) made a repeat event, when the owner wants keys. Carry set if the console
; mustn't have it (INO_TAKE, the owner the foreground); else clear. A, X and Y changed.
in_char:
        .a8
        .i16
        sta     in_ev
        lda     in_own
        bne     :+
        clc                            ; no owner: the console's
        rts
:
        lda     in_kinds
        and     #INK_KEY
        beq     @console
        ldx     iq_press
        cpx     #$FFFF
        beq     @repeat
        cpx     #$FFFE
        beq     @taken                 ; its press was dropped: so is the character (counted with it)
        lda     in_ev                  ; the press's character
        sta     iq_buf + IE_CHAR,x
        lda     iq_buf + IE_FLAGS,x
        ora     #IEF_CHAR
        sta     iq_buf + IE_FLAGS,x
@taken: ldx     #$FFFF
        stx     iq_press               ; (one character a press)
        bra     @console
@repeat:
        jsr     ie_start
        lda     #IEK_KEY
        sta     ie_rec + IE_KIND
        lda     #IEF_REPEAT | IEF_CHAR
        sta     ie_rec + IE_FLAGS
        lda     in_held
        sta     ie_rec + IE_CODE
        lda     in_ev
        sta     ie_rec + IE_CHAR
        jsr     iq_put
@console:
        bit     in_flags
        bpl     @fed
        ldx     k_fg                   ; the foreground, on the CPU or asleep: if it is the owner, the key is its alone
        lda     a:PR_ID,x
        cmp     in_own
        bne     @fed
        sec
        rts
@fed:   clc
        rts

; in_sound: (S12e: sound.s's sn_deliver, interrupts off, any D) the sound card's event at X (in this bank: the
; protocol's record, its header then its payload) queued as an IEK_SOUND event, if the owner enabled INK_SOUND (it
; holds the card: sound.s asks only then); its time sound.s's sn_when (the card's stamp on the kernel's clock). The
; card's kind and status into IES_EVENT and IES_STATUS, its payload's first 8 bytes into IES_DATA (0 past it); a
; payload of 10 bytes or more has its +6-9 held to +6-7 ($FFFF if more). A, X and Y changed.
in_sound:
        .a8
        .i16
        lda     in_kinds
        and     #INK_SOUND
        beq     @ret
        phx
        ldx     #IE_SIZE - 1
:       stz     ie_rec,x
        dex
        bpl     :-
        plx
        lda     #IEK_SOUND
        sta     ie_rec + IE_KIND
        lda     a:DP_ER_KIND,x
        sta     ie_rec + IES_EVENT
        lda     a:DP_ER_STATUS,x
        sta     ie_rec + IES_STATUS
        A16
        lda     sn_when
        sta     ie_rec + IE_TIME
        lda     sn_when + 2
        sta     ie_rec + IE_TIME + 2
        lda     a:DP_ER_LEN,x
        and     #$00FF
        sta     is_n
        A8
        ldy     #0
@copy:  cpy     is_n
        bcs     @held
        cpy     #8
        bcs     @held
        lda     a:DP_ER_DATA,x
        sta     ie_rec + IES_DATA,y
        inx
        iny
        bra     @copy
@held:  lda     is_n                   ; (X now at the payload's +8 when it is that long)
        cmp     #10
        bcc     @put
        lda     a:DP_ER_DATA,x
        ora     a:DP_ER_DATA + 1,x
        beq     @put
        lda     #$FF
        sta     ie_rec + IES_DATA + 6
        sta     ie_rec + IES_DATA + 7
@put:   jsr     iq_put
@ret:   rts
        .assert IES_DATA + 8 = IE_SIZE, error, "in_sound: IES_DATA's 8 bytes end the record"

; ie_start: ie_rec cleared, its time the pass's and its modifiers in_mods. X kept; A changed.
ie_start:
        .a8
        .i16
        phx
        ldx     #IE_SIZE - 1
:       stz     ie_rec,x
        dex
        bpl     :-
        plx
        A16
        lda     ie_now
        sta     ie_rec + IE_TIME
        lda     ie_now + 2
        sta     ie_rec + IE_TIME + 2
        A8
        lda     in_mods
        sta     ie_rec + IE_MODS
        rts

; iq_put: ie_rec into the queue: X its slot (its offset in iq_buf), or $FFFF if the queue was full (dropped and
; counted). A changed.
iq_put:
        .a8
        .i16
        lda     iq_head
        sec
        sbc     iq_tail
        cmp     #IN_QUEUE
        bcs     @full
        bit     iq_lostf
        bpl     :+
        lda     ie_rec + IE_FLAGS
        ora     #IEF_LOST
        sta     ie_rec + IE_FLAGS
        stz     iq_lostf
:       A16
        lda     iq_head
        and     #IN_QUEUE - 1
        asl     a
        asl     a
        asl     a
        asl     a                      ; x IE_SIZE (16)
        tax
        phx
        ldy     #0
:       lda     ie_rec,y
        sta     iq_buf,x
        inx
        inx
        iny
        iny
        cpy     #IE_SIZE
        bcc     :-
        plx
        A8
        inc     iq_head                ; put after the record is in its slot
        lda     #1                     ; (P6b) a reader asleep for an event woken (IN_READ's IRF_WAIT)
        sta     iq_f
        jmp     iq_wake                ; (A, X and Y kept)
@full:  lda     #$80
        sta     iq_lostf
        A16
        lda     iq_lost
        inc     a
        beq     :+
        sta     iq_lost
:       A8
        ldx     #$FFFF
        rts
        .assert IE_SIZE = 16, error, "iq_put: an event is 16 bytes"

; iq_wake: (IN_WAIT: hw/future/input-wait.md) the reader asleep on WQ_INPUT woken. Only the device's owner reads the
; queue, so it is woken directly (k_rec, k_wake) when it sleeps there: a key that wakes an idle program costs a look
; at one record, not k_wakeq's walk of every record, which took some 0.2 ms of a key in EDIT. Any other still counted
; asleep on the tag (k_nslp) is woken by k_wakeq as before. Any widths, X and Y 16 bits; A, X and Y kept.
iq_wake:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        lda     k_nslp + 2 * WQ_INPUT
        beq     @done                  ; no one asleep on it
        lda     in_own
        and     #$00FF
        beq     @all
        jsr     k_rec                  ; X the owner's record
        ILOCK   sched
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        bne     :+
        lda     a:PR_WAITQ,x
        cmp     #WQ_INPUT
        bne     :+
        jsr     k_wake
:       IUNLOCK sched
@all:   lda     k_nslp + 2 * WQ_INPUT
        beq     @done
        lda     #WQ_INPUT
        jsr     k_wakeq
@done:  plx
        pla
        plp
        rts

; game_now: A (8 bits) the game port's buttons now, bits 0-2. X and Y kept.
game_now:
        .a8
        .i16
        lda     f:USB_GAME
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        and     #$07
        rts

; pad_now: X (0, 2, 4, 6) a gamepad's offset: in_ev its buttons now (the low byte read first: it latches the high).
; A changed; X and Y kept.
pad_now:
        .a8
        .i16
        lda     f:USB_PAD0,x
        sta     in_ev
        lda     f:USB_PAD0 + 1,x
        sta     in_ev + 1
        rts

; in_setkinds: A (8 bits) the kinds wanted (INK_, checked): each newly enabled kind's state taken as it is now (the
; mouse's movement so far thrown away, the buttons noted), so its first event is a change; ISR's bits for them
; cleared, then IEN the kinds and the key's (the console's; 2.10, and the mouse's for its wheel). Interrupts off. A, X
; changed.
in_setkinds:
        .a8
        .i16
        pha
        eor     in_kinds
        and     1,s                    ; the kinds turned on
        sta     in_ev
        and     #INK_MOUSE
        beq     :+
        lda     f:USB_MX               ; the latch: the movement so far gone
:       lda     in_ev
        and     #INK_GAME
        beq     :+
        jsr     game_now
        sta     in_game
:       lda     in_ev
        and     #INK_PAD
        beq     @set
        ldx     #0
:       jsr     pad_now
        A16
        lda     in_ev
        sta     in_pads,x
        A8
        inx
        inx
        cpx     #8
        bcc     :-
@set:   pla
        sta     in_kinds
        and     #USB_IRQ_ALL & <~INK_KEY ; the others' pending bits cleared (the key's is the console's; INK_SOUND
        sta     f:USB_ISR              ;   isn't the card's)
        lda     in_kinds
        and     #USB_IRQ_ALL
        ora     #KB_USBIEN             ; (2.10: and the mouse's, for the console's wheel, kbd.s's kb_mouse)
        sta     f:USB_IEN
        rts
        .assert INK_KEY = USB_IRQ_KEY && INK_MOUSE = USB_IRQ_MOUSE && INK_GAME = USB_IRQ_GAME, error, "INK_: IEN's bits"
        .assert INK_DEVICE = USB_IRQ_DEVICE && INK_PAD = USB_IRQ_PAD, error, "INK_: IEN's bits"
        .assert (INK_SOUND & USB_IRQ_ALL) = 0, error, "INK_SOUND: no USB card's bit"

; in_release: the device given back: the card's settings as the open found them, its interrupts the console's alone
; (the key's, and 2.10's mouse's for the wheel), the queue emptied, no owner. Interrupts off. A, X changed.
in_release:
        .a8
        .i16
        lda     #KB_USBIEN             ; (2.10: the mouse's for the console's wheel)
        sta     f:USB_IEN
        lda     f:USB_MX               ; (2.10) the latch: the owner's movement and wheel not yet read gone
        lda     #<~USB_IRQ_KEY
        sta     f:USB_ISR
        lda     sv_repeat
        sta     f:USB_REPEAT
        lda     sv_kbcfg
        sta     f:USB_KBCFG
        lda     sv_locks
        bmi     :+                     ; (no Caps Lock feature: nothing to put back)
        sta     f:USB_LOCKS
:       lda     sv_leds
        sta     in_leds
        sta     f:USB_LEDS
        lda     sv_mctrl
        sta     f:USB_MCTRL
        lda     sv_maxx
        sta     f:USB_MAXX
        lda     sv_maxx + 1
        sta     f:USB_MAXX + 1
        lda     sv_maxy
        sta     f:USB_MAXY
        lda     sv_maxy + 1
        sta     f:USB_MAXY + 1
        lda     iq_head
        sta     iq_tail
        stz     in_kinds
        stz     in_flags
        stz     in_own
        rts

; in_end: (dev_end) A (8 bits) the ID of a program that has ended: the device given back if it owned it. A, X, Y
; changed.
in_end:
        .a8
        .i16
        cmp     in_own
        bne     :+
        ILOCK   input
        jsr     in_release
        IUNLOCK input
        jsr     snd_listen             ; (S12e) the sound card's events no longer its
:       rts

; --- the calls (the main line: A, X and Y 16 bits, the kernel's D and data bank) ----------------------------------

; IN_OPEN: A's low byte the kinds (INK_), its high byte INO_ flags. A 0.
in_open:
        .a16
        .i16
        jsr     k_oncom                ; (2.13, oodos issue 95; the owner, 2026-12-19) the main screen's terminals' alone:
        bcc     :+                     ;   E_UNSUPP on COM1's, the sound card's events too
        lda     #E_UNSUPP
        rts
:       bit     #$FFFF ^ (INK_ALL | INO_TAKE)
        beq     :+
        lda     #E_BADARG
        sec
        rts
:       bit     #IN_PERSON             ; (build 42) what the person does: a job waits here until it is the foreground.
        beq     :+                     ;   The sound card's events and the devices' alone don't need the person
        jsr     k_park
:       pha
        A8
        jsr     kb_usbid               ; $B2 to $BF
        A16
        beq     :+
        pla
        lda     #E_NODEV
        sec
        rts
:       ldx     #.loword(in_own)
        jsr     dv_claim
        bcc     :+
        plx
        rts
:       ILOCK   input
        A8
        lda     3,s                    ; the flags (the pushed A's high byte, under the P)
        and     #>INO_TAKE
        beq     :+
        lda     #$80
:       sta     in_flags
        lda     f:USB_REPEAT
        sta     sv_repeat
        lda     f:USB_KBCFG
        sta     sv_kbcfg
        lda     #$FF
        sta     sv_locks
        jsr     kb_usbcaps
        bne     :+
        lda     f:USB_LOCKS
        and     #USB_LK_CAPS
        sta     sv_locks
:       lda     in_leds
        sta     sv_leds
        lda     f:USB_MCTRL
        sta     sv_mctrl
        lda     f:USB_MAXX
        sta     sv_maxx
        lda     f:USB_MAXX + 1
        sta     sv_maxx + 1
        lda     f:USB_MAXY
        sta     sv_maxy
        lda     f:USB_MAXY + 1
        sta     sv_maxy + 1
        lda     f:USB_MODS
        sta     in_mods
        stz     in_held
        stz     in_kinds
:       lda     f:USB_EVCOUNT          ; what the FIFO held from before: not this owner's
        beq     :+
        lda     f:USB_EVENT
        bra     :-
:       lda     iq_head
        sta     iq_tail
        stz     iq_lost
        stz     iq_lost + 1
        stz     iq_lostf
        lda     2,s                    ; the kinds (the pushed A's low byte)
        jsr     in_setkinds
        IUNLOCK input
        A16
        pla
        jsr     snd_listen             ; (S12e) the sound card's events, if it holds that too and asked
        lda     #0
        clc
        rts

; IN_CLOSE: the device given back. A 0.
in_close:
        .a16
        .i16
        ldx     #.loword(in_own)
        jsr     dv_mine
        bcs     :+
        ILOCK   input
        A8
        jsr     in_release
        IUNLOCK input
        A16
        jsr     snd_listen             ; (S12e)
        lda     #0
        clc
:       rts

; IN_READ: A/Y a block (IRB_): up to IRB_MAX events into IRB_BUF, the oldest first; with IRF_WAIT, waits (interrupts
; on) until there is one. A and IRB_DONE the events read.
in_read:
        .a16
        .i16
        ldx     #IRB_SIZE
        jsr     dv_block
        jcs     @ret
        ldx     #.loword(in_own)
        jsr     dv_mine
        jcs     @ret
        ldy     #IRB_FLAGS
        lda     [dv_p],y
        bit     #$FFFF ^ IRF_WAIT
        jne     @bad
        ldy     #IRB_MAX
        lda     [dv_p],y
        jeq     @bad
        cmp     #IN_QUEUE + 1
        bcc     :+
        lda     #IN_QUEUE              ; (never more waiting than that)
:       sta     in_n
        ldy     #IRB_BUF
        jsr     dv_buf
        A8
        jsr     kb_poll                ; (the card read here if the caller has interrupts off)
@look:  lda     iq_tail
        cmp     iq_head
        bne     @take
        ldy     #IRB_FLAGS
        lda     [dv_p],y
        and     #IRF_WAIT
        beq     @take
        cli                            ; waiting: the handler fills it (a source not on its interrupt is read by kb_poll
        lda     kb_have                ;   at the call's top, and the CPU yielded, as P3 did)
        and     kb_on
        cmp     kb_have
        beq     :+
        A16
        jmp     os_yagain              ; (P3: hw/future/sched.md, section 5) the CPU yielded, then the call again
:       ILOCK   input                  ; (P6b: hw/future/p6.md, section 4) every source on its interrupt: asleep until
        lda     iq_tail                ;   iq_put puts an event (iq_f), then the call again
        cmp     iq_head
        bne     @came
        stz     iq_f
        IUNLOCK input
        A16
        lda     #WQ_INPUT
        ldx     #.loword(iq_f)
        jmp     os_waitc
@came:  IUNLOCK input                  ; (one came meanwhile)
        bra     @take
@take:  ldy     #0                     ; Y: the caller's buffer's offset
@one:   lda     iq_tail
        cmp     iq_head
        beq     @done
        A16
        lda     in_n
        beq     @done16
        dec     in_n
        lda     iq_tail
        and     #IN_QUEUE - 1
        asl     a
        asl     a
        asl     a
        asl     a
        tax
:       lda     iq_buf,x
        sta     [dv_q],y
        inx
        inx
        iny
        iny
        tya
        and     #IE_SIZE - 1
        bne     :-
        A8
        inc     iq_tail                ; taken after it is copied: the slot is the handler's again
        bra     @one
@done:  A16
@done16:
        tya
        lsr     a
        lsr     a
        lsr     a
        lsr     a                      ; the events
        ldy     #IRB_DONE
        sta     [dv_p],y
        clc
@ret:   rts
@bad:   lda     #E_BADARG
        sec
        rts

; IN_WAIT: (interface 4: hw/future/input-wait.md) A the most milliseconds to wait (0: none). Until an event is in the
; queue or the time has passed: its deadline (now + A, on the mirror) on its own kernel stack, as TM_SLEEP keeps its,
; and each turn asleep on WQ_INPUT with that deadline (k_sleepct), iq_f its condition, so iq_put's wake or the tick at
; or after the deadline ends the sleep; a source not on its interrupt read by kb_poll and the CPU yielded instead, as
; IN_READ does. Break or a kill ends the program. A the events waiting (they stay queued, for IN_READ), 0 if the time
; passed and none came.
in_wait:
        .a16
        .i16
        pha                            ; the milliseconds
        ldx     #.loword(in_own)
        jsr     dv_mine
        bcc     :+
        plx
        rts
:       A8
        jsr     k_ms_read              ; X, Y: now
        A16
        txa
        clc
        adc     1,s
        tax                            ; the deadline's low word
        tya
        adc     #0
        sta     1,s                    ; its high word, for the milliseconds
        phx                            ; 1,s and 3,s: the deadline
@loop:  ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     :+
        pla
        pla
        jmp     prog_killed
:       A8
        jsr     kb_poll                ; (the card read here if it isn't on its interrupt, or the caller's are off)
        lda     iq_head
        sec
        sbc     iq_tail
        A16
        and     #$00FF
        bne     @ret                   ; events waiting: A how many
        A8
        jsr     k_ms_read
        A16
        txa
        sec
        sbc     1,s
        tya
        sbc     3,s
        bmi     :+                     ; now before the deadline
        lda     #0                     ; the time passed
        bra     @ret
:       cli                            ; waiting, with interrupts on
        A8
        lda     kb_have
        and     kb_on
        cmp     kb_have
        beq     @sleep
        A16
        jsr     k_yield                ; a source polled: the CPU yielded, then the turn again
        bra     @loop
@sleep: ILOCK   input                  ; every source on its interrupt: asleep, unless one came since the look
        lda     iq_tail
        cmp     iq_head
        bne     @came
        stz     iq_f
        IUNLOCK input
        A16
        lda     1,s
        sta     k_dl
        lda     3,s
        sta     k_dl + 2
        lda     #WQ_INPUT
        ldx     #.loword(iq_f)
        jsr     k_sleepct
        bcc     @loop
        pla
        pla
        jmp     prog_guard             ; the guard changed at the switch: a fault
@came:  IUNLOCK input
        A16
        bra     @loop
@ret:   plx
        plx
        clc
        rts

; IN_FLUSH: the events waiting thrown away. A how many.
in_flush:
        .a16
        .i16
        ldx     #.loword(in_own)
        jsr     dv_mine
        bcs     :+
        ILOCK   input
        A8
        lda     iq_head
        sec
        sbc     iq_tail
        pha
        lda     iq_head
        sta     iq_tail
        pla
        IUNLOCK input
        A16
        and     #$00FF
        clc
:       rts

; IN_ENABLE: A the kinds wanted (INK_). A the kinds now. (Build 42: what the person does asked for by a job that hasn't
; been the foreground: it waits until it is, as IN_OPEN.)
in_enable:
        .a16
        .i16
        bit     #$FFFF ^ INK_ALL
        beq     :+
        lda     #E_BADARG
        sec
        rts
:       pha
        ldx     #.loword(in_own)
        jsr     dv_mine
        bcc     :+
        plx
        rts
:       lda     1,s
        bit     #IN_PERSON
        beq     :+
        jsr     k_park
:       ILOCK   input
        A8
        lda     2,s
        jsr     in_setkinds
        IUNLOCK input
        A16
        pla
        jsr     snd_listen             ; (S12e) INK_SOUND turned on or off
        lda     in_kinds
        and     #$00FF
        clc
        rts

; IN_STATUS: A/Y a block (ISB_), its length the room (2 at least): filled with as much as fits. Anyone may ask. A 0.
in_status:
        .a16
        .i16
        ldx     #2
        jsr     dv_block
        jcs     @ret
        cmp     #ISB_SIZE
        bcc     :+
        lda     #ISB_SIZE
:       sta     in_n
        ldx     #ISB_SIZE - 2
:       stz     in_blk,x
        dex
        dex
        bpl     :-
        lda     in_n
        sta     in_blk + ISB_LEN
        A8
        jsr     kb_poll
        ILOCK   input
        lda     in_own
        sta     in_blk + ISB_OWNER
        beq     :+
        lda     in_kinds
        sta     in_blk + ISB_KINDS
        lda     iq_head
        sec
        sbc     iq_tail
        sta     in_blk + ISB_WAITING
        lda     iq_lost
        sta     in_blk + ISB_LOST
        lda     iq_lost + 1
        sta     in_blk + ISB_LOST + 1
        lda     in_flags
        asl     a
        rol     a                      ; bit 7 to bit 0: ISF_TAKEN
        and     #ISF_TAKEN
        sta     in_blk + ISB_FLAGS
:       IUNLOCK input
        jsr     kb_usbid
        bne     @copy                  ; no card: its fields 0
        lda     f:USB_DEVICES
        sta     in_blk + ISB_DEVICES
        lda     f:USB_PADS
        sta     in_blk + ISB_PADS
        lda     f:USB_MODS
        sta     in_blk + ISB_MODS
        lda     f:USB_MBTN
        sta     in_blk + ISB_MBUTTONS
        jsr     game_now
        sta     in_blk + ISB_GAME
        ldx     #3
:       lda     f:USB_PADDLE0,x
        sta     in_blk + ISB_PADDLES,x
        dex
        bpl     :-
@copy:  ldy     #0
:       lda     in_blk,y
        sta     [dv_p],y
        iny
        cpy     in_n
        bcc     :-
        A16
        lda     #0
        clc
@ret:   rts

; IN_CONFIG: A/Y a block (ICB_): what ICB_WHICH names set (each value checked first: nothing set if one is out of
; range), then every field filled with the setting now. 12 bytes at least (2.0's); 14 (interface 3) read and filled
; with ICB_CAPS, which ICW_CAPS needs. A 0.
in_config:
        .a16
        .i16
        ldx     #ICB_CAPS              ; 2.0's block: up to ICB_CAPS
        jsr     dv_block
        jcs     @ret
        cmp     #ICB_SIZE
        bcc     :+
        lda     #ICB_SIZE
:       sta     in_n                   ; the bytes read and filled: ICB_CAPS, or ICB_SIZE with Caps Lock's
        ldx     #.loword(in_own)
        jsr     dv_mine
        jcs     @ret
        stz     in_blk + ICB_CAPS      ; (with its reserved byte: 0 in a short block)
        ldy     #ICB_CAPS - 2
:       lda     [dv_p],y
        sta     in_blk,y
        dey
        dey
        bpl     :-
        lda     in_n
        cmp     #ICB_SIZE
        bcc     :+
        ldy     #ICB_CAPS
        lda     [dv_p],y
        and     #$00FF                 ; (its reserved byte not taken)
        sta     in_blk + ICB_CAPS
:       lda     in_blk + ICB_WHICH
        bit     #$FFFF ^ (ICW_REPEAT | ICW_LAYOUT | ICW_LEDS | ICW_MOUSE | ICW_CAPS)
        jne     @bad
        bit     #ICW_CAPS
        beq     :+
        ldx     in_n
        cpx     #ICB_SIZE
        jcc     @bad                   ; ICW_CAPS in a block too short for ICB_CAPS
:       A8
        lda     in_blk + ICB_REPEAT
        cmp     #$40
        jcs     @bad8
        lda     in_blk + ICB_LAYOUT
        cmp     #$10
        jcs     @bad8
        lda     in_blk + ICB_LEDS
        cmp     #$08
        jcs     @bad8
        lda     in_blk + ICB_MOUSE
        cmp     #$02
        jcs     @bad8
        lda     in_blk + ICB_WHICH     ; ICB_CAPS checked only when named: a 2.0 source rebuilt with the longer
        and     #<ICW_CAPS             ;   block mayn't have set it
        beq     :+
        lda     in_blk + ICB_CAPS
        and     #$FF ^ (ICC_ON | ICC_NONE) ; (ICC_NONE, as a fill gives it, is in range: ignored)
        jne     @bad8
        jsr     kb_usbcaps             ; Caps Lock is the card's to read and set when its firmware says so
        jne     @nodev8
:       ILOCK   input
        lda     in_blk + ICB_WHICH
        and     #<ICW_REPEAT
        beq     :+
        lda     in_blk + ICB_REPEAT
        sta     f:USB_REPEAT
:       lda     in_blk + ICB_WHICH
        and     #<ICW_LAYOUT
        beq     :+
        lda     f:USB_KBCFG
        and     #$F0                   ; (bit 7, Pause's NMI, kept)
        ora     in_blk + ICB_LAYOUT
        sta     f:USB_KBCFG
:       lda     in_blk + ICB_WHICH
        and     #<ICW_LEDS
        beq     :+
        lda     in_blk + ICB_LEDS
        sta     in_leds
        sta     f:USB_LEDS             ; (with the Caps Lock feature: bit 1 ignored, Caps Lock's light the card's)
:       lda     in_blk + ICB_WHICH
        and     #<ICW_CAPS
        beq     :+
        lda     in_blk + ICB_CAPS
        and     #ICC_ON
        beq     @capsoff
        lda     #USB_LK_CAPS
@capsoff:
        sta     f:USB_LOCKS            ; Caps Lock set, and the card's light with it
:       lda     in_blk + ICB_WHICH
        and     #<ICW_MOUSE
        beq     :+
        lda     in_blk + ICB_MAXX
        sta     f:USB_MAXX
        lda     in_blk + ICB_MAXX + 1
        sta     f:USB_MAXX + 1
        lda     in_blk + ICB_MAXY
        sta     f:USB_MAXY
        lda     in_blk + ICB_MAXY + 1
        sta     f:USB_MAXY + 1
        lda     in_blk + ICB_MOUSE
        sta     f:USB_MCTRL
        lda     f:USB_MX               ; the latch: what was counted in the old mode gone
:       ;  Every field as it is now.
        lda     f:USB_REPEAT
        sta     in_blk + ICB_REPEAT
        lda     f:USB_KBCFG
        and     #$0F
        sta     in_blk + ICB_LAYOUT
        lda     in_leds
        sta     in_blk + ICB_LEDS
        stz     in_blk + ICB_CAPS + 1
        jsr     kb_usbcaps
        bne     @nocaps
        lda     f:USB_LOCKS            ; the firmware's Caps Lock
        and     #USB_LK_CAPS
        beq     :+
        lda     #ICC_ON
:       sta     in_blk + ICB_CAPS
        bra     @mouse
@nocaps:
        lda     #ICC_NONE              ; no Caps Lock feature: the card can't say
        sta     in_blk + ICB_CAPS
@mouse: lda     f:USB_MCTRL
        and     #USB_MOUSE_ABS
        sta     in_blk + ICB_MOUSE
        lda     f:USB_MAXX
        sta     in_blk + ICB_MAXX
        lda     f:USB_MAXX + 1
        sta     in_blk + ICB_MAXX + 1
        lda     f:USB_MAXY
        sta     in_blk + ICB_MAXY
        lda     f:USB_MAXY + 1
        sta     in_blk + ICB_MAXY + 1
        IUNLOCK input
        ldy     #ICB_REPEAT
:       lda     in_blk,y
        sta     [dv_p],y
        iny
        cpy     in_n                   ; 12 bytes, or 14 with ICB_CAPS
        bcc     :-
        A16
        lda     #0
        clc
@ret:   rts
@bad8:  A16
@bad:   lda     #E_BADARG
        sec
        rts
@nodev8:
        A16
        lda     #E_NODEV               ; ICW_CAPS on a card whose Caps Lock can't be set (revision 2): nothing set
        sec
        rts

        .rodata
mod_bit:        .byte   $01, $02, $04, $08, $10, $20, $40, $80
