; GW-BASIC's own screen and keyboard under OODOS 2.x (stage GW3: hw/future/gwbasic2.md, section 3, "Start-up and the
; two modes", "The text screen", "The keyboard", "DEF SEG"; section 5, the trap poll). The project's own.
;
; 1.x's text screen (P6) and keyboard (P6's key.s, the resident EVPOLL) are kept; what they stood on, OOLIB's event
; area and function 83's port to the card, is replaced here by 2.x's video and input groups, in bank B with P6:
;
;   SCRSTR    start-up (P2's GWINIT): VID_OPEN; the font (the console's 8x16, built in: the owner's answer 5 (a)) on
;             a surface of its own, copied in through the aperture and unmapped; SCREEN 0's eight pages each a
;             surface (VFMT_I8, 160 x 30: 80 x 30 cells; 40 columns use the first 2,400 bytes), each mapped into
;             the aperture for good, so P6 writes their cells there; IN_OPEN of the keys with INO_TAKE (and,
;             GW5, the game port and the sound card's events); the repeat at 500 ms and every 33 ms, and Caps Lock
;             on where the card's firmware has it (IN_CONFIG). SCRMOD bit 7 set. Anything refused (no video card,
;             the display or the keyboard held, no card memory): what was taken given back, SCRMOD 0, the
;             console's mode (GW2's)
;   DMV816    P6's DMCALL: DMB's run (+1-3 the source, +4-6 the destination, +7-8 the length; the operation byte
;             not looked at) moved by the CPU, ascending, so a run copied onto itself 2 bytes on repeats its first
;             cell (P6's FILL) and one copied up over itself is exact (its scroll)
;   VSH816    P6's VSHOW: A the layer's CONFIG (VLT_TEXT80 or VLT_TEXT40, with VCF_BLINK), X the visual page, Y the
;             rows (25: centred, VSCROLL 440, as 1.x; else 30): VID_LAYER on layer 0 over the font; the border (P6's
;             BRDC, an index into the program's palette, the console's colours) by VID_DISPLAY
;   EVP816    the resident EVPOLL's: the input queue read an event at a time (IN_READ; with EVWAIT set the first
;             read waits, so a wait for a key sleeps: the plan's section 5), each key pressed or repeated by the
;             card to P6's KEYEV. A $80 back for a break (^C), else 0. (GW5) Other kinds to P7's EVP7: the game
;             port's buttons (STRIG) and the sound card's events (ON PLAY)
;   INRDW     one event into EVB, waited for (P6's KPAUSE, ^S); C set if the call failed
;   KLED816   P6's KLEDS: A's bit 1 Caps Lock's light; Num Lock's on (IN_CONFIG's ICB_LEDS)
;   DSB816    P5's DSBYTE (PEEK and POKE with DEF SEG, the owner's answer 14): segment 0 the workspace's byte, any
;             offset; a 20-bit address in &H80000-&H8FFFF (segments &H8000-&H8FFF, as 1.x), &HB8000-&HBFFFF or
;             &HB0000-&HB7FFF (a PC's &HB800 and &HB000) the active page's byte at its offset there, below the
;             page's reach (P6's SCPAGP); anything else, and the page in the console's mode, Illegal function call
;
; The blocks the calls take are this layer's far RAM (816/scrram.s, out of the workspace); OSX (816/bdos.s) makes
; each call.

.include "gwbasic.inc"
.include "os2.inc"
.include "p6/p6.inc"

.smart

.export SCRSTR, DMV816, VSH816, EVP816, INRDW, KLED816, DSB816
.import OSX, OSF, OSA, OSY, OSR, EVP7, SCRMOD, SAVSEG, FCERR, KEYEV, DMB, SCPAGP, GGRP
; (the far RAM's names: bank A's link's, which tools/gw816.py's asym gives bank B as far values)
.import FONTH: far, PGH: far, PGAL: far, PGAM: far, PGAB: far, VBLK: far, IRB: far, EVB: far, ICB: far
.import EVWAIT: far, DSV: far, DSDIR: far, DSO: far
.import G8CGA, G8DS

PAGES           = 8
FONTSZ          = 4096                 ; 256 characters of 16 bytes
PGW             = 160                  ; a page's surface: 80 cells of 2 bytes a row,
PGROWS          = 30                   ;   30 rows
REPEAT          = $10                  ; ICB_REPEAT: after 500 ms ((1 + 1) x 250), every 33 ms ((0 + 1) x 33)

; OSB fn, blk: OS_CALL fn, A a block in this layer's far RAM, Y its bank (OSX: C and OSR the call's). 8 bits.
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

; --- SCRSTR -------------------------------------------------------------------------------------------------------

SCRSTR:         STZ     SCRMOD
                STZ     OSA            ; VID_OPEN, A 0
                STZ     OSA+1
                OSV     VID_OPEN
                BCC     :+
                RTS                    ; no card, or the display held: the console's mode
:               REP     #$30           ; no surfaces yet
                LDA     #0
                STA     f:FONTH
                LDX     #2 * PAGES - 2
:               STA     f:PGH,X
                DEX
                DEX
                BPL     :-
                SEP     #$30
                LDA     #16            ; the font: 16 x 256 bytes, a character's 16 rows in a row
                LDX     #0
                LDY     #0             ; (256)
                JSR     VALLOC
                BCC     :+
                JMP     SFAIL
:               STA     f:FONTH
                XBA
                STA     f:FONTH + 1
                XBA
                JSR     VMAP           ; mapped, the font copied in from the code bank, unmapped
                BCC     :+
                JMP     SFAIL
:               STA     DMB + 4
                STX     DMB + 5
                STY     DMB + 6
                LDA     #<FONT
                STA     DMB + 1
                LDA     #>FONT
                STA     DMB + 2
                PHK
                PLA
                STA     DMB + 3
                LDA     #<FONTSZ
                STA     DMB + 7
                LDA     #>FONTSZ
                STA     DMB + 8
                JSR     DMV816
                LDA     f:FONTH
                STA     OSA
                LDA     f:FONTH + 1
                STA     OSA+1
                OSV     VID_UNMAP
                LDX     #0             ; the pages: each made (zeroed) and mapped, and kept so
@pg:            PHX                    ; (the page)
                LDA     #PGW
                LDX     #VSF_CLEAR
                LDY     #PGROWS
                JSR     VALLOC
                BCS     @mf
                PLX
                PHX
                PHA                    ; its number, at PGH + 2 x the page
                TXA
                ASL     A
                TAX
                PLA
                STA     f:PGH,X
                XBA
                STA     f:PGH + 1,X
                XBA
                JSR     VMAP           ; A/X/Y its address
                BCS     @mf
                STA     f:DSO
                TXA
                STA     f:DSO + 1
                TYA
                STA     f:DSO + 2
                PLX
                LDA     f:DSO
                STA     f:PGAL,X
                LDA     f:DSO + 1
                STA     f:PGAM,X
                LDA     f:DSO + 2
                STA     f:PGAB,X
                INX
                CPX     #PAGES
                BCC     @pg
                JSR     INOPEN         ; the keys, kept from the console (GW5: and the game port, the sound card)
                BCS     SFAIL
                LDA     #ICB_SIZE      ; the repeat, and Caps Lock on (ICW_CAPS, where the card's firmware has it);
                LDX     #ICW_REPEAT | ICW_CAPS ; refused, the repeat alone
                JSR     ICFG
                BCC     :+
                LDA     #12
                LDX     #ICW_REPEAT
                JSR     ICFG
:               JSR     G8CGA          ; (GW4) no graphics surfaces yet; the console's 16 colours, for their palettes
                LDA     #$80           ; GW-BASIC's own screen
                STA     SCRMOD
                RTS
@mf:            PLX
                ; (on into SFAIL)

; SFAIL: something refused after VID_OPEN: every surface made freed, the display given back; the console's mode.
SFAIL:          SEP     #$30
                LDX     #2 * PAGES     ; (2 x PAGES: the font)
@f:             CPX     #2 * PAGES
                BNE     :+
                LDA     f:FONTH
                STA     OSA
                LDA     f:FONTH + 1
                BRA     @h
:               LDA     f:PGH,X
                STA     OSA
                LDA     f:PGH + 1,X
@h:             STA     OSA+1
                ORA     OSA
                BEQ     :+
                PHX
                OSV     VID_FREE
                PLX
:               DEX
                DEX
                BPL     @f
                OSV     VID_CLOSE
                STZ     SCRMOD
                RTS

; VALLOC: A the width, Y the height (0: 256), X VSF_ flags (VSF_MAPPABLE added): a VFMT_I8 surface; A (low) and B
; (high: XBA) its number, C set if refused.
VALLOC:         STA     f:VBLK + VSB_WIDTH
                TYA
                STA     f:VBLK + VSB_HEIGHT
                LDA     #0
                CPY     #0
                BNE     :+
                INC     A              ; 256
:               STA     f:VBLK + VSB_HEIGHT + 1
                TXA
                ORA     #VSF_MAPPABLE
                STA     f:VBLK + VSB_FLAGS
                LDA     #0
                STA     f:VBLK + VSB_WIDTH + 1
                STA     f:VBLK + VSB_FLAGS + 1
                STA     f:VBLK + VSB_LEN + 1
                STA     f:VBLK + VSB_FORMAT + 1
                LDA     #VSB_BLOCK
                STA     f:VBLK + VSB_LEN
                LDA     #VFMT_I8
                STA     f:VBLK + VSB_FORMAT
                OSB     VID_ALLOC, VBLK
                LDA     OSR + 1
                XBA
                LDA     OSR
                RTS

; VMAP: A (low) and B (high) a surface: mapped into the aperture; A, X and Y its address, low to bank. C set if
; refused.
VMAP:           STA     OSA
                XBA
                STA     OSA+1
                OSV     VID_MAP
                LDX     OSR + 1
                LDY     OSR + 2
                LDA     OSR
                RTS

; ICFG: A the block's length (14 with ICB_CAPS), X its ICW_ bits: IN_CONFIG with the repeat, Caps Lock on, Num Lock's
; light on; every other field 0, in range. C the call's.
ICFG:           STA     f:ICB + ICB_LEN
                TXA
                STA     f:ICB + ICB_WHICH
                LDA     #0
                STA     f:ICB + ICB_LEN + 1
                STA     f:ICB + ICB_WHICH + 1
                STA     f:ICB + ICB_LAYOUT
                STA     f:ICB + ICB_MOUSE
                STA     f:ICB + ICB_MAXX
                STA     f:ICB + ICB_MAXX + 1
                STA     f:ICB + ICB_MAXY
                STA     f:ICB + ICB_MAXY + 1
                STA     f:ICB + ICB_CAPS + 1
                LDA     #REPEAT
                STA     f:ICB + ICB_REPEAT
                LDA     #1             ; Num Lock's light
                STA     f:ICB + ICB_LEDS
                LDA     #ICC_ON
                STA     f:ICB + ICB_CAPS
                OSB     IN_CONFIG, ICB
                RTS

; --- DMV816 -------------------------------------------------------------------------------------------------------

; DMV816: DMB's run, by long pointers in GW-BASIC's direct page (PTR and T0-T2, kept: P6 runs from OUTDO, anywhere),
; a word at a time, then the odd byte. A, X and Y not kept; 8 bits back.
DMV816:         SEP     #$30
                LDX     #2
:               LDA     PTR,X
                PHA
                LDA     T0,X
                PHA
                LDA     DMB + 1,X
                STA     PTR,X
                LDA     DMB + 4,X
                STA     T0,X
                DEX
                BPL     :-
                REP     #$30
                LDX     DMB + 7
                LDY     #0
@w:             CPX     #2
                BCC     @t
                LDA     [PTR],Y
                STA     [T0],Y
                INY
                INY
                DEX
                DEX
                BRA     @w
@t:             SEP     #$20
                CPX     #0
                BEQ     :+
                LDA     [PTR],Y
                STA     [T0],Y
:               SEP     #$30
                LDX     #0
:               PLA
                STA     T0,X
                PLA
                STA     PTR,X
                INX
                CPX     #3
                BNE     :-
                RTS

; --- VSH816 -------------------------------------------------------------------------------------------------------

VSH816:         STA     f:VBLK + VLB_CONFIG
                LDA     #0
                STA     f:VBLK + VLB_CONFIG + 1
                STA     f:VBLK + VLB_LEN + 1
                STA     f:VBLK + VLB_LAYER
                STA     f:VBLK + VLB_LAYER + 1
                STA     f:VBLK + VLB_WHICH + 1
                STA     f:VBLK + VLB_FLAGS + 1
                STA     f:VBLK + VLB_HSCROLL
                STA     f:VBLK + VLB_HSCROLL + 1
                STA     f:VBLK + VLB_PALOFS
                STA     f:VBLK + VLB_PALOFS + 1
                LDA     #VLB_SIZE
                STA     f:VBLK + VLB_LEN
                LDA     #VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL
                STA     f:VBLK + VLB_WHICH
                LDA     #VLF_ON
                STA     f:VBLK + VLB_FLAGS
                LDA     f:FONTH
                STA     f:VBLK + VLB_TILE
                LDA     f:FONTH + 1
                STA     f:VBLK + VLB_TILE + 1
                LDA     #0             ; 30 rows from the top; 25 centred, 40 lines above and below: VSCROLL 440, the
                STA     f:VBLK + VLB_VSCROLL ; layer's rows 26-30 the bands (P6's BANDS)
                STA     f:VBLK + VLB_VSCROLL + 1
                CPY     #25
                BNE     :+
                LDA     #<440
                STA     f:VBLK + VLB_VSCROLL
                LDA     #>440
                STA     f:VBLK + VLB_VSCROLL + 1
