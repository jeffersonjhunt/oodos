; GW-BASIC's COM2: under OODOS 2.x, and the trap poll's devices (stage GW5: hw/future/gwbasic2.md, section 3, "COM1:,
; COM2:, LPT1:"; section 5, the trap poll; the owner's answers 7 and 8). The project's own.
;
; The OEM's COM routines (GIOCOM.ASM's EXTRNs), which 1.x's p7/com.s makes on function 85, here on 2.x's serial
; group (group $14), with p7/com.s's registers and returns, so P4's device (p4/giocom.s) is unchanged. A program has
; the serial card's second port only (COM1 is the console's): COM2: is it, COM1: Device unavailable (answer 8 (a)).
;
;   INICOM  X the unit (0 COM1:, Device unavailable), the DCB in RDL-RDI+1 (p7/com.s's D_ below): the speed one of
;           1.x's (75 to 19,200) that SIO_CONFIG takes, else A $FF, Bad file name (1800, which OODOS doesn't
;           offer, among them); data bits 5-8 (4 Illegal function call); stop bits 1 or 2, 1.5 with 5 data bits
;           only (the UART's two, with 5 bits; with more Illegal function call); the parity N, O, E, M, S;
;           flow RTS/CTS while CS's time isn't 0, else none. RS taken and nothing more: OODOS keeps RTS up (it has
;           no call for the modem lines). The port taken (SIO_OPEN: refused, held or not fitted, Device
;           unavailable), configured (SIO_CONFIG), the watched lines then waited for (WAITLN: CTS by CS, DSR by
;           DS, DCD by CD, each its ms): one still down, the port given back and Device timeout. A 0
;   SNDCOM  A out: the watched lines first (one down past its time: A 3, Device timeout, nothing sent), then
;           SIO_WRITE (which waits for the transmitter). A 0 sent; refused, A $FF (Device I/O error)
;   RECCOM  C set and A the next byte if one waits (SIO_READ, no wait); else C clear; or an error: the port's
;           status taken when none waits and every 16th byte, its errors kept (PEND) and raised at the next RECCOM
;   STACOM  DX the bytes waiting (SIO_STATUS's SSB_WAITING), CX the room left (OODOS's buffer, SIO_BUFFER, less
;           them: LOF). A 0
;   TRMCOM  the port given back (SIO_CLOSE), if it was taken. A 0
;   COMRST  SNDINI's: the port given back if no file is open on it (an OPEN broken off by ^C in WAITLN)
;   DEVPOL  the trap poll's (the resident TRPOLL's, every 8th statement while a trap is on): ON TIMER's seconds
;           (P7's TIMPOL), then COM2's count for ON COM(2) (RXCNT + 1, the resident's: the bytes received, modulo
;           256, as 1.x's EV_RXCNT2: those GW-BASIC has read, RDTOT, and those waiting, so it moves only as bytes
;           come); the status's errors kept for the next read
;
; The state is the 2.x OEM layer's far RAM (816/devram.s), out of the workspace.

.include "gwbasic.inc"
.include "os2.inc"

.export INICOM, SNDCOM, RECCOM, STACOM, TRMCOM, COMRST, DEVPOL
.import FCERR, ERROR, POLKEY, MSNOW, MSN, COMARM, RXCNT, TIMPOL
.import OSX, OSF, OSA, OSY, OSR
.import SIOCB: far, SIORB: far, SIOSB: far, SIOB: far, SIOOPN: far, SIOPM: far, SIOMSL: far, SIOMSH: far, SIOPND: far
.import SIORCN: far, SIORDT: far, SIOWT0: far, SIOWT1: far, SIOWDN: far

ERRDNA          = 68                   ; Device unavailable
ERRDTO          = 24                   ; Device timeout
P_CBO           = $01                  ; PEND's errors kept: Communication buffer overflow,
P_DIO           = $02                  ;   Device I/O error,
P_DFL           = $04                  ;   Device fault
CMRTS           = $02                  ; the DCB's _CMFLG: RS (p4/giocom.s)
MSR_CTS         = $10                  ; SSB_MSR's lines: the UART's MSR
MSR_DSR         = $20
MSR_DCD         = $80

; The DCB as INICOM takes it, in the zero page (p4/giocom.s's CMBAUD on), as p7/com.s's.
DCB             = RDL
D_BAUD          = DCB + 0              ; the speed, 2 bytes
D_BYTSZ         = DCB + 2              ; the data bits, 4-8
D_PARIT         = DCB + 3              ; 0-4: none, odd, even, mark, space
D_STOPB         = DCB + 4              ; 0-2: 1, 1.5, 2 stop bits
D_CD            = DCB + 5              ; CD's ms, 2 bytes
D_CS            = DCB + 7              ; CS's
D_DS            = DCB + 9              ; DS's
D_FLG           = DCB + 11             ; the flags
.assert D_FLG = RDI + 1, error, "the DCB isn't RDL-RDI+1"
.assert SIO_PAR_SPACE = 4, error, "the DCB's parity isn't SIO_PAR_'s"

; OSB fn, blk: OS_CALL fn, A a block in the far RAM, Y its bank (OSX: C and OSR the call's). 8 bits.
.macro  OSB     fn, blk
                LDA     #<fn
                STA     OSF
                LDA     #>fn
                STA     OSF+1
                LDA     #<blk
                STA     OSA
                LDA     #>blk
                STA     OSA+1
                LDA     #^blk
                STA     OSY
                STZ     OSY+1
                JSR     OSX
.endmacro

.code

; --- INICOM ---------------------------------------------------------------------------------------------------------

INICOM:         CPX     #1             ; COM1: the console's
                BEQ     :+
DNA:            LDA     #ERRDNA
                JMP     ERROR
:               LDY     #0             ; the speed: one of 1.x's that OODOS takes
@l:             TABY    LDA, SPEEDS
                CMP     D_BAUD
                BNE     @n
                TABY    LDA, SPEEDS+1
                CMP     D_BAUD+1
                BEQ     @ok
@n:             INY
                INY
                CPY     #2 * NSPEED
                BNE     @l
                LDA     #$FF           ; Bad file name
                RTS
@fc:            JMP     FCERR
@ok:            LDA     D_BYTSZ        ; the data bits: 5-8
                CMP     #5
                BCC     @fc            ; 4
                STA     f:SIOCB + SCB_BITS
                LDX     D_STOPB        ; the stop bits
                LDA     #1
                CPX     #0
                BEQ     @p             ; 1
                INC     A
                CPX     #1
                BNE     @p             ; 2
                LDX     D_BYTSZ        ; 1.5: with 5 data bits only (the UART's 2)
                CPX     #5
                BNE     @fc
@p:             STA     f:SIOCB + SCB_STOP
                LDA     D_PARIT
                STA     f:SIOCB + SCB_PARITY
                LDA     D_FLG          ; flow control: off with RS or CS0
                AND     #CMRTS
                BNE     @f
                LDA     D_CS
                ORA     D_CS+1
                BEQ     @f
                LDA     #SIO_FLOW_RTS
                BRA     @f2
@f:             LDA     #SIO_FLOW_NONE
@f2:            STA     f:SIOCB + SCB_FLOW
                TYA                    ; the speed, from the table
                TAX
                LDA     CS SPEEDS,X
                STA     f:SIOCB + SCB_BAUD
                LDA     CS SPEEDS+1,X
                STA     f:SIOCB + SCB_BAUD + 1
                LDA     #0
                STA     f:SIOCB + SCB_BAUD + 2
                STA     f:SIOCB + SCB_BAUD + 3
                STA     f:SIOCB + SCB_LEN + 1
                STA     f:SIOCB + SCB_PORT + 1
                LDA     #SCB_SIZE
                STA     f:SIOCB + SCB_LEN
                LDA     #SIO_COM2
                STA     f:SIOCB + SCB_PORT
                LDA     #0             ; the watched lines (PMASK) and each one's ms (MSL, MSH)
                STA     f:SIOPM
                LDY     #2
@m:             LDXY    DOFF           ; CS's, DS's, CD's ms in the DCB
                LDA     DCB,X
                PHA
                LDA     DCB+1,X
                TYX
                STA     f:SIOMSH,X
                PLA
                STA     f:SIOMSL,X
                ORA     f:SIOMSH,X
                BEQ     @mn            ; 0: not looked at
                TABY    LDA, LBIT
                ORA     f:SIOPM
                STA     f:SIOPM
@mn:            DEY
                BPL     @m
                LDA     f:SIOOPN         ; the port, once (an OPEN tried again after a ^C keeps it)
                BNE     @cfg
                LDA     #SIO_COM2
                STA     OSA
                STZ     OSA+1
                LDA     #<SIO_OPEN
                STA     OSF
                LDA     #>SIO_OPEN
                STA     OSF+1
                STZ     OSY
                STZ     OSY+1
                JSR     OSX
                BCC     :+
                JMP     DNA            ; held, or no serial card
:               LDA     #1
                STA     f:SIOOPN
@cfg:           OSB     SIO_CONFIG, SIOCB
                BCC     :+
                LDX     #1             ; (refused: what 1.x's speeds and checks let through, OODOS takes)
                JSR     TRMCOM
                JMP     DNA
:               LDA     #0             ; nothing pending, the count from now
                STA     f:SIOPND
                LDA     #16
                STA     f:SIORCN
                JSR     STATUS         ; (the errors before the OPEN dropped)
                LDA     #0
                STA     f:SIOPND
                JSR     WAITLN         ; CS, DS, CD
                BCS     @to
                LDA     #0
                RTS
@to:            LDX     #1             ; one missing: the port given back
                JSR     TRMCOM
                LDA     #ERRDTO
                JMP     ERROR

; --- TRMCOM, COMRST -------------------------------------------------------------------------------------------------

TRMCOM:         LDA     f:SIOOPN
                BEQ     TRMX
                LDA     #0
                STA     f:SIOOPN
                LDA     #SIO_COM2
                STA     OSA
                STZ     OSA+1
                LDA     #<SIO_CLOSE
                STA     OSF
                LDA     #>SIO_CLOSE
                STA     OSF+1
                STZ     OSY
                STZ     OSY+1
                JSR     OSX
TRMX:           LDA     #0
                RTS

COMRST:         LDA     COMARM         ; a file open on COM2 (CHAIN keeps the files): left
                AND     #CA_OPEN * 2
                BNE     TRMX
                LDX     #1
                BRA     TRMCOM

; --- SNDCOM, RECCOM, STACOM -----------------------------------------------------------------------------------------

SNDCOM:         STA     f:SIOB
                JSR     WAITLN
                BCS     @to
                LDA     #0             ; (SIO_WRITE's flags: 0)
                JSR     XFER
                OSB     SIO_WRITE, SIORB
                BCS     @io            ; (it waits for the transmitter: sent, or refused)
                LDA     #0
                RTS
@to:            LDA     #3             ; Device timeout (CKCMER's 3)
                RTS
@io:            LDA     #$FF           ; Device I/O error (CKCMER's any other)
                RTS

RECCOM:         LDA     f:SIORCN
                DEC     A
                STA     f:SIORCN
                BNE     @r
                LDA     #16
                STA     f:SIORCN
                JSR     LINES
@r:             JSR     RAISE
                LDA     #0
                JSR     XFER
                OSB     SIO_READ, SIORB
                LDA     f:SIORB + SRB_DONE
                BEQ     @none
                LDA     f:SIORDT        ; one more read: DEVPOL's count
                INC     A
                STA     f:SIORDT
                LDA     f:SIOB
                SEC
                RTS
@none:          JSR     LINES
                CLC
                RTS

STACOM:         JSR     STATUS
                LDA     f:SIOSB + SSB_WAITING
                STA     RDL
                LDA     f:SIOSB + SSB_WAITING + 1
                STA     RDH
                SEC                    ; the room: SIO_BUFFER less them, 0 at least
                LDA     #<SIO_BUFFER
                SBC     RDL
                TAX
                LDA     #>SIO_BUFFER
                SBC     RDH
                BCS     :+
                LDA     #0
                TAX
:               STX     RCL
                STA     RCH
                LDA     #0
                RTS

; XFER: SRB for one byte at SIOB, A its flags (0 both: SIO_READ's no wait; SIO_WRITE's reserved).
XFER:           STA     f:SIORB + SRB_FLAGS
                LDA     #0
                STA     f:SIORB + SRB_LEN + 1
                STA     f:SIORB + SRB_PORT + 1
                STA     f:SIORB + SRB_FLAGS + 1
                STA     f:SIORB + SRB_BUF + 3
                STA     f:SIORB + SRB_COUNT + 1
                STA     f:SIORB + SRB_DONE
                STA     f:SIORB + SRB_DONE + 1
                LDA     #SRB_SIZE
                STA     f:SIORB + SRB_LEN
                LDA     #SIO_COM2
                STA     f:SIORB + SRB_PORT
                LDA     #<SIOB
                STA     f:SIORB + SRB_BUF
                LDA     #>SIOB
                STA     f:SIORB + SRB_BUF + 1
                LDA     #^SIOB
                STA     f:SIORB + SRB_BUF + 2
                LDA     #1
                STA     f:SIORB + SRB_COUNT
                RTS

; --- STATUS, LINES, RAISE -------------------------------------------------------------------------------------------

; STATUS: SIO_STATUS into SSB (0 waiting, the lines all down, if refused); its errors since the last (which it
; clears) kept in PEND: an overrun Communication buffer overflow; framing or a break Device I/O error; parity
; ignored, as 1.x's.
STATUS:         LDA     #SSB_SIZE
                STA     f:SIOSB + SSB_LEN
                LDA     #0
                STA     f:SIOSB + SSB_LEN + 1
                STA     f:SIOSB + SSB_PORT + 1
                STA     f:SIOSB + SSB_WAITING
                STA     f:SIOSB + SSB_WAITING + 1
                STA     f:SIOSB + SSB_ERRORS
                STA     f:SIOSB + SSB_MSR
                LDA     #SIO_COM2
                STA     f:SIOSB + SSB_PORT
                OSB     SIO_STATUS, SIOSB
                LDA     f:SIOSB + SSB_ERRORS
                AND     #SSE_OVERRUN
                BEQ     :+
                LDA     #P_CBO
                JSR     PSET
:               LDA     f:SIOSB + SSB_ERRORS
                AND     #SSE_FRAMING | SSE_BREAK
                BEQ     :+
                LDA     #P_DIO
                JSR     PSET
:               RTS
PSET:           ORA     f:SIOPND
                STA     f:SIOPND
                RTS

; LINES: STATUS, and a read's lines: DSR with DS's time not 0, DCD with CD's, down: Device fault, kept in PEND.
LINES:          JSR     STATUS
                LDA     f:SIOSB + SSB_MSR
                EOR     #$FF
                AND     f:SIOPM
                AND     #MSR_DSR | MSR_DCD
                BEQ     :+
                LDA     #P_DFL
                JSR     PSET
:               RTS

; RAISE: the first error kept (PEND), in the manual's order (the overflow, the device's I/O error, a fault), taken
; out and raised; none, back.
RAISE:          LDA     f:SIOPND
                BEQ     @x
                LDY     #0
:               LSR     A
                BCS     @e
                INY
                BRA     :-
@e:             TABY    LDA, PBITS
                EOR     #$FF
                AND     f:SIOPND
                STA     f:SIOPND
                TABY    LDA, PERRS
                JMP     ERROR
@x:             RTS

; --- WAITLN ---------------------------------------------------------------------------------------------------------

; WAITLN: the watched lines (PMASK: CS's CTS, DS's DSR, CD's DCD, each whose time isn't 0) up, each waited for its
; time from now (MSNOW's ms), the keys looked at between (POLKEY: ^C breaks); C clear. One still down past its time:
; C set. Nothing watched: no call made.
WAITLN:         LDA     f:SIOPM
                BEQ     @ok
                JSR     DOWN
                BEQ     @ok
                JSR     MSNOW
                LDX     #2
:               LDA     MSN,X
                STA     f:SIOWT0,X
                DEX
                BPL     :-
@l:             JSR     POLKEY
                JSR     DOWN
                BEQ     @ok
                STA     f:SIOWDN
                JSR     MSNOW          ; WT1: the ms since, 24 bits
                SEC
                LDA     MSN
                SBC     f:SIOWT0
                STA     f:SIOWT1
                LDA     MSN+1
                SBC     f:SIOWT0+1
                STA     f:SIOWT1+1
                LDA     MSN+2
                SBC     f:SIOWT0+2
                BNE     @to            ; 65,536 ms or more: past any time
                LDY     #2             ; each line down: its time past?
@t:             LDA     f:SIOWDN
                TABY    AND, LBIT
                BEQ     @nx
                TYX
                LDA     f:SIOWT1
                CMP     f:SIOMSL,X
                LDA     f:SIOWT1+1
                SBC     f:SIOMSH,X
                BCS     @to
@nx:            DEY
                BPL     @t
                BRA     @l
@to:            SEC
                RTS
@ok:            CLC
                RTS

; DOWN: STATUS, then A the watched lines that are down, Z if none.
DOWN:           JSR     STATUS
                LDA     f:SIOSB + SSB_MSR
                EOR     #$FF
                AND     f:SIOPM
                RTS

; --- DEVPOL ---------------------------------------------------------------------------------------------------------

DEVPOL:         JSR     TIMPOL
                LDA     f:SIOOPN
                BEQ     @x
                JSR     STATUS
                CLC
                LDA     f:SIORDT
                ADC     f:SIOSB + SSB_WAITING
                STA     RXCNT + 1      ; COM2's
@x:             RTS

.rodata
NSPEED          = 10
SPEEDS:         .addr   75, 110, 150, 300, 600, 1200, 2400, 4800, 9600, 19200
; The watched lines, 0-2: CS's CTS, DS's DSR, CD's DCD (their bits in SSB_MSR, their ms in the DCB).
LBIT:           .byte   MSR_CTS, MSR_DSR, MSR_DCD
DOFF:           .byte   D_CS - DCB, D_DS - DCB, D_CD - DCB
; PEND's errors in the manual's order (C-9), and BASIC's numbers for them.
PBITS:          .byte   P_CBO, P_DIO, P_DFL
PERRS:          .byte   69, 57, 25
