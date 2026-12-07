; OODOS 1.x's file calls on OODOS 2.x's file group (stage GW2: hw/future/gwbasic2.md, section 3, "Files"; the
; owner's answer 12 (a)). The project's own.
;
; P4's file layer is 1.x's, CP/M's FCBs and 128-byte records, and stays so: its FCB calls (BDOS816, 816/bdos.s, ends
; here with them: DOSFN) are answered on 2.x's handles, as CP/M 3 answers them, so the statements' logic is 1.x's
; unchanged. What 2.x has and CP/M hasn't, paths and folders and long names, comes in by the name: NAMSCN (P4's
; gio86.s, under CPU816) puts a file's name, its volume and folders and all, in PATHA as 2.x writes a path ("\" made
; "/"), and the open, make and delete take the name from there, not from the FCB, whose name bytes are no longer
; read. An FCB holds the file's identity in its name bytes instead, for CHKFOP's File already open (IDPUT: the
; entry's ID, FS_INFO's FIB_ID, and a hash of its volume's name), and an open one its handle in d0, $C3 in d1.
;
;   F_OPEN      FS_OPEN read and write (read alone on a read-only volume or a locked file); CR $FF on entry gets
;               the last record's byte count, the length's last 7 bits, as CP/M 3's open gives it (OPNSET's LOF)
;   F_MAKE      FS_OPEN made anew (FSO_CREATE, FSO_TRUNC)
;   F_CLOSE     nothing: 1.x's DSKLOF closes to see the size and goes on with the file; DSKCLS's end releases the
;               handle (FCBREL)
;   F_DELETE    FS_DELETE
;   F_ATTRIB    f6' set: the length cut to the last record's byte count (CR; 0 a whole record), as CP/M 3 keeps it
;   F_READRAND  the record R0-R2 (x 128) by FS_SEEK and FS_READ to the DMA address; a short one ended by ^Zs (the
;               file's end as a text file has it), none at all code 1 (the end)
;   F_WRITERAND the record written; the volume full, code 2 (WRITES's Disk full)
;   F_SIZE      R0-R2 the records, the last part one counted whole
;   F_SFIRST    none ($FF): 1.x's directory searches (SYSCHK, FILES, KILL, NAME) are CPU816's own
;   DRV_GET, DRV_SET, DRV_ALLRESET: drive A, nothing to set or reset
;   O_PHYSADDR  a workspace address's "physical" one: its 24-bit address, the workspace's bank
;   O_DMA       DM_LOAD by FS_READ straight to the place, the last record's tail ^Zs (GW4: but in the aperture);
;               DM_COPY; GW4: both in any bank (BLOAD's and BSAVE's runs, 816/gfx.s's DSR816)
;
; A 2.x error comes back as 1.x's physical error, A $FF and X its code, for PBDOS (P4) to raise as GW-BASIC's error
; (EMAP): its codes 1-9 as 1.x's, and CPU816's 10-13 (P4's PHYTAB): E_BUSY File already open, E_FULL Too many
; files, E_NOTDIR Path not found, E_NOSPACE Disk full. E_NOTFOUND is A $FF, X 0: CP/M's "no such file".
;
; Beside them, for P4's CPU816 code: PATHCP (a name to PATHA), PBAS (".BAS" put on), PSYS (PATHA's identity, for
; CHKFOP, and a system file there), PINFO (FS_INFO of PATHA), FCBREL (an FCB's handle closed), OSERR.

.include "gwbasic.inc"
.include "os2.inc"
.smart

.export DOSFN, PATHCP, PBAS, PSYS, PINFO, FCBREL, OSERR, PATHA, PATHB, FIB, PEXT, PWILD, PLAST, PLEN, PFOUND
.export KILONE, KILW, PATHAB, RENAM, DIR816, FLS816, FREEB, FREESH, ERD816, ERD2, ERDVOL, ERDVLN
.import DERFNF, DERIFN, DERFAE, DERRAD, PHYERR, ERROR, OUTDO, CRDO, POLKEY, LINLEN
.import DMA
BP              = $FE                  ; (816/bdos.s's: the shim's pointer)

FCB_H           = 16                   ; an open FCB's handle (FCB-relative: d0),
FCB_M           = 17                   ;   OPEN_M while it holds one
OPEN_M          = $C3
FCB_F6          = 6                    ; f6', its bit 7 (F_ATTRIB's: the byte count in CR)
FCB_CR          = 32                   ; CR
FCB_R0          = 33                   ; R0-R2
ASCCTZ          = 26
RECLEN          = 128
ERRPAE          = 75                   ; Path/File access error
ERRPNF          = 76                   ; Path not found

.code

; DOSFN: Y a 1.x function, A/X its argument (8 bits): C clear and A (X) its answer if it is one of these; else C set,
; nothing done.
DOSFN:          SEP     #$30
                STA     BP
                STX     BP+1
                CPY     #F_OPEN
                BNE     :+
                JMP     FOPEN
:               CPY     #F_MAKE
                BNE     :+
                JMP     FMAKE
:               CPY     #F_CLOSE
                BEQ     RET0
                CPY     #F_DELETE
                BNE     :+
                JMP     FDEL
:               CPY     #F_READRAND
                BNE     :+
                JMP     FREAD
:               CPY     #F_WRITERAND
                BNE     :+
                JMP     FWRITE
:               CPY     #F_SIZE
                BNE     :+
                JMP     FSIZE
:               CPY     #F_ATTRIB
                BNE     :+
                JMP     FATTR
:               CPY     #F_SFIRST
                BEQ     RETFF
                CPY     #F_SNEXT
                BEQ     RETFF
                CPY     #DRV_GET
                BEQ     RET0
                CPY     #DRV_SET
                BEQ     RET0
                CPY     #DRV_ALLRESET
                BEQ     RET0
                CPY     #O_PHYSADDR
                BNE     :+
                JMP     PHYS
:               CPY     #O_DMA
                BNE     :+
                JMP     DMAOP
:               SEC                    ; not one of these
                RTS
RET0:           SEP     #$30
                LDA     #0
                TAX
                CLC
                RTS
RETFF:          SEP     #$30
                LDA     #$FF
                LDX     #0
                CLC
                RTS
RET1:           SEP     #$30
                LDA     #1
                LDX     #0
                CLC
                RTS

; OSERR: the 2.x error in A (an OS_CALL's, any width) as 1.x's physical error: A $FF, X EMAP's code; C clear (an
; answer). The 2.x error kept (ER2) for ERD816, if it becomes GW-BASIC's (GW3). 8 bits back.
OSERR:          SEP     #$30
                STA     f:ER2
                CMP     #EMAPN
                BCC     :+
                LDA     #0
:               TAX
                LDA     f:EMAP,X
                TAX
                LDA     #$FF
                CLC
                RTS

; FOPEN, FMAKE: F_OPEN and F_MAKE on PATHA, the FCB at BP.
FOPEN:          REP     #$30
                LDA     #FSO_READ | FSO_WRITE
                JSR     OPATH
                BCC     FOK
                CMP     #E_WPROT       ; read-only: read alone
                BNE     FERR
                LDA     #FSO_READ
                JSR     OPATH
                BCS     FERR
FOK:            JSR     FSETH          ; the handle and identity to the FCB
                BCS     FERR
                SEP     #$30
                LDY     #FCB_CR        ; CR $FF: the last record's byte count
                LDA     (BP),Y
                CMP     #$FF
                BNE     :+
                LDA     f:FIB + FIB_LENGTH
                AND     #RECLEN - 1
                STA     (BP),Y
:               JMP     RET0
FMAKE:          REP     #$30
                LDA     #FSO_READ | FSO_WRITE | FSO_CREATE | FSO_TRUNC
                JSR     OPATH
                BCC     FOK
                CMP     #E_NOTFOUND    ; (a folder on the way that isn't there)
                BNE     FERR
                LDA     #E_NOTDIR
FERR:           JMP     OSERR

; OPATH: FS_OPEN of PATHA, the mode A (16 bits): C clear, A the handle; else C set, A the error. 16 bits.
OPATH:          REP     #$30
                STA     f:OPB + OPB_MODE
                LDA     #OPB_SIZE
                STA     f:OPB + OPB_LEN
                LDA     #.loword(PATHA)
                STA     f:OPB + OPB_PATH
                LDA     #^PATHA
                STA     f:OPB + OPB_PATH + 2
                LDA     #.loword(OPB)
                LDY     #^OPB
                LDX     #FS_OPEN
                JSL     OS_CALL
                RTS

; FSETH: handle A (16 bits) to the FCB at BP, OPEN_M, and the file's identity to its name bytes (IDPUT, from
; FS_INFO by the handle). C set, A the error, if FS_INFO fails (the handle closed). 16 bits back.
FSETH:          REP     #$30
                SEP     #$20
                .a8
                LDY     #FCB_H
                STA     (BP),Y
                LDA     #OPEN_M
                INY
                STA     (BP),Y
                REP     #$20
                .a16
                JSR     HINFO
                BCS     @bad
                JSR     IDPUT
                REP     #$30
                CLC
                RTS
@bad:           PHA
                JSR     FCBREL
                REP     #$30
                PLA
                SEC
                RTS

; HINFO: FS_INFO of the FCB at BP's handle into FIB, to FIB_LENGTH's end: C and A as the call's. 16 bits.
HINFO:          REP     #$30
                LDA     (BP)           ; (the FCB's first two bytes: kept)
                LDY     #FCB_H
                LDA     (BP),Y
                AND     #$00FF
                STA     f:FIB + FIB_HANDLE
                LDA     #0
                STA     f:FIB + FIB_PATH
                STA     f:FIB + FIB_PATH + 2
                STA     f:FIB + FIB_WHICH
                STA     f:FIB + FIB_WHICH + 2
                LDA     #FIB_LENGTH + 4
                STA     f:FIB + FIB_LEN
                LDA     #.loword(FIB)
                LDY     #^FIB
                LDX     #FS_INFO
                JSL     OS_CALL
                RTS

; PSYS: PATHA's entry (FS_INFO) for FDBP's FCB (BP at it); PFOUND 0 none, 1 a file, 2 a folder: its identity to the FCB's name bytes (IDPUT; none there, "0"s),
; and C set if it is a system file (FSF_SYSTEM), which OPEN, LOAD and the rest don't see (1.x's SYS attribute, W7).
; 8 bits back.
PSYS:           JSR     FCBBP
                STZ     PFOUND
                REP     #$30
                JSR     PINFO
                BCC     @f
                LDA     #0             ; none: no identity
                STA     f:FIB + FIB_ID
                STA     f:FIB + FIB_ID + 2
                JSR     IDZERO
                SEP     #$30
                CLC
                RTS
@f:             REP     #$30           ; (16 bits: PINFO's)
                LDA     f:FIB + FIB_KIND ; PFOUND: 1 a file, 2 a folder
                SEP     #$30
                CMP     #FSK_FOLDER
                BNE     :+
                INC     PFOUND
:               INC     PFOUND
                JSR     IDPUT
                REP     #$30
                LDA     f:FIB + FIB_FLAGS
                AND     #FSF_SYSTEM
                SEP     #$30
                CMP     #1             ; C: a system file
                RTS

; IDPUT: FIB_ID and PATHA's volume (VHASH) as the FCB at BP's name bytes, +1 to +11: the ID's 8 hex digits and
; the hash's last 3, each "0" + 0-15 (CHKFOP compares them as names: no case, no bit 7). IDZERO: the hash 0. 8 bits
; back.
IDPUT:          JSR     VHASH
IDZERO:         REP     #$30
                STA     f:IDENT + 4
                LDA     f:FIB + FIB_ID
                STA     f:IDENT
                LDA     f:FIB + FIB_ID + 2
                STA     f:IDENT + 2
                SEP     #$30
                LDY     #1
                LDX     #0
@b:             LDA     f:IDENT,X
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                ORA     #'0'
                STA     (BP),Y
                INY
                CPY     #12
                BEQ     @x
                LDA     f:IDENT,X
                AND     #$0F
                ORA     #'0'
                STA     (BP),Y
                INY
                INX
                CPY     #12
                BNE     @b
@x:             RTS

; PINFO: FS_INFO of PATHA into FIB (to FIB_SIZE: the name too): C and A as the call's. 16 bits.
PINFO:          REP     #$30
                LDA     #.loword(PATHA)
                STA     f:FIB + FIB_PATH
                LDA     #^PATHA
                STA     f:FIB + FIB_PATH + 2
                LDA     #0
                STA     f:FIB + FIB_HANDLE
                STA     f:FIB + FIB_WHICH
                STA     f:FIB + FIB_WHICH + 2
                LDA     #FIB_SIZE
                STA     f:FIB + FIB_LEN
                LDA     #.loword(FIB)
                LDY     #^FIB
                LDX     #FS_INFO
                JSL     OS_CALL
                RTS

; VHASH: A (16 bits) PATHA's volume's name hashed, h x 31 + c, its letters upper case: the name before PATHA's ":"
; (one before any "/"), or with none the current volume's (PROC_CWD, to PATHB); 1 is ORed in (never 0), and 1 is
; the answer with no current volume. 16 bits.
VHASH:          REP     #$30
                LDX     #0
@c:             LDA     f:PATHA,X      ; a ":" before the first "/"?
                AND     #$00FF
                BEQ     @cwd
                CMP     #'/'
                BEQ     @cwd
                CMP     #':'
                BEQ     @a
                INX
                BRA     @c
@a:             STX     VHEND
                LDX     #0
                BRA     @h0
@cwd:           LDA     #CWB_SIZE
                STA     f:CWB + CWB_LEN
                LDA     #256
                STA     f:CWB + CWB_CAP
                LDA     #.loword(PATHB)
                STA     f:CWB + CWB_BUF
                LDA     #^PATHB
                STA     f:CWB + CWB_BUF + 2
                LDA     #.loword(CWB)
                LDY     #^CWB
                LDX     #PROC_CWD
                JSL     OS_CALL
                LDA     #1
                BCS     @x             ; (none: 1)
                LDX     #0
@d:             LDA     f:PATHB,X      ; its ":"
                AND     #$00FF
                BEQ     @e
                CMP     #':'
                BEQ     @e
                INX
                BRA     @d
@e:             TXA
                CLC
                ADC     #.loword(PATHB) - .loword(PATHA)
                STA     VHEND
                LDX     #.loword(PATHB) - .loword(PATHA)
@h0:            STZ     VHSUM
@h:             CPX     VHEND
                BEQ     @hx
                LDA     f:PATHA,X      ; (PATHB follows PATHA: X past 255 reads it)
                AND     #$007F
                CMP     #'a'
                BCC     :+
                CMP     #'z' + 1
                BCS     :+
                AND     #$005F
:               STA     VHCH
                LDA     VHSUM          ; x 31: x 32 - x 1
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                SEC
                SBC     VHSUM
                CLC
                ADC     VHCH
                STA     VHSUM
                INX
                BRA     @h
@hx:            LDA     VHSUM
                ORA     #1             ; (never 0)
@x:             RTS

; FCBREL: the FCB at FDBP + F_FCB's handle closed, if it holds one (DSKCLS's end). 8 bits back.
FCBREL:         JSR     FCBBP
                SEP     #$30           ; (FCBBP's 8 bits: said)
                LDY     #FCB_M
                LDA     (BP),Y
                CMP     #OPEN_M
                BNE     @x
                LDA     #0
                STA     (BP),Y
                DEY
                LDA     (BP),Y
                REP     #$30
                AND     #$00FF
                LDX     #FS_CLOSE
                JSL     OS_CALL
@x:             SEP     #$30
                RTS

; FCBBP: BP at FDBP's FCB (F_FCB on). 8 bits back.
FCBBP:          SEP     #$30
                CLC
                LDA     FDBP
                ADC     #F_FCB
                STA     BP
                LDA     FDBP+1
                ADC     #0
                STA     BP+1
                RTS

; FDEL: F_DELETE of PATHA.
FDEL:           REP     #$30
                LDA     #.loword(PATHA)
                LDY     #^PATHA
                LDX     #FS_DELETE
                JSL     OS_CALL
                BCC     @ok
                JMP     OSERR
@ok:            JMP     RET0

; FSEEK: the FCB at BP's handle to its record R0-R2 x 128. C and A as the call's. 16 bits.
FSEEK:          REP     #$30
                LDY     #FCB_H
                LDA     (BP),Y
                AND     #$00FF
                STA     f:SKB + SKB_HANDLE
                LDA     #SKB_SIZE
                STA     f:SKB + SKB_LEN
                LDA     #FSS_SET
                STA     f:SKB + SKB_WHENCE
                LDY     #FCB_R0        ; R0-R2 x 128: the record, 24 bits,
                LDA     (BP),Y         ;   shifted left 7
                STA     SEEKT
                INY
                INY
                LDA     (BP),Y
                AND     #$00FF
                STA     SEEKT + 2
                LDX     #7
:               ASL     SEEKT
                ROL     SEEKT + 2
                DEX
                BNE     :-
                LDA     SEEKT
                STA     f:SKB + SKB_OFFSET
                LDA     SEEKT + 2
                STA     f:SKB + SKB_OFFSET + 2
                LDA     #.loword(SKB)
                LDY     #^SKB
                LDX     #FS_SEEK
                JSL     OS_CALL
                RTS

; RWDMA: FS_READ (X FS_READ) or FS_WRITE of 128 bytes, the FCB at BP's handle, at the DMA address in the workspace.
; C and A as the call's, f:RWB + RWB_DONE the bytes moved. 16 bits.
RWDMA:          REP     #$30
                PHX
                LDY     #FCB_H
                LDA     (BP),Y
                AND     #$00FF
                STA     f:RWB + RWB_HANDLE
                LDA     #RWB_SIZE
                STA     f:RWB + RWB_LEN
                LDA     DMA
                STA     f:RWB + RWB_BUF
                PHB                    ; the bank (twice: a 16-bit pull)
                PHB
                PLA
                AND     #$00FF
                STA     f:RWB + RWB_BUF + 2
                LDA     #RECLEN
                STA     f:RWB + RWB_COUNT
                LDA     #0
                STA     f:RWB + RWB_DONE
                PLX
                LDA     #.loword(RWB)
                LDY     #^RWB
                JSL     OS_CALL
                RTS

; FREAD: F_READRAND.
FREAD:          REP     #$30           ; (16 bits: said, for the assembler and native.py)
                JSR     FSEEK
                BCS     @e
                LDX     #FS_READ
                JSR     RWDMA
                BCS     @e
                LDA     f:RWB + RWB_DONE
                BEQ     @end           ; none: the end
                CMP     #RECLEN
                BCS     @ok
                TAY                    ; the rest ^Z
                LDA     DMA
                STA     BP
                SEP     #$20
                .a8
                LDA     #ASCCTZ
:               STA     (BP),Y
                INY
                CPY     #RECLEN
                BCC     :-
@ok:            JMP     RET0
@end:           JMP     RET1
@e:             JMP     OSERR

; FWRITE: F_WRITERAND.
FWRITE:         REP     #$30
                JSR     FSEEK
                BCS     @e
                LDX     #FS_WRITE
                JSR     RWDMA
                BCS     @e
                JMP     RET0
@e:             CMP     #E_NOSPACE     ; the volume full: WRITES's Disk full
                BNE     :+
                SEP     #$30
                LDA     #2
                LDX     #0
                CLC
                RTS
:               JMP     OSERR

; FSIZE: F_SIZE: R0-R2 the length's records, a last part one counted whole.
FSIZE:          REP     #$30
                JSR     HINFO
                BCS     @e
                JSR     RECS           ; A (16), X: the records (24 bits: X the top byte)
                LDY     #FCB_R0
                STA     (BP),Y
                SEP     #$20
                .a8
                TXA
                INY
                INY
                STA     (BP),Y
                JMP     RET0
@e:             JMP     OSERR

; RECS: FIB_LENGTH's records, a part one counted whole: A (16 bits) the low 16, X the top 8. 16 bits.
RECS:           REP     #$30
                LDA     f:FIB + FIB_LENGTH
                CLC
                ADC     #RECLEN - 1
                STA     RECT
                LDA     f:FIB + FIB_LENGTH + 2
                ADC     #0
                STA     RECT + 2
                LDX     #7             ; >> 7
:               LSR     RECT + 2
                ROR     RECT
                DEX
                BNE     :-
                LDA     RECT + 2
                AND     #$00FF
                TAX
                LDA     RECT
                RTS

; FATTR: F_ATTRIB: with f6' set, the length cut to its last record's byte count (CR, 0 a whole record).
FATTR:          SEP     #$30
                LDY     #FCB_F6
                LDA     (BP),Y
                BMI     :+
                JMP     RET0
:               JSR     HINFO
                REP     #$30           ; (16 bits from here: said, for native.py)
                BCS     @e
                JSR     RECS           ; the records
                STA     RECT
                STX     RECT + 2
                ORA     RECT + 2
                BEQ     @ok            ; none: nothing to cut
                LDA     RECT           ; less one, x 128, + CR
                SEC
                SBC     #1
                STA     RECT
                BCS     :+
                DEC     RECT + 2
:               LDX     #7
:               ASL     RECT
                ROL     RECT + 2
                DEX
                BNE     :-
                LDY     #FCB_CR
                LDA     (BP),Y
                AND     #RECLEN - 1
                BNE     :+
                LDA     #RECLEN
:               CLC
                ADC     RECT
                STA     f:TRNB + TRB_LENGTH
                LDA     RECT + 2
                ADC     #0
                STA     f:TRNB + TRB_LENGTH + 2
                LDA     #TRB_SIZE
                STA     f:TRNB + TRB_LEN
                LDY     #FCB_H
                LDA     (BP),Y
                AND     #$00FF
                STA     f:TRNB + TRB_HANDLE
                LDA     #.loword(TRNB)
                LDY     #^TRNB
                LDX     #FS_TRUNCATE
                JSL     OS_CALL
                BCS     @e
@ok:            JMP     RET0
@e:             JMP     OSERR

; PHYS: O_PHYSADDR, the block at BP: +0-1 a workspace address in; out +0 its low 4 bits, +2-3 the rest's paragraph
; (the workspace's bank x 4,096 + the address / 16), A 0.
PHYS:           REP     #$30
                LDA     (BP)
                PHA
                AND     #$000F
                STA     (BP)
                PHB                    ; the bank x 4,096 (twice: a 16-bit pull)
                PHB
                PLA
                AND     #$00FF
                XBA
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                STA     RECT
                PLA                    ; + the address / 16
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                ORA     RECT
                LDY     #2
                STA     (BP),Y
                JMP     RET0

; DMAOP: O_DMA, the block at BP: DM_LOAD and DM_COPY, as above; others A $FF.
DMAOP:          SEP     #$30
                LDA     (BP)
                CMP     #DM_COPY
                BEQ     DMCOPY
                CMP     #DM_LOAD
                BEQ     DMLOAD
DMBAD:          SEP     #$30
                LDA     #$FF
                TAX
                CLC
                RTS
; DM_COPY: +1-3 the source, +4-6 the destination, +7-8 the length; GW4: any banks (BLOAD's and BSAVE's runs: the
; workspace's, the screen page's in the aperture, SCREEN 1 and 2's staging in the far RAM, 816/gfx.s's DSR816), by
; two long pointers made on the stack, the direct page moved onto them for the copy.
DMCOPY:         LDY     #6             ; (8 bits) +6 first: the source's low byte on top
:               LDA     (BP),Y
                PHA
                DEY
                BNE     :-
                REP     #$30
                .a16
                .i16
                LDY     #7
                LDA     (BP),Y         ; the length
                STA     RECT
                PHD
                TSC                    ; D: the pointers at D+1 (the source) and D+4
                INC     A
                INC     A
                TCD
                LDY     #0
                SEP     #$20
                .a8
@c:             CPY     RECT
                BCS     @x
                LDA     [1],Y
                STA     [4],Y
                INY
                BRA     @c
@x:             REP     #$20
                .a16
                PLD
                PLA
                PLA
                PLA
                JMP     RET0
; DM_LOAD: +1-2 the open FCB, +3-5 its first record, +6-7 the records (1-511), +8-10 the destination; +6-7 back the
; records loaded, A 0 all, 1 fewer (the file ended). GW4: the destination in any bank, read in pieces that end at a
; bank's end (FS_READ's buffer within one bank); a short last record's tail ^Zs, as 1.x's, but in the aperture (bank
; $F0 on: BLOAD to the screen page), where the screen's own bytes are kept past the file's end, as a PC's BLOAD.
DMLOAD:         REP     #$30
                .a16
                .i16
                LDA     BP             ; the block, kept
                STA     DMBLK
                LDY     #1             ; the FCB at BP, its R0-R2 the first record
                LDA     (BP),Y
                TAX
                LDY     #3
                LDA     (BP),Y
                STA     RECT
                LDY     #4
                LDA     (BP),Y
                STA     RECT + 1
                STX     BP
                LDY     #FCB_R0
                LDA     RECT
                STA     (BP),Y
                INY
                LDA     RECT + 1
                STA     (BP),Y
                JSR     FSEEK
                BCC     :+
                JMP     OSERR
:               LDY     #FCB_H
                LDA     (BP),Y
                AND     #$00FF
                STA     f:RWB + RWB_HANDLE
                LDA     DMBLK
                STA     BP
                LDY     #8
                LDA     (BP),Y
                STA     f:RWB + RWB_BUF
                STA     f:DMDST
                LDY     #10
                LDA     (BP),Y
                AND     #$00FF
                STA     f:RWB + RWB_BUF + 2
                STA     f:DMDST + 2
                LDY     #6             ; the records (511 at most) x 128
                LDA     (BP),Y
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                ASL     A
                STA     f:DMLEFT
                LDA     #0
                STA     f:DMDONE
@rd:            LDA     f:DMLEFT       ; a piece: the rest, or to the bank's end
                BEQ     @end
                LDA     f:RWB + RWB_BUF
                BEQ     @all
                EOR     #$FFFF
                INC     A
                CMP     f:DMLEFT
                BCC     @p
@all:           LDA     f:DMLEFT
@p:             STA     f:RWB + RWB_COUNT
                STA     f:DMPC
                LDA     #RWB_SIZE
                STA     f:RWB + RWB_LEN
                LDA     #0
                STA     f:RWB + RWB_DONE
                LDA     #.loword(RWB)
                LDY     #^RWB
                LDX     #FS_READ
                JSL     OS_CALL
                BCC     :+
                JMP     OSERR
:               LDA     f:RWB + RWB_DONE
                CLC
                ADC     f:DMDONE
                STA     f:DMDONE
                SEC
                LDA     f:DMLEFT
                SBC     f:RWB + RWB_DONE
                STA     f:DMLEFT
                LDA     f:RWB + RWB_DONE
                CMP     f:DMPC
                BNE     @end           ; short: the file ended
                CLC
                LDA     f:RWB + RWB_BUF
                ADC     f:DMPC
                STA     f:RWB + RWB_BUF
                LDA     f:RWB + RWB_BUF + 2
                ADC     #0
                STA     f:RWB + RWB_BUF + 2
                BRA     @rd
@end:           LDA     f:DMDONE       ; the records loaded, a part one whole
                CLC
                ADC     #RECLEN - 1
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                LSR     A
                STA     RECT + 2
                LDA     f:DMDONE       ; the part's tail ^Z, to the record's end
                AND     #RECLEN - 1
                BEQ     @n
                EOR     #$FFFF         ; X: the bytes, 128 - the part's
                SEC
                ADC     #RECLEN
                TAX
                LDA     f:DMDST + 2
                CMP     #$F0
                BCS     @n             ; (the aperture: none)
                CLC                    ; the place, DMDST + DMDONE, on the stack, D on it
                LDA     f:DMDST
                ADC     f:DMDONE
                TAY
                LDA     f:DMDST + 2
                ADC     #0
                SEP     #$20
                .a8
                PHA
                REP     #$20
                .a16
                PHY
                PHD
                TSC
                INC     A
                INC     A
                TCD
                LDY     #0
                SEP     #$20
                .a8
                LDA     #ASCCTZ
:               STA     [1],Y
                INY
                DEX
                BNE     :-
                REP     #$20
                .a16
                PLD
                PLY
                SEP     #$20
                .a8
                PLA
                REP     #$20
                .a16
@n:             LDA     DMBLK
                STA     BP
                LDY     #6
                LDA     (BP),Y
                CMP     RECT + 2
                PHP
                LDA     RECT + 2
                STA     (BP),Y
                PLP
                BEQ     :+
                JMP     RET1           ; fewer: the file ended
:               JMP     RET0

; PATHCP: the name at PTR2, RCL bytes (8 bits), to PATHA, 0-ended, as 2.x writes a path: "\" made "/". A bit 0 set:
; "*" and "?" taken (KILL's, FILES's), else Bad file name; so is a control character, or no name. PEXT 1 if the
; last part (after the last "/" or ":") has a ".", PWILD 1 if a "*" or "?" is in it, PLAST its start, PLEN the
; length. C set: refused. 8 bits back.
PATHCP:         SEP     #$30
                STA     PCFL
                STZ     PEXT
                STZ     PWILD
                STZ     PLAST
                LDA     RCL
                BEQ     @bad
                LDY     #0
                TYX
@l:             CPY     RCL
                BEQ     @end
                LDA     (PTR2),Y
                CMP     #' '
                BCC     @bad
                CMP     #$5C           ; "\"
                BNE     :+
                LDA     #'/'
:               CMP     #'/'
                BEQ     @sep
                CMP     #':'
                BNE     @ch
@sep:           STZ     PEXT
                STZ     PWILD
                PHA
                TXA
                INC     A
                STA     PLAST
                PLA
                BRA     @st
@ch:            CMP     #'.'
                BNE     :+
                PHA
                LDA     #1
                STA     PEXT
                PLA
:               CMP     #'*'
                BEQ     @w
                CMP     #'?'
                BNE     @st
@w:             PHA
                LDA     PCFL
                LSR     A
                PLA
                BCC     @bad
                PHA
                LDA     #1
                STA     PWILD
                PLA
@st:            STA     f:PATHA,X
                INX
                INY
                BRA     @l
@end:           CPX     PLAST          ; a last name ended by "." (not "." or
                BEQ     @z             ; ".."): the "." dropped, as MS-DOS
                LDA     f:PATHA-1,X    ; takes "NAME." for "NAME"
                CMP     #'.'
                BNE     @z
                TXA
                SEC
                SBC     PLAST
                CMP     #2
                BCC     @z             ; (".")
                LDA     f:PATHA-2,X
                CMP     #'.'
                BEQ     @z             ; ("..", or "x..": kept)
                DEX
@z:             LDA     #0
                STA     f:PATHA,X
                STX     PLEN
                CLC
                RTS
@bad:           SEC
                RTS

; PBAS: ".BAS" on PATHA's end (NAMBAS's, a name with no type): past 250 characters, Bad file name's C.
PBAS:           SEP     #$30
                LDX     PLEN
                CPX     #250
                BCS     @x
                LDA     #'.'
                STA     f:PATHA,X
                LDA     #'B'
                STA     f:PATHA+1,X
                LDA     #'A'
                STA     f:PATHA+2,X
                LDA     #'S'
                STA     f:PATHA+3,X
                LDA     #0
                STA     f:PATHA+4,X
                TXA
                CLC
                ADC     #4
                STA     PLEN
                LDA     #1
                STA     PEXT
                CLC
