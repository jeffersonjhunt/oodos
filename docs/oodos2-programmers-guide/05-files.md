# 5. Files

OODOS 2.x's files are OOFS's: the OO-2's own file system, with folders, long names in Latin-1, a type and creator
for each file, and an attribute stream of tagged items beside its data; and, for data exchange, CP/M images' user
areas ([CP/M volumes](#cpm-volumes)). The calls are group `$03`
([chapter 3](03-function-reference.md#group-03-files)); this chapter says how volumes, paths and handles work under
them. The design record is [hw/future/fs.md](https://github.com/jeffersonjhunt/oodos/blob/dd33f9813d166f236aaac80e2c6134e8dec27a6b/hw/future/fs.md) and stage S6's
[hw/future/s6-oofs.md](https://github.com/jeffersonjhunt/oodos/blob/dd33f9813d166f236aaac80e2c6134e8dec27a6b/hw/future/s6-oofs.md).

## Where the file system lives

OOFS's library, liboofs, is C. The kernel loads it at boot, as `OOFS.BIN` from the card's FAT root, into the banks
from `$04` up (from `$03` up before OODOS 2.11, when `TERM.BIN`, the screen's terminal, took bank `$03`), and says so
on the console (the size is one build's; it changes with OOFS.BIN):

```
Files: OOFS.BIN, 239 KB at 04:0000; the file calls ($03) are on
```

If the card has no `OOFS.BIN`, or one this kernel can't load, the line says why, and OODOS runs without files:
every call of group `$03` returns `E_NOFUNC`, and [`OS_VERSION`](03-function-reference.md#os-0000) gives the group
version 0. A program that needs files tests that version (`>= 1`) first.

## Volumes

An OOFS volume is mounted on the SD card in one of two ways, by [`FS_MOUNT`](03-function-reference.md#os-0300):

- **An image file** on the card's FAT volume, by its path there (`WORK.IMG`): the card serves the file as a block
  unit (1-7), so seven at most; or
- **the whole card** (`FSM_CARD`), formatted as OOFS from its first sector.

A mounted volume has **a name**, 1-31 characters from `!` to `~` but `:` and `/`, which a path starts with: the
name given to `FS_MOUNT`, or the volume's own (its label) if none is given and that is a name by these rules.
Names are compared without regard to case, and no two mounted volumes share one. Eight volumes may be mounted at
once. A volume is **the system's**, not the program's that mounted it: it stays mounted after that program ends,
until [`FS_UNMOUNT`](03-function-reference.md#os-0301), which refuses while a handle is open on it.
[`FS_VOLINFO`](03-function-reference.md#os-0302) lists them.

A volume mounted **read-only** (`FSM_RDONLY`) is never written: no call changes it, and each that would returns
`E_WPROT`. A card whose write-protect switch is on can only be mounted read-only.

## Paths

A path names an entry, a file or a folder, by its folders from a volume's root:

| Path | Starts from |
|---|---|
| `WORK:/Docs/notes.txt` | the volume `WORK`'s root |
| `WORK:notes.txt` | the program's current folder, if `WORK` is its current volume; else `WORK`'s root |
| `/Docs/notes.txt` | the current volume's root |
| `notes.txt`, `../x` | the current folder |
| `WORK:` | `WORK`'s current folder, as above: so the root, unless `WORK` is current |

`/` separates names; `.` is the folder itself and `..` its parent (the root's is the root). A name is 1-255
characters of Latin-1 (255 bytes as UTF-8), none of them `/`, `:`, a control character, the no-break space or the
soft hyphen, and neither `.` nor `..`: OOFS's rules. Names are compared without regard to case, and kept in the case
they were given. A path is 511 bytes at most.

**The current volume and folder** are the program's, set by [`FS_CHDIR`](03-function-reference.md#os-0310). A
program starts with those of the program that ran it ([chapter 2](02-programs.md)). With none, every path it gives
must start with a volume's name; if its current
volume is unmounted, it has none.

## Handles

[`FS_OPEN`](03-function-reference.md#os-0304) gives **a handle**, a number from 1 to 32, for a file (to read or
write) or a folder (to list). The 32 are shared by every program; each handle belongs to the program that opened it,
and another program's handle is `E_NOTFOUND` to it. From OODOS 2.3 a child inherits the handles of its parent's
[streams](02-programs.md#standard-streams): each is then both programs', with one position, until each has closed it or
ended. What is printed to such a handle gathers in a buffer first ([chapter 2](02-programs.md#standard-streams));
`FS_WRITE`, to any handle, doesn't. **When a program ends, OODOS closes its handles** and syncs every
volume (below), so a program that forgets to close loses nothing.

A file handle has **a position**: where the next read or write starts. Reads and writes move it on;
[`FS_SEEK`](03-function-reference.md#os-0308) sets it, even past the end (a write there leaves a gap of zeros).
A read moves at most 65,535 bytes a call, into a buffer that doesn't cross a bank.

A handle holds the entry itself, not its path: the file can be renamed or moved while it is open, and the handle
goes on reading and writing it. An open file can't be deleted (`E_BUSY`).

## How a read and a write move

A file's bytes move by DMA, both ways, between the card and the program's buffer. Every one goes through OODOS's
sector cache, which holds the card's sectors of 512 bytes, and two DMA channels carry it:

- **Between the card and the cache:** channel 0. Sectors a read needs that aren't in the cache are read from the card
  into it, several in one command; a write's sectors go out to the card the same way, later
  ([below](#when-data-reaches-the-card)). While the card works, the call sleeps and other programs run.
- **Between the cache and the program's buffer:** channel 3, memory to memory, a sector at a time. The CPU waits for
  each copy but moves none of its bytes.

**A sector in part is the exception.** Where a read or a write starts part way into one of the file's 512-byte
sectors, or ends part way into one, OOFS takes that sector into a buffer of its own (by DMA, as above) and the CPU
copies the bytes between that buffer and the program's; for a write the sector then goes back by DMA. That is two
sectors a call at most, the first and the last, whatever the count: every whole sector between them moves by DMA. A
CP/M volume does the same, except in an image whose sectors are skewed (`apple-do`), where the CPU copies every
sector.

What this means for a program:

- **The buffer can be anywhere in the program's RAM:** its own segments or a [`MEM_ALLOC`](03-function-reference.md#os-0200)
  block, all of it below `$F00000`, as long as it doesn't cross a bank. It needs no special memory.
- **A big read is one call,** up to 65,535 bytes, and no loop of the program's moves its bytes.
- **Whole sectors are the quickest:** a position and a count that are multiples of 512, into a buffer at an even
  address. Channel 3 moves words when the buffer's address and the cache's are both even, and bytes when one is odd.

Measured on the emulator (SDK 0.4.0's OODOS 2.14 card): a 65,024-byte `FS_READ` (127 whole sectors, into an even
address) took 36 ms of the machine's time with its sectors coming from the card, and 32 ms with them in the cache;
into an odd address, 47 ms. That is one build's measurement, not a promise.

**To put a file straight onto a card,** don't read it into memory first: [`VID_FLOAD`](03-function-reference.md#os-100d)
loads it into a surface ([chapter 8](08-video.md#loading-from-a-file)) and [`SND_FLOAD`](03-function-reference.md#os-1106)
into one of the sound card's loads ([chapter 9](09-sound.md#loading-from-a-file)). OODOS reads it a piece at a time
into a buffer of its own and moves each piece to the card by DMA, so the program needs no room for it.

## When data reaches the card

Every write is in OODOS's sector cache when the call returns, and OOFS writes its own structures in transactions,
each ended by a barrier that puts it on the card in order. So a volume on the card is always one OOFS can mount,
whenever the power goes; what can be lost is the data written since the last barrier. **A file's data reaches the
card** at [`FS_SYNC`](03-function-reference.md#os-0303), at the program's end, or at OOFS's next barrier; a program
that must know its data is safe calls `FS_SYNC`.

## Dates

An entry's created and modified dates (`FS_INFO`'s `FIB_CREATED` and `FIB_MODIFIED`, FAT's packed form, to two
seconds) are the real-time clock's when OOFS wrote them: [`OS_TIME_GET`](03-function-reference.md#os-0002)'s time,
local. A clock that has lost its time (the banner's "Clock: not set") gives none, and the dates written meanwhile
are 0, until [`OS_TIME_SET`](03-function-reference.md#os-0003) sets it.

## Write-protect

The card's write-protect switch is read when a volume is mounted: a read-write mount on a protected card is refused
(`E_WPROT`). If the switch is turned on later, under changes OODOS has cached, they can never be written: the call
whose barrier meets the switch returns `E_WPROT` and the cached changes are lost; what reached the card before is a
volume OOFS mounts. [`FS_UNMOUNT`](03-function-reference.md#os-0301) then returns `E_WPROT` and drops the volume
all the same, its image unmounted from the card.

## A card change

When the card is taken out, or changed, everything OODOS had of it is gone: the cache's sectors and every mounted
volume. The first call that reaches a volume after a change returns `E_CHANGED`, and the volume is dropped (no
longer mounted). From then on every handle that was open on it returns `E_CHANGED` too, until it is closed (which
succeeds). The program mounts the volume again to go on: what reached the card before the change is there.

## CP/M volumes

A CP/M disk image on the card, an OODOS 1.x drive's (`oodos-8m`, `oodos-32m`, `oodos-ram`) or an Apple II CP/M
disk's (`apple-do`), the formats oodos's `diskdefs` gives cpmtools, is mounted **one user area at a time**, for data
exchange: [`FS_MOUNT`](03-function-reference.md#os-0300) with
`FSM_CPM`, `MTB_USER` 0-15 and `MTB_FORMAT` a format's name, or 0 to find the format by the image's size (each
format is one size: 8 MB, 32 MB, 128 KB and 140 KB). The shell's `MOUNT` takes `-U:n` and `-F:format`, and mounts an
image that isn't OOFS as user 0 by its size. A volume of it is a **flat folder**: its root holds the user area's
files, and nothing else. 1.x's programs on it are files to copy or read; OODOS doesn't run them
([`PROC_RUN`](03-function-reference.md#os-0400) is `E_UNSUPP`).

**One image, one directory.** Two user areas of one image may be mounted at once, as two volumes: they share the
image's directory, its allocation and its unit, so each sees the other's changes to the free space, and the image is
written once for both. The first mount reads the directory into memory; the last unmount writes it and frees it. A
user area is mounted once; the image isn't mounted as OOFS meanwhile, nor in another format (`E_BUSY`).

**Names** are CP/M's: 8 characters, a `.` and 3 more (`README.TXT`, `PIP.COM`, `DATA`), none of them a space, a
control character or one of `< > . , ; : = ? * [ ] % | ( ) / \`. They are found in any case and made in capitals.
A longer name is `E_BADNAME`.

**What is kept,** as the owner decided (2026-12-04; [hw/future/fs.md](https://github.com/jeffersonjhunt/oodos/blob/dd33f9813d166f236aaac80e2c6134e8dec27a6b/hw/future/fs.md#cpm-volumes)):

| CP/M 3 | On the volume |
|---|---|
| R/O, SYS, ARC (t1'-t3') | the `FSF_LOCKED`, `FSF_SYSTEM` and `FSF_ARCHIVED` flags, read and set; a write clears ARC, as CP/M 3 does |
| f1'-f4' | one attribute item, `CPMF`: one byte, f1' its bit 0 to f4' its bit 3; there while one is set. Setting it to 0 (or `FS_ADEL`) clears them |
| Date stamps (SFCBs) | the dates: the creation stamp `FIB_CREATED` (or the access stamp `FIB_ACCESSED`, where the directory label says so), the update stamp `FIB_MODIFIED`; set by `FS_SETINFO`, and stamped as the label asks when the clock has the time. A disk without stamps (`apple-do`) has no dates |
| The last record's byte count (S1) | the exact length: a file ends where it does, not at a 128-byte record's end; one without it ends at its last record's end |
| Passwords, XFCBs | kept, never checked: a protected file reads and writes as any other. Its XFCB goes with it when it is deleted or renamed |
| The directory label | read only: the stamps it asks for, and the volume's label (`VIB_LABEL`) |
| Types | from the extension, by the same table as OOFS's (`FIB_TYPE`, `FIB_CREATOR`) |

**Each call on a CP/M volume:**

| Call | On a CP/M volume |
|---|---|
| `FS_OPEN` | a file in the user area; `FSO_CREATE` makes one (`E_NOSPACE` if the directory is full); the root opens as a folder to read |
| `FS_READ`, `FS_WRITE`, `FS_SEEK`, `FS_TRUNCATE` | as on OOFS; a write past the end fills the gap with zeros; `E_NOSPACE` when the blocks or the directory run out, with what fitted written |
| `FS_INFO`, `FS_READDIR` | as on OOFS: the files in the directory's order |
| `FS_SETINFO` | the three flags above, and the dates the disk stamps; `FSF_HIDDEN`, a type, a creator or the Finder info is `E_UNSUPP`, as is a date the disk has no stamp for |
| `FS_MKDIR` | `E_UNSUPP` |
| `FS_DELETE`, `FS_RENAME` | a file; a rename stays in the root (a path into a folder is `E_NOTFOUND`) |
| `FS_CHDIR` | its root |
| `FS_AGET`, `FS_ASET`, `FS_ADEL`, `FS_ANEXT` | the one item `CPMF`; another tag is `E_NOTFOUND` to read and `E_UNSUPP` to set |
| `FS_VOLINFO` | `FSV_CPM`, the user (`VIB_USER`) and the format (`VIB_FORMAT`) |

A CP/M volume never needs fsck.oofs: on a host, cpmtools's `fsck.cpm` checks the image, and `cpmls` and `cpmcp`
read what OODOS wrote. A directory OODOS can't trust (a block pointer past the disk's end, or a block two files
claim) isn't mounted: `E_DAMAGED`.

## Errors

The file group's errors are D1's set ([chapter 1](01-the-system-call.md#errors)), from 13 on for the file
system's own. OOFS's own codes, and the block devices', are mapped into it once, in OODOS:

| OOFS says | The call returns |
|---|---|
| a name not there | `E_NOTFOUND` |
| a name taken | `E_EXISTS` |
| a folder not empty | `E_NOTEMPTY` |
| a file where a folder must be; a folder where a file must be | `E_NOTDIR`; `E_ISDIR` |
| a name its rules refuse | `E_BADNAME` |
| no room | `E_NOSPACE` |
| read-only | `E_WPROT` |
| busy (in a transaction, or in use) | `E_BUSY` |
| not OOFS, or a version it doesn't read | `E_BADFS` |
| broken structures, or marked damaged | `E_DAMAGED`: fsck.oofs on a host first |
| an argument out of range, a file too big | `E_BADARG` |
| (a CP/M volume) what it can't hold: a folder, an item, a flag, a date | `E_UNSUPP` |
| the device failed | the block layer's: `E_IO`, `E_NOMEDIA`, `E_WPROT`, `E_CHANGED` |
