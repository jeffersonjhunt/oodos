; GW-BASIC's graphics under OODOS 2.x (stage GW4: hw/future/gwbasic2.md, section 3, "Graphics: SCREEN 1, 2,
; 10-13" and "DEF SEG, PEEK, POKE, BLOAD, BSAVE"). The project's own.
;
; 1.x's graphics (P5: p5/gfx.s the modes, p5/gfxoem.s the pixels, p5/gengrp.s and p5/advgrp.s the statements) are
; kept; what they stood on, OOLIB's gxmem (card memory by pages, slot 1 in W1, function 83's port) and P3's palette
; writes, is replaced here by 2.x's video group, in bank B with P5. A mode's page is a surface of GW-BASIC's own,
; made with the mode, mapped into the aperture for good (GAP, p5/gfx.s: the pixel routines reach its bytes by a long
; pointer, p5/p5.inc's GXA) and freed with it, so at most two surfaces are the graphics' (SCREEN 1's tiles and map)
; beside GW3's nine (the font and SCREEN 0's eight pages):
;
;   mode (GMODEV)   SCREEN   the surface(s)                             layer 0
;   1               1        tiles I8 32 x 1,001 (tile n at n x 32),     VLT_TILE, 4-bit 8 x 8 tiles, the map 64 wide;
;                            map I8 128 x 32 (64 x 32 entries)          VSCROLL 236 (200 lines centred in 240)
;   2               2        I1 640 x 480, each row drawn twice          VLT_MONO, VSCROLL 440 (400 lines centred)
;   3               10       I8 256 x 240                               VLT_BITMAP256
;   4               11       I4 512 x 480                               VLT_BITMAP512
;   5               12       I1 640 x 480                               VLT_MONO
;   6               13       I8 640 x 480 (rows of 640: the card's      VLT_BITMAP640
;                            pitch; 1.x's had 1,024)
;
;   G8MODE    A a mode (1-6), from P5's GMODE: the old mode's surfaces freed first (SCREEN 13's 300 KB and
;             SCREEN 11's don't fit the 512 KB aperture together), the new made (zeroed, VSF_MAPPABLE), SCREEN 1's map
;             written, the page mapped (GAP), the mode's palette set (G8PAL). C set if the card refuses (no card
;             memory, 32 surfaces, no aperture room): none kept, P6's SMODE goes to SCREEN 0
;   G8TEXT    SCREEN 0 again: the graphics' surfaces freed, entries 0-15 the console's colours again
;   G8LAY     layer 0 the mode's: A its CONFIG, X the mode, Y its PALOFS (P5's GGRP)
;   G8POFS    X a palette group: both layers' PALOFS (COLOR's palette in SCREEN 1)
;   G8CLR     the page cleared by the card (VOP_FILL), then mapped again: GAP afresh (a draw command takes a surface
;             back from the aperture)
;   G8BACK    A a CGA colour (0-15): palette entry 0, the backdrop, the console's colour A (P3's VCOLOR, COLOR's
;             background)
;   G8CGA     start-up (816/scr.s's SCRSTR, the display held): no graphics surfaces; the console's 16 colours
;             read (VID_PALGET), the program's palette being its copy of the console's
;   G8DS      DEF SEG's byte in a graphics mode (816/scr.s's DSB816): SCREEN 10-13 the page's own bytes below the
;             reach (P5's DSINFO); SCREEN 1 and 2 the PC's CGA layout (P5's DSGXY, GROWR, GROWW), its gaps
;             (&H1F40-&H1FFF, &H3F40-&H3FFF) bytes of the staging (GSTG) at their own offsets, as 1.x's bank 8
;   DSR816    BLOAD's and BSAVE's run (the home block's DSRUNH, p8/far4.s), checked whole: A the 24-bit address
;             P4 moves the bytes to or from (RDL, RDH, RBL). Segment 0 the workspace's bank, the run inside it; the
;             screen page's segments (&H8000-&H8FFF, &HB800, &HB000: DSB816's) the active page or the graphics'
;             page, the run below its reach: SCREEN 0's and 10-13's the page's own bytes in the aperture, SCREEN 1
;             and 2's the staging (GSTG), filled from the card first for a BSAVE (G8RUN); any other segment,
;             the console's mode, or a run past the reach, Illegal function call
;   DSP816    after BLOAD's BLDRUN (the home block's DSPUTH): a run staged for SCREEN 1 or 2, the bytes the file
;             gave (the run less the CX left; a file that ended early, its last record to its first ^Z, as 1.x's)
;             from the staging to the card (G8RUN)
;   GX_W1BACK OOLIB's, which P5 calls after drawing: nothing (no W1 to put back)
;
; The blocks and the staging are this layer's far RAM (816/scrram.s, out of the workspace).

.include "gwbasic.inc"
.include "os2.inc"
.include "p5/p5.inc"

.smart

.export G8MODE, G8TEXT, G8LAY, G8POFS, G8CLR, G8BACK, G8CGA, G8DS, DSR816, DSP816, GX_W1BACK
.import OSX, OSF, OSA, OSY, OSR, SCRMOD, FCERR, SCPAGP, TXBUF, DSBSV, DSGXY, DSA, DSINFO
.import VBLK: far, GSH: far, GSM: far, CGA16: far, PALB: far, GSTG: far, G8ARG: far, DSV: far, DSDIR: far, DSO: far
.import G8SC: far, G8K: far, G8N: far

DSR             = DBUFF + 23           ; p5/seed.s's DSGXY: the byte in the row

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
; LDH v: A (low) and X (high) a far word.
.macro  LDH     v
                LDA     f:v + 1
                TAX
                LDA     f:v
.endmacro

.code

GX_W1BACK:      RTS

; --- G8MODE, G8TEXT -----------------------------------------------------------------------------------------------

G8MODE:         BIT     SCRMOD         ; the console's mode: no graphics
                BMI     :+
                SEC
                RTS
:               STA     G8NM           ; (always another mode's: P6's SMODE)
                LDA     f:GSH          ; the old mode's freed first: SCREEN 13's 300 KB and another's
                ORA     f:GSH + 1      ;   don't fit the aperture together
                ORA     f:GSM
                ORA     f:GSM + 1
                PHA
                JSR     G8FREE
                PLA
                BEQ     :+
                JSR     G8VBL          ; (the card keeps a freed surface's memory till the vertical blank
                JSR     G8VBL          ;   after which no layer reads it: two)
:               STZ     G8NS
                STZ     G8NS + 1
                STZ     G8NP
                STZ     G8NP + 1
                LDX     G8NM           ; the page
                JSR     G8ALC
                BCC     :+
                JMP     @f
:
                LDA     OSR
                STA     G8NS
                LDA     OSR + 1
                STA     G8NS + 1
                LDA     G8NM
                CMP     #GM_TILE
                BNE     @m
                LDX     #0             ; SCREEN 1's map: made, mapped, written, unmapped
                JSR     G8ALC
                BCC     :+
                JMP     @f
:
                LDA     OSR
                STA     G8NP
                STA     OSA
                LDA     OSR + 1
                STA     G8NP + 1
                STA     OSA + 1
                OSV     VID_MAP
                BCC     :+
                JMP     @f
:
                LDA     OSR
                STA     T0
                LDA     OSR + 1
                STA     T1
                LDA     OSR + 2
                STA     T2
                JSR     G8TMAP
                LDA     G8NP
                STA     OSA
                LDA     G8NP + 1
                STA     OSA + 1
                OSV     VID_UNMAP
@m:             LDA     G8NS           ; the page, mapped for good
                STA     OSA
                LDA     G8NS + 1
                STA     OSA + 1
                OSV     VID_MAP
                BCC     :+
                JMP     @f
:
                LDA     OSR
                STA     GAP
                LDA     OSR + 1
                STA     GAP + 1
                LDA     OSR + 2
                STA     GAP + 2
                LDA     G8NS
                STA     f:GSH
                LDA     G8NS + 1
                STA     f:GSH + 1
                LDA     G8NP
                STA     f:GSM
                LDA     G8NP + 1
                STA     f:GSM + 1
                LDA     G8NM           ; the palette: SCREEN 10's and 13's own, else GW-BASIC's
                LDX     #1
                CMP     #GM_M10
                BEQ     :+
                CMP     #GM_M13
                BEQ     :+
                DEX
:               TXA
                JSR     G8PAL
                CLC
                RTS
@f:             LDA     G8NS           ; refused: the new ones freed
                LDX     G8NS + 1
                JSR     FREEH
                LDA     G8NP
                LDX     G8NP + 1
                JSR     FREEH
                SEC
                RTS

G8TEXT:         JSR     G8FREE
                LDA     #<CGA16        ; entries 0-15 the console's
                STA     T3
                LDA     #>CGA16
                STA     T4
                LDA     #^CGA16
                STA     T5
                LDA     #0
                LDX     #16
                LDY     #0
                JMP     PSET

; G8VBL: back at the start of the next vertical blank (VID_DRAW's VOP_VSYNC).
G8VBL:          LDA     #VWB_SIZE
                STA     f:VBLK + VWB_LEN
                LDA     #VOP_VSYNC
                STA     f:VBLK + VWB_OP
                LDA     #0
                STA     f:VBLK + VWB_LEN + 1
                STA     f:VBLK + VWB_OP + 1
                STA     f:VBLK + VWB_ARGLEN
                STA     f:VBLK + VWB_ARGLEN + 1
                STA     f:VBLK + VWB_ARGS
                STA     f:VBLK + VWB_ARGS + 1
                STA     f:VBLK + VWB_ARGS + 2
                STA     f:VBLK + VWB_ARGS + 3
                OSB     VID_DRAW, VBLK
                RTS

; G8FREE: the graphics' surfaces freed (GSH, GSM), and none kept.
G8FREE:         LDH     GSH
                JSR     FREEH
                LDH     GSM
                JSR     FREEH
                LDA     #0
                STA     f:GSH
                STA     f:GSH + 1
                STA     f:GSM
                STA     f:GSM + 1
                RTS

; FREEH: A (low) and X (high) a surface, 0 none: VID_FREE.
FREEH:          STA     OSA
                STX     OSA + 1
                ORA     OSA + 1
                BEQ     :+
                OSV     VID_FREE
:               RTS

; G8ALC: X a shape (0 SCREEN 1's map, 1-6 a mode's page): VID_ALLOC, zeroed and VSF_MAPPABLE. OSR the surface, C
; set if refused.
G8ALC:          LDA     CS G8F,X
                STA     f:VBLK + VSB_FORMAT
                TXA
                ASL     A
                TAX
                LDA     CS G8W,X
                STA     f:VBLK + VSB_WIDTH
                LDA     CS G8W + 1,X
                STA     f:VBLK + VSB_WIDTH + 1
                LDA     CS G8H,X
                STA     f:VBLK + VSB_HEIGHT
                LDA     CS G8H + 1,X
                STA     f:VBLK + VSB_HEIGHT + 1
                LDA     #VSB_BLOCK
                STA     f:VBLK + VSB_LEN
                LDA     #VSF_CLEAR | VSF_MAPPABLE
                STA     f:VBLK + VSB_FLAGS
                LDA     #0
                STA     f:VBLK + VSB_LEN + 1
                STA     f:VBLK + VSB_FORMAT + 1
                STA     f:VBLK + VSB_FLAGS + 1
                OSB     VID_ALLOC, VBLK
                RTS

; G8TMAP: SCREEN 1's map at the long address T0-T2: row r's columns 0-39 tile 40r + the column for r < 25, the rest
; the blank tile (1.x's TMAP's, written through the aperture). A map entry: the tile's bits 0-7, then its bits 8-9.
G8TMAP:         STZ     T3             ; the row
                STZ     T4             ; 40 x the row
                STZ     T5
@row:           LDA     T4
                STA     T6
                LDA     T5
                STA     T7
                LDX     #0
                LDY     #0
@col:           CPX     #40
                BCS     @bl
                LDA     T3
                CMP     #25
                BCS     @bl
                LDA     T6
                STA     [T0],Y
                INY
                LDA     T7
                STA     [T0],Y
                INY
                INC     T6
                BNE     @n
                INC     T7
                BRA     @n
@bl:            LDA     #<TILES
                STA     [T0],Y
                INY
                LDA     #>TILES
                STA     [T0],Y
                INY
@n:             INX
                CPX     #64
                BCC     @col
                CLC                    ; the next row, 128 bytes on
                LDA     T0
                ADC     #128
                STA     T0
                BCC     :+
                INC     T1
                BNE     :+
                INC     T2
:               CLC
                LDA     T4
                ADC     #40
                STA     T4
                BCC     :+
                INC     T5
:               INC     T3
                LDA     T3
                CMP     #32
                BCC     @row
                RTS

; --- The palette: G8PAL, G8BACK, G8CGA, PSET ----------------------------------------------------------------------

; G8PAL: A 0 GW-BASIC's palette (1.x's VPAL 1: the console's colours, then its groups: 17-19 SCREEN 1's palette 0,
; the console's 2, 4 and 6; 33-35 palette 1, its 3, 5 and 7; 49 SCREEN 2's, its 15; the rest black), else SCREEN 10's
; (VPAL 2: the console's 16, then entry 16 + 40r + 5g + b the OO-1's 6 x 8 x 5 levels); made in PALB, all 256 set.
G8PAL:          PHA
                LDX     #31            ; entries 0-15
:               LDA     f:CGA16,X
                STA     f:PALB,X
                DEX
                BPL     :-
                LDA     #<(PALB + 32)  ; T3-T5 entry 16 on
                STA     T3
                LDA     #>(PALB + 32)
                STA     T4
                LDA     #^(PALB + 32)
                STA     T5
                PLA
                BNE     @cube
                LDY     #0             ; GW-BASIC's: 16-255 black (480 bytes, two runs of 240)
                LDA     #0
:               STA     [T3],Y
                INY
                CPY     #240
                BCC     :-
                LDY     #0
                LDX     #240
:               JSR     @inc
                DEX
                BNE     :-
                LDA     #0
:               STA     [T3],Y
                INY
                CPY     #240
                BCC     :-
                LDX     #VGRPN - 1     ; the groups
@g:             LDA     CS PALSRC,X
                ASL     A
                TAY
                LDA     CS PALDST,X
                ASL     A
                PHX
                TAX
                PHX
                TYX
                LDA     f:CGA16,X
                STA     T0
                LDA     f:CGA16 + 1,X
                STA     T1
                PLX
                LDA     T0
                STA     f:PALB,X
                LDA     T1
                STA     f:PALB + 1,X
                PLX
                DEX
                BPL     @g
                BRA     @set
@cube:          STZ     T2             ; r
@r:             STZ     T0             ; g
@gg:            STZ     T1             ; b
@b:             LDX     T0             ; green high, blue low; then red
                LDA     CS LEVG,X
                LDX     T1
                ORA     CS LEVB,X
                STA     [T3]
                JSR     @inc
                LDX     T2
                LDA     CS LEVR,X
                STA     [T3]
                JSR     @inc
                INC     T1
                LDA     T1
                CMP     #5
                BCC     @b
                INC     T0
                LDA     T0
                CMP     #8
                BCC     @gg
                INC     T2
                LDA     T2
                CMP     #6
                BCC     @r
@set:           LDA     #<PALB
                STA     T3
                LDA     #>PALB
                STA     T4
                LDA     #^PALB
                STA     T5
                LDA     #0
                LDX     #0
                LDY     #1             ; 256
                JMP     PSET
@inc:           INC     T3             ; (PALB is in one bank: the segment never crosses one)
                BNE     :+
                INC     T4
:               RTS

G8BACK:         ASL     A              ; CGA16 + 2A
                CLC
                ADC     #<CGA16
                STA     T3
                LDA     #>CGA16
                ADC     #0
                STA     T4
                LDA     #^CGA16
                STA     T5
                LDA     #0
                LDX     #1
                LDY     #0
                JMP     PSET

G8CGA:          LDA     #0             ; no surfaces yet
                STA     f:GSH
                STA     f:GSH + 1
                STA     f:GSM
                STA     f:GSM + 1
                JSR     VPBSET
                LDA     #<CGA16
                STA     f:VBLK + VPB_BUF
                LDA     #>CGA16
                STA     f:VBLK + VPB_BUF + 1
                LDA     #^CGA16
                STA     f:VBLK + VPB_BUF + 2
                LDA     #0
                STA     f:VBLK + VPB_FIRST
                LDA     #16
                STA     f:VBLK + VPB_COUNT
                OSB     VID_PALGET, VBLK
                RTS

; PSET: VID_PALSET, A the first entry, X and Y the count (low, high), T3-T5 the entries.
PSET:           PHA
                JSR     VPBSET
                PLA
                STA     f:VBLK + VPB_FIRST
                TXA
                STA     f:VBLK + VPB_COUNT
                TYA
                STA     f:VBLK + VPB_COUNT + 1
                LDA     T3
                STA     f:VBLK + VPB_BUF
                LDA     T4
                STA     f:VBLK + VPB_BUF + 1
                LDA     T5
                STA     f:VBLK + VPB_BUF + 2
                OSB     VID_PALSET, VBLK
                RTS
VPBSET:         LDA     #VPB_SIZE
                STA     f:VBLK + VPB_LEN
                LDA     #0
                STA     f:VBLK + VPB_LEN + 1
                STA     f:VBLK + VPB_FIRST + 1
                STA     f:VBLK + VPB_COUNT + 1
                STA     f:VBLK + VPB_BUF + 3
                RTS

; --- G8LAY, G8POFS, G8CLR -----------------------------------------------------------------------------------------

G8LAY:          STA     f:VBLK + VLB_CONFIG
                TYA
                STA     f:VBLK + VLB_PALOFS
                TXA
                ASL     A
                TAY
                LDA     #0
                STA     f:VBLK + VLB_LEN + 1
                STA     f:VBLK + VLB_LAYER
                STA     f:VBLK + VLB_LAYER + 1
                STA     f:VBLK + VLB_WHICH + 1
                STA     f:VBLK + VLB_FLAGS + 1
                STA     f:VBLK + VLB_CONFIG + 1
                STA     f:VBLK + VLB_HSCROLL
                STA     f:VBLK + VLB_HSCROLL + 1
                STA     f:VBLK + VLB_PALOFS + 1
                STA     f:VBLK + VLB_TILE
                STA     f:VBLK + VLB_TILE + 1
                LDA     #VLB_SIZE
                STA     f:VBLK + VLB_LEN
                LDA     #VLW_ON | VLW_CONFIG | VLW_MAP | VLW_TILE | VLW_SCROLL | VLW_PALOFS
                STA     f:VBLK + VLB_WHICH
                LDA     #VLF_ON
                STA     f:VBLK + VLB_FLAGS
                TYX
                LDA     CS G8VS,X
                STA     f:VBLK + VLB_VSCROLL
                LDA     CS G8VS + 1,X
                STA     f:VBLK + VLB_VSCROLL + 1
                LDA     f:GSH          ; MAP the page; SCREEN 1's the map, its TILE the page
                STA     f:VBLK + VLB_MAP
                LDA     f:GSH + 1
                STA     f:VBLK + VLB_MAP + 1
                CPX     #2 * GM_TILE
                BNE     :+
                LDA     f:GSH
                STA     f:VBLK + VLB_TILE
                LDA     f:GSH + 1
                STA     f:VBLK + VLB_TILE + 1
                LDA     f:GSM
                STA     f:VBLK + VLB_MAP
                LDA     f:GSM + 1
                STA     f:VBLK + VLB_MAP + 1
:               OSB     VID_LAYER, VBLK
                RTS

G8POFS:         TXA
                STA     f:VBLK + VLB_PALOFS
                LDA     #0
                STA     f:VBLK + VLB_PALOFS + 1
                STA     f:VBLK + VLB_LEN + 1
                STA     f:VBLK + VLB_LAYER
                STA     f:VBLK + VLB_LAYER + 1
                STA     f:VBLK + VLB_WHICH + 1
                LDA     #VLB_SIZE
                STA     f:VBLK + VLB_LEN
                LDA     #VLW_PALOFS
                STA     f:VBLK + VLB_WHICH
                OSB     VID_LAYER, VBLK
                LDA     #1
                STA     f:VBLK + VLB_LAYER
                OSB     VID_LAYER, VBLK
                RTS

G8CLR:          LDA     GMODEV         ; FILL: the whole page, 0
                ASL     A
                TAX
                LDA     CS G8W,X
                STA     f:G8ARG + 6
                LDA     CS G8W + 1,X
                STA     f:G8ARG + 7
                LDA     CS G8H,X
                STA     f:G8ARG + 8
                LDA     CS G8H + 1,X
                STA     f:G8ARG + 9
                LDA     f:GSH
                STA     f:G8ARG
                LDA     f:GSH + 1
                STA     f:G8ARG + 1
                LDA     #0
                LDX     #2
:               STA     f:G8ARG,X
                INX
                CPX     #6
                BCC     :-
                STA     f:G8ARG + 10
                STA     f:G8ARG + 11
                LDA     #VWB_SIZE
                STA     f:VBLK + VWB_LEN
                LDA     #VOP_FILL
                STA     f:VBLK + VWB_OP
                LDA     #12
                STA     f:VBLK + VWB_ARGLEN
                LDA     #<G8ARG
                STA     f:VBLK + VWB_ARGS
                LDA     #>G8ARG
                STA     f:VBLK + VWB_ARGS + 1
                LDA     #^G8ARG
                STA     f:VBLK + VWB_ARGS + 2
                LDA     #0
                STA     f:VBLK + VWB_LEN + 1
                STA     f:VBLK + VWB_OP + 1
                STA     f:VBLK + VWB_ARGLEN + 1
                STA     f:VBLK + VWB_ARGS + 3
                OSB     VID_DRAW, VBLK
                LDA     f:GSH          ; mapped again
                STA     OSA
                LDA     f:GSH + 1
                STA     OSA + 1
                OSV     VID_MAP
                BCS     :+
                LDA     OSR
                STA     GAP
                LDA     OSR + 1
                STA     GAP + 1
                LDA     OSR + 2
                STA     GAP + 2
:               RTS

; --- G8DS ---------------------------------------------------------------------------------------------------------

; G8DS: DSB816's in a graphics mode: DSO the offset in the page, DSDIR bit 7 a POKE of DSV; A the byte back.
G8DS:           LDA     GMODEV
                CMP     #GM_M10
                BCC     @cga
                JSR     LINEAR         ; T0-T2 the byte, C set past the reach
                BCS     @fc
                LDA     f:DSDIR
                BMI     :+
                LDA     [T0]
                RTS
:               LDA     f:DSV
                STA     [T0]
                RTS
@fc:            JMP     FCERR
@cga:           LDA     f:DSO + 1      ; SCREEN 1 and 2: below &H4000
                CMP     #$40
                BCS     @fc
                STA     DSA + 1
                LDA     f:DSO
                STA     DSA
                JSR     DSGXY
                BCS     @gap
                JSR     MAPABS         ; the screen's point, whatever the viewport
                LDA     #1
                JSR     GPSETN
                LDA     #<G8B
                STA     PTR
                LDA     #>G8B
                STA     PTR + 1
                LDA     f:DSDIR
                BMI     :+
                JSR     GROWR
                LDA     G8B
                RTS
:               LDA     f:DSV
                STA     G8B
                JSR     GROWW
                LDA     f:DSV
                RTS
@gap:           LDA     f:DSO + 1      ; a gap: the staging's byte at its own offset
                TAX
                LDA     f:DSO
                JSR     STGAT
                LDA     f:DSDIR
                BMI     :+
                LDA     [T0]
                RTS
:               LDA     f:DSV
                STA     [T0]
                RTS

; LINEAR: SCREEN 10-13's page (P5's DSINFO: its first byte, its reach): T0-T2 the byte at DSO's offset; C set if
; past the reach (0: the whole 64 KB).
LINEAR:         JSR     DSINFO
                LDA     GXT
                ORA     GXT + 1
                BEQ     :+
                LDA     f:DSO
                CMP     GXT
                LDA     f:DSO + 1
                SBC     GXT + 1
                BCS     @x
:               CLC
                LDA     T0
                ADC     f:DSO
                STA     T0
                LDA     T1
                ADC     f:DSO + 1
                STA     T1
                LDA     T2
                ADC     #0
                STA     T2
                CLC
@x:             RTS

; STGAT: A (low) and X (high) an offset: T0-T2 the staging's byte there.
STGAT:          CLC
                ADC     #<GSTG
                STA     T0
                TXA
                ADC     #>GSTG
                STA     T1
                LDA     #^GSTG
                ADC     #0
                STA     T2
                RTS

; --- DSR816, DSP816, G8RUN ----------------------------------------------------------------------------------------

; DSR816: RDL/RDH the segment, RBL/RBH the offset, RCL/RCH the length (0: none). The run checked whole (Illegal
; function call, nothing moved, if refused); RDL, RDH and RBL its 24-bit start for P4.
DSR816:         LDA     #0
                STA     f:G8SC         ; nothing staged
                LDA     RDL
                ORA     RDH
                BNE     @seg
                LDA     RCL            ; segment 0: the workspace's bank, the run inside it (its last byte at $FFFF
                ORA     RCH            ; at most)
                BEQ     @ws
                CLC
                LDA     RBL
                ADC     RCL
                TAX
                LDA     RBH
                ADC     RCH
                BCC     @ws
                BNE     @fc
                CPX     #0
                BNE     @fc
