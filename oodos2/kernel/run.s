; run.s: the processes group, $04, and the kernel's side of the loader (stage S7, D3, D6, D8: hw/future/s7-loader.md).
;
; A .816 program is loaded by OOFS.BIN's C (oodos2/fs/ld.c, the image's fourth entry, through fs.s's shim): its file
; opened by path, its header and segments checked, each segment given pages for the program's ID, read, relocated,
; its BSS zeroed. This side picks the process record and the ID, gives the C its arguments (ld_args, kernel.inc's
; LDA_), then takes from the bank 0 pool the program's direct page, its stack and a page for its command line, fills
; its record, and starts it (oscall.s's prog_go). If anything fails, everything the ID holds is freed and the record
; is free again: the C never frees.
;
; One program runs at a time (D8, single-tasking): PROC_RUN starts the child and waits, in the call, for its end;
; the parent goes on with the child's exit code. So a program can run another, seven deep (K_PROCS less the kernel's
; record), and each child's ID is its record's place: the second record is ID 2, and so on.
;
; ^R at the idle loop (oscall.s's prog_run), with no S4 OO2P image at $020000, runs /START.816 on the first mounted
; volume (run_start: PROPOSED, s7-loader.md); its end is said on the console as S4's was.

        .include "kernel.inc"

        .zeropage
rn_p:           .res    4              ; a caller's block (+3 0)
rn_path:        .res    4              ; the program's path (+3 0)
rn_args:        .res    4              ; its command line, 0 for none (+3 0)
rn_q:           .res    4              ; where its command line goes, bank 0 (+3 0)

        .bss
ld_args:        .res    LDA_SIZE       ; the loader's argument: fs.h's struct ld_args
rn_rec:         .res    2              ; the new program's record
rn_id:          .res    1              ;   its ID
rn_alen:        .res    2              ;   its command line's length
rn_spg:         .res    2              ;   its stack's pages
rn_dp:          .res    2              ;   its direct page
rn_stk:         .res    2              ;   its stack's lowest address
rn_cmd:         .res    2              ;   its command line's page

        .code

; --- group $04 -------------------------------------------------------------------------------------------------------
; Each handler as oscall.s's table calls it: A and Y the caller's, A, X and Y 16 bits, the kernel's D and data bank.

; PROC_RUN: A/Y a block (PRB_): the program at its path run with its command line, the caller waiting for its end.
; A its exit code and X how it ended (PW_); or the error: E_NOFUNC without OOFS.BIN, E_BADARG for a block or a command
; line out of range, E_FULL with no record free, and the loader's (E_NOTFOUND, E_ISDIR, E_BADPROG, E_NOMEM, a file
; group's code).
proc_run:
        .a16
        .i16
        sta     rn_p
        tya
        and     #$00FF
        sta     rn_p + 2
        lda     ofs_up
        and     #$00FF
        bne     :+
        lda     #E_NOFUNC
        sec
        rts
:       lda     [rn_p]                 ; PRB_LEN
        cmp     #PRB_SIZE
        bcc     @badarg
        ldy     #PRB_FLAGS
        lda     [rn_p],y
        bne     @badarg
        ldy     #PRB_PATH
        lda     [rn_p],y
        sta     rn_path
        ldy     #PRB_PATH + 2
        lda     [rn_p],y
        and     #$00FF
        sta     rn_path + 2
        ldy     #PRB_ARGS
        lda     [rn_p],y
        sta     rn_args
        ldy     #PRB_ARGS + 2
        lda     [rn_p],y
        and     #$00FF
        sta     rn_args + 2
        stz     ld_args + LDA_DBR      ; (and LDA_FLAGS: none)
        jsr     run_load
        bcs     @ret
        ldx     rn_rec
        phx                            ; (a child of the child would change rn_rec)
        jsr     prog_go
        plx
        lda     a:PR_WHY,x
        and     #$00FF
        pha
        lda     a:PR_EXIT,x
        plx
        clc
@ret:   rts
@badarg:
        lda     #E_BADARG
        sec
        rts

; PROC_ARGS: A the running program's command line's address, X its bank (E_BADARG for the kernel's own call).
proc_args:
        .a16
        .i16
        ldx     k_prog
        beq     :+
        lda     a:PR_ARGS + 2,x
        and     #$00FF
        pha
        lda     a:PR_ARGS,x
        plx
        clc
        rts
:       lda     #E_BADARG
        sec
        rts

; PROC_SELF: A the caller's process ID, X its parent's (the kernel's own call: 1 and 0).
proc_self:
        .a16
        .i16
        ldx     k_cur
        lda     a:PR_PARENT,x
        and     #$00FF
        pha
        lda     a:PR_ID,x
        and     #$00FF
        plx
        clc
        rts

; PROC_CWD: A/Y a block (CWB_): the caller's current volume and folder as a path, by the C (fs.c's fs_cwd). A the
; path's length; E_NOFUNC without OOFS.BIN, E_NOTFOUND with no current volume, E_BADARG if it doesn't fit.
proc_cwd:
        .a16
        .i16
        sta     ld_args + LDA_PTR
        tya
        and     #$00FF
        sta     ld_args + LDA_PTR + 2
        lda     ofs_up
        and     #$00FF
        bne     :+
        lda     #E_NOFUNC
        sec
        rts
:       lda     #LD_CWD
        sta     ld_args + LDA_OP
        lda     k_cur
        sta     ld_args + LDA_PROC
        lda     #^k_procs
        sta     ld_args + LDA_PROC + 2
        stz     ld_args + LDA_RA
        ldx     #OFE_LOAD
        jsr     ofs_enter
        lda     ofs_res
        bne     :+
        lda     ld_args + LDA_RA
        clc
        rts
:       sec
        rts

        .rodata
g_proc:         .word   .loword(proc_run), .loword(proc_args), .loword(proc_self), .loword(proc_cwd)
        .assert PROC_RUN = $0400 && PROC_ARGS = $0401 && PROC_SELF = $0402 && PROC_CWD = $0403, error, "g_proc"
        .assert (* - g_proc) / 2 = PROC_OPS, error, "g_proc: PROC_OPS"
        .code

; --- loading -----------------------------------------------------------------------------------------------------------

; run_load: the program at rn_path (the caller's string), with the command line at rn_args (0 none), loaded for the
; running process (k_cur), ld_args's LDA_FLAGS as the caller set them: a free record taken, its ID's memory given,
; the record filled. Carry clear: rn_rec the record, ready for prog_go. Carry set: A the error, everything freed.
; A, X and Y 16 bits in and out, the kernel's D and data bank.
run_load:
        .a16
        .i16
        ;  The command line's length: PROC_ARGMAX at most.
        stz     rn_alen
        lda     rn_args
        ora     rn_args + 2
        beq     @free
        A8
        ldy     #0
:       lda     [rn_args],y
        beq     :+
        iny
        cpy     #PROC_ARGMAX + 1
        bcc     :-
        A16
        lda     #E_BADARG
        sec
        rts
:       A16
        sty     rn_alen
@free:  ;  A free record: its place is its ID.
        ldx     #.loword(k_procs) + PR_SIZE
        A8
        lda     #2
        sta     rn_id
:       lda     a:PR_STATE,x
        beq     @take
        inc     rn_id
        A16
        txa
        clc
        adc     #PR_SIZE
        tax
        A8
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     :-
        A16
        lda     #E_FULL
        sec
        rts
@take:  .a8
        stx     rn_rec                 ; the record emptied, then its ID and its parent, taken
        A16
        txa
        clc
        adc     #PR_SIZE
        sta     rn_q                   ;   (its end)
        A8
        txy
:       lda     #0
        sta     a:0,y
        iny
        cpy     rn_q
        bcc     :-
        A16
        lda     #PR_SIZE
        sta     a:PR_LEN,x
        A8
        lda     rn_id
        sta     a:PR_ID,x
        lda     #PS_LOADING
        sta     a:PR_STATE,x
        ldy     k_cur
        lda     a:PR_ID,y
        sta     a:PR_PARENT,x
        jsr     run_name
        ;  The C: the file read into the ID's pages, relocated; the child's current volume and folder set.
        A16
        lda     #LD_LOAD
        sta     ld_args + LDA_OP
        lda     rn_id
        and     #$00FF
        sta     ld_args + LDA_OWNER
        lda     rn_path
        sta     ld_args + LDA_PTR
        lda     rn_path + 2
        sta     ld_args + LDA_PTR + 2
        lda     k_cur
        sta     ld_args + LDA_PROC
        lda     #^k_procs
        sta     ld_args + LDA_PROC + 2
        lda     rn_rec
        sta     ld_args + LDA_CHILD
        lda     #^k_procs
        sta     ld_args + LDA_CHILD + 2
        ldx     #OFE_LOAD
        jsr     ofs_enter
        lda     ofs_res
        beq     :+
        jmp     run_fail
:       ;  From the bank 0 pool, the ID's too: its direct page, its stack, its command line's page.
        lda     ld_args + LDA_DP
        clc
        adc     #$00FF
        xba
        and     #$00FF
        tax
        A8
        lda     rn_id
        jsr     b0_alloc
        bcc     :+
        jmp     run_nomem
:       stx     rn_dp
        A16
        lda     ld_args + LDA_STACK
        clc
        adc     #$00FF
        xba
        and     #$00FF
        sta     rn_spg
        tax
        A8
        lda     rn_id
        jsr     b0_alloc
        bcc     :+
        jmp     run_nomem
:       stx     rn_stk
        lda     rn_id
        ldx     #1
        jsr     b0_alloc
        bcc     :+
        jmp     run_nomem
:       stx     rn_cmd
        ;  The command line copied in, 0-ended.
        stx     rn_q
        stz     rn_q + 2
        ldy     #0
        cpy     rn_alen
        beq     @end
:       lda     [rn_args],y
        sta     [rn_q],y
        iny
        cpy     rn_alen
        bcc     :-
@end:   lda     #0
        sta     [rn_q],y
        ;  The record: what prog_go starts it from.
        ldx     rn_rec
        A16
        lda     rn_stk
        sta     a:PR_STACK,x
        lda     rn_spg
        xba
        sta     a:PR_STKSZ,x
        lda     rn_dp
        sta     a:PR_DP,x
        lda     ld_args + LDA_ENTRY
        sta     a:PR_ENTRY,x
        lda     ld_args + LDA_ENTRY + 2
        and     #$00FF
        sta     a:PR_ENTRY + 2,x
        lda     rn_cmd
        sta     a:PR_ARGS,x
        stz     a:PR_ARGS + 2,x        ; (bank 0)
        A8
        lda     ld_args + LDA_DBR
        sta     a:PR_DBR,x
        A16
        clc
        rts

; run_nomem, run_fail: the load's end when it went wrong: everything the ID holds freed, its record free again. A
; (16 bits) the error (run_fail), E_NOMEM (run_nomem); carry set. Either width in.
run_nomem:
        A16
        lda     #E_NOMEM
run_fail:
        .a16
        .i16
        pha
        A8
        lda     rn_id
        jsr     k_owner_free
        ldx     rn_rec
        lda     #PS_FREE
        sta     a:PR_STATE,x
        A16
        pla
        sec
        rts

; run_name: the record at X (rn_rec) named by the path's last name (after its last '/' or ':'), 15 characters at
; most. A 8 bits; X kept; Y changed.
run_name:
        .a8
        .i16
        ldy     #0
        sty     rn_q                   ; rn_q: the last name's start
:       lda     [rn_path],y
        beq     @copy
        iny
        cmp     #'/'
        beq     :+
        cmp     #':'
        bne     :-
:       sty     rn_q
        bra     :--
@copy:  ldy     rn_q
        phx
:       lda     [rn_path],y
        sta     a:PR_NAME,x
        beq     @done
        iny
        inx
        A16
        tya
        sec
        sbc     rn_q
        cmp     #15
        A8
        bcc     :-
        lda     #0
        sta     a:PR_NAME,x
@done:  plx
        rts

; --- ^R's program ------------------------------------------------------------------------------------------------------

; run_start: ^R at the idle loop with no OO2P image at $020000 (oscall.s's prog_run): /START.816 on the first mounted
; volume, run with no command line, its end said by prog_end; or why not. A 8 bits, X and Y 16; A, X and Y changed.
run_start:
        .a8
        .i16
        lda     ofs_up
        bne     :+
        ldx     #.loword(s_nofs)
        jmp     k_puts
:       A16
        lda     #.loword(s_start)
        sta     rn_path
        lda     #^s_start
        sta     rn_path + 2
        stz     rn_args
        stz     rn_args + 2
        lda     #LDF_FIRSTVOL << 8     ; LDA_DBR 0, LDA_FLAGS LDF_FIRSTVOL
        sta     ld_args + LDA_DBR
        jsr     run_load
        bcs     @err
        ldx     rn_rec
        jsr     prog_go
        A8
        rts
@err:   sta     k_num
        A8
        ldx     #.loword(s_nostart)
        jsr     k_puts
        jsr     k_dec
        jmp     k_crlf

        .rodata
s_start:        .byte   "/START.816", 0
s_nofs:         .byte   $0D, $0A, "OODOS: no program: no OO2P image at 02:0000, and no file calls for START.816", $0D, $0A, 0
s_nostart:      .byte   $0D, $0A, "OODOS: no OO2P image at 02:0000, and /START.816 on the first volume can't be run: error ", 0
