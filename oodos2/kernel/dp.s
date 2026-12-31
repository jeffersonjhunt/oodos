; dp.s: the device protocol's host side (D5's one protocol driver, under its class drivers: video.s, S12b, and
; sound.s, S12c; hw/future/s12c-sound.md): a command record into a card's command ring, and its REPLY (or another
; event the kernel waits for) read back from the event ring, by polling, one command at a time (oo-2's
; hw/design.md, "The device protocol").
;
; The card in use is dpb's: its class driver sets it before each command (dp_use's callers: video.s's vd_do,
; sound.s's sn_do). The kernel keeps no copy of a ring's place: it reads the card's own DP_CMDHEAD and DP_EVTTAIL
; (the host's registers, which read back as written, and 0 after a reset) at each command, so two cards' rings
; need nothing kept apart. Single-tasking (D8): the kernel waits for each command's reply before it sends the next,
; and no interrupt's handler sends to a card, so the command ring is empty whenever a command is sent, and a
; record is never interleaved with another. Break, which could end a program in the middle of a call, is held
; until the call returns (oscall.s's k_brk).
;
; Every command carries the kernel's one tag, DP_TAG. A REPLY with another tag, and any other event, is passed over
; (its room given back), and handed to sound.s's sn_pass (S12e): the sound card's class events, which it asks for
; only while a program listens for them (hw/future/s12e-loads-events.md), go to that program's input queue even
; when they come while the kernel waits for a reply. Video asks for none of its class's events.
;
; The file loads (S12e: fload.s) use dp_wait for the card's XFERDONE after a transfer they ended early, as sound.s's
; loads from memory do.
;
; (P6c: hw/future/p6.md, section 5) Each card has a sleep lock (video.s's vd_lk, sound.s's sn_lk) round every command
; and its reply, so one card's ring has one command at a time still; the two cards' commands may be under way at
; once. dp_wait looks at the event ring for a short while first (DP_SPIN looks, about 100 us), then, if the caller
; may sleep (dp_cansleep) and the card's handler is registered (dp_ok), turns the card's event interrupt on (DP_IEN's
; EVT, a level) and sleeps uninterruptibly (k_sleepio, on the card's tag dp_wq: WQ_DPV or WQ_DPS) until the handler
; (video.s's vd_irq, sound.s's snd_irq) turns it off, sets the card's flag (dp_flg) and wakes it, or the second from
; the wait's start is up; then it reads the ring as before. dp_ready sleeps a tick at a time the same way. What this
; file keeps for a wait in its globals (dpb, dp_tail, dp_kind, dp_wq, and k_t0) is kept on the caller's own kernel
; stack across each sleep and put back (dp_zz), since the other card's command may use them meanwhile; dp_cmd and
; dp_ev are a command's only until dp_do returns: a caller reads its reply from dp_ev before it sleeps again.
; The card's DMA channel's terminal count (fload.s's and sound.s's feeds) is slept for the same way: dm_wait, on
; DMA's interrupt (ID 8, sd.s's sd_dirq, which serves channel 0's too).

        .include "kernel.inc"

        .zeropage
dpb:            .res    3              ; the card in use's block (its class driver's)
dp_ptr:         .res    3              ; into its rings

        .bss
dp_head:        .res    2              ; DP_CMDHEAD, as read for this command
dp_tail:        .res    2              ; DP_EVTTAIL, as read for this wait
dp_rec:         .res    2              ; a record's length, aligned
dp_n:           .res    2              ; a count
dp_cmd:         .res    DP_REC_MAX     ; the command: its header, then its arguments
dp_ev:          .res    DP_EV_ROOM     ; the event waited for: its header, then its payload
dp_stat:        .res    1              ; the last command's status (DP_TIMEOUT: no answer)
dp_kind:        .res    1              ; the event kind dp_wait waits for
dp_wq:          .res    1              ;   (P6c) and its card's tag (WQ_DPV, WQ_DPS: vd_use's, sn_use's; 0 polled: the
                                       ;   OO-AP's, ooap.s): one word with it
dp_spin:        .res    2              ; (P6c) dp_wait's looks left before it sleeps
dp_flg:         .res    2              ; (P6c) a card's event came (k_sleepio's condition): +0 video's, +1 sound's
dp_ok:          .res    2              ; (P6c) bit 7: the card's handler is registered, its waits may sleep (as dp_flg)
dm_f:           .res    DMA_CH4 + 1    ; (P6c) channel n's terminal count came (sd_dirq's), at dm_f + DMA_CHn (1, 2, 4)
dp_nosl:        .res    1              ; (2.10) bit 7: the waits poll, never asleep (console.s's scrollback, inside a line)
        .assert dp_wq = dp_kind + 1, error, "dp_kind, dp_wq: one word, kept together across a sleep"
        .assert WQ_DPS = WQ_DPV + 1, error, "dp_flg, dp_ok: by the tag"

DP_SPIN         = 40                   ; (P6c) dp_wait's looks before it sleeps: each about 25 cycles, 100 us in all
DP_MS           = 1000                 ; (P6c) a wait's second (time.s's TIMEOUT_MS)

        .code
        .a8
        .i16

