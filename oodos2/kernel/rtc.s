; rtc.s: the real-time clock (S6's P6: hw/future/s-rtc.md): the time of day from the DS3231 behind the north bridge,
; kept between reads by S3's millisecond mirror; group $00's OS_TIME_GET and OS_TIME_SET; and OOFS.BIN's clock.
;
; The bridge (oo-2's hw/design.md, "Real-time clock") reads the DS3231's seven time registers into SEC-YEAR on every
; second's edge, in BCD; reading SEC latches the other six and MSS, the milliseconds into that second, so one read in
; order is one moment's. LOST is the DS3231's OSF as the bridge last read the status: its oscillator stopped (never
; set, or its battery failed), so the time means nothing until it is set. Setting is SEC-YEAR written, then SET:
; the bridge sends them (BUSY meanwhile), the DS3231's second restarts, and OSF (LOST) clears.
;
; The kernel's time (PROPOSED, s-rtc.md's P2): an anchor, the RTC's time read whole with the mirror's count at that
; moment (rt_anchor), and the time now is the anchor plus the milliseconds the mirror has counted since. The anchor is
; read at boot (rt_init), after every OS_TIME_SET, and again whenever it is RT_RESYNC_MS old (or was taken before
; the bridge's MSS was in step with the second, TBCTL's SYNC), so the two crystals never drift apart by more than a
; minute's worth. A clock that is LOST, or doesn't answer, gives no time (K_E_NOTIME): OOFS's dates stay 0.
;
; The time's form (PROPOSED, P1) is a record, os.inc's TMB_: the year (2000-2199), month, day, hour, minute, second,
; the day of the week (1-7, 1 Sunday, the DS3231's) and the milliseconds, local time, as the DS3231 and OOFS's FAT
; dates both keep it. A year is a leap year when it divides by 4, the DS3231's own rule (so 2100 has a 29 February,
; as the chip does).

        .include "kernel.inc"
        .macpack longbranch

        .zeropage
rt_p:           .res    4              ; a caller's block (24 bits; +3 0)

        .bss
rt_ok:          .res    1              ; bit 7: the anchor holds a time (else RT_ why not, in rt_why)
rt_why:         .res    1              ; RTW_: what the banner says
rt_sync:        .res    1              ; bit 4 (TBCTL's SYNC): MSS was in step when the anchor was read
rt_ak:          .res    4              ; the mirror's count when the anchor was read
rt_anc:         .res    TMB_SIZE       ; the anchor: the RTC's time then, TMB_'s layout
rt_rec:         .res    TMB_SIZE       ; rt_now's answer
rt_n:           .res    2              ; scratch: milliseconds, then seconds to add
rt_reg:         .res    8              ; rt_anchor's raw registers: SEC-YEAR, then RTCCTL
rt_mss:         .res    2              ;   and MSS
rt_dim:         .res    1              ; rt_mdays's answer
rt_t:           .res    1              ; rt_bin's and rt_bcd's scratch

RTW_OK          = 0
RTW_LOST        = 1                    ; LOST: never set, or the battery failed
RTW_DEAD        = 2                    ; BUSY never cleared: the bridge's I²C doesn't answer
RT_RESYNC_MS    = 60000                ; the anchor read again after this long (P2)
DS_OSF          = $80                  ; the DS3231's status: its oscillator stopped
DS_STATUS       = $0F                  ;   the status register's number
DS_H12          = $40                  ; HOUR: 12-hour mode,
DS_PM           = $20                  ;   then PM
DS_CENTURY      = $80                  ; MONTH: 21xx

        .code
        .a8
        .i16

; rt_init: at boot, after time_init (the mirror moving): the DS3231's status read through RTCREG (which brings
; LOST up to date), then, unless it is LOST, the anchor. A, X and Y changed.
rt_init:
        .a8
        .i16
        stz     rt_ok
        lda     #RTW_DEAD
        sta     rt_why
        jsr     rt_wait
        bcs     @ret
        lda     #DS_STATUS
        sta     f:NB_RTCREG
        jsr     rt_wait
        bcs     @ret
        lda     #RTW_LOST
        sta     rt_why
        lda     f:NB_RTCDATA
        and     #DS_OSF
        bne     @ret
        jsr     rt_anchor
@ret:   rts

; rt_wait: until RTCCTL's BUSY is clear, a second at most (the mirror's). Carry set if it never cleared. A changed.
rt_wait:
        .a8
        .i16
        jsr     k_ms_start
