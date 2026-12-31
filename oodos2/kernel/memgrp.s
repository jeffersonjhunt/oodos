; memgrp.s: group $02, memory (stage S12f: hw/future/s12f-memory.md; D1, D3 and D10's rules: hw/future/oodos2.md).
;
; A program's blocks of pages, over mem.s's page allocator: each block a run owned by the caller's process ID (its
; record's PR_ID), as its segments are, and marked MF_PROG, the memory group's, so that MEM_FREE frees a block it gave
; and nothing else (not the program's segments, not another's, not the kernel's). Whatever the program hasn't freed is
; freed at its end, however it ends, with everything else its ID holds (oscall.s's prog_end: files, devices, then
; k_owner_free last). A child's blocks are its own ID's, freed at its end.
;
; The unit is the allocator's, a page of 256 bytes. A block is within one bank unless the caller asks it may cross
; (MAF_CROSS); it may ask for a bank's start (MAF_BANK) or a given bank (MAF_INBANK); (P3, interface 2) and that it
; is shared with another process running beside the caller (MAF_SHARED: the run marked MF_SHARED). Every block is in the CPU's RAM,
; which ends below $F00000 (kernel.inc's K_PAGES_MAX), and never in banks 0 and 1 (mem_init holds them, OWN_FIXED),
; nor (P6a) in bank 2, the kernel's FARBSS, also held: MAF_INBANK naming it is E_NOMEM, as for any full bank.
;
; Each handler as oscall.s's table calls it: A and Y the caller's, A, X and Y 16 bits, the kernel's D and data bank;
; back with carry clear and the result in A (and X), or carry set and D1's error in A.

        .include "kernel.inc"

        .zeropage
mg_p:           .res    4              ; the caller's block, or the address MEM_FREE was given (+3 0)

        .bss
mg_flags:       .res    2              ; MEM_ALLOC: MAB_FLAGS,
mg_pages:       .res    2              ;   MAB_PAGES (MEM_FREE: the block's first page),
mg_bank:        .res    2              ;   MAB_BANK,
mg_mf:          .res    2              ;   and mem_alloc_in's Y: the MF_ flags, the bank above them
mg_n:           .res    2              ; MEM_INFO: the bytes to fill
mi_buf:         .res    MIB_SIZE       ;   and what it fills them from

        .code

; mg_owner: A (8 bits) the caller's process ID. A 8 bits out; X changed.
mg_owner:
        A8
        ldx     K_CUR
        lda     a:PR_ID,x
        rts

; MEM_ALLOC: A/Y a block (MAB_). A the block's address's low word and X its bank. E_BADARG: the block short, a flag
; not known, 0 pages, more than a bank's without MAF_CROSS, MAF_INBANK with MAF_CROSS or a bank that isn't the
; program's to have (0, 1, or past the RAM), a reserved MAB_BANK not 0. E_NOMEM: no free run that long (where asked);
; E_FULL: the allocator's table of runs is full.
mem_alloc_h:
        .a16
        .i16
        sta     mg_p
        tya
        and     #$00FF
        sta     mg_p + 2
        lda     [mg_p]                 ; MAB_LEN
        cmp     #MAB_SIZE
        bcc     @badarg
        ldy     #MAB_FLAGS
        lda     [mg_p],y
        sta     mg_flags
        bit     #.loword(~(MAF_CROSS | MAF_BANK | MAF_INBANK | MAF_SHARED))
        bne     @badarg
        ldy     #MAB_PAGES
        lda     [mg_p],y
        beq     @badarg
        sta     mg_pages
        ldy     #MAB_BANK
        lda     [mg_p],y
        sta     mg_bank
        bra     @flags
@badarg:
        .a16
        lda     #E_BADARG
        sec
        rts
@flags: ;  The MF_ flags: always MF_PROG; MF_NOCROSS unless it may cross; MF_BANK as asked.
        lda     #MF_PROG
        sta     mg_mf
        lda     mg_flags
        and     #MAF_CROSS
        bne     :+
        lda     mg_pages
        cmp     #MEM_BANK + 1
        bcs     @badarg
        lda     #MF_PROG | MF_NOCROSS
        sta     mg_mf
:       lda     mg_flags
        and     #MAF_BANK
        beq     :+
        lda     mg_mf
        ora     #MF_BANK
        sta     mg_mf
:       lda     mg_flags               ; (P3, interface 2) shared with a process running beside the caller: the run
        and     #MAF_SHARED            ;   marked so (MF_SHARED), for a bridge's cache one day (hw/future/sched.md,
        beq     :+                     ;   section 8); on one CPU nothing else changes
        lda     mg_mf
        ora     #MF_SHARED
        sta     mg_mf
:       lda     mg_flags
        and     #MAF_INBANK
        bne     @inbank
        lda     mg_bank                ; reserved without MAF_INBANK
        bne     @badarg
        bra     @alloc
@inbank:
        lda     mg_flags
        and     #MAF_CROSS
        bne     @badarg
        lda     mg_bank
        cmp     #2                     ; banks 0 and 1 are OODOS's
        bcc     @badarg
        cmp     #$0100
        bcs     @badarg
        xba                            ; its first page
        cmp     m_pages
        bcs     @badarg                ; no RAM there
        ora     mg_mf                  ; the bank above the flags
        sta     mg_mf
@alloc: jsr     mg_owner
        .a8
        ldx     mg_pages
        ldy     mg_mf
        jsr     mem_alloc_in
        bcs     @kerr
        A16
        txa                            ; the first page: its bank in the high byte
        xba
        pha
        and     #$00FF
        tax                            ; X the bank
        pla
        and     #$FF00                 ; A the address in it
        clc
        rts
@kerr:  .a8
        jsr     k_oserr                ; the kernel's code into D1's
        A16
        txa
        sec
        rts

; MEM_FREE: A/Y the block's address, as MEM_ALLOC gave it. A 0. E_BADARG: an address no block can have (not on a
; page's start, in bank 0 or 1, past the RAM's end); E_NOTFOUND: no block of the caller's starts there (another
; program's, the kernel's, one of its own segments, or the middle of a block).
mem_free_h:
        .a16
        .i16
        sta     mg_p
        and     #$00FF
        bne     @badarg                ; not a page's start
        tya
        and     #$00FF
        cmp     #2
        bcc     @badarg                ; banks 0 and 1
        xba
        sta     mg_p + 2               ; (its bank in the high byte)
        lda     mg_p
        xba
        ora     mg_p + 2               ; the page
        cmp     m_pages
        bcs     @badarg
        sta     mg_pages
        jsr     mg_owner
        .a8
        ldx     mg_pages
        jsr     mem_free_prog
        bcs     @kerr
        A16
        lda     #0
        clc
        rts
@kerr:  .a8
        jsr     k_oserr
        A16
        txa
        sec
        rts
@badarg:
        .a16
        lda     #E_BADARG
        sec
        rts

; MEM_INFO: A/Y a block (MIB_), its MIB_LEN the room (2 at least). Filled with as much of the record as fits, MIB_LEN
; then the bytes filled. A 0. E_BADARG: MIB_LEN less than 2; nothing written.
mem_info_h:
        .a16
        .i16
        sta     mg_p
        tya
        and     #$00FF
        sta     mg_p + 2
        lda     [mg_p]
        cmp     #2
        bcs     :+
        lda     #E_BADARG
        sec
        rts
:       cmp     #MIB_SIZE
        bcc     :+
        lda     #MIB_SIZE
:       sta     mg_n
        sta     mi_buf + MIB_LEN
        lda     m_pages
        sta     mi_buf + MIB_TOTAL
        A8
        jsr     mem_avail
        stx     mi_buf + MIB_FREE
        jsr     mem_largest
        stx     mi_buf + MIB_LARGEST
        sty     mi_buf + MIB_LARGEST1
        jsr     mg_owner
        pha
        jsr     mem_held
        ldx     mh_pages
        stx     mi_buf + MIB_HELD
        ldx     mh_blocks
        stx     mi_buf + MIB_BLOCKS
        ldx     mh_bpages
        stx     mi_buf + MIB_BPAGES
        pla                            ; the pool's pages the caller holds
        jsl     mi_pool                ;   ((2.18, oodos issue 307) bank 2's)
        ldy     #0                     ; the record, as much as fits
:       lda     mi_buf,y
        sta     [mg_p],y
        iny
        cpy     mg_n
        bcc     :-
        A16
        lda     #0
        clc
        rts

; mi_bhd: (2.18, oodos issue 307) mem.s's b0_held for mi_pool, by JSL from bank 2, as b0_held is.
mi_bhd: jsr     b0_held
        rtl

        .rodata
; The group's table, os.inc's order (oscall.s's grp_tab points here; its grp_n is MEM_OPS).
g_mem:          .word   .loword(mem_alloc_h), .loword(mem_free_h), .loword(mem_info_h)
        .assert MEM_ALLOC = $0200 && MEM_FREE = $0201 && MEM_INFO = $0202, error, "g_mem: os.inc's group $02"

        .segment "FARBSS": far          ; (2.18, oodos issue 307)
mi_n:           .res    1              ; mi_pool: its count

        .segment "FARCODE"              ;   bank 2's: run from bank 1 by JSL

; mi_pool: (2.18, oodos issue 307) MEM_INFO's MIB_POOL, the pool's pages owner A holds, but not those it freed that
; are held back for a DMA transfer (mem.s's b0_hold), as mem_held leaves out its runs: into mi_buf. A8 XY16, by JSL;
; A, X and Y changed.
mi_pool:
        .a8
        .i16
        pha                            ; 1,s: the owner
        lda     #0
        sta     f:mi_n
        ldx     #0
@page:  lda     b0_own,x
        cmp     1,s
        bne     @next
        jsl     mi_bhd                 ; held back: not its
        bcs     @next
        lda     f:mi_n
        inc     a
        sta     f:mi_n
@next:  inx
        cpx     #B0_PAGES
        bcc     @page
        pla
        lda     f:mi_n                 ; (B0_PAGES at most)
        sta     mi_buf + MIB_POOL
        stz     mi_buf + MIB_POOL + 1
        rtl
