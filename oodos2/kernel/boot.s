; boot.s: OODOS 2.x's kernel, from the ROM's call to the idle loop (stage S2, hw/future/s2-boot.md).
;
; The ROM calls BOOT.BIN's first byte (sysarea.s's JML here) by JSL in native mode, A, X and Y 16 bits, decimal
; clear, A the boot record's address's low word and Y its bank, X 0, D 0, the data bank $01, interrupts on with the
; ROM's handlers live, its stack at $00FF7F (oo-2's hw/bios.md, "The call"). In order, the kernel:
;
;   1. zeroes its BSS (bank 1 RAM the file didn't cover), with the ROM still in charge;
;   2. checks the record through the pointer it was given: long enough for its header, a version K_RECVER or later
;      (">=", never "="), entries at least RC_SIZE long and a table that fits inside the record's length. A record
;      it refuses is said on the ROM's console, and the kernel goes back to the ROM by RTL, which says
;      "boot: BOOT.BIN came back" and starts the monitor;
;   3. copies what it needs of the record into bank 1: the header's first RB_TABLE bytes and each entry's first
;      RC_SIZE bytes, so a later version's longer header or entries are read the same way;
;   4. takes the machine: interrupts off; every card's interrupt enable off (the ROM's COM1 and USB key
;      interrupts, the timebase's tick, DMA's, and each protocol card's in the record), the DMA channels stopped;
;      its own stack (OS_KSTACK_TOP, in the record's room now that it is read); the system area's image copied into
;      bank 0; D = OS_DP; IVBASE at its table; then interrupts on;
;   5. starts its console (console.s): COM1, then the video card's text surface;
;   6. prints the banner, the ROM, the RAM and the card table from the record, on both;
;   7. idles: what comes in on COM1 is echoed to the console.

        .include "kernel.inc"

        .export start
        .import __BSS_RUN__, __BSS_SIZE__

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
f_who:          .res    1              ;   IRQWHO, for FK_IRQ

        .bss
kr_hdr:         .res    RB_TABLE       ; the record's header, as version 1 lays it out
kr_cards:       .res    K_CARDS_MAX * RC_SIZE ; its card table, RC_SIZE bytes an entry
kr_n:           .res    1              ; the entries

        .code

; --- 1-3: the record, while the ROM is still in charge (D = 0: the pool's first page) -------------------------------
start:
        .a16
        .i16
        sta     kr_ptr
        sty     kr_ptr + 2             ; the bank, and a 0 above it
        A8
        ldx     #0
:       stz     .loword(__BSS_RUN__),x
        inx
        cpx     #__BSS_SIZE__
        bcc     :-
        ; 2. The checks, 16 bits wide. Each failure leaves X the message, then rec_refused.
        A16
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
        beq     @copy
        bcc     @copy
@bad:   jmp     rec_refused            ; (the table runs past the record's end, or a check above failed)
@copy:  ; 3. The header's first RB_TABLE bytes, then each entry's first RC_SIZE.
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
        jsr     quiet
        A16
        lda     #OS_KSTACK_TOP
        tcs
        ldx     #.loword(OS_IMAGE)     ; the system area's image, from BOOT.BIN into bank 0
        ldy     #.loword(OS_CALL)
        lda     #$0800 - 1
        mvn     #OS_BANK, #^OS_CALL    ; (the data bank is 0 after it)
        phk
        plb                            ; the kernel's bank again
        lda     #OS_DP
        tcd
        A8
        lda     #<OS_IVT
        sta     f:NB_IVBASEL
        lda     #>OS_IVT
        sta     f:NB_IVBASEH
        cli                            ; the table is live: interrupts may come

; --- 5-6: the console and the banner ------------------------------------------------------------------------------
        jsr     con_init               ; COM1
        jsr     vid_init               ; the screen, or why not (said on COM1)
        jsr     banner

; --- 7: idle -------------------------------------------------------------------------------------------------------
        ldx     #.loword(s_idle)
        jsr     k_puts
idle:   lda     f:COM1 + UART_LSR
        and     #UART_LSR_DR
        beq     idle
        lda     f:COM1 + UART_RBR
        cmp     #$0D
        bne     :+
        jsr     k_crlf
        bra     idle
:       jsr     k_putc
        bra     idle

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

; quiet: every card's interrupt enable off, and DMA stopped, so no interrupt comes but the kernel's own. A write to
; an empty module goes nowhere, so the register cards are written whether they are there or not; the protocol cards
; are the record's (their DP_IEN, in each one's block). Pause/Break on the USB keyboard stays an NMI, the ROM's
; setting, now to the kernel's NMI entry.
quiet:
        .a8
        .i16
        lda     #0
        sta     f:COM1 + UART_IER
        sta     f:COM2 + UART_IER
        sta     f:USB_IEN
        sta     f:SD_IEN
        sta     f:CONSOLE_IEN
        sta     f:DMA_IEN
        sta     f:NB_MIRCTL            ; the millisecond mirror off (DMA channel 7's)
        lda     #VIA_IRQ_T1 | VIA_IRQ_OTHERS
        sta     f:VIA_IER              ; bit 7 clear: these turned off
        lda     #NB_TB_MSF | NB_TB_OVR
        sta     f:NB_TBCTL             ; the tick's flags cleared, MSIE off
        lda     #USB_IRQ_ALL
        sta     f:USB_ISR
        lda     #DMA_ALL
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        ;  The protocol cards: each entry with RCF_DP, its block IO_BASE + module x $1000.
        ldx     #0
        ldy     #0
@card:  tya                            ; Y counts the entries, X steps through them
        cmp     kr_n
        bcs     @done
        lda     kr_cards + RC_FLAGS,x
        and     #RCF_DP
        beq     @next
        lda     kr_cards + RC_MODULE,x
        jsr     block
        phy
        ldy     #DP_IEN
        lda     #0
        sta     [k_tmp],y
        ply
@next:  A16
        txa
        clc
        adc     #RC_SIZE
        tax
        A8
        iny
        bra     @card
@done:  rts

; block: k_tmp the 24-bit address of module A's block (IO_BASE + A x IO_BLOCK). A changed.
block:
        asl     a
        asl     a
        asl     a
        asl     a
        sta     k_tmp + 1
        stz     k_tmp
        lda     #^IO_BASE
        sta     k_tmp + 2
        rts

; --- the banner (6) ------------------------------------------------------------------------------------------------
; The title and build, the ROM's version and the record's, the RAM, and a line for each card in the record.
banner:
        ldx     #.loword(s_title)
        jsr     k_puts
        ldx     #OS_BUILD
        stx     k_num
        jsr     k_dec
        jsr     k_crlf
        ldx     #.loword(s_rom)
        jsr     k_puts
        lda     kr_hdr + RB_ROMMAJ
        jsr     dec8
        lda     #'.'
        jsr     k_putc
        lda     kr_hdr + RB_ROMMIN
        jsr     dec8
        ldx     #.loword(s_recver)
        jsr     k_puts
        ldx     kr_hdr + RB_VER
        stx     k_num
        jsr     k_dec
        jsr     k_crlf
        ;  The RAM in KB: RB_RAM / 1024, from its bytes 1-3 (16 MB at most: 16,384 KB).
        ldx     #.loword(s_ram)
        jsr     k_puts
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
        jsr     k_puts
        ;  The cards.
        ldx     #.loword(s_cards)
        jsr     k_puts
        ldy     #0                     ; Y: the entry's offset in kr_cards
        lda     kr_n
        sta     kr_left
        beq     @end
@card:  ldx     #.loword(s_module)
        jsr     k_puts
        lda     kr_cards + RC_MODULE,y
        jsr     hexdigit
        ldx     #.loword(s_id)
        jsr     k_puts
        lda     kr_cards + RC_ID,y
        jsr     k_hex
        ldx     #.loword(s_colon)
        jsr     k_puts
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
        jsr     k_puts
        lda     kr_cards + RC_CLASS,y
        jsr     dec8
        ldx     #.loword(s_fw)
        jsr     k_puts
        lda     kr_cards + RC_FWMAJ,y
        jsr     dec8
        lda     #'.'
        jsr     k_putc
        lda     kr_cards + RC_FWMIN,y
        jsr     dec8
        ldx     #.loword(s_mem)
        jsr     k_puts
        ldx     kr_cards + RC_MEM,y
        stx     k_num
        jsr     k_dec
        ldx     #.loword(s_mem2)
        jsr     k_puts
@eol:   jsr     k_crlf
        A16
        tya
        clc
        adc     #RC_SIZE
        tay
        A8
        dec     kr_left
        bne     @card
@end:   rts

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
        lda     f:NB_IRQWHO            ; (an 8-bit load: one poll)
        sta     f_who
        A16
        lda     #OS_ISTACK_TOP         ; the interrupt stack: the old one may be anything
        tcs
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
        A8
        jsr     k_crlf
        phx
        ldx     #.loword(s_fault)
        jsr     k_puts
        plx
        jsr     k_puts
        lda     f_kind
        cmp     #FK_EMU
        beq     @halt                  ; emulation mode pushed no program bank: no address said
        cmp     #FK_IRQ
        bne     @where
        ldx     #.loword(s_module)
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
@halt:  ldx     #.loword(s_halted)
        jsr     k_puts
        jmp     k_halt

; k_halt: COM1 emptied (its last bit sent: a stopped CPU stops the time the UART keeps), then STP, which only a
; reset ends.
k_halt:
        sei
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_TEMT
        beq     :-
        stp

; --- OS_CALL until S4 (D1): every call fails, carry set, A and X as they came ---------------------------------------
os_call_none:
        sec
        rtl

        .rodata
s_refused:      .byte   $0D, $0A, "OODOS: the boot record is refused: ", 0
s_short:        .byte   "it is shorter than its header", 0
s_old:          .byte   "its version is older than 1", 0
s_table:        .byte   "its card table doesn't fit in it", 0
s_rec:          .byte   " (length $", 0
s_rec2:         .byte   ", version $", 0
s_eol:          .byte   ")", $0D, $0A, 0
s_title:        .byte   $0D, $0A, OS_TITLE, " build ", 0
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
s_idle:         .byte   "Idle: what comes in on COM1 is echoed.", $0D, $0A, 0
s_fault:        .byte   "OODOS: ", 0
s_at:           .byte   " at ", 0
s_halted:       .byte   "; halted", $0D, $0A, 0
fault_names:    .word   .loword(n_brk), .loword(n_cop), .loword(n_abort), .loword(n_nmi), .loword(n_irq)
                .word   .loword(n_emu)
n_brk:          .byte   "BRK", 0
n_cop:          .byte   "COP", 0
n_abort:        .byte   "ABORT", 0
n_nmi:          .byte   "NMI (Break)", 0
n_irq:          .byte   "an IRQ with no driver, from", 0
n_emu:          .byte   "an interrupt in emulation mode", 0
