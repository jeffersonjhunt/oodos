; kernel.inc: what OODOS 2.x's kernel files share (stages S2, the boot: hw/future/s2-boot.md; S3, interrupts, time
; and memory: hw/future/s3-irq-mem.md; S4, the system call and the console: hw/future/s4-oscall.md; S7, the loader:
; hw/future/s7-loader.md; S12b, the video card: hw/future/s12b-video.md; S12c, the sound card:
; hw/future/s12c-sound.md; S12e, the cards loaded from files and the sound card's events:
; hw/future/s12e-loads-events.md; S12f, the memory group: hw/future/s12f-memory.md).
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

        .include "bios.inc"            ; oo2/: backplane.inc, then the ROM's names (the record's, the macros:
                                       ;   CARD_AT_LEAST, a card's revision or later, from BIOS 0.11's)
        .include "os.inc"              ; oodos2/include: the system call's names (S4), what programs use

; --- the version (D12): 2.19 beta, the next release while it is made, with a build number --------------------------
.define OS_TITLE "OODOS 2.19"
OS_BUILD        = 120                  ; raised by each merged change to the kernel's image (S2: 1; S3: 2; S4: 3; S5: 4; S6 and the keyboard: 5; the clock: 6; S7: 7; S8: 8; S8's follow-up, REBOOT: 9; S9, CP/M: 10; S12a, the devices: 11; S12b, video: 12; S12c, sound: 13; S12e, loads from files and the sound card's events: 14; S12f, the memory group: 15; 2.0, the release: 16; the input group's Caps Lock, interface 3: 17; 2.1, the release: 18, built on the USB card's revision 3 and withdrawn before release; 2.1 reshaped, the release: 19; the shell's Tab, the shell 4: 20; 2.2, the release: 21; the scheduler's P1, the kernel lock and the per-CPU record: 22; P2, the kernel stacks and the switch: 23; P3, preemption and the process calls: 24; DS1, OOFS.BIN's header 4 and its data bank: 25; DS2, OOFS.BIN by oocc and the file stack's guard: 26; DS2b, oocc 6be65386 and its freestanding library: 27; P5, the file lock and the SD card's waits by interrupts: 28; DS3, the shell and the C programs by oocc: 29; P6a, the kernel's data in bank 2: 30; P6b, the console and serial asleep: 31; DS2c, oocc abff4c2a: 32; P6c, the cards' locks and waits asleep: 33; DS2d, oocc 225b0ca4: 34; P6d, PROC_HOLD: 35; P8, redirection: 36; INO_TAKE's foreground and the serial card's handler: 37; redirected output buffered: 38; 2.3, the release: 39; programs loaded faster: 40; 2.3.1, the release: 41; a job that needs the keyboard or the screen parked until FG: 42; 2.4, the release: 43; 2.5, the release: 44; 2.5.1, the release: 45; 2.6, the release: 46; 2.6.1, the release: 47; 2.7 beta, its first card: 48; 2.7, the release: 49; 2.8 beta, its first card: 50; 2.8 beta, card for the owner's try: 51; 2.8 beta, card for the owner's try: 52; 2.8 beta, card for the owner's try: 53; 2.8 beta, card for the owner's try: 54; 2.8 beta, card for the owner's try: 55; 2.8, the release: 56; 2.9 beta, its first card: 57; the font manager, group $05: 58; 2.9 beta, card for the owner's try: 59; 2.9 beta, card for the owner's try after the fixes: 60; 2.9, the release: 61; 2.10 beta, its first card: 62; the console's scrollback: 63; the scrollback's wheel: 64; 2.10 beta, card for the owner's try: 65; 2.10, the release: 66; 2.11 beta, its first card: 67; 2.11 beta, card for the owner's try: 68; 2.11, the release: 69; 2.12 beta, its first card: 70; 2.12 beta, card for the owner's try: 71; 2.12, the release: 72; 2.13 beta, its first card: 73; COM1 without the second screen: 74; 256 sound objects: 75; the card's cursor and pointer: 76; more than one terminal, COM1 its own: 77; virtual terminals on the main screen: 78; 2.13 beta, card for the owner's try: 79; 2.13, the release: 80; the kernel's fixed data out of bank 1: 81; (82 the debug channel's, oodos issue 169) full-screen programs on COM1: 83; the OO-AP's group $15, oodos issue 13: 84; the debug channel, group $06, oodos issue 169: 85; a serial break on COM1 is Break, oodos issue 174: 86; sixel images, oodos issue 96: 87; 2.14 beta, its first card: 88; the debug lines' program names and the setting marker, oodos issue 182: 89; 2.14 beta, card for the owner's try: 90; 2.14 beta, the card with a sample picture: 91; VSF_BANK and bitmap 256's WIDE known, oodos issue 192: 92; sixel repeats drawn at once, oodos issue 195: 93; the CPUs counted and said, and Startup's first run for COM1's shell, oodos issue 186: 94; 2.14 beta, the card for the owner's try with the week's work: 95; COM1's far end told the program's name as its title, oodos issue 189: 96; VID_WRITE and VID_READ, rectangles by DMA, oodos issue 198: 97; sixel HLS colours as colours, oodos issue 181: 98; VIEW and the oocc pin's raise, oodos issue 179: 99; a program's path and its environment, oodos issue 40: 100; 2.14, the release: 101; 2.15 beta, its first card: 102; the oocc pin with argv[0], and EDIT's bundle by it, oodos issue 213: 103; 2.15 beta, card for the owner's try: 104; 2.14.1, the release from maint/2.14, oodos issue 246: 105; a sixel picture after a full-screen program, oodos issue 246: 106; the kernel ready for two CPUs, oodos issue 251: 107; CPU 1 running processes, oodos issue 252: 108; new and woken processes to the less loaded CPU, oodos issue 260: 109; TM_SLEEP's last tick without the kernel lock, oodos issue 265: 110; 2.16, the release: 111; 2.17 beta, its first card: 112; threads T1: 113; threads T2, Break, CPU 1 and the foreground: 114; threads T3, TH_WAIT, TH_WAKE and the locks: 115; 2.17, the release: 116; 2.18 beta, its first card: 117; 2.18 beta, card for oocc's OO-AP wrappers: 118; 2.18, the release: 119; 2.19 beta, its first card: 120)
OS_MAJOR        = 2                    ; OS_VERSION's (D1): 2.19, its beta (a byte each: A $0213, not $0219)
OS_MINOR        = 19
OS_PATCH        = 0                    ; OSV_PATCH (2.3.1: 1; 2.5.1: 1; 2.6.1: 1; 2.14.1: 1)
OS_DEV          = 1                    ; 1: a pre-release, "beta" (the owner, 2026-12-11; oocs docs/releases.md): the
                                       ;   banner says "OODOS 2.19 beta build 120" and OS_VERSION sets OSVF_DEV. 0 in a
                                       ;   release, which drops "beta" and clears the flag: preparing one sets this to 0
                                       ;   (2.7, the release: 0, build 49; 2.8, the release: 0, build 56; 2.9, the release: 0, build 61; 2.10, the release: 0, build 66; 2.11, the release: 0, build 69; 2.12, the release: 0, build 72; 2.13, the release: 0, build 80; 2.14, the release: 0, build 101; 2.16, the release: 0, build 111; 2.17, the release: 0, build 116; 2.18, the release: 0, build 119)

; --- where things are ---------------------------------------------------------------------------------------------
OS_BANK         = $01                  ; the kernel's bank: BOOT.BIN's, where the ROM loaded it
OS_IMAGE        = $010004              ; the system area's image inside BOOT.BIN, after its first JML (kernel.cfg)
OS_FBANK        = $02                  ; (P6a: hw/future/p6.md, section 1) the kernel's second bank, for data only: FARBSS
                                       ;   (kernel.cfg), reached by long addressing; held whole by mem_init, no code in it
K_FARRO         = OS_FBANK << 16       ; (2.14, oodos issue 171) FARRO's bank's first byte: a read by X of a FARRO
                                       ;   address handed on by its low word, `lda f:K_FARRO,x` (console.s's k_putf)
K_FIXED_END     = $0300                ; (P6a) the fixed runs mem_init holds end at this page: banks 0, 1 and 2

; (P6a) FARBSS declared far here, in every module that includes this file, so a module's own `.segment "FARBSS"`
; is far whether or not it says so: a buffer there is always reached by the long forms, never silently by an
; absolute address in the data bank (ld65 doesn't range-check that: a module that alone left out `far` linked
; cleanly before this, reading and writing bank 1). Then back to CODE, where every module begins.
; (2.14, oodos issue 171) FARRO the same: the kernel's read-only data in bank 2 (kernel.cfg; boot.s's start copies it
; there), its messages and tables. A use before the label's line needs `f:` (else ca65 stops on its range), and an
; instruction with no long form (a ,Y read) is refused. A string or table handed on by its address (`#.loword`, a
; `.word` of addresses) gets no such check: its reader takes the bank as well, as k_putf does. RODATA stays in bank 1
; for what must be there (kernel.cfg).
        .segment "FARBSS": far
        .segment "FARRO": far
        .code

; Bank 0's system area, $00F800-$00FFFF (D3), as S2 lays it out (kernel.cfg holds each part to its room):
                                       ; $F800-$F8FF: OS_CALL (D1, os.inc), a JML to oscall.s's os_entry
OS_DP           = $F900                ; $F900-$F9FF: the kernel's direct page
OS_SYSCODE      = $00FA00              ; $FA00-$FBBF: the interrupt entries (code that must be in bank 0)
OS_ILK          = $00FBC0              ; $FBC0-$FBFF: (oodos issue 251) the interrupt-safe locks' words (ILOCK, below)
OS_ISTACK_TOP   = $FF7F                ; $FC00-$FF7F: the interrupt stack, from its top down
OS_IVT          = $FF80                ; $FF80-$FFBF: the IRQ vector table at IVBASE, 16 JMLs
OS_COUNTERS     = $00FFC0              ; $FFC0-$FFDF: the kernel's bank 0 words: counters, the mirror, a pointer
                                       ; $FFE0-$FFFF: the vectors

