; run.s: the processes group, $04, and the kernel's side of the loader (stage S7, D3, D6, D8: hw/future/s7-loader.md).
;
; A .816 program is loaded by OOFS.BIN's C (oodos2/fs/ld.c, the image's fourth entry, through fs.s's shim): its file
; opened by path, its header and segments checked, each segment given pages for the program's ID, read, relocated,
; its BSS zeroed. This side picks the process record and the ID, gives the C its arguments (ld_args, kernel.inc's
; LDA_), then takes from the bank 0 pool the program's direct page, its stack and a page for its command line, fills
; its record and (P2) its kernel stack, and starts it (sched.s's k_runwait: on its own stack, at oscall.s's
; prog_start). If anything fails, everything the ID holds is freed and the record
; is free again: the C never frees.
;
; One program runs at a time (D8, single-tasking): PROC_RUN starts the child and waits, in the call, for its end;
; the parent goes on with the child's exit code. So a program can run another, seven deep (K_PROCS less the kernel's
; record), and each child's ID is its record's place: the second record is ID 2, and so on.
;
; (S8, hw/future/s8-shell.md) The system and the shell: at boot, sys_start mounts the card's SYSTEM.OOF as the volume
; SYSTEM: (the owner's decision of 2026-12-04, D6), makes it the kernel's current volume, and runs the shell,
; SYSTEM:/System/SHELL.816, with SYSTEM:/System/Startup as its command line the first time (a script for it to run)
; and none after; whenever the shell ends, it runs it again. It returns only when it can't (no file calls, no
; SYSTEM.OOF, no shell, or the shell faulted), having said why: boot.s's console then waits for Return to try again.
; S7's ^R, START.816 on the first mounted volume, is gone with the idle loop.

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
rn_kstk:        .res    2              ;   (P2) its kernel stack
sy_mtb:         .res    MTB_SIZE       ; (S8) sys_mount's FS_MOUNT block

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
        jsr     k_runwait              ; (P2) started, and waited for: X its record, collected
        bcc     :+
        jmp     prog_guard             ; (P2) the caller's guard changed: it ends as a fault (its child never ran)
:       lda     a:PR_WHY,x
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
        ldx     K_PROG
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
        ldx     K_CUR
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
        lda     K_CUR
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
; running process (K_CUR), ld_args's LDA_FLAGS as the caller set them: a free record taken, its ID's memory given,
; (P2) its kernel stack taken and the guards written, the record filled. Carry clear: rn_rec the record, ready for
; k_runwait. Carry set: A the error, everything freed.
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
        ldy     K_CUR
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
        lda     K_CUR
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
        lda     #OWN_KERNEL            ; (P2) its kernel stack: the kernel's, so that its own end (k_owner_free)
        ldx     #K_KSTK_PAGES          ;   doesn't free what it runs on, but private, its alone. Taken last, so a
        jsr     b0_alloc_priv          ;   failure has nothing of the kernel's to give back
        bcc     :+
        jmp     run_nomem
:       stx     rn_kstk
        A16                            ; the guards (sched.md's question 18): its kernel stack's lowest word,
        lda     #K_GUARD               ;   and its stack's
        sta     f:$000000,x
        ldx     rn_stk
        sta     f:$000000,x
        A8
        ldx     rn_cmd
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
        ;  The record: what prog_start starts it from.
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
        lda     rn_kstk
        sta     a:PR_KSTK,x            ; (P2)
        A8
        lda     ld_args + LDA_DBR
        sta     a:PR_DBR,x
        lda     #$FF
        sta     a:PR_CPU,x             ; (P2) on no CPU; its affinity k_start's
        sta     a:PR_AFFIN,x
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

; --- the system and the shell (S8) ------------------------------------------------------------------------------------

; sys_start: SYSTEM.OOF mounted as SYSTEM: (sys_mount), then the shell run, and run again each time it ends. Back
; only when it can't be run, having said why (and then everything its ID held is freed, as for any program): no file
; calls, no system volume, a shell the loader refuses, or one that faulted (PROPOSED: a shell that faults would
; fault again). The shell's Break: a second within a second (oscall.s's brk_note) leaves to the ROM's monitor;
; otherwise said, and the shell runs again. A 8 bits, X and Y 16; A, X and Y changed.
sys_start:
        .a8
        .i16
        lda     ofs_up
        bne     :+
        ldx     #.loword(s_nofs)
        jmp     k_puts
:       lda     #1
        sta     sy_first