:       lda     f:NB_RTCCTL
        and     #NB_RTC_BUSY
        beq     :+
        jsr     k_ms_late
        bcc     :-
        rts
:       clc
        rts

; rt_anchor: the RTC read whole (SEC first: it latches the rest and MSS) with the mirror's count, into rt_anc and
; rt_ak. LOST: no time (rt_ok clear, rt_why RTW_LOST). A, X and Y changed.
rt_anchor:
        .a8
        .i16
        ILOCK   rtc                    ; the latch and the mirror's read together
        lda     f:NB_SEC
        sta     rt_reg
        jsr     k_ms_read
        stx     rt_ak
        sty     rt_ak + 2
        ldx     #1
:       lda     f:NB_SEC,x
        sta     rt_reg,x
        inx
        cpx     #7
        bcc     :-
        lda     f:NB_RTCCTL
        sta     rt_reg + 7
        lda     f:NB_MSSL
        sta     rt_mss
        lda     f:NB_MSSH
        sta     rt_mss + 1
        lda     f:NB_TBCTL
        and     #NB_TB_SYNC
        sta     rt_sync
        IUNLOCK rtc
        lda     rt_reg + 7
        and     #NB_RTC_LOST
        beq     :+
        stz     rt_ok
        lda     #RTW_LOST
        sta     rt_why
        rts
:       lda     rt_reg                 ; the second
        and     #$7F
        jsr     rt_bin
        sta     rt_anc + TMB_SECOND
        lda     rt_reg + 1             ; the minute
        and     #$7F
        jsr     rt_bin
        sta     rt_anc + TMB_MINUTE
        lda     rt_reg + 2             ; the hour: 24-hour, or 12 with PM
        bit     #DS_H12
        bne     @h12
        and     #$3F
        jsr     rt_bin
        bra     @hour
@h12:   and     #$1F
        jsr     rt_bin
        cmp     #12
        bne     :+
        lda     #0                     ; 12 AM is 0, 12 PM 12
:       pha
        lda     rt_reg + 2
        and     #DS_PM
        beq     :+
        pla
        clc
        adc     #12
        pha
:       pla
@hour:  sta     rt_anc + TMB_HOUR
        lda     rt_reg + 3
        and     #$07
        sta     rt_anc + TMB_WEEKDAY
        lda     rt_reg + 4
        and     #$3F
        jsr     rt_bin
        sta     rt_anc + TMB_DAY
        lda     rt_reg + 5
        and     #$1F
        jsr     rt_bin
        sta     rt_anc + TMB_MONTH
        lda     rt_reg + 6
        jsr     rt_bin
        A16
        and     #$00FF
        clc
        adc     #2000
        tax
        A8
        lda     rt_reg + 5
        and     #DS_CENTURY
        A16
        beq     :+
        txa
        clc
        adc     #100
        tax
:       stx     rt_anc + TMB_YEAR
        lda     rt_mss
        cmp     #1000
        bcc     :+
        lda     #999
:       sta     rt_anc + TMB_MS
        lda     #TMB_SIZE
        sta     rt_anc + TMB_LEN
        A8
        lda     #$80
        sta     rt_ok
        lda     #RTW_OK
        sta     rt_why
        rts

; rt_now: the time now into rt_rec: the anchor (read again first if it is old or was taken out of step) plus the
; mirror's milliseconds since it. Carry set, A K_E_NOTIME, if the clock has no time. A, X and Y changed.
rt_now:
        .a8
        .i16
        bit     rt_ok
        bpl     @none
        lda     rt_sync
        beq     @again                 ; MSS wasn't in step: read again (cheap: the bridge's registers)
        jsr     k_ms_read
        A16
        txa
        sec
        sbc     rt_ak
        sta     rt_n
        tya
        sbc     rt_ak + 2
        bne     @again16               ; (a high word: over a minute, or the count went back)
        lda     rt_n
        cmp     #RT_RESYNC_MS
        bcc     @add
