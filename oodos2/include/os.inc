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
; group $01, the console
CON_OUT         = $0100                ; A's low byte to the console
CON_IN          = $0101                ; wait for a key; A the character
CON_STATUS      = $0102                ; A 1 if a key is waiting, else 0
CON_WRITE       = $0103                ; the 0-ended string at A/Y to the console; A the characters written
; (end of the functions)

; --- the groups' interface versions, as OS_VERSION's table gives them --------------------------------------------
OS_GROUPS       = 2                    ; groups $00-$01
OS_IFACE_SYS    = 1                    ; group $00's
OS_IFACE_CON    = 1                    ; group $01's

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

; --- S4's program header, at $020000 (until S7's .816 format; hw/future/s4-oscall.md) ---------------------------
PH_MAGIC        = 0                    ; 4: "OO2P"
PH_LEN          = 4                    ; 2: the header's length, PH_SIZE or more
PH_PAGES        = 6                    ; 2: the pages the program takes from $020000 (1-256): image, data and room
PH_STACK        = 8                    ; 2: its stack in bytes (0: PH_STACK_DEF), rounded up to pages
PH_FLAGS        = 10                   ; 2: reserved, 0
PH_ENTRY        = 12                   ; 3: where it starts, in bank $02; +15 reserved, 0
PH_SIZE         = 16
PH_BASE         = $020000              ; where S4 starts a program
PH_STACK_DEF    = 4096
PH_STACK_MAX    = 16384

.endif
