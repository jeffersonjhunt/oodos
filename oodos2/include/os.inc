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
; OODOS 2.0's development series: these numbers, codes and layouts are free to change until 2.0 freezes them (D1).
; oodos2/include/os.h says the same for C, and tools/os_names.py holds the two together.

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
; group $01, the console
CON_OUT         = $0100                ; A's low byte to the console
CON_IN          = $0101                ; wait for a key; A the character
CON_STATUS      = $0102                ; A 1 if a key is waiting, else 0
CON_WRITE       = $0103                ; the 0-ended string at A/Y to the console; A the characters written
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
; (end of the functions)

; --- the groups' interface versions, as OS_VERSION's table gives them --------------------------------------------
OS_GROUPS       = 5                    ; groups $00-$04 ($02, memory, has no functions yet: its version 0)
OS_IFACE_SYS    = 4                    ; group $00's (2: OS_TIME_GET and OS_TIME_SET; 3: S8's OS_STATUS, OS_NOTICE, OS_MONITOR;
                                       ; 4: build 9's OS_REBOOT)
OS_IFACE_CON    = 1                    ; group $01's
OS_IFACE_FS     = 2                    ; group $03's, when OOFS.BIN is loaded (else 0: no file calls); 2: CP/M
OS_IFACE_PROC   = 1                    ; group $04's, when OOFS.BIN is loaded (else 0: no loader)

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

; --- OS_VERSION's block (little-endian; its length first, so it grows at its end) --------------------------------
OSV_LEN         = 0                    ; 2: in, the block's room in bytes (2 at least); out, the bytes filled
OSV_MAJOR       = 2                    ; 1: OODOS's major version (2)
OSV_MINOR       = 3                    ; 1: its minor (0)
OSV_BUILD       = 4                    ; 2: the build number
OSV_FLAGS       = 6                    ; 1: OSVF_ bits; +7 reserved, 0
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
STB_PROCS       = 18                   ; 2: programs running (one waiting in PROC_RUN for each child, D8), the caller among them
STB_FREE        = 20                   ; 4: the memory free, in bytes (the page allocator's)
STB_POOL        = 24                   ; 4: bank 0's pool free, in bytes (stacks and direct pages)
STB_SIZE        = 28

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
PW_EXIT         = $0000                ; PROC_RUN's X, how the program ended: OS_EXIT or RTL, A its exit code;
PW_BREAK        = $0001                ;   Break (A E_BREAK);
PW_FAULT        = $0002                ;   BRK or COP (A E_FAULT)
; PROC_RUN's block
PRB_LEN         = 0                    ; 2: its length, 12
PRB_FLAGS       = 2                    ; 2: reserved, 0
PRB_PATH        = 4                    ; 4: the program's 0-ended path: a .816 file, or a bundle (its COMMAND.816)
PRB_ARGS        = 8                    ; 4: its 0-ended command line, or 0 for none
PRB_SIZE        = 12
; PROC_CWD's
CWB_LEN         = 0                    ; 2: its length, 8
CWB_CAP         = 2                    ; 2: the buffer's room, its 0 included
CWB_BUF         = 4                    ; 4: the buffer (not crossing a bank)
CWB_SIZE        = 8

.endif
