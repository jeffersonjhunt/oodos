# 1. The system call

A program reaches OODOS by one long call to a fixed address in bank 0. Everything OODOS offers a program goes
through it; nothing else of OODOS's (its memory, its variables, the kernel's code) is an interface.

## How to call

`JSL OS_CALL`, with:

- the CPU in **native mode**, **A, X and Y 16 bits** (`REP #$30`);
- **the function in X**: its group in the high byte, its operation in the low (below);
- **an argument in A**: a 16-bit value, or the low 16 bits of a 24-bit pointer whose bank is in **Y's low byte**;
  **Y's high byte** is 0 but where a function gives it a meaning (from OODOS 2.14, [`DBG_WRITE`](03-function-reference.md#os-0600)'s level; from OODOS 2.17, [`TH_JOIN`](03-function-reference.md#os-0415)'s flags, which are all of Y, and [`TH_WAKE`](03-function-reference.md#os-0418)'s count);
- any direct page, any data bank, any stack in bank 0, interrupts on or off.

`OS_CALL` is `$00F800`, the first bytes of bank 0's system area. It holds a `JML` into OODOS, so the call costs a
`JSL`, a `JML` and an `RTL` beside the work.

It comes back with A, X and Y 16 bits and:

- **carry clear:** done; the result in A, or in A (low) and X (high) for a 32-bit one;
- **carry set:** not done; the error in A ([errors](#errors)).

**Kept:** D, the data bank, the stack and every flag but the carry. **Not kept:** Y, and X when the function
gives no 32-bit result. Test the carry, then A.

**Interrupts** stay as the caller had them, but across a wait: a call that waits (`$0101 CON_IN`) turns them on
while it waits. They come back as the caller had them when the call returns.

```asm
        lda     #.loword(greeting)      ; a pointer: its low 16 bits in A,
        ldy     #^greeting              ;   its bank in Y
        ldx     #CON_WRITE              ; the function: group $01, operation $03
        jsl     OS_CALL
        bcs     failed                  ; carry set: A is the error
```

OODOS's own state is never on the caller's stack. The call pushes the caller's P under the `JSL`'s return
address, keeps the caller's S, D and data bank in its process record, and runs on its own stack; the program's stack
needs room for the `JSL`'s three bytes, that P, three bytes the entry uses for a moment, and an interrupt's frame.

## Function numbers

A function is a 16-bit number: **a group in the high byte and an operation in the low.** A group is a set of related
functions with an interface version of its own ([versions](#versions)), so a group can grow without the others
changing.

| Group | What | Functions | Interface version |
|---|---|---|---|
| `$00` | the system | [`$0000 OS_VERSION`](03-function-reference.md#os-0000), [`$0001 OS_EXIT`](03-function-reference.md#os-0001), [`$0002 OS_TIME_GET`](03-function-reference.md#os-0002), [`$0003 OS_TIME_SET`](03-function-reference.md#os-0003), [`$0004 OS_STATUS`](03-function-reference.md#os-0004), [`$0005 OS_NOTICE`](03-function-reference.md#os-0005), [`$0006 OS_MONITOR`](03-function-reference.md#os-0006), [`$0007 OS_REBOOT`](03-function-reference.md#os-0007), [`$0008 OS_CARDS`](03-function-reference.md#os-0008) | 7 |
| `$01` | the console | [`$0100 CON_OUT`](03-function-reference.md#os-0100), [`$0101 CON_IN`](03-function-reference.md#os-0101), [`$0102 CON_STATUS`](03-function-reference.md#os-0102), [`$0103 CON_WRITE`](03-function-reference.md#os-0103), [`$0104 CON_EWRITE`](03-function-reference.md#os-0104), [`$0105 CON_FG`](03-function-reference.md#os-0105), [`$0106 CON_CLEAR`](03-function-reference.md#os-0106), [`$0107 CON_MODE`](03-function-reference.md#os-0107), [`$0108 CON_FORGET`](03-function-reference.md#os-0108), [`$0109 CON_SIZE`](03-function-reference.md#os-0109), [`$010A CON_FONT`](03-function-reference.md#os-010a), [`$010B CON_CELLS`](03-function-reference.md#os-010b), [`$010C CON_SCREEN`](03-function-reference.md#os-010c), [`$010D CON_POINTER`](03-function-reference.md#os-010d), [`$010E CON_PTRSHAPE`](03-function-reference.md#os-010e) | 11 |
| `$02` | memory: blocks of pages for the running program ([chapter 2](02-programs.md#memory-while-it-runs)) | [`$0200 MEM_ALLOC`](03-function-reference.md#os-0200), [`$0201 MEM_FREE`](03-function-reference.md#os-0201), [`$0202 MEM_INFO`](03-function-reference.md#os-0202) | 2 |
| `$03` | files ([chapter 5](05-files.md)) | [`$0300 FS_MOUNT`](03-function-reference.md#os-0300), [`$0301 FS_UNMOUNT`](03-function-reference.md#os-0301), [`$0302 FS_VOLINFO`](03-function-reference.md#os-0302), [`$0303 FS_SYNC`](03-function-reference.md#os-0303), [`$0304 FS_OPEN`](03-function-reference.md#os-0304), [`$0305 FS_CLOSE`](03-function-reference.md#os-0305), [`$0306 FS_READ`](03-function-reference.md#os-0306), [`$0307 FS_WRITE`](03-function-reference.md#os-0307), [`$0308 FS_SEEK`](03-function-reference.md#os-0308), [`$0309 FS_TRUNCATE`](03-function-reference.md#os-0309), [`$030A FS_INFO`](03-function-reference.md#os-030a), [`$030B FS_SETINFO`](03-function-reference.md#os-030b), [`$030C FS_READDIR`](03-function-reference.md#os-030c), [`$030D FS_MKDIR`](03-function-reference.md#os-030d), [`$030E FS_DELETE`](03-function-reference.md#os-030e), [`$030F FS_RENAME`](03-function-reference.md#os-030f), [`$0310 FS_CHDIR`](03-function-reference.md#os-0310), [`$0311 FS_AGET`](03-function-reference.md#os-0311), [`$0312 FS_ASET`](03-function-reference.md#os-0312), [`$0313 FS_ADEL`](03-function-reference.md#os-0313), [`$0314 FS_ANEXT`](03-function-reference.md#os-0314) | 2 |
| `$04` | processes ([chapter 2](02-programs.md), [chapter 6](06-the-816-format.md)) | [`$0400 PROC_RUN`](03-function-reference.md#os-0400), [`$0401 PROC_ARGS`](03-function-reference.md#os-0401), [`$0402 PROC_SELF`](03-function-reference.md#os-0402), [`$0403 PROC_CWD`](03-function-reference.md#os-0403), [`$0404 PROC_START`](03-function-reference.md#os-0404), [`$0405 PROC_WAIT`](03-function-reference.md#os-0405), [`$0406 PROC_KILL`](03-function-reference.md#os-0406), [`$0407 PROC_LIST`](03-function-reference.md#os-0407), [`$0408 PROC_YIELD`](03-function-reference.md#os-0408), [`$0409 PROC_FG`](03-function-reference.md#os-0409), [`$040A PROC_HOLD`](03-function-reference.md#os-040a), [`$040B PROC_ADOPT`](03-function-reference.md#os-040b), [`$040C PROC_KILLTREE`](03-function-reference.md#os-040c), [`$040D PROC_STDIO`](03-function-reference.md#os-040d), [`$040E PROC_OUTBUF`](03-function-reference.md#os-040e), [`$040F PROC_PATH`](03-function-reference.md#os-040f), [`$0410 PROC_ENVGET`](03-function-reference.md#os-0410), [`$0411 PROC_ENVSET`](03-function-reference.md#os-0411), [`$0412 PROC_ENVLIST`](03-function-reference.md#os-0412), [`$0413 TH_START`](03-function-reference.md#os-0413), [`$0414 TH_EXIT`](03-function-reference.md#os-0414), [`$0415 TH_JOIN`](03-function-reference.md#os-0415), [`$0416 TH_SELF`](03-function-reference.md#os-0416), [`$0417 TH_WAIT`](03-function-reference.md#os-0417), [`$0418 TH_WAKE`](03-function-reference.md#os-0418) | 5 |
| `$05` | fonts: the font manager, OODOS 2.9 ([chapter 10](10-fonts.md)) | [`$0500 FNT_INFO`](03-function-reference.md#os-0500), [`$0501 FNT_OPEN`](03-function-reference.md#os-0501), [`$0502 FNT_CLOSE`](03-function-reference.md#os-0502), [`$0503 FNT_HELD`](03-function-reference.md#os-0503), [`$0504 FNT_CONSOLE`](03-function-reference.md#os-0504), [`$0505 FNT_FORGET`](03-function-reference.md#os-0505), [`$0506 FNT_CACHE`](03-function-reference.md#os-0506) | 1 |
| `$06` | debug: lines for a program's developer, OODOS 2.14 ([chapter 2](02-programs.md#debugging-a-program)) | [`$0600 DBG_WRITE`](03-function-reference.md#os-0600), [`$0601 DBG_LEVEL`](03-function-reference.md#os-0601), [`$0602 DBG_CONFIG`](03-function-reference.md#os-0602) | 1 |
| `$07`-`$0F` | reserved: no functions (the device groups are `$10` on) | | 0 |
| `$10` | video ([chapter 8](08-video.md)) | [`$1000 VID_INFO`](03-function-reference.md#os-1000), [`$1001 VID_OPEN`](03-function-reference.md#os-1001), [`$1002 VID_CLOSE`](03-function-reference.md#os-1002), [`$1003 VID_ALLOC`](03-function-reference.md#os-1003), [`$1004 VID_FREE`](03-function-reference.md#os-1004), [`$1005 VID_MAP`](03-function-reference.md#os-1005), [`$1006 VID_UNMAP`](03-function-reference.md#os-1006), [`$1007 VID_PALSET`](03-function-reference.md#os-1007), [`$1008 VID_PALGET`](03-function-reference.md#os-1008), [`$1009 VID_LAYER`](03-function-reference.md#os-1009), [`$100A VID_DISPLAY`](03-function-reference.md#os-100a), [`$100B VID_SPRITES`](03-function-reference.md#os-100b), [`$100C VID_DRAW`](03-function-reference.md#os-100c), [`$100D VID_FLOAD`](03-function-reference.md#os-100d), [`$100E VID_MODE`](03-function-reference.md#os-100e), [`$100F VID_SCREEN`](03-function-reference.md#os-100f), [`$1010 VID_WRITE`](03-function-reference.md#os-1010), [`$1011 VID_READ`](03-function-reference.md#os-1011) | 6 |
| `$11` | sound ([chapter 9](09-sound.md)) | [`$1100 SND_INFO`](03-function-reference.md#os-1100), [`$1101 SND_OPEN`](03-function-reference.md#os-1101), [`$1102 SND_CLOSE`](03-function-reference.md#os-1102), [`$1103 SND_LOAD`](03-function-reference.md#os-1103), [`$1104 SND_FREE`](03-function-reference.md#os-1104), [`$1105 SND_CMD`](03-function-reference.md#os-1105), [`$1106 SND_FLOAD`](03-function-reference.md#os-1106) | 4 |
| `$12` | input: the USB card's keys, mouse and gamepads and the game port, as events ([chapter 7](07-devices.md#input)) | [`$1200 IN_OPEN`](03-function-reference.md#os-1200), [`$1201 IN_CLOSE`](03-function-reference.md#os-1201), [`$1202 IN_READ`](03-function-reference.md#os-1202), [`$1203 IN_FLUSH`](03-function-reference.md#os-1203), [`$1204 IN_STATUS`](03-function-reference.md#os-1204), [`$1205 IN_ENABLE`](03-function-reference.md#os-1205), [`$1206 IN_CONFIG`](03-function-reference.md#os-1206), [`$1207 IN_WAIT`](03-function-reference.md#os-1207) | 4 |
| `$13` | timing: the clocks, a sleep, the VIA's timer 1 ([chapter 7](07-devices.md#timing)) | [`$1300 TM_OPEN`](03-function-reference.md#os-1300), [`$1301 TM_CLOSE`](03-function-reference.md#os-1301), [`$1302 TM_MS`](03-function-reference.md#os-1302), [`$1303 TM_TICKS`](03-function-reference.md#os-1303), [`$1304 TM_SLEEP`](03-function-reference.md#os-1304), [`$1305 TM_INFO`](03-function-reference.md#os-1305) | 1 |
| `$14` | serial: COM2 ([chapter 7](07-devices.md#serial)) | [`$1400 SIO_OPEN`](03-function-reference.md#os-1400), [`$1401 SIO_CLOSE`](03-function-reference.md#os-1401), [`$1402 SIO_CONFIG`](03-function-reference.md#os-1402), [`$1403 SIO_READ`](03-function-reference.md#os-1403), [`$1404 SIO_WRITE`](03-function-reference.md#os-1404), [`$1405 SIO_STATUS`](03-function-reference.md#os-1405) | 1 |
| `$15` | the OO-AP, OODOS 2.14 ([chapter 7](07-devices.md#the-oo-ap)) | [`$1500 AP_INFO`](03-function-reference.md#os-1500), [`$1501 AP_OPEN`](03-function-reference.md#os-1501), [`$1502 AP_CLOSE`](03-function-reference.md#os-1502), [`$1503 AP_ALLOC`](03-function-reference.md#os-1503), [`$1504 AP_FREE`](03-function-reference.md#os-1504), [`$1505 AP_WRITE`](03-function-reference.md#os-1505), [`$1506 AP_READ`](03-function-reference.md#os-1506), [`$1507 AP_UCLOAD`](03-function-reference.md#os-1507), [`$1508 AP_UCFLOAD`](03-function-reference.md#os-1508), [`$1509 AP_JOB`](03-function-reference.md#os-1509), [`$150A AP_BATCH`](03-function-reference.md#os-150a), [`$150B AP_FLOAD`](03-function-reference.md#os-150b), [`$150C AP_PROG`](03-function-reference.md#os-150c), [`$150D AP_DIRECT`](03-function-reference.md#os-150d) | 2 |
| `$16` on | reserved: no functions (`OS_VERSION`'s table stops at `$15`) | | |

**A number with no function**, whether its group is unknown or its operation past the group's last, returns carry
set and `E_NOFUNC`. That is never a fault: a program may try a function and fall back.

## Parameter blocks

A call that needs more than A and Y takes a pointer to a **parameter block** in A and Y. A block is little-endian,
with **a length word first**: the caller says how many bytes it has made room for, and OODOS reads or fills no more.
So a block can grow at its end in a later OODOS without breaking a program built for the shorter one.
[`$0000 OS_VERSION`](03-function-reference.md#os-0000) is the first: it fills as much of its record as the
caller's length allows and says how much it filled.

## Errors

One set of 16-bit codes for every group, returned in A with carry set. 0 is never an error.

| Code | Name | What |
|---|---|---|
| `$0001` | `E_NOFUNC` | no function has that number |
| `$0002` | `E_BADARG` | an argument is out of range |
| `$0003` | `E_NOMEM` | not enough memory |
| `$0004` | `E_NOTFOUND` | no such thing: an allocation, a handle |
| `$0005` | `E_FULL` | a table OODOS keeps is full |
| `$0006` | `E_BUSY` | in use by another |
| `$0007` | `E_BREAK` | an exit code, not a call's error: Break ended the program ([chapter 2](02-programs.md#how-a-program-ends)) |
| `$0008` | `E_FAULT` | an exit code: the program ran `BRK` or `COP` |
| `$0009` | `E_IO` | a device failed: a read or write error, or no answer in time |
| `$000A` | `E_NOMEDIA` | no card in the slot |
| `$000B` | `E_WPROT` | write-protected, or mounted read-only |
| `$000C` | `E_CHANGED` | the card was changed since the last call: what OODOS had cached of it is gone |
| `$000D` | `E_EXISTS` | the name is taken (in any case) |
| `$000E` | `E_NOTEMPTY` | the folder has entries |
| `$000F` | `E_NOTDIR` | a file where a folder is needed |
| `$0010` | `E_ISDIR` | a folder where a file is needed |
| `$0011` | `E_BADNAME` | a name or path the rules refuse |
| `$0012` | `E_NOSPACE` | the volume is full |
| `$0013` | `E_BADFS` | no OOFS volume there, or one of a format version OODOS doesn't read |
| `$0014` | `E_DAMAGED` | the volume breaks the format's rules, or is marked damaged: fsck.oofs on a host first |
| `$0015` | `E_NOTIME` | the real-time clock has no time: it was never set, or its battery failed |
| `$0016` | `E_BADPROG` | not a program this OODOS runs: a `.816` header, segment or relocation the loader refuses ([chapter 6](06-the-816-format.md)) |
| `$0017` | `E_UNSUPP` | the volume can't do that: a folder, or an item, on a CP/M volume ([chapter 5](05-files.md#cpm-volumes)); a command the video or sound card doesn't know |
| `$0018` | `E_NODEV` | no such device: its card isn't fitted, or isn't a revision OODOS drives ([chapter 7](07-devices.md#the-rules-every-device-group-shares)) |
| `$0019` | `E_APERTURE` | no room left in the video card's aperture: unmap a surface first ([chapter 8](08-video.md#the-aperture)) |
| `$001A` | `E_BADFONT` | (OODOS 2.9) not a font OODOS loads: a PSF2 header, or a file's size, the font manager refuses ([chapter 10](10-fonts.md#the-font-files)) |
| `$001B` | `E_NOJOB` | (OODOS 2.18) a poll of the OO-AP's jobs with none to poll: none sent with `APJF_NOWAIT`, or its results already taken ([chapter 7](07-devices.md#the-oo-aps-jobs-and-direct-mode)) |

The kernel's own routines have codes of their own inside OODOS; a call that wraps one maps them into this set, so a
program only ever sees these. The device codes, 9 to 12, are the block devices'; the file group returns them, and
its own from 13, OOFS's codes mapped into this set once ([chapter 5](05-files.md#errors)); 21, `E_NOTIME`, is the
clock's; 22, `E_BADPROG`, the loader's; 23, `E_UNSUPP`, a CP/M volume's or a card's. The device groups have 24,
`E_NODEV`, and otherwise use the set as it is: `E_BUSY` for a device another program holds, `E_NOTFOUND` for one
no one has opened. The video group has 25, `E_APERTURE`, and maps the video card's own refusals into the set
([chapter 8](08-video.md#errors)). The font group (OODOS 2.9) has 26, `E_BADFONT`, and the OO-AP's group (OODOS 2.18) 27, `E_NOJOB`.

## Versions

[`$0000 OS_VERSION`](03-function-reference.md#os-0000) gives OODOS's version (2.19, say, with a build number, and a
flag that is set in a beta, a build of the next version made before its release, and clear in the release), the ROM BIOS's, the boot record's, and **each group's interface version**. A program that
needs a function a later version added tests that group's version with **`>=`, never `=`**: an interface version
only goes up, and a later OODOS keeps every earlier function. A group that isn't there has version 0. A device
group's version is there whether or not its card is: a missing card is `E_NODEV` at the group's open
([chapter 7](07-devices.md#the-rules-every-device-group-shares)).

## What 2.0 froze, and how it grows

**OODOS 2.0's interface is frozen** ([docs/oodos2-freeze.md](../oodos2-freeze.md)): from 2.0 it only
grows, and this book is its reference. Where the code and an entry differ, the entry says what the call does, and
making the code do it is a fix.

- **An addition** (a function, an operation, a flag, a value, an event kind, an operation on `SND_CMD`'s or
  `VID_DRAW`'s list, a meaning given to a byte or bit reserved at 2.0) raises its group's interface version, has its
  entry here, and comes with OODOS's minor version at its release (2.1, 2.2, ...). A fix raises the build alone.
- **Numbers are kept:** every function keeps its number, registers, arguments, results, block layout and meaning;
  every error code its number and meaning; every value and event kind its number.
- **A block grows only at its end, by its length word:** OODOS reads or fills no more than the caller's length, a
  block of its 2.0 length keeps its 2.0 meaning, and a field added at the end of a block OODOS reads has a meaning
  for 0 that is 2.0's behaviour.
- **A reserved byte or bit is 0 both ways** until it is given a meaning: a program writes 0, and reads 0 back.
- **A program ignores** event kinds, flag bits and fields it doesn't know, and gets an event kind only by asking for
  its bit.
- **New numbers:** a new function takes the next operation of its group; a new group a number 2.0 left reserved
  (`$05`-`$0F`, or `$15` on; `$05` is the fonts' from 2.9, `$06` the debug channel's from 2.14, `$15` the OO-AP's from 2.14, so `$07`-`$0F` and `$16` on are free); a new error code the next after the last (27,
  `E_NOJOB`, from 2.18), only when none fits. A number with no function is
  `E_NOFUNC`.
- **Detection:** OODOS never refuses a program for its version. A program finds an addition by the version that
  brought it, `>=` and never `=` ([versions](#versions)), or by the call's `E_NOFUNC`.
- **The limits `os.inc` names** (handles, volumes, surfaces, objects, the queue, the serial buffer, the programs
  deep) may rise, never fall; a name's and a command line's longest (`PROC_ARGMAX`, `FS_NAME_MAX`,
  `FS_VOLNAME_MAX`) are exact.
