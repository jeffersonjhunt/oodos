; zcrc.s: CRC-32 for ZIP and UNZIP (zcodec.h's crc_init and crc_add; OODOS 2.8: hw/future/shell-programs.md,
; section 5), in 65C816 assembly: zcore.c's C on the host, this on the OO-2. Copyright (c) 2026 Jefferson J. Hunt (MIT).
;
;   void crc_init(void);                                       nothing: the table is made at assembly time
;   uint32_t crc_add(uint32_t crc, const uint8_t *p, unsigned n);
;
; The CRC is ZIP's (reflected, the polynomial $EDB88320, all ones before and after), the method oodos2/fs/crc.s's for
; OOFS's: a byte at a time from a table of 256 entries split into their low and high words, the CRC in r0 with a zero
; byte above it so that each step is two 16-bit table reads, the bytes read two at a time and an odd one first alone.
; oocc's large model (its spec/abi-65816.md, sections 1-6 and 9): crc in A (low) and X (high), p at 4,s (its low
; word, then its bank), n at 8,s; the result in A and X. D, DBR and S kept; only r0-r3 used.
        .setcpu "65816"
        .import __oocc_model_large
        .export _crc_init, _crc_add

CRC  = $00      ; r0: the CRC, low byte first
ZERO = $04      ; r1's first byte, 0, above it ($05 too)
DAT  = $06      ; the two bytes read
PTR  = $08      ; r2: p's bank, as a long pointer to its byte 0
ENDY = $0C      ; r3: Y where the bytes end

POLY = $EDB88320

.macro crcval i
        crcv .set i
        .repeat 8
            .if crcv & 1
                crcv .set ((crcv >> 1) & $7FFFFFFF) ^ POLY
            .else
                crcv .set (crcv >> 1) & $7FFFFFFF
            .endif
        .endrepeat
.endmacro

.macro step
        and     #$00FF
        asl     a
        tax
        lda     z:CRC+1
        eor     f:crc_lo,x
        sta     z:CRC
        lda     z:CRC+3
        eor     f:crc_hi,x
        sta     z:CRC+2
.endmacro

        .segment "CODE"
        .a16
        .i16

_crc_init:
        rtl

_crc_add:
        eor     #$FFFF
        sta     z:CRC
        txa
        eor     #$FFFF
        sta     z:CRC+2
        stz     z:ZERO
        stz     z:PTR
        lda     6,s             ; p's bank
        sta     z:PTR+2
        lda     4,s
        tay
        clc
        adc     8,s
        sta     z:ENDY
        lda     8,s
        lsr     a
        bcc     even
        sep     #$20            ; n odd: its first byte alone
        .a8
        lda     [PTR],y
        rep     #$20
        .a16
        eor     z:CRC
        step
        iny
even:   cpy     z:ENDY
        beq     done
pairs:  lda     [PTR],y
        sta     z:DAT
        eor     z:CRC
        step
        lda     z:DAT+1
        eor     z:CRC
        step
        iny
        iny
        cpy     z:ENDY
        bne     pairs
done:   lda     z:CRC+2
        eor     #$FFFF
        tax
        lda     z:CRC
        eor     #$FFFF
        rtl

        .segment "RODATA"
crc_lo:
        .repeat 256, I
            crcval I
            .word crcv & $FFFF
        .endrepeat
crc_hi:
        .repeat 256, I
            crcval I
            .word (crcv >> 16) & $FFFF
        .endrepeat
