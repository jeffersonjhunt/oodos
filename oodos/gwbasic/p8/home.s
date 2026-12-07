; Derived from Microsoft GW-BASIC (1983).
; Copyright (c) Microsoft Corporation. MIT licence, see LICENSE.
;
; The home block, P8 (hw/oodos.md, "The plan, phase 7": 7c's home block):
; its entries, and IBMRES.ASM's statement table.
;
; The home block holds code that no banked block calls: the statements the
; resident NEWSTT dispatches and the main loop. Start-up far calls it once
; (res/home.s) and never returns to the caller, so W3 holds it whenever the
; statement loop runs, and FARCALL puts it back after each far call. Code
; the blocks call stays resident. The build keeps the rule: a block links
; with the resident core's exports alone, and only the resident core and
; this block see the home block's entries (homent.inc, tools/gwgen.py).
;
; Resident code that ends in the main loop, from wherever W3 is (an error,
; a ^C, P2's FINI), first sets the 6502's stack back to its base, HOMSTK,
; below the outermost far call, then far calls one of these:
;
;   HREADY   READY: TOPS, STKINI's stack top, is the S it finds, the same
;            at every entry (the base less the far call's frame)
;   HGONE4   GONE4 (resident), ON ERROR's routine started from its line
;   HFINI    FINI: the program changed, its variables cleared, then MAIN
;
; STMDSP is at a fixed address, HOMTAB (gwbasic.inc), right after the
; header (home.cfg), so the resident GONE2 reads it there, in W3; STMDSX,
; the extended statements', follows it, for the resident GONE4.

.include "gwbasic.inc"

;@entry HREADY
;@entry HGONE4
;@entry HFINI
;@entry ERDEVP
;@entry HPOLL
.export HREADY, HGONE4, HFINI, ERDEVP, HPOLL, HSUM
.import COMARM, EVAREA
.if .defined(CPU816) .and (.not .defined(FLAT))
.import RXCNT
.endif
.if .defined(CPU816) .and (.not .defined(FLAT))
.import ERDVLN, ERDVOL        ; (GW3: ERDEV$'s, 816/dos.s's)
.endif
.import TOPS, GONE4, READY, FINIH, CHRGTR, MAKINT, DSEGZ, STRINI, PUTNEW, DSCTMP
.import ENDST, GOTO, IFS, LET, REM, DATA, ELSES, PRINT, SNERR
.import RUN, STOP, LIST, LLIST, SCRATH, CONT, TON, TOFF, DELETE, ADVERR
.import FOR, NEXT, INPUT, READ, RESTORE, GOSUB, RETURN, LPRINT, LINE, WHILE, WEND
.import ONGOTO, ERRORS, RESUME, SWAP, ERASE, CLEAR, OPTION, RANDOM, WRITE, DEF
.import EDIT, AUTO, RESEQ, DIM, DEFSTR, DEFINT, DEFREA, DEFDBL, SYSTEM
.import OPEN, CLOSE, RESET, LOADS, MERGES, SAVES
.import FILES, KILL, NAME, CHDIR, MKDIR, RMDIR, FIELD, LSET, RSET, PUT, GET, CHAIN
.import COMS, LCOPY, POKE, BSAVE, BLOAD
.import WIDTH, COLOR, CLS, SCREEN, LOCATE, KEY, PSET, PRESET, CIRCLE, PAINT, DRAW, VIEW, WINDOW
.import SYNCHR, FRMEVL, FRCSNG, PUSHF, POPR, GETBYT, SCRMOD, GFLG, FCERR
.import SOUND, BEEP, PLAYS, DATES, TIMES, TIMERS
.import CALLS, CALLSL

.code

HREADY:         TSX                    ; STKINI's top: the S under the far call
                STX     TOPS
                JMP     READY
HGONE4:         JMP     GONE4
HFINI:          JMP     FINIH

; ERDEVP (OO-1: the IBM manual's pp. 91-93): ERDEV or ERDEV$ in a formula
; (the resident EVALX's, TXTPTR at its $FE), read-only variables: the last
; device error's code, and its device's name. The OO-1's (the owner's answer
; 2): a device error is a physical error of OODOS's (appendix A of the
; Programmer's Guide: 1 Disk I/O, 2 Read Only, 3 File R/O, 4 Invalid Drive,
; 7 Password Error, 8 File Exists, 9 ? in Filename), which P4's PBDOS keeps
; (ERDVGT): ERDEV is its code (the high byte 0, where a PC's has the device's
; attributes), 0 before any; ERDEV$ the drive it was on, "A:" to "P:" (the
; SCB's error drive, $51), "" before any. Returns as EVAL, past the token,
; CHRGTR's flags. 7e4: and PMAP (PMAPH, below). 7f: DATE$, TIME$, PLAY(n)
; and TIMER are P7's (XFUNP, one far call, A the token, TXTPTR at it).
ERDEVP:         INCW    TXTPTR         ; the token
                LDA     (TXTPTR)
                CMP     #PMAP_XS
                BEQ     PMAPH
                CMP     #ERDEV_XS      ; 7f: not ERDEV or ERDEV$: P7's
                BEQ     :+
                CMP     #ERDEVS_XS
                BEQ     :+
                FJSR    XFUNP
                RTS
:
                FJSR    ERDVGT         ; RBL: the code
                STZ     RBH
                LDA     (TXTPTR)
                CMP     #ERDEVS_XS
                BEQ     @s
                JSR     MAKINT         ; ERDEV
                JMP     CHRGTR
@s:             LDA     RBL            ; ERDEV$: none, the null string
                BNE     @d
                LDA     #<DSEGZ
                STA     FACLO
                LDA     #>DSEGZ
                STA     FACLO+1
                LDA     #VT_STR
                STA     VALTYP
                JMP     CHRGTR
@d:
.if .defined(CPU816) .and (.not .defined(FLAT))
                LDA     f:ERDVLN       ; (GW3: the volume's name and its ":", 816/dos.s's ERD816; none known, "")
                JSR     STRINI
                LDA     DSCTMP+1
                STA     PTR
                LDA     DSCTMP+2
                STA     PTR+1
                LDA     f:ERDVLN
                BEQ     :++
                TAX
:               DEX                    ; its bytes, from the last
                LDA     f:ERDVOL,X
                TXY
                STA     (PTR),Y
                TXA
                BNE     :-
:               JSR     PUTNEW
                JMP     CHRGTR
.else
                LDA     #<ERDSCB       ; the drive: the SCB's $51 (function 49)
                LDX     #>ERDSCB
                LDY     #S_SCB
                JSR     BDOS
                PHA
                LDA     #2             ; "d:"
                JSR     STRINI
                LDA     DSCTMP+1
                STA     PTR
                LDA     DSCTMP+2
                STA     PTR+1
                PLA
                CLC
                ADC     #'A'
                STA     (PTR)
                LDY     #1
                LDA     #':'
                STA     (PTR),Y
                JSR     PUTNEW
                JMP     CHRGTR
.endif

; PMAPH (OO-1, 7e4; the IBM manual's pp. 256-257: the source has no PMAP
; function): PMAP(x,n), TXTPTR at its second token byte. Console mode:
; Syntax error, as it was (no graphics there: 7d's answer 7). x a single
; (FRMEVL, FRCSNG), n a byte (GETBYT: rounded, 0-255 else Illegal function
; call); then P1's PMAPP (p1/window.s) by one far call, x in BXDX and n in
; A, which leaves the value in the FAC. Returns as EVAL, CHRGTR's flags for
; what follows ")".
PMAPH:          BIT     SCRMOD
                BMI     :+
                JMP     SNERR
:               JSR     CHRGTR
                JSR     SYNCHR
                .byte   '('
                JSR     FRMEVL         ; x
                JSR     FRCSNG
                JSR     PUSHF
                JSR     SYNCHR
                .byte   ','
                JSR     GETBYT         ; n
                PHA
                JSR     SYNCHR
                .byte   ')'
                JSR     POPR           ; BXDX: x
                LDA     GFLG           ; (T6: P1's checks, here)
                LSR     A
                PLA
                BCC     PMFC
                CMP     #4
                BCS     PMFC
                FJSR    PMAPP
                DECW    TXTPTR         ; the flags for what follows ")"
                JMP     CHRGTR
PMFC:           JMP     FCERR

; HPOLL (OO-1, 7g: ON COM(n), the source's POLCOM and POLCM1 on the OO-1's
; ring; the plan's G1d, question 2, the owner's "as recommended"): NEWSTT's
; poll far calls it when TRPTST, COMARM and the ports' receive counts no
; longer sum to HSUM, or with COMARM's look bit. The test trigger first
; (P3's TRPTSP); then each port: its count (EV_RXCNT, EV_RXCNT2) taken
; afresh after OPEN or COM(n) OFF to ON (CA_FRESH), kept in step while no
; file is open (POLCM1's test of the FDB), else, if it moved since the last
; poll, COM(n)'s trap asked (P3's EVTRP: on, a GOSUB; stopped, remembered;
; off, nothing). So a trap comes when bytes come in (the manual's p. 198:
; the edge, not the source's level, which traps while any wait); a burst of
; exactly 256 between two polls is missed (7g's review r1, R18). Then
; COMARM's fresh and look bits cleared, and HSUM made as the poll makes its
; sum.
HPOLL:          LDA     TRPTST         ; test only: the trigger (p3/trptst.s)
                BEQ     :+
                FJSR    TRPTSP
:               LDX     #1             ; COM2, then COM1
.if .defined(CPU816) .and (.not .defined(FLAT))
@p:             LDA     RXCNT,X        ; (GW5: res/oem.s's, 816/sio.s's DEVPOL keeps COM2's)
.else
@p:             LDA     EVAREA + EV_RXCNT,X
.endif
                TAY
                LDA     COMARM
                AND     CS HFRESH,X
                BNE     @k             ; taken afresh
                LDA     COMARM
                AND     CS HOPEN,X
                BEQ     @k             ; no file open: kept in step
                TYA
                CMP     RXLAST,X
                BEQ     @n             ; nothing new
                STA     RXLAST,X
                PHX
                TXA
                CLC
                ADC     #COMOFF
                FJSR    EVTRP          ; COM(n+1)'s trap asked
                PLX
                BRA     @n
@k:             TYA
                STA     RXLAST,X
@n:             DEX
                BPL     @p
                LDA     COMARM         ; the fresh and look bits done
                AND     #CA_OPEN * 3
                STA     COMARM
                ORA     TRPTST         ; the poll's sum, as it takes it
                CLC                    ; (a plain sum, as the gate's: review A1)
                ADC     RXLAST
                CLC
                ADC     RXLAST+1
                STA     HSUM
                RTS

.rodata
HFRESH:         .byte   CA_FRESH, CA_FRESH * 2
HOPEN:          .byte   CA_OPEN, CA_OPEN * 2
ERDSCB:         .byte   $51, 0, 0, 0   ; function 49: get SCB $51, the drive of the last physical error

.segment "HOMTAB"
.export STMDSP
.if .not (.defined(FLAT) .or .defined(CPU816))
.assert STMDSP = HOMTAB, lderror, "STMDSP isn't at HOMTAB (home.cfg)"
.endif

; STMDSP: the statements END ($81) to LOCATE ($CA), each address less one
; for GONE2's RTS, in IBMRES.ASM's order. ADVERR (Advanced Feature): a
; later sub-phase's; SNERR: IBMRES.ASM's padding.
.define SD(addr) .addr addr-1        ; (.addr: CPU816 takes the address in its bank, 1.x the same .word)
STMDSP:         SD      ENDST          ; END
                SD      FOR            ; FOR
                SD      NEXT           ; NEXT
                SD      DATA           ; DATA
                SD      INPUT          ; INPUT
                SD      DIM            ; DIM
                SD      READ           ; READ
                SD      LET            ; LET
                SD      GOTO           ; GOTO
                SD      RUN            ; RUN
                SD      IFS            ; IF
                SD      RESTORE        ; RESTORE
                SD      GOSUB          ; GOSUB
                SD      RETURN         ; RETURN
                SD      REM            ; REM
                SD      STOP           ; STOP
                SD      PRINT          ; PRINT
                SD      CLEAR          ; CLEAR
                SD      LIST           ; LIST
                SD      SCRATH         ; NEW
                SD      ONGOTO         ; ON
                SD      FCERR          ; WAIT: refused, Illegal function call (7g, question 13)
                SD      DEF            ; DEF
                SD      POKE           ; POKE (p8/far3.s)
                SD      CONT           ; CONT
                SD      SNERR          ; (padding)
                SD      SNERR          ; (padding)
                SD      FCERR          ; OUT: refused, Illegal function call (7g, question 13)
                SD      LPRINT         ; LPRINT
                SD      LLIST          ; LLIST
                SD      SNERR          ; (padding)
                SD      WIDTH          ; WIDTH (p8/far6.s: 7d1's, in screen mode)
                SD      ELSES          ; ELSE
                SD      TON            ; TRON
                SD      TOFF           ; TROFF
                SD      SWAP           ; SWAP
                SD      ERASE          ; ERASE
                SD      EDIT           ; EDIT
                SD      ERRORS         ; ERROR
                SD      RESUME         ; RESUME
                SD      DELETE         ; DELETE
                SD      AUTO           ; AUTO
                SD      RESEQ          ; RENUM
                SD      DEFSTR         ; DEFSTR
                SD      DEFINT         ; DEFINT
                SD      DEFREA         ; DEFSNG
                SD      DEFDBL         ; DEFDBL
                SD      LINE           ; LINE (LINE INPUT, and 7e1's graphics LINE: p8/gwmain.s)
                SD      WHILE          ; WHILE
                SD      WEND           ; WEND
                SD      CALLS          ; CALL (p8/call.s, 7g: CALL86.ASM's CALLS)
                SD      SNERR          ; (padding)
                SD      SNERR          ; (padding)
                SD      SNERR          ; (padding)
                SD      WRITE          ; WRITE
                SD      OPTION         ; OPTION
                SD      RANDOM         ; RANDOMIZE
                SD      OPEN           ; OPEN
                SD      CLOSE          ; CLOSE
                SD      LOADS          ; LOAD
                SD      MERGES         ; MERGE
                SD      SAVES          ; SAVE
                SD      COLOR          ; COLOR (p8/far6.s)
                SD      CLS            ; CLS (p8/far6.s)
                SD      ADVERR         ; MOTOR
.assert MOTOR_TK + 1 = BSAVE_TK, error, "STMDSP: COLOR CLS MOTOR before BSAVE"
                SD      BSAVE          ; BSAVE (p8/far4.s)
                SD      BLOAD          ; BLOAD (p8/far4.s)
                SD      SOUND          ; SOUND (p8/sound.s, 7f)
                SD      BEEP           ; BEEP (p8/sound.s, 7f)
                SD      PSET           ; PSET (p8/far5.s: 7e1's, in screen mode)
                SD      PRESET         ; PRESET (p8/far5.s)
                SD      SCREEN         ; SCREEN (p8/far6.s; modes but 0 7e's)
                SD      KEY            ; KEY (p8/far6.s; KEY(n) 7f's)
                SD      LOCATE         ; LOCATE (p8/far6.s)
.assert LOCATE_TK - BLOAD_TK = 7, error, "STMDSP: SOUND .. LOCATE after BLOAD"
.assert * - STMDSP = 2 * NUMCMD, error, "STMDSP: one entry a statement"

; STMDSX (IBMRES.ASM 553): the extended statements, $FE $81 (FILES) to
; $FE $A1 (CALLS), each address less one, right after STMDSP, so the
; resident GONE4 (res/ibmres.s) reads it in W3 at HOMTAB + 2 * NUMCMD.
; SYSTEM is resident (res/oem.s); 7c's statements are stubs in this block.
.export STMDSX
.if .not (.defined(FLAT) .or .defined(CPU816))
.assert STMDSX = HOMTAB + 2 * NUMCMD, lderror, "STMDSX isn't after STMDSP (res/ibmres.s)"
.endif
STMDSX:         SD      FILES          ; FILES
                SD      FIELD          ; FIELD
                SD      SYSTEM         ; SYSTEM
                SD      NAME           ; NAME
                SD      LSET           ; LSET
                SD      RSET           ; RSET
                SD      KILL           ; KILL
                SD      PUT            ; PUT (a file's; the graphics PUT is 7e's)
                SD      GET            ; GET
                SD      RESET          ; RESET
                SD      DATA           ; COMMON (FIVEO.ASM's COMMON: JMP DATA)
                SD      CHAIN          ; CHAIN (p8/far4.s)
.assert DATES_XS = CHAIN_XS + 1 && PAINT_XS = CHAIN_XS + 3, error, "STMDSX: DATE$ TIME$ after CHAIN"
                SD      DATES          ; DATE$ = (p8/sound.s, 7f)
                SD      TIMES          ; TIME$ = (p8/sound.s, 7f)
                SD      PAINT          ; PAINT (p8/far5.s, 7e2)
                SD      COMS           ; COM (p8/far3.s)
                SD      CIRCLE         ; CIRCLE (p8/far5.s, 7e2)
                SD      DRAW           ; DRAW (p8/far5.s, 7e2)
.assert PLAY_XS = DRAW_XS + 1 && ERDEV_XS = DRAW_XS + 3, error, "STMDSX: PLAY TIMER after DRAW"
                SD      PLAYS          ; PLAY (p8/sound.s, 7f)
                SD      TIMERS         ; TIMER ON, OFF, STOP (p8/sound.s, 7f)
                SD      SNERR          ; ERDEV: OO-1, a read-only variable (the IBM manual's p. 91)
                SD      ADVERR         ; IOCTL: the source's, Advanced Feature
                SD      CHDIR          ; CHDIR
                SD      MKDIR          ; MKDIR
                SD      RMDIR          ; RMDIR
.assert VIEW_XS - RMDIR_XS = 3, error, "STMDSX: SHELL ENVIRON before VIEW"
                SD      ADVERR         ; SHELL (7g's question)
                SD      ADVERR         ; ENVIRON (7g's question)
                SD      VIEW           ; VIEW (p8/far5.s, 7e4)
                SD      WINDOW         ; WINDOW (p8/far5.s, 7e4)
                SD      SNERR          ; PMAP: OO-1 (7e4), a function only (ERDEVP's)
                SD      SNERR          ; PALETTE: the source's (GWSTS.ASM PALETE: JMP SNERR; dropped, the IBM spec's G13)
.assert * - STMDSX = 2 * (LCOPY_XS - FILES_XS), error, "STMDSX: PALETTE before LCOPY"
                SD      LCOPY          ; LCOPY (p8/far3.s)
                SD      CALLSL         ; CALLS (p8/call.s, 7g: CALL86.ASM's CALLSL)
.assert * - STMDSX = 2 * NUMSTX, error, "STMDSX: one entry an extended statement"
; HSUM (7g): the poll's sum at HPOLL's last (above), right after STMDSX, so
; the resident NEWSTT reads it in W3 (gwbasic.inc's HOMSUM).
.if .not (.defined(FLAT) .or .defined(CPU816))
.assert * = HOMSUM, lderror, "HSUM isn't at HOMSUM (gwbasic.inc)"
.endif
.ifdef CPU816                          ; CPU816: HPOLL writes it, and the code bank isn't the workspace
.segment "BRAM"
.endif
HSUM:           .byte   0

.segment "BRAM"
RXLAST:         .res    2              ; 7g: each port's count at the last poll
