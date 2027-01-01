; fs.s: the file group's kernel side (stage S6, D1, D9, S5's P9: hw/future/s6-oofs.md): OOFS.BIN loaded from the card
; at boot, the shim by which the kernel calls its C, group $03's handler, a program's end, and the far entries the
; image imports beside the block layer's.
;
; OOFS.BIN is liboofs and oodos2/fs's file group (fs.c), built by oocc and linked at OFS_BASE ($030000) with a header
; (kernel.inc's OFH_; oodos2/fs/head.s). ofs_load, after the block layer is up and the console is, mounts the card's
; OOFS.BIN as block unit OFS_UNIT (S5's blk_mount: the card serves the FAT file), reads its header, takes its pages at
; OFS_BASE for the kernel (mem_take, OWN_KERNEL: never freed), reads the rest into them, unmounts the unit, zeroes the
; BSS, fills its import table, gives it a direct page from the pool, and calls its fs_init. If any of that fails the
; kernel says why and carries on with no files: group $03's calls return E_NOFUNC, and OS_VERSION gives the group
; version 0.
;
; The shim (ofs_enter): the C runs on the file stack (8 KB at S4's P12: the kernel's own stack until P2, which gave each
; process a kernel stack of its own and kept the 8 KB for the C alone, hw/future/sched.md, section 1; 2 KB from
; OODOS 2.6, its deepest use measured at 843 bytes, section 8) with its own direct page (oocc's
; pseudo-registers) and the data bank its header gives (DS1: OFH_DBANK, hw/future/d2-switch.md; oocc's code reaches
; its static data through it); an entry is called by JSL with A, X and Y 16 bits and decimal clear, A/X a
; pointer to of_args (fs.h's struct fs_args, in this bank), and gives its result in A. While it runs, ofs_busy is set:
; a Break or a BRK then is the kernel's (nmi_k, trap_k), so a program's Break never cuts a liboofs transaction short;
; it is acted on at the call's return, as for any call.
;
; (P5: hw/future/sched.md, sections 2 and 5) The file lock: one holder at a time of everything a file call keeps
; across a wait of the SD card's (sd.s), which is a sleep from P5: OOFS.BIN's C and its static data, of_args and
; ld_args, the file stack, ofs_busy, the block layer's state and the cache (blk.s), the driver's (sd.s), and the
; loader's (run.s's rn_). fk_take and fk_drop, by its holder's record (fk_own) and a depth (fk_n: a holder's take
; nests). A process that finds it held sleeps on WQ_FILE, uninterruptibly (sched.s's k_sleepu), and looks again when
; the holder drops it (sched.s's k_wakeq wakes each one asleep on it). Taken round every ofs_enter (fs_h, ofs_kcall,
; ofs_end; run.s's loader and PROC_CWD), oscall.s's k_flush and blk_idle (blk.s), and before any global those use
; is filled; never held while a program runs its own code (every take is dropped before its call returns). The kernel
; lock is held by whoever takes or drops it. While the holder sleeps in a transfer, other processes run, and make
; any call that doesn't need it.

        .include "kernel.inc"
        .macpack longbranch

        .zeropage
of_p:           .res    4              ; a 24-bit pointer (+3 0)
of_i:           .res    2              ; a count

        .bss
of_args:        .res    OFA_SIZE       ; the C's argument: fs.h's struct fs_args
ofs_up:         .res    1              ; 1: OOFS.BIN is loaded and started, group $03 is there
ofs_busy:       .res    1              ; bit 7: its C is running
ofs_dp:         .res    2              ; its direct page (a pool page, OWN_KERNEL)
ofs_dbr:        .res    2              ; (DS1) its data bank, the header's OFH_DBANK: DBR for its C (+1 0)
ofs_pages:      .res    2              ; its pages from OFS_BASE
ofs_res:        .res    2              ; ofs_enter: what the C returned
fk_own:         .res    2              ; (P5) the file lock's holder: its record, 0 free (P6b: a sleep lock, SL_OWN)
fk_n:           .res    2              ;   its depth: the holder's takes not yet dropped (SL_N)
        .assert fk_n = fk_own + SL_N && SL_SIZE = 4, error, "fk_own: a sleep lock's layout"
kf_n:           .res    2              ; kf_own: the pages
kf_of:          .res    2              ;   the owner and the flags
of_req:         .res    BR_SIZE        ; ofs_load's block requests
of_secs:        .res    2              ;   the sectors to read: the file's, up to its BSS
of_lba:         .res    2              ;   the next one
bl_d:           .res    2              ; (2.11) bin_load's descriptor
bl_pages:       .res    2              ;   the image's pages
term_up:        .res    2              ; (2.11) $8080: TERM.BIN is loaded and the screen is its (either width's BIT)

        .segment "FARBSS": far         ; (P6a) bank 2, by long addressing: hw/future/p6.md, section 1
of_sec:         .res    SECTOR         ; ofs_load: the image's first sector, read before its pages are taken

        .code

; --- loading OOFS.BIN and TERM.BIN -----------------------------------------------------------------------------------

; ofs_load: at boot, after the banner and TERM.BIN (term_load): OOFS.BIN from the card, started; one line on the
; console says how it went. A, X and Y changed.
ofs_load:
        .a8
        .i16
        ldx     #.loword(s_files)
        jsr     k_putf
        ldx     #.loword(ofs_desc)
        jsr     bin_load
        bcc     :+
        rts                            ; (why not, said)
:       A16
        lda     bl_pages
        sta     ofs_pages
        lda     of_sec + OFH_DBANK     ; (DS1) its data bank, for ofs_enter's DBR (bin_load checked it)
        sta     ofs_dbr
        A8
        ;  The imports: each JML's operand, a far entry's address.
        ldx     #0                     ; ((2.14) ofs_imports's four bytes an entry: X for both)
:       lda     f:ofs_imports,x
        sta     f:OFS_BASE + OFH_IMPORT + 1,x
        lda     f:ofs_imports + 1,x
        sta     f:OFS_BASE + OFH_IMPORT + 2,x
        lda     f:ofs_imports + 2,x
        sta     f:OFS_BASE + OFH_IMPORT + 3,x
        inx
        inx
        inx
        inx
        cpx     #ofs_imports_end - ofs_imports
        bcc     :-
        lda     #OWN_KERNEL            ; its direct page
        ldx     #1
        jsr     b0_alloc
        bcc     :+
        ldx     #.loword(s_nodp)
        jmp     k_putf
:       stx     ofs_dp
        ldx     #OFE_INIT
        jsr     ofs_enter
        A16
        lda     ofs_res
        cmp     #OS_IFACE_FS
        A8
        beq     :+
        ldx     #.loword(s_init)
        jmp     k_putf
:       lda     #1
        sta     ofs_up
        ldx     #.loword(s_up_a)
        jsr     k_putf
        A16
        lda     ofs_pages
        lsr     a
        lsr     a
        sta     k_num
        A8
        jsr     k_dec
        ldx     #.loword(s_up_b)
        jmp     k_putf

; term_load: (2.11, oodos issue 90) at boot, after the banner and before OOFS.BIN: TERM.BIN from the card, if the
; screen is up, started (its TE_INIT: the scrollback's handles, the cursor), and from then the screen is its
; (term_up). Nothing is said when it loads. Missing, or not an image of this build, or unreadable: why, said on the
; screen and COM1 as OOFS.BIN's are, and the screen is the console's no more (sc_on clear; it keeps what it shows),
; as with no video card: the console is COM1's alone. A, X and Y changed.
term_load:
        .a8
        .i16
        bit     sc_on
        bpl     @ret                   ; (no screen: nothing to draw)
        ldx     #.loword(tm_desc)
        jsr     bin_load
        bcc     :+
        stz     sc_on                  ; (why not, said)
        rts
:       jsl     TERM_BASE + OFH_ENTRY + TE_INIT
        lda     #$80
        sta     term_up
        sta     term_up + 1
@ret:   rts

; bin_load: (2.11, oodos issue 90: OOFS.BIN's loading made the two images') X a descriptor (BLD_): the image its
; BLD_PATH names, from the card's FAT root (S5's blk_mount: the card serves the file as block unit OFS_UNIT, then
; unmounted), its header checked (its first four characters the magic, its version BLD_VER, linked at BLD_BASE, its
; BSS and data bank among its pages), its pages at BLD_BASE taken for the kernel (mem_take, OWN_KERNEL: never freed),
; the rest read into them, its BSS zeroed. Carry clear: loaded, bl_pages its pages, of_sec its header. Carry set: why
; not said on the console, then BLD_TAIL. A, X and Y changed.
bin_load:
        .a8
        .i16
        stx     bl_d
        jsr     of_rq                  ; the file as unit OFS_UNIT, read-only
        lda     #BRF_RO
        sta     of_req + BR_FLAGS
        ldx     bl_d
        A16
        lda     f:K_FARRO + BLD_PATH,x ; ((2.14) the descriptors are FARRO's: kernel.cfg)
        sta     of_req + BR_BUF
        A8
        lda     #^s_path               ; (FARRO's bank: its names')
        sta     of_req + BR_BUF + 2
        .assert ^s_path = ^s_tpath && ^s_path = ^ofs_desc, error, "bin_load: the descriptors and names in one bank"
        ldx     #.loword(of_req)
        jsr     blk_mount
        bcc     @info
        cmp     #K_E_NOTFOUND
        beq     :+
        jmp     @err
:       ldx     #.loword(s_no)         ; no such file
        jsr     k_putf
        jsr     bl_name
        ldx     #.loword(s_none)
        jmp     bl_tail
@info:  jsr     of_rq                  ; its size
        ldx     #.loword(of_req)
        jsr     blk_info
        bcc     :+
        jmp     @errun
:       A16
        lda     of_req + BR_LBA + 2
        beq     :+
        jmp     @badun16               ; (over 32 MB: not an image of ours)
:
        lda     of_req + BR_LBA
        sta     of_secs
        A8
        jsr     of_rq                  ; its header: the first sector
        lda     #1
        sta     of_req + BR_COUNT
        ldx     #.loword(of_sec)
        stx     of_req + BR_BUF
        lda     #^of_sec               ; (P6a) its bank, OS_FBANK: the buffer's own, never the kernel's
        sta     of_req + BR_BUF + 2
        .assert ^of_sec = OS_FBANK, error, "bin_load: of_sec in bank 2 (FARBSS)"
        ldx     #.loword(of_req)
        jsr     blk_read
        bcc     :+
        jmp     @errun
:       ldx     bl_d                   ; the magic: the name's first four characters, ((2.14) FARRO's) two words
        A16
        lda     f:K_FARRO + BLD_PATH,x
        tax
        lda     f:K_FARRO,x
        cmp     of_sec + OFH_MAGIC
        jne     @badun16
        lda     f:K_FARRO + 2,x
        cmp     of_sec + OFH_MAGIC + 2
        bne     @badun16
        ldx     bl_d
        lda     of_sec + OFH_LEN
        cmp     #OFH_SIZE
        bcc     @badun16
        lda     of_sec + OFH_VER
        cmp     f:K_FARRO + BLD_VER,x
        bne     @badun16
        lda     of_sec + OFH_BASE
        cmp     f:K_FARRO + BLD_BASE,x
        bne     @badun16
        jsr     of_dbank               ; (DS1) its data bank, a bank of its pages
        bcs     @badun16
        lda     of_sec + OFH_BSS
        beq     @badun16
        cmp     of_sec + OFH_PAGES
        bcs     @badun16               ; (the BSS inside its pages)
        inc     a
        lsr     a                      ; the file's sectors at most: up to the BSS, rounded up
        cmp     of_secs
        bcs     :+
        sta     of_secs
:       lda     of_sec + OFH_PAGES
        sta     bl_pages
        ldx     bl_d                   ; its pages, where it is linked
        lda     f:K_FARRO + BLD_BASE,x
        tax
        A8
        lda     #OWN_KERNEL
        ldy     bl_pages
        jsr     mem_take
        bcc     @read
        jsr     of_unmount
        ldx     #.loword(s_room)       ; no room
        jsr     k_putf
        jsr     bl_name
        ldx     #.loword(s_at)
        jsr     k_putf
        ldx     bl_d
        lda     f:K_FARRO + BLD_BASE + 1,x ; (its bank)
        jsr     k_hex
        ldx     #.loword(s_page)
        jmp     bl_tail
@badun16:
        A8
@badun: jsr     of_unmount
        jsr     bl_name
        ldx     #.loword(s_bad)
        jmp     bl_tail
@errun: pha
        jsr     of_unmount
        pla
@err:   jsr     k_oserr
        stx     k_num
        jsr     bl_name
        ldx     #.loword(s_err)
        jsr     k_putf
        jsr     bl_tl
        ldx     #.loword(s_errn)
        jsr     k_putf
        jsr     k_dec
        jsr     k_crlf
        sec
        rts
@read:  ;  The file into its pages, a bank (128 sectors) a request.
        ldx     #0
        stx     of_lba
@chunk: A16
        lda     of_secs
        sec
        sbc     of_lba
        beq     @loaded
        cmp     #BLK_MAX + 1
        bcc     :+
        lda     #BLK_MAX
:       pha
        A8
        jsr     of_rq
        A16
        pla
        sta     of_req + BR_COUNT
        lda     of_lba
        sta     of_req + BR_LBA
        asl     a
        xba
        and     #$00FF                 ; the bank: of_lba / 128 (of_lba is a multiple of 128)
        clc
        ldx     bl_d
        adc     f:K_FARRO + BLD_BASE + 1,x ; (and the first bank: the low byte's sum, all that is stored)
        A8
        sta     of_req + BR_BUF + 2
        ldx     #.loword(of_req)
        jsr     blk_read
        bcs     @rderr
        A16
        lda     of_lba
        clc
        adc     #BLK_MAX
        cmp     of_secs
        bcc     :+
        lda     of_secs
:       sta     of_lba
        bra     @chunk
@rderr: pha
        jsr     of_unmount
        A16
        ldx     bl_d
        lda     f:K_FARRO + BLD_BASE,x
        tax
        A8
        lda     #OWN_KERNEL
        jsr     mem_free
        pla
        jmp     @err
@loaded:
        A8
        jsr     of_unmount
        jsr     of_zero                ; its BSS
        clc
        rts

; bl_name: bin_load's file's name said. A, X and Y kept.
bl_name:
        .a8
        .i16
        phx
        A16
        pha
        ldx     bl_d
        lda     f:K_FARRO + BLD_PATH,x ; ((2.14) FARRO's, as its words are)
        tax
        A8
        jsr     k_putf
        A16
        pla
        A8
        plx
        rts

; bl_tail: (bin_load's) the string at X ((2.14) FARRO's) said, then what the failure means (BLD_TAIL), then the line's
; end; carry set. A, X and Y changed.
bl_tail:
        .a8
        .i16
        jsr     k_putf
        jsr     bl_tl
        jsr     k_crlf
        sec
        rts

; bl_tl: (2.14) what bin_load's failure means (its descriptor's BLD_TAIL, FARRO's) said. A8 XY16; A and X changed.
bl_tl:
        ldx     bl_d
        A16
        lda     f:K_FARRO + BLD_TAIL,x
        tax
        A8
        jmp     k_putf

; of_rq: of_req zeroed, its unit OFS_UNIT. X changed.
of_rq:
        .a8
        .i16
        ldx     #BR_SIZE - 1
:       stz     of_req,x
        dex
        bpl     :-
        lda     #OFS_UNIT
        sta     of_req + BR_UNIT
        rts

; of_unmount: unit OFS_UNIT detached. A, X and Y changed; carry as blk_unmount left it.
of_unmount:
        .a8
        .i16
        jsr     of_rq
        ldx     #.loword(of_req)
        jmp     blk_unmount

; of_dbank: (DS1, hw/future/d2-switch.md) carry clear if the header's data bank (of_sec's OFH_DBANK) is a bank of the
; image's pages (OFH_PAGES from the descriptor's BLD_BASE); else carry set. A 16 bits. A and X changed.
of_dbank:
        .a16
        lda     of_sec + OFH_DBANK
        cmp     #$0100
        bcs     @no                    ; (+15 not 0)
        xba                            ; its first page
        sec
        ldx     bl_d
        sbc     f:K_FARRO + BLD_BASE,x
        bcc     @below                 ; (below the image)
        cmp     of_sec + OFH_PAGES
        bcs     @no                    ; (past it)
        clc
        rts
@below: sec
@no:    rts

; of_zero: the image's BSS, its pages from OFH_BSS to OFH_PAGES (of_sec's header), zeroed. A, X and Y changed.
of_zero:
        .a8
        .i16
        A16
        lda     of_sec + OFH_BSS
        sta     of_i                   ; the page, from the image's first
@page:  lda     of_i
        cmp     bl_pages
        bcs     @done
        clc
        ldx     bl_d
        adc     f:K_FARRO + BLD_BASE,x ; its number: its address / 256
        xba
        pha
        and     #$FF00
        sta     of_p                   ; its address in its bank
        pla
        and     #$00FF
        sta     of_p + 2               ; its bank (and the 0 above)
        ldy     #0
        lda     #0
:       sta     [of_p],y
        iny
        iny
        cpy     #$0100
        bcc     :-
        inc     of_i
        bra     @page
@done:  A8
        rts

; --- (P5) the file lock -----------------------------------------------------------------------------------------------

; fk_take: the file lock taken for the running process (K_CUR), nested if it holds it already; held by another, the
; process sleeps on WQ_FILE until it is dropped, then tries again. Any widths, the kernel's data bank, the kernel lock
; held; A, X, Y and the flags kept.
fk_take:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        lda     #WQ_FILE               ; (P6b) a sleep lock, sched.s's: another's, asleep until it is dropped
        ldx     #.loword(fk_own)
        jsr     k_sltake
        plx
        pla
        plp
        rts

; fk_drop: the file lock dropped once (a take undone); at the last, handed to the process that has waited
; for it longest (sched.s's k_sldrop), or else free. Any widths, the kernel's data bank, the kernel lock held; A, X, Y and the flags kept.
fk_drop:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        lda     #WQ_FILE
        ldx     #.loword(fk_own)
        jsr     k_sldrop
        plx
        pla
        plp
        rts

; --- the shim ---------------------------------------------------------------------------------------------------------

; ofs_enter: X an entry (OFE_), of_args its argument. The C's result in ofs_res. From the kernel's main line, any
; widths, D OS_DP and the data bank the kernel's; back as they were. (P2) The C runs on the file stack (k_fstk), S
; moved to its top and back, the caller's S kept there; an entry made while the C runs (none is, but it would be
; safe) stays where it is. A, X and Y changed.
ofs_enter:
        jsr     fk_take                ; (P5) its callers have taken it already, before filling of_args: nested
        php
        rep     #$38
        .a16
        .i16
        txa
        clc
        adc     #.loword(ofs_calls)
        tax                            ; the entry's stub, in ofs_calls
        tsc
        tay                            ; Y: the caller's S
        lda     ofs_busy - 1           ; (ofs_busy in the high byte)
        bmi     :+                     ; in the C already: on the file stack
        lda     k_fstop
        tcs                            ; (P2) the file stack
:       phy                            ; the caller's S, on the stack the C runs on
        sep     #$20
        .a8
        lda     ofs_busy
        pha                            ; and ofs_busy as it was
        lda     #$80
        sta     ofs_busy
        rep     #$20
        .a16
        phb
        phd
        lda     ofs_dp
        tcd                            ; the C's direct page
        sep     #$20
        .a8
        lda     ofs_dbr                ; (DS1) its data bank, its header's: where its static data is
        pha                            ; (oocc's C reaches it through DBR)
        plb
        rep     #$20
        .a16
        lda     #.loword(of_args)
        jsr     (0,x)                  ; (by the program bank: the kernel's, whatever the data bank)
        pld
        plb                            ; the kernel's again
        sta     ofs_res
        ldx     k_fstk                 ; (DS2) the file stack's guard, its lowest word (boot.s): changed, the C
        lda     f:$000000,x            ;   overran its 2 KB, the kernel's own bug, said and halted
        cmp     #K_GUARD
        beq     :+
        jsl     k_fstkhalt             ; (never back)
:
        sep     #$20
        .a8
        pla
        sta     ofs_busy
        rep     #$20
        .a16
        pla
        tcs                            ; the caller's stack again
        plp
        jmp     fk_drop                ; (P5)

; Each entry's JSL: X the pointer's bank (of_args's), A its address already.
oe_init:
        ldx     #^of_args
        jsl     OFS_BASE + OFH_ENTRY + OFE_INIT
        rts
oe_call:
        ldx     #^of_args
        jsl     OFS_BASE + OFH_ENTRY + OFE_CALL
        rts
oe_end:
        ldx     #^of_args
        jsl     OFS_BASE + OFH_ENTRY + OFE_END
        rts
oe_load:                               ; (S7) the loader's: its argument is run.s's ld_args, not of_args
        .a16
        .i16
        lda     #.loword(ld_args)
        ldx     #^ld_args
        jsl     OFS_BASE + OFH_ENTRY + OFE_LOAD
        rts

; --- group $03 ------------------------------------------------------------------------------------------------------

; fs_h: every operation of group $03 (oscall.s's table): A and Y the caller's, oc_fn the function. The call made in
; the C (fs_call): carry clear and its A and X, or carry set and its error. E_NOFUNC without OOFS.BIN.
fs_h:
        .a16
        .i16
        pha                            ; (P5) the caller's A, then the function, kept while the file lock is waited
        lda     oc_fn                  ;   for: another's call may change oc_fn meanwhile
        and     #$00FF
        tax
        pla
        cpx     #FS_CLOSE & $FF        ; ((2.18, oodos issue 285) a close of the file sound.s's loader reads: waits
        bne     :+                     ;   for the load's end, sound.s's sn_fclose; A and X kept)
        jsl     sn_fclose
:       jsr     fk_take
        stx     of_args + OFA_OP
        jsr     fh_go
        jmp     fk_drop
fh_go:  sta     of_args + OFA_A
        sta     of_args + OFA_PTR
        tya
        and     #$00FF
        sta     of_args + OFA_PTR + 2
        ldx     K_CUR                  ; ((2.17) the program's record, its leader: OOFS.BIN reads its folder and streams)
        lda     a:PR_LEAD,x
        sta     of_args + OFA_PROC
        lda     #^k_procs
        sta     of_args + OFA_PROC + 2
        stz     of_args + OFA_RA
        stz     of_args + OFA_RX
        lda     ofs_up
        and     #$00FF
        beq     @nofunc
        ldx     #OFE_CALL
        jsr     ofs_enter
        lda     ofs_res
        bne     @err
        ldx     of_args + OFA_RX
        lda     of_args + OFA_RA
        clc
        rts
@nofunc:
        lda     #E_NOFUNC
@err:   sec
        rts

; ofs_kcall: (S12e, fload.s's) a call of group $03 made by the kernel for the running program, on its handles: X the
; operation (the function's low byte), A the block's address in the kernel's bank (OS_BANK). Carry clear: done, A
; and X the call's results (of_args's OFA_RA, OFA_RX); carry set: A the error (E_NOTFOUND with no file calls: no
; handle can be open). A16 XY16 in and out; A, X and Y changed.
; (2.14, oodos issue 169) kt_okc: the same for TERM.BIN, by JSL, its block in the bank Y names (its own).
ofs_kcall:
        .a16
        .i16
        ldy     #OS_BANK
okc_y:  jsr     fk_take                ; (P6c: under the FLOAD lock, for each read alone: fload.s)
        jsr     okc_go
        jmp     fk_drop
kt_okc: jsr     okc_y
        rtl
okc_go: sta     of_args + OFA_A
        sta     of_args + OFA_PTR
        stx     of_args + OFA_OP
        sty     of_args + OFA_PTR + 2
        ldx     K_CUR                  ; ((2.17) the program's record, its leader: OOFS.BIN reads its folder and streams)
        lda     a:PR_LEAD,x
        sta     of_args + OFA_PROC
        lda     #^k_procs
        sta     of_args + OFA_PROC + 2
        stz     of_args + OFA_RA
        stz     of_args + OFA_RX
        lda     ofs_up
        and     #$00FF
        bne     :+
        lda     #E_NOTFOUND
        sec
        rts
:       ldx     #OFE_CALL
        jsr     ofs_enter
        lda     ofs_res
        bne     :+
        ldx     of_args + OFA_RX
        lda     of_args + OFA_RA
        clc
        rts
:       sec
        rts

; ofs_end: a program's end (oscall.s's prog_end): owner A's handles closed and every volume synced (its changes in
; the cache, durable at the k_flush after), before its memory is freed. A failure is said. X the error of a redirected
; output's bytes that couldn't be written, the owner its last user; 0 none. A and Y changed.
ofs_end:
        .a8
        .i16
        jsr     fk_take                ; (P5)
        jsr     oen_go
        jmp     fk_drop
oen_go: ldx     ofs_up - 1             ; (a word: ofs_up in the high byte)
        cpx     #$0100
        bcs     :+
        ldx     #0
        rts
:       sta     of_args + OFA_A
        stz     of_args + OFA_A + 1
        A16
        ldx     K_CUR                  ; ((2.17) the program's record, its leader: OOFS.BIN reads its folder and streams)
        lda     a:PR_LEAD,x
        sta     of_args + OFA_PROC
        lda     #^k_procs
        sta     of_args + OFA_PROC + 2
        A8
        ldx     #OFE_END
        jsr     ofs_enter
        ldx     ofs_res
        beq     @ret
        stx     k_num
        ldx     #.loword(s_sync)
        jsr     k_putf
        jsr     k_dec
        jsr     k_crlf
@ret:   ldx     of_args + OFA_RA
        rts

; k_outsay: X a process record that has ended: if its redirected output's last bytes couldn't be written (PR_OUTERR),
; that said, where no program is left to say it. k_outerr: X the error itself. Any widths; A, X and Y kept.
k_outsay:
        phx
        php
        rep     #$30
        .a16
        .i16
        pha
        lda     a:PR_OUTERR,x
        tax
        pla
        plp
        jsr     k_outerr
        plx
        rts
k_outerr:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        cpx     #0
        beq     :+
        stx     k_num
        sep     #$20
        .a8
        ldx     #.loword(s_lost)
        jsr     k_putf
        jsr     k_dec
        jsr     k_crlf
        rep     #$20
        .a16
:       plx
        pla
        plp
        rts

; --- the far entries OOFS.BIN imports (beside the block layer's bkf_) -------------------------------------------------
; Called by JSL from the C: any widths, D and data bank; back with them as they were.

; kf_alloc: A the pages; a run of them within one bank (MF_NOCROSS), the kernel's (OWN_KERNEL). A its first page, or 0.
kf_alloc:
        php
        rep     #$38
        .a16
        .i16
        phb
        phd
        pea     OS_DP
        pld
        phk
        plb
        tax
        sep     #$20
        .a8
        lda     #OWN_KERNEL
        ldy     #MF_NOCROSS
        jsr     mem_alloc
        rep     #$20
        .a16
        bcc     :+
        ldx     #0
:       txa
        pld
        plb
        plp
        rtl

; kf_own: (S7, the loader's) A the pages, Y's low byte the owner and its high byte the MF_ flags; a run of them for
; that owner. A its first page, or 0. The run is freed with everything else the owner holds, at its end.
kf_own:
        php
        rep     #$38
        .a16
        .i16
        phb
        phd
        pea     OS_DP
        pld
        phk
        plb
        sta     kf_n
        sty     kf_of
        ldx     kf_n
        lda     kf_of
        xba
        and     #$00FF
        tay                            ; the flags
        sep     #$20
        .a8
        lda     kf_of                  ; the owner
        jsr     mem_alloc
        rep     #$20
        .a16
        bcc     :+
        ldx     #0
:       txa
        pld
        plb
        plp
        rtl

; kf_free: A a run's first page, from kf_alloc. A 0.
kf_free:
        php
        rep     #$38
        .a16
        .i16
        phb
        phd
        pea     OS_DP
        pld
        phk
        plb
        tax
        sep     #$20
        .a8
        lda     #OWN_KERNEL
        jsr     mem_free
        rep     #$20
        .a16
        lda     #0
        pld
        plb
        plp
        rtl

; kf_ofree: (2.14, oodos issue 40) A a run's first page, Y's low byte the owner whose run it is (fs.c's: a program's
; environment, given up when it grows or shrinks). A 0, or K_E_NOTFOUND: no run of that owner's starts there.
kf_ofree:
        php
        rep     #$38
        .a16
        .i16
        phb
        phd
        pea     OS_DP
        pld
        phk
        plb
        tax
        tya
        sep     #$20
        .a8
        jsr     mem_free
        rep     #$20
        .a16
        and     #$00FF
        bcs     :+
        lda     #0
:       pld
        plb
        plp
        rtl

        .rodata
ofs_calls:      .word   .loword(oe_init), 0, .loword(oe_call), 0, .loword(oe_end), 0, .loword(oe_load)
        .assert OFE_INIT = 0 && OFE_CALL = 4 && OFE_END = 8 && OFE_LOAD = 12, error, "ofs_calls: X is the entry's offset"
        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
; The imports, in head.s's order (OFH_IMPORT + 4 x n): each a far entry's 24-bit address, ((2.14) in 4 bytes, as
; the header's slots are: ofs_load's loop indexes both by X).
ofs_imports:    .dword  bkf_info, bkf_read, bkf_write, bkf_barrier, bkf_mount, bkf_unmount, kf_alloc, kf_free
                .dword  ktf_time       ; (the clock, rtc.s)
                .dword  kf_own         ; (S7: the loader's pages for a program's owner)
                .dword  kf_ofree       ; ((2.14, oodos issue 40) an owner's run given up: an environment's pages)
ofs_imports_end:
        .assert ofs_imports_end - ofs_imports = 44, error, "ofs_imports: head.s's eleven, +32 to +75"
        .assert OFH_IMPORT + (ofs_imports_end - ofs_imports) <= OFH_SIZE, error, "ofs_imports: within the header"
; (2.11) The loader's descriptors (BLD_) and words (bin_load's), and OOFS.BIN's own.
ofs_desc:       .word   .loword(s_path), .loword(s_nofs), OFS_BASE >> 8, OFH_VERSION
tm_desc:        .word   .loword(s_tpath), .loword(s_alone), TERM_BASE >> 8
tm_stamp:       .word   0                      ; BLD_VER: the build's stamp, written by tools/termstamp.py
        .assert tm_stamp - tm_desc = BLD_VER && BLD_SIZE = 8, error, "tm_desc: BLD_'s layout"
s_path:         .byte   "OOFS.BIN", 0
s_tpath:        .byte   "TERM.BIN", 0
s_nofs:         .byte   ": no file calls", 0
s_alone:        .byte   ": the console is COM1's alone", 0
s_no:           .byte   "no ", 0
s_none:         .byte   " on the card", 0
s_bad:          .byte   " isn't an image this kernel loads", 0
s_room:         .byte   "no room for ", 0
s_at:           .byte   " at ", 0
s_page:         .byte   ":0000", 0
s_err:          .byte   " couldn't be read", 0
s_errn:         .byte   "; error ", 0
s_files:        .byte   "Files: ", 0
s_nodp:         .byte   "no direct page for OOFS.BIN: no file calls", $0D, $0A, 0
s_init:         .byte   "OOFS.BIN didn't start: no file calls", $0D, $0A, 0
s_up_a:         .byte   "OOFS.BIN, ", 0
s_up_b:         .byte   " KB at 04:0000; the file calls ($03) are on", $0D, $0A, 0
        .assert OFS_BASE = $040000, error, "s_up_b: OOFS.BIN's address, said"
s_lost:         .byte   "OODOS: not all of a program's redirected output was written: error ", 0
s_sync:         .byte   "OODOS: a volume couldn't be synced at the program's end: error ", 0