; dp_ready: the card's READY waited for, 1 s at most. Carry set if it never came. (P6c) A caller that may sleep
; (dp_cansleep) sleeps a tick at a time meanwhile. A, X and Y changed.
dp_ready:
        jsr     k_ms_start
@look:  ldy     #DP_STATUS
        lda     [dpb],y
        and     #DP_ST_READY
        bne     :+
        jsr     k_ms_late
        bcs     @ret                   ; (carry set)
        jsr     dp_cansleep
        bcc     @look
        A16
        lda     #OS_TICK_MS            ; (P6c) asleep until the next tick or so
        ldx     #0                     ;   (nothing but the time wakes it)
        jsr     dp_zz
        A8
        bra     @look
:       clc
@ret:   rts

; dp_hdr: dp_cmd's header: the opcode A, X (8 bits wide) bytes of arguments, the kernel's tag, no flags. A, X kept.
dp_hdr:
        sta     dp_cmd + DP_CR_OP
        pha
        txa
        sta     dp_cmd + DP_CR_LEN
        lda     #DP_TAG
        sta     dp_cmd + DP_CR_TAG
        stz     dp_cmd + DP_CR_FLAGS
        pla
        rts

; dp_do: the command in dp_cmd sent to dpb's card, and its REPLY waited for. Carry clear: done (status 0), the reply
; in dp_ev; carry set: the card refused it (dp_stat its status) or didn't answer within 1 s (dp_stat DP_TIMEOUT).
; A, X and Y changed.
dp_do:
        jsr     dp_send
        lda     #DP_EV_REPLY
        ; (on into dp_wait)

; dp_wait: events read until one of kind A with the kernel's tag, each copied (its first DP_EV_ROOM bytes) into
; dp_ev and the event ring's room given back. Carry clear: it came with status 0. Carry set: its status wasn't 0
; (dp_stat), or none came within 1 s (dp_stat DP_TIMEOUT). A, X and Y changed.
dp_wait:
        sta     dp_kind
        ldy     #DP_EVTTAIL            ; where the kernel left the ring (0 after a reset)
        lda     [dpb],y
        sta     dp_tail
        iny
        lda     [dpb],y
        sta     dp_tail + 1
        jsr     k_ms_start
        ldx     #DP_SPIN
        stx     dp_spin
@poll:  ldy     #DP_EVTHEAD
        lda     [dpb],y                ; the low byte latches the high
        cmp     dp_tail
        bne     @got
        iny
        lda     [dpb],y
        cmp     dp_tail + 1
        bne     @got
        ldx     dp_spin                ; (P6c) the short look first
        beq     :+
        dex
        stx     dp_spin
        bra     @poll