:               TXA                    ; the visual page's surface
                ASL     A
                TAX
                LDA     f:PGH,X
                STA     f:VBLK + VLB_MAP
                LDA     f:PGH + 1,X
                STA     f:VBLK + VLB_MAP + 1
                LDA     #VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS
                STA     f:VBLK + VLB_WHICH
                LDA     GMOD           ; (GW4) a graphics mode: layer 1, over them, in their palette group (P5's
                BEQ     :+             ; GGRP), as 1.x's TXMODE
                LDA     #1
                STA     f:VBLK + VLB_LAYER
                LDA     GGRP
                STA     f:VBLK + VLB_PALOFS
:               OSB     VID_LAYER, VBLK
                LDA     GMOD           ; SCREEN 0: layer 1 off (the graphics' text's, if it was)
                BNE     :+
                LDA     #1
                STA     f:VBLK + VLB_LAYER
                LDA     #VLW_ON
                STA     f:VBLK + VLB_WHICH
                LDA     #0
                STA     f:VBLK + VLB_FLAGS
                OSB     VID_LAYER, VBLK
:
                LDA     #VDB_SIZE      ; the border
                STA     f:VBLK + VDB_LEN
                LDA     #VDW_BORDER
                STA     f:VBLK + VDB_WHICH
                LDA     BRDC
                AND     #$0F
                STA     f:VBLK + VDB_BORDER
                LDA     #0
                STA     f:VBLK + VDB_LEN + 1
                STA     f:VBLK + VDB_WHICH + 1
                STA     f:VBLK + VDB_FLAGS
                STA     f:VBLK + VDB_FLAGS + 1
                STA     f:VBLK + VDB_BORDER + 1
                STA     f:VBLK + VDB_SPRIMG
                STA     f:VBLK + VDB_SPRIMG + 1
                OSB     VID_DISPLAY, VBLK
                RTS