@x:             RTS

; --- The statements' own: FILES, KILL, NAME, CHDIR, MKDIR, RMDIR -------------------------------------------------

; ERD816 (GW3: the IBM manual's ERDEV and ERDEV$, the plan's section 3, "Files"): P4's PHYERR's, as a 2.x error
; becomes GW-BASIC's (RAISE's, or PBDOS's after a function OSERR answered): ERD2 the 2.x error's code (OSERR's ER2,
; ERDEV's), and ERDVOL the volume's name and its ":" (ERDEV$'s), ERDVLN long: PATHA's, the name before its ":" (one
; before any "/"), else the current volume's (PROC_CWD, to PATHA: GW-BASIC's error follows, nothing reads it again);
; none, 0 long. (A file's read or write names no path: PATHA is the last name GW-BASIC made a path.) X kept.
ERD816:         PHX
                SEP     #$30
                LDA     f:ER2
                STA     f:ERD2
                JSR     ERDVS
                BCC     @x
                REP     #$30
                LDA     #CWB_SIZE
                STA     f:CWB + CWB_LEN
                LDA     #256
                STA     f:CWB + CWB_CAP
                LDA     #.loword(PATHA)
                STA     f:CWB + CWB_BUF
                LDA     #^PATHA
                STA     f:CWB + CWB_BUF + 2
                LDA     #.loword(CWB)
                LDY     #^CWB
                LDX     #PROC_CWD
                JSL     OS_CALL
                SEP     #$30
                BCS     @n
                JSR     ERDVS
                BCC     @x
@n:             LDA     #0
                STA     f:ERDVLN
@x:             PLX
                RTS
; ERDVS: PATHA's volume, to its ":", into ERDVOL, ERDVLN its length; C set if none.
ERDVS:          LDX     #0
@c:             LDA     f:PATHA,X
                BEQ     @no
                CMP     #'/'
                BEQ     @no
                STA     f:ERDVOL,X
                INX
                CMP     #':'
                BEQ     @y
                CPX     #FS_VOLNAME_MAX + 1
                BCC     @c
@no:            SEC
                RTS
@y:             TXA
                STA     f:ERDVLN
                CLC
                RTS

; RAISE: the 2.x error in A (any width) as GW-BASIC's error (OSERR's code, P4's PHYERR: PBDOS's table); its "no such
; file" File not found. Never returns.
RAISE:          JSR     OSERR
                CPX     #0
                BNE     :+
                JMP     DERFNF
:               JMP     PHYERR

; KILONE: KILL of one file, PATHA (P4's KILLP has found it and checked it isn't open).
KILONE:         REP     #$30
                LDA     #.loword(PATHA)
                LDY     #^PATHA
                LDX     #FS_DELETE
                JSL     OS_CALL
                SEP     #$30
                BCS     RAISE
                RTS

; PATHAB: PATHA to PATHB (NAME's old name), 256 bytes. 8 bits back.
PATHAB:         REP     #$30
                LDX     #254
:               LDA     f:PATHA,X
                STA     f:PATHB,X
                DEX
                DEX
                BPL     :-
                SEP     #$30
                RTS

; RENAM: NAME's rename, PATHB to PATHA: the new name taken, File already exists; two volumes, Rename across disks.
RENAM:          REP     #$30
                LDA     #RNB_SIZE
                STA     f:RNB + RNB_LEN
                LDA     #0
                STA     f:RNB + 2
                LDA     #.loword(PATHB)
                STA     f:RNB + RNB_FROM
                LDA     #^PATHB
                STA     f:RNB + RNB_FROM + 2
                LDA     #.loword(PATHA)
                STA     f:RNB + RNB_TO
                LDA     #^PATHA
                STA     f:RNB + RNB_TO + 2
                LDA     #.loword(RNB)
                LDY     #^RNB
                LDX     #FS_RENAME
                JSL     OS_CALL
                SEP     #$30
                BCC     @x
                CMP     #E_EXISTS
                BNE     :+
                JMP     DERFAE
:               CMP     #E_BADARG
                BNE     RAISE
                JMP     DERRAD
@x:             RTS

; DIR816: CHDIR (X 0), MKDIR (1), RMDIR (2) of the name at PTR2, RCL bytes, as the manual's (p3/oem.s's DIRHK):
; FS_CHDIR, FS_MKDIR, FS_DELETE of a folder. CHDIR "" changes nothing (1.x's). A folder that isn't there, or a
; file where one is needed, is Path not found (76); MKDIR of a name that is there, RMDIR of a folder with entries
; or open, or a volume that has no folders (a CP/M volume's), is Path/File access error (75); the rest as PBDOS's.
DIR816:         SEP     #$30
                STX     DIRX
                CPX     #0
                BNE     :+
                LDA     RCL
                BEQ     @x
:               LDA     #0
                JSR     PATHCP
                BCC     :+
                JMP     DERIFN
:               LDX     DIRX
                BEQ     @cd
                DEX
                BEQ     @md
                REP     #$30           ; RMDIR: a folder's
                JSR     PINFO
                BCS     @e
                LDA     f:FIB + FIB_KIND
                CMP     #FSK_FOLDER
                BEQ     :+
                LDA     #E_NOTDIR
                BRA     @e
:               LDX     #FS_DELETE
                BRA     @c
@md:            REP     #$30
                LDX     #FS_MKDIR
                BRA     @c
@cd:            REP     #$30
                LDX     #FS_CHDIR
@c:             LDA     #.loword(PATHA)
                LDY     #^PATHA
                JSL     OS_CALL
                BCC     @x
@e:             SEP     #$30
                CMP     #E_NOTFOUND
                BEQ     @pnf
                CMP     #E_NOTDIR
                BEQ     @pnf
                CMP     #E_EXISTS
                BEQ     @pae
                CMP     #E_NOTEMPTY
                BEQ     @pae
                CMP     #E_BUSY
                BEQ     @pae
                CMP     #E_UNSUPP
                BEQ     @pae
                CMP     #E_BADARG
                BEQ     @pae
                JMP     RAISE
@pnf:           LDA     #ERRPNF
                JMP     ERROR
@pae:           LDA     #ERRPAE
                JMP     ERROR
@x:             SEP     #$30
                RTS

; SPLIT: PATHA's last name (from PLAST) to PATHC, the pattern, and PATHA cut to its folder: "." for none, a "/"
; ending it dropped (but a volume's root's, "/" or "x:/"); FOLEN the folder's length in PATHA as given, where
; NAMEAT puts a name. 8 bits back.
SPLIT:          SEP     #$30
                LDX     PLAST
                LDY     #0
:               LDA     f:PATHA,X
                PHX
                TYX
                STA     f:PATHC,X
                PLX
                INX
                INY
                CMP     #0
                BNE     :-
                LDX     PLAST
                STX     FOLEN
                STZ     FOSEP
                BNE     :+
                LDA     #'.'           ; none: the current folder
                STA     f:PATHA
                LDA     #0
                STA     f:PATHA + 1
                RTS
:               LDA     f:PATHA - 1,X
                CMP     #'/'
                BNE     @cut
                CPX     #2
                BCC     @cut           ; "/": the root
                LDA     f:PATHA - 2,X
                CMP     #':'
                BEQ     @cut           ; "x:/"
                CMP     #'/'
                BEQ     @cut
                DEX                    ; "a/": the "/" dropped (NAMEAT puts it
                LDA     #'/'           ; back)
                STA     FOSEP
@cut:           LDA     #0
                STA     f:PATHA,X
                RTS

; NAMEAT: the entry FIB names put after SPLIT's folder in PATHA, a path to it. 8 bits back.
NAMEAT:         SEP     #$30
                LDX     FOLEN
                LDA     FOSEP
                BEQ     :+
                STA     f:PATHA - 1,X
:               LDY     #0
@n:             PHX
                TYX
                LDA     f:FIB + FIB_NAME,X
                PLX
                STA     f:PATHA,X
                CMP     #0
                BEQ     @x
                INX
                BEQ     @x             ; (past 255: cut; FS_ calls refuse it)
                INY
                BRA     @n
@x:             RTS

; MATCH: C set if FIB's name matches PATHC's pattern: "*" any characters, "?" any one, the rest alike but for case;
; an empty pattern matches every name, and as MS-DOS's ".*" matches a name's end ("*.*", "NAME.*"). 8 bits.
MATCH:          SEP     #$30
                LDA     f:PATHC
                BNE     :+
                SEC
                RTS
:               STZ     MN
                STZ     MP
                LDA     #$FF
                STA     MSP
@l:             LDX     MN
                LDA     f:FIB + FIB_NAME,X
                BEQ     @end
                JSR     UPPER
                STA     MCH
                LDX     MP
                LDA     f:PATHC,X
                CMP     #'*'
                BNE     @q
                STX     MSP            ; a "*": its place kept, and the name's
                INC     MP
                LDA     MN
                STA     MSN
                BRA     @l
@q:             CMP     #'?'
                BEQ     @one
                JSR     UPPER
                CMP     MCH
                BEQ     @one
                LDA     MSP            ; no match: back to the last "*", one more
                CMP     #$FF           ; of the name its
                BEQ     @no
                INC     A
                STA     MP
                INC     MSN
                LDA     MSN
                STA     MN
                BRA     @l
@one:           INC     MP
                INC     MN
                BRA     @l
@end:           LDX     MP             ; the name's end: "*"s and ".*"s left
@e:             LDA     f:PATHC,X
                BEQ     @yes
                CMP     #'*'
                BEQ     @s
                CMP     #'.'
                BNE     @no
                LDA     f:PATHC + 1,X
                CMP     #'*'
                BNE     @no
                INX
@s:             INX
                BRA     @e
@yes:           SEC
                RTS
@no:            CLC
                RTS

UPPER:          CMP     #'a'
                BCC     :+
                CMP     #'z' + 1
                BCS     :+
                AND     #$DF
:               RTS

; OPDIR: PATHA's folder opened (FS_OPEN to read) to DIRH; a folder that isn't there, or a file, Path not found.
; RDDIR: its next entry to FIB, C set at the end (the handle closed); hidden and system ones passed over. 8 bits back.
OPDIR:          REP     #$30
                LDA     #FSO_READ
                JSR     OPATH
                SEP     #$30
                BCS     @e
                STA     DIRH
                RTS
@e:             CMP     #E_NOTFOUND
                BEQ     :+
                CMP     #E_NOTDIR
                BEQ     :+
                JMP     RAISE
:               LDA     #ERRPNF
                JMP     ERROR
RDDIR:          REP     #$30
                LDA     DIRH
                AND     #$00FF
                STA     f:FIB + FIB_HANDLE
                LDA     #0
                STA     f:FIB + FIB_PATH
                STA     f:FIB + FIB_PATH + 2
                STA     f:FIB + FIB_WHICH
                STA     f:FIB + FIB_WHICH + 2
                LDA     #FIB_SIZE
                STA     f:FIB + FIB_LEN
                LDA     #.loword(FIB)
                LDY     #^FIB
                LDX     #FS_READDIR
                JSL     OS_CALL
                BCS     @end
                LDA     f:FIB + FIB_FLAGS
                AND     #FSF_HIDDEN | FSF_SYSTEM
                BNE     RDDIR
                SEP     #$30
                CLC
                RTS
@end:           PHA
                JSR     CLDIR
                REP     #$30
                PLA
                SEP     #$30
                CMP     #E_NOTFOUND    ; (the end; another error raised)
                BEQ     :+
                JMP     RAISE
:               SEC
                RTS
; CLDIR: DIRH closed. 8 bits back.
CLDIR:          REP     #$30
                LDA     DIRH
                AND     #$00FF
                LDX     #FS_CLOSE
                JSL     OS_CALL
                SEP     #$30
                RTS

; KILW: KILL with "*" or "?": each file of the folder whose name matches deleted; none, File not found. One open
; (GW-BASIC's own handle on it) is File already open (FS_DELETE's E_BUSY), the folder closed first.
KILW:           JSR     SPLIT
                JSR     OPDIR
                STZ     FMCNT
@n:             JSR     RDDIR
                BCS     @x
                LDA     f:FIB + FIB_KIND
                CMP     #FSK_FILE
                BNE     @n
                JSR     MATCH
                BCC     @n
                JSR     NAMEAT
                REP     #$30
                LDA     #.loword(PATHA)
                LDY     #^PATHA
                LDX     #FS_DELETE
                JSL     OS_CALL
                SEP     #$30
                BCS     @e
                INC     FMCNT
                BRA     @n
@e:             PHA
                JSR     CLDIR
                PLA
                JMP     RAISE
@x:             LDA     FMCNT
                BNE     :+
                JMP     DERFNF
:               RTS

; FLS816: FILES (p8/far4.s's, CPU816): A 0 every entry of the current folder, else the name at PTR2, RCL bytes: a
; folder (all its entries), or a pattern in one ("*" and "?", MATCH). The folder's name on a line first (the
; current one's as PROC_CWD gives it), then the entries that match in the shell's Tab list's columns (the owner's
; answer 12 (a)): as wide as the longest name and two, as many as fit the width (LINLEN), each folder's name with a
; "/" after it; none, File not found. Then the volume's free space for far4.s: FREEB its blocks (24 bits) and
; FREESH their size's power of 2; C set, no free space line (the volume not found).
FLS816:         SEP     #$30
                CMP     #0
                BNE     @name
                STZ     PLEN
                STZ     PLAST
                STZ     PWILD
                LDA     #0
                STA     f:PATHA
                BRA     @sp
@name:          LDA     #1
                JSR     PATHCP
                BCC     :+
                JMP     DERIFN
:               LDA     PWILD          ; a folder, named whole?
                BNE     @sp
                LDA     PLEN
                CMP     PLAST
                BEQ     @sp            ; ("x/", "x:": SPLIT's)
                REP     #$30
                JSR     PINFO
                SEP     #$30
                BCS     @sp
                LDA     f:FIB + FIB_KIND
                CMP     #FSK_FOLDER
                BNE     @sp
                LDA     #0             ; all of it
                STA     f:PATHC
                BRA     @hd
@sp:            JSR     SPLIT
@hd:            LDA     f:PATHA        ; the heading: the folder, or the
                CMP     #'.'           ; current one's
                BNE     @h1
                LDA     f:PATHA + 1
                BNE     @h1
                JSR     CWD
                BCS     @h3
                LDX     #0
@h0:            LDA     f:PATHB,X
                BEQ     @h3
                JSR     OUTDO
                INX
                BRA     @h0
@h1:            LDX     #0
@h2:            LDA     f:PATHA,X
                BEQ     @h3
                JSR     OUTDO
                INX
                BRA     @h2
@h3:            JSR     CRDO
                JSR     OPDIR          ; pass 1: the widest
                STZ     FWID
                STZ     FMCNT
@w:             JSR     RDDIR
                BCS     @w2
                JSR     MATCH
                BCC     @w
                INC     FMCNT
                JSR     NLEN
                CMP     FWID
                BCC     @w
                STA     FWID
                BRA     @w
@w2:            LDA     FMCNT
                BNE     :+
                JMP     DERFNF
:               LDA     FWID           ; the column: the widest and 2
                CLC
                ADC     #2
                BCC     :+
                LDA     #255
:               STA     FWID
                LDX     #0             ; the columns: LINLEN / it, at least 1
                LDA     LINLEN
@cl:            CMP     FWID
                BCC     @c2
                SBC     FWID
                INX
                BRA     @cl
@c2:            TXA
                BNE     :+
                INC     A
:               STA     FCOLS
                JSR     OPDIR          ; pass 2: the names
                STZ     FCOL
@p:             JSR     RDDIR
                BCS     @pe
                JSR     MATCH
                BCC     @p
                JSR     POLKEY         ; ^C, ^S between the names
                LDA     FCOL           ; the last one's padding first
                BEQ     @p2
@pad:           LDA     FPAD
                BEQ     @p2
                DEC     FPAD
                LDA     #' '
                JSR     OUTDO
                BRA     @pad
@p2:            JSR     NLEN
                STA     FPAD
                LDA     FWID
                SEC
                SBC     FPAD
                STA     FPAD
                LDX     #0
@pc:            LDA     f:FIB + FIB_NAME,X
                BEQ     @pd
                PHX
                JSR     OUTDO
                PLX
                INX
                BNE     @pc
@pd:            LDA     f:FIB + FIB_KIND
                CMP     #FSK_FOLDER
                BNE     :+
                LDA     #'/'
                JSR     OUTDO
:               INC     FCOL
                LDA     FCOL
                CMP     FCOLS
                BCC     @p
                JSR     CRDO
                STZ     FCOL
                BRA     @p
@pe:            LDA     FCOL
                BEQ     VFREE
                JSR     CRDO
                ; (on to VFREE)

; VFREE: the free space of PATHA's volume (FS_VOLINFO's, the one of its name: PATHA's "name:" or PROC_CWD's) to
; FREEB and FREESH; C set if none. 8 bits back.
VFREE:          SEP     #$30
                LDX     #0             ; PATHA's ":" before any "/"
@c:             LDA     f:PATHA,X
                BEQ     @cwd
                CMP     #'/'
                BEQ     @cwd
                CMP     #':'
                BEQ     @a
                STA     f:PATHC,X      ; (the pattern isn't needed now)
                INX
                BRA     @c
@a:             LDA     #0
                STA     f:PATHC,X
                BRA     @v
@cwd:           JSR     CWD
                BCC     :+
                RTS
:               LDX     #$FF
:               INX
                LDA     f:PATHB,X
                STA     f:PATHC,X
                BEQ     @v
                CMP     #':'
                BNE     :-
                LDA     #0
                STA     f:PATHC,X
@v:             STZ     VIDX           ; each mounted volume's name
@vn:            REP     #$30
                LDA     #VIB_SIZE
                STA     f:FIB + VIB_LEN
                LDA     VIDX
                AND     #$00FF
                STA     f:FIB + VIB_INDEX
                LDA     #.loword(FIB)
                LDY     #^FIB
                LDX     #FS_VOLINFO
                JSL     OS_CALL
                SEP     #$30
                BCC     :+
                RTS                    ; (past the last: none)
:               INC     VIDX
                LDX     #0
@cmp:           LDA     f:FIB + VIB_NAME,X
                JSR     UPPER
                STA     MCH
                LDA     f:PATHC,X
                JSR     UPPER
                CMP     MCH
                BNE     @vn
                CMP     #0
                BEQ     @got
                INX
                BRA     @cmp
@got:           LDX     #3             ; the blocks
:               LDA     f:FIB + VIB_FREE,X
                STA     FREEB,X
                DEX
                BPL     :-
                STZ     FREESH         ; the block's size's power of 2
                LDX     #3
:               LDA     f:FIB + VIB_BLKSIZE,X
                STA     MN16,X
                DEX
                BPL     :-
@sh:            LSR     MN16 + 3
                ROR     MN16 + 2
                ROR     MN16 + 1
                ROR     MN16
                LDA     MN16
                ORA     MN16 + 1
                ORA     MN16 + 2
                ORA     MN16 + 3
                BEQ     @fit
                INC     FREESH
                BRA     @sh
@fit:
                LDA     FREEB + 3      ; 24 bits: the rest shifted off
                BEQ     @x
                LSR     FREEB + 3
                ROR     FREEB + 2
                ROR     FREEB + 1
                ROR     FREEB
                INC     FREESH
                BRA     @fit
@x:             CLC
                RTS

; NLEN: A FIB's name's length, and 1 for a folder's "/" (255 at most). 8 bits.
NLEN:           SEP     #$30
                LDX     #0
:               LDA     f:FIB + FIB_NAME,X
                BEQ     :+
                INX
                BNE     :-
                DEX
:               LDA     f:FIB + FIB_KIND
                CMP     #FSK_FOLDER
                BNE     :+
                CPX     #255
                BEQ     :+
                INX
:               TXA
                RTS

; CWD: the current volume and folder (PROC_CWD) to PATHB, 0-ended; C set if none. 8 bits back.
CWD:            REP     #$30
                LDA     #CWB_SIZE
                STA     f:CWB + CWB_LEN
                LDA     #256
                STA     f:CWB + CWB_CAP
                LDA     #.loword(PATHB)
                STA     f:CWB + CWB_BUF
                LDA     #^PATHB
                STA     f:CWB + CWB_BUF + 2
                LDA     #.loword(CWB)
                LDY     #^CWB
                LDX     #PROC_CWD
                JSL     OS_CALL
                SEP     #$30
                RTS

.rodata
; EMAP: each 2.x error's 1.x physical error code (PBDOS's, P4's PHYTAB: 1 Disk I/O, 2 Read Only, 3 File R/O, 4
; Invalid Drive, 8 File Exists, 9 ? in Filename; CPU816's 10 File already open, 11 Too many files, 12 Path not
; found, 13 Disk full), 0 none (CP/M's no such file).
EMAP:           .byte   3, 3, 3, 3     ; -, E_NOFUNC, E_BADARG, E_NOMEM
                .byte   0, 11, 10, 1   ; E_NOTFOUND, E_FULL, E_BUSY, E_BREAK
                .byte   1, 1, 4, 2     ; E_FAULT, E_IO, E_NOMEDIA, E_WPROT
                .byte   4, 8, 3, 12    ; E_CHANGED, E_EXISTS, E_NOTEMPTY, E_NOTDIR
                .byte   3, 9, 13, 4    ; E_ISDIR, E_BADNAME, E_NOSPACE, E_BADFS
                .byte   1, 3, 3, 3     ; E_DAMAGED, E_NOTIME, E_BADPROG, E_UNSUPP
                .byte   4, 3           ; E_NODEV, E_APERTURE
EMAPN           = * - EMAP

.segment "RAM"
PCFL:           .res    1              ; PATHCP's: bit 0 wild cards taken
PEXT:           .res    1              ; PATHA's last part has a "."
PWILD:          .res    1              ;   a "*" or "?"
PLAST:          .res    1              ;   its start
PLEN:           .res    1              ; PATHA's length
VHEND:          .res    2              ; VHASH's: the name's end
VHSUM:          .res    2              ;   the sum
VHCH:           .res    2              ;   a character
RECT:           .res    4              ; RECS's, FATTR's, the DMA operations'
DMBLK:          .res    2              ; DM_LOAD's block
PFOUND:         .res    1              ; PSYS's: 0 none, 1 a file, 2 a folder
DIRX:           .res    1              ; DIR816's statement
DIRH:           .res    1              ; OPDIR's handle
FOLEN:          .res    1              ; SPLIT's: the folder's length,
FOSEP:          .res    1              ;   the "/" it dropped
MN:             .res    1              ; MATCH's: the name's place,
MP:             .res    1              ;   the pattern's,
MSP:            .res    1              ;   the last "*"'s ($FF none),
MSN:            .res    1              ;   the name's place then
MCH:            .res    1              ;   a character
FMCNT:           .res    1              ; KILW's and FLS816's matches
FWID:           .res    1              ; FLS816's column,
FCOLS:          .res    1              ;   the columns,
FCOL:           .res    1              ;   this one,
FPAD:           .res    1              ;   the padding after the last name
VIDX:           .res    1              ; VFREE's volume
MN16:           .res    4              ;   the block's size
FREEB:          .res    4              ; the free blocks (24 bits, then 0)
FREESH:         .res    1              ;   their size's power of 2
SEEKT:          .res    4              ; FSEEK's offset

.segment "FARRAM"
                .res    2              ; (PATHCP reads PATHA-2 and -1: in the segment)
PATHA:          .res    256            ; the name NAMSCN found, as a path, 0-ended
PATHB:          .res    256            ; a second (NAME's new name; PROC_CWD's)
FIB:            .res    FIB_SIZE       ; FS_INFO's and FS_READDIR's
OPB:            .res    OPB_SIZE
RWB:            .res    RWB_SIZE
SKB:            .res    SKB_SIZE
TRNB:            .res    TRB_SIZE
CWB:            .res    CWB_SIZE
ER2:            .res    1              ; OSERR's: the last 2.x error (its low byte)
ERD2:           .res    1              ; ERD816's: ERDEV's code,
ERDVLN:         .res    1              ;   ERDEV$'s length,
ERDVOL:         .res    FS_VOLNAME_MAX + 1 ;   and its name and ":"
RNB:            .res    RNB_SIZE
PATHC:          .res    256            ; KILL's and FILES's pattern
IDENT:          .res    6              ; IDPUT's: an ID and a volume's hash
DMDST:          .res    4              ; (GW4) DM_LOAD's: the destination,
DMLEFT:         .res    2              ;   the bytes left to read,
DMDONE:         .res    2              ;   those read,
DMPC:           .res    2              ;   this piece's
