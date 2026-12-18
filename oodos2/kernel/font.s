; font.s: the font manager, group $05 (OODOS 2.9, interface 1; the design: hw/future/font-manager.md, sections 4
; and 5, in oodos's history). Fonts installed in SYSTEM:/System/Fonts (<family>/<W>x<H>.PSF, PSF2 files made by
; tools/oo2font.py) are loaded into the video card's memory when a program first opens one, and kept there when it is
; closed, so the next open costs a look in a table, not a disk trip. A font's number is its card handle, FNT_FIRST
; up: entry n of the table is handle FNT_FIRST + n, and entry 0, FNT_BUILTIN, is the console's font BOOT.BIN carries
; (video.s's font, OO Term 8x16), which video.s loads at boot and this file never drops.
;
; Beside the video driver, sharing its lock (vd_lk: every call of the group is made under it, as video.s's w_vid
; makes its own) and its card commands (vd_alloc, vd_hcmd, vd_do): the fonts are the card's handles, the console's
; layer is the driver's, and a program's end already passes through video.s's vid_end, which gives its fonts back
; here (fnt_end).
;
; The table, in the kernel's far bank (FARBSS): FNT_MAX records of FR_SIZE bytes, each a font on the card (FRF_HELD):
; its family or path as first opened, its cell, how many programs have it open (FR_USERS: its pairs) and when it was
; last opened (FR_LAST, a count of opens). The pairs: a program that has a font open is a pair of the entry and its
; process ID; a second open by the same program is the same pair. A font is in use while a pair names it or it is the
; console's (FHF_CONSOLE); otherwise it is unused, kept for the next open while the cache's budget (fn_kb, FNT_CACHE)
; allows, and given up least recently opened first (fn_trim): when a close or a program's end takes the unused fonts
; past the budget, when the table is full, and when the card refuses an allocation for room, the kernel's own here or
; a program's VID_ALLOC (video.s, through fn_giveway). Never the built-in, the console's or one in use.
;
; A load (fn_load): the file opened by the kernel for the caller (fs.s's ofs_kcall, on the caller's process, as
; fload.s reads a program's file), its 32-byte header checked (E_BADFONT for a file OODOS doesn't load, E_UNSUPP for
; a cell larger than 8 x 16), its glyphs read into fn_buf, the file closed; then 4,096 bytes of card memory (MEM_ALLOC,
; not mappable: no program writes a font) and the glyphs written into it through the card's DP_DATA (MEM_WRITE), each
; glyph at 16-byte steps, the rows below its height 0, so any cell font is a text layer's font as the card reads one.

        .include "kernel.inc"
        .macpack longbranch

FR_NAME         = 0                    ; 56: the family or path, 0-ended (FNT_NAME_MAX characters at most)
FR_W            = 56                   ; 1: the cell's width
FR_H            = 57                   ; 1: its height
FR_USERS        = 58                   ; 1: the pairs naming it
FR_FLAGS        = 59                   ; 1: FRF_HELD, and FNT_HELD's FHF_ bits
FR_LAST         = 60                   ; 4: fn_clk at its last open
FR_SIZE         = 64
        .assert FR_W = FNT_NAME_MAX + 1, error, "FR_NAME: FNT_NAME_MAX characters and the 0"
FRF_HELD        = $80                  ; the entry is a font on the card
FN_PAIRS        = 256                  ; the pairs (a font open by a program) at once
FN_GLYPHS       = 4096                 ; a font's card memory: 256 glyphs of 16 bytes
FN_PATHLEN      = 96                   ; fn_path's room: "SYSTEM:/System/Fonts/", a family, "/", "8x16.PSF", 0

        .zeropage
fn_p:           .res    4              ; the caller's block (+3 kept 0)
fn_q:           .res    4              ; a string the caller names (+3 kept 0)

        .bss
fn_conh:        .res    2              ; the console's font: its number (video.s's con_regs names it as layer 0's TILE)
fn_kb:          .res    2              ; the cache's budget, in KB (FNT_CACHE)
fn_clk:         .res    4              ; opens counted: each open's FR_LAST
fn_a:           .res    2              ; the caller's A and Y, as it gave them
fn_y:           .res    2
fn_i:           .res    2              ; an entry
fn_j:           .res    2              ;   another (a scan's)
fn_best:        .res    4              ; fn_lru's oldest FR_LAST
fn_n:           .res    2              ; a count
fn_len:         .res    2              ; fn_nm's characters
fn_w:           .res    1              ; the cell asked for (0: any), then the file's
fn_h:           .res    1
fn_isp:         .res    1              ; bit 7: fn_nm is a path, not a family
fn_me:          .res    1              ; the caller's process ID
fn_r:           .res    1              ; a glyph's row; a character, for fn_same
fn_busy:        .res    1              ; FNT_FORGET's: a copy in use stays
fn_nm:          .res    FNT_NAME_MAX + 1 ; a family or path, as the caller gave it
fn_path:        .res    FN_PATHLEN     ; the file's path
fn_hd:          .res    32             ; its PSF2 header
fn_opb:         .res    OPB_SIZE       ; FS_OPEN's block (fs.s's ofs_kcall: in the kernel's bank)
fn_rw:          .res    RWB_SIZE       ; FS_READ's
fn_sk:          .res    SKB_SIZE       ; FS_SEEK's
fn_fh:          .res    2              ; the file's handle
fn_e:           .res    2              ; an error kept while the file is closed
fn_ans:         .res    FHB_SIZE       ; FNT_INFO's and FNT_HELD's answers, before they are copied out
        .assert FHB_SIZE >= FNI_SIZE, error, "fn_ans: room for FNT_INFO's answer"

        .segment "FARBSS": far         ; (P6a) bank 2, by long addressing
fn_tab:         .res    FNT_MAX * FR_SIZE ; the fonts
fp_ent:         .res    FN_PAIRS       ; a pair's entry + 1, 0 a free pair
fp_pid:         .res    FN_PAIRS       ;   its process ID
fn_buf:         .res    FN_GLYPHS      ; a font's glyphs as its file has them

        .code
        .a8
        .i16

; fnt_init: (video.s's vid_init, first) the manager as at boot: entry 0 the built-in font, OO Term 8x16, the console's;
; the budget FNT_CACHE_DEF. The card's handle for it is video.s's to make. A, X and Y changed.
fnt_init:
        .a8
        .i16
        A16
        lda     #FNT_BUILTIN
        sta     fn_conh
        lda     #FNT_CACHE_DEF
        sta     fn_kb
        A8
        ldx     #0
:       lda     s_builtin,x
        sta     f:fn_tab + FR_NAME,x
        inx
        cpx     #S_BUILTIN_LEN
        bcc     :-
        lda     #8
        sta     f:fn_tab + FR_W
        lda     #16
        sta     f:fn_tab + FR_H
        lda     #FRF_HELD | FHF_BUILTIN | FHF_CONSOLE
        sta     f:fn_tab + FR_FLAGS
        rts

; fnt_end: (video.s's vid_end, under the card's lock) program A (8 bits) has ended: its pairs dropped, then the cache
; trimmed to its budget. A, X and Y changed.
fnt_end:
        .a8
        .i16
        sta     fn_me
        ldx     #0
@each:  lda     f:fp_ent,x
        beq     @next
        lda     f:fp_pid,x
        cmp     fn_me
        bne     @next
        jsr     fn_unpair
@next:  inx
        cpx     #FN_PAIRS
        bcc     @each
        A16
        jsr     fn_trim
        A8
        rts

; fn_unpair: pair X dropped, its entry's users one fewer. A8 XY16; A changed, X kept.
fn_unpair:
        .a8
        .i16
        phx
        lda     f:fp_ent,x
        dec     a
        A16
        and     #$00FF
        pha
        A8
        lda     #0
        sta     f:fp_ent,x
        A16
        pla
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_USERS,x
        dec     a
        sta     f:fn_tab + FR_USERS,x
        plx
        rts

; fn_giveway: (video.s's VID_ALLOC, refused by the card for room) the least recently opened unused font freed, for
; the allocation to be asked again. Carry clear if one was; set if none is unused. A16 XY16; A, X and Y changed.
fn_giveway:
        .a16
        .i16
        jsr     fn_lru
        bcs     :+
        jsr     fn_drop
        clc
:       rts

; fn_mine: A (16 bits) a font number: carry clear if the caller has it open, X its pair and fn_i its entry; else
; carry set, A E_NOTFOUND. (video.s's VID_LAYER and VID_DRAW too.) A16 XY16; Y changed.
fn_mine:
        .a16
        .i16
        sec
        sbc     #FNT_FIRST
        cmp     #FNT_MAX
        bcs     @not
        sta     fn_i
        A8
        jsr     vd_caller
        sta     fn_me
        lda     fn_i
        inc     a                      ; (fp_ent's: the entry + 1)
        ldx     #0
:       cmp     f:fp_ent,x
        bne     @next
        pha
        lda     f:fp_pid,x
        cmp     fn_me
        beq     @yes
        pla
@next:  inx
        cpx     #FN_PAIRS
        bcc     :-
        A16
@not:   lda     #E_NOTFOUND
        sec
        rts
        .a8
@yes:   pla
        A16
        clc
        rts

; fn_rec: X entry A's record (A16, 0-FNT_MAX-1), its offset in fn_tab. A16 XY16; A changed.
fn_rec:
        .a16
        .i16
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        .assert FR_SIZE = 64, error, "fn_rec: 64 bytes a record"
        tax
        rts

; fn_unused: carry clear if entry fn_j is an unused font (on the card, not the built-in or the console's, no
; users), X its record. A16 XY16; A changed.
fn_unused:
        .a16
        .i16
        lda     fn_j
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        and     #FRF_HELD | FHF_BUILTIN | FHF_CONSOLE
        cmp     #FRF_HELD
        bne     @no
        lda     f:fn_tab + FR_USERS,x
        bne     @no
        A16
        clc
        rts
@no:    A16
        sec
        rts

; fn_lru: carry clear, A the unused font opened least recently; carry set if none is unused. A16 XY16; X, Y changed.
fn_lru:
        .a16
        .i16
        lda     #$FFFF
        sta     fn_best
        sta     fn_best + 2
        sta     fn_n                   ; (the one found: $FFFF none)
        stz     fn_j
@each:  jsr     fn_unused
        bcs     @next
        lda     f:fn_tab + FR_LAST + 2,x ; older than the oldest yet: FR_LAST < fn_best
        cmp     fn_best + 2
        bne     :+
        lda     f:fn_tab + FR_LAST,x
        cmp     fn_best
:       bcs     @next
        lda     f:fn_tab + FR_LAST,x
        sta     fn_best
        lda     f:fn_tab + FR_LAST + 2,x
        sta     fn_best + 2
        lda     fn_j
        sta     fn_n
@next:  inc     fn_j
        lda     fn_j
        cmp     #FNT_MAX
        bcc     @each
        lda     fn_n
        cmp     #$FFFF
        beq     :+
        clc
        rts
:       sec
        rts

; fn_drop: entry A's font given up: its card memory freed (MEM_FREE: a failure leaves nothing to do) and its record
; emptied. A16 XY16; A, X and Y changed.
fn_drop:
        .a16
        .i16
        pha
        jsr     fn_rec
        A8
        lda     #0
        sta     f:fn_tab + FR_FLAGS,x
        sta     f:fn_tab + FR_USERS,x
        sta     f:fn_tab + FR_NAME,x
        A16
        pla
        clc
        adc     #FNT_FIRST
        tax
        A8
        lda     #DP_MEM_FREE
        jsr     vd_hcmd
        A16
        rts

; fn_trim: unused fonts given up, least recently opened first, until they hold no more than the budget. A16 XY16;
; A, X and Y changed.
fn_trim:
        .a16
        .i16
@again: stz     fn_n                   ; the unused fonts, counted
        stz     fn_j
:       jsr     fn_unused
        bcs     :+
        inc     fn_n
:       inc     fn_j
        lda     fn_j
        cmp     #FNT_MAX
        bcc     :--
        lda     fn_n                   ; their KB: 4 each
        asl     a
        asl     a
        cmp     fn_kb
        beq     @ret
        bcc     @ret
        jsr     fn_lru
        bcs     @ret
        jsr     fn_drop
        bra     @again
@ret:   rts

; fn_touch: entry fn_i opened now: its FR_LAST the next count. A16 XY16; A and X changed.
fn_touch:
        .a16
        .i16
        inc     fn_clk
        bne     :+
        inc     fn_clk + 2
:       lda     fn_i
        jsr     fn_rec
        lda     fn_clk
        sta     f:fn_tab + FR_LAST,x
        lda     fn_clk + 2
        sta     f:fn_tab + FR_LAST + 2,x
        rts

; --- group $05: the calls ---------------------------------------------------------------------------------------------
; Each handler is entered as video.s's are, by w_fnt under the card's lock: A, X and Y 16 bits, A the caller's A and
; Y its Y, the kernel's D and data bank; back with carry clear and the result in A, or carry set and the error in A.

; FNT_INFO: A/Y the caller's block, FNI_LEN its room (2 at least). Filled with as much as fits. A 0. With no video card
; no fonts are held.
fnt_info:
        .a16
        .i16
        jsr     fn_enter
        jsr     fn_block
        lda     [fn_p]
        cmp     #2
        bcs     :+
        jmp     fn_badarg
:       ldx     #FNI_SIZE - 2
:       stz     fn_ans,x
        dex
        dex
        bpl     :-
        lda     #OS_IFACE_FNT
        sta     fn_ans + FNI_IFACE
        jsr     fn_con8                ; (2.12) FNT_CONSOLE's answer: 8 wide
        sta     fn_ans + FNI_CONSOLE
        lda     #FNT_MAX
        sta     fn_ans + FNI_MAX
        lda     fn_kb                  ; the budget: KB x 1,024
        xba
        and     #$FF00
        asl     a
        asl     a
        sta     fn_ans + FNI_BUDGET
        lda     fn_kb
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     fn_ans + FNI_BUDGET + 2
        A8
        bit     vd_up
        A16
        bpl     @copy
        stz     fn_j
@each:  lda     fn_j
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        bpl     @next                  ; (FRF_HELD: bit 7)
        A16
        inc     fn_ans + FNI_HELD
        A8
        and     #FHF_CONSOLE
        ora     f:fn_tab + FR_USERS,x
        beq     @next
        A16
        inc     fn_ans + FNI_INUSE
@next:  A16
        inc     fn_j
        lda     fn_j
        cmp     #FNT_MAX
        bcc     @each
        lda     fn_ans + FNI_HELD      ; their card memory: 4,096 bytes each
        xba
        and     #$FF00
        asl     a
        asl     a
        asl     a
        asl     a
        sta     fn_ans + FNI_BYTES
        lda     fn_ans + FNI_HELD
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     fn_ans + FNI_BYTES + 2
@copy:  lda     #FNI_SIZE
        jmp     fn_out

; FNT_OPEN: A/Y the caller's block (FOB_SIZE bytes at least): the font FOB_NAME names, a family at FOB_WIDTH x
; FOB_HEIGHT (0: 8 and 16) in SYSTEM:/System/Fonts, or a path (a name holding : or /), opened by the caller: found on
; the card, or loaded (FNF_LOADED). The block's FOB_FONT, FOB_FWIDTH, FOB_FHEIGHT and FOB_FLAGS filled; A the number.
fnt_open:
        .a16
        .i16
        jsr     fn_enter
        jsr     fn_block
        lda     [fn_p]
        cmp     #FOB_SIZE
        bcs     :+
        jmp     fn_badarg
:       A8
        bit     vd_up
        bmi     :+
        jmp     fn_nodev
:       A16
        ldy     #FOB_NAME
        lda     [fn_p],y
        sta     fn_q
        iny
        iny
        lda     [fn_p],y
        and     #$00FF
        sta     fn_q + 2
        jsr     fn_name
        bcc     :+
        rts
:       A8
        ldy     #FOB_WIDTH
        lda     [fn_p],y
        sta     fn_w
        iny
        lda     [fn_p],y
        sta     fn_h
        bit     fn_isp                 ; a family: 0 is 8 wide, 16 high
        bmi     :++
        lda     fn_w
        bne     :+
        lda     #8
        sta     fn_w
:       lda     fn_h
        bne     :+
        lda     #16
        sta     fn_h
:       lda     fn_w                   ; larger than a cell: not loaded
        cmp     #9
        bcs     @unsupp
        lda     fn_h
        cmp     #17
        bcc     :+
@unsupp:
        A16
        lda     #E_UNSUPP
        sec
        rts
        .a8
:       ;  On the card already: the same name (in either case) and cell.
        A16
        stz     fn_i
@look:  lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        bpl     @lnext
        lda     fn_w
        beq     :+
        cmp     f:fn_tab + FR_W,x
        bne     @lnext
:       lda     fn_h
        beq     :+
        cmp     f:fn_tab + FR_H,x
        bne     @lnext
:       jsr     fn_same
        jcc     @hit
@lnext: A16
        inc     fn_i
        lda     fn_i
        cmp     #FNT_MAX
        bcc     @look
        ;  Not on the card: a pair's room first, then an entry (a free one, or the oldest unused given up), then the load.
        jsr     fn_pfree
        bcc     :+
        jmp     fn_full
:       lda     #1
        sta     fn_i
:       lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        A16
        bpl     @free
        inc     fn_i
        lda     fn_i
        cmp     #FNT_MAX
        bcc     :-
        jsr     fn_lru
        bcc     :+
        jmp     fn_full
:       sta     fn_i
        jsr     fn_drop
@free:  jsr     fn_load
        bcc     :+
        rts
:       lda     fn_i                   ; the entry: its name, cell and flags
        jsr     fn_rec
        ldy     #0
        A8
:       lda     fn_nm,y
        sta     f:fn_tab + FR_NAME,x
        inx
        iny
        cpy     #FNT_NAME_MAX + 1
        bcc     :-
        A16
        lda     fn_i
        jsr     fn_rec
        A8
        lda     fn_w
        sta     f:fn_tab + FR_W,x
        lda     fn_h
        sta     f:fn_tab + FR_H,x
        lda     #0
        sta     f:fn_tab + FR_USERS,x
        lda     fn_isp
        and     #$80
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a                      ; FHF_PATH ($04) from bit 7
        .assert FHF_PATH = $80 >> 5, error, "fnt_open: FHF_PATH"
        ora     #FRF_HELD
        sta     f:fn_tab + FR_FLAGS,x
        lda     #<FNF_LOADED
        bra     @pair
@hit:   lda     #0                     ; (A8) no flags: found
@pair:  pha
        A16
        jsr     fn_pair                ; (a hit may find the pairs full)
        bcc     :+
        A8
        pla
        jmp     fn_full
        .a16
:       jsr     fn_touch
        lda     fn_i
        jsr     fn_rec
        A8
        ldy     #FOB_FWIDTH
        lda     f:fn_tab + FR_W,x
        sta     [fn_p],y
        iny
        lda     f:fn_tab + FR_H,x
        sta     [fn_p],y
        ldy     #FOB_FLAGS
        pla
        sta     [fn_p],y
        iny
        lda     #0
        sta     [fn_p],y
        A16
        lda     fn_i
        clc
        adc     #FNT_FIRST
        ldy     #FOB_FONT
        sta     [fn_p],y
        clc
        rts

; FNT_CLOSE: A a font the caller has open, closed: unused if no one else has it open, and kept (fn_trim). A 0.
fnt_close:
        .a16
        .i16
        jsr     fn_enter
        lda     fn_a
        jsr     fn_mine
        bcc     :+
        rts
:       A8
        jsr     fn_unpair
        A16
        jsr     fn_trim
        jmp     fn_ok

; FNT_HELD: A/Y the caller's block, FHB_LEN its room (6 at least): the FHB_INDEXth font on the card (from 0), its
; number, cell, users, flags and name, as much as fits. E_NOTFOUND past the last. A 0.
fnt_held:
        .a16
        .i16
        jsr     fn_enter
        jsr     fn_block
        lda     [fn_p]
        cmp     #6
        bcs     :+
        jmp     fn_badarg
:       ldy     #FHB_INDEX
        lda     [fn_p],y
        sta     fn_n
        A8
        bit     vd_up
        A16
        bpl     @none
        stz     fn_i
@each:  lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        A16
        bpl     @next
        lda     fn_n
        beq     @this
        dec     fn_n
@next:  inc     fn_i
        lda     fn_i
        cmp     #FNT_MAX
        bcc     @each
@none:  lda     #E_NOTFOUND
        sec
        rts
@this:  ldy     #FHB_INDEX
        lda     [fn_p],y
        sta     fn_ans + FHB_INDEX
        lda     fn_i
        clc
        adc     #FNT_FIRST
        sta     fn_ans + FHB_FONT
        A8
        lda     f:fn_tab + FR_W,x
        sta     fn_ans + FHB_WIDTH
        lda     f:fn_tab + FR_H,x
        sta     fn_ans + FHB_HEIGHT
        lda     f:fn_tab + FR_USERS,x
        sta     fn_ans + FHB_USERS
        lda     f:fn_tab + FR_FLAGS,x
        and     #FHF_BUILTIN | FHF_CONSOLE | FHF_PATH
        sta     fn_ans + FHB_FLAGS
        ldy     #0                     ; the name, cut to 31 characters, 0-padded
:       lda     f:fn_tab + FR_NAME,x
        beq     :+
        sta     fn_ans + FHB_NAME,y
        inx
        iny
        cpy     #31
        bcc     :-
:       lda     #0
:       sta     fn_ans + FHB_NAME,y
        iny
        cpy     #32
        bcc     :-
        A16
        lda     #FHB_SIZE
        jmp     fn_out

; FNT_CONSOLE: A a font the caller has open and 8 wide, made the console's (the console holds a use of its own): shown
; at once on layer 0 if no program holds the display, else when it is given back; or $FFFF, only to ask. A the
; console's font before. (2.12, oodos issue 93) Made the console's by fn_term, so the terminal's size follows its
; height (OO Term 8x14: 80 x 34). The answer, asked or before, is the terminal's font if it is 8 wide, else the
; built-in (fn_con8): a font 8 wide and 16 high at most, as 2.x programs have had it; CON_FONT gives any. (2.12,
; oodos issue 131) On a card without the text layer's settings (fn_816), 8 x 16 only: another is E_BADARG.
fnt_console:
        .a16
        .i16
        jsr     fn_enter
        A8
        bit     vd_up
        bmi     :+
        jmp     fn_nodev
:       A16
        lda     fn_a
        cmp     #$FFFF
        bne     :+
        jmp     fn_con8
:       jsr     fn_mine
        bcc     :+
        rts
:       lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_W,x
        cmp     #8
        bne     :+
        jsr     fn_816                 ; (2.12, oodos issue 131) 8 x 16 alone, on a card without CELLS
        A16
        bcc     :++
:       jmp     fn_badarg
:       jsr     fn_term
        bcs     :+
        jsr     fn_8                   ; (the one before, as this call has always given it)
:       rts

; CON_FONT: (2.12, oodos issue 93; the console group's, interface 6, by w_cfont under the card's lock) A a font the
; caller has open, of a cell the screen shows (4 wide and 4 high at least: the font manager's fonts are 8 x 16 at
; most), made the terminal's (fn_term): the size follows it; or $FFFF, only to ask. A the terminal's font before, of
; any cell. E_NODEV with no video card; E_NOTFOUND not a font the caller has open; E_BADARG a cell too small, or
; (oodos issue 131) a cell other than 8 x 16 on a card without the text layer's settings (fn_816); E_NOMEM the card's
; memory refused the new size (nothing changed).
fnt_cfont:
        .a16
        .i16
        jsr     fn_enter
        A8
        bit     vd_up
        bmi     :+
        jmp     fn_nodev
:       A16
        lda     fn_a
        cmp     #$FFFF
        bne     :+
        lda     fn_conh
        clc
        rts
:       jsr     fn_mine
        bcc     :+
        rts
:       lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_W,x
        cmp     #TZ_CMIN
        bcc     :+
        lda     f:fn_tab + FR_H,x
        cmp     #TZ_CMIN
        bcc     :+
        jsr     fn_816                 ; (oodos issue 131) 8 x 16 alone, on a card without CELLS
        A16
        bcs     :+
        jmp     fn_term
:       jmp     fn_badarg

; fn_816: (2.12, oodos issue 131) carry set if the video card has no text layer settings (DP_FEATURES's byte 2
; without VIDEO_F_CELLS: a card made before oo-2's configurable text layer, such as the Mac app 1.4's) and the font
; at fn_tab's entry X isn't 8 x 16, the only cell that card draws; else carry clear. Without this, OODOS would lay
; the terminal out for the font's cell while the card drew 8 x 16 cells: a scrambled screen. A8 XY16; A changed.
fn_816:
        .a8
        .i16
        phy
        ldy     #DP_FEATURES + 2
        lda     [vb],y
        ply
        and     #VIDEO_F_CELLS
        bne     @ok
        lda     f:fn_tab + FR_W,x
        cmp     #8
        bne     @no
        lda     f:fn_tab + FR_H,x
        cmp     #16
        bne     @no
@ok:    clc
        rts
@no:    sec
        rts

; fn_term: (2.12) the caller's font, entry fn_i, made the terminal's: TERM.BIN's TE_SIZE given its cell (4 x 4 at
; least: a font under 4 either way shows in a cell of 4) and its number, under the console lock (after the card's, as
; VID_OPEN takes them), which lays the screen out afresh at the new size; then the console's use of it (FHF_CONSOLE)
; moved to it, and, if the size changed, a report due to the programs that asked (console.s's cz_note). Without
; TERM.BIN, the font alone, on layer 0, in the cell it has (as before 2.12). Carry clear and A the terminal's font
; before; carry set and A E_NOMEM if the card refused (nothing changed). A16 XY16; A, X and Y changed.
fn_term:
        .a16
        .i16
        lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_W,x
        cmp     #TZ_CMIN
        bcs     :+
        lda     #TZ_CMIN
:       sta     tz_w
        lda     f:fn_tab + FR_H,x
        cmp     #TZ_CMIN
        bcs     :+
        lda     #TZ_CMIN
:       sta     tz_h
        stz     tz_bad
        A16
        lda     fn_i
        clc
        adc     #FNT_FIRST
        sta     tz_font
        A8
        bit     term_up
        bpl     @old
        jsr     cl_take
        jsl     TERM_BASE + OFH_ENTRY + TE_SIZE
        jsr     cl_drop
        bit     tz_bad
        bpl     @set
        A16
        lda     #E_NOMEM
        sec
        rts
@old:   lda     vd_owner               ; (no TERM.BIN: shown now, unless a program holds the display)
        bne     @set
        A16
        lda     tz_font
        ldy     #VIDEO_L0_TILE - VIDEO
        sta     [vb],y                 ; (low, then the high byte, which takes it)
@set:   A16
        lda     fn_conh                ; the one before: no longer the console's
        pha
        sec
        sbc     #FNT_FIRST
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        and     #.lobyte(~FHF_CONSOLE)
        sta     f:fn_tab + FR_FLAGS,x
        A16
        lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        ora     #FHF_CONSOLE
        sta     f:fn_tab + FR_FLAGS,x
        A16
        lda     tz_font
        sta     fn_conh
        A8
        bit     tz_bad
        bvc     :+
        jsr     cz_note                ; (the size changed)
:       A16
        jsr     fn_trim
        pla
        clc
        rts

; fn_con8: (2.12) A (16 bits) the terminal's font if it is 8 wide, else the built-in: the console's font as FNT_CONSOLE,
; FNI_CONSOLE and DRAWTEXT's font 0 give it, one that fits an 8 x 16 cell. Carry clear. A16 XY16; X changed.
fn_con8:
        .a16
        .i16
        lda     fn_conh
        ; (on into fn_8)

; fn_8: A (16 bits) the font A if it is 8 wide, else FNT_BUILTIN. Carry clear. A16 XY16; X changed.
fn_8:
        .a16
        .i16
        pha
        sec
        sbc     #FNT_FIRST
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_W,x
        cmp     #8
        A16
        beq     :+
        pla
        lda     #FNT_BUILTIN
        clc
        rts
:       pla
        clc
        rts

; FNT_FORGET: A/Y a family or path, 0-ended: its unused copies on the card, of any cell, given up, so that the next
; open reads its file again. E_BUSY if a copy is in use (it stays; the unused ones go all the same). A 0.
fnt_forget:
        .a16
        .i16
        jsr     fn_enter
        lda     fn_a
        sta     fn_q
        lda     fn_y
        and     #$00FF
        sta     fn_q + 2
        jsr     fn_name
        bcc     :+
        rts
:       A8
        stz     fn_busy
        bit     vd_up
        A16
        bpl     @done
        lda     #1                     ; (never the built-in, entry 0)
        sta     fn_i
@each:  lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_FLAGS,x
        bpl     @next
        jsr     fn_same
        bcs     @next
        lda     f:fn_tab + FR_FLAGS,x
        and     #FHF_CONSOLE
        ora     f:fn_tab + FR_USERS,x
        beq     :+
        lda     #$80
        sta     fn_busy
        bra     @next
:       A16
        lda     fn_i
        jsr     fn_drop
@next:  A16
        inc     fn_i
        lda     fn_i
        cmp     #FNT_MAX
        bcc     @each
@done:  A8
        bit     fn_busy
        A16
        bmi     :+
        jmp     fn_ok
:       lda     #E_BUSY
        sec
        rts

; FNT_CACHE: A the budget in KB, 0-FNT_CACHE_TOP, for unused fonts (the cache trimmed to it now), or $FFFF only to
; ask. A the budget before.
fnt_cache:
        .a16
        .i16
        jsr     fn_enter
        lda     fn_a
        cmp     #$FFFF
        bne     :+
        lda     fn_kb
        clc
        rts
:       cmp     #FNT_CACHE_TOP + 1
        bcc     :+
        jmp     fn_badarg
:       lda     fn_kb
        pha
        lda     fn_a
        sta     fn_kb
        A8
        bit     vd_up
        A16
        bpl     :+
        jsr     fn_trim
:       pla
        clc
        rts

; --- the calls' helpers ---------------------------------------------------------------------------------------------

; fn_enter: the caller's A and Y kept (fn_a, fn_y). A16 XY16; A, X and Y kept.
fn_enter:
        .a16
        .i16
        sta     fn_a
        sty     fn_y
        rts

; fn_block: fn_p the caller's block, from fn_a and fn_y's low byte. A16 XY16; A changed.
fn_block:
        .a16
        .i16
        lda     fn_a
        sta     fn_p
        lda     fn_y
        and     #$00FF
        sta     fn_p + 2
        rts

; fn_out: fn_ans's first A bytes, or as many as the caller's block has room for (its first word), copied out; the
; block's first word the bytes filled. A 0. A16 XY16.
fn_out:
        .a16
        .i16
        cmp     [fn_p]
        bcc     :+
        lda     [fn_p]
:       sta     fn_n
        sta     fn_ans                 ; (the length word: the bytes filled)
        ldy     #0
        A8
:       lda     fn_ans,y
        sta     [fn_p],y
        iny
        cpy     fn_n
        bcc     :-
        jmp     fn_ok

; fn_name: the 0-ended string at fn_q into fn_nm, fn_len its characters, fn_isp bit 7 if it holds : or / (a path).
; Carry set and A the error: E_BADARG empty, E_BADNAME longer than FNT_NAME_MAX. A16 XY16 in and out; A, Y changed.
fn_name:
        .a16
        .i16
        A8
        stz     fn_isp
        ldy     #0
:       lda     [fn_q],y
        sta     fn_nm,y
        beq     :++
        cmp     #':'
        beq     :+
        cmp     #'/'
        bne     @next
:       lda     #$80
        sta     fn_isp
@next:  iny
        cpy     #FNT_NAME_MAX + 1
        bcc     :--
        A16
        lda     #E_BADNAME
        sec
        rts
        .a8
:       A16
        sty     fn_len
        tya
        bne     :+
        jmp     fn_badarg
:       clc
        rts

; fn_upper: A (8 bits) a letter made capital; anything else kept. A8.
fn_upper:
        .a8
        cmp     #'a'
        bcc     :+
        cmp     #'z' + 1
        bcs     :+
        and     #$DF
:       rts

; fn_same: carry clear if record X's name is fn_nm, letters in either case. A8 XY16; A and Y changed, X kept.
fn_same:
        .a8
        .i16
        phx
        ldy     #0
@each:  lda     fn_nm,y
        jsr     fn_upper
        sta     fn_r
        lda     f:fn_tab + FR_NAME,x
        jsr     fn_upper
        cmp     fn_r
        bne     @no
        lda     fn_r
        beq     @yes
        inx
        iny
        bra     @each
@yes:   plx
        clc
        rts
@no:    plx
        sec
        rts

; fn_pfree: carry clear if a pair is free. A16 XY16; A and X changed.
fn_pfree:
        .a16
        .i16
        ldx     #0
        A8
:       lda     f:fp_ent,x
        beq     :+
        inx
        cpx     #FN_PAIRS
        bcc     :-
        A16
        sec
        rts
:       A16
        clc
        rts

; fn_pair: entry fn_i open by the caller: its pair, made if it hasn't one (its users one more). Carry set if no pair
; is free. A16 XY16; A, X and Y changed.
fn_pair:
        .a16
        .i16
        lda     fn_i
        clc
        adc     #FNT_FIRST
        jsr     fn_mine                ; (fn_i kept)
        bcs     :+
        rts                            ; (carry clear: it has one)
:       jsr     fn_pfree
        bcc     :+
        rts
:       A8
        lda     fn_i
        inc     a
        sta     f:fp_ent,x
        lda     fn_me
        sta     f:fp_pid,x
        A16
        lda     fn_i
        jsr     fn_rec
        A8
        lda     f:fn_tab + FR_USERS,x
        inc     a
        sta     f:fn_tab + FR_USERS,x
        A16
        clc
        rts

; --- the load ---------------------------------------------------------------------------------------------------------

; fn_load: fn_nm's font (fn_isp a path, fn_w and fn_h the cell asked, 0 any) read from its file and written to the card
; as entry fn_i's handle. Carry clear: fn_w and fn_h the file's cell. Carry set, A the error: the file group's (a
; family or size not there: E_NOTFOUND), E_BADFONT (not a PSF2 font of 256 glyphs or more, a cell not the one asked,
; the file short), E_UNSUPP (a cell larger than 8 x 16), or the card's (E_NOMEM with every unused font given up).
; A16 XY16; A, X and Y changed.
fn_load:
        .a16
        .i16
        jsr     fn_mkpath
        lda     #OPB_SIZE
        sta     fn_opb + OPB_LEN
        lda     #FSO_READ
        sta     fn_opb + OPB_MODE
        lda     #.loword(fn_path)
        sta     fn_opb + OPB_PATH
        lda     #^fn_path              ; (the kernel's bank, and the 0 above it)
        sta     fn_opb + OPB_PATH + 2
        lda     #.loword(fn_opb)
        ldx     #FS_OPEN & $FF
        jsr     ofs_kcall
        bcc     :+
        rts
:       sta     fn_fh
        jsr     fn_file                ; the header checked and the glyphs read, into fn_buf
        bcc     :+
        sta     fn_e
        jsr     fn_fclose
        lda     fn_e
        sec
        rts
:       jsr     fn_fclose              ; (a close's failure after the reads loses nothing)
        jmp     fn_card

; fn_fclose: the file fn_fh closed. A16 XY16; A, X and Y changed.
fn_fclose:
        .a16
        .i16
        lda     fn_fh
        ldx     #FS_CLOSE & $FF
        jmp     ofs_kcall

; fn_file: the open file fn_fh's PSF2 header read into fn_hd and checked, then its glyphs, fn_h x 256 bytes, read into
; fn_buf from the header's end; fn_w and fn_h the file's cell. Carry set and A the error otherwise (fn_load's). A16
; XY16; A, X and Y changed.
fn_file:
        .a16
        .i16
        lda     #.loword(fn_hd)
        sta     fn_rw + RWB_BUF
        lda     #^fn_hd
        sta     fn_rw + RWB_BUF + 2
        lda     #32
        sta     fn_n
        jsr     fn_read
        bcc     :+
        rts
:       lda     fn_hd                  ; the magic, 72 B5 4A 86
        cmp     #$B572
        jne     @bad
        lda     fn_hd + 2
        cmp     #$864A
        jne     @bad
        lda     fn_hd + 4              ; the version, 0
        ora     fn_hd + 6
        jne     @bad
        lda     fn_hd + 10             ; the header's length, 32 to 65,535
        jne     @bad
        lda     fn_hd + 8
        cmp     #32
        jcc     @bad
        lda     fn_hd + 18             ; 256 glyphs or more
        bne     :+
        lda     fn_hd + 16
        cmp     #256
        jcc     @bad
:       lda     fn_hd + 22             ; a glyph's bytes, the height and the width: 16 bits
        ora     fn_hd + 26
        ora     fn_hd + 30
        jne     @bad
        lda     fn_hd + 24             ; the height, 1-255
        jeq     @bad
        cmp     #256
        jcs     @bad
        lda     fn_hd + 28             ; the width, 1-255
        jeq     @bad
        cmp     #256
        jcs     @bad
        clc                            ; a glyph's bytes: the height x a row's bytes, (width + 7) / 8
        adc     #7
        lsr     a
        lsr     a
        lsr     a
        sta     fn_j
        lda     #0
:       clc
        adc     fn_hd + 24
        dec     fn_j
        bne     :-
        cmp     fn_hd + 20
        jne     @bad
        lda     fn_hd + 28             ; a font, but larger than a cell: not loaded
        cmp     #9
        bcs     @unsupp
        lda     fn_hd + 24
        cmp     #17
        bcs     @unsupp
        A8                             ; the cell asked for (0: any)
        lda     fn_w
        beq     :+
        cmp     fn_hd + 28
        bne     @bad8
:       lda     fn_h
        beq     :+
        cmp     fn_hd + 24
        bne     @bad8
:       lda     fn_hd + 28
        sta     fn_w
        lda     fn_hd + 24
        sta     fn_h
        A16
        lda     #SKB_SIZE              ; the glyphs: from the header's end
        sta     fn_sk + SKB_LEN
        lda     fn_fh
        sta     fn_sk + SKB_HANDLE
        lda     fn_hd + 8
        sta     fn_sk + SKB_OFFSET
        stz     fn_sk + SKB_OFFSET + 2
        lda     #FSS_SET
        sta     fn_sk + SKB_WHENCE
        lda     #.loword(fn_sk)
        ldx     #FS_SEEK & $FF
        jsr     ofs_kcall
        bcc     :+
        rts
:       lda     fn_h                   ; the first 256 glyphs: height x 256 bytes
        and     #$00FF
        xba
        sta     fn_n
        lda     #.loword(fn_buf)
        sta     fn_rw + RWB_BUF
        lda     #^fn_buf
        sta     fn_rw + RWB_BUF + 2
        .assert ^fn_buf = OS_FBANK && ^(fn_buf + FN_GLYPHS - 1) = ^fn_buf, error, "fn_buf: within bank 2"
        jmp     fn_read
@unsupp:
        lda     #E_UNSUPP
        sec
        rts
@bad8:  A16
@bad:   lda     #E_BADFONT
        sec
        rts

; fn_read: fn_n bytes (1 or more) of the file fn_fh into the buffer at fn_rw's RWB_BUF, which moves on past them (as
; many reads as it takes). Carry set, A the error: the file group's, or E_BADFONT if the file ends first. A16 XY16;
; A, X and Y changed.
fn_read:
        .a16
        .i16
@more:  lda     #RWB_SIZE
        sta     fn_rw + RWB_LEN
        lda     fn_fh
        sta     fn_rw + RWB_HANDLE
        lda     fn_n
        sta     fn_rw + RWB_COUNT
        stz     fn_rw + RWB_DONE
        lda     #.loword(fn_rw)
        ldx     #FS_READ & $FF
        jsr     ofs_kcall
        bcs     @ret
        lda     fn_rw + RWB_DONE
        beq     @short
        clc
        adc     fn_rw + RWB_BUF        ; (a buffer within its bank)
        sta     fn_rw + RWB_BUF
        lda     fn_n
        sec
        sbc     fn_rw + RWB_DONE
        sta     fn_n
        bne     @more
        clc
@ret:   rts
@short: lda     #E_BADFONT
        sec
        rts

; fn_card: entry fn_i's font made on the card from fn_buf (fn_h rows a glyph): FN_GLYPHS bytes of card memory, as
; handle FNT_FIRST + fn_i (unused fonts given up, oldest first, while the card has no room), written through DP_DATA
; by MEM_WRITE, each glyph's rows then 0 to its sixteenth, and the card's XFERDONE waited for. Carry set and A the
; error (vd_cerr's) if not, nothing left on the card. A16 XY16 in and out; A, X and Y changed.
fn_card:
        .a16
        .i16
@try:   lda     fn_i
        clc
        adc     #FNT_FIRST
        tax
        ldy     #FN_GLYPHS
        A8
        lda     #DP_MA_CLEAR
        jsr     vd_alloc
        bcc     @write
        lda     dp_stat
        cmp     #DP_E_MEMORY
        bne     @cerr
        A16
        jsr     fn_lru                 ; (fn_i isn't on the card yet: never among them)
        bcs     @cerr
        jsr     fn_drop
        bra     @try
@cerr:  jmp     vd_cerr
@write: A16
        lda     fn_i                   ; MEM_WRITE: +0-1 the handle, +2-5 the offset, +6-9 the length
        clc
        adc     #FNT_FIRST
        sta     dp_cmd + DP_CR_ARGS
        stz     dp_cmd + DP_CR_ARGS + 2
        stz     dp_cmd + DP_CR_ARGS + 4
        lda     #FN_GLYPHS
        sta     dp_cmd + DP_CR_ARGS + 6
        stz     dp_cmd + DP_CR_ARGS + 8
        A8
        lda     #DP_MEM_WRITE
        ldx     #10
        jsr     dp_hdr
        jsr     vd_do                  ; the REPLY: the transfer open
        bcs     @fail
        A16
        lda     #256
        sta     fn_n
        ldx     #0                     ; fn_buf's next byte
        A8
@glyph: stz     fn_r
@row:   lda     fn_r
        cmp     fn_h
        bcs     @zero
        lda     f:fn_buf,x
        inx
        bra     @put
@zero:  lda     #0
@put:   jsr     fn_byte
        bcs     @gone
        inc     fn_r
        lda     fn_r
        cmp     #16
        bcc     @row
        A16
        dec     fn_n
        A8                             ; (SEP keeps Z)
        bne     @glyph
        jsr     vd_use
        lda     #DP_EV_XFERDONE        ; the card's end of it
        jsr     dp_wait
        bcs     @fail
        A16
        clc
        rts
        .a8
@gone:  lda     #DP_TIMEOUT            ; (the transfer closed before its bytes came: E_IO)
        sta     dp_stat
@fail:  lda     dp_stat
        pha
        A16
        lda     fn_i
        clc
        adc     #FNT_FIRST
        tax
        A8
        lda     #DP_MEM_FREE
        jsr     vd_hcmd
        pla
        sta     dp_stat
        jmp     vd_cerr

; fn_byte: A (8 bits) into the card's open transfer through DP_DATA, once the card can take it. Carry set if the
; transfer closed first. A8 XY16; Y changed.
fn_byte:
        .a8
        .i16
        pha
        ldy     #DP_STATUS
:       lda     [vb],y
        bit     #DP_ST_DATA
        bne     :+
        bit     #DP_ST_XFER
        bne     :-
        pla
        sec
        rts
:       pla
        ldy     #DP_DATA
        sta     [vb],y
        clc
        rts

; fn_mkpath: fn_path the file's path: fn_nm itself for a path, else SYSTEM:/System/Fonts/<family>/<W>x<H>.PSF.
; A16 XY16; A, X and Y changed.
fn_mkpath:
        .a16
        .i16
        A8
        ldx     #0
        bit     fn_isp
        bpl     :+
        ldy     #0
        jsr     @name
        bra     @end
:       ldy     #0
:       lda     s_fonts,y
        beq     :+
        sta     fn_path,x
        inx
        iny
        bra     :-
:       ldy     #0
        jsr     @name
        lda     #'/'
        sta     fn_path,x
        inx
        lda     fn_w
        jsr     @dec
        lda     #'x'
        sta     fn_path,x
        inx
        lda     fn_h
        jsr     @dec
        ldy     #0
:       lda     s_psf,y
        sta     fn_path,x
        inx
        iny
        cpy     #4
        bcc     :-
@end:   lda     #0
        sta     fn_path,x
        A16
        rts
        .a8
@name:  lda     fn_nm,y                ; fn_nm at X
        beq     :+
        sta     fn_path,x
        inx
        iny
        bra     @name
:       rts
@dec:   cmp     #10                    ; A (1-16) in decimal at X
        bcc     :+
        pha
        lda     #'1'
        sta     fn_path,x
        inx
        pla
        sec
        sbc     #10
:       clc
        adc     #'0'
        sta     fn_path,x
        inx
        rts
; --- the calls under the card's lock ------------------------------------------------------------------------------

; w_fnt: every call of the group (g_fnt's entries), as oscall.s's os_entry and os_redo call it (X its entry in g_fnt,
; A and Y the caller's): the video card's lock taken interruptibly (dp.s's lk_call), the call (fn_ops's entry), the
; lock dropped; as video.s's w_vid. A, X and carry as the call left them.
w_fnt:
        .a16
        .i16
        phx                            ; 1,s: the entry; os_entry's frame from 5,s: the entry, the caller's Y, its A
        ldx     #.loword(vd_lk)
        lda     #WQ_VIDEO
        jsr     lk_call
        bcs     @out
        lda     1,s
        sec
        sbc     #.loword(g_fnt)
        clc
        adc     #.loword(fn_ops)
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

; w_cfont: (2.12) CON_FONT, the console group's (oscall.s's g_con), as a call of this group: through w_fnt, under the
; card's lock, to fn_ops's entry past the group's own, fnt_cfont.
w_cfont:
        .a16
        .i16
        ldx     #.loword(g_fnt) + FN_OPS * 2
        jmp     w_fnt

fn_ok:
        A16
        lda     #0
        clc
        rts

fn_badarg:
        A16
        lda     #E_BADARG
        sec
        rts

fn_nodev:
        A16
        lda     #E_NODEV
        sec
        rts

fn_full:
        A16
        lda     #E_FULL
        sec
        rts

        .rodata
; The group's table (oscall.s's grp_tab names it): its operations in os.inc's order, each through w_fnt, which calls
; fn_ops's entry for it under the card's lock.
fn_ops:         .word   .loword(fnt_info), .loword(fnt_open), .loword(fnt_close), .loword(fnt_held)
                .word   .loword(fnt_console), .loword(fnt_forget), .loword(fnt_cache)
FN_OPS          = (* - fn_ops) / 2
                .word   .loword(fnt_cfont)     ; (2.12) the console group's CON_FONT (w_cfont), past the group's
g_fnt:
        .repeat FN_OPS
                .word   .loword(w_fnt)
        .endrepeat
        .assert FNT_INFO = $0500 && FNT_OPEN = $0501 && FNT_CLOSE = $0502 && FNT_HELD = $0503, error, "g_fnt"
        .assert FNT_CONSOLE = $0504 && FNT_FORGET = $0505 && FNT_CACHE = $0506, error, "g_fnt: os.inc's group $05"
        .assert FN_OPS = (FNT_CACHE & $FF) + 1, error, "g_fnt: an entry for each operation"
        .assert FNT_BUILTIN = FNT_FIRST, error, "fnt_init: the built-in font is entry 0"

.ifdef CONSOLE_VGA
s_builtin:      .byte   "VGA", 0       ; the built-in font's family, as /System/Fonts names it (CONSOLE_FONT=ibmvga)
.else
s_builtin:      .byte   "OO Term", 0   ; the built-in font's family, as /System/Fonts names it (fonts/README.md)
.endif
S_BUILTIN_LEN   = * - s_builtin
s_fonts:        .byte   "SYSTEM:/System/Fonts/", 0
s_psf:          .byte   ".PSF"
