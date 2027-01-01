; os.inc: OODOS 2.x's system call for ca65 programs (stage S4; hw/future/oodos2.md, D1; hw/future/s4-oscall.md).
; The book is the OODOS 2.x Programmer's Guide (docs/oodos2-programmers-guide/): each function's entry is
; 03-function-reference.md#os-XXXX, XXXX its number in hex.
;
; The call (D1): JSL OS_CALL in native mode with A, X and Y 16 bits (REP #$30). The function in X, its group in the
; high byte and its operation in the low. A 16-bit argument in A, or a 24-bit pointer with its low word in A and its
; bank in Y's low byte. Back with A, X and Y 16 bits: carry clear and the result in A (A and X for 32 bits), or
; carry set and the error in A (E_ below). Y isn't kept; D, the data bank and the other flags are. Interrupts stay
; as the caller had them, but across a wait, which turns them on. A number with no function: carry set, E_NOFUNC.
;
; Frozen at OODOS 2.0: these numbers, codes and layouts only grow (AGENTS.md, "OODOS 2.0's interfaces are stable";
; hw/future/freeze-2.0.md). oodos2/include/os.h says the same for C, and tools/os_names.py holds the two together.

.ifndef OS_INC
OS_INC = 1

OS_CALL         = $00F800              ; the entry: JSL OS_CALL

; --- functions: group in the high byte, operation in the low ------------------------------------------------------
; group $00, the system
OS_VERSION      = $0000                ; the versions, into a block at A/Y (OSV_ below); A OODOS's version
OS_EXIT         = $0001                ; end the program, A its exit code; never returns
OS_TIME_GET     = $0002                ; the date and time now, into a block at A/Y (TMB_ below)
OS_TIME_SET     = $0003                ; set the real-time clock from a block at A/Y (TMB_)
OS_STATUS       = $0004                ; (S8) the uptime, interrupts, keys lost, programs and memory, into a block (STB_)
OS_NOTICE       = $0005                ; (S8) what the kernel has kept to say (an unclaimed IRQ, a card change), said now
OS_MONITOR      = $0006                ; (S8) leave OODOS for the ROM's monitor; back only with an older ROM (E_NOFUNC)
OS_REBOOT       = $0007                ; (build 9) the volumes unmounted, then the ROM's cold boot; never returns
OS_CARDS        = $0008                ; (interface 6, OODOS 2.10) the cards fitted, into a block (CDB_); A how many
; group $01, the console
CON_OUT         = $0100                ; A's low byte to the console
CON_IN          = $0101                ; wait for a key; A the character
CON_STATUS      = $0102                ; A 1 if a key is waiting, else 0
CON_WRITE       = $0103                ; the 0-ended string at A/Y to the console; A the characters written
CON_EWRITE      = $0104                ; (interface 2) the same, to the errors stream; A the characters written
CON_FG          = $0105                ; (interface 3) wait until the caller has the console (the foreground)
CON_CLEAR       = $0106                ; (interface 4) clear the screen, and a terminal on COM1
CON_MODE        = $0107                ; (interface 4) the caller's console mode: A the CNM_ bits, $FFFF to ask; A as it was
CON_FORGET      = $0108                ; (interface 5) empty the screen's scrollback, the lines kept that scrolled off it
CON_SIZE        = $0109                ; (interface 6) the terminal's size, its cell and its font, into a block (CSB_)
CON_FONT        = $010A                ; (interface 6) the terminal's font: A a font the caller has open, of any cell the
                                       ;   screen shows, $FFFF to ask; A the one before
CON_CELLS       = $010B                ; (interface 6) a rectangle of cells written to the terminal from a block (CCB_)
CON_SCREEN      = $010C                ; (interface 6) the terminal's screen mode: A an index into the video card's list
                                       ;   (VID_MODE's), VSM_CURRENT to ask; A the one before
CON_POINTER     = $010D                ; (interface 7) the mouse's pointer shown by the terminal, or hidden (CPB_)
CON_PTRSHAPE    = $010E                ; (interface 8) the program's own arrow for the pointer, or the card's back (PSB_)
; group $02, memory (S12f: hw/future/s12f-memory.md): blocks of pages of the CPU's RAM, the caller's, owned by its
; process ID and freed at its end if it hasn't freed them
MEM_ALLOC       = $0200                ; a block of pages (MAB_); A and X its address (X the bank)
MEM_FREE        = $0201                ; free the block at A/Y, a 24-bit address MEM_ALLOC gave the caller
MEM_INFO        = $0202                ; the memory free, the longest runs, what the caller holds (MIB_)
; group $03, files (S6: OOFS volumes; hw/future/s6-oofs.md). A block at A/Y, its length first (the B offsets below)
FS_MOUNT        = $0300                ; mount a volume (MTB_); A its number
FS_UNMOUNT      = $0301                ; unmount the volume named by the 0-ended string at A/Y
FS_VOLINFO      = $0302                ; the nth mounted volume (VIB_)
FS_SYNC         = $0303                ; every volume's changes durable on the card
FS_OPEN         = $0304                ; open a path (OPB_); A the handle
FS_CLOSE        = $0305                ; close the handle in A
FS_READ         = $0306                ; read (RWB_); A the bytes read
FS_WRITE        = $0307                ; write (RWB_); A the bytes written
FS_SEEK         = $0308                ; a handle's position (SKB_); A and X the new position
FS_TRUNCATE     = $0309                ; a file's length (TRB_)
FS_INFO         = $030A                ; an entry's metadata (FIB_)
FS_SETINFO      = $030B                ; change an entry's metadata (FIB_)
FS_READDIR      = $030C                ; a folder handle's next entry (FIB_)
FS_MKDIR        = $030D                ; make the folder at the path at A/Y
FS_DELETE       = $030E                ; delete the file or empty folder at the path at A/Y
FS_RENAME       = $030F                ; rename or move (RNB_)
FS_CHDIR        = $0310                ; the current volume and folder: the path at A/Y
FS_AGET         = $0311                ; an attribute stream item's value (ATB_)
FS_ASET         = $0312                ; set an item (ATB_)
FS_ADEL         = $0313                ; remove an item (ATB_)
FS_ANEXT        = $0314                ; the item after a tag (ATB_)
; group $04, processes (S7: programs run from a path, in the .816 format; hw/future/s7-loader.md)
PROC_RUN        = $0400                ; run the program at a path with a command line (PRB_); A its exit code, X how
PROC_ARGS       = $0401                ; the running program's command line: A its address, X its bank
PROC_SELF       = $0402                ; A the running program's process ID, X its parent's
PROC_CWD        = $0403                ; the current volume and folder as a path (CWB_); A its length
; (OODOS 2.3, interface 2: hw/future/sched.md, stage P3) programs beside each other
PROC_START      = $0404                ; run the program at a path beside the caller (PRB_), not waiting; A its ID
PROC_WAIT       = $0405                ; wait for a child's end and collect it (PWB_); A its ID
PROC_KILL       = $0406                ; end the process A, as Break would, at its next safe point
PROC_LIST       = $0407                ; the processes, into a block (PLB_); A how many there are
PROC_YIELD      = $0408                ; give up the rest of the caller's slice
PROC_FG         = $0409                ; give the console (its keys and Break) to process A; A the one that had it
PROC_HOLD       = $040A                ; keep the CPU for A milliseconds (0: end a hold); A the milliseconds granted
PROC_ADOPT      = $040B                ; A 1: take the orphans of the caller's descendants; 0: stop; A as it was
PROC_KILLTREE   = $040C                ; end process A and its descendants (A 0: the caller's); A how many
PROC_STDIO      = $040D                ; the caller's input, output and errors streams, told and set (SIB_)
PROC_OUTBUF     = $040E                ; A the bytes of a redirected output's buffer, $FFFF only told; A as it was
; (OODOS 2.14, interface 4: oodos issue 40) a program's own path, and its environment
PROC_PATH       = $040F                ; a process's program file as a full path (PPB_); A its length
PROC_ENVGET     = $0410                ; a variable of the caller's environment, by its name (EVB_); A its value's length
PROC_ENVSET     = $0411                ; set a variable of the caller's environment, or remove it (EVB_)
PROC_ENVLIST    = $0412                ; the caller's whole environment (CWB_); A its length
; (OODOS 2.17, interface 5: oodos issue 264) threads: more than one thread in one program, sharing its memory
TH_START        = $0413                ; start a thread in the program (THB_); A its ID
TH_EXIT         = $0414                ; end the calling thread, A its exit code (E_BADARG from the main thread)
TH_JOIN         = $0415                ; wait for thread A's end (0: the main thread's, until no other is alive) and
                                       ;   collect it, Y the flags (TJF_); A its exit code, X how it ended (PW_)
TH_SELF         = $0416                ; A the caller's thread ID, X the program's threads (the main one counted)
TH_WAIT         = $0417                ; wait while a value in the program's memory is unchanged (TWB_); A how (TWH_)
TH_WAKE         = $0418                ; wake the program's threads waiting on A/Y's low byte (24 bits), at most Y's
                                       ;   high byte of them (0: all), the longest waiting first; A how many
; group $05, fonts (OODOS 2.9, interface 1: the font manager). Fonts installed in SYSTEM:/System/Fonts, loaded into
; the video card's memory when a program first opens one and kept there for the next; a font is named by its number,
; the card's handle (FNT_FIRST up), and is the caller's to use while it has it open. None of them needs the display
FNT_INFO        = $0500                ; the manager's state, into a block (FNI_)
FNT_OPEN        = $0501                ; open a font by its family and size, or a path (FOB_); A its number
FNT_CLOSE       = $0502                ; close the font in A (it stays on the card, unused, until its room is wanted)
FNT_HELD        = $0503                ; the nth font on the card, into a block (FHB_)
FNT_CONSOLE     = $0504                ; the console's font: A a font the caller has open, $FFFF to ask; A the one before
FNT_FORGET      = $0505                ; drop the unused copies of the family or path at A/Y, so the next open reads it
FNT_CACHE       = $0506                ; the cache's budget: A kilobytes, $FFFF to ask; A the budget before
; group $06, debug (OODOS 2.14, interface 1: the debug channel). A program's lines, each with a level, sent where the
; shell's DEBUG says (COM1, COM2, a file, or nowhere), whatever terminal the program has and whether or not it holds
; the display
DBG_WRITE       = $0600                ; the 0-ended string at A/Y, a line a LF; Y's high byte its level (DBG_ERROR to
                                       ;   DBG_TRACE); A DBG_SENT, DBG_FILTERED or DBG_DROPPED
DBG_LEVEL       = $0601                ; A the level filter: 0 off, else the highest level sent
DBG_CONFIG      = $0602                ; where the lines go, the level and the file, told and set (DCB_)
; the device groups (S12, D10; hw/future/s12a-devices.md): each device opened, owned by its process, closed at its end
; group $10, video (S12b: the OO-2's video card; hw/future/s12b-video.md). All but VID_INFO, VID_OPEN and VID_MODE
; need the display held by the caller (E_NOTFOUND if no one holds it, E_BUSY if another does); a surface is named by
; its number, A or a block's word
VID_INFO        = $1000                ; the card and who holds the display, into a block (VIN_)
VID_OPEN        = $1001                ; take the display (exclusive: E_BUSY if it is held); (interface 4) A the
                                       ;   screen mode, an index into the card's list (0 its first), or VSM_CURRENT
VID_CLOSE       = $1002                ; give the display back: the console's screen restored, the caller's surfaces unmapped
VID_ALLOC       = $1003                ; a surface (VSB_); A its number
VID_FREE        = $1004                ; free the surface in A
VID_MAP         = $1005                ; the surface in A mapped into the aperture: A and X its address (X the bank)
VID_UNMAP       = $1006                ; the surface in A out of the aperture
VID_PALSET      = $1007                ; palette entries set (VPB_)
VID_PALGET      = $1008                ; palette entries read (VPB_)
VID_LAYER       = $1009                ; a layer's surfaces, type, scroll and visibility (VLB_)
VID_DISPLAY     = $100A                ; the border, the sprites on or off, their image surface (VDB_)
VID_SPRITES     = $100B                ; sprite entries set, in the card's layout (VSP_)
VID_DRAW        = $100C                ; one of the card's draw commands, its arguments as the card takes them (VWB_)
VID_FLOAD       = $100D                ; (S12e, interface 2) a surface's bytes from an open file, by DMA (VFB_)
VID_MODE        = $100E                ; (interface 4, OODOS 2.12) an entry of the card's list of screen modes (VMB_)
VID_SCREEN      = $100F                ; (interface 4) the screen mode changed while the display is held: A the mode
                                       ;   (VSM_CURRENT only to ask); A the one before
VID_WRITE       = $1010                ; (interface 6, OODOS 2.14) a rectangle of a surface from the caller's memory,
                                       ;   by DMA (VRB_)
VID_READ        = $1011                ; (interface 6) a rectangle of a surface into the caller's memory, by DMA (VRB_)
; group $11, sound (S12c: the OO-2's sound card, revision 3; hw/future/s12c-sound.md). SND_INFO, and SND_CMD's
; commands that read the card's state, are open to any program; the rest need the card held by the caller
; (E_NOTFOUND if no one holds it, E_BUSY if another does). An object (a load, a stream) is named by its handle,
; the card's, which OODOS gives (SND_OBJ_FIRST up)
SND_INFO        = $1100                ; the card, its firmware and store, and who holds it, into a block (SNI_)
SND_OPEN        = $1101                ; take the card (exclusive: E_BUSY if it is held); A reserved, 0
SND_CLOSE       = $1102                ; give it back: every sound stopped, the mix as at boot, the caller's objects freed
SND_LOAD        = $1103                ; one of the card's loads, its data from memory by DMA (SNL_); A the new object
SND_FREE        = $1104                ; free the object in A (stopped first if it plays)
SND_CMD         = $1105                ; one of the card's commands, its arguments and results as the card has them (SNC_)
SND_FLOAD       = $1106                ; (S12e, interface 2) one of the card's loads, its data from an open file by DMA
                                       ;   (SNL_, its SNL_FILE the file); A the new object; (interface 4, OODOS 2.18)
                                       ;   with SNL_FLAGS's SLF_NOWAIT, back once the load has begun, its end an
                                       ;   IEK_SOUND event, SEV_LOADED
; group $12, input (S12a): the USB card's raw events, the mouse, the gamepads and the game port, as IE_ records;
; (S12e, interface 2) and the sound card's events, for the program that holds it (INK_SOUND, IEK_SOUND)
IN_OPEN         = $1200                ; own the input device: A's low byte the kinds (INK_), its high byte INO_ flags
IN_CLOSE        = $1201                ; give it back: the console's keys and the card's settings as they were
IN_READ         = $1202                ; events into a buffer (IRB_); A the events read
IN_FLUSH        = $1203                ; the events waiting thrown away; A how many
IN_STATUS       = $1204                ; the device's state (ISB_); anyone may ask
IN_ENABLE       = $1205                ; the kinds of event wanted: A INK_ bits; A the kinds now
IN_CONFIG       = $1206                ; the keyboard's repeat, layout and lights, the mouse's mode (ICB_)
IN_WAIT         = $1207                ; (interface 4) wait until an event is queued or A milliseconds pass; A the
                                       ;   events waiting, 0 if the time passed (they stay queued, for IN_READ)
; group $13, timing (S12a): the clocks, a sleep, and the VIA's timer 1 for the program's own use
TM_OPEN         = $1300                ; own a timer: A TM_T1; then its registers are the program's
TM_CLOSE        = $1301                ; give it back, its registers put back: A TM_T1
TM_MS           = $1302                ; A (low) and X (high): the milliseconds since the machine started
TM_TICKS        = $1303                ; A and X: the kernel's ticks since then
TM_SLEEP        = $1304                ; wait A milliseconds (Break ends the program)
TM_INFO         = $1305                ; the tick's period, the VIA's clock, timer 1's owner (TIB_)
; group $14, serial (S12a): COM2, the serial card's second port (COM1 is the console's)
SIO_OPEN        = $1400                ; own a port: A SIO_COM2 (SIO_COM1: E_BUSY, the console's)
SIO_CLOSE       = $1401                ; give it back, its UART put back: A the port
SIO_CONFIG      = $1402                ; its speed, format and flow control (SCB_)
SIO_READ        = $1403                ; bytes received (SRB_); A the bytes read
SIO_WRITE       = $1404                ; bytes sent (SRB_); A the bytes written
SIO_STATUS      = $1405                ; bytes waiting, line errors, the modem lines (SSB_)
; group $15, the OO-AP (OODOS 2.14, oodos issue 13): the OO-2's math card, held by one program at a time, which drives
; its scalar registers itself while it holds it (APM_, APB_ below; the Programmer's Guide, chapter 7, "The OO-AP")
AP_INFO         = $1500                ; the card, its firmware and who holds it, into a block (APB_); anyone may ask
AP_OPEN         = $1501                ; take the card (exclusive: E_BUSY if it is held): A the mode (APM_); checked,
                                       ;   reset and cleared; A (low) and X (high) its registers' address
AP_CLOSE        = $1502                ; give it back, reset and cleared: A reserved, 0
; (OODOS 2.18, interface 2: oodos issue 272) the card's jobs and its direct mode, for the holder alone (E_NOTFOUND if
; no one holds it, E_BUSY if another does): vector memory by handles, which OODOS names, moved by DMA (channel 4);
; jobs and overlays sent through the card's command ring, which OODOS keeps; and the direct registers given over
AP_ALLOC        = $1503                ; vector memory, zeroed (APA_); A its handle
AP_FREE         = $1504                ; free the handle in A
AP_WRITE        = $1505                ; bytes from the caller's memory into a handle, by DMA (APX_)
AP_READ         = $1506                ; a handle's bytes into the caller's memory, by DMA (APX_)
AP_UCLOAD       = $1507                ; a microcode overlay from the caller's memory, by DMA (APU_)
AP_UCFLOAD      = $1508                ; an overlay from an open file (APU_, its APU_DATA the file's handle)
AP_JOB          = $1509                ; one job, waited for or polled (APJ_); A 0, or 1 polled and still running
AP_BATCH        = $150A                ; up to AP_BATCH_MAX jobs in order, with a write before and a read after, waited
                                       ;   for or polled (APQ_); A as AP_JOB's
AP_FLOAD        = $150B                ; a handle's bytes from an open file, by DMA (APL_)
AP_PROG         = $150C                ; define or free a direct-mode program (APP_)
AP_DIRECT       = $150D                ; the direct registers the caller's until AP_CLOSE: A reserved, 0; A (low) and X
                                       ;   (high) the card's registers' address
; (end of the functions)

; --- the groups' interface versions, as OS_VERSION's table gives them --------------------------------------------
OS_GROUPS       = $16                  ; groups $00-$15: those with no functions yet have version 0 ($07-$0F); ($15
                                       ;   from OODOS 2.14: a block of 2.0's length, 56 bytes, ends at $14)
OS_IFACE_SYS    = 7                    ; group $00's (2: OS_TIME_GET and OS_TIME_SET; 3: S8's OS_STATUS, OS_NOTICE, OS_MONITOR;
                                       ; 4: build 9's OS_REBOOT; 5: OSV_PATCH, OODOS 2.3.1; 6: OS_CARDS, OODOS 2.10;
                                       ; 7: OS_STATUS's STB_CPUS, OODOS 2.14, oodos issue 186)
OS_IFACE_CON    = 11                   ; group $01's (2: CON_EWRITE, and the streams, OODOS 2.3; 3: CON_FG, OODOS 2.4;
                                       ; 4: CON_CLEAR and CON_MODE, OODOS 2.8; 5: CON_FORGET, OODOS 2.10; 6: CON_SIZE,
                                       ; CON_FONT, CON_CELLS, CON_SCREEN and CNM_SIZE, OODOS 2.12; 7: CON_POINTER, OODOS 2.12;
                                       ; 8: CON_PTRSHAPE, OODOS 2.13; 9: COM1 a terminal of its own, the escape codes'
                                       ; answers, OODOS 2.13; 10: full-screen programs on COM1: CON_CELLS
                                       ; there, CON_SIZE's CSB_FLAGS and its ask, OODOS 2.14;
                                       ; 11: sixel images on the main screen's terminals, CSF_SIXEL
                                       ; there, OODOS 2.14)
OS_IFACE_MEM    = 2                    ; group $02's, memory (S12f; 2: MAF_SHARED, OODOS 2.3)
OS_IFACE_FS     = 2                    ; group $03's, when OOFS.BIN is loaded (else 0: no file calls); 2: CP/M
OS_IFACE_PROC   = 5                    ; group $04's, when OOFS.BIN is loaded (else 0: no loader); 2: PROC_START to
                                       ; PROC_OUTBUF, OODOS 2.3; 3: PRF_PARK and PLF_PARKED, OODOS 2.4; 4: PROC_PATH
                                       ; and the environment, PROC_ENVGET to PROC_ENVLIST, OODOS 2.14; 5: threads,
                                       ; TH_START to TH_WAKE, OODOS 2.17
OS_IFACE_FNT    = 1                    ; group $05's, fonts (OODOS 2.9)
OS_IFACE_DBG    = 1                    ; group $06's, debug (OODOS 2.14)
OS_IFACE_VID    = 6                    ; group $10's, video (S12b; 2: S12e's VID_FLOAD; 3: an open font as VID_LAYER's
                                       ;   TILE and VOP_TEXT's font, OODOS 2.9; 4: screen modes, VID_OPEN's A,
                                       ;   VID_MODE and VID_SCREEN, OODOS 2.12; 5: VSF_BANK, OODOS 2.14; 6: VID_WRITE
                                       ;   and VID_READ, OODOS 2.14)
OS_IFACE_SND    = 4                    ; group $11's, sound (S12c; 2: S12e's SND_FLOAD, SOP_MUSIC_THRESH;
                                       ; 3: SND_OBJECTS 256, OODOS 2.13; 4: SND_FLOAD's SLF_NOWAIT and SEV_LOADED,
                                       ; OODOS 2.18)
OS_IFACE_IN     = 4                    ; group $12's, input (S12a; 2: S12e's INK_SOUND, the sound card's events; 3: Caps Lock, OODOS 2.1;
                                       ; 4: IN_WAIT, OODOS 2.7)
OS_IFACE_TM     = 1                    ; group $13's, timing (S12a)
OS_IFACE_SIO    = 1                    ; group $14's, serial (S12a)
OS_IFACE_AP     = 2                    ; group $15's, the OO-AP (OODOS 2.14), with or without the card; 2: the jobs
                                       ; and the direct mode, AP_ALLOC to AP_DIRECT, OODOS 2.18

; --- errors: carry set, the code in A; one set for every group (D1) ---------------------------------------------
E_NOFUNC        = $0001                ; no function has that number
E_BADARG        = $0002                ; an argument is out of range
E_NOMEM         = $0003                ; not enough memory
E_NOTFOUND      = $0004                ; no such thing (an allocation, a handle)
E_FULL          = $0005                ; a table OODOS keeps is full
E_BUSY          = $0006                ; in use by another
; A program OODOS ends itself gets one of these as its exit code:
E_BREAK         = $0007                ; Break (the USB keyboard's Pause) ended it
E_FAULT         = $0008                ; it ran BRK or COP
; A device's (S5, the block devices; the file calls give them from S6):
E_IO            = $0009                ; the device failed (a read or write error, no answer in time)
E_NOMEDIA       = $000A                ; no card (or disk) in the slot
E_WPROT         = $000B                ; write-protected, or mounted read-only
E_CHANGED       = $000C                ; the card was changed since the last call: what was cached of it is gone
; The file group's (S6: OOFS's return codes mapped into this set):
E_EXISTS        = $000D                ; the name is taken, in any case
E_NOTEMPTY      = $000E                ; the folder has entries
E_NOTDIR        = $000F                ; a file where a folder is needed
E_ISDIR         = $0010                ; a folder where a file is needed
E_BADNAME       = $0011                ; a name or path the rules refuse
E_NOSPACE       = $0012                ; the volume is full
E_BADFS         = $0013                ; no OOFS volume there, or one of a format version OODOS doesn't read
E_DAMAGED       = $0014                ; the volume breaks the format's rules or is marked damaged: fsck.oofs first
; The clock's:
E_NOTIME        = $0015                ; the real-time clock has no time: never set, or its battery failed
; The loader's (S7):
E_BADPROG       = $0016                ; not a program this OODOS runs: a .816 header, segment or relocation refused
E_UNSUPP        = $0017                ; the volume can't do that: a folder or an item a CP/M volume doesn't keep
; The device groups' (S12):
E_NODEV         = $0018                ; no such device: its card isn't fitted, or isn't a revision OODOS drives
E_APERTURE      = $0019                ; no room in the video aperture: unmap a surface first (S12b)
E_BADFONT       = $001A                ; (OODOS 2.9) not a font OODOS loads: a PSF2 header or size it refuses
E_NOJOB         = $001B                ; (OODOS 2.18) the OO-AP's: a poll with no job to poll (none sent, or taken)

; --- OS_VERSION's block (little-endian; its length first, so it grows at its end) --------------------------------
OSV_LEN         = 0                    ; 2: in, the block's room in bytes (2 at least); out, the bytes filled
OSV_MAJOR       = 2                    ; 1: OODOS's major version (2)
OSV_MINOR       = 3                    ; 1: its minor (0)
OSV_BUILD       = 4                    ; 2: the build number
OSV_FLAGS       = 6                    ; 1: OSVF_ bits
OSV_PATCH       = 7                    ; 1: (interface 5) its patch: 1 in 2.3.1; 0 in a release with none
OSV_ROMMAJ      = 8                    ; 1: the ROM BIOS's major version
OSV_ROMMIN      = 9                    ; 1: its minor
OSV_RECVER      = 10                   ; 2: the boot record's version
OSV_NGROUPS     = 12                   ; 2: the groups in the table that follows
OSV_GROUPS      = 14                   ; 2 a group: group n's interface version (0: no such group), from group 0
OSV_SIZE        = OSV_GROUPS + 2 * OS_GROUPS
OSVF_DEV        = $01                  ; OSV_FLAGS: a development build (2.0-dev): the interface isn't frozen yet

; --- OS_TIME_GET's and OS_TIME_SET's block: a date and time, local, as the real-time clock keeps it -------------
TMB_LEN         = 0                    ; 2: in, the block's room (TMB_SIZE at least); out (OS_TIME_GET), the bytes filled
TMB_YEAR        = 2                    ; 2: 2000-2199
TMB_MONTH       = 4                    ; 1: 1-12
TMB_DAY         = 5                    ; 1: 1-31
TMB_HOUR        = 6                    ; 1: 0-23
TMB_MINUTE      = 7                    ; 1: 0-59
TMB_SECOND      = 8                    ; 1: 0-59
TMB_WEEKDAY     = 9                    ; 1: out, 1-7, 1 Sunday (OS_TIME_SET works it out)
TMB_MS          = 10                   ; 2: out, 0-999 (OS_TIME_SET starts the second at the call)
TMB_SIZE        = 12

; --- OS_STATUS's block (S8): what the kernel counts, as its console's ^T says it -------------------------------
STB_LEN         = 0                    ; 2: in, the block's room (2 at least); out, the bytes filled
STB_FLAGS       = 2                    ; 2: reserved, 0
STB_MS          = 4                    ; 4: the milliseconds since the machine started
STB_TICKS       = 8                    ; 4: the kernel's ticks since then
STB_SPURIOUS    = 12                   ; 2: spurious interrupts counted
STB_UNCLAIMED   = 14                   ; 2: interrupts no driver claimed, their cards silenced
STB_KLOST       = 16                   ; 2: keys a full queue dropped (stops at 65,535)
STB_PROCS       = 18                   ; 2: programs there are, the caller among them (2.3: the background's and those not collected too)
STB_FREE        = 20                   ; 4: the memory free, in bytes (the page allocator's)
STB_POOL        = 24                   ; 4: bank 0's pool free, in bytes (stacks and direct pages)
STB_CPUS        = 28                   ; 2: (interface 7, OODOS 2.14) the CPUs OODOS brought up (1 today)
STB_SIZE        = 30

; --- OS_CARDS's block (interface 6, OODOS 2.10): a header, then an entry for each card, in module order ----------
; An entry is CDB_ESIZE bytes: what the caller asked for, or OODOS's whole entry (CDE_SIZE now), whichever is less.
; A later OODOS may make the entry longer at its end: a caller that asks for the size it knows gets that size.
OS_CARDS_MAX    = 15                   ; the cards there can be: modules 0-$E
CDB_LEN         = 0                    ; 2: in, the block's room (CDB_ENTRY at least); out, the bytes filled
CDB_COUNT       = 2                    ; 1: out: the entries filled (whole ones)
CDB_ESIZE       = 3                    ; 1: in, the entry's size the caller reads (0: OODOS's whole entry); out, each
                                       ;    entry's size in the block, the step from one to the next
CDB_ENTRY       = 4                    ; the entries, from here
CDE_MODULE      = 0                    ; 1: the card's module, 0-$E (its registers at $F8m000)
CDE_ID          = 1                    ; 1: its ID byte: the type in the high nibble, the board's revision in the low
CDE_FLAGS       = 2                    ; 1: CDF_ bits
CDE_CLASS       = 3                    ; 1: a protocol card's class (DP_CLASS), else 0
CDE_BOARD       = 4                    ; 1: the board's revision, the ID's low nibble
CDE_PROTO       = 5                    ; 1: a protocol card's protocol version (DP_VERSION), else 0
CDE_FWMAJ       = 6                    ; 1: the firmware's version, major (with CDF_FW; else $FF)
CDE_FWMIN       = 7                    ; 1:   and minor (with CDF_FW; else $FF)
CDE_FWBUILD     = 8                    ; 2: a protocol card's firmware build (DP_FWBUILD), else 0
CDE_MEM         = 10                   ; 2: a protocol card's memory in 64 KB units (DP_MEMSIZE), else 0
CDE_HWREV       = 12                   ; 1: a protocol card's board revision as it reports it (DP_HWREV), else 0
                                       ; 13-15: reserved, 0
CDE_FEATURES    = 16                   ; 8: the firmware's feature bits: a protocol card's DP_FEATURES (bytes 0-1 the
                                       ;    protocol's, 2-7 its class's); a register card's IO_FWFEAT in byte 0
                                       ;    (with CDF_FWREG); else 0
CDE_NAME        = 24                   ; 32: the ROM's name for the card, ASCII, 0-padded
CDE_SIZE        = 56
CDF_DP          = $01                  ; CDE_FLAGS: a protocol card: CLASS, PROTO, FWBUILD, MEM, HWREV and the 8
                                       ;   feature bytes are its registers'
CDF_FW          = $02                  ;   FWMAJ and FWMIN are its running firmware's version
CDF_FWREG       = $04                  ;   a register card's version registers (IO_FWMAJ-IO_FWFEAT): the version and
                                       ;   FEATURES' byte 0 are theirs
CDF_IDENT       = $08                  ;   the version is from the SD card's IDENTIFY sector (it has no registers for it)

; --- group $01, the console: CON_MODE's bits (interface 4, OODOS 2.8) --------------------------------------------
CNM_KEYS        = $0001                ; CON_MODE: the USB keyboard's editing keys as a terminal's sequences (ESC [ A ...)
CNM_SIZE        = $0002                ;   (interface 6) a change of the terminal's size reported in its input, before its
                                       ;   next key: ESC [ 8 ; rows ; cols t
; (interface 6, OODOS 2.12) CON_SIZE's block
CSB_LEN         = 0                    ; 2: in, its room (2 at least); out, the bytes filled
CSB_COLS        = 2                    ; 2: the columns
CSB_ROWS        = 4                    ; 2: the rows
CSB_CELLW       = 6                    ; 1: a cell's width in pixels, 0 if the terminal has no screen
CSB_CELLH       = 7                    ; 1: its height
CSB_FONT        = 8                    ; 2: the font the terminal draws in (a font number, of any cell), 0 none
CSB_FLAGS       = 10                   ; 2: (interface 10, OODOS 2.14) in, CSF_ASK; out, CSF_ the terminal's
CSB_SIZE        = 12
CSF_ASK         = $0001                ; in: (COM1) the far end asked its size, and what it draws, first (250 ms at most)
CSF_REMOTE      = $0002                ; out: the far end draws: CON_CELLS go out as escape codes, keys come as sequences
CSF_UTF8        = $0004                ;   it shows UTF-8: code page 437's frames and shades go as their own characters
CSF_SIXEL       = $0008                ;   it has sixel images (its answer to ESC [ c has 4)
CSF_ANSWERED    = $0010                ;   it answered the last ask
; CON_CELLS's
CCB_LEN         = 0                    ; 2: 16
CCB_COL         = 2                    ; 2: the rectangle's left column, from 0
CCB_ROW         = 4                    ; 2: its top row, from 0
CCB_W           = 6                    ; 2: its width, in cells
CCB_H           = 8                    ; 2: its height
CCB_BUF         = 10                   ; 4: the cells, 2 bytes each: the character, then the attribute (+13 0)
CCB_PITCH       = 14                   ; 2: the bytes from a row's first cell to the next row's; 0: the width x 2
CCB_SIZE        = 16
; (interface 7, OODOS 2.12) CON_POINTER's
CPB_LEN         = 0                    ; 2: 8
CPB_X           = 2                    ; 2: the pointer's place in the screen's pixels: across,
CPB_Y           = 4                    ; 2:   and down
CPB_SHAPE       = 6                    ; 2: CPS_
CPB_SIZE        = 8
CPS_NONE        = 0                    ; CPB_SHAPE: hidden
CPS_ARROW       = 1                    ;   the arrow, its tip at the place
CPS_BUSY        = 2                    ;   the hourglass (busy), its middle at the place
; (interface 8, OODOS 2.13) CON_PTRSHAPE's: a shape for CPS_ARROW, on a video card that draws the pointer itself
PSB_LEN         = 0                    ; 2: 16
PSB_W           = 2                    ; 2: the shape's width, 1-64; 0: the card's own arrow again (the rest not read)
PSB_H           = 4                    ; 2: its height, 1-64
PSB_FMT         = 6                    ; 2: VFMT_I4, VFMT_I8 or VFMT_RGB444
PSB_HOTX        = 8                    ; 1: the hotspot, the pixel at the place: across,
PSB_HOTY        = 9                    ; 1:   and down
PSB_PAL         = 10                   ; 2: VFMT_I4's palette slice, 0-15 (a pixel's colour slice x 16 + the pixel)
PSB_BUF         = 12                   ; 4: the pixels, rows top first, each the width x the format's bits rounded up
                                       ;   to 16 bits (+15 0)
PSB_SIZE        = 16

; --- group $02, memory: the unit, the flags and the blocks (os.h's, byte for byte; S12f) ------------------------
; Every block is in the CPU's RAM, below $F00000, so DMA reaches it too; never in banks 0 and 1, which are OODOS's.
MEM_PAGE        = 256                  ; the unit: a block is whole pages, on a page's start
MEM_BANK        = 256                  ; a bank's pages (64 KB): a block within one bank is this many at most
MAF_CROSS       = $0001                ; MAB_FLAGS: the block may cross banks (without it, it is within one);
MAF_BANK        = $0002                ;   it starts on a bank's start;
MAF_INBANK      = $0004                ;   it is in the bank MAB_BANK names (not with MAF_CROSS)
MAF_SHARED      = $0008                ;   (interface 2) it is shared with another process running beside the caller
MAB_LEN         = 0                    ; 2: its length, MAB_SIZE at least
MAB_FLAGS       = 2                    ; 2: MAF_ bits; the others reserved, 0
MAB_PAGES       = 4                    ; 2: the pages, 1 or more (MEM_BANK at most without MAF_CROSS)
MAB_BANK        = 6                    ; 2: with MAF_INBANK, the bank (2 or more); else reserved, 0
MAB_SIZE        = 8
MIB_LEN         = 0                    ; 2: in, the block's room (2 at least); out, the bytes filled
MIB_TOTAL       = 2                    ; 2: the CPU's RAM, in pages (banks 0 and 1, OODOS's, among them)
MIB_FREE        = 4                    ; 2: the pages free, in runs of any length
MIB_LARGEST     = 6                    ; 2: the longest free run: the most a block with MAF_CROSS can have now
MIB_LARGEST1    = 8                    ; 2: the longest free run within one bank: the most a block without it can have
MIB_HELD        = 10                   ; 2: the pages the caller holds: its segments and its blocks
MIB_BLOCKS      = 12                   ; 2: the caller's blocks (MEM_ALLOC's)
MIB_BPAGES      = 14                   ; 2: their pages
MIB_POOL        = 16                   ; 2: bank 0's pages the caller holds: its direct page and stack (and before
                                       ;   OODOS 2.3, its command line's page)
MIB_SIZE        = 18

; --- group $03, files: limits, flags and the blocks (os.h's structs, byte for byte) ------------------------------
FS_HANDLES      = 32                   ; handles open at once, every program's together
FS_VOLUMES      = 8                    ; volumes mounted at once
FS_NAME_MAX     = 255                  ; an entry's name, in characters (Latin-1)
FS_VOLNAME_MAX  = 31                   ; a volume's name as mounted
FSM_RDONLY      = $0001                ; FS_MOUNT: read-only
FSM_CARD        = $0002                ;   the whole card (unit 0), not an image file on it
FSM_CPM         = $0004                ;   a CP/M image: MTB_USER and MTB_FORMAT say which (interface 2)
FSO_READ        = $0001                ; FS_OPEN's modes
FSO_WRITE       = $0002
FSO_CREATE      = $0004                ;   a file made if it isn't there
FSO_TRUNC       = $0008                ;   its length set to 0 (with FSO_WRITE)
FSO_EXCL        = $0010                ;   with FSO_CREATE: E_EXISTS if it is there
FSO_APPEND      = $0020                ;   each write at the end
FSS_SET         = $0000                ; FS_SEEK: from the start,
FSS_CUR         = $0001                ;   from the position (the offset signed),
FSS_END         = $0002                ;   from the end (signed)
FSK_FOLDER      = $0001                ; FIB_KIND
FSK_FILE        = $0002
FSF_LOCKED      = $0001                ; FIB_FLAGS: can't be written, truncated, renamed, moved or deleted
FSF_HIDDEN      = $0002
FSF_SYSTEM      = $0004
FSF_BUNDLE      = $0008                ;   a folder's only
FSF_CUSTOMICON  = $0010
FSF_ARCHIVED    = $0020
FSW_FLAGS       = $0001                ; FIB_WHICH: what FS_SETINFO changes
FSW_CREATED     = $0002
FSW_MODIFIED    = $0004
FSW_ACCESSED    = $0008
FSW_TYPE        = $0010
FSW_CREATOR     = $0020
FSW_FINDER      = $0040
FSV_RDONLY      = $0001                ; VIB_FLAGS: mounted read-only
FSV_CARD        = $0002                ;   the whole card, unit 0
FSV_CPM         = $0004                ;   a CP/M image's user area: VIB_USER and VIB_FORMAT say which
; FS_MOUNT's block
MTB_LEN         = 0                    ; 2: its length, 12 (18 with the CP/M fields)
MTB_FLAGS       = 2                    ; 2: FSM_
MTB_PATH        = 4                    ; 4: the image file's 0-ended path on the card's FAT volume (not with FSM_CARD)
MTB_NAME        = 8                    ; 4: the name to mount it as, 0-ended, or 0 for the volume's own
MTB_USER        = 12                   ; 2: FSM_CPM: the user area, 0-15 (interface 2)
MTB_FORMAT      = 14                   ; 4: FSM_CPM: the format's 0-ended name, or 0: by the image's size
MTB_SIZE        = 18
; FS_VOLINFO's
VIB_LEN         = 0                    ; 2: its length, up to 144
VIB_INDEX       = 2                    ; 2: in: the nth mounted volume, from 0
VIB_FLAGS       = 4                    ; 2: FSV_
VIB_UNIT        = 6                    ; 2: its block unit
VIB_BLOCKS      = 8                    ; 4: the volume's blocks
VIB_FREE        = 12                   ; 4: free
VIB_BLKSIZE     = 16                   ; 4: a block's bytes
VIB_FILES       = 20                   ; 4: files on it
VIB_FOLDERS     = 24                   ; 4: folders
VIB_CHANGE      = 28                   ; 4: its change counter
VIB_NAME        = 32                   ; 32: its name as mounted, 0-ended
VIB_LABEL       = 64                   ; 64: the volume's own name, 0-ended
VIB_USER        = 128                  ; 2: FSV_CPM: the user area (interface 2)
VIB_FORMAT      = 130                  ; 14: FSV_CPM: the format's name, 0-ended
VIB_SIZE        = 144
; FS_OPEN's
OPB_LEN         = 0                    ; 2: 8
OPB_MODE        = 2                    ; 2: FSO_
OPB_PATH        = 4                    ; 4: the 0-ended path
OPB_SIZE        = 8
; FS_READ's and FS_WRITE's
RWB_LEN         = 0                    ; 2: 12
RWB_HANDLE      = 2                    ; 2
RWB_BUF         = 4                    ; 4: the buffer (not crossing a bank)
RWB_COUNT       = 8                    ; 2: the bytes to move
RWB_DONE        = 10                   ; 2: out: the bytes moved
RWB_SIZE        = 12
; FS_SEEK's
SKB_LEN         = 0                    ; 2: 10
SKB_HANDLE      = 2                    ; 2
SKB_OFFSET      = 4                    ; 4: signed for FSS_CUR and FSS_END
SKB_WHENCE      = 8                    ; 2: FSS_
SKB_SIZE        = 10
; FS_TRUNCATE's
TRB_LEN         = 0                    ; 2: 8
TRB_HANDLE      = 2                    ; 2
TRB_LENGTH      = 4                    ; 4
TRB_SIZE        = 8
; FS_INFO's, FS_SETINFO's and FS_READDIR's: an entry
FIB_LEN         = 0                    ; 2: its length, up to FIB_SIZE (FIB_ID at least)
FIB_HANDLE      = 2                    ; 2: in: a handle (FS_READDIR's folder; the others' when FIB_PATH is 0)
FIB_PATH        = 4                    ; 4: in: the entry's 0-ended path, or 0
FIB_WHICH       = 8                    ; 2: in: FS_SETINFO's FSW_ bits
FIB_ID          = 12                   ; 4: its ID, which never changes (+10 reserved, 0)
FIB_PARENT      = 16                   ; 4: its folder's ID
FIB_KIND        = 20                   ; 2: FSK_
FIB_FLAGS       = 22                   ; 2: FSF_
FIB_TYPE        = 24                   ; 4: its type, four characters
FIB_CREATOR     = 28                   ; 4: its creator
FIB_CREATED     = 32                   ; 4: dates in FAT's packed form, 0 for none
FIB_MODIFIED    = 36                   ; 4
FIB_ACCESSED    = 40                   ; 4
FIB_LENGTH      = 44                   ; 4: a file's data, in bytes
FIB_ATTRLEN     = 48                   ; 4: its attribute stream's bytes
FIB_ENTRIES     = 52                   ; 4: a folder's entries
FIB_CHANGE      = 56                   ; 4: a folder's change counter
FIB_FINDER      = 60                   ; 32: the Finder's bytes
FIB_NAMELEN     = 92                   ; 2: the name's characters
FIB_NAME        = 94                   ; 256: the name, 0-ended (the root's empty)
FIB_SIZE        = 350
; FS_RENAME's
RNB_LEN         = 0                    ; 2: 12 (+2 reserved, 0)
RNB_FROM        = 4                    ; 4: the entry's 0-ended path
RNB_TO          = 8                    ; 4: its new path
RNB_SIZE        = 12
; FS_AGET's, FS_ASET's, FS_ADEL's and FS_ANEXT's
ATB_LEN         = 0                    ; 2: 24
ATB_HANDLE      = 2                    ; 2: the handle, when ATB_PATH is 0
ATB_PATH        = 4                    ; 4: the entry's path, or 0
ATB_TAG         = 8                    ; 4: the item's tag; FS_ANEXT's in the one before (0 the first), out the next
ATB_BUF         = 12                   ; 4: FS_AGET's buffer, FS_ASET's value
ATB_CAP         = 16                   ; 4: FS_AGET: the buffer's room; FS_ASET: the value's bytes
ATB_VLEN        = 20                   ; 4: out: the value's bytes
ATB_SIZE        = 24

; --- group $04, processes: limits, values and the blocks (os.h's, byte for byte) -----------------------------------
PROC_ARGMAX     = 255                  ; a command line's characters at most (and its 0 after them)
PROC_HOLD_MAX   = 50                   ; (interface 2) the milliseconds PROC_HOLD grants at most (may rise)
PW_EXIT         = $0000                ; PROC_RUN's X, how the program ended: OS_EXIT or RTL, A its exit code;
PW_BREAK        = $0001                ;   Break (A E_BREAK);
PW_FAULT        = $0002                ;   BRK or COP (A E_FAULT)
; PROC_RUN's block
PRB_LEN         = 0                    ; 2: its length, 12
PRB_FLAGS       = 2                    ; 2: PROC_START's, PRF_ bits; the others, and all of PROC_RUN's, reserved, 0
PRB_PATH        = 4                    ; 4: the program's 0-ended path: a .816 file, or a bundle (its COMMAND.816)
PRB_ARGS        = 8                    ; 4: its 0-ended command line, or 0 for none
PRB_SIZE        = 12
PRF_PARK        = $0001                ; (interface 3) PRB_FLAGS: it waits for the foreground before it takes the display or the keys
; (interface 2) PROC_WAIT's block
PWB_LEN         = 0                    ; 2: its length, 10 or more
PWB_FLAGS       = 2                    ; 2: PWF_ bits; the others reserved, 0
PWB_ID          = 4                    ; 2: in, the child's ID, 0 for any child; out, the child collected
PWB_EXIT        = 6                    ; 2: out: its exit code
PWB_HOW         = 8                    ; 2: out: how it ended (PW_)
PWB_OUT         = 10                   ; 2: out, if the length is 12 or more: why its redirected output wasn't all written (E_), 0 it was
PWB_SIZE        = 12
PWF_NOHANG      = $0001                ; PWB_FLAGS: don't wait: E_BUSY if no such child has ended yet
; (interface 2) PROC_LIST's block: a header, then an entry for each process, as many as fit
PLB_LEN         = 0                    ; 2: in, the block's room (PLB_ENTRY at least); out, the bytes filled
PLB_COUNT       = 2                    ; 2: out: the entries filled
PLB_ENTRY       = 4                    ; PLE_SIZE bytes each, from here
PLE_ID          = 0                    ; 1: the process's ID
PLE_PARENT      = 1                    ; 1: its parent's (0 for OODOS's own)
PLE_STATE       = 2                    ; 1: PLS_
PLE_FLAGS       = 3                    ; 1: PLF_ bits
PLE_NAME        = 4                    ; 16: its name, ASCII, 0-padded
PLE_TICKS       = 20                   ; 4: the ticks it has run
PLE_SIZE        = 24
PLS_READY       = 1                    ; PLE_STATE: ready, waiting for the CPU
PLS_RUNNING     = 2                    ;   on the CPU
PLS_WAITING     = 3                    ;   waiting for something (a key, a time, a child)
PLS_ENDED       = 4                    ;   ended, its exit code kept until its parent collects it
PLF_FG          = $01                  ; PLE_FLAGS: it has the console (the foreground)
PLF_HOLD        = $02                  ;   it is in a hold (PROC_HOLD)
PLF_KERNEL      = $04                  ;   OODOS's own process
PLF_ADOPT       = $08                  ;   it takes its descendants' orphans (PROC_ADOPT)
PLF_PARKED      = $10                  ;   (interface 3) it waits until it is the foreground (PROC_FG)
; (interface 5) TH_START's block
THB_LEN         = 0                    ; 2: its length, THB_SIZE or more
THB_FLAGS       = 2                    ; 2: THF_ bits; the others reserved, 0
THB_ENTRY       = 4                    ; 4: where the thread starts, 24 bits (+7 0): the program's code, bank 2 or above
THB_ARG         = 8                    ; 4: its argument: A the low word and X the high at its entry
THB_STACK       = 12                   ; 2: its stack's bytes: 0 for 1,024; 256 to 16,384, rounded up to pages
THB_DP          = 14                   ; 2: its direct page's bytes: 0 for 256; 64 to 256 (a page either way)
THB_SIZE        = 16
TH_MAX          = 8                    ; (OODOS 2.17) a program's threads at most, the main one and those ended not yet
                                       ;   joined counted (TH_START's E_FULL)
THF_DETACH      = $0001                ; THB_FLAGS: nobody joins it; it is freed after its end
TJF_NOHANG      = $0001                ; TH_JOIN's Y: don't wait: E_BUSY if it still runs
TJF_DETACH      = $0002                ;   don't wait or collect: it is marked detached (collected now if it has ended)
; TH_WAIT's block (A/Y)
TWB_LEN         = 0                    ; 2: its length, TWB_SIZE or more
TWB_FLAGS       = 2                    ; 2: TWF_ bits; the others reserved, 0
TWB_ADDR        = 4                    ; 4: the address, 24 bits (+7 0): the program's memory, or its pages of bank 0
TWB_VALUE       = 8                    ; 2: the value it waits while it stays
TWB_MS          = 10                   ; 2: the most milliseconds to wait; 0 for no limit
TWB_SIZE        = 12
TWF_BYTE        = $0001                ; TWB_FLAGS: compare the byte at the address, not the word
TWH_WOKEN       = 0                    ; TH_WAIT's A: a TH_WAKE on the address woke it
TWH_CHANGED     = 1                    ;   the value differed when OODOS looked: it didn't sleep
TWH_TIME        = 2                    ;   the milliseconds passed
; (interface 2) PROC_STDIO's block: each stream a file's handle, or PROC_CONSOLE
SIB_LEN         = 0                    ; 2: its length, 10
SIB_FLAGS       = 2                    ; 2: SIF_ bits, the streams to set (0: none, only told); the others reserved, 0
SIB_IN          = 4                    ; 2: the input stream: in, if SIF_IN; out, as it was before the call
SIB_OUT         = 6                    ; 2: the output stream, likewise
SIB_ERR         = 8                    ; 2: the errors stream, likewise
SIB_SIZE        = 10
SIF_IN          = $0001                ; SIB_FLAGS: set the input stream
SIF_OUT         = $0002                ;   the output stream
SIF_ERR         = $0004                ;   the errors stream
PROC_OUTBUF_MIN = 512                  ; PROC_OUTBUF's sizes: 0 (no buffer), or these and between
PROC_OUTBUF_MAX = 16384
PROC_CONSOLE    = $FFFF                ; a stream that is the console
; PROC_CWD's
CWB_LEN         = 0                    ; 2: its length, 8
CWB_CAP         = 2                    ; 2: the buffer's room, its 0 included
CWB_BUF         = 4                    ; 4: the buffer (not crossing a bank)
CWB_SIZE        = 8
; (interface 4) PROC_PATH's
PPB_LEN         = 0                    ; 2: its length, 10
PPB_CAP         = 2                    ; 2: the buffer's room, its 0 included
PPB_BUF         = 4                    ; 4: the buffer (not crossing a bank)
PPB_ID          = 8                    ; 2: the process, 0 the caller
PPB_SIZE        = 10
; (interface 4) PROC_ENVGET's and PROC_ENVSET's (PROC_ENVLIST's is CWB_'s)
EVB_LEN         = 0                    ; 2: its length, 12
EVB_CAP         = 2                    ; 2: PROC_ENVGET's buffer's room, its 0 included; 0 for PROC_ENVSET
EVB_NAME        = 4                    ; 4: the name, 0-ended
EVB_BUF         = 8                    ; 4: PROC_ENVGET's buffer (not crossing a bank); PROC_ENVSET's value, 0-ended,
                                       ;   or 0 to remove the variable
EVB_SIZE        = 12
ENV_MAX         = 4096                 ; (interface 4) the whole environment's bytes, its names, '=', values and 0s
                                       ;   (may rise)
ENV_NAME_MAX    = 31                   ; a name's characters: letters, digits and '_', not starting with a digit,
                                       ;   compared without case (may rise)
ENV_VALUE_MAX   = 511                  ; a value's characters (may rise)

; --- group $05, fonts: limits, values and the blocks (os.h's, byte for byte; OODOS 2.9, the font manager) --------
; A font is a PSF2 file, SYSTEM:/System/Fonts/<family>/<W>x<H>.PSF, its glyphs in code page 437's order: a cell 1-8
; pixels wide and 1-16 high (a larger one is E_UNSUPP), 4,096 bytes of card memory whatever its height, laid out as
; a text layer's font (glyph n at n * 16, its rows from the top, the rows below its height 0).
FNT_MAX         = 128                  ; fonts on the card at once, in use or kept (may rise)
FNT_FIRST       = $0200                ; the first font number (the card's handle); they run to $027F
FNT_BUILTIN     = $0200                ; the console's font BOOT.BIN carries, OO Term 8x16: always there, never dropped
FNT_NAME_MAX    = 55                   ; a family's or a path's characters at most
FNT_CACHE_DEF   = 512                  ; the cache's budget at boot, in KB: unused fonts kept, 4 KB each
FNT_CACHE_TOP   = 2048                 ; the most FNT_CACHE takes
FNF_LOADED      = $0001                ; FOB_FLAGS: this open read the font from its file (it wasn't on the card)
FHF_BUILTIN     = $01                  ; FHB_FLAGS: the built-in font, FNT_BUILTIN
FHF_CONSOLE     = $02                  ;   the console's font
FHF_PATH        = $04                  ;   opened by a path, not a family
; FNT_INFO's block
FNI_LEN         = 0                    ; 2: in, its room (2 at least); out, the bytes filled
FNI_IFACE       = 2                    ; 2: the group's interface version, OS_IFACE_FNT
FNI_HELD        = 4                    ; 2: fonts on the card, the built-in among them
FNI_INUSE       = 6                    ; 2: those open by a program, or the console's
FNI_CONSOLE     = 8                    ; 2: the console's font
FNI_BUDGET      = 10                   ; 4: the cache's budget, in bytes: what unused fonts may hold
FNI_BYTES       = 14                   ; 4: card memory the fonts on the card hold, in bytes
FNI_MAX         = 18                   ; 2: FNT_MAX
FNI_SIZE        = 20
; FNT_OPEN's
FOB_LEN         = 0                    ; 2: 14
FOB_NAME        = 2                    ; 4: the 0-ended family ("Gohufont"), or a path (a name holding : or /)
FOB_WIDTH       = 6                    ; 1: the cell's width, 1-8 (0: 8; for a path, 0: the file's)
FOB_HEIGHT      = 7                    ; 1: its height, 1-16 (0: 16; for a path, 0: the file's)
FOB_FONT        = 8                    ; 2: out: the font's number
FOB_FWIDTH      = 10                   ; 1: out: its width
FOB_FHEIGHT     = 11                   ; 1: out: its height
FOB_FLAGS       = 12                   ; 2: out: FNF_
FOB_SIZE        = 14
; FNT_HELD's
FHB_LEN         = 0                    ; 2: in, its room (6 at least); out, the bytes filled
FHB_INDEX       = 2                    ; 2: in: which, from 0 (E_NOTFOUND past the last)
FHB_FONT        = 4                    ; 2: out: its number
FHB_WIDTH       = 6                    ; 1: out: its width
FHB_HEIGHT      = 7                    ; 1: out: its height
FHB_USERS       = 8                    ; 1: out: the programs that have it open
FHB_FLAGS       = 9                    ; 1: out: FHF_
FHB_NAME        = 10                   ; 32: out: its family or path, 0-ended (cut to 31 characters)
FHB_SIZE        = 42

; --- group $06, debug: levels, values and the block (os.h's, byte for byte; OODOS 2.14, the debug channel) --------
; A line is at most DBG_LINE characters (a longer one is cut, its last kept character made ~). On COM1 and COM2 it
; is marked, ESC _ d ; L ; ID ; NAME ESC \ (L its level's letter, ID the writer's process ID, NAME its name, 8
; characters at most, the extension left out), then its letter and a space, its level's colour, the text and CR LF;
; in a file, its letter, a space, the text and CR LF, with no escape codes. COM1 also gets the setting, ESC _ s ; DEST
; ; L ESC \ (DEST OFF, COM1, COM2 or FILE), at the start and each time it is set.
DBG_ERROR       = 1                    ; the levels: E, red
DBG_WARN        = 2                    ;   W, yellow
DBG_INFO        = 3                    ;   I, the terminal's own colour (the level sent with nothing set)
DBG_DEBUG       = 4                    ;   D, cyan
DBG_TRACE       = 5                    ;   T, dim
DBG_LINE        = 160                  ; a line's characters at most
DBG_SENT        = 0                    ; DBG_WRITE's A: every line sent,
DBG_FILTERED    = 1                    ;   none: the level is above the filter, or DEBUG OFF,
DBG_DROPPED     = 2                    ;   a line or more dropped, for want of room (counted, and said by a warning line)
DBG_OFF         = 0                    ; DCB_DEST: nothing sent
DBG_COM1        = 1                    ;   COM1, marked (the setting at the start: COM1, DBG_INFO)
DBG_COM2        = 2                    ;   COM2 at 115,200 baud 8-N-1, OODOS's meanwhile (SIO_OPEN: E_BUSY)
DBG_FILE        = 3                    ;   appended to a file, made if it isn't there
DBG_ASK         = $FFFF                ;   in: only told
DBG_PATH_MAX    = 255                  ; the file's path's characters at most
DCB_LEN         = 0                    ; 2: DCB_SIZE, or more
DCB_DEST        = 2                    ; 2: in: DBG_ASK, or where the lines go (DBG_OFF to DBG_FILE); out: where they go
DCB_LEVEL       = 4                    ; 2: in: the level filter, 1-5 (not read for DBG_OFF); out: the level filter
DCB_PATH        = 6                    ; 4: in, DBG_FILE: the file's full path, 0-ended (0: the one set before);
                                       ;   DBG_ASK: 0, or room for DBG_PATH_MAX + 1 bytes, filled with the file's path
DCB_DROPPED     = 10                   ; 2: out: the lines dropped since the setting (held at $FFFF)
DCB_WHY         = 12                   ; 2: out: why the file stopped (its lines then go to COM1): 0, or the error
DCB_RES         = 14                   ; 2: reserved, 0
DCB_SIZE        = 16

; --- the device groups (S12): what every one shares ---------------------------------------------------------------
; A device is opened by a program, which owns it (its process ID) until it closes it or ends; then OODOS puts the
; device back as it was before the open. An exclusive device has one owner at a time: another open is E_BUSY. A call
; on a device the caller hasn't opened: E_NOTFOUND if no one has, E_BUSY if another has. A card that isn't there:
; E_NODEV at the open. Each group's version is OS_VERSION's table's (>=, never =).

; --- group $12, input: kinds, flags and the blocks (os.h's, byte for byte) ----------------------------------------
INK_KEY         = $01                  ; IN_OPEN's, IN_ENABLE's kinds: the keyboard's keys, down and up
INK_MOUSE       = $02                  ;   the mouse: its movement, buttons and wheel
INK_GAME        = $04                  ;   the game port: its buttons, with the paddles
INK_DEVICE      = $08                  ;   a device plugged in or out
INK_PAD         = $10                  ;   the gamepads' buttons
INK_SOUND       = $20                  ;   (interface 2) the sound card's events, while the owner holds the card too
INK_ALL         = $3F
INO_TAKE        = $0100                ; IN_OPEN: the USB keyboard's characters kept from the console while the
                                       ;   owner runs (they still come in its key events); else the console has them too
IEK_KEY         = 1                    ; IE_KIND
IEK_MOUSE       = 2
IEK_GAME        = 3
IEK_DEVICE      = 4
IEK_PAD         = 5
IEK_SOUND       = 6                    ; (interface 2) one of the sound card's events: IES_ below
IEF_UP          = $01                  ; IE_FLAGS: a key's release (else its press)
IEF_REPEAT      = $02                  ;   the keyboard's repeat of the key held: no press of its own
IEF_CHAR        = $04                  ;   IE_CHAR holds the character the key made
IEF_LOST        = $80                  ;   events were lost to a full queue before this one
IN_QUEUE        = 64                   ; events the queue holds (a program doesn't rely on the number)
; An event: IE_SIZE bytes, little-endian
IE_KIND         = 0                    ; 1: IEK_
IE_FLAGS        = 1                    ; 1: IEF_
IE_UNIT         = 2                    ; 1: a gamepad's number, 0-3; else 0
IE_MODS         = 3                    ; 1: the keyboard's modifiers held, USB HID's order (left Ctrl, Shift, Alt, GUI, then right)
IE_TIME         = 4                    ; 4: when, in milliseconds since the machine started (TM_MS's count)
IE_CODE         = 8                    ; 2: key: its USB HID usage; mouse: its buttons; game: its buttons (bits 0-2);
                                       ;   pad: its buttons (USB_PAD_ order); device: DEVICES (low), PADS (high)
IE_X            = 10                   ; 2: mouse: its movement (signed), or its position in absolute mode; game:
                                       ;   paddles 0 (low) and 1 (high); pad: the buttons that changed
IE_Y            = 12                   ; 2: mouse: likewise; game: paddles 2 and 3
IE_Z            = 14                   ; 1: mouse: the wheel's movement (signed)
IE_CHAR         = 15                   ; 1: key: the character, with IEF_CHAR
IE_SIZE         = 16
; IEK_SOUND's: the card's event (oo-2's hw/design.md, "Sound", "Events"), its time on TM_MS's clock
IES_EVENT       = 2                    ; 1: the card's event kind (SEV_)
IES_STATUS      = 3                    ; 1: the card's status: 0, or its error (TUNE_JAM's E_JAM)
IES_DATA        = 8                    ; 8: the card's payload, +0-7 (0 past it); a payload longer than 8 bytes has
                                       ;   its +6-9 as +6-7, held at $FFFF (NEED's ms buffered, UNDERRUN_END's frames)
SEV_LOADED      = $10                  ; IES_EVENT: (interface 4, OODOS 2.18) OODOS's: a load SND_FLOAD began with
                                       ;   SLF_NOWAIT has ended; IES_STATUS 0 or OODOS's error (E_, the low byte: the
                                       ;   object then freed); +0-1 the object (STREAM_DATA's stream, 0 for
                                       ;   EFFECT_LOAD), +2-5 the bytes loaded, +6-7 the load's first two results
SEV_LOST        = $12                  ; IES_EVENT: the card dropped events to a full ring: +0-1 how many
SEV_TUNE_STARTED = $20                 ;   a tune's: +0-1 the tune, +2-3 the song
SEV_TUNE_STALL  = $21                  ;   +0-1 the tune, +2-5 ms since the last play call
SEV_TUNE_JAM    = $22                  ;   +0-1 the tune, +2-3 the 6510's address (IES_STATUS the card's E_JAM)
SEV_TUNE_ENDED  = $23                  ;   +0-1 the tune, +2-5 ms played
SEV_VOICE_DONE  = $30                  ;   an effect's voice: +0 the voice, +1 the effect
SEV_VOICE_STOLEN = $31                 ;   +0 the voice, +1 the effect, +2 the priority that took it
SEV_MUSIC_MARK  = $40                  ;   music: +0 the logical voice, +1 the marker, +2-3 the block
SEV_MUSIC_COUNT = $41                  ;   +0-1 the notes waiting, +2 the threshold (SOP_MUSIC_THRESH)
SEV_MUSIC_DONE  = $42                  ;   +0-1 the last block, +2-5 ms played
SEV_NEED        = $50                  ;   a stream: +0-1 the stream, +2-5 the room in bytes, +6-7 ms buffered
SEV_UNDERRUN    = $51                  ;   +0-1 the stream, +2-5 the frame position, +6-7 the underruns so far
SEV_UNDERRUN_END = $52                 ;   +0-1 the stream, +2-5 the frame position, +6-7 the frames missed
SEV_TRACK       = $53                  ;   +0-1 the stream playing now, +2-3 the one that ended
SEV_STREAM_ENDED = $54                 ;   +0-1 the stream, +2-5 the frames played
SEV_BEEP_DONE   = $60                  ;   the tone generator's sound ended (a BEEP's, or the console's bell)
SEV_MOD_POSITION = $80                 ;   a MOD: +0-1 the MOD, +2 the position, +3 its pattern
SEV_MOD_ENDED   = $81                  ;   +0-1 the MOD, +2-5 ms played
; IN_READ's block
IRB_LEN         = 0                    ; 2: its length, 12
IRB_FLAGS       = 2                    ; 2: IRF_
IRB_BUF         = 4                    ; 4: room for IRB_MAX events (not crossing a bank)
IRB_MAX         = 8                    ; 2: the events it has room for, 1 or more
IRB_DONE        = 10                   ; 2: out: the events read
IRB_SIZE        = 12
IRF_WAIT        = $0001                ; wait until at least one event is there
; IN_STATUS's block
ISB_LEN         = 0                    ; 2: in, its room (2 at least); out, the bytes filled
ISB_OWNER       = 2                    ; 2: the owner's process ID, 0 for none
ISB_KINDS       = 4                    ; 2: the kinds enabled (INK_), 0 when not open
ISB_WAITING     = 6                    ; 2: events waiting
ISB_LOST        = 8                    ; 2: events lost to a full queue since the open (stops at 65,535)
ISB_DEVICES     = 10                   ; 1: the card's DEVICES: bit 0 a keyboard, 1 a mouse, 2 a gamepad
ISB_PADS        = 11                   ; 1: the card's PADS: bit n gamepad n connected
ISB_MODS        = 12                   ; 1: the modifiers held now
ISB_MBUTTONS    = 13                   ; 1: the mouse's buttons now
ISB_GAME        = 14                   ; 1: the game port's buttons now (bits 0-2)
ISB_FLAGS       = 15                   ; 1: ISF_
ISB_PADDLES     = 16                   ; 4: the paddles now, 0-255 each
ISB_SIZE        = 20
ISF_TAKEN       = $01                  ; the console's keys are taken (INO_TAKE)
; IN_CONFIG's block: what ICB_WHICH names is set; then every field is filled with the setting now
ICB_LEN         = 0                    ; 2: its length, 12 (14 with ICB_CAPS, interface 3)
ICB_WHICH       = 2                    ; 2: ICW_
ICB_REPEAT      = 4                    ; 1: the repeat: bits 0-3 the rate ((n + 1) x 33 ms), 4-5 the delay ((n + 1) x 250 ms)
ICB_LAYOUT      = 5                    ; 1: the keyboard's layout, 0-15 (0 US)
ICB_LEDS        = 6                    ; 1: the lights: bit 0 Num Lock, 1 Caps Lock, 2 Scroll Lock
                                       ;   (a USB card whose firmware has Caps Lock: its light is the card's, bit 1 ignored)
ICB_MOUSE       = 7                    ; 1: the mouse: bit 0 absolute (IE_X, IE_Y its position), else relative
ICB_MAXX        = 8                    ; 2: absolute mode's limits
ICB_MAXY        = 10                   ; 2
ICB_CAPS        = 12                   ; 1: (interface 3) Caps Lock: ICC_ON, or ICC_NONE (filled: the card can't say)
                                       ; 1: reserved, 0
ICB_SIZE        = 14
ICW_REPEAT      = $0001
ICW_LAYOUT      = $0002
ICW_LEDS        = $0004
ICW_MOUSE       = $0008                ; the mode and both limits
ICW_CAPS        = $0010                ; (interface 3) Caps Lock, ICB_CAPS: a block of 14 bytes, a USB card whose firmware has Caps Lock
ICC_ON          = $01                  ; ICB_CAPS: Caps Lock is on
ICC_NONE        = $80                  ;   (filled) the card neither reads nor sets it: its firmware has no Caps Lock

; --- group $13, timing --------------------------------------------------------------------------------------------
TM_T1           = 1                    ; TM_OPEN's, TM_CLOSE's timer: the VIA's timer 1
; TM_INFO's block
TIB_LEN         = 0                    ; 2: in, its room (2 at least); out, the bytes filled
TIB_TICKMS      = 2                    ; 2: the kernel's tick, in milliseconds
TIB_VIAHZ       = 4                    ; 4: the VIA's clock (its timers count it), in Hz
TIB_T1OWNER     = 8                    ; 2: timer 1's owner's process ID, 0 for none
TIB_SIZE        = 10

; --- group $14, serial --------------------------------------------------------------------------------------------
SIO_COM1        = 1                    ; the ports: COM1, the console's
SIO_COM2        = 2                    ;   COM2
SIO_PAR_NONE    = 0                    ; SCB_PARITY
SIO_PAR_ODD     = 1
SIO_PAR_EVEN    = 2
SIO_PAR_MARK    = 3
SIO_PAR_SPACE   = 4
SIO_FLOW_NONE   = 0                    ; SCB_FLOW
SIO_FLOW_RTS    = 1                    ;   RTS and CTS: OODOS drops RTS while its buffer is full; it sends while CTS is asserted
SIO_BUFFER      = 128                  ; bytes received that OODOS holds for the program (it doesn't rely on the number)
; SIO_CONFIG's block
SCB_LEN         = 0                    ; 2: its length, 12
SCB_PORT        = 2                    ; 2: SIO_COM2
SCB_BAUD        = 4                    ; 4: 50 to 115,200, one of the standard rates
SCB_BITS        = 8                    ; 1: data bits, 5-8
SCB_PARITY      = 9                    ; 1: SIO_PAR_
SCB_STOP        = 10                   ; 1: stop bits, 1 or 2
SCB_FLOW        = 11                   ; 1: SIO_FLOW_
SCB_SIZE        = 12
; SIO_READ's and SIO_WRITE's block
SRB_LEN         = 0                    ; 2: its length, 14
SRB_PORT        = 2                    ; 2: SIO_COM2
SRB_FLAGS       = 4                    ; 2: SIO_READ: SRF_; SIO_WRITE: reserved, 0
SRB_BUF         = 6                    ; 4: the bytes (not crossing a bank)
SRB_COUNT       = 10                   ; 2: the bytes to move
SRB_DONE        = 12                   ; 2: out: the bytes moved
SRB_SIZE        = 14
SRF_WAIT        = $0001                ; SIO_READ: wait until at least one byte is there
; SIO_STATUS's block
SSB_LEN         = 0                    ; 2: in, its room (4 at least); out, the bytes filled
SSB_PORT        = 2                    ; 2: in: SIO_COM2
SSB_WAITING     = 4                    ; 2: bytes received, waiting
SSB_ERRORS      = 6                    ; 1: line errors since the last SIO_STATUS (then cleared): SSE_
SSB_MSR         = 7                    ; 1: the modem lines now: the UART's MSR
SSB_LSR         = 8                    ; 1: the line now: the UART's LSR
SSB_FLAGS       = 9                    ; 1: SSF_
SSB_SIZE        = 10
SSE_OVERRUN     = $02                  ; SSB_ERRORS: a byte lost in the UART (it came faster than it was read)
SSE_PARITY      = $04                  ;   a byte's parity wrong
SSE_FRAMING     = $08                  ;   a byte with no stop bit
SSE_BREAK       = $10                  ;   a break on the line
SSF_HELD        = $01                  ; SSB_FLAGS: OODOS's buffer is full: the UART holds the rest (and RTS is
                                       ;   dropped with SIO_FLOW_RTS) until the program reads

; --- group $15, the OO-AP (OODOS 2.14): its mode, and AP_INFO's block (os.h's, byte for byte) -----------------------
; AP_OPEN's mode: the card's CONTROL bits as the holder starts with them (the card's own names, OOAP_CT_ROUND and
; OOAP_CT_SINGLE, in oo-2's backplane.inc). Basic: APM_SINGLE (MBF, GW-BASIC's steps); C: APM_ROUND | APM_SINGLE.
APM_ROUND       = $10                  ; nearest-even rounding; clear: MBF, GW-BASIC's arithmetic
APM_SINGLE      = $80                  ; every result rounded to 24 bits
; AP_INFO's block
APB_LEN         = 0                    ; 2: in, its room (2 at least); out, the bytes filled
APB_FLAGS       = 2                    ; 2: APF_
APB_OWNER       = 4                    ; 2: the process ID holding the card, 0 none
APB_ID          = 6                    ; 1: module 5's ID byte: $51 the OO-AP's revision 1, $FF no card
APB_STATUS      = 7                    ; 1: its STATUS register as it reads now
; (APB_STATUS to APB_FEATURES: an OO-AP's, filled whether or not OODOS drives its firmware; 0 with no OO-AP)
APB_FWVER       = 8                    ; 2: its firmware, major then minor: the host contract it implements
APB_FWBUILD     = 10                   ; 2: the firmware's build
APB_FEATURES    = 12                   ; 8: DP_FEATURES, bytes 0-1 the protocol's, 2-7 the card's (OOAP_F_)
APB_REGS        = 20                   ; 4: its registers' address (as AP_OPEN gives it), +23 0; 0 without APF_CARD
APB_HOST        = 24                   ; 2: the host contract this OODOS drives, major then minor, card or none: a
                                       ;   card it takes has firmware of the same major and a minor at least this
APB_SIZE        = 26
APF_CARD        = $0001                ; APB_FLAGS: an OO-AP whose firmware OODOS drives is fitted (AP_OPEN may still
                                       ;   find it failing: E_IO)
APF_HELD        = $0002                ;   a program holds it (APB_OWNER)
APF_MINE        = $0004                ;   the caller holds it
; (OODOS 2.18, interface 2) The calls of the jobs and the direct mode. A handle is OODOS's name for a block of vector
; memory, 1-AP_HANDLES; the card's own terms (the JOB record, PROG_DEF's arguments, its statuses) are ooap's
; contracts/host.md at oodos2/ooap.pin's release, and a status is the card's, passed on as it is.
AP_HANDLES      = 255                  ; the handles the holder may have at once
AP_BATCH_MAX    = 16                   ; AP_BATCH's records at most
AP_JOBLEN       = 44                   ; a JOB record's bytes (the card's OOAP_J_LEN)
; AP_ALLOC's block
APA_LEN         = 0                    ; 2: 8
APA_BYTES       = 2                    ; 4: in, the bytes wanted, 1 on; out, the bytes given (rounded up to a slot)
APA_FLAGS       = 6                    ; 2: reserved, 0
APA_SIZE        = 8
; AP_WRITE's and AP_READ's block (and AP_BATCH's APQ_IN and APQ_OUT)
APX_LEN         = 0                    ; 2: 16 (in AP_BATCH: 0, no transfer)
APX_HANDLE      = 2                    ; 2: a handle of the caller's
APX_BUF         = 4                    ; 4: the caller's memory (24 bits, +7 0), below the top megabyte
APX_OFFSET      = 8                    ; 4: where in the handle, in bytes
APX_LENGTH      = 12                   ; 4: how many bytes, 1 on
APX_SIZE        = 16
; AP_UCLOAD's and AP_UCFLOAD's block
APU_LEN         = 0                    ; 2: 16
APU_FLAGS       = 2                    ; 2: APU_EMPTY; the rest 0
APU_DATA        = 4                    ; 4: the .MC file in the caller's memory (24 bits, +7 0); AP_UCFLOAD: a file
                                       ;   handle of the caller's, open for reading, from its position (+6-7 0)
APU_LENGTH      = 8                    ; 4: in, its bytes (AP_UCFLOAD: 0 to the file's end); out, the bytes loaded
APU_STATUS      = 12                   ; 1: out, the card's status: 0, or why it refused the overlay (OOAP_E_, DP_E_)
APU_REASON      = 13                   ; 1: out, the card's reason with E_DATA or E_UCNEED (OOAP_UR_), else 0
APU_RES         = 14                   ; 2: reserved, 0
APU_SIZE        = 16
APU_EMPTY       = $0001                ; APU_FLAGS: no file: the overlay bank emptied (APU_DATA, APU_LENGTH 0)
; AP_JOB's block, and AP_BATCH's first 12 bytes
APJ_LEN         = 0                    ; 2: 60
APJ_FLAGS       = 2                    ; 2: APJF_
APJ_STATUS      = 4                    ; 2: out, the REPLY's status: 0, an exception (OOAP_E_OVF-OOAP_E_OPERR) or a
                                       ;   refusal (OOAP_E_BADJOB, OOAP_E_NOUCODE, DP_E_HANDLE, DP_E_RANGE), the card's
APJ_DONE        = 6                    ; 2: out, the elements done (the REPLY's +0-1)
APJ_FIRST       = 8                    ; 2: out, the first exception's element, $FFFF none (the REPLY's +2-3)
APJ_INDEX       = 10                   ; 2: out, the record the results are from (AP_BATCH's: the first not 0, or the
                                       ;   last); AP_JOB's 0
APJ_RES         = 12                   ; 4: reserved, 0
APJ_REC         = 16                   ; 44: the JOB record, as the card's command ring takes it after its header
APJ_SIZE        = 60
APJF_NOWAIT     = $0001                ; APJ_FLAGS: back once the jobs are sent; their results by APJF_POLL
APJF_POLL       = $0002                ;   send nothing: the results of the jobs sent with APJF_NOWAIT, if they are done
; AP_BATCH's block: APJ_'s results, then the records and the transfers
APQ_LEN         = 0                    ; 2: 52
APQ_FLAGS       = 2                    ; 2: APJF_
APQ_STATUS      = 4                    ; 2, APQ_DONE 2, APQ_FIRST 2, APQ_INDEX 2: out, as APJ_'s
APQ_DONE        = 6
APQ_FIRST       = 8
APQ_INDEX       = 10                   ;   (a transfer refused, before or after: its error back, these the jobs')
APQ_N           = 12                   ; 2: the records, 1-AP_BATCH_MAX
APQ_RES         = 14                   ; 2: reserved, 0
APQ_RECS        = 16                   ; 4: the records, AP_JOBLEN bytes each, in the caller's memory (24 bits, +19 0)
APQ_IN          = 20                   ; 16: an APX_ block, written before the jobs (its APX_LEN 0: none)
APQ_OUT         = 36                   ; 16: an APX_ block, read after them (its APX_LEN 0: none)
APQ_SIZE        = 52
; AP_FLOAD's block (VID_FLOAD's layout)
APL_LEN         = 0                    ; 2: 16
APL_HANDLE      = 2                    ; 2: a handle of the caller's
APL_FILE        = 4                    ; 2: a file handle of the caller's, open for reading: its bytes from its position
APL_FLAGS       = 6                    ; 2: reserved, 0
APL_OFFSET      = 8                    ; 4: where in the handle, in bytes
APL_LENGTH      = 12                   ; 4: in, how many (0: to the file's end); out, the bytes loaded
APL_SIZE        = 16
; AP_PROG's block
APP_LEN         = 0                    ; 2: 14
APP_FLAGS       = 2                    ; 2: APPF_FREE; the rest 0
APP_PROG        = 4                    ; 2: APPF_FREE's program, 1-31, or 0 for all
APP_REC         = 6                    ; 4: a definition: PROG_DEF's arguments (its program at +0, its steps from +4)
                                       ;   in the caller's memory (24 bits, +9 0)
APP_RECLEN      = 10                   ; 2: their bytes, 4-252
APP_STATUS      = 12                   ; 2: out, the card's status: 0, or why it refused (DP_E_PARAM, OOAP_E_BADJOB...)
APP_SIZE        = 14
APPF_FREE       = $0001                ; APP_FLAGS: free APP_PROG (PROG_FREE), not define

; --- group $10, video: values and the blocks (os.h's, byte for byte; S12b, hw/future/s12b-video.md) ---------------
; The card's own terms throughout: the surface formats, a layer's CONFIG byte, a sprite's 8-byte entry, the draw
; commands' opcodes and arguments are the OO-2 video card's (oo-2's hw/design.md, "Video").
VID_SURFACES    = 32                   ; surfaces at once, every program's together
VID_SURF_FIRST  = $0100                ; the first surface number (the card's handle); they run to $011F
VFMT_I1         = 1                    ; the surface formats: 1 bit a pixel, the leftmost in bit 7
VFMT_I4         = 2                    ;   4 bits, the left pixel high
VFMT_I8         = 3                    ;   a byte, a palette index
VFMT_RGB444     = 4                    ;   a word, $0RGB (bit 15 transparent)
VSF_CLEAR       = $0001                ; VSB_FLAGS: zeroed
VSF_MAPPABLE    = $0002                ;   placed in the aperture's run from the start (VID_MAP moves one that isn't)
VSF_BANK        = $0004                ;   (interface 5, OODOS 2.14) mapped at a 64 KB bank's start, so one of 64 KB or
                                       ;   less is in one bank (implies VSF_MAPPABLE); none free: VID_MAP E_APERTURE;
                                       ;   a card without BANK (firmware 1.0): VID_ALLOC E_UNSUPP
VLT_TEXT80      = $00                  ; a layer's CONFIG, bits 2-0 its type: text 80 x 30 (MAP the cells, TILE the font)
VLT_TEXT40      = $01                  ;   text 40 x 30
VLT_TILE        = $02                  ;   tiles (MAP the map, TILE the tiles)
VLT_BITMAP256   = $03                  ;   an I8 surface, at least 256 x 240, shown doubled
VLT_BITMAP512   = $04                  ;   an I4 surface, at least 512 x 480
VLT_MONO        = $05                  ;   an I1 surface, at least 640 x 480
VLT_BITMAP640   = $06                  ;   an I8 surface, at least 640 x 480
VLT_DIRECT640   = $07                  ;   an RGB444 surface, at least 640 x 480
VCF_TILE16      = $08                  ; CONFIG: 16 x 16 tiles (else 8 x 8)
VCF_WIDE        = $08                  ;   (OODOS 2.14) bitmap 256: 320 across, doubled to 640, from an I8 surface at
                                       ;   least 320 x 240 (VIN_FEATURES's VFE_WIDE256; ignored without it)
VCF_TILE8BPP    = $10                  ;   tiles at 8 bits a pixel (else 4)
VCF_MAPW64      = $20                  ;   a map 64 entries wide (else 32)
VCF_MAPH64      = $40                  ;   64 high (else 32)
VCF_BLINK       = $80                  ;   text: attribute bit 7 blinks
VLW_ON          = $0001                ; VLB_WHICH: what VID_LAYER changes: shown or not (VLB_FLAGS)
VLW_CONFIG      = $0002                ;   CONFIG
VLW_MAP         = $0004                ;   MAP
VLW_TILE        = $0008                ;   TILE
VLW_SCROLL      = $0010                ;   HSCROLL and VSCROLL
VLW_PALOFS      = $0020                ;   PALOFS
VLF_ON          = $0001                ; VLB_FLAGS: the layer shown
VDW_SPRITES     = $0001                ; VDB_WHICH: what VID_DISPLAY changes: the sprites on or off, and FULL
VDW_BORDER      = $0002                ;   the border's colour
VDW_SPRIMG      = $0004                ;   the sprites' image surface
VDF_SPRITES     = $0001                ; VDB_FLAGS: the sprites shown
VDF_FULL        = $0002                ;   an entry's byte 3 bit 7 makes its sprite full resolution (SPRCTL's FULL)
VIF_CARD        = $0001                ; VIN_FLAGS: the video card is up
VIF_OPEN        = $0002                ;   a program holds the display (VIN_OWNER's)
VFE_WIDE256     = $40                  ; (OODOS 2.14) VIN_FEATURES + 1, the video class's byte: bitmap 256's VCF_WIDE
VFE_BANK        = $80                  ;   VSF_BANK surfaces (both the card's firmware 1.1 on)
VOP_FILL        = $40                  ; VID_DRAW's operations, the card's opcodes: FILL,
VOP_COPY        = $41                  ;   COPY,
VOP_BLIT        = $42                  ;   BLIT,
VOP_LINE        = $43                  ;   DRAWLINE,
VOP_TEXT        = $44                  ;   DRAWTEXT (its font 0: the console's),
VOP_VSYNC       = $50                  ;   VSYNC: back at the start of the next vertical blank
VSM_CURRENT     = $FFFF                ; (interface 4) VID_OPEN's, VID_MODE's and VID_SCREEN's mode: the one shown now
VMF_HPOS        = $01                  ; VMB_FLAGS, the card's: HSYNC positive
VMF_VPOS        = $02                  ;   VSYNC positive
; VID_INFO's block
VIN_LEN         = 0                    ; 2: in, its room (2 at least); out, the bytes filled
VIN_FLAGS       = 2                    ; 2: VIF_
VIN_OWNER       = 4                    ; 2: the process ID holding the display, 0 none
VIN_FWVER       = 6                    ; 2: the card's firmware, major then minor
VIN_MEMSIZE     = 8                    ; 2: card memory, in 64 KB units
VIN_FEATURES    = 10                   ; 2: DP_FEATURES's byte 0 (the protocol's), then byte 2 (the video class's)
VIN_APERTURE    = 12                   ; 4: the aperture's address
VIN_APSIZE      = 16                   ; 4: its bytes
VIN_FREE        = 20                   ; 4: card memory free, in bytes (the card's MEM_INFO)
VIN_SIZE        = 24
; VID_ALLOC's
VSB_LEN         = 0                    ; 2: 16
VSB_WIDTH       = 2                    ; 2: 1-4,096 pixels
VSB_HEIGHT      = 4                    ; 2: 1-4,096
VSB_FORMAT      = 6                    ; 2: VFMT_
VSB_FLAGS       = 8                    ; 2: VSF_
VSB_PITCH       = 10                   ; 2: out: a row's bytes
VSB_BYTES       = 12                   ; 4: out: its bytes
VSB_BLOCK       = 16
; VID_PALSET's and VID_PALGET's
VPB_LEN         = 0                    ; 2: 10
VPB_FIRST       = 2                    ; 2: the first entry, 0-255
VPB_COUNT       = 4                    ; 2: entries, 1-256 (FIRST + COUNT 256 at most)
VPB_BUF         = 6                    ; 4: COUNT words, $0RGB (not crossing a bank)
VPB_SIZE        = 10
; VID_LAYER's
VLB_LEN         = 0                    ; 2: 20
VLB_LAYER       = 2                    ; 2: 0 or 1
VLB_WHICH       = 4                    ; 2: VLW_
VLB_FLAGS       = 6                    ; 2: VLF_
VLB_CONFIG      = 8                    ; 2: the card's CONFIG byte (VLT_, VCF_)
VLB_MAP         = 10                   ; 2: a surface, or 0 for none
VLB_TILE        = 12                   ; 2: a surface, or 0 for none
VLB_HSCROLL     = 14                   ; 2: 0-1,023
VLB_VSCROLL     = 16                   ; 2: 0-1,023
VLB_PALOFS      = 18                   ; 2: 0-255, the card's PALOFS
VLB_SIZE        = 20
; VID_DISPLAY's
VDB_LEN         = 0                    ; 2: 10
VDB_WHICH       = 2                    ; 2: VDW_
VDB_FLAGS       = 4                    ; 2: VDF_
VDB_BORDER      = 6                    ; 2: a palette index, 0-255
VDB_SPRIMG      = 8                    ; 2: a surface (an entry's image is its offset in 256-byte units), or 0
VDB_SIZE        = 10
; VID_SPRITES's
VSP_LEN         = 0                    ; 2: 10
VSP_FIRST       = 2                    ; 2: the first entry, 0-63
VSP_COUNT       = 4                    ; 2: entries, 1-64 (FIRST + COUNT 64 at most)
VSP_BUF         = 6                    ; 4: COUNT entries of 8 bytes, the card's layout (not crossing a bank)
VSP_SIZE        = 10
; VID_DRAW's
VWB_LEN         = 0                    ; 2: 10
VWB_OP          = 2                    ; 2: VOP_
VWB_ARGLEN      = 4                    ; 2: the arguments' bytes, 0-252
VWB_ARGS        = 6                    ; 4: the arguments, as the card's command takes them (not crossing a bank)
VWB_SIZE        = 10
; VID_FLOAD's (S12e)
VFB_LEN         = 0                    ; 2: 16
VFB_SURF        = 2                    ; 2: a surface of the caller's
VFB_FILE        = 4                    ; 2: a file handle of the caller's, open for reading: its bytes from its position
VFB_FLAGS       = 6                    ; 2: reserved, 0
VFB_OFFSET      = 8                    ; 4: where in the surface the bytes go, from its first byte
VFB_LENGTH      = 12                   ; 4: in, how many (0: to the file's end); out, the bytes loaded
VFB_SIZE        = 16
; VID_WRITE's and VID_READ's (interface 6, OODOS 2.14): a rectangle of a surface and the caller's memory, its rows one
; after another there, each the rectangle's width in the surface's format (no gap between them)
VRB_LEN         = 0                    ; 2: 18
VRB_SURF        = 2                    ; 2: a surface of the caller's
VRB_FLAGS       = 4                    ; 2: reserved, 0
VRB_X           = 6                    ; 2: the rectangle's left, in pixels (I1: a multiple of 8; I4: of 2)
VRB_Y           = 8                    ; 2: its top
VRB_WIDTH       = 10                   ; 2: its width, 1 or more (I1: a multiple of 8; I4: of 2)
VRB_HEIGHT      = 12                   ; 2: its height, 1 or more
VRB_BUF         = 14                   ; 4: the caller's memory, below $F00000 (it may cross banks)
VRB_SIZE        = 18
; VID_MODE's (interface 4): the list's size and the mode shown, then the card's entry, its MODEINFO, byte for byte
VMB_LEN         = 0                    ; 2: in, its room (8 at least); out, the bytes filled
VMB_INDEX       = 2                    ; 2: in, an entry, 0 to VMB_COUNT less 1, or VSM_CURRENT; out, the entry's
VMB_COUNT       = 4                    ; 2: out: the entries in the card's list (1 at least)
VMB_SCREEN      = 6                    ; 2: out: the mode shown now (the holder's, or the console's)
VMB_WIDTH       = 8                    ; 2: the pixels a line shows
VMB_HEIGHT      = 10                   ; 2: the lines a frame shows
VMB_REFRESH     = 12                   ; 2: frames a second, in hundredths
VMB_HTOTAL      = 14                   ; 2: the pixels a line takes, blanking included
VMB_VTOTAL      = 16                   ; 2: the lines a frame takes
VMB_PCLK        = 18                   ; 4: the pixel clock, in kHz
VMB_FLAGS       = 22                   ; 1: VMF_
VMB_SPRWRAP     = 23                   ; 1: sprite positions wrap at 2 to this power
VMB_DIRECT      = 24                   ; 1: the most VLT_DIRECT640 layers shown at once
VMB_SPRITES     = 25                   ; 1: the sprites drawn a line
VMB_SPRDIRECT   = 26                   ; 1: the sprites drawn a line while a VLT_DIRECT640 layer is shown
VMB_FETCHES     = 28                   ; 2: about the scan-out's 16-byte fetches a line: a figure, not a promise
VMB_SIZE        = 40                   ; (27 and 30-39 reserved, 0: a later card's)

; --- group $11, sound: values and the blocks (os.h's, byte for byte; S12c, hw/future/s12c-sound.md) ---------------
; The card's own terms throughout: SND_CMD's and SND_LOAD's opcodes, arguments and results are the OO-2 sound card's
; (oo-2's hw/design.md, "Sound"; the Programmer's Guide, chapter 9).
SND_OBJECTS     = 256                  ; objects at once (the holder's loads and streams; 32 to 2.12, interface 2)
SND_OBJ_FIRST   = $0100                ; the first object's handle; they run to $01FF
SNF_CARD        = $0001                ; SNI_FLAGS: the sound card is up
SNF_OPEN        = $0002                ;   a program holds it (SNI_OWNER's)
SOP_STOP        = $02                  ; SND_CMD's commands, the card's opcodes: every sound stops (the protocol's STOP)
SOP_TUNE_LOAD   = $20                  ; SND_LOAD's: a .sid file, whole
SOP_TUNE_PLAY   = $21                  ; tunes: a song of a tune, on the 6510 and the SIDs
SOP_TUNE_STOP   = $22
SOP_TUNE_PAUSE  = $23
SOP_TUNE_RESUME = $24
SOP_TUNE_STATUS = $25                  ;   the tune's state: SNR_TSTATUS bytes (anyone)
SOP_TUNE_INFO   = $26                  ;   a tune's header: SNR_TINFO bytes
SOP_SAMPLE_LOAD = $30                  ; SND_LOAD's: a sample for the ES5503
SOP_EFFECT_DEF  = $31                  ; the sound bank: an effect defined
SOP_EFFECT_LOAD = $32                  ; SND_LOAD's: a table of effects
SOP_PLAY        = $33                  ;   an effect played on a voice: the voice
SOP_VOICE_STOP  = $34
SOP_BANK_FREE   = $35
SOP_MUSIC_LOAD  = $40                  ; SND_LOAD's: a note block
SOP_MUSIC_PLAY  = $41                  ; music
SOP_MUSIC_STOP  = $42
SOP_MUSIC_PAUSE = $43
SOP_MUSIC_RESUME = $44
SOP_MUSIC_STATUS = $45                 ;   music's state: SNR_MSTATUS bytes (anyone)
SOP_MUSIC_THRESH = $46                 ;   (interface 2) SEV_MUSIC_COUNT when the notes waiting fall below +0 (0 off)
SOP_STREAM_OPEN = $50                  ; streams: one opened, OODOS's handle (A)
SOP_STREAM_DATA = $51                  ; SND_LOAD's: a chunk into a stream
SOP_STREAM_END  = $52
SOP_STREAM_NEXT = $53
SOP_STREAM_PAUSE = $54
SOP_STREAM_RESUME = $55
SOP_STREAM_FLUSH = $56
SOP_STREAM_STATUS = $57                ;   a stream's state: SNR_SSTATUS bytes
SOP_STREAM_CLOSE = $58
SOP_BEEP        = $60                  ; the tone generator
SOP_VOLUME      = $70                  ; the mix: the master volumes,
SOP_MIX         = $71                  ;   a source's level,
SOP_EQ          = $72                  ;   the EQ
SOP_EQ_ALL      = $73
SOP_EQ_ON       = $74
SOP_VIS         = $75                  ;   the vis page: SNR_VIS bytes (anyone)
SOP_SIDREGS     = $76                  ;   both SIDs' registers: SNR_SIDREGS bytes (anyone)
SOP_LEVELS      = $77                  ;   eight bands and the VU pair: SNR_LEVELS bytes (anyone)
SOP_MOD_LOAD    = $80                  ; SND_LOAD's: a .mod file, whole
SOP_MOD_PLAY    = $81                  ; MOD playback
SOP_MOD_STOP    = $82
SOP_MOD_PAUSE   = $83
SOP_MOD_RESUME  = $84
SOP_MOD_STATUS  = $85                  ;   the MOD's state: SNR_MODSTATUS bytes (anyone)
SOP_MOD_INFO    = $86                  ;   a MOD's header: SNR_MODINFO bytes
SOP_INFO        = $A0                  ; the card's own report: SNR_INFO bytes (anyone)
STF_PAL         = $01                  ; TUNE_PLAY's flags: the PAL clock,
STF_NTSC        = $02                  ;   the NTSC clock (neither: the file's)
SMF_LOOP        = $01                  ; MOD_PLAY's flags: on from the restart position at the song's end,
SMF_NTSC        = $02                  ;   the Amiga's NTSC clock (else PAL),
SMF_SMOOTH      = $04                  ;   interpolated (else held, as the Amiga's)
SSRC_TUNES      = 0                    ; MIX's sources: tunes, music, effects, streams, the beep, MOD
SSRC_MUSIC      = 1
SSRC_EFFECTS    = 2
SSRC_STREAMS    = 3
SSRC_BEEP       = 4
SSRC_MOD        = 5
SNR_TSTATUS     = 18                   ; the reply records' bytes (1.x's SN_ records, the OO-2's form): TUNE_STATUS,
SNR_TINFO       = 104                  ;   TUNE_INFO,
SNR_MSTATUS     = 24                   ;   MUSIC_STATUS,
SNR_SSTATUS     = 21                   ;   STREAM_STATUS,
SNR_MODSTATUS   = 16                   ;   MOD_STATUS,
SNR_MODINFO     = 28                   ;   MOD_INFO,
SNR_VIS         = 98                   ;   VIS,
SNR_SIDREGS     = 50                   ;   SIDREGS,
SNR_LEVELS      = 10                   ;   LEVELS,
SNR_INFO        = 16                   ;   INFO
; SND_INFO's block (1.x's SN_IDENTIFY, its fields word-aligned, with the holder)
SNI_LEN         = 0                    ; 2: in, its room (2 at least); out, the bytes filled
SNI_FLAGS       = 2                    ; 2: SNF_
SNI_OWNER       = 4                    ; 2: the process ID holding the card, 0 none
SNI_ID          = 6                    ; 1: the card's ID byte ($A3: revision 3)
SNI_FWSLOT      = 7                    ; 1: its flash image running (DP_FWSLOT: bit 0 B)
SNI_FWVER       = 8                    ; 2: its firmware, major then minor
SNI_FWBUILD     = 10                   ; 2: the firmware's build
SNI_MEMSIZE     = 12                   ; 2: card memory, the store, in 64 KB units
SNI_FEATURES    = 14                   ; 1: revision 3's FEATURES (DP_FEATURES's byte 2)
SNI_FEATURES2   = 15                   ; 1: its FEATURES2, with MOD (byte 3)
SNI_FREE        = 16                   ; 4: the store's bytes free (MEM_INFO)
SNI_STORE       = 20                   ; 4: the store's bytes in all
SNI_CLASS       = 24                   ; 8: the card's INFO, +0-7: the effects less 1, the streams at once, the music
                                       ;   blocks queued, the SID voices, the oscillators, SID A's model, SID B's,
                                       ;   MOD's channels
SNI_SIZE        = 32
; SND_LOAD's
SNL_LEN         = 0                    ; 2: 26
SNL_OP          = 2                    ; 2: SOP_TUNE_LOAD, SOP_SAMPLE_LOAD, SOP_EFFECT_LOAD, SOP_MUSIC_LOAD,
                                       ;   SOP_STREAM_DATA or SOP_MOD_LOAD
SNL_ARGLEN      = 4                    ; 2: the arguments' bytes, 0-252
SNL_ARGS        = 6                    ; 4: the arguments, as the card's load takes them (not crossing a bank): its
                                       ;   handle (a new object's) and its length are OODOS's, put in by it
SNL_DATA        = 10                   ; 4: the bytes to load, in RAM below $F00000 (they may cross banks)
SNL_FILE        = 10                   ; 2: SND_FLOAD's in SNL_DATA's place: a file handle of the caller's, open for
                                       ;   reading, its bytes from its position
SNL_FLAGS       = 12                   ; 2: (interface 4, OODOS 2.18) SND_FLOAD's flags (SLF_), the rest reserved, 0
                                       ;   (reserved to 2.17, when SND_FLOAD refuses any but 0 with E_BADARG)
SNL_LENGTH      = 14                   ; 4: how many, 1 on (SND_FLOAD: 0, to the file's end; out, the bytes loaded)
SNL_RESULT      = 18                   ; 8: out: the load's results (XFERDONE's after its count), 0 past them
SNL_SIZE        = 26
SLF_NOWAIT      = $0001                ; SNL_FLAGS: back as soon as the load has begun (A the object, SNL_LENGTH the
                                       ;   bytes it will load, SNL_RESULT not written); its end SEV_LOADED
; SND_CMD's
SNC_LEN         = 0                    ; 2: 16
SNC_OP          = 2                    ; 2: SOP_
SNC_ARGLEN      = 4                    ; 2: the arguments' bytes, 0-252
SNC_ARGS        = 6                    ; 4: the arguments, as the card's command takes them (not crossing a bank)
SNC_RES         = 10                   ; 4: room for the reply's results, or 0 for none (not crossing a bank)
SNC_RESLEN      = 14                   ; 2: in, RES's room; out, the results' bytes written
SNC_SIZE        = 16

.endif
