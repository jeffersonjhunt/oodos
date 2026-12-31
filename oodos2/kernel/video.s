; video.s: the video card's class driver (stage S12b, hw/future/s12b-video.md): the kernel's own start of the card
; at boot, and group $10, video, the calls a program makes (os.inc's VID_).
;
; The card is the OO-2's video card on the device protocol (oo-2's hw/design.md, "The device protocol" and "Video"):
; commands into its ring, each with the kernel's one tag, and their REPLYs read back by polling, one at a time (the
; kernel waits for each reply before it sends the next: single-tasking, D8, and no driver of an interrupt's sends to
; this card). The ring's code is dp.s's (S12c moved it there, for the sound card's driver too). Card memory is named
; by handles the kernel chooses: its own (K_H_ below) and the programs' surfaces, VID_SURF_FIRST up, one owner each.
;
; The start (S2's P3, done here: the kernel starts the card from FREEALL with its own font): the card found from the
; boot record's card table and checked on the bus, READY, CTRL's RESET (the rings emptied, the registers cleared),
; READY again, FREEALL (whatever the ROM left in card memory freed: its palette, font and text), then the console's
; palette (16 colours, held through the aperture), its font (carried in BOOT.BIN: OO Term 8x16 from OODOS 2.8, or
; the ROM's IBM VGA 8x16, as the Makefile's CONSOLE_FONT chooses; font:, below), copied in through the aperture and
; let go, and its text surface (80 x 30 cells, held through the aperture: console.s writes it), then the registers:
; layer 0 that text over that font, the display on.
;
; The display (VID_OPEN) is exclusive: one program at a time holds it, its process ID in vd_owner. While it does,
; the console is COM1's alone (console.s's sc_on clear), the program has a palette of its own (a copy of the
; console's at the open) and a sprite table, both the kernel's handles, held through the aperture, and the layers,
; the sprites and the border are the program's to set. VID_CLOSE, or the program's end however it ends (vid_end,
; from dev.s's dev_end, in oscall.s's prog_end: OS_EXIT, RTL, Break, BRK or COP), puts the console's screen back: its registers, its
; palette, its text where it was; the program's surfaces are unmapped then, and freed at its end.
;
; (P6c: hw/future/p6.md, section 5) The video card's lock (vd_lk, a sleep lock, WQ_VIDEO) round every command and
; its reply: every call of the group is made under it (w_vid, taking it interruptibly at the call's top: VID_INFO's
; too, which any program may make), and a program's end (vid_end) takes it too. It covers the card's ring and this
; file's globals while a command's reply is slept for (dp.s's dp_wait, on the card's event interrupt: vd_irq, the
; handler on the card's ID, 9 on the kit, asks for nothing else). VID_OPEN's and VID_CLOSE's handover of the screen
; (sc_on) is made under the console lock too (the order: this lock, then the console's), so it falls between two of
; the console's lines.
;
; (2.12, oodos issue 92; the plan: the oocs wiki's "oodos-terminals", V2) Screen modes: the card lists its own (oo-2's
; hw/design.md, "Screen modes": SCREEN, MODES, and MODEINFO's entry MODESEL names), and nothing here assumes a size:
; the console's comes from its mode's entry (vid_init), a program reads the list (VID_MODE), opens the display in any
; mode of it (VID_OPEN's A) and changes mode while it holds it (VID_SCREEN); the console's own mode (vd_t0, the card's
; entry 0 at boot; (oodos issue 121) CON_SCREEN, the shell's MODE, changes it) comes back with its registers (con_regs)
; when the display is given back.
;
; S12e (hw/future/s12e-loads-events.md): VID_FLOAD, a surface's bytes from a file the program has open, by the
; protocol's MEM_WRITE and DMA channel 1 (the card's from reset, D5), a piece at a time through the kernel's buffer
; (fload.s), so a surface larger than the program's memory loads without its being staged.

        .include "kernel.inc"

K_H_PAL         = $0040                ; the kernel's handles: the console's palette,
K_H_FONT        = FNT_BUILTIN          ;   its font (2.9: font.s's entry 0, the built-in),
                                       ;   its text surface (kernel.inc's K_H_TEXT, $0042, with (2.10) the
                                       ;   scrollback's K_H_HIST, K_H_VIEW and K_H_BAR, $0045-$0047),
K_H_UPAL        = $0043                ;   the display's palette while a program holds it,
K_H_USPR        = $0044                ;   and its sprite table
K_PAL_SIZE        = 512                  ; 256 entries of 2 bytes
K_SPR_SIZE        = 512                  ; 64 entries of 8 bytes
K_FONT_SIZE       = 4096                 ; 256 characters of 16 bytes
VCTRL_DISPLAY   = $01                  ; CTRL: the display on,
VCTRL_L0        = $02                  ;   layer 0,
VCTRL_L1        = $04                  ;   layer 1,
VCTRL_SPRITES   = $08                  ;   the sprites

; Long branches and an early return, past by address (*+n), so that they leave the labels alone: the unnamed ones
; (:+, :-) and the cheap locals' scope (@).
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
.macro RETCS                           ; back (RTS) if carry is set: a check's error in A
        bcc     *+3
        rts
.endmacro

        .zeropage
vb:             .res    3              ; the video card's block
vd_p:           .res    4              ; the caller's block (+3 kept 0)
vd_q:           .res    4              ; a buffer the block names (+3 kept 0)
vd_ap:          .res    4              ; into the aperture (+3 kept 0)

        .bss
vd_up:          .res    1              ; bit 7: the card is up (vid_init's start went through)
vd_owner:       .res    1              ; the process ID holding the display, 0 none
vd_scr:         .res    1              ; sc_on as it was when the display was taken
vd_pfg:         .res    2              ; (2.13, oodos issue 95) the holder's terminal's foreground before VID_OPEN made
                                       ;   the holder it
vd_ht:          .res    2              ; (2.13, oodos issue 158) the holder's terminal x 2 (k_fg's, tr_sh's index)
vd_pal:         .res    3              ; the console's palette, at its aperture address
vd_upal:        .res    3              ; the display's palette while a program holds it
vd_uspr:        .res    3              ;   and its sprite table
vd_me:          .res    1              ; vid_end's: the ended program's ID
vd_a:           .res    2              ; a call's A and Y, as the caller gave them (vd_enter)
vd_y:           .res    2
vd_cnt:         .res    2              ; vd_range's: the entries there are
vd_off:         .res    2              ;   the first entry's offset; VID_LAYER's: the layer's registers' base
vd_slot:        .res    2              ; a surface's slot, 0-VID_SURFACES-1
vd_n:           .res    2              ; a count
vd_w:           .res    2              ; a word
vs_own:         .res    VID_SURFACES   ; each surface's owner, 0 free
vd_buf:         .res    VMB_SIZE       ; VID_INFO's and (2.12) VID_MODE's answer, before it is copied out
        .assert VMB_SIZE >= VIN_SIZE, error, "vd_buf: the larger answer's room"
vd_nm:          .res    2              ; (2.12) the card's list of screen modes: its entries (1 without the list),
vd_t0:          .res    2              ;   the console's mode (terminal 0's: entry 0 at boot, CON_SCREEN's after),
vd_cur:         .res    2              ;   the mode shown now (the console's, or the holder's),
vd_om:          .res    2              ;   VID_OPEN's, checked
vd_sw:          .res    2              ;   and the console's mode's width and height in pixels (term.s's te_size)
vd_sh:          .res    2
vd_tot:         .res    4              ; (S12e) VID_FLOAD's bytes; (2.14) VID_WRITE's and VID_READ's, still to move
vd_rw:          .res    2              ; (2.14) VID_WRITE's or VID_READ's command: RECT_WRITE or RECT_READ
vd_lk:          .res    2              ; (P6c) the card's lock (SL_OWN): a sleep lock, WQ_VIDEO
vd_lkn:         .res    2              ;   (SL_N)
        .assert vd_lkn = vd_lk + SL_N && SL_SIZE = 4, error, "vd_lk: a sleep lock's layout"
vd_x:           .res    2              ; (P6c) the card's block's offset from IO_BASE, for its handler
vd_irec:        .res    IH_REC         ;   and the handler's record, for irq_register
vd_hw:          .res    VD_HW_SIZE     ; (2.13, oodos issues 125 and 140) the card's text cursor's registers (CURCTL to
                                       ;   CURCOL) and its mouse pointer's (PTRCTL to PTRIMG) as the terminal last set
                                       ;   them (term.s's h_set), for con_regs to put back when the display comes back

        .code
        .a8
        .i16

; --- the start ------------------------------------------------------------------------------------------------------
; vid_init: the video card started by the kernel, the console's screen up on it (sc_on), or a line on COM1 saying why
; not (the console is then COM1's alone). A, X and Y changed.
vid_init:
        jsr     fnt_init               ; (2.9) the font manager's table: the built-in font the console's
        stz     sc_on
        stz     vd_up
        stz     vd_owner
        ;  The video card: the record's entry for a protocol card of the video class.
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
        cmp     #DP_CLASS_VIDEO
        beq     @found
@next:  A16
        txa
        clc
        adc     #RC_SIZE
        tax
        A8
        iny
        bra     @find
@found: ;  On the bus, as the record says: its ID byte, DP_MAGIC and its class (the record is advice).
        lda     kr_cards + RC_MODULE,x
        asl     a
        asl     a
        asl     a
        asl     a
        sta     vb + 1
        stz     vb
        lda     #^IO_BASE
        sta     vb + 2
        lda     kr_cards + RC_ID,x
        ldy     #IO_ID
        cmp     [vb],y
        bne     @gone
        ldy     #DP_MAGIC
        lda     [vb],y
        cmp     #<DP_MAGIC_V
        bne     @gone
        iny
        lda     [vb],y
        cmp     #>DP_MAGIC_V
        bne     @gone
        ldy     #DP_CLASS
        lda     [vb],y
        cmp     #DP_CLASS_VIDEO
        beq     :+
@gone:  ldx     #.loword(s_gone)
        jmp     @say
:       jsr     vd_ready
        bcc     :+
@nrdy:  ldx     #.loword(s_notready)
        jmp     @say
:       ;  The rings and the registers afresh (card memory and its handles kept), then READY again.
        ldy     #DP_CTRL
        lda     #DP_CTRL_RESET
        sta     [vb],y
        jsr     vd_ready
        bcs     @nrdy
        ;  FREEALL: what the ROM left in card memory, gone.
        lda     #DP_FREEALL
        ldx     #0
        jsr     dp_hdr
        jsr     vd_do
        LCS     @fail
        ;  The console's palette, held through the aperture, its first 16 entries the PC's text colours, (2.10) the
        ;  next 16 the scrollback's bar's.
        ldx     #K_H_PAL
        ldy     #K_PAL_SIZE
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        jsr     vd_alloc
        LCS     @fail
        ldx     #K_H_PAL
        jsr     vd_host
        LCS     @fail
        ldx     #2
:       lda     vd_ap,x
        sta     vd_pal,x
        dex
        bpl     :-
        ldy     #0
:       tyx                            ; ((2.14) FARRO's, by X)
        lda     f:palette,x
        sta     [vd_ap],y
        iny
        cpy     #K_CONPAL_BYTES        ; (2.10) and the scrollback's bar's slice
        bcc     :-
        ;  The font, copied in through the aperture, then let go of: the display reads it by its handle.
        ldx     #K_H_FONT
        ldy     #K_FONT_SIZE
        lda     #DP_MA_MAPPABLE
        jsr     vd_alloc
        LCS     @fail
        ldx     #K_H_FONT
        jsr     vd_host
        LCS     @fail
        ldy     #0
:       tyx                            ; ((2.14) FARRO's, by X)
        lda     f:font,x
        sta     [vd_ap],y
        iny
        cpy     #K_FONT_SIZE
        bcc     :-
        lda     #DP_MEM_UNMAP
        ldx     #K_H_FONT
        jsr     vd_hcmd
        LCS     @fail
        ;  (2.12, oodos issue 92) The card's list of modes: the console's, entry 0 (the card's from reset), its size
        ;  read from its entry; the console's columns and rows that size in the built-in font's 8 x 16 cells, at most
        ;  what the console keeps (TZ_COLS, TZ_ROWS).
        A16
        ldy     #VIDEO_MODES - VIDEO
        lda     [vb],y
        bne     :+
        inc     a                      ; (a card without the list: one mode, vd_entry's mi0)
:       sta     vd_nm
        stz     vd_t0
        stz     vd_cur
        ldx     vd_t0
        jsr     vd_entry
        A16
        lda     vd_buf + VMB_WIDTH
        sta     vd_sw
        lsr     a
        lsr     a
        lsr     a
        cmp     #TZ_COLS + 1
        bcc     :+
        lda     #TZ_COLS
:       sta     sc_ncol
        asl     a
        sta     sc_pitch
        lda     vd_buf + VMB_HEIGHT
        sta     vd_sh
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        cmp     #TZ_ROWS + 1
        bcc     :+
        lda     #TZ_ROWS
:       sta     sc_nrow
        ;  The text surface, held through the aperture: console.s writes its cells there. (2.12) An I8 surface (a byte
        ;  a pixel) a row of cells wide, so that the card's COPY moves its rows to the scrollback's, of another width.
        lda     #K_H_TEXT
        sta     dp_cmd + DP_CR_ARGS    ; +0-1 the handle,
        lda     sc_pitch
        sta     dp_cmd + DP_CR_ARGS + 2 ; +2-3 the width,
        lda     sc_nrow
        sta     dp_cmd + DP_CR_ARGS + 4 ; +4-5 the height,
        lda     #VIDEO_FMT_I8 | (DP_MA_MAPPABLE << 8)
        sta     dp_cmd + DP_CR_ARGS + 6 ; +6 the format, +7 the flags
        lda     #8                     ;   and the font's cell, the built-in's
        sta     sc_cw
        lda     #16
        sta     sc_ch
        A8
        lda     #VIDEO_SURF_ALLOC
        ldx     #8
        jsr     dp_hdr
        jsr     vd_do
        LCS     @fail
        ldx     #K_H_TEXT
        jsr     vd_host
        LCS     @fail
        ldx     #2
:       lda     vd_ap,x
        sta     sc_cells,x
        dex
        bpl     :-
        jsr     scr_clear              ; ((2.11) the scrollback's handles are TERM.BIN's to make: term.s's sb_init)
        jsr     con_regs               ; shown: layer 0 the text over the font, the display on
        lda     #$80
        sta     vd_up
        sta     sc_on
        jmp     vd_hreg                ; (P6c)
@fail:  ldx     #.loword(s_failed)
@say:   ;  X: why not, on COM1.
        phx
        ldx     #.loword(s_video)
        jsr     k_putf
        plx
        jsr     k_putf
        ldx     #.loword(s_alone)
        jmp     k_putf

; con_regs: the console's screen on the card's registers: (2.12) its mode, its palette, the border black, layer 0 the
; console's text over its font, scrolled to the console's top row (sc_top), layer 1 and the sprites off and naming
; nothing, (2.13) the card's text cursor and mouse pointer as the terminal last set them (vd_hw: all 0, hidden, until
; it sets them, and on a card without them, whose reserved registers drop the writes), then CTRL last: the display and
; layer 0 on. A, X and Y changed.
con_regs:
        A16
        lda     vd_t0
        jsr     vd_setscr
        A8
        ldx     #0
:       A16                            ; (TAY moves all 16 bits: the offset's high byte 0)
        lda     f:regs,x               ; an offset, then its value
        and     #$00FF
        tay
        A8
        lda     f:regs + 1,x
        sta     [vb],y
        inx
        inx
        cpx     #REGS_SIZE
        bcc     :-
        A16
        lda     fn_conh                ; (2.9) layer 0's font: the console's (FNT_CONSOLE), regs' K_H_FONT till now
        ldy     #VIDEO_L0_TILE - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
        lda     sc_th                  ; (2.12) its text surface, its cell and its size (console.s's sc_)
        ldy     #VIDEO_L0_MAP - VIDEO
        sta     [vb],y
        A8
        ldx     #0
        ldy     #VIDEO_L0_CELLW - VIDEO
:       lda     sc_cw,x
        sta     [vb],y
        iny
        inx
        inx
        cpx     #8
        bcc     :-
        .assert sc_ch = sc_cw + 2 && sc_ncol = sc_cw + 4 && sc_nrow = sc_cw + 6, error, "con_regs: the layer's order"
        A16
        lda     sc_top
        and     #$00FF
        ldx     sc_ch                  ; (2.12) a row is sc_ch lines
        jsr     sc_mul
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
        A8
        ldx     #0                     ; (2.13) the cursor's and the pointer's, each register's low byte first
:       A16
        lda     f:hw_regs,x
        and     #$00FF
        tay
        A8
        lda     vd_hw,x
        sta     [vb],y
        inx
        cpx     #VD_HW_SIZE
        bcc     :-
        ldy     #VIDEO_CTRL - VIDEO
        lda     #VIDEO_ON_L0
        sta     [vb],y
        bit     term_up                ; ((2.14, oodos issue 96) layer 1 the shown terminal's sixel image, if any)
        bpl     :+
        ldx     #TC_L1
        jsl     TERM_BASE + OFH_ENTRY + TE_C1
:       rts

; --- (2.12, oodos issue 92) the card's list of modes -------------------------------------------------------------------
; vd_entry: entry X (16 bits, below vd_nm) of the card's list into vd_buf + VMB_WIDTH, its VIDEO_MI_SIZE bytes: MODESEL
; written, then MODEINFO read. A card without the list (MODES 0) has one mode, the spec's (mi0). A8 XY16 out; A, X
; and Y changed.
vd_entry:
        A16
        ldy     #VIDEO_MODES - VIDEO
        lda     [vb],y
        beq     @none
        txa
        ldy     #VIDEO_MODESEL - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
        A8
        ldx     #0
        ldy     #VIDEO_MODEINFO - VIDEO
:       lda     [vb],y
        sta     vd_buf + VMB_WIDTH,x
        iny
        inx
        cpx     #VIDEO_MI_SIZE
        bcc     :-
        rts
@none:  A8
        ldx     #0
:       lda     f:mi0,x
        sta     vd_buf + VMB_WIDTH,x
        inx
        cpx     #VIDEO_MI_SIZE
        bcc     :-
        rts

; vd_mof: A (16 bits) a mode as a caller gives it: VSM_CURRENT, the one shown now (vd_cur), or an index below vd_nm.
; Carry clear and A the index; else carry set and A E_BADARG. A16 XY16; X and Y kept.
vd_mof:
        .a16
        .i16
        cmp     #VSM_CURRENT
        bne     :+
        lda     vd_cur
        clc
        rts
:       cmp     vd_nm
        bcc     :+
        lda     #E_BADARG
:       rts

; vd_setscr: the screen mode A (16 bits, an index of the list) written to SCREEN, shown from the next vertical blank,
; and vd_cur. A16 XY16; Y changed.
vd_setscr:
        .a16
        .i16
        sta     vd_cur
        ldy     #VIDEO_SCREEN - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
        rts

; --- the card's memory -----------------------------------------------------------------------------------------------
; vd_alloc: MEM_ALLOC of handle X, Y bytes, flags A (DP_MA_). Carry set if it failed (dp_stat why). A, X, Y changed.
vd_alloc:
        pha
        A16
        stx     dp_cmd + DP_CR_ARGS
        sty     dp_cmd + DP_CR_ARGS + 2
        stz     dp_cmd + DP_CR_ARGS + 4
        A8
        pla
        sta     dp_cmd + DP_CR_ARGS + 6
        stz     dp_cmd + DP_CR_ARGS + 7
        lda     #DP_MEM_ALLOC
        ldx     #8
        jsr     dp_hdr
        jmp     vd_do

; vd_hcmd: the command A (MEM_FREE, MEM_UNMAP and the like) of handle X, its only argument. Carry set if it failed.
; A, X and Y changed.
vd_hcmd:
        stx     dp_cmd + DP_CR_ARGS    ; (X 16 bits: the handle's two bytes)
        ldx     #2
        jsr     dp_hdr
        jmp     vd_do

; vd_host: MEM_HOST of handle X: vd_ap its aperture address. Carry set if it failed. A, X and Y changed.
vd_host:
        lda     #DP_MEM_HOST
        jsr     vd_hcmd
        bcs     :+
        A16
        lda     dp_ev + DP_ER_DATA
        sta     vd_ap
        A8
        lda     dp_ev + DP_ER_DATA + 2
        sta     vd_ap + 2
        stz     vd_ap + 3
        clc
:       rts

; vd_do: the command in dp_cmd sent to the video card, and its reply waited for (dp.s's dp_do). Carry set: refused
; (dp_stat why). A, X and Y changed.
vd_do:
        jsr     vd_use
        jmp     dp_do

; vd_ready: the video card's READY waited for, 1 s at most (dp.s's). Carry set if it never came. A, X, Y changed.
vd_ready:
        jsr     vd_use
        jmp     dp_ready

; vd_use: the video card the protocol's card in use (dp.s's dpb), (P6c) its waits on WQ_DPV. A changed.
vd_use:
        lda     vb
        sta     dpb
        lda     vb + 1
        sta     dpb + 1
        lda     vb + 2
        sta     dpb + 2
        lda     #WQ_DPV
        sta     dp_wq
        rts

; vd_irq: (P6c) the card's handler (the dispatcher's JSL on its ID: A the ID, D k_idp, the data bank the kernel's,
; interrupts off). Its event interrupt is on only while dp_wait sleeps for a reply: turned off, the card's flag set
; (dp.s's dp_flg), the waiter woken (WQ_DPV). RTL.
vd_irq:
        .a8
        .i16
        ldx     vd_x
        lda     #0
        sta     f:IO_BASE + DP_IEN,x
        lda     #$80
        sta     dp_flg                 ; (+0: the video card's)
        lda     #WQ_DPV
        jsr     k_wakeq
        rtl

; vd_hreg: (P6c, vid_init's end) vd_irq on the card's ID, for dp_wait's sleeps (dp_ok): the card's event interrupt
; stays off but while one sleeps. A, X and Y changed.
vd_hreg:
        .a8
        .i16
        A16
        lda     vb
        sta     vd_x
        lda     #.loword(vd_irq)
        sta     vd_irec + IH_CODE
        lda     #^vd_irq               ; (the bank, and the 0 above it)
        sta     vd_irec + IH_CODE + 2
        lda     k_idp
        sta     vd_irec + IH_DP
        A8
        lda     #OS_BANK
        sta     vd_irec + IH_DBR
        lda     vb + 1                 ; the module: its ID
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        ldx     #.loword(vd_irec)
        jsr     irq_register
        bcs     :+                     ; (taken: its waits poll)
        lda     #$80
        sta     dp_ok
:       rts

; vd_lock: (P6c) the card's lock taken uninterruptibly (sched.s's k_sltake: a program's end). vd_unlock: dropped.
; Any widths; A, X, Y and the flags kept.
vd_lock:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #.loword(vd_lk)
        lda     #WQ_VIDEO
        jsr     k_sltake
        plx
        pla
        plp
        rts
vd_unlock:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #.loword(vd_lk)
        lda     #WQ_VIDEO
        jsr     k_sldrop
        plx
        pla
        plp
        rts

; cl_take, cl_drop: (P6c) the console lock (console.s's cl_own), taken uninterruptibly for the screen's handover
; (VID_OPEN's, vd_close's), under the card's lock. Any widths; A, X, Y and the flags kept.
cl_take:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #.loword(cl_own)
        lda     #WQ_CON
        jsr     k_sltake
        plx
        pla
        plp
        rts
cl_drop:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #.loword(cl_own)
        lda     #WQ_CON
        jsr     k_sldrop
        plx
        pla
        plp
        rts

; --- a program's end ------------------------------------------------------------------------------------------------
; vid_end: (dev.s's dev_end, from oscall.s's prog_end) program A has ended, however it ended: if it held the display, the console's screen
; back (vd_close); then every surface it made freed. A, X and Y changed.
vid_end:
        .a8
        .i16
        jsr     vd_lock                ; (P6c) the card's, uninterruptibly: its end can't be cut short
        sta     vd_me
        bit     vd_up
        bpl     @ret
        cmp     vd_owner
        bne     :+
        jsr     vd_close
:       ldx     #0
@each:  stx     vd_slot
        lda     vs_own,x
        cmp     vd_me
        bne     @next
        stz     vs_own,x
        A16
        txa
        clc
        adc     #VID_SURF_FIRST
        tax
        A8
        lda     #DP_MEM_FREE
        jsr     vd_hcmd                ; (a failure leaves nothing to do)
@next:  ldx     vd_slot
        inx
        cpx     #VID_SURFACES
        bcc     @each
        lda     vd_me                  ; (2.9) the fonts it had open closed
        jsr     fnt_end
@ret:   jmp     vd_unlock

; vd_close: the display given back: the console's registers (its palette, its text where it was, CTRL last), the
; holder's surfaces unmapped, the display's palette and sprite table freed, and the console's output on the screen
; again. (2.14.1, oodos issue 246) vd_owner is clear while con_regs runs, so that the terminal's CTRL write (TC_L1's
; x_ctl, which writes nothing while a program holds the display) is made; the holder is put back for the rest, which
; names it. A, X and Y changed.
vd_close:
        .a8
        .i16
        lda     vd_owner
        pha
        stz     vd_owner
        jsr     con_regs
        pla
        sta     vd_owner
        lda     #VIDEO_VSYNC           ; the console's registers taken (at the vertical blank) before anything the
        ldx     #0                     ;   display named is let go of
        jsr     dp_hdr
        jsr     vd_do
        jsr     cl_take                ; (P6c) the handover between the console's lines
        lda     vd_scr
        sta     sc_on
        jsr     cl_drop
        ldx     #0
@each:  stx     vd_slot
        lda     vs_own,x
        beq     @next
        cmp     vd_owner
        bne     @next
        A16
        txa
        clc
        adc     #VID_SURF_FIRST
        tax
        A8
        lda     #DP_MEM_UNMAP
        jsr     vd_hcmd                ; (a failure: it wasn't mapped, or is gone)
@next:  ldx     vd_slot
        inx
        cpx     #VID_SURFACES
        bcc     @each
        lda     #DP_MEM_FREE
        ldx     #K_H_UPAL
        jsr     vd_hcmd
        lda     #DP_MEM_FREE
        ldx     #K_H_USPR
        jsr     vd_hcmd
        ;  (2.13, oodos issue 95) The keys back to the foreground before the open, if the open took them and the holder
        ;  still has them: if it has ended, its terminal's shell, or OODOS's own.
        A16
        lda     vd_pfg
        beq     @fg
        stz     vd_pfg
        tay
        lda     vd_owner
        and     #$00FF
        jsr     k_rec
        txa
        ldx     vd_ht
        cmp     k_fg,x
        bne     @fg
        tyx
        jsr     k_live
        bcs     @give
        ldx     vd_ht                  ; ((2.13, oodos issue 158) the holder's terminal's shell)
        lda     tr_sh,x
        beq     @own
        tax
        jsr     k_live
        bcs     @give
@own:   ldx     #.loword(k_procs)
        lda     vd_ht
        lsr     a
        jsr     k_setft
        bra     @fg
@give:  jsr     k_setfg
@fg:    A8
        stz     vd_owner
        jmp     vt_unback              ; ((2.13, oodos issue 158) the terminal shown before, if the open changed it)

; --- (2.12, oodos issue 121) the console's mode ------------------------------------------------------------------------
; CON_SCREEN: (the console group's, interface 6, by w_cscr under the card's lock) A an index into the card's list, the
; console's mode (terminal 0's) from now; or VSM_CURRENT, only to ask. A the console's mode before. The terminal's size
; follows the mode and its font: the mode's width and height (vd_entry) divided by the font's cell, laid out afresh by
; TERM.BIN's TE_SIZE (under the console lock, after the card's, as fn_term takes them), the mode written to SCREEN
; after, unless a program holds the display: VID_CLOSE's con_regs writes it then. A report is due to the programs that
; asked (cz_note) if the size changed. E_NODEV with no video card; E_BADARG an index past the list; E_UNSUPP without
; TERM.BIN; E_NOMEM the card's memory refused the new size (nothing changed).
con_screen:
        .a16
        .i16
        jsr     vd_enter
        A8
        bit     vd_up
        bmi     :+
        jmp     vd_nocard
:       A16
        lda     vd_a
        cmp     #VSM_CURRENT
        bne     :+
        lda     vd_t0
        clc
        rts
:       cmp     vd_nm
        bcc     :+
        jmp     vd_badarg
:       A8
        bit     term_up
        A16
        bmi     :+
        lda     #E_UNSUPP
        sec
        rts
:       lda     vd_t0
        pha                            ; (the one before)
        lda     vd_sw                  ; (and its size, for a refusal)
        sta     vd_n
        lda     vd_sh
        sta     vd_w
        ldx     vd_a
        jsr     vd_entry
        A16
        lda     vd_buf + VMB_WIDTH
        sta     vd_sw
        lda     vd_buf + VMB_HEIGHT
        sta     vd_sh
        lda     fn_conh                ; the terminal's font and its cell, as they are
        sta     tz_font
        A8
        lda     sc_cw
        sta     tz_w
        lda     sc_ch
        sta     tz_h
        stz     tz_bad
        jsr     cl_take
        jsl     TERM_BASE + OFH_ENTRY + TE_SIZE
        jsr     cl_drop
        bit     tz_bad
        bpl     :+
        A16                            ; refused: the size as it was
        lda     vd_n
        sta     vd_sw
        lda     vd_w
        sta     vd_sh
        pla
        lda     #E_NOMEM
        sec
        rts
:       A16
        lda     vd_a
        sta     vd_t0
        A8
        lda     vd_owner
        bne     :+
        A16
        lda     vd_t0
        jsr     vd_setscr
        A8
:       bit     tz_bad
        bvc     :+
        jsr     cz_note                ; (the size changed)
:       A16
        pla
        clc
        rts

; w_cscr: (2.12) CON_SCREEN, the console group's (oscall.s's g_con), as a call of this group: through w_vid, under the
; card's lock, to vd_tab's entry past the group's own, con_screen.
w_cscr:
        .a16
        .i16
        jsr     k_oncom                ; (2.13, oodos issue 95) the main screen's: E_UNSUPP on COM1's terminal
        bcc     :+
        lda     #E_UNSUPP
        rts
:       ldx     #.loword(g_vid) + VID_OPS * 2
        jmp     w_vid

; --- group $10: the calls ------------------------------------------------------------------------------------------
; Each handler is entered as oscall.s's table calls it: A, X and Y 16 bits, A the caller's A and Y its Y, the
; kernel's D and data bank; back with carry clear and the result in A (and X), or carry set and the error in A. Each
; keeps the caller's A and Y first (vd_enter), for the checks to read.

; VID_INFO: A/Y the caller's block, VIN_LEN its room (2 at least). Filled with as much as fits. A 0. The only call
; that answers with no card: its flags 0.
vid_info:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_block
        lda     [vd_p]
        cmp     #2
        bcs     :+
        jmp     vd_badarg
:       cmp     #VIN_SIZE
        bcc     :+
        lda     #VIN_SIZE
:       sta     vd_n
        ldx     #VIN_SIZE - 2
:       stz     vd_buf,x
        dex
        dex
        bpl     :-
        lda     vd_n
        sta     vd_buf + VIN_LEN
        A8
        bit     vd_up
        bmi     :+
        jmp     @copy
:       lda     vd_owner
        beq     :+
        lda     #VIF_CARD | VIF_OPEN
        bra     :++
:       lda     #VIF_CARD
:       sta     vd_buf + VIN_FLAGS
        lda     vd_owner
        sta     vd_buf + VIN_OWNER
        ldy     #DP_FWVER
        lda     [vb],y
        sta     vd_buf + VIN_FWVER
        iny
        lda     [vb],y
        sta     vd_buf + VIN_FWVER + 1
        ldy     #DP_MEMSIZE
        lda     [vb],y
        sta     vd_buf + VIN_MEMSIZE
        iny
        lda     [vb],y
        sta     vd_buf + VIN_MEMSIZE + 1
        ldy     #DP_FEATURES
        lda     [vb],y
        sta     vd_buf + VIN_FEATURES
        ldy     #DP_FEATURES + 2
        lda     [vb],y
        sta     vd_buf + VIN_FEATURES + 1
        A16
        lda     #.loword(VIDEO_APERTURE)
        sta     vd_buf + VIN_APERTURE
        lda     #^VIDEO_APERTURE
        sta     vd_buf + VIN_APERTURE + 2
        lda     #.loword(VIDEO_APERTURE_SIZE)
        sta     vd_buf + VIN_APSIZE
        lda     #.hiword(VIDEO_APERTURE_SIZE)
        sta     vd_buf + VIN_APSIZE + 2
        A8
        lda     #DP_MEM_INFO           ; the card's free memory: its reply's +4-7
        ldx     #0
        jsr     dp_hdr
        jsr     vd_do
        bcs     @copy
        A16
        lda     dp_ev + DP_ER_DATA + 4
        sta     vd_buf + VIN_FREE
        lda     dp_ev + DP_ER_DATA + 6
        sta     vd_buf + VIN_FREE + 2
        A8
@copy:  ; (on into vd_out)
; vd_out: (VID_INFO's, VID_MODE's) vd_buf's first vd_n bytes into the caller's block, and A 0. A8 in.
vd_out: ldy     #0
:       lda     vd_buf,y
        sta     [vd_p],y
        iny
        cpy     vd_n
        bcc     :-
        jmp     vd_ok

; VID_OPEN: (2.12, interface 4) A the screen mode: an index into the card's list (0 its first, the card's default), or
; VSM_CURRENT, the one shown now (the console's), else E_BADARG. The display the caller's, in that mode: its palette
; (the console's colours to start with) and its sprite table made, layers and sprites off with nothing named, the
; border 0, the display on (palette entry 0 showing). E_BUSY if anyone holds it already, the caller too.
; (2.13, oodos issue 95; the owner, 2026-12-19) Only from the main screen's terminals: E_UNSUPP from COM1's. The
; holder has the display and the keys until it gives it back or ends: if it isn't terminal 0's foreground, it is made
; it, and the foreground before it (vd_pfg) has it back then (vd_close). The console's lines meanwhile go into its
; cells, and show when the display comes back.
vid_open:
        .a16
        .i16
        jsr     vd_enter
        jsr     k_oncom
        bcc     :+
        lda     #E_UNSUPP
        rts
:       A8
        bit     vd_up
        bmi     :+
        jmp     vd_nocard
:       lda     vd_owner
        beq     :+
        A16
        lda     #E_BUSY
        sec
        rts
        .a8
:       A16
        lda     vd_a                   ; (2.12) the mode
        jsr     vd_mof
        RETCS
        sta     vd_om
        A8
        ldx     #K_H_UPAL
        ldy     #K_PAL_SIZE
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        jsr     vd_alloc
        bcc     :+
        jmp     vd_cerr
:       ldx     #K_H_UPAL
        jsr     vd_host
        LCS     @undo
        ldx     #2
:       lda     vd_ap,x
        sta     vd_upal,x
        lda     vd_pal,x
        sta     vd_q,x
        dex
        bpl     :-
        stz     vd_q + 3
        ldy     #0                     ; the console's colours, to start with (2.10: its first 16, the rest 0 as
:       lda     [vd_q],y               ;   the console's were before its bar's slice)
        sta     [vd_ap],y
        iny
        cpy     #K_PALETTE_BYTES
        bcc     :-
        ldx     #K_H_USPR
        ldy     #K_SPR_SIZE
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        jsr     vd_alloc
        LCS     @undo
        ldx     #K_H_USPR
        jsr     vd_host
        LCS     @undo2
        ldx     #2
:       lda     vd_ap,x
        sta     vd_uspr,x
        dex
        bpl     :-
        ;  (2.13, oodos issue 158) A program on a terminal not shown: its terminal shown first (vt_open), the one
        ;  shown before it again at the close (vt_unback).
        jsr     vt_open
        ;  The registers: blank first, then everything 0 but the display's palette and sprite table. (P6c) Under the
        ;  console lock, so that the handover falls between two of its lines.
        jsr     cl_take
        ldy     #VIDEO_CTRL - VIDEO
        lda     #VCTRL_DISPLAY
        sta     [vb],y
        ldx     #0
:       A16
        lda     f:oregs,x
        and     #$00FF
        tay
        A8
        lda     #0
        sta     [vb],y
        inx
        cpx     #OREGS_SIZE
        bcc     :-
        A16
        lda     #K_H_UPAL
        ldy     #VIDEO_PAL - VIDEO
        sta     [vb],y
        lda     #K_H_USPR
        ldy     #VIDEO_SPRTAB - VIDEO
        sta     [vb],y
        lda     vd_om                  ; (2.12) its mode, at the same vertical blank
        jsr     vd_setscr
        A8
        jsr     vd_caller
        sta     vd_owner
        lda     sc_on
        sta     vd_scr
        stz     sc_on                  ; the screen not the console's: its lines kept in its cells meanwhile
        jsr     sb_off                 ; (2.10) not looking back: the screen it gives back is the console's end
        A16                            ; (2.13) the keys too: the holder its terminal's foreground
        stz     vd_pfg
        ldx     K_CUR
        lda     a:PR_TERM,x
        and     #$00FF
        asl     a
        sta     vd_ht
        tay
        lda     a:PR_LEAD,x            ; ((2.17, review R266-6) the caller's program's, its leader: a worker's open
        cmp     k_fg,y                 ;   in the foreground program changes nothing; k_setfg takes the leader)
        beq     :+
        lda     k_fg,y
        sta     vd_pfg
        jsr     k_setfg
:       A8
        jsr     cl_drop
        jmp     vd_ok
@undo2: lda     dp_stat
        pha
        lda     #DP_MEM_FREE
        ldx     #K_H_USPR
        jsr     vd_hcmd
        pla
        sta     dp_stat
@undo:  lda     dp_stat
        pha
        lda     #DP_MEM_FREE
        ldx     #K_H_UPAL
        jsr     vd_hcmd
        pla
        sta     dp_stat
        jmp     vd_cerr

; VID_CLOSE: the display given back (vd_close). A 0.
vid_close:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        RETCS
        A8
        jsr     vd_close
        jmp     vd_ok

; VID_MODE: (2.12, interface 4) A/Y the caller's block, VMB_LEN its room (8 at least), VMB_INDEX an entry of the
; card's list or VSM_CURRENT (else E_BADARG): the entry's index, the list's entries, the mode shown now, then the
; card's entry (vd_entry), as much as fits. A 0. Any program's, the display held or not; E_NODEV with no card.
vid_mode:
        .a16
        .i16
        jsr     vd_enter
        A8
        bit     vd_up
        bmi     :+
        jmp     vd_nocard
:       A16
        jsr     vd_block
        lda     [vd_p]
        cmp     #VMB_WIDTH
        bcs     :+
        jmp     vd_badarg
:       cmp     #VMB_SIZE
        bcc     :+
        lda     #VMB_SIZE
:       sta     vd_n
        sta     vd_buf + VMB_LEN
        ldy     #VMB_INDEX
        lda     [vd_p],y
        jsr     vd_mof
        RETCS
        sta     vd_buf + VMB_INDEX
        tax
        lda     vd_nm
        sta     vd_buf + VMB_COUNT
        lda     vd_cur
        sta     vd_buf + VMB_SCREEN
        jsr     vd_entry
        .assert VMB_WIDTH + VIDEO_MI_SIZE = VMB_SIZE, error, "vid_mode: the card's entry ends the block"
        jmp     vd_out

; VID_SCREEN: (2.12, interface 4) A the screen mode, an index into the card's list, or VSM_CURRENT only to ask (else
; E_BADARG): written to SCREEN, shown from the next vertical blank with whatever else the holder sets before it; its
; layers, sprites and surfaces as they were. The display held by the caller. A the mode before.
vid_screen:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        RETCS
        lda     vd_a
        jsr     vd_mof
        RETCS
        ldx     vd_cur
        phx
        jsr     vd_setscr
        pla
        clc
        rts

; VID_ALLOC: A/Y the caller's block (VSB_BLOCK bytes at least). A surface made: SURF_ALLOC of its width, height,
; format and flags; its pitch and size into the block. A its number. (2.14, oodos issue 192) VSF_BANK is the card's
; flag bit 2, BANK (DP_MA_BANK: the surface held at a 64 KB bank's start of the aperture), only on a card whose
; DP_FEATURES byte 2 has VIDEO_F_BANK (firmware 1.1); on one without, E_UNSUPP, never a surface placed anywhere.
vid_alloc:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        RETCS
        jsr     vd_block
        lda     [vd_p]
        cmp     #VSB_BLOCK
        bcc     @bad
        ldy     #VSB_FORMAT            ; the format and the flags fit a byte each
        lda     [vd_p],y
        and     #$FF00
        bne     @bad
        ldy     #VSB_FLAGS
        lda     [vd_p],y
        and     #.loword(~(VSF_CLEAR | VSF_MAPPABLE | VSF_BANK))
        beq     :+
@bad:   jmp     vd_badarg
:       lda     [vd_p],y
        and     #VSF_BANK
        A8
        beq     @slot
        ldy     #DP_FEATURES + 2       ; (2.14) BANK only where the card has it
        lda     [vb],y
        and     #VIDEO_F_BANK
        bne     @slot
        A16
        lda     #E_UNSUPP
        sec
        rts
        .a8
        .assert VSF_CLEAR = DP_MA_CLEAR && VSF_MAPPABLE = DP_MA_MAPPABLE && VSF_BANK = DP_MA_BANK, error, "VSF_"
@slot:  ldx     #0                     ; a free slot
:       lda     vs_own,x
        beq     :+
        inx
        cpx     #VID_SURFACES
        bcc     :-
        A16
        lda     #E_FULL
        sec
        rts
        .a8
:       stx     vd_slot
        A16
@ask:   lda     vd_slot
        clc
        adc     #VID_SURF_FIRST
        sta     dp_cmd + DP_CR_ARGS    ; +0-1 the handle
        ldy     #VSB_WIDTH
        lda     [vd_p],y
        sta     dp_cmd + DP_CR_ARGS + 2
        ldy     #VSB_HEIGHT
        lda     [vd_p],y
        sta     dp_cmd + DP_CR_ARGS + 4
        ldy     #VSB_FORMAT
        lda     [vd_p],y
        sta     dp_cmd + DP_CR_ARGS + 6 ; +6 the format (its high byte 0, over +7)
        ldy     #VSB_FLAGS
        lda     [vd_p],y
        A8
        sta     dp_cmd + DP_CR_ARGS + 7 ; +7 the flags
        lda     #VIDEO_SURF_ALLOC
        ldx     #8
        jsr     dp_hdr
        jsr     vd_do
        bcc     :+
        lda     dp_stat                ; (2.9) no room: a font the cache keeps unused given up, and asked again
        cmp     #DP_E_MEMORY
        bne     @cerr
        A16
        jsr     fn_giveway
        bcc     @ask
        A8
@cerr:  jmp     vd_cerr
:       ldx     vd_slot
        jsr     vd_caller
        sta     vs_own,x
        A16
        lda     dp_ev + DP_ER_DATA     ; the pitch
        ldy     #VSB_PITCH
        sta     [vd_p],y
        lda     dp_ev + DP_ER_DATA + 2 ; the size
        ldy     #VSB_BYTES
        sta     [vd_p],y
        lda     dp_ev + DP_ER_DATA + 4
        iny
        iny
        sta     [vd_p],y
        lda     vd_slot
        clc
        adc     #VID_SURF_FIRST
        clc
        rts

; VID_FREE: A a surface of the caller's, freed (MEM_FREE). A 0.
vid_free:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        RETCS
        lda     vd_a
        jsr     vd_surf
        RETCS
        A8
        stz     vs_own,x               ; (gone from the caller, whatever the card says)
        lda     #DP_MEM_FREE
        ldx     vd_w
        jsr     vd_hcmd
        bcc     :+
        jmp     vd_cerr
:       jmp     vd_ok

; VID_MAP: A a surface of the caller's, mapped into the aperture (MEM_HOST): A and X its address, X the bank.
vid_map:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        RETCS
        lda     vd_a
        jsr     vd_surf
        RETCS
        A8
        ldx     vd_w
        jsr     vd_host
        bcc     :+
        jmp     vd_cerr
:       A16
        lda     vd_ap + 2
        and     #$00FF
        tax
        lda     vd_ap
        clc
        rts

; VID_UNMAP: A a surface of the caller's, out of the aperture (MEM_UNMAP). A 0.
vid_unmap:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        RETCS
        lda     vd_a
        jsr     vd_surf
        RETCS
        A8
        lda     #DP_MEM_UNMAP
        ldx     vd_w
        jsr     vd_hcmd
        bcc     :+
        jmp     vd_cerr
:       jmp     vd_ok

; VID_PALSET, VID_PALGET: A/Y the caller's block (VPB_SIZE bytes at least): COUNT entries from FIRST, from or into
; its buffer, through the display's palette in the aperture. A 0.
vid_palset:
        .a16
        .i16
        jsr     vd_enter
        lda     #256
        ldx     #2
        jsr     vd_range
        RETCS
vd_put: A8                             ; (VID_SPRITES's too) the buffer into the aperture
:       lda     [vd_q],y
        sta     [vd_ap],y
        iny
        cpy     vd_n
        bcc     :-
        jmp     vd_ok

vid_palget:
        .a16
        .i16
        jsr     vd_enter
        lda     #256
        ldx     #2
        jsr     vd_range
        RETCS
        A8
:       lda     [vd_ap],y
        sta     [vd_q],y
        iny
        cpy     vd_n
        bcc     :-
        jmp     vd_ok

; VID_SPRITES: A/Y the caller's block (VSP_SIZE bytes at least): COUNT sprite entries from FIRST, 8 bytes each in
; the card's layout, from its buffer into the display's sprite table. A 0.
vid_sprites:
        .a16
        .i16
        jsr     vd_enter
        lda     #64
        ldx     #8
        jsr     vd_range
        RETCS
        bra     vd_put

; vd_range: VID_PALSET's, VID_PALGET's and VID_SPRITES's checks: the display held; the block (VPB_SIZE bytes at
; least: VSP_'s layout is the same) at vd_a/vd_y, its FIRST and COUNT within A entries of X bytes each (2, or 8).
; Then vd_q its buffer, vd_ap the first entry in the aperture (the display's palette, or its sprite table for 8),
; vd_n the bytes to move, and Y 0. Carry set and A the error if not. A16 XY16.
vd_range:
        .a16
        .i16
        sta     vd_cnt                 ; (the entries there are, for now)
        stx     vd_w
        jsr     vd_held
        bcs     @ret
        jsr     vd_block
        lda     [vd_p]
        cmp     #VPB_SIZE
        bcc     @bad
        ldy     #VPB_FIRST
        lda     [vd_p],y
        cmp     vd_cnt
        bcs     @bad                   ; FIRST past the last
        ldy     #VPB_COUNT
        lda     [vd_p],y
        beq     @bad
        cmp     vd_cnt
        beq     :+
        bcs     @bad
:       ldy     #VPB_FIRST
        clc
        adc     [vd_p],y               ; FIRST + COUNT
        cmp     vd_cnt
        beq     :+
        bcs     @bad
:       ldy     #VPB_COUNT
        lda     [vd_p],y
        jsr     @scale
        sta     vd_n                   ; the bytes
        ldy     #VPB_FIRST
        lda     [vd_p],y
        jsr     @scale
        sta     vd_off                 ; the first entry's offset
        ldx     #.loword(vd_upal)
        lda     vd_w
        cmp     #2
        beq     :+
        ldx     #.loword(vd_uspr)
:       lda     a:0,x                  ; the table's aperture address, plus the offset
        clc
        adc     vd_off
        sta     vd_ap
        lda     a:2,x
        and     #$00FF
        adc     #0
        sta     vd_ap + 2              ; (and +3 0)
        ldy     #VPB_BUF
        lda     [vd_p],y
        sta     vd_q
        iny
        iny
        lda     [vd_p],y
        and     #$00FF
        sta     vd_q + 2
        ldy     #0
        clc
@ret:   rts
@bad:   lda     #E_BADARG
        sec
        rts
@scale: ldx     vd_w                   ; A x the entry's bytes (2 or 8)
        cpx     #2
        beq     :+
        asl     a
        asl     a
:       asl     a
        rts

; VID_LAYER: A/Y the caller's block (VLB_SIZE bytes at least): what VLB_WHICH names of layer VLB_LAYER's registers
; written: shown or not (CTRL's bit), CONFIG, MAP and TILE (a surface of the caller's, or 0 for none), the scrolls,
; PALOFS. Checked first, all of them, so a refused call changes nothing. A 0.
vid_layer:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        bcc     :+
        rts
:       jsr     vd_block
        lda     [vd_p]
        cmp     #VLB_SIZE
        LCC     @bad
        ldy     #VLB_LAYER
        lda     [vd_p],y
        cmp     #2
        LCS     @bad
        ldy     #VLB_CONFIG
        lda     [vd_p],y
        cmp     #$0100
        LCS     @bad
        ldy     #VLB_PALOFS
        lda     [vd_p],y
        cmp     #$0100
        LCS     @bad
        ldy     #VLB_HSCROLL
        lda     [vd_p],y
        cmp     #$0400
        LCS     @bad
        ldy     #VLB_VSCROLL
        lda     [vd_p],y
        cmp     #$0400
        LCS     @bad
        ldy     #VLB_WHICH
        lda     [vd_p],y
        and     #VLW_MAP
        beq     :+
        ldy     #VLB_MAP
        jsr     vd_surf0
        LCS     @ret
:       ldy     #VLB_WHICH
        lda     [vd_p],y
        and     #VLW_TILE
        beq     :+
        ldy     #VLB_TILE
        jsr     vd_tile0               ; (2.9, interface 3) or a font the caller has open
        LCS     @ret
:       ;  The layer's registers: Y's base, its offset in the block plus $10 for layer 1.
        ldy     #VLB_LAYER
        lda     [vd_p],y
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     #VIDEO_L0 - VIDEO
        sta     vd_off
        ldy     #VLB_WHICH
        lda     [vd_p],y
        sta     vd_w
        lsr     vd_w                   ; VLW_ON
        bcc     @config
        ldy     #VLB_LAYER             ; CTRL's bit for the layer: 2 for layer 0, 4 for layer 1
        lda     [vd_p],y
        tax
        lda     #VCTRL_L0
        cpx     #0
        beq     :+
        lda     #VCTRL_L1
:       sta     vd_n
        ldy     #VLB_FLAGS
        lda     [vd_p],y
        and     #VLF_ON
        tax                            ; X: shown or not
        A8
        ldy     #VIDEO_CTRL - VIDEO
        lda     [vb],y
        ora     vd_n                   ; the bit set,
        cpx     #0
        bne     :+
        eor     vd_n                   ;   or clear again
:       sta     [vb],y
        A16
@config:
        lsr     vd_w                   ; VLW_CONFIG
        bcc     @map
        ldy     #VLB_CONFIG
        lda     [vd_p],y
        ldx     #VIDEO_L0_CONFIG - VIDEO_L0
        jsr     @byte
@map:   lsr     vd_w                   ; VLW_MAP
        bcc     @tile
        ldy     #VLB_MAP
        lda     [vd_p],y
        ldx     #VIDEO_L0_MAP - VIDEO_L0
        jsr     @word
@tile:  lsr     vd_w                   ; VLW_TILE
        bcc     @scroll
        ldy     #VLB_TILE
        lda     [vd_p],y
        ldx     #VIDEO_L0_TILE - VIDEO_L0
        jsr     @word
@scroll:
        lsr     vd_w                   ; VLW_SCROLL
        bcc     @palofs
        ldy     #VLB_HSCROLL
        lda     [vd_p],y
        ldx     #VIDEO_L0_HSCROLL - VIDEO_L0
        jsr     @word
        ldy     #VLB_VSCROLL
        lda     [vd_p],y
        ldx     #VIDEO_L0_VSCROLL - VIDEO_L0
        jsr     @word
@palofs:
        lsr     vd_w                   ; VLW_PALOFS
        bcc     @done
        ldy     #VLB_PALOFS
        lda     [vd_p],y
        ldx     #VIDEO_L0_PALOFS - VIDEO_L0
        jsr     @byte
@done:  jmp     vd_ok
@bad:   jmp     vd_badarg
@ret:   rts
@word:  pha                            ; A to the layer's register X (from the layer's base), 16 bits: low, then high
        txa
        clc
        adc     vd_off
        tay
        pla
        sta     [vb],y
        rts
@byte:  pha                            ; the same, a byte
        txa
        clc
        adc     vd_off
        tay
        pla
        A8
        sta     [vb],y
        A16
        rts

; VID_DISPLAY: A/Y the caller's block (VDB_SIZE bytes at least): what VDB_WHICH names written: the sprites shown or
; not and their FULL (CTRL's bit 3, SPRCTL), the border's colour, the sprites' image surface (SPRIMG: a surface of the
; caller's, or 0). Checked first. A 0.
vid_display:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        bcc     :+
        rts
:       jsr     vd_block
        lda     [vd_p]
        cmp     #VDB_SIZE
        bcc     @bad
        ldy     #VDB_BORDER
        lda     [vd_p],y
        cmp     #$0100
        bcs     @bad
        ldy     #VDB_WHICH
        lda     [vd_p],y
        and     #VDW_SPRIMG
        beq     :+
        ldy     #VDB_SPRIMG
        jsr     vd_surf0               ; (vd_w changed)
        bcc     :+
        rts
:       ldy     #VDB_WHICH
        lda     [vd_p],y
        sta     vd_w
        lsr     vd_w                   ; VDW_SPRITES
        bcc     @border
        ldy     #VDB_FLAGS
        lda     [vd_p],y
        sta     vd_n
        A8
        ldy     #VIDEO_CTRL - VIDEO
        lda     [vb],y
        and     #.lobyte(~VCTRL_SPRITES)
        lsr     vd_n                   ; VDF_SPRITES
        bcc     :+
        ora     #VCTRL_SPRITES
:       sta     [vb],y
        lda     #0
        lsr     vd_n                   ; VDF_FULL
        rol     a
        ldy     #VIDEO_SPRCTL - VIDEO
        sta     [vb],y                 ; (VIDEO_SPR_FULL is bit 0)
        A16
@border:
        lsr     vd_w                   ; VDW_BORDER
        bcc     @img
        ldy     #VDB_BORDER
        lda     [vd_p],y
        A8
        ldy     #VIDEO_BORDER - VIDEO
        sta     [vb],y
        A16
@img:   lsr     vd_w                   ; VDW_SPRIMG
        bcc     @done
        ldy     #VDB_SPRIMG
        lda     [vd_p],y
        ldy     #VIDEO_SPRIMG - VIDEO
        sta     [vb],y
@done:  jmp     vd_ok
@bad:   jmp     vd_badarg

; VID_DRAW: A/Y the caller's block (VWB_SIZE bytes at least): one of the card's draw commands (VOP_, its opcode),
; VWB_ARGLEN bytes of arguments from VWB_ARGS as the card takes them. Each surface the command names (at the offsets
; dr_tab gives) must be the caller's; DRAWTEXT's font 0 is the console's. Sent, and its reply waited for (VSYNC's
; comes at the next vertical blank). A 0.
vid_draw:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        bcc     :+
        rts
:       jsr     vd_block
        lda     [vd_p]
        cmp     #VWB_SIZE
        LCC     @bad
        ldy     #VWB_OP                ; the operation: its entry in dr_tab
        lda     [vd_p],y
        ldx     #0
:       cmp     f:dr_tab,x
        beq     :+
        inx
        inx
        inx
        inx
        cpx     #DR_SIZE
        bcc     :-
        bra     @bad
:       stx     vd_slot                ; (dr_tab's entry, for now)
        ldy     #VWB_ARGLEN
        lda     [vd_p],y
        cmp     #DP_REC_MAX - DP_CR_HDR + 1
        bcs     @bad
        sta     vd_n
        ;  The surfaces it names: each offset must be inside the arguments.
        lda     f:dr_tab + 2,x         ; the first offset ($FF none)
        jsr     @need
        bcs     @bad
        lda     f:dr_tab + 3,x         ; the second
        jsr     @need
        bcs     @bad
        ;  The arguments copied into the record.
        ldy     #VWB_ARGS
        lda     [vd_p],y
        sta     vd_q
        iny
        iny
        lda     [vd_p],y
        and     #$00FF
        sta     vd_q + 2
        A8
        ldy     #0
        cpy     vd_n
        beq     @check
:       lda     [vd_q],y
        sta     dp_cmd + DP_CR_ARGS,y
        iny
        cpy     vd_n
        bcc     :-
@check: A16
        ldx     vd_slot
        lda     f:dr_tab + 2,x
        jsr     @own
        bcs     @ret
        ldx     vd_slot
        lda     f:dr_tab + 3,x
        jsr     @own
        bcs     @ret
        ldx     vd_slot
        lda     f:dr_tab,x
        A8
        ldx     vd_n
        jsr     dp_hdr
        jsr     vd_do
        bcc     :+
        jmp     vd_cerr
:       jmp     vd_ok
@bad:   jmp     vd_badarg
@ret:   rts
        .a16                           ; (the helpers below are called in A16)
@need:  and     #$00FF                 ; A an offset (its low byte; $FF none): carry set if its word isn't all there
        cmp     #$00FF
        beq     :++
        cmp     #DR_FONT
        bne     :+
        lda     #6                     ; (DRAWTEXT's font, at +6)
:       inc     a
        cmp     vd_n                   ; offset + 2 > the arguments' bytes: offset + 1 >= them
        rts
:       clc
        rts
@own:   and     #$00FF                 ; A an offset ($FF none, $FE DRAWTEXT's font): the surface there the caller's
        cmp     #$00FF
        beq     @ok
        cmp     #DR_FONT
        bne     :+
        lda     #6                     ; DRAWTEXT's font at +6: 0 is the console's (2.9: FNT_CONSOLE's)
        tay
        lda     dp_cmd + DP_CR_ARGS,y
        bne     @font
        jsr     fn_con8                ; (2.12) the console's as FNT_CONSOLE gives it: 8 wide
        ldy     #6
        sta     dp_cmd + DP_CR_ARGS,y
@ok:    clc
        rts
@font:  jmp     vd_font                ; (2.9, interface 3) a surface of the caller's, or a font it has open
:       tay
        lda     dp_cmd + DP_CR_ARGS,y
@surf:  jmp     vd_surf

; --- the calls' helpers ---------------------------------------------------------------------------------------------

; vd_enter: the caller's A and Y kept, in vd_a and vd_y. A16 XY16; A, X and Y kept.
vd_enter:
        .a16
        .i16
        sta     vd_a
        sty     vd_y
        rts

; vd_block: vd_p the caller's block, its address from vd_a and its bank from vd_y's low byte. A16 XY16; A changed.
vd_block:
        .a16
        .i16
        lda     vd_a
        sta     vd_p
        lda     vd_y
        and     #$00FF
        sta     vd_p + 2
        rts

; vd_caller: A (8 bits) the caller's process ID. A8; X kept, Y changed.
vd_caller:
        .a8
        .i16
        phx
        ldx     K_CUR
        lda     a:PR_ID,x
        plx
        rts

; vd_held: carry clear if the caller holds the display; else carry set and A the error, as the device groups' common
; rules have it (hw/future/oodos2.md, D10): E_NOTFOUND if no one holds it (no card up among them), E_BUSY if another
; does. A16 XY16; A, X and Y changed.
vd_held:
        .a16
        .i16
        A8
        lda     vd_owner               ; (0 with no card up)
        beq     @none
        jsr     vd_caller
        cmp     vd_owner
        bne     @other
        A16
        clc
        rts
        .a8
@none:  A16
        lda     #E_NOTFOUND
        sec
        rts
        .a8
@other: A16
        lda     #E_BUSY
        sec
        rts

; vd_surf: A (16 bits) a surface: carry clear if it is one of the caller's, with X its slot and vd_w its number;
; else carry set, A E_NOTFOUND. A16 XY16; Y changed.
vd_surf:
        .a16
        .i16
        sta     vd_w
        sec
        sbc     #VID_SURF_FIRST
        cmp     #VID_SURFACES
        bcs     @not
        tax
        A8
        jsr     vd_caller
        cmp     vs_own,x
        A16
        bne     @not
        clc
        rts
@not:   lda     #E_NOTFOUND
        sec
        rts

; VID_FLOAD: (S12e) A/Y the caller's block (VFB_SIZE bytes at least): VFB_LENGTH bytes of the caller's file VFB_FILE,
; from its position (0: to its end), into the caller's surface VFB_SURF at VFB_OFFSET, by MEM_WRITE: the transfer
; opened, fed by fload.s's fl_feed on DMA channel 1, the card's XFERDONE waited for. VFB_LENGTH the bytes loaded. A
; 0. A failure part way leaves the surface as the bytes that came made it.
vid_fload:
        .a16
        .i16
        jsr     vd_enter
        jsr     vd_held
        RETCS
        jsr     vd_block
        lda     [vd_p]
        cmp     #VFB_SIZE
        LCC     vd_badarg
        ldy     #VFB_FLAGS
        lda     [vd_p],y
        LNE     vd_badarg
        ldy     #VFB_SURF
        lda     [vd_p],y
        jsr     vd_surf
        RETCS
        ldy     #VFB_FILE              ; the file: the caller's handle, its bytes there
        lda     [vd_p],y
        sta     fl_fh
        ldy     #VFB_LENGTH
        lda     [vd_p],y
        sta     fl_left
        iny
        iny
        lda     [vd_p],y
        sta     fl_left + 2
        jsr     fl_length
        RETCS
        lda     vd_w                   ; MEM_WRITE: +0-1 the surface, +2-5 the offset, +6-9 the length
        sta     dp_cmd + DP_CR_ARGS
        ldy     #VFB_OFFSET
        lda     [vd_p],y
        sta     dp_cmd + DP_CR_ARGS + 2
        iny
        iny
        lda     [vd_p],y
        sta     dp_cmd + DP_CR_ARGS + 4
        lda     fl_left
        sta     dp_cmd + DP_CR_ARGS + 6
        sta     vd_tot
        lda     fl_left + 2
        sta     dp_cmd + DP_CR_ARGS + 8
        sta     vd_tot + 2
        A8
        lda     #DP_MEM_WRITE
        ldx     #10
        jsr     dp_hdr
        jsr     vd_do                  ; the REPLY: the transfer open (the card's E_RANGE past the surface)
        bcc     :+
        jmp     vd_cerr
:       lda     #<DMA_B1
        sta     fl_reg
        stz     fl_reg + 1
        lda     #DMA_CH1
        sta     fl_ch
        ldy     #DP_FEATURES           ; words through DP_DATA, if the card takes them
        lda     [vb],y
        and     #DP_F_WIDE
        beq     :+
        lda     #DMA_WIDE
:       ora     #DMA_MOD_VIDEO
        sta     fl_card
        A16
        jsr     fl_feed
        RETCS                          ; (fl_feed's error: the transfer ended, its XFERDONE taken)
        A8
        jsr     vd_use                 ; (P6c: the card's again, though fl_feed puts it back too)
        lda     #DP_EV_XFERDONE        ; the card's end of it
        jsr     dp_wait
        bcc     :+
        jmp     vd_cerr
:       A16
        ldy     #VFB_LENGTH
        lda     vd_tot
        sta     [vd_p],y
        iny
        iny
        lda     vd_tot + 2
        sta     [vd_p],y
        jmp     vd_ok

; VID_WRITE, VID_READ: (2.14, interface 6; oodos issue 198) A/Y the caller's block (VRB_SIZE bytes at least): a
; rectangle of the caller's surface VRB_SURF written from, or read into, the caller's memory at VRB_BUF, its rows one
; after another there, by the card's RECT_WRITE or RECT_READ: the transfer opened (the card checks the rectangle: inside
; the surface, whole bytes, not empty), its length read from DP_XLEFT, the memory checked to be the caller's (mem.s's
; mem_mine: every page a run or a pool page of its own, below $F00000), then fed by DMA channel 1 (the card's, held
; with the card's lock, as VID_FLOAD holds it) in demand mode, a piece of 64 KB at most at a time, and the card's
; XFERDONE waited for. The caller waits until every byte has moved. A 0. A refusal leaves both sides as they were; a
; piece the card never takes or gives ends the transfer (XABORT), E_IO. (2.18, oodos issue 303) The memory's pages
; are named while the DMA runs (mem.s's mem_pin, slot MP_VID): a free of them by another thread meanwhile is held
; back until it ends.
vid_write:
        .a16
        .i16
        ldx     #VIDEO_RECT_WRITE
        bra     vd_rect
vid_read:
        .a16
        .i16
        ldx     #VIDEO_RECT_READ
vd_rect:
        stx     vd_rw
        jsr     vd_enter
        jsr     vd_held
        RETCS
        jsr     vd_block
        lda     [vd_p]
        cmp     #VRB_SIZE
        LCC     vd_badarg
        ldy     #VRB_FLAGS
        lda     [vd_p],y
        LNE     vd_badarg
        ldy     #VRB_SURF
        lda     [vd_p],y
        jsr     vd_surf
        RETCS
        ldy     #VRB_BUF               ; the memory: its address (+3 not read)
        lda     [vd_p],y
        sta     vd_q
        iny
        iny
        lda     [vd_p],y
        and     #$00FF
        sta     vd_q + 2
        lda     vd_w                   ; RECT_WRITE's and RECT_READ's: +0-1 the surface, +2-9 x, y, the width and height
        sta     dp_cmd + DP_CR_ARGS
        ldx     #0
        ldy     #VRB_X
:       lda     [vd_p],y
        sta     dp_cmd + DP_CR_ARGS + 2,x
        iny
        iny
        inx
        inx
        cpx     #8
        bcc     :-
        .assert VRB_Y = VRB_X + 2 && VRB_WIDTH = VRB_X + 4 && VRB_HEIGHT = VRB_X + 6, error, "vd_rect: the block's order"
        A8
        lda     vd_rw
        ldx     #10
        jsr     dp_hdr
        jsr     vd_do                  ; the REPLY: the transfer open (the card's E_RANGE, E_PARAM)
        bcc     :+
        jmp     vd_cerr
:       ldy     #DP_XLEFT              ; its bytes (reading +0 latches the rest)
        ldx     #0
:       lda     [vb],y
        sta     vd_tot,x
        iny
        inx
        cpx     #4
        bcc     :-
        A16
        lda     vd_q                   ; the end, past the last byte: $F00000 at most
        clc
        adc     vd_tot
        sta     vd_ap
        lda     vd_q + 2
        adc     vd_tot + 2
        sta     vd_ap + 2
        cmp     #^VIDEO_APERTURE
        bcc     @below
        bne     @notmine
        lda     vd_ap
        bne     @notmine
@below: lda     vd_ap                  ; the last byte's page, and the first's: every one the caller's
        bne     :+
        dec     vd_ap + 2
:       dec     vd_ap
        lda     vd_ap + 1
        tay
        lda     vd_q + 1
        tax
        A8
        lda     vd_owner               ; (the caller: it holds the display)
        jsr     mem_mine
        bcc     @pin
@notmine:
        A8
        ldy     #DP_CTRL               ; refused before a byte moves: the transfer ended, its XFERDONE taken
        lda     #DP_CTRL_XABORT
        sta     [vb],y
        jsr     vd_use
        lda     #DP_EV_XFERDONE
        jsr     dp_wait
        jmp     vd_badarg
@pin:   A16                            ; (2.18) named until the DMA ends
        lda     vd_ap + 1
        tay
        lda     vd_q + 1
        ldx     #MP_VID
        jsr     mem_pin
        A8
        lda     #DMA_CH1               ; channel 1, the card's, in demand mode: to the card, or from it
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        ldy     #DP_FEATURES           ; words through DP_DATA, if the card takes them
        lda     [vb],y
        and     #DP_F_WIDE
        beq     :+
        lda     #DMA_WIDE
:       ora     #DMA_MOD_VIDEO
        sta     f:DMA_CARD + DMA_B1
        lda     #DMA_DEMAND_OUT
        ldx     vd_rw
        cpx     #VIDEO_RECT_WRITE
        beq     :+
        lda     #DMA_DEMAND_IN
:       sta     f:DMA_MODE + DMA_B1
        lda     #0
        sta     f:DMA_ASPACE + DMA_B1  ; the CPU's view
        ldy     #DP_CTRL
        lda     #DP_CTRL_DRQ
        sta     [vb],y
@piece: A16
        lda     vd_tot + 2             ; 64 KB or more left: 65,536 (COUNT 0); else what is left
        beq     :+
        lda     #0
        bra     :++
:       lda     vd_tot
:       sta     vd_n
        A8
        lda     vd_q
        sta     f:DMA_ADDR + DMA_B1
        lda     vd_q + 1
        sta     f:DMA_ADDR + DMA_B1 + 1
        lda     vd_q + 2
        sta     f:DMA_ADDR + DMA_B1 + 2
        lda     vd_n
        sta     f:DMA_COUNT + DMA_B1
        lda     vd_n + 1
        sta     f:DMA_COUNT + DMA_B1 + 1
        lda     #DMA_ENABLE
        sta     f:DMA_CTRL + DMA_B1
        lda     #DMA_CH1               ; asleep until its terminal count, or 1 s (dp.s's dm_wait)
        jsr     dm_wait
        bcc     @tc
        lda     #DMA_CH1               ; stuck: the channel stopped, the card's transfer ended
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        ldy     #DP_CTRL
        lda     #DP_CTRL_XABORT        ; (DRQ cleared with it)
        sta     [vb],y
        jsr     vd_use
        lda     #DP_EV_XFERDONE
        jsr     dp_wait
        ldy     #MP_VID                ; (2.18)
        jsr     mem_unpin
        A16
        lda     #E_IO
        sec
        rts
        .a8
@tc:    lda     #DMA_CH1
        sta     f:DMA_STATUS
        A16
        lda     vd_n
        bne     :+
        inc     vd_q + 2               ; a whole 64 KB
        dec     vd_tot + 2
        bra     @more
:       clc
        adc     vd_q
        sta     vd_q
        lda     vd_q + 2
        adc     #0
        sta     vd_q + 2
        lda     vd_tot
        sec
        sbc     vd_n
        sta     vd_tot
        lda     vd_tot + 2
        sbc     #0
        sta     vd_tot + 2
@more:  lda     vd_tot
        ora     vd_tot + 2
        A8
        beq     :+
        jmp     @piece
:       ldy     #DP_CTRL               ; DRQ off
        lda     #0
        sta     [vb],y
        jsr     vd_use                 ; (the card's again: another's command may have changed dpb while it slept)
        lda     #DP_EV_XFERDONE        ; the card's end of it
        jsr     dp_wait
        ldy     #MP_VID                ; (2.18; A and carry kept)
        jsr     mem_unpin
        bcc     :+
        jmp     vd_cerr
:       jmp     vd_ok

; vd_surf0: the word at Y in the caller's block a surface of the caller's, or 0 (none). Carry set and A the error
; if not. A16 XY16; X changed.
vd_surf0:
        .a16
        .i16
        lda     [vd_p],y
        beq     :+
        jmp     vd_surf
:       clc
        rts

; vd_tile0: (2.9, interface 3) as vd_surf0, for VID_LAYER's TILE: 0, a surface of the caller's, or a font it has open
; (font.s's FNT_OPEN) for a text layer: the type the block gives it (VLW_CONFIG), else the one it has. Carry set and A
; the error: E_NOTFOUND, or E_BADARG for a font on a layer that isn't text. A16 XY16; A, X and Y changed.
vd_tile0:
        .a16
        .i16
        lda     [vd_p],y
        bne     :+
        clc
        rts
:       pha
        jsr     vd_surf
        bcc     @ok
        lda     1,s
        jsr     fn_mine
        bcs     @not
        ldy     #VLB_WHICH             ; a font: the layer's type
        lda     [vd_p],y
        and     #VLW_CONFIG
        beq     :+
        ldy     #VLB_CONFIG
        lda     [vd_p],y
        bra     @type
:       ldy     #VLB_LAYER
        lda     [vd_p],y
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     #VIDEO_L0_CONFIG - VIDEO
        tay
        A8
        lda     [vb],y
        A16
@type:  and     #$0007
        cmp     #VLT_TEXT40 + 1        ; (VLT_TEXT80 0, VLT_TEXT40 1: carry clear for text)
        pla                            ; (carry kept)
        bcs     :+
        rts
:       lda     #E_BADARG
        rts
@ok:    pla
        clc
        rts
@not:   pla
        lda     #E_NOTFOUND
        sec
        rts

; vd_font: A (16 bits) a surface of the caller's or a font it has open: carry clear; else carry set, A E_NOTFOUND.
; A16 XY16; X and Y changed.
vd_font:
        .a16
        .i16
        pha
        jsr     vd_surf
        bcc     @yes
        lda     1,s
        jsr     fn_mine
@yes:   pla                            ; (PLA's flags only: carry kept)
        bcc     :+
        lda     #E_NOTFOUND
:       rts

vd_ok:
        A16
        lda     #0
        clc
        rts

vd_badarg:
        A16
        lda     #E_BADARG
        sec
        rts

vd_nocard:                             ; (VID_OPEN with no card up: the common rules' E_NODEV)
        A16
        lda     #E_NODEV
        sec
        rts

; vd_cerr: back with the card's refusal (dp_stat) as D1's error (cerr_). Any widths in; A16 out.
vd_cerr:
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

; --- (P6c) the calls under the card's lock ------------------------------------------------------------------------

; w_vid: every call of the group (g_vid's entries), as oscall.s's os_entry and os_redo call it (X its entry in g_vid,
; A and Y the caller's): the card's lock taken interruptibly (dp.s's lk_call), then the call (vd_tab's entry, as
; g_vid's), then the lock dropped. Not taken: an end pending (E_BREAK back, for os_ret to act on), or the caller's
; guard changed (the program ended as a fault, prog_guard). A, X and carry as the call left them.
w_vid:
        .a16
        .i16
        phx                            ; 1,s: the entry; os_entry's frame from 5,s: the entry, the caller's Y, its A
        ldx     #.loword(vd_lk)
        lda     #WQ_VIDEO
        jsr     lk_call
        bcs     @out
        lda     1,s
        sec
        sbc     #.loword(g_vid)
        clc
        adc     #.loword(vd_tab)
        tax
        lda     7,s                    ; the caller's Y
        tay
        lda     9,s                    ;   and A
        jsr     (0,x)
        jsr     vd_unlock
@out:   ply
        bcc     :+
        cmp     #LK_GUARD              ; (a guard changed at a lock's take: the card's lock dropped by now)
        beq     @guard
        sec
:       rts
@guard: jmp     prog_guard

; w_vopen: (build 42) VID_OPEN: a job that hasn't been the foreground waits until it is, the card's lock not yet taken.
w_vopen:
        .a16
        .i16
        jsr     k_park                 ; (A, X and Y kept)
        jmp     w_vid

; w_vfl: VID_FLOAD under the FLOAD lock too (fload.s's fl_take: the order, a card's lock and then it), the caller's
; A and Y as given. A, X and carry as the call left them; LK_GUARD or E_BREAK if the lock wasn't taken.
w_vfl:
        .a16
        .i16
        jsr     fl_take
        bcs     :+
        jsr     vid_fload
        jmp     fl_drop
:       rts

        .rodata
; The group's table (oscall.s's grp_tab names it): its operations in os.inc's order, each through w_vid (P6c), which
; calls vd_tab's entry for it under the card's lock (VID_OPEN by way of w_vopen).
vd_tab:         .word   .loword(vid_info), .loword(vid_open), .loword(vid_close), .loword(vid_alloc)
                .word   .loword(vid_free), .loword(vid_map), .loword(vid_unmap), .loword(vid_palset)
                .word   .loword(vid_palget), .loword(vid_layer), .loword(vid_display), .loword(vid_sprites)
                .word   .loword(vid_draw), .loword(w_vfl)     ; (P6c: under the FLOAD lock too)
                .word   .loword(vid_mode), .loword(vid_screen) ; (2.12, interface 4)
                .word   .loword(vid_write), .loword(vid_read)  ; (2.14, interface 6)
VID_OPS         = (* - vd_tab) / 2
                .word   .loword(con_screen)    ; (2.12) the console group's CON_SCREEN (w_cscr), past the group's
g_vid:
                .word   .loword(w_vid), .loword(w_vopen)
        .repeat VID_OPS - 2
                .word   .loword(w_vid)
        .endrepeat
        .assert VID_INFO = $1000 && VID_OPEN = $1001 && VID_CLOSE = $1002 && VID_ALLOC = $1003, error, "g_vid"
        .assert VID_FREE = $1004 && VID_MAP = $1005 && VID_UNMAP = $1006 && VID_PALSET = $1007, error, "g_vid"
        .assert VID_PALGET = $1008 && VID_LAYER = $1009 && VID_DISPLAY = $100A, error, "g_vid"
        .assert VID_SPRITES = $100B && VID_DRAW = $100C && VID_FLOAD = $100D, error, "g_vid"
        .assert VID_MODE = $100E && VID_SCREEN = $100F, error, "g_vid"
        .assert VID_WRITE = $1010 && VID_READ = $1011, error, "g_vid: os.inc's group $10"
        .assert VID_OPS = (VID_READ & $FF) + 1, error, "g_vid: oscall.s's grp_n counts as many"
        .assert VSP_SIZE = VPB_SIZE && VSP_FIRST = VPB_FIRST && VSP_COUNT = VPB_COUNT && VSP_BUF = VPB_BUF, error, "vd_range"

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
; VID_DRAW's operations: the opcode (a word), then the offsets of the surfaces its arguments name ($FF none; DR_FONT
; DRAWTEXT's font, which may be 0 for the console's).
DR_FONT         = $FE
dr_tab:         .word   VOP_FILL
                .byte   0, $FF
                .word   VOP_COPY
                .byte   0, 6
                .word   VOP_BLIT
                .byte   0, 6
                .word   VOP_LINE
                .byte   0, $FF
                .word   VOP_TEXT
                .byte   0, DR_FONT
                .word   VOP_VSYNC
                .byte   $FF, $FF
DR_SIZE         = * - dr_tab
        .assert VOP_FILL = VIDEO_FILL && VOP_COPY = VIDEO_COPY && VOP_BLIT = VIDEO_BLIT, error, "dr_tab"
        .assert VOP_LINE = VIDEO_DRAWLINE && VOP_TEXT = VIDEO_DRAWTEXT && VOP_VSYNC = VIDEO_VSYNC, error, "dr_tab"

; The card's statuses and D1's errors for them (vd_cerr): anything else, a time-out among them, is E_IO.
cerr_card:      .byte   DP_E_UNKNOWN, DP_E_PARAM, DP_E_HANDLE, DP_E_MEMORY, DP_E_BUSY, DP_E_LENGTH, DP_E_RANGE
                .byte   DP_E_APERTURE, VIDEO_E_FORMAT
CERR_N          = * - cerr_card
cerr_os:        .word   E_UNSUPP, E_BADARG, E_NOTFOUND, E_NOMEM, E_BUSY, E_BADARG, E_BADARG
                .word   E_APERTURE, E_BADARG
                .word   E_IO

; The console's registers (con_regs), an offset into the card's block and a value each: its palette, the border
; black, the sprites off and naming nothing, layer 0 text 80 x 30 over the console's font, no scroll across and no
; PALOFS, layer 1 off and naming nothing. Then con_regs writes VSCROLL (the console's top row) and CTRL.
regs:           .byte   VIDEO_PAL - VIDEO, <K_H_PAL, VIDEO_PAL - VIDEO + 1, >K_H_PAL
                .byte   VIDEO_BORDER - VIDEO, 0
                .byte   VIDEO_SPRTAB - VIDEO, 0, VIDEO_SPRTAB - VIDEO + 1, 0
                .byte   VIDEO_SPRIMG - VIDEO, 0, VIDEO_SPRIMG - VIDEO + 1, 0
                .byte   VIDEO_SPRCTL - VIDEO, 0
                .byte   VIDEO_L0_CONFIG - VIDEO, VIDEO_TEXT80
                .byte   VIDEO_L0_MAP - VIDEO, <K_H_TEXT, VIDEO_L0_MAP - VIDEO + 1, >K_H_TEXT
                .byte   VIDEO_L0_TILE - VIDEO, <K_H_FONT, VIDEO_L0_TILE - VIDEO + 1, >K_H_FONT
                .byte   VIDEO_L0_HSCROLL - VIDEO, 0, VIDEO_L0_HSCROLL - VIDEO + 1, 0
                .byte   VIDEO_L0_PALOFS - VIDEO, 0
                .byte   VIDEO_L1_CONFIG - VIDEO, 0
                .byte   VIDEO_L1_MAP - VIDEO, 0, VIDEO_L1_MAP - VIDEO + 1, 0
                .byte   VIDEO_L1_TILE - VIDEO, 0, VIDEO_L1_TILE - VIDEO + 1, 0
                .byte   VIDEO_L1_HSCROLL - VIDEO, 0, VIDEO_L1_HSCROLL - VIDEO + 1, 0
                .byte   VIDEO_L1_VSCROLL - VIDEO, 0, VIDEO_L1_VSCROLL - VIDEO + 1, 0
                .byte   VIDEO_L1_PALOFS - VIDEO, 0
REGS_SIZE       = * - regs

; (2.13, oodos issues 125 and 140) The card's text cursor's and mouse pointer's registers, in vd_hw's order (term.s's
; h_set and h_regs): each an offset into the card's block, a 16-bit register's low byte, then its high.
hw_regs:        .byte   VIDEO_CURCTL - VIDEO, VIDEO_CURBLINK - VIDEO, VIDEO_CURTOP - VIDEO, VIDEO_CURBOT - VIDEO
                .byte   VIDEO_CURX - VIDEO, VIDEO_CURX - VIDEO + 1, VIDEO_CURY - VIDEO, VIDEO_CURY - VIDEO + 1
                .byte   VIDEO_CURCOL - VIDEO
                .byte   VIDEO_PTRCTL - VIDEO, VIDEO_PTRPAL - VIDEO, VIDEO_PTRX - VIDEO, VIDEO_PTRX - VIDEO + 1
                .byte   VIDEO_PTRY - VIDEO, VIDEO_PTRY - VIDEO + 1, VIDEO_PTRHOTX - VIDEO, VIDEO_PTRHOTY - VIDEO
                .byte   VIDEO_PTRIMG - VIDEO, VIDEO_PTRIMG - VIDEO + 1
        .assert * - hw_regs = VD_HW_SIZE, error, "hw_regs: vd_hw's registers"

; The registers VID_OPEN writes 0, each byte (a 16-bit register's low, then its high): the border, the sprites'
; images and FULL, both layers whole, (2.13) and the card's text cursor and mouse pointer hidden (CURCTL, PTRCTL: a
; reserved register's write dropped on a card without them).
oregs:          .byte   VIDEO_BORDER - VIDEO, VIDEO_SPRIMG - VIDEO, VIDEO_SPRIMG - VIDEO + 1, VIDEO_SPRCTL - VIDEO
                .byte   VIDEO_CURCTL - VIDEO, VIDEO_PTRCTL - VIDEO
                .repeat 2, L
                .byte   VIDEO_L0_CONFIG - VIDEO + L * $10
                .byte   VIDEO_L0_MAP - VIDEO + L * $10, VIDEO_L0_MAP - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_TILE - VIDEO + L * $10, VIDEO_L0_TILE - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_HSCROLL - VIDEO + L * $10, VIDEO_L0_HSCROLL - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_VSCROLL - VIDEO + L * $10, VIDEO_L0_VSCROLL - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_PALOFS - VIDEO + L * $10
                .byte   VIDEO_L0_CELLW - VIDEO + L * $10, VIDEO_L0_CELLH - VIDEO + L * $10 ; (2.12) today's text layer,
                .byte   VIDEO_L0_COLS - VIDEO + L * $10, VIDEO_L0_ROWS - VIDEO + L * $10   ;   whatever the console's
                .endrepeat
OREGS_SIZE      = * - oregs
        .assert VIDEO_L1 - VIDEO_L0 = $10, error, "oregs: the layers $10 apart"

; (2.12) A card without the list of modes (MODES 0) has one, as oo-2's hw/design.md ("Screen modes") says: its
; only timing, this entry (vd_entry), in MODEINFO's layout.
mi0:            .word   640, 480, 5994, 800, 525 ; WIDTH, HEIGHT, REFRESH, HTOTAL, VTOTAL
                .dword  25175          ; PCLK
                .byte   0, 10, 2, 32, 32, 0 ; FLAGS, SPRWRAP, DIRECT, SPRITES, SPRDIRECT, reserved
                .word   290            ; FETCHES
                .res    10             ; reserved
        .assert * - mi0 = VIDEO_MI_SIZE, error, "mi0: a mode's entry"

; The console's palette's first 16 entries, $0RGB: the PC's text colours.
palette:        .word   $0000, $000A, $00A0, $00AA, $0A00, $0A0A, $0A50, $0AAA
                .word   $0555, $055F, $05F5, $05FF, $0F55, $0F5F, $0FF5, $0FFF
K_PALETTE_BYTES   = * - palette
; (2.10) The second slice, entries 16-31, layer 1's with PALOFS 1 for console.s's scrollback bar: the PC's colours
; again but 1, black, since a colour of 0 is transparent: black on cyan is 1 on 3, the keys red 4.
                .word   $0000, $0000, $00A0, $00AA, $0A00, $0A0A, $0A50, $0AAA
                .word   $0555, $055F, $05F5, $05FF, $0F55, $0F5F, $0FF5, $0FFF
K_CONPAL_BYTES    = * - palette

; The console's font, the one the Makefile's CONSOLE_FONT chose, copied into the build as console.fnt: by default
; OO Term 8x16 (oodos2/fonts/ooterm/ooterm16.bin, derived from Terminus Font 4.48 by Dimitar Zhekov, under the SIL Open Font
; License 1.1: oodos2/fonts/README.md and OFL.TXT beside it); or IBM VGA 8x16, the ROM's (oo2/font/vga8x16.bin, from
; VileR's Ultimate Oldschool PC Font Pack, CC BY-SA 4.0: oo2/font/README.md). Neither is MIT as the rest of OODOS.
font:           .incbin "console.fnt"
        .assert * - font = K_FONT_SIZE, error, "font: 256 characters of 16 bytes"

s_video:        .byte   "video: ", 0
s_alone:        .byte   "; the console is COM1's alone", $0D, $0A, 0
s_nocard:       .byte   "the boot record names no video card", 0
s_gone:         .byte   "the card isn't the one the boot record names", 0
s_notready:     .byte   "the card's firmware isn't up", 0
s_failed:       .byte   "the card refused the kernel's start", 0
