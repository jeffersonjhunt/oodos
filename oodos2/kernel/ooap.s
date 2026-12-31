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
; data bank (1), so the kernel's variables in bank 1 are absolute and its own in bank 2 long (f:). The caller's ID is
; read from its record as dev.s's dv_id reads it.
;
; (2.18, interface 2: oodos issue 272, the design pass of ooap issue 46, its section 4) The jobs and the direct mode,
; for the holder alone: AP_ALLOC to AP_DIRECT. OODOS keeps the protocol's side of the card, its command ring, its
; event ring and its registers from +$080: it writes every command's header, so a program never sends a firmware
; command, and it names the card's handles (1-AP_HANDLES, a bitmap of the holder's, ap_hm). Vector memory moves by
; DMA channel 4, in demand mode, as video.s's VID_WRITE moves a rectangle (a piece of 64 KB at most at a time, each
; piece's terminal count slept for: dp.s's dm_wait), and from a file by fload.s's fl_feed, as VID_FLOAD does. A batch
; of jobs goes into the command ring at once, every record but the last QUIET (the card replies only to a failure)
; and the last FENCE (after every one before it), each tagged AP_JTAG + its index; a waited one is waited for, a
; NOWAIT one left running for the holder to poll. OODOS reads its own events here (ap_take), by polling, with no
; interrupt (the card's interrupt is never turned on); a wait gives the CPU up when the switch flag is set
; (sched.s's k_giveup), so a long job doesn't hold the machine. AP_DIRECT gives the holder the card's direct
; registers ($30-$3F, $60-$7A: the host contract's "The direct mode"), as AP_OPEN gives it the scalar unit.
;   Each call is under the OO-AP's lock (oscall.s's w_ap: ap_lk), so a program's threads take turns at the ring and
; at this file's variables, which are one set; a call may sleep (its DMA, its file's reads), and what it keeps of
; the caller's block across a sleep it puts back (ap_rebp). Any call but AP_JOB's and AP_BATCH's settles a batch
; still running first (ap_settle: waited for and its read done), keeping its results for the poll.
;   AP_CLOSE, and the holder's end (ap_end, under the lock: oscall.s's w_apend), do what the host contract's reset
; table says of AP_CLOSE, and what stage 1 said of the end, in this order: DMA channel 4 stopped; DP_CTRL's RESET
; (the rings emptied, a transfer abandoned, a direct run stopped); the direct mode's BUSY waited clear; PROG_FREE of
; every program with CLEAR (the vector registers 0 and the direct mode reset); FREEALL (every handle); UCLOAD EMPTY
; (the overlay bank emptied); then the scalar unit, as before. So the next holder sees nothing of the last one's.

        .include "kernel.inc"
        .macpack longbranch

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
AP_HOSTMIN      = 4

AP_READY        = $FFFF                ; READY's polls at the open, at most (each about 20 cycles: 0.13 s at 10 MHz)
AP_BUSY         = 4096                 ; a command's BUSY polls, at most (the card's longest, FTOA, is under 500)

; (2.18) The class's commands and the direct mode's status that backplane.inc doesn't have (its OOAP_JOB, OOAP_UCLOAD
; and OOAP_J_LEN it has), with ooap.inc's names and values (tools/ooap_names.py).
OOAP_PROG_DEF   = $21                  ; define a direct-mode program
OOAP_PROG_FREE  = $22                  ; free one, or all
OOAP_PF_LEN     = 2                    ; PROG_FREE's LEN
OOAP_PF_CLEAR   = $01                  ; PROG_FREE's +1: clear the vector registers and reset the direct mode
OOAP_U_LEN      = 8                    ; UCLOAD's LEN
OOAP_U_OVERLAY  = 1                    ; UCLOAD's +0: the overlay bank
OOAP_U_EMPTY    = $01                  ; UCLOAD's +1: empty it, no transfer
OOAP_UX_REASON  = 4                    ; UCLOAD's XFERDONE: the reason, after the bytes moved
OOAP_DSTAT      = OOAP + $6D           ; the direct mode's status: BUSY bit 7
OOAP_DS_BUSY    = $80
        .assert AP_JOBLEN = OOAP_J_LEN, error, "os.inc's AP_JOBLEN: the card's JOB"
AP_JTAG         = $10                  ; a batch's jobs' tags: AP_JTAG + the record's index (DP_TAG, 1, the rest's)
AP_DMOD         = 5                    ; DMA_CARD's module for channel 4: the OO-AP's
AP_SECS         = 10                   ; a waited batch's seconds, at most (then E_IO)
AP_CSECS        = 2                    ; a command's REPLY's, or a transfer's XFERDONE's

        .segment "FARBSS": far
