; Bank B's start-up (stage GW1: hw/future/gwbasic2.md, sections 1 and 2): the project's own. BINIT, bank B's
; thunk table's slot 0 (tools/gw816.py), called by bank A's GW816I (816/start.s) with DBR the workspace's bank:
; bank B's RAM copied into the workspace from the code bank (DATA and BRAM: 1.x's images' RAM, its initial
; values), OOLIB's BSS zeroed; returns in A (low) and X (high) the first byte past the workspace's RAM, bank B's
; being last (816b.cfg). (Its BSS is OOLIB's alone: 816b.cfg.)

.include "gwbasic.inc"

.export BINIT
.import __DATA_LOAD__, __DATA_RUN__, __BRAM_LOAD__, __BRAM_RUN__, __BRAM_SIZE__, __BSS_RUN__, __BSS_SIZE__

.assert __BRAM_RUN__ - __DATA_RUN__ = __BRAM_LOAD__ - __DATA_LOAD__, lderror, "BRAM isn't after DATA (816b.cfg)"
.assert __BSS_RUN__ = __BRAM_RUN__ + __BRAM_SIZE__, lderror, "BSS isn't after BRAM (816b.cfg)"

.code

BINIT:          REP     #$10
                .i16
                LDX     #0             ; DATA and BRAM, from the code bank's copy
@c:             CPX     #__BSS_RUN__ - __DATA_RUN__
                BCS     @d
                LDA     f:__DATA_LOAD__,X
                STA     __DATA_RUN__,X
                INX
                BRA     @c
@d:             LDX     #0             ; OOLIB's BSS, zeroed
@z:             CPX     #__BSS_SIZE__
                BCS     @b
                STZ     __BSS_RUN__,X
                INX
                BRA     @z
@b:             SEP     #$10
                .i8
                LDA     #<(__BSS_RUN__ + __BSS_SIZE__) ; the workspace's RAM's end, BSS last (816b.cfg)
                LDX     #>(__BSS_RUN__ + __BSS_SIZE__)
                RTS

; Every segment the link places, so none is missing (ld65 warns, and the build fails on a warning).
.segment "BRAM"
.segment "BSS"
.segment "DATA"
.segment "RODATA"
