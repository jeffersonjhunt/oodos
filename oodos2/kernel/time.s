; time.s: the kernel's time-base (stage S3, D8: hw/future/s3-irq-mem.md, "The time-base").
;
; Two things, both the north bridge's timebase (oo-2's hw/design.md, "The timebase"):
;
;   - the millisecond mirror: MIRCTL's MIRE has each tick ask DMA channel 7 to write MS0-MS3 into k_ms ($00FFC4,
;     the system area), so the kernel reads the time without touching the bridge (a read of MS0 latches; two
;     readers would meet). k_ms_read reads it whole. The kernel's 1 s timeouts (k_ms_start, k_ms_late) read it;
;   - the tick: TBDIV makes MSF every OS_TICK_MS ticks, and MSIE turns it into the bridge's interrupt, ID $D, whose
;     handler (tick, registered with irq_register like any driver's) counts k_ticks ($00FFC8), and (P3) is the
;     scheduler's clock: sched.s's k_tick counts the running process's slice down and wakes the timed sleepers.
;
; If the mirror doesn't move within a few milliseconds of being turned on (the DMA controller not answering), the
; kernel says so in its banner and k_ms_read reads the bridge's MS0-MS3 instead (t_flags's bit 7 clear).
;
; (oodos issue 251) On the dual-816 card's north bridge, revision 6 or later (proc.s's k_nbrev), k_ms_read reads the
; bridge's MS0-MS3 whatever the mirror does (t_flags's bit 6): there the mirror is two word writes that needn't land
; together (oo-2's hw/design.md, the DMA controller's revision 5), and each CPU has a latch of its own behind MS0, so
; one CPU's read never spoils the other's. The mirror still runs, as on revision 5 (the banner's line, k_ms). Each
; CPU has its own tick there too (TBCTL's flags are each CPU's): the tick's handler acknowledges its CPU's, and counts
; k_ticks on CPU 0 alone, so k_ticks stays the time's count however many CPUs tick.

        .include "kernel.inc"

        .zeropage
t_ms0:          .res    2              ; time_init's start, by MS0-MS1

        .bss
t_flags:        .res    1              ; bit 7: the mirror moves (k_ms_read reads it, unless bit 6); else the bridge is
                                       ;   read; (oodos issue 251) bit 6: the bridge is revision 6 or later: read it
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
        lda     k_nbrev                ; ((oodos issue 251) revision 6: the bridge's MS0-MS3 read, the mirror or not)
        cmp     #6
        bcc     :+
        lda     #$40
        sta     t_flags
:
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
        tsb     t_flags                ; it does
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

; tick: the bridge's handler (ID $D): MSF (and OVR, counted) cleared with MSIE kept, k_ticks counted, and (P3) the
; scheduler's (sched.s's k_tick: the slice, the timed sleepers). (oodos issue 251) On the dual-816 card each CPU's
; own flags (its tick), k_tick_late counted by one INC (whole against the other CPU's), and k_ticks by CPU 0 alone.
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
        lda     K_CPUN                 ; (oodos issue 251) CPU 0's tick alone counts the time
        bne     :+
        lda     f:k_ticks
        inc     a
        sta     f:k_ticks
        bne     :+
        lda     f:k_ticks + 2
        inc     a
        sta     f:k_ticks + 2
:       A8
        lda     K_CPUN                 ; (review R259-1) CPU 0's: a process on CPU 1 to end, if it isn't taking the IPI
        bne     :+
        lda     k_c1kw
        beq     :+
        jsl     c1_watch
:       jsr     k_tick                 ; (P3)
        rtl

; k_ms_read: the milliseconds since the machine started, X the low word and Y the high. The mirror is read whole: DMA
; may write it between a load's two bytes, and any write changes the low word, so the low word read again the same
; means the pair is one moment's. Without the mirror, or (oodos issue 251) on the bridge's revision 6 or later, the
; bridge's MS0-MS3: MS0 first, which latches MS1-MS3 (this CPU's own latch), with interrupts off, so that a handler's
; read on this CPU can't take the latch again between MS0 and MS3. Either A width (review RK1-3: os_status calls it
; with 16), XY16. A, X, Y changed; flags and widths kept. The kernel's data bank.
k_ms_read:
        .a8
        .i16
        php
        A8                             ; (t_flags a byte: N its bit 7, V its bit 6)
        bit     t_flags
        bvs     @nb                    ; (revision 6)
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
@nb:    sei
        A8
        lda     f:NB_MS0