; INOPEN (GW5): IN_OPEN of the keys with INO_TAKE, the game port's buttons (STRIG's) and the sound card's events
; (ON PLAY's) with them; refused, the keys alone (GW3's). C set if that is refused too.
INOPEN:         LDA     #<(INK_KEY | INK_GAME | INK_SOUND | INO_TAKE)
                STA     OSA
                LDA     #>(INK_KEY | INK_GAME | INK_SOUND | INO_TAKE)
                STA     OSA+1
                OSV     IN_OPEN
                BCC     :+
                LDA     #<(INK_KEY | INO_TAKE)
                STA     OSA
                LDA     #>(INK_KEY | INO_TAKE)
                STA     OSA+1
                OSV     IN_OPEN
:               RTS

; --- EVP816, INRDW, INRD1 -----------------------------------------------------------------------------------------

EVP816:         JSR     INRD1
                LDA     #0             ; (a wait only for the first)
                STA     f:EVWAIT
                BCS     @none
                LDA     OSR
                BEQ     @none
                LDA     f:EVB + IE_KIND
                CMP     #IEK_KEY
                BEQ     :+
                JSR     EVP7           ; (GW5) another kind: P7's, A the kind (the game port's, the sound card's)
                BRA     EVP816
:
                LDA     f:EVB + IE_FLAGS
                AND     #IEF_UP
                BNE     EVP816         ; a release
                LDA     f:EVB + IE_MODS
                TAX
                LDA     f:EVB + IE_CODE
                JSR     KEYEV          ; (its $40, 1.x's own repeat, not wanted: the card repeats)
                ASL     A
                BCC     EVP816
                LDA     #$80           ; the break
                RTS
@none:          LDA     #0
                RTS

; INRDW: one event into EVB, waited for. INRD1: one if there is one (EVWAIT nonzero: waited for). OSR the count, C set
; if the call failed.
INRDW:          LDA     #1
                STA     f:EVWAIT
INRD1:          LDA     #IRB_SIZE
                STA     f:IRB + IRB_LEN
                LDA     #<EVB
                STA     f:IRB + IRB_BUF
                LDA     #>EVB
                STA     f:IRB + IRB_BUF + 1
                LDA     #^EVB
                STA     f:IRB + IRB_BUF + 2
                LDA     #1
                STA     f:IRB + IRB_MAX
                LDA     #0
                STA     f:IRB + IRB_LEN + 1
                STA     f:IRB + IRB_BUF + 3
                STA     f:IRB + IRB_MAX + 1
                STA     f:IRB + IRB_FLAGS + 1
                LDA     f:EVWAIT
                BEQ     :+
                LDA     #<IRF_WAIT
:               STA     f:IRB + IRB_FLAGS
                OSB     IN_READ, IRB
                RTS

; --- KLED816 ------------------------------------------------------------------------------------------------------

KLED816:        AND     #$02           ; Caps Lock's light, bit 1
                ORA     #$01           ; Num Lock's on (the keypad gives digits)
                PHA
                LDA     #12
                LDX     #ICW_LEDS
                JSR     ICFG           ; (the call made with Num Lock's alone, then again with A's)
                PLA
                STA     f:ICB + ICB_LEDS
                OSB     IN_CONFIG, ICB
                RTS

; --- DSB816 -------------------------------------------------------------------------------------------------------

; DSB816: A the byte (a POKE's), C set a POKE; RDL/RDH the offset, SAVSEG the segment. A the byte back (a PEEK's).
DSB816:         STA     f:DSV
                LDA     #0
                ROR     A
                STA     f:DSDIR        ; bit 7: a POKE
                LDA     SAVSEG
                ORA     SAVSEG+1
                BNE     @seg
                LDA     f:DSDIR        ; segment 0: the workspace's byte
                BMI     :+
                LDA     (RDL)
                RTS
:               LDA     f:DSV
                STA     (RDL)
                RTS
@seg:           LDA     SAVSEG+1       ; the 20-bit address: the segment x 16 + the offset, wrapping at 1 MB
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                STA     f:DSO + 2
                REP     #$20
                LDA     SAVSEG
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                CLC
                ADC     RDL
                STA     f:DSO
                SEP     #$20
                LDA     f:DSO + 2
                ADC     #0
                AND     #$0F
                CMP     #$08           ; &H80000-&H8FFFF: the page's offset the low 16 bits
                BEQ     @scr
                CMP     #$0B           ; &HB8000-&HBFFFF less &H8000; &HB0000-&HB7FFF as it is
                BNE     @fc
                LDA     f:DSO + 1
                AND     #$7F
                STA     f:DSO + 1
@scr:           BIT     SCRMOD         ; the console's mode: no page
                BPL     @fc
                LDA     GMOD           ; (GW4) a graphics mode: its page (816/gfx.s)
                BEQ     :+
                JMP     G8DS
:
                LDA     f:DSDIR        ; C: a POKE (SCPAGP forgets the cache)
                ASL     A
                JSR     SCPAGP         ; A/X/Y the active page's address, GXT its reach
                STA     DMB + 1
                STX     DMB + 2
                STY     DMB + 3
                REP     #$20
                LDA     f:DSO          ; the offset below the reach
                CMP     GXT
                BCS     @fc16
                CLC
                ADC     DMB + 1
                STA     DMB + 1
                SEP     #$20
                LDA     DMB + 3
                ADC     #0
                STA     DMB + 3
                LDA     #<DSV          ; DSV the other end, one byte
                STA     DMB + 4
                LDA     #>DSV
                STA     DMB + 5
                LDA     #^DSV
                STA     DMB + 6
                LDA     #1
                STA     DMB + 7
                STZ     DMB + 8
                LDA     f:DSDIR
                BPL     @mv            ; a PEEK: from the page to DSV
                LDX     #2             ; a POKE: the other way
:               LDA     DMB + 1,X
                PHA
                LDA     DMB + 4,X
                STA     DMB + 1,X
                PLA
                STA     DMB + 4,X
                DEX
                BPL     :-
@mv:            JSR     DMV816
                LDA     f:DSV
                RTS
@fc16:          SEP     #$20
@fc:            JMP     FCERR

.rodata
; The console's font, IBM VGA 8x16 (oo2/font/vga8x16.bin, as BOOT.BIN carries it), CC BY-SA 4.0: its credit and
; licence in oo2/font/README.md, named in this directory's LICENSE (the owner's answer 5 (a)).
FONT:           .incbin "../../oo2/font/vga8x16.bin"
.assert * - FONT = FONTSZ, error, "the font isn't 4,096 bytes"
