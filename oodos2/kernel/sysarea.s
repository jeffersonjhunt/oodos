; sysarea.s: bank 0's system area, $00F800-$00FFFF, as OODOS 2.x's kernel lays it out (stages S2 and S3; D3, D5).
;
; Linked at its bank 0 addresses and carried inside BOOT.BIN (kernel.cfg); boot.s copies the whole 2 KB into bank 0
; once the kernel has taken the machine. What is here is what must be in bank 0 at a fixed place: OS_CALL's entry,
; the kernel's direct page (zeros), the interrupt entries and the dispatcher, the interrupt stack, the IRQ vector
; table at IVBASE, the kernel's bank 0 words and the vectors.
;
; The interrupt entries (S3, D5; hw/future/s3-irq-mem.md, "The dispatcher"):
;   - IVBASE's entry n (0-14) is a JML to entry n here, which keeps A and X (16 bits), puts n x IH_SIZE in X and
;     goes to the dispatcher. The dispatcher keeps Y, the data bank and D on the interrupted stack, moves to its
;     CPU's interrupt stack (P1: its top from the per-CPU record, k_cpu's PC_ISTACK), loads the direct page and data
;     bank registered for n (k_irqh, irq.s), and calls its handler with A 8 bits (the ID), X and Y 16, interrupts off:
;     (P1) by an RTL to the handler's address, with its own return pushed under it, so it writes no global and two
;     CPUs could run it at once (hw/future/sched.md, section 1). The handler returns by RTL, and the dispatcher puts
;     it all back and returns by RTI. An ID no driver has registered goes to the kernel's irq_unclaimed. (P3) On the
;     way out, if its CPU's switch flag or Break's is set (K_RESCHED, K_BRKP), sched.s's k_iexit instead: a Break
;     noted while the handler ran (the NMI found the kernel's code) given to the foreground, which is ended at once if
;     it was interrupted in its own code (S4's P9: the key's own interrupt comes with the Pause key's NMI); and the
;     switch, if the interrupted context holds no lock.
;   - the spurious entry (IVBASE's 15: the bridge found no card when it polled) counts it and returns;
;   - NMI (Break), BRK and COP (native), S4: to oscall.s, with the interrupted A kept on the stack. Break ends a
;     running program (or is noted, at the idle loop); BRK and COP end a program that ran them, and are a fault in
;     the kernel's own code;
;   - ABORT (native), and every emulation-mode vector: reported, and the machine halted (boot.s's fault: interrupts
;     off, the report on COM1 and the screen, then STP, which only a reset ends).

        .include "kernel.inc"

        .import start

; --- BOOT.BIN's first bytes: the ROM calls $010000 ----------------------------------------------------------------
        .segment "HEAD"
        jml     start

; --- OS_CALL ($00F800, D1): the one entry programs call (S4: oscall.s) ------------------------------------------
        .segment "OSCALL"
        jml     os_entry

; --- the kernel's bank 0 words ($00FFC0) --------------------------------------------------------------------------
        .segment "COUNTERS"
k_spurious:     .word   0              ; $FFC0: spurious IRQs (IVBASE's entry 15) since the boot
                .word   0              ; $FFC2: reserved, 0
k_ms:           .dword  0              ; $FFC4: the millisecond mirror: DMA channel 7 writes MS0-MS3 here each tick
k_ticks:        .dword  0              ; $FFC8: the tick interrupts since time_init (each OS_TICK_MS)
                .dword  0              ; $FFCC: reserved, 0 (k_ijmp until P1: the dispatcher no longer keeps a pointer)

; --- the interrupt entries ($00FA00) ------------------------------------------------------------------------------
        .segment "SYSCODE"

; Entry n, for IVBASE's n (0-14): A and X kept, X the ID's offset in k_irqh, then the dispatcher. IRQ_ENT_SIZE
; bytes each, so IVBASE's table can name them by arithmetic.
IRQ_ENT_SIZE    = 10
irq_ent:
        .repeat K_IRQ_IDS, I
        rep     #$30
        .a16
        .i16
        pha
        phx
        ldx     #I * IH_SIZE
        jmp     irq_disp
        .endrepeat
        .assert * - irq_ent = K_IRQ_IDS * IRQ_ENT_SIZE, error, "irq_ent: IRQ_ENT_SIZE is an entry's size"

; The dispatcher: A16 XY16, A and X on the interrupted stack, X the ID's offset in k_irqh. No interrupt comes while
; it or the handler runs (the CPU set I; a handler never clears it), so its CPU's interrupt stack is always entered at
; its top. It writes no global (P1): the stack's top is the per-CPU record's, and the handler is entered by an RTL.
irq_disp:
        phy
        phb
        phd
        tsc
        tcd                            ; D: the interrupted stack, for a moment
        txy                            ; Y: the ID's offset, for a moment
        KCPU                           ; X: this CPU's record (in the kernel's bank)
        lda     f:PC_ISTACK + OS_BANK * $10000,x
        tcs                            ; this CPU's interrupt stack
        phd                            ;   the interrupted stack kept at its top
        tyx
        phk                            ; the handler's RTL comes back to @back
        per     @back - 1
        A8
        lda     f:k_irqh + IH_CODE + 2,x ; the handler's bank,
        pha
        A16
        lda     f:k_irqh + IH_CODE,x
        dec     a                      ;   its address less one (RTL adds one, in its bank)
        pha
        lda     f:k_irqh + IH_DP,x
        tcd
        A8
        lda     f:k_irqh + IH_DBR,x
        pha
        plb
        txa
        lsr     a
        lsr     a
        lsr     a                      ; A: the ID (IH_SIZE is 8)
        rtl                            ; into the handler
@back:  AXY16
        lda     f:K_RESCHED            ; (P3) this CPU's switch flag, and in the high byte a Break not yet given out
        bne     @slow
        pla
        tcs                            ; the interrupted stack again
        pld
        plb
        ply
        plx
        pla
        rti
@slow:  jml     k_iexit                ; (P3) sched.s: Break to the foreground, an end, or the switch (S4's P9's case,
                                       ; a Break that came while the handler ran, among them)
        .assert PC_BRK = PC_RESCHED + 1, error, "irq_disp: the two flags one word"
        .assert IH_SIZE = 8, error, "irq_disp: the ID is X / 8"
        .assert ^k_cpu = OS_BANK, error, "irq_disp: k_cpu in the kernel's bank"

; The spurious entry: counted, and back. (oodos issue 251) By one INC, a read-modify-write, which the dual-816
; card's memory lock makes whole against the other CPU's; the data bank 0 for it (this code's bank), then the
; interrupted one's again. Registers kept; RTI puts back P, and with it the widths.
irq_spurious:
        phb
        php
        A16
        phk
        plb
        inc     a:.loword(k_spurious)
        plp
        plb
        rti
        .a8
        .assert ^k_spurious = 0 && ^irq_spurious = 0, error, "irq_spurious: k_spurious in this code's bank, 0" 

; cpu1_entry: (oodos issue 252) CPU 1's start, START1 (smp.s's cpu1_start): from its reset vector, in emulation mode,
; bank 0, interrupts off. Native mode, its idle context's stack (its record's PC_IDLE_TOP: the private page gives it
; its own), the kernel's direct page and data bank, then smp.s's cpu1_main.
cpu1_entry:
        .a8
        .i8
        clc
        xce
        rep     #$30
        .a16
        .i16
        lda     f:K_IDLETOP
        tcs
        lda     #OS_DP
        tcd
        pea     OS_BANK * $0101
        plb
        plb
        jml     cpu1_main
        .a8
        .i8

; Each fault's entry: its kind in A, then the report (boot.s's fault, in bank 1). The stack still holds what the
; CPU pushed: P, then the return address, then (native mode) the program bank.
.macro FAULT kind
        AXY16
        lda     #kind
        jml     fault
        .a8
        .i8
.endmacro

abort_n:        FAULT   FK_ABORT
emu_any:        FAULT   FK_EMU

; Break (S4): the interrupted A kept, then oscall.s's nmi_k, 16 bits wide.
nmi_n:
        rep     #$30
        .a16
        .i16
        pha
        jml     nmi_k
; BRK and COP (S4): the interrupted A kept, A the kind, then oscall.s's trap_k.
brk_n:
        rep     #$30
        pha
        lda     #FK_BRK
        jml     trap_k
cop_n:
        rep     #$30
        pha
        lda     #FK_COP
        jml     trap_k
        .a8
        .i8

; --- the IRQ vector table ($00FF80, IVBASE): entry n for module ID n, 15 the spurious one -------------------------
        .segment "IVTABLE"
        .repeat K_IRQ_IDS, I
        jml     irq_ent + I * IRQ_ENT_SIZE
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
