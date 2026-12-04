; kernel.inc: what OODOS 2.x's kernel files share (stages S2, the boot: hw/future/s2-boot.md; S3, interrupts, time
; and memory: hw/future/s3-irq-mem.md; S4, the system call and the console: hw/future/s4-oscall.md).
;
; The kernel is BOOT.BIN: the ROM loads it at $010000 and calls it there (oo-2's hw/bios.md, "The OS boot"). It
; stays in bank $01, where it was loaded, and runs with the data bank $01, so its own code and data are reached by
; absolute addresses; everything else (bank 0, the I/O, the boot record) by long addresses or long pointers.
;
; Conventions: native mode always; A 8 bits and X and Y 16 bits (M set, X clear: "A8 XY16"), so an index or a
; string's address fits X or Y, unless a routine says it changes them, and back so before it returns; D = OS_DP once
; the kernel has taken the machine (before that, while it reads the boot record, D = 0, the ROM's choice); the data
; bank OS_BANK. A string is 0-ended. Names the ROM's bios.inc already has (A16, AXY8 and the
; rest of its width macros, and the boot record's RB_ and RC_ names) are taken from it; the kernel's own are OS_ and
; K_, so they never meet the BIOS's.

        .p816
        .smart  off

        .include "bios.inc"            ; oo2/: backplane.inc, then the ROM's names (the record's, the macros)
        .include "os.inc"              ; oodos2/include: the system call's names (S4), what programs use

; --- the version (D12): 2.0's development series, with a build number ---------------------------------------------
.define OS_TITLE "OODOS 2.0-dev"
OS_BUILD        = 3                    ; raised by each merged change to the kernel's image (S2: 1; S3: 2; S4: 3)
OS_MAJOR        = 2                    ; OS_VERSION's (D1): 2.0, a development build (OSVF_DEV)
OS_MINOR        = 0

; --- where things are ---------------------------------------------------------------------------------------------
OS_BANK         = $01                  ; the kernel's bank: BOOT.BIN's, where the ROM loaded it
OS_IMAGE        = $010004              ; the system area's image inside BOOT.BIN, after its first JML (kernel.cfg)

; Bank 0's system area, $00F800-$00FFFF (D3), as S2 lays it out (kernel.cfg holds each part to its room):
                                       ; $F800-$F8FF: OS_CALL (D1, os.inc), a JML to oscall.s's os_entry
OS_DP           = $F900                ; $F900-$F9FF: the kernel's direct page
OS_SYSCODE      = $00FA00              ; $FA00-$FBFF: the interrupt entries (code that must be in bank 0)
OS_ISTACK_TOP   = $FF7F                ; $FC00-$FF7F: the interrupt stack, from its top down
OS_IVT          = $FF80                ; $FF80-$FFBF: the IRQ vector table at IVBASE, 16 JMLs
OS_COUNTERS     = $00FFC0              ; $FFC0-$FFDF: the kernel's bank 0 words: counters, the mirror, a pointer
                                       ; $FFE0-$FFFF: the vectors

; The bank 0 pool, $0000-$F7FF (D3): mem.s's bank 0 allocator shares it out, a page at a time. The kernel's stack is
; the pool's too, held at its S2 place from the start (mem_init), so it is never handed out:
OS_KSTACK_TOP   = $F7FF                ; $F000-$F7FF: the kernel's stack, in the boot record's room once it is read
OS_KSTACK       = $F000
OS_KSTACK_SIZE  = $0800
; Once mem_init has run, the kernel moves to a deeper stack, OS_KSTACK_PAGES of the pool owned by OWN_KERNEL (S3's
; P8, S4): room for the kernel's C to come (D2: up to 256 bytes a function). The 2 KB above stays the boot's.
OS_KSTACK_PAGES = 32

; --- interrupts (irq.s, sysarea.s's dispatcher: D5) ----------------------------------------------------------------
; A handler's entry in k_irqh (bank 1), one for each ID 0-14, IH_SIZE bytes; irq_register's record is its first
; IH_REC bytes, the same layout.
IH_CODE         = 0                    ; 3: the handler, a 24-bit address, called by JSL, returning by RTL; +3 is 0
IH_DP           = 4                    ; 2: the direct page it runs with
IH_DBR          = 6                    ; 1: the data bank it runs with
IH_FLAGS        = 7                    ; 1: IHF_ bits (the kernel's: not in the record)
IH_SIZE         = 8
IH_REC          = 7
IHF_CLAIMED     = $80                  ; a driver's handler is registered (else the kernel's irq_unclaimed)
K_IRQ_IDS       = 15                   ; IDs 0-14 have handlers; 15 is the spurious entry's

; --- time (time.s) -----------------------------------------------------------------------------------------------
OS_TICK_MS      = 10                   ; the tick interrupt every 10 ms (TBDIV); the mirror every millisecond

; --- memory (mem.s: D3) ------------------------------------------------------------------------------------------
; Owners: a byte. 0 is no one (free); OWN_KERNEL the kernel's own allocations; 2-254 a process's ID (proc.s);
; OWN_FIXED the kernel's fixed regions, which no call frees.
OWN_KERNEL      = 1
OWN_FIXED       = $FF
; mem_alloc's flags (Y), kept with the run:
MF_NOCROSS      = $01                  ; the run stays within one 64 KB bank (256 pages at most)
MF_BANK         = $02                  ; the run starts on a bank boundary
; The bank 0 pool's pages: $0000-$F7FF, the system area above it.
B0_PAGES        = $F8
; The page allocator's runs: a table sorted by start, RUN_SIZE bytes a run.
RUN_START       = 0                    ; 2: the first page (its address / 256)
RUN_COUNT       = 2                    ; 2: pages
RUN_OWNER       = 4                    ; 1: the owner
RUN_FLAGS       = 5                    ; 1: the MF_ flags it was allocated with
RUN_SIZE        = 8                    ; (+6-7 reserved, 0)
K_RUNS          = 512                  ; the table's room: 4 KB
K_PAGES_MAX     = $F000                ; the CPU's RAM is $000000-$EFFFFF at most: 15 MB of pages

; The kernel's errors (carry set, the code in A). S4 maps them into D1's one 16-bit set.
K_E_BADARG      = 1                    ; an argument out of range (an owner of 0 or OWN_FIXED, 0 pages, an ID)
K_E_NOMEM       = 2                    ; no free run large enough
K_E_NOTFOUND    = 3                    ; no run starts there, or it isn't that owner's
K_E_FULL        = 4                    ; the run table is full
K_E_BUSY        = 5                    ; the interrupt ID already has a handler

; --- the process record (proc.s: D1, D3, D8) -----------------------------------------------------------------------
; One a process, PR_SIZE bytes, in k_procs; k_cur is the running one's. A record grows only at its end (PR_LEN).
PR_LEN          = 0                    ; 2: the record's length, PR_SIZE
PR_ID           = 2                    ; 1: its owner ID: what its memory (and, later, its handles) is tagged with
PR_STATE        = 3                    ; 1: PS_ values
PR_PARENT       = 4                    ; 1: the parent's ID, 0 for none
PR_FLAGS        = 5                    ; 1: PF_ bits
PR_STACK        = 6                    ; 2: its bank 0 stack's lowest address
PR_STKSZ        = 8                    ; 2: the stack's size in bytes
PR_DP           = 10                   ; 2: its direct page
PR_SAVES        = 12                   ; 2: its S, kept while OODOS runs for it (D1's entry, S4)
PR_SAVED        = 14                   ; 2: its D, kept likewise
PR_SAVEB        = 16                   ; 1: its data bank, kept likewise; +17 reserved, 0
PR_EXIT         = 18                   ; 2: its exit code, once it has ended
PR_ENTRY        = 20                   ; 3: where it started (S7's loader); +23 reserved, 0
PR_VOLUME       = 24                   ; 2: its current volume (S6: a volume's handle; 0 none yet)
PR_FOLDER       = 26                   ; 4: its current folder (S6: the folder's node; 0 the volume's root)
PR_NAME         = 30                   ; 16: its name, ASCII, 0-padded
PR_SIZE         = 46
PS_FREE         = 0
PS_RUNNING      = 1
PF_KERNEL       = $01                  ; the kernel's own record
K_PROCS         = 4                    ; the table's records: the kernel's and room for D8's (b) later

; --- the ROM's entries the kernel calls while the ROM is still in charge (hw/bios.md, "The jump table") ----------
ROM_PUTC        = $FF0008              ; A to the ROM's console (COM1 and the screen); A, X, Y 8 bits
ROM_PUTHEX      = $FF0014              ; A as two hex digits
ROM_MONITOR     = $FF0004              ; BIOS_MONITOR: the monitor, afresh (BIOS 0.8: safe after a take-over)

; --- the record as the kernel keeps it -----------------------------------------------------------------------------
K_RECVER        = 1                    ; the oldest boot record version the kernel reads (bios.inc's RB_VERSION)
K_CARDS_MAX     = 15                   ; card table entries: modules 0-$E

; --- fault kinds, for the fault report (sysarea.s's stubs to boot.s's fault) ---------------------------------------
FK_BRK          = 0
FK_COP          = 1
FK_ABORT        = 2
FK_NMI          = 3
FK_STUCK        = 4                    ; an IRQ with no driver whose card the kernel couldn't silence (irq.s)
FK_EMU          = 5                    ; any vector of emulation mode's: the kernel never runs there

; --- a register bit backplane.inc doesn't name -------------------------------------------------------------------
UART_LSR_TEMT   = $40                  ; LSR: the transmitter empty, its last bit sent

; --- widths the BIOS's macros don't name -------------------------------------------------------------------------
.macro XY16
        rep     #$10
        .i16
.endmacro
.macro XY8
        sep     #$10
        .i8
.endmacro

; --- what the files share ----------------------------------------------------------------------------------------
.global k_putc, k_puts, k_crlf, k_hex, k_dec, k_dec32, k_halt, k_ms_start, k_ms_late, k_ms_read
.global con_init, vid_init
.global fault, fault_stuck
.global kr_hdr, kr_cards, kr_n
.globalzp kp_str, k_tmp, k_t0, k_num, k_n32
.global k_spurious, k_ms, k_ticks, k_ijmp
.global irq_init, irq_register, irq_remove, irq_unclaimed, k_silence, k_quiet, irq_report
.global k_irqh, k_idp, k_unclaimed, k_unc_total, k_unc_new
.global time_init, t_flags, k_tick_late
.global mem_init, mem_alloc, mem_free, mem_free_owner, mem_avail
.global b0_alloc, b0_free, b0_free_owner, b0_avail, k_owner_free
.global m_pages, m_used, m_n, m_runs, b0_own, b0_len, b0_used
.global proc_init, k_procs, k_cur, k_kstk, k_kstksz
.global os_entry, os_ret, prog_run, brk_idle, nmi_k, trap_k, k_oserr, k_brk, k_prog, k_ksp
