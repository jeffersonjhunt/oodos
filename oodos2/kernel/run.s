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
; PROC_RUN starts the child and waits, in the call, for its end; the parent goes on with the child's exit code. So a
; program can run another, as deep as the records and bank 0's pool allow, and each child's ID is its record's place
; (the lowest free: question 8 (a)): the second record is ID 2, and so on. (P3: hw/future/sched.md, section 6) Programs
; run beside each other too: PROC_START starts a child without waiting, PROC_WAIT collects one that ended, PROC_KILL
; and PROC_KILLTREE end others, PROC_LIST lists them, PROC_YIELD gives up a slice, PROC_FG gives the console,
; PROC_ADOPT takes orphans; group $04 at interface 2. A program's command line is in a page of its own beyond bank 0
; (question 7: bank 0's pool is what limits the processes).
;
; (S8, hw/future/s8-shell.md) The system and the shell: at boot, sys_start mounts the card's SYSTEM.OOF as the volume
; SYSTEM: (the owner's decision of 2026-12-04, D6), makes it the kernel's current volume, and runs the shell,
; SYSTEM:/System/SHELL.816, with SYSTEM:/System/Startup as its command line the first time (a script for it to run)
; and none after; whenever the shell ends, it runs it again. It returns only when it can't (no file calls, no
; SYSTEM.OOF, no shell, or the shell faulted), having said why: boot.s's console then waits for Return to try again.
; S7's ^R, START.816 on the first mounted volume, is gone with the idle loop.

        .include "kernel.inc"
        .macpack longbranch

        .zeropage
rn_p:           .res    4              ; a caller's block (+3 0)
rn_path:        .res    4              ; the program's path (+3 0)
rn_args:        .res    4              ; its command line, 0 for none (+3 0)
rn_q:           .res    4              ; where its command line goes (P3: beyond bank 0) (+3 0)
rn_e:           .res    4              ; (2.14, oodos issue 40) the caller's environment, copied for the new program

        .bss
ld_args:        .res    LDA_SIZE       ; the loader's argument: fs.h's struct ld_args
rn_rec:         .res    2              ; the new program's record
rn_id:          .res    1              ;   its ID
rn_alen:        .res    2              ;   its command line's length
rn_spg:         .res    2              ;   its stack's pages
rn_dp:          .res    2              ;   its direct page
rn_stk:         .res    2              ;   its stack's lowest address
rn_cmd:         .res    2              ;   its command line's page (P3: the page allocator's, beyond bank 0)
rn_n:           .res    2              ; (P3) PROC_LIST's room left, PROC_KILLTREE's count
rn_cnt:         .res    2              ;   PROC_LIST's entries filled, and the processes there are
rn_root:        .res    2              ;   PROC_KILLTREE's root record; PROC_LIST's count of processes
rn_off:         .res    2              ;   PROC_LIST's offset in the block
rn_fl:          .res    1              ;   PROC_LIST's flags, a counter; PROC_ADOPT's setting
rn_kstk:        .res    2              ;   (P2) its kernel stack
rn_prf:         .res    2              ;   (build 42) prb_load: the PRF_ flags refused, then those given
rn_last:        .res    1              ;   (2.13, oodos issue 95) bit 7: the last record, COM1's shell's (sys_start)
rn_en:          .res    2              ;   (2.14, oodos issue 40) run_env: the bytes of the caller's environment's pages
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
        jsr     fk_take                ; (P5) the loader's globals (rn_, ld_args) under the file lock
        ldx     #0                     ; (PRB_FLAGS: none)
        jsr     prb_load
        ldx     rn_rec
        jsr     fk_drop                ; (A, X and the carry kept)
        bcs     @ret
        jsr     k_runwait              ; (P2) started, and waited for: X its record, collected
        bcc     :+
        cmp     #0
        bne     @kill
        jmp     prog_guard             ; (P2) the caller's guard changed: it ends as a fault
@kill:  jmp     prog_killed            ; (P3) the caller is to end (a kill, a Break): its child runs on
:       lda     a:PR_WHY,x
        and     #$00FF
        pha
        lda     a:PR_EXIT,x
        plx
        clc
@ret:   rts

; PROC_START: (P3) A/Y a block (PRB_), as PROC_RUN's: the program started beside the caller, which doesn't wait. A its
; ID. It is in the background: the console stays the caller's (PROC_FG gives it). Its end is the caller's to collect
; (PROC_WAIT), or its new parent's if the caller ends first (sched.s's k_ended). Errors as PROC_RUN's.
proc_start:
        .a16
        .i16
        jsr     fk_take                ; (P5) the loader's globals under the file lock
        ldx     #PRF_PARK
        jsr     prb_load
        ldx     rn_rec
        jsr     fk_drop                ; (A, X and the carry kept)
        bcs     :+
        jsr     k_start
        lda     a:PR_ID,x
        and     #$00FF
        clc
:       rts

; prb_load: PROC_RUN's and PROC_START's block (A/Y; X the PRF_ flags it may have) read and its program loaded (run_load):
; carry clear and rn_rec its record; carry set and A the error. (Build 42) With PRF_PARK, or run or started by one that
; parks itself, it parks (SF_PARK: oscall.s's k_park). (P3) A caller that is to end (SF_KILL: PROC_KILLTREE's) starts nothing: E_BREAK.
prb_load:
        .a16
        .i16
        sta     rn_p
        tya
        and     #$00FF
        sta     rn_p + 2
        txa
        eor     #$FFFF
        sta     rn_prf                 ; the flags it mayn't have
        lda     ofs_up
        and     #$00FF
        bne     :+
        lda     #E_NOFUNC
        sec
        rts
:       ldx     K_CUR                  ; ((2.17, review R266-9) the caller's program to end, from another thread's
        K_LEAD                         ;   fault or exit, or its end begun: no child to outlive it)
        lda     a:PR_SFLAGS,x
        ora     a:PR_SFLAGS,y
        and     #SF_KILL
        bne     :+
        lda     a:PR_TFLAGS,y
        and     #TF_ENDING
        beq     :++
