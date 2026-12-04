;;; crt0.s: stage S1's start for Calypsi's 65816 code (as65816), and the trial's two assembly routines (D9:
;;; assembly in the compiler's own assembler, called from C and calling back into it). The same contract as
;;; ../vbcc/crt0.s:
;;;   $010000  JML start      the entry, called by the ROM monitor's C command (JSL, native, A, X and Y 8 bits)
;;;   $010004  s1_mark        an RTL alone, where the harness stops
;;; start gives the C code a direct page at $3F00 (link.scm's DirectPage, Calypsi's 20 bytes of pseudo-registers
;;; in it) and a stack from $7FFF down, both in bank 0, the data bank of link.scm's near bank, calls main with
;;; A, X and Y 16 bits, and returns to the monitor with its stack, direct page, data bank and P put back.
;;; Linked with --hosted, so the data are initialised by the load and there is no copy to make here.

              .rtmodel cstartup,"s1"
              .rtmodel version,"1"
              .rtmodel core,"*"

              .extern main, s1_callback
              .extern _Dp, _Vfp
              .extern _DirectPageStart, _NearBaseAddress

S1_STACK      .equ    0x7fff
S1_SAVESP     .equ    0x3efe
BIOS_PUTC     .equ    0xff0008

              .section s1head, root, noreorder
              .public __program_root_section, __program_start, s1_mark
__program_root_section:
__program_start:
              jmp     long:start
s1_mark:      rtl

              .section farcode, text
start:        php
              rep     #0x30
              phb
              phd
              tsc
              sta     long:S1_SAVESP
              lda     ##_DirectPageStart
              tcd
              lda     ##S1_STACK
              tcs
              stz     dp:.tiny(_Vfp+2)
              lda     ##.word2 _NearBaseAddress
              xba
              pha
              plb
              plb
              lda     ##0               ; argc
              jsl     long:main
              tay
              lda     long:S1_SAVESP
              tcs
              pld
              plb
              plp
              rtl

;;; The hooks the linker asks a C startup for (data copied, streams, a heap): none is needed here (--hosted loads
;;; the data in place, and the trial has no streams or heap), so they are labels on an RTL that nothing calls.
              .section farcode, text
              .public __data_initialization_needed, __call_initialize_global_streams, __call_heap_initialize
__data_initialization_needed:
__call_initialize_global_streams:
__call_heap_initialize:
              rtl

;;; void s1_putc(int c): c in A (16 bits), by BIOS_PUTC with 8-bit registers.
              .section farcode, text
              .public s1_putc
s1_putc:      php
              sep     #0x30
              jsl     long:BIOS_PUTC
              plp
              rtl

;;; uint32_t s1_asm_sum(uint32_t a, uint16_t b, uint16_t c): s1_callback(a + b) + c.
;;; Calypsi's convention: a in A (low word) and X (high word), b in _Dp[0-1], c in _Dp[4-5]; the result in A and X;
;;; _Dp[0-7] are lost across a call, so c is kept on the stack.
              .section farcode, text
              .public s1_asm_sum
s1_asm_sum:   ldy     dp:.tiny(_Dp+4)
              phy
              clc
              adc     dp:.tiny _Dp
              bcc     s1_sum_nc
              inx
s1_sum_nc:    jsl     long:s1_callback
              clc
              adc     1,s
              bcc     s1_sum_done
              inx
s1_sum_done:  ply
              rtl
