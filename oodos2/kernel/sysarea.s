; sysarea.s: bank 0's system area, $00F800-$00FFFF, as OODOS 2.x's kernel lays it out (stage S2; D3, D5).
;
; Linked at its bank 0 addresses and carried inside BOOT.BIN (kernel.cfg); boot.s copies the whole 2 KB into bank 0
; once the kernel has taken the machine. What is here is what must be in bank 0 at a fixed place: OS_CALL's entry,
; the kernel's direct page (zeros), the interrupt entries, the interrupt stack, the IRQ vector table at IVBASE, the
; kernel's counters and the vectors.
;
; S2's interrupt entries are stubs (S3 brings the dispatcher, D5):
;   - the spurious entry (IVBASE's 15: the bridge found no card when it polled) counts it and returns;
;   - any other IRQ entry (0-14) is a card interrupting that S2 has no driver for: reported, and the machine halted;
;   - BRK, COP, ABORT and NMI (native), and every emulation-mode vector: reported, and the machine halted.
; "Halted" is boot.s's fault: interrupts off, the report on COM1 and the screen, then STP, which only a reset ends.

        .include "kernel.inc"

        .import start

; --- BOOT.BIN's first bytes: the ROM calls $010000 ----------------------------------------------------------------
        .segment "HEAD"
        jml     start

; --- OS_CALL ($00F800, D1): the one entry programs will call. Until S4 every call fails, carry set ----------------
        .segment "OSCALL"
        jml     os_call_none

; --- the kernel's counters ($00FFC0) ------------------------------------------------------------------------------
        .segment "COUNTERS"
k_spurious:     .word   0              ; spurious IRQs (IVBASE's entry 15) since the boot

; --- the interrupt entries ($00FA00) ------------------------------------------------------------------------------
        .segment "SYSCODE"

; The spurious entry: counted, and back. A kept (pushed 16 bits wide); RTI puts back P, and with it the widths.
irq_spurious:
        A16
        pha
        lda     f:k_spurious
        inc     a
        sta     f:k_spurious
        pla
        rti
        .a8

; Each fault's entry: its kind in A, then the report (boot.s's fault, in bank 1). The stack still holds what the
; CPU pushed: P, then the return address, then (native mode) the program bank.
.macro FAULT kind
        AXY16
        lda     #kind
        jml     fault
        .a8
        .i8
.endmacro

irq_other:      FAULT   FK_IRQ
brk_n:          FAULT   FK_BRK
cop_n:          FAULT   FK_COP
abort_n:        FAULT   FK_ABORT
nmi_n:          FAULT   FK_NMI
emu_any:        FAULT   FK_EMU

; --- the IRQ vector table ($00FF80, IVBASE): entry n for module ID n, 15 the spurious one -------------------------
        .segment "IVTABLE"
        .repeat 15
        jml     irq_other
        .endrepeat
        jml     irq_spurious

; --- the vectors ($00FFE0): native mode's COP, BRK, ABORT, NMI and IRQ, then emulation mode's ---------------------
; Native IRQ's is the bridge's (it gives IVBASE + 4 x ID in the fetch); the word here is never read, and names the
; spurious entry. RESET's is read through the boot shadow, from the ROM: the word here is never read either.
        .segment "VECTORS"
        .word   0, 0, .loword(cop_n), .loword(brk_n)
        .word   .loword(abort_n), .loword(nmi_n), 0, .loword(irq_spurious)
        .word   0, 0, .loword(emu_any), 0
        .word   .loword(emu_any), .loword(emu_any), .loword(emu_any), .loword(emu_any)
