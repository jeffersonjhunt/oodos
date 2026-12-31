; sd.s: the SD card's driver (stage S5, D5's register driver: hw/future/s5-block.md, "The SD driver").
;
; The card (oo-2's hw/design.md, "The SD card", "Mass storage registers"): module 7, an IDE-style register card. Its
; units: 0 the whole card, 1-7 image files on its FAT volume that the card serves as disks (MOUNT, UNMOUNT); the ROM
; leaves BOOT.BIN mounted as unit 1, read-only. Sectors move by DMA channel 0 (its reset CARD names the card), a
; word a grant through DATA (WIDE) where the card's word port works, else a byte a grant.
;
; What the driver gives the block layer (blk.s), each called by JSR from the kernel's bank, A 8 bits, X and Y 16,
; from the main line only (P5: the file lock's holder: fs.s's fk_take), returning carry clear, or carry set with a
; K_E_ code in A:
;
;   sd_init         at boot: the card module checked (its ID, $72), its interrupt claimed, the card identified
;   sd_ident        the card identified afresh: its size, its units' sizes and flags, the word port (below)
;   sd_read         sr_n sectors (1-BLK_RUN) of unit sr_unit from sr_lba, into sr_list's addresses (a sector each)
;   sd_write        the same, out of them
;   sd_flush        the card's FLUSH: what it holds back, out to the card
;   sd_mount        unit A (1-7) a file of the card's FAT volume, its path at sp_path (24 bits), sp_flags BRF_RO
;   sd_unmount      unit A (1-7) detached
;   sd_take_change  carry set (once) if a card was put in or taken out since the last call: sd_known cleared
;
; How a transfer goes (PROPOSED, P1 in s5-block.md; P5, hw/future/sched.md, section 5): channel 0 is armed for the
; first sector (card to memory or memory to card, on demand, WIDE if sd_wide says), then UNIT, LBA, COUNT and CMD,
; then CTRL's DMA bit; the card's /DREQ follows each sector as its buffer fills (or empties), and the channel's
; terminal count ends each sector, when it is armed again for the next sector's address: a run's sectors needn't be
; together in memory, which the cache's slots aren't. A failed command ends at once with ERR.
;
; (P5) By interrupts, when the caller may sleep (sd_cansleep: the scheduler runs, and the caller holds the kernel lock
; and the file lock, and hasn't asked for polled transfers): before CMD, the card's "command done" interrupt (SD_ISR
; bit 0) and DMA's terminal count interrupt for channel 0 (ID 8, DMA_IEN bit 0) are turned on, and the caller named
; the transfer's sleeper (sx_who). DMA's handler (sd_dirq) arms the channel for each next sector from sr_list; the
; card's (sd_irq) notes the command done (sx_cdone), its ERR or its end; each wakes the sleeper at the end (the last
; sector's terminal count, the command done). The caller sleeps meanwhile (sd_await: sched.s's k_sleepio, a timed
; wait on WQ_SD with sx_flag its condition, so an interrupt between its look and its sleep isn't lost), looking again
; at each wake; 1 s without a sector moved or the command ending (the deadline renewed at each look that finds one
; moved) is K_E_IO, as the polled wait's 1 s a sector was. Then both interrupts are off again (sd_off) and the end is
; taken as the polled one is. The FLUSH and UNMOUNT commands (and MOUNT's end) wait for "command done" the same way
; (sd_go, sd_done); the card's READY after it starts up (about 50 ms) is slept for a tick at a time (sd_ready).
; Otherwise (the boot, before the scheduler runs) every wait polls, as before P5: it gives up after 1 s on the
; millisecond mirror (k_ms_start, k_ms_late), and watches ERR. (P6c) fload.s's loads read their files as any file
; call does now, asleep: the cards' locks and the FLOAD lock cover what they keep (hw/future/p6.md, section 5).
;
; (P6c) DMA's handler (sd_dirq, ID 8) serves the cards' feeds too: channel 1's, 2's or (2.18) 4's terminal count, while its
; waiter sleeps for it (dp.s's dm_wait), turns that channel's DMA_IEN bit off, sets its flag (dm_f) and wakes WQ_DMA.
; DMA_IEN is shared, so each bit is turned on and off by itself (dm_ien_on, dm_ien_off), never the register whole.
;
; The wait-restart rule (sched.md, section 5): a transfer that sleeps resumes where it slept, not from its handler's
; top: it is inside OOFS.BIN's C, part way through a liboofs call that can't be started again. What it keeps across
; the sleep is the file lock's alone: sr_ and sx_ here, the block layer's state, the C's, and its frames on the file
; stack (or the caller's own kernel stack: k_flush), none of which any other process's call touches while it holds
; the lock (it never drops it in the middle). Nothing else of the kernel's is kept across it.
;
; The card's other interrupt, "a card put in or taken out", is sd_irq's too: it notes it (sd_chg), and the block layer
; drops the cache at its next call (or the idle loop, blk_idle).
;
; The word port (PROPOSED, P2): IDENTIFY's flag (SD_IDENT_WORD) says whether DATAW and word grants work. sd_ident
; trusts it only after a check: IDENTIFY read twice, once by the CPU a byte at a time through DATA, once by DMA with
; WIDE grants, and the two compared. They differ when the word lanes are swapped (the bytes at +4 and +5, the card's
; type 1-3 and flags with bit 2 set, always differ, so a swap always shows); the driver then moves bytes, not words,
; and says so (sd_swapped). The check runs at boot and after every card change, the only times the card is new.

        .include "kernel.inc"

        .zeropage
sr_unit:        .res    1              ; a transfer: the unit,
sr_lba:         .res    4              ;   its first sector,
sr_n:           .res    2              ;   its sectors (1-BLK_RUN),
sr_cmd:         .res    1              ;   the command (SD_READ, K_SD_WRITE, SD_IDENTIFY)
sr_mode:        .res    1              ;   the channel's MODE
sp_path:        .res    4              ; sd_mount: the path (24 bits, the CPU's view); +3 0
sp_flags:       .res    1              ;   BRF_RO
sp_unit:        .res    1              ;   the unit

        .bss
sd_state:       .res    1              ; 1: the card module is there ($72) and its interrupt claimed; else 0
sd_chg:         .res    1              ; bit 7: a card was put in or taken out (sd_irq's), not yet taken
sd_known:       .res    1              ; 1: sd_secs, sd_uf and sd_wide are the card in the slot now
sd_wide:        .res    1              ; DMA_WIDE when words move, else 0
sd_swapped:     .res    1              ; 1: the card says words work, but they came back different from bytes
sd_lerr:        .res    1              ; the card's ERROR at its last failed command (0 none yet)
sd_secs:        .res    BLK_UNITS * 4  ; each unit's sectors
sd_uf:          .res    BLK_UNITS      ; each unit's SDU_ flags
sr_list:        .res    BLK_RUN * 4    ; a transfer's sectors: each one's address (3 bytes) and its DMA space
sr_i:           .res    2              ;   the sector at hand, x 4 (P5: here, not on the direct page: sd_dirq's too)
sr_end:         .res    2              ;   sr_n x 4
sx_irq:         .res    1              ; (P5) 1: the command at hand is by interrupts (sd_go, sd_xfer), its sleeper sx_who
sx_who:         .res    2              ;   the record that sleeps on it (0: none, its interrupts off)
sx_flag:        .res    1              ;   not 0: an interrupt came since the sleeper last looked (k_sleepio's condition)
sx_cdone:       .res    1              ;   1: the card said the command done (SD_ISR bit 0)
sx_seen:        .res    2              ;   sd_await: sr_i at its last look
sx_dl:          .res    4              ;   and its deadline, SD_MS after the last look that found a sector moved
sd_rec:         .res    IH_REC         ; the handler's record, for irq_register
sd_drec:        .res    IH_REC         ; (P5) DMA's handler's (ID 8: channel 0's terminal count, sd_dirq)
sd_dmh:         .res    1              ; (P6c) bit 7: DMA's handler is registered (dp.s's dm_wait may sleep)

        .segment "FARBSS": far         ; (P6a) bank 2, by long addressing: hw/future/p6.md, section 1
sd_id:          .res    SECTOR         ; IDENTIFY's sector, by the CPU
sd_id2:         .res    SECTOR + 1     ;   and by DMA, words (from its first even address: a word grant's)
        .bss

SD_MS           = 1000                 ; (P5) a wait's time without a sector moved, as k_ms_late's TIMEOUT_MS

        .code
        .a8
        .i16

; --- start-up and the interrupt -------------------------------------------------------------------------------------

; sd_init: the card module there (ID $72, the OO-2's) and its "card changed" interrupt claimed and on, then the card
; identified (no card is no error here: the next block call says so). Interrupts on or off; k_idp set. A, X and Y
; changed.
sd_init:
        .a8
        .i16
        stz     sd_state
        stz     sd_known
        stz     sd_chg
        lda     f:SD_ID
        CARD_AT_LEAST SD_ID_V2         ; (2.1) revision 2 or later, driven as revision 2
        bcc     :+
        rts                            ; no card module (or an earlier revision): no SD driver
:       A16
        lda     #.loword(sd_irq)
        sta     sd_rec + IH_CODE
        lda     #^sd_irq
        sta     sd_rec + IH_CODE + 2
        lda     k_idp
        sta     sd_rec + IH_DP
        A8
        lda     #OS_BANK
        sta     sd_rec + IH_DBR
        lda     #$07                   ; the SD card's ID
        ldx     #.loword(sd_rec)
        jsr     irq_register
        bcs     @done                  ; (taken: can't be, at boot)
        A16                            ; (P5) DMA's terminal counts, ID 8: channel 0's, for the transfers by interrupts
        lda     #.loword(sd_dirq)      ;   (DMA_IEN stays 0 but while one runs)
        sta     sd_drec + IH_CODE
        lda     #^sd_dirq
        sta     sd_drec + IH_CODE + 2
        lda     k_idp
        sta     sd_drec + IH_DP
        A8
        lda     #OS_BANK
        sta     sd_drec + IH_DBR
        lda     #$08                   ; DMA's ID
        ldx     #.loword(sd_drec)
        jsr     irq_register
        bcs     @done
        lda     #$80                   ; (P6c)
        sta     sd_dmh
        lda     #0
        sta     f:DMA_IEN
        lda     #0
        sta     f:SD_CTRL
        lda     #K_SD_IRQ_ALL
        sta     f:SD_ISR               ; whatever is pending, cleared
        lda     #K_SD_IRQ_CARD
        sta     f:SD_IEN
        lda     #1
        sta     sd_state
        jsr     sd_ident
@done:  rts

; sd_irq: the card's handler (ID 7, the dispatcher's JSL: A 8 bits, D k_idp, the data bank the kernel's, interrupts
; off). "A card put in or taken out": its cause cleared, sd_chg set for the block layer. (P5) "A command done", enabled
; only while a command by interrupts runs (sd_go): its cause cleared, sx_cdone set, the sleeper woken. RTL.
sd_irq:
        .a8
        .i16
        lda     f:SD_ISR
        and     f:SD_IEN               ; (a done that isn't enabled is a polled command's: left as it is)
        bit     #K_SD_IRQ_DONE
        beq     @card
        pha
        lda     #K_SD_IRQ_DONE
        sta     f:SD_ISR               ; (a 1 clears it)
        lda     #1
        sta     sx_cdone
        jsr     sx_wake
        pla
@card:  and     #K_SD_IRQ_CARD
        beq     :+
        sta     f:SD_ISR               ; (a 1 clears it; the done bit stays as it is)
        lda     #$80
        tsb     sd_chg
:       rtl

; sd_dirq: (P5) DMA's handler (ID 8, as sd_irq's), for channel 0's terminal count while a transfer by interrupts runs
; (sd_xfer: DMA_IEN bit 0): the count cleared, the next sector's address armed (sd_arm), or after the last the sleeper
; woken. (P6c) And channel 1's or 2's, while a card's feed sleeps for it (dp.s's dm_wait): its DMA_IEN bit off (its
; count left in STATUS, for the waiter), its flag set, WQ_DMA woken. No other channel's interrupt is ever on. RTL.
sd_dirq:
        .a8
        .i16
        lda     f:DMA_STATUS
        and     f:DMA_IEN
        bit     #DMA_CH1 | DMA_CH2 | DMA_CH4
        beq     @sd
        pha                            ; (1,s: the counts come whose interrupts are on)
        and     #DMA_CH1 | DMA_CH2 | DMA_CH4
        eor     #$FF
        and     f:DMA_IEN
        sta     f:DMA_IEN              ; (interrupts off here: no other writer meanwhile)
        lda     1,s
        and     #DMA_CH1
        beq     :+
        sta     dm_f + DMA_CH1         ; (not 0: its count came)
:       lda     1,s
        and     #DMA_CH2
        beq     :+
        sta     dm_f + DMA_CH2
:       lda     1,s                    ; (2.18) the OO-AP's, ooap.s's ap_feed
        and     #DMA_CH4
        beq     :+
        sta     dm_f + DMA_CH4
:       lda     #WQ_DMA
        jsr     k_wakeq
        pla
@sd:    and     #DMA_CH0
        beq     @ret
        sta     f:DMA_STATUS           ; the terminal count cleared
        A16
        lda     sr_i
        clc
        adc     #4
        sta     sr_i
        cmp     sr_end
        A8
        bcs     @last
        jsr     sd_arm                 ; the next sector's address
@ret:   rtl
@last:  jsr     sx_wake
        rtl

; sx_wake: (P5) from sd_irq or sd_dirq: sx_flag set, and the transfer's sleeper (sx_who) woken if it sleeps (sched.s's
; k_wake, under the scheduler's lock: at the run queue's head). A 8 bits, X and Y 16. A and X changed.
sx_wake:
        .a8
        .i16
        lda     #$80
        sta     sx_flag
        A16
        ldx     sx_who
        beq     :+
        ILOCK   sched
        jsr     k_wake
        IUNLOCK sched
:       A8
        rts

; sd_take_change: carry set if a card change was noted since the last call (then sd_known is cleared: the next
; call identifies the card afresh), else carry clear. A changed.
sd_take_change:
        .a8
        .i16
        ILOCK   sd
        lda     sd_chg
        stz     sd_chg
        IUNLOCK sd
        asl     a                      ; bit 7 into the carry
        bcc     :+
        stz     sd_known
:       rts

; --- identifying the card -------------------------------------------------------------------------------------------

; sd_ident: the card in the slot, started up, and IDENTIFY read: sd_secs and sd_uf for unit 0 (the card: up,
; read-only if write-protected) and units 1-7 (up if mounted, read-only as the card says or if the card is
; write-protected); then the word port
; checked (above) into sd_wide and sd_swapped; sd_known set. Carry set, A K_E_NOMEDIA (no module, no card, not
; started) or K_E_IO. A, X and Y changed.
sd_ident:
        .a8
        .i16
        stz     sd_known
        ldx     #0
:       stz     sd_uf,x
        inx
        cpx     #BLK_UNITS
        bcc     :-
        jsr     sd_ready
        bcc     :+
        rts
:       lda     #0
        sta     f:SD_CTRL
        lda     #SD_IDENTIFY
        sta     f:SD_CMD
        jsr     k_ms_start
@data:  lda     f:SD_STATUS
        bit     #SD_ERR
        bne     @err
        and     #SD_DATA_READY
        bne     @read
        jsr     k_ms_late
        bcc     @data
        jmp     sd_late
@err:   jmp     sd_failed
@read:  ldx     #0
:       lda     f:SD_DATA
        sta     sd_id,x
        inx
        cpx     #SECTOR
        bcc     :-
        jsr     sd_idle
        bcc     :+
        jmp     sd_late
:       ;  The units: 0 the card, 1-7 from the table.
        A16
        lda     sd_id + K_SD_ID_SECTORS
        sta     sd_secs
        lda     sd_id + K_SD_ID_SECTORS + 2
        sta     sd_secs + 2
        A8
        lda     #SDU_UP
        tay
        lda     sd_id + K_SD_ID_FLAGS
        and     #$01                   ; write-protected
        beq     :+
        ldy     #SDU_UP | SDU_RO
:       tya
        sta     sd_uf
        ldx     #0                     ; X: the table's entry
        ldy     #4                     ; Y: the unit, x 4 (sd_secs)
@unit:  A16
        lda     sd_id + K_SD_ID_UNITS,x
        sta     sd_secs,y
        lda     sd_id + K_SD_ID_UNITS + 2,x
        sta     sd_secs + 2,y
        A8
        lda     sd_id + K_SD_ID_UNITS + 4,x
        and     #SDU_UP | SDU_RO       ; (the card's bits: mounted, read-only)
        bit     #SDU_UP
        beq     :+
        ora     sd_uf                  ; read-only too if the card is write-protected (S6: a write would fail,
        and     #SDU_UP | SDU_RO       ;   and so should be refused at the mount, not at a barrier)
:       phx
        pha
        A16
        tya
        lsr     a
        lsr     a
        tax
        A8
        pla
        sta     sd_uf,x
        plx
        A16
        txa
        clc
        adc     #K_SD_ID_UNITSZ
        tax
        A8
        iny
        iny
        iny
        iny
        cpy     #BLK_UNITS * 4
        bcc     @unit
        ;  The word port: the card's flag, checked by IDENTIFY again with word grants.
        stz     sd_wide
        stz     sd_swapped
        lda     sd_id + K_SD_ID_FLAGS
        and     #SD_IDENT_WORD
        beq     @known
        lda     #DMA_WIDE
        sta     sd_wide
        A16
        lda     #.loword(sd_id2) + 1
        and     #$FFFE
        sta     sr_list
        sta     sp_path                ; (for the comparison)
        lda     #^sd_id2               ; (P6a) the bank, OS_FBANK, not the kernel's; and the CPU's view
        sta     sr_list + 2
        .assert ^sd_id2 = OS_FBANK, error, "sd_init: sd_id2 in bank 2 (FARBSS)"
        .assert ^(sd_id2 + SECTOR) = ^sd_id2, error, "sd_init: sd_id2's word-aligned sector within its bank"
        sta     sp_path + 2
        lda     #1
        sta     sr_n
        A8
        lda     #SD_IDENTIFY
        sta     sr_cmd
        lda     #DMA_DEMAND_IN
        sta     sr_mode
        jsr     sd_xfer
        bcs     @bytes                 ; (it failed with words: try bytes)
        ldy     #0
:       tyx                            ; (P6a: sd_id in bank 2, reached by X: no long form indexed by Y)
        lda     sd_id,x
        cmp     [sp_path],y
        bne     @swap
        iny
        cpy     #SECTOR
        bcc     :-
        bra     @known
@swap:  lda     #1
        sta     sd_swapped
@bytes: stz     sd_wide
@known: lda     #1
        sta     sd_known
        clc
        rts

; --- transfers ------------------------------------------------------------------------------------------------------

; sd_read, sd_write: sr_n sectors (1-BLK_RUN) of unit sr_unit from sr_lba, into (or out of) sr_list's addresses.
; Carry set, A the error (K_E_). A, X and Y changed.
sd_read:
        .a8
        .i16
        lda     #SD_READ
        sta     sr_cmd
        lda     #DMA_DEMAND_IN
        bra     sd_rw
sd_write:
        .a8
        .i16
        lda     #K_SD_WRITE
        sta     sr_cmd
        lda     #DMA_DEMAND_OUT
sd_rw:  sta     sr_mode
        jsr     sd_ready
        bcc     sd_xfer
        rts

; sd_xfer: sr_cmd's sectors by channel 0, sr_mode its MODE, sr_n sectors to sr_list's addresses; UNIT, LBA and
; COUNT from sr_unit, sr_lba and sr_n (IDENTIFY ignores them). The card started and idle. Carry set, A the error.
sd_xfer:
        .a8
        .i16
        lda     #DMA_CH0
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        lda     sd_wide
        ora     #DMA_MOD_SD
        sta     f:DMA_CARD + DMA_B0
        lda     sr_mode
        sta     f:DMA_MODE + DMA_B0
        A16
        stz     sr_i
        lda     sr_n
        asl     a
        asl     a
        sta     sr_end
        A8
        jsr     sd_arm                 ; the first sector's address
        lda     #0
        sta     f:SD_CTRL
        lda     sr_unit
        sta     f:SD_UNIT
        ldx     #0
:       lda     sr_lba,x
        sta     f:SD_LBA,x
        inx
        cpx     #4
        bcc     :-
        lda     sr_n
        sta     f:SD_COUNT
        lda     sr_n + 1
        sta     f:SD_COUNT + 1
        jsr     sd_arms                ; (P5) by interrupts if the caller may sleep: the card's done on, the sleeper
        lda     sx_irq
        beq     :+
        lda     #DMA_CH0               ;   and channel 0's terminal count too
        jsr     dm_ien_on              ;   (P6c: the cards' bits kept)
:       lda     sr_cmd
        sta     f:SD_CMD
        lda     #SD_CTRL_DMA
        sta     f:SD_CTRL              ; the card's /DREQ from here
        lda     sx_irq
        beq     @sector
        jsr     sd_await               ; (P5) asleep until the end, or 1 s without a sector
        jsr     sd_off                 ;   both interrupts off again (carry kept)
        bcs     @late
        lda     f:SD_STATUS
        and     #SD_ERR
        bne     @fail
        bra     @all
@sector:
        jsr     k_ms_start
@wait:  lda     f:DMA_STATUS
        and     #DMA_CH0
        bne     @tc
        lda     f:SD_STATUS
        and     #SD_ERR
        bne     @fail                  ; a failed command ends at once: its sectors never come
        jsr     k_ms_late
        bcc     @wait
        bra     @late
@tc:    sta     f:DMA_STATUS           ; the terminal count cleared
        A16
        lda     sr_i
        clc
        adc     #4
        sta     sr_i
        cmp     sr_end
        A8
        bcs     @all
        jsr     sd_arm                 ; the next sector's address
        bra     @sector
@all:   lda     #0
        sta     f:SD_CTRL
        jsr     sd_idle                ; (a write: its last sector programmed; after the done interrupt, at once)
        bcs     sd_late
        lda     f:SD_STATUS
        and     #SD_ERR
        bne     sd_failed
        clc
        rts
@fail:  lda     #DMA_CH0
        sta     f:DMA_ABORT
        lda     #0
        sta     f:SD_CTRL
        bra     sd_failed
@late:  lda     #DMA_CH0
        sta     f:DMA_ABORT
        jmp     sd_late                ; (P5: it fell into sd_done before, and so waited another 1 s for BUSY)

; sd_done: a command without data (or its data moved) waited for: carry set, A the error, if it ran out of time
; (sd_late) or failed (sd_failed). (P5) One sd_go made by interrupts is slept for (sd_await), else polled.
sd_done:
        .a8
        lda     sx_irq
        beq     @poll
        jsr     sd_await
        jsr     sd_off                 ; (carry kept)
        bcs     sd_late
        bra     @err
@poll:  jsr     sd_idle
        bcs     sd_late
@err:   lda     f:SD_STATUS
        and     #SD_ERR
        bne     sd_failed
        clc
        rts

; sd_late: a wait ran out: the command abandoned (CTRL's RESET: the card starts up again, as after a card put in),
; K_E_IO. sd_failed: the command failed: its ERROR in K_E_ terms (sd_emap). Carry set, A the error.
sd_late:
        .a8
        jsr     sd_off                 ; (P5) a command by interrupts: its interrupts off
        lda     #SD_CTRL_RESET
        sta     f:SD_CTRL
        lda     #0
        sta     f:SD_CTRL
        lda     #$FF
        sta     sd_lerr
        lda     #K_E_IO
        sec
        rts
sd_failed:
        .a8
        jsr     sd_off                 ; (P5) a command by interrupts: its interrupts off
        lda     f:SD_ERROR
        sta     sd_lerr
        ldx     #K_E_NOMEDIA
        cmp     #K_SD_E_NOCARD
        beq     @ret
        ldx     #K_E_BADARG
        cmp     #K_SD_E_RANGE
        beq     @ret
        ldx     #K_E_WPROT
        cmp     #K_SD_E_WP
        beq     @ret
        ldx     #K_E_NOTFOUND
        cmp     #K_SD_E_UNIT
        beq     @ret
        cmp     #K_SD_E_NOTFOUND
        beq     @ret
        ldx     #K_E_IO                ; CRC, a time-out, no FAT volume, the rest
@ret:   txa
        sec
        rts

; sd_arm: channel 0 armed for sr_list's sector sr_i / 4: its address and space, 512 bytes, ENABLE (MODE and CARD as
; sd_xfer set them). A and X changed.
sd_arm:
        .a8
        .i16
        ldx     sr_i
        lda     sr_list,x
        sta     f:DMA_ADDR + DMA_B0
        lda     sr_list + 1,x
        sta     f:DMA_ADDR + DMA_B0 + 1
        lda     sr_list + 2,x
        sta     f:DMA_ADDR + DMA_B0 + 2
        lda     sr_list + 3,x
        sta     f:DMA_ASPACE + DMA_B0
        lda     #<SECTOR
        sta     f:DMA_COUNT + DMA_B0
        lda     #>SECTOR
        sta     f:DMA_COUNT + DMA_B0 + 1
        lda     #DMA_ENABLE
        sta     f:DMA_CTRL + DMA_B0
        rts

; --- the card's other commands --------------------------------------------------------------------------------------

; sd_flush: the card's FLUSH, waited for. Carry set, A the error. A, X and Y changed.
sd_flush:
        .a8
        .i16
        jsr     sd_ready
        bcs     @ret
        lda     #K_SD_FLUSH
        jsr     sd_go                  ; (P5: by its done interrupt, when it may sleep)
        jmp     sd_done
@ret:   rts

; sd_mount: unit A (1-7) the file at sp_path (0-ended, the CPU's view), read-only if sp_flags has BRF_RO; then the
; card identified afresh (its units' sizes). MOUNT's sector, by the CPU through DATA: the unit, its flags, the path
; (509 bytes at most, a 0 after), zeros. Carry set, A the error. A, X and Y changed.
sd_mount:
        .a8
        .i16
        sta     sp_unit
        jsr     sd_ready
        bcs     @ret
        lda     #0
        sta     f:SD_CTRL
        lda     #SD_MOUNT
        jsr     sd_go                  ; (P5: its end by its done interrupt, when it may sleep)
        jsr     k_ms_start
@room:  lda     f:SD_STATUS
        bit     #SD_ERR
        bne     @fail
        and     #SD_DATA_READY
        bne     :+
        jsr     k_ms_late
        bcc     @room
        jmp     sd_late
:       lda     sp_unit
        sta     f:SD_DATA
        lda     sp_flags
        and     #BRF_RO
        beq     :+
        lda     #$01                   ; the card's read-only flag
:       sta     f:SD_DATA
        ldx     #2                     ; X: the sector's bytes written
        ldy     #0
@path:  cpx     #SECTOR - 1
        bcs     @zero                  ; (a 0 always ends it)
        lda     [sp_path],y
        beq     @zero
        sta     f:SD_DATA
        iny
        inx
        bra     @path
@zero:  lda     #0
:       sta     f:SD_DATA
        inx
        cpx     #SECTOR
        bcc     :-
        jsr     sd_done
        bcs     @ret
        jmp     sd_ident
@ret:   rts
@late:  jmp     sd_late
@fail:  jmp     sd_failed

; sd_unmount: unit A (1-7) detached, then the card identified afresh. Carry set, A the error.
sd_unmount:
        .a8
        .i16
        sta     sp_unit
        jsr     sd_ready
        bcs     @ret
        lda     sp_unit
        sta     f:SD_UNIT
        lda     #K_SD_UNMOUNT
        jsr     sd_go                  ; (P5: by its done interrupt, when it may sleep)
        jsr     sd_done
        bcs     @ret
        jmp     sd_ident
@ret:   rts

; --- waits ----------------------------------------------------------------------------------------------------------

; sd_ready: the module there, a card in the slot, started up (READY: about 50 ms after it was put in) and idle.
; (P5) A caller that may sleep (sd_cansleep) sleeps a tick at a time while it waits for READY (sched.md's table:
; "a timed wait that polls each tick"); else it polls. Either gives up after 1 s. Carry set, A K_E_NOMEDIA (or K_E_IO,
; a command that never ends). A, X and Y changed.
sd_ready:
        .a8
        .i16
        lda     sd_state
        beq     @none
        lda     f:SD_STATUS
        and     #SD_PRESENT
        beq     @none
        lda     f:SD_STATUS
        and     #SD_READY
        bne     @idle                  ; started up already: no wait at all
        jsr     sd_cansleep
        bcs     @sleep
        jsr     k_ms_start
:       lda     f:SD_STATUS
        and     #SD_READY
        bne     @idle
        jsr     k_ms_late
        bcc     :-
@none:  lda     #K_E_NOMEDIA
        sec
        rts
@sleep: jsr     sx_renew               ; (P5) the deadline, SD_MS on
@tick:  lda     f:SD_STATUS
        and     #SD_READY
        bne     @idle
        jsr     sx_late                ; X, Y: now
        bcs     @none                  ; past it
        A16
        txa
        clc
        adc     #OS_TICK_MS            ; asleep until the next tick or so
        sta     k_dl
        tya
        adc     #0
        sta     k_dl + 2
        lda     #WQ_SD
        ldx     #0                     ; (nothing but the time wakes it)
        jsr     k_sleepio
        A8
        bra     @tick
@idle:  jsr     sd_idle
        bcc     :+
        lda     #K_E_IO
:       rts

; --- (P5) the waits by interrupts (hw/future/sched.md, section 5) --------------------------------------------------

; sd_cansleep: carry set if the running process may sleep in a wait of the card's: the scheduler runs (sched.s's
; k_up), and it holds the kernel lock and the file lock (fs.s's fk_own). Else carry clear: the boot; the waits poll.
; (P6c: fload.s's loads no longer ask for polled waits, fk_poll's, P5's.) A changed.
sd_cansleep:
        .a8
        .i16
        A16
        lda     k_up
        beq     @no
        KHELD                          ; ((oodos issue 251) by this CPU)
        beq     @no
        lda     K_CUR
        beq     @no
        cmp     fk_own
        bne     @no
        A8
        sec
        rts
@no:    A8
        clc
        rts

; sd_arms: the next command by interrupts (sx_irq 1) if the caller may sleep (sd_cansleep): the card's "command done"
; cleared and turned on (with "a card put in or taken out", as ever), the caller its sleeper (sx_who), sx_flag and
; sx_cdone 0. Else sx_irq 0, the command polled. Before CMD is written; sr_i and sr_end set (sd_go: 0, no data). A
; changed.
sd_arms:
        .a8
        .i16
        stz     sx_irq
        jsr     sd_cansleep
        bcc     @ret
        stz     sx_flag
        stz     sx_cdone
        A16
        lda     K_CUR
        sta     sx_who
        A8
        lda     #K_SD_IRQ_DONE
        sta     f:SD_ISR               ; (a done from an earlier command, cleared)
        lda     #K_SD_IRQ_CARD | K_SD_IRQ_DONE
        sta     f:SD_IEN
        lda     #1
        sta     sx_irq
@ret:   rts

; sd_go: A a command without data by DMA (FLUSH, UNMOUNT, MOUNT) written to CMD, by interrupts if the caller may sleep
; (sd_arms); sd_done waits for it. A, X and Y changed.
sd_go:
        .a8
        .i16
        pha
        A16
        stz     sr_i                   ; (no sectors by DMA)
        stz     sr_end
        A8
        jsr     sd_arms
        pla
        sta     f:SD_CMD
        rts

; sd_off: a command by interrupts (sx_irq) ended or abandoned: the card's done and channel 0's terminal count off, no
; sleeper, sx_irq 0. Nothing for a polled one. A and the flags (the carry among them) kept.
sd_off:
        .a8
        .i16
        php
        pha
        lda     sx_irq
        beq     @ret
        ILOCK   sd
        lda     #K_SD_IRQ_CARD
        sta     f:SD_IEN
        lda     #DMA_CH0               ; (P6c: the cards' bits kept)
        jsr     dm_ien_off
        A16
        stz     sx_who
        A8
        IUNLOCK sd
        stz     sx_irq
@ret:   pla
        plp
        rts

; sd_await: a command by interrupts (sd_arms) slept for: carry clear when the card has said it done (sx_cdone) and
; either every sector has moved (sr_i at sr_end) or it failed (ERR); carry set after SD_MS with neither a sector moved
; nor the end. The caller sleeps on WQ_SD (sched.s's k_sleepio: uninterruptible, its deadline the tick's, sx_flag its
; condition), and looks again at each wake: sx_flag cleared first, so an interrupt after the look sets it again and
; the sleep doesn't happen. A look that finds a sector moved since the last renews the deadline (the polled wait's
; 1 s a sector). The kernel lock and the file lock held; A, X and Y changed.
sd_await:
        .a8
        .i16
        jsr     sx_renew
@look:  stz     sx_flag
        lda     sx_cdone
        beq     @moved
        lda     f:SD_STATUS
        and     #SD_ERR
        bne     @done                  ; failed: its sectors never come
        A16
        lda     sr_i
        cmp     sr_end
        A8
        bcs     @done                  ; ended, every sector moved
@moved: A16
        lda     sr_i
        cmp     sx_seen
        A8
        beq     @time
        jsr     sx_renew               ; a sector moved since: another SD_MS
        bra     @sleep
@time:  jsr     sx_late
        bcs     @late                  ; SD_MS with nothing
@sleep: A16
        lda     sx_dl
        sta     k_dl
        lda     sx_dl + 2
        sta     k_dl + 2
        lda     #WQ_SD
        ldx     #.loword(sx_flag)
        jsr     k_sleepio
        A8
        bra     @look
@done:  clc
        rts
@late:  sec
        rts

; sx_renew: sd_await's deadline SD_MS from now, and the sector it is at kept (sx_seen). A, X and Y changed.
sx_renew:
        .a8
        .i16
        jsr     k_ms_read
        A16
        txa
        clc
        adc     #SD_MS
        sta     sx_dl
        tya
        adc     #0
        sta     sx_dl + 2
        lda     sr_i
        sta     sx_seen
        A8
        rts

; sx_late: carry set if the mirror has reached sx_dl; X (low) and Y (high) the mirror. A changed.
sx_late:
        .a8
        .i16
        jsr     k_ms_read
        A16
        txa
        cmp     sx_dl
        tya
        sbc     sx_dl + 2
        A8                             ; (N kept: the difference's sign)
        bmi     :+
        sec                            ; at it or past it
        rts
:       clc
        rts

; sd_idle: wait for BUSY to clear. Carry set after 1 s. A changed.
sd_idle:
        .a8
        .i16
        jsr     k_ms_start
:       lda     f:SD_STATUS
        and     #SD_BUSY
        beq     :+
        jsr     k_ms_late
        bcc     :-
        rts
:       clc
        rts