@ws:            LDA     RBL
                STA     RDL
                LDA     RBH
                STA     RDH
                PHB
                PLA
                STA     RBL
                RTS
@fc:            JMP     FCERR
@seg:           BIT     SCRMOD         ; the screen page: the console's mode has none
                BPL     @fc
                LDA     RDH            ; the 20-bit address: the segment x 16 + the offset, wrapping at 1 MB
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                STA     T2
                LDA     RDL
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                STA     T0
                LDA     RDL
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                STA     T1
                LDA     RDH
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                ORA     T1
                STA     T1
                CLC
                LDA     T0
                ADC     RBL
                STA     T0
                LDA     T1
                ADC     RBH
                STA     T1
                LDA     T2
                ADC     #0
                AND     #$0F
                LDX     #$FF           ; &H80000-&H8FFFF: the page's offset the low 16 bits
                CMP     #$08
                BEQ     :+
                CMP     #$0B           ; &HB0000-&HBFFFF: its low 15 bits (&HB800's and &HB000's both)
                BNE     @fc
                LDX     #$7F
:               STX     T3             ; T3: the offset's last high byte
                TXA
                AND     T1
                STA     T1
                STA     f:DSO + 1      ; DSO: the offset in the page
                LDA     T0
                STA     f:DSO
                LDA     RCL            ; T4/T5: its last byte, the offset + the length - 1 (a length of 0: the
                ORA     RCH            ; offset), inside the region
                BNE     :+
                LDA     T0
                STA     T4
                LDA     T1
                STA     T5
                BRA     @in
