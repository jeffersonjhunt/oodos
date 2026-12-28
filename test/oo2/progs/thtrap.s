; thtrap.s: (OODOS 2.17, oodos issue 264, review R266-2) THTEST's instructions C has no way to write: a BRK at a
; known address, and interrupts off and on again around a spin that nothing may end meanwhile. Large model: each
; called by JSL; A, X and Y as the convention leaves them scratch.
;
; void th_brk(void): a BRK at th_brk's own address (its signature byte after it): the program ends by it, never back.
; void th_sei(void): interrupts off. void th_cli(void): interrupts on.

        .setcpu "65816"
        .import __oocc_model_large
        .export _th_brk, _th_sei, _th_cli

        .segment "CODE"
        .a16
        .i16
_th_brk:
        brk     $00
        rtl
_th_sei:
        sei
        rtl
_th_cli:
        cli
        rtl
