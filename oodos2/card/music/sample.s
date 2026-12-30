; sample.s: SAMPLE.SID, the card's sample SID tune (OODOS 2.18, oodos issue 291), SYSTEM:/Documents/Music.
; Copyright (c) 2026 Jefferson J. Hunt. Released under the MIT License (the repository's LICENSE).
;
; A PSID (version 2) of one song: this player, our own, and tune.inc, the song mkmusic.py writes from the one the
; MOD plays (its lead, bass and drum; the hat left out). Assembled for the 6502 by oocc's ca65 and linked by its ld65
; with sid.cfg, which puts the header first, then the load address, then the code at $1000 (oodos2/Makefile):
;
;   ca65 --cpu 6502 -I OUT -o OUT/sample.o sample.s && ld65 -C sid.cfg -o OUT/SAMPLE.SID OUT/sample.o
;
; init ($1000) silences the SID and sets each voice's waveform, envelope and the volume; play ($1003), called 50
; times a second (the PAL frame), counts SPEED calls a row, as the MOD's speed 6 does, and at each row gives each
; voice its note from tune.inc's row: 0 nothing new, 1 the note let go (the gate cleared), else a new note, struck
; (the gate cleared, the frequency set, the gate set). At the song's end it starts again. Its zero page is $FB-$FD.

SID     = $D400
SPEED   = 6
ptr     = $FB                           ; the row (a word)
tick    = $FD                           ; calls left in this row

.macro  text s
        .byte s
        .res 32 - .strlen(s), 0
.endmacro

.segment "HEADER"
        .byte "PSID"
        .byte 0, 2                      ; version 2
        .byte 0, $7C                    ; the data's offset
        .byte 0, 0                      ; the load address: the data's first two bytes
        .byte >init, <init
        .byte >play, <play
        .byte 0, 1                      ; one song
        .byte 0, 1                      ; the first
        .byte 0, 0, 0, 0                ; the speed: the frame (50 Hz), for every song
        text "OODOS 2.18 sample"
        text "Jefferson J. Hunt, MIT License"
        text "2026 Jefferson J. Hunt"
        .byte $00, $14                  ; flags: PAL, the 6581
        .byte 0, 0                      ; no start page, no page length
        .byte 0, 0                      ; (reserved)

.segment "LOADADDR"
        .word init

.code
init:   jmp     start
play:   jmp     step

start:  lda     #0
        ldx     #$18
@clr:   sta     SID,x
        dex
        bpl     @clr
        ldx     #2
@voice: ldy     voff,x
        lda     ad,x
        sta     SID+5,y
        lda     sr,x
        sta     SID+6,y
        lda     #$00
        sta     SID+2,y                 ; the pulse's width: $0800, half (the lead's; the others don't use it)
        lda     #$08
        sta     SID+3,y
        dex
        bpl     @voice
        lda     #$0F
        sta     SID+$18                 ; the volume, all of it
        jsr     rewind
        lda     #1
        sta     tick
        rts

rewind: lda     #<song
        sta     ptr
        lda     #>song
        sta     ptr+1
        rts

step:   dec     tick
        bne     @done
        lda     #SPEED
        sta     tick
        ldx     #0
@voice: txa
        tay
        lda     (ptr),y
        beq     @next                   ; 0: nothing new
        ldy     voff,x
        pha
        lda     wave,x
        sta     SID+4,y                 ; the gate cleared: the note let go
        pla
        cmp     #1
        beq     @next                   ; 1: only that
        sty     ysave
        tay
        lda     freq_lo-2,y
        pha
        lda     freq_hi-2,y
        ldy     ysave
        sta     SID+1,y
        pla
        sta     SID,y
        lda     wave,x
        ora     #1
        sta     SID+4,y                 ; the gate set: struck
@next:  inx
        cpx     #3
        bne     @voice
        clc                             ; the next row
        lda     ptr
        adc     #3
        sta     ptr
        bcc     @end
        inc     ptr+1
@end:   lda     ptr
        cmp     #<song_end
        bne     @done
        lda     ptr+1
        cmp     #>song_end
        bne     @done
        jsr     rewind
@done:  rts

voff:   .byte   0, 7, 14                ; each voice's registers
wave:   .byte   $40, $10, $80           ; pulse (the lead), triangle (the bass), noise (the drum)
ad:     .byte   $09, $08, $00           ; attack and decay
sr:     .byte   $A6, $C4, $00           ; sustain and release
ysave:  .byte   0

        .include "tune.inc"
