; thread.s: (OODOS 2.17, oodos issue 264, step T1) threads: more than one thread of control in one program, as the
; oocs wiki's "OODOS threads and OOGS jobs" designs them (its sections 2, 5 and 7).
;
; A thread is a record in k_procs flagged PF_THREAD. Its PR_ID is its program's, so all it allocates is the program's
; and it may use the program's devices; its PR_PARENT is 0, so no walk that matches records by parent ever takes it
; for a child; its record's place is its thread ID (TH_START's A). The program's main record is its leader
; (PR_LEAD, itself in a main record), and the program's own state is in the leader alone: every site that reads it
; for the caller goes through the leader (kernel.inc's K_LEAD, K_LEADX). The program's threads are a list from the
; leader (PR_TNEXT), changed under the kernel lock and the scheduler's both, counted in the leader's PR_NTHR. A
; thread has its own kernel stack, stack and direct page from bank 0's pool, and is placed, queued, stolen,
; preempted, slept and woken as any record is (sched.s, smp.s's k_place).
;
; The walks of k_procs and what each does with a thread record (the design's section 2):
;   run.s     PROC_WAIT's search and rn_child   skipped (PF_THREAD; PR_PARENT 0 besides)
;             PROC_LIST                          skipped; a program's PLE_TICKS its threads' and its own (th_ticks)
;             PROC_KILLTREE                      skipped (its program's end ends it); its root for A 0, and its test
;                                                that the tree doesn't hold the caller, the caller's leader
;             rn_live (PROC_KILL, PROC_FG)       a thread's ID is E_NOTFOUND
;   sched.s   k_reap                             skipped: its program collects it
;             k_ended's orphans                  skipped
;             k_ended's parent                   every record of the parent program asleep on its own record woken
;             k_wakeq, k_sldrop, k_twake         included: a thread may wait on a key, a lock or a time
;             k_ended's shell search             never matches: a thread never has PF_SHELL
;   oscall.s  OS_STATUS's STB_PROCS              skipped
;             OS_REBOOT's file close             skipped: a thread has no files of its own
;   console.s cz_note                            never matches: a thread's PR_CMODE stays 0 (CON_MODE sets the
;                                                leader's)
;
; Its start (TH_START) is prog_start's, with its own record's stack, direct page and entry, its argument in A and X,
; and th_ret's address on its stack: it ends alone by that RTL or by TH_EXIT (th_end). Any other end that starts in
; a thread is its program's (oscall.s's prog_end sends it to th_endp): OS_EXIT, a fault (BRK, COP, a stack's guard),
; a kill. Its cause goes into the leader if no cause is recorded there yet (th_cause, TF_WHY: the first wins), the
; leader is marked to end, and the thread ends. The leader's end (prog_end) first ends every thread (th_lend: each
; marked, then waited for until it is a zombie) and collects them, then closes and frees as ever, so the program's
; memory is freed only after its last thread has stopped.
;
; Bank 2 (FARCODE), as smp.s: reached by JSL from bank 1's handlers and stubs below, the kernel's D and data bank 1
; throughout, so bank 1's words are read by absolute addresses; bank 1's routines by the JSL stubs here.

        .include "kernel.inc"
        .macpack longbranch

        .bss
th_lead:        .res    2              ; the caller's leader
th_new:         .res    2              ; TH_START: the new record
th_id:          .res    2              ;   its place, the thread's ID
th_flags:       .res    2              ;   the block's THB_FLAGS
th_spg:         .res    2              ;   its stack's pages
th_dp:          .res    2              ;   its direct page
th_stk:         .res    2              ;   its stack's lowest address
th_kstk:        .res    2              ;   its kernel stack
th_t:           .res    2              ; a count, a thread ID, a record
th_jf:          .res    2              ; TH_JOIN's flags
th_jid:         .res    2              ;   and its ID (th_t is th_sweep's and th_reap's)
th_p:           .res    2              ; a list's walk: the record before
th_o:           .res    1              ; an owner ID, for b0_free
th_sum:         .res    4              ; th_ticks's sum, for PROC_LIST
th_wa:          .res    4              ; (step T3) TH_WAIT's and TH_WAKE's address (24 bits)
th_wl:          .res    2              ;   its last byte's (th_mine)
th_wv:          .res    2              ;   TH_WAIT's value
th_wf:          .res    2              ;   its flags (TWL_)
th_wms:         .res    2              ;   its milliseconds
th_wseq:        .res    2              ;   the order of its sleeps (PR_WSEQ), under the kernel lock
th_wn:          .res    2              ;   TH_WAKE's most to wake (0 all)
th_wc:          .res    2              ;   and those woken
th_wb:          .res    2              ;   the longest asleep found
th_kb:          .res    THB_SIZE       ; (2.18) th_kmake's block for TH_START

        .code

; --- bank 1: the handlers (run.s's g_proc) and the stubs FARCODE calls -------------------------------------------
th_start_h:
        jsl     th_start_f
        rts
th_exit_h:
        jsl     th_exit_f
        rts
th_join_h:
        jsl     th_join_f
        rts
th_self_h:
        jsl     th_self_f
        rts
th_wait_h:
        jsl     th_wait_f
        rts
th_wake_h:
        jsl     th_wake_f
        rts
k_sleepc_l:
        jsr     k_sleepc
        rtl
k_sleepct_l:
        jsr     k_sleepct
        rtl
mem_mine_l:
        jsr     mem_mine
        rtl
k_ms_read_l:
        jsr     k_ms_read
        rtl
k_start_l:
        jsr     k_start
        rtl
k_collect_l:
        jsr     k_collect
        rtl
k_mark_l:
        jsr     k_mark
        rtl
k_wake_l:
        jsr     k_wake
        rtl
k_sleepu_l:
        jsr     k_sleepu
        rtl
k_guard_l:
        jsr     k_guard
        rtl
b0_alloc_l:
        jsr     b0_alloc
        rtl
b0_aprv_l:
        jsr     b0_alloc_priv
        rtl
b0_free_l:
        jsr     b0_free
        rtl

        .segment "FARCODE"

; --- the calls (group $04, interface 5) --------------------------------------------------------------------------
; Each as a handler: A and Y the caller's, A, X and Y 16 bits, the kernel's D and data bank, the kernel lock held;
; back by RTL to its stub with carry clear and A (and X), or carry set and the error.

; TH_START: A/Y a block (THB_): a thread of the caller's program started beside it. A its ID. E_BADARG: the block's
; length, a flag not listed, a size out of range, an entry in bank 0 or 1. E_FULL: the program has TH_MAX records
; (zombies not yet collected counted), or the table is full. E_NOMEM: bank 0's pool. E_BREAK: the program is being
; ended. The thread runs from its entry with A and X its argument, D its direct page (cleared), S its stack's top
; with th_ret's address on it, the program's data bank, interrupts on.
th_start_f:
        .a16
        .i16
        sta     dv_p
        tya
        and     #$00FF
        sta     dv_p + 2
        ldx     K_CUR
        K_LEAD
        sty     th_lead
        lda     a:PR_SFLAGS,x          ; the caller, or its program, to end: nothing started
        ora     a:PR_SFLAGS,y
        and     #SF_KILL
        jne     @break
        lda     a:PR_TFLAGS,y
        and     #TF_ENDING
        jne     @break
        lda     [dv_p]                 ; THB_LEN
        cmp     #THB_SIZE
        jcc     @bad
        ldy     #THB_FLAGS
        lda     [dv_p],y
        bit     #.loword(~THF_DETACH)
        jne     @bad
        sta     th_flags
        ldy     #THB_ENTRY + 2
        lda     [dv_p],y
        and     #$00FF
        cmp     #K_PROGBANK
        jcc     @bad
        ldy     #THB_STACK
        lda     [dv_p],y
        bne     :+
        lda     #TH_STACK
:       cmp     #256
        jcc     @bad
        cmp     #TH_STACKMAX + 1
        jcs     @bad
        clc
        adc     #$00FF
        xba
        and     #$00FF
        sta     th_spg
        ldy     #THB_DP
        lda     [dv_p],y
        beq     :+                     ; (a page either way)
        cmp     #64
        jcc     @bad
        cmp     #256 + 1
        jcs     @bad
:       ldx     th_lead                ; its detached zombies collected first, then its count
        jsr     th_sweep
        ldx     th_lead
        lda     a:PR_NTHR,x
        and     #$00FF
        cmp     #TH_MAX - 1
        jcs     @full
        jsr     th_slot                ; a free record, as run.s's run_load finds one
        jcs     @full
        stx     th_new
        A8                             ; bank 0's pool: its direct page, its stack (the program's ID), then its kernel
        ldx     th_lead                ;   stack (the kernel's, private), as run_load takes them
        lda     a:PR_ID,x
        sta     th_o
        ldx     #1
        jsl     b0_alloc_l
        jcs     @nomem
        stx     th_dp
        lda     th_o
        ldx     th_spg
        jsl     b0_alloc_l
        jcs     @nomem1
        stx     th_stk
        lda     #OWN_KERNEL
        ldx     #K_KSTK_PAGES
        jsl     b0_aprv_l
        jcs     @nomem2
        stx     th_kstk
        A16
        ;  The record, emptied, then filled from its leader and the block.
        ldx     th_new
        txa
        clc
        adc     #PR_SIZE
        sta     th_t
        txy
        lda     #0
:       sta     a:0,y
        iny
        iny
        cpy     th_t
        bcc     :-
        .assert (PR_SIZE & 1) = 0, error, "th_start: a record's words"
        lda     #PR_SIZE
        sta     a:PR_LEN,x
        ldy     th_lead
        tya
        sta     a:PR_LEAD,x
        A8
        lda     a:PR_ID,y
        sta     a:PR_ID,x
        lda     #PS_LOADING
        sta     a:PR_STATE,x
        lda     #PF_THREAD             ; (PF_FG: its program's, set where it joins the list)
        sta     a:PR_FLAGS,x
        lda     a:PR_DBR,y
        sta     a:PR_DBR,x
        lda     a:PR_TERM,y            ; (it never changes)
        sta     a:PR_TERM,x
        lda     #$FF
        sta     a:PR_CPU,x
        sta     a:PR_AFFIN,x
        lda     th_flags
        and     #TF_DETACH
        sta     a:PR_TFLAGS,x
        .assert THF_DETACH = TF_DETACH, error, "th_start: THF_DETACH as TF_DETACH"
        A16
        phx
        phy
        lda     #PR_NAME + 16
        sta     th_t
:       lda     a:PR_NAME,y            ; its program's name (^T, the debug channel's lines)
        sta     a:PR_NAME,x
        inx
        inx
        iny
        iny
        txa
        sec
        sbc     1 + 2,s
        cmp     #16
        bcc     :-
        ply
        plx
        lda     th_stk
        sta     a:PR_STACK,x
        lda     th_spg
        xba
        sta     a:PR_STKSZ,x
        lda     th_dp
        sta     a:PR_DP,x
        lda     th_kstk
        sta     a:PR_KSTK,x
        ldy     #THB_ENTRY
        lda     [dv_p],y
        sta     a:PR_ENTRY,x
        ldy     #THB_ENTRY + 2
        lda     [dv_p],y
        and     #$00FF
        sta     a:PR_ENTRY + 2,x
        ldy     #THB_ARG               ; (its argument where a program's command line is: prog_start's @thr)
        lda     [dv_p],y
        sta     a:PR_ARGS,x
        ldy     #THB_ARG + 2
        lda     [dv_p],y
        sta     a:PR_ARGS + 2,x
        lda     #K_GUARD               ; the guards (run_load's): its kernel stack's lowest word, its stack's
        ldx     th_kstk
        sta     f:$000000,x
        ldx     th_stk
        sta     f:$000000,x
        ldx     th_dp                  ; its direct page cleared
        ldy     #128
        lda     #0
:       sta     f:$000000,x
        inx
        inx
        dey
        bne     :-
        ;  On its program's list, then started (k_start, which places it: smp.s's k_place).
        ldx     th_new
        ldy     th_lead
        ILOCK   sched
        lda     a:PR_TNEXT,y
        sta     a:PR_TNEXT,x
        txa
        sta     a:PR_TNEXT,y
        A8
        lda     a:PR_FLAGS,y           ; (2.17, review R266-6) the console's PF_FG as its program's, under the lock
        and     #PF_FG                 ;   sched.s's k_fgbit keeps the list's copies in step under: never stale
        ora     a:PR_FLAGS,x
        sta     a:PR_FLAGS,x
        lda     a:PR_NTHR,y
        inc     a
        sta     a:PR_NTHR,y
        A16
        IUNLOCK sched
        jsl     k_start_l
        lda     th_id
        clc
        rtl
@nomem2:
        .a8
        lda     th_o
        ldx     th_stk
        jsl     b0_free_l
@nomem1:
        .a8
        lda     th_o
        ldx     th_dp
        jsl     b0_free_l
@nomem: A16
        lda     #E_NOMEM
        sec
        rtl
@bad:   lda     #E_BADARG
        sec
        rtl
@full:  lda     #E_FULL
        sec
        rtl
@break: lda     #E_BREAK
        sec
        rtl

; th_kmake: (OODOS 2.18, oodos issue 285) a kernel-only thread of the running program made (PF_KWORK): TH_START's
; record, kernel stack, count and checks (so E_FULL at TH_MAX, E_NOMEM, E_BREAK as TH_START's), detached, with the
; least stack (its code is the kernel's, on its kernel stack: oscall.s's prog_start enters it by RTL, the kernel lock
; held), its entry A (a FARCODE address's low word) in bank Y. Carry clear, X its record; carry set, A the error. A
; program can't name it: TH_JOIN's E_NOTFOUND (detached), and TH_JOIN 0 doesn't wait for it. A16 XY16, by JSL; A, X
; and Y changed.
th_kmake:
        .a16
        .i16
        sta     th_kb + THB_ENTRY
        tya
        and     #$00FF
        sta     th_kb + THB_ENTRY + 2
        lda     #THB_SIZE
        sta     th_kb + THB_LEN
        lda     #THF_DETACH
        sta     th_kb + THB_FLAGS
        stz     th_kb + THB_ARG
        stz     th_kb + THB_ARG + 2
        lda     #256
        sta     th_kb + THB_STACK
        stz     th_kb + THB_DP
        lda     #.loword(th_kb)
        ldy     #^th_kb
        jsl     th_start_f
        bcs     @ret
        ldx     th_new
        ILOCK   sched                  ; (PR_FLAGS: under the scheduler's lock, as th_start's PF_FG; the kernel lock
        A8                             ;   held, so it can't start before this)
        lda     a:PR_FLAGS,x
        ora     #PF_KWORK
        sta     a:PR_FLAGS,x
        A16
        IUNLOCK sched
        clc
@ret:   rtl

; TH_EXIT: A the calling thread's exit code: it ends (th_end), and nothing comes back. From the main thread,
; E_BADARG: OS_EXIT ends the program, from any thread.
th_exit_f:
        .a16
        .i16
        ldx     K_CUR
        tay
        lda     a:PR_FLAGS,x
        and     #PF_THREAD
        bne     :+
        lda     #E_BADARG
        sec
        rtl
:       tya
; th_exit2: record X, the running thread, ends alone with exit code A (TH_EXIT; oscall.s's th_ret, its RTL).
th_exit2:
        .a16
        .i16
        sta     a:PR_EXIT,x
        A8
        lda     #PW_EXIT
        sta     a:PR_WHY,x
        A16
        jmp     th_end

; TH_JOIN: A a thread ID of the caller's program, Y the flags (TJF_): the caller waits for its end, then collects it
; (its kernel stack, record, stack and direct page). A its exit code, X how it ended (PW_EXIT; PW_BREAK when its
; program's end ended it). A 0, from the main thread only: until no other thread of the program is alive (zombies
; count as ended; only the detached ones are collected, so a joinable thread stays for its join by ID). TJF_NOHANG:
; E_BUSY instead of waiting. TJF_DETACH: no wait; it is marked detached, collected now if it has ended. E_NOTFOUND:
; not a thread of the program, detached, or collected already. E_BADARG: the caller's own ID or the main thread's; 0
; from another thread; a flag not listed. The wait is a sleep on the thread's record (os_wait: th_end wakes it), and
; the call starts again when woken, so the program's end meanwhile ends the caller.
th_join_f:
        .a16
        .i16
        sta     th_jid
        tya
        bit     #.loword(~(TJF_NOHANG | TJF_DETACH))
        jne     @bad
        sta     th_jf
        ldx     K_CUR
        K_LEAD
        sty     th_lead
        tyx
        jsr     th_sweep
        lda     th_jid
        bne     @one
        ldx     K_CUR                  ; 0: the main thread's
        lda     a:PR_FLAGS,x
        and     #PF_THREAD
        jne     @bad
        lda     a:PR_TNEXT,x
:       beq     @none
        tax
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        beq     :+
        lda     a:PR_FLAGS,x           ; ((2.18, oodos issue 285) the kernel's loader isn't waited for: not the
        and     #PF_KWORK              ;   program's thread)
        beq     @live
:       lda     a:PR_TNEXT,x
        bra     :--
@none:  lda     #0
        tax
        clc
        rtl
@live:  lda     th_jf
        and     #TJF_NOHANG
        jne     @busy
        lda     K_CUR                  ; on its own record: each thread's end wakes it (th_end)
        jml     os_wait
@one:   cmp     #K_PROCS + 1
        jcs     @nf
        ldx     th_lead
        lda     a:PR_ID,x              ; the main thread's ID: its program's
        and     #$00FF
        cmp     th_jid
        jeq     @bad
        lda     th_jid
        jsr     th_rec
        cpx     K_CUR
        jeq     @bad
        lda     a:PR_STATE,x
        and     #$00FF
        jeq     @nf
        lda     a:PR_FLAGS,x
        and     #PF_THREAD
        jeq     @nf
        lda     a:PR_LEAD,x
        cmp     th_lead
        jne     @nf
        lda     a:PR_TFLAGS,x
        and     #TF_DETACH
        jne     @nf
        lda     th_jf
        and     #TJF_DETACH
        beq     @wait
        A8                             ; detached: nobody joins it
        lda     a:PR_TFLAGS,x
        ora     #TF_DETACH
        sta     a:PR_TFLAGS,x
        A16
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        bne     :+
        jsr     th_reap
:       lda     #0
        clc
        rtl
@wait:  lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        bne     @run
        lda     a:PR_WHY,x
        and     #$00FF
        pha
        lda     a:PR_EXIT,x
        pha
        jsr     th_reap
        pla
        plx
        clc
        rtl
@run:   lda     th_jf
        and     #TJF_NOHANG
        bne     @busy
        txa                            ; on the thread's record: its end wakes the caller (th_end)
        jml     os_wait
@bad:   lda     #E_BADARG
        sec
        rtl
@nf:    lda     #E_NOTFOUND
        sec
        rtl
@busy:  lda     #E_BUSY
        sec
        rtl

; TH_SELF: A the caller's thread ID (the main thread's is its program's ID), X the program's threads, the main one
; counted, its detached zombies collected first.
th_self_f:
        .a16
        .i16
        ldx     K_CUR
        K_LEAD
        sty     th_lead
        tyx
        jsr     th_sweep
        ldx     K_CUR
        jsr     th_place
        pha
        ldx     th_lead
        lda     a:PR_NTHR,x
        and     #$00FF
        inc     a
        tax
        pla
        clc
        rtl

; --- waits on an address (step T3) ---------------------------------------------------------------------------

; TH_WAIT: A/Y a block (TWB_): the caller asleep while the byte or word at TWB_ADDR is TWB_VALUE, until a TH_WAKE on
; that address, or TWB_MS milliseconds (0 none). Not a restarted wait (os_wait): its handler sleeps once, on WQ_ADDR,
; its address, value and width in its record, and sched.s's ks_body compares them under the scheduler's lock, as it
; takes the sleep, so a TH_WAKE that comes after the caller's own look is never lost. A how: TWH_WOKEN (TWL_WOKEN,
; TH_WAKE's), TWH_CHANGED (TWL_CHG: never slept), TWH_TIME (the deadline, or any other wake of a timed wait; an untimed
; wait woken otherwise says TWH_WOKEN, and the caller looks again). A kill or Break ends the caller. E_BADARG: the
; block, or an address not the program's (mem_mine: its pages above bank 0, its pool pages in bank 0).
th_wait_f:
        .a16
        .i16
        sta     dv_p
        tya
        and     #$00FF
        sta     dv_p + 2
        lda     [dv_p]                 ; TWB_LEN
        cmp     #TWB_SIZE
        jcc     @bad
        ldy     #TWB_FLAGS
        lda     [dv_p],y
        bit     #.loword(~TWF_BYTE)
        jne     @bad
        and     #TWF_BYTE
        sta     th_wf
        .assert TWF_BYTE = TWL_BYTE, error, "th_wait: TWF_BYTE as TWL_BYTE"
        ldy     #TWB_ADDR + 2
        lda     [dv_p],y
        cmp     #$0100
        jcs     @bad
        sta     th_wa + 2
        ldy     #TWB_ADDR
        lda     [dv_p],y
        sta     th_wa
        lda     th_wf                  ; its last byte: the word's second unless a byte
        eor     #TWL_BYTE
        and     #TWL_BYTE
        jsr     th_mine
        jcs     @bad
        ldy     #TWB_VALUE
        lda     [dv_p],y
        ldx     th_wf
        beq     :+
        and     #$00FF
:       sta     th_wv
        ldy     #TWB_MS
        lda     [dv_p],y
        sta     th_wms
        ldx     K_CUR                  ; into the record: what ks_body compares, the order it sleeps in
        lda     th_wa
        sta     a:PR_WADDR,x
        lda     th_wv
        sta     a:PR_WVAL,x
        inc     th_wseq
        lda     th_wseq
        sta     a:PR_WSEQ,x
        A8
        lda     th_wa + 2
        sta     a:PR_WADDR + 2,x
        lda     th_wf
        sta     a:PR_WFL,x
        A16
        lda     th_wms
        beq     @untimed
        A8
        lda     a:PR_WFL,x
        ora     #TWL_TIMED
        sta     a:PR_WFL,x
        jsl     k_ms_read_l            ; X, Y: now
        A16
        txa
        clc
        adc     th_wms
        sta     k_dl
        tya
        adc     #0
        sta     k_dl + 2
        lda     #WQ_ADDR
        ldx     #0
        jsl     k_sleepct_l
        bra     @back
@untimed:
        lda     #WQ_ADDR
        ldx     #0
        jsl     k_sleepc_l
@back:  bcc     :+
        jml     prog_guard             ; (P2) a guard changed: a fault
:       ldx     K_CUR
        stz     a:PR_WADDR,x           ; (no TH_WAKE matches it from here)
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     :+
        jml     prog_killed            ; (a kill, Break, or its program's end)
:       lda     a:PR_WFL,x
        tay
        A8
        stz     a:PR_WFL,x
        stz     a:PR_WADDR + 2,x
        A16
        tya
        ldy     #TWH_WOKEN
        bit     #TWL_WOKEN
        bne     @how
        ldy     #TWH_CHANGED
        bit     #TWL_CHG
        bne     @how
        ldy     #TWH_WOKEN
        bit     #TWL_TIMED
        beq     @how
        ldy     #TWH_TIME
@how:   tya
        clc
        rtl
@bad:   lda     #E_BADARG
        sec
        rtl

; TH_WAKE: A/Y's low byte an address (24 bits): the caller's program's threads asleep in TH_WAIT on it woken (their
; TWL_WOKEN set), at most Y's high byte of them (0: all), the longest asleep first (PR_WSEQ, the order of their
; sleeps, by their age from now), so no thread waits for ever behind the main record, the first on the list. A how many.
; E_BADARG: an address not the program's.
th_wake_f:
        .a16
        .i16
        sta     th_wa
        tya
        and     #$00FF
        sta     th_wa + 2
        tya
        xba
        and     #$00FF
        sta     th_wn
        lda     #0                     ; (one byte's)
        jsr     th_mine
        jcs     @bad
        stz     th_wc
        ldx     K_CUR
        K_LEAD
        sty     th_lead
        ILOCK   sched
@pick:  stz     th_wb                  ; the longest asleep on the address, not yet woken
        ldx     th_lead
@rec:   lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_SLEEP
        bne     @next
        lda     a:PR_WAITQ,x
        cmp     #WQ_ADDR
        bne     @next
        lda     a:PR_WADDR,x
        cmp     th_wa
        bne     @next
        lda     a:PR_WADDR + 2,x
        and     #$00FF
        cmp     th_wa + 2
        bne     @next
        lda     th_wseq                ; its age: the sleeps taken since its own (review R274-3: an age from now,
        sec                            ;   unsigned, right up to 65,535 sleeps on the machine since)
        sbc     a:PR_WSEQ,x
        ldy     th_wb
        beq     @take
        sta     th_t
        lda     th_wseq                ; the one found's
        sec
        sbc     a:PR_WSEQ,y
        cmp     th_t
        bcs     @next                  ; (as old or older: it stays)
@take:  stx     th_wb
@next:  lda     a:PR_TNEXT,x
        tax
        bne     @rec
        ldx     th_wb
        beq     @done
        A8
        lda     a:PR_WFL,x
        ora     #TWL_WOKEN
        sta     a:PR_WFL,x
        A16
        jsl     k_wake_l               ; (PS_READY now: the next look passes it)
        inc     th_wc
        lda     th_wn
        beq     @pick
        cmp     th_wc
        bne     @pick
@done:  IUNLOCK sched
        lda     th_wc
        clc
        rtl
@bad:   lda     #E_BADARG
        sec
        rtl

; th_mine: carry clear if th_wa's byte, and with A 1 the next too, is the running program's memory: its pages above
; bank 0 (runs of the page allocator it owns) or its own pages of bank 0's pool (mem.s's mem_mine). A16 XY16. A, X
; and Y changed.
th_mine:
        .a16
        .i16
        clc
        adc     th_wa
        sta     th_wl                  ; the last byte's address in the bank
        bcs     @no                    ; (past the bank's end)
        lda     th_wa + 2
        xba
        sta     th_t                   ; the bank as a page's high byte
        lda     th_wa
        xba
        and     #$00FF
        ora     th_t
        tax                            ; X: the first page
        lda     th_wl
        xba
        and     #$00FF
        ora     th_t
        cmp     #$F000
        bcs     @no
        tay                            ; Y: the last
        phx
        ldx     K_CUR
        lda     a:PR_ID,x
        plx
        A8
        jsl     mem_mine_l
        A16
        rts
@no:    sec
        rts

; --- the ends ------------------------------------------------------------------------------------------------------

; th_endp: (oscall.s's prog_end, by JML) the running thread's end that is its program's (OS_EXIT, a fault, a kill):
; its cause (its own PR_EXIT, PR_WHY, and a fault's k_tkind, k_tpc, k_tpbr) its program's if none is recorded yet,
; the leader marked to end; then the thread ends (th_end). A16 XY16, the kernel lock held, X the record.
th_endp:
        .a16
        .i16
        jsr     th_cause
        ; (on into th_end)

; th_end: record X, the running thread, ends: on its own kernel stack from its top, its guards checked (a changed one
; a fault of its program: th_cause); if detached, its own stack and direct page freed (it runs on neither now); a
; zombie, keeping its code, still counted in its leader's PR_NTHR; every record of its program asleep on its record
; woken (TH_JOIN's sleep), and the leader if it sleeps on its own (TH_JOIN 0, its end's wait: th_lend); then the CPU
; given up for good, as prog_end gives it. Its kernel stack and record are freed by whoever collects it (th_reap,
; under the scheduler's lock, which this CPU holds until it has left the stack: review R259-3). A16 XY16, the kernel
; lock held. Never back.
th_end:
        .a16
        .i16
        sei
        lda     a:PR_KSTK,x
        clc
        adc     #K_KSTK_SIZE - 1
        tcs
        cli
        jsl     k_guard_l              ; (X kept)
        bcc     :+
        lda     #E_FAULT               ; a guard changed: its program's fault, if the first cause
        sta     a:PR_EXIT,x
        lda     #FK_GUARD
        sta     k_tkind
        sta     a:PR_FKIND,x
        lda     k_tpc
        sta     a:PR_FPC,x
        A8
        lda     k_tpbr
        sta     a:PR_FPC + 2,x
        lda     #PW_FAULT
        sta     a:PR_WHY,x
        A16
        jsr     th_cause
:       lda     a:PR_TFLAGS,x
        and     #TF_DETACH
        beq     @zomb
        A8
        lda     a:PR_ID,x
        sta     th_o
        A16
        phx
        lda     a:PR_DP,x
        pha
        lda     a:PR_STACK,x
        tax
        A8
        lda     th_o
        jsl     b0_free_l
        plx
        lda     th_o
        jsl     b0_free_l
        A16
        plx
        stz     a:PR_STACK,x           ; (freed: th_reap frees nothing more)
@zomb:  ILOCK   sched                  ; (the next context's RTI ends it, never an IUNLOCK)
        A8
        lda     #PS_ZOMBIE
        sta     a:PR_STATE,x
        A16
        stx     th_t
        ldy     a:PR_LEAD,x            ; its program's records, the leader first
@w:     lda     a:PR_WAITQ,y
        cmp     th_t
        bne     :+
        phx
        tyx
        jsl     k_wake_l
        plx
:       lda     a:PR_TNEXT,y
        tay
        bne     @w
        ldy     a:PR_LEAD,x            ; the leader asleep on its own record
        tya
        cmp     a:PR_WAITQ,y
        bne     :+
        tyx
        jsl     k_wake_l
:       lda     #TR_END
        sta     k_why
        KUNLOCK
        jml     k_switch_away

; th_cause: record X, a thread, has its end's cause in PR_EXIT and PR_WHY (and a fault's in its PR_FKIND and PR_FPC,
; oscall.s's k_cause's): made its program's, if no cause is recorded in the leader yet (TF_WHY): PR_EXIT, PR_WHY,
; PR_FKIND, PR_FPC and PR_FTHR (copied now, reviews RT-12 and R266-2: the globals may change later), and the leader
; marked to end (SF_KILL, not SF_BRK: a Break's note was said where it was taken). A16 XY16. X kept; A and Y changed.
th_cause:
        .a16
        .i16
        ldy     a:PR_LEAD,x
        lda     a:PR_TFLAGS,y
        and     #TF_WHY
        bne     @ret
        A8
        lda     a:PR_TFLAGS,y
        ora     #TF_WHY
        sta     a:PR_TFLAGS,y
        lda     a:PR_WHY,x
        sta     a:PR_WHY,y
        A16
        lda     a:PR_EXIT,x
        sta     a:PR_EXIT,y
        lda     a:PR_WHY,x             ; a fault's or a Break's: where (an exit's names no thread)
        and     #$00FF
        cmp     #PW_EXIT
        beq     :+
        lda     a:PR_FKIND,x           ; (review R266-2: the thread's, which k_cause kept in its record)
        sta     a:PR_FKIND,y
        lda     a:PR_FPC,x
        sta     a:PR_FPC,y
        A8
        lda     a:PR_FPC + 2,x
        sta     a:PR_FPC + 2,y
        A16
        jsr     th_place
        A8
        sta     a:PR_FTHR,y
        A16
:
        phx
        tyx
        lda     #SF_KILL
        jsl     k_mark_l
        plx
@ret:   rts

; th_lend: (oscall.s's prog_end, by JSL, for a main record with threads) the running program's threads ended and
; collected before its own end goes on: each that isn't a zombie marked to end (k_mark: a sleeper woken, one running
; on the other CPU told by the IPI); then the leader waits, uninterruptibly (k_sleepu on its own record, TF_ENDING),
; until every one is a zombie (each th_end wakes it); then each is collected (th_reap). The fault's kind and place, if
; the cause is one, are in the main record (k_cause's, or th_cause's copy), and prog_end takes them from there. A16 XY16, the kernel lock
; held. A, X and Y changed.
th_lend:
        .a16
        .i16
        ldx     K_PROG
        lda     a:PR_TNEXT,x
@mark:  beq     @ending
        tax
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        beq     :+
        lda     #SF_KILL
        jsl     k_mark_l
:       lda     a:PR_TNEXT,x
        bra     @mark
@ending:
        ldx     K_PROG
        A8
        lda     a:PR_TFLAGS,x
        ora     #TF_ENDING
        sta     a:PR_TFLAGS,x
        A16
@look:  ldx     K_PROG
        lda     a:PR_TNEXT,x
:       beq     @all
        tax
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        bne     @sleep
        lda     a:PR_TNEXT,x
        bra     :-
@sleep: lda     K_PROG
        jsl     k_sleepu_l
        bra     @look
@all:   ldx     K_PROG
        A8
        lda     a:PR_TFLAGS,x
        and     #<~TF_ENDING
        sta     a:PR_TFLAGS,x
        A16
@reap:  ldx     K_PROG
        lda     a:PR_TNEXT,x
        beq     @done
        tax
        jsr     th_reap
        bra     @reap
@done:  rtl

; --- the program's list ----------------------------------------------------------------------------------------------

; th_reap: thread record X, a zombie, collected: off its program's list, its leader's PR_NTHR one less and its
; PR_TICKS added into the leader's (review RT2-9: a program's PLE_TICKS never goes down), its stack and direct page
; freed unless it freed them itself (detached: th_end), its kernel stack and record freed (sched.s's k_collect). A16
; XY16, the kernel lock held. A, X and Y changed.
th_reap:
        .a16
        .i16
        stx     th_t
        ldy     a:PR_LEAD,x
@find:  lda     a:PR_TNEXT,y           ; Y: the record before it
        beq     @off                   ; (not on it: nothing to take off)
        cmp     th_t
        beq     @at
        tay
        bra     @find
@at:    ILOCK   sched
        lda     a:PR_TNEXT,x
        sta     a:PR_TNEXT,y
        ldy     a:PR_LEAD,x
        A8
        lda     a:PR_NTHR,y
        dec     a
        sta     a:PR_NTHR,y
        A16
        clc
        lda     a:PR_TICKS,y
        adc     a:PR_TICKS,x
        sta     a:PR_TICKS,y
        lda     a:PR_TICKS + 2,y
        adc     a:PR_TICKS + 2,x
        sta     a:PR_TICKS + 2,y
        IUNLOCK sched
@off:   ldx     th_t
        lda     a:PR_STACK,x
        beq     @kstk
        A8
        lda     a:PR_ID,x
        sta     th_o
        A16
        lda     a:PR_DP,x
        pha
        lda     a:PR_STACK,x
        tax
        A8
        lda     th_o
        jsl     b0_free_l
        plx
        lda     th_o
        jsl     b0_free_l
        A16
@kstk:  ldx     th_t
        jsl     k_collect_l
        rts

; th_sweep: leader X's detached zombies collected (TH_START, TH_JOIN, TH_SELF). A16 XY16. A, X and Y changed.
th_sweep:
        .a16
        .i16
        stx     th_p
@next:  ldy     th_p
        lda     a:PR_TNEXT,y
        beq     @done
        tax
        lda     a:PR_TFLAGS,x
        and     #TF_DETACH
        beq     @keep
        lda     a:PR_STATE,x
        and     #$00FF
        cmp     #PS_ZOMBIE
        bne     @keep
        jsr     th_reap                ; (off the list: th_p's next is the one after it now)
        bra     @next
@keep:  stx     th_p
        bra     @next
@done:  rts

; th_ticks: (run.s's PROC_LIST, by JSL) th_sum the ticks program record X has run: its own and each thread's on its
; list (review RT-11). A16 XY16. X and Y kept; A changed.
th_ticks:
        .a16
        .i16
        phy
        lda     a:PR_TICKS,x
        sta     th_sum
        lda     a:PR_TICKS + 2,x
        sta     th_sum + 2
        txy
:       lda     a:PR_TNEXT,y
        beq     @done
        tay
        clc
        lda     th_sum
        adc     a:PR_TICKS,y
        sta     th_sum
        lda     th_sum + 2
        adc     a:PR_TICKS + 2,y
        sta     th_sum + 2
        bra     :-
@done:  ply
        rtl

; th_slot: a free record, as run.s's run_load takes one, the lowest free, but from records 2 to K_PROCS - 1: the last
; is left for COM1's shell (run.s's rn_last), so a program's threads never keep it from starting (the wiki's design,
; test 9). Carry clear, X the record and th_id its place; carry set, none. A16 XY16. A changed.
th_slot:
        .a16
        .i16
        ldx     #.loword(k_procs) + PR_SIZE
        lda     #2
        sta     th_id
:       lda     a:PR_STATE,x
        and     #$00FF
        beq     @got
        inc     th_id
        txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + (K_PROCS - 1) * PR_SIZE
        bcc     :-
        sec
        rts
@got:   clc
        rts

; th_place: A record X's place in k_procs, 1 to K_PROCS: a thread's ID (a main record's is its PR_ID). A16 XY16. X
; and Y kept.
th_place:
        .a16
        .i16
        phx
        phy
        txa
        ldy     #0
:       iny
        sec
        sbc     #PR_SIZE
        cmp     #.loword(k_procs)
        bcs     :-
        tya
        ply
        plx
        rts

; th_rec: X the record at place A (1 to K_PROCS). A16 XY16. Y kept; A changed.
th_rec:
        .a16
        .i16
        phy
        tay
        ldx     #.loword(k_procs)
:       dey
        beq     :+
        txa
        clc
        adc     #PR_SIZE
        tax
        bra     :-
:       ply
        rts
