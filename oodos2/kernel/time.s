; time.s: the kernel's time-base (stage S3, D8: hw/future/s3-irq-mem.md, "The time-base").
;
; Two things, both the north bridge's timebase (oo-2's hw/design.md, "The timebase"):
;
;   - the millisecond mirror: MIRCTL's MIRE has each tick ask DMA channel 7 to write MS0-MS3 into k_ms ($00FFC4,
;     the system area), so the kernel reads the time without touching the bridge (a read of MS0 latches; two
;     readers would meet). k_ms_read reads it whole. The kernel's 1 s timeouts (k_ms_start, k_ms_late) read it;
;   - the tick: TBDIV makes MSF every OS_TICK_MS ticks, and MSIE turns it into the bridge's interrupt, ID $D, whose
;     handler (tick, registered with irq_register like any driver's) counts k_ticks ($00FFC8). It is what timeouts
;     that wait with interrupts on, and hooks, will hang from; S3 only counts.
;
; If the mirror doesn't move within a few milliseconds of being turned on (the DMA controller not answering), the
; kernel says so in its banner and k_ms_read reads the bridge's MS0-MS3 instead (t_flags's bit 7 clear).

        .include "kernel.inc"

        .zeropage
t_ms0:          .res    2              ; time_init's start, by MS0-MS1

        .bss
t_flags:        .res    1              ; bit 7: the mirror moves (k_ms_read reads it); else the bridge is read
k_tick_late:    .res    2              ; ticks that found the last one not yet served (TBCTL's OVR)
t_rec:          .res    IH_REC         ; the tick handler's record, for irq_register

        .code
        .a8
        .i16

; time_init: the mirror on, then the tick's handler registered and its interrupt on. Interrupts off (the take-over:
; boot.s); k_idp set. A, X and Y changed.
time_init:
        .a8
        .i16
        ;  The mirror: channel 7, programmed whole, to write the bridge's four bytes at k_ms each tick (MODE: to
        ;  memory, block, AUTO; COUNT 4; CARD the bridge's internal line). Its IEN bit stays off.
        lda     #DMA_CH7
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        lda     #<k_ms
        sta     f:DMA_ADDR + DMA_B7
        lda     #>k_ms
        sta     f:DMA_ADDR + DMA_B7 + 1
        lda     #0                     ; bank 0
        sta     f:DMA_ADDR + DMA_B7 + 2
        sta     f:DMA_ASPACE + DMA_B7  ; the CPU's view
        sta     f:DMA_COUNT + DMA_B7 + 1
        lda     #4
        sta     f:DMA_COUNT + DMA_B7
        lda     #DMA_MIRROR
        sta     f:DMA_MODE + DMA_B7
        lda     #DMA_MOD_NB
        sta     f:DMA_CARD + DMA_B7
        lda     #DMA_ENABLE
        sta     f:DMA_CTRL + DMA_B7
        lda     #DMA_ON
        sta     f:DMA_CONTROL          ; the master enable (every other channel stopped: k_quiet)
        lda     #NB_MIR_MIRE | NB_MIR_MLATE
        sta     f:NB_MIRCTL            ; each tick from here
        ;  Does it move? Up to 3 ms by the bridge's own count.
        stz     t_flags
        lda     f:NB_MS0               ; (MS0 first: it latches MS1)
        sta     t_ms0
        lda     f:NB_MS1
        sta     t_ms0 + 1
@wait:  A16
        lda     f:k_ms
        ora     f:k_ms + 2
        A8
        beq     :+
        lda     #$80
        sta     t_flags                ; it does
        bra     @tick
:       lda     f:NB_MS0
        sta     k_tmp
        lda     f:NB_MS1
        sta     k_tmp + 1
        A16
        lda     k_tmp
        sec
        sbc     t_ms0
        cmp     #4
        A8
        bcc     @wait
@tick:  ;  The tick: its handler, then MSF every OS_TICK_MS ms (TBDIVH's write loads it and restarts the count), then
        ;  MSIE.
        A16
        lda     #.loword(tick)
        sta     t_rec + IH_CODE
        lda     #^tick
        sta     t_rec + IH_CODE + 2
        lda     k_idp
        sta     t_rec + IH_DP
        A8
        lda     #OS_BANK
        sta     t_rec + IH_DBR
        lda     #$0D                   ; the bridge's ID
        ldx     #.loword(t_rec)
        jsr     irq_register
        lda     #<OS_TICK_MS
        sta     f:NB_TBDIVL
        lda     #>OS_TICK_MS
        sta     f:NB_TBDIVH
        lda     #NB_TB_MSF | NB_TB_OVR | NB_TB_MSIE
        sta     f:NB_TBCTL             ; the flags cleared, the interrupt on
        rts

; tick: the bridge's handler (ID $D): MSF (and OVR, counted) cleared with MSIE kept, and k_ticks counted.
tick:
        .a8
        .i16
        lda     f:NB_TBCTL             ; (a read clears nothing)
        and     #NB_TB_OVR
        beq     :+
        A16
        inc     k_tick_late
        A8
:       lda     #NB_TB_MSF | NB_TB_OVR | NB_TB_MSIE
        sta     f:NB_TBCTL
        A16
        lda     f:k_ticks
        inc     a
        sta     f:k_ticks
        bne     :+
        lda     f:k_ticks + 2
        inc     a
        sta     f:k_ticks + 2
:       A8
        rtl

; k_ms_read: the milliseconds since the machine started, X the low word and Y the high. The mirror is read whole: DMA
; may write it between a load's two bytes, and any write changes the low word, so the low word read again the same
; means the pair is one moment's. Without the mirror, the bridge's MS0-MS3 (MS0 first). A, X, Y changed; flags
; and widths kept.
k_ms_read:
        .a8
        .i16
        php
        bit     t_flags
        bpl     @nb
        A16
:       lda     f:k_ms
        tax
        lda     f:k_ms + 2
        tay
        txa
        cmp     f:k_ms
        bne     :-
        plp
        rts
@nb:    A8
        lda     f:NB_MS0
        xba
        lda     f:NB_MS1
        xba
        A16
        tax
        A8
        lda     f:NB_MS2
        xba
        lda     f:NB_MS3
        xba
        A16
        tay
        plp
        rts

; k_ms_start: note the time. k_ms_late: carry set once TIMEOUT_MS (1 s) have passed since. A, X and Y kept.
TIMEOUT_MS      = 1000
k_ms_start:
        .a8
        .i16
        pha
        phx
        phy
        jsr     k_ms_read
        stx     k_t0
        ply
        plx
        pla
        rts

k_ms_late:
        .a8
        .i16
        pha
        phx
        phy
        jsr     k_ms_read
        A16
        txa
        sec
        sbc     k_t0
        cmp     #TIMEOUT_MS            ; carry set: as long or longer
        A8
        ply
        plx
        pla
        rts