:               SEC
                LDA     RCL
                SBC     #1
                STA     T4
                LDA     RCH
                SBC     #0
                STA     T5
                CLC
                LDA     T4
                ADC     T0
                STA     T4
                LDA     T5
                ADC     T1
                STA     T5
                BCS     @fc0           ; past 64 KB
@in:            LDA     T3
                CMP     T5
                BCC     @fc0           ; past the region
                LDA     GMODEV
                BEQ     @txt
                CMP     #GM_M10
                BCC     @cga
                JSR     DSINFO         ; SCREEN 10-13: the page's own bytes, below the reach
                JSR     REACH
                BCS     @fc0
                CLC
                LDA     T0
                ADC     f:DSO
                STA     RDL
                LDA     T1
                ADC     f:DSO + 1
                STA     RDH
                LDA     T2
                ADC     #0
                STA     RBL
                RTS
@fc0:           JMP     FCERR
@txt:           SEC                    ; SCREEN 0: the active page (the cache written back and forgotten)
                JSR     SCPAGP         ; A/X/Y its address, GXT its reach
                PHA
                JSR     REACH
                PLA
                BCS     @fc0
                CLC
                ADC     f:DSO
                STA     RDL
                TXA
                ADC     f:DSO + 1
                STA     RDH
                TYA
                ADC     #0
                STA     RBL
                RTS
