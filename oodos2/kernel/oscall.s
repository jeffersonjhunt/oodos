; oscall.s: OS_CALL, the system call (stage S4, D1: hw/future/s4-oscall.md), its groups $00 (the system) and $01 (the
; console), and how S4 starts and ends a program.
;
; The call (D1; oodos2/include/os.inc): JSL OS_CALL ($00F800, sysarea.s's JML to os_entry) in native mode, A, X and
; Y 16 bits; the function in X, its group in the high byte and its operation in the low; an argument in A, or a
; pointer's low word in A and its bank in Y's low byte. Back: carry clear and the result in A (and X), or carry set
; and the error in A. Y isn't kept; D, the data bank and the other flags are. Interrupts as the caller had them, but
; across a wait (CON_IN), which turns them on.
;
; os_entry keeps the caller's S, D and data bank in the running process's record (k_cur: PR_SAVES, PR_SAVED, PR_SAVEB),
; moves to the kernel's direct page, data bank and stack (P2: a program's own kernel stack, PR_KSTK, from its top; the
; kernel's own process stays on its own), and calls the operation's handler by its group's table. A handler is entered
; by JSR with A, X and Y 16 bits, A the caller's A and Y the caller's Y, D OS_DP and the data bank OS_BANK; it returns
; carry clear with its result in A (and X), or carry set with D1's error in A. os_ret puts the caller's state back, the
; carry into the P the caller pushed, and returns by RTL. Nothing of the kernel's is left on the caller's stack: only
; the P that os_entry pushed under the JSL's return address, which the return pulls.
;
; A program: (S7) a .816 file loaded by run.s (PROC_RUN, or (S8) the shell, which run.s's sys_start runs at boot and
; after it ends). (Build 9: S4's OO2P image at $020000, which the debugging kernel's ^R started for the earlier
; stages' tests, is gone with that kernel; the tests run .816 programs through the shell.) (P2) The switch first
; runs it at prog_start, which starts it from its process record, with A, X and Y 16 bits,
; A its ID, X and Y its command line (a 24-bit pointer, X the address, Y the bank), D its direct page, S its stack,
; the data bank its record's, interrupts on, and a return address on its stack that ends it (prog_ret) if it
; returns by RTL, A its exit code. It ends by OS_EXIT, by that return, by Break (the USB keyboard's Pause: NMI) or
; by BRK or COP; then (prog_end) its files are closed (ofs_end), (S12a) its devices closed and put back (dev_end),
; and everything its ID holds is freed (k_owner_free), in that order; (P2) its record is a zombie, its parent is woken
; and the switch leaves it for good (sched.s): the parent, the kernel (the shell, whose end run.s's sys_start acts on)
; or (S7) the PROC_RUN of the program that ran it, which is told, collects it (its kernel stack and record freed).
;
; Break (D5, PROPOSED in s4-oscall.md): in a program's own code, it ends the program at once; anywhere in the
; kernel, it is noted (k_brk) and acted on at the next safe place: a call's return or its wait (the program ended
; there), or the kernel's console (brk_idle). (P3: hw/future/sched.md, section 7) Break is the foreground's: it ends
; the foreground at once if it is in its own code; else it is noted on the CPU (K_BRKP) and given to the foreground at
; the next interrupt's exit (sched.s's k_brkgo: SF_KILL and SF_BRK, the sleeper woken), which ends at its next safe
; place: a call's return or its wait, or its switch in from a preemption. (S8) Every Break's time is noted (brk_note): a second within a second
; of the last leaves to the ROM's monitor (BIOS 0.8 or later) when it ends the shell or comes at the console; and a
; Break throws away the keys typed ahead (k_kflush).
;
; The kernel lock (P1: hw/future/sched.md, section 2; kernel.inc's KLOCK and KUNLOCK): k_lock, taken at os_entry
; before the first shared word is touched (the caller's A parked in D meanwhile, so the entry still uses three bytes
; of the caller's stack for a moment), and dropped at os_ret after the last, with the kernel's data bank still set.
; The kernel's own process holds it from the boot (P2: dropped by whoever switches away, taken by whoever is
; resumed); prog_start drops it as a program starts, so the program's calls take
; it; prog_end has it again: a call that ends the program (OS_EXIT, a Break taken at a call's return or wait) holds
; it already, and the ways in from a program's own code (its RTL, prog_ret; Break, nmi_k; BRK and COP, trap_k) take
; it. So it is held while the kernel runs for anyone, and free while a program runs its own code. On one CPU a take
; never finds it held; one that does is a fault (FK_LOCK).

        .include "kernel.inc"

BREAK_MS        = 1000                 ; a second Break within this, at the idle loop: the ROM's monitor

        .zeropage
oc_p:           .res    4              ; a caller's pointer (+3 kept 0)

        .bss
k_lock:         .res    2              ; (P1) the kernel lock: 0 free, else K_LOCKED and its holder (kernel.inc)
oc_a:           .res    2              ; the call: A, then the result's A
oc_x:           .res    2              ;   the result's X
oc_y:           .res    2              ;   Y
oc_fn:          .res    2              ;   X, the function
oc_s:           .res    2              ;   the caller's S, D and data bank while os_entry moves them
oc_d:           .res    2
oc_b:           .res    1
oc_c:           .res    1              ;   the result's carry (bit 0)
oc_n:           .res    2              ; OS_VERSION: the bytes to fill
ov_buf:         .res    OSV_SIZE       ;   and what it fills them from
k_brk:          .res    1              ; bit 7: (P3) a Break given to OODOS's own process (no program had the console:
                                       ;   sched.s's k_brkgo), for its console (brk_idle) or the next child it starts
k_brk_on:       .res    1              ; brk_note: k_brk_t holds the last Break's time
k_brk_t:        .res    4              ;   in ms
k_brk2:         .res    1              ; bit 7: (S8) the last Break came within BREAK_MS of the one before
k_brk_at:       .res    4              ; (S9) the last Break's time in ms, read by nmi_k as it came
st_buf:         .res    STB_SIZE       ; (S8) OS_STATUS: what it fills the caller's block from
k_tkind:        .res    2              ; a program's BRK or COP: FK_BRK or FK_COP,
k_tpc:          .res    2              ;   the instruction's address,
k_tpbr:         .res    1              ;   and its bank
rb_vib:         .res    VIB_SIZE       ; (build 9) OS_REBOOT: FS_VOLINFO's block, each volume's name for FS_UNMOUNT
rb_idx:         .res    2              ;   the volume to try next
rb_rec:         .res    2              ;   the process record whose files are closed next
cd_ent:         .res    CDE_SIZE       ; (2.10) OS_CARDS: the entry made for the card, copied to the caller's block
cd_room:        .res    2              ;   the block's room
cd_esz:         .res    2              ;   an entry's size in it
cd_pos:         .res    2              ;   the next entry's offset in it
cd_n:           .res    2              ;   the entries filled
cd_left:        .res    2              ;   the cards left
cd_rc:          .res    2              ;   the card's entry's offset in kr_cards

        .code

; --- the entry ($00F800's JML) -------------------------------------------------------------------------------------
os_entry:
        php                            ; the caller's P, under the JSL's return address
        rep     #$38                   ; A, X and Y 16 bits, decimal clear
        .a16
        .i16
        phb                            ; the caller's data bank,
        phk
        plb                            ;   the kernel's
        phd                            ; the caller's D: three bytes on its stack, for a moment
        tcd                            ; D: the caller's A, while A takes the lock
        KLOCK   @held                  ; (P1) the kernel lock, before any shared word is touched
        tdc
        sta     oc_a
        stx     oc_fn
        sty     oc_y
        pla
        sta     oc_d
        A8
        pla                            ; the caller's data bank, off its stack again
        sta     oc_b
        A16
        tsc
        sta     oc_s                   ; its S: its P on top
        lda     #OS_DP
        tcd                            ; the kernel's direct page
        ldx     K_CUR                  ; kept in the running process's record
        lda     oc_s
        sta     a:PR_SAVES,x
        lda     oc_d
        sta     a:PR_SAVED,x
        A8
        lda     oc_b
        sta     a:PR_SAVEB,x
        A16
        lda     K_PROG
        beq     :+                     ; (no program: the kernel's own call stays on its stack)
        tax
        lda     a:PR_KSTK,x            ; (P2) the program's own kernel stack, from its empty top: nothing is on it
        clc                            ;   while the program runs its own code
        adc     #K_KSTK_SIZE - 1
        tcs
:       ;  The group, then the operation in it.
        lda     oc_fn
        xba
        and     #$00FF
        cmp     #OS_GROUPS
        bcs     @nofunc
        asl     a
        tax
        lda     oc_fn
        and     #$00FF
        cmp     grp_n,x
        bcs     @nofunc
        asl     a
        clc
        adc     grp_tab,x
        tax                            ; X: the handler's entry in its group's table
        lda     oc_a                   ; (P3) the caller's A and Y and the handler's entry, kept on the kernel stack
        pha                            ;   (K_CALLFR bytes) for a wait that starts the call again (os_wait)
        ldy     oc_y
        phy
        phx
        jsr     (0,x)
        bra     os_ret
@nofunc:
        lda     #E_NOFUNC
        sec
        bra     os_ret
@held:  pld                            ; (P1) the lock held at the entry: the kernel lost a drop. The caller's stack as
        plb                            ;   the JSL and its PHP left it, for the report: where it called from
        lda     #FK_LOCK
        jmp     fault

; os_ret: the handler's result (carry, A, X) back to the caller. A, X and Y 16 bits, the kernel's D and data bank.
os_ret:
        .a16
        .i16
        php                            ; (P3) the result kept on the kernel stack while the CPU may be given up
        pha
        phx
        A8
        lda     K_RESCHED              ; (P3) a switch wanted (the slice used, a wake): taken here, as a yield
        A16
        beq     :+
        jsr     k_giveup               ; (P6d: but not while the caller is in a hold)
:       ldx     K_CUR                  ; (P3) an end pending (Break, a kill): the program ends here
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     :+
        lda     K_PROG
        beq     :+
        jmp     prog_killed
:       plx
        pla
        plp
        sta     oc_a
        stx     oc_x
        A8
        lda     #0
        rol     a
        sta     oc_c
        A16
        ldy     K_CUR                  ; (P2, sched.md's question 18) the caller's kernel stack's guard, checked on
        ldx     a:PR_KSTK,y            ;   each call's return: a call that ran over it ends the program as a fault
        lda     f:$000000,x
        cmp     #K_GUARD
        bne     os_rguard
        tyx
        lda     a:PR_SAVES,x
        tcs                            ; the caller's stack: its P on top, then its return address
        A8
        lda     a:PR_SAVEB,x
        pha
        lda     2,s                    ; the caller's P, its carry the call's
        and     #$FE
        ora     oc_c
        sta     2,s
        A16
        lda     a:PR_SAVED,x
        tcd                            ; the caller's direct page (the kernel's data bank still set)
        lda     oc_x
        tax
        lda     oc_a
        KUNLOCK                        ; (P1) the kernel lock dropped, after the last shared word
os_back:
        plb
        plp
        rtl
os_rguard:
        lda     K_PROG                 ; (P2) a program's: ended as a fault, as at the switch (FK_GUARD, E_FAULT)
        beq     :+
        jmp     prog_guard
:       jsl     k_guardhalt            ; the kernel's own process's: the kernel's bug, said and halted

; os_wait: (P3: hw/future/sched.md, sections 1 and 5) a program's call waits on A (a WQ_ tag, or its own record for a
; child), from its handler at any depth: its kernel stack cut back to what os_entry kept (the caller's A and Y and the
; handler's entry), the program asleep (sched.s's k_sleep), and when it is woken the call starts again from its
; handler's top with the caller's A and Y. So nothing a handler keeps in the kernel's globals (dv_p, rn_p, in_n and
; the rest) is trusted across the wait, which another process's call may have used. os_yagain: the same, the CPU
; yielded (k_yield) instead: a polled wait (IN_READ, SIO_READ) that no interrupt ends yet. Either way, an end pending
; (Break, a kill) ends the program instead. A program's call only (K_PROG): OODOS's own process never makes a call by
; OS_CALL. Any widths in; the kernel lock held.
os_wait:
        rep     #$30
        .a16
        .i16
        ldx     #0
os_waitc:                              ; (P6b) X a condition byte's address (sched.s's k_sleepc): a handler that sets it
        rep     #$30                   ;   before it wakes can't fall between the handler's look and the sleep
        .a16
        .i16
        stx     oc_x                   ; (used only until the sleep)
        tay
        ldx     K_PROG                 ; the call's frame: its kernel stack's top, less what os_entry kept
        lda     a:PR_KSTK,x
        clc
        adc     #K_KSTK_SIZE - 1 - K_CALLFR
        tcs
        tya
        ldx     oc_x
        jsr     k_sleepc
        bcc     os_redo
        jmp     prog_guard             ; (P2) the guard changed: a fault
os_yagain:
        rep     #$30
        .a16
        .i16
        ldx     K_PROG
        lda     a:PR_KSTK,x
        clc
        adc     #K_KSTK_SIZE - 1 - K_CALLFR
        tcs
        jsr     k_yield
os_redo:
        ldx     K_CUR
        lda     a:PR_SFLAGS,x
        and     #SF_KILL
        beq     :+
        jmp     prog_killed
:       lda     1,s                    ; the handler's entry, the caller's Y and A, as os_entry kept them
        tax
        lda     3,s
        tay
        lda     5,s
        jsr     (0,x)
        jmp     os_ret

; --- group $00: the system ------------------------------------------------------------------------------------------

; OS_VERSION: A/Y the caller's block, its OSV_LEN the room it has (2 at least). Filled with as much of the record as
; fits, OSV_LEN then the bytes filled. A OODOS's version, its major in the high byte.
os_version:
        .a16
        .i16
        sta     oc_p
        tya
        and     #$00FF
        sta     oc_p + 2
        lda     [oc_p]                 ; OSV_LEN: the room
        cmp     #2
        bcs     :+
        lda     #E_BADARG
        sec
        rts
:       cmp     #OSV_SIZE
        bcc     :+
        lda     #OSV_SIZE
:       sta     oc_n
        sta     ov_buf + OSV_LEN
        lda     #OS_MAJOR | OS_MINOR << 8
        sta     ov_buf + OSV_MAJOR
        lda     #OS_BUILD
        sta     ov_buf + OSV_BUILD
.if OS_DEV
        lda     #OS_PATCH << 8 | OSVF_DEV ; a pre-release (kernel.inc's OS_DEV): OSVF_DEV set; and OSV_PATCH
.else
        lda     #OS_PATCH << 8         ; a release: OSVF_DEV clear; and OSV_PATCH
.endif
        sta     ov_buf + OSV_FLAGS
        lda     kr_hdr + RB_ROMMAJ     ; and RB_ROMMIN
        sta     ov_buf + OSV_ROMMAJ
        lda     kr_hdr + RB_VER
        sta     ov_buf + OSV_RECVER
        lda     #OS_GROUPS
        sta     ov_buf + OSV_NGROUPS
        ldx     #0
:       lda     f:grp_ver,x
        sta     ov_buf + OSV_GROUPS,x
        inx
        inx
        cpx     #2 * OS_GROUPS
        bcc     :-
        lda     ofs_up                 ; (S6) no OOFS.BIN: no file group, its version 0; (S7) nor a loader
        and     #$00FF
        bne     :+
        stz     ov_buf + OSV_GROUPS + 2 * (FS_MOUNT >> 8)
        stz     ov_buf + OSV_GROUPS + 2 * (PROC_RUN >> 8)
:       A8
        ldy     #0
:       lda     ov_buf,y
        sta     [oc_p],y
        iny
        cpy     oc_n
        bcc     :-
        A16
        lda     #OS_MAJOR << 8 | OS_MINOR
        clc
        rts

; OS_EXIT: A the exit code. The program ends (prog_end) and nothing comes back. With no program running (the kernel's
; own call), E_BADARG.
os_exit:
        .a16
        .i16
        ldx     K_PROG
        beq     :+
        jmp     prog_exit
:       lda     #E_BADARG
        sec
        rts

; OS_STATUS: (S8) A/Y the caller's block, its STB_LEN the room it has (2 at least): the uptime, the ticks, the
; interrupts counted, the keys lost, the programs running and the memory free, what ^T says at the kernel's console;
; (2.14, oodos issue 186: interface 7) the CPUs brought up, k_ncpus (proc.s). Filled with as much as fits, STB_LEN then the bytes filled. A 0.
os_status:
        .a16
        .i16
        sta     oc_p
        tya
        and     #$00FF
        sta     oc_p + 2
        lda     [oc_p]                 ; STB_LEN: the room
        cmp     #2
        bcs     :+
        lda     #E_BADARG
        sec
        rts
:       cmp     #STB_SIZE
        bcc     :+
        lda     #STB_SIZE
:       sta     oc_n
        sta     st_buf + STB_LEN
        stz     st_buf + STB_FLAGS
        jsr     k_ms_read              ; (widths kept)
        stx     st_buf + STB_MS
        sty     st_buf + STB_MS + 2
        jsr     k_ticks_read           ; (P1: read twice until it agrees, not under SEI)
        stx     st_buf + STB_TICKS
        sty     st_buf + STB_TICKS + 2
        lda     f:k_spurious
        sta     st_buf + STB_SPURIOUS
        lda     k_unc_total
        sta     st_buf + STB_UNCLAIMED
        lda     k_klost
        sta     st_buf + STB_KLOST
        ldy     #0                     ; the programs: every record taken but the kernel's ((2.17) and threads')
        ldx     #.loword(k_procs) + PR_SIZE
:       lda     a:PR_STATE,x
        and     #$00FF
        beq     :+
        lda     a:PR_FLAGS,x
        and     #PF_THREAD
        bne     :+
        iny
:       txa
        clc
        adc     #PR_SIZE
        tax
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     :--
        sty     st_buf + STB_PROCS
        A8
        jsr     mem_avail              ; X: the page allocator's free pages
        A16
        txa
        xba
        pha
        and     #$FF00
        sta     st_buf + STB_FREE      ; pages x 256: the bytes
        pla
        and     #$00FF
        sta     st_buf + STB_FREE + 2
        A8
        jsr     b0_avail               ; X: the bank 0 pool's
        A16
        txa
        xba
        pha
        and     #$FF00
        sta     st_buf + STB_POOL
        pla
        and     #$00FF
        sta     st_buf + STB_POOL + 2
        lda     f:k_ncpus              ; ((2.14, oodos issue 186) interface 7) the CPUs brought up
        and     #$00FF
        sta     st_buf + STB_CPUS
        A8
        ldy     #0
:       lda     st_buf,y
        sta     [oc_p],y
        iny
        cpy     oc_n
        bcc     :-
        A16
        lda     #0
        clc
        rts

; OS_NOTICE: (S8) what the kernel has kept to say, said now on the console: an IRQ no driver claimed, its card
; silenced (irq.s's irq_report), and an SD card put in or taken out (blk.s's blk_idle). A 0. The shell calls it
; before each prompt, so that these go where the console's output goes between programs (S3's P12).
os_notice:
        .a16
        .i16
        A8
        jsr     k_notices
        A16
        lda     #0
        clc
        rts

; k_notices: os_notice's, and the kernel's console's. A, X and Y changed.
k_notices:
        .a8
        .i16
        lda     f:k_unc_new
        ora     f:k_unc_new + 1
        beq     :+
        jsr     irq_report
:       jmp     blk_idle

; OS_MONITOR: (S8) OODOS left for the ROM's monitor (k_leave): never back, with a ROM of BIOS 0.8 or later. With an
; older one, said, and E_NOFUNC.
os_monitor:
        .a16
        .i16
        A8
        ldx     #.loword(s_mon)
        jsr     k_leave
        A16
        lda     #E_NOFUNC
        sec
        rts

; OS_REBOOT: (build 9) OODOS ended and the machine started again by the ROM's cold boot (k_reboot): never back.
os_reboot:
        .a16
        .i16
        A8
        jmp     k_reboot

; OS_CARDS: (interface 6, OODOS 2.10: oodos issue 32) A/Y the caller's block, its CDB_LEN the room it has (CDB_ENTRY
; at least) and its CDB_ESIZE the entry's size it reads (0: the whole of CDE_SIZE; more is taken as CDE_SIZE). An
; entry for each card in the boot's table (kr_cards, the ROM's, in module order), as many whole ones as fit: the
; module, the ID and the ROM's name from the table; the rest read from the card now, as oo-2's hw/design.md ("A card's
; firmware version and features") says: a protocol card (the ROM's RCF_DP) its DP_ registers; a register card its
; version registers (IO_FWMAJ not IO_FW_NONE), but the CPU card's own blocks; else the SD card in module 7 the
; version in its IDENTIFY sector (sd.s's sd_id, while sd_known says it is the card in the slot). Shown, never decided
; by. Then CDB_LEN, CDB_COUNT and CDB_ESIZE. A the cards there are.
os_cards:
        .a16
        .i16
        sta     oc_p
        tya
        and     #$00FF
        sta     oc_p + 2
        lda     [oc_p]                 ; CDB_LEN: the room
        cmp     #CDB_ENTRY
        bcs     :+
        lda     #E_BADARG
        sec
        rts
:       sta     cd_room
        ldy     #CDB_ESIZE
        lda     [oc_p],y
        and     #$00FF
        beq     :+                     ; 0: the whole entry
        cmp     #CDE_SIZE
        bcc     :++
:       lda     #CDE_SIZE
:       sta     cd_esz
        lda     #CDB_ENTRY
        sta     cd_pos
        stz     cd_n
        stz     cd_rc
        lda     kr_n
        and     #$00FF
        sta     cd_left
        beq     @head
@card:  lda     cd_pos
        clc
        adc     cd_esz
        cmp     cd_room
        beq     :+
        bcs     @head                  ; no room for another whole entry
:       jsr     cd_make
        A8
        ldx     #0
        ldy     cd_pos
:       lda     cd_ent,x
        sta     [oc_p],y
        iny
        inx
        cpx     cd_esz
        bcc     :-
        A16
        sty     cd_pos
        inc     cd_n
        lda     cd_rc
        clc
        adc     #RC_SIZE
        sta     cd_rc
        dec     cd_left
        bne     @card
@head:  lda     cd_pos
        sta     [oc_p]                 ; CDB_LEN: the bytes filled
        A8
        ldy     #CDB_COUNT
        lda     cd_n
        sta     [oc_p],y
        ldy     #CDB_ESIZE
        lda     cd_esz
        sta     [oc_p],y
        A16
        lda     kr_n
        and     #$00FF
        clc
        rts
        .assert CDB_COUNT = 2 && CDB_ESIZE = 3 && CDB_ENTRY = 4, error, "os_cards: os.inc's header"
        .assert RC_NAMELEN = 32 && CDE_NAME + 32 = CDE_SIZE, error, "os_cards: the name, the entry's last 32 bytes"

; cd_make: cd_ent made for kr_cards's entry at cd_rc. Called and returning A, X and Y 16 bits; A, X and Y changed.
cd_make:
        .a16
        .i16
        ldx     #CDE_SIZE - 2
:       stz     cd_ent,x
        dex
        dex
        bpl     :-
        ldx     cd_rc
        A8
        lda     kr_cards + RC_MODULE,x
        sta     cd_ent + CDE_MODULE
        lda     kr_cards + RC_ID,x
        sta     cd_ent + CDE_ID
        and     #$0F
        sta     cd_ent + CDE_BOARD
        lda     #$FF                   ; no version until one is found
        sta     cd_ent + CDE_FWMAJ
        sta     cd_ent + CDE_FWMIN
        ldy     #0
:       lda     kr_cards + RC_NAME,x
        sta     cd_ent + CDE_NAME,y
        inx
        iny
        cpy     #RC_NAMELEN
        bcc     :-
        ldx     cd_rc
        lda     kr_cards + RC_FLAGS,x
        pha
        A16
        lda     kr_cards + RC_MODULE,x
        and     #$000F
        xba
        asl     a
        asl     a
        asl     a
        asl     a
        tax                            ; X: the card's block, $m000
        A8
        pla
        and     #RCF_DP
        beq     cd_reg
        ;  A protocol card: its registers.
        lda     #CDF_DP | CDF_FW
        sta     cd_ent + CDE_FLAGS
        lda     f:IO_BASE + DP_CLASS,x
        sta     cd_ent + CDE_CLASS
        lda     f:IO_BASE + DP_VERSION,x
        sta     cd_ent + CDE_PROTO
        lda     f:IO_BASE + DP_HWREV,x
        sta     cd_ent + CDE_HWREV
        lda     f:IO_BASE + DP_FWVER,x
        sta     cd_ent + CDE_FWMAJ
        lda     f:IO_BASE + DP_FWVER + 1,x
        sta     cd_ent + CDE_FWMIN
        lda     f:IO_BASE + DP_FWBUILD,x
        sta     cd_ent + CDE_FWBUILD
        lda     f:IO_BASE + DP_FWBUILD + 1,x
        sta     cd_ent + CDE_FWBUILD + 1
        lda     f:IO_BASE + DP_MEMSIZE,x
        sta     cd_ent + CDE_MEM
        lda     f:IO_BASE + DP_MEMSIZE + 1,x
        sta     cd_ent + CDE_MEM + 1
        ldy     #0
:       lda     f:IO_BASE + DP_FEATURES,x
        sta     cd_ent + CDE_FEATURES,y
        inx
        iny
        cpy     #8
        bcc     :-
        bra     cd_end
cd_reg: ;  A register card: its version registers, if it has them. Not the CPU card's own blocks, the DMA controller's
        ;  and the north bridge's, which have no firmware (oo-2's hw/design.md): their +$07C-$07E may be registers of
        ;  their own (the emulator's DMA reads channel 7's there).
        lda     cd_ent + CDE_MODULE
        cmp     #(DMA - IO_BASE) >> 12
        beq     cd_end
        cmp     #(NB - IO_BASE) >> 12
        beq     cd_end
        lda     f:IO_BASE + IO_FWMAJ,x
        cmp     #IO_FW_NONE
        beq     cd_sd
        sta     cd_ent + CDE_FWMAJ
        lda     f:IO_BASE + IO_FWMIN,x
        sta     cd_ent + CDE_FWMIN
cd_fwfeat:                             ; (the tests patch it: an unknown feature bit)
        lda     f:IO_BASE + IO_FWFEAT,x
        sta     cd_ent + CDE_FEATURES
        lda     #CDF_FW | CDF_FWREG
        sta     cd_ent + CDE_FLAGS
        bra     cd_end
cd_sd:  ;  None: the SD card's version is in its IDENTIFY sector, until its next firmware.
        lda     cd_ent + CDE_ID
        and     #$F0
        cmp     #SD_ID_V2 & $F0
        bne     cd_end
        lda     cd_ent + CDE_MODULE
        cmp     #(SD - IO_BASE) >> 12
        bne     cd_end
        lda     sd_known
        beq     cd_end
        lda     f:sd_id + K_SD_ID_FWVER
        sta     cd_ent + CDE_FWMAJ
        lda     f:sd_id + K_SD_ID_FWVER + 1
        sta     cd_ent + CDE_FWMIN
        lda     #CDF_FW | CDF_IDENT
        sta     cd_ent + CDE_FLAGS
cd_end:
        A16
        rts

; --- group $01: the console ----------------------------------------------------------------------------------------
; COM1 and, once it is up, the screen (console.s's k_putc). COM1 is sent every byte as it is; the screen moves its
; cursor for CR, LF, backspace and (2.11) tab, to the next multiple of 8, acts on (2.11, oodos issue 91) group 1's
; escape codes (TERM.BIN's, term.s), and shows nothing for the other control characters. Input is the key queue
; (kbd.s, S4's P9): COM1's keys and the USB keyboard's, in the order they came.

; CON_OUT and CON_WRITE: (P6b) console.s's, by lines under the console lock; (P8) CON_EWRITE too, and each to a file
; when its stream is one.

; CON_IN: wait for a key, with interrupts on; A the character (0-255). A Break while it waits ends the program.
; (P3: hw/future/sched.md, sections 5 and 7) The wait is a sleep: on the key queue (WQ_KEY; kbd.s's kq_put wakes it)
; for the foreground; from the background, until the caller is made the foreground (WQ_FG, question 3 (a)). Woken, the
; call starts again (os_wait), so a Break or a kill meanwhile ends the program. (2.13, oodos issue 95) Its own
; terminal's keys (PR_TERM), and its terminal's foreground (PF_FG).
con_in:
        .a16
        .i16
        K_LEADX                        ; ((2.17) the program's: its streams, console mode and foreground, its leader's)
        ldy     a:PR_STDIN,x           ; (P8) from a file: its next byte, in the background too (console.s)
        beq     :+
        jmp     cf_get
:       cli
        lda     a:PR_FLAGS,x
        and     #PF_FG
        bne     :+
        lda     #WQ_FG
        jmp     os_wait
:       jsr     sb_run                 ; (2.10) what the scrollback's keys asked for, done
        A8
        ldy     #1                     ; (2.12, CNM_SIZE) a size report's byte before the keys (console.s)
        jsr     cz_byte
        bcs     :+
        jsr     c_term
        jsr     k_key
:       A16
        bcs     @got
        ldx     K_CUR                  ; ((2.13) its terminal's key queue's tag: WQ_KEY, or WQ_KEYT + n - 1)
        lda     a:PR_TERM,x
        and     #$00FF
        beq     :+
        clc
        adc     #WQ_KEYT - 1
        jmp     os_wait
:       lda     #WQ_KEY
        jmp     os_wait
@got:   and     #$00FF
        clc
        rts

; CON_FG: (build 42) wait until the caller has the console (WQ_FG), so that what it then says is seen when it can be
; answered (the shell, before its prompt). At once if it has it, or if its input is a file. A 0.
con_fg:
        .a16
        .i16
        K_LEADX                        ; ((2.17) its leader's)
        lda     a:PR_STDIN,x
        bne     :+
        lda     a:PR_FLAGS,x           ; ((2.13) its terminal's foreground)
        and     #PF_FG
        beq     kp_wait
:       lda     #0
        clc
        rts

; CON_MODE: (2.8, interface 4) A the caller's console mode, its CNM_ bits (CNM_KEYS: kbd.s sends the USB keyboard's
; editing keys to it as a terminal's sequences while it is the foreground; (2.12, interface 6) CNM_SIZE: a change of
; the terminal's size puts a report in its input, console.s's cz_byte), or $FFFF only to ask. A the mode as it was.
; A bit not defined: E_BADARG, nothing changed. The mode is the process's own: 0 at its start (run.s clears the
; record), never its children's.
con_mode:
        .a16
        .i16
        ldx     K_CUR                  ; ((2.17) the program's mode: its leader's)
        ldy     a:PR_LEAD,x
        tyx
        cmp     #$FFFF
        beq     @ask
        bit     #$FFFF ^ (CNM_KEYS | CNM_SIZE)
        beq     :+
        lda     #E_BADARG
        sec
        rts
:       tay
        lda     a:PR_CMODE,x
        and     #$00FF
        pha
        tya
        A8
        sta     a:PR_CMODE,x           ; (one byte: kbd.s's handler reads it whole)
        A16
        pla
        clc
        rts
@ask:   lda     a:PR_CMODE,x
        and     #$00FF
        clc
        rts

; k_park: (build 42: hw/future/sched.md, "Jobs that park") the first thing a call that takes the display or the input
; does, before any lock: a caller that PRF_PARK started, and that hasn't been the foreground yet (SF_PARK), waits until
; it is, and then its call starts again (os_wait); a Break or a kill meanwhile ends it. Any other caller: straight
; back. A, X and Y kept.
k_park:
        .a16
        .i16
        pha
        phx
        ldx     K_CUR                  ; ((2.17) the program parks: its leader's)
        lda     a:PR_LEAD,x
        tax
        lda     a:PR_SFLAGS,x
        and     #SF_PARK
        bne     kp_wait
        plx
        pla
        rts
kp_wait:
        cli
        lda     #WQ_FG
        jmp     os_wait

; k_vtpark: (2.13, oodos issue 158) a call that sets the USB card for its owner (input.s's IN_OPEN, IN_CONFIG), from a
; main-screen terminal that isn't the one shown: it waits until it is (console.s's vt_kern wakes WQ_FG at each
; switch), then the call starts again (os_wait); a Break or a kill meanwhile ends it. Any other caller: straight back.
; A, X and Y kept.
k_vtpark:
        .a16
        .i16
        pha
        phx
        ldx     K_CUR
        lda     a:PR_TERM,x
        and     #$00FF
        cmp     #K_VTS
        bcs     :+                     ; (COM1's: the calls refuse it)
        A8
        cmp     vt_show
        A16
        bne     kp_wait
:       plx
        pla
        rts

; CON_STATUS: A 1 if a key is waiting, else 0. Doesn't wait. (P3) 0 from the background: the keys are the foreground's.
con_status:
        .a16
        .i16
        K_LEADX                        ; ((2.17) its leader's)
        lda     a:PR_STDIN,x
        beq     @con
        lda     #1                     ; (P8) from a file: a byte, or $1A at its end, is always there
        clc
        rts
@con:   lda     a:PR_FLAGS,x           ; ((2.13) its terminal's foreground, and its terminal's keys)
        and     #PF_FG
        clc
        beq     @say
        jsr     sb_run                 ; (2.10) what the scrollback's keys asked for, done
        A8
        ldy     #0                     ; (2.12, CNM_SIZE) a size report waiting is a key waiting
        jsr     cz_byte
        bcs     :+
        jsr     c_term
        jsr     k_keyhit
:       A16
@say:   lda     #0
        rol     a                      ; the carry: 1 if a key is waiting
        clc
        rts

; c_term: (2.13, oodos issue 95) Y the caller's terminal (K_CUR's PR_TERM), for k_key and k_keyhit. A8 XY16; A changed.
c_term:
        .a8
        .i16
        ldx     K_CUR
        lda     a:PR_TERM,x
        A16
        and     #$00FF
        tay
        A8
        rts

; --- the groups' tables --------------------------------------------------------------------------------------------
        .rodata
; Each group's operations (0: none yet: $07-$0F), its table, and its interface version (OS_VERSION's; 0 for none).
grp_n:          .word   9, 15, MEM_OPS, FS_OPS, PROC_OPS                      ; (S12f) $02; (2.10) $00's 9th; (2.12) $01's 12th-14th; (2.13) 15th
                .word   FNT_OPS                                               ; (2.9) $05, fonts
                .word   DBG_OPS                                               ; (2.14) $06, debug
                .res    2 * ($10 - $07)
                .word   VID_OPS, SND_OPS                                      ; (S12b) $10, video; (S12c) $11, sound
                .word   IN_OPS, TM_OPS, SIO_OPS                               ; (S12a) $12-$14
                .word   AP_OPS                                                ; (2.14) $15, the OO-AP
grp_tab:        .word   .loword(g_sys), .loword(g_con), .loword(g_mem), .loword(g_fs), .loword(g_proc)
                .word   .loword(g_fnt)
                .word   .loword(g_dbg)
                .res    2 * ($10 - $07)
                .word   .loword(g_vid), .loword(g_snd)
                .word   .loword(g_in), .loword(g_tm), .loword(g_sio)
                .word   .loword(g_ap)
        .assert (* - grp_tab) / 2 = OS_GROUPS, error, "grp_tab: a table for each of OS_GROUPS"
        .assert IN_OPEN = $1200 && TM_OPEN = $1300 && SIO_OPEN = $1400, error, "grp_n: S12a's groups at $12-$14"
        .assert VID_INFO = $1000, error, "grp_n: S12b's video at $10"
        .assert FNT_INFO = $0500, error, "grp_n: 2.9's fonts at $05"
        .assert DBG_WRITE = $0600, error, "grp_n: 2.14's debug at $06"
        .assert SND_INFO = $1100, error, "grp_n: S12c's sound at $11"
g_sys:          .word   .loword(os_version), .loword(os_exit), .loword(os_time_get), .loword(os_time_set)
                .word   .loword(os_status), .loword(os_notice), .loword(os_monitor) ; (S8)
                .word   .loword(os_reboot)                                    ; (build 9)
                .word   .loword(os_cards)                                     ; (2.10, interface 6)
g_con:          .word   .loword(con_out), .loword(con_in), .loword(con_status), .loword(con_write)
                .word   .loword(con_ewrite)                                   ; (P8)
                .word   .loword(con_fg)                                       ; (build 42)
                .word   .loword(con_clear), .loword(con_mode)                 ; (2.8, interface 4)
                .word   .loword(con_forget)                                   ; (2.10, interface 5)
                .word   .loword(con_size), .loword(w_cfont), .loword(con_cells) ; (2.12, interface 6)
                .word   .loword(w_cscr)                                       ; (2.12, oodos issue 121)
        .assert CON_SIZE = $0109 && CON_FONT = $010A && CON_CELLS = $010B && CON_SCREEN = $010C, error, "g_con: 2.12's"
                .word   .loword(con_pointer)                                  ; (2.12, interface 7)
        .assert CON_SCREEN = $010C && CON_POINTER = $010D, error, "g_con: 2.12's, 121's and 94's"
                .word   .loword(con_ptrshape)                                 ; (2.13, interface 8)
        .assert CON_PTRSHAPE = $010E, error, "g_con: 2.13's, oodos issue 140"
        .assert CON_CLEAR = $0106 && CON_MODE = $0107 && CON_FORGET = $0108, error, "g_con"
        .assert CON_EWRITE = $0104 && CON_FG = $0105, error, "g_con"
        .assert OS_VERSION = $0000 && OS_EXIT = $0001, error, "g_sys: os.inc's order"
        .assert OS_TIME_GET = $0002 && OS_TIME_SET = $0003, error, "g_sys: the clock's (rtc.s)"
        .assert OS_STATUS = $0004 && OS_NOTICE = $0005 && OS_MONITOR = $0006, error, "g_sys: S8's"
        .assert OS_REBOOT = $0007, error, "g_sys: build 9's"
        .assert OS_CARDS = $0008, error, "g_sys: 2.10's"
        .assert CON_OUT = $0100 && CON_IN = $0101 && CON_STATUS = $0102 && CON_WRITE = $0103, error, "g_con"
        .assert (grp_tab - grp_n) / 2 = OS_GROUPS, error, "grp_n: a count for each of OS_GROUPS"
; (S12a) the device groups: input.s's, time.s's and serial.s's, in os.inc's order.
IN_OPS          = (IN_WAIT & $FF) + 1
TM_OPS          = (TM_INFO & $FF) + 1
SIO_OPS         = (SIO_STATUS & $FF) + 1
g_in:           .word   .loword(in_open), .loword(in_close), .loword(in_read), .loword(in_flush)
                .word   .loword(in_status), .loword(in_enable), .loword(in_config)
                .word   .loword(in_wait)       ; (interface 4)
g_tm:           .word   .loword(tm_open), .loword(tm_close), .loword(tm_getms), .loword(tm_ticks)
                .word   .loword(tm_sleep), .loword(tm_info)
g_sio:          .word   .loword(sio_open), .loword(sio_close), .loword(sio_config), .loword(sio_read)
                .word   .loword(sio_write), .loword(sio_status)
        .assert IN_CLOSE = $1201 && IN_READ = $1202 && IN_FLUSH = $1203 && IN_STATUS = $1204, error, "g_in"
        .assert IN_ENABLE = $1205 && IN_CONFIG = $1206 && IN_WAIT = $1207, error, "g_in"
        .assert TM_CLOSE = $1301 && TM_MS = $1302 && TM_TICKS = $1303 && TM_SLEEP = $1304 && TM_INFO = $1305, error, "g_tm"
        .assert SIO_CLOSE = $1401 && SIO_CONFIG = $1402 && SIO_READ = $1403 && SIO_WRITE = $1404, error, "g_sio"
        .assert SIO_STATUS = $1405, error, "g_sio"
; (2.14, oodos issue 13) group $15, the OO-AP: every operation to w_ap, the one stub in bank 1, which calls ooap.s's
; ap_call in bank 2 (kernel.cfg's FARCODE). (2.18, oodos issue 272: AP_ALLOC to AP_DIRECT.)
AP_OPS          = (AP_DIRECT & $FF) + 1
g_ap:           .repeat AP_OPS
                .word   .loword(w_ap)
                .endrepeat
        .assert AP_INFO = $1500, error, "grp_n: 2.14's OO-AP at $15"
FNT_OPS         = (FNT_CACHE & $FF) + 1 ; (2.9) font.s's g_fnt
DBG_OPS         = (DBG_CONFIG & $FF) + 1 ; (2.14, oodos issue 169) group $06: each operation console.s's dbg_h
; (g_dbg is the call gate's, read by the dispatch with bank 1's data bank: bank 1's .rodata, by AGENTS.md's rule)
g_dbg:          .repeat DBG_OPS
                .word   .loword(dbg_h)
                .endrepeat
VID_OPS         = (VID_READ & $FF) + 1 ; (S12b) video.s's g_vid (S12e: VID_FLOAD; 2.12: VID_SCREEN; 2.14: VID_READ)
SND_OPS         = (SND_FLOAD & $FF) + 1 ; (S12c) sound.s's g_snd (S12e: SND_FLOAD)
MEM_OPS         = (MEM_INFO & $FF) + 1  ; (S12f) memgrp.s's g_mem
; (S6) group $03, files: every operation to fs_h (fs.s), which hands it to OOFS.BIN's C.
g_fs:           .repeat FS_OPS
                .word   .loword(fs_h)
                .endrepeat
        .assert FS_MOUNT = $0300 && FS_ANEXT = $0314, error, "g_fs: os.inc's group $03"
        .code

; w_ap: (2.14, oodos issue 13) group $15's handler for each of its operations (X its entry in g_ap): ooap.s's ap_call,
; in bank 2 (kernel.cfg's FARCODE). (2.18, oodos issue 272) Under the OO-AP's lock (ap_lk, a
; sleep lock, WQ_AP), taken interruptibly (dp.s's lk_call), since a call may sleep on its DMA (dp.s's dm_wait) or its
; file's reads, and for AP_UCFLOAD and AP_FLOAD the FLOAD lock after it (fload.s's fl_take: a card's lock, then it).
; Not taken: E_BREAK back (os_ret acts on it), or the caller's guard changed (the locks dropped, prog_guard). As a
; handler: A and Y the caller's, back with carry, A and X.
w_ap:
        .a16
        .i16
        phx                            ; 5,s: the entry
        phy                            ; 3,s: the caller's Y
        pha                            ; 1,s: its A
        ldx     #.loword(ap_lk)
        lda     #WQ_AP
        jsr     lk_call
        bcs     @out
        lda     5,s
        cmp     #.loword(g_ap) + 2 * (AP_UCFLOAD & $FF)
        beq     :+
        cmp     #.loword(g_ap) + 2 * (AP_FLOAD & $FF)
        bne     @go
:       jsr     fl_take                ; (A and Y kept)
        bcs     @drop
        jsr     @call
        jsr     fl_drop                ; (A, X, Y and the flags kept)
        bra     @drop
@go:    jsr     @call
@drop:  php                            ; the OO-AP's lock dropped, A, X and carry kept
        pha
        phx
        ldx     #.loword(ap_lk)
        lda     #WQ_AP
        jsr     k_sldrop
        plx
        pla
        plp
@out:   ply                            ; (the frame dropped: PLY keeps carry)
        ply
        ply
        bcc     :+
        cmp     #LK_GUARD
        beq     @guard
        sec
:       rts
@guard: jmp     prog_guard
@call:  lda     5,s                    ; (under this return address: ooap.s's ap_call takes the operation from oc_fn)
        tay
        lda     3,s
        jsl     ap_call
        ldy     #MP_AP                 ; (2.18, oodos issue 303) the caller's memory the call named (ooap.s's ap_mem)
        jmp     mem_unpin              ;   no longer: a free held back for it done (A, X and carry kept)

; w_apend: (2.18) dev.s's dev_end's OO-AP: ooap.s's ap_end (A 8 bits the ID of a program that has ended) under the
; OO-AP's lock, taken uninterruptibly (k_sltake), as the video card's is at a program's end. A, X and Y changed.
w_apend:
        .a8
        .i16
        A16
        pha
        ldx     #.loword(ap_lk)
        lda     #WQ_AP
        jsr     k_sltake
        pla
        A8
        jsl     ap_end
        A16
        ldx     #.loword(ap_lk)
        lda     #WQ_AP
        jsr     k_sldrop
        A8
        rts

; (2.18) the bank-1 routines ooap.s calls from bank 2, by JSL, each as the routine itself is (its widths, its
; registers in and out): dp.s's dm_wait, fload.s's fl_length and fl_feed, mem.s's mem_mine (and, oodos issue 303,
; mem_pin), time.s's k_ms_read and sched.s's k_giveup. (Oodos issue 309) sound.s's sn_mchk, in bank 2 too, calls
; ap_mml and ap_mpn; (oodos issue 285) its loader, sn_bgrun, calls ap_flf.
ap_dmw: jsr     dm_wait
        rtl
ap_fll: jsr     fl_length
        rtl
ap_flf: jsr     fl_feed
        rtl
ap_mml: jsr     mem_mine
        rtl
ap_mpn: jsr     mem_pin                ; (oodos issue 303)
        rtl
ap_msr: jsr     k_ms_read
        rtl
ap_gvu: jsr     k_giveup
        rtl

; --- the kernel's errors in D1's set ------------------------------------------------------------------------------
; k_oserr: A (8 bits) a K_E_ code, as mem.s and irq.s return them; X D1's E_ code for it (E_BADARG for a code it
; doesn't know). A changed. For the calls that wrap the kernel's routines (S5 on).
k_oserr:
        .a8
        .i16
        cmp     #K_E_LAST + 1
        bcc     :+
        lda     #0
:       A16
        and     #$00FF
        asl     a
        tax
        lda     f:k_errmap,x
        tax
        A8
        rts

        .bss
ap_lk:          .res    SL_SIZE        ; (2.18) the OO-AP's lock (a sleep lock, WQ_AP): w_ap's, w_apend's

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
; (2.14) OS_VERSION's: each group's interface version (os_version's), FARRO's; the gate's tables above stay in bank 1.
grp_ver:        .word   OS_IFACE_SYS, OS_IFACE_CON, OS_IFACE_MEM, OS_IFACE_FS, OS_IFACE_PROC ; (3's, 4's 0 without OOFS.BIN)
                .word   OS_IFACE_FNT
                .word   OS_IFACE_DBG                                          ; (2.14) $06
                .res    2 * ($10 - $07)
                .word   OS_IFACE_VID, OS_IFACE_SND
                .word   OS_IFACE_IN, OS_IFACE_TM, OS_IFACE_SIO
                .word   OS_IFACE_AP                                           ; (2.14) with or without the card
        .assert (* - grp_ver) / 2 = OS_GROUPS, error, "grp_ver: a version for each of OS_GROUPS"
k_errmap:       .word   E_BADARG, E_BADARG, E_NOMEM, E_NOTFOUND, E_FULL, E_BUSY
                .word   E_IO, E_NOMEDIA, E_WPROT, E_CHANGED                     ; (S5)
                .word   E_NOTIME                                                ; (the clock, rtc.s)
        .assert K_E_BADARG = 1 && K_E_NOMEM = 2 && K_E_NOTFOUND = 3 && K_E_FULL = 4 && K_E_BUSY = 5, error, "k_errmap"
        .assert K_E_IO = 6 && K_E_NOMEDIA = 7 && K_E_WPROT = 8 && K_E_CHANGED = 9, error, "k_errmap: S5's"
        .assert K_E_NOTIME = 10, error, "k_errmap: the clock's"
        .assert (* - k_errmap) / 2 = K_E_LAST + 1, error, "k_errmap: a word for each K_E_ code"
        .code

; --- a program: started ---------------------------------------------------------------------------------------------

; prog_start: (P2: hw/future/sched.md, section 1; S7's prog_go until then) the program whose record is at X (k_procs's,
; filled: PR_ID, PR_STACK, PR_STKSZ, PR_DP, PR_ENTRY, PR_ARGS, PR_DBR, PR_PARENT) entered, never back. Reached from
; its first frame (sched.s's k_start, k_first) on its own kernel stack, the switch having made it the running process,
; the kernel lock taken: A, X and Y 16 bits, the kernel's D and data bank. Its parent waits meanwhile (run.s's
; k_runwait, in PROC_RUN or the kernel's sys_start), asleep on its own kernel stack, and goes on when it ends:
; prog_end makes the record a zombie and wakes it.
prog_start:
        .a16
        .i16
        lda     a:PR_FLAGS,x           ; ((2.18, oodos issue 285) a kernel-only thread, thread.s's th_kmake: its kernel
        and     #PF_KWORK              ;   entry by RTL, the kernel lock held, on its kernel stack, even with an end
        beq     :+                     ;   pending, which its entry looks at: sound.s's loader undoes what it holds)
        A8
        lda     a:PR_ENTRY + 2,x
        pha
        A16
        lda     a:PR_ENTRY,x
        dec     a
        pha
        rtl
:       lda     a:PR_SFLAGS,x          ; (P3) an end that came before its first instruction: it never runs
        and     #SF_KILL
        beq     :+
        jmp     prog_killed
:       lda     a:PR_STACK,x
        clc
        adc     a:PR_STKSZ,x
        dec     a
        tcs                            ; its stack's top
        phk
        lda     a:PR_FLAGS,x           ; ((2.17, oodos issue 264) a thread (thread.s's th_start): its RTL ends it
        and     #PF_THREAD             ;   alone, th_ret; A and X its argument, PR_ARGS)
        bne     ps_thr
        pea     .loword(prog_ret - 1)  ; its RTL ends it
        A8
        lda     a:PR_ENTRY + 2,x
        pha
        A16
        lda     a:PR_ENTRY,x
        dec     a
        pha                            ; its entry, for the RTL below
        A8
        lda     a:PR_DBR,x
        pha                            ; its data bank, for the PLB
        A16
        lda     a:PR_DP,x
        pha                            ; its direct page, for the PLD
        lda     a:PR_ID,x
        and     #$00FF
        pha                            ; A: its ID
        lda     a:PR_ARGS + 2,x
        and     #$00FF
        tay                            ; Y: its command line's bank
        lda     a:PR_ARGS,x
        tax                            ; X: its address
ps_go:  KUNLOCK                        ; (P1) the kernel lock dropped: the program's own code runs without it, and its
                                       ;   kernel stack is empty: its calls start at its top
        pla
        pld
        plb                            ; the kernel's variables are out of reach from here
        cli
        rtl
ps_thr: pea     .loword(th_ret - 1)
        A8
        lda     a:PR_ENTRY + 2,x
        pha
        A16
        lda     a:PR_ENTRY,x
        dec     a
        pha                            ; its entry
        A8
        lda     a:PR_DBR,x
        pha                            ; its program's data bank (th_start copied it)
        A16
        lda     a:PR_DP,x
        pha                            ; its own direct page, cleared
        lda     a:PR_ARGS,x
        pha                            ; A: its argument's low word
        lda     a:PR_ARGS + 2,x
        tax                            ; X: its high word
        bra     ps_go

; th_ret: (2.17, oodos issue 264) a thread returned by RTL from its entry (prog_start's @thr): A its exit code. It
; ends alone (thread.s's th_exit2), as TH_EXIT ends it. Any D and data bank.
th_ret:
        rep     #$30
        .a16
        .i16
        pea     OS_DP
        pld
        phk
        plb
        pha
        KLOCK                          ; (from its own code: the kernel lock taken again)
        pla
        ldx     K_PROG
        jml     th_exit2

; --- a program: ended -----------------------------------------------------------------------------------------------
; prog_guard: (P2) a stack's guard found changed at a switch (sched.s's k_runwait) or a call's return (os_ret): the
; program ends as a fault, E_FAULT and PW_FAULT, k_tkind FK_GUARD (hw/future/sched.md, section 8, item 5: no new
; value). A, X and Y 16 bits, the kernel's D and data bank, the lock held, any stack.
prog_guard:
        .a16
        .i16
        lda     #FK_GUARD
        sta     k_tkind
        lda     #E_FAULT
        ldy     #PW_FAULT
        jsr     k_cause
        jmp     prog_end

; k_cause: (2.17, oodos issue 264) the running program's end's cause (K_PROG's PR_EXIT A, PR_WHY Y's low byte),
; unless one is recorded already (TF_WHY: a thread's, which thread.s's th_cause put in its leader, or its end has
; begun): the first cause wins. A16 XY16. X K_PROG; A and Y changed.
k_cause:
        .a16
        .i16
        ldx     K_PROG
        pha
        lda     a:PR_TFLAGS,x
        and     #TF_WHY
        bne     @had
        pla
        sta     a:PR_EXIT,x
        tya
        A8
        sta     a:PR_WHY,x
        A16
        cpy     #PW_FAULT              ; ((review R266-2) a fault's kind and place in the record at once: prog_end
        bne     :+                     ;   takes them from there, after any sleep, and thread.s's th_cause copies a
        lda     k_tkind                ;   thread's into its leader)
        sta     a:PR_FKIND,x
        lda     k_tpc
        sta     a:PR_FPC,x
        A8
        lda     k_tpbr
        sta     a:PR_FPC + 2,x
        A16
:       rts
@had:   pla
        rts

; prog_ret: the program returned by RTL (to the address prog_start left on its stack). A its exit code, 16 bits by
; the convention; any D and data bank.
prog_ret:
        rep     #$30
        .a16
        .i16
        pea     OS_DP
        pld
        phk
        plb
        pha
        KLOCK                          ; (P1) from the program's own code: the kernel lock taken again
        pla
        ; (on into prog_exit)

; prog_exit: A the exit code. A, X and Y 16 bits, the kernel's D and data bank, any stack.
prog_exit:
        .a16
        .i16
        ldy     #PW_EXIT
        jsr     k_cause
        bra     prog_end

; prog_killed: (P3) the program's end that was pending (SF_KILL): Break's (SF_BRK) as prog_break, a kill's (PROC_KILL,
; PROC_KILLTREE) as Break without the Break's note (hw/future/sched.md, question 6 (a): E_BREAK and PW_BREAK, no new
; value). A, X and Y 16 bits, the kernel's D and data bank, the lock held, any stack.
prog_killed:
        .a16
        .i16
        ldx     K_PROG
        lda     a:PR_SFLAGS,x
        and     #SF_BRK
        bne     prog_break
        lda     #E_BREAK
        ldy     #PW_BREAK
        jsr     k_cause
        bra     prog_end

; prog_break: Break ends the program. Any widths, D, data bank and stack: from nmi_k (the program's own code), or
; from the kernel (a Break noted while a call ran).
prog_break:
        rep     #$30
        .a16
        .i16
        pea     OS_DP
        pld
        phk
        plb
        A8
        jsr     brk_note               ; (S8) its time, and whether it is a second within a second
        jsr     k_kflush               ; (S8) the keys typed ahead thrown away
        A16
        lda     #E_BREAK
        ldy     #PW_BREAK
        jsr     k_cause
        ; (on into prog_end)

; prog_end: the program is over: (P2) its own kernel stack from its top, its guards checked as it leaves (a changed
; one makes its end a fault, unless it was one already), its files closed, (S12a) then its devices (dev_end: each put
; back as it was before its open), and then everything its ID holds freed (S6's order: ofs_end first), the cache
; written, how it ended said if the kernel started it (a program run by another is its parent's to report), and (P2)
; its record a zombie (its PR_EXIT and PR_WHY kept, its kernel stack held: whoever collects it frees that), its
; parent woken, and the CPU given to another for good (sched.s's k_switch_away): its parent, waiting in k_runwait.
; (P3) sched.s's k_ended gives the console back if its tree had it, and its children to their nearest adopting
; ancestor (or OODOS's own process); a line is said only for a fault of a program the kernel is the parent of.
; A, X and Y 16 bits, the kernel's D and data bank, the lock held, any stack.
prog_end:
        .a16
        .i16
        lda     K_PROG                 ; (P6b) a sleep lock still held (the file lock, the console lock; P6c, a card's,
        cmp     fk_own                 ;   the FLOAD lock): every one is dropped before a call returns, and an end is
        beq     @slock                 ;   acted on only there, so the kernel's own bug: said and halted (FK_LOCK)
        ldx     #SL_SIZE * (K_TERMS - 1) ; ((2.13, oodos issues 95 and 158) each terminal's console lock)
:       cmp     cl_own,x
        beq     @slock
        dex
        dex
        dex
        dex
        bpl     :-
        .assert SL_SIZE = 4, error, "prog_end: a console lock's 4 bytes"
        cmp     vd_lk
        beq     @slock
        cmp     sn_lk
        beq     @slock
        cmp     ap_lk                  ; ((2.18, oodos issue 303) the OO-AP's)
        beq     @slock
        cmp     fl_own
        bne     :+
@slock: jsl     k_slockheld
:       sei
        ldx     K_PROG
        lda     a:PR_KSTK,x
        clc
        adc     #K_KSTK_SIZE - 1
        tcs                            ; (P2) its kernel stack, afresh
        cli                            ; (the program ran with interrupts on: prog_start)
        lda     a:PR_FLAGS,x           ; ((2.17, oodos issue 264) a thread's: its cause the program's, if it is the
        and     #PF_THREAD             ;   first; the thread ends (thread.s's th_endp), and its program after it)
        beq     :+
        jml     th_endp
:       A8
        lda     a:PR_TFLAGS,x          ; ((2.17) the end begun: a cause later than this one is not kept)
        ora     #TF_WHY
        sta     a:PR_TFLAGS,x
        lda     a:PR_NTHR,x            ; ((2.17) its threads ended and collected first (thread.s's th_lend), so its
        A16                            ;   memory is freed after the last one stops: the wiki's design, section 5)
        beq     :+
        jsl     th_lend
        ldx     K_PROG
:       jsr     k_guard                ; (P2) as it leaves: carry set if a guard changed (X kept)
        A8
        bcc     @kept
        lda     a:PR_WHY,x
        cmp     #PW_FAULT
        beq     @kept                  ; (a BRK's, a COP's or a guard's at a switch: as it was)
        lda     #PW_FAULT
        sta     a:PR_WHY,x
        A16
        lda     #E_FAULT
        sta     a:PR_EXIT,x
        lda     #FK_GUARD
        sta     k_tkind
        sta     a:PR_FKIND,x           ; ((review R266-2) in the record, as k_cause keeps one; its own, no thread's)
        lda     k_tpc
        sta     a:PR_FPC,x
        A8
        lda     k_tpbr
        sta     a:PR_FPC + 2,x
        stz     a:PR_FTHR,x
@kept:  lda     a:PR_WHY,x             ; ((2.17, review R266-2) a fault's kind and place from the record: k_cause's,
        cmp     #PW_FAULT              ;   or a thread's that thread.s's th_cause copied, since th_lend may have slept
        bne     :+                     ;   and another program's fault changed the globals meanwhile)
        lda     a:PR_FPC + 2,x
        sta     k_tpbr
        A16
        lda     a:PR_FKIND,x
        sta     k_tkind
        lda     a:PR_FPC,x
        sta     k_tpc
        A8
:       lda     k_tpbr                 ; (P5) a fault's kind and place, kept on its own stack: ofs_end and k_flush
        pha                            ;   may sleep (the file lock, the SD card), and another program's fault
        A16                            ;   meanwhile would change k_tkind, k_tpc and k_tpbr
        lda     k_tpc
        pha
        lda     k_tkind
        pha
        A8
        lda     a:PR_ID,x              ; (P5) its ID from its record each time, not a global kept across a sleep
        jsr     ofs_end                ; (S6) its files closed, the volumes synced into the cache
        txy                            ; (its redirected output's error, for its parent: PR_STDOUT's word, no stream now)
        ldx     K_PROG
        A16
        tya
        sta     a:PR_OUTERR,x
        A8
        ldx     K_PROG
        lda     a:PR_ID,x
        jsr     dev_end                ; (S12a) then its devices closed, each put back as it was before the open
        ldx     K_PROG
        lda     a:PR_ID,x
        jsr     k_owner_free
        jsr     k_flush                ; (S5) the cache's writes on the card
        ldx     K_PROG                 ; (2.14, oodos issue 174) ended by a break on COM1: COM1's keys typed ahead
        jsr     c1_kend                ;   thrown away
        bit     term_up                ; (2.14, oodos issue 159) COM1's far end's screen given back, if it had its cells
        bpl     :+
        ldx     #TC_END
        jsl     TERM_BASE + OFH_ENTRY + TE_C1
:
        A16                            ; (P5) the fault's again: no sleep from here to the switch away
        pla
        sta     k_tkind
        pla
        sta     k_tpc
        A8
        pla
        sta     k_tpbr
        ldx     K_PROG
        lda     a:PR_PARENT,x
        cmp     #OWN_KERNEL
        beq     :+
        jmp     @back                  ; (S7) run by a program: its PROC_RUN is told
:       lda     a:PR_WHY,x
        cmp     #PW_FAULT
        beq     :+
        jmp     @back                  ; (S8) the shell's exit or Break: run.s's sys_start acts on it, saying nothing;
                                       ;   (P3) an orphan's, the kernel's now: its code thrown away, unsaid
:       jsr     k_crlf
        ldx     #.loword(s_end_a)
        jsr     k_putf
        ldx     K_PROG
        lda     a:PR_ID,x
        jsr     dec8
        ldx     K_PROG                 ; ((2.17) its end a thread's: "(thread n)")
        lda     a:PR_FTHR,x
        beq     :+
        ldx     #.loword(s_end_t)
        jsr     k_putf
        ldx     K_PROG
        lda     a:PR_FTHR,x
        jsr     dec8
        lda     #')'
        jsr     k_putc
:       ldx     #.loword(s_end_b)
        jsr     k_putf
        ldx     K_PROG
        lda     a:PR_WHY,x
        cmp     #PW_BREAK
        bne     :+
        ldx     #.loword(s_by_break)
        jsr     k_putf
        bra     @code
:       cmp     #PW_FAULT
        bne     @code
        lda     k_tkind
        cmp     #FK_GUARD
        bne     :+
        ldx     #.loword(s_by_guard)   ; (P2)
        jsr     k_putf
        bra     @code
:       ldx     #.loword(s_by_brk)
        cmp     #FK_BRK
        beq     :+
        ldx     #.loword(s_by_cop)
:       jsr     k_putf
        lda     k_tpbr
        jsr     k_hex
        lda     #':'
        jsr     k_putc
        lda     k_tpc + 1
        jsr     k_hex
        lda     k_tpc
        jsr     k_hex
@code:  ldx     #.loword(s_code)
        jsr     k_putf
        ldx     K_PROG
        lda     a:PR_EXIT,x
        sta     k_num
        lda     a:PR_EXIT + 1,x
        sta     k_num + 1
        jsr     k_dec
        jsr     k_crlf
@back:  A16                            ; (P2) a zombie, its parent woken, the CPU given up for good
        ILOCK   sched                  ;   (the scheduler's lock: the next context's RTI ends it, never this IUNLOCK)
        ldx     K_PROG
        A8
        lda     #PS_ZOMBIE
        sta     a:PR_STATE,x
        A16
        jsr     k_ended                ; (P3) the console back, its children to their new parent, its parent woken
        lda     #TR_END
        sta     k_why
        KUNLOCK                        ; the kernel lock, for whoever runs next
        jmp     k_switch_away

; k_flush: the block layer's blk_flush (every unit's dirty sectors to the card, and the card's FLUSH), and if it
; failed, a line saying so with D1's code. A, X and Y changed.
k_flush:
        .a8
        .i16
        jsr     fk_take                ; (P5) the cache and the card under the file lock
        jsr     blk_flush
        jsr     fk_drop                ; (A, X and the carry kept)
        bcc     @ret
        jsr     k_oserr
        stx     k_num
        ldx     #.loword(s_flush)
        jsr     k_putf
        jsr     k_dec
        jsr     k_crlf
@ret:   rts

; dec8: A (8 bits) in decimal. X and Y kept.
dec8:
        .a8
        .i16
        sta     k_num
        stz     k_num + 1
        jmp     k_dec

; --- Break, BRK and COP ---------------------------------------------------------------------------------------------
; nmi_k: Break (NMI), from sysarea.s's stub: A, X and Y 16 bits, the interrupted A on the stack, then what the CPU
; pushed (P, the return address, the program bank); D and the data bank the interrupted code's. In a program's own
; code (bank 2 up, (oodos issue 251) but the kernel's own FARCODE bank, which mem_init holds whole) the program
; ends now; anywhere else (the kernel, its interrupt entries, its lock helpers) it is noted for later.
nmi_k:
        .a16
        .i16
        lda     f:K_BRKP               ; (S9) the time it came, for brk_note, so a Break acted on later is timed
        and     #$0080                 ; from its press: unless it is one noted already (P3: not yet given to the
        bne     @timed                 ; foreground by the dispatcher's exit, sched.s's k_brkgo)
        phx
        phy
        phb
        phk
        plb
        A8
        jsr     k_ms_read
        stx     k_brk_at
        sty     k_brk_at + 2
        A16
        plb
        ply
        plx
@timed: KHELD                          ; (P3) the kernel holds it (OOFS.BIN's C among it): later ((oodos issue 251)
        bne     @later                 ;   this CPU's kernel: another's hold is waited for at the KLOCK below)
        lda     6,s
        and     #$00FF
        cmp     #K_PROGBANK
        bcc     @later                 ; (the kernel's code, or the idle context's)
        cmp     #^k_lockwait           ; ((oodos issue 251, review RK1b-1) the kernel's FARCODE bank, its lock helpers
        beq     @later                 ;   among it, which run without the kernel lock: no program's code is there)
        lda     f:K_PROG
        beq     @later
        phx                            ; ((2.17, oodos issue 264, review RT-4) its program's: the leader, which k_fgv
        tax                            ;   holds, so Break in a worker's own code ends the program at once; (review
        lda     f:OS_BANK * $10000 + PR_SFLAGS,x ; R270-4) not if it, or its program, is ending already: that end,
        and     #SF_KILL               ;   and its first cause, left to finish, though interrupts off still end it)
        bne     @kd
        lda     f:OS_BANK * $10000 + PR_LEAD,x
        tax
        lda     f:OS_BANK * $10000 + PR_SFLAGS,x
        and     #SF_KILL
        bne     @kd
        txa
        bra     @kc
@kd:    lda     #0                     ; (never k_fgv's)
@kc:    plx
        cmp     f:k_fgv                ; ((2.13, oodos issue 158) the shown terminal's)
        beq     @now                   ; (P3) the foreground, in its own code
        lda     3,s                    ; (P3) another program, in its own code with interrupts off: nothing else can
        and     #$0004                 ;   run while it spins so, so Break ends it (hw/future/sched.md, section 11:
        beq     @later                 ;   "Break still ends it, so the user can always get the machine back")
@now:   phk
        plb
        KLOCK                          ; (P1) from the program's own code: the kernel lock taken again
        jmp     prog_break
@later: A8                             ; (P3) for the foreground, at the next interrupt's exit (sched.s's k_brkgo)
        lda     #$80
        sta     f:K_BRKP
        A16
        pla
        rti

; trap_k: BRK or COP, from sysarea.s's stubs: A, X and Y 16 bits, A the kind (FK_BRK, FK_COP), the interrupted A on
; the stack, then P, the return address and the program bank. A program's ends it (exit code E_FAULT); the kernel's
; own is a fault, reported and halted, as S2 did (boot.s's fault).
trap_k:
        .a16
        .i16
        tax
        KHELD                          ; (P5) the kernel lock held ((oodos issue 251) by this CPU): the kernel's own
        bne     @halt                  ;   fault, OOFS.BIN's C among it (not ofs_busy, which another's file call asleep
                                       ;   in the C leaves set)
        lda     6,s
        and     #$00FF
        cmp     #K_PROGBANK
        bcc     @halt
        cmp     #^k_lockwait           ; ((oodos issue 251, review RK1b-1) the kernel's FARCODE bank: its code, not a
        beq     @halt                  ;   program's)
        lda     f:K_PROG
        beq     @halt
        pea     OS_DP
        pld
        phk
        plb
        KLOCK                          ; (P1) from the program's own code: the kernel lock taken again
        txa
        sta     k_tkind
        lda     4,s
        sec
        sbc     #2                     ; the instruction itself, before its signature byte
        sta     k_tpc
        A8
        lda     6,s
        sta     k_tpbr
        A16
        lda     #E_FAULT
        ldy     #PW_FAULT
        jsr     k_cause
        jmp     prog_end
@halt:  pla                            ; the stack as the CPU left it, for fault
        txa
        jmp     fault

; brk_idle: from the kernel's console (sys_start's, terminal 0 without a shell), k_brk set and no program has its console. The keys typed ahead
; thrown away; the first Break said; a second within BREAK_MS leaves to the ROM's monitor (k_leave). A, X and Y
; changed.
brk_idle:
        .a8
        .i16
        stz     k_brk
        jsr     k_kflush
        jsr     brk_note
        bit     k_brk2
        bpl     :+
        ldx     #.loword(s_brk_mon)
        jmp     k_leave                ; (back only with a ROM older than BIOS 0.8, having said so)
:       ldx     #.loword(s_brk_one)
        jmp     k_putf

; brk_note: (S8) a Break, its time noted (k_brk_t): k_brk2's bit 7 set if the last one came within BREAK_MS, and the
; pair spent (the next Break is a first again); else clear. The time is the one nmi_k read as the Break came (S9),
; so a Break the kernel acted on later (during a load) is timed from its press. A, X and Y changed.
brk_note:
        .a8
        .i16
        ldx     k_brk_at               ; X, Y: when it came
        ldy     k_brk_at + 2
        stz     k_brk2
        lda     k_brk_on
        beq     @first
        A16
        txa
        sec
        sbc     k_brk_t
        sta     k_tmp
        tya
        sbc     k_brk_t + 2
        bne     @first16
        lda     k_tmp
        cmp     #BREAK_MS
        bcs     @first16
        A8
        lda     #$80
        sta     k_brk2
        stz     k_brk_on
        rts
@first16:
        A8
@first: stx     k_brk_t
        sty     k_brk_t + 2
        lda     #1
        sta     k_brk_on
        rts

; k_leave: (S8) OODOS left for the ROM's monitor (BIOS_MONITOR), which BIOS 0.8 made safe after a take-over (oo-2's
; hw/bios.md, "Leaving to the ROM"): the volumes synced and the cache written to the card first, then the line at X
; ((2.14) in FARRO's bank, as k_putf takes it) said and COM1 emptied. Never back, but with a ROM older than BIOS 0.8,
; which can't be left safely: then OODOS stays and says so, and k_leave returns. A, X and Y changed.
k_leave:
        .a8
        .i16
        lda     kr_hdr + RB_ROMMAJ
        bne     @new
        lda     kr_hdr + RB_ROMMIN
        cmp     #8
        bcs     @new
        ldx     #.loword(s_brk_old)
        jmp     k_putf
@new:   phx
        jsr     fk_take                ; (P5) the file lock taken, and never dropped: no file call starts after this
        lda     ofs_up                 ; (S6) every volume's changes into the cache
        beq     :+
        A16
        lda     #FSK_SYNC
        sta     oc_fn
        jsr     fs_h
        tax                            ; (a redirected output's bytes that couldn't be written: said)
        jsr     k_outerr
        A8
:       jsr     k_flush                ; (S5) the cache's writes on the card, before the ROM has the machine
        lda     #1
        sta     c_leave                ; (P6b) the polled way from here: COM1's ring sent first (console.s)
        plx
        jsr     k_putf
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_TEMT
        beq     :-                     ; said, before the ROM sets COM1 up again
        sei
        lda     #IPQ_MON               ; (oodos issue 252) by CPU 0, CPU 1 stopped first (smp.s's k_romgo)
        jml     k_romgo

; k_reboot: (build 9) OODOS ended and the machine started again by the ROM's BIOS_COLD, which is safe after a
; take-over (oo-2's hw/bios.md, "Leaving to the ROM": it copies the system area afresh, then boots, the card's
; BOOT.BIN again). First, with OOFS.BIN up, every program's files closed and the volumes synced (ofs_end, for each
; process record taken), then each volume unmounted (FS_VOLINFO's first, then FS_UNMOUNT by its name; one that won't
; unmount stays, synced, and the next is tried), its unit released; then the cache's writes on the card (k_flush),
; the line said and COM1 emptied. Never back. Any widths; A, X and Y changed.
k_reboot:
        sep     #$20
        rep     #$10
        .a8
        .i16
        jsr     fk_take                ; (P5) the file lock taken, and never dropped: no file call starts after this,
        lda     ofs_up                 ;   and the globals below (rb_) are this caller's alone
        bne     :+
        jmp     @flush
:       ldx     #.loword(k_procs) + PR_SIZE
@close: stx     rb_rec
        lda     a:PR_STATE,x
        beq     :+                     ; (PS_FREE)
        lda     a:PR_FLAGS,x           ; ((2.17) a thread: its program's files are its leader's)
        and     #PF_THREAD
        bne     :+
        lda     a:PR_ID,x
        jsr     ofs_end                ; its handles closed, every volume synced
        jsr     k_outerr
:       A16
        lda     rb_rec
        clc
        adc     #PR_SIZE
        tax
        A8
        cpx     #.loword(k_procs) + K_PROCS * PR_SIZE
        bcc     @close
        A16
        stz     rb_idx
@vol:   lda     #VIB_SIZE
        sta     rb_vib + VIB_LEN
        lda     rb_idx
        sta     rb_vib + VIB_INDEX
        lda     #FS_VOLINFO
        sta     oc_fn
        lda     #.loword(rb_vib)
        ldy     #^rb_vib
        jsr     fs_h
        bcs     @done                  ; no more volumes past rb_idx
        lda     #FS_UNMOUNT
        sta     oc_fn
        lda     #.loword(rb_vib + VIB_NAME)
        ldy     #^rb_vib
        jsr     fs_h
        bcc     @vol                   ; gone: the next is at the same index now
        inc     rb_idx                 ; stays (synced): past it
        bra     @vol
@done:  A8
@flush: jsr     k_flush                ; (S5) the cache's writes on the card, before the ROM has the machine
        lda     #1
        sta     c_leave                ; (P6b) the polled way from here: COM1's ring sent first (console.s)
        ldx     #.loword(s_cold)
        jsr     k_putf
:       lda     f:COM1 + UART_LSR
        and     #UART_LSR_TEMT
        beq     :-                     ; said, before the ROM sets COM1 up again
        sei
        lda     #IPQ_COLD              ; (oodos issue 252) by CPU 0, CPU 1 stopped first (smp.s's k_romgo)
        jml     k_romgo

        .segment "FARRO"                ; (2.14, oodos issue 171) bank 2's (kernel.cfg)
s_end_a:        .byte   "OODOS: program ", 0
s_end_b:        .byte   " ended", 0
s_end_t:        .byte   " (thread ", 0          ; (2.17)
s_by_break:     .byte   " by Break", 0
s_by_brk:       .byte   " by BRK at ", 0
s_by_cop:       .byte   " by COP at ", 0
s_by_guard:     .byte   " by a stack overrun (its guard changed)", 0
s_code:         .byte   ", exit code ", 0
s_brk_one:      .byte   $0D, $0A, "OODOS: Break (another within a second: the ROM's monitor)", $0D, $0A, 0
s_brk_mon:      .byte   $0D, $0A, "OODOS: Break twice: to the ROM's monitor", $0D, $0A, 0
s_flush:        .byte   "OODOS: the sector cache couldn't be written to the card: error ", 0
s_mon:          .byte   $0D, $0A, "OODOS: to the ROM's monitor", $0D, $0A, 0
s_cold:         .byte   $0D, $0A, "OODOS: to the ROM's cold boot", $0D, $0A, 0
s_brk_old:      .byte   $0D, $0A, "OODOS: Break (the ROM is older than BIOS 0.8: no way to its monitor)", $0D, $0A, 0
