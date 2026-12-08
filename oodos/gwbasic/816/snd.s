; GW-BASIC's sound under OODOS 2.x (stage GW5: hw/future/gwbasic2.md, section 3, "Sound: SOUND, PLAY, BEEP, ON PLAY";
; the owner's answer 10). The project's own.
;
; P7's SOUND, PLAY, BEEP and ON PLAY (p7/sound.s, p7/play.s, p7/event.s) are 1.x's: they build their own note blocks
; for the sound card's music sequencer, one voice, the tone generator. On the OO-1 OOLIB's music (lib/mu.s, on
; function 82) took them to the card; here the same calls, with mu.s's registers and returns, are made on 2.x's
; sound group (group $11), so P7 is unchanged. The OO-2's card keeps revision 3's note block and its music
; commands; what 2.x adds is holding the card, and handles where revision 3 had slots.
;
;   SNHOLD    the card held: SND_OPEN, once. GW-BASIC holds it from its first SOUND, PLAY or BEEP until it ends
;             (SYSTEM: OODOS gives it back), the owner's answer 10, so music plays on after END, for CONT. C set,
;             and nothing held, if it is refused (no card: E_NODEV; another program holds it: E_BUSY)
;   MU_INIT   music begun (SNHOLD); PE_STATE if begun already, PE_REFUSED if the card can't be held
;   MU_QUIT   music stopped (MUSIC_STOP) and every block freed; begun no longer (the card still held)
;   MU_STOP   the same, music still begun (SOUND x,0, the break)
;   MU_BLOCK  A/X a block (+0-1 a note block's address in the workspace's bank, +2-3 its length): the blocks done
;             freed first (RECLAIM); the block loaded (SND_LOAD's SOP_MUSIC_LOAD: OODOS's handle) and queued behind
;             what plays (SOP_MUSIC_PLAY, flags 1); its handle kept, oldest first (HQ), until it is done. PE_FULL
;             with 32 objects (E_FULL) or the card's queue full (E_BUSY); PE_REFUSED for anything else
;   MU_COUNT  A the notes waiting on voice 0 (MUSIC_STATUS's +2-3, held at 255), X music's state (0 stopped, 1
;             playing, 2 paused); A = X = 0 if the card can't be asked
;   MU_THRESH A n: SOP_MUSIC_THRESH, a MUSIC_COUNT event as the notes waiting fall from n to n - 1 (0 off)
;   BEEP816   P7's BELLP (BEEP, and ^G on the screen): the card's tone generator, SOP_BEEP, 800 Hz for 250 ms at
;             the card's own volume, as 1.x's function 82 SN_BEEP; the card held first (BEEP is a first sound too).
;             If it can't be held, OODOS's own bell (a BEL to the console: the card's 880 Hz, whoever holds it)
;   SLEEP1    TM_SLEEP for 1 ms: P7's waits for room (WAITQ, FLUSH) between their looks at the card's count
;   GPSTAT    IN_STATUS into ISB (816/devram.s): the game port's buttons now (ISB_GAME) and its four paddles
;             (ISB_PADDLES), STICK's and STRIG's (P7's event.s; the plan's "STICK and STRIG"); 0s if refused
;
; Each MU_ returns as mu.s's: carry clear and A 0, or carry set and A an error (PE_). A, X and Y used.
;
; The handles. MUSIC_PLAY can free a block at its end (flags bit 1), but OODOS isn't told, so the handle would stay
; GW-BASIC's, and OODOS lends 32 at once. So a block's handle is kept until MUSIC_STATUS says the block is done:
; the card's blocks live are the one playing and those queued behind it (+0 not stopped, +1 the queue), the newest
; of those loaded; the older ones are freed (SND_FREE) before each load. ROOM's rule (32 notes, each block one note
; at least) keeps the blocks live at 32 or fewer.

.include "gwbasic.inc"
.include "os2.inc"

.export MU_INIT, MU_QUIT, MU_STOP, MU_BLOCK, MU_COUNT, MU_THRESH, BEEP816, SLEEP1, SNHOLD, GPSTAT
.import OSX, OSF, OSA, OSY, OSR
.import ISB: far
.import SNH: far, SNON: far, HQ: far, HQN: far, SNLB: far, SNCB: far, SNARG: far, SNST: far, SNLIVE: far

PE_STATE        = 3                    ; OOLIB's (include/oolib.inc), as P7 tests them
PE_REFUSED      = 4
PE_FULL         = 5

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
; OSV fn: OS_CALL fn, A OSA (the caller's), Y 0. 8 bits.
.macro  OSV     fn
                LDA     #<fn
                STA     OSF
                LDA     #>fn
                STA     OSF+1
                STZ     OSY
                STZ     OSY+1
                JSR     OSX
.endmacro

.code

; --- holding the card -----------------------------------------------------------------------------------------------

SNHOLD:         LDA     f:SNH
                BNE     @ok
                STZ     OSA            ; SND_OPEN, A 0
                STZ     OSA+1
                OSV     SND_OPEN
                BCS     @x
                LDA     #1
                STA     f:SNH
                LDA     #0
                STA     f:HQN
                STA     f:SNON
@ok:            CLC
@x:             RTS

; --- MU_INIT, MU_QUIT, MU_STOP --------------------------------------------------------------------------------------

MU_INIT:        LDA     f:SNON
                BEQ     :+
                LDA     #PE_STATE
                SEC
                RTS
:               JSR     SNHOLD
                BCC     :+
                LDA     #PE_REFUSED
                RTS
:               LDA     #1
                STA     f:SNON
OK:             LDA     #0
                CLC
                RTS

MU_QUIT:        JSR     BEGUN
                BCS     QX
                LDA     #0
                STA     f:SNON
                BRA     MSTOP
MU_STOP:        JSR     BEGUN
                BCS     QX
; MSTOP: MUSIC_STOP (every queued block dropped), then every block's handle freed.
MSTOP:          LDA     #<SOP_MUSIC_STOP
                LDX     #0
                JSR     SNCMD
@f:             LDA     f:HQN
                BEQ     OK
                JSR     POPFREE
                BRA     @f
QX:             RTS

; BEGUN: C clear if music is begun; else C set and A PE_STATE.
BEGUN:          LDA     f:SNON
                BEQ     :+
                CLC
                RTS
:               LDA     #PE_STATE
                SEC
                RTS

; --- MU_BLOCK -------------------------------------------------------------------------------------------------------

MU_BLOCK:       STA     MUP            ; (gwbasic.inc's MUP: the block's pointer)
                STX     MUP+1
                JSR     BEGUN
                BCS     QX
                JSR     RECLAIM
                LDA     #SNL_SIZE      ; SND_LOAD: SOP_MUSIC_LOAD, its 6 arguments (OODOS fills in the handle and
                STA     f:SNLB + SNL_LEN ;   the length), the block's bytes in the workspace's bank
                LDA     #0
                STA     f:SNLB + SNL_LEN + 1
                STA     f:SNLB + SNL_OP + 1
                STA     f:SNLB + SNL_ARGLEN + 1
                STA     f:SNLB + SNL_ARGS + 3
                STA     f:SNLB + SNL_DATA + 3
                STA     f:SNLB + SNL_LENGTH + 2
                STA     f:SNLB + SNL_LENGTH + 3
                LDX     #5
:               STA     f:SNARG,X
                DEX
                BPL     :-
                LDA     #<SOP_MUSIC_LOAD
                STA     f:SNLB + SNL_OP
                LDA     #6
                STA     f:SNLB + SNL_ARGLEN
                LDA     #<SNARG
                STA     f:SNLB + SNL_ARGS
                LDA     #>SNARG
                STA     f:SNLB + SNL_ARGS + 1
                LDA     #^SNARG
                STA     f:SNLB + SNL_ARGS + 2
                LDA     (MUP)          ; the block's address
                STA     f:SNLB + SNL_DATA
                LDY     #1
                LDA     (MUP),Y
                STA     f:SNLB + SNL_DATA + 1
                PHB                    ;   in the workspace's bank
                PLA
                STA     f:SNLB + SNL_DATA + 2
                INY                    ; its length
                LDA     (MUP),Y
                STA     f:SNLB + SNL_LENGTH
                INY
                LDA     (MUP),Y
                STA     f:SNLB + SNL_LENGTH + 1
                OSB     SND_LOAD, SNLB
                BCC     :+
                CMP     #<E_FULL       ; 32 objects: room comes as blocks end
                BEQ     FULL
                BRA     REFUSED
:               LDA     OSR            ; the handle
                STA     f:SNARG
                LDA     OSR+1
                STA     f:SNARG+1
                LDA     #1             ; queued behind what plays (and played at once if nothing does)
                STA     f:SNARG+2
                LDA     #<SOP_MUSIC_PLAY
                LDX     #3
                JSR     SNCMD
                BCC     MBKEPT
                PHA                    ; refused: the block freed
                LDA     f:SNARG
                STA     OSA
                LDA     f:SNARG+1
                STA     OSA+1
                OSV     SND_FREE
                PLA
                CMP     #<E_BUSY       ; the card's queue full
                BEQ     FULL
REFUSED:        LDA     #PE_REFUSED
                SEC
                RTS
FULL:           LDA     #PE_FULL
                SEC
                RTS
MBKEPT:          LDA     f:HQN          ; its handle, the newest
                ASL     A
                TAX
                LDA     f:SNARG
                STA     f:HQ,X
                LDA     f:SNARG+1
                STA     f:HQ+1,X
                LDA     f:HQN
                INC     A
                STA     f:HQN
                JMP     OK

; RECLAIM: the blocks the card is done with freed: MUSIC_STATUS's live blocks (the one playing, if not stopped, and
; those queued) are the newest loaded; the rest, from the oldest, freed. Nothing freed if the card can't be asked.
RECLAIM:        JSR     MSTAT
                BCS     @x
                LDA     f:SNST         ; the state: 0 stopped
                BEQ     :+
                LDA     #1