@cga:           LDA     T5             ; SCREEN 1 and 2: the CGA page, below &H4000, staged at its own offset
                CMP     #$40
                BCS     @fc0
                LDA     f:DSO + 1
                STA     f:G8K + 1
                TAX
                LDA     f:DSO
                STA     f:G8K
                JSR     STGAT
                LDA     T0
                STA     RDL
                LDA     T1
                STA     RDH
                LDA     T2
                STA     RBL
                LDA     RCL
                STA     f:G8N
                LDA     RCH
                STA     f:G8N + 1
                LDA     #1
                STA     f:G8SC
                BIT     DSBSV          ; BSAVE's: the staging filled from the card first
                BPL     :+
                LDA     RDL            ; (the start kept)
                PHA
                LDA     RDH
                PHA
                LDA     RBL
                PHA
                LDA     RCL
                PHA
                LDA     RCH
                PHA
                SEC
                JSR     G8RUN
                PLA
                STA     RCH
                PLA
                STA     RCL
                PLA
                STA     RBL
                PLA
                STA     RDH
                PLA
                STA     RDL
:               RTS

; REACH: T4/T5 the run's last offset against GXT, the page's reach (0: the whole 64 KB): C set if not below it.
REACH:          LDA     GXT
                ORA     GXT + 1
                CMP     #1             ; (0: C clear)
                BCC     :+
                LDA     T4
                CMP     GXT
                LDA     T5
                SBC     GXT + 1
