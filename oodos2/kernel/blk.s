; blk.s: the block devices and the sector cache (stage S5, D5: hw/future/s5-block.md).
;
; The block layer is what the kernel's file systems sit on (S6's OOFS, S9's CP/M driver): read N sectors, write N
; sectors, a barrier and a flush, per block unit, all through one sector cache (fs.md, "The sector cache"). The
; units are 0-7, the SD card's (sd.s): 0 the whole card, 1-7 the image files it serves; a later device's would be the
; next eight, behind a table of its own.
;
; The calls, each by JSR from the kernel's bank, A 8 bits, X and Y 16, D OS_DP and the data bank OS_BANK, X a request
; (BR_ in kernel.inc) in the kernel's bank; the main line only (never an interrupt handler), no re-entry. Each
; returns carry clear, or carry set with a K_E_ code in A. Interrupts are left as they were: the waits poll.
;
;   blk_read        BR_COUNT sectors (1-BLK_MAX) of BR_UNIT from BR_LBA into BR_BUF (BRF_TOP: DMA-only memory)
;   blk_write       the same, from BR_BUF
;   blk_barrier     BR_UNIT's writes so far on the card (durable), then the card's FLUSH: OOFS's barrier
;   blk_flush       every unit's, as blk_barrier: what a program's end and leaving to the ROM do
;   blk_info        BR_LBA the unit's sectors, BR_FLAGS BRF_RO if it is read-only
;   blk_mount       unit BR_UNIT (1-7) the card's FAT file at BR_BUF (a path), BRF_RO for read-only
;   blk_unmount     unit BR_UNIT (1-7) detached, its cache written and dropped first
;
; The far entries (bkf_, below) are the same calls for code in another bank (S6's C): JSL, A, X and Y 16 bits, A/Y a
; 24-bit pointer to the request, as OS_CALL takes a block (D1); back with carry and A (0, or the K_E_ code), D and
; the data bank kept, the request copied back (blk_info's answer).
;
; Errors: K_E_BADARG (a unit past 7, a count of 0 or over BLK_MAX, sectors past the unit's end), K_E_NOTFOUND (the
; unit isn't mounted), K_E_NOMEDIA, K_E_IO, K_E_WPROT, K_E_CHANGED (the first call on each unit after a card was
; put in or taken out: the cache was dropped, its unwritten sectors lost), K_E_NOMEM (no memory for the cache).
;
; The cache (PROPOSED, P3-P7 in s5-block.md): BC_SLOTS sectors, the sectors themselves in DMA-only memory (the RAM
; under the top megabyte, mem.s's dm_), else in the CPU's RAM; the index in bank 2 (P6a's FARBSS, by long
; addressing): for each slot its unit, LBA and flags, a hash chain (by the LBA's low byte and the unit) and its
; place in a list from the most recently used (bc_head) to the least (bc_tail), whose slot is the one taken when a
; new sector needs one. Every sector moves between a slot and a caller's buffer by DMA (channel 3, memory to memory:
; k_copy), and between a slot and the card by channel 0 (sd.s): the CPU never copies a sector.
;
;   - **Reads** take each sector from its slot; a run of sectors not in the cache (up to BLK_RUN) is read from the
;     card in one command, into slots taken first, then copied out. A failed read leaves none of them cached.
;   - **Writes** are written back: into a slot (taken, or the sector's own), marked dirty, nothing to the card. A
;     dirty slot reaches the card when its slot is taken for another sector (written alone), at a barrier or a
;     flush, or not at all if the card is changed first (counted in bc_lost). A failed write leaves it dirty (1.x's
;     rule), so nothing points at a sector never written.
;   - **A barrier** (blk_barrier, for one unit) writes every dirty slot of the unit, in runs of consecutive LBAs, and
;     then sends the card's FLUSH; it returns when all of it is done. So every write before it is on the card, and
;     durable, before any write after it can be: a write after it is only cached until its own barrier, flush or
;     eviction. If a barrier fails, its unit is "owed" (bc_owed): its dirty slots stay, and before any later write
;     or eviction of that unit the barrier is tried again, so a later write never reaches the card before an
;     earlier one.
;   - **Write-protect** (s-rtc.md's second part, S5's open point): a barrier or an eviction that meets K_E_WPROT
;     (the card's switch turned on under cached writes) can never write them. The unit's dirty sectors are dropped
;     and counted lost (bc_lost), the unit made read-only, and nothing of it is owed (bc_wplost); the error is said
;     once: by the barrier itself, or after an eviction by the unit's next barrier, flush or write (bc_wpn). Its
;     unmount then succeeds. Any other error (K_E_IO) leaves the unit owed, as above.

        .include "kernel.inc"
        .macpack longbranch

        .zeropage
cp_src:         .res    4              ; k_copy: the source (24 bits) and its DMA space,
cp_dst:         .res    4              ;   the destination and its space,
cp_len:         .res    2              ;   the bytes
bk_rq:          .res    2              ; the request's address
bk_unit:        .res    2              ; its unit (a word: the high byte 0)
bk_lba:         .res    4              ; its first sector
bk_cnt:         .res    2              ; its sectors
bk_buf:         .res    4              ; the next sector's place in its buffer, and the buffer's DMA space
bk_flg:         .res    1              ; its BRF_ flags
bk_i:           .res    2              ; the sector at hand: 0 to bk_cnt - 1
lb_cur:         .res    4              ; bc_find's key: the LBA,
fd_ux:          .res    2              ;   and the unit (a word)
bt:             .res    2              ; scratch
bc_bk:          .res    2              ; (P6a) bc_hadd, bc_hdel: the slot's chain (x 2), bc_bucket's Y
rr_n:           .res    2              ; bk_fill: the run's sectors,
rr_j:           .res    2              ;   and the one at hand (x 2)
sy_u:           .res    2              ; bc_sync, bc_evict: the unit,
sy_x:           .res    2              ;   the slot at hand,
sy_n:           .res    2              ;   the run's sectors,
sy_prog:        .res    2              ;   a pass wrote something
sy_j:           .res    2              ;   the run's sector at hand (x 2)
sy_err:         .res    1              ; blk_flush: the first error
bk_lost0:       .res    2              ; blk_idle: bc_lost before

        .segment "FARBSS": far         ; (P6a) bank 2, by long addressing: hw/future/p6.md, section 1
bc_lbl:         .res    BC_SLOTS * 2   ; each slot's LBA, its low word,
bc_lbh:         .res    BC_SLOTS * 2   ;   its high word,
bc_unit:        .res    BC_SLOTS * 2   ;   its unit ($00FF: free),
bc_flg:         .res    BC_SLOTS * 2   ;   its BCF_ flags,
bc_hnx:         .res    BC_SLOTS * 2   ;   the next slot in its hash chain (x 2; BC_NONE),
bc_new:         .res    BC_SLOTS * 2   ;   the next more recently used (x 2; BC_NONE: it is bc_head),
bc_old:         .res    BC_SLOTS * 2   ;   the next less recently used (BC_NONE: it is bc_tail)
bc_hash:        .res    BC_HASH * 2    ; each chain's first slot (x 2), BC_NONE
rr_slots:       .res    BLK_RUN * 2    ; bk_fill's run: its slots
sy_slots:       .res    BLK_RUN * 2    ; bc_sync's run: its slots

        .bss
bc_head:        .res    2              ; the most recently used slot (x 2)
bc_tail:        .res    2              ; the least: the next to be taken
bc_end:         .res    2              ; the slots x 2 (0: no cache)
bc_n:           .res    2              ; the slots
bc_base:        .res    2              ; slot 0's page (its address / 256): slot s is at (bc_base + 2s) x 256
bc_space:       .res    1              ; the slots' DMA space: DMA_SP_RAM (DMA-only memory) or 0 (the CPU's RAM)
bc_owed:        .res    1              ; bit u: unit u's last barrier failed: its dirty slots are owed one
bc_wfl:         .res    1              ; bit u: a sector of unit u went to the card since its last FLUSH
bc_chg:         .res    1              ; bit u: unit u's next call says K_E_CHANGED (the card was changed)
bc_lost:        .res    2              ; dirty sectors dropped (a card change, a write-protected card), since the boot
bc_wpn:         .res    1              ; bit u: unit u's dirty sectors were dropped (K_E_WPROT), not yet said
bk_freq:        .res    BR_SIZE        ; a far call's request, copied in and back
bk_fptr:        .res    4              ;   its caller's pointer
bk_fres:        .res    2              ;   and the result: A
bk_fc:          .res    1              ;   and the carry (bit 0)

        .code
        .a8
        .i16

; --- start-up -------------------------------------------------------------------------------------------------------

; blk_init: at boot, after time_init (interrupts on): DMA-only memory found and set up, the cache's room taken (in
; it, else in the CPU's RAM), the cache emptied, then the SD card's driver started (sd_init). A, X and Y changed.
blk_init:
        .a8
        .i16
        jsr     dm_probe
        jsr     dm_init
        lda     #OWN_KERNEL
        ldx     #BC_SLOTS * SECTOR / DM_UNIT
        jsr     dm_alloc
        bcs     @cpu
        A16
        txa
        asl     a
        asl     a
        asl     a
        asl     a                      ; units of 16 pages
        clc
        adc     #DM_BASE >> 8
        sta     bc_base
        A8
        lda     #DMA_SP_RAM
        sta     bc_space
        bra     @slots
@cpu:   lda     #OWN_KERNEL            ; no DMA-only memory: the CPU's RAM, on a bank boundary
        ldx     #BC_SLOTS * SECTOR / $100
        ldy     #MF_BANK
        jsr     mem_alloc
        bcs     @none
        stx     bc_base
        stz     bc_space
@slots: ldx     #BC_SLOTS
        bra     :+
@none:  ldx     #0
:       stx     bc_n
        A16
        txa
        asl     a
        sta     bc_end
        A8
        jsr     bc_reset
        jmp     sd_init
        .assert BC_SLOTS * SECTOR / DM_UNIT <= DM_RUN_MAX, error, "blk_init: the cache is one run of DMA-only memory"

; bc_reset: every slot free, in a list from slot 0 (the most recent) to the last, every hash chain empty, no unit
; owed, flushed or changed. A, X and Y changed.
bc_reset:
        .a8
        .i16
        A16
        ldx     #0
@slot:  cpx     bc_end
        bcs     @hash
        lda     #0                     ; (P6a: no STZ long)
        sta     bc_flg,x
        lda     #$00FF
        sta     bc_unit,x
        lda     #BC_NONE
        sta     bc_hnx,x
        txa
        beq     :+
        dec     a
        dec     a
        bra     :++
:       lda     #BC_NONE
:       sta     bc_new,x
        txa
        inc     a
        inc     a
        cmp     bc_end
        bcc     :+
        lda     #BC_NONE
:       sta     bc_old,x
        inx
        inx
        bra     @slot
@hash:  ldx     #0
        lda     #BC_NONE
:       sta     bc_hash,x
        inx
        inx
        cpx     #BC_HASH * 2
        bcc     :-
        sta     bc_head
        sta     bc_tail
        lda     bc_end
        beq     :+
        stz     bc_head
        dec     a
        dec     a
        sta     bc_tail
:       A8
        stz     bc_owed
        stz     bc_wfl
        stz     bc_chg
        stz     bc_wpn
        rts

; --- the calls ------------------------------------------------------------------------------------------------------

; blk_read: X the request. Its sectors into its buffer, each from the cache or (a run of them at a time) the card.
blk_read:
        .a8
        .i16
        jsr     blk_enter
        bcs     @ret
        jsr     blk_up
        bcs     @ret
        jsr     blk_range
        bcs     @ret
        A16
        stz     bk_i
@sec:   lda     bk_i
        cmp     bk_cnt
        bcs     @done
        jsr     bk_key
        jsr     bc_find
        bcs     @miss
        jsr     bc_touch               ; a hit
        jsr     bk_out
        inc     bk_i
        bra     @sec
@miss:  jsr     bk_fill                ; a run of misses: read, cached, copied out
        bcc     @sec
        A8
        rts
@done:  A8
        clc
@ret:   rts

; blk_write: X the request. Its sectors from its buffer into the cache, dirty; nothing to the card but what a slot
; taken for them has to write first.
blk_write:
        .a8
        .i16
        jsr     blk_enter
        jcs     @ret
        jsr     blk_up
        jcs     @ret
        jsr     blk_range
        jcs     @ret
        ldx     bk_unit
        lda     sd_uf,x
        and     #SDU_RO
        beq     :+
        lda     bk_bits,x
        trb     bc_wpn                 ; (a loss bc_wplost noted is said by this too)
        lda     #K_E_WPROT
        sec
        rts
:       lda     bc_owed
        and     bk_bits,x
        beq     :+
        A16
        lda     bk_unit
        jsr     bc_sync                ; a barrier owed: first, so this write comes after
        A8
        bcs     @ret
:       A16
        stz     bk_i
@sec:   lda     bk_i
        cmp     bk_cnt
        bcs     @done
        jsr     bk_key
        jsr     bc_find
        bcc     @hit
        jsr     bc_take
        bcs     @err
        jsr     bk_ro                  ; (taking a slot may have met the card's write-protect: bc_evict)
        bcs     @err
        jsr     bk_key                 ; (taking a slot may have written one, which changes the key)
        lda     fd_ux
        sta     bc_unit,x
        lda     lb_cur
        sta     bc_lbl,x
        lda     lb_cur + 2
        sta     bc_lbh,x
        lda     #BCF_VALID
        sta     bc_flg,x
        jsr     bc_hadd
@hit:   jsr     bc_touch
        jsr     bk_in
        lda     bc_flg,x
        ora     #BCF_DIRTY
        sta     bc_flg,x
        inc     bk_i
        bra     @sec
@err:   A8
        rts
@done:  A8
        clc
@ret:   rts

; bk_ro: in blk_write, after a slot was taken: if that made the unit read-only (an eviction met K_E_WPROT and dropped
; its dirty sectors, this write's among them), the write fails with K_E_WPROT, the loss said. A 16 bits; X kept.
bk_ro:
        .a16
        phx
        ldx     bk_unit
        A8
        lda     sd_uf,x
        and     #SDU_RO
        beq     :+
        lda     bk_bits,x
        trb     bc_wpn
        A16
        plx
        lda     #K_E_WPROT
        sec
        rts
:       A16
        plx
        clc
        rts

; blk_barrier: X the request (its unit). Every dirty sector of the unit on the card, then the card's FLUSH.
blk_barrier:
        .a8
        .i16
        jsr     blk_enter
        bcs     @ret
        A16
        lda     bk_unit
        jsr     bc_sync
        A8
@ret:   rts

; blk_flush: every unit's dirty sectors on the card, and the card's FLUSH, as a barrier on each unit that has any
; (or had one written since its last FLUSH). X a request, which isn't read. Carry set, A the first error (the other
; units are still tried).
blk_flush:
        .a8
        .i16
        jsr     bc_change
        stz     sy_err
        A16
        stz     bk_unit
@unit:  lda     bk_unit
        jsr     bc_dirtyp
        bne     @sync
        ldx     bk_unit
        A8
        lda     bc_wfl
        ora     bc_wpn                 ; (a loss not yet said: the barrier says it)
        and     bk_bits,x
        A16
        beq     @next
@sync:  lda     bk_unit
        jsr     bc_sync
        bcc     @next
        A8
        ldx     sy_err
        bne     :+
        sta     sy_err
:       A16
@next:  inc     bk_unit
        lda     bk_unit
        cmp     #BLK_UNITS
        bcc     @unit
        A8
        lda     sy_err
        beq     :+
        sec
        rts
:       clc
        rts

; blk_info: X the request (its unit). Its BR_LBA the unit's sectors, its BR_FLAGS BRF_RO if the unit is read-only.
blk_info:
        .a8
        .i16
        jsr     blk_enter
        bcs     @ret
        jsr     blk_up
        bcs     @ret
        A16
        lda     bk_unit
        asl     a
        asl     a
        tay
        ldx     bk_rq
        lda     sd_secs,y
        sta     a:BR_LBA,x
        lda     sd_secs + 2,y
        sta     a:BR_LBA + 2,x
        A8
        ldy     bk_unit
        lda     sd_uf,y
        and     #SDU_RO
        beq     :+
        lda     #BRF_RO
:       sta     a:BR_FLAGS,x
        clc
@ret:   rts
        .assert SDU_RO = BRF_RO, error, "blk_info: SDU_RO is BRF_RO"

; blk_mount: X the request: its unit (1-7) the card's FAT file at BR_BUF, read-only with BRF_RO. A unit mounted
; already is replaced: its dirty sectors written and its cache dropped first.
blk_mount:
        .a8
        .i16
        jsr     blk_enter
        bcs     @ret
        jsr     bk_image
        bcs     @ret
        A16
        lda     bk_buf
        sta     sp_path
        lda     bk_buf + 2
        and     #$00FF
        sta     sp_path + 2
        A8
        lda     bk_flg
        sta     sp_flags
        lda     bk_unit
        ldx     #BD_MOUNT
        jsr     bd_call
@ret:   rts

; blk_unmount: X the request: its unit (1-7) detached, its dirty sectors written and its cache dropped first.
blk_unmount:
        .a8
        .i16
        jsr     blk_enter
        bcs     @ret
        jsr     blk_up
        bcs     @ret
        jsr     bk_image
        bcs     @ret
        lda     bk_unit
        ldx     #BD_UNMOUNT
        jsr     bd_call
@ret:   rts

; bk_image: for blk_mount and blk_unmount: the unit one of 1-7, its dirty sectors written (if it is up) and its
; slots dropped. Carry set, A the error.
bk_image:
        .a8
        .i16
        lda     bk_unit
        beq     @bad
        ldx     bk_unit
        lda     sd_uf,x
        and     #SDU_UP
        beq     @drop
        lda     bc_wpn                 ; a loss not yet said: the barrier says it (and the next unmount succeeds)
        and     bk_bits,x
        A16
        bne     :+
        lda     bk_unit
        jsr     bc_dirtyp
        beq     :++
:       lda     bk_unit
        jsr     bc_sync
        A8
        bcs     @ret
:       A8
@drop:  A16
        lda     bk_unit
        jsr     bc_dropu
        A8
        ldx     bk_unit
        lda     bk_bits,x
        trb     bc_owed
        trb     bc_wfl
        trb     bc_wpn
        clc
@ret:   rts
@bad:   lda     #K_E_BADARG
        sec
        rts

; --- a call's start -------------------------------------------------------------------------------------------------

; blk_enter: X the request, copied into bk_; its unit checked; a card change taken (the cache dropped); the unit's
; note of one (K_E_CHANGED, once); the card identified if it isn't known. Carry set, A the error. A, X, Y changed.
blk_enter:
        .a8
        .i16
        stx     bk_rq
        lda     a:BR_UNIT,x
        cmp     #BLK_UNITS
        bcs     @bad
        sta     bk_unit
        stz     bk_unit + 1
        lda     a:BR_FLAGS,x
        sta     bk_flg
        A16
        lda     a:BR_LBA,x
        sta     bk_lba
        lda     a:BR_LBA + 2,x
        sta     bk_lba + 2
        lda     a:BR_COUNT,x
        sta     bk_cnt
        lda     a:BR_BUF,x
        sta     bk_buf
        lda     a:BR_BUF + 1,x
        sta     bk_buf + 1             ; (and its bank)
        lda     bc_end
        A8
        beq     @nomem
        stz     bk_buf + 3
        lda     bk_flg
        and     #BRF_TOP
        beq     :+
        lda     #DMA_SP_RAM
        sta     bk_buf + 3
:       jsr     bc_change
        ldx     bk_unit
        lda     bc_chg
        and     bk_bits,x
        beq     :+
        lda     bk_bits,x
        trb     bc_chg
        lda     #K_E_CHANGED
        sec
        rts
:       lda     sd_known
        bne     :+
        ldx     #BD_IDENT
        jsr     bd_call
        bcs     @ret
:       clc
@ret:   rts
@bad:   lda     #K_E_BADARG
        sec
        rts
@nomem: lda     #K_E_NOMEM
        sec
        rts

; blk_up: the unit is there (the card, or a mounted image). Carry set, A K_E_NOTFOUND. A and X changed.
blk_up:
        .a8
        .i16
        ldx     bk_unit
        lda     sd_uf,x
        and     #SDU_UP
        beq     :+
        clc
        rts
:       lda     #K_E_NOTFOUND
        sec
        rts

; blk_range: the count 1 to BLK_MAX, and every sector inside the unit. Carry set, A K_E_BADARG. A and X changed.
blk_range:
        .a8
        .i16
        A16
        lda     bk_cnt
        beq     @bad
        cmp     #BLK_MAX + 1
        bcs     @bad
        lda     bk_unit
        asl     a
        asl     a
        tax
        lda     bk_lba
        clc
        adc     bk_cnt
        sta     bt                     ; the sector after the last, its low word
        lda     bk_lba + 2
        adc     #0
        bcs     @bad                   ; past 32 bits
        cmp     sd_secs + 2,x
        bcc     @ok
        bne     @bad
        lda     bt
        cmp     sd_secs,x
        beq     @ok
        bcs     @bad
@ok:    A8
        clc
        rts
@bad:   A8
        lda     #K_E_BADARG
        sec
        rts

; --- moving sectors (A 16 bits from here to the index's end) --------------------------------------------------------

; bk_key: lb_cur the request's sector bk_i (bk_lba + bk_i), fd_ux its unit. A changed; X and Y kept.
bk_key:
        .a16
        lda     bk_unit
        sta     fd_ux
        lda     bk_lba
        clc
        adc     bk_i
        sta     lb_cur
        lda     bk_lba + 2
        adc     #0
        sta     lb_cur + 2
        rts

; bk_out: slot X's sector into the request's buffer, which moves on a sector. bk_in: the buffer's sector into slot
; X, likewise. X kept; A and Y changed.
bk_out:
        .a16
        jsr     bk_slot_src
        lda     bk_buf
        sta     cp_dst
        lda     bk_buf + 2             ; the bank and the space
        sta     cp_dst + 2
        bra     bk_move
bk_in:
        .a16
        jsr     bk_slot_dst
        lda     bk_buf
        sta     cp_src
        lda     bk_buf + 2
        sta     cp_src + 2
bk_move:
        lda     #SECTOR
        sta     cp_len
        A8
        jsr     k_copy
        A16
        lda     bk_buf + 1
        clc
        adc     #SECTOR >> 8
        sta     bk_buf + 1             ; the next sector's place (across a bank too)
        rts

; bk_slot_src, bk_slot_dst: cp_src (or cp_dst) slot X's sector: its address and space. X kept; A changed.
bk_slot_src:
        .a16
        txa
        clc
        adc     bc_base
        sta     cp_src + 1
        A8
        stz     cp_src
        lda     bc_space
        sta     cp_src + 3
        A16
        rts
bk_slot_dst:
        .a16
        txa
        clc
        adc     bc_base
        sta     cp_dst + 1
        A8
        stz     cp_dst
        lda     bc_space
        sta     cp_dst + 3
        A16
        rts

; bk_fill: the request's sector bk_i isn't cached: it and the sectors after it that aren't either (up to BLK_RUN, and
; the request's end) read from the card in one command, into slots taken for them, which are then cached and copied
; out; bk_i moves past them. Carry set, A the error (8 bits): none of them cached. A, X and Y changed.
bk_fill:
        .a16
        lda     #1
        sta     rr_n
@len:   lda     rr_n
        cmp     #BLK_RUN
        bcs     @take
        clc
        adc     bk_i
        cmp     bk_cnt
        bcs     @take
        inc     bk_i
        lda     bk_i
        clc
        adc     rr_n
        dec     a
        sta     bk_i                   ; (bk_i + rr_n, for bk_key; put back below)
        jsr     bk_key
        lda     bk_i
        sec
        sbc     rr_n
        sta     bk_i
        jsr     bc_find
        bcc     @take                  ; cached: the run ends before it
        inc     rr_n
        bra     @len
@take:  ;  The slots, each taken (which may write a dirty one first) and marked NEW.
        stz     rr_j
@slot:  lda     rr_j
        lsr     a
        cmp     rr_n
        bcs     @read
        jsr     bc_take
        jcs     @fail
        txa
        ldx     rr_j                   ; (P6a: rr_slots in bank 2, reached by X: no long form indexed by Y)
        sta     rr_slots,x
        tax
        lda     bk_unit
        sta     bc_unit,x
        lda     #BCF_NEW
        sta     bc_flg,x
        lda     rr_j
        lsr     a
        clc
        adc     bk_lba
        sta     bc_lbl,x
        lda     bk_lba + 2
        adc     #0
        sta     bc_lbh,x
        lda     bc_lbl,x
        clc
        adc     bk_i
        sta     bc_lbl,x
        lda     bc_lbh,x
        adc     #0
        sta     bc_lbh,x
        inc     rr_j
        inc     rr_j
        bra     @slot
@read:  ;  The run: one command, into the slots.
        ldy     #0
        stz     rr_j
:       ldx     rr_j
        lda     rr_slots,x
        tax
        jsr     bc_listaddr
        iny
        iny
        iny
        iny
        inc     rr_j
        inc     rr_j
        lda     rr_j
        lsr     a
        cmp     rr_n
        bcc     :-
        jsr     bk_key
        lda     lb_cur
        sta     sr_lba
        lda     lb_cur + 2
        sta     sr_lba + 2
        lda     rr_n
        sta     sr_n
        A8
        lda     bk_unit
        sta     sr_unit
        ldx     #BD_READ
        jsr     bd_call
        A16
        bcs     @fail
        ;  Cached, and out to the caller.
        stz     rr_j
:       ldx     rr_j                   ; (P6a: no LDX long)
        lda     rr_slots,x
        tax
        lda     #BCF_VALID
        sta     bc_flg,x
        jsr     bc_hadd
        jsr     bk_out
        inc     bk_i
        inc     rr_j
        inc     rr_j
        lda     rr_j
        lsr     a
        cmp     rr_n
        bcc     :-
        clc
        rts
@fail:  ;  None of them cached: each slot taken so far given back, at the list's end.
        and     #$00FF
        sta     bt
:       lda     rr_j
        beq     :+
        dec     rr_j
        dec     rr_j
        ldx     rr_j                   ; (P6a: no LDX long)
        lda     rr_slots,x
        tax
        jsr     bc_free
        bra     :-
:       lda     bt
        A8
        sec
        rts

; --- the index ------------------------------------------------------------------------------------------------------

; bc_listaddr: sr_list's entry at Y (4 bytes) slot X's sector: its address and space. X and Y kept; A changed.
bc_listaddr:
        .a16
        txa
        clc
        adc     bc_base
        sta     sr_list + 1,y
        A8
        lda     #0
        sta     sr_list,y
        lda     bc_space
        sta     sr_list + 3,y
        A16
        rts

; bc_kbucket: Y the hash chain of fd_ux's lb_cur (x 2). bc_bucket: Y slot X's chain. A changed.
bc_kbucket:
        .a16
        lda     fd_ux
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        eor     lb_cur
        and     #BC_HASH - 1
        asl     a
        tay
        rts
bc_bucket:
        .a16
        lda     bc_unit,x
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        eor     bc_lbl,x
        and     #BC_HASH - 1
        asl     a
        tay
        rts
        .assert BC_HASH = 256, error, "bc_kbucket: a chain by the LBA's low byte"

; bc_find: the slot that holds fd_ux's sector lb_cur: carry clear, X it; else carry set. A, X and Y changed.
bc_find:
        .a16
        jsr     bc_kbucket
        tyx                            ; (P6a: the tables in bank 2, reached by X only: no LDX long, no long ,Y)
        lda     bc_hash,x
        tax
@slot:  cpx     #BC_NONE
        beq     @none
        lda     bc_lbl,x
        cmp     lb_cur
        bne     @next
        lda     bc_lbh,x
        cmp     lb_cur + 2
        bne     @next
        lda     bc_unit,x
        cmp     fd_ux
        beq     @found
@next:  lda     bc_hnx,x
        tax
        bra     @slot
@none:  sec
        rts
@found: clc
        rts

; bc_hadd: slot X into its hash chain. bc_hdel: out of it. X kept; A and Y changed. (P6a: the tables are in bank 2,
; reached by long addressing, which has no form indexed by Y: each table is indexed by X, the slot kept in Y.)
bc_hadd:
        .a16
        jsr     bc_bucket
        sty     bc_bk
        txy                            ; Y: the slot
        ldx     bc_bk
        lda     bc_hash,x              ; the chain's first, after the slot
        tyx
        sta     bc_hnx,x
        txa
        ldx     bc_bk
        sta     bc_hash,x              ; the slot first
        tyx
        rts
bc_hdel:
        .a16
        jsr     bc_bucket
        stx     bt
        sty     bc_bk
        tyx
        lda     bc_hash,x
        cmp     bt
        bne     @walk
        ldx     bt                     ; the slot first in its chain: the chain from its next
        lda     bc_hnx,x
        ldx     bc_bk
        sta     bc_hash,x
        ldx     bt
        rts
@walk:  tax                            ; X: a slot in the chain before the slot
@next:  cpx     #BC_NONE
        beq     @gone
        lda     bc_hnx,x
        cmp     bt
        beq     @link
        tax
        bra     @next
@link:  txy                            ; Y: the slot before it
        ldx     bt
        lda     bc_hnx,x
        tyx
        sta     bc_hnx,x
@gone:  ldx     bt
        rts

; bc_unlink: slot X out of the list. bc_front: X at its head (the most recent). bc_back: X at its tail (the next
; taken). bc_touch: X used now. X kept; A and Y changed.
bc_unlink:
        .a16
        lda     bc_new,x               ; (P6a: no LDY long, no long ,Y: the tables are in bank 2)
        tay
        lda     bc_old,x
        cpy     #BC_NONE
        bne     :+
        sta     bc_head
        bra     :++
:       phx
        tyx
        sta     bc_old,x
        plx
:       lda     bc_old,x
        tay
        lda     bc_new,x
        cpy     #BC_NONE
        bne     :+
        sta     bc_tail
        rts
:       phx
        tyx
        sta     bc_new,x
        plx
        rts
bc_front:
        .a16
        lda     #BC_NONE
        sta     bc_new,x
        lda     bc_head
        sta     bc_old,x
        cmp     #BC_NONE
        beq     :+
        tay                            ; (P6a: no long ,Y) the old head,
        txa                            ;   the slot
        tyx
        sta     bc_new,x
        tax
        bra     :++
:       stx     bc_tail
:       stx     bc_head
        rts
bc_back:
        .a16
        lda     #BC_NONE
        sta     bc_old,x
        lda     bc_tail
        sta     bc_new,x
        cmp     #BC_NONE
        beq     :+
        tay                            ; (P6a: no long ,Y) the old tail,
        txa                            ;   the slot
        tyx
        sta     bc_old,x
        tax
        bra     :++
:       stx     bc_head
:       stx     bc_tail
        rts
bc_touch:
        .a16
        cpx     bc_head
        beq     :+
        jsr     bc_unlink
        jmp     bc_front
:       rts

; bc_free: slot X emptied (out of its chain if it was cached) and put at the list's tail. X kept; A and Y changed.
bc_free:
        .a16
        lda     bc_flg,x
        and     #BCF_VALID
        beq     :+
        jsr     bc_hdel
:       lda     #0                     ; (P6a: no STZ long)
        sta     bc_flg,x
        lda     #$00FF
        sta     bc_unit,x
        jsr     bc_unlink
        jmp     bc_back

; bc_take: a slot for a new sector: the list's tail, written first if it is dirty (bc_evict), emptied and made the
; most recent. Carry clear, X it; carry set, A the error (that slot stays dirty). A, X and Y changed.
bc_take:
        .a16
        ldx     bc_tail
        lda     bc_flg,x
        and     #BCF_DIRTY
        beq     @clean
        jsr     bc_evict
        bcs     @ret
@clean: lda     bc_flg,x
        and     #BCF_VALID
        beq     :+
        jsr     bc_hdel
:       lda     #0                     ; (P6a: no STZ long)
        sta     bc_flg,x
        lda     #$00FF
        sta     bc_unit,x
        jsr     bc_touch
        clc
@ret:   rts

; bc_evict: dirty slot X to the card: alone, or (its unit owed a barrier) as part of that barrier. Carry clear, X
; clean; carry set, A the error (16 bits, the K_E_ code), X dirty still and made the most recent, so the next slot
; taken is another. X kept; A and Y changed.
bc_evict:
        .a16
        stx     sy_x
        lda     bc_unit,x
        sta     sy_u
        tax
        A8
        lda     bc_owed
        and     bk_bits,x
        A16
        bne     @sync
        ldx     sy_x
        lda     bc_unit,x
        A8
        sta     sr_unit
        A16
        lda     bc_lbl,x
        sta     sr_lba
        lda     bc_lbh,x
        sta     sr_lba + 2
        lda     #1
        sta     sr_n
        ldy     #0
        jsr     bc_listaddr
        A8
        ldx     #BD_WRITE
        jsr     bd_call
        A16
        bcs     @fail
        ldx     sy_x
        lda     bc_flg,x
        and     #.loword(~BCF_DIRTY)
        sta     bc_flg,x
        ldx     sy_u
        A8
        lda     bk_bits,x
        tsb     bc_wfl
        A16
        ldx     sy_x
        clc
        rts
@sync:  lda     sy_u
        jsr     bc_sync
        bcc     :+
        cmp     #K_E_WPROT
        bne     @fail
        lda     sy_u                   ; (bc_sync dropped them, X too, and said it: said again by the unit's next call,
        tax                            ;  since this call may be another unit's)
        A8
        lda     bk_bits,x
        tsb     bc_wpn
        A16
:       ldx     sy_x
        clc
        rts
@fail:  and     #$00FF
        cmp     #K_E_WPROT
        beq     @wp
        pha
        ldx     sy_x
        jsr     bc_touch
        pla
        sec
        rts
@wp:    ;  The card is write-protected: the unit's dirty sectors (X's too) dropped, and the unit read-only; the slot is
        ;  free for the caller, and the loss is said by the unit's next call (bc_wpn: bk_ro, or a barrier).
        lda     sy_u
        jsr     bc_wplost
        ldx     sy_x
        clc
        rts

; bc_sync: A (16 bits) a unit: its every dirty slot to the card, in runs of consecutive LBAs (each up to BLK_RUN),
; then the card's FLUSH: a barrier. Carry clear: the unit is owed nothing. Carry set, A the error (16 bits): what
; wasn't written stays dirty, and the unit is owed (bc_owed). A, X and Y changed.
bc_sync:
        .a16
        and     #$00FF
        sta     sy_u
        tax
        A8
        lda     sd_uf,x
        and     #SDU_RO
        A16
        beq     @pass
        ;  A read-only unit has nothing dirty (blk_write refuses it) and sends nothing, not even FLUSH; owed nothing.
        ;  A loss bc_wplost noted is said here, once.
        A8
        lda     bk_bits,x
        trb     bc_owed
        trb     bc_wfl
        trb     bc_wpn                 ; (Z clear: the bit was set)
        A16
        beq     :+
        lda     #K_E_WPROT
        sec
        rts
:       clc
        rts
@pass:  stz     sy_prog
        ldx     #0
@slot:  cpx     bc_end
        jcs     @passed
        lda     bc_flg,x
        and     #BCF_DIRTY
        jeq     @next
        lda     bc_unit,x
        cmp     sy_u
        jne     @next
        stx     sy_x
        ;  A run's first sector? Not if the sector before it is dirty too: that one's run takes it.
        sta     fd_ux
        lda     bc_lbl,x
        sec
        sbc     #1
        sta     lb_cur
        lda     bc_lbh,x
        sbc     #0
        sta     lb_cur + 2
        jsr     bc_find
        bcs     @start
        lda     bc_flg,x
        and     #BCF_DIRTY
        jne     @skip
@start: ldx     sy_x
        txa
        sta     sy_slots
        lda     #1
        sta     sy_n
        lda     bc_lbl,x
        sta     sr_lba
        sta     lb_cur
        lda     bc_lbh,x
        sta     sr_lba + 2
        sta     lb_cur + 2
@grow:  lda     sy_n
        cmp     #BLK_RUN
        bcs     @write
        inc     lb_cur
        bne     :+
        inc     lb_cur + 2
:       jsr     bc_find
        bcs     @write
        lda     bc_flg,x
        and     #BCF_DIRTY
        beq     @write
        txy                            ; (P6a: sy_slots in bank 2, reached by X: no long ,Y) the slot,
        lda     sy_n
        asl     a
        tax                            ;   its place in the run
        tya
        sta     sy_slots,x
        inc     sy_n
        bra     @grow
@write: ldy     #0
        stz     sy_j
:       ldx     sy_j
        lda     sy_slots,x
        tax
        jsr     bc_listaddr
        iny
        iny
        iny
        iny
        inc     sy_j
        inc     sy_j
        lda     sy_j
        lsr     a
        cmp     sy_n
        bcc     :-
        lda     sy_n
        sta     sr_n
        lda     sy_u
        A8
        sta     sr_unit
        ldx     #BD_WRITE
        jsr     bd_call
        A16
        bcs     @fail
        stz     sy_j                   ; written: clean
:       ldx     sy_j
        lda     sy_slots,x
        tax
        lda     bc_flg,x
        and     #.loword(~BCF_DIRTY)
        sta     bc_flg,x
        inc     sy_j
        inc     sy_j
        lda     sy_j
        lsr     a
        cmp     sy_n
        bcc     :-
        inc     sy_prog
@skip:  ldx     sy_x
@next:  inx
        inx
        brl     @slot
@passed:
        lda     sy_prog
        jne     @pass                  ; another pass: a run cut at BLK_RUN, or one whose start came later
        ;  Nothing of the unit dirty: the card's own FLUSH, which makes it durable.
        A8
        ldx     #BD_FLUSH
        jsr     bd_call
        A16
        bcs     @fail
        ldx     sy_u
        A8
        lda     bk_bits,x
        trb     bc_owed
        trb     bc_wfl
        A16
        clc
        rts
@fail:  and     #$00FF
        cmp     #K_E_WPROT
        beq     @wp
        pha
        ldx     sy_u
        A8
        lda     bk_bits,x
        tsb     bc_owed
        A16
        pla
        sec
        rts
@wp:    lda     sy_u                   ; the card is write-protected: nothing of the unit can be written, ever
        jsr     bc_wplost
        ldx     sy_u
        A8
        lda     bk_bits,x
        trb     bc_wpn                 ; (said now, by this barrier)
        A16
        lda     #K_E_WPROT
        sec
        rts

; bc_wplost: A (16 bits) a unit whose writes met K_E_WPROT: its dirty slots emptied and counted lost (bc_lost), its
; clean ones kept; the unit read-only (sd_uf's SDU_RO, until the card is identified again); nothing of it owed or
; flushed; the loss noted (bc_wpn) for the unit's next call to say. A, X and Y changed.
bc_wplost:
        .a16
        and     #$00FF
        sta     bt
        ldx     #0
@slot:  cpx     bc_end
        bcs     @done
        lda     bc_unit,x
        cmp     bt
        bne     :+
        lda     bc_flg,x
        and     #BCF_DIRTY
        beq     :+
        jsr     bc_drop1
:       inx
        inx
        bra     @slot
@done:  ldx     bt
        A8
        lda     sd_uf,x
        ora     #SDU_RO
        sta     sd_uf,x
        lda     bk_bits,x
        trb     bc_owed
        trb     bc_wfl
        tsb     bc_wpn
        A16
        rts

; bc_dirtyp: Z clear if unit A (16 bits) has a dirty slot. A and X changed.
bc_dirtyp:
        .a16
        and     #$00FF
        sta     bt
        ldx     #0
@slot:  cpx     bc_end
        bcs     @none
        lda     bc_flg,x
        and     #BCF_DIRTY
        beq     :+
        lda     bc_unit,x
        cmp     bt
        bne     :+
        lda     #1                     ; (Z clear)
        rts
:       inx
        inx
        bra     @slot
@none:  lda     #0
        rts

; bc_dropu: unit A's (16 bits) slots emptied; a dirty one counted lost (bc_lost). A, X and Y changed.
bc_dropu:
        .a16
        and     #$00FF
        sta     bt
        ldx     #0
@slot:  cpx     bc_end
        bcs     @done
        lda     bc_unit,x
        cmp     bt
        bne     :+
        jsr     bc_drop1
:       inx
        inx
        bra     @slot
@done:  rts
bc_drop1:                              ; slot X emptied, counted if dirty. X kept.
        .a16
        lda     bc_flg,x
        and     #BCF_DIRTY
        beq     :+
        inc     bc_lost
:       lda     bt
        pha
        jsr     bc_free
        pla
        sta     bt
        rts

; bc_change: if the card was put in or taken out (sd_take_change), every slot of the SD card's units emptied (a dirty
; one counted lost), no unit owed or flushed, and each unit's next call told (bc_chg). A, X and Y changed.
bc_change:
        .a8
        .i16
        ldx     #BD_CHANGE
        jsr     bd_call
        bcc     @ret
        A16
        ldx     #0
@slot:  cpx     bc_end
        bcs     @done
        lda     bc_unit,x
        cmp     #BLK_UNITS
        bcs     :+
        jsr     bc_drop1
:       inx
        inx
        bra     @slot
@done:  A8
        lda     #$FF
        sta     bc_chg
        stz     bc_owed
        stz     bc_wfl
        stz     bc_wpn
@ret:   rts

; --- the device table ------------------------------------------------------------------------------------------
; Each block device is a driver with a table of its entries (BD_, kernel.inc), all called as sd.s's are (JSR, A 8
; bits, X and Y 16, carry and a K_E_ code back), and its unit records: each unit's sectors (32 bits) and SDU_ flags,
; which its BD_IDENT fills. The block layer reaches a driver only through bd_call. The SD card is device 0, its units
; 0-7; a second device (a SATA card) would be device 1, units 8-15, by the unit's bits 3 and up, with records of its
; own: bd_call and blk_enter's unit check are where that goes.
; bd_call: X a BD_ entry, called on the SD card's table; A and the transfer's sr_ as the entry takes them.
bd_call:
        .a8
        .i16
        jmp     (.loword(bd_sd),x)

; --- k_copy: memory to memory by DMA ------------------------------------------------------------------------------
; cp_len bytes (1-65,535) from cp_src to cp_dst, each 24 bits with its DMA space (0 the CPU's view, DMA_SP_RAM the
; RAM under the top megabyte), by channel 3 (D5: OODOS's memory-to-memory copies), WIDE where the two addresses'
; parities allow. The CPU waits while it runs. A changed; X and Y kept.
k_copy:
        .a8
        .i16
        phx
        lda     #DMA_CH3
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        ldx     #0
:       lda     cp_src,x
        sta     f:DMA_ADDR + DMA_B3,x  ; ADDR, then ASPACE
        lda     cp_dst,x
        sta     f:DMA_DEST + DMA_B3,x  ; DEST, then DSPACE
        inx
        cpx     #4
        bcc     :-
        lda     cp_len
        sta     f:DMA_COUNT + DMA_B3
        lda     cp_len + 1
        sta     f:DMA_COUNT + DMA_B3 + 1
        lda     #DMA_M2M
        sta     f:DMA_MODE + DMA_B3
        lda     cp_src
        eor     cp_dst
        lsr     a                      ; the two addresses' parities: the same, words; else bytes
        lda     #DMA_NONE | DMA_WIDE
        bcc     :+
        lda     #DMA_NONE
:       sta     f:DMA_CARD + DMA_B3
        lda     #DMA_GO
        sta     f:DMA_CTRL + DMA_B3
        ldx     #0
:       lda     f:DMA_STATUS
        and     #DMA_CH3
        bne     :+
        dex
        bne     :-                     ; (a bound: the copy is done before the CPU runs again)
:       sta     f:DMA_STATUS
        plx
        rts
        .assert DMA_ASPACE = DMA_ADDR + 3 && DMA_DSPACE = DMA_DEST + 3, error, "k_copy: a space after its address"

; --- the idle loop's part, and the banner ---------------------------------------------------------------------------

; blk_idle: from the idle loop: a card change taken now (the cache dropped), and said, with the sectors it lost.
; A, X and Y changed.
blk_idle:
        .a8
        .i16
        lda     sd_chg
        bpl     bi_ret
        jsr     fk_take                ; (P5) the cache under the file lock (whoever holds it may be asleep in a
        jsr     bi_go                  ;   transfer, its slots taken), and sd_chg looked at again under it
        jmp     fk_drop
bi_go:  lda     sd_chg
        bpl     @ret
        ldx     bc_lost
        stx     bk_lost0
        jsr     bc_change
        ldx     #.loword(s_chg)
        jsr     k_putf
        A16
        lda     bc_lost
        sec
        sbc     bk_lost0
        sta     k_num
        A8
        beq     :+
        ldx     #.loword(s_lost_a)
        jsr     k_putf
        jsr     k_dec
        ldx     #.loword(s_lost_b)
        jsr     k_putf
:       jsr     k_crlf
@ret:
bi_ret: rts

; blk_banner: the cache's line and the SD card's, for the banner. A, X and Y changed.
blk_banner:
        .a8
        .i16
        ldx     #.loword(s_cache)
        jsr     k_putf
        ldx     bc_n
        bne     :+
        ldx     #.loword(s_nocache)
        jsr     k_putf
        bra     @sd
:       stx     k_num
        jsr     k_dec
        ldx     #.loword(s_sectors)
        jsr     k_putf
        A16
        lda     bc_n
        lsr     a
        sta     k_num
        A8
        jsr     k_dec
        ldx     #.loword(s_top)
        lda     bc_space
        bne     :+
        ldx     #.loword(s_cpu)
:       jsr     k_putf
@sd:    ldx     #.loword(s_sd)
        jsr     k_putf
        ldx     #.loword(s_nomod)
        lda     sd_state
        beq     @say
        ldx     #.loword(s_noslot)
        lda     sd_known
        beq     @say
        A16
        lda     sd_secs
        sta     k_n32
        lda     sd_secs + 2
        sta     k_n32 + 2
        A8
        jsr     k_dec32
        ldx     #.loword(s_units)
        jsr     k_putf
        ldy     #0
@unit:  lda     sd_uf,y
        and     #SDU_UP
        beq     :+
        lda     #' '
        jsr     k_putc
        tya
        ora     #'0'
        jsr     k_putc
:       iny
        cpy     #BLK_UNITS
        bcc     @unit
        ldx     #.loword(s_words)
        lda     sd_wide
        bne     @say
        ldx     #.loword(s_bytes)
        lda     sd_swapped
        beq     @say
        ldx     #.loword(s_swapped)
@say:   jsr     k_putf
        jmp     k_crlf

; --- the far entries ------------------------------------------------------------------------------------------------
; For code in another bank (S6's C, through its bridge): JSL here, A, X and Y 16 bits, A/Y the request's 24-bit
; address (A its low word, Y's low byte its bank), any D and data bank. The request is copied into bk_freq, the call
; made, and the request copied back. Back by RTL with A, X and Y 16 bits: carry clear and A 0, or carry set and A
; the K_E_ code; X 0; Y changed; D, the data bank, the interrupt flag and the other flags as they were. Not for an
; interrupt handler, and not while a block call runs.
bkf_info:
        php
        rep     #$30
        ldx     #0
        bra     bkf
bkf_read:
        php
        rep     #$30
        ldx     #2
        bra     bkf
bkf_write:
        php
        rep     #$30
        ldx     #4
        bra     bkf
bkf_barrier:
        php
        rep     #$30
        ldx     #6
        bra     bkf
bkf_flush:
        php
        rep     #$30
        ldx     #8
        bra     bkf
bkf_mount:
        php
        rep     #$30
        ldx     #10
        bra     bkf
bkf_unmount:
        php
        rep     #$30
        ldx     #12
        ; (on into bkf)
bkf:
        .a16
        .i16
        cld
        phb
        phd
        pea     OS_DP
        pld
        phk
        plb                            ; the kernel's direct page and data bank
        sta     bk_fptr
        tya
        and     #$00FF
        sta     bk_fptr + 2
        lda     bk_fptr
        sta     cp_src                 ; (the pointer, for [dp],y: cp_src is free between calls)
        lda     bk_fptr + 2
        sta     cp_src + 2
        A8
        ldy     #BR_SIZE - 1
:       lda     [cp_src],y
        sta     bk_freq,y
        dey
        bpl     :-
        jsr     (.loword(bkf_tab),x)
        A16
        and     #$00FF
        bcs     :+
        lda     #0
:       sta     bk_fres
        A8
        lda     #0
        rol     a
        sta     bk_fc
        A16
        lda     bk_fptr
        sta     cp_src
        lda     bk_fptr + 2
        sta     cp_src + 2
        A8
        ldy     #BR_SIZE - 1
:       lda     bk_freq,y
        sta     [cp_src],y
        dey
        bpl     :-
        lda     4,s                    ; the caller's P (under its D and data bank): the carry the call's
        and     #$FE
        ora     bk_fc
        sta     4,s
        A16
        lda     bk_fres
        ldx     #0
        pld
        plb
        plp
        rtl

; Each operation's stub: X the request (bk_freq), then the call.
bkx_info:
        ldx     #.loword(bk_freq)
        jmp     blk_info
bkx_read:
        ldx     #.loword(bk_freq)
        jmp     blk_read
bkx_write:
        ldx     #.loword(bk_freq)
        jmp     blk_write
bkx_barrier:
        ldx     #.loword(bk_freq)
        jmp     blk_barrier
bkx_flush:
        ldx     #.loword(bk_freq)
        jmp     blk_flush
bkx_mount:
        ldx     #.loword(bk_freq)
        jmp     blk_mount
bkx_unmount:
        ldx     #.loword(bk_freq)
        jmp     blk_unmount

        .rodata
bd_sd:          .word   .loword(sd_read), .loword(sd_write), .loword(sd_flush), .loword(sd_ident)
                .word   .loword(sd_take_change), .loword(sd_mount), .loword(sd_unmount)
        .assert BD_READ = 0 && BD_WRITE = 2 && BD_FLUSH = 4 && BD_IDENT = 6 && BD_CHANGE = 8 && BD_MOUNT = 10 && BD_UNMOUNT = 12, error, "bd_sd"
bkf_tab:        .word   .loword(bkx_info), .loword(bkx_read), .loword(bkx_write), .loword(bkx_barrier)
                .word   .loword(bkx_flush), .loword(bkx_mount), .loword(bkx_unmount)
bk_bits:        .byte   $01, $02, $04, $08, $10, $20, $40, $80
        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_cache:        .byte   "Cache: ", 0
s_nocache:      .byte   "none (no memory for it)", $0D, $0A, 0
s_sectors:      .byte   " sectors (", 0
s_top:          .byte   " KB), in the RAM under the top megabyte", $0D, $0A, 0
s_cpu:          .byte   " KB), in the CPU's RAM", $0D, $0A, 0
s_sd:           .byte   "SD card: ", 0
s_nomod:        .byte   "no card module", 0
s_noslot:       .byte   "none in the slot", 0
s_units:        .byte   " sectors; units", 0
s_words:        .byte   "; DMA by words", 0
s_bytes:        .byte   "; DMA by bytes", 0
s_swapped:      .byte   "; DMA by bytes (its word port disagrees with DATA)", 0
s_chg:          .byte   $0D, $0A, "OODOS: the SD card was changed: its cache dropped", 0
s_lost_a:       .byte   "; ", 0
s_lost_b:       .byte   " unwritten sectors lost", 0
