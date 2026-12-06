; OODOS 1.x's console calls on OODOS 2.x's OS_CALL (stage GW1: hw/future/gwbasic2.md, section 6, T1). The
; project's own.
;
; GW-BASIC's OEM layer is 1.x's until GW2 rebuilds it on 2.x's groups; until then its JSR BDOS (gwbasic.inc's
; BDOS under CPU816) comes here, in bank A, with 1.x's registers: the function in Y, a byte in A, a word in A and
; X. The console's functions are answered by 2.x's console group, CON_OUT, CON_IN and CON_STATUS; P_TERMCPM is
; OS_EXIT. Anything else returns A = X = $FF, as 1.x's OODOS does for a function it hasn't: GW1 runs no OODOS
; (T1's runner answers the console group alone), so the files, the SCB and the rest are GW2's. As 1.x's BDOS:
; Y isn't kept, and the flags come back as they went in, D clear.

.include "gwbasic.inc"

; OODOS 2.x's (oodos2/include/os.inc, frozen at 2.0), named here: os.inc and 1.x's oodos.inc share names.
OS_CALL         = $00F800
OS_EXIT         = $0001
CON_OUT         = $0100
CON_IN          = $0101
CON_STATUS      = $0102

.export BDOS816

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
OSF:            .res    2              ; OSCALL's function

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
                LDA     #$FF           ; a function GW1 hasn't
                TAX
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
                PHA
                LDA     LNP
                STA     BP
                LDA     LNP+1
                STA     BP+1
                LDA     LNN
                CMP     (BP)          ; full: dropped
                PLA
                BCS     @next
                PHA
                LDA     LNN
                CLC
                ADC     #2
                TAY
                PLA
                STA     (BP),Y
                INC     LNN
                OSC     CON_OUT
                BRA     @next
@bs:            LDA     LNN
                BEQ     @next
                DEC     LNN
                LDA     #8
                OSC     CON_OUT
                LDA     #' '
                OSC     CON_OUT
                LDA     #8
                OSC     CON_OUT
                BRA     @next
@end:           OSC     CON_OUT        ; the CR, as function 10 echoes it
                LDA     LNP
                STA     BP
                LDA     LNP+1
                STA     BP+1
                LDY     #1
                LDA     LNN
                STA     (BP),Y
                BRL     @zero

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