:               RTS

; DSP816: RCL/RCH the run's bytes BLDRUN didn't read.
DSP816:         LDA     f:G8SC
                BNE     :+
                RTS                    ; no run staged
:               LDA     #0
                STA     f:G8SC
                SEC                    ; G8N: the bytes read, the run less CX
                LDA     f:G8N
                SBC     RCL
                STA     f:G8N
                LDA     f:G8N + 1
                SBC     RCH
                STA     f:G8N + 1
                LDA     RCL
                ORA     RCH
                BEQ     @w             ; the whole run read
                SEC                    ; the file ended: its last record, G8N - 128 on (or 0), to its first ^Z
                LDA     f:G8N
                SBC     #128
                STA     T4
                LDA     f:G8N + 1
                SBC     #0
                STA     T5
                BCS     @z
                STZ     T4
                STZ     T5
@z:             LDA     T4             ; past the bytes read: no ^Z
                CMP     f:G8N
                LDA     T5
                SBC     f:G8N + 1
                BCS     @w
                CLC
                LDA     T4
                ADC     f:G8K
                PHA
                LDA     T5
                ADC     f:G8K + 1
                TAX
                PLA
                JSR     STGAT
                LDA     [T0]
                CMP     #26            ; ^Z
                BEQ     @end
                INC     T4
                BNE     @z
                INC     T5
                BRA     @z
