; GW-BASIC's start under OODOS 2.x (stage GW2: hw/future/gwbasic2.md, sections 2 and 3, "Start-up and the two
; modes"). The project's own.
;
; GW2GO is GWBASIC.816's entry (the Makefile's GWBASIC.816, tools/mk816.py --entry): OODOS starts it in native
; mode, A, X and Y 16 bits, X and Y the command line (its address and bank, 0-ended), D GW-BASIC's direct page, S
; its stack's top (the OODOS 2.x Programmer's Guide, chapter 2). In order:
;
;   1. the direct page zeroed (OODOS doesn't: GWINIT and INITSA set what they read, and the rest starts at 0, as T1's
;      harness has it); the command line's address kept on the stack;
;   2. the workspace's bank: MEM_ALLOC of a bank's pages with MAF_BANK (the plan's section 2), its block in the
;      direct page (T0-T7, bank 0), the data bank from then on. None: GW-BASIC says so and ends, its exit code
;      E_NOMEM;
;   3. GW816I (816/start.s): STKHI, the long pointers' banks, the interpreter's RAM at the bank's foot (L1);
;   4. the command line to CMDTL, as 1.x's base page held it (BP_DMA: its count, then at most CMDMAX characters), for
;      GWINIT (p2/gwinit.s);
;   5. (GW5) YLDINI: whether group $04 has PROC_YIELD, for INKEY$ (816/bdos.s); then S at its page's top (STKHI's:
;      TXSS), then 1.x's own start, GWINIT and INITSA, which never return.

.include "gwbasic.inc"
.include "os2.inc"

.export GW2GO, CMDTL
.import GW816I, GWINIT, INITSA, DIRBUF, YLDINI

CMDMAX          = 126                  ; the command line's characters kept
CMDTL           = DIRBUF               ; (P4's directory record, 128 bytes, free till FILES or KILL runs)

.code

GW2GO:          REP     #$30           ; (16 bits already: said, for tools/native.py's reading)
                .a16
                .i16
                PHY                    ; the command line's bank
                PHX                    ;   and address
                LDX     #0             ; 1. the direct page zeroed
@dp:            STZ     $00,X
                INX
                INX
                CPX     #$0100
                BCC     @dp
                LDA     #MAB_SIZE      ; 2. the workspace's bank
                STA     T0 + MAB_LEN
                LDA     #MAF_BANK
                STA     T0 + MAB_FLAGS
                LDA     #MEM_BANK
                STA     T0 + MAB_PAGES
                TDC
                CLC
                ADC     #T0
                LDY     #0
                LDX     #MEM_ALLOC
                JSL     OS_CALL
                BCC     @ws
                SEP     #$20
                .a8
                PHK
                PLA
                REP     #$20
                .a16
                AND     #$00FF
                TAY
                LDA     #.loword(NOMEM)
                LDX     #CON_WRITE
                JSL     OS_CALL
                LDA     #E_NOMEM
                LDX     #OS_EXIT
                JSL     OS_CALL        ; (never returns)
@ws:            TXA                    ; the bank, the data bank's
                STZ     T0
                STZ     T0+2
                STZ     T0+4
                STZ     T0+6
                SEP     #$30
                .a8
                .i8
                PHA
                PLB
                JSR     GW816I         ; 3.
                REP     #$30           ; 4. the command line to CMDTL
                .a16
                .i16
                PLA
                STA     T0
                PLA
                STA     T0+2
                SEP     #$20
                .a8
                LDY     #0
@cl:            LDA     [T0],Y
                BEQ     @ce
                STA     CMDTL+1,Y
                INY
                CPY     #CMDMAX
                BCC     @cl
@ce:            TYA
                STA     CMDTL
                STZ     T0
                STZ     T0+1
                STZ     T0+2
                SEP     #$30
                .i8
                JSR     YLDINI         ; (GW5) whether INKEY$ may yield (816/bdos.s)
                LDX     #$FF           ; 5. 1.x's start
                TXSS
                JSR     GWINIT
                JMP     INITSA

.rodata
NOMEM:          .byte   "GW-BASIC: not enough memory for its workspace (a bank of 64 KB)", 13, 10, 0