@again: jsr     k_reap                 ; (P2) the reaper: a zombie no parent will collect (none until P3's orphans)
        jsr     sys_mount              ; (each time: a card change drops SYSTEM:, and it is mounted again)
        bcc     :+
        rts
:       A16
        lda     #.loword(s_shell)
        sta     rn_path
        lda     #^s_shell
        sta     rn_path + 2
        stz     rn_args
        stz     rn_args + 2
        lda     sy_first
        and     #$00FF
        beq     :+
        lda     #.loword(s_startup)    ; the first time: SYSTEM:/System/Startup, its script
        sta     rn_args
        lda     #^s_startup
        sta     rn_args + 2
:       stz     ld_args + LDA_DBR      ; (and LDA_FLAGS: none)
        jsr     run_load
        bcc     :+
        sta     k_num
        A8
        ldx     #.loword(s_noshell)
        jsr     k_puts
        jsr     k_dec
        jmp     k_crlf
:       A8
        stz     sy_first
        ldx     rn_rec
        lda     a:PR_FLAGS,x
        ora     #PF_SHELL
        sta     a:PR_FLAGS,x
        stx     sy_rec
        A16
        jsr     k_runwait              ; (P2) started, and waited for (the kernel's thread's guard is never found
        A8                             ;   changed here: k_sleep halts on it)
        ;  The shell's current volume and folder kept as the kernel's, for the next shell to start in (P8: a child
        ;  starts in its parent's). Its record is free, but what prog_end left in it is read before anything else.
        ldx     sy_rec
        ldy     #0
:       lda     a:PR_VOLUME,x
        sta     k_procs + PR_VOLUME,y
        inx
        iny
        cpy     #6                     ; PR_VOLUME (2) and PR_FOLDER (4)
        bcc     :-
        .assert PR_FOLDER = PR_VOLUME + 2, error, "sys_start: the volume and folder side by side"
        ldx     sy_rec
        lda     a:PR_WHY,x
        cmp     #PW_FAULT
        bne     :+
        ldx     #.loword(s_shfault)    ; (prog_end has said where)
        jmp     k_puts
:       cmp     #PW_BREAK
        beq     :+
        jmp     @again
:       bit     k_brk2
        bpl     :+
        ldx     #.loword(s_brk_mon)
        jsr     k_leave                ; (back only with a ROM older than BIOS 0.8, having said so)
        jmp     @again
:       ldx     #.loword(s_brk_one)
        jsr     k_puts
        jmp     @again

; sys_mount: the card's SYSTEM.OOF mounted as SYSTEM:, read-write, by the file group for the kernel (fs_h, its own
; record the caller), and made the kernel's current volume, its root (a child starts in its parent's: the shell
; there). Carry clear: mounted, or SYSTEM: already is. Carry set: not, and said why. A 8 bits, X and Y 16; A, X and
; Y changed.
sys_mount:
        .a8
        .i16
        A16
        lda     #MTB_SIZE
        sta     sy_mtb + MTB_LEN
        stz     sy_mtb + MTB_FLAGS
        lda     #.loword(s_sysoof)
        sta     sy_mtb + MTB_PATH
        lda     #^s_sysoof
        sta     sy_mtb + MTB_PATH + 2
        lda     #.loword(s_sysname)
        sta     sy_mtb + MTB_NAME
        lda     #^s_sysname
        sta     sy_mtb + MTB_NAME + 2
        lda     #FS_MOUNT
        sta     oc_fn
        lda     #.loword(sy_mtb)
        ldy     #^sy_mtb
        jsr     fs_h
        bcc     @new
        cmp     #E_EXISTS
        beq     @ok                    ; mounted already (the shell ran before, and the card wasn't changed): the
        cmp     #E_BUSY                ; name taken, or SYSTEM.OOF's file mounted already, whichever the file
        beq     @ok                    ; group sees first
        sta     k_num
        A8
        ldx     #.loword(s_nosys)      ; no SYSTEM.OOF on the card, or one OODOS can't mount: its code
        lda     k_num
        cmp     #E_NOTFOUND
        bne     :+
        ldx     #.loword(s_nosys2)
:       jsr     k_puts
        jsr     k_dec
        jsr     k_crlf
        sec
        rts
@new:   .a16
        lda     #FS_CHDIR
        sta     oc_fn
        lda     #.loword(s_sysroot)
        ldy     #^s_sysroot
        jsr     fs_h
        A8
        ldx     #.loword(s_sysup)
        jsr     k_puts
@ok:    A8
        clc
        rts

        .bss
sy_first:       .res    1              ; 1: the shell's first run, Startup its command line
sy_rec:         .res    2              ; the shell's record

        .rodata
s_sysoof:       .byte   "SYSTEM.OOF", 0
s_sysname:      .byte   "SYSTEM", 0
s_sysroot:      .byte   "SYSTEM:/", 0
s_shell:        .byte   "SYSTEM:/System/SHELL.816", 0
s_startup:      .byte   "SYSTEM:/System/Startup", 0
s_sysup:        .byte   "System: SYSTEM.OOF mounted as SYSTEM:", $0D, $0A, 0
s_nofs:         .byte   "OODOS: no file calls (no OOFS.BIN): no system volume and no shell", $0D, $0A, 0
s_nosys:        .byte   "OODOS: SYSTEM.OOF can't be mounted as SYSTEM:: error ", 0
s_nosys2:       .byte   "OODOS: no SYSTEM.OOF on the card: no system volume and no shell; error ", 0
s_noshell:      .byte   "OODOS: SYSTEM:/System/SHELL.816 can't be run: error ", 0
s_shfault:      .byte   "OODOS: the shell faulted", $0D, $0A, 0
