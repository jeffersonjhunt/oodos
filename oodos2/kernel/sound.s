; sound.s: the sound card's class driver (stage S12c, hw/future/s12c-sound.md): the kernel's own start of the card
; at boot, the console's bell, and group $11, sound, the calls a program makes (os.inc's SND_).
;
; The card is the OO-2's sound card, revision 3 (or a later one, driven as revision 3: OODOS 2.1) on the device protocol (oo-2's hw/design.md, "Sound"): commands into
; its ring and their REPLYs by dp.s, one at a time, with the kernel's one tag; data into its typed objects by a
; transfer, by DMA channel 2 (the card's from reset, D5). The class's events (a tune's start, a stream's NEED, a MOD's
; position) are asked for by none: the kernel sends EVENTS 0 after every reset, so only the protocol's own come
; (a REPLY, XFERDONE), and a program reads a player's state by its status command. The card's interrupt stays off.
;
; The start: the card found from the boot record's card table and checked on the bus (its ID byte, revision 3's
; $A3 or later, DP_MAGIC, DP_CLASS), READY, CTRL's RESET (every sound stopped, the volumes 255, every source's level 255, the
; EQ off and flat, the rings emptied; card memory kept), READY, FREEALL (what the ROM left freed: the splash's sound,
; its handle 1), EVENTS 0. The kernel holds no handle of its own: the bell is the card's (BELL, from its flash).
;
; The card (SND_OPEN) is exclusive: one program at a time holds it, its process ID in sn_owner. The holder's
; objects (its loads, its streams) are named by handles the kernel gives, SND_OBJ_FIRST up, one slot each in
; sh_used. SND_CLOSE, or the holder's end however it ends (snd_end, from dev.s's dev_end), puts the card back as the
; start left it: CTRL's RESET again (everything stopped, the volumes, the mix and the EQ as they were), then each of
; the holder's objects freed by MEM_FREE (never FREEALL). The bell rings whoever holds the card: BEL on the console
; is the kernel's (k_putc), as 1.x's BEL rang the card's bell.
;
; S12e (hw/future/s12e-loads-events.md) adds two things. SND_FLOAD: a load whose bytes come from a file the holder
; has open, read by the kernel a piece at a time and moved by DMA (fload.s), so the program never holds the object
; whole. And the card's events, for the holder that also owns the input device and asked for them (input.s's
; INK_SOUND): the kernel then asks the card for every class event (EVENTS SN_EVMASK) and turns the card's interrupt
; on (DP_IEN's EVT); its handler (snd_irq, on the card's ID) reads them out of the ring into the input group's queue
; as IEK_SOUND events, their time the card's stamp on the kernel's clock. While the kernel's main line uses the card
; (sn_take to sn_give, around every call and the bell) the handler stays off it, so the ring has one reader at a
; time; an event dp_wait passes over meanwhile is delivered by it instead (sn_pass). With no listener, EVENTS stays 0
; and the interrupt off, as S12c had it.
;
; (P6c: hw/future/p6.md, section 5) The sound card's lock (sn_lk, a sleep lock, WQ_SOUND) round every command and its
; reply: every call of the group (w_snd, taking it interruptibly at the call's top), the bell, a program's end
; (snd_end) and snd_listen (the input group's calls too) are made under it, and sn_take, which takes it (sn_hold's
; count with it), keeps the card's handler off the event ring while the main line reads it. Holding it, a reply is
; slept for (dp.s's dp_wait: the handler, finding sn_hold, turns the interrupt off and wakes the waiter), and so is
; SND_LOAD's and SND_FLOAD's DMA (dp.s's dm_wait). This file's globals and the caller's block pointers (sn_p, sn_q:
; the driver's own, not dev.s's, which another group's call may change while this one sleeps) are the lock's. The
; bell never waits for it: rung at once when the lock is free, else counted (sn_bells) and rung by the lock's
; holder as it drops it (sn_give).
;
; (OODOS 2.18, oodos issue 285) SND_FLOAD with SNL_FLAGS's SLF_NOWAIT returns once the load has begun: the call makes
; every check, makes the loader (thread.s's th_kmake: a kernel-only thread of the caller's program, sn_bgrun), sends
; the load's command and takes its REPLY, and returns A the object and SNL_LENGTH the bytes it will load; a failure
; before the transfer opens is the call's. The loader then takes the FLOAD lock and feeds the open transfer (fload.s's
; fl_feed, in fl_bg's mode: each piece at the load's own place in the file), without the card's lock, so the program's
; other calls of the group run meanwhile; it takes the card's lock at the end, for the load's XFERDONE, frees a new
; object the load failed to make, and gives its end to the holder's input queue as an IEK_SOUND event of OODOS's,
; SEV_LOADED. While it moves (sn_bg), an XFERDONE the main line's waits pass over, or the handler reads, is the
; loader's: kept for it (sn_keep), since only one transfer is open on the card at a time. A call of the holder's
; program that would meet it waits, asleep on the loader's record, until it has ended (th_end wakes it), then is made
; again from its top (sn_bgchk, by w_snd; and fs.s's FS_CLOSE of its file, sn_fclose): another load (SND_LOAD, or
; SND_FLOAD without the flag; with it, E_BUSY at once), SND_FREE of the loading object, a command naming it at +0-1
; (or STREAM_NEXT's +2-3), PLAY while the load is a sample's, and SND_CLOSE, which asks the loader to stop first
; (fl_stop: at its next piece, XABORT, the object freed, no event). The program's end stops it the same way (th_lend
; marks it).

        .include "kernel.inc"

CT_ANY          = $01                  ; ct_tab's flags: open to any program (it reads the card's state, naming nothing)
CT_NEW          = $02                  ;   its +0-1 a handle the kernel gives (STREAM_OPEN): A it, on success
CT_GONE         = $04                  ;   its +0-1 a handle the command frees (STREAM_CLOSE)
LT_NEW          = $01                  ; lt_tab's flags: its +0-1 a new object's handle, the kernel's
LT_OLD          = $02                  ;   its +0-1 an object of the caller's (STREAM_DATA's stream)
ARGS_MAX        = DP_REC_MAX - DP_CR_HDR ; a command's arguments, at most
LOAD_RES        = 8                    ; SND_LOAD's results: XFERDONE's after its count, at most (TUNE_LOAD's 7)
INFO_N          = 8                    ; SND_INFO's: the card's INFO report's first bytes (its +8-15 reserved)
SN_EVMASK       = $017C                ; (S12e) EVENTS's groups for a listener: tunes (2), voices (3), music (4),
                                       ;   streams (5), the beep (6), MOD (8)
SD_ROOM         = DP_ER_HDR + 16       ; an event's bytes the handler keeps: its header and the payload's first 16

; Long branches, past by address (*+n), so that they leave the labels alone (video.s's).
.macro LCS target
        bcc     *+5
        jmp     target
.endmacro
.macro LCC target
        bcs     *+5
        jmp     target
.endmacro
.macro LNE target
        beq     *+5
        jmp     target
.endmacro
.macro LEQ target
        bne     *+5
        jmp     target
.endmacro
.macro RETCS                           ; back (RTS) if carry is set: a check's error in A
        bcc     *+3
        rts
.endmacro

        .zeropage
sb:             .res    3              ; the sound card's block
sn_p:           .res    4              ; (P6c) the caller's block (+3 kept 0): dev.s's dv_p's work, under the card's lock
sn_q:           .res    4              ;   a buffer the block names (+3 kept 0): dv_q's

        .bss
sn_up:          .res    1              ; bit 7: the card is up (snd_init's start went through)
sn_owner:       .res    1              ; the process ID holding the card, 0 none
sn_wide:        .res    1              ; DMA_WIDE if DP_DATA takes words, else 0
sn_fl:          .res    1              ; a table entry's flags
sn_a:           .res    2              ; a call's A and Y, as the caller gave them
sn_y:           .res    2
sn_op:          .res    2              ; the card's opcode
sn_len:         .res    2              ; a command's arguments' bytes, as given
sn_rec:         .res    2              ;   and as sent
sn_n:           .res    2              ; a count
sn_ent:         .res    2              ; a table's entry
sn_slot:        .res    2              ; an object's slot, 0-SND_OBJECTS-1
sn_h:           .res    2              ; a handle (0: none)
sn_at:          .res    4              ; SND_LOAD: where its bytes are (+3 0),
sn_left:        .res    4              ;   how many are still to go,
sn_cnt:         .res    2              ;   and this piece's (0: 65,536)
sh_used:        .res    SND_OBJECTS    ; each object slot: 1 the holder's, 0 free ((2.13, oodos issue 150) 256: the
                                       ;   scans index it by a 16-bit X)
sn_buf:         .res    SNI_SIZE       ; SND_INFO's answer, before it is copied out
sn_file:        .res    2              ; (S12e) bit 15: the load is SND_FLOAD's, from a file
sn_total:       .res    4              ;   its bytes
sn_err:         .res    2              ;   an error kept while the new object is freed
sn_x:           .res    2              ; the card's block's offset from IO_BASE (its module x $1000), for the handler
sn_irqok:       .res    1              ; bit 7: the handler is registered on the card's ID
sn_lis:         .res    1              ; bit 7: the card's events go to its holder's input queue (snd_listen)
sn_new:         .res    1              ;   snd_listen's choice
sn_hold:        .res    1              ; the main line is using the card's rings: the handler keeps off (a count)
sn_when:        .res    4              ; an event's time on the kernel's clock (sn_deliver, for input.s's in_sound)
sd_now:         .res    4              ;   the card's clock now, then the event's age
sd_tail:        .res    2              ; the handler's place in the event ring,
sd_head:        .res    2              ;   the card's,
sd_n:           .res    2              ;   an event's bytes kept,
sd_ev:          .res    SD_ROOM        ;   and the event (apart from dp.s's dp_ev: the main line may be using it)
sn_irec:        .res    IH_REC         ; the handler's record, for irq_register
sn_lk:          .res    2              ; (P6c) the card's lock (SL_OWN): a sleep lock, WQ_SOUND
sn_lkn:         .res    2              ;   (SL_N)
        .assert sn_lkn = sn_lk + SL_N && SL_SIZE = 4, error, "sn_lk: a sleep lock's layout"
sn_bells:       .res    1              ; (P6c) bells counted while the lock was held (or no process could wait), 255 at most
sn_gh:          .res    2              ; (P6c) SND_CMD: the handle a CT_GONE command frees, kept across its reply

        .code
        .a8
        .i16

; --- the start ------------------------------------------------------------------------------------------------------
; snd_init: the sound card started by the kernel (sn_up), or a line on COM1 (and the screen) saying why not: there
; is no sound then, not even the bell. A, X and Y changed.
snd_init:
        stz     sn_up
        stz     sn_owner
        ldx     #SND_OBJECTS - 1
:       stz     sh_used,x
        dex
        bpl     :-
        ;  The sound card: the record's entry for a protocol card of the sound class.
        ldx     #0
        ldy     #0
@find:  tya
        cmp     kr_n
        bcc     :+
        ldx     #.loword(s_nocard)
        jmp     @say
:       lda     kr_cards + RC_FLAGS,x
        and     #RCF_DP
        beq     @next
        lda     kr_cards + RC_CLASS,x
        cmp     #DP_CLASS_SOUND
        beq     @found
@next:  A16
        txa
        clc
        adc     #RC_SIZE
        tax
        A8
        iny
        bra     @find
@found: lda     kr_cards + RC_MODULE,x
        sta     sn_new                 ; (its ID, for the handler: the module's)
        asl     a
        asl     a
        asl     a
        asl     a
        sta     sb + 1
        sta     sn_x + 1
        stz     sb
        stz     sn_x
        lda     #^IO_BASE
        sta     sb + 2
        lda     kr_cards + RC_ID,x     ; revision 3 or later (2.1), driven as revision 3
        CARD_AT_LEAST SOUND_ID_V3
        bcc     :+
        ldx     #.loword(s_rev)
        jmp     @say
:       lda     kr_cards + RC_ID,x
        ldy     #IO_ID                 ; on the bus, as the record says (the record is advice)
        cmp     [sb],y
        bne     @gone
        ldy     #DP_MAGIC
        lda     [sb],y
        cmp     #<DP_MAGIC_V
        bne     @gone
        iny
        lda     [sb],y
        cmp     #>DP_MAGIC_V
        bne     @gone
        ldy     #DP_CLASS
        lda     [sb],y
        cmp     #DP_CLASS_SOUND
        beq     :+
@gone:  ldx     #.loword(s_gone)
        jmp     @say
:       jsr     sn_ready
        bcc     :+
@nrdy:  ldx     #.loword(s_notready)
        bra     @say
:       ldy     #DP_CTRL               ; every sound stopped, the mix as at power-on, the rings afresh
        lda     #DP_CTRL_RESET
        sta     [sb],y
        jsr     sn_ready
        bcs     @nrdy
        lda     #DP_FREEALL            ; what the ROM left: the splash's sound
        ldx     #0
        jsr     dp_hdr
        jsr     sn_do
        bcs     @fail
        jsr     sn_quiet
        bcs     @fail
        ldy     #DP_FEATURES           ; words through DP_DATA, if the card takes them
        lda     [sb],y
        and     #DP_F_WIDE
        beq     :+
        lda     #DMA_WIDE
:       sta     sn_wide
        lda     #$80
        sta     sn_up
        ;  (S12e) The handler for the card's events, on its ID; its interrupt stays off until a program listens.
        stz     sn_lis
        stz     sn_hold
        stz     sn_irqok
        A16
        lda     #.loword(snd_irq)
        sta     sn_irec + IH_CODE
        lda     #^snd_irq              ; (the bank, and the 0 above it)
        sta     sn_irec + IH_CODE + 2
        lda     k_idp
        sta     sn_irec + IH_DP
        A8
        lda     #OS_BANK
        sta     sn_irec + IH_DBR
        lda     sn_new
        ldx     #.loword(sn_irec)
        jsr     irq_register
        bcs     :+                     ; (taken: no events; loads and commands as before)
        lda     #$80
        sta     sn_irqok
        sta     dp_ok + 1              ; (P6c) dp_wait may sleep for the card's replies
:       rts
@fail:  ldx     #.loword(s_failed)
@say:   phx
        ldx     #.loword(s_sound)
        jsr     k_putf
        plx
        jsr     k_putf
        ldx     #.loword(s_none)
        jmp     k_putf

; sn_quiet: EVENTS 0: none of the class's events queued (the protocol's own always come). Carry set: refused.
; A, X and Y changed.
sn_quiet:
        stz     dp_cmd + DP_CR_ARGS
        stz     dp_cmd + DP_CR_ARGS + 1
        lda     #DP_EVENTS
        ldx     #2
        jsr     dp_hdr
        ; (on into sn_do)

; sn_do: the command in dp_cmd sent to the sound card, and its reply waited for (dp.s's dp_do). Carry set: refused
; (dp_stat why). A, X and Y changed.
sn_do:
        jsr     sn_use
        jmp     dp_do

; sn_ready: the sound card's READY waited for, 1 s at most. Carry set if it never came. A, X and Y changed.
sn_ready:
        jsr     sn_use
        jmp     dp_ready

; sn_use: the sound card the protocol's card in use (dp.s's dpb), (P6c) its waits on WQ_DPS. A changed.
sn_use:
        lda     sb
        sta     dpb
        lda     sb + 1
        sta     dpb + 1
        lda     sb + 2
        sta     dpb + 2
        lda     #WQ_DPS
        sta     dp_wq
        rts

; sn_hcmd: the command A (MEM_FREE) of handle X, its only argument. Carry set if it failed. A, X and Y changed.
sn_hcmd:
        stx     dp_cmd + DP_CR_ARGS    ; (X 16 bits: the handle's two bytes)
        ldx     #2
        jsr     dp_hdr
        jmp     sn_do

; --- the bell -------------------------------------------------------------------------------------------------------
; snd_bell: (console.s's k_putc, for BEL; its console writes, once a line's lock is dropped) the card's bell (BELL: its
; own sound, from its flash), whoever holds the card; nothing with no card up. (P6c) It never waits for the card's
; lock: the bell counted (sn_bells), then, if the lock is free and the caller a process that may wait for the reply
; (dp.s's dp_cansleep), the lock taken and dropped at once, which rings every bell counted (sn_give); else the lock's
; holder rings it as it drops it, or the next bell does. A, X and Y kept.
snd_bell:
        .a8
        .i16
        bit     sn_up
        bpl     @ret
        pha
        lda     sn_bells
        inc     a
        beq     :+                     ; (255 at most)
        sta     sn_bells
:       A16
        lda     sn_lk
        A8                             ; (Z kept)
        bne     @out                   ; held: rung as its holder drops it
        jsr     dp_cansleep
        bcc     @out                   ; no process to wait for the reply: rung at the next drop
        jsr     sn_take                ; free: taken at once
        jsr     sn_give                ;   and dropped, the bells counted rung first
@out:   pla
@ret:   rts

; --- a program's end ------------------------------------------------------------------------------------------------
; snd_end: (dev.s's dev_end, from oscall.s's prog_end) program A has ended, however it ended: if it held the card,
; the card put back (sn_close). Its objects are all the holder's, so a program that didn't hold it has none. A, X
; and Y changed.
snd_end:
        .a8
        .i16
        bit     sn_up
        bpl     :+
        cmp     sn_owner
        bne     :+
        jsr     sn_take
        jsr     sn_close
        jsr     sn_give
        jsr     snd_listen             ; (S12e) its events no longer anyone's
:       rts

; sn_close: the card given back, as the start left it: any transfer's channel stopped; CTRL's RESET (every sound
; stopped, the master volumes and every source's level 255, the EQ off and flat, an open transfer abandoned, the
; rings emptied: card memory kept), READY, EVENTS 0 again (a reset asks for every event); then each of the holder's
; objects freed by MEM_FREE (a failure: the card had freed it itself). A, X and Y changed.
sn_close:
        .a8
        .i16
        lda     #DMA_CH2
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        ldy     #DP_CTRL
        lda     #DP_CTRL_RESET
        sta     [sb],y
        jsr     sn_ready
        jsr     sn_quiet
        ldx     #0
@each:  stx     sn_slot
        lda     sh_used,x
        beq     @next
        stz     sh_used,x
        A16
        txa
        clc
        adc     #SND_OBJ_FIRST
        tax
        A8
        lda     #DP_MEM_FREE
        jsr     sn_hcmd
@next:  ldx     sn_slot
        inx
        cpx     #SND_OBJECTS
        bcc     @each
        stz     sn_owner
        rts

; --- group $11: the calls ------------------------------------------------------------------------------------------
; Each handler is entered as oscall.s's table calls it: A, X and Y 16 bits, A the caller's A and Y its Y, the
; kernel's D and data bank; back with carry clear and the result in A, or carry set and the error in A.

; SND_INFO: A/Y the caller's block, SNI_LEN its room (2 at least). Filled with as much as fits. A 0. Open to any
; program; with no card, everything after SNI_LEN is 0.
snd_info:
        .a16
        .i16
        ldx     #2
        jsr     sn_block
        RETCS
        cmp     #SNI_SIZE
        bcc     :+
        lda     #SNI_SIZE
:       sta     sn_n
        ldx     #SNI_SIZE - 2
:       stz     sn_buf,x
        dex
        dex
        bpl     :-
        lda     sn_n
        sta     sn_buf + SNI_LEN
        A8
        bit     sn_up
        bmi     :+
        jmp     @copy
:       lda     sn_owner
        sta     sn_buf + SNI_OWNER
        beq     :+
        lda     #SNF_CARD | SNF_OPEN
        bra     :++
:       lda     #SNF_CARD
:       sta     sn_buf + SNI_FLAGS
        ldy     #IO_ID
        lda     [sb],y
        sta     sn_buf + SNI_ID
        ldy     #DP_FWSLOT
        lda     [sb],y
        sta     sn_buf + SNI_FWSLOT
        ldx     #0
:       A16                            ; the protocol's registers it copies: FWVER, FWBUILD, MEMSIZE, the class's
        lda     f:inf_regs,x           ;   two feature bytes (inf_regs's offsets, each a byte; TAY moves 16 bits)
        and     #$00FF
        tay
        A8
        lda     [sb],y
        sta     sn_buf + SNI_FWVER,x
        inx
        cpx     #INF_REGS
        bcc     :-
        lda     #DP_MEM_INFO           ; the store: its reply's +0-3 allocatable, +4-7 free
        ldx     #0
        jsr     dp_hdr
        jsr     sn_do
        bcs     :++
        ldx     #3
:       lda     dp_ev + DP_ER_DATA,x
        sta     sn_buf + SNI_STORE,x
        lda     dp_ev + DP_ER_DATA + 4,x
        sta     sn_buf + SNI_FREE,x
        dex
        bpl     :-
:       lda     #SOUND_INFO            ; the card's own report: its first 8 bytes
        ldx     #0
        jsr     dp_hdr
        jsr     sn_do
        bcs     @copy
        ldx     #INFO_N - 1
:       lda     dp_ev + DP_ER_DATA,x
        sta     sn_buf + SNI_CLASS,x
        dex
        bpl     :-
@copy:  ldy     #0
:       lda     sn_buf,y
        sta     [sn_p],y
        iny
        cpy     sn_n
        bcc     :-
        jmp     sn_ok

; SND_OPEN: A reserved, 0. The card the caller's. E_NODEV with no card up; E_BUSY if anyone holds it, the caller
; too.
snd_open:
        .a16
        .i16
        A8
        bit     sn_up
        bmi     :+
        jmp     sn_nodev
:       A16
        ldx     #.loword(sn_owner)
        jsr     dv_claim
        RETCS
        jsr     snd_listen             ; (S12e) its events, if it owns the input device and asked for them
        jmp     sn_ok

; SND_CLOSE: the card given back (sn_close). A 0.
snd_close:
        .a16
        .i16
        ldx     #.loword(sn_owner)
        jsr     dv_mine
        RETCS
        A8
        jsr     sn_close
        jsr     snd_listen             ; (S12e) its events no longer anyone's
        jmp     sn_ok

; SND_FREE: A an object of the caller's: MEM_FREE (the card stops it first if it plays). Its slot is free afterwards
; even if the card refuses (it had freed it itself: MUSIC_PLAY's bit 1, BANK_FREE). A 0.
snd_free:
        .a16
        .i16
        sta     sn_a
        ldx     #.loword(sn_owner)
        jsr     dv_mine
        RETCS
        lda     sn_a
        jsr     sn_mine
        RETCS
        A8
        stz     sh_used,x
        ldx     sn_a
        lda     #DP_MEM_FREE
        jsr     sn_hcmd
        bcc     :+
        lda     dp_stat
        cmp     #DP_E_HANDLE           ; the card had freed it itself: given back all the same
        beq     :+
        jmp     sn_cerr
:       jmp     sn_ok

; SND_CMD: A/Y the caller's block (SNC_SIZE bytes at least). One of the card's commands (ct_tab's), its arguments as
; the card takes them; the reply's results into SNC_RES, as many as SNC_RESLEN's room holds, and SNC_RESLEN set to
; the bytes written. A 0, or STREAM_OPEN's new stream.
snd_command:
        .a16
        .i16
        sta     sn_a
        sty     sn_y
        ldx     #SNC_SIZE
        jsr     sn_block
        RETCS
        ldy     #SNC_OP                ; the operation: its entry in ct_tab
        lda     [sn_p],y
        sta     sn_op
        ldx     #0
:       lda     f:ct_tab,x
        and     #$00FF
        cmp     sn_op
        beq     :+
        inx
        inx
        cpx     #CT_SIZE
        bcc     :-
        jmp     sn_badarg
:       A8
        lda     f:ct_tab + 1,x
        sta     sn_fl
        A16
        ldy     #SNC_ARGLEN
        lda     [sn_p],y
        cmp     #ARGS_MAX + 1
        LCS     sn_badarg
        sta     sn_len
        ;  Who may: a command that reads the card's state, anyone (with a card); the rest, the holder.
        A8
        lda     sn_fl
        and     #CT_ANY
        A16
        beq     :+
        A8
        bit     sn_up
        A16
        bmi     :++
        jmp     sn_nodev
:       ldx     #.loword(sn_owner)
        jsr     dv_mine
        RETCS
:       stz     sn_h
        A8
        lda     sn_fl
        and     #CT_NEW | CT_GONE
        A16
        beq     :+
        lda     sn_len                 ; the handle's word inside the arguments
        cmp     #2
        LCC     sn_badarg
:       ldy     #SNC_ARGS
        jsr     sn_bufp
        jsr     sn_args                ; into dp_cmd
        A8
        lda     sn_fl
        and     #CT_NEW
        A16
        beq     :+
        jsr     sn_slotfree            ; a stream: the kernel's handle at +0
        RETCS
        stx     sn_slot
        sta     sn_h
        sta     dp_cmd + DP_CR_ARGS
:       A16                            ; (P6c) the handle a CT_GONE frees, kept: the reply may be slept for
        lda     dp_cmd + DP_CR_ARGS
        sta     sn_gh
        A8
        lda     sn_op
        ldx     sn_len
        jsr     dp_hdr
        jsr     sn_do
        bcc     :+
        jmp     sn_cerr
:       lda     sn_fl
        and     #CT_NEW
        beq     :+
        ldx     sn_slot
        lda     #1
        sta     sh_used,x
:       lda     sn_fl
        and     #CT_GONE
        beq     :+
        A16
        lda     sn_gh                  ; the stream closed: its slot free (if it was one of the kernel's)
        jsr     sn_mine
        A8
        bcs     :+
        stz     sh_used,x
:       ;  The results: the reply's payload, as much as the room holds.
        A16
        ldy     #SNC_RES
        jsr     sn_bufp
        lda     sn_q
        ora     sn_q + 2
        beq     @none
        lda     dp_ev + DP_ER_LEN
        and     #$00FF
        sta     sn_n
        ldy     #SNC_RESLEN
        lda     [sn_p],y
        cmp     sn_n
        bcs     :+
        sta     sn_n
:       A8
        ldy     #0
        cpy     sn_n
        beq     :++
:       lda     dp_ev + DP_ER_DATA,y
        sta     [sn_q],y
        iny
        cpy     sn_n
        bcc     :-
:       A16
        bra     :+
@none:  stz     sn_n
:       ldy     #SNC_RESLEN
        lda     sn_n
        sta     [sn_p],y
        lda     sn_h
        clc
        rts

; SND_LOAD: A/Y the caller's block (SNL_SIZE bytes at least). One of the card's loads (lt_tab's), its arguments as
; the card takes them but for the handle and the length, which the kernel puts in; then SNL_LENGTH bytes from
; SNL_DATA into the card by DMA channel 2, and the card's XFERDONE waited for. Its results after the bytes moved
; into SNL_RESULT. A the new object (0 for EFFECT_LOAD and STREAM_DATA).
; SND_FLOAD (S12e): the same, its bytes from the caller's file SNL_FILE (its +2-3 reserved, 0), from the file's
; position: SNL_LENGTH of them, or with 0 the rest of the file; read a piece at a time into the kernel's buffer and
; moved by the same channel (fload.s). SNL_LENGTH the bytes loaded, on success. (2.18, oodos issue 307) SND_LOAD's
; memory is the caller's own (mem.s's mem_mine, as VID_WRITE's), its pages named from that check to the call's end
; (mem_pin, slot MP_SND; sn_mchk), so a free of them by another thread while the call sleeps (for the REPLY, or a
; piece of sn_feed's DMA) is held back until then.
snd_load:
        .a16
        .i16
        ldx     #0
        jsr     sn_load
        ldy     #MP_SND                ; (2.18) the memory sn_mchk named no longer: a free held back for it done
        jmp     mem_unpin              ;   (A, X and carry kept), however the load ended
snd_fload:
        .a16
        .i16
        ldx     #$8000
sn_load:
        stx     sn_file
        stz     sn_nw                  ; (2.18) SLF_NOWAIT: not yet
        sta     sn_a
        sty     sn_y
        ldx     #.loword(sn_owner)
        jsr     dv_mine
        RETCS
        lda     sn_a
        ldy     sn_y
        ldx     #SNL_SIZE
        jsr     sn_block
        RETCS
        ldy     #SNL_OP                ; the load: its entry in lt_tab
        lda     [sn_p],y
        sta     sn_op
        ldx     #0
:       lda     f:lt_tab,x
        and     #$00FF
        cmp     sn_op
        beq     :+
        inx
        inx
        inx
        inx
        cpx     #LT_SIZE
        bcc     :-
        jmp     sn_badarg
:       stx     sn_ent
        ldy     #SNL_ARGLEN
        lda     [sn_p],y
        cmp     #ARGS_MAX + 1
        LCS     sn_badarg
        sta     sn_len
        A8
        lda     f:lt_tab + 3,x
        sta     sn_fl
        and     #LT_OLD                ; a stream named: its word inside the given arguments
        A16
        beq     :+
        lda     sn_len
        cmp     #2
        LCC     sn_badarg
:       ldy     #SNL_LENGTH
        lda     [sn_p],y
        sta     sn_left
        iny
        iny
        lda     [sn_p],y
        sta     sn_left + 2
        bit     sn_file
        bpl     @mem
        ;  (S12e) The data in a file: the caller's handle, its bytes there (fload.s's fl_length: 0 is to its end).
        ldy     #SNL_FLAGS             ; (2.18) its flags: SLF_NOWAIT alone (to 2.17, reserved: 0)
        lda     [sn_p],y
        beq     :+
        cmp     #SLF_NOWAIT
        LNE     sn_badarg
        lda     #$0080
        sta     sn_nw
:
        ldy     #SNL_FILE
        lda     [sn_p],y
        sta     fl_fh
        lda     sn_left
        sta     fl_left
        lda     sn_left + 2
        sta     fl_left + 2
        jsr     fl_length
        RETCS
        lda     fl_left
        sta     sn_left
        sta     sn_total
        lda     fl_left + 2
        sta     sn_left + 2
        sta     sn_total + 2
        lda     sn_nw                  ; (2.18) no wait: its loader made before anything is sent (E_FULL, E_NOMEM:
        and     #$0080                 ;   the card not asked)
        beq     @rec
        lda     #.loword(sn_bgrun)
        ldy     #^sn_bgrun
        jsl     th_kmake
        RETCS
        stx     sn_mk
        bra     @rec
@mem:   ;  The data in memory: 1 byte at least, below the top megabyte (the aperture, the I/O and the ROM), not past it.
        lda     sn_left
        ora     sn_left + 2
        LEQ     sn_badarg
        lda     sn_left + 2
        cmp     #$0100                 ; (16 MB or more: past the end anyway)
        LCS     sn_badarg
        ldy     #SNL_DATA
        jsr     sn_bufp
        lda     sn_q
        sta     sn_at
        clc
        adc     sn_left
        sta     sn_n                   ; (the end's low word: unused)
        lda     sn_q + 2
        sta     sn_at + 2
        adc     sn_left + 2
        cmp     #^VIDEO_APERTURE       ; the end, at most $F00000
        bcc     @mine
        LNE     sn_badarg
        lda     sn_n
        LNE     sn_badarg
@mine:  jsl     sn_mchk                ; (2.18) every page the caller's, and named until the call ends
        RETCS
@rec:   ;  The record: the given arguments, 0 to the fields the kernel fills, then its handle and the length.
        ldy     #SNL_ARGS
        jsr     sn_bufp
        jsr     sn_args
        ldx     sn_ent
        lda     f:lt_tab + 1,x         ; the arguments' bytes the kernel fills up to
        and     #$00FF
        cmp     sn_rec
        bcc     :+
        sta     sn_rec
:       stz     sn_h
        A8
        lda     sn_fl
        and     #LT_NEW
        A16
        beq     :+
        jsr     sn_slotfree
        RETCS
        stx     sn_slot
        sta     sn_h
        sta     dp_cmd + DP_CR_ARGS
:       ldx     sn_ent
        lda     f:lt_tab + 2,x         ; the length's offset in the arguments
        and     #$00FF
        tax
        lda     sn_left
        sta     dp_cmd + DP_CR_ARGS,x
        lda     sn_left + 2
        sta     dp_cmd + DP_CR_ARGS + 2,x
        A8
        lda     sn_op
        ldx     sn_rec
        jsr     dp_hdr
        jsr     sn_do                  ; the REPLY: the transfer open
        bcc     :+
        jmp     sn_cerr
:       bit     sn_nw                  ; (2.18) no wait: the load the loader's from here
        bpl     :+
        jsl     sn_go
        rts
:       bit     sn_file + 1
        bmi     @file
        jsr     sn_feed
        bcc     @done
        lda     #DP_TIMEOUT            ; (E_IO)
        sta     dp_stat
        bra     @lfail
@file:  lda     #<DMA_B2               ; (S12e) the file's bytes, by the same channel
        sta     fl_reg
        stz     fl_reg + 1
        lda     #DMA_CH2
        sta     fl_ch
        lda     sn_wide
        ora     #DMA_MOD_SOUND
        sta     fl_card
        A16
        jsr     fl_feed
        bcc     @done16
        sta     sn_err                 ; (the error is fl_feed's, not the card's)
        A8
        jsr     sn_unmake
        A16
        lda     sn_err
        sec
        rts
@done16:
        A8
@done:  lda     #DP_EV_XFERDONE        ; the card's check of what came
        jsr     sn_wait
        bcc     @lok
@lfail: lda     dp_stat                ; a new object the card may have made: freed, whatever it says
        pha
        jsr     sn_unmake
        pla
        sta     dp_stat
        jmp     sn_cerr
@lok:       ;  The results after its bytes moved: XFERDONE's +4 on, 0 past them.
        A16
        lda     dp_ev + DP_ER_LEN
        and     #$00FF
        sec
        sbc     #4
        bcs     :+
        lda     #0
:       sta     sn_n
        A8
        ldx     #0
        ldy     #SNL_RESULT
:       lda     #0
        cpx     sn_n
        bcs     :+
        lda     dp_ev + DP_ER_DATA + 4,x
:       sta     [sn_p],y
        inx
        iny
        cpy     #SNL_RESULT + LOAD_RES
        bcc     :--
        lda     sn_fl
        and     #LT_NEW
        beq     :+
        ldx     sn_slot
        lda     #1
        sta     sh_used,x
:       A16
        bit     sn_file
        bpl     :+
        ldy     #SNL_LENGTH            ; (S12e) the bytes loaded
        lda     sn_total
        sta     [sn_p],y
        iny
        iny
        lda     sn_total + 2
        sta     [sn_p],y
:       lda     sn_h
        clc
        rts

; sn_unmake: a load failed after its command: the new object the card may have made (LT_NEW's) freed, whatever the
; card says. A8 XY16; A, X and Y changed.
sn_unmake:
        .a8
        .i16
        lda     sn_fl
        and     #LT_NEW
        beq     :+
        ldx     sn_h
        lda     #DP_MEM_FREE
        jsr     sn_hcmd
:       rts

; sn_feed: the open transfer fed from sn_at, sn_left bytes, by DMA channel 2 in demand mode, memory to the card, a
; piece of 64 KB at most at a time (COUNT is 16 bits), each piece's terminal count waited for (1 s at most: the card
; takes as fast as the bus gives). Carry set if a piece never ended: the channel stopped and the card's transfer
; ended (XABORT), its XFERDONE taken off the ring. A8 XY16 in and out; A, X and Y changed.
sn_feed:
        .a8
        .i16
        lda     #DMA_CH2
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        lda     sn_wide
        ora     #DMA_MOD_SOUND
        sta     f:DMA_CARD + DMA_B2
        lda     #DMA_DEMAND_OUT
        sta     f:DMA_MODE + DMA_B2
        lda     #0
        sta     f:DMA_ASPACE + DMA_B2  ; the CPU's view
        ldy     #DP_CTRL
        lda     #DP_CTRL_DRQ
        sta     [sb],y
@piece: A16
        lda     sn_left + 2
        beq     :+
        stz     sn_cnt                 ; 64 KB or more left: 65,536 (COUNT 0)
        bra     :++
:       lda     sn_left
        sta     sn_cnt
:       A8
        lda     sn_at
        sta     f:DMA_ADDR + DMA_B2
        lda     sn_at + 1
        sta     f:DMA_ADDR + DMA_B2 + 1
        lda     sn_at + 2
        sta     f:DMA_ADDR + DMA_B2 + 2
        lda     sn_cnt
        sta     f:DMA_COUNT + DMA_B2
        lda     sn_cnt + 1
        sta     f:DMA_COUNT + DMA_B2 + 1
        lda     #DMA_ENABLE
        sta     f:DMA_CTRL + DMA_B2
        lda     #DMA_CH2               ; (P6c) asleep until its terminal count, or 1 s (dp.s's dm_wait)
        jsr     dm_wait
        bcc     @tc
        lda     #DMA_CH2               ; stuck: the channel stopped, the card's transfer ended
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        ldy     #DP_CTRL
        lda     #DP_CTRL_XABORT        ; (DRQ cleared with it)
        sta     [sb],y
        lda     #DP_EV_XFERDONE
        jsr     sn_wait
        sec
        rts
@tc:    lda     #DMA_CH2
        sta     f:DMA_STATUS
        A16
        lda     sn_cnt
        beq     @big
        clc
        adc     sn_at
        sta     sn_at
        lda     sn_at + 2
        adc     #0
        sta     sn_at + 2
        lda     sn_left
        sec
        sbc     sn_cnt
        sta     sn_left
        lda     sn_left + 2
        sbc     #0
        sta     sn_left + 2
        bra     @more
@big:   inc     sn_at + 2
        dec     sn_left + 2
@more:  lda     sn_left
        ora     sn_left + 2
        A8
        beq     :+
        jmp     @piece
:       ldy     #DP_CTRL
        lda     #0                     ; DRQ off
        sta     [sb],y
        clc
        rts

; sn_wait: an event of kind A from the sound card, with the kernel's tag (dp.s's dp_wait). A, X and Y changed.
sn_wait:
        pha
        jsr     sn_use
        pla
        jmp     dp_wait

; --- the calls' wrapper (S12e; P6c, under the card's lock) --------------------------------------------------------
; w_snd: every call of group $11 (g_snd's entries), as oscall.s's os_entry and os_redo call it (X its entry in g_snd,
; A and Y the caller's): the card's lock taken interruptibly (dp.s's lk_call) and the rings held (sn_hon), then the
; call (sn_tab's entry, as g_snd's), then sn_give. Not taken: an end pending (E_BREAK back, for os_ret to act on), or
; the caller's guard changed (the program ended as a fault, prog_guard). A, X and carry as the call left them.
w_snd:
        .a16
        .i16
        phx                            ; 1,s: the entry; os_entry's frame from 5,s: the entry, the caller's Y, its A
        ldx     #.loword(sn_lk)
        lda     #WQ_SOUND
        jsr     lk_call
        bcs     @out
        jsr     sn_hon
        lda     1,s                    ; (2.18) a call that would meet the loader's load waits for its end
        sec
        sbc     #.loword(g_snd)
        lsr     a
        tax                            ; (the function's number)
        lda     7,s
        tay
        lda     9,s
        jsl     sn_bgchk
        bcc     @call
        cmp     #$FFFF
        bne     @err
        jsr     sn_give                ; asleep on the loader's record (X) until it ends (thread.s's th_end wakes
        txa                            ;   it), the call made again from its top (oscall.s's os_wait)
        jmp     os_wait
@err:   jsr     sn_give
        sec
        bra     @out
@call:  lda     1,s
        sec
        sbc     #.loword(g_snd)
        clc
        adc     #.loword(sn_tab)
        tax
        lda     7,s                    ; the caller's Y
        tay
        lda     9,s                    ;   and A
        jsr     (0,x)
        jsr     sn_give
@out:   ply
        bcc     :+
        cmp     #LK_GUARD              ; (a guard changed at a lock's take: the card's lock dropped by now)
        beq     @guard
        sec
:       rts
@guard: jmp     prog_guard

; w_sfl: SND_FLOAD under the FLOAD lock too (fload.s's fl_take: the order, a card's lock and then it), the caller's
; A and Y as given. A, X and carry as the call left them; LK_GUARD or E_BREAK if the lock wasn't taken.
w_sfl:
        .a16
        .i16
        jsr     fl_take
        bcs     :+
        jsr     snd_fload
        jmp     fl_drop
:       rts

; --- the card's events (S12e) ---------------------------------------------------------------------------------------

; sn_take: the main line takes the card's rings: (P6c) the card's lock taken uninterruptibly (k_sltake), then
; (sn_hon) its interrupt off (DP_IEN 0) and sn_hold counted up, so the handler keeps off them (it turns the interrupt
; off again if it is entered meanwhile). Pairs with sn_give; they nest. The kernel lock held; any widths (X and Y 16
; bits); A, X, Y and the flags kept.
sn_take:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #.loword(sn_lk)
        lda     #WQ_SOUND
        jsr     k_sltake
        plx
        pla
        plp
sn_hon:
        php
        sep     #$20
        .a8
        pha
        bit     sn_up
        bpl     :+
        phx
        ldx     sn_x
        lda     #0
        sta     f:IO_BASE + DP_IEN,x
        plx
:       inc     sn_hold
        pla
        plp
        rts

; sn_give: sn_take's end: (P6c) at the lock's last drop, the bells counted meanwhile rung first (the lock still
; held); sn_hold counted down, and at 0, with a listener, the card's interrupt on again (DP_IEN's EVT: a level, so
; events that came meanwhile are served at once); then the lock dropped (handed to its first waiter). Any widths; A, X, Y and
; the flags kept.
sn_give:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        phy
        lda     sn_lkn
        cmp     #1
        A8
        bne     @hold
        bit     sn_up
        bpl     @hold
:       lda     sn_bells               ; (P6c) the bells the lock held back
        beq     @hold
        dec     sn_bells
        lda     #SOUND_BELL
        ldx     #0
        jsr     dp_hdr
        jsr     sn_do
        bra     :-
@hold:  dec     sn_hold
        bne     :+
        bit     sn_lis
        bpl     :+
        ldx     sn_x
        lda     #DP_IRQ_EVT
        sta     f:IO_BASE + DP_IEN,x
:       A16
        ldx     #.loword(sn_lk)
        lda     #WQ_SOUND
        jsr     k_sldrop
        ply
        plx
        pla
        plp
        rts

; snd_listen: (the open and the close here, and input.s's open, enable, close and end) whether the card's events go
; to a program's input queue now: the card up and held, the input device owned by the same program with INK_SOUND
; enabled, and the handler registered. On a change: to on, the ring's old events dropped, EVENTS SN_EVMASK (every
; class group), sn_lis set; to off, sn_lis cleared, EVENTS 0, the ring's events dropped; the interrupt on or off
; with it. The main line; A, X and Y changed; widths kept.
snd_listen:
        php
        sep     #$20
        .a8
        jsr     sn_take                ; (P6c) the card's lock first: what it decides on is the lock's
        lda     #0
        bit     sn_up
        bpl     @want
        bit     sn_irqok
        bpl     @want
        lda     sn_owner
        beq     @want
        jsr     in_sndt                ; ((2.13, oodos issue 158) a terminal's owner, with INK_SOUND)
        bcs     @no
        lda     #$80
        bra     @want
@no:    lda     #0
@want:  cmp     sn_lis
        beq     @done
        sta     sn_new
        bit     sn_new
        bpl     @off
        jsr     sn_drop                ; to on: what the ring held from before, dropped first
        lda     #<SN_EVMASK
        sta     dp_cmd + DP_CR_ARGS
        lda     #>SN_EVMASK
        sta     dp_cmd + DP_CR_ARGS + 1
        lda     #DP_EVENTS
        ldx     #2
        jsr     dp_hdr
        jsr     sn_do
        lda     #$80
        sta     sn_lis
        bra     @give
@off:   stz     sn_lis
        jsr     sn_quiet               ; EVENTS 0
        jsr     sn_drop
@give:
@done:  jsr     sn_give
        plp
        rts

; sn_drop: the card's event ring read to its head, nothing delivered (sn_lis clear) or as sn_lis says. The main line,
; between sn_take and sn_give. A, X and Y changed.
sn_drop:
        ILOCK   sound
        jsr     sn_drain
        IUNLOCK sound
        rts

; snd_irq: (the dispatcher's, on the card's ID: A the ID, D k_idp, the data bank the kernel's, interrupts off) the
; card's EVT: its events delivered (sn_drain); or, while the main line holds the card (sn_hold), its interrupt off,
; for sn_give to turn on again, (P6c) and dp_wait's sleeper woken: the event is the main line's to read. (2.18,
; R311-1) Under the sound lock's word, sn_hold read and the drain made inside it, so a CPU that raised sn_hold and then
; takes the lock (the loader's sn_l_take) knows no drain it didn't see is half done: an event read off the ring is
; kept (sn_keep) by then.
snd_irq:
        .a8
        .i16
        ITAKE   sound
        jsr     @in
        IDROP   sound
        rtl
@in:    lda     sn_hold
        beq     :+
        ldx     sn_x
        lda     #0
        sta     f:IO_BASE + DP_IEN,x
        lda     #$80                   ; (P6c) dp_wait asleep for a reply, if it is: its flag, and woken
        sta     dp_flg + 1
        lda     #WQ_DPS
        jsr     k_wakeq
        rts
:       jmp     sn_drain

; sn_drain: (interrupts off; any D: absolute and long addresses only) the card's event ring read from DP_EVTTAIL to
; DP_EVTHEAD: each event's header and its payload's first bytes into sd_ev, its room given back, then delivered
; (sn_deliver). A, X and Y changed.
sn_drain:
        .a8
        .i16
        ldx     sn_x
        lda     f:IO_BASE + DP_EVTTAIL,x
        sta     sd_tail
        lda     f:IO_BASE + DP_EVTTAIL + 1,x
        sta     sd_tail + 1
@poll:  ldx     sn_x
        lda     f:IO_BASE + DP_EVTHEAD,x ; (the low byte latches the high)
        sta     sd_head
        lda     f:IO_BASE + DP_EVTHEAD + 1,x
        sta     sd_head + 1
        A16
        lda     sd_head
        cmp     sd_tail
        bne     :+
        A8
        rts
:       lda     sd_tail
        clc
        adc     sn_x
        tax                            ; X: the record's offset from IO_BASE + DP_EVTRING
        A8
        lda     f:IO_BASE + DP_EVTRING,x
        cmp     #DP_WRAP
        bne     :+
        stz     sd_tail                ; the wrap marker: on from 0
        stz     sd_tail + 1
        bra     @poll
:       lda     f:IO_BASE + DP_EVTRING + DP_ER_LEN,x
        A16
        and     #$00FF
        clc
        adc     #DP_ER_HDR
        cmp     #SD_ROOM
        bcc     :+
        lda     #SD_ROOM
:       sta     sd_n
        A8
        ldy     #0
:       lda     f:IO_BASE + DP_EVTRING,x
        sta     sd_ev,y
        inx
        iny
        cpy     sd_n
        bcc     :-
        A16
        lda     sd_ev + DP_ER_LEN
        and     #$00FF
        clc
        adc     #DP_ER_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        clc
        adc     sd_tail
        and     #DP_EVT_SIZE - 1
        sta     sd_tail
        A8
        ldx     sn_x
        lda     sd_tail
        sta     f:IO_BASE + DP_EVTTAIL,x
        lda     sd_tail + 1
        sta     f:IO_BASE + DP_EVTTAIL + 1,x ; the room given back
        ldx     #.loword(sd_ev)
        jsr     sn_deliver
        jmp     @poll

; sn_pass: (dp.s's dp_wait, for an event it passes over: the main line) dp_ev, if it is the sound card's, delivered as
; the handler's are. A, X and Y changed.
sn_pass:
        .a8
        .i16
        bit     sn_up
        bpl     :+
        lda     dpb + 1
        cmp     sb + 1
        bne     :+
        lda     dp_ev + DP_ER_KIND     ; (2.18) the loader's XFERDONE: kept for it
        cmp     #DP_EV_XFERDONE
        bne     @dl
        bit     sn_bg
        bpl     @dl
        ldx     #.loword(dp_ev)
        jmp     sn_keep
@dl:    ILOCK   sound
        ldx     #.loword(dp_ev)
        jsr     sn_deliver
        IUNLOCK sound
:       rts

; sn_deliver: (interrupts off; any D) the card's event at X (in this bank: the protocol's record, its header then its
; payload) to the holder's input queue as an IEK_SOUND event (input.s's in_sound), if it is listening (sn_lis) and the
; event is the class's ($20-$EF) or the protocol's LOST; else dropped. Its time: the kernel's milliseconds now, less
; the card's age of it (DP_TIME now less the event's stamp). A, X and Y changed.
sn_deliver:
        .a8
        .i16
        lda     a:DP_ER_KIND,x         ; (2.18) the loader's XFERDONE: kept for it
        cmp     #DP_EV_XFERDONE
        bne     :+
        bit     sn_bg
        bpl     :+
        jmp     sn_keep
:       bit     sn_lis
        bpl     @drop
        lda     a:DP_ER_KIND,x
        cmp     #DP_EV_LOST
        beq     :+
        cmp     #$20
        bcc     @drop
        cmp     #$F0
        bcs     @drop
:       phx
        jsr     k_ms_read              ; the kernel's clock now
        stx     sn_when
        sty     sn_when + 2
        ldx     sn_x                   ; the card's (the low byte latches the rest)
        lda     f:IO_BASE + DP_TIME,x
        sta     sd_now
        lda     f:IO_BASE + DP_TIME + 1,x
        sta     sd_now + 1
        lda     f:IO_BASE + DP_TIME + 2,x
        sta     sd_now + 2
        lda     f:IO_BASE + DP_TIME + 3,x
        sta     sd_now + 3
        plx
        A16
        lda     sd_now                 ; its age on the card's clock
        sec
        sbc     a:DP_ER_STAMP,x
        sta     sd_now
        lda     sd_now + 2
        sbc     a:DP_ER_STAMP + 2,x
        sta     sd_now + 2
        lda     sn_when                ; when, on the kernel's
        sec
        sbc     sd_now
        sta     sn_when
        lda     sn_when + 2
        sbc     sd_now + 2
        sta     sn_when + 2
        A8
        jmp     in_sound
@drop:  rts

; sn_keep: (2.18; sn_pass, sn_deliver: any D, the kernel's data bank) the event at X (in this bank), the loader's
; XFERDONE, kept for it: its header and its payload's first 8 bytes into sn_bgev, sn_bgx set. A8 XY16; A, X and Y
; changed.
sn_keep:
        .a8
        .i16
        ldy     #0
:       lda     a:0,x
        sta     sn_bgev,y
        inx
        iny
        cpy     #DP_ER_HDR + 8
        bcc     :-
        lda     #$80
        sta     sn_bgx
        rts

; (2.18) the bank-1 routines the loader (sn_bgrun, bank 2) calls, by JSL, each as the routine itself is.
sn_l_flt:
        .a16                           ; the FLOAD lock taken uninterruptibly (A16 XY16)
        ldx     #.loword(fl_own)
        lda     #WQ_FLOAD
        jsr     k_sltake
        rtl
sn_l_fld:
        jsr     fl_drop
        rtl
sn_l_use:
        php                            ; (sn_use is A8: any widths here, kept)
        sep     #$20
        .a8
        jsr     sn_use
        plp
        rtl
sn_l_take:
        jsr     sn_take                ; (R311-1) then the sound lock taken and dropped: a drain the handler began
        ILOCK   sound                  ;   before sn_hold rose has ended, its XFERDONE kept (sn_bgx); after it, the
        IUNLOCK sound                  ;   handler leaves the ring to dp_wait
        rtl
sn_l_give:
        jsr     sn_give
        rtl
sn_l_wait:
        .a8
        jsr     sn_wait
        rtl
sn_l_cerr:
        jsr     sn_cerr
        rtl
sn_l_unmk:
        .a8
        jsr     sn_unmake
        rtl
sn_l_isnd:
        .a8                            ; sn_bgev to the holder's input queue (input.s's in_sound): A8 XY16
        ILOCK   sound
        ldx     #.loword(sn_bgev)
        jsr     in_sound
        IUNLOCK sound
        rtl

; --- the calls' helpers ---------------------------------------------------------------------------------------------

; sn_args: sn_len bytes of arguments from sn_q into dp_cmd's, and the rest of the record 0; sn_rec sn_len. A16 XY16;
; A, X and Y changed.
sn_args:
        .a16
        .i16
        lda     sn_len
        sta     sn_rec
        A8
        ldx     #ARGS_MAX - 1
:       stz     dp_cmd + DP_CR_ARGS,x
        dex
        bpl     :-
        ldy     #0
        cpy     sn_len
        beq     :++
:       lda     [sn_q],y
        sta     dp_cmd + DP_CR_ARGS,y
        iny
        cpy     sn_len
        bcc     :-
:       A16
        rts

; sn_block, sn_bufp: (P6c) dev.s's dv_block and dv_buf on the driver's own sn_p and sn_q, which the card's lock
; covers across its sleeps. sn_block: A and Y the caller's (a block's low word, its bank in Y's low byte): sn_p set
; to it; X the length it must have at least: carry set and A E_BADARG if its length word is less, else carry clear
; and A its length (Y changed). sn_bufp: Y the offset in the block of a 24-bit pointer: sn_q set from it, its top byte
; 0 (A changed). A, X and Y 16 bits.
sn_block:
        .a16
        .i16
        sta     sn_p
        tya
        and     #$00FF
        sta     sn_p + 2
        stx     sn_q                   ; (for the compare: sn_q is set afresh by sn_buf)
        lda     [sn_p]
        cmp     sn_q
        bcc     :+
        clc
        rts
:       lda     #E_BADARG
        sec
        rts
sn_bufp:
        .a16
        .i16
        lda     [sn_p],y
        sta     sn_q
        iny
        iny
        lda     [sn_p],y
        and     #$00FF
        sta     sn_q + 2
        rts

; sn_slotfree: a free object slot: carry clear, X it and A its handle; else carry set, A E_FULL. A16 XY16.
sn_slotfree:
        .a16
        .i16
        A8
        ldx     #0
:       lda     sh_used,x
        beq     :+
        inx
        cpx     #SND_OBJECTS
        bcc     :-
        A16
        lda     #E_FULL
        sec
        rts
:       A16
        txa
        clc
        adc     #SND_OBJ_FIRST
        clc
        rts

; sn_mine: A (16 bits) a handle: carry clear if it is one of the holder's objects, X its slot; else carry set, A
; E_NOTFOUND. A16 XY16; A kept when it is.
sn_mine:
        .a16
        .i16
        sta     sn_w
        sec
        sbc     #SND_OBJ_FIRST
        cmp     #SND_OBJECTS
        bcs     @not
        tax
        A8
        lda     sh_used,x
        A16
        beq     @not
        lda     sn_w
        clc
        rts
@not:   lda     #E_NOTFOUND
        sec
        rts

sn_ok:
        A16
        lda     #0
        clc
        rts

sn_badarg:
        A16
        lda     #E_BADARG
        sec
        rts

sn_nodev:                              ; (no card up: the common rules' E_NODEV)
        A16
        lda     #E_NODEV
        sec
        rts

; sn_cerr: back with the card's refusal (dp_stat) as D1's error (cerr_). Any widths in; A16 out.
sn_cerr:
        A8
        lda     dp_stat
        ldx     #0
:       cmp     f:cerr_card,x
        beq     :+
        inx
        cpx     #CERR_N
        bcc     :-
:       A16                            ; (X CERR_N if it isn't listed: E_IO)
        txa
        asl     a
        tax
        lda     f:cerr_os,x
        sec
        rts

        .bss
sn_w:           .res    2              ; sn_mine's handle
sn_nw:          .res    2              ; (2.18, oodos issue 285) bit 7: this SND_FLOAD's SLF_NOWAIT
sn_mk:          .res    2              ;   its loader's record, made for it
sn_bg:          .res    2              ; bit 7: the loader's load moves (its record sn_bgrec); these its own:
sn_bgrec:       .res    2              ;   the loader's record (0 at its end: a loader not named here stops at once)
sn_bglead:      .res    2              ;   its program's leader
sn_bgfh:        .res    2              ;   the file's handle
sn_bgh:         .res    2              ;   the object: a new one's handle, STREAM_DATA's stream, or 0
sn_bgslot:      .res    2              ;   a new one's slot
sn_bgop:        .res    2              ;   the load's opcode
sn_bgfl:        .res    2              ;   its lt_tab flags
sn_bgtot:       .res    4              ;   its bytes
sn_bgpos:       .res    4              ;   where in the file they start
sn_bgerr:       .res    2              ;   0, or the error it ended with
sn_bgx:         .res    2              ;   bit 7: its XFERDONE kept (sn_keep), in sn_bgev
sn_bgev:        .res    DP_ER_HDR + 8  ;   its XFERDONE, then its event (SEV_LOADED)

        .rodata
; The group's table (oscall.s's grp_tab names it): its operations in os.inc's order.
; Each through its wrapper (w_, below), which holds the card's handler off while the call uses the card.
; (P6c) Each through w_snd, which calls sn_tab's entry for it under the card's lock.
sn_tab:         .word   .loword(snd_info), .loword(snd_open), .loword(snd_close), .loword(snd_load)
                .word   .loword(snd_free), .loword(snd_command), .loword(w_sfl)  ; (P6c: under the FLOAD lock too)
        .assert (* - sn_tab) / 2 = (SND_FLOAD & $FF) + 1, error, "sn_tab: oscall.s's SND_OPS"
g_snd:
        .repeat (SND_FLOAD & $FF) + 1
                .word   .loword(w_snd)
        .endrepeat
        .assert SND_INFO = $1100 && SND_OPEN = $1101 && SND_CLOSE = $1102 && SND_LOAD = $1103, error, "g_snd"
        .assert SND_FREE = $1104 && SND_CMD = $1105 && SND_FLOAD = $1106, error, "g_snd: os.inc's group $11"

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
; SND_CMD's commands: the card's opcode, then CT_ flags. The loads are SND_LOAD's; the boot sound (BOOTSOUND,
; BOOT_LOAD) is the ROM's, BELL the console's, and the protocol's memory, firmware and event commands the kernel's:
; none of those is here. (MUSIC_THRESH, whose only use is an event, came in with S12e's events.)
ct_tab:         .byte   DP_STOP, 0
                .byte   SOUND_TUNE_PLAY, 0, SOUND_TUNE_STOP, 0, SOUND_TUNE_PAUSE, 0, SOUND_TUNE_RESUME, 0
                .byte   SOUND_TUNE_STATUS, CT_ANY, SOUND_TUNE_INFO, 0
                .byte   SOUND_EFFECT_DEF, 0, SOUND_PLAY, 0, SOUND_VOICE_STOP, 0, SOUND_BANK_FREE, 0
                .byte   SOUND_MUSIC_PLAY, 0, SOUND_MUSIC_STOP, 0, SOUND_MUSIC_PAUSE, 0, SOUND_MUSIC_RESUME, 0
                .byte   SOUND_MUSIC_STATUS, CT_ANY, SOUND_MUSIC_THRESH, 0  ; (S12e: its event delivered)
                .byte   SOUND_STREAM_OPEN, CT_NEW, SOUND_STREAM_END, 0, SOUND_STREAM_NEXT, 0
                .byte   SOUND_STREAM_PAUSE, 0, SOUND_STREAM_RESUME, 0, SOUND_STREAM_FLUSH, 0
                .byte   SOUND_STREAM_STATUS, 0, SOUND_STREAM_CLOSE, CT_GONE
                .byte   SOUND_BEEP, 0
                .byte   SOUND_VOLUME, 0, SOUND_MIX, 0, SOUND_EQ, 0, SOUND_EQ_ALL, 0, SOUND_EQ_ON, 0
                .byte   SOUND_VIS, CT_ANY, SOUND_SIDREGS, CT_ANY, SOUND_LEVELS, CT_ANY
                .byte   SOUND_MOD_PLAY, 0, SOUND_MOD_STOP, 0, SOUND_MOD_PAUSE, 0, SOUND_MOD_RESUME, 0
                .byte   SOUND_MOD_STATUS, CT_ANY, SOUND_MOD_INFO, 0
                .byte   SOUND_INFO, CT_ANY
CT_SIZE         = * - ct_tab
        .assert SOP_STOP = DP_STOP && SOP_TUNE_PLAY = SOUND_TUNE_PLAY, error, "ct_tab: os.inc's SOP_"
        .assert SOP_INFO = SOUND_INFO && SOP_MUSIC_THRESH = SOUND_MUSIC_THRESH, error, "ct_tab: os.inc's SOP_"
        .assert SOP_STREAM_OPEN = SOUND_STREAM_OPEN && SOP_MOD_INFO = SOUND_MOD_INFO, error, "ct_tab: os.inc's SOP_"

; SND_LOAD's loads: the card's opcode, the arguments' bytes the kernel fills up to, the length's offset in them, then
; LT_ flags (a handle at +0: a new object's, the kernel's; or one of the caller's).
lt_tab:         .byte   SOUND_TUNE_LOAD, 6, 2, LT_NEW
                .byte   SOUND_SAMPLE_LOAD, 6, 2, LT_NEW
                .byte   SOUND_EFFECT_LOAD, 5, 1, 0
                .byte   SOUND_MUSIC_LOAD, 6, 2, LT_NEW
                .byte   SOUND_STREAM_DATA, 6, 2, LT_OLD
                .byte   SOUND_MOD_LOAD, 6, 2, LT_NEW
LT_SIZE         = * - lt_tab
        .assert SOP_TUNE_LOAD = SOUND_TUNE_LOAD && SOP_MOD_LOAD = SOUND_MOD_LOAD, error, "lt_tab: os.inc's SOP_"

; SND_INFO's protocol registers, in SNI_FWVER on's order, a byte each.
inf_regs:       .byte   DP_FWVER, DP_FWVER + 1, DP_FWBUILD, DP_FWBUILD + 1, DP_MEMSIZE, DP_MEMSIZE + 1
                .byte   DP_FEATURES + 2, DP_FEATURES + 3
INF_REGS        = * - inf_regs
        .assert SNI_FWBUILD = SNI_FWVER + 2 && SNI_MEMSIZE = SNI_FWVER + 4, error, "inf_regs"
        .assert SNI_FEATURES = SNI_FWVER + 6 && SNI_FEATURES2 = SNI_FWVER + 7, error, "inf_regs"
        .assert SNI_SIZE >= SNI_CLASS + INFO_N && SNL_SIZE = SNL_RESULT + LOAD_RES, error, "SNI_CLASS, SNL_RESULT"

; The card's statuses and D1's errors for them (sn_cerr): anything else, a time-out among them, is E_IO.
cerr_card:      .byte   DP_E_UNKNOWN, DP_E_PARAM, DP_E_HANDLE, DP_E_MEMORY, DP_E_BUSY, DP_E_DATA, DP_E_STATE
                .byte   DP_E_LENGTH, DP_E_RANGE, SOUND_E_KIND
CERR_N          = * - cerr_card
cerr_os:        .word   E_UNSUPP, E_BADARG, E_NOTFOUND, E_NOMEM, E_BUSY, E_BADARG, E_BADARG
                .word   E_BADARG, E_BADARG, E_BADARG
                .word   E_IO

s_sound:        .byte   "sound: ", 0
s_none:         .byte   "; no sound, not even the bell", $0D, $0A, 0
s_nocard:       .byte   "the boot record names no sound card", 0
s_rev:          .byte   "the card is earlier than revision 3, the one OODOS drives", 0
s_gone:         .byte   "the card isn't the one the boot record names", 0
s_notready:     .byte   "the card's firmware isn't up", 0
s_failed:       .byte   "the card refused the kernel's start", 0

        .segment "FARBSS": far          ; (2.18, oodos issue 307)
sn_lb:          .res    4              ; sn_mchk: the memory's last byte

        .segment "FARCODE"              ;   bank 2's: run from bank 1 by JSL

; sn_mchk: SND_LOAD's memory, sn_left bytes (1 on) from sn_at, its end at most $F00000: every page the holder's own
; (mem.s's mem_mine, by oscall.s's ap_mml), else carry set and A E_BADARG; then its pages named until snd_load ends
; (mem_pin, slot MP_SND, by ap_mpn; snd_load's mem_unpin lets them go). A16 XY16, by JSL; A, X and Y changed.
sn_mchk:
        .a16
        .i16
        lda     sn_left                ; its last byte: sn_at + sn_left - 1, into sn_lb
        sec
        sbc     #1
        sta     f:sn_lb
        lda     sn_left + 2
        sbc     #0
        sta     f:sn_lb + 2
        lda     f:sn_lb
        clc
        adc     sn_at
        sta     f:sn_lb
        lda     f:sn_lb + 2
        adc     sn_at + 2
        sta     f:sn_lb + 2
        lda     f:sn_lb + 1            ; pages sn_at / 256 to sn_lb / 256
        tay
        lda     sn_at + 1
        tax
        A8
        lda     sn_owner               ; (the caller: dv_mine found it the card's holder)
        jsl     ap_mml
        A16
        bcs     @bad
        lda     f:sn_lb + 1
        tay
        lda     sn_at + 1
        ldx     #MP_SND
        jsl     ap_mpn
        clc
        rtl
@bad:   lda     #E_BADARG
        sec
        rtl

; --- (OODOS 2.18, oodos issue 285) SND_FLOAD that returns at once: its call's end, the hold-back, the loader -------

; sn_go: (sn_load, for SLF_NOWAIT, the load's REPLY taken: its transfer open) the load given to its loader (sn_mk):
; a new object's slot taken now (the load may end after other calls), the load's own record filled (sn_bg*), the
; loader named (sn_bgrec) and the load moving (sn_bg); SNL_LENGTH the bytes it will load. Carry clear, A the object.
; A8 XY16 in, by JSL; A16 out; A, X and Y changed.
sn_go:
        .a8
        .i16
        lda     sn_fl
        and     #LT_NEW
        beq     :+
        ldx     sn_slot
        lda     #1
        sta     sh_used,x
:       A16
        lda     sn_h
        sta     sn_bgh
        A8
        lda     sn_fl
        and     #LT_OLD
        A16
        beq     :+
        lda     dp_cmd + DP_CR_ARGS    ; STREAM_DATA's stream, as the caller gave it
        sta     sn_bgh
:       lda     sn_slot
        sta     sn_bgslot
        lda     sn_op
        and     #$00FF
        sta     sn_bgop
        lda     sn_fl
        and     #$00FF
        sta     sn_bgfl
        lda     fl_fh
        sta     sn_bgfh
        lda     sn_total
        sta     sn_bgtot
        lda     sn_total + 2
        sta     sn_bgtot + 2
        lda     fl_pos                 ; (fl_length's: the file's position)
        sta     sn_bgpos
        lda     fl_pos + 2
        sta     sn_bgpos + 2
        ldx     K_CUR
        lda     a:PR_LEAD,x
        sta     sn_bglead
        stz     sn_bgx
        stz     fl_stop
        lda     sn_mk
        sta     sn_bgrec
        lda     #$0080
        sta     sn_bg
        ldy     #SNL_LENGTH            ; the bytes it will load
        lda     sn_total
        sta     [sn_p],y
        iny
        iny
        lda     sn_total + 2
        sta     [sn_p],y
        lda     sn_h
        clc
        rtl

; sn_bgchk: (w_snd, under the card's lock, before the call) X the function's number (0-6), A and Y the caller's:
; while the loader's load moves, a call of its program that would meet it. Carry clear: made now. Carry set: A
; $FFFF, X the loader's record to wait on (the call made again after its end); or A an error (E_BUSY: SND_FLOAD with
; SLF_NOWAIT). SND_CLOSE asks the loader to stop (fl_stop) before it waits. Another program's call is made now: it
; names none of the holder's objects (its commands are those that read the card's state) and its loads are refused.
; A16 XY16, by JSL; A, X and Y changed.
sn_bgchk:
        .a16
        .i16
        sta     sn_a
        sty     sn_y
        lda     sn_bg
        and     #$0080
        beq     @go
        phx
        ldx     K_CUR
        lda     a:PR_LEAD,x
        plx
        cmp     sn_bglead
        bne     @go
        txa
        cmp     #SND_CLOSE & $FF
        beq     @close
        cmp     #SND_LOAD & $FF
        beq     @wait
        cmp     #SND_FREE & $FF
        beq     @free
        cmp     #SND_CMD & $FF
        beq     @cmd
        cmp     #SND_FLOAD & $FF
        beq     @fload
@go:    clc
        rtl
@close: lda     #$0080
        sta     fl_stop
        bra     @wait
@free:  lda     sn_bgh
        beq     @go
        cmp     sn_a
        bne     @go
@wait:  ldx     sn_bgrec
        lda     #$FFFF
        sec
        rtl
@fload: jsr     @blk
        lda     [sn_p]
        cmp     #SNL_SIZE
        bcc     @wait                  ; (refused by the call, once it is made)
        ldy     #SNL_FLAGS
        lda     [sn_p],y
        and     #SLF_NOWAIT
        beq     @wait
        lda     #E_BUSY
        sec
        rtl
@cmd:   jsr     @blk
        lda     [sn_p]
        cmp     #SNC_SIZE
        bcc     @go                    ; (refused by the call)
        ldy     #SNC_OP
        lda     [sn_p],y
        cmp     #SOP_PLAY              ; an effect played while a sample loads: its sample may be the one
        bne     :+
        lda     sn_bgop
        cmp     #SOP_SAMPLE_LOAD
        beq     @wait
:       lda     sn_bgh
        beq     @no
        ldy     #SNC_ARGLEN
        lda     [sn_p],y
        cmp     #2
        bcc     @no
        sta     sn_n
        ldy     #SNC_ARGS              ; its arguments: +0-1 the object?
        lda     [sn_p],y
        sta     sn_q
        iny
        iny
        lda     [sn_p],y
        and     #$00FF
        sta     sn_q + 2
        lda     [sn_q]
        cmp     sn_bgh
        beq     @yes
        ldy     #SNC_OP                ; STREAM_NEXT's +2-3 too
        lda     [sn_p],y
        cmp     #SOP_STREAM_NEXT
        bne     @no
        lda     sn_n
        cmp     #4
        bcc     @no
        ldy     #2
        lda     [sn_q],y
        cmp     sn_bgh
        beq     @yes
@no:    clc
        rtl
@yes:   ldx     sn_bgrec
        lda     #$FFFF
        sec
        rtl
@blk:   lda     sn_a                   ; sn_p: the caller's block
        sta     sn_p
        lda     sn_y
        and     #$00FF
        sta     sn_p + 2
        rts

; sn_fclose: (fs.s's fs_h, for FS_CLOSE: A the handle) while the loader's load moves, a close of its file by its
; program waits for its end (asleep on the loader's record; the call made again then: oscall.s's os_wait), so the
; handle isn't another file's by the next open while the load reads it. Else back, A and X kept. A16 XY16, by JSL.
sn_fclose:
        .a16
        .i16
        pha
        lda     sn_bg
        and     #$0080
        beq     @no
        lda     1,s
        cmp     sn_bgfh
        bne     @no
        phx
        ldx     K_CUR
        lda     a:PR_LEAD,x
        plx
        cmp     sn_bglead
        bne     @no
        pla
        lda     sn_bgrec
        jml     os_wait
@no:    pla
        rtl

; sn_bgrun: the loader (thread.s's th_kmake; oscall.s's prog_start enters it, the kernel lock held, on its kernel
; stack): the FLOAD lock taken; if it isn't the loader sn_go named (its call failed after making it), it ends. Else
; the load's bytes fed (fload.s's fl_feed in fl_bg's mode, at the load's own place, from sn_bg*), the FLOAD lock
; dropped, the card's taken (sn_take), and the load's XFERDONE taken (kept by sn_keep, or waited for). A failure (the
; feed's error, or the card's refusal as OODOS's error) frees a new object (sn_unmake, its slot). Unless it was
; stopped (fl_stop, or its program's end), its end given to the holder's input queue, if it listens: SEV_LOADED, its
; status the error, +0-1 the object, +2-5 the bytes XFERDONE says moved, +6-7 its first two results. Then the load
; no longer moving (sn_bg, sn_bgrec 0), the card's lock dropped, and the loader's end (th_exit2: th_end wakes any call
; of its program asleep on its record). A16 XY16; never back.
sn_bgrun:
        .a16
        .i16
        jsl     sn_l_flt
        lda     sn_bgrec
        cmp     K_CUR
        beq     :+
        jsl     sn_l_fld
        jmp     @exit
:       lda     sn_bgfh
        sta     fl_fh
        lda     sn_bgtot
        sta     fl_left
        lda     sn_bgtot + 2
        sta     fl_left + 2
        lda     sn_bgpos
        sta     fl_at
        lda     sn_bgpos + 2
        sta     fl_at + 2
        lda     #<DMA_B2
        sta     fl_reg
        lda     #$0080
        sta     fl_bg
        A8
        lda     #DMA_CH2
        sta     fl_ch
        lda     sn_wide
        ora     #DMA_MOD_SOUND
        sta     fl_card
        A16
        jsl     sn_l_use               ; (dpb the card's, for fl_feed)
        jsl     ap_flf                 ; (oscall.s's: fload.s's fl_feed)
        bcs     :+
        lda     #0
:       sta     sn_bgerr
        stz     fl_bg
        jsl     sn_l_fld               ; the FLOAD lock dropped, then the card's taken: the locks' order
        jsl     sn_l_take
        A8
        bit     sn_bgx
        bmi     @kept
        lda     #DP_EV_XFERDONE
        jsl     sn_l_wait              ; (dp_stat: its status, or DP_TIMEOUT)
        lda     dp_stat                ; (R311-1) none in time: kept meanwhile, after all?
        cmp     #DP_TIMEOUT
        bne     :+
        bit     sn_bgx
        bmi     @kept
:       ldx     #DP_ER_HDR + 8 - 1
:       lda     dp_ev,x
        sta     sn_bgev,x
        dex
        bpl     :-
        lda     dp_stat
        cmp     #DP_TIMEOUT
        bne     @st
        stz     sn_bgev + DP_ER_LEN    ; (none came: no bytes said)
        bra     @st
@kept:  lda     sn_bgev + DP_ER_STATUS
        sta     dp_stat
@st:    A16
        lda     sn_bgerr
        bne     @fail
        A8
        lda     dp_stat
        A16
        beq     @ev
        jsl     sn_l_cerr              ; the card's refusal (E_DATA, E_ABORTED), or none in time: OODOS's error
        sta     sn_bgerr
@fail:  A8
        lda     sn_bgfl
        sta     sn_fl
        A16
        lda     sn_bgh
        sta     sn_h
        A8
        lda     sn_bgfl
        and     #LT_NEW
        beq     @ev
        jsl     sn_l_unmk              ; the new object freed, whatever the card says, and its slot
        ldx     sn_bgslot
        stz     sh_used,x
@ev:    A8
        bit     fl_stop                ; stopped (SND_CLOSE, the program's end): no event
        bmi     @end
        A16
        ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        A8
        bne     @end
        bit     sn_lis
        bpl     @end
        ldx     #0                     ; the payload past XFERDONE's, 0
        lda     sn_bgev + DP_ER_LEN
        cmp     #8
        bcc     :+
        lda     #8
:       tax
:       cpx     #8
        bcs     :+
        stz     sn_bgev + DP_ER_DATA,x
        inx
        bra     :-
:       ldx     #5                     ; its +0-5 (the bytes moved, the first two results) to +2-7
:       lda     sn_bgev + DP_ER_DATA,x
        sta     sn_bgev + DP_ER_DATA + 2,x
        dex
        bpl     :-
        lda     sn_bgh
        sta     sn_bgev + DP_ER_DATA
        lda     sn_bgh + 1
        sta     sn_bgev + DP_ER_DATA + 1
        lda     #SEV_LOADED
        sta     sn_bgev + DP_ER_KIND
        lda     #8
        sta     sn_bgev + DP_ER_LEN
        stz     sn_bgev + DP_ER_TAG
        lda     sn_bgerr
        sta     sn_bgev + DP_ER_STATUS
        jsl     ap_msr                 ; its time: the kernel's clock now
        stx     sn_when
        sty     sn_when + 2
        jsl     sn_l_isnd
@end:   A16
        stz     sn_bg
        stz     sn_bgrec
        stz     sn_bgx
        jsl     sn_l_give
@exit:  A16
        ldx     K_CUR
        lda     #0
        jml     th_exit2