ap_own:         .res    1              ; the holder's process ID, 0 none (dev.s's owner byte, in bank 2)
ap_mode:        .res    1              ; AP_OPEN's mode, while it checks the card
ap_bad:         .res    1              ; ap_clear: bit 7, a command that didn't finish
ap_n:           .res    2              ; AP_INFO: the bytes to fill
ap_buf:         .res    APB_SIZE       ;   and what it fills them from
; (2.18) the jobs and the direct mode
ap_hm:          .res    32             ; the holder's handles: bit n & 7 of byte n / 8 set, handle n named
ap_bp:          .res    3              ; the caller's block (dv_p), put back after a sleep (ap_rebp)
ap_xb:          .res    APX_SIZE       ; a transfer, as an APX_ block: its handle, the caller's memory, the offset and
ap_xh           = ap_xb + APX_HANDLE   ;   the length (ap_dma moves the memory and the length on, piece by piece)
ap_xa           = ap_xb + APX_BUF
ap_xo           = ap_xb + APX_OFFSET
ap_xl           = ap_xb + APX_LENGTH
ap_xn:          .res    2              ;   this piece's bytes (0: 64 KB)
ap_xm:          .res    1              ;   DMA_DEMAND_OUT or DMA_DEMAND_IN
ap_xop:         .res    1              ;   DP_MEM_WRITE or DP_MEM_READ
ap_end4:        .res    4              ; ap_mem: the memory's last byte
ap_wk:          .res    1              ; a wait: the event's kind (DP_TAG's)
ap_ws:          .res    1              ;   its status (DP_TIMEOUT: none came)
ap_wr:          .res    1              ;   its +4 after the header (UCLOAD's XFERDONE's reason)
ap_wm:          .res    4              ;   its first 4 bytes after the header (a REPLY's results, the bytes moved)
ap_wq:          .res    1              ;   bit 7: it came
ap_jl:          .res    1              ;   bit 7: a batch's last REPLY came (ap_wq + 1)
        .assert ap_jl = ap_wq + 1, error, "ap_wait: its flags"
ap_t0:          .res    2              ; ap_wait: the start of its second (k_ms_read's)
ap_sec:         .res    1              ;   the seconds left
ap_ny:          .res    1              ;   bit 7: never give the CPU up (ap_release's)
ap_pend:        .res    1              ; a batch: 0 none; $80 sent, still running; $40 done, its results kept for a poll
ap_jn:          .res    1              ;   its records
ap_ji:          .res    1              ;   the one sent, or replying
ap_res:         .res    8              ;   its results, as APJ_STATUS to APJ_INDEX hold them
ap_rerr:        .res    2              ;   the error for its poll (a read after it refused, no reply), 0 none
ap_ob:          .res    APX_SIZE       ;   its read after the jobs (APQ_OUT), APX_LEN 0 none
ap_fl:          .res    2              ; AP_JOB's and AP_BATCH's flags (APJF_)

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
; the caller's. Back by RTL with the handler's carry, A and X. A, X and Y 16 bits in and out. (2.18) AP_ALLOC on are
; the holder's alone: E_NOTFOUND if no one holds the card, E_BUSY if another program does; and all but AP_JOB and
; AP_BATCH settle a batch still running first.
ap_call:
        .a16
        .i16
        pha
        lda     oc_fn
        and     #$00FF
        cmp     #AP_ALLOC & $FF
        bcc     @go
        phy
        jsr     ap_who
        bcs     @no
        lda     oc_fn
        and     #$00FF
        cmp     #AP_JOB & $FF
        beq     :+
        cmp     #AP_BATCH & $FF
        beq     :+
        jsr     ap_settle
:       ply
@go:    lda     oc_fn
        and     #$00FF
        asl     a
        tax
        pla
        jsr     (ap_tab,x)             ; (the table in this bank, the program bank's)
        rtl
@no:    ply                            ; (A the error: the caller's A dropped)
        plx
        rtl
ap_tab:         .word   .loword(ap_info), .loword(ap_open), .loword(ap_close)
                .word   .loword(ap_alloc), .loword(ap_free), .loword(ap_write), .loword(ap_read)
                .word   .loword(ap_ucload), .loword(ap_ucfload), .loword(ap_job), .loword(ap_batch)
                .word   .loword(ap_fload), .loword(ap_prog), .loword(ap_direct)
        .assert AP_INFO = $1500 && AP_OPEN = $1501 && AP_CLOSE = $1502, error, "ap_tab: os.inc's group $15"
        .assert AP_ALLOC = $1503 && AP_FREE = $1504 && AP_WRITE = $1505 && AP_READ = $1506, error, "ap_tab"
        .assert AP_UCLOAD = $1507 && AP_UCFLOAD = $1508 && AP_JOB = $1509 && AP_BATCH = $150A, error, "ap_tab"
        .assert AP_FLOAD = $150B && AP_PROG = $150C && AP_DIRECT = $150D, error, "ap_tab"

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
; reset and cleared, CONTROL $02 (2.18: and its protocol's side, its handles, its overlay and its direct mode, as
; ap_release says). A 0.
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
; no one's. (2.18) First its protocol's side, its memory, its overlay and its direct mode, in the reset table's order
; (the file's head), each command's failure passed over so the rest is still done; and no batch left for a poll.
ap_release:
        .a8
        .i16
        lda     #$80                   ; (no wait here gives the CPU up: a program's end)
        sta     f:ap_ny
        lda     #DMA_CH4               ; a transfer's DMA stopped
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        lda     #DP_CTRL_RESET         ; the rings emptied, a transfer abandoned, a direct run stopped
        sta     f:OOAP + DP_CTRL
        ldx     #AP_READY
:       lda     f:OOAP + DP_STATUS
        and     #DP_ST_READY
        bne     :+
        dex
        bne     :-
:       ldx     #AP_BUSY               ; the direct mode idle
:       lda     f:OOAP_DSTAT
        bpl     :+
        dex
        bne     :-
        .assert OOAP_DS_BUSY = $80, error, "ap_release: DSTAT's BUSY is bit 7"
:       lda     #OOAP_PROG_FREE        ; every program freed, the vector registers 0, the direct mode reset
        ldx     #OOAP_PF_LEN
        jsr     ap_hdr
        stz     dp_cmd + DP_CR_ARGS    ; +0 0: all
        lda     #OOAP_PF_CLEAR
        sta     dp_cmd + DP_CR_ARGS + 1
        jsr     ap_do
        lda     #DP_FREEALL            ; every handle
        ldx     #0
        jsr     ap_hdr
        jsr     ap_do
        jsr     ap_empty               ; the overlay bank emptied
        A8
        ldx     #30
        lda     #0
:       sta     f:ap_hm,x              ; no handles, no batch
        sta     f:ap_hm + 1,x
        dex
        dex
        bpl     :-
        sta     f:ap_pend
        sta     f:ap_ny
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

; --- (2.18, oodos issue 272) the jobs and the direct mode: the calls ------------------------------------------------
; Each: A16 XY16 in and out, A/Y the caller's block (or A its argument); the caller the holder (ap_call has checked).
; Carry clear, A as the call says; carry set, A the error. A, X and Y changed.

; AP_ALLOC: APA_BYTES of vector memory, zeroed (MEM_ALLOC with CLEAR), under the lowest name free; APA_BYTES the
; bytes given. A the handle. E_FULL with AP_HANDLES named; the card's refusal mapped (ap_cerr: E_NOMEM, E_BADARG).
ap_alloc:
        .a16
        .i16
        ldx     #APA_SIZE
        jsr     ap_blk
        bcs     @ret
        ldy     #APA_FLAGS
        lda     [dv_p],y
        jne     ap_ebad
        ldx     #1                     ; the lowest name free
:       phx
        jsr     ap_bit
        and     f:ap_hm,x
        plx
        A16
        and     #$00FF
        beq     :+
        inx
        cpx     #AP_HANDLES + 1
        bcc     :-
        lda     #E_FULL
        sec
@ret:   rts
:       txa
        sta     f:ap_xh
        A8
        lda     #DP_MEM_ALLOC          ; +0-1 the handle, +2-5 the size, +6 CLEAR, +7 0
        ldx     #8
        jsr     ap_hdr
        A16
        lda     f:ap_xh
        sta     dp_cmd + DP_CR_ARGS
        ldy     #APA_BYTES
        lda     [dv_p],y
        sta     dp_cmd + DP_CR_ARGS + 2
        iny
        iny
        lda     [dv_p],y
        sta     dp_cmd + DP_CR_ARGS + 4
        lda     #DP_MA_CLEAR
        sta     dp_cmd + DP_CR_ARGS + 6
        A8
        jsr     ap_do
        bcc     :+
        jmp     ap_cerr
:       A16
        ldy     #APA_BYTES             ; the bytes given (the REPLY's +0-3)
        lda     f:ap_wm
        sta     [dv_p],y
        iny
        iny
        lda     f:ap_wm + 2
        sta     [dv_p],y
        lda     f:ap_xh
        tax
        jsr     ap_bit
        ora     f:ap_hm,x
        sta     f:ap_hm,x
        A16
        lda     f:ap_xh
        clc
        rts

; ap_ebad: carry set, A E_BADARG (16 bits).
ap_ebad:
        A16
        lda     #E_BADARG
        sec
        rts

; AP_FREE: A a handle of the holder's, freed (MEM_FREE). E_BADARG if it isn't one; E_BUSY if a program of the direct
; mode names it (the card's refusal: free the program first). A 0.
ap_free:
        .a16
        .i16
        sta     f:ap_xh
        jsr     ap_mine
        bcs     @ret
        A8
        lda     #DP_MEM_FREE
        ldx     #2
        jsr     ap_hdr
        A16
        lda     f:ap_xh
        sta     dp_cmd + DP_CR_ARGS
        A8
        jsr     ap_do
        bcc     :+
        jmp     ap_cerr
:       A16
        lda     f:ap_xh
        tax
        jsr     ap_bit
        .a8
        eor     #$FF
        and     f:ap_hm,x
        sta     f:ap_hm,x
        A16
        lda     #0
        clc
@ret:   rts

; AP_WRITE, AP_READ: the APX_ block's bytes moved between the caller's memory and its handle, by DMA (ap_xfer). A 0.
ap_write:
        .a16
        .i16
        ldx     #DP_MEM_WRITE
        bra     :+
ap_read:
        .a16
        .i16
        ldx     #DP_MEM_READ
:       phx
        ldx     #APX_SIZE
        jsr     ap_blk
        plx
        bcs     @ret
        A8
        txa
        sta     f:ap_xop
        A16
        lda     dv_p
        sta     dv_q
        lda     dv_p + 2
        sta     dv_q + 2
        jsr     ap_ldx
        jsr     ap_xfer
        bcs     @ret
        lda     #0
@ret:   rts

; AP_UCLOAD: the .MC file at APU_DATA, APU_LENGTH bytes of the caller's memory, into the overlay bank by UCLOAD and
; DMA; with APU_EMPTY, the bank emptied. AP_UCFLOAD: the same from the file APU_DATA names, from its position,
; APU_LENGTH bytes (0: to its end), by fload.s's fl_feed. APU_STATUS and APU_REASON the card's (UCLOAD's REPLY's
; status, or its XFERDONE's status and reason, passed on as they are), APU_LENGTH the bytes the transfer moved. A 0;
; a refusal is E_BADARG (ap_cerr), the card's status and reason in the block.
ap_ucload:
        .a16
        .i16
        ldx     #APU_SIZE
        jsr     ap_blk
        bcs     @ret
        jsr     ap_ucst
        ldy     #APU_FLAGS
        lda     [dv_p],y
        beq     @file
        cmp     #APU_EMPTY
        beq     :+
        jmp     ap_ebad
:       A8
        jsr     ap_empty
        jmp     ap_ucend
        .a16
@file:  ldy     #APU_DATA              ; the memory: its address and length
        lda     [dv_p],y
        sta     f:ap_xa
        iny
        iny
        lda     [dv_p],y
        and     #$00FF
        sta     f:ap_xa + 2
        ldy     #APU_LENGTH
        lda     [dv_p],y
        sta     f:ap_xl
        iny
        iny
        lda     [dv_p],y
        sta     f:ap_xl + 2
        jsr     ap_mem
        bcs     @ret
        lda     f:ap_xl + 2
        tax
        lda     f:ap_xl
        jsr     ap_ucmd
        jcs     ap_ucend
        A8
        lda     #DMA_DEMAND_OUT
        sta     f:ap_xm
        jsr     ap_dma
        jmp     ap_ucend
@ret:   rts

ap_ucfload:
        .a16
        .i16
        ldx     #APU_SIZE
        jsr     ap_blk
        bcs     @ret
        jsr     ap_ucst
        ldy     #APU_FLAGS
        lda     [dv_p],y
        beq     :+
        jmp     ap_ebad
:       ldy     #APU_DATA
        lda     [dv_p],y
        sta     fl_fh
        ldy     #APU_LENGTH
        jsr     ap_flen
        bcs     @ret
        lda     fl_left
        ldx     fl_left + 2
        jsr     ap_ucmd
        bcs     ap_ucend
        jsr     ap_feed
        bra     ap_ucend
@ret:   rts

; ap_ucst: the block's APU_STATUS and APU_REASON 0, to begin with, and what ap_ucend gives for them and APU_LENGTH
; (after its length is read: 0 until a transfer has ended). A and Y changed.
ap_ucst:
        .a16
        lda     #0
        sta     f:ap_ws
        sta     f:ap_wm
        sta     f:ap_wm + 2
        ldy     #APU_STATUS
        sta     [dv_p],y
        rts
        .assert APU_REASON = APU_STATUS + 1 && ap_wr = ap_ws + 1, error, "ap_ucst: the status and reason, a word"

; ap_ucmd: UCLOAD of the overlay bank, A/X (16 bits each) its length, sent and its REPLY waited for. Carry clear: the
; transfer open; carry set: A the error, ap_ws the status (ap_wr 0). A16 in and out.
ap_ucmd:
        .a16
        .i16
        sta     dp_cmd + DP_CR_ARGS + 4
        stx     dp_cmd + DP_CR_ARGS + 6
        A8
        lda     #OOAP_UCLOAD
        ldx     #OOAP_U_LEN
        jsr     ap_hdr
        A16
        lda     #OOAP_U_OVERLAY        ; +0 the bank, +1 no flags, +2-3 0
        sta     dp_cmd + DP_CR_ARGS
        stz     dp_cmd + DP_CR_ARGS + 2
        A8
        jsr     ap_do
        bcc     :+
        lda     #0
        sta     f:ap_wr
        lda     f:ap_ws
        jmp     ap_cerr
:       A16
        clc
        rts

; ap_ucend: an overlay's load ended (carry and A as it ended): the caller's block put back (a load may have slept),
; and ap_ws, ap_wr and ap_wm into its APU_STATUS, APU_REASON and APU_LENGTH. Carry and A kept.
ap_ucend:
        .a16
        .i16
        jsr     ap_rebp
        php
        pha
        lda     f:ap_ws                ; (with ap_wr)
        ldy     #APU_STATUS
        sta     [dv_p],y
        lda     f:ap_wm
        ldy     #APU_LENGTH
        sta     [dv_p],y
        lda     f:ap_wm + 2
        iny
        iny
        sta     [dv_p],y
        pla
        plp
        bcs     :+
        lda     #0
:       rts

; ap_empty: (A8) UCLOAD with EMPTY: the overlay bank emptied. Carry set if the card refused it: A the error, ap_ws
; its status. A16 out.
ap_empty:
        .a8
        .i16
        lda     #OOAP_UCLOAD
        ldx     #OOAP_U_LEN
        jsr     ap_hdr
        A16
        lda     #OOAP_U_OVERLAY | OOAP_U_EMPTY << 8 ; +0 the bank, +1 EMPTY, +2-7 0
        sta     dp_cmd + DP_CR_ARGS
        stz     dp_cmd + DP_CR_ARGS + 2
        stz     dp_cmd + DP_CR_ARGS + 4
        stz     dp_cmd + DP_CR_ARGS + 6
        A8
        jsr     ap_do
        bcc     :+
        jmp     ap_cerr
:       A16
        rts

; AP_FLOAD: APL_LENGTH bytes (0: to its end) of the file APL_FILE, from its position, into the handle APL_HANDLE at
; APL_OFFSET, by MEM_WRITE and fload.s's fl_feed. APL_LENGTH the bytes moved. A 0.
ap_fload:
        .a16
        .i16
        ldx     #APL_SIZE
        jsr     ap_blk
        bcs     @ret
        ldy     #APL_FLAGS
        lda     [dv_p],y
        beq     :+
        jmp     ap_ebad
:       ldy     #APL_HANDLE
        lda     [dv_p],y
        sta     f:ap_xh
        jsr     ap_mine
        bcs     @ret
        ldy     #APL_FILE
        lda     [dv_p],y
        sta     fl_fh
        ldy     #APL_LENGTH
        jsr     ap_flen
        bcs     @ret
        ldy     #APL_OFFSET
        lda     [dv_p],y
        sta     f:ap_xo
        iny
        iny
        lda     [dv_p],y
        sta     f:ap_xo + 2
        lda     fl_left
        sta     f:ap_xl
        lda     fl_left + 2
        sta     f:ap_xl + 2
        lda     #DP_MEM_WRITE
        sta     f:ap_xop
        jsr     ap_mcmd
        bcs     @ret
        jsr     ap_feed
        jsr     ap_rebp
        bcs     @ret
        lda     f:ap_wm                ; the bytes moved (XFERDONE's +0-3)
        ldy     #APL_LENGTH
        sta     [dv_p],y
        lda     f:ap_wm + 2
        iny
        iny
        sta     [dv_p],y
        lda     #0
        clc
@ret:   rts

; ap_flen: fl_fh set; the caller's length at its block's Y into fl_left, and fload.s's fl_length (its checks: the
; file the caller's, the bytes there). Carry set: A the error. The caller's block put back. A, X and Y changed.
ap_flen:
        .a16
        .i16
        lda     [dv_p],y
        sta     fl_left
        iny
        iny
        lda     [dv_p],y
        sta     fl_left + 2
        jsl     ap_fll
        jmp     ap_rebp

; ap_feed: the transfer open on the card fed from the file (fload.s's fl_feed: fl_fh, fl_left) by DMA channel 4,
; then its XFERDONE waited for (ap_ws, ap_wr, ap_wm). Carry set: A the error. A16 in and out; A, X and Y changed.
ap_feed:
        .a16
        .i16
        lda     #DMA_B4
        sta     fl_reg
        A8
        lda     #DMA_CH4
        sta     fl_ch
        jsr     ap_card
        sta     fl_card
        lda     #<OOAP                 ; dp.s's card in use: the OO-AP's, polled (dp_wq 0: no handler)
        sta     dpb
        lda     #>OOAP
        sta     dpb + 1
        lda     #^OOAP
        sta     dpb + 2
        stz     dp_wq
        A16
        jsl     ap_flf
        bcs     @ret
        A8
        lda     #DP_EV_XFERDONE
        jsr     ap_wev
        bcc     :+
        jmp     ap_cerr
:       A16
        clc
@ret:   rts

; ap_card: (A8) DMA_CARD's value for the OO-AP: its module, and DMA_WIDE if DP_DATA takes words. A changed.
ap_card:
        .a8
        lda     f:OOAP + DP_FEATURES
        and     #DP_F_WIDE
        beq     :+
        lda     #DMA_WIDE
:       ora     #AP_DMOD
        rts

; AP_JOB: the JOB record at APJ_REC run (its handles the card's, as the holder named them), waited for, or with
; APJF_NOWAIT left running; with APJF_POLL, nothing sent: a batch's results if it is done. APJ_STATUS, APJ_DONE,
; APJ_FIRST and APJ_INDEX its REPLY's (ap_fill). A 0; with APJF_NOWAIT 0, the results to come; with APJF_POLL 1 while
; the batch still runs, E_NOJOB if there is none.
ap_job:
        .a16
        .i16
        ldx     #APJ_SIZE
        jsr     ap_blk
        bcs     @ret
        jsr     ap_flags
        bcs     @ret
        lda     dv_p                   ; the record: in the block
        clc
        adc     #APJ_REC
        sta     dv_q
        lda     dv_p + 2
        adc     #0
        sta     dv_q + 2
        lda     #0
        sta     f:ap_ob + APX_LEN      ; no read after
        A8
        lda     #1
        sta     f:ap_jn
        A16
        jmp     ap_go
@ret:   rts

; AP_BATCH: APQ_N records (1-AP_BATCH_MAX) at APQ_RECS, with APQ_IN's write before them and APQ_OUT's read after
; (each an APX_ block, APX_LEN 0 none), as AP_JOB, in order. The write is done before the records are sent, the read
; after the last has replied. A as AP_JOB's; a write or read refused, its error (as AP_WRITE's, AP_READ's).
ap_batch:
        .a16
        .i16
        ldx     #APQ_SIZE
        jsr     ap_blk
        jcs     @ret
        jsr     ap_flags
        jcs     @ret
        ldy     #APQ_N
        lda     [dv_p],y
        jeq     @bad
        cmp     #AP_BATCH_MAX + 1
        jcs     @bad
        A8
        sta     f:ap_jn
        A16
        ldy     #APQ_RES
        lda     [dv_p],y
        bne     @bad
        ldy     #APQ_OUT + APX_LEN     ; the read after: kept (in bank 2) for the batch's end
        lda     [dv_p],y
        beq     :+
        cmp     #APX_SIZE
        bne     @bad
:       ldy     #APX_SIZE - 2
:       phy
        tya
        clc
        adc     #APQ_OUT
        tay
        lda     [dv_p],y
        ply
        tyx
        sta     f:ap_ob,x
        dey
        dey
        bpl     :-
        ldy     #APQ_IN + APX_LEN      ; the write before
        lda     [dv_p],y
        beq     @recs
        cmp     #APX_SIZE
        bne     @bad
        lda     dv_p
        clc
        adc     #APQ_IN
        sta     dv_q
        lda     dv_p + 2
        adc     #0
        sta     dv_q + 2
        jsr     ap_ldx
        lda     #DP_MEM_WRITE
        sta     f:ap_xop
        jsr     ap_xfer
        jsr     ap_rebp
        bcs     @ret
@recs:  ldy     #APQ_RECS              ; the records: the caller's memory
        lda     [dv_p],y
        sta     f:ap_xa
        sta     dv_q
        iny
        iny
        lda     [dv_p],y
        and     #$00FF
        sta     f:ap_xa + 2
        sta     dv_q + 2
        lda     f:ap_jn                ; (the low byte n, the high byte the next variable's: masked)
        and     #$00FF
        jsr     ap_xl44
        jsr     ap_mem
        bcs     @ret
        jmp     ap_go
@bad:   jmp     ap_ebad
@ret:   rts

; ap_xl44: ap_xl = A (16 bits) times AP_JOBLEN. A and X changed.
ap_xl44:
        .a16
        .i16
        sta     f:ap_xl
        asl     a                      ; 44 = 32 + 8 + 4
        asl     a
        pha                            ; 4n
        asl     a
        pha                            ; 8n
        asl     a
        asl     a                      ; 32n
        clc
        adc     1,s
        clc
        adc     3,s
        sta     f:ap_xl
        pla
        pla
        lda     #0
        sta     f:ap_xl + 2
        rts
        .assert AP_JOBLEN = 44, error, "ap_xl44: 44 bytes a record"

; ap_flags: the block's APJ_FLAGS (AP_JOB's and AP_BATCH's): with APJF_POLL, the poll done here, the caller's return
; skipped (back to ap_call with its result); otherwise APJF_NOWAIT alone at most (else E_BADARG), a batch still
; running settled, and no batch's results kept. Carry set: A the error. A16; A, X and Y changed.
ap_flags:
        .a16
        .i16
        ldy     #APJ_FLAGS
        lda     [dv_p],y
        sta     f:ap_fl
        bit     #APJF_POLL
        bne     @poll
        and     #.loword(~APJF_NOWAIT)
        beq     :+
        jmp     ap_ebad
:       jsr     ap_settle
        jsr     ap_rebp
        A8
        lda     #0
        sta     f:ap_pend
        A16
        clc
        rts
@poll:  pla                            ; (the caller's return dropped: ap_poll's result is the call's)
        A8
        lda     f:ap_pend
        bne     :+
        A16
        lda     #E_NOJOB               ; no batch sent, or its results taken
        sec
        rts
:       .a8
        bmi     :+
        jmp     ap_fill                ; done (settled by another call): its results
:       jsr     ap_take                ; still running: its replies so far
        lda     f:ap_jl
        bmi     :+
        A16
        lda     #1
        clc
        rts
:       .a8
        A16
        jsr     ap_settle              ; done now: its read after
        jsr     ap_rebp
        jmp     ap_fill

; ap_go: the batch's ap_jn records at dv_q sent, each a JOB tagged AP_JTAG + its index, QUIET but the last, the last
; FENCE; then waited for and its results filled (ap_settle, ap_fill), or with APJF_NOWAIT left running (A 0). A16.
ap_go:
        .a16
        .i16
        lda     #0
        sta     f:ap_res               ; no failure yet
        sta     f:ap_rerr
        A8
        sta     f:ap_jl
        sta     f:ap_ji
@rec:   lda     #OOAP_JOB
        ldx     #OOAP_J_LEN
        jsr     ap_hdr
        lda     f:ap_ji
        clc
        adc     #AP_JTAG
        sta     dp_cmd + DP_CR_TAG
        lda     f:ap_ji
        inc     a
        cmp     f:ap_jn
        lda     #DP_CF_QUIET           ; (carry set: the last)
        bcc     :+
        lda     #DP_CF_FENCE
:       sta     dp_cmd + DP_CR_FLAGS
        A16
        ldy     #OOAP_J_LEN - 2
:       lda     [dv_q],y
        sta     dp_cmd + DP_CR_ARGS,y
        dey
        dey
        bpl     :-
        A8
        jsr     ap_send
        A16
        lda     dv_q
        clc
        adc     #OOAP_J_LEN
        sta     dv_q
        lda     dv_q + 2
        adc     #0
        sta     dv_q + 2
        A8
        lda     #$80                   ; (the first sent: its REPLY is the batch's)
        sta     f:ap_pend
        lda     f:ap_ji
        inc     a
        sta     f:ap_ji
        cmp     f:ap_jn
        bcc     @rec
        A16
        lda     f:ap_fl
        bit     #APJF_NOWAIT
        beq     :+
        lda     #0
        clc
        rts
:       jsr     ap_settle
        jsr     ap_rebp
        ; (on into ap_fill)

; ap_fill: a batch done: its results (ap_res) into the caller's block at APJ_STATUS, no batch kept; A 0, or the
; batch's error (ap_rerr). A16 out.
ap_fill:
        A16
        ldx     #6
        ldy     #APJ_INDEX
:       lda     f:ap_res,x
        sta     [dv_p],y
        dey
        dey
        dex
        dex
        bpl     :-
        .assert APJ_DONE = APJ_STATUS + 2 && APJ_FIRST = APJ_STATUS + 4 && APJ_INDEX = APJ_STATUS + 6, error, "ap_fill"
        A8
        lda     #0
        sta     f:ap_pend
        A16
        lda     f:ap_rerr
        cmp     #1                     ; carry set: an error
        bcs     :+
        lda     #0
:       rts

; ap_settle: a batch still running waited for (AP_SECS: then its results say DP_TIMEOUT, its error E_IO), its read
; after done (its error kept, ap_rerr), its results kept for a poll. A16 in and out; A, X and Y changed (dv_p and
; dv_q too: the caller puts its block back).
ap_settle:
        .a16
        .i16
        A8
        lda     f:ap_pend
        bpl     @ret
        lda     #AP_SECS
        ldx     #ap_jl - ap_wq
        jsr     ap_wait
        bcc     :+
        lda     #DP_TIMEOUT
        sta     f:ap_res
        A16
        lda     #E_IO
        sta     f:ap_rerr
        bra     @kept
:       A16
        lda     f:ap_ob + APX_LEN
        beq     @kept
        lda     #.loword(ap_ob)
        sta     dv_q
        lda     #^ap_ob
        sta     dv_q + 2
        jsr     ap_ldx
        lda     #DP_MEM_READ
        sta     f:ap_xop
        jsr     ap_xfer
        bcc     @kept
        sta     f:ap_rerr
@kept:  A8
        lda     #$40
        sta     f:ap_pend
@ret:   A16
        rts

; AP_PROG: a direct-mode program defined (PROG_DEF: APP_RECLEN bytes, 4-252, of its arguments at APP_REC), or with
; APPF_FREE freed (PROG_FREE of APP_PROG, 0 for all). APP_STATUS the card's status; a refusal E_BADARG (ap_cerr).
; A 0.
ap_prog:
        .a16
        .i16
        ldx     #APP_SIZE
        jsr     ap_blk
        jcs     @ret
        lda     #0
        ldy     #APP_STATUS
        sta     [dv_p],y
        ldy     #APP_FLAGS
        lda     [dv_p],y
        beq     @def
        cmp     #APPF_FREE
        jne     @bad
        A8
        lda     #OOAP_PROG_FREE
        ldx     #OOAP_PF_LEN
        jsr     ap_hdr
        A16
        ldy     #APP_PROG
        lda     [dv_p],y
        cmp     #$0100
        bcs     @bad
        sta     dp_cmd + DP_CR_ARGS    ; +0 the program, +1 0
        bra     @send
@def:   ldy     #APP_RECLEN
        lda     [dv_p],y
        cmp     #4
        bcc     @bad
        cmp     #DP_REC_MAX - DP_CR_HDR + 1
        bcs     @bad
        sta     f:ap_xl
        tax
        lda     #0
        sta     f:ap_xl + 2
        ldy     #APP_REC
        lda     [dv_p],y
        sta     f:ap_xa
        sta     dv_q
        iny
        iny
        lda     [dv_p],y
        and     #$00FF
        sta     f:ap_xa + 2
        sta     dv_q + 2
        phx
        jsr     ap_mem
        plx
        bcs     @ret
        A8
        lda     #OOAP_PROG_DEF
        jsr     ap_hdr
        txy
        dey
:       lda     [dv_q],y               ; its bytes
        sta     dp_cmd + DP_CR_ARGS,y
        dey
        bpl     :-
@send:  A8
        jsr     ap_do
        php
        A16
        lda     f:ap_ws
        and     #$00FF
        ldy     #APP_STATUS
        sta     [dv_p],y
        plp
        A8
        bcc     :+
        lda     f:ap_ws
        jmp     ap_cerr
:       A16
        lda     #0
        clc
@ret:   rts
@bad:   jmp     ap_ebad

; AP_DIRECT: A reserved, 0 (else E_BADARG). The card's direct registers the holder's to drive until its AP_CLOSE: A
; (low) and X (high) the card's registers' address, as AP_OPEN gives it.
ap_direct:
        .a16
        .i16
        cmp     #0
        beq     :+
        jmp     ap_ebad
:       lda     #.loword(OOAP)
        ldx     #^OOAP
        clc
        rts

; --- (2.18) the jobs and the direct mode: their parts ---------------------------------------------------------------

; ap_who: carry clear if the caller holds the card; else carry set, A E_NOTFOUND (no one does) or E_BUSY. A16 in and
; out; A changed.
ap_who:
        .a16
        .i16
        A8
        lda     f:ap_own
        bne     :+
        A16
        lda     #E_NOTFOUND
        sec
        rts
:       .a8
        jsr     ap_pid
        cmp     f:ap_own
        A16
        beq     :+
        lda     #E_BUSY
        sec
        rts
:       clc
        rts

; ap_blk: A/Y the caller's block, X the bytes it must have at least (its length word): dv_p it, kept in ap_bp for
; after a sleep. Carry set and A E_BADARG if its length is less. A16; A changed.
ap_blk:
        .a16
        .i16
        sta     dv_p
        sta     f:ap_bp
        tya
        and     #$00FF
        sta     dv_p + 2
        A8
        sta     f:ap_bp + 2
        A16
        txa
        dec     a
        cmp     [dv_p]                 ; carry set: the length less than X
        bcc     :+
        lda     #E_BADARG
:       rts

; ap_rebp: dv_p the caller's block again (another program's call may have changed it while this one slept). A, X, Y
; and the flags kept.
ap_rebp:
        php
        A16
        pha
        lda     f:ap_bp
        sta     dv_p
        lda     f:ap_bp + 2
        and     #$00FF
        sta     dv_p + 2
        pla
        plp
        rts

; ap_bit: X a handle (0-255): X its byte in ap_hm, A (8 bits) its bit. A8 out; Y changed.
ap_bit:
        .i16
        A16
        txa
        and     #7
        tay
        txa
        lsr     a
        lsr     a
        lsr     a
        tax
        A8
        lda     #1
        cpy     #0
        beq     :++
:       asl     a
        dey
        bne     :-
:       rts

; ap_mine: carry clear if A (16 bits) is a handle of the holder's; else carry set, A E_BADARG. A16; A, X, Y changed.
ap_mine:
        .a16
        .i16
        cmp     #AP_HANDLES + 1
        bcs     @no
        tax
        beq     @no
        jsr     ap_bit
        and     f:ap_hm,x
        A16
        and     #$00FF
        beq     @no
        clc
        rts
@no:    lda     #E_BADARG
        sec
        rts

; ap_ldx: the APX_ block at dv_q (its APX_LEN checked by the caller) into ap_xb: its handle, memory (24 bits), offset
; and length. A16; A, X and Y changed.
ap_ldx:
        .a16
        .i16
        ldy     #APX_SIZE - 2
:       lda     [dv_q],y
        tyx
        sta     f:ap_xb,x
        dey
        dey
        bpl     :-
        lda     f:ap_xa + 2
        and     #$00FF
        sta     f:ap_xa + 2
        rts

; ap_mem: carry clear if the caller's memory at ap_xa, ap_xl bytes (1 on, under 16 MB), is the holder's: below
; $F00000 and every page a run or a pool page of its own (mem.s's mem_mine), as VID_WRITE asks. (2.18, oodos issue
; 303) Its pages then named until the call ends (mem.s's mem_pin, slot MP_AP; oscall.s's w_ap unpins them): a free
; of them by another thread while the call sleeps, before its DMA or during it, is held back until then. Else carry
; set, A E_BADARG. A16; A, X and Y changed.
ap_mem:
        .a16
        .i16
        lda     f:ap_xl
        ora     f:ap_xl + 2
        beq     @bad
        lda     f:ap_xl + 2            ; (2.18) 16 MB or more: refused, before the sum below could pass 32 bits
        and     #$FF00
        bne     @bad
        lda     f:ap_xa                ; its last byte: ap_xa + ap_xl - 1
        clc
        adc     f:ap_xl
        sta     f:ap_end4
        lda     f:ap_xa + 2
        adc     f:ap_xl + 2
        sta     f:ap_end4 + 2
        cmp     #^VIDEO_APERTURE       ; its end $F00000 at most
        bcc     :+
        bne     @bad
        lda     f:ap_end4
        bne     @bad
:       lda     f:ap_end4
        sec
        sbc     #1
        sta     f:ap_end4
        lda     f:ap_end4 + 2
        sbc     #0
        sta     f:ap_end4 + 2
        lda     f:ap_end4 + 1          ; its last page, and its first
        tay
        lda     f:ap_xa + 1
        tax
        A8
        lda     f:ap_own
        jsl     ap_mml
        A16
        bcs     @bad
        lda     f:ap_end4 + 1          ; (2.18) named, the call's until it ends
        tay
        lda     f:ap_xa + 1
        ldx     #MP_AP
        jsl     ap_mpn
        clc
        rts
@bad:   lda     #E_BADARG
        sec
        rts

; ap_xfer: ap_xop's transfer (DP_MEM_WRITE, DP_MEM_READ) of ap_xb: the handle the holder's, the memory its own
; (ap_mem), the command sent (ap_mcmd: the card checks the offset and length), then moved by DMA (ap_dma). Carry
; set: A the error. A16 in and out; A, X and Y changed.
ap_xfer:
        .a16
        .i16
        lda     f:ap_xh
        jsr     ap_mine
        bcs     @ret
        jsr     ap_mem
        bcs     @ret
        jsr     ap_mcmd
        bcs     @ret
        A8
        lda     f:ap_xop
        cmp     #DP_MEM_WRITE
        beq     :+
        lda     #DMA_DEMAND_IN
        bra     :++
:       lda     #DMA_DEMAND_OUT
:       sta     f:ap_xm
        jmp     ap_dma
@ret:   rts

; ap_mcmd: ap_xop's command (MEM_WRITE or MEM_READ: +0-1 ap_xh, +2-5 ap_xo, +6-9 ap_xl) sent, its REPLY waited for.
; Carry set: A the error. A16 in and out.
ap_mcmd:
        .a16
        .i16
        A8
        lda     f:ap_xop
        ldx     #10
        jsr     ap_hdr
        A16
        lda     f:ap_xh
        sta     dp_cmd + DP_CR_ARGS
        lda     f:ap_xo
        sta     dp_cmd + DP_CR_ARGS + 2
        lda     f:ap_xo + 2
        sta     dp_cmd + DP_CR_ARGS + 4
        lda     f:ap_xl
        sta     dp_cmd + DP_CR_ARGS + 6
        lda     f:ap_xl + 2
        sta     dp_cmd + DP_CR_ARGS + 8
        A8
        jsr     ap_do
        bcc     :+
        jmp     ap_cerr
:       A16
        clc
        rts

; ap_dma: (A8 in) the transfer open on the card moved by DMA channel 4 in demand mode (ap_xm), between the caller's
; memory at ap_xa and the card, ap_xl bytes, a piece of 64 KB at most at a time (COUNT is 16 bits), each piece's
; terminal count waited for (dp.s's dm_wait, 1 s at most); then DRQ off and its XFERDONE waited for (ap_ws, ap_wr,
; ap_wm). Carry set, A the error: E_IO for a piece never taken or given (the transfer ended: XABORT), else the
; XFERDONE's status mapped (ap_cerr). The caller's block put back. (2.18, oodos issue 303) The memory ap_mem
; checked, whose pages it named (mem_pin) for the rest of the call. A16 out; A, X and Y changed.
ap_dma:
        .a8
        .i16
        lda     #DMA_CH4
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        jsr     ap_card
        sta     f:DMA_CARD + DMA_B4
        lda     f:ap_xm
        sta     f:DMA_MODE + DMA_B4
        lda     #0
        sta     f:DMA_ASPACE + DMA_B4  ; the CPU's view
        lda     #DP_CTRL_DRQ
        sta     f:OOAP + DP_CTRL
@piece: A16
        lda     f:ap_xl + 2            ; 64 KB or more left: 65,536 (COUNT 0); else what is left
        beq     :+
        lda     #0
        bra     :++
:       lda     f:ap_xl
:       sta     f:ap_xn
        A8
        lda     f:ap_xa
        sta     f:DMA_ADDR + DMA_B4
        lda     f:ap_xa + 1
        sta     f:DMA_ADDR + DMA_B4 + 1
        lda     f:ap_xa + 2
        sta     f:DMA_ADDR + DMA_B4 + 2
        lda     f:ap_xn
        sta     f:DMA_COUNT + DMA_B4
        lda     f:ap_xn + 1
        sta     f:DMA_COUNT + DMA_B4 + 1
        lda     #DMA_ENABLE
        sta     f:DMA_CTRL + DMA_B4
        lda     #DMA_CH4               ; asleep until its terminal count, or 1 s
        jsl     ap_dmw
        bcc     @tc
        lda     #DMA_CH4               ; stuck: the channel stopped, the card's transfer ended
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        lda     #DP_CTRL_XABORT        ; (DRQ cleared with it)
        sta     f:OOAP + DP_CTRL
        lda     #DP_EV_XFERDONE
        jsr     ap_wev
        jsr     ap_rebp
        A16
        lda     #E_IO
        sec
        rts
        .a8
@tc:    lda     #DMA_CH4
        sta     f:DMA_STATUS
        A16
        lda     f:ap_xn
        bne     :+
        lda     f:ap_xa + 2            ; a whole 64 KB
        inc     a
        sta     f:ap_xa + 2
        lda     f:ap_xl + 2
        dec     a
        sta     f:ap_xl + 2
        bra     @more
:       clc
        adc     f:ap_xa
        sta     f:ap_xa
        lda     f:ap_xa + 2
        adc     #0
        sta     f:ap_xa + 2
        lda     f:ap_xl
        sec
        sbc     f:ap_xn
        sta     f:ap_xl
        lda     f:ap_xl + 2
        sbc     #0
        sta     f:ap_xl + 2
@more:  lda     f:ap_xl
        ora     f:ap_xl + 2
        A8
        beq     :+
        jmp     @piece
:       lda     #0                     ; DRQ off
        sta     f:OOAP + DP_CTRL
        jsr     ap_rebp
        lda     #DP_EV_XFERDONE        ; the card's end of it
        jsr     ap_wev
        bcc     :+
        jmp     ap_cerr
:       A16
        clc
        rts

; ap_cerr: (A8 in) the card's status A, not 0, as the call's error: DP_E_MEMORY E_NOMEM, DP_E_BUSY E_BUSY; no answer
; (DP_TIMEOUT) and the protocol's own failures (DP_E_XFER, DP_E_STATE, DP_E_NOTREADY, DP_E_FIRMWARE, DP_E_RING,
; DP_E_ABORTED) E_IO; any other (the caller's arguments, its file, the class's refusals) E_BADARG. Carry set; A16 out.
ap_cerr:
        .a8
        cmp     #DP_E_MEMORY
        beq     @mem
        cmp     #DP_E_BUSY
        beq     @busy
        cmp     #DP_TIMEOUT
        beq     @io
        cmp     #DP_E_XFER
        beq     @io
        cmp     #DP_E_STATE
        beq     @io
        cmp     #DP_E_NOTREADY
        beq     @io
        cmp     #DP_E_FIRMWARE
        beq     @io
        cmp     #DP_E_RING
        beq     @io
        cmp     #DP_E_ABORTED
        beq     @io
        A16
        lda     #E_BADARG
        sec
        rts
@mem:   A16
        lda     #E_NOMEM
        sec
        rts
@busy:  A16
        lda     #E_BUSY
        sec
        rts
@io:    A16
        lda     #E_IO
        sec
        rts

; ap_hdr: (A8) dp_cmd's header: the opcode A, X (8 bits wide) bytes of arguments, the kernel's tag, no flags. X kept.
ap_hdr:
        .a8
        .i16
        sta     dp_cmd + DP_CR_OP
        txa
        sta     dp_cmd + DP_CR_LEN
        lda     #DP_TAG
        sta     dp_cmd + DP_CR_TAG
        stz     dp_cmd + DP_CR_FLAGS
        rts

; ap_do: (A8) the command in dp_cmd sent, and its REPLY (kernel's tag) waited for, AP_CSECS at most. ap_wev: an event
; of kind A with the kernel's tag waited for. Carry clear: its status 0; carry set: A and ap_ws its status
; (DP_TIMEOUT: none came). ap_wm its first 4 bytes, ap_wr its +4. A8 out; A, X and Y changed.
ap_do:
        .a8
        .i16
        jsr     ap_send
        lda     #DP_EV_REPLY
ap_wev:
        .a8
        sta     f:ap_wk
        lda     #0
        sta     f:ap_wq
        lda     #AP_CSECS
        ldx     #0                     ; (ap_wq)
        jsr     ap_wait
        bcs     :+
        lda     f:ap_ws
        cmp     #1                     ; carry set for any status but 0
        rts
:       lda     #DP_TIMEOUT
        sta     f:ap_ws
        rts                            ; (carry set)

; ap_wait: (A8) the card's events taken (ap_take) until the flag at ap_wq + X (ap_wq, ap_jl) has bit 7 set, A seconds
; at most (k_ms_read's milliseconds, a second at a time); the CPU given up meanwhile whenever the switch flag is set
; (sched.s's k_giveup), but in ap_release (ap_ny). Carry clear: it came; carry set: not in time. The caller's block
; put back. A8 out; A, X and Y changed.
ap_wait:
        .a8
        .i16
        sta     f:ap_sec
        phx
        jsl     ap_msr
        A16
        txa
        sta     f:ap_t0
        A8
@look:  jsr     ap_take
        plx
        phx
        lda     f:ap_wq,x
        bmi     @came
        jsl     ap_msr                 ; X: now
        A16
        txa
        sec
        sbc     f:ap_t0
        cmp     #1000
        bcc     @give
        txa                            ; a second gone
        sta     f:ap_t0
        A8
        lda     f:ap_sec
        dec     a
        sta     f:ap_sec
        beq     @late
@give:  A8
        lda     f:ap_ny
        bmi     @look
        lda     K_RESCHED
        beq     @look
        A16
        jsl     ap_gvu
        A8
        jsr     ap_rebp
        bra     @look
@came:  plx
        clc
        rts
@late:  plx
        jsr     ap_resync
        sec
        rts

; ap_resync: (A8) a wait timed out (oodos#302's review, R302-1): the card put back in step with OODOS, so nothing late
; of its counts as the next call's. A transfer's DMA stopped; DP_CTRL's RESET (both rings emptied, a transfer
; abandoned, a ring job or a direct run stopped; card memory, the handles, the programs and the overlay kept: the
; host contract's reset table and the protocol's RESET); READY waited for; a batch still running marked ended with
; DP_TIMEOUT (E_IO), its results kept for a poll; the waits' flags clear. A and X changed.
ap_resync:
        .a8
        .i16
        lda     #DMA_CH4
        sta     f:DMA_ABORT
        sta     f:DMA_STATUS
        lda     #DP_CTRL_RESET
        sta     f:OOAP + DP_CTRL
        ldx     #AP_READY
:       lda     f:OOAP + DP_STATUS
        and     #DP_ST_READY
        bne     :+
        dex
        bne     :-
:       lda     f:ap_pend
        bpl     :+
        lda     #DP_TIMEOUT
        sta     f:ap_res
        lda     #0
        sta     f:ap_res + 1
        sta     f:ap_rerr + 1
        lda     #E_IO
        sta     f:ap_rerr
        lda     #$40                   ; (ended: its results for a poll)
        sta     f:ap_pend
:       lda     #0
        sta     f:ap_wq
        sta     f:ap_jl
        rts

; ap_take: (A8) every event in the card's event ring read (ap_ev1) and its room given back: a batch's job's REPLY
; (tag AP_JTAG on, while one runs) to ap_jev; the event a wait waits for (kind ap_wk, the kernel's tag): its status,
; its first 4 bytes and its +4 into ap_ws, ap_wm and ap_wr, ap_wq set, and the rest left for after; any other passed
; over. A, X and Y changed.
ap_take:
        .a8
        .i16
@next:  jsr     ap_ev1
        bcs     @ret
        lda     dp_ev + DP_ER_KIND
        cmp     #DP_EV_REPLY
        bne     @wait
        lda     f:ap_pend
        bpl     @wait
        lda     dp_ev + DP_ER_TAG
        sec
        sbc     #AP_JTAG
        cmp     f:ap_jn
        bcs     @wait
        jsr     ap_jev
        bra     @next
@wait:  lda     dp_ev + DP_ER_KIND
        cmp     f:ap_wk
        bne     @next
        lda     dp_ev + DP_ER_TAG
        cmp     #DP_TAG
        bne     @next
        lda     dp_ev + DP_ER_STATUS
        sta     f:ap_ws
        lda     dp_ev + DP_ER_DATA + OOAP_UX_REASON
        sta     f:ap_wr
        A16
        lda     dp_ev + DP_ER_DATA
        sta     f:ap_wm
        lda     dp_ev + DP_ER_DATA + 2
        sta     f:ap_wm + 2
        A8
        lda     #$80
        sta     f:ap_wq
@ret:   rts

; ap_jev: (A8) a batch's job's REPLY in dp_ev, A its record's index: a failure (status not 0) kept in ap_res if it is
; the first, or of an earlier record than the one kept; at the last record's, ap_jl set, and its results kept if no
; failure is. A, X and Y changed.
ap_jev:
        .a8
        .i16
        sta     f:ap_ji
        lda     dp_ev + DP_ER_STATUS
        beq     @last
        lda     f:ap_res
        beq     :+
        lda     f:ap_ji
        cmp     f:ap_res + 6
        bcs     @last
:       jsr     ap_kres
@last:  lda     f:ap_ji
        inc     a
        cmp     f:ap_jn
        bne     @ret
        lda     #$80
        sta     f:ap_jl
        lda     f:ap_res
        bne     @ret
        jsr     ap_kres
@ret:   rts

; ap_kres: (A8) dp_ev's status and results, and ap_ji, into ap_res. A changed.
ap_kres:
        .a8
        lda     dp_ev + DP_ER_STATUS
        sta     f:ap_res
        lda     #0
        sta     f:ap_res + 1
        A16
        lda     dp_ev + DP_ER_DATA
        sta     f:ap_res + 2
        lda     dp_ev + DP_ER_DATA + 2
        sta     f:ap_res + 4
        lda     f:ap_ji
        and     #$00FF
        sta     f:ap_res + 6
        A8
        rts

; ap_send: (A8) the command at dp_cmd (4 + its LEN bytes) into the card's command ring at its head (DP_CMDHEAD, which
; reads back as written, 0 after a reset), a wrap marker first if it wouldn't fit before the ring's end, then
; DP_CMDHEAD, its high byte last: the doorbell. Room: at most AP_BATCH_MAX records (48 bytes each) are in the ring at
; once, a batch being sent only when the last has replied, and its 1 KB holds them with a wrap. A, X and Y changed.
ap_send:
        .a8
        .i16
        A16
        lda     f:OOAP + DP_CMDHEAD
        and     #DP_CMD_SIZE - 1
        tax
        lda     dp_cmd + DP_CR_LEN
        and     #$00FF
        clc
        adc     #DP_CR_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        pha                            ; 1,s: the record's room
        txa
        clc
        adc     1,s
        cmp     #DP_CMD_SIZE + 1
        bcc     :+
        A8
        lda     #DP_WRAP               ; no room before the end: the marker, and on from 0
        sta     f:OOAP + DP_CMDRING,x
        A16
        ldx     #0
:       txa
        clc
        adc     1,s
        pha                            ; 1,s: the new head; 3,s the room
        dec     a
        dec     a
        tax                            ; X: the record's last word in the ring, Y in dp_cmd
        lda     3,s
        dec     a
        dec     a
        tay
:       lda     dp_cmd,y
        sta     f:OOAP + DP_CMDRING,x
        dex
        dex
        dey
        dey
        bpl     :-
        pla
        and     #DP_CMD_SIZE - 1
        sta     f:OOAP + DP_CMDHEAD    ; the doorbell (its high byte written last)
        pla
        A8
        rts

; ap_ev1: (A8) the next event in the card's event ring (from DP_EVTTAIL, which reads back as written, to
; DP_EVTHEAD), its first 16 bytes at most (its header and 8 of its payload, the rest of those 16 0) copied into
; dp_ev, and its room given back (DP_EVTTAIL). Carry set: none. A, X and Y changed.
ap_ev1:
        .a8
        .i16
@look:  A16
        lda     f:OOAP + DP_EVTTAIL
        and     #DP_EVT_SIZE - 1
        tax
        cmp     f:OOAP + DP_EVTHEAD    ; (the low byte latches the high)
        bne     :+
        A8
        sec
        rts
:       A8
        lda     f:OOAP + DP_EVTRING,x
        cmp     #DP_WRAP
        bne     :+
        A16
        lda     #0                     ; the wrap marker: on from 0
        sta     f:OOAP + DP_EVTTAIL
        bra     @look
:       .a8
        A16
        stz     dp_ev + DP_ER_DATA
        stz     dp_ev + DP_ER_DATA + 2
        stz     dp_ev + DP_ER_DATA + 4
        stz     dp_ev + DP_ER_DATA + 6
        lda     f:OOAP + DP_EVTRING + DP_ER_LEN,x
        and     #$00FF
        clc
        adc     #DP_ER_HDR + DP_ALIGN - 1
        and     #.loword(-DP_ALIGN)
        pha                            ; 1,s: its room (an event never crosses the ring's end)
        cmp     #DP_ER_HDR + 8
        bcc     :+
        lda     #DP_ER_HDR + 8
:       dec     a
        tay                            ; Y: its last byte copied
        txa
        clc
        adc     1,s
        and     #DP_EVT_SIZE - 1
        pha                            ; 1,s: the tail after it
        tya
        clc
        phx
        adc     1,s
        plx
        tax                            ; X: the last byte's place in the ring
        A8
:       lda     f:OOAP + DP_EVTRING,x
        sta     dp_ev,y
        dex
        dey
        bpl     :-
        A16
        pla
        sta     f:OOAP + DP_EVTTAIL    ; the room given back
        pla
        A8
        clc
        rts