; The bank 0 pool, $0000-$F7FF (D3): mem.s's bank 0 allocator shares it out, a page at a time. The boot's stack is
; the pool's too, held at its S2 place from the start (mem_init), so it is never handed out; (P2) once the boot is
; done it is CPU 0's idle stack (sched.s's k_idle):
OS_KSTACK_TOP   = $F7FF                ; $F000-$F7FF: the boot's stack, in the boot record's room once it is read
OS_KSTACK       = $F000
OS_KSTACK_SIZE  = $0800
; (S3's P8, S4; P2) the file stack: OS_KSTACK_PAGES of the pool owned by OWN_KERNEL, the kernel's 8 KB stack until P2.
; OOFS.BIN's C runs on it (fs.s's ofs_enter moves there), so its deep frames never land on a one-page kernel stack.
; One is enough: one caller at a time is in the C (the kernel lock now, P5's file lock later). (OODOS 2.6, the owner,
; 2026-12-10) 2 KB, 8 pages, from 8 KB: its deepest use across every oo2 suite was 843 bytes, and its guard word (boot.s,
; fs.s's ofs_enter) halts the kernel if the C ever runs over it. 24 pages of the pool freed for programs
; (hw/future/sched.md, section 8).
OS_KSTACK_PAGES = 8
; (P2) each process's kernel stack: K_KSTK_PAGES of the pool, OWN_KERNEL's but private, taken with its record
; (run.s's run_load; proc_init for the kernel's own) and freed by whoever collects it (sched.s's k_collect), never by
; itself. A call of the process's runs on it from its empty top, and a wait leaves its frame there. (P3) One page, at
; the owner's word (2026-12-06): P2 measured 34 bytes at the deepest across every oo2 suite, OOFS.BIN's C being on
; the file stack (hw/future/sched.md, section 8, option 4).
K_KSTK_PAGES    = 1
K_KSTK_SIZE     = K_KSTK_PAGES * $100
; (P2, hw/future/sched.md's question 18) the guard word, written by the loader in the lowest two bytes of each
; program's stack and each kernel stack, checked at each switch and when a process leaves (sched.s's k_guard): a
; changed word ends the process as a fault (PW_FAULT, E_FAULT; for the kernel's own, FK_GUARD, said and halted).
K_GUARD         = $A55A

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

; --- the console's input (kbd.s: S4's P9, hw/future/s-usbkbd.md) ---------------------------------------------------
KQ_SIZE         = 128                  ; a key queue's room: (2.13, oodos issue 95) one queue a terminal, in FARBSS
; (2.13, oodos issue 95; the plan: the oocs wiki's "oodos-terminals", T4) The terminals: K_VTS on the main screen
; (terminal 0 the console), then COM1's, T_COM1, the last. Each has a foreground (sched.s's k_fg), a console lock
; (cl_own on: SL_SIZE bytes a terminal, its WQ_ tag cw_lk's), a key queue (kbd.s's kq_head, kq_tail and kq_buf) and a
; shell (run.s's tr_sh). A process's terminal is its PR_TERM. (2.13, oodos issue 158; the plan's T4b) The main screen's
; terminals are virtual terminals, shown one at a time (console.s's vt_show) and switched by Ctrl+Alt+F1 to F4 (kbd.s);
; terminal 0 is always open, the others (1 to K_VTS - 1) open when first shown and close when their shell ends.
K_VTS           = 4                    ; the main screen's terminals
K_H_VT          = $1000                ; (2.13, oodos issue 158) terminal n's handles on the video card: terminal 0's
                                       ;   (K_H_TEXT, K_H_TEXT2, K_H_ALT, K_H_ALT2, K_H_HIST, K_H_PUSER) + n x K_H_VT,
                                       ;   past the programs' surfaces ($0100-$011F) and the fonts ($0200-$027F)
T_COM1          = K_VTS                ; COM1's
K_TERMS         = K_VTS + 1
C1_COLS         = 80                   ; COM1's size as CON_SIZE gives it: its terminal's is unknown, a VT220's taken
C1_ROWS         = 24                   ;   ((2.14, oodos issue 159) until the far end is asked: termc1.s)
C1_MAXC         = 200                  ; (2.14) the most columns and rows COM1's terminal is taken to have (an answer
C1_MAXR         = 100                  ;   held to them): D-Flat's most
KB_COM1         = $80                  ; kbd.s's kb_have, kb_on: COM1 (P6b: kb_on's bit says the serial card's handler,
KB_USB          = $40                  ;   ID 6, is registered: COM1's and COM2's rings are served); the USB keyboard
; (P6b: hw/future/p6.md, section 2) the serial transmit rings, in FARBSS, each a power of 2, its head and tail words
; counting up (console.s's c1_head and c1_tail, serial.s's so_th and so_tt):
C1_RING         = 512                  ; COM1's, the console's
C1_FG           = 128                  ;   its last C1_FG bytes the foreground's: a background line waits for room without them
CW_LINE         = 256                  ; a console line's characters at most (to and including its LF): kept whole
CF_PIECE        = 4096                 ; (P8) a console write to a file: its characters at most in one FS_WRITE
SO_RING         = 256                  ; COM2's (SIO_WRITE)
DR_RING         = 2048                 ; (2.14, oodos issue 169) the debug ring (console.s's dr_rb): DBG_WRITE's lines for
                                       ;   COM1 or a file, each its length byte then its bytes, put whole by TERM.BIN
DS_MAX          = 16                   ; (2.14, oodos issue 182) DEBUG's setting marker's bytes at most (console.s's ds_b)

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
MF_PROG         = $04                  ; (S12f) the memory group's (MEM_ALLOC): only such a run is MEM_FREE's to free
MF_SHARED       = $08                  ; (P2) shared, not one process's alone: mem_alloc sets it for the kernel's
                                       ;   (OWN_KERNEL), or when asked (hw/future/sched.md, section 8)
MF_HELD         = $10                  ; (2.18, oodos issue 303) freed while a DMA transfer names it (mem_pin): held
                                       ;   back, no one's to use or free again, until the transfer ends (mem_unpin)
; (2.18, oodos issue 303) mem_pin's slots, one a DMA channel that moves a program's memory: X's offset
MP_AP           = 0                    ; the OO-AP's (channel 4: ooap.s's ap_dma)
MP_VID          = 2                    ; the video card's (channel 1: video.s's VID_WRITE and VID_READ)
MP_SND          = 4                    ; (oodos issue 307) the sound card's (channel 2: sound.s's SND_LOAD from memory)
MP_SLOTS        = 3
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
; S5's, the block devices' (blk.s, sd.s):
K_E_IO          = 6                    ; the device failed a transfer (the card's CRC, a time-out, a damaged FAT)
K_E_NOMEDIA     = 7                    ; no card in the slot, no card module, or the card didn't start up
K_E_WPROT       = 8                    ; a write to a write-protected card or a read-only unit
K_E_CHANGED     = 9                    ; the card was changed since the unit's last call: its cache was dropped
; The real-time clock's (rtc.s: hw/future/s-rtc.md):
K_E_NOTIME      = 10                   ; the clock has no time: LOST (never set, or its battery failed), or no answer
K_E_LAST        = K_E_NOTIME

; --- DMA-only memory (mem.s, S5: D3's class of its own) -----------------------------------------------------------
; The RAM under the top megabyte, $F00000-$FFFFFF, which only DMA reaches (/TOPRAM: a channel's space byte's RAM
; bit). Shared out in units of DM_UNIT bytes, a byte a unit for its owner and, at a run's first unit, its length
; (1-255 units). Never handed to a program as a pointer (D3).
DM_BASE         = $F00000
DM_UNIT         = $1000                ; 4 KB
DM_UNITS        = 256                  ; 1 MB
DM_RUN_MAX      = 255                  ; a run's units at most (its length is a byte)

; --- the block devices and the sector cache (blk.s, sd.s: S5, hw/future/s5-block.md) -----------------------------
; A request, BR_SIZE bytes: what the kernel's block calls take (X its address in the kernel's bank), and what the
; far entries (bkf_) take through a 24-bit pointer in A/Y. Little-endian.
BR_UNIT         = 0                    ; 1: the block unit: 0-7 the SD card's (0 the whole card, 1-7 its images)
BR_FLAGS        = 1                    ; 1: BRF_ bits
BR_LBA          = 2                    ; 4: the first sector; out (blk_info): the unit's sectors
BR_COUNT        = 6                    ; 2: sectors, 1 to BLK_MAX
BR_BUF          = 8                    ; 3: the buffer, 24 bits (blk_mount: the path, 0-ended); +11 0
BR_SIZE         = 16                   ; (+12-15 reserved, 0)
BRF_TOP         = $01                  ; in: the buffer is in the RAM under the top megabyte (DMA-only memory)
BRF_RO          = $02                  ; in (blk_mount): mount it read-only; out (blk_info): the unit is read-only
BLK_UNITS       = 8                    ; block units 0-7: the SD card's (a later device takes the next eight)
BLK_MAX         = 128                  ; sectors a request: 64 KB
BLK_RUN         = 16                   ; sectors one device command moves at most (a run of the cache's)
SECTOR          = 512
; The cache: BC_SLOTS sectors, its index in the kernel's bank, the sectors in DMA-only memory (else the CPU's RAM).
BC_SLOTS        = 512                  ; 256 KB (D5: "256 KB to start, so 512 sectors")
BC_HASH         = 256                  ; hash chains, by the LBA's low byte and the unit
BC_NONE         = $FFFF                ; no slot (a list's end)
BCF_VALID       = $01                  ; bc_flg: the slot holds its sector
BCF_DIRTY       = $02                  ;   written by a caller and not yet to the device
BCF_NEW         = $04                  ;   taken for a read under way, not yet filled

; --- OOFS.BIN, the file group's C (fs.s: S6, hw/future/s6-oofs.md) -----------------------------------------------
; liboofs and oodos2/fs's file group, a second image the kernel loads from the card's FAT root at boot and calls
; through a shim (ofs_enter). Its header, at OFS_BASE (oodos2/fs/head.s):
OFS_BASE        = $040000              ; where it is linked and loaded: the banks from 4 up, held as the kernel's
                                       ;   (from 3 up until 2.11, when TERM.BIN took bank 3: oodos issue 90)
OFS_UNIT        = 7                    ; the block unit the kernel mounts it as while it reads it (then unmounted)
OFH_MAGIC       = 0                    ; 4: "OOFS"
OFH_LEN         = 4                    ; 2: the header's length, OFH_SIZE or more
OFH_VER         = 6                    ; 2: its version: OFH_VERSION (another is refused)
OFH_BASE        = 8                    ; 2: the page it is linked at: OFS_BASE's
OFH_PAGES       = 10                   ; 2: its pages, the BSS's too
OFH_BSS         = 12                   ; 2: the BSS's first page, from OFH_BASE's: the file holds no more
OFH_DBANK       = 14                   ; 2: (4) the data bank, a bank of its pages (+15 0): DBR in ofs_enter
OFH_ENTRY       = 16                   ; 4 each: JMLs to its entries, called by JSL (OFE_)
OFH_IMPORT      = 32                   ; 4 each: JMLs the kernel fills with its far entries (ofs_imports); +76 on 0
OFH_SIZE        = 80
OFH_VERSION     = 6                    ; (3: the clock's import at +64, S7's loader entry at +28 and kf_own at +68;
                                       ;  4: the data bank at +14, for oocc's C, hw/future/d2-switch.md's DS1;
                                       ;  5: (2.14, oodos issue 40) kf_ofree at +72, and the record's 94 bytes
                                       ;  (PR_PVOL on) written by the loader: an older kernel refuses it;
                                       ;  6: (2.17, oodos issue 264) the record's 114 bytes, threads' fields on, so
                                       ;  OOFS.BIN's FS_PR_SIZE stride is the kernel's: either side's older refused)
OFE_INIT        = 0                    ; the entries, each's offset from OFH_ENTRY: fs_init, the tables emptied
OFE_CALL        = 4                    ;   fs_call, a call of group $03
OFE_END         = 8                    ;   fs_end, a program's end: its handles closed, the volumes synced
OFE_LOAD        = 12                   ;   (S7) ld_call, the loader (oodos2/fs/ld.c): a program loaded, PROC_CWD
; (2.11, oodos issue 90) The loader both images share (fs.s's bin_load): a descriptor, in the kernel's bank.
BLD_PATH        = 0                    ; 2: the file's name in the FAT root, 0-ended; its first four characters the magic
BLD_TAIL        = 2                    ; 2: what a failure means, said after why (": no file calls")
BLD_BASE        = 4                    ; 2: the page it is linked at, which its header's +8 must give
BLD_VER         = 6                    ; 2: the version its header's +6 must give
BLD_SIZE        = 8

; --- (2.11, oodos issue 90) TERM.BIN, the console's terminal (term.s) --------------------------------------------
; The screen's side of the console: its characters and controls, the scrolling, the cursor's cell and the scrollback,
; linked with the kernel (kernel.cfg's TERM area, its own file) at TERM_BASE, loaded at boot by bin_load into bank 3,
; held as the kernel's, and called by JSL through its header's entries. Its header is OOFS.BIN's layout (OFH_), its
; +6 the build's stamp (tools/termstamp.py writes it into TERM.BIN and into the kernel's descriptor, tm_desc, so a
; TERM.BIN from another build is refused), its +14 bank 3, its imports none: it reaches the kernel's routines by the
; far stubs kt_ (console.s) and its data by the kernel's direct page and long addressing. An entry keeps A, X, Y and
; the flags (TE_WRITE's X is its count), and sets its own data bank and D (OS_DP).
TERM_BASE       = $030000
TE_INIT         = 0                    ; the entries, each's offset from OFH_ENTRY: the scrollback's handles, the cursor
TE_PUTC         = 4                    ;   A (8 bits) on the screen
TE_WRITE        = 8                    ;   X characters at [cw_p] on the screen
TE_CLS          = 12                   ;   CON_CLEAR's screen: cleared, the rows kept in the scrollback first
TE_RUN          = 16                   ;   what the scrollback's keys asked for, done (sb_run)
TE_FORGET       = 20                   ;   CON_FORGET's: the scrollback emptied
TE_RESET        = 24                   ;   (oodos issue 91) the foreground program ended: the colours and the parser reset
TE_SIZE         = 28                   ;   (2.12, oodos issue 93) the terminal's cell tz_w x tz_h, its font tz_font: its
                                       ;     size worked out again, the screen laid out afresh; tz_bad bit 7 if refused
TE_CELLS        = 32                   ;   (2.12) CON_CELLS: the block at [cw_p] (CCB_) copied to the screen
TE_PTR          = 36                   ;   (2.12, oodos issue 94) CON_POINTER: the block at [cw_p] (CPB_): the pointer
TE_PSHAPE       = 40                   ;   (2.13, oodos issue 140) CON_PTRSHAPE: the block at [cw_p] (PSB_): the
                                       ;     program's arrow loaded, or the card's back; h_err its result (0 or E_)
TE_SHOW         = 44                   ;   (2.13, oodos issue 158) terminal vt_at shown on the screen in place of
                                       ;     vt_show's (which it then is)
TE_OPEN         = 48                   ;   terminal vt_at opened: its surfaces made, its screen blank; tz_bad bit 7
                                       ;     if the card refused them (nothing made)
TE_CLOSE        = 52                   ;   terminal vt_at (not shown) closed: its surfaces freed
TE_DBG          = 56                   ;   (2.14, oodos issue 169) the debug channel (term.s's dg_): X a function of
                                       ;     group $06 (DBG_WRITE, DBG_LEVEL, DBG_CONFIG), A and Y the caller's, A and the
                                       ;     carry back as the call's; or X $FFFF, the kernel's thread's: the debug
                                       ;     ring's lines for a file written (it may sleep), A, X, Y and the flags kept
TE_C1           = 60                   ;   (2.14, oodos issue 159) COM1's remote terminal (termc1.s), X the operation:
TC_CELLS        = 0                    ;     CON_CELLS on COM1, the block at [cw_p], COM1's console lock held: as escape
                                       ;     codes; c1_res 0, an E_, or bit 15 a guard changed at a wait
TC_SIZE         = 2                    ;     CON_SIZE on COM1: cz_ans filled, the far end asked first if the caller's
                                       ;     block asks (CSF_ASK)
TC_END          = 4                    ;     a program's end (oscall.s's prog_end, K_PROG): the far end's screen reset
                                       ;     if it had cells there; (2.14, oodos issue 96) the sixel image it left open
                                       ;     on the main screen closed (termsx.s)
TC_PRE          = 6                    ;     (2.14, oodos issue 96) a console write's line for COM1 at [cw_p], cw_n
                                       ;     bytes, before COM1's console lock is taken: the far end asked once (as
                                       ;     TC_SIZE's CSF_ASK) if the line starts a DCS (ESC P) and none has asked yet
TC_SIXF         = 8                    ;     (2.14) cw_copy's line for COM1: its sixel strings marked to be dropped
                                       ;     (t_c1x, c_skip) unless the far end's last ask said it draws them
TC_L1           = 10                   ;     (2.14) the display given back (video.s's con_regs): layer 1 the shown
                                       ;     terminal's image again, if it has one (termsx.s)
; Each entry acts on terminal vt_at (console.s's, set by the caller): its state is TERM.BIN's while the entry runs,
; and the shown terminal's (vt_show) again after. An entry for a terminal not open does nothing.
; The call's arguments (oodos2/fs/fs.h's struct fs_args), of_args in the kernel's bank:
OFA_OP          = 0                    ; 2: the operation, the function's low byte
OFA_A           = 2                    ; 2: the caller's A (fs_end: the owner whose program ended)
OFA_PTR         = 4                    ; 4: A and Y as a pointer (+7 0)
OFA_PROC        = 8                    ; 4: the caller's process record (+11 0)
OFA_RA          = 12                   ; 2: out: A
OFA_RX          = 14                   ;   and X, when the result is 0
OFA_SIZE        = 16
FS_OPS          = (FS_ANEXT & $FF) + 1 ; group $03's operations
FSK_STREAM      = $80                  ; the kernel's own, past them (hw/future/redir-buffer.md; fs.h): console output to a file
FSK_SYNC        = $81                  ;   FS_SYNC, its A the error of any stream's failed write
; (S7) The loader's arguments (fs.h's struct ld_args), ld_args in the kernel's bank (run.s):
LDA_OP          = 0                    ; 2: LD_LOAD or LD_CWD
LDA_OWNER       = 2                    ; 2: LD_LOAD: the new program's ID
LDA_PTR         = 4                    ; 4: LD_LOAD: the path; LD_CWD: the caller's block; LD_OUTBUF: its A (+7 0)
LDA_PROC        = 8                    ; 4: the caller's process record (+11 0)
LDA_CHILD       = 12                   ; 4: LD_LOAD: the new program's record (+15 0)
LDA_ENTRY       = 16                   ; 4: out: where it starts (+19 0)
LDA_STACK       = 20                   ; 2: out: its stack's bytes
LDA_DP          = 22                   ; 2: out: its direct page's bytes
LDA_DBR         = 24                   ; 1: out: its data bank
LDA_FLAGS       = 25                   ; 1: in: reserved, 0 (S7's LDF_FIRSTVOL went with ^R's START.816, S8)
LDA_RA          = 26                   ; 2: out: LD_CWD's A
LDA_SIZE        = 28
LD_LOAD         = 0
LD_CWD          = 1
LD_STDIO        = 2                    ; (P8) PROC_STDIO: LDA_PTR the caller's block
LD_INHERIT      = 3                    ; (P8) the caller's streams given to LDA_CHILD, which uses their handles too
LD_OUTBUF       = 4                    ; PROC_OUTBUF: LDA_PTR the caller's A
LD_PATH         = 5                    ; (2.14, oodos issue 40) PROC_PATH: LDA_PTR the caller's block
LD_ENVGET       = 6                    ;   PROC_ENVGET: LDA_PTR the caller's block
LD_ENVSET       = 7                    ;   PROC_ENVSET: LDA_PTR the caller's block
LD_ENVLIST      = 8                    ;   PROC_ENVLIST: LDA_PTR the caller's block
PROC_OPS        = (TH_WAKE & $FF) + 1 ; group $04's operations ((2.17) to TH_WAKE; P3: to PROC_KILLTREE; P6d: $040A, PROC_HOLD; P8: PROC_STDIO;
                                       ;   (2.14) to PROC_ENVLIST)

; --- the SD card's names backplane.inc doesn't have (oo-2's hw/design.md, "Mass storage registers") ---------------
; A block device's table (blk.s's bd_call): each entry's offset.
BD_READ         = 0                    ; sr_n sectors of sr_unit from sr_lba to sr_list's addresses
BD_WRITE        = 2                    ;   from them
BD_FLUSH        = 4                    ; the device's own barrier (the card's FLUSH)
BD_IDENT        = 6                    ; the device identified: its unit records filled
BD_CHANGE       = 8                    ; carry set (once) if its media changed since the last call
BD_MOUNT        = 10                   ; unit A an image (sp_path, sp_flags)
BD_UNMOUNT      = 12                   ; unit A detached
K_SD_WRITE      = $30                  ; CMD: write COUNT sectors to LBA through DATA
K_SD_UNMOUNT    = $A1                  ; CMD: detach UNIT
K_SD_FLUSH      = $E7                  ; CMD: the card's own cached writes out
K_SD_WP         = $10                  ; STATUS: the write-protect switch
K_SD_IRQ_DONE   = $01                  ; IEN, ISR: (P5) a command done (on only while one by interrupts runs: sd.s)
K_SD_IRQ_CARD   = $02                  ; IEN, ISR: a card put in or taken out
K_SD_IRQ_ALL    = $03
K_SD_E_NOCARD   = 1                    ; ERROR: no card, or not started up
K_SD_E_RANGE    = 2                    ;   out of range
K_SD_E_WP       = 5                    ;   write-protected
K_SD_E_UNIT     = 6                    ;   a unit not mounted, or not 1-7
K_SD_E_NOTFOUND = 8                    ;   MOUNT's file not found
K_SD_ID_SECTORS = $000                 ; IDENTIFY's sector: the card's sectors (4)
K_SD_ID_FLAGS   = $005                 ;   its flags: bit 0 write-protected, bit 2 the word port works (SD_IDENT_WORD)
K_SD_ID_FWVER   = $006                 ;   (2.10) its firmware's version, major then minor (oo-2's hw/design.md)
K_SD_ID_UNITS   = $040                 ;   a 32-byte entry a unit 1-7: sectors (4), flags (bit 0 mounted, bit 1 RO)
K_SD_ID_UNITSZ  = 32
SDU_UP          = $01                  ; sd_uf: the unit is there (unit 0: a card; 1-7: mounted)
SDU_RO          = $02                  ;   it is read-only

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
PR_ARGS         = 46                   ; 4: (S7) its command line, 0-ended: a 24-bit pointer (+49 0)
PR_WHY          = 50                   ; 1: (S7) how it ended, once it has: PW_ (os.inc)
PR_DBR          = 51                   ; 1: (S7) its data bank at the start
; (P2: hw/future/sched.md, section 1) the scheduler's fields; P2 fills PR_KSTK-PR_WAITQ, PR_CPU and PR_AFFIN, the rest
; are laid out for P3 and P6, 0 until then.
PR_KSTK         = 52                   ; 2: its kernel stack's lowest address (K_KSTK_PAGES of the pool)
PR_SP           = 54                   ; 2: its saved S while it isn't on a CPU: the top of the frame the switch left
PR_LINK         = 56                   ; 2: the next record on the run queue, 0 the end
PR_WAITQ        = 58                   ; 2: what it sleeps on (WQ_, or its own record: waiting for a child), 0 none
PR_WAKE         = 60                   ; 4: (P3) a timed wait's deadline, in the mirror's milliseconds (SF_TIMED); (oodos
                                       ;   issue 75) waiting for a sleep lock, its place in the line (sched.s's k_slq)
PR_SFLAGS       = 64                   ; 1: (P3) SF_ bits
PR_SLICE        = 65                   ; 1: (P3) ticks left in its slice (K_SLICE_FG or K_SLICE_BG at each switch in)
PR_CPU          = 66                   ; 1: the CPU it is on, $FF none (two CPUs must never resume it at once)
PR_AFFIN        = 67                   ; 1: its CPU: the one it last ran on, or (oodos issue 260) the one smp.s's
                                       ;   k_place gave it when it was started or woken; $FF none
PR_TICKS        = 68                   ; 4: (P3) ticks it has run
PR_HOLD         = 72                   ; 2: (P6d) in a hold (SF_HOLD), the milliseconds granted; after it (SF_HOLDOFF), those it
                                       ;   has still to wait asleep before its next hold owes no round (sched.s's k_wake)
PR_HOLDT        = 74                   ; 2: (P6d) the mirror's low word when the hold began; after it, when it left the CPU
PR_STDIN        = 76                   ; 2: (P8: hw/future/sched.md, section 7) its input stream: a file's handle, 0 the console
PR_STDOUT       = 78                   ; 2:   its output stream
PR_STDERR       = 80                   ; 2:   its errors stream (set by fs.c alone: PROC_STDIO, a start, FS_CLOSE)
PR_OUTERR       = PR_STDOUT            ; once it has ended: the error of its redirected output's lost bytes, 0 none (prog_end)
PR_CMODE        = 82                   ; 1: (2.8) its console mode, CON_MODE's CNM_ bits: 0 at its start, not passed to its
                                       ;   children (kbd.s reads the foreground's)
PR_CEV          = 83                   ; 1: (2.12, CNM_SIZE) its size report: bit 7 one is due; bits 3-0 the next of its
                                       ;   bytes being given (0: none under way). 0 at its start
PR_TERM         = 84                   ; 1: (2.13, oodos issue 95) its terminal, 0 to K_TERMS - 1: its parent's (run.s)
; (2.14, oodos issue 40) its program's file, for PROC_PATH: set by the loader (ld.c), read by the C (fs.c's fs_path)
PR_PVOL         = 85                   ; 2: the file's volume, as PR_VOLUME encodes it (its slot + 1, its generation);
                                       ;   0 none (the kernel's own)
PR_PFILE        = 87                   ; 4: the file's ID on that volume
; (2.14, oodos issue 40) its environment (ld.c's PROC_ENVGET, PROC_ENVSET and PROC_ENVLIST): a run of pages owned by
; its ID, copied from its parent's at its load (run.s's run_env), freed with all else it holds at its end
PR_ENV          = 91                   ; 2: the run's first page ($bbpp: the bank high, the page low)
PR_ENVN         = 93                   ; 1: its pages, 0 for none (then PR_ENV means nothing)
; (OODOS 2.17, oodos issue 264: the wiki's "OODOS threads and OOGS jobs", section 2) the threads' fields. A thread is
; a record flagged PF_THREAD, its PR_ID its program's, its PR_PARENT 0; the program's main record is its leader. The
; program's own state (its streams, current volume and folder, environment, console mode, command line, its file,
; SF_ADOPT and SF_PARK) is in the leader alone: a site that reads it for the caller goes through its leader (K_LEAD).
PR_LEAD         = 94                   ; 2: its program's main record; in a main record, itself (run.s's run_load,
                                       ;   proc.s's proc_init, thread.s's th_start)
PR_TNEXT        = 96                   ; 2: the program's next thread record, 0 the end: the list starts at the leader;
                                       ;   changed under the kernel lock and the scheduler's (ILOCK sched) both
PR_WADDR        = 98                   ; 3: (step T3) TH_WAIT's address while it sleeps on it
PR_WVAL         = 101                  ; 2: (T3) TH_WAIT's value
PR_WFL          = 103                  ; 1: (T3) TH_WAIT's width and how it ended (TWL_)
PR_WSEQ         = 104                  ; 2: (T3) the order it went to sleep on an address
PR_TFLAGS       = 106                  ; 1: TF_ bits
PR_NTHR         = 107                  ; 1: in a main record: its thread records, living or not yet collected (the
                                       ;   main one not counted)
PR_FKIND        = 108                  ; 2: (review R266-2) a fault's kind (FK_), k_tkind kept by k_cause; a main record's, a thread's copied
PR_FPC          = 110                  ; 3:   its address and bank (k_tpc, k_tpbr)
PR_FTHR         = 113                  ; 1:   the thread whose end was the program's (its ID), 0 the main thread
PR_SIZE         = 114
PS_FREE         = 0
PS_RUNNING      = 1                    ; (P2) on a CPU
PS_LOADING      = 2                    ; (S7) taken by the loader, not yet started
PS_READY        = 3                    ; (P2) on the run queue
PS_SLEEP        = 4                    ; (P2) waiting (PR_WAITQ)
PS_ZOMBIE       = 5                    ; (P2) ended, its PR_EXIT and PR_WHY kept, its kernel stack held until collected
PF_KERNEL       = $01                  ; the kernel's own record
PF_SHELL        = $02                  ; (S8) the shell the kernel started: its end is the kernel's to act on, not to say
PF_FG           = $04                  ; (2.13, oodos issue 95) a terminal's foreground (sched.s's k_setfg keeps it)
PF_THREAD       = $08                  ; (2.17, oodos issue 264) a thread record, not a program's main one: no walk
                                       ;   that finds programs counts it (thread.s's header lists them)
PF_KWORK        = $10                  ; (2.18, oodos issue 285) with PF_THREAD: a kernel-only thread (thread.s's
                                       ;   th_kmake), started at its kernel entry (oscall.s's prog_start), never in
                                       ;   the program's code: sound.s's loader
; (2.17, oodos issue 264) PR_TFLAGS's bits
TF_DETACH       = $01                  ; a thread nobody joins: it frees its own stacks at its end (thread.s's th_end)
TF_WHY          = $02                  ; in a main record: its end's cause is recorded (the first one wins)
TF_ENDING       = $04                  ;   in its end's wait for its threads (oscall.s's prog_end)
TF_RUNW         = $08                  ; (review R266-1) a PROC_RUN's child, its runner waiting in k_runwait: only it
                                       ;   collects it (run.s's rn_child skips it for PROC_WAIT, from any thread)
; (2.17, step T3) PR_WFL's bits
TWL_BYTE        = $01                  ; the byte at PR_WADDR compared, not the word (TWF_BYTE)
TWL_WOKEN       = $02                  ; a TH_WAKE woke it
TWL_CHG         = $04                  ; the value differed at sched.s's ks_body's look: not slept
TWL_TIMED       = $08                  ; a deadline given (TWB_MS)
; (TH_MAX is os.inc's: review R274-4)
TH_STACK        = 1024                 ; a thread's stack's bytes when THB_STACK is 0 (256 to TH_STACKMAX)
TH_STACKMAX     = 16384
; K_LEAD: Y the leader of record X (16 bits): the program's main record, X itself in a main record. One load, no
; branch (the design's section 2, rule 4). X kept.
.macro K_LEAD
        ldy     a:PR_LEAD,x
.endmacro
; K_LEADX: X the leader of the running process (K_CUR), Y K_CUR: for a site that reads the program's state from X.
.macro K_LEADX
        ldy     K_CUR
        ldx     a:PR_LEAD,y
.endmacro
K_PROGBANK      = $02                  ; (build 9) a program's code is in bank 2 or above: 0 and 1 are the kernel's
                                       ;   (P6a: bank 2 the kernel's data, no code in it, so the test stays 2)
K_PROCS         = 64                   ; the table's records: the kernel's, and programs (P3, sched.md's question 7:
                                       ; 64, for a session manager's; bank 0's pool is what limits them, section 8)
; (P3) PR_SFLAGS's bits: the scheduler's own, never a program's to see but by PROC_LIST
SF_KILL         = $01                  ; an end is pending (Break, PROC_KILL, PROC_KILLTREE): at its next safe point
SF_BRK          = $02                  ;   and it is Break's (noted as a Break: oscall.s's prog_break), not a kill's
SF_ADOPT        = $04                  ; it takes its descendants' orphans (PROC_ADOPT)
SF_PREEMPT      = $08                  ; its frame is an interrupt's, taken where it held no lock (k_iexit): a kill
                                       ;   pending is acted on as it is switched in, never by its own code
SF_TIMED        = $10                  ; its wait has a deadline, PR_WAKE (the tick wakes it then)
SF_HOLD         = $20                  ; (P6d: hw/future/p6.md, section 6) in a hold (PROC_HOLD): not preempted until PR_HOLD's time
SF_HOLDOFF      = $40                  ;   (P6d) a hold of its ended and isn't waited off: its next owes a round (PROC_HOLD yields)
SF_PARK         = $80                  ; (build 42: hw/future/sched.md, "Jobs that park") started in the background by PRF_PARK, and not
                                       ;   the foreground since: a call that takes the display or the input waits for that (k_park)
; (P3) What a sleeping record waits on (PR_WAITQ), besides its own record ("a child ended", P2's):
WQ_KEY          = 1                    ; a key in the key queue (CON_IN; the kernel's console): kbd.s's kq_put wakes it
WQ_FG           = 2                    ; the console (CON_IN from the background, CON_FG, k_park): made the foreground wakes it
WQ_TIME         = 3                    ; nothing but its deadline (TM_SLEEP)
WQ_FILE         = 4                    ; (P5) the file lock (fs.s's fk_take): its drop wakes it (sched.s's k_wakeq)
WQ_SD           = 5                    ; (P5) the SD card's transfer or command (sd.s's sd_await, its interrupts), or
                                       ;   its READY a tick at a time (sd_ready)
WQ_CON          = 6                    ; (P6b: hw/future/p6.md, section 3) the console lock (console.s's cl_own): its drop
WQ_C1TX         = 7                    ;   (P6b) room in COM1's transmit ring, for the console lock's holder's line
WQ_INPUT        = 8                    ;   (P6b) an event in the input group's queue (IN_READ): input.s's iq_put wakes it
WQ_SIORX        = 9                    ;   (P6b) a byte in COM2's receive ring (SIO_READ): serial.s's sio_rx wakes it
WQ_SIOTX        = 10                   ;   (P6b) room in COM2's transmit ring (SIO_WRITE), or the ring gone out (the drains)
WQ_VIDEO        = 11                   ; (P6c: hw/future/p6.md, section 5) the video card's lock (video.s's vd_lk): its drop
WQ_SOUND        = 12                   ;   (P6c) the sound card's lock (sound.s's sn_lk): its drop
WQ_FLOAD        = 13                   ;   (P6c) the FLOAD lock (fload.s's fl_own): its drop
WQ_DPV          = 14                   ;   (P6c) the video card's event, dp_wait's (its handler, vd_irq, wakes it)
WQ_DPS          = 15                   ;   (P6c) the sound card's event, dp_wait's (its handler, snd_irq, wakes it)
WQ_DMA          = 16                   ;   (P6c) DMA channel 1's, 2's or (2.18) 4's terminal count (dp.s's dm_wait: sd.s's sd_dirq)
WQ_CONT         = 17                   ; (2.13, oodos issue 95) terminal 1's console lock, and on: WQ_CONT + n - 1 terminal
                                       ;   n's (terminal 0's is WQ_CON: console.s's tr_ctag)
WQ_KEYT         = WQ_CONT + K_TERMS - 1 ; (2.13) terminal 1's key queue, and on: WQ_KEYT + n - 1 terminal n's (terminal
                                       ;   0's is WQ_KEY): a key put wakes its own terminal's readers alone (k_keywakt)
WQ_AP           = WQ_KEYT + K_TERMS - 1 ; (OODOS 2.18, oodos issue 272) the OO-AP's lock (oscall.s's ap_lk): its drop
WQ_N            = WQ_AP + 1            ; (P6b) the tags k_nslp counts the sleepers of (sched.s): 1 to WQ_N - 1
WQ_ADDR         = WQ_N                 ; (2.17, oodos issue 264, step T3) TH_WAIT's: a value at an address (PR_WADDR,
                                       ;   PR_WVAL, PR_WFL) unchanged; TH_WAKE wakes it (thread.s). Not counted
; (P6b) A sleep lock (sched.s's k_sltake, k_sltakei, k_sldrop: the file lock, the console lock; P6c, the video card's,
; the sound card's and the FLOAD lock): a lock a process may sleep holding, taken and dropped only with the kernel lock
; held, its waiters asleep on its WQ_ tag. (oodos issue 75) Dropped while some wait, it is handed to the first of them
; (sched.s's k_sldrop), so a holder that drops it between calls can't take it again before they have had it.
;   (P6c: hw/future/p6.md, section 5) The order they are taken in, never the other way: a card's lock (video's
; vd_lk, sound's sn_lk, (2.18) the OO-AP's ap_lk), then the FLOAD lock (fl_own), then the file lock (fk_own), which is always the last; and a
; card's lock (video's, at VID_OPEN's and VID_CLOSE's handover of the screen), then the console lock (cl_own), which
; takes no other (the bell is rung after it is dropped, and the bell never waits for the sound card's lock). The
; cards' locks are never held together, and nothing holding the FLOAD lock, the file lock or the console lock waits
; for a card's.
SL_OWN          = 0                    ; 2: the holder's record, 0 free
SL_N            = 2                    ; 2: the holder's takes not yet dropped (a take nests)
SL_SIZE         = 4
; (P3) The slices, in ticks (sched.md, section 4 and question 4 (b)): the foreground's two, the rest one.
K_SLICE_FG      = 2
K_SLICE_BG      = 1

; --- the ROM's entries the kernel calls while the ROM is still in charge (hw/bios.md, "The jump table") ----------
ROM_PUTC        = $FF0008              ; A to the ROM's console (COM1 and the screen); A, X, Y 8 bits
ROM_PUTHEX      = $FF0014              ; A as two hex digits
ROM_MONITOR     = $FF0004              ; BIOS_MONITOR: the monitor, afresh (BIOS 0.8: safe after a take-over)
ROM_COLD        = $FF0000              ; BIOS_COLD: start again as at reset (safe after a take-over: hw/bios.md, BIOS 0.8)

; --- the per-CPU record and the locks (P1: hw/future/sched.md, sections 2 and 3) ------------------------------------
; A record for each CPU, k_cpu (proc.s): what is each CPU's own. (oodos issue 251, the owner's Q1 (a)) It is in the
; private page, $01FE00 (kernel.cfg's PRIV): on the dual-816 card the north bridge (revision 6, its PRIVPG) sends
; CPU 1's cycles there to the next page, so each CPU finds its own record at k_cpu's one address, and every use stays
; a plain address: KCPU is a constant and K_CUR, K_PROG, K_RESCHED, K_BRKP and K_CPUN fixed places, on one CPU or
; two. CPU 0 fills CPU 1's at its real address, k_cpu1 ($01FF00; proc.s's cpu1_init). On revision 5 the page is
; ordinary memory and the record CPU 0's alone. Nothing another CPU must read goes in it (CPU 1 can't reach CPU 0's):
; the run queues are in sched.s's k_rqh table for that reason. (P2) PC_CUR and PC_PROG are the running process,
; which k_cur and k_prog were: read and written through K_CUR and K_PROG below, never by name. (P3) PC_RESCHED and
; PC_BRK as K_RESCHED and K_BRKP likewise.
PC_ID           = 0                    ; 1: the CPU's number (+1 reserved, 0: a 16-bit load gives the number)
PC_CUR          = 2                    ; 2: its current process's record, 0 its idle context (P2)
PC_RESCHED      = 4                    ; 1: (P3) the switch flag: the tick found the slice used, or a wake wants the CPU
PC_BRK          = 5                    ; 1: (P3) bit 7: a Break came (nmi_k) and isn't yet given to the foreground
PC_ISTACK       = 6                    ; 2: its interrupt stack's top: the dispatcher's S (CPU 0's OS_ISTACK_TOP)
PC_IDLE_SP      = 8                    ; 2: its idle context's saved S (P2)
PC_TICKS        = 10                   ; 4: the ticks it has served (P3)
PC_PROG         = 14                   ; 2: (P2) its current process's record if a program's, else 0 (the kernel's
                                       ;   process, or idle): what k_prog was, set by the switch with PC_CUR
; (oodos issue 251) the rest, set when the CPU is brought up (proc_init's CPU 0, cpu1_init's CPU 1):
PC_LOCKV        = 16                   ; 2: what its take sets in a lock's byte: $80 (held) and its bit
                                       ;   (CPU 0 $81, CPU 1 $82), the high byte 0
PC_LOCKB        = 18                   ; 2: its bit, 1 << its number, in both bytes (CPU 0 $0101, CPU 1 $0202): the low
                                       ;   byte its holder's mark
PC_ILKN         = 20                   ; 2: how many of the interrupt-safe locks it holds (proc.s's ilk_take; 0 where it
                                       ;   resumes a frame but the scheduler's, which K_RESUME lets go of)
PC_RQ           = 22                   ; 2: its run queue: the offset of its pair in k_rqh's table, its number x RQ_SIZE
PC_RQO          = 24                   ; 2: the other CPU's (the queue it takes from when idle)
PC_IDLE_TOP     = 26                   ; 2: its idle context's stack's top (CPU 0's the boot's, OS_KSTACK_TOP)
PC_SIZE         = 28
K_CPUS          = 2                    ; the CPUs OODOS can drive: CPU 0, and CPU 1 on the dual-816 card
RQ_SIZE         = 4                    ; a run queue in k_rqh's table: its head, then its tail

; KCPU: X this CPU's record, its address in the kernel's bank. A and Y kept.
.macro KCPU
        ldx     #.loword(k_cpu)
.endmacro
; K_CUR, K_PROG, K_RESCHED, K_BRKP: (P2, P3) this CPU's PC_CUR, PC_PROG, PC_RESCHED and PC_BRK, as operands (`ldx
; K_CUR`, `lda f:K_PROG`): fixed places in the private page. k_cur and k_prog are their labels (proc.s), for the
; tests and the front panel; no kernel code names them. (oodos issue 251) K_CPUN this CPU's number (a 16-bit load
; gives it too), K_LOCKV and K_LOCKB its lock values, K_ILKN its count of interrupt-safe locks, K_RQ and K_RQO the
; run queues', K_IDLETOP its idle stack's top.
.define K_CUR   k_cpu + PC_CUR
.define K_PROG  k_cpu + PC_PROG
.define K_RESCHED k_cpu + PC_RESCHED
.define K_BRKP  k_cpu + PC_BRK
.define K_CPUN  k_cpu + PC_ID
.define K_LOCKV k_cpu + PC_LOCKV
.define K_LOCKB k_cpu + PC_LOCKB
.define K_ILKN k_cpu + PC_ILKN
.define K_RQ    k_cpu + PC_RQ
.define K_RQO   k_cpu + PC_RQO
.define K_IDLETOP k_cpu + PC_IDLE_TOP

; The kernel lock, k_lock (oscall.s): one word, 0 free; held, K_LOCKED in its high byte, the lock's byte, and the
; holder's mark (PC_LOCKB: CPU 0's $01, CPU 1's $02) in its low byte, the holder byte: $8001 held by CPU 0.
; (oodos issue 251, review RK1-1 and RK1-2) A take is an 8-bit TSB of the taker's PC_LOCKV, $80 and its bit, on the
; lock's byte: Z set means neither was set, so the lock was free and is the taker's now. One byte is read and
; written, so the take rests on the 65C816's MLB covering an 8-bit read-modify-write (the dual-816 card's memory
; lock), not a 16-bit one, which oo-2's spec still lists as assumed. The taker then writes its mark in the holder
; byte and clears its own bit from the lock's byte (a TRB), in that order: from a TSB that takes it on, one of the
; two names this CPU, so KHELD (below) sees the hold at every step, an interrupt's look included, and the context
; stays on this CPU. (Review RK1b-2) Each load of a value that is this CPU's (PC_LOCKV, PC_LOCKB, or the holder byte
; compared with it) and its use are one piece with interrupts off (PHP, SEI, PLP), so a context that moves to the
; other CPU between them can't use the old CPU's value. A take that finds the lock held (boot.s's k_lockwait) reads
; the holder byte, apart from the bits: this CPU's mark there is a drop lost, the fault FK_LOCK, on one CPU or two,
; whatever the other is doing; else it spins, interrupts as they were, and takes it once free, every value read
; afresh. Taken at OS_CALL's entry, dropped at its return
; (os_ret); dropped while a program runs its own code (prog_start) and taken again at its end (prog_end); held by the
; kernel's own process from the boot; (P2) dropped by whoever switches away and taken by whoever is resumed. Never
; taken by an interrupt handler. On one CPU a take never spins.
K_LOCKED        = $8000
; (P3) What os_entry keeps on a program's kernel stack under its handler's return: the caller's A, the caller's Y and
; the handler's entry in its group's table, for a wait that starts the call again (oscall.s's os_wait, os_yagain).
K_CALLFR        = 6

; Every lock is taken and dropped through these macros, and nowhere else: so a barrier or a cache's flush, if a
; bridge's cache ever needs one at a lock (sched.md, section 2), goes in them alone. The dual-816 card's memory is
; one coherent store (its MEMMODEL 1: no flush, no barrier), so they hold none.
;
; KLOCK [held]: the kernel lock taken. A 16 bits, the kernel's data bank; A changed. Found held by another CPU, a
; spin until it is ours (boot.s's k_lockwait, in bank 2); found held by this one, to `held` (A 16 bits), else a JSL
; to k_lockheld's fault (by k_lockspin), said where the take was.
.macro KLOCK held
        .if .asize <> 16
        .error "KLOCK: A 16 bits"
        .endif
        sep     #$20
        .a8
        php                            ; (review RK1b-2) this CPU's value and the TSB in one piece
        sei
        lda     K_LOCKV
        tsb     k_lock + 1             ; the lock's byte: Z set, it was free
        .ifblank held
        beq     * + 2 + 1 + 4 + 2
        plp
        jsl     k_lockspin             ; (ours once it returns)
        bra     * + 2 + 1
        .else
        beq     * + 2 + 1 + 4 + 2 + 2 + 3
        plp
        jsl     k_lockwait             ; (carry set: this CPU held it already)
        bcc     * + 2 + 2 + 3 + 1
        rep     #$20
        jmp     held
        .endif
        plp
        lda     K_LOCKB                ; this CPU's mark in the holder byte, then its bit out of the lock's (its bit
                                       ;   set, KHELD holds the context on this CPU)
        sta     k_lock
        trb     k_lock + 1
        rep     #$20
        .a16
.endmacro
; KUNLOCK: the kernel lock dropped. A 16 bits, the kernel's data bank. Registers and flags kept.
.macro KUNLOCK
        .if .asize <> 16
        .error "KUNLOCK: A 16 bits"
        .endif
        stz     k_lock
.endmacro
; KHELD: (oodos issue 251) Z clear (BNE) if this CPU holds the kernel lock, or has its bit in the lock's byte: its
; mark in the holder byte or its bit (KLOCK's order keeps one of them there from a TSB that takes it on, so an
; interrupt's look never finds a take half done unheld). Z set (BEQ) if not: "this context holds the lock", which
; on two CPUs is no longer "the lock is held". (Review RK1b-2) A context spinning in a KLOCK can be either: the
; holder's drop clears its bit with the word, and if the holder takes it again first the spinner has nothing of its
; own there, so k_iexit may preempt it and the other CPU take it up. That is safe because the spin reads every value
; afresh (boot.s's k_lockwait). Either width, any data bank (long loads). A changed.
.macro KHELD
        lda     f:k_lock
        .if .asize = 8
        ora     f:k_lock + 1           ; (the two bytes in one: the AND below takes only this CPU's bit)
        .endif
        and     f:K_LOCKB
.endmacro
; ILOCK name / IUNLOCK name: an interrupt-safe lock round a section the main line shares with an interrupt handler (a
; queue, a card's registers). On one CPU PHP and SEI, then PLP, so the section is as it was, and a look at k_smp (BIT:
; N, V and Z changed, the carry kept), which is clear. (oodos issue 251) While a second CPU runs (k_smp set by CPU 0,
; outside every section, before it starts CPU 1), each also takes that lock's word (proc.s's ilt_ and ilu_ helpers in
; bank 2: an 8-bit TSB spin on each name's lock byte, with a holder byte apart, as k_lock's, in the system area's
; OS_ILK, by the direct page), which the handler on the other CPU takes too; a CPU that holds a lock already (its mark
; in the holder byte) nests in it (a count), so a section that calls another of the same lock is as it was. (Review
; RK1-2) A CPU holds none of them but the scheduler's where it resumes a frame (K_RESUME): the helper that lets the
; scheduler's go there (ilf_sched) checks this CPU's count (PC_ILKN), so a drop lost is the fault FK_LOCK at the CPU's
; next resume, not the other CPU's spin for ever. ILOCK pushes one byte (the P) and IUNLOCK pulls it, as before: a
; section that reads the stack under it counts it. Registers and widths kept, but as the section changes them; the
; kernel's data bank (k_smp is read by an absolute address).
;   The locks: irq (the handler table, the unclaimed IDs), kbd (the key queue, COM1's receive interrupt, the polled
;   keys), input (the input group's queue and the USB card's settings), time (timer 1 given and taken back), rtc (the
;   clock's latch read with the mirror), sd (the card's change flag), sound (the card's event ring), serial (COM2 and
;   its rings), (P6b) com1 (COM1's transmit ring and its IER), (P6c) dma (DMA_IEN, which the SD card's channel 0 and
;   the cards' channels 1 and 2 share), and sched, the scheduler's (the run queues, the records' states, the wait
;   counts), which a switch hands on: taken by the outgoing context, let go at the incoming frame's RTI (K_RESUME).
;   Each has its 4 bytes at OS_ILK + 4 x its ILK_ number (proc.s).
ILK_irq         = 0
ILK_kbd         = 1
ILK_input       = 2
ILK_time        = 3
ILK_rtc         = 4
ILK_sd          = 5
ILK_sound       = 6
ILK_serial      = 7
ILK_com1        = 8
ILK_dma         = 9
ILK_sched       = 10
ILK_N           = 11
.macro ILOCK name
        .ifblank name
        .error "ILOCK: which lock"
        .endif
        php
        sei
        ITAKE   name
.endmacro
.macro IUNLOCK name
        .ifblank name
        .error "IUNLOCK: which lock"
        .endif
        IDROP   name
        plp
.endmacro
; ITAKE name / IDROP name: (oodos issue 251) the lock's word alone, taken and dropped (as ILOCK and IUNLOCK do while
; a second CPU runs), where interrupts are off already (a handler, the dispatcher's exit). IFREE name: the word let
; go whole by this CPU, however deeply it nests: at a switch (K_RESUME), and before a KLOCK with interrupts off (so
; no CPU spins on the kernel lock holding the scheduler's). Each a BIT of k_smp, then, while a second CPU runs, a JSL
; to the lock's helper: N, V and Z changed; registers, widths and the carry kept.
.macro ITAKE name
        bit     k_smp
        bpl     * + 2 + 4
        jsl     .ident(.concat("ilt_", .string(name)))
.endmacro
.macro IDROP name
        bit     k_smp
        bpl     * + 2 + 4
        jsl     .ident(.concat("ilu_", .string(name)))
.endmacro
.macro IFREE name
        bit     k_smp
        bpl     * + 2 + 4
        jsl     .ident(.concat("ilf_", .string(name)))
.endmacro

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
FK_LOCK         = 6                    ; (P1) the kernel lock found held where it must be free: OS_CALL's entry, or a
                                       ;   program's end from its own code (a lock not dropped: the kernel's bug)
FK_GUARD        = 7                    ; (P2) a stack's guard changed: a program's is its fault (k_tkind, oscall.s);
                                       ;   the kernel's own process's is said and halted
FK_FSTK         = 8                    ; (DS2) the file stack's guard changed under OOFS.BIN's C: said and halted

; --- the switch (P2: sched.s; hw/future/sched.md, section 3) -------------------------------------------------------
; A context not on a CPU is a frame on its own stack, K_FRAME_SIZE bytes, in the dispatcher's order (sysarea.s): what
; a native interrupt pushes (the program bank, the PC, P), then A and X (the stub's), Y, the data bank and D (the
; dispatcher's), each register 16 bits wide. Its S, the frame's top, is kept in the record's PR_SP (the idle
; context's in PC_IDLE_SP), and K_RESUME (the dispatcher's own pulls and RTI) takes it up again. The kinds of frame
; are one shape: an interrupt's (P3's switch at the dispatcher's exit), a wait's (k_sleep), the idle context's
; (k_idle) and a new process's first (k_start), the last three built by K_FRAME.
K_FRAME_SIZE    = 13
; K_FRAME resume [, lock]: a frame pushed on the stack S is on, that resumes at `resume` (in this bank) with the
; registers and P as they are here. A, X and Y 16 bits. With `lock`, the frame's P is that ILOCK's PHP, so the
; interrupt-safe lock is taken here and dropped by the RTI that resumes the frame (sched.md, section 2, step 4).
.macro K_FRAME resume, lock
        .if .asize <> 16 || .isize <> 16
        .error "K_FRAME: A, X and Y 16 bits"
        .endif
        phk
        pea     .loword(resume)
        .ifblank lock
        php
        .else
        ILOCK   lock
        .endif
        pha
        phx
        phy
        phb
        phd
.endmacro
; K_RESUME: the frame at S taken up: its D, data bank, Y, X and A, then P, the PC and the program bank by RTI.
; (oodos issue 251) The scheduler's lock, held by whoever resumes a frame (sched.s), is let go first: its word, while
; a second CPU runs (IFREE), and its interrupts off by the RTI, as before. The kernel's data bank.
.macro K_RESUME
        IFREE   sched
        rep     #$30
        .a16
        .i16
        pld
        plb
        ply
        plx
        pla
        rti
.endmacro
; Why a switch was made, in the trace ring (sched.s's k_trace): the outgoing context
TR_WAIT         = 1                    ;   waits (k_sleep: P2's a parent's PROC_RUN, the kernel's for the shell)
TR_END          = 2                    ;   ended (prog_end: a zombie now)
TR_IDLE         = 3                    ;   is the idle context, and a process is ready
TR_TICK         = 4                    ;   (P3) was preempted: its slice used (or a wake wanted the CPU), no lock held
TR_YIELD        = 5                    ;   (P3) yields, inside a call: os_ret's switch, PROC_YIELD, a polled wait
K_TRACE_N       = 64                   ; the trace ring's entries, K_TRACE_SIZE bytes each:
K_TRACE_SIZE    = 8                    ;   from (an ID, 0 idle), to, why (TR_), the CPU, then k_ticks (4)

; --- the device protocol's host side (dp.s, S12c: video.s's and sound.s's) ------------------------------------------
DP_TAG          = 1                    ; the kernel's tag for its commands (one at a time)
DP_TIMEOUT      = $FF                  ; dp_stat: no answer within 1 s
LK_GUARD        = $FFFF                ; (P6c) dp.s's lk_call: not taken, the caller's guard changed (never an error code)
DP_EV_ROOM      = DP_ER_HDR + 248      ; an event's bytes kept: the longest there is

; --- (2.10) the console's scrollback (console.s; video.s makes its handles, kbd.s takes its keys) -------------------
K_H_TEXT        = $0042                ; video.s's handles: the console's text surface (the screen), or (2.12) K_H_TEXT2,
K_H_HIST        = $0045                ;   the scrollback's lines kept, a ring of SB_ROWS rows,
K_H_VIEW        = $0046                ;   the view of them, the rows layer 0 shows while looking back,
K_H_BAR         = $0047                ;   and layer 1's text, the bar on its top row, held through the aperture
K_H_TEXT2       = $0048                ;   (2.12) the text surface's other handle: a change of size makes the new one there
K_H_ALT         = $0049                ;   (2.12, oodos issue 94) the second screen (ESC [ ? 1049 h), or K_H_ALT2 after a
K_H_ALT2        = $004A                ;     change of its size,
K_H_PIMG        = $004B                ;   the mouse's pointer's images (CON_POINTER),
K_H_PSPR        = $004C                ;   and the console's sprite table, held through the aperture
K_H_PBUSY       = $004D                ;   (2.13, oodos issue 140) the busy pointer's shape for the card's pointer: the
                                       ;     hourglass, an I8 surface 16 x 16, held through the aperture,
K_H_PUSER       = $004E                ;     and a program's own arrow (CON_PTRSHAPE), held while it is copied in
K_H_SIX         = $004F                ;   (2.14, oodos issue 96) the terminal's sixel images (termsx.s), layer 1's,
K_H_SIXB        = $0050                ;     and the band being drawn, held through the aperture (one, the decoder's)
SB_ROWS         = 1000                 ; the lines kept (SB_PITCH bytes each, on the card)
; (2.12, oodos issue 93) The terminal's size: the screen (oodos issue 92: the console's mode's width and height, as the
; card's list gives them, video.s's vd_sw and vd_sh) divided by the font's cell, each way rounded down, and at most
; TZ_COLS x TZ_ROWS. The text surface, the view and the ring are I8 surfaces (a byte a pixel), so the card's COPY moves
; rows between them whatever their widths; a cell is 2 of those bytes.
TZ_CMIN         = 4                    ; a cell's width and height at least (the text layer's CELLW, CELLH)
TZ_COLS         = 160                  ; the most columns and rows the console keeps (its tables' and the ring's room:
TZ_ROWS         = 120                  ;   4 x 4 cells over 640 x 480)
SB_PITCH        = TZ_COLS * 2          ; a row of the ring: the widest row's bytes; a narrower row's rest 0 (shown blank)
SB_TEXT_SIZE    = TZ_COLS * TZ_ROWS * 2 ; the bar's cells: the largest screen's
KB_USBIEN       = USB_IRQ_KEY | USB_IRQ_MOUSE ; (2.10, oodos issue 74) the USB card's interrupts kept on whoever holds the
                                       ;   input: the console's keys, and the mouse for the wheel (kbd.s's sb_wheel)

; --- a register bit backplane.inc doesn't name -------------------------------------------------------------------
UART_LSR_TEMT   = $40                  ; LSR: the transmitter empty, its last bit sent
UART_IER_MODEM  = $08                  ; (P6b) IER: a modem line changed (MSR's deltas: COM2's CTS under flow control)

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
.global k_putc, k_puts, k_putf, k_crlf, k_hex, k_dec, k_dec32, k_halt, k_ms_start, k_ms_late, k_ms_read
.global con_init, vid_init, vid_end, g_vid, vd_up, scr_clear
.globalzp vb, sc_on, sc_cells, sc_top, sc_cur, sc_row, sc_col, cw_p, vd_ap
.global term_load, term_up, kt_dp_hdr, kt_dp_send, kt_dp_wait, kt_vd_use, kt_vd_do  ; (2.11) TERM.BIN
.global kt_vd_alloc, kt_vd_host, bin_load, vd_host
.global vd_alloc, vd_hcmd, vd_do, vd_use, vd_cerr, vd_caller, vd_unlock     ; (2.9) video.s, for font.s
.global fnt_init, fnt_end, fn_giveway, fn_mine, fn_conh, g_fnt              ; (2.9) font.s: group $05
.global dp_ready, dp_hdr, dp_do, dp_wait, dp_send, dp_cmd, dp_ev, dp_stat   ; (S12c) dp.s
.global dp_wq, dp_flg, dp_ok, dp_cansleep, dm_wait, dm_ien_on, dm_ien_off, dm_f, lk_call    ; (P6c) dp.s
.global vd_lk, sn_lk, fl_own, fl_take, fl_drop, sn_bells                     ; (P6c) video.s, sound.s, fload.s
.global fl_length, fl_feed, fl_fh, fl_left, fl_reg, fl_ch, fl_card, ofs_kcall  ; (S12e) fload.s, fs.s
.global fl_pos, fl_bg, fl_at, fl_stop                                        ; (2.18, oodos issue 285) fload.s
.global sn_fclose, th_kmake                                                  ; (2.18) sound.s, thread.s
.global k_outsay, k_outerr                                                  ; fs.s
.globalzp dpb
.global snd_init, snd_end, snd_bell, g_snd, sn_up                           ; (S12c) sound.s
.global snd_listen, sn_pass, sn_when                                          ; (S12e) sound.s
.global fault, fault_stuck
.global kr_hdr, kr_cards, kr_n
.globalzp kp_str, k_tmp, k_t0, k_num, k_n32
.global k_spurious, k_ms, k_ticks, k_ticks_read
.global irq_init, irq_register, irq_remove, irq_unclaimed, irq_count, k_silence, k_quiet, irq_report, k_polled
.global kbd_init, kbd_banner, k_key, k_keyhit, k_klost
.global k_irqh, k_idp, k_unclaimed, k_unc_total, k_unc_new
.global time_init, t_flags, k_tick_late
.global rt_init, rt_banner, rt_now, rt_rec, rt_ok, ktf_time, os_time_get, os_time_set
.global mem_init, mem_alloc, mem_take, mem_free, mem_free_owner, mem_avail
.global mem_alloc_in, mem_free_prog, mem_largest, mem_held, mh_pages, mh_blocks, mh_bpages    ; (S12f) mem.s
.global mem_mine                                                                         ; (2.14) mem.s
.global mem_pin, mem_unpin, b0_held                                                      ; (2.18) mem.s
.global g_mem                                                                ; (S12f) memgrp.s: group $02
.global b0_alloc, b0_alloc_priv, b0_free, b0_free_owner, b0_avail, k_owner_free
.global m_pages, m_used, m_n, m_runs, b0_own, b0_len, b0_used, b0_shr
.global k_ncpus: far                   ; (2.14, oodos issue 186) the CPUs brought up, in FARBSS (proc.s)
.global proc_init, k_procs, k_cur, k_prog, k_fstk, k_fstop, k_cpu, k_lock, k_lockheld, k_guardhalt
.global k_cpu1, k_smp, k_nbrev, cpu1_init, k_lockwait, k_lockspin, k_ilkheld ; (oodos issue 251) proc.s, boot.s
.global ilt_irq, ilt_kbd, ilt_input, ilt_time, ilt_rtc, ilt_sd, ilt_sound, ilt_serial, ilt_com1, ilt_dma, ilt_sched
.global ilu_irq, ilu_kbd, ilu_input, ilu_time, ilu_rtc, ilu_sd, ilu_sound, ilu_serial, ilu_com1, ilu_dma, ilu_sched
.global ilf_sched, k_ilk
.global cpu1_start, cpu1_main, cpu1_entry, cpu1_free, k_idlemask, k_ipireq, k_c1up, k_c0halt ; (oodos issue 252) smp.s,
.global k_c1init_l, k_c1free_l, k_irqreg_l, k_msread_l, k_kick, k_ipicpu, k_romgo, f_solo     ;   proc.s, sched.s, boot.s
.global k_freport, k_c1kw, k_c1ipi, c1_watch, k_irqrem_l, k_ready_l ; (reviews R259-1, R259-2)
; (oodos issue 252) CPU 1's requests of CPU 0, by the IPI (k_ipireq; smp.s's ipi_h)
IPQ_HALT        = 1                    ; a fault in the kernel on CPU 1: CPU 0 stops (boot.s's f_solo)
IPQ_MON         = 2                    ; leaving to the ROM's monitor from CPU 1 (oscall.s's k_romgo): CPU 0 makes it
IPQ_COLD        = 3                    ;   or its cold start
K_C1WAIT        = 5                    ; (review R259-1) CPU 0's ticks CPU 1 has to take an IPI to end a process
.global k_fstkhalt                     ; (DS2) boot.s, for fs.s
.global os_entry, os_ret, brk_idle, brk_note, k_kflush, k_brk2, sys_start, kc_key, nmi_k, trap_k, k_oserr, k_brk, oc_fn, k_flush
.global prog_start, prog_guard, prog_end, k_main, k_tkind                       ; (P2) oscall.s, boot.s
.global k_start, k_first, k_sleep, k_wake, k_switch, k_switch_away, k_idle, k_collect, k_reap, k_runwait ; (P2) sched.s
.global k_guard, k_rec, k_rqh, k_rqt, k_rqcur, k_place, k_trace, k_tri, k_nsw, k_why, k_migrate
.global k_iexit, k_tick, k_sleept, k_dl, k_yield, k_ready, k_fg, k_setfg, k_mark, k_keywake, k_ended ; (P3) sched.s
.global k_fgv, k_fgsh, k_wchild                                          ; (2.13, oodos#158) sched.s
.global kb_drop, in_vt, in_sown, in_skinds, in_takes, in_sndt, k_vtpark       ; (2.13, oodos#158) kbd.s, input.s, oscall.s
.global k_keywakt                       ; (2.13) sched.s
.global k_desc, k_live
.global k_sleepu, k_sleepio, k_wakeq, k_up                                    ; (P5) sched.s
.global k_unhold, k_giveup, k_mslow, vd_owner, sn_owner                       ; (P6d) sched.s, video.s, sound.s
.global k_sleepc, k_sleepct, k_sltake, k_sltakei, k_sldrop, k_nslp, k_dlin, k_slockheld ; (P6b) sched.s, boot.s
.global c1_tx, c1_ier, cl_own, cl_n, c_leave, con_out, con_write              ; (P6b) console.s
.global con_ewrite, cf_get                                                    ; (P8) console.s
.global k_park                                                                ; (build 42) oscall.s
.global kb_on, kb_have, os_waitc                                                       ; (P6b) kbd.s, oscall.s
.global fk_take, fk_drop, fk_own, fk_n                               ; (P5) fs.s
.global os_wait, os_yagain, prog_killed, kq_head, kq_tail                  ; (P3) oscall.s, kbd.s
.global th_start_h, th_exit_h, th_join_h, th_self_h, th_wait_h, th_wake_h, th_exit2, th_endp, th_lend, th_ticks, th_sum ; (2.17) thread.s
.global th_ret, k_cause, k_tpc, k_tpbr                                                     ; (2.17) oscall.s
.global ofs_load, fs_h, ofs_end, kf_alloc, kf_free, kf_own, ofs_up, ofs_busy, ofs_dp, ofs_dbr, ofs_pages, ofs_enter, ofs_res
.global g_proc, ld_args, os_status, os_notice, os_monitor, os_reboot, k_leave, k_notices
.global s_console: far, s_brk_one: far, s_brk_mon: far ; (2.14, oodos issue 171) FARRO's, bank 2's
.global dm_init, dm_probe, dm_alloc, dm_free, dm_free_owner, dm_avail, dm_units, dm_own, dm_len, dm_used
.global blk_init, blk_read, blk_write, blk_barrier, blk_flush, blk_info, blk_mount, blk_unmount, blk_idle
.global blk_banner, bkf_read, bkf_write, bkf_barrier, bkf_flush, bkf_info, bkf_mount, bkf_unmount
.global k_copy, bc_n, bc_base, bc_space, bc_lost, bc_chg, bc_wpn
.global sd_init, sd_ident, sd_read, sd_write, sd_flush, sd_mount, sd_unmount, sd_take_change, sr_list
.global sd_dmh, sd_state, sd_chg, sd_wide, sd_swapped, sd_secs, sd_uf, sd_known, sd_lerr
.global sd_id: far                     ; (2.10) IDENTIFY's sector, in FARBSS: for OS_CARDS
; (S12a) the device groups: dev.s's shared code, input.s's, time.s's and serial.s's
.global dev_end, dv_id, dv_claim, dv_mine, dv_block, dv_buf
.global ap_call, ap_end                                                  ; (2.14, oodos issue 13) ooap.s: group $15
.global w_apend, ap_lk, ap_dmw, ap_fll, ap_flf, ap_mml, ap_msr, ap_gvu, ap_mpn    ; (2.18, oodos issue 272) oscall.s's, for it
.globalzp dv_p, dv_q
.global in_open, in_close, in_read, in_flush, in_status, in_enable, in_config, in_end, in_service, in_char, in_own
.global kb_event, con_clear                                              ; (2.8) kbd.s, console.s
.global sb_run, sb_off, sb_up, sb_req, sb_end, sb_back, con_forget       ; (2.10) console.s: the scrollback
.global c_bel                                                               ; (2.11) console.s, for term.s
.global sc_ncol, sc_nrow, sc_pitch, sc_cw, sc_ch, sc_th, tz_w, tz_h, tz_font, tz_bad ; (2.12) console.s: the size
.global con_ptrshape, h_err                                             ; (2.13) console.s, term.s
.global con_size, con_cells, con_pointer, cz_note, cz_byte, w_cfont, kt_vd_hcmd, cl_take, cl_drop, sc_mul, fn_con8 ; (2.12)
.global vd_sw, vd_sh                                                     ; (2.12, oodos issue 92) video.s: the console's mode's size
.global vd_hw                                                            ; (2.13) video.s: the card's cursor and pointer
.global hw_regs: far                                                     ;   and their registers ((2.14) FARRO's)
VD_HW_SIZE      = 19                   ; (2.13) vd_hw's bytes: CURCTL to CURCOL (9), then PTRCTL to PTRIMG's high (10)
VD_HW_PTR       = 9                    ;   the pointer's first, PTRCTL
.global w_cscr                                                           ; (2.12, oodos issue 121) video.s: CON_SCREEN
.global t_alt, t_c1x, t_ans, t_ansn, kq_ans, kt_kq_ans                     ; (2.13, oodos#132, #95) term.s and kbd.s
.global c1_head, c1_tail, c1_want, c1_ok, cz_ans, c1_res, te_c1              ; (2.14, oodos#159) console.s, termc1.s
.global kt_sleepc, kt_sleept, kt_c1lk, kt_cwdrop, kt_msread, kt_malloc, kt_mfree
.global c1_rb: far, kq_buf: far
.global vt_show, vt_at, vt_req, vt_back, vt_sw, vt_open, vt_unback       ; (2.13, oodos#158) console.s: the terminals
.global vd_lock                                                          ; (2.13, oodos#158) video.s, for run.s's vt_go
.global tr_cl                                                            ; (2.13, oodos#158) run.s, for sched.s's k_fgbit
.global sb_wheel                                                         ; (2.10) kbd.s: the wheel's, for input.s
.globalzp sb_bar
.global dp_kind, dp_nosl                                                 ; (2.10) dp.s, for console.s
.global in_wait                                                              ; (interface 4) input.s
.global in_kinds, in_flags, in_sound                                                 ; (S12e) input.s
.global tm_open, tm_close, tm_getms, tm_ticks, tm_sleep, tm_info, tm_end
.global sio_open, sio_close, sio_config, sio_read, sio_write, sio_status, sio_end, sio_irq, so_own
.global so_lcr, so_dll, so_dlm, so_mcr, so_flow, so_held, so_ier, so_th, so_tt, so_want, kt_srel ; (2.14) term.s's COM2
.global so_tb: far
.global dr_head, dr_tail, dr_to, kt_wake, kt_putc, kt_okc, dbg_h         ; (2.14, oodos issue 169) the debug channel
.global dg_c1fs                         ; (2.14, oodos issues 169 and 159) term.s, termc1.s
.global x_ok, x_pend, x_l1f, x_ctl, c_skip, cw_n ; (2.14, oodos issue 96) termsx.s's, and console.s's for TC_SIXF
.global dr_rb: far, ds_left: far, ds_b: far                             ; (2.14, oodos issue 182: ds_)
.global kb_poll, kb_usbid, kb_usbcaps, prog_break
.global c1_kend, c_out                                                   ; (2.14, oodos#174) kbd.s, console.s
.globalzp cp_src, cp_dst, cp_len, sr_unit, sr_lba, sr_n, sp_path, sp_flags
.global k_setft, k_oncom, tr_sh                                         ; (2.13, oodos#95) sched.s, console.s, run.s
