; ooap.s: (OODOS 2.14, oodos issue 13) group $15, the OO-AP: the OO-2's math card, its scalar half (the plan the owner
; accepted on 2026-12-19, the oocs wiki's "oodos-ooap-group15"; the card's host interface is ooap's contract (a),
; contracts/host.md, at oodos2/ooap.pin's release, vendored in oodos2/ooap/).
;
; Three calls and a register contract, with no call per operation: AP_INFO, open to any program; AP_OPEN, which makes
; the card the caller's, exclusive (dev.s's rules, D10); and AP_CLOSE. While it holds the card the holder drives its
; scalar registers itself, at the address AP_OPEN gives (the Programmer's Guide, chapter 7, "The OO-AP"): its
; CMD, REGSEL, FMT, OPBUF, TEXT and CONTROL's ROUND, SINGLE, IACK and RESET, RUN kept set and IEN and STEP clear;
; never UBRK or the protocol's registers from +$080. The kernel never turns the card's interrupt on.
;
; AP_OPEN checks the card before it gives it, in this order, and stops at the first failure: its identity (module 5's
; ID byte the OO-AP's, revision 1 or later; DP_MAGIC, DP_CLASS_MATH, DP_VENDOR_OO, DP_DEVICE the ID byte) and its
; firmware (DP_FWVER's major the pin's host major, its minor at least the pin's: AP_HOSTMAJ, AP_HOSTMIN), E_NODEV;
; the protocol's READY within AP_READY polls, STATUS's UCODE set and HALTED clear, OPBUF's bytes holding $55 and $AA
; as written, and the known answers (1.5 + 2.25 = 3.75 in MBF32, and a divide by 0 setting DZ and giving +max), every
; command's BUSY clear within AP_BUSY polls, E_IO. Polls are counted, never timed. Then the scalar unit is reset and
; R0-R7, OPBUF and TEXT zeroed, CONTROL set to RUN and the mode, FMT and REGSEL 0. AP_CLOSE, and the holder's end
; however it ends (ap_end, from dev.s's dev_end), reset and zero it the same way, CONTROL $02 after: one program's
; numbers never reach the next (the owner, 2026-12-19, answer 5).
;
; Where it lives (the owner's rule of 2026-12-19, AGENTS.md; the plan's section 5, answer 2): bank 2, FARCODE
; (kernel.cfg; boot.s copies it there with FARRO), its variables in FARBSS and its constants in FARRO. The gate reaches
; it through one stub in bank 1, oscall.s's w_ap, by JSL; it runs with the program bank 2 and the kernel's D and
; data bank (1), so the kernel's variables in bank 1 are absolute and its own in bank 2 long (f:). It calls no kernel
; routine: the caller's ID is read from its record as dev.s's dv_id reads it, and no call here waits or sleeps.

        .include "kernel.inc"

        .export ap_call, ap_end

; The OO-AP's names that oo2/backplane.inc doesn't have yet (oo-2's APO3 brings the vendored ooap.inc there), with
; ooap.inc's names and values: tools/ooap_names.py holds them, and backplane.inc's, to oodos2/ooap/ooap.inc.
OOAP_CONTROL_INIT = $02                ; CONTROL after any reset: RUN, MBF rounding, SINGLE and IEN off
OOAP_FMT_MBF40  = 0                    ; FMT's formats
OOAP_FMT_MBF32  = 6
OOAP_C_FLD      = $01                  ; CMD's scalar commands
OOAP_C_FST      = $02
OOAP_C_FADD     = $08
OOAP_C_FDIV     = $0B
OOAP_EC_DZ      = $04                  ; ERRCODE: a divide by 0

; The host contract this OODOS drives: oodos2/ooap.pin's `host` line (tools/ooap_names.py holds them to it). A card
; is taken whose DP_FWVER has this major and at least this minor (">=", never "="; the ID's revision never counts).
AP_HOSTMAJ      = 0
AP_HOSTMIN      = 1

AP_READY        = $FFFF                ; READY's polls at the open, at most (each about 20 cycles: 0.13 s at 10 MHz)
AP_BUSY         = 4096                 ; a command's BUSY polls, at most (the card's longest, FTOA, is under 500)

        .segment "FARBSS": far
ap_own:         .res    1              ; the holder's process ID, 0 none (dev.s's owner byte, in bank 2)
ap_mode:        .res    1              ; AP_OPEN's mode, while it checks the card
ap_bad:         .res    1              ; ap_clear: bit 7, a command that didn't finish
ap_n:           .res    2              ; AP_INFO: the bytes to fill
ap_buf:         .res    APB_SIZE       ;   and what it fills them from

        .segment "FARRO"
; The known answers (MBF32: bytes 0-1 the mantissa's low bits, 2 the sign and its top 7, 3 the exponent).
ap_k:           .byte   $00, $00, $40, $81 ; +0  1.5
                .byte   $00, $00, $10, $82 ; +4  2.25
                .byte   $00, $00, $70, $82 ; +8  3.75, their sum
                .byte   $00, $00, $00, $00 ; +12 0
                .byte   $FF, $FF, $7F, $FF ; +16 +max: 3.75 / 0
K_A             = 0
K_B             = 4
K_SUM           = 8
K_ZERO          = 12
K_MAX           = 16

        .segment "FARCODE"

; ap_call: (oscall.s's w_ap, by JSL) an operation of group $15: oc_fn's low byte (the gate has checked it), A and Y
; the caller's. Back by RTL with the handler's carry, A and X. A, X and Y 16 bits in and out.
ap_call:
        .a16
        .i16
        pha
        lda     oc_fn
        and     #$00FF
        asl     a
        tax
        pla
        jsr     (ap_tab,x)             ; (the table in this bank, the program bank's)
        rtl
ap_tab:         .word   .loword(ap_info), .loword(ap_open), .loword(ap_close)
        .assert AP_INFO = $1500 && AP_OPEN = $1501 && AP_CLOSE = $1502, error, "ap_tab: os.inc's group $15"

; AP_INFO: A/Y the caller's block, APB_LEN its room (2 at least): as much of APB_ as fits, APB_LEN the bytes filled.
; A 0.
ap_info:
        .a16
        .i16
        sta     dv_p
        tya
        and     #$00FF
        sta     dv_p + 2
        lda     [dv_p]
        cmp     #2
        bcs     :+
        lda     #E_BADARG
        sec
        rts
:       cmp     #APB_SIZE
        bcc     :+
        lda     #APB_SIZE
:       sta     f:ap_n
        sta     dv_q                   ; (dv_q: the count, for the copy's compare)
        ldx     #APB_SIZE - 2
        lda     #0
:       sta     f:ap_buf,x
        dex
        dex
        bpl     :-
        lda     f:ap_n
        sta     f:ap_buf + APB_LEN
        lda     #AP_HOSTMAJ | AP_HOSTMIN << 8
        sta     f:ap_buf + APB_HOST
        A8
        lda     f:OOAP_ID
        sta     f:ap_buf + APB_ID
        lda     f:ap_own
        sta     f:ap_buf + APB_OWNER
        beq     @card
        jsr     ap_pid
        cmp     f:ap_own
        bne     :+
        lda     #APF_HELD | APF_MINE
        bra     :++
:       lda     #APF_HELD
:       sta     f:ap_buf + APB_FLAGS
@card:  jsr     ap_ident
        bcs     @copy                  ; no OO-AP: the rest 0
        lda     f:OOAP_STATUS
        sta     f:ap_buf + APB_STATUS
        ldx     #3                     ; DP_FWVER and DP_FWBUILD, as APB_FWVER and APB_FWBUILD lay them out
:       lda     f:OOAP + DP_FWVER,x
        sta     f:ap_buf + APB_FWVER,x
        dex
        bpl     :-
        .assert DP_FWBUILD = DP_FWVER + 2 && APB_FWBUILD = APB_FWVER + 2, error, "ap_info: FWVER, FWBUILD"
        ldx     #7
:       lda     f:OOAP + DP_FEATURES,x
        sta     f:ap_buf + APB_FEATURES,x
        dex
        bpl     :-
        jsr     ap_fwok
        bcs     @copy                  ; firmware OODOS doesn't drive: no APF_CARD, no registers
        lda     f:ap_buf + APB_FLAGS
        ora     #APF_CARD
        sta     f:ap_buf + APB_FLAGS
        lda     #<OOAP
        sta     f:ap_buf + APB_REGS
        lda     #>OOAP
        sta     f:ap_buf + APB_REGS + 1
        lda     #^OOAP
        sta     f:ap_buf + APB_REGS + 2
@copy:  ldx     #0
:       lda     f:ap_buf,x
        txy
        sta     [dv_p],y
        inx
        cpx     dv_q
        bcc     :-
        A16
        lda     #0
        clc
        rts

; AP_OPEN: A the mode, APM_ROUND and APM_SINGLE (any other bit: E_BADARG). E_BUSY if a program holds the card, the
; caller too (before the card is touched); E_NODEV with no OO-AP or firmware OODOS doesn't drive; E_IO if it fails its
; check. Then the card the caller's, reset and cleared, CONTROL RUN and the mode: A (low) and X (high) its registers.
ap_open:
        .a16
        .i16
        bit     #.loword(~(APM_ROUND | APM_SINGLE))
        beq     :+
        lda     #E_BADARG
        sec
        rts
:       A8
        sta     f:ap_mode
        lda     f:ap_own
        beq     :+
        A16
        lda     #E_BUSY
        sec
        rts
:       .a8                            ; (A 8 bits on this path: ca65 follows the lines, not the branches)
        jsr     ap_ident
        bcs     @nodev
        jsr     ap_fwok
        bcs     @nodev
        jsr     ap_check
        bcs     @io
        jsr     ap_clear
        bcs     @io
        lda     f:ap_mode
        ora     #OOAP_CT_RUN
        sta     f:OOAP_CONTROL
        jsr     ap_pid
        sta     f:ap_own
        A16
        lda     #.loword(OOAP)
        ldx     #^OOAP
        clc
        rts
@nodev: A16
        lda     #E_NODEV
        sec
        rts
@io:    .a8
        lda     #OOAP_CONTROL_INIT     ; (the card as a close leaves it, so far as it answers)
        sta     f:OOAP_CONTROL
        A16
        lda     #E_IO
        sec
        rts

; AP_CLOSE: A reserved, 0 (else E_BADARG). E_NOTFOUND if no program holds the card, E_BUSY if another does. The card
; reset and cleared, CONTROL $02. A 0.
ap_close:
        .a16
        .i16
        cmp     #0
        beq     :+
        lda     #E_BADARG
        sec
        rts
:       A8
        lda     f:ap_own
        bne     :+
        A16
        lda     #E_NOTFOUND
        sec
        rts
:       .a8
        jsr     ap_pid
        cmp     f:ap_own
        beq     :+
        A16
        lda     #E_BUSY
        sec
        rts
:       .a8
        jsr     ap_release
        A16
        lda     #0
        clc
        rts

; ap_end: (dev.s's dev_end, by JSL) A (8 bits) the ID of a program that has ended: the card given back, reset and
; cleared, if it held it. A, X and Y changed.
ap_end:
        .a8
        .i16
        cmp     f:ap_own
        bne     :+
        jsr     ap_release
:       rtl

; --- the card -----------------------------------------------------------------------------------------------------
; Each: A 8 bits, X and Y 16 in and out.

; ap_release: the card reset and cleared (ap_clear: a card that stops answering is given back all the same), and
; no one's.
ap_release:
        .a8
        .i16
        jsr     ap_clear
        lda     #OOAP_CONTROL_INIT
        sta     f:OOAP_CONTROL
        lda     #0
        sta     f:ap_own
        rts

; ap_pid: A the caller's process ID (the running process's, as dev.s's dv_id reads it). X and Y kept.
ap_pid:
        .a8
        .i16
        phx
        ldx     K_CUR
        lda     a:PR_ID,x
        plx
        rts

; ap_ident: carry clear if module 5 holds an OO-AP: its ID byte the OO-AP's at revision 1 or later (driven as 1),
; DP_MAGIC "DP", DP_CLASS_MATH, DP_VENDOR_OO, DP_DEVICE the ID byte (OOAP_DEVICE's form). A changed.
ap_ident:
        .a8
        .i16
        lda     f:OOAP_ID
        CARD_AT_LEAST OOAP_ID_V1
        bcs     @no
        lda     f:OOAP + DP_MAGIC
        cmp     #<DP_MAGIC_V
        bne     @no
        lda     f:OOAP + DP_MAGIC + 1
        cmp     #>DP_MAGIC_V
        bne     @no
        lda     f:OOAP + DP_CLASS
        cmp     #DP_CLASS_MATH
        bne     @no
        lda     f:OOAP + DP_VENDOR
        cmp     #<DP_VENDOR_OO
        bne     @no
        lda     f:OOAP + DP_VENDOR + 1
        cmp     #>DP_VENDOR_OO
        bne     @no
        lda     f:OOAP + DP_DEVICE + 1
        bne     @no
        lda     f:OOAP + DP_DEVICE
        cmp     f:OOAP_ID
        bne     @no
        .assert OOAP_DEVICE = OOAP_ID_V1, error, "ap_ident: DP_DEVICE is the ID byte"
        clc
        rts
@no:    sec
        rts

; ap_fwok: carry clear if the card's firmware is one OODOS drives: DP_FWVER's major AP_HOSTMAJ, its minor at least
; AP_HOSTMIN. A changed.
ap_fwok:
        .a8
        .i16
        lda     f:OOAP + DP_FWVER
        cmp     #AP_HOSTMAJ
        bne     @no
        lda     f:OOAP + DP_FWVER + 1
        cmp     #AP_HOSTMIN            ; (carry set: at least)
        bcc     @no
        clc
        rts
@no:    sec
        rts

; ap_check: carry clear if the card passes AP_OPEN's check: READY, UCODE and not HALTED, OPBUF's bytes as written,
; and the known answers. The scalar unit reset first, so a command left running is gone; R0 and OPBUF changed (the
; caller zeroes them after). A and X changed.
ap_check:
        .a8
        .i16
        ldx     #AP_READY
:       lda     f:OOAP + DP_STATUS
        and     #DP_ST_READY
        bne     :+
        dex
        bne     :-
        bra     @bad                   ; (READY never came)
:       lda     f:OOAP_STATUS
        and     #OOAP_ST_UCODE | OOAP_ST_HALTED
        cmp     #OOAP_ST_UCODE
        bne     @bad
        lda     #OOAP_CT_RESET | OOAP_CT_RUN ; reset: MBF, SINGLE off
        sta     f:OOAP_CONTROL
        lda     #$55                   ; OPBUF holds what is written: each bit both ways
        jsr     ap_obuf
        bcs     @bad
        lda     #$AA
        jsr     ap_obuf
        bcs     @bad
        lda     #OOAP_FMT_MBF32
        sta     f:OOAP_FMT
        lda     #0
        sta     f:OOAP_REGSEL          ; R0, from OPBUF
        ldx     #K_A                   ; R0 = 1.5
        jsr     ap_put
        lda     #OOAP_C_FLD
        jsr     ap_cmd
        bcs     @bad
        ldx     #K_B                   ; R0 += 2.25
        jsr     ap_put
        lda     #OOAP_C_FADD
        jsr     ap_cmd
        bcs     @bad
        lda     f:OOAP_ERRCODE
        bne     @bad
        lda     #OOAP_C_FST
        jsr     ap_cmd
        bcs     @bad
        ldx     #K_SUM                 ; 3.75
        jsr     ap_same
        bcs     @bad
        ldx     #K_ZERO                ; R0 /= 0: DZ, and +max
        jsr     ap_put
        lda     #OOAP_C_FDIV
        jsr     ap_cmd
        bcs     @bad
        lda     f:OOAP_ERRCODE
        and     #OOAP_EC_DZ
        beq     @bad
        lda     #OOAP_C_FST
        jsr     ap_cmd
        bcs     @bad
        ldx     #K_MAX
        jsr     ap_same
        bcs     @bad
        clc
        rts
@bad:   sec
        rts

; ap_obuf: OPBUF's 8 bytes written with A and read back: carry set if one differs. X changed.
ap_obuf:
        .a8
        .i16
        ldx     #7
:       sta     f:OOAP_OPBUF,x
        dex
        bpl     :-
        ldx     #7
:       cmp     f:OOAP_OPBUF,x
        bne     @bad
        dex
        bpl     :-
        clc
        rts
@bad:   sec
        rts

; ap_put: OPBUF's first 4 bytes from ap_k + X. A changed.
ap_put:
        .a8
        .i16
        lda     f:ap_k,x
        sta     f:OOAP_OPBUF
        lda     f:ap_k + 1,x
        sta     f:OOAP_OPBUF + 1
        lda     f:ap_k + 2,x
        sta     f:OOAP_OPBUF + 2
        lda     f:ap_k + 3,x
        sta     f:OOAP_OPBUF + 3
        rts

; ap_same: carry clear if OPBUF's first 4 bytes are ap_k + X's. A changed.
ap_same:
        .a8
        .i16
        lda     f:ap_k,x
        cmp     f:OOAP_OPBUF
        bne     @bad
        lda     f:ap_k + 1,x
        cmp     f:OOAP_OPBUF + 1
        bne     @bad
        lda     f:ap_k + 2,x
        cmp     f:OOAP_OPBUF + 2
        bne     @bad
        lda     f:ap_k + 3,x
        cmp     f:OOAP_OPBUF + 3
        bne     @bad
        clc
        rts
@bad:   sec
        rts

; ap_cmd: the scalar command in A run: BUSY waited clear before (AP_BUSY polls), the command written, and BUSY waited
; clear after it. Carry set if it never cleared. A and X changed.
ap_cmd:
        .a8
        .i16
        pha
        jsr     ap_idle
        pla
        bcs     :+
        sta     f:OOAP_CMD
        jmp     ap_idle
:       rts

; ap_idle: carry clear once STATUS's BUSY is clear, within AP_BUSY polls; else carry set. A and X changed.
ap_idle:
        .a8
        .i16
        ldx     #AP_BUSY
:       lda     f:OOAP_STATUS
        bpl     @ok                    ; (BUSY: bit 7)
        dex
        bne     :-
        sec
        rts
@ok:    clc
        rts
        .assert OOAP_ST_BUSY = $80, error, "ap_idle: BUSY is bit 7"

; ap_clear: the scalar unit reset, and R0-R7, OPBUF and TEXT zeroed (each R by FLD of OPBUF's zeros); FMT and REGSEL
; 0; CONTROL RUN, MBF, SINGLE off, so the caller sets the mode. Carry set if a command's BUSY never cleared (the rest
; is still done, so far as the card answers). A, X and Y changed.
ap_clear:
        .a8
        .i16
        lda     #OOAP_CT_RESET | OOAP_CT_RUN
        sta     f:OOAP_CONTROL
        lda     #0
        ldx     #7
:       sta     f:OOAP_OPBUF,x
        dex
        bpl     :-
        ldx     #OOAP_TEXT_SIZE - 1
:       sta     f:OOAP_TEXT,x
        dex
        bpl     :-
        sta     f:OOAP_FMT             ; (MBF40: zeros are 0 in every format)
        .assert OOAP_FMT_MBF40 = 0, error, "ap_clear: FMT 0"
        sta     f:ap_bad
        ldy     #0                     ; Y: REGSEL, R0 to R7 its destination nibble, $00 to $70
@r:     tya
        sta     f:OOAP_REGSEL
        lda     #OOAP_C_FLD
        jsr     ap_cmd
        bcc     :+
        lda     #$80
        sta     f:ap_bad
:       A16
        tya
        clc
        adc     #$10
        tay
        A8
        cpy     #$80
        bcc     @r
        lda     #OOAP_CT_RESET | OOAP_CT_RUN ; DONE, ERR, IRQ and ERRCODE cleared again
        sta     f:OOAP_CONTROL
        lda     #0
        sta     f:OOAP_REGSEL
        lda     f:ap_bad
        asl     a                      ; carry set: a command didn't finish
        rts
