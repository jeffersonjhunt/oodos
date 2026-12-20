; aptreg.s: (OODOS 2.15, oodos issue 13) APT's timed register path, for test_oo2_ooap's measurement of a scalar
; operation by registers: the operand's 4 bytes (MBF32) into OPBUF, the command into CMD, and STATUS read until BUSY
; clears, between the labels apt_t0 and apt_t1, where the test breaks and reads the machine's cycles.
;
; unsigned apt_time(unsigned cmd): apt_regs the card's registers, apt_b the operand; FMT and REGSEL as the caller set
; them, R1 loaded. Returns ERRCODE. Large model: called by JSL, A the argument, D's r0 (4 bytes) scratch.

        .setcpu "65816"
        .import __oocc_model_large
        .import _apt_regs, _apt_b
        .export _apt_time, _apt_t0, _apt_t1

STATUS  = $02                          ; ooap.inc's OOAP_STATUS, OOAP_CMD, OOAP_ERRCODE and OOAP_OPBUF, less OOAP
CMD     = $04
ERRCODE = $07
OPBUF   = $08

        .segment "CODE"
        .a16
        .i16
_apt_time:
        tax                            ; X: the command
        lda     f:_apt_regs
        sta     z:0
        lda     f:_apt_regs + 2
        sta     z:2
_apt_t0:
        lda     f:_apt_b
        ldy     #OPBUF
        sta     [0],y
        lda     f:_apt_b + 2
        ldy     #OPBUF + 2
        sta     [0],y
        txa
        sep     #$20
        .a8
        ldy     #CMD
        sta     [0],y
        ldy     #STATUS
@busy:  lda     [0],y
        bmi     @busy
_apt_t1:
        ldy     #ERRCODE
        lda     [0],y
        rep     #$20
        .a16
        and     #$00FF
        rtl
