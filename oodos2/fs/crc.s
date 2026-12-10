; crc.s: OOFS's two CRCs in 65C816 assembly, for OOFS.BIN (hw/future/fs.md: "hand-written 65C816 assembly replaces
; [the C] only where profiling says so, tested against the C"). Profiled on 2026-12-10, a random-file PUT in OOBASIC
; spent 29% of its time in oofs_crc32c and 27% in oofs_crc32, built from liboofs's C by oocc; the owner approved
; replacing them the same day, for OODOS 2.6.
;
;   uint32_t oofs_crc32(uint32_t crc, const uint8_t *p, uint32_t n);    zlib's CRC-32, reflected $EDB88320
;   uint32_t oofs_crc32c(uint32_t crc, const uint8_t *p, uint32_t n);   CRC-32C (Castagnoli), reflected $82F63B78
;
; The same names, arguments and results as liboofs's C (oofs's lib/bytes.c, the reference), to oocc's calling
; convention in the large model (oocc's spec/abi-65816.md, sections 1-6 and 9): crc in A (low word) and X (high), p at
; 4,s (its low word, then its bank), n at 8,s (low word, then high); the result in A (low) and X (high). D, DBR and S
; are kept; r0-r3 ($00-$0F at D) are the only direct page bytes used; A, X and Y 16 bits and decimal clear at the
; return. The tables are reached by long addressing, so DBR may be any bank. The C build of OOFS.BIN leaves its own
; two out (OOFS_CRC_EXTERN, or renamed where the pinned oofs has no such switch: the Makefile); the host's tools and
; tests keep the C. test/oo2/test_oo2_crc.cpp runs these against the host's C.
;
; The method: a byte at a time from a table of 256 entries a CRC, each entry split into its low and high words
; (crc_lo and crc_hi, 512 bytes each: 1 KiB a CRC, 2 KiB in all, made here from the polynomial at assembly time).
; The CRC lives in r0 with a zero byte above it, at $04, so that each byte's step is two 16-bit table reads:
;
;   i = (crc ^ b) & $FF;  crc = (crc >> 8) ^ T[i]:   r0+0..1 = r0+1..2 ^ lo[i],  r0+2..3 = r0+3..4 ^ hi[i]
;
; The bytes are read two at a time where two remain, so nothing past the buffer is read; an odd byte first, alone.
; Y walks p's low 16 bits over p's bank (r2 holds the bank, its low word 0), so p steps within its bank as the C's
; do (spec 9.5). About 52 cycles a byte. Slicing, several bytes a step from as many tables, was counted on paper:
; by two about 47 cycles a byte for 1 KiB more a CRC, by four about 38 for 3 KiB more a CRC: not taken, the memory
; (OOFS.BIN's, in bank 6, taken from the pool at its load) for a few per cent of a write.
        .setcpu "65816"
        .import __oocc_model_large      ; (spec 9.1: written for the large model's 24-bit pointers)
        .export _oofs_crc32, _oofs_crc32c

CRC  = $00      ; r0: the CRC, low byte first
ZERO = $04      ; r1's first byte: 0, the byte above the CRC; $05 also cleared
DAT  = $06      ; the two bytes read
PTR  = $08      ; r2: p's bank, as a long pointer to its byte 0 ($08-$09 0, $0A the bank, $0B 0)
ENDY = $0C      ; r3: Y where the bytes of n's low word end
BLKS = $0E      ; n's high word: 64 KiB runs still to do

POLY_CRC32  = $EDB88320
POLY_CRC32C = $82F63B78

; crcval: crcv set to the table's entry i for the reflected polynomial poly (eight shifts of i).
.macro crcval i, poly
        crcv .set i
        .repeat 8
            .if crcv & 1
                crcv .set ((crcv >> 1) & $7FFFFFFF) ^ poly
            .else
                crcv .set (crcv >> 1) & $7FFFFFFF
            .endif
        .endrepeat
.endmacro

; crctab: the entries' low words, at lo, then their high words, at hi.
.macro crctab lo, hi, poly
lo:
        .repeat 256, I
            crcval I, poly
            .word crcv & $FFFF
        .endrepeat
hi:
        .repeat 256, I
            crcval I, poly
            .word (crcv >> 16) & $FFFF
        .endrepeat
.endmacro

; step: one byte's step, its index (b ^ CRC's low byte) in A's low byte; A's high byte any.
.macro step lo, hi
        and     #$00FF
        asl     a
        tax
        lda     z:CRC+1
        eor     f:lo,x
        sta     z:CRC
        lda     z:CRC+3         ; (with ZERO above it)
        eor     f:hi,x
        sta     z:CRC+2
.endmacro

; crcbody: the routine, for one table.
.macro crcbody lo, hi
        .local pairs, even, more, done
        eor     #$FFFF          ; crc = ~crc
        sta     z:CRC
        txa
        eor     #$FFFF
        sta     z:CRC+2
        stz     z:ZERO
        stz     z:PTR
        lda     6,s             ; p's bank (the high byte 0)
        sta     z:PTR+2
        lda     10,s
        sta     z:BLKS
        lda     4,s             ; Y = p's low 16 bits; the bytes end at Y + n's low word
        tay
        clc
        adc     8,s
        sta     z:ENDY
        lda     8,s
        lsr     a
        bcc     even
        sep     #$20            ; n odd: its first byte alone, read 8 bits wide
        .a8
        lda     [PTR],y
        rep     #$20
        .a16
        eor     z:CRC
        step    lo, hi
        iny
even:   cpy     z:ENDY
        bne     pairs
more:   lda     z:BLKS          ; a 64 KiB run more for each of n's high word
        beq     done
        dec     z:BLKS
pairs:  lda     [PTR],y         ; two bytes, b0 low
        sta     z:DAT
        eor     z:CRC
        step    lo, hi
        lda     z:DAT+1         ; b1
        eor     z:CRC
        step    lo, hi
        iny
        iny
        cpy     z:ENDY
        bne     pairs
        bra     more
done:   lda     z:CRC+2         ; ~crc, in A and X
        eor     #$FFFF
        tax
        lda     z:CRC
        eor     #$FFFF
        rtl
.endmacro

; Their code beside liboofs's bytes.c, in bank 6 (oodos2/fs/Makefile's table); the tables with the constants.
        .segment "CODE4"
        .a16
        .i16

_oofs_crc32:
        crcbody crc32_lo, crc32_hi

_oofs_crc32c:
        crcbody crc32c_lo, crc32c_hi

        .segment "RODATA"
        crctab  crc32_lo, crc32_hi, POLY_CRC32
        crctab  crc32c_lo, crc32c_hi, POLY_CRC32C
