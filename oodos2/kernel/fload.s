; fload.s: a protocol card loaded from a file (stage S12e, hw/future/s12e-loads-events.md): the one mechanism behind
; SND_FLOAD (sound.s) and VID_FLOAD (video.s). A program names a file it has open for reading; the kernel reads it
; through the file group (fs.s's ofs_kcall, on the program's own handle, so OOFS and CP/M volumes alike) a piece at
; a time into fl_buf, its own buffer of FL_BUF bytes, and moves each piece into the card's open transfer by the
; card's DMA channel, in demand mode, as sound.s's sn_feed moves a load from memory. So the program never holds the
; whole object: a sample or a surface larger than its memory loads all the same.
;
; The class driver checks its call and the file first (fl_length: the handle the caller's, the bytes there, the
; length 0 meaning to the file's end), opens the card's transfer by its command, then calls fl_feed. A failure on
; the way (a read error, a piece the card never takes) stops the channel and ends the card's transfer (XABORT), its
; XFERDONE taken off the ring; the class driver then frees what the command made, as it does for a load from memory.
; The file's position moves past the bytes read; after a failure it is wherever the reads stopped.
;
; One load at a time, so the buffer and the variables are one set: (P6c: hw/future/p6.md, section 5) the FLOAD lock
; (fl_own, a sleep lock, WQ_FLOAD) is theirs, taken by VID_FLOAD and SND_FLOAD (video.s's w_vfl, sound.s's w_sfl)
; after their card's lock and before any of this file's globals is filled, held to the call's end; the two cards'
; locks don't exclude each other, and fl_buf is in one bank for both. Holding it, a load sleeps as any call does: on
; its file's reads (each under the file lock alone, so other programs' file calls run between the pieces) and on
; each piece's terminal count (dp.s's dm_wait, on DMA's interrupt). What it keeps of dp.s's across those sleeps (dpb
; and dp_wq: the other card's commands change them meanwhile) it keeps here and puts back (fl_use). Break and a kill
; wait for the call's end, as for any call (the waits are uninterruptible); waiting for the lock is interruptible.
;
; (OODOS 2.18, oodos issue 285) A load that returns at once (SND_FLOAD's SLF_NOWAIT) is fed by sound.s's loader, a
; kernel-only thread of the program (sn_bgrun), in fl_bg's mode: each piece read at the load's own place in the file
; (fl_at: FS_SEEK then FS_READ under one hold of the file lock), so the program's own seeks and reads on the handle
; meanwhile don't change what is loaded; the load stopped between pieces (E_BREAK) when fl_stop asks it (SND_CLOSE)
; or the loader is marked to end (its program's end, SF_KILL); and after a failure its XFERDONE left on the ring for
; the loader to take under the card's lock, which it doesn't hold while it feeds.

        .include "kernel.inc"
        .macpack longbranch

FL_BUF          = 4096                 ; the kernel's buffer: a file's piece, read then moved to the card

        .bss
fl_fh:          .res    2              ; the caller's file handle
fl_left:        .res    4              ; the bytes still to go (fl_length: in, the caller's length, 0 to the end)
fl_n:           .res    2              ; this piece's bytes
fl_got:         .res    2              ;   read into fl_buf so far
fl_pos:         .res    4              ; fl_length: the file's position
fl_end:         .res    4              ;   and its length
fl_reg:         .res    2              ; the DMA channel's registers' offset (DMA_Bn), set by the class driver
fl_ch:          .res    1              ;   its bit (DMA_CHn) in STATUS and ABORT
fl_card:        .res    1              ;   its CARD value: the card's module, with DMA_WIDE if DP_DATA takes words
fl_rw:          .res    RWB_SIZE       ; FS_READ's block
fl_sk:          .res    SKB_SIZE       ; FS_SEEK's
fl_own:         .res    2              ; (P6c) the FLOAD lock (SL_OWN): a sleep lock, WQ_FLOAD
fl_lkn:         .res    2              ;   (SL_N)
        .assert fl_lkn = fl_own + SL_N && SL_SIZE = 4, error, "fl_own: a sleep lock's layout"
fl_dpb:         .res    3              ; (P6c) fl_feed: dpb, the card's, kept across its sleeps
fl_wq:          .res    1              ;   and dp_wq
fl_bg:          .res    2              ; (2.18) bit 7: fl_feed is the loader's (sound.s's sn_bgrun), in its mode above
fl_at:          .res    4              ;   where its next piece is read from
fl_stop:        .res    2              ;   bit 7: stop it between pieces (sound.s: SND_CLOSE's)
fl_pp:          .res    4              ;   (R311-2) the handle's own position, kept while a piece is read

        .segment "FARBSS": far         ; (P6a) bank 2, by long addressing: hw/future/p6.md, section 1
fl_buf:         .res    FL_BUF         ; (in bank OS_FBANK, which it can't cross: FAR is one bank, kernel.cfg)

        .code
        .a8
        .i16

; fl_take: (P6c) the FLOAD lock taken at a call's top, interruptibly (dp.s's lk_call), the caller's A and Y kept.
; Carry clear: taken; carry set: A E_BREAK or LK_GUARD, as lk_call's. fl_drop: dropped (handed to its first waiter); A, X,
; Y and the flags kept. A16 XY16, the kernel lock held.
fl_take:
        .a16
        .i16
        pha
        phy
        ldx     #.loword(fl_own)
        lda     #WQ_FLOAD
        jsr     lk_call
        ply
        bcs     :+
        pla
        rts
:       plx                            ; (the caller's A dropped; A lk_call's)
        rts
fl_drop:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #.loword(fl_own)
        lda     #WQ_FLOAD
        jsr     k_sldrop
        plx
        pla
        plp
        rts

; fl_use: (P6c) dpb and dp_wq put back as fl_feed found them (another card's command may have changed them while it
; slept). A kept; widths kept.
fl_use:
        php
        sep     #$20
        .a8
        pha
        lda     fl_dpb
        sta     dpb
        lda     fl_dpb + 1
        sta     dpb + 1
        lda     fl_dpb + 2
        sta     dpb + 2
        lda     fl_wq
        sta     dp_wq
        pla
        plp
        rts

; fl_length: fl_fh a handle of the running program's, fl_left the bytes it asks for (0: to the file's end). Carry
; clear: fl_left the bytes to load, 1 at least, all of them in the file from its position, and the position as it
; was. Carry set, A the error: the file group's for the handle (E_NOTFOUND not the caller's, E_ISDIR a folder),
; E_BADARG for no bytes there or fewer than asked. A16 XY16 in and out; A, X and Y changed.
fl_length:
        .a16
        .i16
        stz     fl_sk + SKB_OFFSET     ; where it is: FS_SEEK by 0 from the position
        stz     fl_sk + SKB_OFFSET + 2
        lda     #FSS_CUR
        jsr     fl_seek
        bcs     @ret
        sta     fl_pos
        stx     fl_pos + 2
        lda     #FSS_END               ; its length: by 0 from the end
        jsr     fl_seek
        bcs     @ret
        sta     fl_end
        stx     fl_end + 2
        lda     fl_pos                 ; and back where it was
        sta     fl_sk + SKB_OFFSET
        lda     fl_pos + 2
        sta     fl_sk + SKB_OFFSET + 2
        lda     #FSS_SET
        jsr     fl_seek
        bcs     @ret
        lda     fl_end                 ; fl_end: the bytes from the position on
        sec
        sbc     fl_pos
        sta     fl_end
        lda     fl_end + 2
        sbc     fl_pos + 2
        sta     fl_end + 2
        lda     fl_left
        ora     fl_left + 2
        bne     @asked
        lda     fl_end                 ; 0: all of them
        sta     fl_left
        lda     fl_end + 2
        sta     fl_left + 2
        ora     fl_left
        beq     @bad
        clc
        rts
@asked: lda     fl_end + 2             ; asked: there must be as many
        cmp     fl_left + 2
        bne     :+
        lda     fl_end
        cmp     fl_left
:       bcc     @bad
        clc
@ret:   rts
@bad:   lda     #E_BADARG
        sec
        rts

; fl_seek: FS_SEEK of fl_fh, by fl_sk's offset from A (FSS_). Carry clear: A and X the new position; carry set: A
; the error. A16 XY16; A, X and Y changed.
fl_seek:
        .a16
        .i16
        sta     fl_sk + SKB_WHENCE
        lda     #SKB_SIZE
        sta     fl_sk + SKB_LEN
        lda     fl_fh
        sta     fl_sk + SKB_HANDLE
        lda     #.loword(fl_sk)
        ldx     #FS_SEEK & $FF
        jmp     ofs_kcall

; fl_feed: the transfer open on dpb's card fed with fl_left bytes of the file fl_fh, from its position: a piece of
; FL_BUF bytes at most read into fl_buf (as many reads as it takes), then moved by the channel fl_reg/fl_ch in demand
; mode, memory to the card, the CPU's view, CARD fl_card; each piece's terminal count waited for, 1 s at most (the
; card takes as fast as the bus gives). DP_CTRL's DRQ on meanwhile, off at the end. Carry clear: every byte moved,
; the card's XFERDONE still to come, and (P6c) dpb and dp_wq as they were at its call. Carry set, A the error: the file group's (a read error: E_IO), E_BADARG (the file
; ended first), or E_IO (a piece the card never took); the channel stopped and the card's transfer ended (XABORT),
; its XFERDONE taken off the ring. A16 XY16 in and out; A, X and Y changed.
fl_feed:
        .a16
        .i16
        A8
        lda     dpb                    ; (P6c) the card's, kept for after each sleep (fl_use)
        sta     fl_dpb
        lda     dpb + 1
        sta     fl_dpb + 1
        lda     dpb + 2
        sta     fl_dpb + 2
        lda     dp_wq
        sta     fl_wq
        lda     fl_ch
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        ldx     fl_reg
        lda     fl_card
        sta     f:DMA_CARD,x
        lda     #DMA_DEMAND_OUT
        sta     f:DMA_MODE,x
        lda     #0
        sta     f:DMA_ASPACE,x         ; the CPU's view
        ldy     #DP_CTRL
        lda     #DP_CTRL_DRQ
        sta     [dpb],y
@piece: A16
        lda     fl_bg                  ; (2.18) the loader's: stopped between pieces, when asked or marked to end
        and     #$0080
        beq     :+
        lda     fl_stop
        and     #$0080
        bne     @stop
        ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     :+
@stop:  lda     #E_BREAK
        jmp     @fail
:       lda     fl_left + 2            ; this piece: FL_BUF bytes, or what is left
        bne     :+
        lda     fl_left
        cmp     #FL_BUF
        bcc     :++
:       lda     #FL_BUF
:       sta     fl_n
        stz     fl_got
@read:  lda     fl_bg                  ; (2.18) the loader's: read at its own place, the seek and the read under one
        and     #$0080                 ;   hold of the file lock
        beq     @rd
        jsr     fk_take
        stz     fl_sk + SKB_OFFSET     ; (R311-2) the program's position first, put back after the read (fl_fkd)
        stz     fl_sk + SKB_OFFSET + 2
        lda     #FSS_CUR
        jsr     fl_seek
        bcs     @sf
        sta     fl_pp
        stx     fl_pp + 2
        lda     fl_at
        clc
        adc     fl_got
        sta     fl_sk + SKB_OFFSET
        lda     fl_at + 2
        adc     #0
        sta     fl_sk + SKB_OFFSET + 2
        lda     #FSS_SET
        jsr     fl_seek
        bcc     @rd
        jsr     fl_fkd                 ; (the position put back, the file lock dropped: A and carry kept)
        jmp     @fail
@sf:    jsr     fk_drop                ; (A and carry kept)
        jmp     @fail
@rd:    lda     #RWB_SIZE              ; the rest of the piece into fl_buf, from fl_got
        sta     fl_rw + RWB_LEN
        lda     fl_fh
        sta     fl_rw + RWB_HANDLE
        lda     #.loword(fl_buf)
        clc
        adc     fl_got
        sta     fl_rw + RWB_BUF
        lda     #^fl_buf               ; (P6a) its bank: OS_FBANK, not the kernel's
        sta     fl_rw + RWB_BUF + 2
        .assert ^fl_buf = OS_FBANK, error, "fl_length: fl_buf in bank 2 (FARBSS)"
        .assert ^(fl_buf + FL_BUF - 1) = ^fl_buf, error, "fl_length: fl_buf within its bank"
        lda     fl_n
        sec
        sbc     fl_got
        sta     fl_rw + RWB_COUNT
        stz     fl_rw + RWB_DONE
        lda     #.loword(fl_rw)
        ldx     #FS_READ & $FF
        jsr     ofs_kcall
        jsr     fl_fkd                 ; (2.18) the loader's hold of the file lock dropped
        jcs     @fail                  ; (the file group's error)
        lda     fl_rw + RWB_DONE
        jeq     @short                 ; the file ended first
        clc
        adc     fl_got
        sta     fl_got
        cmp     fl_n
        jcc     @read                  ; a part: the rest read again
        A8
        ldx     fl_reg                 ; the piece to the card
        lda     #<fl_buf
        sta     f:DMA_ADDR,x
        lda     #>fl_buf
        sta     f:DMA_ADDR + 1,x
        lda     #^fl_buf
        sta     f:DMA_ADDR + 2,x
        lda     fl_n
        sta     f:DMA_COUNT,x
        lda     fl_n + 1
        sta     f:DMA_COUNT + 1,x
        lda     #DMA_ENABLE
        sta     f:DMA_CTRL,x
        lda     fl_ch                  ; (P6c) asleep until its terminal count, or 1 s (dp.s's dm_wait)
        jsr     dm_wait
        bcc     @tc
        A16
        lda     #E_IO                  ; the card stopped taking it
        jmp     @fail
        .a8
@tc:    lda     fl_ch
        sta     f:DMA_STATUS
        A16
        lda     fl_at                  ; (2.18) the loader's place: past the piece
        clc
        adc     fl_n
        sta     fl_at
        lda     fl_at + 2
        adc     #0
        sta     fl_at + 2
        lda     fl_left
        sec
        sbc     fl_n
        sta     fl_left
        lda     fl_left + 2
        sbc     #0
        sta     fl_left + 2
        ora     fl_left
        beq     :+
        A8                             ; (P6c) a switch wanted (the slice used, a wake): taken between the pieces, as
        lda     K_RESCHED              ;   os_ret takes it, so a program woken by the file lock's drop gets its call in
        A16                            ;   before the next read takes the lock again (the wait-restart rule: fl_use)
        beq     @next
        jsr     k_giveup               ; (P6d: but not while the caller is in a hold)
@next:  jmp     @piece
:       A8
        jsr     fl_use                 ; (P6c) the card's again
        ldy     #DP_CTRL               ; DRQ off
        lda     #0
        sta     [dpb],y
        A16
        clc
        rts
@short: lda     #E_BADARG
@fail:  pha                            ; (A16: the error)
        A8
        lda     fl_ch                  ; the channel stopped, the card's transfer ended
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        jsr     fl_use                 ; (P6c) the card's again
        ldy     #DP_CTRL
        lda     #DP_CTRL_XABORT        ; (DRQ cleared with it)
        sta     [dpb],y
        bit     fl_bg                  ; (2.18) the loader's: its XFERDONE taken under the card's lock, by it
        bmi     :+
        lda     #DP_EV_XFERDONE
        jsr     dp_wait
:       A16
        pla
        sec
        rts

; fl_fkd: (2.18) fl_feed's read done: in fl_bg's mode, (R311-2) the handle's position put back where the program had
; it (fl_pp: a seek back to a place it was at can't fail; were it to, the read's result stands), then the hold of the
; file lock its seek took dropped. Any widths; A, X, Y and the flags kept.
fl_fkd:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        lda     fl_bg
        and     #$0080
        beq     :+
        lda     fl_pp
        sta     fl_sk + SKB_OFFSET
        lda     fl_pp + 2
        sta     fl_sk + SKB_OFFSET + 2
        lda     #FSS_SET
        jsr     fl_seek
        jsr     fk_drop
:       ply
        plx
        pla
        plp
        rts
