; kernel.inc: what OODOS 2.x's kernel files share (stage S2, the boot: hw/future/s2-boot.md).
;
; The kernel is BOOT.BIN: the ROM loads it at $010000 and calls it there (oo-2's hw/bios.md, "The OS boot"). It
; stays in bank $01, where it was loaded, and runs with the data bank $01, so its own code and data are reached by
; absolute addresses; everything else (bank 0, the I/O, the boot record) by long addresses or long pointers.
;
; Conventions: native mode always; A 8 bits and X and Y 16 bits (M set, X clear: "A8 XY16"), so an index or a
; string's address fits X or Y, unless a routine says it changes them, and back so before it returns; D = OS_DP once
; the kernel has taken the machine (before that, while it reads the boot record, D = 0, the ROM's choice); the data
; bank OS_BANK. A string is 0-ended. Names the ROM's bios.inc already has (A16, AXY8 and the
; rest of its width macros, and the boot record's RB_ and RC_ names) are taken from it; the kernel's own are OS_ and
; K_, so they never meet the BIOS's.

        .p816
        .smart  off

        .include "bios.inc"            ; oo2/: backplane.inc, then the ROM's names (the record's, the macros)

; --- the version (D12): 2.0's development series, with a build number ---------------------------------------------
.define OS_TITLE "OODOS 2.0-dev"
OS_BUILD        = 1                    ; raised by each merged change to the kernel's image (S2: the first)

; --- where things are ---------------------------------------------------------------------------------------------
OS_BANK         = $01                  ; the kernel's bank: BOOT.BIN's, where the ROM loaded it
OS_IMAGE        = $010004              ; the system area's image inside BOOT.BIN, after its first JML (kernel.cfg)

; Bank 0's system area, $00F800-$00FFFF (D3), as S2 lays it out (kernel.cfg holds each part to its room):
OS_CALL         = $00F800              ; $F800-$F8FF: OS_CALL (D1), a JML; S4 fills it in
OS_DP           = $F900                ; $F900-$F9FF: the kernel's direct page
OS_SYSCODE      = $00FA00              ; $FA00-$FBFF: the interrupt entries (code that must be in bank 0)
OS_ISTACK_TOP   = $FF7F                ; $FC00-$FF7F: the interrupt stack, from its top down
OS_IVT          = $FF80                ; $FF80-$FFBF: the IRQ vector table at IVBASE, 16 JMLs
OS_COUNTERS     = $00FFC0              ; $FFC0-$FFDF: the kernel's counters (the spurious IRQs')
                                       ; $FFE0-$FFFF: the vectors

; The bank 0 pool, $0000-$F7FF (D3): S3's allocator shares it out. Until then S2 takes one piece, fixed:
OS_KSTACK_TOP   = $F7FF                ; $F000-$F7FF: the kernel's stack, in the boot record's room once it is read

; --- the ROM's entries the kernel calls while the ROM is still in charge (hw/bios.md, "The jump table") ----------
ROM_PUTC        = $FF0008              ; A to the ROM's console (COM1 and the screen); A, X, Y 8 bits
ROM_PUTHEX      = $FF0014              ; A as two hex digits

; --- the record as the kernel keeps it -----------------------------------------------------------------------------
K_RECVER        = 1                    ; the oldest boot record version the kernel reads (bios.inc's RB_VERSION)
K_CARDS_MAX     = 15                   ; card table entries: modules 0-$E

; --- fault kinds, for the fault report (sysarea.s's stubs to boot.s's fault) ---------------------------------------
FK_BRK          = 0
FK_COP          = 1
FK_ABORT        = 2
FK_NMI          = 3
FK_IRQ          = 4                    ; an IRQ from a card with no driver (entries 0-14)
FK_EMU          = 5                    ; any vector of emulation mode's: the kernel never runs there

; --- a register bit backplane.inc doesn't name -------------------------------------------------------------------
UART_LSR_TEMT   = $40                  ; LSR: the transmitter empty, its last bit sent

; --- widths the BIOS's macros don't name -------------------------------------------------------------------------
.macro XY16
        rep     #$10
        .i16
.endmacro
.macro XY8
        sep     #$10
        .i8
.endmacro

; --- what the files share ----------------------------------------------------------------------------------------
.global k_putc, k_puts, k_crlf, k_hex, k_dec, k_halt, k_ms_start, k_ms_late
.global con_init, vid_init
.global fault, os_call_none
.global kr_hdr, kr_cards, kr_n
.globalzp kp_str, k_tmp, k_t0, k_num
.global k_spurious
