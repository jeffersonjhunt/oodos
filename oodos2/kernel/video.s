; video.s: the video card's class driver (stage S12b, hw/future/s12b-video.md): the kernel's own start of the card
; at boot, the device protocol's command ring as the kernel drives it, and group $10, video, the calls a program
; makes (os.inc's VID_).
;
; The card is the OO-2's video card on the device protocol (oo-2's hw/design.md, "The device protocol" and "Video"):
; commands into its ring, each with the kernel's one tag, and their REPLYs read back by polling, one at a time (the
; kernel waits for each reply before it sends the next: single-tasking, D8, and no driver of an interrupt's sends to
; this card). Card memory is named by handles the kernel chooses: its own (K_H_ below) and the programs' surfaces,
; VID_SURF_FIRST up, one owner each.
;
; The start (S2's P3, done here: the kernel starts the card from FREEALL with its own font): the card found from the
; boot record's card table and checked on the bus, READY, CTRL's RESET (the rings emptied, the registers cleared),
; READY again, FREEALL (whatever the ROM left in card memory freed: its palette, font and text), then the console's
; palette (16 colours, held through the aperture), its font (the ROM's font, oo2/font/vga8x16.bin, carried in
; BOOT.BIN: CC BY-SA 4.0, oo2/font/README.md), copied in through the aperture and let go, and its text surface (80 x
; 30 cells, held through the aperture: console.s writes it), then the registers: layer 0 that text over that font,
; the display on.
;
; The display (VID_OPEN) is exclusive: one program at a time holds it, its process ID in vd_owner. While it does,
; the console is COM1's alone (console.s's sc_on clear), the program has a palette of its own (a copy of the
; console's at the open) and a sprite table, both the kernel's handles, held through the aperture, and the layers,
; the sprites and the border are the program's to set. VID_CLOSE, or the program's end however it ends (vid_end,
; from dev.s's dev_end, in oscall.s's prog_end: OS_EXIT, RTL, Break, BRK or COP), puts the console's screen back: its registers, its
; palette, its text where it was; the program's surfaces are unmapped then, and freed at its end.

        .include "kernel.inc"

TAG             = 1                    ; the kernel's tag for its commands (one at a time)
K_H_PAL         = $0040                ; the kernel's handles: the console's palette,
K_H_FONT        = $0041                ;   its font,
K_H_TEXT        = $0042                ;   its text surface,
K_H_UPAL        = $0043                ;   the display's palette while a program holds it,
K_H_USPR        = $0044                ;   and its sprite table
K_PAL_SIZE        = 512                  ; 256 entries of 2 bytes
K_SPR_SIZE        = 512                  ; 64 entries of 8 bytes
K_FONT_SIZE       = 4096                 ; 256 characters of 16 bytes
K_TEXT_SIZE       = 80 * 30 * 2          ; the console's cells
EV_ROOM         = 32                   ; a reply's bytes kept (its header and the first 24 of its payload)
ST_TIMEOUT      = $FF                  ; vd_stat: no reply within 1 s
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
vb_ptr:         .res    3              ; into its rings
vd_p:           .res    4              ; the caller's block (+3 kept 0)
vd_q:           .res    4              ; a buffer the block names (+3 kept 0)
vd_ap:          .res    4              ; into the aperture (+3 kept 0)

        .bss
vb_head:        .res    2              ; DP_CMDHEAD as the kernel last wrote it
vb_tail:        .res    2              ; DP_EVTTAIL as the kernel last wrote it
vb_rec:         .res    2              ; a record's length, aligned
vd_cmd:         .res    DP_REC_MAX     ; the command: its header, then its arguments
vd_ev:          .res    EV_ROOM        ; the reply
vd_stat:        .res    1              ; the last command's status (ST_TIMEOUT: no reply)
vd_up:          .res    1              ; bit 7: the card is up (vid_init's start went through)
vd_owner:       .res    1              ; the process ID holding the display, 0 none
vd_scr:         .res    1              ; sc_on as it was when the display was taken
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
vd_buf:         .res    VIN_SIZE       ; VID_INFO's answer, before it is copied out

        .code
        .a8
        .i16

; --- the start ------------------------------------------------------------------------------------------------------
; vid_init: the video card started by the kernel, the console's screen up on it (sc_on), or a line on COM1 saying why
; not (the console is then COM1's alone). A, X and Y changed.
vid_init:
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
        ldx     #0
        stx     vb_head
        stx     vb_tail
        jsr     vd_ready
        bcs     @nrdy
        ;  FREEALL: what the ROM left in card memory, gone.
        lda     #DP_FREEALL
        ldx     #0
        jsr     vd_hdr
        jsr     vd_do
        LCS     @fail
        ;  The console's palette, held through the aperture, its first 16 entries the PC's text colours.
        ldx     #K_H_PAL
        ldy     #K_PAL_SIZE
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        jsr     vd_alloc
        bcs     @fail
        ldx     #K_H_PAL
        jsr     vd_host
        bcs     @fail
        ldx     #2
:       lda     vd_ap,x
        sta     vd_pal,x
        dex
        bpl     :-
        ldy     #0
:       lda     palette,y
        sta     [vd_ap],y
        iny
        cpy     #K_PALETTE_BYTES
        bcc     :-
        ;  The font, copied in through the aperture, then let go of: the display reads it by its handle.
        ldx     #K_H_FONT
        ldy     #K_FONT_SIZE
        lda     #DP_MA_MAPPABLE
        jsr     vd_alloc
        bcs     @fail
        ldx     #K_H_FONT
        jsr     vd_host
        bcs     @fail
        ldy     #0
:       lda     font,y
        sta     [vd_ap],y
        iny
        cpy     #K_FONT_SIZE
        bcc     :-
        lda     #DP_MEM_UNMAP
        ldx     #K_H_FONT
        jsr     vd_hcmd
        bcs     @fail
        ;  The text surface, held through the aperture: console.s writes its cells there.
        ldx     #K_H_TEXT
        ldy     #K_TEXT_SIZE
        lda     #DP_MA_MAPPABLE
        jsr     vd_alloc
        bcs     @fail
        ldx     #K_H_TEXT
        jsr     vd_host
        bcs     @fail
        ldx     #2
:       lda     vd_ap,x
        sta     sc_cells,x
        dex
        bpl     :-
        jsr     scr_clear
        jsr     con_regs               ; shown: layer 0 the text over the font, the display on
        lda     #$80
        sta     vd_up
        sta     sc_on
        rts
@fail:  ldx     #.loword(s_failed)
@say:   ;  X: why not, on COM1.
        phx
        ldx     #.loword(s_video)
        jsr     k_puts
        plx
        jsr     k_puts
        ldx     #.loword(s_alone)
        jmp     k_puts

; vd_ready: READY waited for, 1 s at most. Carry set if it never came. A, X and Y changed.
vd_ready:
        jsr     k_ms_start
:       ldy     #DP_STATUS
        lda     [vb],y
        and     #DP_ST_READY
        bne     :+
        jsr     k_ms_late
        bcc     :-
        rts                            ; (carry set)
:       clc
        rts

; con_regs: the console's screen on the card's registers: its palette, the border black, layer 0 the console's text
; over its font, scrolled to the console's top row (sc_top), layer 1 and the sprites off and naming nothing, then
; CTRL last: the display and layer 0 on. A, X and Y changed.
con_regs:
        ldx     #0
:       A16                            ; (TAY moves all 16 bits: the offset's high byte 0)
        lda     regs,x                 ; an offset, then its value
        and     #$00FF
        tay
        A8
        lda     regs + 1,x
        sta     [vb],y
        inx
        inx
        cpx     #REGS_SIZE
        bcc     :-
        A16
        lda     sc_top
        and     #$00FF
        asl     a
        asl     a
        asl     a
        asl     a                      ; 16 lines a row
        ldy     #VIDEO_L0_VSCROLL - VIDEO
        sta     [vb],y                 ; low byte, then the high one, which takes it
        A8
        ldy     #VIDEO_CTRL - VIDEO
        lda     #VIDEO_ON_L0
        sta     [vb],y
        rts

; --- the command ring ------------------------------------------------------------------------------------------------
; vd_hdr: vd_cmd's header: the opcode A, X (8 bits wide) bytes of arguments, the kernel's tag, no flags. A, X kept.
vd_hdr:
        sta     vd_cmd + DP_CR_OP
        pha
        txa
        sta     vd_cmd + DP_CR_LEN
        lda     #TAG
        sta     vd_cmd + DP_CR_TAG
        stz     vd_cmd + DP_CR_FLAGS
        pla
        rts

; vd_alloc: MEM_ALLOC of handle X, Y bytes, flags A (DP_MA_). Carry set if it failed (vd_stat why). A, X, Y changed.
vd_alloc:
        pha
        A16
        stx     vd_cmd + DP_CR_ARGS
        sty     vd_cmd + DP_CR_ARGS + 2
        stz     vd_cmd + DP_CR_ARGS + 4
        A8
        pla
        sta     vd_cmd + DP_CR_ARGS + 6
        stz     vd_cmd + DP_CR_ARGS + 7
        lda     #DP_MEM_ALLOC
        ldx     #8
        jsr     vd_hdr
        jmp     vd_do

; vd_hcmd: the command A (MEM_FREE, MEM_UNMAP and the like) of handle X, its only argument. Carry set if it failed.
; A, X and Y changed.
vd_hcmd:
        stx     vd_cmd + DP_CR_ARGS    ; (X 16 bits: the handle's two bytes)
        ldx     #2
        jsr     vd_hdr
        jmp     vd_do

; vd_host: MEM_HOST of handle X: vd_ap its aperture address. Carry set if it failed. A, X and Y changed.
vd_host:
        lda     #DP_MEM_HOST
        jsr     vd_hcmd
        bcs     :+
        A16
        lda     vd_ev + DP_ER_DATA
        sta     vd_ap
        A8
        lda     vd_ev + DP_ER_DATA + 2
        sta     vd_ap + 2
        stz     vd_ap + 3
        clc
:       rts

; vd_do: the command in vd_cmd sent, and its reply waited for. Carry clear: done (status 0), the reply in vd_ev;
; carry set: the card refused it (vd_stat its status) or didn't answer within 1 s (vd_stat ST_TIMEOUT). A, X and Y
; changed.
vd_do:
        jsr     dp_send
        jmp     dp_reply

; dp_send: the command at vd_cmd (4 + its LEN bytes) into the ring at vb_head, a wrap marker first if it wouldn't
; fit before the ring's end, then DP_CMDHEAD, its high byte last: the doorbell. The ring is empty (each command's
; reply is waited for before the next), so there is always room. A, X and Y changed.
dp_send:
        A16
        lda     vd_cmd + DP_CR_LEN
        and     #$00FF
        clc
        adc     #DP_CR_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        sta     vb_rec
        clc
        adc     vb_head
        cmp     #DP_CMD_SIZE + 1
        bcc     :+
        lda     #DP_CMDRING            ; no room before the end: the marker, and on from 0
        clc
        adc     vb_head
        sta     vb_ptr
        A8
        lda     vb + 2
        sta     vb_ptr + 2
        lda     #DP_WRAP
        sta     [vb_ptr]
        A16
        stz     vb_head
:       lda     #DP_CMDRING
        clc
        adc     vb_head
        clc
        adc     vb                     ; (a block's offsets never carry into its bank)
        sta     vb_ptr
        lda     vd_cmd + DP_CR_LEN
        and     #$00FF
        clc
        adc     #DP_CR_HDR
        sta     vd_n                   ; the record's bytes
        A8
        lda     vb + 2
        sta     vb_ptr + 2
        ldy     #0
:       lda     vd_cmd,y
        sta     [vb_ptr],y
        iny
        cpy     vd_n
        bcc     :-
        A16
        lda     vb_head
        clc
        adc     vb_rec
        and     #DP_CMD_SIZE - 1
        sta     vb_head
        A8
        ldy     #DP_CMDHEAD
        lda     vb_head
        sta     [vb],y
        iny
        lda     vb_head + 1
        sta     [vb],y                 ; the doorbell
        rts

; dp_reply: events read until the REPLY tagged TAG, each copied (its first EV_ROOM bytes) into vd_ev and the tail
; moved past it. Carry clear: it came, status 0. Carry set: it failed (vd_stat its status), or nothing came within
; 1 s (vd_stat ST_TIMEOUT). A, X and Y changed.
dp_reply:
        jsr     k_ms_start
@poll:  ldy     #DP_EVTHEAD
        lda     [vb],y                 ; the low byte latches the high
        cmp     vb_tail
        bne     @got
        iny
        lda     [vb],y
        cmp     vb_tail + 1
        bne     @got
        jsr     k_ms_late
        bcc     @poll
        lda     #ST_TIMEOUT
        sta     vd_stat
        rts                            ; (carry set)
@got:   A16
        lda     #DP_EVTRING
        clc
        adc     vb_tail
        clc
        adc     vb
        sta     vb_ptr
        A8
        lda     vb + 2
        sta     vb_ptr + 2
        lda     [vb_ptr]
        cmp     #DP_WRAP
        bne     :+
        ldx     #0                     ; the wrap marker: on from 0
        stx     vb_tail
        bra     @poll
:       A16                            ; its bytes: the header and the payload, EV_ROOM at most (an event never
        ldy     #DP_ER_LEN             ;   crosses the ring's end, and nothing past the record is read)
        lda     [vb_ptr],y
        and     #$00FF
        clc
        adc     #DP_ER_HDR
        cmp     #EV_ROOM
        bcc     :+
        lda     #EV_ROOM
:       sta     vd_n
        A8
        ldy     #0
:       lda     [vb_ptr],y
        sta     vd_ev,y
        iny
        cpy     vd_n
        bcc     :-
        A16
        lda     vd_ev + DP_ER_LEN
        and     #$00FF
        clc
        adc     #DP_ER_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        clc
        adc     vb_tail
        and     #DP_EVT_SIZE - 1
        sta     vb_tail
        A8
        ldy     #DP_EVTTAIL
        lda     vb_tail
        sta     [vb],y
        iny
        lda     vb_tail + 1
        sta     [vb],y                 ; the room given back
        lda     vd_ev + DP_ER_KIND
        cmp     #DP_EV_REPLY
        LNE     @poll                  ; another event: not the one waited for
        lda     vd_ev + DP_ER_TAG
        cmp     #TAG
        LNE     @poll
        lda     vd_ev + DP_ER_STATUS
        sta     vd_stat
        cmp     #1                     ; carry set for any status but 0
        rts

; --- a program's end ------------------------------------------------------------------------------------------------
; vid_end: (dev.s's dev_end, from oscall.s's prog_end) program A has ended, however it ended: if it held the display, the console's screen
; back (vd_close); then every surface it made freed. A, X and Y changed.
vid_end:
        .a8
        .i16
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
@ret:   rts

; vd_close: the display given back: the console's registers (its palette, its text where it was, CTRL last), the
; holder's surfaces unmapped, the display's palette and sprite table freed, and the console's output on the screen
; again. A, X and Y changed.
vd_close:
        .a8
        .i16
        jsr     con_regs
        lda     #VIDEO_VSYNC           ; the console's registers taken (at the vertical blank) before anything the
        ldx     #0                     ;   display named is let go of
        jsr     vd_hdr
        jsr     vd_do
        lda     vd_scr
        sta     sc_on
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
        stz     vd_owner
        rts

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
        jsr     vd_hdr
        jsr     vd_do
        bcs     @copy
        A16
        lda     vd_ev + DP_ER_DATA + 4
        sta     vd_buf + VIN_FREE
        lda     vd_ev + DP_ER_DATA + 6
        sta     vd_buf + VIN_FREE + 2
        A8
@copy:  ldy     #0
:       lda     vd_buf,y
        sta     [vd_p],y
        iny
        cpy     vd_n
        bcc     :-
        jmp     vd_ok

; VID_OPEN: A reserved, 0. The display the caller's: its palette (the console's colours to start with) and its sprite
; table made, layers and sprites off with nothing named, the border 0, the display on (palette entry 0 showing); the
; console then COM1's alone. E_BUSY if anyone holds it already, the caller too.
vid_open:
        .a16
        .i16
        jsr     vd_enter
        A8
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
:       ldx     #K_H_UPAL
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
        ldy     #0                     ; the console's colours, to start with
:       lda     [vd_q],y
        sta     [vd_ap],y
        iny
        cpy     #K_PAL_SIZE
        bcc     :-
        ldx     #K_H_USPR
        ldy     #K_SPR_SIZE
        lda     #DP_MA_MAPPABLE | DP_MA_CLEAR
        jsr     vd_alloc
        bcs     @undo
        ldx     #K_H_USPR
        jsr     vd_host
        bcs     @undo2
        ldx     #2
:       lda     vd_ap,x
        sta     vd_uspr,x
        dex
        bpl     :-
        ;  The registers: blank first, then everything 0 but the display's palette and sprite table.
        ldy     #VIDEO_CTRL - VIDEO
        lda     #VCTRL_DISPLAY
        sta     [vb],y
        ldx     #0
:       A16
        lda     oregs,x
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
        A8
        jsr     vd_caller
        sta     vd_owner
        lda     sc_on
        sta     vd_scr
        stz     sc_on                  ; the console COM1's alone
        jmp     vd_ok
@undo2: lda     vd_stat
        pha
        lda     #DP_MEM_FREE
        ldx     #K_H_USPR
        jsr     vd_hcmd
        pla
        sta     vd_stat
@undo:  lda     vd_stat
        pha
        lda     #DP_MEM_FREE
        ldx     #K_H_UPAL
        jsr     vd_hcmd
        pla
        sta     vd_stat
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

; VID_ALLOC: A/Y the caller's block (VSB_BLOCK bytes at least). A surface made: SURF_ALLOC of its width, height,
; format and flags; its pitch and size into the block. A its number.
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
        and     #.loword(~(VSF_CLEAR | VSF_MAPPABLE))
        beq     :+
@bad:   jmp     vd_badarg
:       A8
        ldx     #0                     ; a free slot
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
        txa
        clc
        adc     #VID_SURF_FIRST
        sta     vd_cmd + DP_CR_ARGS    ; +0-1 the handle
        ldy     #VSB_WIDTH
        lda     [vd_p],y
        sta     vd_cmd + DP_CR_ARGS + 2
        ldy     #VSB_HEIGHT
        lda     [vd_p],y
        sta     vd_cmd + DP_CR_ARGS + 4
        ldy     #VSB_FORMAT
        lda     [vd_p],y
        sta     vd_cmd + DP_CR_ARGS + 6 ; +6 the format (its high byte 0, over +7)
        ldy     #VSB_FLAGS
        lda     [vd_p],y
        A8
        sta     vd_cmd + DP_CR_ARGS + 7 ; +7 the flags
        lda     #VIDEO_SURF_ALLOC
        ldx     #8
        jsr     vd_hdr
        jsr     vd_do
        bcc     :+
        jmp     vd_cerr
:       ldx     vd_slot
        jsr     vd_caller
        sta     vs_own,x
        A16
        lda     vd_ev + DP_ER_DATA     ; the pitch
        ldy     #VSB_PITCH
        sta     [vd_p],y
        lda     vd_ev + DP_ER_DATA + 2 ; the size
        ldy     #VSB_BYTES
        sta     [vd_p],y
        lda     vd_ev + DP_ER_DATA + 4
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
        jsr     vd_surf0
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
:       cmp     dr_tab,x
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
        lda     dr_tab + 2,x           ; the first offset ($FF none)
        jsr     @need
        bcs     @bad
        lda     dr_tab + 3,x           ; the second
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
        sta     vd_cmd + DP_CR_ARGS,y
        iny
        cpy     vd_n
        bcc     :-
@check: A16
        ldx     vd_slot
        lda     dr_tab + 2,x
        jsr     @own
        bcs     @ret
        ldx     vd_slot
        lda     dr_tab + 3,x
        jsr     @own
        bcs     @ret
        ldx     vd_slot
        lda     dr_tab,x
        A8
        ldx     vd_n
        jsr     vd_hdr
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
        lda     #6                     ; DRAWTEXT's font at +6: 0 is the console's
        tay
        lda     vd_cmd + DP_CR_ARGS,y
        bne     @surf
        lda     #K_H_FONT
        sta     vd_cmd + DP_CR_ARGS,y
@ok:    clc
        rts
:       tay
        lda     vd_cmd + DP_CR_ARGS,y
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
        ldx     k_cur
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

; vd_cerr: back with the card's refusal (vd_stat) as D1's error (cerr_). Any widths in; A16 out.
vd_cerr:
        A8
        lda     vd_stat
        ldx     #0
:       cmp     cerr_card,x
        beq     :+
        inx
        cpx     #CERR_N
        bcc     :-
:       A16                            ; (X CERR_N if it isn't listed: E_IO)
        txa
        asl     a
        tax
        lda     cerr_os,x
        sec
        rts

        .rodata
; The group's table (oscall.s's grp_tab names it): its operations in os.inc's order.
g_vid:          .word   .loword(vid_info), .loword(vid_open), .loword(vid_close), .loword(vid_alloc)
                .word   .loword(vid_free), .loword(vid_map), .loword(vid_unmap), .loword(vid_palset)
                .word   .loword(vid_palget), .loword(vid_layer), .loword(vid_display), .loword(vid_sprites)
                .word   .loword(vid_draw)
VID_OPS         = (* - g_vid) / 2
        .assert VID_INFO = $1000 && VID_OPEN = $1001 && VID_CLOSE = $1002 && VID_ALLOC = $1003, error, "g_vid"
        .assert VID_FREE = $1004 && VID_MAP = $1005 && VID_UNMAP = $1006 && VID_PALSET = $1007, error, "g_vid"
        .assert VID_PALGET = $1008 && VID_LAYER = $1009 && VID_DISPLAY = $100A, error, "g_vid"
        .assert VID_SPRITES = $100B && VID_DRAW = $100C, error, "g_vid: os.inc's group $10"
        .assert VSP_SIZE = VPB_SIZE && VSP_FIRST = VPB_FIRST && VSP_COUNT = VPB_COUNT && VSP_BUF = VPB_BUF, error, "vd_range"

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

; The registers VID_OPEN writes 0, each byte (a 16-bit register's low, then its high): the border, the sprites'
; images and FULL, both layers whole.
oregs:          .byte   VIDEO_BORDER - VIDEO, VIDEO_SPRIMG - VIDEO, VIDEO_SPRIMG - VIDEO + 1, VIDEO_SPRCTL - VIDEO
                .repeat 2, L
                .byte   VIDEO_L0_CONFIG - VIDEO + L * $10
                .byte   VIDEO_L0_MAP - VIDEO + L * $10, VIDEO_L0_MAP - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_TILE - VIDEO + L * $10, VIDEO_L0_TILE - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_HSCROLL - VIDEO + L * $10, VIDEO_L0_HSCROLL - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_VSCROLL - VIDEO + L * $10, VIDEO_L0_VSCROLL - VIDEO + L * $10 + 1
                .byte   VIDEO_L0_PALOFS - VIDEO + L * $10
                .endrepeat
OREGS_SIZE      = * - oregs

; The console's palette's first 16 entries, $0RGB: the PC's text colours.
palette:        .word   $0000, $000A, $00A0, $00AA, $0A00, $0A0A, $0A50, $0AAA
                .word   $0555, $055F, $05F5, $05FF, $0F55, $0F5F, $0FF5, $0FFF
K_PALETTE_BYTES   = * - palette

; The console's font: the ROM's, IBM VGA 8x16 from VileR's Ultimate Oldschool PC Font Pack, CC BY-SA 4.0 (not MIT
; as the rest of OODOS: oo2/font/README.md and its licence beside it), carried whole from oo-2 by tools/oo2_refresh.py.
font:           .incbin "font/vga8x16.bin"
        .assert * - font = K_FONT_SIZE, error, "font: 256 characters of 16 bytes"

s_video:        .byte   "video: ", 0
s_alone:        .byte   "; the console is COM1's alone", $0D, $0A, 0
s_nocard:       .byte   "the boot record names no video card", 0
s_gone:         .byte   "the card isn't the one the boot record names", 0
s_notready:     .byte   "the card's firmware isn't up", 0
s_failed:       .byte   "the card refused the kernel's start", 0