:       lda     #E_BREAK
        sec
        rts
:       lda     [rn_p]                 ; PRB_LEN
        cmp     #PRB_SIZE
        bcc     @badarg
        ldy     #PRB_FLAGS
        lda     [rn_p],y
        bit     rn_prf
        bne     @badarg
        sta     rn_prf                 ; (under the file lock, across the load's sleeps)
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
        K_LEADX                        ; (build 42) does it park? ((2.17) its program: the leader's)
        lda     a:PR_SFLAGS,x
        ldx     rn_rec
        and     #SF_PARK
        ora     rn_prf
        beq     :+
        A8
        lda     a:PR_SFLAGS,x
        ora     #SF_PARK
        sta     a:PR_SFLAGS,x
        A16
:       clc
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
        K_LEAD                         ; ((2.17) the program's: its leader's)
        tyx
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

; PROC_SELF: A the caller's process ID, X its parent's (the kernel's own call: 1 and 0). (2.17) From a thread, its
; program's: the leader's parent (a thread's own PR_PARENT is 0).
proc_self:
        .a16
        .i16
        K_LEADX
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
        ldx     #LD_CWD
        bra     pcw
; PROC_STDIO: (P8) A/Y a block (SIB_): the caller's three streams told, and those its flags name set, by the C (fs.c's
; fs_stdio). A 0; E_NOFUNC without OOFS.BIN, and fs_stdio's errors.
proc_stdio:
        .a16
        .i16
        ldx     #LD_STDIO
        bra     pcw
; PROC_PATH: (2.14, oodos issue 40) A/Y a block (PPB_): a process's program file as a full path, by the C (fs.c's
; fs_path). A the path's length; E_NOFUNC without OOFS.BIN, and fs_path's errors.
proc_path:
        .a16
        .i16
        ldx     #LD_PATH
        bra     pcw
; PROC_ENVGET, PROC_ENVSET, PROC_ENVLIST: (2.14, oodos issue 40) A/Y a block (EVB_; PROC_ENVLIST's CWB_): a variable
; of the caller's environment read, set or removed, or the whole of it read, by the C (ld.c's env_call). A the value's
; length, 0, or the whole's length; E_NOFUNC without OOFS.BIN, and env_call's errors.
proc_envget:
        .a16
        .i16
        ldx     #LD_ENVGET
        bra     pcw
proc_envset:
        .a16
        .i16
        ldx     #LD_ENVSET
        bra     pcw
proc_envlist:
        .a16
        .i16
        ldx     #LD_ENVLIST
        bra     pcw
; PROC_OUTBUF: (hw/future/redir-buffer.md) A the bytes a redirected output's buffer is made with from here on, $FFFF for
; no change, by the C (fs.c's fs_outbuf). A as it was; E_BADARG, a size out of range; E_NOFUNC without OOFS.BIN.
proc_outbuf:
        .a16
        .i16
        ldx     #LD_OUTBUF
pcw:    jsr     fk_take                ; (P5) ld_args under the file lock
        stx     ld_args + LDA_OP
        jsr     pcw_go
        jmp     fk_drop
pcw_go: sta     ld_args + LDA_PTR
        tya
        and     #$00FF
        sta     ld_args + LDA_PTR + 2
        lda     ofs_up
        and     #$00FF
        bne     :+
        lda     #E_NOFUNC
        sec
        rts
:       ldx     K_CUR                  ; ((2.17) the program's record, its leader: its folder, streams, environment)
        lda     a:PR_LEAD,x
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

; PROC_WAIT: (P3) A/Y a block (PWB_): a child of the caller that has ended collected, the one PWB_ID names or (0) any;
; its ID, exit code and how it ended into the block, A its ID. With none ended yet, the caller sleeps on its own
; record (os_wait: sched.s's k_ended wakes it at a child's end) and the call starts again; with PWF_NOHANG, E_BUSY.
; E_NOTFOUND: no such child (or, for 0, no child at all). E_BADARG: the block's length or flags.
proc_wait:
        .a16
        .i16
        sta     rn_p
        tya
        and     #$00FF
        sta     rn_p + 2
        lda     [rn_p]                 ; PWB_LEN
        cmp     #PWB_OUT               ; (PWB_OUT, if it has room for it)
        jcc     @bad
        ldy     #PWB_FLAGS
        lda     [rn_p],y
        bit     #.loword(~PWF_NOHANG)
        jne     @bad
        ldy     #PWB_ID
        lda     [rn_p],y
        beq     @any
        cmp     #K_PROCS + 1
        jcs     @nf
        jsr     k_rec
        jsr     rn_child
        jcc     @nf
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        beq     @got
        bra     @none
@any:   stz     rn_n                   ; the caller's children: one that has ended, else how many there are
        ldx     #.loword(k_procs) + PR_SIZE
@scan:  jsr     rn_child
        bcc     @nx
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        beq     @got
        inc     rn_n
@nx:    txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @scan
        lda     rn_n
        beq     @nf
@none:  ldy     #PWB_FLAGS
        lda     [rn_p],y
        and     #PWF_NOHANG
        bne     @busy
        lda     K_CUR                  ; asleep until a child ends, then the call again
        jmp     os_wait
@got:   lda     a:PR_ID,x              ; X: the child that ended: told, then collected
        and     #$00FF
        ldy     #PWB_ID
        sta     [rn_p],y
        lda     a:PR_EXIT,x
        ldy     #PWB_EXIT
        sta     [rn_p],y
        lda     a:PR_WHY,x
        and     #$00FF
        ldy     #PWB_HOW
        sta     [rn_p],y
        lda     [rn_p]
        cmp     #PWB_SIZE
        bcc     :+
        lda     a:PR_OUTERR,x
        ldy     #PWB_OUT
        sta     [rn_p],y
:       jsr     k_collect
        lda     a:PR_ID,x
        and     #$00FF
        clc
        rts
@bad:   lda     #E_BADARG
        sec
        rts
@nf:    lda     #E_NOTFOUND
        sec
        rts
@busy:  lda     #E_BUSY
        sec
        rts

; rn_child: carry set if record X is a child of the caller's, living or ended (not free, not loading). A16 XY16. X
; and Y kept; A changed.
rn_child:
        .a16
        .i16
        lda     a:PR_STATE,x
        and     #$00FF
        beq     @no
        cmp     #PS_LOADING
        beq     @no
        lda     a:PR_FLAGS,x           ; ((2.17) a thread is no one's child: its PR_PARENT 0, and skipped)
        and     #PF_THREAD
        bne     @no
        lda     a:PR_TFLAGS,x          ; ((2.17, review R266-1) a PROC_RUN's child, its runner's alone)
        and     #TF_RUNW
        bne     @no
        phy
        ldy     K_CUR
        lda     a:PR_PARENT,x
        eor     a:PR_ID,y              ; (its parent's ID against the caller's: the low bytes)
        ply
        and     #$00FF
        bne     @no
        sec
        rts
@no:    clc
        rts

; rn_live: A a process ID: X its record if it is a living process (running, ready or asleep), carry clear; else carry
; set and A E_NOTFOUND. A16 XY16. Y kept.
rn_live:
        .a16
        .i16
        cmp     #1
        bcc     @nf
        cmp     #K_PROCS + 1
        bcs     @nf
        jsr     k_rec
        jsr     k_live
        bcc     @nf
        lda     a:PR_FLAGS,x           ; ((2.17) a thread's ID names no process: PROC_KILL, PROC_FG, PROC_KILLTREE)
        and     #PF_THREAD
        bne     @nf
        clc
        rts
@nf:    lda     #E_NOTFOUND
        sec
        rts

; PROC_KILL: (P3) A a process ID: it ends as Break would end it (E_BREAK, PW_BREAK: question 6 (a)) at its next safe
; point (sched.s's k_mark), the caller not waiting. A 0. E_BADARG: OODOS's own (1), or the caller (OS_EXIT is that).
; E_NOTFOUND: no such process running (an ID not taken, or one that has ended).
proc_kill:
        .a16
        .i16
        cmp     #1
        beq     @bad
        jsr     rn_live
        bcs     @ret
        txa                            ; ((2.17, review RT-21) its own program, from any of its threads)
        ldy     K_CUR
        cmp     a:PR_LEAD,y
        beq     @bad
        lda     #SF_KILL
        jsr     k_mark
        lda     #0
        clc
@ret:   rts
@bad:   lda     #E_BADARG
        sec
        rts

; PROC_LIST: (P3) A/Y a block (PLB_), its PLB_LEN the room (PLB_ENTRY at least): an entry (PLE_) for each process,
; ended ones still to be collected among them, as many as fit, in ID order; PLB_LEN the bytes filled and PLB_COUNT the
; entries. A the processes there are. E_BADARG: the room under PLB_ENTRY.
proc_list:
        .a16
        .i16
        sta     rn_p
        tya
        and     #$00FF
        sta     rn_p + 2
        lda     [rn_p]                 ; PLB_LEN: the room
        cmp     #PLB_ENTRY
        bcs     :+
        lda     #E_BADARG
        sec
        rts
:       sec
        sbc     #PLB_ENTRY
        sta     rn_n                   ; the room for entries
        stz     rn_cnt                 ; the entries filled
        stz     rn_root                ; the processes there are
        lda     #PLB_ENTRY
        sta     rn_off
        ldx     #.loword(k_procs)
@rec:   lda     a:PR_STATE,x
        and     #$00FF
        jeq     @nx                    ; (free)
        cmp     #PS_LOADING
        jeq     @nx
        lda     a:PR_FLAGS,x           ; ((2.17) a thread isn't a process: counted in its program's PLE_TICKS)
        and     #PF_THREAD
        jne     @nx
        inc     rn_root
        lda     rn_n
        cmp     #PLE_SIZE
        jcc     @nx                    ; no room for it
        sbc     #PLE_SIZE
        sta     rn_n
        inc     rn_cnt
        ldy     rn_off
        A8
        lda     a:PR_ID,x
        sta     [rn_p],y
        iny
        lda     a:PR_PARENT,x
        sta     [rn_p],y
        iny
        lda     a:PR_STATE,x
        cmp     #PS_RUNNING
        bne     :+
        lda     #PLS_RUNNING
        bra     @st
:       cmp     #PS_READY
        bne     :+
        lda     #PLS_READY
        bra     @st
:       cmp     #PS_SLEEP
        bne     :+
        lda     #PLS_WAITING
        bra     @st
:       lda     #PLS_ENDED
@st:    sta     [rn_p],y
        iny
        stz     rn_fl
        lda     a:PR_FLAGS,x           ; ((2.13) a terminal's)
        and     #PF_FG
        beq     :+
        lda     #PLF_FG
        tsb     rn_fl
:       lda     a:PR_FLAGS,x
        and     #PF_KERNEL
        beq     :+
        lda     #PLF_KERNEL
        tsb     rn_fl
:       lda     a:PR_SFLAGS,x
        and     #SF_ADOPT
        beq     :+
        lda     #PLF_ADOPT
        tsb     rn_fl
:       lda     a:PR_SFLAGS,x          ; (P6d)
        and     #SF_HOLD
        beq     :+
        lda     #PLF_HOLD
        tsb     rn_fl
:       A16                            ; (build 42) asleep until it is the foreground
        lda     a:PR_WAITQ,x           ; (0 unless it sleeps)
        cmp     #WQ_FG
        A8
        bne     :+
        lda     #PLF_PARKED
        tsb     rn_fl
:       lda     rn_fl
        sta     [rn_p],y
        iny
        phx
        lda     #PLE_TICKS - PLE_NAME
        sta     rn_fl
:       lda     a:PR_NAME,x
        sta     [rn_p],y
        inx
        iny
        dec     rn_fl
        bne     :-
        plx
        A16
        jsl     th_ticks               ; ((2.17, review RT-11) th_sum: its ticks and its threads')
        lda     th_sum
        sta     [rn_p],y
        iny
        iny
        lda     th_sum + 2
        sta     [rn_p],y
        lda     rn_off
        clc
        adc     #PLE_SIZE
        sta     rn_off
@nx:    txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        jcc     @rec
        lda     rn_off
        sta     [rn_p]                 ; PLB_LEN: the bytes filled
        ldy     #PLB_COUNT
        lda     rn_cnt
        sta     [rn_p],y
        lda     rn_root
        clc
        rts
        .assert PLE_ID = 0 && PLE_PARENT = 1 && PLE_STATE = 2 && PLE_FLAGS = 3 && PLE_NAME = 4, error, "proc_list"
        .assert PLE_TICKS = 20 && PLE_SIZE = 24, error, "proc_list: PLE_TICKS"

; PROC_YIELD: (P3) the rest of the caller's slice given up (sched.s's k_yield): back when its turn comes, at once if no
; other process is ready. A 0.
proc_yield:
        .a16
        .i16
        jsr     k_yield
        lda     #0
        clc
        rts

; PROC_FG: (P3) A a process ID: the console (its keys and Break) given to it (sched.s's k_setfg; question 10 (a)). A
; the ID that had it: the caller's. E_BUSY: the caller isn't the foreground (only the foreground gives it).
; E_NOTFOUND: no such process running. E_BADARG: OODOS's own (1), whose thread reads no keys while it runs the shell.
; (2.13, oodos issue 95) The console of the caller's terminal: E_BUSY too for a process of another terminal.
proc_fg:
        .a16
        .i16
        ldx     K_CUR
        tay
        lda     a:PR_FLAGS,x
        and     #PF_FG
        bne     :+
@busy:  lda     #E_BUSY
        sec
        rts
:       tya
        cmp     #1
        bne     :+
        lda     #E_BADARG
        sec
        rts
:       jsr     rn_live
        bcs     @ret
        A8
        lda     a:PR_TERM,x
        ldy     K_CUR
        cmp     a:PR_TERM,y
        A16
        bne     @busy
        jsr     k_setfg
        ldx     K_CUR
        lda     a:PR_ID,x
        and     #$00FF
        clc
@ret:   rts

; PROC_ADOPT: (P3) A 1: the caller takes the orphans of its descendants (SF_ADOPT: sched.s's k_ended gives them to
; their nearest living ancestor that has asked); 0: it stops. A the setting it had, 0 or 1. E_BADARG: A over 1.
proc_adopt:
        .a16
        .i16
        cmp     #2
        bcc     :+
        lda     #E_BADARG
        sec
        rts
:       pha
        K_LEADX                        ; ((2.17) the program's setting: its leader's)
        ply
        ILOCK   sched                  ; (PR_SFLAGS: a Break's mark may come at an interrupt's exit)
        A8
        lda     a:PR_SFLAGS,x
        and     #SF_ADOPT
        sta     rn_fl
        lda     a:PR_SFLAGS,x
        and     #<~SF_ADOPT
        cpy     #0
        beq     :+
        ora     #SF_ADOPT
:       sta     a:PR_SFLAGS,x
        A16
        IUNLOCK sched
        lda     rn_fl
        and     #SF_ADOPT
        beq     :+
        lda     #1
:       clc
        rts

; PROC_KILLTREE: (P3) A a process ID: it and every descendant of it marked to end as PROC_KILL marks one (E_BREAK,
; PW_BREAK) at each one's next safe point; A 0: the caller's descendants, not the caller. All are marked in one pass
; under the kernel lock, which a start (PROC_START, PROC_RUN) needs too, and a marked process starts nothing
; (E_BREAK), so none escapes by starting one meanwhile. A how many were marked. E_BADARG: OODOS's own (1), or a tree
; that holds the caller (0 is how the caller ends all below it). E_NOTFOUND: no such process running.
proc_killtree:
        .a16
        .i16
        cmp     #0
        beq     @mine
        cmp     #1
        beq     @bad
        jsr     rn_live
        bcs     @ret
        stx     rn_root
        ldy     K_CUR                  ; the caller in the tree? ((2.17, review RT2-4) its program, its leader)
        ldx     a:PR_LEAD,y
        ldy     rn_root
        jsr     k_desc
        bcs     @bad
        lda     #1                     ; the root marked too
        bra     @go
@mine:  ldx     K_CUR                  ; ((2.17) the program's descendants: its leader's)
        lda     a:PR_LEAD,x
        sta     rn_root
        lda     #0
@go:    sta     rn_cnt
        stz     rn_n
        ldx     #.loword(k_procs) + PR_SIZE
@rec:   jsr     k_live
        bcc     @nx
        lda     a:PR_FLAGS,x           ; ((2.17) a thread: ended by its program's end, not marked here)
        and     #PF_THREAD
        bne     @nx
        cpx     rn_root
        bne     :+
        lda     rn_cnt
        beq     @nx
        bra     @mark
:       ldy     rn_root
        jsr     k_desc
        bcc     @nx
@mark:  lda     #SF_KILL
        jsr     k_mark
        inc     rn_n
@nx:    txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @rec
        lda     rn_n
        clc
@ret:   rts
@bad:   lda     #E_BADARG
        sec
        rts

; PROC_HOLD: (P6d: hw/future/p6.md, section 6) A milliseconds, PROC_HOLD_MAX at most (a larger A is cut to it): the
; caller isn't preempted for that long (SF_HOLD, PR_HOLD, PR_HOLDT: sched.s's tick, its exit and k_giveup). If it is in a hold,
; or still owes a round for its last (SF_HOLDOFF: sched.s), it yields first, so every process ready goes before a hold
; asked for again. A the milliseconds granted. A 0: the hold ended, if it is in one; A 0. E_BUSY (never for A 0): the
; caller isn't the foreground and holds neither the display nor the sound card.
proc_hold:
        .a16
        .i16
        ldy     K_CUR
        cmp     #0
        beq     @end
        cmp     #PROC_HOLD_MAX + 1
        bcc     :+
        lda     #PROC_HOLD_MAX
:       pha                            ; 1,s: the milliseconds granted
        lda     a:PR_FLAGS,y           ; ((2.13) a terminal's foreground)
        and     #PF_FG
        bne     @may
        A8
        lda     a:PR_ID,y
        cmp     vd_owner
        beq     :+
        cmp     sn_owner
        beq     :+
        A16
        pla
        lda     #E_BUSY
        sec
        rts
:       A16
@may:   lda     a:PR_SFLAGS,y
        and     #SF_HOLD | SF_HOLDOFF
        beq     :+
        jsr     k_yield                ; (it ends a hold)
:       ldy     K_CUR
        ILOCK   sched
        jsr     k_mslow
        sta     a:PR_HOLDT,y
        lda     2,s                    ; the milliseconds (under ILOCK's P)
        sta     a:PR_HOLD,y
        lda     a:PR_SFLAGS,y          ; (and PR_SLICE above it, as it was)
        and     #.loword(~SF_HOLDOFF)
        ora     #SF_HOLD
        sta     a:PR_SFLAGS,y
        IUNLOCK sched
        pla
        clc
        rts
@end:   ILOCK   sched
        jsr     k_unhold
        IUNLOCK sched
        lda     #0
        clc
        rts

        .rodata
g_proc:         .word   .loword(proc_run), .loword(proc_args), .loword(proc_self), .loword(proc_cwd)
                .word   .loword(proc_start), .loword(proc_wait), .loword(proc_kill), .loword(proc_list) ; (P3)
                .word   .loword(proc_yield), .loword(proc_fg), .loword(proc_hold), .loword(proc_adopt)
                .word   .loword(proc_killtree), .loword(proc_stdio), .loword(proc_outbuf)
                .word   .loword(proc_path), .loword(proc_envget), .loword(proc_envset), .loword(proc_envlist) ; (2.14)
                .word   .loword(th_start_h), .loword(th_exit_h), .loword(th_join_h), .loword(th_self_h) ; (2.17)
                .word   .loword(th_wait_h), .loword(th_wake_h) ; (2.17, step T3)
        .assert PROC_RUN = $0400 && PROC_ARGS = $0401 && PROC_SELF = $0402 && PROC_CWD = $0403, error, "g_proc"
        .assert PROC_START = $0404 && PROC_WAIT = $0405 && PROC_KILL = $0406 && PROC_LIST = $0407, error, "g_proc"
        .assert PROC_YIELD = $0408 && PROC_FG = $0409 && PROC_HOLD = $040A && PROC_ADOPT = $040B, error, "g_proc"
        .assert PROC_KILLTREE = $040C && PROC_STDIO = $040D && PROC_OUTBUF = $040E, error, "g_proc"
        .assert PROC_PATH = $040F && PROC_ENVGET = $0410 && PROC_ENVSET = $0411 && PROC_ENVLIST = $0412, error, "g_proc"
        .assert TH_START = $0413 && TH_EXIT = $0414 && TH_JOIN = $0415 && TH_SELF = $0416, error, "g_proc: (2.17)"
        .assert TH_WAIT = $0417 && TH_WAKE = $0418, error, "g_proc: (2.17, step T3)"
        .assert (* - g_proc) / 2 = PROC_OPS, error, "g_proc: PROC_OPS"
        .code

; --- loading -----------------------------------------------------------------------------------------------------------

; run_load: the program at rn_path (the caller's string), with the command line at rn_args (0 none), loaded for the
; running process (K_CUR), ld_args's LDA_FLAGS as the caller set them: a free record taken, its ID's memory given,
; ((2.14, oodos issue 40) a copy of the caller's environment among it: run_env), (P2) its kernel stack taken and the
; guards written, the record filled. Carry clear: rn_rec the record, ready for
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
@free:  ;  A free record: its place is its ID. (2.13, oodos issue 95) COM1's shell (rn_last) the last record's alone.
        ldx     #.loword(k_procs) + PR_SIZE
        A8
        lda     #2
        bit     rn_last
        bpl     :+
        ldx     #.loword(k_procs) + (K_PROCS - 1) * PR_SIZE
        lda     #K_PROCS
:       sta     rn_id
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
        txa                            ; ((2.17) a program's main record: its own leader)
        sta     a:PR_LEAD,x
        A8
        lda     rn_id
        sta     a:PR_ID,x
        lda     #PS_LOADING
        sta     a:PR_STATE,x
        ldy     K_CUR
        lda     a:PR_ID,y
        sta     a:PR_PARENT,x
        lda     a:PR_TERM,y            ; (2.13, oodos issue 95) its parent's terminal
        sta     a:PR_TERM,x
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
        ldx     K_CUR                  ; ((2.17) the caller's program, its leader: the child's folder and streams)
        lda     a:PR_LEAD,x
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
:       ;  From the bank 0 pool, the ID's too: its direct page and its stack; (P3) its command line's page from the
        ;  page allocator, beyond bank 0 (hw/future/sched.md, section 8, option 2: "a page of its own" and a 24-bit
        ;  pointer are what the book promises).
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
        ldy     #MF_NOCROSS
        jsr     mem_alloc
        bcc     :+
        jmp     run_nomem
:       stx     rn_cmd                 ; (its page: the bank in the high byte)
        jsr     run_env                ; (2.14, oodos issue 40) its environment: a copy of the caller's
        bcc     :+
        jmp     run_nomem
:       lda     #OWN_KERNEL            ; (P2) its kernel stack: the kernel's, so that its own end (k_owner_free)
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
        lda     rn_cmd                 ; the command line copied in, 0-ended
        xba
        pha
        and     #$FF00
        sta     rn_q
        pla
        and     #$00FF
        sta     rn_q + 2
        A8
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
        lda     rn_q
        sta     a:PR_ARGS,x
        lda     rn_q + 2
        sta     a:PR_ARGS + 2,x        ; (its bank; +3 0)
        lda     rn_kstk
        sta     a:PR_KSTK,x            ; (P2)
        A8
        lda     ld_args + LDA_DBR
        sta     a:PR_DBR,x
        lda     #$FF
        sta     a:PR_CPU,x             ; (P2) on no CPU; its affinity k_start's
        sta     a:PR_AFFIN,x
        A16
        ldx     K_CUR                  ; (P8) the caller's streams, if one is a file: the child's too. Last, so a load
        K_LEAD                         ;   that fails leaves no handle in use by its ID ((2.17) its program's)
        lda     a:PR_STDIN,y
        ora     a:PR_STDOUT,y
        ora     a:PR_STDERR,y
        beq     :+
        lda     #LD_INHERIT            ;   (LDA_PROC and LDA_CHILD as LD_LOAD had them)
        sta     ld_args + LDA_OP
        ldx     #OFE_LOAD
        jsr     ofs_enter
:       clc
        rts

; run_env: (2.14, oodos issue 40) the caller's environment (K_CUR's PR_ENVN pages from PR_ENV) copied into as many
; pages of the new program's ID (rn_id), within a bank as the caller's are, and named in its record (rn_rec): a child
; starts with its parent's variables, and what it sets reaches no one else. Nothing if the caller has none. Carry set:
; no pages. A8 XY16 in and out; A, X, Y, rn_e, rn_en and rn_q changed.
run_env:
        .a8
        .i16
        ldx     K_CUR                  ; ((2.17) the caller's program's: its leader's)
        K_LEAD
        lda     a:PR_ENVN,y
        bne     :+
        clc
        rts
:       stz     rn_en
        sta     rn_en + 1              ; its bytes: its pages x 256
        A16
        and     #$00FF
        tax                            ; its pages
        lda     a:PR_ENV,y             ; the caller's first page, as a pointer
        xba
        pha
        and     #$FF00
        sta     rn_e
        pla
        and     #$00FF
        sta     rn_e + 2
        A8
        lda     rn_id
        ldy     #MF_NOCROSS
        jsr     mem_alloc
        bcs     @ret
        ldy     rn_rec
        lda     rn_en + 1
        sta     a:PR_ENVN,y
        A16
        txa
        sta     a:PR_ENV,y             ; the child's first page, as a pointer
        xba
        pha
        and     #$FF00
        sta     rn_q
        pla
        and     #$00FF
        sta     rn_q + 2
        ldy     #0
:       lda     [rn_e],y
        sta     [rn_q],y
        iny
        iny
        cpy     rn_en
        bcc     :-
        A8
        clc
@ret:   rts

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

; sys_start: (the kernel's thread, never back) SYSTEM.OOF mounted as SYSTEM: (sys_mount), then (2.13, oodos issue 95)
; a shell run on each terminal (sy_go): terminal 0's, the main screen's, with SYSTEM:/System/Startup its command line
; the first time, and COM1's in the last process record (its ID the last), (2.14, oodos issue 186) with -BOOT its
; command line the first time (the shell draws the boot's plates there, if its terminal draws sixel). A shell that ends is collected and run
; again (sy_end). A terminal whose shell can't be run, having said why (no file calls, no system volume, a shell the
; loader refuses, or one that faulted: PROPOSED, a shell that faults would fault again), is down (tr_dn): its keys the
; kernel's console's (boot.s's kc_key), whose Return tries again. The shell's Break: a second within a second (oscall.s's
; brk_note) leaves to the ROM's monitor; otherwise said, and the shell runs again. Meanwhile the thread sleeps until a
; child ends, or (a terminal down) the next tick, and collects the orphans that ended (k_reap). A8 XY16.
sys_start:
        .a8
        .i16
        lda     #$81                   ; (terminal 0's first run, and (2.14) COM1's)
        sta     sy_first
        ldx     #3 * K_TERMS - 1
:       stz     tr_sh,x                ; (tr_sh, then tr_dn)
        dex
        bpl     :-
        .assert tr_dn = tr_sh + 2 * K_TERMS, error, "sys_start: tr_sh, then tr_dn"
        ldx     #K_TERMS - 1           ; ((2.13, oodos issue 158) terminals 1 to K_VTS - 1 closed till first shown)
:       stz     tr_cl,x
        cpx     #1
        bcc     :+
        cpx     #K_VTS
        bcs     :+
        lda     #$80
        sta     tr_cl,x
:       dex
        bpl     :--
@loop:  jsr     vt_go                  ; ((2.13, oodos issue 158) a switch asked for (Ctrl+Alt+F1 to F4), done)
        jsr     k_reap                 ; (P2) the reaper: (P3) the orphans that ended, collected
        ldy     #0
@each:  phy
        A16
        tya
        asl     a
        tax
        lda     tr_sh,x
        beq     @none
        tax
        A8
        lda     a:PR_STATE,x
        cmp     #PS_ZOMBIE
        bne     @next
        jsr     sy_end                 ; its shell ended: (unless it left, or the terminal is down) another at once
        jsr     vt_ended               ; ((2.13, oodos issue 158) terminals 1 to 3: closed instead)
        bcs     @next
@none:  A8
        lda     tr_cl,y                ; ((2.13) closed: no shell till it is shown)
        bmi     @next
        lda     tr_dn,y
        bmi     @down
        jsr     sy_go                  ; no shell: one started
        bra     @next
@down:  jsr     kc_key                 ; down: the kernel's console's
        bcc     @next
        lda     #0
        sta     tr_dn,y                ; (Return: tried again next)
@next:  ply
        iny
        cpy     #K_TERMS
        bcc     @each
        bit     term_up                ; (2.14, oodos issue 169) the debug ring's lines for a file, written (TERM.BIN's,
        bpl     :+                     ;   which may sleep; DBG_WRITE's lines for a file wake the thread: kt_wake)
        ldx     #$FFFF
        jsl     TERM_BASE + OFH_ENTRY + TE_DBG
:       ;  Asleep until a child ends (k_ended wakes the thread on its own record), or, with a terminal down or a Break
        ;  for terminal 0 to say, the next tick (its notices said, the keys looked at).
        ldx     #K_TERMS - 1           ; ((2.13) any terminal down)
        lda     #0
:       ora     tr_dn,x
        dex
        bpl     :-
        ora     #0
        bmi     :+
        A16
        lda     K_CUR
        jsr     k_sleep
        A8
        jmp     @loop
:       jsr     k_notices              ; an unclaimed IRQ silenced, an SD card put in or taken out: said here
        bit     tr_dn                  ; terminal 0 down: a Break (S4) said, or a second to the ROM's monitor
        bpl     :+
        bit     k_brk
        bpl     :+
        jsr     brk_idle
:       jsr     sb_run                 ; (2.10) what the scrollback's keys asked for, done
        jsr     k_ms_read
        A16
        txa
        clc
        adc     #OS_TICK_MS
        sta     k_dl
        tya
        adc     #0
        sta     k_dl + 2
        lda     K_CUR
        jsr     k_sleept               ; (OODOS's own: a changed guard is said and halted there)
        A8
        jmp     @loop

; vt_go: (2.13, oodos issue 158) a switch kbd.s's handler asked for (vt_req: Ctrl+Alt+F1 to F4), done: unless the
; terminal is shown already or a program holds the display, a closed one opened (TERM.BIN's TE_OPEN: its surfaces made;
; its shell is started by sys_start's next pass), then shown (console.s's vt_sw); under the card's lock. A card that
; refuses the new terminal's surfaces: said, and nothing changes. A8 XY16; A, X and Y changed.
vt_go:
        .a8
        .i16
        php
        sei
        lda     vt_req
        stz     vt_req
        plp
        cmp     #$80
        bcc     @ret                   ; nothing asked
        and     #$7F
        sta     vt_to
        cmp     vt_show
        beq     @ret
        jsr     vd_lock
        lda     vd_owner
        bne     @unl
        A16
        lda     vt_to
        and     #$00FF
        tay
        A8
        lda     tr_cl,y
        bpl     @show
        lda     vt_to                  ; closed: opened first
        sta     vt_at
        jsl     TERM_BASE + OFH_ENTRY + TE_OPEN
        bit     tz_bad
        bpl     :+
        ldx     #.loword(s_novt)
        jsr     k_putf
        bra     @unl
:       lda     #0
        sta     tr_cl,y
        sta     tr_dn,y
@show:  lda     vt_to
        jsr     vt_sw
@unl:   jsr     vd_unlock
@ret:   rts

; vt_ended: (2.13, oodos issue 158) terminal Y's shell has ended (sy_end has collected it): terminals 1 to K_VTS - 1
; are closed then (the screen back to terminal 0 if it was shown, TE_CLOSE: its surfaces freed, its keys thrown
; away), carry set; terminal 0's and COM1's run another, carry clear. So is one whose screen a program holds (no
; switch then). A8 XY16, Y kept; A and X changed.
vt_ended:
        .a8
        .i16
        cpy     #1
        bcc     @no
        cpy     #K_VTS
        bcs     @no
        jsr     vd_lock
        tya
        cmp     vt_show
        bne     @close
        lda     vd_owner
        bne     @keep
        phy
        lda     #0
        jsr     vt_sw
        ply
@close: tya
        sta     vt_at
        jsl     TERM_BASE + OFH_ENTRY + TE_CLOSE
        lda     #$80
        sta     tr_cl,y
        lda     #0
        sta     tr_dn,y
        A16                            ; (its foreground, OODOS's own, set again: PF_FG no longer counts it)
        tya
        asl     a
        tax
        lda     k_fg,x
        tax
        tya
        jsr     k_setft
        A8
        ILOCK   kbd
        lda     kq_head,y
        sta     kq_tail,y
        IUNLOCK kbd
        jsr     vd_unlock
        sec
        rts
@keep:  jsr     vd_unlock
@no:    clc
        rts

; sy_go: terminal Y's shell started (SYSTEM: mounted first: sys_mount), made its terminal's foreground; or it can't be,
; said, and the terminal down (sy_dn). A8 XY16, Y kept; A and X changed.
sy_go:
        .a8
        .i16
        lda     ofs_up
        bne     :+
        ldx     #.loword(s_nofs)
        jsr     k_putf
        jmp     sy_all
:       phy
        jsr     sys_mount              ; (each time: a card change drops SYSTEM:, and it is mounted again)
        ply
        bcc     :+
        jmp     sy_all
:       A16
        phy
        jsr     fk_take                ; (P5) the loader's globals under the file lock
        lda     #.loword(s_shell)
        sta     rn_path
        lda     #^s_shell
        sta     rn_path + 2
        stz     rn_args
        stz     rn_args + 2
        lda     1,s
        bne     :+                     ; (terminal 0's alone,
        lda     sy_first               ;   the first time: SYSTEM:/System/Startup, its script)
        and     #$0001
        beq     :+
        lda     #.loword(s_startup)
        sta     rn_args
        lda     #^s_startup
        sta     rn_args + 2
:       stz     ld_args + LDA_DBR      ; (and LDA_FLAGS: none)
        A8
        lda     1,s
        cmp     #T_COM1
        bne     :+
        lda     #$80                   ; COM1's: the last record
        sta     rn_last
        bit     sy_first               ; ((2.14, oodos issue 186) its first run: -BOOT its command line, for the
        bpl     :+                     ;   boot's plates: shell.c)
        A16
        lda     #.loword(s_c1boot)
        sta     rn_args
        lda     #^s_c1boot
        sta     rn_args + 2
:       A16
        jsr     run_load
        ldx     rn_rec
        A8
        stz     rn_last
        A16
        jsr     fk_drop                ; (A, X and the carry kept)
        ply
        bcc     :+
        sta     k_num
        A8
        ldx     #.loword(s_noshell)
        jsr     k_putf
        jsr     k_dec
        jsr     k_crlf
        jmp     sy_all
:       A8
        lda     a:PR_FLAGS,x
        ora     #PF_SHELL
        sta     a:PR_FLAGS,x
        tya
        sta     a:PR_TERM,x
        A16
        phy
        tya
        asl     a
        tay
        txa
        sta     tr_sh,y
        ply
        cpy     #T_COM1                ; ((2.14) COM1's first run done)
        bne     :+
        A8
        lda     sy_first
        and     #$7F
        sta     sy_first
        A16
:       cpy     #0
        bne     @start
        A8
        lda     sy_first               ; (terminal 0's first run done)
        and     #$80
        sta     sy_first
        bit     k_brk                  ; a Break the kernel was given (no program had terminal 0's console): the
        A16                            ;   shell's (k_runwait did this before 2.13)
        bpl     @start
        A8
        stz     k_brk
        A16
        lda     #SF_KILL | SF_BRK
        jsr     k_mark
@start: jsr     k_start
        jsr     k_setfg
        A8
        rts

; sy_dn: terminal Y down: the kernel's console's (kc_key), said. sy_all: every terminal without a shell down (no
; system, no shell: no other will have one either), said once. A8 XY16, Y kept; A and X changed.
sy_all:
        .a8
        .i16
        phy
        ldy     #K_TERMS - 1
@each:  A16
        tya
        asl     a
        tax
        lda     tr_sh,x
        A8
        bne     :+
        lda     tr_cl,y                ; ((2.13, oodos issue 158) a closed one isn't down)
        bmi     :+
        lda     #$80
        sta     tr_dn,y
:       dey
        bpl     @each
        ply
        bra     sy_say
sy_dn:
        .a8
        .i16
        lda     #$80
        sta     tr_dn,y
sy_say: ldx     #.loword(s_console)
        jmp     k_putf

; sy_end: terminal Y's shell, record X, ended: collected; how it ended acted on. A8 XY16, Y kept; A and X changed.
sy_end:
        .a8
        .i16
        phy
        A16
        tya
        asl     a
        tay
        lda     #0
        sta     tr_sh,y
        jsr     k_collect
        A8
        ply
        cpy     #0
        bne     :++
        ;  Terminal 0's shell's current volume and folder kept as the kernel's, for the next shell to start in (P8: a
        ;  child starts in its parent's). Its record is free, but what prog_end left in it is read before anything else.
        phx
        phy
        ldy     #0
:       lda     a:PR_VOLUME,x
        sta     k_procs + PR_VOLUME,y
        inx
        iny
        cpy     #6                     ; PR_VOLUME (2) and PR_FOLDER (4)
        bcc     :-
        .assert PR_FOLDER = PR_VOLUME + 2, error, "sys_start: the volume and folder side by side"
        ply
        plx
:       jsr     k_outsay               ; (bytes of its own redirected output lost: no one else will say so)
        lda     a:PR_WHY,x
        cmp     #PW_FAULT
        bne     :+
        ldx     #.loword(s_shfault)    ; (prog_end has said where)
        jsr     k_putf
        jmp     sy_dn
:       cmp     #PW_BREAK
        bne     @ret
        cpy     #T_COM1                ; (2.14, oodos issue 174) COM1's, by a break on its line or a KILL: started
        bne     :+                     ;   again, its prompt on a line of its own, nothing said (Break twice for the
        lda     #$0D                   ;   monitor is the main screen's)
        jsr     c_out
        lda     #$0A
        jmp     c_out
:       bit     k_brk2
        bpl     :+
        phy
        ldx     #.loword(s_brk_mon)
        jsr     k_leave                ; (back only with a ROM older than BIOS 0.8, having said so)
        ply
        rts
:       ldx     #.loword(s_brk_one)
        jmp     k_putf
@ret:   rts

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
:       jsr     k_putf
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
        jsr     k_putf
@ok:    A8
        clc
        rts

        .bss
sy_first:       .res    1              ; bit 0: terminal 0's shell's first run, Startup its command line; bit 7: (2.14,
                                       ;   oodos issue 186) COM1's, -BOOT its command line
tr_sh:          .res    2 * K_TERMS    ; (2.13, oodos issue 95) each terminal's shell's record, 0 none
tr_dn:          .res    K_TERMS        ;   bit 7: the terminal down, its shell not run (its keys the kernel's console's)
tr_cl:          .res    K_TERMS        ;   (2.13, oodos issue 158) bit 7: the terminal closed (1 to K_VTS - 1 alone)
vt_to:          .res    1              ; vt_go's: the terminal asked for

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_sysoof:       .byte   "SYSTEM.OOF", 0
s_sysname:      .byte   "SYSTEM", 0
s_sysroot:      .byte   "SYSTEM:/", 0
s_shell:        .byte   "SYSTEM:/System/SHELL.816", 0
s_startup:      .byte   "SYSTEM:/System/Startup", 0
s_c1boot:       .byte   "-BOOT", 0             ; (2.14, oodos issue 186) COM1's shell's first command line
s_sysup:        .byte   "System: SYSTEM.OOF mounted as SYSTEM:", $0D, $0A, 0
s_nofs:         .byte   "OODOS: no file calls (no OOFS.BIN): no system volume and no shell", $0D, $0A, 0
s_nosys:        .byte   "OODOS: SYSTEM.OOF can't be mounted as SYSTEM:: error ", 0
s_nosys2:       .byte   "OODOS: no SYSTEM.OOF on the card: no system volume and no shell; error ", 0
s_noshell:      .byte   "OODOS: SYSTEM:/System/SHELL.816 can't be run: error ", 0
s_shfault:      .byte   "OODOS: the shell faulted", $0D, $0A, 0
s_novt:         .byte   "OODOS: no room on the video card for another terminal", $0D, $0A, 0