@again16:
        A8
@again: jsr     rt_anchor
        bit     rt_ok
        bpl     @none
        A16
        stz     rt_n
@add:   ;  rt_n milliseconds after the anchor: whole seconds counted out, the rest the milliseconds.
        ldx     #0
:       lda     rt_anc,x
        sta     rt_rec,x
        inx
        inx
        cpx     #TMB_SIZE
        bcc     :-
        lda     rt_n
        clc
        adc     rt_anc + TMB_MS        ; (60,999 at most)
        ldx     #0
:       cmp     #1000
        bcc     :+
        sbc     #1000
        inx
        bra     :-
:       sta     rt_rec + TMB_MS
        stx     rt_n
        A8
:       ldx     rt_n
        beq     :+
        jsr     rt_second
        ldx     rt_n
        dex
        stx     rt_n
        bra     :-
:       clc
        rts
@none:  lda     #K_E_NOTIME
        sec
        rts

; rt_second: rt_rec one second on, each field carried into the next. A and X changed.
rt_second:
        .a8
        .i16
        inc     rt_rec + TMB_SECOND
        lda     rt_rec + TMB_SECOND
        cmp     #60
        bcc     @ret
        stz     rt_rec + TMB_SECOND
        inc     rt_rec + TMB_MINUTE
        lda     rt_rec + TMB_MINUTE
        cmp     #60
        bcc     @ret
        stz     rt_rec + TMB_MINUTE
        inc     rt_rec + TMB_HOUR
        lda     rt_rec + TMB_HOUR
        cmp     #24
        bcc     @ret
        stz     rt_rec + TMB_HOUR
        lda     rt_rec + TMB_WEEKDAY   ; 1-7
        inc     a
        cmp     #8
        bcc     :+
        lda     #1
:       sta     rt_rec + TMB_WEEKDAY
        ldx     rt_rec + TMB_YEAR
        lda     rt_rec + TMB_MONTH
        jsr     rt_mdays
        inc     rt_rec + TMB_DAY
        lda     rt_dim
        cmp     rt_rec + TMB_DAY
        bcs     @ret
        lda     #1
        sta     rt_rec + TMB_DAY
        inc     rt_rec + TMB_MONTH
        lda     rt_rec + TMB_MONTH
        cmp     #13
        bcc     @ret
        lda     #1
        sta     rt_rec + TMB_MONTH
        A16
        inc     rt_rec + TMB_YEAR
        A8
@ret:   rts

; rt_mdays: A a month (1-12), X its year: rt_dim its days (February 29 when the year divides by 4). A changed.
rt_mdays:
        .a8
        .i16
        phx                            ; the year: its low byte at 1,s
        A16
        and     #$00FF
        tax
        A8
        lda     f:rt_mtab - 1,x
        sta     rt_dim
        cpx     #2
        bne     :+
        lda     1,s                    ; divisible by 4 as its low byte is
        and     #$03
        bne     :+
        inc     rt_dim
:       plx
        rts

; rt_bin: A a BCD byte; A its value. rt_bcd: the reverse, A 0-99. X and Y kept.
rt_bin:
        .a8
        pha
        and     #$0F
        sta     rt_t
        pla
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        pha
        asl     a
        asl     a
        clc
        adc     1,s                    ; tens x 5
        asl     a                      ;   x 10
        clc
        adc     rt_t
        sta     1,s
        pla
        rts
rt_bcd:
        .a8
        phx
        ldx     #0
:       cmp     #10
        bcc     :+
        sbc     #10
        inx
        bra     :-
:       sta     rt_t
        txa
        asl     a
        asl     a
        asl     a
        asl     a
        ora     rt_t
        plx
        rts

; rt_fill: the time now into the block at rt_p, as OS_TIME_GET gives it: its TMB_LEN the room (TMB_SIZE at least),
; then as much of the record as fits, TMB_LEN set to the bytes filled. A 16 bits, X and Y 16. Carry clear, A 0; or
; carry set and A the K_E_ code (K_E_BADARG, K_E_NOTIME), nothing written. A, X and Y changed.
rt_fill:
        .a16
        .i16
        lda     [rt_p]
        cmp     #TMB_SIZE
        bcs     :+
        lda     #K_E_BADARG
        sec
        rts
