; aptreg.s: (OODOS 2.14, oodos issue 13) APT's timed register path, for test_oo2_ooap's measurement of a scalar
; operation by registers: the operand's 4 bytes (MBF32) into OPBUF, the command into CMD, and STATUS read until BUSY
; clears, between the labels apt_t0 and apt_t1, where the test breaks and reads the machine's cycles.
;
; unsigned apt_time(unsigned cmd): apt_regs the card's registers, apt_b the operand; FMT and REGSEL as the caller set
; them, R1 loaded. Returns ERRCODE. Large model: called by JSL, A the argument, D's r0 (4 bytes) scratch.

        .setcpu "65816"
        .import __oocc_model_large
        .import _apt_regs, _apt_b, _apt_jb
        .export _apt_time, _apt_t0, _apt_t1
        .export _apt_jt, _apt_dt, _apt_t2, _apt_t3, _apt_t4, _apt_t5   ; (OODOS 2.18, oodos issue 272)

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

; (OODOS 2.18, oodos issue 272) A small job each way, for test_oo2_ooap's measurement (reported, never checked).
;
; unsigned apt_jt(void): AP_JOB of the block at apt_jb, the system call alone between apt_t2 and apt_t3: its error, or
; 0. void apt_dt(void): the DOP instruction in apt_b (4 bytes) written to the card's DOP at apt_regs (its last byte
; issues it), and DSTAT read until BUSY clears, between apt_t4 and apt_t5. Large model, as apt_time.
OS_CALL = $00F800
AP_JOB  = $1509                        ; os.inc's
DOP     = $68                          ; ooap.inc's OOAP_DOP and OOAP_DSTAT, less OOAP
DSTAT   = $6D

        .a16
        .i16
_apt_jt:
        lda     f:_apt_jb
        tay                            ; (the bank: Y, below)
        lda     f:_apt_jb + 2
        and     #$00FF
        sta     z:0
        tya
        ldy     z:0
        ldx     #AP_JOB
_apt_t2:
        jsl     OS_CALL
_apt_t3:
        bcs     :+
        lda     #0
:       rtl

_apt_dt:
        lda     f:_apt_regs
        sta     z:0
        lda     f:_apt_regs + 2
        sta     z:2
        lda     f:_apt_b + 2
        tax                            ; X: DOP's +2-3
        lda     f:_apt_b
_apt_t4:
        ldy     #DOP
        sta     [0],y
        txa
        ldy     #DOP + 2
        sta     [0],y                  ; (its high byte, +3, written last: the issue)
        sep     #$20
        .a8
        ldy     #DSTAT
@busy:  lda     [0],y
        bmi     @busy
_apt_t5:
        rep     #$20
        .a16
        rtl