:               CLC
                ADC     f:SNST + 1     ;   and the blocks queued
                STA     f:SNLIVE
@f:             LDA     f:SNLIVE
                CMP     f:HQN
                BCS     @x             ; as many kept as are live, or fewer
                JSR     POPFREE
                BRA     @f
@x:             RTS

; POPFREE: the oldest handle taken off HQ and freed (SND_FREE: 0 if the card had freed it already).
POPFREE:        LDA     f:HQ
                STA     OSA
                LDA     f:HQ+1
                STA     OSA+1
                LDX     #0             ; the rest down one
:               LDA     f:HQ+2,X
                STA     f:HQ,X
                INX
                CPX     #2 * 31
                BCC     :-
                LDA     f:HQN
                DEC     A
                STA     f:HQN
                OSV     SND_FREE
                RTS

; --- MU_COUNT, MU_THRESH --------------------------------------------------------------------------------------------

MU_COUNT:       JSR     MSTAT
                BCC     :+
                LDA     #0
                TAX
                RTS
:               LDA     f:SNST + 3     ; voice 0's notes waiting, held at 255
                BEQ     :+
                LDA     #$FF
                BRA     @n
:               LDA     f:SNST + 2
@n:             PHA
                LDA     f:SNST         ; the state
                TAX
                PLA
                CLC
                RTS