:       jsr     dp_cansleep            ; (P6c) then asleep for the card's event, if the caller may
        bcc     @late
        A16
        lda     dp_wq
        and     #$00FF
        sec
        sbc     #WQ_DPV
        cmp     #WQ_DPS - WQ_DPV + 1   ; (2.18) a card with no handler of its own (the OO-AP's, dp_wq 0): polled
        tax
        A8
        bcs     @late
        bit     dp_ok,x
        bpl     @late
        jsr     dp_nap
        bcc     @poll
        bra     @out
@late:  jsr     k_ms_late
        bcc     @poll
@out:   lda     #DP_TIMEOUT
        sta     dp_stat
        rts                            ; (carry set)
@got:   A16
        lda     #DP_EVTRING
        clc
        adc     dp_tail
        clc
        adc     dpb                    ; (a block's offsets never carry into its bank)
        sta     dp_ptr
        A8
        lda     dpb + 2
        sta     dp_ptr + 2
        lda     [dp_ptr]
        cmp     #DP_WRAP
        bne     :+
        ldx     #0                     ; the wrap marker: on from 0
        stx     dp_tail
        bra     @poll
:       A16                            ; its bytes: the header and the payload, DP_EV_ROOM at most (an event never
        ldy     #DP_ER_LEN             ;   crosses the ring's end, and nothing past the record is read)
        lda     [dp_ptr],y
        and     #$00FF
        clc
        adc     #DP_ER_HDR
        cmp     #DP_EV_ROOM
        bcc     :+
        lda     #DP_EV_ROOM
:       sta     dp_n
        A8
        ldy     #0
:       lda     [dp_ptr],y
        sta     dp_ev,y
        iny
        cpy     dp_n
        bcc     :-
        A16
        lda     dp_ev + DP_ER_LEN
        and     #$00FF
        clc
        adc     #DP_ER_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        clc
        adc     dp_tail
        and     #DP_EVT_SIZE - 1
        sta     dp_tail
        A8
        ldy     #DP_EVTTAIL
        lda     dp_tail
        sta     [dpb],y
        iny
        lda     dp_tail + 1
        sta     [dpb],y                ; the room given back
        lda     dp_ev + DP_ER_KIND
        cmp     dp_kind
        bne     @next                  ; another event: not the one waited for
        lda     dp_ev + DP_ER_TAG
        cmp     #DP_TAG
        beq     :+
@next:  jsr     sn_pass                ; (S12e: the sound card's events to their listener)
        jmp     @poll
:
        lda     dp_ev + DP_ER_STATUS
        sta     dp_stat
        cmp     #1                     ; carry set for any status but 0
        rts

; dp_send: the command at dp_cmd (4 + its LEN bytes) into dpb's command ring at its head, a wrap marker first if it
; wouldn't fit before the ring's end, then DP_CMDHEAD, its high byte last: the doorbell. The ring is empty (each
; command's reply is waited for before the next), so there is always room. A, X and Y changed.
dp_send:
        ldy     #DP_CMDHEAD            ; where the kernel left it (0 after a reset)
        lda     [dpb],y
        sta     dp_head
        iny
        lda     [dpb],y
        sta     dp_head + 1
        A16
        lda     dp_cmd + DP_CR_LEN
        and     #$00FF
        clc
        adc     #DP_CR_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        sta     dp_rec
        clc
        adc     dp_head
        cmp     #DP_CMD_SIZE + 1
        bcc     :+
        lda     #DP_CMDRING            ; no room before the end: the marker, and on from 0
        clc
        adc     dp_head
        clc
        adc     dpb
        sta     dp_ptr
        A8
        lda     dpb + 2
        sta     dp_ptr + 2
        lda     #DP_WRAP
        sta     [dp_ptr]
        A16
        stz     dp_head
:       lda     #DP_CMDRING
        clc
        adc     dp_head
        clc
        adc     dpb
        sta     dp_ptr
        lda     dp_cmd + DP_CR_LEN
        and     #$00FF
        clc
        adc     #DP_CR_HDR
        sta     dp_n                   ; the record's bytes
        A8
        lda     dpb + 2
        sta     dp_ptr + 2
        ldy     #0
:       lda     dp_cmd,y
        sta     [dp_ptr],y
        iny
        cpy     dp_n
        bcc     :-
        A16
        lda     dp_head
        clc
        adc     dp_rec
        and     #DP_CMD_SIZE - 1
        sta     dp_head
        A8
        ldy     #DP_CMDHEAD
        lda     dp_head
        sta     [dpb],y
        iny
        lda     dp_head + 1
        sta     [dpb],y                ; the doorbell
        rts

; --- (P6c: hw/future/p6.md, section 5) the waits asleep -----------------------------------------------------------

; dp_cansleep: carry set if the running process may sleep in a card's wait: the scheduler runs (k_up), a process
; (K_CUR) holds the kernel lock, its interrupts are on (not a handler, a fault's report or the boot), and (2.10) the
; console's scrollback isn't using the card (dp_nosl). Else carry clear: the wait polls, as before P6c. A changed; X,
; Y and the widths kept.
dp_cansleep:
        php
        sep     #$20
        .a8
        lda     1,s
        and     #$04                   ; the caller's I
        bne     @no
        bit     dp_nosl                ; (2.10) the console's scrollback: polled
        bmi     @no
        A16
        lda     k_up
        beq     @no
        KHELD                          ; ((oodos issue 251) by this CPU)
        beq     @no
        lda     K_CUR
        beq     @no
        plp
        sec
        rts
@no:    plp
        clc
        rts

; dp_nap: dp_wait asleep for dpb's card's event: its flag (dp_flg, by dp_wq) cleared, its event interrupt on (DP_IEN's
; EVT, a level: an event in the ring already interrupts at once, and its handler sets the flag, so the sleep doesn't
; happen), then asleep (dp_zz) until the handler wakes it or the second from k_t0 is up; DP_IEN off again (the
; handler did that, unless the time ran out). Carry set: the second was up already, not slept. A8 XY16; A, X and Y
; changed.
dp_nap:
        .a8
        .i16
        jsr     k_ms_late
        bcc     :+
        rts
:       A16
        lda     dp_wq
        and     #$00FF
        sec
        sbc     #WQ_DPV
        tax
        A8
        stz     dp_flg,x
        ldy     #DP_IEN
        lda     #DP_IRQ_EVT
        sta     [dpb],y
        jsr     k_ms_read              ; what is left of the second: DP_MS less what has gone (less than DP_MS)
        A16
        txa
        sec
        sbc     k_t0
        eor     #$FFFF
        sec
        adc     #DP_MS
        pha
        lda     dp_wq
        and     #$00FF
        sec
        sbc     #WQ_DPV
        clc
        adc     #.loword(dp_flg)
        tax                            ; the condition: the card's flag
        pla
        jsr     dp_zz
        A8
        ldy     #DP_IEN
        lda     #0
        sta     [dpb],y
        clc
        rts

; dp_zz: asleep uninterruptibly (k_sleepio) on dp_wq for A milliseconds at most, X its condition byte's address (0
; none), dp.s's state for the wait (dpb, dp_tail, dp_kind and dp_wq, and k_t0) kept on this kernel stack and put
; back, since another process's command may use them meanwhile. A16 XY16; A, X and Y changed.
dp_zz:
        .a16
        .i16
        phx
        jsr     k_dlin                 ; the deadline
        lda     dpb
        pha
        lda     dpb + 1
        pha
        lda     dp_tail
        pha
        lda     dp_kind                ; (and dp_wq)
        pha
        lda     k_t0
        pha
        lda     11,s                   ; the condition
        tax
        lda     dp_wq
        and     #$00FF
        jsr     k_sleepio
        pla
        sta     k_t0
        pla
        sta     dp_kind
        pla
        sta     dp_tail
        pla
        sta     dpb + 1
        pla
        sta     dpb
        plx
        rts

; dm_wait: (P6c) DMA channel A's terminal count (A its bit, DMA_CH1, DMA_CH2 or (2.18) DMA_CH4: a card's transfer fed
; by fload.s's fl_feed, sound.s's sn_feed or ooap.s's ap_feed) waited for, 1 s at most: asleep (k_sleepio on WQ_DMA, its flag dm_f + the bit the
; condition) with the channel's DMA_IEN bit on, if the caller may sleep and DMA's handler is registered (sd.s's
; sd_dirq, which turns the bit off, sets the flag and wakes it); else polled. DMA_STATUS's bit is left for the
; caller to clear. Carry clear: it came; carry set: not within the second. Nothing of dp.s's is kept across it: the
; caller puts dpb back. A8 XY16; A, X and Y changed.
dm_wait:
        .a8
        .i16
        pha                            ; 3,s: the channel's bit
        jsr     k_ms_read
        phx                            ; 1,s: the start (the mirror's low word)
@look:  lda     f:DMA_STATUS
        and     3,s
        bne     @came
        jsr     k_ms_read              ; X: now
        A16
        txa
        sec
        sbc     1,s
        cmp     #DP_MS
        A8
        bcs     @late
        jsr     dp_cansleep
        bcc     @look
        bit     sd_dmh                 ; DMA's handler registered (sd.s)
        bpl     @look
        A16
        txa                            ; the time gone, again
        sec
        sbc     1,s
        eor     #$FFFF
        sec
        adc     #DP_MS                 ; what is left
        pha
        lda     5,s                    ; the bit
        and     #$00FF
        tax
        A8
        stz     dm_f,x
        A16
        txa
        jsr     dm_ien_on              ; (a count already there interrupts at once: the flag set, no sleep)
        pla
        jsr     k_dlin                 ; the deadline
        lda     3,s                    ; the condition: the channel's flag
        and     #$00FF
        clc
        adc     #.loword(dm_f)
        tax
        lda     #WQ_DMA
        jsr     k_sleepio
        A8
        lda     3,s
        jsr     dm_ien_off             ; (the handler's already, unless the time ran out)
        bra     @look
@came:  plx
        pla
        clc
        rts
@late:  plx
        pla
        sec
        rts

; dm_ien_on, dm_ien_off: (P6c) the DMA_IEN bits in A's low byte turned on or off, the rest kept (channel 0's is the
; SD card's, 1's and 2's the cards' feeds, each turned on and off by its own waiter while the others run). Any
; widths; A, X, Y and the flags kept.
dm_ien_on:
        php
        sep     #$20
        .a8
        pha
        ILOCK   dma
        ora     f:DMA_IEN
        sta     f:DMA_IEN
        IUNLOCK dma
        pla
        plp
        rts
dm_ien_off:
        php
        sep     #$20
        .a8
        pha
        ILOCK   dma
        eor     #$FF
        and     f:DMA_IEN
        sta     f:DMA_IEN
        IUNLOCK dma
        pla
        plp
        rts

; lk_call: (P6c) a call's lock taken at its top, interruptibly (sched.s's k_sltakei): X the lock, A its tag. Carry
; clear: taken. Carry set, not taken: A E_BREAK for an end pending (Break, a kill: os_ret acts on it as the call
; returns, whatever it returns), or LK_GUARD for its guard found changed (the call's wrapper, its own locks dropped,
; ends the program as a fault: oscall.s's prog_guard). A16 XY16; A and Y changed, X kept.
lk_call:
        .a16
        .i16
        jsr     k_sltakei
        bcc     @ret
        cmp     #0
        beq     :+
        lda     #LK_GUARD
        sec
        rts
:       lda     #E_BREAK
        sec
@ret:   rts
