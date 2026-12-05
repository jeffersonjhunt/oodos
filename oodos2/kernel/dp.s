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

        .code
        .a8
        .i16

; dp_ready: the card's READY waited for, 1 s at most. Carry set if it never came. A, X and Y changed.
dp_ready:
        jsr     k_ms_start
:       ldy     #DP_STATUS
        lda     [dpb],y
        and     #DP_ST_READY
        bne     :+
        jsr     k_ms_late
        bcc     :-
        rts                            ; (carry set)
:       clc
        rts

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
@poll:  ldy     #DP_EVTHEAD
        lda     [dpb],y                ; the low byte latches the high
        cmp     dp_tail
        bne     @got
        iny
        lda     [dpb],y
        cmp     dp_tail + 1
        bne     @got
        jsr     k_ms_late
        bcc     @poll
        lda     #DP_TIMEOUT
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