MU_THRESH:      TAX
                JSR     BEGUN
                BCS     @x
                TXA
                STA     f:SNARG
                LDA     #<SOP_MUSIC_THRESH
                LDX     #1
                JSR     SNCMD
                BCC     :+
                JMP     REFUSED
:               JMP     OK
@x:             RTS

; MSTAT: MUSIC_STATUS into SNST (24 bytes). C the call's.
MSTAT:          LDA     #<SOP_MUSIC_STATUS
                LDX     #0
                LDY     #SNR_MSTATUS
                JMP     SNCMDR

; --- BEEP816, SLEEP1 ------------------------------------------------------------------------------------------------

BEEP816:        JSR     SNHOLD
                BCS     @bell
                LDA     #<800
                STA     f:SNARG
                LDA     #>800
                STA     f:SNARG+1
                LDA     #<250
                STA     f:SNARG+2
                LDA     #>250
                STA     f:SNARG+3
                LDA     #0             ; the card's own volume
                STA     f:SNARG+4
                LDA     #<SOP_BEEP
                LDX     #5
                JMP     SNCMD
@bell:          LDA     #7             ; OODOS's bell
                STA     OSA
                STZ     OSA+1
                OSV     CON_OUT
                RTS

SLEEP1:         LDA     #1
                STA     OSA
                STZ     OSA+1
                OSV     TM_SLEEP
                RTS

GPSTAT:         LDA     #0
                LDX     #ISB_SIZE - 1
:               STA     f:ISB,X
                DEX
                BPL     :-
                LDA     #ISB_SIZE
                STA     f:ISB + ISB_LEN
                OSB     IN_STATUS, ISB
                BCC     :+
                LDA     #0             ; (refused: nothing pressed, the paddles 0)
                STA     f:ISB + ISB_GAME
                STA     f:ISB + ISB_PADDLES
                STA     f:ISB + ISB_PADDLES + 1
                STA     f:ISB + ISB_PADDLES + 2
                STA     f:ISB + ISB_PADDLES + 3
:               RTS

; --- SNCMD ----------------------------------------------------------------------------------------------------------

; SNCMD: SND_CMD's command A, its X bytes of arguments at SNARG, no reply. SNCMDR: Y bytes of reply into SNST. C set
; and A the error's low byte if refused.
SNCMD:          LDY     #0
SNCMDR:         PHA
                LDA     #SNC_SIZE
                STA     f:SNCB + SNC_LEN
                PLA
                STA     f:SNCB + SNC_OP
                TXA
                STA     f:SNCB + SNC_ARGLEN
                TYA
                STA     f:SNCB + SNC_RESLEN
                LDA     #0
                STA     f:SNCB + SNC_LEN + 1
                STA     f:SNCB + SNC_OP + 1
                STA     f:SNCB + SNC_ARGLEN + 1
                STA     f:SNCB + SNC_RESLEN + 1
                STA     f:SNCB + SNC_ARGS + 3
                STA     f:SNCB + SNC_RES + 3
                LDA     #<SNARG
                STA     f:SNCB + SNC_ARGS
                LDA     #>SNARG
                STA     f:SNCB + SNC_ARGS + 1
                LDA     #^SNARG
                STA     f:SNCB + SNC_ARGS + 2
                LDA     #0             ; no reply: RES 0
                CPY     #0
                BEQ     :+
                LDA     #<SNST
:               STA     f:SNCB + SNC_RES
                LDA     #0
                CPY     #0
                BEQ     :+
                LDA     #>SNST
:               STA     f:SNCB + SNC_RES + 1
                LDA     #0
                CPY     #0
                BEQ     :+
                LDA     #^SNST
:               STA     f:SNCB + SNC_RES + 2
                OSB     SND_CMD, SNCB
                RTS