:       A8
        jsr     rt_now
        A16
        bcs     @err
        A8
        ldy     #TMB_LEN + 2
:       lda     rt_rec,y
        sta     [rt_p],y
        iny
        cpy     #TMB_SIZE
        bcc     :-
        A16
        lda     #TMB_SIZE
        sta     [rt_p]
        lda     #0
        clc
        rts
@err:   and     #$00FF
        sec
        rts

; --- group $00's time calls (oscall.s's table) ----------------------------------------------------------------------

; OS_TIME_GET: A/Y a block (TMB_), its TMB_LEN the room. Filled; A 0. E_BADARG (short), E_NOTIME (no time).
os_time_get:
        .a16
        .i16
        sta     rt_p
        tya
        and     #$00FF
        sta     rt_p + 2
        jsr     rt_fill
        bcc     @ret
        A8
        jsr     k_oserr
        A16
        txa
        sec
@ret:   rts

; OS_TIME_SET: A/Y a block (TMB_), its TMB_LEN TMB_SIZE or more: the year to the second, checked (TMB_WEEKDAY and
; TMB_MS aren't read: the day of the week is worked out, and the DS3231's second starts at the set). Written to the
; DS3231 by the bridge's SET; the anchor read again. A 0. E_BADARG (short, or a field out of range), E_IO (the bridge
; didn't answer, or the clock is still LOST after it).
os_time_set:
        .a16
        .i16
        sta     rt_p
        tya
        and     #$00FF
        sta     rt_p + 2
        lda     [rt_p]
        cmp     #TMB_SIZE
        jcc     @bad
        ldy     #TMB_YEAR
        lda     [rt_p],y
        cmp     #2000
        jcc     @bad
        cmp     #2200
        jcs     @bad
        sta     rt_rec + TMB_YEAR
        A8
        ldy     #TMB_MONTH
:       lda     [rt_p],y               ; month, day, hour, minute, second
        sta     rt_rec,y
        iny
        cpy     #TMB_SECOND + 1
        bcc     :-
        lda     rt_rec + TMB_MONTH
        jeq     @bad8
        cmp     #13
        jcs     @bad8
        ldx     rt_rec + TMB_YEAR
        jsr     rt_mdays
        lda     rt_rec + TMB_DAY
        jeq     @bad8
        cmp     rt_dim
        beq     :+
        jcs     @bad8
:       lda     rt_rec + TMB_HOUR
        cmp     #24
        jcs     @bad8
        lda     rt_rec + TMB_MINUTE
        cmp     #60
        jcs     @bad8
        lda     rt_rec + TMB_SECOND
        cmp     #60
        jcs     @bad8
        jsr     rt_wday
        ;  SEC-YEAR in BCD (24-hour; the century bit for 21xx), then SET; BUSY waited for before and after.
        jsr     rt_wait
        bcs     @io
        lda     rt_rec + TMB_SECOND
        jsr     rt_bcd
        sta     f:NB_SEC
        lda     rt_rec + TMB_MINUTE
        jsr     rt_bcd
        sta     f:NB_MIN
        lda     rt_rec + TMB_HOUR
        jsr     rt_bcd
        sta     f:NB_HOUR
        lda     rt_rec + TMB_WEEKDAY
        sta     f:NB_DAY
        lda     rt_rec + TMB_DAY
        jsr     rt_bcd
        sta     f:NB_DATE
        A16
        lda     rt_rec + TMB_YEAR
        sec
        sbc     #2000
        ldx     #0                     ; X: the century bit
        cmp     #100
        bcc     :+
        sbc     #100
        ldx     #DS_CENTURY
:       A8
        jsr     rt_bcd
        sta     f:NB_YEAR
        stx     rt_n
        lda     rt_rec + TMB_MONTH
        jsr     rt_bcd
        ora     rt_n
        sta     f:NB_MONTH
        lda     #NB_RTC_SET
        sta     f:NB_RTCCTL
        jsr     rt_wait
        bcs     @io
        jsr     rt_anchor
        bit     rt_ok
        bpl     @io
        A16
        lda     #0
        clc
        rts
