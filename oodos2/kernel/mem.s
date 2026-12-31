; mem.s: the kernel's memory, with owners (stage S3, D3: hw/future/s3-irq-mem.md, "The allocator").
;
; Two allocators, as D3 has them:
;
;   - **the page allocator,** for the CPU's RAM above bank 0: runs of 256-byte pages, each tagged with its owner and
;     the flags it was asked with. A run never moves, so a 24-bit pointer into it stays good. The runs are a table
;     sorted by their first page (m_runs, K_RUNS entries of RUN_SIZE bytes); the free space is what lies between
;     them, found first fit. A page is named by its number, its address / 256: page $0123 is $012300, bank $01.
;   - **the bank 0 pool,** $0000-$F7FF, for stacks and direct pages (which the 65C816 keeps in bank 0): a page at a
;     time, a byte a page saying its owner (b0_own) and, at a run's first page, its length (b0_len).
;   - (S5) **DMA-only memory,** the RAM under the top megabyte ($F00000-$FFFFFF), which only DMA reaches: D3's class
;     of its own, for the sector cache first. Units of 4 KB (DM_UNIT), the bank 0 pool's form: a byte a unit for
;     its owner (dm_own) and, at a run's first unit, its length (dm_len). dm_probe finds whether it is there (the
;     boot record doesn't say: the ROM counts the CPU's RAM only). Never handed to a program as a pointer (D3).
;
; (P2: hw/future/sched.md, section 8) Every page the CPU's allocators hand out is marked shared or private, so that
; a north bridge's cache can one day know which need coherence: shared, the kernel's (OWN_KERNEL and OWN_FIXED), or a
; run asked for with MF_SHARED; private, everything one process owns alone (its segments, blocks, stack, direct page,
; command line) and each process's kernel stack, which is OWN_KERNEL's but its alone (b0_alloc_priv). The page
; allocator keeps the mark in the run's flags (MF_SHARED); the pool in b0_shr, a bit a page. A page's mark goes with
; it: a freed run is gone from the table, and a freed pool page's bit is cleared. Nothing reads the marks yet.
;
; The fixed regions are held at mem_init, owner OWN_FIXED, which no call frees: bank 0 (the pool's and the system
; area's: the page allocator never hands it out), bank 1 (the kernel: its code, data and BSS, s2-boot.md's P2) and
; (P6a) bank 2 (the kernel's data by long addressing, FARBSS: hw/future/p6.md, section 1) in the page allocator; the kernel's stack, $F000-$F7FF, in the pool. The RAM's size is the boot record's (RB_RAM),
; 15 MB at most.
;
; (2.18, oodos issue 303) **Memory a DMA transfer names is held back from a free.** A call that moves a program's
; memory by DMA (the OO-AP's AP_READ, AP_WRITE and AP_UCLOAD, ooap.s's ap_dma; the video card's VID_WRITE and
; VID_READ) checks the memory is the caller's (mem_mine), then sleeps while each piece moves. Another thread of the
; caller can free it meanwhile (MEM_FREE, or a thread's stack and direct page at its end), and the pages could go to
; another program while the DMA still writes them. So each such call names its pages for as long as its DMA runs
; (mem_pin, a slot a channel: MP_AP, MP_VID, MP_SND; mem_unpin at its end), and a free of a run that meets them (mem_free, or
; b0_free in the pool) is held back: it returns as done, but the run stays in the table, marked MF_HELD (in the pool,
; its pages' bits in b0_hold), no one's to use (mem_mine refuses it) or free again, until mem_unpin frees it. A
; program's end frees all it holds as before: its devices are put back first (dev_end, under each card's lock), so no
; transfer of its own is still running then.
;
; Every call is the kernel's main line (never an interrupt handler's), by JSR from bank 1, A 8 bits and X and Y 16,
; D the kernel's (OS_DP) and the data bank the kernel's; each returns carry clear, or carry set with the error in A
; (K_E_). An owner is a byte: 1-254 (OWN_KERNEL or a process's ID); 0 and OWN_FIXED are refused.

        .include "kernel.inc"

        .zeropage
m_req:          .res    2              ; the pages asked for, or the page named
m_own:          .res    1              ; the owner
m_flg:          .res    2              ; the flags
m_cand:         .res    2              ; first fit: the gap's first page,
m_gap:          .res    2              ;   the page after it,
m_s:            .res    2              ;   and the run's first page in it
m_end:          .res    2              ; the table's end: m_n x RUN_SIZE
m_at:           .res    2              ; a slot's offset
m_cnt:          .res    2              ; a move's length - 1
m_w:            .res    2              ; mem_free_owner: the offset written
m_take:         .res    2              ; mem_take: 1 while it runs (fit takes m_tgt or nothing)
m_tgt:          .res    2              ;   the page it asks for
m_win:          .res    1              ; (S12f) mem_alloc_in: the bank the run must be in, 0 for any
m_need:         .res    1              ; (S12f) mem_free: the MF_ flags the run must have (mem_free_prog's MF_PROG)
m_priv:         .res    1              ; (P2) b0_alloc_priv: 1 while it runs (the kernel's run, but private)
m_shr:          .res    1              ; (P2) b0_take, b0_mark: 1 shared, 0 private
m_tk:           .res    1              ; (P2) b0_take: the owner

        .bss
m_pages:        .res    2              ; the CPU RAM's pages (RB_RAM / 256, at most K_PAGES_MAX)
m_used:         .res    2              ; pages in runs, the fixed ones too
m_n:            .res    2              ; runs in the table
m_runs:         .res    K_RUNS * RUN_SIZE
b0_own:         .res    B0_PAGES       ; the pool: each page's owner, 0 free
b0_len:         .res    B0_PAGES       ;   and at a run's first page its pages, else 0
b0_used:        .res    2              ; pool pages held, the fixed ones too
B0_SHR_SIZE     = (B0_PAGES + 7) / 8
b0_shr:         .res    B0_SHR_SIZE    ; (P2) a bit a pool page, page n's bit n & 7 of byte n / 8: 1 shared
dm_units:       .res    2              ; DMA-only memory's units: DM_UNITS if dm_probe found it, else 0
dm_used:        .res    2              ;   units held
dm_own:         .res    DM_UNITS       ;   each unit's owner, 0 free
dm_len:         .res    DM_UNITS       ;   and at a run's first unit its units, else 0
dm_pat:         .res    8              ; dm_probe: what it wrote, and what came back
mh_pages:       .res    2              ; (S12f) mem_held: the pages an owner holds,
mh_blocks:      .res    2              ;   its runs allocated with MF_PROG,
mh_bpages:      .res    2              ;   and their pages
mm_last:        .res    2              ; (2.14) mem_mine: the range's last page
mp_lo:          .res    2 * MP_SLOTS   ; (2.18, oodos issue 303) mem_pin: each slot's first page,
mp_hi:          .res    2 * MP_SLOTS   ;   its last,
mp_on:          .res    2 * MP_SLOTS   ;   and not 0 while a transfer names them
mp_any:         .res    1              ;   not 0: a free may be held back (mp_sweep looks)
mo_f:           .res    2              ;   mp_over: the first page,
mo_l:           .res    2              ;   and the last
b0_hold:        .res    B0_SHR_SIZE    ;   a bit a pool page, as b0_shr's: 1 held back from a free

        .code
        .a8
        .i16

; mem_init: both allocators empty, then the fixed regions held. The RAM's size from the boot record's copy
; (kr_hdr's RB_RAM, bytes). A, X and Y changed.
mem_init:
        .a8
        .i16
        lda     kr_hdr + RB_RAM + 3    ; 16 MB or more (it can't be: the top megabyte isn't RAM to the CPU)
        A16
        bne     @max
        lda     kr_hdr + RB_RAM + 1    ; bytes 1-2: the pages
        cmp     #K_PAGES_MAX
        bcc     :+
@max:   lda     #K_PAGES_MAX
:       sta     m_pages
        ;  Bank 0 (the pool and the system area), bank 1 (the kernel) and (P6a) bank 2 (its FARBSS): three fixed
        ;  runs, or less of a small RAM.
        stz     m_n
        stz     m_used
        ldx     #0                     ; X: the run's offset
        lda     #$0000                 ; its first page
@fix:   cmp     m_pages
        bcs     @pool
        sta     m_runs + RUN_START,x
        eor     #$FFFF
        sec
        adc     m_pages                ; the pages left: m_pages - start
        cmp     #$0100
        bcc     :+
        lda     #$0100                 ; a bank
:       sta     m_runs + RUN_COUNT,x
        clc
        adc     m_used
        sta     m_used
        lda     #OWN_FIXED | MF_SHARED << 8 ; the owner, and (P2) shared: the kernel's
        sta     m_runs + RUN_OWNER,x
        stz     m_runs + RUN_OWNER + 2,x
        inc     m_n
        lda     m_runs + RUN_START,x
        clc
        adc     #$0100
        pha
        txa
        clc
        adc     #RUN_SIZE
        tax
        pla
        cmp     #K_FIXED_END
        bcc     @fix
@pool:  ;  The pool: every page free, then the kernel's stack held.
        ldx     #0
:       stz     b0_own,x               ; (two bytes at once: B0_PAGES is even)
        stz     b0_len,x
        inx
        inx
        cpx     #B0_PAGES
        bcc     :-
        stz     b0_used
        A8
        stz     m_priv                 ; (P2)
        ldx     #0
:       stz     b0_shr,x               ;   every pool page's mark clear
        inx
        cpx     #B0_SHR_SIZE
        bcc     :-
        ldx     #.loword(OS_KSTACK) >> 8
        ldy     #OS_KSTACK_SIZE >> 8
        lda     #OWN_FIXED
        jmp     b0_take

; --- the page allocator ----------------------------------------------------------------------------------------------

; mem_alloc: X pages (1 or more) for owner A, Y the MF_ flags. Carry clear: X the run's first page. Carry set, A the
; error: K_E_BADARG (owner 0 or OWN_FIXED, 0 pages, MF_NOCROSS over 256 pages), K_E_FULL (the table), K_E_NOMEM.
; (P2) The run is marked shared (MF_SHARED) if the kernel's or asked so; else private. A, X and Y changed.
mem_alloc:
        .a8
        .i16
        sta     m_own
        stx     m_req
        sty     m_flg
        jsr     own_ok
        bcc     :+
        rts                            ; (K_E_BADARG)
:       cmp     #OWN_KERNEL            ; (P2) the kernel's: shared
        bne     @priv
        lda     #MF_SHARED
        tsb     m_flg
@priv:  A16
        lda     m_req
        beq     @badarg
        lda     m_flg
        and     #MF_NOCROSS
        beq     :+
        lda     m_req
        cmp     #$0101
        bcs     @badarg
:       lda     m_n
        cmp     #K_RUNS
        bcs     @full
        jsr     ends
        stz     m_cand                 ; first fit, from page 0 (bank 0's run is always the first)
        ldx     #0
@gap:   cpx     m_end                  ; the gap ends at run X's start, or at the RAM's end past the last
        bcc     :+
        lda     m_pages
        bra     :++
:       lda     m_runs + RUN_START,x
:       sta     m_gap
        jsr     fit
        bcc     @found
        cpx     m_end
        bcs     @nomem
        lda     m_runs + RUN_START,x
        clc
        adc     m_runs + RUN_COUNT,x
        sta     m_cand                 ; the next gap starts after run X
        txa
        clc
        adc     #RUN_SIZE
        tax
        bra     @gap
@found: jsr     open_slot              ; run X's place, the table above it moved up
        lda     m_s
        sta     m_runs + RUN_START,x
        lda     m_req
        sta     m_runs + RUN_COUNT,x
        A8
        lda     m_flg
        xba
        lda     m_own
        A16                            ; the flags above the owner
        sta     m_runs + RUN_OWNER,x
        stz     m_runs + RUN_OWNER + 2,x
        inc     m_n
        lda     m_used
        clc
        adc     m_req
        sta     m_used
        ldx     m_s
        A8
        clc
        rts
@badarg:
        A8
        lda     #K_E_BADARG
        sec
@ret:   rts
@full:  A8
        lda     #K_E_FULL
        sec
        rts
@nomem: A8
        lda     #K_E_NOMEM
        sec
        rts

; mem_alloc_in (S12f, the memory group's): as mem_alloc, A the owner and X the pages, Y's low byte the MF_ flags and
; its high byte a bank: the run within that bank (1 to 255; 0 for any, which is mem_alloc). A, X and Y changed.
mem_alloc_in:
        .a8
        .i16
        pha
        A16
        tya
        xba
        A8
        sta     m_win
        A16
        tya
        and     #$00FF
        tay
        A8
        pla
        jsr     mem_alloc
        stz     m_win
        rts

; mem_take (S6): Y pages (1 or more) for owner A at page X exactly, as mem_alloc gives them (no flags): for an image
; linked at a fixed place (OOFS.BIN). Carry clear: X that page. Carry set, A the error: K_E_BADARG, K_E_FULL, K_E_NOMEM
; (not all of them free). A, X and Y changed.
mem_take:
        .a8
        .i16
        stx     m_tgt
        pha
        tyx                            ; the pages
        ldy     #1
        sty     m_take
        ldy     #0                     ; no flags
        pla
        jsr     mem_alloc
        stz     m_take                 ; (the low byte: the high one is always 0)
        rts

; fit (A16): in the gap m_cand to m_gap, m_req pages as m_flg asks (mem_take: at m_tgt). Carry clear: m_s their
; first page.
fit:
        .a16
        lda     m_take
        beq     @first
        lda     m_tgt                  ; mem_take's: that page, if the gap starts at or before it
        cmp     m_cand
        bcc     @no
        sta     m_s
        bra     @size
@first: lda     m_cand
        sta     m_s
        lda     m_win                  ; (S12f) within a bank: from its start at the earliest
        and     #$00FF
        beq     :+
        xba
        cmp     m_s
        bcc     :+
        sta     m_s
:       lda     m_flg
        and     #MF_BANK
        beq     @cross
        lda     m_s                    ; up to a bank's start
        clc
        adc     #$00FF
        bcs     @no
        and     #$FF00
        sta     m_s
@cross: lda     m_flg
        and     #MF_NOCROSS
        beq     @size
        lda     m_s                    ; would it cross into the next bank? then from that bank's start
        and     #$00FF
        clc
        adc     m_req
        cmp     #$0101
        bcc     @size
        lda     m_s
        ora     #$00FF
        inc     a
        beq     @no
        sta     m_s
@size:  lda     m_s
        clc
        adc     m_req
        bcs     @no
        cmp     m_gap
        beq     :+
        bcs     @no
:       pha                            ; (S12f) within a bank: ending by its end
        lda     m_win
        and     #$00FF
        beq     @fits
        inc     a
        xba
        cmp     1,s
        bcc     @out
@fits:  pla
        clc
        rts
@out:   pla
@no:    sec
        rts

; mem_free: the run that starts at page X, owner A's. Carry set, A the error: K_E_BADARG (owner 0 or OWN_FIXED),
; K_E_NOTFOUND (no run starts there, or not A's). A, X and Y changed. (S12f) mem_free_prog: the same, but only a run
; allocated with MF_PROG (the memory group's: a program's segments and the kernel's are K_E_NOTFOUND to it). (2.18,
; oodos issue 303) A run a DMA transfer names (mem_pin) is held back, MF_HELD, and freed at mem_unpin; carry clear as
; for a free. One held back already is K_E_NOTFOUND: it was freed once.
mem_free_prog:
        .a8
        .i16
        pha
        lda     #MF_PROG
        bra     mf_go
mem_free:
        .a8
        .i16
        pha
        lda     #0
mf_go:  sta     m_need
        pla
        sta     m_own
        stx     m_req
        jsr     own_ok
        bcs     @ret
        A16
        jsr     ends
        ldx     #0
@find:  cpx     m_end
        bcs     @none
        lda     m_runs + RUN_START,x
        cmp     m_req
        beq     @hit
        bcs     @none                  ; past it: the table is sorted
        txa
        clc
        adc     #RUN_SIZE
        tax
        bra     @find
@hit:   A8
        lda     m_runs + RUN_OWNER,x
        cmp     m_own
        bne     @none8
        lda     m_runs + RUN_FLAGS,x   ; (S12f) the flags mem_free_prog needs
        and     m_need
        cmp     m_need
        bne     @none8
        lda     m_runs + RUN_FLAGS,x   ; (2.18) held back already: freed once
        and     #MF_HELD
        bne     @none8
        A16
        lda     m_runs + RUN_START,x   ; (2.18) its pages a DMA transfer's: held back
        clc
        adc     m_runs + RUN_COUNT,x
        dec     a
        tay
        lda     m_runs + RUN_START,x
        jsr     mp_over
        bcc     mf_drop
        A8
        lda     m_runs + RUN_FLAGS,x
        ora     #MF_HELD
        sta     m_runs + RUN_FLAGS,x
        lda     #1
        sta     mp_any
        clc
@ret:   rts
@none:  A8
@none8: lda     #K_E_NOTFOUND
        sec
        rts

; mf_drop: (A16) the run at offset X out of the table: mem_free's, and mp_sweep's. Carry clear, A 8 bits; X kept.
mf_drop:
        .a16
        lda     m_used
        sec
        sbc     m_runs + RUN_COUNT,x
        sta     m_used
        jsr     close_slot
        dec     m_n
        A8
        clc
        rts

; mem_free_owner: every run owner A holds. X the pages freed. Carry set, A K_E_BADARG: owner 0 or OWN_FIXED. A, X
; and Y changed.
mem_free_owner:
        .a8
        .i16
        sta     m_own
        jsr     own_ok
        bcs     @ret
        A16
        jsr     ends
        stz     m_req                  ; the pages freed
        ldx     #0                     ; X: the run read
        ldy     #0                     ; Y: where the runs kept are written
@run:   cpx     m_end
        bcs     @end
        A8
        lda     m_runs + RUN_OWNER,x
        cmp     m_own
        A16
        bne     @keep
        lda     m_runs + RUN_COUNT,x   ; owner A's: dropped
        clc
        adc     m_req
        sta     m_req
        dec     m_n
        bra     @next
@keep:  stx     m_w
        cpy     m_w
        beq     @kept
        lda     m_runs + 0,x
        sta     m_runs + 0,y
        lda     m_runs + 2,x
        sta     m_runs + 2,y
        lda     m_runs + 4,x
        sta     m_runs + 4,y
        lda     m_runs + 6,x
        sta     m_runs + 6,y
@kept:  tya
        clc
        adc     #RUN_SIZE
        tay
@next:  txa
        clc
        adc     #RUN_SIZE
        tax
        bra     @run
@end:   lda     m_used
        sec
        sbc     m_req
        sta     m_used
        ldx     m_req
        A8
        clc
@ret:   rts
        .assert RUN_SIZE = 8, error, "mem_free_owner: a run is four words"

; mem_avail: X the free pages (some of them in gaps too small for a given request). A kept.
mem_avail:
        .a8
        .i16
        pha
        A16
        lda     m_pages
        sec
        sbc     m_used
        tax
        A8
        pla
        rts

; mem_largest (S12f): X the longest free run of pages, Y the longest within one bank (256 at most: a whole bank free
; if 256). A kept.
mem_largest:
        .a8
        .i16
        pha
        A16
        jsr     ends
        stz     m_req                  ; m_req: the longest; m_w: the longest in one bank
        stz     m_w
        stz     m_cand                 ; the gap's first page (bank 0's run is always the first)
        ldx     #0
@gap:   cpx     m_end                  ; the gap ends at run X's start, or at the RAM's end past the last
        bcc     :+
        lda     m_pages
        bra     :++
:       lda     m_runs + RUN_START,x
:       sta     m_gap
        sec
        sbc     m_cand
        beq     @next
        cmp     m_req
        bcc     :+
        sta     m_req
:       lda     m_cand                 ; the next bank's first page
        ora     #$00FF
        inc     a
        cmp     m_gap
        bcc     @split
        lda     m_gap                  ; the gap within one bank: all of it
        sec
        sbc     m_cand
        jsr     @one
        bra     @next
@split: sta     m_s                    ; across a bank's end: the piece before it,
        sec
        sbc     m_cand
        jsr     @one
        lda     m_gap                  ;   and after it, a bank at most
        sec
        sbc     m_s
        cmp     #$0100
        bcc     :+
        lda     #$0100
:       jsr     @one
@next:  cpx     m_end
        bcs     @done
        lda     m_runs + RUN_START,x
        clc
        adc     m_runs + RUN_COUNT,x
        sta     m_cand                 ; the next gap starts after run X
        txa
        clc
        adc     #RUN_SIZE
        tax
        bra     @gap
@done:  ldx     m_req
        ldy     m_w
        A8
        pla
        rts
@one:   cmp     m_w                    ; (A16) m_w the larger of it and A
        bcc     :+
        sta     m_w
:       rts

; mem_held (S12f): what owner A holds of the page allocator: mh_pages its pages, mh_blocks its runs allocated with
; MF_PROG and mh_bpages their pages; (2.18) not a run it freed that is held back (MF_HELD). A, X and Y changed.
mem_held:
        .a8
        .i16
        sta     m_own
        A16
        jsr     ends
        stz     mh_pages
        stz     mh_blocks
        stz     mh_bpages
        ldx     #0
@run:   cpx     m_end
        bcs     @done
        A8
        lda     m_runs + RUN_OWNER,x
        cmp     m_own
        bne     @next
        lda     m_runs + RUN_FLAGS,x   ; (2.18) freed, held back: not its
        and     #MF_HELD
        bne     @next
        A16
        lda     m_runs + RUN_COUNT,x
        clc
        adc     mh_pages
        sta     mh_pages
        A8
        lda     m_runs + RUN_FLAGS,x
        and     #MF_PROG
        beq     @next
        A16
        inc     mh_blocks
        lda     m_runs + RUN_COUNT,x
        clc
        adc     mh_bpages
        sta     mh_bpages
@next:  A16                            ; (from either width)
        txa
        clc
        adc     #RUN_SIZE
        tax
        bra     @run
@done:  A8
        rts

; mem_mine: (2.14, oodos issue 198) are pages X to Y (each its address / 256; X <= Y, Y below $F000: the CPU's RAM)
; every one owner A's? Above bank 0 a page is the owner's if a run of the page allocator holds it with that owner; in
; bank 0, if the pool's page is the owner's (a stack or a direct page); (2.18) not if it was freed and is held back
; (MF_HELD, b0_hold). Carry clear: all of them; carry set: not. A, X and Y changed.
mem_mine:
        .a8
        .i16
        sta     m_own
        sty     mm_last
        A16
        jsr     ends
@page:  txa                            ; X: the page looked at
        cmp     mm_last
        beq     :+
        bcs     @yes                   ; past the last: every one was the owner's
:       cmp     #$0100
        bcs     @runs
        cmp     #B0_PAGES              ; bank 0: the pool's page
        bcs     @no
        A8
        lda     b0_own,x
        cmp     m_own
        bne     @no
        jsr     b0_held                ; (2.18)
        A16
        bcs     @no
        inx
        bra     @page
@runs:  ldy     #0                     ; the run holding it: its start at or below, its end past
@run:   cpy     m_end
        bcs     @no
        txa
        cmp     m_runs + RUN_START,y
        bcc     @no                    ; (sorted: no run holds it)
        sec
        sbc     m_runs + RUN_START,y
        cmp     m_runs + RUN_COUNT,y
        bcc     @hit
        tya
        clc
        adc     #RUN_SIZE
        tay
        bra     @run
@hit:   A8
        lda     m_runs + RUN_OWNER,y
        cmp     m_own
        bne     @no
        lda     m_runs + RUN_FLAGS,y   ; (2.18)
        and     #MF_HELD
        A16
        bne     @no
        lda     m_runs + RUN_START,y   ; on past the run
        clc
        adc     m_runs + RUN_COUNT,y
        tax
        bra     @page
@yes:   A8
        clc
        rts
@no:    A8
        sec
        rts

; mem_pin: (2.18, oodos issue 303) pages A to Y (A <= Y) named by the DMA transfer of slot X (MP_AP, MP_VID, MP_SND), from
; once mem_mine has found them the caller's until mem_unpin: a free of a run that meets them is held back. A16 XY16
; in; A changed. A slot named again (the OO-AP's call checking more memory) names only the new pages.
mem_pin:
        .a16
        .i16
        sta     mp_lo,x
        tya
        sta     mp_hi,x
        lda     #1
        sta     mp_on,x
        rts

; mem_unpin: (2.18) slot Y's transfer over: its pages no longer named, and each free held back for them (and for no
; other slot's) done now (mp_sweep). Any widths in; A, X and the flags kept, Y changed.
mem_unpin:
        php
        rep     #$30
        .a16
        .i16
        pha
        phx
        tyx
        stz     mp_on,x
        A8
        lda     mp_any
        beq     :+
        jsr     mp_sweep
:       A16
        plx
        pla
        plp
        rts

; mp_over: (2.18) carry set if pages A to Y (A <= Y) meet a slot's pages (mem_pin). A16 XY16 in; A changed, X and Y
; kept.
mp_over:
        .a16
        .i16
        sta     mo_f
        sty     mo_l
        phx
        ldx     #2 * (MP_SLOTS - 1)
@slot:  lda     mp_on,x
        beq     @next
        lda     mp_hi,x                ; its last page before the first: clear of it
        cmp     mo_f
        bcc     @next
        lda     mo_l                   ; the last before its first: clear of it
        cmp     mp_lo,x
        bcc     @next
        plx
        sec
        rts
@next:  dex
        dex
        bpl     @slot
        plx
        clc
        rts

; mp_sweep: (2.18) each free held back (mp_any) done, if its pages meet no slot's now: a run of the page allocator
; marked MF_HELD taken out of the table (mf_drop), a run of the pool with its pages' bits in b0_hold freed (b0_drop);
; mp_any 0 if none is left. A 8 bits; A, X and Y changed.
mp_sweep:
        .a8
        .i16
        stz     mp_any
        A16
        jsr     ends
        ldx     #0
@run:   cpx     m_end
        bcs     @pool
        A8
        lda     m_runs + RUN_FLAGS,x
        and     #MF_HELD
        A16
        beq     @next
        lda     m_runs + RUN_START,x
        clc
        adc     m_runs + RUN_COUNT,x
        dec     a
        tay
        lda     m_runs + RUN_START,x
        jsr     mp_over
        bcs     @keep
        jsr     mf_drop                ; (A 8 bits back; X kept: the next run is there now)
        A16
        jsr     ends
        bra     @run
@keep:  A8
        lda     #1
        sta     mp_any
        A16
@next:  txa
        clc
        adc     #RUN_SIZE
        tax
        bra     @run
@pool:  A8
        ldx     #0
@page:  lda     b0_len,x               ; a run's first page, held back
        beq     @pnext
        jsr     b0_held
        bcc     @pnext
        A16
        lda     b0_len,x
        and     #$00FF
        sta     m_cnt
        txa
        clc
        adc     m_cnt
        dec     a
        tay
        txa
        jsr     mp_over
        A8
        bcs     @pkeep
        phx
        jsr     b0_drop
        plx
        bra     @pnext
@pkeep: lda     #1
        sta     mp_any
@pnext: inx
        cpx     #B0_PAGES
        bcc     @page
        rts

; own_ok: carry set, A K_E_BADARG, for owner A 0 or OWN_FIXED.
own_ok:
        .a8
        cmp     #0
        beq     :+
        cmp     #OWN_FIXED
        beq     :+
        clc
        rts
:       lda     #K_E_BADARG
        sec
        rts

; ends (A16): m_end, the table's end, m_n x RUN_SIZE.
ends:
        .a16
        lda     m_n
        asl     a
        asl     a
        asl     a
        sta     m_end
        rts

; open_slot (A16): the runs from offset X to the table's end moved up a run, MVP from the top. X kept.
open_slot:
        .a16
        stx     m_at
        lda     m_end
        sec
        sbc     m_at
        beq     @done
        dec     a
        sta     m_cnt
        lda     #.loword(m_runs) - 1
        clc
        adc     m_end
        tax                            ; the last byte moved,
        clc
        adc     #RUN_SIZE
        tay                            ;   and where it goes
        lda     m_cnt
        mvp     #OS_BANK, #OS_BANK
@done:  ldx     m_at
        rts

; close_slot (A16): the run at offset X taken out, the runs above it moved down, MVN from the bottom. X kept.
close_slot:
        .a16
        stx     m_at
        lda     m_end
        sec
        sbc     m_at
        sec
        sbc     #RUN_SIZE              ; the bytes above the run
        beq     @done
        dec     a
        sta     m_cnt
        lda     #.loword(m_runs) + RUN_SIZE
        clc
        adc     m_at
        tax                            ; the first byte moved,
        sec
        sbc     #RUN_SIZE
        tay                            ;   and where it goes
        lda     m_cnt
        mvn     #OS_BANK, #OS_BANK
@done:  ldx     m_at
        rts

; --- the bank 0 pool ---------------------------------------------------------------------------------------------

; b0_alloc_priv: (P2) as b0_alloc, but the pages marked private whoever the owner: a process's kernel stack, which
; is OWN_KERNEL's (its collector frees it, not its own end) but the process's alone. A, X and Y changed.
b0_alloc_priv:
        .a8
        .i16
        pha
        lda     #1
        sta     m_priv
        pla
        jsr     b0_alloc
        php
        stz     m_priv
        plp
        rts

; b0_alloc: X pages (1 to B0_PAGES) of the pool for owner A, first fit from $0000. Carry clear: X the address
; (page-aligned, in bank 0). Carry set, A the error: K_E_BADARG, K_E_NOMEM. (P2) The pages are marked shared if the
; owner is the kernel (OWN_KERNEL), else private (b0_shr). A, X and Y changed.
b0_alloc:
        .a8
        .i16
        sta     m_own
        stx     m_req
        jsr     own_ok
        bcs     @ret
        A16
        lda     m_req
        beq     @badarg
        cmp     #B0_PAGES + 1
        bcs     @badarg
        ldx     #0                     ; X: the run's first page tried
@try:   txa
        clc
        adc     m_req
        cmp     #B0_PAGES + 1
        bcs     @nomem                 ; not before the pool's end
        A8
        txy                            ; Y: each of its pages free?
:       lda     b0_own,y
        bne     @used
        iny
        A16
        tya
        stx     m_s
        sec
        sbc     m_s
        cmp     m_req
        A8
        bcc     :-
        ldy     m_req
        lda     m_own
        jsr     b0_take
        A16
        txa
        xba                            ; the page's address
        tax
        A8
        clc
@ret:   rts
@used:  A16
        iny                            ; on from the page after the one in use
        tyx
        bra     @try
@badarg:
        A8
        lda     #K_E_BADARG
        sec
        rts
@nomem: A8
        lda     #K_E_NOMEM
        sec
        rts

; b0_take: pool pages X to X + Y - 1 to owner A, a run; (P2) marked shared if the owner is the kernel's (OWN_KERNEL,
; OWN_FIXED) and b0_alloc_priv didn't ask otherwise, else private. X kept; A and Y changed.
b0_take:
        .a8
        phx
        sta     m_tk
        stz     m_shr
        cmp     #OWN_KERNEL
        beq     @kern
        cmp     #OWN_FIXED
        bne     @len
@kern:  lda     m_priv
        bne     @len
        inc     m_shr
@len:   A16
        tya
        A8
        sta     b0_len,x
        A16
        clc
        adc     b0_used
        sta     b0_used
        A8
@page:  lda     m_tk
        sta     b0_own,x
        phy
        jsr     b0_mark
        ply
        inx
        dey
        bne     @page
        plx
        clc
        rts

; b0_mark: (P2) pool page X's mark in b0_shr: shared if m_shr is 1, private (clear) if 0. X kept; A and Y changed.
b0_mark:
        .a8
        .i16
        jsr     b0_hb
        pha
        lda     m_shr
        beq     @clear
        pla
        ora     b0_shr,y
        sta     b0_shr,y
        rts
@clear: pla
        eor     #$FF
        and     b0_shr,y
        sta     b0_shr,y
        rts

; b0_hb: pool page X's bit in a map of a bit a page (b0_shr, b0_hold): Y its byte, A (8 bits) its bit. X kept.
b0_hb:
        .a8
        .i16
        A16
        txa
        lsr     a
        lsr     a
        lsr     a
        tay                            ; Y: its byte
        txa
        and     #7
        phx
        tax
        A8
        lda     b0_bits,x              ; A: its bit
        plx
        rts

; b0_held: (2.18, oodos issue 303) carry set if pool page X is held back from a free (b0_hold). X kept; A and Y
; changed.
b0_held:
        .a8
        .i16
        jsr     b0_hb
        and     b0_hold,y
        cmp     #1                     ; (carry set: its bit)
        rts

; b0_unhold: (2.18) pool page X's bit in b0_hold cleared. X kept; A and Y changed.
b0_unhold:
        .a8
        .i16
        jsr     b0_hb
        eor     #$FF
        and     b0_hold,y
        sta     b0_hold,y
        rts

        .rodata
b0_bits:        .byte   $01, $02, $04, $08, $10, $20, $40, $80
        .code

; b0_free: the pool's run at address X, owner A's. Carry set, A the error: K_E_BADARG (owner 0 or OWN_FIXED),
; K_E_NOTFOUND (no run starts there, or not A's). A, X and Y changed. (2.18, oodos issue 303) A run a DMA transfer
; names (mem_pin) is held back, its pages' bits set in b0_hold, and freed at mem_unpin; carry clear as for a free. One
; held back already is K_E_NOTFOUND: it was freed once.
b0_free:
        .a8
        .i16
        sta     m_own
        stx     m_req
        jsr     own_ok
        bcs     @ret
        lda     m_req                  ; page-aligned, inside the pool
        bne     @none
        lda     m_req + 1
        cmp     #B0_PAGES
        bcs     @none
        A16
        and     #$00FF
        tax
        A8
        lda     b0_len,x
        beq     @none                  ; not a run's first page
        lda     b0_own,x
        cmp     m_own
        bne     @none
        jsr     b0_held                ; (2.18) held back already: freed once
        bcs     @none
        A16
        lda     b0_len,x               ; (2.18) its pages a DMA transfer's: held back
        and     #$00FF
        sta     m_cnt
        txa
        clc
        adc     m_cnt
        dec     a
        sta     m_cnt                  ; (its last page)
        tay
        txa
        jsr     mp_over
        A8
        bcc     b0_drop
        lda     #1
        sta     mp_any
:       jsr     b0_hb                  ; each page's bit in b0_hold
        ora     b0_hold,y
        sta     b0_hold,y
        cpx     m_cnt
        inx
        bcc     :-
        clc
@ret:   rts
@none:  lda     #K_E_NOTFOUND
        sec
        rts

; b0_drop: the pool's run at page X freed: b0_free's, and mp_sweep's. Carry clear; A, X and Y changed.
b0_drop:
        .a8
        .i16
        lda     b0_len,x
        stz     b0_len,x
        A16
        and     #$00FF
        tay
        eor     #$FFFF
        sec
        adc     b0_used
        sta     b0_used
        A8
        stz     m_shr                  ; (P2) each page's mark gone with it
:       stz     b0_own,x
        phy
        jsr     b0_mark
        jsr     b0_unhold              ; (2.18)
        ply
        inx
        dey
        bne     :-
        clc
        rts

; b0_free_owner: every pool page owner A holds. X the pages freed. Carry set, A K_E_BADARG: owner 0 or
; OWN_FIXED. A, X and Y changed.
b0_free_owner:
        .a8
        .i16
        sta     m_own
        jsr     own_ok
        bcs     @ret
        ldx     #0
        ldy     #0                     ; Y: the pages freed
        stz     m_shr                  ; (P2) each page's mark gone with it
@page:  lda     b0_own,x
        cmp     m_own
        bne     :+
        stz     b0_own,x
        stz     b0_len,x
        phy
        jsr     b0_mark
        jsr     b0_unhold              ; (2.18) a held one too
        ply
        iny
:       inx
        cpx     #B0_PAGES
        bcc     @page
        A16
        tya
        tax
        eor     #$FFFF
        sec
        adc     b0_used
        sta     b0_used
        A8
        clc
@ret:   rts

; b0_avail: X the pool's free pages (in runs of any length). A kept.
b0_avail:
        .a8
        .i16
        pha
        A16
        lda     #B0_PAGES
        sec
        sbc     b0_used
        tax
        A8
        pla
        rts

; k_owner_free: everything owner A holds, in all three: what a program's end does. X the page allocator's pages
; freed, Y the pool's (DMA-only memory's freed too, not counted). Carry set, A K_E_BADARG: owner 0 or OWN_FIXED.
; A changed.
k_owner_free:
        .a8
        .i16
        jsr     own_ok
        bcs     @ret
        pha
        jsr     dm_free_owner          ; (S5)
        lda     1,s
        jsr     b0_free_owner          ; X: the pool's pages
        phx
        lda     3,s                    ; the owner again
        jsr     mem_free_owner         ; X: the page allocator's
        ply
        pla
        clc
@ret:   rts

; --- DMA-only memory (S5) ------------------------------------------------------------------------------------------

; dm_init: DMA-only memory empty, X units of it (DM_UNITS if dm_probe found it, 0 if not). Carry clear. A and X
; changed.
dm_init:
        .a8
        .i16
        cpx     #DM_UNITS + 1
        bcc     :+
        ldx     #DM_UNITS
:       stx     dm_units
        ldx     #0
        stx     dm_used
:       stz     dm_own,x
        stz     dm_len,x
        inx
        cpx     #DM_UNITS
        bcc     :-
        clc
        rts

; dm_probe: is the RAM under the top megabyte there? Two patterns written by DMA (channel 3, /TOPRAM) to its first
; and its last unit, then both read back: X DM_UNITS if both came back, else 0. Interrupts as they are; the main
; line only. A, X and Y changed.
dm_probe:
        .a8
        .i16
        A16
        lda     #$A55A
        sta     dm_pat
        lda     #$3CC3
        sta     dm_pat + 2
        A8
        ldx     #0
        jsr     dmp_put                ; the first unit's first bytes,
        ldx     #2
        jsr     dmp_put                ;   and the last unit's
        ldx     #0
        jsr     dmp_get
        bne     @none
        ldx     #2
        jsr     dmp_get
        bne     @none
        ldx     #DM_UNITS
        rts
@none:  ldx     #0
        rts

; dmp_put: dm_pat's word X/2 (X 0 or 2: the first or the last unit) to its place. dmp_get: back into dm_pat + 4,
; Z set if it is the same. A, X and Y changed.
dmp_put:
        .a8
        .i16
        jsr     dmp_at
        A16
        txa
        clc
        adc     #.loword(dm_pat)
        sta     cp_src
        A8
        lda     #OS_BANK
        sta     cp_src + 2
        stz     cp_src + 3             ; the CPU's view
        lda     #DMA_SP_RAM
        sta     cp_dst + 3
        jmp     k_copy
dmp_get:
        .a8
        .i16
        phx
        jsr     dmp_at
        A16
        lda     cp_dst
        sta     cp_src
        lda     cp_dst + 2             ; (the bank)
        sta     cp_src + 2
        lda     #.loword(dm_pat + 4)
        sta     cp_dst
        A8
        lda     #DMA_SP_RAM
        sta     cp_src + 3
        lda     #OS_BANK
        sta     cp_dst + 2
        stz     cp_dst + 3
        jsr     k_copy
        plx
        A16
        lda     dm_pat,x
        cmp     dm_pat + 4
        A8
        rts
dmp_at:  ;  cp_dst: the first unit's address (X 0) or the last unit's (X 2); cp_len 2.
        .a8
        .i16
        A16
        lda     #2
        sta     cp_len
        stz     cp_dst
        lda     #^DM_BASE
        cpx     #0
        beq     :+
        lda     #^(DM_BASE + (DM_UNITS - 1) * DM_UNIT)
        sta     cp_dst + 2
        lda     #.loword(DM_BASE + (DM_UNITS - 1) * DM_UNIT)
        sta     cp_dst
        A8
        rts
:       sta     cp_dst + 2
        A8
        rts

; dm_alloc: X units (1 to DM_RUN_MAX) of DMA-only memory for owner A, first fit. Carry clear: X the first unit (its
; address DM_BASE + X x DM_UNIT). Carry set, A the error: K_E_BADARG, K_E_NOMEM (none there, or no run so long).
; A, X and Y changed.
dm_alloc:
        .a8
        .i16
        sta     m_own
        stx     m_req
        jsr     own_ok
        bcs     @ret
        A16
        lda     m_req
        beq     @badarg
        cmp     #DM_RUN_MAX + 1
        bcs     @badarg
        ldx     #0                     ; X: the run's first unit tried
@try:   txa
        clc
        adc     m_req
        cmp     dm_units
        beq     :+
        bcs     @nomem                 ; not before the end
:       A8
        txy                            ; Y: each of its units free?
:       lda     dm_own,y
        bne     @used
        iny
        A16
        tya
        stx     m_s
        sec
        sbc     m_s
        cmp     m_req
        A8
        bcc     :-
        ;  Units X to X + m_req - 1: owner A's, a run.
        lda     m_req
        sta     dm_len,x
        A16
        lda     m_req
        clc
        adc     dm_used
        sta     dm_used
        A8
        phx
        ldy     m_req
        lda     m_own
:       sta     dm_own,x
        inx
        dey
        bne     :-
        plx
        clc
@ret:   rts
@used:  A16
        iny                            ; on from the unit after the one in use
        tyx
        bra     @try
@badarg:
        A8
        lda     #K_E_BADARG
        sec
        rts
@nomem: A8
        lda     #K_E_NOMEM
        sec
        rts

; dm_free: the run at unit X, owner A's. Carry set, A the error: K_E_BADARG (owner 0 or OWN_FIXED), K_E_NOTFOUND (no
; run starts there, or not A's). A, X and Y changed.
dm_free:
        .a8
        .i16
        sta     m_own
        jsr     own_ok
        bcs     @ret
        cpx     dm_units
        bcs     @none
        lda     dm_len,x
        beq     @none                  ; not a run's first unit
        lda     dm_own,x
        cmp     m_own
        bne     @none
        lda     dm_len,x
        stz     dm_len,x
        A16
        and     #$00FF
        tay
        eor     #$FFFF
        sec
        adc     dm_used
        sta     dm_used
        A8
:       stz     dm_own,x
        inx
        dey
        bne     :-
        clc
@ret:   rts
@none:  lda     #K_E_NOTFOUND
        sec
        rts

; dm_free_owner: every unit owner A holds. X the units freed. Carry set, A K_E_BADARG: owner 0 or OWN_FIXED. A, X
; and Y changed.
dm_free_owner:
        .a8
        .i16
        sta     m_own
        jsr     own_ok
        bcs     @ret
        ldx     #0
        ldy     #0                     ; Y: the units freed
@unit:  cpx     dm_units
        bcs     @end
        lda     dm_own,x
        cmp     m_own
        bne     :+
        stz     dm_own,x
        stz     dm_len,x
        iny
:       inx
        bra     @unit
@end:   A16
        tya
        tax
        eor     #$FFFF
        sec
        adc     dm_used
        sta     dm_used
        A8
        clc
@ret:   rts

; dm_avail: X DMA-only memory's free units (in runs of any length). A kept.
dm_avail:
        .a8
        .i16
        pha
        A16
        lda     dm_units
        sec
        sbc     dm_used
        tax
        A8
        pla
        rts
