; OODOS 1.x's calls on OODOS 2.x's OS_CALL (stages GW1 and GW2: hw/future/gwbasic2.md, sections 3 and 6). The
; project's own.
;
; GW-BASIC's OEM layer is 1.x's, its JSR BDOS (gwbasic.inc's BDOS under CPU816) coming here, in bank A, with 1.x's
; registers: the function in Y, a byte in A, a word in A and X. As 1.x's BDOS: Y isn't kept, and the flags come back
; as they went in, D clear. A function not answered here returns A = X = $FF, as 1.x's OODOS does for one it hasn't.
;
;   the console (GW1): C_WRITE, C_RAWIO, C_STAT and C_READSTR on 2.x's console group (CON_OUT, CON_IN, CON_STATUS);
;      C_READSTR is the console's mode's line editor (GW2): a key at a time, BS and DEL rubbing out the last, ^U and
;      ^X the whole line (as the shell's editor), ^C kept in the line and ending it (INLIN's break, res/oem.s); no
;      printer (L_WRITE dropped); C_MODE, F_ERRMODE and F_DMAOFF kept or 0;
;   the time (GW2): T_GET and T_SET (P7's DATE$, TIME$ and TIMER) on OS_TIME_GET and OS_TIME_SET, 1.x's day count
;      (CP/M's: day 1 1978-01-01) made from and into 2.x's date; no clock (E_NOTIME), T_GET's X $FF; O_FRAME's
;      FT_COUNT (console mode's ms, P7's MSNOW) on TM_MS; P_TERMCPM is OS_EXIT (SYSTEM);
;   (GW5) YLDINI and YIELD, below: INKEY$'s PROC_YIELD where group $04 has it.
;
; OSX: OS_CALL for the 8-bit code (816/main.s's start-up, and here): the function OSF, A OSA, Y OSY (a pointer's
; bank, or 0); back with A, X and Y 8 bits, OSR and OSR+2 the call's A and X, A OSR's low byte, C the call's (set: OSR
; the error). OSCWS sets OSY to the workspace's bank (DBR's) first: a block or a buffer in it.

.include "gwbasic.inc"
.include "os2.inc"

.export BDOS816, OSX, OSCWS, OSF, OSA, OSY, OSR, DMA
.ifndef FLAT
.import DOSFN
.export YLDINI, YIELD, TOCONS
.import YLD, OSVB, SCRMOD, TXLEN
.endif

BP              = $FE                  ; function 10's pointer: the page's last 2 bytes, no one else's

.macro  OSC     fn                     ; OS_CALL, A's low byte its argument; A its result's low byte
        LDX     #<fn
        LDY     #>fn
        JSR     OSCALL
.endmacro

.segment "RAM"
DMA:            .res    2              ; F_DMAOFF's: function 10's buffer when A = X = 0
LNP:            .res    2              ; function 10: the buffer
LNN:            .res    1              ;   its characters so far
OSF:            .res    2              ; OSX's function (and OSCALL's),
OSA:            .res    2              ;   its A,
OSY:            .res    2              ;   its Y,
OSR:            .res    4              ;   and its result: A, then X
TMB:            .res    TMB_SIZE       ; T_GET's and T_SET's date
DAYS:           .res    2              ;   the day count

.code

BDOS816:        PHP
                CLD
                CPY     #C_WRITE
                BEQ     @out
                CPY     #C_RAWIO
                BEQ     @raw
                CPY     #C_STAT
                BEQ     @stat
                CPY     #L_WRITE
                BEQ     @zero          ; no printer: what is sent is dropped
                CPY     #C_MODE
                BEQ     @zero
                CPY     #F_ERRMODE
                BEQ     @zero
                CPY     #F_DMAOFF
                BEQ     @dma
                CPY     #C_READSTR
                BEQ     @line
                CPY     #P_TERMCPM
                BEQ     @exit
                CPY     #T_GET
                BEQ     @tget
                CPY     #T_SET
                BEQ     @tset
                CPY     #O_FRAME
                BEQ     @frame
