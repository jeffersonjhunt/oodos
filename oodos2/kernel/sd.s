; sd.s: the SD card's driver (stage S5, D5's register driver: hw/future/s5-block.md, "The SD driver").
;
; The card (oo-2's hw/design.md, "The SD card", "Mass storage registers"): module 7, an IDE-style register card. Its
; units: 0 the whole card, 1-7 image files on its FAT volume that the card serves as disks (MOUNT, UNMOUNT); the ROM
; leaves BOOT.BIN mounted as unit 1, read-only. Sectors move by DMA channel 0 (its reset CARD names the card), a
; word a grant through DATA (WIDE) where the card's word port works, else a byte a grant.
;
; What the driver gives the block layer (blk.s), each called by JSR from the kernel's bank, A 8 bits, X and Y 16,
; from the main line only, returning carry clear, or carry set with a K_E_ code in A:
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
; How a transfer goes (PROPOSED, P1 in s5-block.md): polled. Channel 0 is armed for the first sector (card to memory
; or memory to card, on demand, WIDE if sd_wide says), then UNIT, LBA, COUNT and CMD, then CTRL's DMA bit; the
; card's /DREQ follows each sector as its buffer fills (or empties), and the channel's terminal count ends each
; sector, when it is armed again for the next sector's address: a run's sectors needn't be together in memory, which
; the cache's slots aren't. Every wait gives up after 1 s on the millisecond mirror (k_ms_start, k_ms_late); a
; failed command ends at once with ERR, which the waits watch. The card's "command done" interrupt isn't used: a
; block call waits for its transfer anyway, so an interrupt would only add a handler. The card's other interrupt,
; "a card put in or taken out", is: sd_irq notes it (sd_chg), and the block layer drops the cache at its next call
; (or the idle loop, blk_idle).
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
sr_i:           .res    2              ;   the sector at hand, x 4
sr_end:         .res    2              ;   sr_n x 4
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
sd_id:          .res    SECTOR         ; IDENTIFY's sector, by the CPU
sd_id2:         .res    SECTOR + 1     ;   and by DMA, words (from its first even address: a word grant's)
sd_rec:         .res    IH_REC         ; the handler's record, for irq_register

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
; off). Only "a card put in or taken out" is enabled: its cause cleared, sd_chg set for the block layer. RTL.
sd_irq:
        .a8
        .i16
        lda     f:SD_ISR
        and     #K_SD_IRQ_CARD
        beq     :+
        sta     f:SD_ISR               ; (a 1 clears it; the done bit stays as it is)
        lda     #$80
        tsb     sd_chg
:       rtl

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
        lda     #OS_BANK               ; the bank, and the CPU's view
        sta     sr_list + 2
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
:       lda     sd_id,y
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
        lda     sr_cmd
        sta     f:SD_CMD
        lda     #SD_CTRL_DMA
        sta     f:SD_CTRL              ; the card's /DREQ from here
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
        jsr     sd_idle                ; (a write: its last sector programmed)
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
        ; (on into sd_late)

; sd_done: a command without data (or its data moved) waited for: carry set, A the error, if it ran out of time
; (sd_late) or failed (sd_failed).
sd_done:
        .a8
        jsr     sd_idle
        bcs     sd_late
        lda     f:SD_STATUS
        and     #SD_ERR
        bne     sd_failed
        clc
        rts

; sd_late: a wait ran out: the command abandoned (CTRL's RESET: the card starts up again, as after a card put in),
; K_E_IO. sd_failed: the command failed: its ERROR in K_E_ terms (sd_emap). Carry set, A the error.
sd_late:
        .a8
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
        sta     f:SD_CMD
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
        sta     f:SD_CMD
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
        sta     f:SD_CMD
        jsr     sd_done
        bcs     @ret
        jmp     sd_ident
@ret:   rts

; --- waits ----------------------------------------------------------------------------------------------------------

; sd_ready: the module there, a card in the slot, started up (READY: about 50 ms after it was put in) and idle.
; Carry set, A K_E_NOMEDIA (or K_E_IO, a command that never ends). A changed.
sd_ready:
        .a8
        .i16
        lda     sd_state
        beq     @none
        lda     f:SD_STATUS
        and     #SD_PRESENT
        beq     @none
        jsr     k_ms_start
:       lda     f:SD_STATUS
        and     #SD_READY
        bne     :+
        jsr     k_ms_late
        bcc     :-
@none:  lda     #K_E_NOMEDIA
        sec
        rts
:       jsr     sd_idle
        bcc     :+
        lda     #K_E_IO
:       rts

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