k_ms_latched:                          ; ((oodos issue 251) MS1-MS3 latched: test_oo2_irq's ms_read_rev6_latched)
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
k_ms_got:                              ; ((oodos issue 251) X and Y the bridge's count, as latched)
        plp
        rts

; k_ticks_read: (P1) k_ticks, X the low word and Y the high, read as the mirror is (k_ms_read): the tick may come
; between the two words' loads, and every tick changes the low word, so the low word read again the same means the
; pair is one moment's. Not under SEI (hw/future/sched.md: on two CPUs the other's tick could come meanwhile). A, X, Y
; changed; flags and widths kept.
k_ticks_read:
        php
        A16
:       lda     f:k_ticks
        tax
        lda     f:k_ticks + 2
        tay
        txa
        cmp     f:k_ticks
        bne     :-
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

; --- group $13, timing (stage S12a: hw/future/s12a-devices.md) ---------------------------------------------------
; The clocks (TM_MS, the mirror's milliseconds; TM_TICKS, the tick's count), a sleep that Break ends, and the VIA's
; timer 1 for a program to own (PROPOSED, P5): once TM_OPEN has given it to the program, the program writes timer 1's
; counter and latches and ACR's bits 7-6 itself (the rest of ACR kept as it reads it) and polls IFR's timer 1 flag,
; as 1.x allowed; never IER, which keeps timer 1's interrupt off. The close, or the owner's end (tm_end, from
; dev_end), puts ACR's bits 7-6 and the latches back as the open found them, and clears the flag. The time of day is
; group $00's (OS_TIME_GET).

        .bss
tm_own:         .res    1              ; timer 1's owner's process ID, 0 for none
tm_acr:         .res    1              ; saved at the open: ACR's bits 7-6,
tm_lat:         .res    2              ;   timer 1's latches
tm_blk:         .res    TIB_SIZE       ; TM_INFO's block, made here and copied
tm_n:           .res    2

        .code

; tm_release: timer 1 given back: ACR's bits 7-6 and the latches as the open found them, its flag cleared, its
; interrupt off, no owner. Interrupts off. A changed.
tm_release:
        .a8
        .i16
        lda     f:VIA_ACR
        and     #$3F
        ora     tm_acr
        sta     f:VIA_ACR
        lda     tm_lat
        sta     f:VIA_T1LL
        lda     tm_lat + 1
        sta     f:VIA_T1LH             ; (the latch's high byte: no count started; IFR's flag cleared)
        lda     f:VIA_T1CL             ; (and a read of the counter's low byte clears it too)
        lda     #VIA_IRQ_T1
        sta     f:VIA_IER              ; (bit 7 clear: off)
        stz     tm_own
        rts

; tm_end: (dev_end) A (8 bits) the ID of a program that has ended: timer 1 given back if it held it. A changed.
tm_end:
        .a8
        .i16
        cmp     tm_own
        bne     :+
        ILOCK   time
        jsr     tm_release
        IUNLOCK time
:       rts

; TM_OPEN: A the timer (TM_T1). Timer 1's registers the caller's from here. A 0.
tm_open:
        .a16
        .i16
        cmp     #TM_T1
        bne     tm_bad
        A8
        lda     f:SER_ID               ; the VIA is the serial card's
        CARD_AT_LEAST SER_ID_V1        ; (2.1) revision 1 or later
        A16
        bcc     :+
        lda     #E_NODEV
        sec
        rts
:       ldx     #.loword(tm_own)
        jsr     dv_claim
        bcs     @ret
        ILOCK   time
        A8
        lda     f:VIA_ACR
        and     #$C0
        sta     tm_acr
        lda     f:VIA_T1LL
        sta     tm_lat
        lda     f:VIA_T1LH
        sta     tm_lat + 1
        lda     #VIA_IRQ_T1
        sta     f:VIA_IER              ; its interrupt off: the program polls it
        IUNLOCK time
        A16
        lda     #0
        clc
@ret:   rts
tm_bad: lda     #E_BADARG
        sec
        rts

; TM_CLOSE: A the timer (TM_T1). A 0.
tm_close:
        .a16
        .i16
        cmp     #TM_T1
        bne     tm_bad
        ldx     #.loword(tm_own)
        jsr     dv_mine
        bcs     :+
        ILOCK   time
        A8
        jsr     tm_release
        IUNLOCK time
        A16
        lda     #0
        clc
:       rts

; TM_MS: A (low) and X (high) the milliseconds since the machine started (k_ms_read).
tm_getms:
        .a16
        .i16
        A8
        jsr     k_ms_read
        A16
        txa
        phy
        plx
        clc
        rts

; TM_TICKS: A (low) and X (high) the kernel's ticks since the machine started.
tm_ticks:
        .a16
        .i16
        jsr     k_ticks_read           ; (P1: read twice until it agrees, not under SEI)
        txa                            ; A the low word,
        tyx                            ;   X the high
        clc
        rts

; TM_SLEEP: A the milliseconds to wait, with interrupts on; Break ends the program. A 0. (P3: hw/future/sched.md,
; section 5) A real wait: its deadline, on its own kernel stack (so no global holds it across the wait), is now + A;
; it sleeps until a tick before it (sched.s's k_sleept: the tick wakes it), then yields (k_yield) until the mirror
; passes it, so it ends within about a millisecond of the time when the CPU is free, as before. (oodos issue 265) That
; last tick is waited out with the kernel lock dropped, so on the dual-816 card the other CPU's calls go on meanwhile.
; Woken by a Break or a kill, the program ends.
tm_sleep:
        .a16
        .i16
        cli
        pha                            ; the milliseconds
        A8
        jsr     k_ms_read              ; X, Y: now
        A16
        txa
        clc
        adc     1,s
        tax                            ; X: the deadline's low word
        tya
        adc     #0
        sta     1,s                    ; its high word, for the milliseconds
        phx                            ; 1,s and 3,s: the deadline
@loop:  ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     :+
        pla
        pla
        jmp     prog_killed
:       A8
        jsr     k_ms_read
        A16
        phy
        phx                            ; now: 1,s and 3,s; the deadline 5,s and 7,s
        lda     5,s
        sec
        sbc     1,s
        tax                            ; X: the time left, its low word
        lda     7,s
        sbc     3,s
        tay                            ; Y: its high
        pla
        pla
        tya
        bmi     @done                  ; past it
        bne     @long
        txa
        beq     @done                  ; on it
        cmp     #OS_TICK_MS + 1
        bcs     @long
        jsr     k_yield                ; within a tick of it: on CPU, giving way to any other ready
        bra     @last0                 ; (oodos issue 265) then the rest of the tick, without the kernel lock
@long:  lda     1,s                    ; asleep until a tick before it
        sec
        sbc     #OS_TICK_MS
        sta     k_dl
        lda     3,s
        sbc     #0
        sta     k_dl + 2
        lda     #WQ_TIME
        jsr     k_sleept
        bcc     @loop
        pla
        pla
        jmp     prog_guard             ; (P2) the guard changed at the switch: a fault
@done:  pla
        pla
        lda     #0
        clc
        rts
        ;  (oodos issue 265) After the yield, the rest of the last tick waited out without the kernel lock, so the other
        ;  CPU's calls and switches aren't held up meanwhile: until the deadline, an end pending, or another process
        ;  ready on this CPU's queue (back to the loop, which yields to it). It holds nothing else, so the dispatcher's
        ;  exit may preempt it here or end it (SF_KILL), as a program in its own code; on two CPUs it may resume on the
        ;  other, which needs nothing: what it reads is the clock, its record (K_CUR is the running process on either
        ;  CPU) and its deadline, on its own kernel stack. In bank 1, beside tm_sleep: moved to bank 2's FARCODE, the
        ;  boot on two CPUs stopped before any TM_SLEEP, both CPUs spinning on the scheduler's lock with no holder (a
        ;  fault the move uncovered, not this code's), so it stays here until that is found.
@last0: KUNLOCK
@last:  ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        bne     @relock
        php                            ; (this CPU's queue: its offset and the load in one piece)
        sei
        ldy     K_RQ
        lda     k_rqh,y
        plp
        cmp     #0
        bne     @relock                ; (a look only: the loop's yield looks again under the scheduler's lock)
        A8
        jsr     k_ms_read
        A16
        txa                            ; now less the deadline: still before it while negative
        sec
        sbc     1,s
        tya
        sbc     3,s
        bmi     @last
@relock:
        KLOCK
        jmp     @loop

; TM_INFO: A/Y a block (TIB_), its length the room (2 at least): the tick's period, the VIA's clock, timer 1's
; owner. Filled with as much as fits. A 0.
tm_info:
        .a16
        .i16
        ldx     #2
        jsr     dv_block
        bcs     @ret
        cmp     #TIB_SIZE
        bcc     :+
        lda     #TIB_SIZE
:       sta     tm_n
        sta     tm_blk + TIB_LEN
        lda     #OS_TICK_MS
        sta     tm_blk + TIB_TICKMS
        lda     #.loword(HZ)
        sta     tm_blk + TIB_VIAHZ
        lda     #.hiword(HZ)
        sta     tm_blk + TIB_VIAHZ + 2
        lda     tm_own
        and     #$00FF
        sta     tm_blk + TIB_T1OWNER
        A8
        ldy     #0
:       lda     tm_blk,y
        sta     [dv_p],y
        iny
        cpy     tm_n
        bcc     :-
        A16
        lda     #0
        clc
@ret:   rts