.ifndef FLAT                           ; (T1's flat image has no P4, nor 816/dos.s)
                JSR     DOSFN          ; the file calls (816/dos.s)
                BCC     @dos
.endif
                LDA     #$FF           ; a function neither has
                TAX
@dos:           PLP
                RTS
@tget:          JSR     TGET
                PLP
                RTS
@tset:          JSR     TSET
                BRA     @zero
@frame:         JSR     FRAME
                PLP
                RTS
@out:           OSC     CON_OUT
@zero:          LDA     #0
                TAX
                PLP
                RTS
@raw:           CMP     #$FD           ; $FD-$FF: a key, if one is waiting; else A out
                BCC     @out
                OSC     CON_STATUS
                CMP     #0
                BEQ     @zero
                OSC     CON_IN
                LDX     #0
                PLP
                RTS
@stat:          OSC     CON_STATUS
                LDX     #0
                PLP
                RTS
@dma:           STA     DMA
                STX     DMA+1
                BRA     @zero
@exit:          LDA     #0
                OSC     OS_EXIT        ; never returns
@line:          STA     LNP            ; the buffer: A/X, or the DMA buffer with what it holds first
                STX     LNP+1
                ORA     LNP+1
                STZ     LNN
                BNE     @next
                LDA     DMA
                STA     LNP
                LDA     DMA+1
                STA     LNP+1
                OSC     CON_IN         ; the first key before them, as run6502's function 10, which shows
                PHA                    ;   them only when a line is typed (T1's: GW2's console has its own)
@pre:           LDA     LNP            ; the characters already there, as if typed
                STA     BP
                LDA     LNP+1
                STA     BP+1
                LDA     LNN
                CMP     (BP)
                BCS     @key
                CLC
                ADC     #2
                TAY
                LDA     (BP),Y
                BEQ     @key
                OSC     CON_OUT
                INC     LNN
                BRA     @pre
@key:           PLA                    ; the first key
                BRA     @got
@next:          OSC     CON_IN
@got:
                CMP     #13
                BEQ     @end
                CMP     #8
                BEQ     @bs
                CMP     #127
                BEQ     @bs
                CMP     #$15           ; ^U
                BEQ     @kill
                CMP     #$18           ; ^X
                BEQ     @kill
                CMP     #3             ; ^C: kept, and the line ends (INLIN's break)
                BNE     @keep
                JSR     @put
                BRA     @end0
@keep:          JSR     @put
                BRA     @next
@kill:          LDA     LNN            ; the whole line rubbed out
                BEQ     @next
                JSR     @rub
                BRA     @kill
@bs:            LDA     LNN
                BEQ     @next
                JSR     @rub
                BRA     @next
@end:           OSC     CON_OUT        ; the CR, as function 10 echoes it
@end0:
                LDA     LNP
                STA     BP
                LDA     LNP+1
                STA     BP+1
                LDY     #1
                LDA     LNN
                STA     (BP),Y
                BRL     @zero
@put:           PHA                    ; A into the line, shown (^C not: INLIN says it); full: dropped
                LDA     LNP
                STA     BP
                LDA     LNP+1
                STA     BP+1
                LDA     LNN
                CMP     (BP)
                PLA
                BCS     @pd
                PHA
                LDA     LNN
                CLC
                ADC     #2
                TAY
                PLA
                STA     (BP),Y
                INC     LNN
                CMP     #3
                BEQ     @pd
                OSC     CON_OUT
@pd:            RTS
@rub:           DEC     LNN            ; the last character rubbed out
                LDA     #8
                OSC     CON_OUT
                LDA     #' '
                OSC     CON_OUT
                LDA     #8
                OSC     CON_OUT
                RTS

; OSCALL: OS_CALL's function X (low) and Y (high), A's low byte its argument (D1's convention: 16-bit registers);
; back with 8-bit registers, A the result's low byte.
OSCALL:         STX     OSF
                STY     OSF+1
                REP     #$30
                .a16
                .i16
                AND     #$00FF
                LDX     OSF
                JSL     OS_CALL
                SEP     #$30
                .a8
                .i8
                RTS

; OSX and OSCWS, as above.
OSCWS:          PHB
                PLA
                STA     OSY
                STZ     OSY+1
OSX:            REP     #$30
                .a16
                .i16
                LDX     OSF
                LDY     OSY
                LDA     OSA
                JSL     OS_CALL
                STA     OSR
                STX     OSR+2
                SEP     #$30
                .a8
                .i8
                LDA     OSR            ; (C kept: the call's)
                RTS

.ifndef FLAT
; TOCONS (GW7): GW-BASIC is about to say why it ends before it has started (P2's CMDERR; ERRFIN, the program named on
; the command line not loaded): the console is COM1 alone while a program has the display, so on its own screen the
; display is given back (VID_CLOSE) and the output is the console's from here. A, X and Y used.
TOCONS:         BIT     SCRMOD
                BPL     @x
                STZ     SCRMOD
                STZ     TXLEN
                LDA     #<VID_CLOSE
                STA     OSF
                LDA     #>VID_CLOSE
                STA     OSF+1
                STZ     OSA
                STZ     OSA+1
                STZ     OSY
                STZ     OSY+1
                JMP     OSX
@x:             RTS

; YLDINI (GW5, 816/main.s's start-up): YLD nonzero if group $04's interface is 2 or later (PROC_YIELD's): OS_VERSION
; into OSVB, as far as group $04's word. YIELD: INKEY$ with nothing waiting (res/oem.s; the owner's answer 17): the
; rest of the slice given away by PROC_YIELD, where there is one. A, X and Y used.
YLDINI:         LDA     #0
                STA     f:YLD
                LDA     #OSV_GROUPS + 2 * 5
                STA     f:OSVB + OSV_LEN
                LDA     #0
                STA     f:OSVB + OSV_LEN + 1
                STZ     OSF
                STZ     OSF+1
                LDA     #<OSVB
                STA     OSA
                LDA     #>OSVB
                STA     OSA+1
                LDA     #^OSVB
                STA     OSY
                STZ     OSY+1
                JSR     OSX
                BCS     @x
                LDA     f:OSVB + OSV_LEN       ; the table as far as group $04
                CMP     #OSV_GROUPS + 2 * 5
                BCC     @x
                LDA     f:OSVB + OSV_NGROUPS   ; (the groups it has, 5 at least)
                CMP     #5
                LDA     f:OSVB + OSV_NGROUPS + 1
                SBC     #0
                BCC     @x
                LDA     f:OSVB + OSV_GROUPS + 2 * 4 ; group $04's version: 2 or later
                CMP     #2
                LDA     f:OSVB + OSV_GROUPS + 2 * 4 + 1
                SBC     #0
                BCC     @x
                LDA     #1
                STA     f:YLD
@x:             RTS
YIELD:          LDA     f:YLD
                BEQ     @x
                LDA     #<PROC_YIELD
                STA     OSF
                LDA     #>PROC_YIELD
                STA     OSF+1
                STZ     OSA
                STZ     OSA+1
                STZ     OSY
                STZ     OSY+1
                JSR     OSX
@x:             RTS
.endif

; OSTMB: OS_TIME_GET or OS_TIME_SET (A the operation's low byte) on TMB.
OSTMB:          STA     OSF
                STZ     OSF+1
                LDA     #<TMB_SIZE
                STA     TMB + TMB_LEN
                STZ     TMB + TMB_LEN + 1
                LDA     #<TMB
                STA     OSA
                LDA     #>TMB
                STA     OSA+1
                JMP     OSCWS

; TGET: T_GET (105) into the 4 bytes at A/X: the day count (1978-01-01 day 1), the hour and the minute (BCD); A the
; second (BCD), X 0; no clock, X $FF.
TGET:           STA     BP
                STX     BP+1
                LDA     #<OS_TIME_GET
                JSR     OSTMB
                BCC     @ok
                LDA     #0
                LDX     #$FF
                RTS
@ok:            REP     #$30
                .a16
                .i16
                LDA     #DAY2000       ; the years from 2000
                STA     DAYS
                LDX     #2000
@y:             CPX     TMB + TMB_YEAR
                BCS     @m
                TXA
                JSR     YLEN
                CLC
                ADC     DAYS
                STA     DAYS
                INX
                BRA     @y
@m:             SEP     #$30           ; the months before this one
                .a8
                .i8
                LDX     #1
@ml:            CPX     TMB + TMB_MONTH
                BCS     @d
                JSR     MLEN
                CLC
                ADC     DAYS
                STA     DAYS
                BCC     :+
                INC     DAYS+1
:               INX
                BRA     @ml
@d:             LDA     TMB + TMB_DAY  ; and the day's, less 1
                DEC     A
                CLC
                ADC     DAYS
                LDY     #0
                STA     (BP),Y
                LDA     DAYS+1
                ADC     #0
                INY
                STA     (BP),Y
                LDA     TMB + TMB_HOUR
                JSR     BINBCD
                INY
                STA     (BP),Y
                LDA     TMB + TMB_MINUTE
                JSR     BINBCD
                INY
                STA     (BP),Y
                LDA     TMB + TMB_SECOND
                JSR     BINBCD
                LDX     #0
                RTS

; TSET: T_SET (104) from the 4 bytes at A/X, as T_GET's; the second 0. A day before 2000's, or past 2199's, is
; refused by OS_TIME_SET and nothing set (P7's DATE$ takes 2000-2099 alone).
TSET:           STA     BP
                STX     BP+1
                LDY     #3
                LDA     (BP),Y
                JSR     BCDBIN
                STA     TMB + TMB_MINUTE
                DEY
                LDA     (BP),Y
                JSR     BCDBIN
                STA     TMB + TMB_HOUR
                STZ     TMB + TMB_SECOND
                REP     #$30
                .a16
                .i16
                LDA     (BP)           ; the days from 2000-01-01
                SEC
                SBC     #DAY2000
                BCC     @x
                STA     DAYS
                LDX     #2000
@y:             TXA
                JSR     YLEN
                STA     TMB            ; (the block's length, set again by OSTMB)
                LDA     DAYS
                CMP     TMB
                BCC     @m
                SBC     TMB
                STA     DAYS
                INX
                BRA     @y
@m:             STX     TMB + TMB_YEAR
                SEP     #$30
                .a8
                .i8
                LDX     #1
@ml:            JSR     MLEN
                STA     TMB
                LDA     DAYS+1         ; DAYS < its days?
                BNE     @next
                LDA     DAYS
                CMP     TMB
                BCC     @d
@next:          LDA     DAYS
                SEC
                SBC     TMB
                STA     DAYS
                BCS     :+
                DEC     DAYS+1
:               INX
                BRA     @ml
@d:             STX     TMB + TMB_MONTH
                INC     A
                STA     TMB + TMB_DAY
                LDA     #<OS_TIME_SET
                JMP     OSTMB
@x:             SEP     #$30
                .a8
                .i8
                RTS

; MLEN: A the days of month X (1-12) of the year TMB + TMB_YEAR. Y kept.
MLEN:           LDA     f:MDAYS-1,X    ; (a table in the code bank)
                CPX     #2
                BNE     :+
                LDA     TMB + TMB_YEAR
                AND     #3
                BNE     @f
                LDA     #29
                RTS
@f:             LDA     #28
:               RTS

; BINBCD: A (0-99) as BCD. BCDBIN: A (BCD) as binary. X kept.
BINBCD:         PHX
                LDX     #0
:               CMP     #10
                BCC     :+
                SBC     #10
                INX
                BRA     :-
:               STA     OSR+3          ; (scratch: OSR's last byte)
                TXA
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                ORA     OSR+3
                PLX
                RTS
BCDBIN:         PHA
                AND     #$0F
                STA     OSR+3
                PLA
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                STA     OSR+2          ; tens x 10: x 8 + x 2
                ASL     A
                ASL     A
                ASL     A
                ADC     OSR+2
                ADC     OSR+2
                ADC     OSR+3
                RTS

; FRAME: O_FRAME (80), the block at A/X: FT_COUNT's ms (+1-4) from TM_MS; the frames (+5-8) 0. Others A = X = $FF.
FRAME:          STA     BP
                STX     BP+1
                LDA     (BP)
                CMP     #FT_COUNT
                BEQ     :+
                LDA     #$FF
                TAX
                RTS
:               LDA     #<TM_MS
                STA     OSF
                LDA     #>TM_MS
                STA     OSF+1
                JSR     OSX
                LDY     #1
:               LDA     OSR-1,Y
                STA     (BP),Y
                INY
                CPY     #5
                BCC     :-
                LDA     #0
:               STA     (BP),Y
                INY
                CPY     #9
                BCC     :-
                LDA     #0
                TAX
                RTS

; YLEN: A (16 bits) the days of year A (16 bits): 366 each fourth year, as the DS3231 counts them (2000-2199).
YLEN:           REP     #$20           ; (16 bits already: said, for tools/native.py's reading)
                .a16
                AND     #3
                BEQ     :+
                LDA     #365
                RTS
:               LDA     #366
                RTS
                .a8

.rodata
MDAYS:          .byte   31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
DAY2000         = 8036                 ; 2000-01-01, 1.x's day count (1978-01-01 day 1)