@end:           LDA     T4
                STA     f:G8N
                LDA     T5
                STA     f:G8N + 1
@w:             CLC                    ; to the card
                ; (on into G8RUN)

; G8RUN: C set BSAVE's (the card's bytes to the staging), clear BLOAD's (the staging's to the card): G8K the run's
; first offset, G8N its bytes. In pieces along the rows (at most 80 bytes each) through TXBUF, the card's side by
; P5's GROWR or GROWW with PSET at the piece's point (DSGXY, MAPABS), 1.x's DSGRUN's; a gap is passed over (its
; bytes the staging's own).
G8RUN:          ROR     G8DIR
                LDA     f:G8K
                STA     G8RK
                LDA     f:G8K + 1
                STA     G8RK + 1
                LDA     f:G8N
                STA     G8RN
                LDA     f:G8N + 1
                STA     G8RN + 1
@p:             LDA     G8RN
                ORA     G8RN + 1
                BNE     :+
                RTS
:               LDA     G8RK
                STA     DSA
                LDA     G8RK + 1
                STA     DSA + 1
                JSR     DSGXY
                BCS     @gap
                SEC                    ; the piece: to the row's end, at most the rest
                LDA     #80
                SBC     DSR
                JSR     PMIN
                LDA     G8RK
                LDX     G8RK + 1
                JSR     STGAT
                BIT     G8DIR
                BMI     @save
                LDY     #0             ; BLOAD: the staging's bytes to TXBUF, then the card
:               LDA     [T0],Y
                STA     TXBUF,Y
                INY
                CPY     G8RP
                BCC     :-
                JSR     PCUR
                JSR     GROWW
                BRA     @n
@save:          LDA     T0             ; BSAVE: the card's to TXBUF, then the staging
                PHA
                LDA     T1
                PHA
                LDA     T2
                PHA
                JSR     PCUR
                JSR     GROWR
                PLA
                STA     T2
                PLA
                STA     T1
                PLA
                STA     T0
                LDY     #0
:               LDA     TXBUF,Y
                STA     [T0],Y
                INY
                CPY     G8RP
                BCC     :-
                BRA     @n
@gap:           SEC                    ; a gap, to its end: &H2000 - (k AND &H1FFF), 1-192
                LDA     #0
                SBC     DSA
                JSR     PMIN
@n:             CLC
                LDA     G8RK
                ADC     G8RP
                STA     G8RK
                BCC     :+
                INC     G8RK + 1
:               SEC
                LDA     G8RN
                SBC     G8RP
                STA     G8RN
                BCS     :+
                DEC     G8RN + 1
:               JMP     @p
; PMIN: G8RP the piece, A or the bytes left if fewer.
PMIN:           STA     G8RP
                LDA     G8RN + 1
                BNE     :+
                LDA     G8RN
                CMP     G8RP
                BCS     :+
                STA     G8RP
:               RTS
; PCUR: the piece's cursor (the screen's point DSGXY made), G8RP CGA bytes by PSET, PTR TXBUF.
PCUR:           JSR     MAPABS
                LDA     G8RP
                JSR     GPSETN
                JMP     GPTX

