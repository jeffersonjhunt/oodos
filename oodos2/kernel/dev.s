; dev.s: what the device groups share (stage S12, D10: hw/future/oodos2.md, "The device groups' common rules";
; S12a: hw/future/s12a-devices.md).
;
; A device is opened by a program, which owns it: its owner byte holds the program's process ID (S3's owner, as its
; memory and its files are tagged), 0 for none. An exclusive device has one owner at a time: another open, the
; owner's own included, is E_BUSY. A call on a device the caller hasn't opened is E_NOTFOUND if no one has, E_BUSY if
; another has. When a program ends, prog_end (oscall.s) closes its files (ofs_end), then its devices (dev_end), then
; frees its memory (k_owner_free): each device is put back as it was before the open, as its close would.
;
; The groups: (S12b) video ($10, video.s), (S12c) sound ($11, sound.s), input ($12, input.s, over kbd.s's USB
; driver), timing ($13, time.s), serial ($14, serial.s) and (2.14) the OO-AP ($15, ooap.s, in bank 2).

        .include "kernel.inc"

        .zeropage
dv_p:           .res    4              ; the caller's block (+3 kept 0)
dv_q:           .res    4              ; a buffer the block names (+3 kept 0)

        .code

; dev_end: A (8 bits) the ID of a program that has ended: every device it owns closed and put back. A, X and Y changed.
dev_end:
        .a8
        .i16
        pha
        jsr     vid_end                ; (S12b) the display given back, the surfaces freed (video.s)
        pla
        pha
        jsr     snd_end                ; (S12c) the sound card put back, the objects freed (sound.s)
        pla
        pha
        jsr     in_end
        pla
        pha
        jsr     tm_end
        pla
        pha
        jsr     sio_end
        pla
        jsr     w_apend                ; (2.14) the OO-AP reset and cleared (ooap.s, bank 2's; 2.18: under its lock)
        rts

; dv_id: A (8 bits) the caller's process ID (the running process's: k_cur's). X and Y kept.
dv_id:
        .a8
        .i16
        phx
        ldx     K_CUR
        lda     a:PR_ID,x
        plx
        rts

; dv_claim: X the device's owner byte (in the kernel's bank). Free: the caller's ID put there, carry clear. Owned:
; carry set, A E_BUSY. A, X and Y 16 bits in and out; A changed.
dv_claim:
        .a16
        .i16
        A8
        lda     a:0,x
        bne     @busy
        jsr     dv_id
        sta     a:0,x
        A16
        lda     #0
        clc
        rts
@busy:  A16
        lda     #E_BUSY
        sec
        rts

; dv_mine: X the device's owner byte. Carry clear if the caller owns it; else carry set and A E_NOTFOUND (no one
; does) or E_BUSY (another does). A, X and Y 16 bits in and out; A changed.
dv_mine:
        .a16
        .i16
        A8
        lda     a:0,x
        beq     @none
        jsr     dv_id                  ; (A the caller's ID, X kept)
        cmp     a:0,x
        bne     @other
        A16
        clc
        rts
@none:  A16
        lda     #E_NOTFOUND
        sec
        rts
@other: A16
        lda     #E_BUSY
        sec
        rts

; dv_block: A and Y the caller's (a block's low word, its bank in Y's low byte): dv_p set to it. X the length it must
; have at least: carry set and A E_BADARG if its length word is less; else carry clear and A its length. A, X and Y
; 16 bits in and out; Y changed.
dv_block:
        .a16
        .i16
        sta     dv_p
        tya
        and     #$00FF
        sta     dv_p + 2
        stx     dv_q                   ; (for the compare: dv_q is set afresh by dv_buf)
        lda     [dv_p]
        cmp     dv_q
        bcc     @short
        clc
        rts
@short: lda     #E_BADARG
        sec
        rts

; dv_buf: Y the offset in the block (dv_p) of a 24-bit pointer, 4 bytes: dv_q set from it, its top byte 0. A, X and
; Y 16 bits; A changed.
dv_buf:
        .a16
        .i16
        lda     [dv_p],y
        sta     dv_q
        iny
        iny
        lda     [dv_p],y
        and     #$00FF
        sta     dv_q + 2
        rts
