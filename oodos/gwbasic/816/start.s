; GW-BASIC's start-up under OODOS 2.x, the part every start shares (stage GW1: hw/future/gwbasic2.md, sections
; 1 and 2). The project's own.
;
; GW816I: called by JSR in bank A, with DBR the workspace's bank (L1: the interpreter's RAM at its foot) and D the
; direct page. Sets STKHI from S (gwbasic.inc's TXSS keeps S in that page, as 1.x's 8-bit S stayed in page 1)
; and the long pointers' bank bytes (PTRB, KRPB, PCPB, RBPB: bank A, where every table read through them is);
; copies bank A's RAM into the workspace from the code bank (DATA, LOWRAM, RAM and BRAM: what 1.x's image
; held, its initial values) and zeroes the rest (BSS and X1RAM, which 1.x's image didn't hold, or held as zeros);
; then calls bank B's start-up (its thunk table's slot 0, 816/binit.s), which does the same for bank B's and
; gives back the RAM's end, WSEND. GW2's start-up
; (the workspace allocated by MEM_ALLOC) and T1's harness (test/harness.s) call it.

.include "gwbasic.inc"

.export GW816I, WSEND
.import TB__INIT: far
.import __DATA_LOAD__, __DATA_RUN__, __LOWRAM_LOAD__, __LOWRAM_RUN__, __RAM_LOAD__, __RAM_RUN__, __BRAM_LOAD__
.import __BRAM_RUN__, __BRAM_SIZE__, __BSS_RUN__, __X1RAM_RUN__, __X1RAM_SIZE__

; One run, in the workspace and in the code bank alike (816a.cfg: DATA, LOWRAM, RAM, BRAM in that order, then BSS
; and X1RAM).
.assert __LOWRAM_RUN__ - __DATA_RUN__ = __LOWRAM_LOAD__ - __DATA_LOAD__, lderror, "LOWRAM isn't after DATA"
.assert __RAM_RUN__ - __DATA_RUN__ = __RAM_LOAD__ - __DATA_LOAD__, lderror, "RAM isn't after LOWRAM"
.assert __BRAM_RUN__ - __DATA_RUN__ = __BRAM_LOAD__ - __DATA_LOAD__, lderror, "BRAM isn't after RAM"
.assert __BSS_RUN__ = __BRAM_RUN__ + __BRAM_SIZE__, lderror, "BSS isn't after BRAM"

.code

GW816I:         REP     #$20           ; S's high byte
                .a16
                TSC
                SEP     #$20
                .a8
                XBA
                STA     STKHI
                PHK                    ; bank A
                PLA
                STA     PTRB
                STA     KRPB
                STA     PCPB
                STA     RBPB
                REP     #$10
                .i16
                LDX     #0             ; DATA to BRAM, from the code bank's copy
@c:             CPX     #__BSS_RUN__ - __DATA_RUN__
                BCS     @d
                LDA     f:__DATA_LOAD__,X
                STA     __DATA_RUN__,X
                INX
                BRA     @c
@d:             LDX     #0             ; BSS to X1RAM's end, zeroed
@z:             CPX     #__X1RAM_RUN__ + __X1RAM_SIZE__ - __BSS_RUN__
                BCS     @b
                STZ     __BSS_RUN__,X
                INX
                BRA     @z
@b:             SEP     #$10
                .i8
                JSL     TB__INIT
                STA     WSEND          ; the RAM's end, bank B's last: TXTTAB less 1 (P2's GWINIT)
                STX     WSEND+1
                RTS

.segment "RAM"
WSEND:          .res    2

; Every segment the link places, so none is missing (ld65 warns, and the build fails on a warning).
.segment "LOWRAM"
.segment "RAM"
.segment "BRAM"
.segment "DATA"
.segment "BSS"
.segment "X1RAM"
.segment "RODATA"
.segment "THUNKS"
