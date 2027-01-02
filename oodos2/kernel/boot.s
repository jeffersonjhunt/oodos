; boot.s: OODOS 2.x's kernel, from the ROM's call to the idle loop (stage S2, hw/future/s2-boot.md; S3's memory,
; interrupts and time started in step 4: hw/future/s3-irq-mem.md).
;
; The ROM calls BOOT.BIN's first byte (sysarea.s's JML here) by JSL in native mode, A, X and Y 16 bits, decimal
; clear, A the boot record's address's low word and Y its bank, X 0, D 0, the data bank $01, interrupts on with the
; ROM's handlers live, its stack at $00FF7F (oo-2's hw/bios.md, "The call"). In order, the kernel:
;
;   1. checks the record through the pointer it was given: long enough for its header, a version K_RECVER or later
;      (">=", never "="), entries at least RC_SIZE long and a table that fits inside the record's length, and (P6a)
;      RAM past bank 2, the kernel's FARBSS (hw/future/p6.md, section 1). A record it refuses is said on the ROM's
;      console, and the kernel goes back to the ROM by RTL, which says "boot: BOOT.BIN came back" and starts the
;      monitor;
;   2. (2.14, oodos issue 171) copies its FARRO, the read-only data that needn't be in bank 1, and (2.14, oodos issue
;      13) its FARCODE after it, the code that needn't be (ooap.s), from their images in BOOT.BIN to bank 2, in one
;      copy (kernel.cfg; the ROM leaves a booted system every bank but bank 0's system area), then
;      zeroes its BSS, bank 1 RAM the file didn't cover and FARRO's image now, with the ROM still in charge;
;   3. copies what it needs of the record into bank 1: the header's first RB_TABLE bytes and each entry's first
;      RC_SIZE bytes, so a later version's longer header or entries are read the same way;
;   4. takes the machine: interrupts off; every card's interrupt enable off (the ROM's COM1 and USB key
;      interrupts, the timebase's tick, DMA's, and each protocol card's in the record), the DMA channels stopped;
;      its own stack (OS_KSTACK_TOP, in the record's room now that it is read); the system area's image copied into
;      bank 0; (P6a) FARBSS zeroed, in bank 2, the ROM done with; D = OS_DP; IVBASE at its table; then (S3)
;      memory (mem_init: the RAM from the record, the fixed regions held), a pool page for its interrupt handlers'
;      direct page, (P2) the file stack from the pool (OS_KSTACK_PAGES,
;      room for OOFS.BIN's C: S4's kernel stack until then), its own process record with its kernel stack, the handler table (every
;      ID unclaimed), the time-base (the mirror, the tick's handler and interrupt); then interrupts on; then (S5) the
;      block layer (blk.s): DMA-only memory, the sector cache, the SD card's driver (sd.s) and its interrupt;
;   5. starts its console (console.s): COM1, its input and the USB keyboard's on their interrupts (kbd.s), then the
;      video card's text surface;
;   6. prints the banner, the ROM, the RAM and the card table from the record, the memory free, the time-base and
;      its own process, then (S5) the cache and the SD card, on both;
;   7. (P2) starts its own process as a thread (sched.s's k_start, at k_main) and becomes CPU 0's idle context
;      (k_idle), which switches to it; the thread (S8, hw/future/s8-shell.md) mounts the card's SYSTEM.OOF as SYSTEM: and runs the shell, SYSTEM:/System/
;      SHELL.816, again each time it ends (run.s's sys_start), (2.13, oodos issue 95) one on each terminal: terminal 0,
;      the main screen's, and COM1's;
;   8. on a terminal whose shell can't run (no SYSTEM.OOF, no shell, or the shell faulted, said by sys_start), the
;      kernel's console (kc_key, sys_start's for that terminal's keys), the idle loop of S2-S7 cut down: Return tries
;      the system again; ^T gives a status line (the time,
;      the ticks, the interrupts counted, the keys lost, the memory free); Break, twice within a second, the ROM's
;      monitor; an unclaimed IRQ irq.s silenced and (S5) an SD card put in or taken out are said; other keys are
;      echoed, so the keyboard can be seen to work. (Build 9: the debugging kernel's ^R, which started S4's OO2P
;      program at $020000 here for the earlier stages' tests, is gone; they run .816 programs through the shell.)

        .include "kernel.inc"
        .macpack longbranch

        .export start
        .import __BSS_RUN__, __BSS_SIZE__
        .import __PRIVATE_RUN__, __PRIVATE_SIZE__
        .import __FARRO_LOAD__, __FARRO_RUN__, __FARRO_SIZE__
        .import __FARCODE_LOAD__, __FARCODE_RUN__, __FARCODE_SIZE__
        .import __FARBSS_RUN__, __FARBSS_SIZE__

        .zeropage
kr_ptr:         .res    4              ; the ROM's record (its bank in +2), while it is read; +3 kept 0
kp_str:         .res    3              ; a string, for rom_puts and k_puts
k_tmp:          .res    4
k_t0:           .res    2              ; k_ms_start's count
k_num:          .res    2              ; k_dec's value
kr_size:        .res    2              ; RB_CARDSZ, the ROM's entry size
kr_left:        .res    2              ; entries left to copy or print
kr_ent:         .res    2              ; the entry: its offset in the ROM's record,
kr_dst:         .res    2              ;   and in kr_cards
f_kind:         .res    2              ; fault: its kind, and what the CPU pushed
f_p:            .res    1
f_pc:           .res    2
f_pbr:          .res    1
f_who:          .res    1              ;   the ID, for FK_STUCK
f_slk:          .res    2              ;   (P6b) FK_LOCK's own name, 0 the kernel lock's: a sleep lock's
                                       ;   (k_slockheld), (oodos issue 251) an interrupt-safe lock's (k_ilkheld)

        .bss
cn_k:           .res    2              ; (2.1) cards_new: the card's kind, 0 to CN_KINDS - 1 (its high byte 0)
cn_b:           .res    2              ;   a DP_FEATURES byte's number (its high byte 0)
cn_blk:         .res    2              ;   the card's block's low word ($n000)
cn_maj:         .res    1              ;   its firmware's version
cn_min:         .res    1
cn_kn:          .res    1              ;   (2.14) its revision this OODOS drives (cn_known's)
kr_hdr:         .res    RB_TABLE       ; the record's header, as version 1 lays it out
kr_cards:       .res    K_CARDS_MAX * RC_SIZE ; its card table, RC_SIZE bytes an entry
kr_n:           .res    1              ; the entries

; F_ISTK: (oodos issue 251, review RK1-4) this CPU's interrupt stack's top in A, from its record, or OS_ISTACK_TOP
; while the record's is 0 (a fault before proc_init fills it). A16 XY16; X this CPU's record.
.macro F_ISTK
        KCPU
        lda     f:PC_ISTACK + OS_BANK * $10000,x
        bne     * + 2 + 3
        lda     #OS_ISTACK_TOP
.endmacro

        .code

; --- 1-3: the record, while the ROM is still in charge (D = 0: the pool's first page) -------------------------------
; (2.14, oodos issue 171) Nothing before FARRO's copy (2) uses BSS, which lies over FARRO's image, nor FARRO: the
; refusal's words (rec_refused's) are RODATA's, in bank 1.
start:
        .a16
        .i16
        sta     kr_ptr
        sty     kr_ptr + 2             ; the bank, and a 0 above it
        ; 1. The checks, 16 bits wide. Each failure leaves X the message, then rec_refused.
        ldx     #.loword(s_short)
        ldy     #RB_LEN
        lda     [kr_ptr],y
        cmp     #RB_TABLE
        bcc     @bad
        ldx     #.loword(s_old)
        ldy     #RB_VER
        lda     [kr_ptr],y
        cmp     #K_RECVER
        bcc     @bad
        ;    The table: RB_NCARDS entries of RB_CARDSZ bytes from RB_CARDS, inside RB_LEN.
        ldx     #.loword(s_table)
        ldy     #RB_CARDSZ
        lda     [kr_ptr],y
        and     #$00FF
        cmp     #RC_SIZE
        bcc     @bad
        sta     kr_size
        ldy     #RB_NCARDS
        lda     [kr_ptr],y
        and     #$00FF
        cmp     #K_CARDS_MAX + 1
        bcs     @bad
        sta     kr_left
        ldy     #RB_CARDS
        lda     [kr_ptr],y
        cmp     #RB_TABLE
        bcc     @bad
        ldy     kr_left
        beq     @fits
:       clc
        adc     kr_size                ; past each entry (15 x 255 at most: no carry out of 16 bits)
        dey
        bne     :-
@fits:  ldy     #RB_LEN
        cmp     [kr_ptr],y
        beq     :+
        bcs     @bad                   ; (the table runs past the record's end)
:       ldx     #.loword(s_small)      ; (P6a) the RAM past bank 2: the kernel's banks, FARBSS's the third
        ldy     #RB_RAM + 2
        lda     [kr_ptr],y             ; (bytes 2-3: the RAM's size in banks)
        cmp     #OS_FBANK + 1
        bcs     @copy
@bad:   jmp     rec_refused            ; (a check above failed)
        .assert ^__FARBSS_RUN__ = OS_FBANK, error, "start: FARBSS in bank OS_FBANK (kernel.cfg)"
        .assert ^__FARRO_RUN__ = OS_FBANK, error, "start: FARRO in bank OS_FBANK (kernel.cfg; k_putf's)"
        .assert ^__FARRO_LOAD__ = OS_BANK, error, "start: FARRO's image in BOOT.BIN, in bank OS_BANK (kernel.cfg)"
        .assert ^__FARCODE_RUN__ = OS_FBANK, error, "start: FARCODE in bank OS_FBANK (kernel.cfg)"
        .assert __FARCODE_LOAD__ = __FARRO_LOAD__ + __FARRO_SIZE__, error, "start: FARCODE's image after FARRO's"
        .assert __FARCODE_RUN__ = __FARRO_RUN__ + __FARRO_SIZE__, error, "start: FARCODE after FARRO in bank 2"
@copy:  ; 2. (2.14) FARRO from its image to bank 2, RAM there now; then BSS zeroed, the image with it.
        ldx     #.loword(__FARRO_LOAD__)
        ldy     #.loword(__FARRO_RUN__)
        lda     #__FARRO_SIZE__ + __FARCODE_SIZE__ - 1 ; ((2.14) FARCODE's with it, after it in both: one copy)
        mvn     #OS_BANK, #OS_FBANK    ; (the data bank is FARRO's after it)
        phk
        plb                            ; the kernel's bank again
        A8
        ldx     #0
:       stz     .loword(__BSS_RUN__),x
        inx
        cpx     #__BSS_SIZE__
        bcc     :-
        ldx     #0                     ; (oodos issue 251) and the private page, both CPUs' records
:       stz     .loword(__PRIVATE_RUN__),x
        inx
        cpx     #__PRIVATE_SIZE__
        bcc     :-
        A16
        .assert ^__PRIVATE_RUN__ = OS_BANK, error, "start: the private page in the kernel's bank"
        ; 3. The header's first RB_TABLE bytes, then each entry's first RC_SIZE.
        ldy     #0
:       lda     [kr_ptr],y
        sta     kr_hdr,y
        iny
        iny
        cpy     #RB_TABLE
        bcc     :-
        lda     kr_hdr + RB_CARDS
        sta     kr_ent
        stz     kr_dst
        lda     kr_left
        A8
        sta     kr_n
        A16
        beq     @took
@entry: ldy     kr_ent
        ldx     kr_dst
:       lda     [kr_ptr],y
        sta     kr_cards,x
        iny
        iny
        inx
        inx
        txa
        sec
        sbc     kr_dst
        cmp     #RC_SIZE
        bcc     :-
        lda     kr_ent
        clc
        adc     kr_size                ; RB_CARDSZ: a later version's longer entry is stepped over
        sta     kr_ent
        stx     kr_dst
        dec     kr_left
        bne     @entry
@took:  A8

; --- 4: the machine taken ------------------------------------------------------------------------------------------
        sei
        jsr     k_quiet
        A16
        lda     #OS_KSTACK_TOP
        tcs
        ldx     #.loword(OS_IMAGE)     ; the system area's image, from BOOT.BIN into bank 0
        ldy     #.loword(OS_CALL)
        lda     #$0800 - 1
        mvn     #OS_BANK, #^OS_CALL    ; (the data bank is 0 after it)
        phk
        plb                            ; the kernel's bank again
        A8                             ; (P6a) FARBSS, bank 2's: zeroed here, the ROM done with (it may have used it)
        ldx     #0
        lda     #0
:       sta     f:__FARBSS_RUN__,x
        inx
        cpx     #__FARBSS_SIZE__
        bcc     :-
        A16
        lda     #OS_DP
        tcd
        A8
        lda     #<OS_IVT
        sta     f:NB_IVBASEL
        lda     #>OS_IVT
        sta     f:NB_IVBASEH
        jsr     mem_init               ; S3: the allocators, the fixed regions held
        ldx     #1
        lda     #OWN_KERNEL
        jsr     b0_alloc               ; the kernel's handlers' direct page, a page of the pool
        stx     k_idp
        ldx     #OS_KSTACK_PAGES       ; S4: the kernel's stack from the pool (S3's P8); (P2) the file stack (2 KB),
        lda     #OWN_KERNEL            ;   OOFS.BIN's C's (fs.s's ofs_enter). The boot stays on its own stack, which
        jsr     b0_alloc               ;   is the idle context's when it is done (8)
        A16
        stx     k_fstk                 ; (the pool is empty here, so it can't fail)
        txa
        clc
        adc     #OS_KSTACK_PAGES * $100 - 1
        sta     k_fstop
        lda     #K_GUARD               ; (DS2) the file stack's guard, its lowest word, checked at each return from
        sta     f:$000000,x            ;   the C (fs.s's ofs_enter)
        A8
        jsr     proc_init              ; the kernel's process record and (P2) its kernel stack; (P1) this CPU's record
        A16
        KLOCK                          ; (P1) the boot holds the kernel lock from here, for the kernel's process, until
        A8                             ;   (P2) it hands over to the kernel's thread (8)
        jsr     irq_init               ; every ID to irq_unclaimed
        jsr     time_init              ; the mirror, the tick
        jsr     rt_init                ; the real-time clock: its time read, unless it is LOST (s-rtc.md)
        cli                            ; the table is live: interrupts may come
        jsr     blk_init               ; (S5) DMA-only memory, the sector cache, the SD card's driver

; --- 5-6: the console and the banner ------------------------------------------------------------------------------
        jsr     con_init               ; COM1
        jsr     kbd_init               ; (S4's P9) the keys: COM1's and the USB keyboard's interrupts, one queue
        jsr     vid_init               ; the screen, or why not (said on COM1)
        jsr     snd_init               ; (S12c) the sound card, or why not (said)
        jsl     cpu1_start             ; (oodos issue 252) CPU 1, if the dual-816 card has one fitted (smp.s)
        jsr     banner
        jsr     rt_banner              ; the clock's line: the date and time, or why there is none
        jsr     blk_banner             ; (S5) the cache's line and the SD card's
        jsr     kbd_banner             ; (P9) where keys come from
        jsr     cards_new              ; (2.1) a card or firmware newer than this OODOS knows: said
        jsr     term_load              ; (2.11) TERM.BIN from the card, the screen's terminal, or why not
        jsr     ofs_load               ; (S6) OOFS.BIN from the card, the file group's C, or why not

; --- 7-8: the kernel's thread, and the boot the idle context (P2) ---------------------------------------------------
; (P2: hw/future/sched.md, section 1) The kernel's process becomes a thread on its kernel stack, made ready to start
; at k_main; the boot drops the lock and becomes CPU 0's idle context (sched.s's k_idle, on the boot's stack), which
; switches to it at once.
        A16
        ldx     #.loword(k_procs)
        jsr     k_start                ; its first frame, ready
        stz     K_CUR                  ; this CPU: idle, holding nothing
        KUNLOCK
        jmp     k_idle

; k_main: (P2) the kernel's thread, from its first frame (sched.s's k_first, the kernel lock taken): A 8 bits, X and
; Y 16, D and the data bank the kernel's, interrupts on.
; 7: the system and the shell (S8): back only if the shell can't run, having said why.
k_main:
        .a8
        .i16
        jmp     sys_start              ; (run.s: it never comes back)

; --- 8: the kernel's console ---------------------------------------------------------------------------------------
; kc_key: (2.13, oodos issue 95) for a terminal without a shell (sys_start's), Y (16 bits) its number: what its next
; key asks, if one is waiting: ^T the status; Return, carry set: the system again (a card put in since, say); another
; key echoed (k_putc: on both). Carry clear for any other, or none. A8 XY16; A and X changed, Y kept.
kc_key:
        .a8
        .i16
        jsr     k_key                  ; (P9) the terminal's key queue
        bcc     @none
        cmp     #$14                   ; ^T: the status
        bne     :+
        phy
        jsr     status
        ply
        bra     @none
:       cmp     #$0D                   ; Return: the system again
        bne     :+
        jsr     k_crlf
        sec
        rts
:       jsr     k_putc
@none:  clc
        rts

; rec_refused: X the message's address in this bank (A 16 bits, X and Y 16). Said on the ROM's console with the
; record's length and version as it gave them, then back to the ROM by RTL. The stack, D and the data bank are as
; the ROM's call left them: nothing before here changed them.
rec_refused:
        .a16
        .i16
        phx
        ldx     #.loword(s_refused)
        jsr     rom_puts
        plx
        jsr     rom_puts
        ldx     #.loword(s_rec)
        jsr     rom_puts
        ldy     #RB_LEN
        jsr     rom_word
        ldx     #.loword(s_rec2)
        jsr     rom_puts
        ldy     #RB_VER
        jsr     rom_word
        ldx     #.loword(s_eol)
        jsr     rom_puts
        AXY16
        rtl

; rom_puts: the string at X (this bank) on the ROM's console. Called and returning A, X and Y 16 bits.
rom_puts:
        stx     kp_str
        AXY8
        lda     #OS_BANK
        sta     kp_str + 2
        ldy     #0
:       lda     [kp_str],y
        beq     :+
        jsl     ROM_PUTC               ; (it keeps Y)
        iny
        bne     :-
:       AXY16
        rts

; rom_word: the record's word at offset Y, in hex, on the ROM's console. A, X and Y 16 bits.
rom_word:
        sty     k_tmp
        AXY8
        ldy     k_tmp
        iny
        lda     [kr_ptr],y
        jsl     ROM_PUTHEX
        ldy     k_tmp
        lda     [kr_ptr],y
        jsl     ROM_PUTHEX
        AXY16
        rts

; --- the banner (6) ------------------------------------------------------------------------------------------------
; The title and build and (2.14, oodos issue 186) the CPUs brought up, the ROM's version and the record's, the RAM, and a line for each card in the record.
banner:
        .a8
        .i16
        ldx     #.loword(s_title)
        jsr     k_putf
        ldx     #OS_BUILD
        stx     k_num
        jsr     k_dec
        ldx     #.loword(s_cpus)       ; ((2.14, oodos issue 186) ", 1 CPU": those brought up, k_ncpus)
        jsr     k_putf
        lda     f:k_ncpus
        jsr     dec8
        ldx     #.loword(s_cpu1)
        lda     f:k_ncpus
        cmp     #1
        beq     :+
        ldx     #.loword(s_cpun)
:       jsr     k_putf
        ldx     #.loword(s_rom)
        jsr     k_putf
        lda     kr_hdr + RB_ROMMAJ
        jsr     dec8
        lda     #'.'
        jsr     k_putc
        lda     kr_hdr + RB_ROMMIN
        jsr     dec8
        ldx     #.loword(s_recver)
        jsr     k_putf
        ldx     kr_hdr + RB_VER
        stx     k_num
        jsr     k_dec
        jsr     k_crlf
        ;  The RAM in KB: RB_RAM / 1024, from its bytes 1-3 (16 MB at most: 16,384 KB).
        ldx     #.loword(s_ram)
        jsr     k_putf
        A16
        lda     kr_hdr + RB_RAM + 1
        lsr     a
        lsr     a
        sta     k_num
        lda     kr_hdr + RB_RAM + 3
        and     #$0003
        xba
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a                      ; bits 24-25 into 14-15
        ora     k_num
        sta     k_num
        A8
        jsr     k_dec
        ldx     #.loword(s_kb)
        jsr     k_putf
        ;  The cards.
        ldx     #.loword(s_cards)
        jsr     k_putf
        ldy     #0                     ; Y: the entry's offset in kr_cards
        lda     kr_n
        sta     kr_left
        beq     @end
@card:  ldx     #.loword(s_module)
        jsr     k_putf
        lda     kr_cards + RC_MODULE,y
        jsr     hexdigit
        ldx     #.loword(s_id)
        jsr     k_putf
        lda     kr_cards + RC_ID,y
        jsr     k_hex
        ldx     #.loword(s_colon)
        jsr     k_putf
        A16
        tya
        clc
        adc     #.loword(kr_cards + RC_NAME)
        tax
        A8
        jsr     k_puts                 ; the ROM's name for it
        lda     kr_cards + RC_FLAGS,y
        and     #RCF_DP
        beq     @eol
        ldx     #.loword(s_class)
        jsr     k_putf
        lda     kr_cards + RC_CLASS,y
        jsr     dec8
        ldx     #.loword(s_fw)
        jsr     k_putf
        lda     kr_cards + RC_FWMAJ,y
        jsr     dec8
        lda     #'.'
        jsr     k_putc
        lda     kr_cards + RC_FWMIN,y
        jsr     dec8
        ldx     #.loword(s_mem)
        jsr     k_putf
        ldx     kr_cards + RC_MEM,y
        stx     k_num
        jsr     k_dec
        ldx     #.loword(s_mem2)
        jsr     k_putf
@eol:   jsr     k_crlf
        A16
        tya
        clc
        adc     #RC_SIZE
        tay
        A8
        dec     kr_left
        bne     @card
@end:   ;  S3: the memory free, the time-base, the kernel's process.
        jsr     mem_line
        ldx     #.loword(s_time_a)
        jsr     k_putf
        ldx     #OS_TICK_MS
        stx     k_num
        jsr     k_dec
        ldx     #.loword(s_time_b)
        bit     t_flags
        bmi     :+
        ldx     #.loword(s_time_c)
:       jsr     k_putf
        ldx     K_CUR                  ; the running process: the kernel's own
        ldy     #.loword(s_proc_a)
        jsr     k_putf_y
        lda     a:PR_ID,x
        jsr     dec8
        lda     #':'
        jsr     k_putc
        lda     #' '
        jsr     k_putc
        phx
        A16
        txa
        clc
        adc     #PR_NAME
        tax
        A8
        jsr     k_puts
        plx
        ldy     #.loword(s_proc_b)
        jsr     k_putf_y
        lda     a:PR_STACK + 1,x
        jsr     k_hex
        lda     a:PR_STACK,x
        jsr     k_hex
        lda     #'-'
        jsr     k_putc
        lda     #'$'
        jsr     k_putc
        A16
        lda     a:PR_STACK,x
        clc
        adc     a:PR_STKSZ,x
        dec     a
        sta     k_num
        A8
        lda     k_num + 1
        jsr     k_hex
        lda     k_num
        jsr     k_hex
        ldy     #.loword(s_proc_c)
        jsr     k_putf_y
        lda     a:PR_DP + 1,x
        jsr     k_hex
        lda     a:PR_DP,x
        jsr     k_hex
        jmp     k_crlf

; k_putf_y: the string at Y, in FARRO's bank ((2.14) k_putf's). A, X and Y kept.
k_putf_y:
        .a8
        .i16
        phx
        phy
        plx
        jsr     k_putf
        plx
        rts

; mem_kb: the page allocator's free memory in KB. mem_avail's pages / 4. A, X and Y kept.
mem_kb:
        .a8
        .i16
        pha
        phx
        jsr     mem_avail
        A16
        txa
        lsr     a
        lsr     a
        sta     k_num
        A8
        jsr     k_dec
        plx
        pla
        rts

; b0_bytes: the bank 0 pool's free bytes (b0_avail's pages x 256). A, X and Y kept.
b0_bytes:
        .a8
        .i16
        pha
        phx
        jsr     b0_avail
        A16
        txa
        xba
        sta     k_num
        A8
        jsr     k_dec
        plx
        pla
        rts

; mem_line: "Memory: n KB free; bank 0's pool n bytes free". A, X and Y changed.
mem_line:
        .a8
        .i16
        ldx     #.loword(s_mem_a)
        jsr     k_putf
        jsr     mem_kb
        ldx     #.loword(s_mem_b)
        jsr     k_putf
        jsr     b0_bytes
        ldx     #.loword(s_mem_c)
        jmp     k_putf

; status: ^T's lines: the milliseconds since the machine started (the mirror), the ticks and the interrupts
; counted (spurious, and unclaimed); the keys lost; (oodos issue 252) the CPUs running; then the memory free. A, X and Y changed.
status:
        .a8
        .i16
        ldx     #.loword(s_st_a)
        jsr     k_putf
        jsr     k_ms_read
        stx     k_n32
        sty     k_n32 + 2
        jsr     k_dec32
        ldx     #.loword(s_st_b)
        jsr     k_putf
        jsr     k_ticks_read           ; (P1: read twice until it agrees, not under SEI)
        stx     k_n32
        sty     k_n32 + 2
        jsr     k_dec32
        ldx     #.loword(s_st_c)
        jsr     k_putf
        A16
        lda     f:k_spurious
        sta     k_num
        A8
        jsr     k_dec
        ldx     #.loword(s_st_f)
        jsr     k_putf
        ldx     k_unc_total
        stx     k_num
        jsr     k_dec
        ldx     #.loword(s_st_g)
        jsr     k_putf
        ldx     #.loword(s_st_k)       ; (P9) keys the full queue dropped
        jsr     k_putf
        ldx     k_klost
        stx     k_num
        jsr     k_dec
        ldx     #.loword(s_st_l)
        jsr     k_putf
        ldx     #.loword(s_st_n)       ; (oodos issue 252) the CPUs running: CPU 1's start's (k_ncpus)
        jsr     k_putf
        lda     f:k_ncpus
        jsr     dec8
        ldx     #.loword(s_st_r)
        jsr     k_putf
        jmp     mem_line

; --- (2.1) the cards newer than this OODOS knows -------------------------------------------------------------------
; cards_new: at boot, after the banners, a line for each card OODOS drives that is newer than it knows (oo-2's
; hw/design.md, "The ID byte is the hardware" and "A card's firmware version and features"; the owner, 2026-12-05):
;
;   - a later board revision: "<card> revision <n>: this OODOS drives revision <m>" (the driver drives it as m);
;   - a register card's firmware with feature bits this OODOS doesn't know (IO_FWFEAT against cn_feat):
;     "<card> firmware <maj>.<min>: features $<hh> need a later OODOS";
;   - a protocol card's DP_VERSION past DP_VERSION_1: "<card> protocol version <n>: this OODOS knows 1"; and each
;     DP_FEATURES byte with bits this OODOS doesn't name: "<card> firmware <maj>.<min>: features byte <b> $<hh>
;     need a later OODOS".
;
; Nothing for a card not fitted, of another type, or earlier than OODOS knows (its driver's own lines say so), nor
; for an unversioned register card (IO_FWMAJ IO_FW_NONE). The card's type is its module here (ID $Bx at module B).
; Once, from the boot. A, X and Y changed.
CN_KINDS        = 6                    ; the USB card, SD, serial, sound, video, (2.14) the OO-AP
cards_new:
        .a8
        .i16
        stz     cn_k
        stz     cn_k + 1
@card:  ldx     cn_k                   ; ((2.14) FARRO's tables, by X)
        lda     f:cn_known,x
        sta     cn_kn
        A16
        txa
        asl     a
        tax
        lda     f:cn_block,x
        sta     cn_blk
        tax
        A8
        lda     f:IO_BASE + IO_ID,x
        cmp     #$FF
        jeq     @next                  ; not fitted
        eor     cn_kn
        and     #$F0
        jne     @next                  ; another type
        lda     f:IO_BASE + IO_ID,x
        cmp     cn_kn
        jcc     @next                  ; earlier: its driver says so
        beq     @fw
        ;  A later board revision.
        jsr     cn_name
        ldx     #.loword(s_cn_rev)
        jsr     k_putf
        ldx     cn_blk
        lda     f:IO_BASE + IO_ID,x
        and     #$0F
        jsr     dec8
        ldx     #.loword(s_cn_drives)
        jsr     k_putf
        lda     cn_kn
        and     #$0F
        jsr     dec8
        jsr     k_crlf
@fw:    ldx     cn_blk
        lda     f:IO_BASE + DP_MAGIC,x
        cmp     #<DP_MAGIC_V
        bne     @reg
        lda     f:IO_BASE + DP_MAGIC + 1,x
        cmp     #>DP_MAGIC_V
        bne     @reg
        ;  A protocol card: its protocol's version, then each DP_FEATURES byte.
        lda     f:IO_BASE + DP_FWVER,x
        sta     cn_maj
        lda     f:IO_BASE + DP_FWVER + 1,x
        sta     cn_min
        lda     f:IO_BASE + DP_VERSION,x
        cmp     #DP_VERSION_1 + 1
        bcc     :+
        jsr     cn_name
        ldx     #.loword(s_cn_proto)
        jsr     k_putf
        ldx     cn_blk
        lda     f:IO_BASE + DP_VERSION,x
        jsr     dec8
        ldx     #.loword(s_cn_knows)
        jsr     k_putf
        jsr     k_crlf
:       stz     cn_b
@byte:  A16
        lda     cn_k
        asl     a
        asl     a
        asl     a
        ora     cn_b                   ; (cn_b's high byte 0)
        tax                            ; cn_feat's byte for this card and this byte
        A8
        lda     f:cn_feat,x
        eor     #$FF
        pha
        A16
        lda     cn_blk
        clc
        adc     cn_b
        tax
        A8
        pla
        and     f:IO_BASE + DP_FEATURES,x
        beq     :+
        sec                            ; with its byte's number
        jsr     cn_feats
:       inc     cn_b
        lda     cn_b
        cmp     #8
        bcc     @byte
        bra     @next
@reg:   ;  A register card: its firmware's features, if it has version registers.
        lda     f:IO_BASE + IO_FWMAJ,x
        cmp     #IO_FW_NONE
        beq     @next
        sta     cn_maj
        lda     f:IO_BASE + IO_FWMIN,x
        sta     cn_min
        phx                            ; ((2.14) cn_feat's, by X: the card's block's kept)
        A16
        lda     cn_k
        asl     a
        asl     a
        asl     a
        tax
        A8
        lda     f:cn_feat,x
        plx
        eor     #$FF
        and     f:IO_BASE + IO_FWFEAT,x
        beq     @next
        clc                            ; one byte: no number
        jsr     cn_feats
@next:  inc     cn_k
        lda     cn_k
        cmp     #CN_KINDS
        jcc     @card
        rts

; cn_feats: A the feature bits this OODOS doesn't know, carry set to name the byte (cn_b): the line said.
cn_feats:
        php
        pha
        jsr     cn_name
        ldx     #.loword(s_cn_fw)
        jsr     k_putf
        lda     cn_maj
        jsr     dec8
        lda     #'.'
        jsr     k_putc
        lda     cn_min
        jsr     dec8
        ldx     #.loword(s_cn_feat)
        jsr     k_putf
        pla
        plp
        bcc     :+
        ldx     #.loword(s_cn_byte)
        jsr     k_putf
        pha
        lda     cn_b
        jsr     dec8
        lda     #' '
        jsr     k_putc
        pla
:       pha
        lda     #'$'
        jsr     k_putc
        pla
        jsr     k_hex
        ldx     #.loword(s_cn_need)
        jsr     k_putf
        jmp     k_crlf

; cn_name: the card cn_k's name. A kept.
cn_name:
        pha
        A16
        lda     cn_k
        asl     a
        tax
        lda     f:cn_names,x
        tax
        A8
        jsr     k_putf
        pla
        rts

; dec8: A (8 bits) in decimal. X and Y kept.
dec8:   sta     k_num
        stz     k_num + 1
        jmp     k_dec

; hexdigit: A's low four bits as one hex digit. X and Y kept.
hexdigit:
        and     #$0F
        cmp     #10
        bcc     :+
        adc     #'A' - '0' - 10 - 1    ; carry set: A-F
:       adc     #'0'
        jmp     k_putc

; --- the halt: a fault's report (sysarea.s's stubs jump here) ------------------------------------------------------
; Entered by JML from bank 0, A, X and Y 16 bits, A the kind, and the stack as the CPU left it at the interrupt: P at
; 1,s, the return address at 2,s, the program bank at 4,s (emulation mode: none, and the rest isn't read). Interrupts
; off, the kernel's D and data bank, the interrupt stack, then the report on the console, then k_halt.
fault:
        .a16
        .i16
        sei
        pha                            ; (oodos issue 252) one CPU says a fault, the other stopped (f_solo)
        jsr     f_solo
        pla
        pea     OS_DP
        pld
        sta     f_kind
        lda     2,s
        sta     f_pc
        A8
        phk
        plb
        lda     1,s
        sta     f_p
        lda     4,s
        sta     f_pbr
        A16
        F_ISTK                         ; this CPU's interrupt stack ((oodos issue 251) its record's): the old one may
        tcs                            ;   be anything
fault_say:
        stz     term_up                ; (2.11) the report by the plain console (console.s's scr_putc), not TERM.BIN's
        lda     f_kind
        cmp     #FK_BRK
        beq     :+
        cmp     #FK_COP
        bne     @named
:       lda     f_pc
        sec
        sbc     #2                     ; BRK and COP: the instruction's own address, before its signature
        sta     f_pc
@named: lda     f_kind
        asl     a
        tax
        lda     fault_names,x
        tax
        ldy     f_slk                  ; (P6b) FK_LOCK's for a sleep lock ((oodos issue 251) or an interrupt-safe
        beq     :+                     ;   lock): its own words
        tyx
:       A8
        jsr     k_crlf
        phx
        ldx     #.loword(s_fault)
        jsr     k_puts
        plx
        jsr     k_puts
        lda     f_kind
        cmp     #FK_EMU
        beq     @halt                  ; emulation mode pushed no program bank: no address said
        cmp     #FK_LOCK
        bne     :+
        ldy     f_slk                  ; (P6b) a sleep lock's ((oodos issue 251) or an interrupt-safe lock's): no
        bne     @where                 ;   CPU to name
        lda     k_lock                 ; (P1) the holder: (oodos issue 251, review RK1-9) the holder byte, its CPU's
        dec     a                      ;   mark (1 for CPU 0, 2 for CPU 1, never both), less 1: the CPU's number,
        jsr     hexdigit               ;   0 or 1
        bra     @where
:       cmp     #FK_STUCK
        bne     @where
        ldx     #.loword(s_mod1)
        jsr     k_puts
        lda     f_who
        jsr     hexdigit
@where: ldx     #.loword(s_at)
        jsr     k_puts
        lda     f_pbr
        jsr     k_hex
        lda     #':'
        jsr     k_putc
        lda     f_pc + 1
        jsr     k_hex
        lda     f_pc
        jsr     k_hex
        lda     f_kind
        cmp     #FK_STUCK
        bne     @halt
        ldx     #.loword(s_stuck)
        jsr     k_puts
@halt:  ldx     #.loword(s_halted)
        jsr     k_puts
        jmp     k_halt

; fault_stuck: irq.s's irq_unclaimed found ID A's card still interrupting after k_silence: nothing the kernel knows
; stops it, and the bridge would vector to it again at once. Said "OODOS: an IRQ with no driver, from module n at
; bb:aaaa: not silenced; halted" (under 80 columns, so one line on the screen). Entered by JML on the interrupt
; stack, A 8 bits (the ID), X and Y 16, interrupts off. The interrupted P, address and bank are on the interrupted
; stack, whose S the dispatcher kept at the interrupt stack's top: above it D (2), the data bank, Y (2), X (2), A (2),
; then the CPU's P, PC (2) and program bank. Then the report, as fault's.
fault_stuck:
        .a8
        .i16
        pha                            ; (oodos issue 252) one CPU says a fault, the other stopped (f_solo)
        jsr     f_solo
        pla
        pha
        pea     OS_DP
        pld
        pla
        sta     f_who
        phk
        plb
        A16
        lda     #FK_STUCK
        sta     f_kind
        F_ISTK
        tax
        dex                            ; the interrupted S, the word at the top of this CPU's interrupt stack (P1: the
        lda     f:$000000,x            ;   top its record's)
        tax
        lda     f:$00000B,x            ; PC (S + 11)
        sta     f_pc
        A8
        lda     f:$00000A,x            ; P (S + 10)
        sta     f_p
        lda     f:$00000D,x            ; the program bank (S + 13)
        sta     f_pbr
        A16
        F_ISTK                         ; (oodos issue 251) this CPU's interrupt stack, from its top
        tcs
        jmp     fault_say

; f_solo: (oodos issue 252) a fault in the kernel while two CPUs run: whichever takes the bridge's LOCK3 first (never
; dropped) says it, and the other is stopped first. CPU 0 holds CPU 1 in reset (CPUCTL 0, which frees any lock it
; holds); CPU 1 asks CPU 0 by the IPI (IPQ_HALT: smp.s's ipi_h), and waits a little for it to say it stopped
; (k_c0halt: under a tenth of a second, by a count, should CPU 0 spin with interrupts off). A CPU that finds LOCK3 taken
; stops at once: the other is saying its fault, unless it is this one (k_freport: a second fault in its report,
; said too). (Review R259-2) Once the other is stopped, k_smp cleared: the report's ILOCKs (the console's, COM1's)
; are a plain SEI, as on one CPU, never a spin on a lock the stopped CPU held. Nothing on one CPU. Interrupts off; any
; widths, any D and data bank (long addressing). A changed; X, Y and the widths kept.
f_solo:
        php
        sep     #$20
        .a8
        lda     f:k_smp
        bpl     @ret
        lda     f:NB_LOCK3
        beq     :+
        lda     f:NB_CPUID             ; (taken: this CPU's report, a fault in it, said; else the other CPU's)
        inc     a
        cmp     f:k_freport
        beq     @ret
        stp
:       lda     f:NB_CPUID
        inc     a
        sta     f:k_freport
        dec     a
        bne     @cpu1
        lda     #0
        sta     f:NB_CPUCTL
@solo:  lda     #0
        sta     f:k_smp
        sta     f:k_smp + 1
@ret:   plp
        rts
@cpu1:  lda     #IPQ_HALT
        sta     f:k_ipireq
        lda     #NB_IPI_CPU0
        sta     f:NB_IPI
        phx
        rep     #$10
        .i16
        ldx     #$FFFF
:       lda     f:k_c0halt
        bne     :+
        dex
        bne     :-
:       plx
        bra     @solo

; k_lockheld: (P1) the kernel lock found held where it must be free (kernel.inc's KLOCK, by JSL): the kernel's own
; bug, a drop lost. Reported as a fault, FK_LOCK, at the KLOCK that found it (the JSL's return), and halted.
k_lockheld:
        php                            ; the frame fault reads: P, then the JSL's return address and bank
        rep     #$30
        .a16
        .i16
        lda     #FK_LOCK
        jmp     fault

; k_slockheld: (P6b) a program ends holding a sleep lock (oscall.s's prog_end, by JSL): every one is dropped before
; a call returns, so the kernel's own bug. Reported as a fault, FK_LOCK, at the JSL's return, and halted.
k_slockheld:
        php
        rep     #$30
        .a16
        .i16
        lda     #.loword(n_slock)
        sta     f_slk
        lda     #FK_LOCK
        jmp     fault

; k_ilkheld: (oodos issue 251, review RK1-2) a CPU resumes a frame holding an interrupt-safe lock other than the
; scheduler's (proc.s's ilf_sched, by JML from K_RESUME's JSL): a drop lost, the kernel's own bug. Reported as a
; fault, FK_LOCK, at that JSL's return, and halted. (oodos issue 252) Its name put in the kernel's direct page by a
; long address: a resume's direct page is the interrupted code's, not the kernel's (test_oo2_smp found the name lost,
; the report the kernel lock's).
k_ilkheld:
        php
        rep     #$30
        .a16
        .i16
        lda     #.loword(n_ilock)
        sta     f:OS_DP + f_slk
        lda     #FK_LOCK
        jmp     fault

; k_guardhalt: (P2) the kernel's own process found a guard changed at a switch (sched.s's k_sleep, by JSL): its
; kernel stack overran, the kernel's own bug. Reported as a fault, FK_GUARD, at the JSL's return, and halted.
k_guardhalt:
        php
        rep     #$30
        .a16
        .i16
        lda     #FK_GUARD
        jmp     fault

; k_fstkhalt: (DS2, hw/future/d2-switch.md) OOFS.BIN's C overran the file stack's guard, found at an entry's return
; (fs.s's ofs_enter, by JSL): the kernel's own bug. Reported as a fault, FK_FSTK, at the JSL's return, and halted.
k_fstkhalt:
        php
        rep     #$30
        .a16
        .i16
        lda     #FK_FSTK
        jmp     fault

; k_halt: COM1 emptied (its last bit sent: a stopped CPU stops the time the UART keeps), then STP, which only a
; reset ends.
k_halt:
        .a8
        .i16
        sei
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_TEMT
        beq     :-
        stp

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
; (2.1) cards_new's cards, in its order: each one's block, its ID at the revision this OODOS drives, its name, and the
; firmware's feature bits this OODOS knows (8 bytes a card: a register card's IO_FWFEAT is the first, a protocol card's
; DP_FEATURES all 8, bytes 0-1 the protocol's DP_F_ and 2-7 the class's). The tests patch cn_known and cn_feat.
cn_block:       .word   $B000, $7000, $6000, $A000, $9000, $5000
cn_known:       .byte   USB_ID_V2, SD_ID_V2, SER_ID_V1, SOUND_ID_V3, VIDEO_ID_V3, OOAP_ID_V1
cn_names:       .word   .loword(s_cn_usb), .loword(s_cn_sd), .loword(s_cn_ser), .loword(s_cn_snd), .loword(s_cn_vid)
                .word   .loword(s_cn_ap)
CN_VIDEO2       = VIDEO_F_DRAW | VIDEO_F_APPLE | VIDEO_F_SNES | VIDEO_F_MODES | VIDEO_F_CURSOR | VIDEO_F_POINTER
CN_VIDEO2_14    = VIDEO_F_WIDE256 | VIDEO_F_BANK ; (2.14)
cn_feat:        .byte   USB_FW_CAPS, 0, 0, 0, 0, 0, 0, 0                 ; the USB card: Caps Lock
                .byte   0, 0, 0, 0, 0, 0, 0, 0                           ; SD (no version registers yet)
                .byte   0, 0, 0, 0, 0, 0, 0, 0                           ; serial (no firmware)
                .byte   DP_F_FWUPDATE | DP_F_READ | DP_F_WIDE | DP_F_APERTURE | DP_F_SELFTEST, 0
                .byte   $FF                                              ; byte 2: SOUND_FT_TWOSID to SOUND_FT_MORE, all 8
        .assert SOUND_FT_TWOSID | SOUND_FT_TUNES | SOUND_FT_DOC | SOUND_FT_PCM | SOUND_FT_MP3 | SOUND_FT_EQ | SOUND_FT_VIS | SOUND_FT_MORE = $FF, error, "SOUND_FT_"
                .byte   SOUND_FT2_TONE | SOUND_FT2_SIDMODEL | SOUND_FT2_FWUPDATE | SOUND_FT2_MOD | SOUND_FT2_SNES | SOUND_FT2_LONG
                .byte   0, 0, 0, 0                                       ; sound (2.19: firmware 1.1's LONG isn't
                                                                         ;   driven yet; named so its bit isn't news
                                                                         ;   at each boot, oodos issue 314)
                .byte   DP_F_FWUPDATE | DP_F_READ | DP_F_WIDE | DP_F_APERTURE | DP_F_SELFTEST, 0
                .byte   CN_VIDEO2 | CN_VIDEO2_14
                .byte   VIDEO_F3_SCOLS, 0, 0, 0, 0                       ; video (2.12: modes; 2.13: the cursor and
                                                                         ;   the pointer, oodos issues 125 and 140;
                                                                         ;   2.14: bitmap 256's WIDE, VID_LAYER's
                                                                         ;   CONFIG, and BANK, VSF_BANK, issue 192;
                                                                         ;   2.19: byte 3's SCOLS, firmware 1.2's,
                                                                         ;   named so its bit isn't news at each
                                                                         ;   boot, oodos issue 314)
                .byte   DP_F_FWUPDATE | DP_F_READ | DP_F_WIDE | DP_F_APERTURE | DP_F_SELFTEST, 0
                .byte   OOAP_F_JOBS | OOAP_F_OVERLAYS | OOAP_F_DOUBLE        ; (2.14) the OO-AP: byte 2, its class's
                .byte   0, 0, 0, 0, 0                                    ;   (JOB and UCLOAD aren't driven yet; named
                                                                         ;   so their bits aren't news at each boot)
        .assert * - cn_feat = CN_KINDS * 8, error, "cn_feat: 8 bytes a card"
s_cn_usb:       .byte   "USB card", 0
s_cn_sd:        .byte   "SD card", 0
s_cn_ser:       .byte   "serial card", 0
s_cn_snd:       .byte   "sound card", 0
s_cn_vid:       .byte   "video card", 0
s_cn_ap:        .byte   "OO-AP", 0
s_cn_rev:       .byte   " revision ", 0
s_cn_drives:    .byte   ": this OODOS drives revision ", 0
s_cn_proto:     .byte   " protocol version ", 0
s_cn_knows:     .byte   ": this OODOS knows 1", 0
s_cn_fw:        .byte   " firmware ", 0
s_cn_feat:      .byte   ": features ", 0
s_cn_byte:      .byte   "byte ", 0
s_cn_need:      .byte   " need a later OODOS", 0
        .rodata                        ; (2.14) the record's refusal: in bank 1, said before FARRO is copied (start)
s_refused:      .byte   $0D, $0A, "OODOS: the boot record is refused: ", 0
s_short:        .byte   "it is shorter than its header", 0
s_old:          .byte   "its version is older than 1", 0
s_table:        .byte   "its card table doesn't fit in it", 0
s_small:        .byte   "its RAM ends in bank 2 or below", 0
s_rec:          .byte   " (length $", 0
s_rec2:         .byte   ", version $", 0
s_eol:          .byte   ")", $0D, $0A, 0
        .segment "FARRO"
s_title:        .byte   $0D, $0A, OS_TITLE
.if OS_DEV
                .byte   " beta"                ; a pre-release (kernel.inc's OS_DEV)
.endif
                .byte   " build ", 0
s_cpus:         .byte   ", ", 0
s_cpu1:         .byte   " CPU", $0D, $0A, 0
s_cpun:         .byte   " CPUs", $0D, $0A, 0
s_rom:          .byte   "ROM: BIOS ", 0
s_recver:       .byte   ", boot record version ", 0
s_ram:          .byte   "RAM: ", 0
s_kb:           .byte   " KB", $0D, $0A, 0
s_cards:        .byte   "Cards:", $0D, $0A, 0
s_module:       .byte   "  module ", 0
s_id:           .byte   ", ID $", 0
s_colon:        .byte   ": ", 0
s_class:        .byte   " (protocol class ", 0
s_fw:           .byte   ", firmware ", 0
s_mem:          .byte   ", ", 0
s_mem2:         .byte   " x 64 KB)", 0
s_console:      .byte   "OODOS: no shell. Return tries again, ^T gives the status, Break twice the monitor.", $0D, $0A, 0
s_mem_a:        .byte   "Memory: ", 0
s_mem_b:        .byte   " KB free; bank 0's pool ", 0
s_mem_c:        .byte   " bytes free", $0D, $0A, 0
s_time_a:       .byte   "Time: the tick every ", 0
s_time_b:       .byte   " ms, the millisecond mirror on", $0D, $0A, 0
s_time_c:       .byte   " ms; the millisecond mirror isn't moving: the bridge is read", $0D, $0A, 0
s_proc_a:       .byte   "Process ", 0
s_proc_b:       .byte   ", its stack $", 0
s_proc_c:       .byte   ", its direct page $", 0
s_st_a:         .byte   $0D, $0A, "Status: up ", 0
s_st_b:         .byte   " ms, ", 0
s_st_c:         .byte   " ticks; IRQs: ", 0
s_st_f:         .byte   " spurious, ", 0
s_st_g:         .byte   " unclaimed", $0D, $0A, 0
s_st_k:         .byte   "Keys: ", 0
s_st_l:         .byte   " lost to a full queue", $0D, $0A, 0
s_st_n:         .byte   "CPUs: ", 0    ; (oodos issue 252)
s_st_r:         .byte   " running", $0D, $0A, 0
        .rodata                        ; (2.14) a fault's report: in bank 1, on the interrupt path (fault), from as
                                       ;   little as it can
s_mod1:         .byte   " module ", 0
s_stuck:        .byte   ": not silenced", 0
s_fault:        .byte   "OODOS: ", 0
s_at:           .byte   " at ", 0
s_halted:       .byte   "; halted", $0D, $0A, 0
fault_names:    .word   .loword(n_brk), .loword(n_cop), .loword(n_abort), .loword(n_nmi), .loword(n_stuck)
                .word   .loword(n_emu), .loword(n_lock), .loword(n_guard), .loword(n_fstk)
n_brk:          .byte   "BRK", 0
n_cop:          .byte   "COP", 0
n_abort:        .byte   "ABORT", 0
n_nmi:          .byte   "NMI (Break)", 0
n_stuck:        .byte   "an IRQ with no driver, from", 0
n_emu:          .byte   "an interrupt in emulation mode", 0
n_lock:         .byte   "the kernel lock held, by CPU ", 0                ; (P1) then its number
n_slock:        .byte   "a sleep lock held at a program's end", 0       ; (P6b) k_slockheld's
n_ilock:        .byte   "an interrupt-safe lock held at a resume", 0    ; (oodos issue 251) k_ilkheld's
n_guard:        .byte   "the kernel's process overran its stack's guard", 0 ; (P2)
n_fstk:         .byte   "OOFS.BIN overran the file stack's guard", 0      ; (DS2)

; --- (oodos issue 251) the kernel lock's slow path, in bank 2 (review RK1-6: reached only by JSL) ---------------
        .segment "FARCODE"

; k_lockwait: (oodos issue 251) a KLOCK's TSB (kernel.inc's, by JSL) found the kernel lock's byte held, and set this
; CPU's bit in it too. (Review RK1-2) This CPU's mark in the holder byte: it held it already, the kernel's bug (a
; drop lost), whatever the other CPU's bit says; its own bit taken out again, carry set. Else another CPU's (or one
; between its TSB and its mark): spun on until its drop clears the word, then taken; carry clear, the lock's byte
; ours, the mark left to the KLOCK. (On one CPU it is always the first.) (Review RK1b-2) The look at the holder byte
; and the TSB each read this CPU's value and use it with interrupts off, so a context moved to the other CPU between
; them can't use the old one's; the spin between them is interruptible, and each look reads everything afresh. A8
; XY16, the kernel's data bank, interrupts as the caller's. A changed.
k_lockwait:
        .a8
        .i16
@look:  php
        sei
        lda     k_lock                 ; the holder byte
        cmp     K_LOCKB
        beq     @mine
        plp
@spin:  lda     k_lock + 1             ; (read until the lock's byte is free, then the TSB: a locked cycle only then)
        bmi     @spin
        php
        sei
        lda     K_LOCKV
        tsb     k_lock + 1
        beq     @got
        plp
        bra     @look
@got:   plp
        clc
        rtl
@mine:  lda     K_LOCKB
        trb     k_lock + 1
        plp
        sec
        rtl

; k_lockspin: (oodos issue 251) as k_lockwait, for a KLOCK with no `held`: a drop lost is k_lockheld's fault, said
; at the KLOCK (the JSL's return, still on the stack).
k_lockspin:
        .a8
        .i16
        jsl     k_lockwait
        bcc     :+
        jml     k_lockheld
:       rtl
