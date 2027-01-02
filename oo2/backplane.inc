; Ported from oo-1 v1.0.1 on 2026-12-02 as the OO-2's starting point. Where it differs from the owner's kickoff of
; 2026-12-02, the kickoff stands.
;
; The rule: a change that defines registers changes this file and hw/design.md in the same branch, and every name in
; one is in the other's text, except the OOAP_ names past the module's own (OOAP, OOAP_ID, OOAP_ID_V1, OOAP_DEVICE):
; they are ooap's contract (a), its contracts/host.md, not hw/design.md's (hw/design.md, "The OO-AP").
;
; Which parts are the OO-2's. The register map was rewritten with hw/design.md, batch by batch (the spec's six
; batches, 2026-12-02):
;   - OO-2 (batch 1, 2026-12-02): the memory map and the clock, the first part below. Every name in it is in
;     hw/design.md's text. The windows (WIN0-WIN3, VEC, WIN0H-WIN3H, VECH, MAP), the window shadow (SHCTL-SHEXIT),
;     the window bits and the OO-1's aperture addresses are deleted.
;   - OO-2 (batch 2, 2026-12-02, the owner's dispositions the same day): the north bridge, the interrupt poll's bits and the DMA
;     controller, in the same part, at their OO-2 blocks (IO_BASE + module ID x $1000). Every name in it is in
;     hw/design.md's text. The common hole (HOLE), WAIT0-WAIT3 and the OO-1's bridge and controller IDs are deleted.
;   - OO-2 (batch 3, 2026-12-02, the owner's dispositions the same day): the device protocol's offsets and values (DP_), in the
;     same part, after DMA. Every name in it is in hw/design.md's text.
;   - OO-2 (batch 4, 2026-12-02, the owner's dispositions the same day): the video card (VIDEO_) and the sound card
;     (SOUND_), on the device protocol, rewritten in place below, each headed so, at their OO-2 blocks (IO_BASE + ID x
;     $1000). Every name in them is in hw/design.md's text. Revision 2's slots, port and MEMSIZE, and sound revision
;     3's own registers, device commands and protocol-level codes (now the DP_ names), are deleted.
;   - OO-2 (batch 5, 2026-12-02, the owner's dispositions the same day): the other cards, after the second rule,
;     rewritten in place, each headed so, at their OO-2 blocks (IO_BASE + ID x $1000, the OO-1's 128 bytes first): the
;     Apple IIe images (in flash pages), the serial card and its VIA (module 6), the USB card (B), the SD card (7), the
;     Disk II (C), the Console card (E), and the OO-AP (module 5, at the end, on the device protocol). Every name in
;     them is in hw/design.md's text, but the OO-AP's register and command names, which are ooap's contract (a).
;     IIE_CHARS_BLOCK, SD_ZP and the OO-1's USB_ID_V1, SD_ID_V1 and CONSOLE_ID_V1 are deleted. No part of this file
;     is still the OO-1's.
;   - OO-2 (the dual-816 CPU card, 2026-12-26, oo-2 issue 55): the north bridge's revision 6 (NB_ID_V6, the
;     registers at NB + $40-$4F and their values) and the DMA controller's revision 5 (DMA_ID_V5), in the same part,
;     beside revision 5's and 4's, which the frozen kits oo2/0.1 to 0.15 keep. Every name in it is in hw/design.md's
;     text. Nothing is deleted.
;   - OO-2 (the multiplier and divider, 2026-12-31, oo-2 issue 74): the north bridge's revision 7 (NB_ID_V7, the
;     unit's block at NB + $100-$131 and its values), in the same part, after revision 6's, which kit oo2/0.16 keeps.
;     Every name in it is in hw/design.md's text. Nothing is deleted.
;   - OO-2 (the cards' 32 MB and the video firmware 1.2, 2027-01-01, oo-2 issues 39, 40, 42, 51 and 67): the video
;     card's SCOLS and its entry's fields (VIDEO_SCOLS, VIDEO_SC_*), DP_FEATURES byte 3's VIDEO_F3_SCOLS, and the
;     sound card's SOUND_FT2_LONG, in their cards' parts. No registers are added. Every name in it is in
;     hw/design.md's text. Nothing is deleted.

; ---------------------------------------------------------------------------------------------------------------
; OO-2 (batch 1): the memory map (hw/design.md, "Memory"). One flat 24-bit map: the CPU's address is the physical
; one in native mode. Decided by the owner, 2026-12-02 (batch 1's dispositions).
RAM_SIZE        = $1000000             ; 16 MB of RAM, the standard; the CPU sees $000000-$EFFFFF of it
TOPMB           = $F00000              ; the top megabyte: ROM, I/O and the aperture; the RAM under it is DMA's only
TOPMB_SIZE      = $100000
VIDEO_APERTURE  = $F00000              ; the video card's flat aperture, 512 KB, on a 512 KB boundary
VIDEO_APERTURE_SIZE = $80000
IO_BASE         = $F80000              ; the I/O region: 16 module IDs, 4 KB each (their layout: batches 2 and 3)
IO_SIZE         = $10000
TOPMB_FREE      = $F90000              ; reserved: nothing answers (reads $FF, writes lost)
TOPMB_FREE_SIZE = $30000
ROM_BASE        = $FC0000              ; the ROM's region, 256 KB: three slots and the fixed page; one wait state
ROM_SIZE        = $40000
ROM_SLOT0       = $FC0000              ; three 64 KB slots, each any flash page; their page registers: batch 2
ROM_SLOT1       = $FD0000
ROM_SLOT2       = $FE0000
ROM_SLOT_SIZE   = $10000
ROM_FIXED       = $FF0000              ; always flash page 0: the BIOS core (vectors for the boot shadow, the jump
                                       ;   table, interrupt entry, the page switch)
FLASH_SIZE      = $200000              ; the CPU card's flash: 2 MB, 32 pages; DMA reads any page directly
FLASH_PAGE_SIZE = $10000
BANK0_SYS       = $F800                ; bank 0's $F800-$FFFF: the system's (vectors at $FFE0-$FFFF, native stack,
                                       ;   interrupt entry)
APPLE_ROM       = $0EC000              ; Apple IIe mode: the IIe ROM image, $C000-$FFFF of bank $0E, write-protected
                                       ;   (its main and auxiliary memory are banks $00 and $01, as on the OO-1)

; OO-2 (batch 1): the clock (hw/design.md, "CPU and clocks"; hw/clock-8mhz.md). The CPU's clock in native mode,
; PHI2 in whole Hz: the Si5351A's 71.5909 MHz master / 7, exactly 112,500,000 / 11 Hz. The one copy the ROM and
; OODOS count time by: a delay loop's count, a cycle count that stands for a millisecond or a frame, derive from it.
; The emulator's is oo-2.machine's `clock cpu ticks=28`. A plain number, for the tools that read this file.
HZ              = 10227272

; OO-2 (batch 2, decided 2026-12-02): the north bridge (module D), its block at IO_BASE + $D000
; (hw/design.md, "The north bridge"). A module's block: the OO-1's 128 bytes of registers first, the ID byte at
; +$7F, the rest the device protocol's (batch 3). Every register takes the I/O wait state. SEC and MS0 latch,
; RNGDATA gives up its byte, and IRQWHO, IRQL and IRQH each make a poll cycle when read: read each with an 8-bit
; load (LDA, LDX, LDY), never a read-modify-write or a 16-bit read.
NB              = IO_BASE + $D000      ; $F8D000
NB_IVBASEL      = NB + $00             ; the IRQ vector table in bank 0: 16 entries of 4 bytes; bits 5-0 read 0
NB_IVBASEH      = NB + $01             ;   and high; reset $FF80 (the system area)
NB_IRQWHO       = NB + $02             ; read: the poll's answer, the interrupting ID first in priority (bits 3-0)
                                       ; NB + $03: free (EMUCTL, removed 2026-12-04): reads $FF, drops writes
NB_BOOTCTL      = NB + $04             ; bit 0 SHADOW: the boot shadow; write 0 to turn it off (1 is ignored)
NB_MODE         = NB + $05             ; bit 0 APPLE; bit 2 SNES, reserved (reads 0)
NB_STATUS       = NB + $06             ; BOOTSEL POWERON; bits 7-4 the revision
NB_RTCCTL       = NB + $07             ; the real-time clock: TICK TIE(0) ALARM . . LOST SET BUSY
NB_IRQL         = NB + $08             ; the interrupt poll, IDs 0-7: bit n 0 while ID n interrupts
NB_IRQH         = NB + $09             ;   IDs 8-F
NB_ROMPG0       = NB + $0A             ; the flash page slot 0 ($FC0000) shows, 0-31; reset 1
NB_ROMPG1       = NB + $0B             ;   slot 1's ($FD0000); reset 2
NB_ROMPG2       = NB + $0C             ;   slot 2's ($FE0000); reset 3
NB_ROMCTL       = NB + $0D             ; bit 0 FLWE: CPU writes reach the flash; reset 0
NB_SEC          = NB + $10             ; SEC-YEAR: the DS3231's $00-$06, BCD; reading SEC latches all seven and MSS
NB_MIN          = NB + $11
NB_HOUR         = NB + $12
NB_DAY          = NB + $13             ; day of the week, 1-7
NB_DATE         = NB + $14
NB_MONTH        = NB + $15             ; bit 7: the century
NB_YEAR         = NB + $16
NB_RTCREG       = NB + $17             ; a DS3231 register number: writing it reads the register...
NB_RTCDATA      = NB + $18             ; ...into here; writing here writes it. Wait for BUSY clear
NB_RNGST        = NB + $19             ; the random source: READY CHIP LOCKED FAULT . . . BUSY; write DRAW
NB_RNGCNT       = NB + $1A             ; the bytes in the pool, 0-32
NB_RNGDATA      = NB + $1B             ; the pool's next byte, taken by the read ($00 when empty)
NB_MSSL         = NB + $1C             ; ms into the DS3231's second, 0-999: low byte, from SEC's latch
NB_MSSH         = NB + $1D             ;   and high
NB_TBCTL        = NB + $28             ; the timebase: MSF OVR MSIE SYNC; write 1 to MSF, OVR to clear
NB_MS0          = NB + $29             ; the millisecond counter, low byte, live: reading it latches MS1-MS3, TBSUB
NB_MS1          = NB + $2A
NB_MS2          = NB + $2B
NB_MS3          = NB + $2C
NB_TBSUBL       = NB + $2D             ; native cycles since the tick, 0-10,227, from MS0's latch
NB_TBSUBH       = NB + $2E
NB_MIRCTL       = NB + $2F             ; MIRE MLATE . . . . . .: each tick asks channel 7 to write MS0-MS3
NB_TBDIVL       = NB + $30             ; the tick hook's divider: MSF every n-th tick, never at 0; low byte, held
NB_TBDIVH       = NB + $31             ;   and high: the write loads n and restarts the count
NB_ID           = NB + $7F
NB_ID_V5        = $D5                  ; module D, revision 5: the OO-2's north bridge

NB_IV_ENTRY     = 4                    ; IVBASE + NB_IV_ENTRY x ID: an ID's entry in the IRQ vector table
NB_IV_SPURIOUS  = $0F                  ; the entry given when no card answers the poll (ID F, never a card's)
NB_IRQWHO_NONE  = $80                  ; IRQWHO: no card interrupting
NB_BOOT_SHADOW  = $01                  ; BOOTCTL: the boot shadow is on
NB_MODE_APPLE   = $01                  ; MODE: enter Apple IIe mode (only a hard reset leaves)
NB_STATUS_BOOTSEL = $01                ; STATUS: started from RAM (the bus spy loaded it)
NB_STATUS_POWERON = $02                ; STATUS: the last reset was the power-on one
NB_ROM_FLWE     = $01                  ; ROMCTL: CPU writes to the ROM's region reach the flash
NB_RTC_TICK     = $80                  ; RTCCTL: the second's read happened; write 1 to clear
NB_RTC_ALARM    = $20                  ; RTCCTL: the DS3231 flagged an alarm (A1F or A2F)
NB_RTC_LOST     = $04                  ; RTCCTL: the DS3231's oscillator stopped (OSF): set the time
NB_RTC_SET      = $02                  ; RTCCTL: write 1 to send SEC-YEAR to the DS3231 (reads 0)
NB_RTC_BUSY     = $01                  ; RTCCTL: the bridge is talking to the DS3231
NB_RNG_READY    = $80                  ; RNGST: the pool holds a byte
NB_RNG_CHIP     = $40                  ; RNGST: a chip answered at power-on
NB_RNG_LOCKED   = $20                  ; RNGST: its configuration is locked, so the bridge draws from it
NB_RNG_FAULT    = $10                  ; RNGST: the last draw failed three tries
NB_RNG_BUSY     = $01                  ; RNGST read: a draw under way
NB_RNG_DRAW     = $01                  ; RNGST write: clear FAULT, empty the pool and draw 32 fresh bytes
NB_TB_MSF       = $80                  ; TBCTL: a tick since the last acknowledge; write 1 to clear
NB_TB_OVR       = $40                  ; TBCTL: a tick came while MSF was set; write 1 to clear
NB_TB_MSIE      = $20                  ; TBCTL: MSF interrupts (ID $D, IRQH bit 5)
NB_TB_SYNC      = $10                  ; TBCTL: MSS is in step with the DS3231's second (read-only)
NB_MIR_MIRE     = $80                  ; MIRCTL: each tick requests the mirror (channel 7, CARD $0D)
NB_MIR_MLATE    = $40                  ; MIRCTL: a tick came while the last request still waited; write 1 to clear

; OO-2 (the dual-816 CPU card, 2026-12-26): the north bridge's revision 6 (hw/design.md, "Revision 6: the dual-816
; card's registers"). Revision 5 reads $FF at $40-$4F. On revision 6 the bridge's own registers take no wait state and
; never reach the backplane. LOCK0-LOCK3 take their lock when read: read each with an 8-bit load, never a
; read-modify-write or a 16-bit read. IVBASE, TBCTL's MSF, OVR and MSIE, and the latches behind MS0 and SEC have a
; copy for each CPU at the same address.
NB_CPUID        = NB + $40             ; read: the reading CPU's number, 0 or 1; no side effect
NB_CPUCTL       = NB + $41             ; PARKED SEEN . . . . PARK1 RUN1; reset $00
NB_START1L      = NB + $42             ; CPU 1's start address in bank 0, given as its reset vector: low byte
NB_START1H      = NB + $43             ;   and high; reset $0000
NB_IPI          = NB + $44             ; write: bit n interrupts CPU n; read: bit 0 the reader's own pending IPI
NB_IPIACK       = NB + $45             ; write: any value clears the reader's own IPI
NB_ROUTEL       = NB + $46             ; bit n: module ID n's interrupt to CPU 1, not CPU 0; IDs 0-7
NB_ROUTEH       = NB + $47             ;   IDs 8-F; ROUTEL bit 0 (ID 0), ROUTEH bit 5 (ID D) do nothing; reset 0
NB_LOCK0        = NB + $48             ; read: take the lock, $00 the reader has it, $01 it was held; write: drop it
NB_LOCK1        = NB + $49
NB_LOCK2        = NB + $4A
NB_LOCK3        = NB + $4B
NB_MEMMODEL     = NB + $4C             ; read: the memory model (NB_MEMMODEL_COHERENT)
NB_MONSEL       = NB + $4D             ; whose RAM and flash cycles the backplane shows as exact copies
NB_PRIVPGL      = NB + $4E             ; the private page: bit 0 NB_PRIVPG_ON, bits 7-1 A9-A15 of an even page
NB_PRIVPGH      = NB + $4F             ;   and A16-A23; CPU 1's cycles to it go to the next page; reset $0000, off
NB_ID_V6        = $D6                  ; module D, revision 6: the dual-816 CPU card's north bridge
NB_CPU_RUN1     = $01                  ; CPUCTL: CPU 1 out of reset
NB_CPU_PARK1    = $02                  ; CPUCTL: stop CPU 1 at a cycle boundary, outside a lock
NB_CPU_SEEN     = $40                  ; CPUCTL read: CPU 1 has fetched its reset vector since RUN1 was set
NB_CPU_PARKED   = $80                  ; CPUCTL read: CPU 1 has stopped
NB_IPI_CPU0     = $01                  ; IPI write: interrupt CPU 0
NB_IPI_CPU1     = $02                  ; IPI write: interrupt CPU 1
NB_LOCK_TAKEN   = $00                  ; LOCK0-LOCK3 read: the reader now holds the lock
NB_LOCK_HELD    = $01                  ; LOCK0-LOCK3 read: it was held already
NB_MEMMODEL_COHERENT = $01             ; MEMMODEL: one uncached store, coherent; no flush or barrier
NB_MONSEL_NONE  = $00                  ; MONSEL: no copies; both CPUs at full speed
NB_MONSEL_CPU0  = $01                  ; MONSEL: exact copies of CPU 0's RAM and flash cycles, CPU 0 waiting for each
NB_MONSEL_CPU1  = $02                  ; MONSEL: the same, of CPU 1's
NB_PRIVPG_ON    = $01                  ; PRIVPGL: the private page is on

; OO-2 (the multiplier and divider, 2026-12-31): the north bridge's revision 7 (hw/design.md, "Revision 7: the
; multiplier and divider"). Revisions 5 and 6 read $FF at $100 up; find it by NB_ID >= NB_ID_V7. Unsigned, at a width
; N of 16, 32 or 64 bits, little-endian. No side effects on read: 16-bit loads and stores work. Writing B's high byte
; at the width (NB_MDB + N/8 - 1) starts the operation; a cycle to the block while one runs waits by RDY. One copy for
; each CPU at the same address: use it with interrupts off, from the first operand's write to the last result's read.
NB_MDA          = NB + $100            ; operand A, 16 bytes: the multiplicand (its low N bits), the dividend (low 2N)
NB_MDB          = NB + $110            ; operand B, 8 bytes: the multiplier or the divisor (low N bits); see the start
NB_MDP          = NB + $120            ; read: the product, 2N bits; bytes past it read 0
NB_MDQ          = NB + $120            ; read: the quotient, N bits; all ones after DZ or OVF
NB_MDREM        = NB + $128            ; read: the remainder, N bits; A's low N bits after DZ, 0 after OVF
NB_MDCTL        = NB + $130            ; DIV . . . . . WIDTH(2); read at the start; reset $00
NB_MDST         = NB + $131            ; read: . . . . . . OVF DZ, of the last operation; each start clears them
NB_ID_V7        = $D7                  ; module D, revision 7: revision 6 with the multiplier and divider
NB_MD_WIDTH     = $03                  ; MDCTL: the width's bits
NB_MD_W16       = $00                  ; MDCTL: 16 bits
NB_MD_W32       = $01                  ; MDCTL: 32 bits
NB_MD_W64       = $02                  ; MDCTL: 64 bits
NB_MD_MUL       = $00                  ; MDCTL: multiply
NB_MD_DIV       = $80                  ; MDCTL: divide
NB_MD_DZ        = $01                  ; MDST: the last operation divided by 0
NB_MD_OVF       = $02                  ; MDST: the last divide's quotient didn't fit in N bits

; OO-2 (batch 2, decided 2026-12-02): the interrupt poll's bits (hw/design.md, "Interrupts"). Each card answers on D(ID):
; IRQL bit n is ID n, IRQH bit n ID 8 + n; 0 = interrupting. The same bits as the OO-1's.
NB_IRQ_VIA      = $40                  ; IRQL bit 6, ID 6: the serial card (its UARTs, LPT or VIA)
NB_IRQ_DMA      = $01                  ; IRQH bit 0, ID 8: the DMA controller's terminal counts
NB_IRQ_VIDEO    = $02                  ; IRQH bit 1, ID 9: the video card
NB_IRQ_SOUND    = $04                  ; IRQH bit 2, ID A: the sound card
NB_IRQ_USB      = $08                  ; IRQH bit 3, ID B: the USB card
NB_IRQ_NB       = $20                  ; IRQH bit 5, ID D: the north bridge (TBCTL's MSF)
NB_IRQ_IPI      = $01                  ; IRQL bit 0, ID 0: the reader's own IPI (north bridge revision 6, 2026-12-26)

; OO-2 (batch 2, decided 2026-12-02): the DMA controller (module 8), on the CPU card, its block at IO_BASE + $8000
; (hw/design.md, "DMA"). Revision 3's map: channel n's registers at DMA + $10 n, so channel n's register is
; DMA_ADDR + DMA_Bn (or DMA_ADDR,X with X = DMA_Bn); the shared ones in the spare bytes. New: ASPACE and DSPACE,
; each side's space (the CPU's view, the RAM under the top megabyte by /TOPRAM, or the flash).
DMA             = IO_BASE + $8000      ; $F88000
DMA_ADDR        = DMA + $00            ; channel 0's address (the source), 24 bits; + DMA_Bn for channel n
DMA_ASPACE      = DMA + $03            ; ADDR's space: DMA_SP_RAM, DMA_SP_FLASH; 0 the CPU's view
DMA_COUNT       = DMA + $04            ; bytes to move, 0 = 65,536; reads what is left
DMA_MODE        = DMA + $06
DMA_CTRL        = DMA + $07
DMA_DEST        = DMA + $08            ; memory to memory: the destination, 24 bits
DMA_DSPACE      = DMA + $0B            ; DEST's space: DMA_SP_RAM (DMA never writes the flash)
DMA_CARD        = DMA + $0C            ; bits 3-0 the module the channel serves (DMA_NONE: none), bit 4 WIDE
DMA_STATUS      = DMA + $0D            ; bit n: channel n's terminal count; write 1s to clear
DMA_ABORT       = DMA + $0E            ; bit n stops channel n
DMA_REQ         = DMA + $0F            ; bit n: channel n's module asked at the last poll
DMA_IEN         = DMA + $1D            ; bit n: channel n's terminal count interrupts (/IRQ while STATUS AND IEN)
DMA_ACTIVE      = DMA + $1E            ; bit n: channel n's ENABLE (read only)
DMA_CONTROL     = DMA + $7E            ; master enable (bit 0), BURST (bits 4-6)
DMA_ID          = DMA + $7F
DMA_ID_V4       = $84                  ; module 8, revision 4: the OO-2's controller
DMA_ID_V5       = $85                  ; module 8, revision 5: the dual-816 card's, alongside the CPUs (2026-12-26)
DMA_BLOCK       = $10                  ; a channel's block
DMA_B0          = $00                  ; + a register's name: channel n's
DMA_B1          = $10
DMA_B2          = $20
DMA_B3          = $30
DMA_B4          = $40
DMA_B5          = $50
DMA_B6          = $60
DMA_B7          = $70

DMA_SP_RAM      = $01                  ; ASPACE, DSPACE: the top megabyte's addresses are the RAM under it
DMA_SP_FLASH    = $02                  ; ASPACE: a 21-bit offset into the flash, the page in bits 20-16
DMA_DEMAND_IN   = $01                  ; MODE: demand mode, card to memory
DMA_DEMAND_OUT  = $05                  ; MODE: demand mode, memory to card
DMA_BLOCK_IN    = $02                  ; MODE: block, card to memory (once a request or REQ starts it)
DMA_BLOCK_OUT   = $06                  ; MODE: block, memory to card
DMA_M2M         = $0A                  ; MODE: memory to memory, block (the CPU waits)
DMA_MIRROR      = $42                  ; MODE: block, card to memory, AUTO: channel 7's millisecond mirror
DMA_DEC         = $10                  ; MODE: the addresses step down, not up
DMA_HOLD        = $20                  ; MODE: the source address holds still (a fill)
DMA_ENABLE      = $01                  ; CTRL
DMA_GO          = $03                  ; CTRL: ENABLE + REQ
DMA_ON          = $71                  ; CONTROL: master enable, no burst limit
DMA_MASTER      = $01                  ; CONTROL: master enable
DMA_CH0         = $01                  ; ABORT, STATUS, REQ, IEN, ACTIVE: channel 0, the SD card's
DMA_CH1         = $02                  ; channel 1, the video card's DP_DATA
DMA_CH2         = $04                  ; channel 2, the sound card's
DMA_CH3         = $08                  ; channel 3, memory to memory
DMA_CH4         = $10                  ; channels 4-7: free (7 the mirror's when MIRCTL asks)
DMA_CH5         = $20
DMA_CH6         = $40
DMA_CH7         = $80
DMA_ALL         = $FF                  ; ABORT, STATUS, IEN: every channel
DMA_NONE        = $08                  ; CARD: no module (the controller's own ID, which never asks)
DMA_WIDE        = $10                  ; CARD: 16-bit transfers
DMA_MOD_SD      = $07                  ; CARD: the module channel 0 serves at reset, the SD card
DMA_MOD_VIDEO   = $09                  ;   channel 1's, the video card
DMA_MOD_SOUND   = $0A                  ;   channel 2's, the sound card (channels 3-7: DMA_NONE)
DMA_MOD_NB      = $0D                  ;   the north bridge's: channel 7's internal line (the mirror)

; OO-2 (batch 3, decided 2026-12-02, the owner's dispositions): the device protocol (hw/design.md, "The device protocol"),
; for the smart cards (video, sound, and later Ethernet and the OO-AP). Every name is an offset into a card's 4 KB
; block, or a value: a protocol card n's register is IO_BASE + n * IO_BLOCK + DP_name, or DP_name,X with the data
; bank at $F8 and X = n * IO_BLOCK. +$000-$07F stay the card's own registers (the ID at +$07F).
IO_BLOCK        = $1000                ; a module's block: module n's at IO_BASE + n x IO_BLOCK
IO_FWMAJ        = $07C                 ; a register card's firmware's major version; IO_FW_NONE: no version registers
IO_FWMIN        = $07D                 ;   its minor version (when IO_FWMAJ isn't IO_FW_NONE)
IO_FWFEAT       = $07E                 ;   its features, bits 0-6 by card type; bit 7 IO_FWF_MORE (reserved, 0)
IO_ID           = $07F                 ; a module's ID byte, in its block: card type and board revision; $FF an empty slot
IO_FW_NONE      = $FF                  ; IO_FWMAJ: the card's firmware predates the registers, or it has none
IO_FWF_MORE     = $80                  ; IO_FWFEAT: reserved, 0 (more features at +$07B, when it is ever set)
DP_MAGIC        = $080                 ; 2 bytes, "DP" ($44 $50): a protocol card; $FF $FF on any other card
DP_VERSION      = $082                 ; the protocol's version: DP_VERSION_1
DP_CLASS        = $083                 ; DP_CLASS_*: what kind of device
DP_VENDOR       = $084                 ; 2 bytes: who designed the card (DP_VENDOR_OO)
DP_DEVICE       = $086                 ; 2 bytes: the vendor's number for the design
DP_HWREV        = $088                 ; the board's revision
DP_QUEUES       = $089                 ; the queue pairs, a bit each: $01 in version 1
DP_FWVER        = $08A                 ; 2 bytes: the running firmware's version, major then minor
DP_FWBUILD      = $08C                 ; 2 bytes: its build
DP_FWSLOT       = $08E                 ; DP_FW_*: which image runs, one pending, a fallback
DP_MEMSIZE      = $090                 ; 2 bytes: card memory in 64 KB units (512: 32 MB; 128, 8 MB, to kit 0.17)
DP_TIME         = $094                 ; 4 bytes: the card's ms count; reading +0 latches +1-3
DP_FEATURES     = $098                 ; 8 bytes: bytes 0-1 the protocol's (DP_F_*), 2-7 the class's
DP_CTRL         = $0A0                 ; DP_CTRL_*
DP_STATUS       = $0A1                 ; DP_ST_*
DP_ERROR        = $0A2                 ; why the command ring stopped (DP_ST_CMDERR): a DP_E_* code
DP_IEN          = $0A3                 ; DP_IRQ_*: the interrupts on
DP_ISR          = $0A4                 ; DP_IRQ_*: pending; write 1s to clear XDONE-CMDERR (EVT, OWN levels)
DP_XDIR         = $0A5                 ; the open transfer's direction: DP_X_*
DP_XTAG         = $0A6                 ; the tag of the command that opened it
DP_XLEFT        = $0A8                 ; 4 bytes: what it still wants or has; reading +0 latches +1-3
DP_DATA         = $0AC                 ; 2 bytes: the transfer's data, a byte at +0 or a word at +0-1; DMA's port
DP_CMDHEAD      = $0B0                 ; 2 bytes, the host's: writing the high byte is the doorbell
DP_CMDTAIL      = $0B2                 ; 2 bytes, the card's: reading +0 latches +1
DP_EVTHEAD      = $0B4                 ; 2 bytes, the card's: reading +0 latches +1
DP_EVTTAIL      = $0B6                 ; 2 bytes, the host's: writing the high byte gives the room back
DP_CMDRING      = $400                 ; the command ring, written by the host
DP_CMD_SIZE     = $400                 ;   1 KB
DP_EVTRING      = $800                 ; the event ring, written by the card
DP_EVT_SIZE     = $800                 ;   2 KB
                                       ; (+$0C0-$0FF a second queue's registers and +$100-$3FF reserved: read 0)

DP_MAGIC_V      = $5044                ; DP_MAGIC read as a word
DP_VERSION_1    = 1
DP_VENDOR_OO    = $4F4F                ; "OO": the OO-2's own cards
DP_CLASS_VIDEO  = 1
DP_CLASS_SOUND  = 2
DP_CLASS_NET    = 3
DP_CLASS_MATH   = 4                    ; a coprocessor: the OO-AP
DP_FW_B         = $01                  ; FWSLOT: image B runs (0: A)
DP_FW_PENDING   = $40                  ; FWSLOT: the other image is marked to boot next
DP_FW_FELLBACK  = $80                  ; FWSLOT: the marked image failed; this one came up instead
DP_CTRL_DRQ     = $01                  ; CTRL: DP_DATA asks for DMA while a transfer is open and it can move a byte
DP_CTRL_XABORT  = $02                  ; CTRL, a strobe: the open transfer ends now
DP_CTRL_FWRESTART = $40                ; CTRL, a strobe: the firmware starts again (card memory emptied)
DP_CTRL_RESET   = $80                  ; CTRL, a strobe: as /RESET (rings emptied, memory kept)
DP_ST_READY     = $01                  ; STATUS: the firmware is up
DP_ST_EVT       = $02                  ; STATUS: an event waits
DP_ST_XFER      = $04                  ; STATUS: a transfer is open
DP_ST_DATA      = $08                  ; STATUS: DP_DATA can move a byte now
DP_ST_EVLOST    = $10                  ; STATUS: events are being dropped
DP_ST_CMDERR    = $20                  ; STATUS: the command ring is stopped (DP_ERROR)
DP_ST_FWBUSY    = $40                  ; STATUS: the card is writing its flash
DP_ST_IRQ       = $80                  ; STATUS: the card is interrupting
DP_IRQ_EVT      = $01                  ; IEN, ISR: events waiting (a level)
DP_IRQ_XDONE    = $02                  ; IEN, ISR: a transfer's last byte
DP_IRQ_CMDROOM  = $04                  ; IEN, ISR: room in the command ring after it was full
DP_IRQ_READY    = $08                  ; IEN, ISR: the firmware came up
DP_IRQ_CMDERR   = $10                  ; IEN, ISR: the command ring stopped
DP_IRQ_OWN      = $80                  ; IEN, ISR: the card's own registers interrupt (a level)
DP_X_NONE       = 0                    ; XDIR: no transfer
DP_X_IN         = 1                    ; XDIR: to the card (DMA memory to card)
DP_X_OUT        = 2                    ; XDIR: from the card (DMA card to memory)

DP_CR_OP        = 0                    ; a command record: the opcode
DP_CR_LEN       = 1                    ;   the arguments' bytes, 0-252
DP_CR_TAG       = 2                    ;   the host's tag, 1-255 (0 none)
DP_CR_FLAGS     = 3                    ;   DP_CF_*
DP_CR_ARGS      = 4                    ;   the arguments
DP_CR_HDR       = 4
DP_ER_KIND      = 0                    ; an event record: the kind
DP_ER_LEN       = 1                    ;   the payload's bytes, 0-248
DP_ER_TAG       = 2                    ;   the command's tag (0 none)
DP_ER_STATUS    = 3                    ;   0 or a DP_E_* code
DP_ER_STAMP     = 4                    ;   4 bytes: DP_TIME when it happened
DP_ER_DATA      = 8                    ;   the payload
DP_ER_HDR       = 8
DP_ALIGN        = 4                    ; every record starts on a 4-byte boundary
DP_REC_MAX      = 256                  ; the longest record, header included
DP_WRAP         = $FF                  ; at a record's +0: the rest of the ring is unused, go on at 0
DP_CF_QUIET     = $01                  ; FLAGS: no reply unless it fails
DP_CF_FENCE     = $02                  ; FLAGS: wait until every command before has finished

DP_NOP          = $00                  ; the protocol's commands, $00-$1F ($20-$EF the class's)
DP_IDENTIFY     = $01                  ;   reply: DP_IDENT_LEN bytes
DP_STOP         = $02
DP_FREEALL      = $03
DP_EVENTS       = $04                  ;   +0-1 the event groups wanted
DP_SELFTEST     = $05
DP_CHECKSUM     = $06                  ;   a handle's bytes' CRC-32
DP_FW_BEGIN     = $08                  ;   +0-3 the image's length: a transfer opens
DP_FW_COMMIT    = $09                  ;   DP_EV_FWRESULT follows
DP_MEM_ALLOC    = $10                  ;   +0-1 the handle, +2-5 the size, +6 DP_MA_*
DP_MEM_FREE     = $11
DP_MEM_INFO     = $12
DP_MEM_WRITE    = $13                  ;   +0-1 the handle, +2-5 the offset, +6-9 the length: a transfer opens
DP_MEM_READ     = $14                  ;   the same, out of the card
DP_MEM_COPY     = $15
DP_MEM_FILL     = $16
DP_MEM_HOST     = $17                  ;   reply: the handle's aperture address and size; the host's until named
DP_MEM_UNMAP    = $18
DP_MA_CLEAR     = $01                  ; MEM_ALLOC: zeroed
DP_MA_MAPPABLE  = $02                  ; MEM_ALLOC: it may be given an aperture address (a surface)
DP_MA_BANK      = $04                  ; MEM_ALLOC, SURF_ALLOC: held at a 64 KB bank's start (VIDEO_F_BANK); oo-2 issue 36
DP_IDENT_LEN    = 64
DP_EV_REPLY     = $01                  ; the protocol's events, $00-$1F ($20-$EF the class's)
DP_EV_XFERDONE  = $10
DP_EV_FWRESULT  = $11
DP_EV_LOST      = $12
DP_E_UNKNOWN    = 1                    ; errors: $01-$3F the protocol's, $40-$7F the class's
DP_E_PARAM      = 2
DP_E_HANDLE     = 3
DP_E_MEMORY     = 4
DP_E_BUSY       = 5
DP_E_DATA       = 6
DP_E_XFER       = 7
DP_E_STATE      = 8
DP_E_NOTREADY   = 9
DP_E_FIRMWARE   = 11                   ; (10, sound revision 3's E_JAM, isn't reused)
DP_E_LENGTH     = 12
DP_E_RANGE      = 13
DP_E_APERTURE   = 14
DP_E_RING       = 15
DP_E_ABORTED    = 16
DP_F_FWUPDATE   = $01                  ; DP_FEATURES byte 0: the update works
DP_F_READ       = $02                  ;   MEM_READ works
DP_F_WIDE       = $04                  ;   DP_DATA takes words
DP_F_APERTURE   = $08                  ;   MEM_HOST and DP_MA_MAPPABLE work
DP_F_SELFTEST   = $10                  ;   SELFTEST tests something

; ---------------------------------------------------------------------------------------------------------------
; The cards (batches 4 and 5, see the head). In the OO-1's native mode module n's registers were at $C000 + n * $80,
; in the I/O hole $C000-$C7FF; on the OO-2 the same 128 bytes are the first of module n's block at
; IO_BASE + n * $1000 (hw/design.md, "Module decode").

; OO-2 (batch 5, decided 2026-12-02): the Apple IIe ROM images, in the flash's pages (hw/design.md, "Apple IIe Mode"; batch
; 2's page layout). The owner supplies them; the launcher copies one by DMA into APPLE_ROM.
IIE_PAGE        = 4                    ; flash page 4: the IIe ROM images, each as at $C000-$FFFF
IIE_IMAGES      = 4                    ;   four of them, image n at n x IIE_IMAGE_SIZE in the page
IIE_IMAGE_SIZE  = $4000
IIE_CHARS_PAGE  = 5                    ; flash page 5: their character sets, set n at n x IIE_CHARS_SIZE
IIE_CHARS_SIZE  = $2000
IIE_ID_AT       = $3BB3                ; in an image ($FBB3 as the CPU sees it): IIE_ID if it is a IIe's
IIE_ID          = $06

; OO-2 (batch 5, decided 2026-12-02): the serial card (module 6, hw/design.md, "The serial card"), its block at
; IO_BASE + $6000, the OO-1's layout: a TL16C552A on its own 1.8432 MHz crystal, two 16550-class UARTs at COM1 and
; COM2, each its eight registers in a PC's order (COM1 + UART_LSR, say), and the LPT at LPT; then the card's CPLD's
; own registers and the VIA. The console is COM1, at 19,200 8-N-1. Every access takes the I/O wait state.
SER             = IO_BASE + $6000      ; $F86000
COM1            = SER + $00            ; COM1's eight registers: + UART_*
COM2            = SER + $08            ; COM2's
LPT             = SER + $10            ; the LPT's three: + LPT_*
SER_DMASEL1     = SER + $20            ; stream 0's source: 0 none, 1 COM1 in, 2 COM1 out, 3 COM2 in, 4 COM2 out, 5 LPT
SER_DMASEL3     = SER + $21            ; stream 1's
SER_DMASEL_NONE = 0                    ; DMASEL1/3: no source (the emulator's M3, point 5)
SER_DMASEL_COM1IN = 1                  ; DMASEL1/3: COM1's receiver
SER_DMASEL_COM1OUT = 2                 ; DMASEL1/3: COM1's transmitter
SER_DMASEL_COM2IN = 3                  ; DMASEL1/3: COM2's receiver
SER_DMASEL_COM2OUT = 4                 ; DMASEL1/3: COM2's transmitter
SER_DMASEL_LPT  = 5                    ; DMASEL1/3: the LPT's output
SER_INTSTAT     = SER + $22            ; read only: which part interrupts, SER_INT_*
SER_LPTCTL      = SER + $23            ; bit 0 AUTOSTROBE
SER_DMASTREAM   = SER + $24            ; bit 0: the stream /DREQ follows (0 DMASEL1's, 1 DMASEL3's)
SER_ID          = SER + $7F            ; the card's ID: SER_ID_V1
SER_ID_V1       = $61                  ; module 6, revision 1
SER_INT_COM1    = $01                  ; INTSTAT: COM1 interrupting
SER_INT_COM2    = $02
SER_INT_LPT     = $04
SER_INT_VIA     = $08
UART_RBR        = 0                    ; read: the receive FIFO's next byte
UART_THR        = 0                    ; write: into the transmit FIFO
UART_DLL        = 0                    ; with LCR's DLAB: the divisor's low byte (1,843,200 / 16 / divisor baud)
UART_IER        = 1                    ; interrupt enables: UART_IER_*
UART_DLM        = 1                    ; with LCR's DLAB: the divisor's high byte
UART_IIR        = 2                    ; read: which interrupt (bit 0: none pending)
UART_FCR        = 2                    ; write only: the FIFOs, UART_FCR_*
UART_LCR        = 3                    ; the format: UART_LCR_*
UART_MCR        = 4                    ; the modem lines: UART_MCR_*
UART_LSR        = 5                    ; the line's status: UART_LSR_*
UART_MSR        = 6                    ; the modem lines' status
UART_SCR        = 7                    ; scratch
UART_IER_DATA   = $01                  ; IER: a byte at the trigger, or the timeout
UART_IER_THRE   = $02                  ; IER: the transmit FIFO empty
UART_FCR_ON     = $01                  ; FCR: the FIFOs on (16 bytes each way)
UART_FCR_RXRST  = $02                  ; FCR: the receive FIFO emptied (reads 0)
UART_FCR_TXRST  = $04                  ; FCR: the transmit FIFO emptied
UART_FCR_DMA    = $08                  ; FCR: DMA mode 1, /DREQ by the FIFO (the emulator's M3, point 5)
UART_LCR_8N1    = $03                  ; LCR: 8 data bits, no parity, 1 stop bit
UART_LCR_DLAB   = $80                  ; LCR: offsets 0 and 1 are the divisor latches
UART_MCR_DTR    = $01                  ; MCR: DTR asserted
UART_MCR_RTS    = $02                  ; MCR: RTS asserted
UART_MCR_OUT2   = $08                  ; MCR: OUT2, which lets the UART's interrupt out
UART_MCR_LOOP   = $10                  ; MCR: the internal loopback
UART_LSR_DR     = $01                  ; LSR: a byte waiting
UART_LSR_OE     = $02                  ; LSR: a byte lost to an overrun (cleared by reading LSR)
UART_LSR_PE     = $04                  ; LSR: the top byte's parity wrong
UART_LSR_FE     = $08                  ; LSR: its framing (no stop bit)
UART_LSR_BI     = $10                  ; LSR: a break
UART_LSR_ERR    = $1E                  ; LSR: OE, PE, FE and BI
UART_LCR_FMT    = $3F                  ; LCR: the format's bits (data, stop, parity)
UART_LSR_THRE   = $20                  ; LSR: the transmit FIFO empty
UART_MSR_CTS    = $10                  ; MSR: CTS asserted
UART_MSR_DSR    = $20                  ; MSR: DSR asserted (a far end connected)
UART_FCR_T8     = $80                  ; FCR bits 7-6: the receive trigger at 8 bytes
UART_FIFO       = 16                   ; each FIFO's bytes
UART_DIV19200   = 6                    ; the divisor for 19,200 baud
LPT_DATA        = 0
LPT_STATUS      = 1
LPT_CTRL        = 2
LPT_ST_NBUSY    = $80                  ; status: the printer not BUSY
LPT_ST_SLCT     = $10                  ; status: a printer on line (SLCT)
LPT_ST_PE       = $20                  ; status: paper out (PE)
LPT_ST_NERROR   = $08                  ; status: no error (ERROR not asserted)
LPT_CT_STROBE   = $01                  ; control: STROBE
LPT_CT_INIT     = $04                  ; control: INIT high (0 resets the printer)
LPT_CT_SLIN     = $08                  ; control: SELECT IN asserted (nSelectIn low: the printer selected)

; The serial line's set-up, as the ROM leaves it (the monitor's and the diagnostics' own): COM1 at 19,200 8-N-1,
; its FIFOs on, DTR, RTS and OUT2, its interrupts off. No RAM, no stack: the 65C816 with an 8-bit A, long stores, so
; the data bank doesn't matter. A. The FIFOs aren't emptied: /RESET leaves them empty, and a key typed while the
; monitor comes back in is kept.
.macro SERSET
                lda     #UART_LCR_DLAB
                sta     f:COM1 + UART_LCR
                lda     #UART_DIV19200
                sta     f:COM1 + UART_DLL
                lda     #0
                sta     f:COM1 + UART_DLM
                sta     f:COM1 + UART_IER
                lda     #UART_LCR_8N1
                sta     f:COM1 + UART_LCR
                lda     #UART_FCR_ON
                sta     f:COM1 + UART_FCR
                lda     #UART_MCR_DTR | UART_MCR_RTS | UART_MCR_OUT2
                sta     f:COM1 + UART_MCR
.endmacro

; OO-2 (batch 5, decided 2026-12-02): the serial card's W65C22S VIA, at SER + $40 (hw/design.md, "The VIA and the joystick
; ports"): the joysticks on port A (1) and port B (2), bits 0-4, 0 = pressed. Its timers count PHI2, 10.23 MHz.
; Which of its registers are OODOS 2.x's is OODOS's.
VIA             = SER + $40            ; $F86040
VIA_ORB         = VIA + $00            ; port B: joystick 2
VIA_ORA         = VIA + $01            ; port A: joystick 1
VIA_DDRB        = VIA + $02
VIA_DDRA        = VIA + $03
VIA_T1CL        = VIA + $04            ; timer 1: counter, low and high (writing the high starts it)
VIA_T1CH        = VIA + $05
VIA_T1LL        = VIA + $06            ; timer 1: latch, low and high
VIA_T1LH        = VIA + $07
VIA_T2CL        = VIA + $08            ; timer 2: counter, low and high (writing the high starts it)
VIA_T2CH        = VIA + $09
VIA_SR          = VIA + $0A            ; shift register
VIA_ACR         = VIA + $0B            ; auxiliary control: the timers', the shift register's, latching
VIA_PCR         = VIA + $0C            ; peripheral control: CA1, CA2, CB1, CB2
VIA_IFR         = VIA + $0D            ; interrupt flags
VIA_IER         = VIA + $0E            ; interrupt enables
VIA_ORA_NH      = VIA + $0F            ; port A with no handshake

VIA_ACR_T1FREE  = $40                  ; ACR: timer 1 free-running, interrupting each period, PB7 not its
VIA_IRQ_T1      = $40                  ; IFR, IER: timer 1
VIA_IRQ_OTHERS  = $3F                  ; IFR, IER: timer 2, CB1, CB2, the shift register, CA1, CA2
VIA_IER_SET     = $80                  ; IER: write 1 to turn on the bits that are 1 (0: turn them off)

; OO-2 (batch 4, decided 2026-12-02, the owner's dispositions): the video card (module 9), on the device protocol, its
; block at IO_BASE + $9000 (hw/design.md, "Video"). Its own registers are +$000-$07F, the ID at +$07F; the protocol's
; registers, rings and DP_ values follow from +$080 (VIDEO + DP_name). Every name here is in hw/design.md's text. A
; register naming a surface takes a handle, 2 bytes, latched at the next vertical blank; the aperture is
; VIDEO_APERTURE, in the OO-2 part at the head.
VIDEO           = IO_BASE + $9000      ; $F89000
VIDEO_CTRL      = VIDEO + $00          ; bit 0 display, 1 layer 0, 2 layer 1, 3 sprites
VIDEO_BORDER    = VIDEO + $01          ; a palette index
VIDEO_IEN       = VIDEO + $04          ; VIDEO_IRQ_*
VIDEO_ISR       = VIDEO + $05          ; pending: write 1s to clear; ISR AND IEN sets DP_ISR's OWN
VIDEO_LINE      = VIDEO + $06          ; 2 bytes: write the line to interrupt at; read the beam's line
VIDEO_STATUS    = VIDEO + $08          ; VIDEO_ST_*, and bits 3-0 the last collision's groups
VIDEO_SPLASH    = VIDEO + $09          ; the boot splash, from SPLASHSRC's handle
VIDEO_PAL       = VIDEO + $0A          ; 2 bytes: the palette's handle
VIDEO_SPRTAB    = VIDEO + $0C          ; 2 bytes: the sprite table's handle
VIDEO_SPRCTL    = VIDEO + $0E          ; sprite control, bit 0 FULL
VIDEO_VMODE     = VIDEO + $0F          ; VIDEO_VMODE_*
VIDEO_L0        = VIDEO + $10          ; layer 0
VIDEO_L0_CONFIG = VIDEO_L0 + 0
VIDEO_L0_MAP    = VIDEO_L0 + 1         ; 2 bytes, a handle
VIDEO_L0_TILE   = VIDEO_L0 + 3         ; 2 bytes, a handle
VIDEO_L0_HSCROLL = VIDEO_L0 + 5        ; 2 bytes
VIDEO_L0_VSCROLL = VIDEO_L0 + 7        ; 2 bytes
VIDEO_L0_PALOFS = VIDEO_L0 + 9
VIDEO_L0_CELLW  = VIDEO_L0 + $A        ; text: the cell's width, 4-16 (0: 8); oo-2 issue 16
VIDEO_L0_CELLH  = VIDEO_L0 + $B        ; text: the cell's height, 4-32 (0: 16)
VIDEO_L0_COLS   = VIDEO_L0 + $C        ; text: the columns, 1-255 (0: as many as fit)
VIDEO_L0_ROWS   = VIDEO_L0 + $D        ; text: the rows, 1-255 (0: as many as fit)
VIDEO_L0_COLSHI = VIDEO_L0 + $E        ; text: the columns' high byte (COLS to 65,535); oo-2 issue 17
VIDEO_L0_ROWSHI = VIDEO_L0 + $F        ; text: the rows' high byte (ROWS to 65,535)
VIDEO_L1        = VIDEO + $20          ; layer 1, the same registers
VIDEO_L1_CONFIG = VIDEO_L1 + 0
VIDEO_L1_MAP    = VIDEO_L1 + 1
VIDEO_L1_TILE   = VIDEO_L1 + 3
VIDEO_L1_HSCROLL = VIDEO_L1 + 5
VIDEO_L1_VSCROLL = VIDEO_L1 + 7
VIDEO_L1_PALOFS = VIDEO_L1 + 9
VIDEO_L1_CELLW  = VIDEO_L1 + $A
VIDEO_L1_CELLH  = VIDEO_L1 + $B
VIDEO_L1_COLS   = VIDEO_L1 + $C
VIDEO_L1_ROWS   = VIDEO_L1 + $D
VIDEO_L1_COLSHI = VIDEO_L1 + $E
VIDEO_L1_ROWSHI = VIDEO_L1 + $F
VIDEO_PTRCTL    = VIDEO + $30          ; the mouse pointer (VIDEO_F_POINTER): VIDEO_PTR_SHOW, 0 at reset; oo-2 issue 29
VIDEO_PTRPAL    = VIDEO + $31          ;   bits 3-0: an I4 shape's palette offset
VIDEO_PTRX      = VIDEO + $32          ;   2 bytes: the hotspot's X on the screen, in the mode's pixels
VIDEO_PTRY      = VIDEO + $34          ;   2 bytes: its Y
VIDEO_PTRHOTX   = VIDEO + $36          ;   the hotspot in the loaded shape: X
VIDEO_PTRHOTY   = VIDEO + $37          ;   and Y
VIDEO_PTRIMG    = VIDEO + $38          ;   2 bytes: the loaded shape's handle (I4, I8, RGB444; to 64x64); 0 the arrow
VIDEO_SPRIMG    = VIDEO + $40          ; 2 bytes: the sprite images' handle (an entry's offset x 256 into it)
VIDEO_SPLASHSRC = VIDEO + $42          ; 2 bytes: the boot splash's image's handle
VIDEO_APBASE    = VIDEO + $44          ; 2 bytes, read-only: the aperture's run in card memory, 64 KB units
VIDEO_SCREEN    = VIDEO + $46          ; 2 bytes: the screen mode, an index into the card's list (0 at reset); issue 17
VIDEO_MODES     = VIDEO + $48          ; 2 bytes, read-only: the entries in the list (0: no list, 640x480 alone)
VIDEO_MODESEL   = VIDEO + $4A          ; 2 bytes: the entry MODEINFO shows
VIDEO_MODEINFO  = VIDEO + $50          ; VIDEO_MI_SIZE bytes, read-only: the entry MODESEL names
VIDEO_MI_WIDTH  = VIDEO_MODEINFO + $00 ; 2 bytes: the pixels a line shows
VIDEO_MI_HEIGHT = VIDEO_MODEINFO + $02 ; 2 bytes: the lines a frame shows (the vertical blank's line)
VIDEO_MI_REFRESH = VIDEO_MODEINFO + $04 ; 2 bytes: frames a second, in hundredths
VIDEO_MI_HTOTAL = VIDEO_MODEINFO + $06 ; 2 bytes: the pixels a line takes, blanking included
VIDEO_MI_VTOTAL = VIDEO_MODEINFO + $08 ; 2 bytes: the lines a frame takes (LINE's range)
VIDEO_MI_PCLK   = VIDEO_MODEINFO + $0A ; 4 bytes: the pixel clock, kHz
VIDEO_MI_FLAGS  = VIDEO_MODEINFO + $0E ; VIDEO_MF_*
VIDEO_MI_SPRWRAP = VIDEO_MODEINFO + $0F ; the sprite wrap is 2 to this power
VIDEO_MI_DIRECT = VIDEO_MODEINFO + $10 ; the most direct 640 layers shown at once
VIDEO_MI_SPRITES = VIDEO_MODEINFO + $11 ; the sprites drawn a line
VIDEO_MI_SPRDIRECT = VIDEO_MODEINFO + $12 ; the sprites a line while a direct 640 layer is shown
VIDEO_MI_FETCHES = VIDEO_MODEINFO + $14 ; 2 bytes: about the scan-out's 16-byte fetches a line, a figure
VIDEO_MI_SIZE   = 32                   ; MODEINFO's bytes, the rest reserved (0)
VIDEO_CURCTL    = VIDEO + $70          ; the text cursor (VIDEO_F_CURSOR): VIDEO_CUR_*, 0 at reset; oo-2 issue 23
VIDEO_CURBLINK  = VIDEO + $71          ;   0 steady, else the blink's half-period in frames
VIDEO_CURTOP    = VIDEO + $72          ;   its first line in the cell, 0-31
VIDEO_CURBOT    = VIDEO + $73          ;   its last line in the cell, 0-31
VIDEO_CURX      = VIDEO + $74          ;   2 bytes: its column
VIDEO_CURY      = VIDEO + $76          ;   2 bytes: its row
VIDEO_CURCOL    = VIDEO + $78          ;   its colour with VIDEO_CUR_OWNCOL, a palette index
VIDEO_ID        = VIDEO + $7F
VIDEO_ID_V3     = $93                  ; module 9, revision 3: the OO-2's card
VIDEO_TYPE      = $90                  ; ID's high nibble, the module: the card at any revision
VIDEO_DEVICE    = $0093                ; DP_DEVICE (DP_CLASS_VIDEO, DP_VENDOR_OO)

VIDEO_ON_L0     = $03                  ; CTRL: display on, layer 0 on
VIDEO_ALL       = $0F                  ; CTRL: display, both layers, sprites
VIDEO_TEXT80    = $00                  ; CONFIG's TYPE: text 80x30
VIDEO_TEXT40    = $01                  ;   text 40x30
VIDEO_TILE      = $02                  ;   tiles
VIDEO_BITMAP256 = $03                  ;   bitmap 256, an I8 surface
VIDEO_BITMAP512 = $04                  ;   bitmap 512, an I4 surface
VIDEO_MONO      = $05                  ;   mono, an I1 surface
VIDEO_BITMAP640 = $06                  ;   bitmap 640, an I8 surface
VIDEO_DIRECT640 = $07                  ;   direct 640, an RGB444 surface
VIDEO_TILE16    = $08                  ; CONFIG: 16x16 tiles (else 8x8)
VIDEO_TILE8BPP  = $10                  ; CONFIG: tiles at 8 bits a pixel (else 4)
VIDEO_MAP_W64   = $20                  ; CONFIG: a map 64 entries wide (else 32)
VIDEO_MAP_H64   = $40                  ; CONFIG: 64 high (else 32)
VIDEO_BLINK     = $80                  ; CONFIG, text: attribute bit 7 blinks
VIDEO_TEXT80B   = $80                  ; CONFIG: text 80x30 with blinking
VIDEO_WIDE      = $08                  ; CONFIG, bitmap 256: 320 across, doubled to 640 (VIDEO_F_WIDE256); oo-2 issue 36
VIDEO_IRQ_VBLANK = $01                 ; IEN, ISR: vertical blank
VIDEO_IRQ_LINE  = $02                  ; IEN, ISR: the scan line LINE
VIDEO_IRQ_COLLIDE = $04                ; IEN, ISR: sprite collision
VIDEO_IRQ_ALL   = $07
VIDEO_ST_VBLANK = $80                  ; STATUS: in vertical blank
VIDEO_ST_SURFBAD = $40                 ; STATUS: a latched handle or text layer's shape shows nothing
VIDEO_SPLASH_ON = $01                  ; SPLASH: play it (clears itself at the end)
VIDEO_SPR_FULL  = $01                  ; SPRCTL: an entry's byte 3 bit 7 makes that sprite full resolution
VIDEO_SPRX_FULL = $80                  ; a sprite entry's byte 3 (X high) bit 7: full resolution, 640x480 units
VIDEO_CUR_SHOW  = $01                  ; CURCTL: the cursor shown
VIDEO_CUR_L1    = $02                  ; CURCTL: on layer 1 (else layer 0)
VIDEO_CUR_OWNCOL = $04                 ; CURCTL: drawn in CURCOL (else the cell's colours swapped)
VIDEO_PTR_SHOW  = $01                  ; PTRCTL: the pointer shown
VIDEO_VMODE_NATIVE = 0                 ; VMODE: the card's own layers and sprites
VIDEO_VMODE_SNES = 1                   ; VMODE: the SNES mode, reserved (DP_FEATURES's VIDEO_F_SNES)
VIDEO_APBASE_PAGED = $FFFF             ; APBASE on a card that maps the aperture by pages
VIDEO_MF_HPOS   = $01                  ; a mode's FLAGS: HSYNC positive
VIDEO_MF_VPOS   = $02                  ;   VSYNC positive
VIDEO_SPR_POS   = $7FFF                ; a sprite entry's X and Y: 15 bits (X's bit 15 is FULL)
VIDEO_FMT_I1    = 1                    ; surface formats: 1 bit a pixel, the leftmost in bit 7
VIDEO_FMT_I4    = 2                    ;   4 bits, the left pixel high
VIDEO_FMT_I8    = 3                    ;   a byte, a palette index
VIDEO_FMT_RGB444 = 4                   ;   a word, $0RGB; bit 15 transparent
VIDEO_DIRECT_T  = $80                  ; RGB444: a pixel's byte 1 bit 7, transparent

VIDEO_SURF_ALLOC = $20                 ; the class's commands: surfaces
VIDEO_SURF_INFO = $21
VIDEO_RECT_WRITE = $30                 ; rectangle transfers through DP_DATA
VIDEO_RECT_READ = $31
VIDEO_FILL      = $40                  ; drawing (VIDEO_F_DRAW)
VIDEO_COPY      = $41
VIDEO_BLIT      = $42
VIDEO_DRAWLINE  = $43
VIDEO_DRAWTEXT  = $44
VIDEO_SCOLS     = $45                  ; a list of scaled columns from card memory (VIDEO_F3_SCOLS); issue 42
VIDEO_VSYNC     = $50                  ; the reply at the next vertical blank
VIDEO_APPLE_CHARS = $70                ; the IIe's character set, a transfer (VIDEO_F_APPLE)
VIDEO_BL_AND    = $01                  ; BLIT's flags: OP (bits 1-0; 0 copy), KEY, EXPAND
VIDEO_BL_OR     = $02
VIDEO_BL_XOR    = $03
VIDEO_BL_KEY    = $04
VIDEO_BL_EXPAND = $08
VIDEO_TX_TRANSP = $01                  ; DRAWTEXT's flags: no background
VIDEO_TX_WIDTH  = $F8                  ;   bits 7-3: the glyphs' width, 1-16 (0: 8); oo-2 issue 16
VIDEO_SC_KEY    = $01                  ; SCOLS's flags: a texel equal to the key not drawn
VIDEO_SC_CMAP   = $02                  ;   each texel looked up in the colormap
VIDEO_SC_X      = 0                    ; a SCOLS entry: 2 bytes, its first column in the view, signed
VIDEO_SC_W      = 2                    ;   2 bytes: the columns side by side
VIDEO_SC_H      = 4                    ;   2 bytes: the post's height in rows
VIDEO_SC_Y      = 6                    ;   2 bytes: its top row in the view, signed
VIDEO_SC_TEX    = 8                    ;   4 bytes: the texture column's offset in the texture's handle
VIDEO_SC_T0     = 12                   ;   2 bytes: the first texel drawn
VIDEO_SC_T1     = 14                   ;   2 bytes: one past the last
VIDEO_SC_SIZE   = 16                   ; an entry's bytes
VIDEO_T_MEMORY  = $01                  ; SELFTEST's bits: card memory, the line buffers and palette, the draw engine
VIDEO_T_LINES   = $02
VIDEO_T_DRAW    = $04
VIDEO_E_FORMAT  = $40                  ; the class's error: not a surface, or the wrong format
VIDEO_F_DRAW    = $01                  ; DP_FEATURES byte 2: the draw commands and VSYNC
VIDEO_F_APPLE   = $02                  ;   the Apple II modes
VIDEO_F_SNES    = $04                  ;   the SNES mode: reserved, 0
VIDEO_F_MODES   = $08                  ;   the list of modes, SCREEN, and 16-bit positions and sizes; oo-2 issue 17
VIDEO_F_CURSOR  = $10                  ;   the text cursor, VIDEO_CURCTL-VIDEO_CURCOL; oo-2 issue 23
VIDEO_F_POINTER = $20                  ;   the mouse pointer, VIDEO_PTRCTL-VIDEO_PTRIMG; oo-2 issue 29
VIDEO_F_WIDE256 = $40                  ;   bitmap 256's WIDE, CONFIG's VIDEO_WIDE (firmware 1.1); oo-2 issue 36
VIDEO_F_BANK    = $80                  ;   BANK surfaces, DP_MA_BANK (firmware 1.1); oo-2 issue 36
VIDEO_F3_SCOLS  = $01                  ; DP_FEATURES byte 3: SCOLS, the scaled-column list (firmware 1.2); issue 42

; Bank 0's low RAM and system area, and who has them: the OO-2 BIOS keeps all of its RAM in the system area
; ($00F800-$00FFFF, BANK0_SYS): its direct page at $00F800, its code, buffers and stack, the IRQ table at IVBASE
; ($00FF80) and the vectors (bios.inc gives the layout; hw/bios.md, "The layout"). The rest of RAM is the programs'.
; (The OO-1's zero page and low RAM map, and its BIOS_ZP, went with the OO-1 BIOS: 2026-12-03.)

; OO-2 (batch 5, decided 2026-12-02): the USB card (module B, hw/design.md, "The USB card"), its block at IO_BASE + $B000:
; the keyboard, mice, gamepads, the game port and the speaker.
USB             = IO_BASE + $B000      ; $F8B000
USB_KEY         = USB + $00            ; cooked ASCII, bit 7 the strobe
USB_KEYCLR      = USB + $01            ; any access clears the strobe
USB_KBCFG       = USB + $07            ; the layout and Pause's NMI (bits 4-6 reserved)
USB_MODS        = USB + $02            ; the modifiers held
USB_EVCOUNT     = USB + $03            ; bytes waiting in the event FIFO
USB_EVENT       = USB + $04            ; the FIFO's next byte: a usage, then its flags
USB_LEDS        = USB + $05            ; the lights: Num Lock, Caps Lock (bit 1; ignored with USB_FW_CAPS), Scroll Lock
USB_REPEAT      = USB + $06            ; the repeat's rate and delay
USB_LOCKS       = USB + $08            ; (firmware with USB_FW_CAPS) Caps Lock's state: read it, or set it (and its light)
USB_MCTRL       = USB + $10            ; the mouse
USB_MBTN        = USB + $11
USB_MX          = USB + $12            ; 2 bytes; reading MX's low byte latches MX, MY and MWHEEL
USB_MY          = USB + $14            ; 2 bytes
USB_MWHEEL      = USB + $16
USB_MAXX        = USB + $17            ; 2 bytes: absolute mode's limits
USB_MAXY        = USB + $19            ; 2 bytes
USB_GAME        = USB + $20            ; the game port: the paddles' timers and the buttons
USB_PTRIG       = USB + $21            ; any access starts the paddles' timers
USB_PADDLE0     = USB + $22            ; the paddles, 0-255
USB_PADDLE1     = USB + $23
USB_PADDLE2     = USB + $24
USB_PADDLE3     = USB + $25
USB_SPKR        = USB + $26            ; any access toggles the speaker
USB_IEN         = USB + $30
USB_ISR         = USB + $31            ; pending: write 1s to clear
USB_DEVICES     = USB + $32            ; what is plugged in
USB_PAD0        = USB + $40            ; 2 bytes: pad 0, 1 = pressed (USB_PAD_*); reading the low byte latches the high
USB_PAD1        = USB + $42
USB_PAD2        = USB + $44
USB_PAD3        = USB + $46
USB_PADS        = USB + $48            ; bit n: pad n is connected
USB_FWMAJ       = USB + IO_FWMAJ       ; the firmware's version ($FF: unversioned) and features
USB_FWMIN       = USB + IO_FWMIN
USB_FWFEAT      = USB + IO_FWFEAT
USB_ID          = USB + $7F

USB_NMI_PAUSE   = $80                  ; KBCFG: Pause/Break pulls /NMI
USB_KB_LAYOUT   = $0F                  ;   the layout, 0 US
USB_LED_NUM     = $01                  ; LEDS: Num Lock's light
USB_LED_SCROLL  = $04                  ;   Scroll Lock's (bit 1, Caps Lock's, the card's own with USB_FW_CAPS)
USB_FW_CAPS     = $01                  ; USB_FWFEAT bit 0 (firmware 1.1): Caps Lock in LOCKS, its light the card's
USB_LK_CAPS     = $01                  ; LOCKS: Caps Lock (bits 1-7 reserved, 0)
USB_RELEASE     = $80                  ; EVENT's flags: a release
USB_MOUSE_ABS   = $01                  ; MCTRL: absolute mode
USB_REPEAT_DEF  = $10                  ; REPEAT at /RESET: 500 ms, then 30 a second
USB_MAX_DEF_X   = 639                  ; MAXX and MAXY at /RESET
USB_MAX_DEF_Y   = 479
USB_IRQ_KEY     = $01                  ; IEN, ISR: a key event (or a repeat)
USB_IRQ_MOUSE   = $02                  ;   the mouse changed
USB_IRQ_GAME    = $04                  ;   a game port button changed
USB_IRQ_DEVICE  = $08                  ;   a device plugged in or out
USB_IRQ_PAD     = $10                  ;   a gamepad changed
USB_IRQ_ALL     = $1F
USB_DEV_KEYBOARD = $01                 ; DEVICES: a keyboard
USB_DEV_MOUSE   = $02                  ;   a mouse
USB_DEV_PAD     = $04                  ;   a gamepad
USB_PAD_UP      = $0001                ; PADn: the d-pad...
USB_PAD_DOWN    = $0002
USB_PAD_LEFT    = $0004
USB_PAD_RIGHT   = $0008
USB_PAD_A       = $0010                ; ...then the buttons, in a SNES-style pad's set
USB_PAD_B       = $0020
USB_PAD_X       = $0040
USB_PAD_Y       = $0080
USB_PAD_L       = $0100
USB_PAD_R       = $0200
USB_PAD_SELECT  = $0400
USB_PAD_START   = $0800
USB_ID_V2       = $B2                  ; module B, revision 2: the OO-2's (gamepads), with every firmware


; OO-2 (batch 5, decided 2026-12-02): the SD card (module 7, hw/design.md, "Mass storage registers"), its block at
; IO_BASE + $7000: an IDE-style register card, DMA on channel 0 (CARD DMA_MOD_SD), WIDE through DATA.
SD              = IO_BASE + $7000      ; $F87000
SD_CTRL         = SD + $00
SD_STATUS       = SD + $01
SD_ERROR        = SD + $02
SD_CMD          = SD + $03
SD_UNIT         = SD + $04
SD_LBA          = SD + $06             ; 4 bytes, low first
SD_COUNT        = SD + $0A             ; 2 bytes
SD_DATA         = SD + $0C
SD_BUFPTR       = SD + $0D             ; 2 bytes: the position in the sector, 0-511
SD_IEN          = SD + $10
SD_ISR          = SD + $11             ; pending: write 1s to clear
SD_DATAW        = SD + $14             ; 2 bytes, the same port as DATA: a 16-bit access moves two bytes
SD_ID           = SD + $7F

SD_BUSY         = $80                  ; STATUS
SD_READY        = $40
SD_PRESENT      = $20
SD_DATA_READY   = $08
SD_ERR          = $01
SD_CTRL_DMA     = $01                  ; CTRL: the card's DMA request follows DATA (channel 0, CARD 7)
SD_CTRL_RESET   = $02                  ; CTRL: abandon the command, start the card up again
SD_READ         = $20                  ; CMD
SD_MOUNT        = $A0
SD_LIST         = $A2
SD_IDENTIFY     = $EC
SD_NOT_FOUND    = 8                    ; ERROR
SD_NO_FAT       = 9                    ; ERROR: no FAT volume on the card, or a damaged one
SD_IDENT_WORD   = $04                  ; IDENTIFY's flags ($005): DATAW and word grants work
SD_ID_V2        = $72                  ; module 7, revision 2: the OO-2's (the word port)
NB_IRQ_SD       = $80                  ; IRQL bit 7, ID 7: the SD card


; OO-2 (batch 4, decided 2026-12-02, the owner's dispositions): the sound card (module A), revision 3 on the device
; protocol, its block at IO_BASE + $A000 (hw/design.md, "Sound"). Revision 3's registers are the protocol's (SOUND +
; DP_name); its own 128 bytes hold only the ID at +$07F. Commands go in the command ring, events come in the event
; ring, data goes in through DP_DATA by DMA channel 2. Every name here is in hw/design.md's text.
SOUND           = IO_BASE + $A000      ; $F8A000
SOUND_ID        = SOUND + $7F
SOUND_ID_V3     = $A3
SOUND_TYPE      = $A0                  ; ID's high nibble, the module: the card at any revision
SOUND_DEVICE    = $00A3                ; DP_DEVICE (DP_CLASS_SOUND, DP_VENDOR_OO)
SOUND_FT_TWOSID = $01                  ; DP_FEATURES byte 2, revision 3's FEATURES: two SIDs, the 6510 (tunes),
SOUND_FT_TUNES  = $02                  ;   the ES5503, raw PCM, MP3, the EQ, the vis page, byte 3 has bits
SOUND_FT_DOC    = $04
SOUND_FT_PCM    = $08
SOUND_FT_MP3    = $10
SOUND_FT_EQ     = $20
SOUND_FT_VIS    = $40
SOUND_FT_MORE   = $80
SOUND_FT2_TONE  = $01                  ; DP_FEATURES byte 3, revision 3's FEATURES2: the tone generator,
SOUND_FT2_SIDMODEL = $02               ;   the SIDs' model per tune, the update,
SOUND_FT2_FWUPDATE = $04
SOUND_FT2_MOD   = $08                  ;   MOD playback (the $8x commands)
SOUND_FT2_SNES  = $10                  ;   an SNES sound core: reserved, 0
SOUND_FT2_LONG  = $20                  ;   a sample of any length played whole (firmware 1.1); oo-2 issue 67
SOUND_TUNE_LOAD = $20                  ; the class's commands: tunes
SOUND_TUNE_PLAY = $21
SOUND_TUNE_STOP = $22
SOUND_TUNE_PAUSE = $23
SOUND_TUNE_RESUME = $24
SOUND_TUNE_STATUS = $25
SOUND_TUNE_INFO = $26
SOUND_SAMPLE_LOAD = $30                ; the sound bank
SOUND_EFFECT_DEF = $31
SOUND_EFFECT_LOAD = $32
SOUND_PLAY      = $33
SOUND_VOICE_STOP = $34
SOUND_BANK_FREE = $35
SOUND_MUSIC_LOAD = $40                 ; music
SOUND_MUSIC_PLAY = $41
SOUND_MUSIC_STOP = $42
SOUND_MUSIC_PAUSE = $43
SOUND_MUSIC_RESUME = $44
SOUND_MUSIC_STATUS = $45
SOUND_MUSIC_THRESH = $46
SOUND_STREAM_OPEN = $50                ; streams
SOUND_STREAM_DATA = $51
SOUND_STREAM_END = $52
SOUND_STREAM_NEXT = $53
SOUND_STREAM_PAUSE = $54
SOUND_STREAM_RESUME = $55
SOUND_STREAM_FLUSH = $56
SOUND_STREAM_STATUS = $57
SOUND_STREAM_CLOSE = $58
SOUND_BEEP      = $60                  ; the beep, the bell and the boot sound
SOUND_BELL      = $61
SOUND_BOOTSOUND = $62
SOUND_BOOT_LOAD = $63                  ; the boot sound's object under a handle: a transfer opens
SOUND_VOLUME    = $70                  ; the mix, the EQ and the vis page
SOUND_MIX       = $71
SOUND_EQ        = $72
SOUND_EQ_ALL    = $73
SOUND_EQ_ON     = $74
SOUND_VIS       = $75
SOUND_SIDREGS   = $76
SOUND_LEVELS    = $77
SOUND_MOD_LOAD  = $80                  ; MOD playback (SOUND_FT2_MOD)
SOUND_MOD_PLAY  = $81
SOUND_MOD_STOP  = $82
SOUND_MOD_PAUSE = $83
SOUND_MOD_RESUME = $84
SOUND_MOD_STATUS = $85
SOUND_MOD_INFO  = $86
SOUND_INFO      = $A0                  ; the card's own report (revision 3's IDENTIFY's class part)
SOUND_MOD_LOOP  = $01                  ; MOD_PLAY's flags: loop, the NTSC clock, interpolated
SOUND_MOD_NTSC  = $02
SOUND_MOD_SMOOTH = $04
SOUND_SRC_MOD   = 5                    ; MIX's source: MOD
SOUND_T_STORE   = $01                  ; SELFTEST's bits: the store, wave RAM, the SIDs, the codec's loop
SOUND_T_WAVE    = $02
SOUND_T_SIDS    = $04
SOUND_T_CODEC   = $08
SOUND_EV_TUNE_STARTED = $20            ; the class's event kinds (the protocol's REPLY, XFERDONE, FWRESULT, LOST:
SOUND_EV_TUNE_STALL = $21              ;   DP_EV_*)
SOUND_EV_TUNE_JAM = $22
SOUND_EV_TUNE_ENDED = $23
SOUND_EV_VOICE_DONE = $30
SOUND_EV_VOICE_STOLEN = $31
SOUND_EV_MUSIC_MARK = $40
SOUND_EV_MUSIC_COUNT = $41
SOUND_EV_MUSIC_DONE = $42
SOUND_EV_NEED   = $50
SOUND_EV_UNDERRUN = $51
SOUND_EV_UNDERRUN_END = $52
SOUND_EV_TRACK  = $53
SOUND_EV_STREAM_ENDED = $54
SOUND_EV_BEEP_DONE = $60
SOUND_EV_MOD_POSITION = $80
SOUND_EV_MOD_ENDED = $81
SOUND_E_JAM     = $40                  ; the class's errors: the 6510 met a JAM opcode
SOUND_E_KIND    = $41                  ;   a handle of the wrong kind

; Disk II controller (module C), slot 6 in Apple II mode. In native mode its block has slot 6's sixteen
; switches, in the same order, and its ID. OO-2 (batch 5, decided 2026-12-02): its block at IO_BASE + $C000 (hw/design.md,
; "The Disk II"). Any access works a switch; a read of an even one gives the data register, of an odd one $FF.
DISK2           = IO_BASE + $C000      ; $F8C000
DISK2_PH0OFF    = DISK2 + $00          ; stepper phase 0 off, then on; phases 1-3 the same
DISK2_PH0ON     = DISK2 + $01
DISK2_PH1OFF    = DISK2 + $02
DISK2_PH1ON     = DISK2 + $03
DISK2_PH2OFF    = DISK2 + $04
DISK2_PH2ON     = DISK2 + $05
DISK2_PH3OFF    = DISK2 + $06
DISK2_PH3ON     = DISK2 + $07
DISK2_MOTOROFF  = DISK2 + $08          ; off: the card keeps it turning a second more
DISK2_MOTORON   = DISK2 + $09
DISK2_DRIVE1    = DISK2 + $0A
DISK2_DRIVE2    = DISK2 + $0B
DISK2_Q6OFF     = DISK2 + $0C
DISK2_Q6ON      = DISK2 + $0D
DISK2_Q7OFF     = DISK2 + $0E          ; read mode
DISK2_Q7ON      = DISK2 + $0F          ; write mode
DISK2_ID        = DISK2 + $7F
DISK2_ID_V1     = $C1
DISK2_STEP      = 5                    ; native cycles a sequencer step (140 master ticks against 28)
DISK2_BYTE      = 320                  ; native cycles a disk byte (64 steps): a write loop's exact period

; OO-2 (batch 5, decided 2026-12-02): the Console card (module E, hw/design.md, "Console registers"), its block at
; IO_BASE + $E000: the front panel, its addresses 24 bits.
CONSOLE         = IO_BASE + $E000      ; $F8E000
CONSOLE_SWR     = CONSOLE + $00        ; 3 bytes: the switches, 24 bits
CONSOLE_PANEL   = CONSOLE + $03        ; the HALT and S BUS CYCLE switches
CONSOLE_KEYS    = CONSOLE + $04        ; the keys pressed since the last read
CONSOLE_DISPLAY = CONSOLE + $05        ; the data lights' byte (write-only)
CONSOLE_CTRL    = CONSOLE + $06
CONSOLE_BPADDR  = CONSOLE + $08        ; 3 bytes: the breakpoint's address, 24 bits
CONSOLE_BPCTRL  = CONSOLE + $0B
CONSOLE_STATUS  = CONSOLE + $0C
CONSOLE_LADDR   = CONSOLE + $10        ; 3 bytes: the latched cycle's address,
CONSOLE_LDATA   = CONSOLE + $13        ;   its data
CONSOLE_LSTAT   = CONSOLE + $14        ;   and its signals
CONSOLE_PADDR   = CONSOLE + $15        ; 3 bytes: the panel's address
CONSOLE_IEN     = CONSOLE + $18
CONSOLE_ISR     = CONSOLE + $19        ; pending: write 1 to clear
CONSOLE_ID      = CONSOLE + $7F
CONSOLE_ID_V2   = $E2                  ; module E, revision 2: the OO-2's (24-bit addresses)
CONSOLE_CT_HALT = $01                  ; CTRL: software asks to halt
CONSOLE_CT_LOCK = $04                  ; CTRL: the panel's keys and switches ignored
CONSOLE_CT_SHOW = $08                  ; CTRL: the data lights show DISPLAY
CONSOLE_CT_TOPRAM = $10                ; CTRL: EXAM and DEP drive /TOPRAM (the RAM under the top megabyte)
CONSOLE_BP_TOPRAM = $20                ; BPCTRL: match only cycles with /TOPRAM low
CONSOLE_LS_TOPRAM = $20                ; LSTAT: the latched cycle had /TOPRAM low
NB_IRQ_CONSOLE  = $40                  ; IRQH bit 6, ID E: the Console card

; OO-2 (batch 5, decided 2026-12-02): the OO-AP (module 5, hw/design.md, "The OO-AP"; hw/expansion/ooap-design.md), the math
; coprocessor, its block at IO_BASE + $5000. It takes the device protocol (DP_CLASS_MATH): its jobs go through the
; command ring as JOB commands, its 256 KB of vector memory is named by handles, and data moves by MEM_WRITE and
; MEM_READ through DP_DATA (DMA channel 4 under OODOS, WIDE). Its scalar unit keeps its registers in the block's first
; 128 bytes, at the OO-1's offsets.
OOAP            = IO_BASE + $5000      ; $F85000
OOAP_VER        = OOAP + $01           ; the hardware's revision (high nibble), the resident microcode's (low)
OOAP_STATUS     = OOAP + $02           ; BUSY DONE ERR IRQ JOBS IDLE HALTED UCODE
OOAP_CONTROL    = OOAP + $03           ; RESET RUN STEP IEN ROUND . IACK SINGLE (bit 0 first)
OOAP_CMD        = OOAP + $04           ; a scalar opcode; writing it starts the routine
OOAP_REGSEL     = OOAP + $05           ; the destination (high nibble) and the source (low), R0-R7
OOAP_FMT        = OOAP + $06           ; OPBUF's format
OOAP_ERRCODE    = OOAP + $07           ; OVF UNF DZ OPERR, a bad opcode, no microcode, INEXACT (bit 0 first; 5 unused)
OOAP_OPBUF      = OOAP + $08           ; 8 bytes: the operand and the result
OOAP_UPC        = OOAP + $1A           ; 2 bytes: the microaddress now (debug)
OOAP_UBRK       = OOAP + $1C           ; 2 bytes: a microcode breakpoint, bit 15 enabling it
OOAP_TEXT       = OOAP + $40           ; 32 bytes: FTOA's ASCII result, ATOF's input
OOAP_TEXT_SIZE  = 32
OOAP_ID         = OOAP + $7F
OOAP_ID_V1      = $51                  ; module 5, revision 1
OOAP_DEVICE     = $0051                ; its DP_DEVICE (DP_VENDOR_OO's): the ID byte, as video's $0093 and sound's $00A3
OOAP_MEMSIZE    = 16                   ; its DP_MEMSIZE: 1 MB of vector memory, in 64 KB units
OOAP_SLOT       = 8                    ; a vector memory slot, an element: the handles' unit

OOAP_ST_BUSY    = $80                  ; STATUS: a scalar command runs
OOAP_ST_DONE    = $40
OOAP_ST_ERR     = $20
OOAP_ST_IRQ     = $10                  ;   the scalar unit is interrupting (DP_ISR's OWN)
OOAP_ST_JOBS    = $08                  ;   a job runs
OOAP_ST_IDLE    = $04                  ;   no job waits
OOAP_ST_HALTED  = $02
OOAP_ST_UCODE   = $01                  ;   the resident microcode is up
OOAP_CT_RESET   = $01                  ; CONTROL: the scalar unit and the sequencer (a strobe)
OOAP_CT_RUN     = $02                  ;   0 halts
OOAP_CT_STEP    = $04                  ;   one microcycle (a strobe)
OOAP_CT_IEN     = $08                  ;   DONE and ERR interrupt
OOAP_CT_ROUND   = $10                  ;   0 MBF, 1 nearest-even
OOAP_CT_IACK    = $40                  ;   clears IRQ (a strobe)
OOAP_CT_SINGLE  = $80                  ;   round every result to 24 bits

OOAP_JOB        = $20                  ; the class's commands: a vector job (OOAP_J_*)...
OOAP_UCLOAD     = $30                  ;   ...a microcode overlay: +0 its bank (1-3), +4-7 its length; a transfer opens
OOAP_J_OP       = 0                    ; JOB's arguments: the job operation (ooap's OOAP_OP_*)
OOAP_J_FLAGS    = 1                    ;   OOAP_JF_*
OOAP_J_COUNT    = 4                    ;   2 bytes: elements a row
OOAP_J_SCALAR   = 8                    ;   R0-R7
OOAP_J_PARAM    = $0A                  ;   2 bytes: the operation's own
OOAP_J_A        = $0C                  ;   A's operand (ooap's OOAP_JO_*: its handle, first element, stride, pitch)
OOAP_J_B        = $16
OOAP_J_D        = $20                  ;   the result's
OOAP_J_LEN      = $2C                  ;   JOB's LEN
OOAP_JF_ACC     = $02                  ; FLAGS: accumulate into the scalar register
OOAP_JF_COMPLEX = $04                  ;   re, im pairs
OOAP_E_OVF      = $40                  ; the class's errors
OOAP_E_UNF      = $41
OOAP_E_DZ       = $42
OOAP_E_OPERR    = $43
OOAP_E_BADJOB   = $44                  ;   an operation the card doesn't know, or bad arguments for it
OOAP_E_NOUCODE  = $45                  ;   the operation's routine isn't in the control store
OOAP_F_JOBS     = $01                  ; DP_FEATURES's byte 2: JOB works
OOAP_F_OVERLAYS = $02                  ;   UCLOAD works
OOAP_F_DOUBLE   = $04                  ;   reserved: full double precision
NB_IRQ_OOAP     = $20                  ; IRQL bit 5, ID 5: the OO-AP