.segment "RODATA"
; G8ALC's shapes: 0 SCREEN 1's map, then modes 1-6's pages; layer 0's VSCROLL by mode (0 none).
G8W:            .word   128, 32, 640, 256, 512, 640, 640
G8H:            .word   32, TILES + 1, 480, 240, 480, 480, 480
G8F:            .byte   VFMT_I8, VFMT_I8, VFMT_I1, VFMT_I8, VFMT_I4, VFMT_I1, VFMT_I8
G8VS:           .word   0, 256 - 20, 480 - 40, 0, 0, 0, 0
; GW-BASIC's palette's groups: the console's CGA entries (PALSRC) to theirs (1.x's p3/vpal.s's).
PALSRC:         .byte   2, 4, 6, 3, 5, 7, 15
PALDST:         .byte   17, 18, 19, 33, 34, 35, 49
VGRPN           = * - PALDST
; SCREEN 10's levels, (v x 15 + n / 2) / n: red (n 5) in byte 1's low bits, green (n 7) in byte 0's high, blue (n 4)
; its low (1.x's).
LEVR:           .byte   0, 3, 6, 9, 12, 15
LEVG:           .byte   $00, $20, $40, $60, $90, $B0, $D0, $F0
LEVB:           .byte   0, 4, 8, 11, 15

.segment "BRAM"
G8NM:           .res    1              ; G8MODE's mode,
G8NS:           .res    2              ;   its new page
G8NP:           .res    2              ;   and SCREEN 1's new map
G8B:            .res    1              ; G8DS's byte, for GROWR and GROWW
G8DIR:          .res    1              ; G8RUN's: bit 7 a BSAVE
G8RK:           .res    2              ;   the piece's offset,
G8RN:           .res    2              ;   the bytes left,
G8RP:           .res    1              ;   the piece's