@io:    A16
        lda     #E_IO
        sec
        rts
@bad8:  A16
@bad:   lda     #E_BADARG
        sec
        rts

; rt_wday: rt_rec's day of the week (1-7, 1 Sunday) from its date, by the DS3231's calendar: the days since
; 2000-01-01, a Saturday, taken modulo 7. A and X changed.
rt_wday:
        .a8
        .i16
        A16
        lda     rt_rec + TMB_YEAR
        sec
        sbc     #2000                  ; n: 0-199, each year 365 days
        sta     rt_n
        clc
        adc     #3
        lsr     a
        lsr     a                      ; and a day for each leap year before it (2000, 2004, ...)
        clc
        adc     rt_n
        sta     rt_n
        lda     rt_rec + TMB_MONTH
        and     #$00FF
        asl     a
        tax
        lda     f:rt_cum - 2,x         ; the days before the month
        clc
        adc     rt_n
        sta     rt_n
        lda     rt_rec + TMB_MONTH
        and     #$00FF
        cmp     #3
        bcc     :+
        lda     rt_rec + TMB_YEAR
        and     #$0003
        bne     :+
        inc     rt_n                   ; past this year's 29 February
:       lda     rt_rec + TMB_DAY
        and     #$00FF
        clc
        adc     rt_n
        clc
        adc     #6 - 1                 ; the day's own, less 1; and 2000-01-01's place: 7, Saturday (6 + 1)
:       cmp     #7
        bcc     :+
        sbc     #7
        bra     :-
:       inc     a
        A8
        sta     rt_rec + TMB_WEEKDAY
        rts

; --- OOFS.BIN's clock (fs.s's imports) ----------------------------------------------------------------------------

; ktf_time: the far entry: A/Y a TMB_ block, its TMB_LEN set; filled as OS_TIME_GET fills it. A 0, or the K_E_ code
; (K_E_NOTIME, K_E_BADARG). Any widths, D and data bank; back with them as they were.
ktf_time:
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
        sta     rt_p
        tya
        and     #$00FF
        sta     rt_p + 2
        jsr     rt_fill
        pld
        plb
        plp
        rtl

; --- the banner's line (boot.s) -----------------------------------------------------------------------------------

; rt_banner: "Clock: 2026-12-04 13:45:20", or why there is no time. A, X and Y changed.
rt_banner:
        .a8
        .i16
        ldx     #.loword(s_clock)
        jsr     k_putf
        jsr     rt_now
        bcc     @time
        ldx     #.loword(s_lost)
        lda     rt_why
        cmp     #RTW_DEAD
        bne     :+
        ldx     #.loword(s_dead)
:       jmp     k_putf
@time:  ldx     rt_rec + TMB_YEAR
        stx     k_num
        jsr     k_dec
        lda     #'-'
        jsr     k_putc
        lda     rt_rec + TMB_MONTH
        jsr     rt_two
        lda     #'-'
        jsr     k_putc
        lda     rt_rec + TMB_DAY
        jsr     rt_two
        lda     #' '
        jsr     k_putc
        lda     rt_rec + TMB_HOUR
        jsr     rt_two
        lda     #':'
        jsr     k_putc
        lda     rt_rec + TMB_MINUTE
        jsr     rt_two
        lda     #':'
        jsr     k_putc
        lda     rt_rec + TMB_SECOND
        jsr     rt_two
        jmp     k_crlf
rt_two: jsr     rt_bcd                 ; A (0-99) as two digits
        jmp     k_hex

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
rt_mtab:        .byte   31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
rt_cum:         .word   0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 ; days before each month (no 29 Feb)
s_clock:        .byte   "Clock: ", 0
s_lost:         .byte   "not set (the DS3231 lost its time): files are dated 0 until a program sets it", $0D, $0A, 0
s_dead:         .byte   "the DS3231 doesn't answer (the bridge stays BUSY): files are dated 0", $0D, $0A, 0
