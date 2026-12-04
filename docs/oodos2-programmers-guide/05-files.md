# 5. Files

OODOS 2.x's files are OOFS's: the OO-2's own file system, with folders, long names in Latin-1, a type and creator
for each file, and an attribute stream of tagged items beside its data. The calls are group `$03`
([chapter 3](03-function-reference.md#group-03-files)); this chapter says how volumes, paths and handles work under
them. The design record is [hw/future/fs.md](../../hw/future/fs.md) and stage S6's
[hw/future/s6-oofs.md](../../hw/future/s6-oofs.md).

## Where the file system lives

OOFS's library, liboofs, is C. The kernel loads it at boot, as `OOFS.BIN` from the card's FAT root, into the banks
from `$03` up, and says so on the console (the size is one build's; it changes with OOFS.BIN):

```
Files: OOFS.BIN, 152 KB at 03:0000; the file calls ($03) are on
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
program starts with none: until it sets one, every path it gives must start with a volume's name. If its current
volume is unmounted, it has none again.

## Handles

[`FS_OPEN`](03-function-reference.md#os-0304) gives **a handle**, a number from 1 to 32, for a file (to read or
write) or a folder (to list). The 32 are shared by every program; each handle belongs to the program that opened it,
and another program's handle is `E_NOTFOUND` to it. **When a program ends, OODOS closes its handles** and syncs every
volume (below), so a program that forgets to close loses nothing.

A file handle has **a position**: where the next read or write starts. Reads and writes move it on;
[`FS_SEEK`](03-function-reference.md#os-0308) sets it, even past the end (a write there leaves a gap of zeros).
A read moves at most 65,535 bytes a call, into a buffer that doesn't cross a bank.

A handle holds the entry itself, not its path: the file can be renamed or moved while it is open, and the handle
goes on reading and writing it. An open file can't be deleted (`E_BUSY`).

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
| the device failed | the block layer's: `E_IO`, `E_NOMEDIA`, `E_WPROT`, `E_CHANGED` |
