; Derived from Microsoft GW-BASIC (1983).
; Copyright (c) Microsoft Corporation. MIT licence, see LICENSE.
;
; SYNCHR for bank B (stage GW1: hw/future/gwbasic2.md, section 1): res/bimisc.s's, assembled in bank B, since
; SYNCHR reads the byte after its caller's JSR, which a bank B stub to bank A's (tools/gw816.py) would hide.
; CHRGTR and SNERR are bank A's, by their stubs.

.include "gwbasic.inc"

.export SYNCHR
.import CHRGTR, SNERR

.code

SYNCHR:         PLA
                STA     SYNPTR
                PLA
                STA     SYNPTR+1
                INCW    SYNPTR         ; the inline byte
                PHK
                PLA
                STA     SYNPTRB
                LDA     (TXTPTR)
                CMP     [SYNPTR]
                BNE     SYNERR
                LDA     SYNPTR+1
                PHA
                LDA     SYNPTR
                PHA
                JMP     CHRGTR
SYNERR:         JMP     SNERR
