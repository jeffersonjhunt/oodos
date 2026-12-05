# Stage S9: the CP/M driver, for data exchange #

What stage S9 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s9-cpm` (2026-12-04). It builds on
S6's file group ([s6-oofs.md](s6-oofs.md)), S5's block units ([s5-block.md](s5-block.md)) and S8's shell
([s8-shell.md](s8-shell.md)), and follows the owner's decisions of 2026-12-04 on fs.md's four CP/M proposals
([fs.md, "CP/M volumes"](fs.md#cpm-volumes)): MOUNT's syntax, the formats from `diskdefs` found by size, one driver
instance an image, the keep/drop table; image files only for 2.0. Each choice those and D1-D14 didn't settle is
marked **PROPOSED**, with a recommendation; they are gathered at the end. S9 is `OS_BUILD` 10, group `$03`'s
interface 2: the books' entries say "build 10".

**The short version.**

- **The driver** is `oodos2/fs/cpm.c` (C, vbcc `-O0`, OOFS's rules for the C), linked into `OOFS.BIN` beside liboofs
  and the file group (P1). It reads and writes CP/M 3's directory, extents and allocation, user areas, date stamps
  (SFCBs), the attributes and the exact length, as the keep/drop table says; CP/M 2.2's apple-do too.
- **The file group dispatches by volume** (P2): a CP/M volume's calls go to cpm.c, an OOFS one's to liboofs; the path
  walk is the same for both. What a CP/M volume can't hold is one new error, `E_UNSUPP` (23) (P5).
- **`FS_MOUNT` grows** (P4): `FSM_CPM`, `MTB_USER` and `MTB_FORMAT`; `FS_VOLINFO` gives `FSV_CPM`, `VIB_USER` and
  `VIB_FORMAT`. Group `$03`'s interface version is 2.
- **The shell's `MOUNT`** takes `/U:n` and `/F:format`, and mounts an image that isn't OOFS as CP/M's user 0 (P6).
- **The formats** are `diskdefs`'s four, found by the image's exact size unless `/F:` names one (P7).
- **One instance an image:** its mounts share the unit, the directory in memory, the allocation (P9).
- **The tests:** cpmtools makes the images (in Docker); the OO-2 and the host run the same scripts on them, their
  logs and images compared; cpmtools reads what the OO-2 wrote and `fsck.cpm` finds it clean.

## What was built ##

| Part | Where |
|---|---|
| The CP/M driver | `oodos2/fs/cpm.c`, `cpm.h` (about 1,100 lines; about 19 KB of `OOFS.BIN` at `-O0`) |
| The file group's dispatch, the instances, `FSM_CPM` | `oodos2/fs/fs.c` |
| `OOFS.BIN`'s link | `oodos2/fs/Makefile` (`cpm.o`, a warning in it fails the build as fs.c's does) |
| `FSM_CPM`, `FSV_CPM`, `E_UNSUPP`, the blocks' new fields, `OS_IFACE_FS` 2 | `oodos2/include/os.h`, `os.inc` |
| `MOUNT`'s `/U:` and `/F:`, the list's CP/M line, `E_UNSUPP`'s words; the shell's version 3 | `oodos2/shell/cmds.c`, `shell.c`, `shell.h` |
| `OS_BUILD` 10 | `oodos2/kernel/kernel.inc` |
| A Break timed from its press (below) | `oodos2/kernel/oscall.s` |
| The cpmtools image | `tools/toolchain/cpmtools.Dockerfile`; `build.sh cpmtools-image`, `build.sh cpmtools` |
| The tests | `test/oo2/test_oo2_cpm.cpp`, `test/oo2/cpm/` (`make_images.sh`, `check.py`), `test/oo2/fs_rig.h` (S6's rig, shared), `progs/fstest.c`'s `cpm`, `flags`, `set`, `fset`, `fget` |
| The books | the Programmer's Guide's chapters 1, 3 (`FS_MOUNT`, `FS_VOLINFO`, `PROC_RUN`) and 5 ("CP/M volumes"); the User's Guide's `MOUNT` and error words |

## The driver ##

cpm.c reaches the image only through liboofs's `struct oofs_dev` (512-byte sectors from the image's first byte) and
the time only through its `oofs_clock_fn`, so the same code runs in `OOFS.BIN` over the kernel's block layer and on
the host over an image in memory (`oo2_fs_host`). It uses three of liboofs's helpers, `oofs_type_by_ext`,
`oofs_date_pack` and `oofs_date_unpack`, and nothing else of it.

- **The disk.** A format is a diskdef's numbers: the sector size (512, or apple-do's 256), sectors a track, the boot
  tracks, the block size, the directory's entries and the last block. Everything is addressed by a logical byte
  (track times sectors a track plus sector, times the sector size), which apple-do's skew maps to the image's byte
  (CP/M's sector n of a track is the image's `skew[n]`, as 1.x's `bios.s` has it). Whole aligned sectors go
  straight between the image and the caller's buffer; a piece of one through a 512-byte buffer of the instance's.
- **The directory** is read whole at the first mount (2 KB to 64 KB) and kept in memory, a dirty bit for each 512
  bytes; [`FS_SYNC`](../../docs/oodos2-programmers-guide/03-function-reference.md#os-0303), the shell's prompt and
  the last unmount write what changed, then the device's barrier (P9). The allocation vector is built from it at
  mount: a block pointer past the disk or a block in two files refuses the mount with `E_DAMAGED` (P11).
- **A file** is its entries of one user and one name; an entry holds the extents `X` = S2 x 32 + EX whose high bits
  (above EXM) give its place in the file. Its ID is its first entry's index plus 2 (1 is the root), which no call
  moves, so a handle survives a rename (P17). Its length is the last entry's records, less what the last record's
  byte count (S1, 1-127) says is unused; S1 0 is a whole record. A call touches at most 8 of a file's entries at once,
  found in one pass of the directory, and passes again only when it moves past them.
- **Writing** takes blocks first fit, after the directory's; a block taken for less than all of it is zeroed first,
  and a write past the end fills the gap with zeros: no hole is made, and no file reads another's old bytes (P10). A
  block freed since the directory was last written is held until it is (P9).
  The entries are then set to the new length: each before the last full (RC 128, X its last extent), the last's X,
  RC and S1 as the length says. Truncating frees the blocks and entries past the length; growing adds zeros. A write
  clears ARC (t3') in every entry of the file and stamps the update date if the label asks.
- **Names** are CP/M's 8 + 3, made in capitals and found in any case; the characters CP/M refuses in a name are
  refused (`E_BADNAME`) (P16). An entry whose name starts with a space or a control character is no file (a
  directory of zeros read as a format it isn't).
- **Stamps.** A directory has SFCBs if its fourth entry is one (CP/M 3's `INITDIR`, cpmtools's `mkfs.cpm -t`); the
  label's mode says which stamps are kept: creation or access (bit 6, access in place of creation), update (bit 5).
  A stamp is CP/M's: days from 1978-01-01, hour and minute in BCD; it becomes FAT's packed date, to the minute. With
  no clock, nothing is stamped (P12).
- **Kept and dropped,** as the table in fs.md: R/O, SYS and ARC are `FSF_LOCKED`, `FSF_SYSTEM` and `FSF_ARCHIVED`;
  f1'-f4' are the item `CPMF` (P15); passwords and XFCBs are kept and never checked, an XFCB going with its file at a
  delete or a rename, as CP/M 3 does (P14); the label is read only; types come from the extension.

## The file group on a CP/M volume ##

`struct vol` gains the instance it is on (`ci`, 0 for OOFS) and its user. Two dispatchers, `vget` and `vlookup`,
give a CP/M file as liboofs's `struct oofs_entry` in a root folder that holds every file of the user, so the path
walk, the handles, the rules on locked files and read-only volumes, and `info_fill` are S6's, unchanged. Each call
then goes to cpm.c or liboofs by `ci`:

| Call | On a CP/M volume |
|---|---|
| `FS_MOUNT` | `FSM_CPM`: the image's instance found by its path, or made (its unit mounted, its format found, its directory read); the volume added to it |
| `FS_UNMOUNT` | the volume taken off its instance; the last one writes the directory, unmounts the unit and frees the memory |
| `FS_VOLINFO` | the image's blocks, free blocks, block size and change counter; the user's files; 0 folders; the label; `FSV_CPM`, the user and the format |
| `FS_SYNC` | each instance's changed directory written, then the barrier |
| `FS_OPEN` | a file of the user; `FSO_CREATE` makes one; `FSO_TRUNC` empties it; the access stamp if the label asks; the root opens to read |
| `FS_CLOSE` | as on OOFS |
| `FS_READ`, `FS_WRITE` | by the file's ID and the handle's position; `FSO_APPEND` writes at the length; `E_NOSPACE` with what fitted written |
| `FS_SEEK` | as on OOFS; `FSS_END` from the file's length now |
| `FS_TRUNCATE` | shorter or longer, as above |
| `FS_INFO` | the entry: kind, flags, type and creator by the extension, the dates, the length, the attribute length (1 while `CPMF` is set) |
| `FS_SETINFO` | the three flags; the dates the disk stamps (`FIB_CREATED` or `FIB_ACCESSED` as the label says, `FIB_MODIFIED`); anything else `E_UNSUPP`, checked before anything is changed |
| `FS_READDIR` | the user's files in the directory's order (the handle's position is the next entry's index) |
| `FS_MKDIR` | `E_UNSUPP` |
| `FS_DELETE` | every entry of the file and its XFCB freed, its blocks free |
| `FS_RENAME` | every entry renamed (each keeps its attribute bits), and its XFCB; a target in a folder is `E_NOTFOUND`, a name CP/M can't hold `E_BADNAME` |
| `FS_CHDIR` | the root |
| `FS_AGET`, `FS_ASET`, `FS_ADEL`, `FS_ANEXT` | the one item `CPMF`; another tag is `E_NOTFOUND` to read or delete and `E_UNSUPP` to set |
| `PROC_RUN` (the loader) | `E_UNSUPP`: no program runs from a CP/M volume (D4) |

A card change drops every volume of the instance at once (they cached the same directory), as S6 drops an OOFS
volume. The write-protect switch met at an unmount drops them the same way, with `E_WPROT`.

## MOUNT ##

```
MOUNT WORK: WORK.CPM               ; OOFS if it is; else CP/M's user 0, its format by its size
MOUNT WORK3: WORK.CPM /U:3         ; user 3 of the same image: a second volume on the same instance
MOUNT OLD: A.IMG /F:oodos-8m /RO   ; the format named, read-only
MOUNT WORK3: /D                    ; unmounted
MOUNT                              ; the list: "...; CP/M user 3, oodos-8m; ..."
```

`FS_MOUNT` itself never guesses: a program asks for CP/M with `FSM_CPM`. The shell tries OOFS first, and on
`E_BADFS` CP/M's user 0 (P6). Mounted, it says `NAME: mounted (FILE, CP/M user 0, oodos-8m)`. Without a name given,
the volume takes the directory label's, as an OOFS volume takes its own (P8).

## The formats ##

| Format | Image | Sector | Block | Entries | Blocks | Boot tracks | Pointers | Stamps |
|---|---|---|---|---|---|---|---|---|
| `oodos-8m` | 8 MB | 512 | 4 KB | 1,024 | 2,048 | 0 | 16-bit | if the directory has SFCBs |
| `oodos-32m` | 32 MB | 512 | 8 KB | 2,048 | 4,096 | 0 | 16-bit | the same |
| `oodos-ram` | 128 KB | 512 | 2 KB | 256 | 64 | 0 | 8-bit | the same |
| `apple-do` | 140 KB | 256, skewed | 1 KB | 64 | 128 | 3 | 8-bit | none (CP/M 2.2) |

Without `/F:` the image's size must be one of these exactly (`E_BADFS` otherwise, as 1.x's `cpmread.s` refuses
`ODD.DSK`); `/F:` takes an image at least the format's size, in any case of its name; a name not in the table is
`E_BADARG` (P7). A second mount of an image takes its instance's format; naming another is `E_BUSY`.

## One instance an image ##

The instances are a table of eight in fs.c, found by the image's path. The first mount makes one: its unit (1-7),
`struct cpm` (about 1.3 KB: the format, the allocation vector, a sector, the window) and the directory, each from
the kernel's pages, the directory within one bank. Each mount adds a reference; the last unmount writes, unmounts
the unit and frees both. A user area is mounted once (`E_BUSY`); an image mounted as CP/M isn't mounted as OOFS, nor
the reverse (`E_BUSY`); a read-write mount of an image mounted read-only already is `E_WPROT`, since its unit is
read-only (P18). A read-only mount beside a read-write one is refused nothing and writes nothing.

## The tests ##

`test/oo2/test_oo2_cpm.cpp` boots `cpmcard.img` (the kernel, `OOFS.BIN`, the shell, FSTEST and the CP/M images in
its FAT root) on kit `oo2/0.8`. **cpmtools** (Debian 12's 2.23, with `fsck.cpm` rebuilt with 1.x's
`cpmtools-fsck-stamps.patch`) runs in a container, `oodos-cpmtools:dev`, built from
`tools/toolchain/cpmtools.Dockerfile`; nothing of it is committed, and its runs have no network and no bind mount
(the files go in and out by tar, as `build.sh`'s other modes). It is used twice:

- **To make the images** (`cpm/make_images.sh`, a CMake custom command): `mkfs.cpm` (with `-t` and a label for the
  CP/M 3 formats), `cpmcp` (with `-p` for a dated file), `cpmchattr` for R/O, SYS, ARC and f1'-f4', each image padded
  to its format's size; and 1.x's test cards' CP/M images (`test/sd/oodos.sparse`, `oodos-ram.sparse`: oodos's own;
  nothing in ooe-6502's fixtures is listed, opened or named), taken out with mtools. Every image is checked by
  `fsck.cpm` as it is made.
- **To read what the OO-2 wrote** (`cpm/check.py`, at the end of each case): `fsck.cpm -n` must be clean; `cpmls -l`
  gives each file's exact length, `cpmls -F` its attributes and stamps, and `cpmcp` its bytes, hashed as FSTEST
  hashes; each must be what the OO-2 listed.

Each script runs on the OO-2 (FSTEST, run by the shell) and on the host (the same fs.c and cpm.c over the same
images in memory): the logs must be the same line for line and each image written the same byte for byte. The clock
is LOST, as S6's tests have it, so nothing is stamped but what a script sets.

| Case | What it shows |
|---|---|
| each format read | cpmtools's images of the four formats, two users each where they have them: every file's bytes against the pattern, the exact lengths (0, 12, 127, 128, 129, 300,000 in ten entries), R/O, SYS and ARC as the flags, f1' and f3' as `CPMF`, the update stamp `cpmcp -p` set as the modified date; another user's file not found; nothing read is written; cpmtools sees the same files and bytes |
| writes on each format | files made, written over several entries, grown with a gap of zeros, cut and grown again, appended, renamed and deleted; a rename onto a name taken, into a folder, to a long name; `MKDIR`, a long name, two dots, `FSF_HIDDEN`, another item, a type, a date the disk doesn't keep: refused; the flags, `CPMF` and the dates set; then cpmtools: clean, the same files, R/O+ARC, SYS, f2'+f4', the stamps set |
| cpmtools's files beside the OO-2's | a write clears ARC; a file appended and one cut keep their bytes; a 300,000-byte file written; the untouched file keeps its stamps, the other user's its file |
| two users at once | users 0, 3 and 5 of one image mounted together, the same name in two of them; a user mounted twice, another format, an OOFS mount of it, user 16: refused; every mount says the same free space; unmount refused with a file open; then cpmtools sees each user's file |
| a full disk and a full directory | oodos-ram's 122,880 bytes of blocks written to the byte, then `E_NOSPACE`; apple-do's 64 entries filled, the 65th file and a file's second entry refused, what fitted kept; space back after a delete |
| the format by size, `/F:` | 1.x's `ODD.DSK` (281 sectors) and an apple-do image 3 sectors long: `E_BADFS`; `/F:apple-do` mounts it and reads it; a format larger than the image `E_BADFS`, an unknown one `E_BADARG`, a name in capitals found |
| 1.x's test cards | `A.IMG` (users 0 and 3), `B.IMG`, `CPM.DSK` (users 0 and 2), the RAM drive's directory: 1.x's files read with 1.x's pattern's bytes, SYS as `FSF_SYSTEM`, the listing the same as cpmtools's; then written, renamed and deleted, and cpmtools reads them clean |
| a seeded sequence | 60 random writes, truncations, deletes, renames and reads on two users of one image and an apple-do disk; the logs and images the host's; cpmtools reads them clean (the seed printed; `OODOS_SEED` repeats it) |
| the shell | `MOUNT` by size, `/U:`, `/F:` with `/RO`; the list; `DIR`, `TYPE`, `COPY` onto a CP/M volume; `MKDIR` and running a `.816` from it refused in words; a bad user, an unknown format, an unknown switch, a user area mounted twice; `/D`; cpmtools reads what the shell wrote |

**Host tests of the C driver against cpmtools** (one script run by cpmtools and by the driver, the images compared)
weren't cheap: the two allocate blocks and place entries differently (cpmtools fills the directory from its own
order, cpm.c first fit), so the images can't match byte for byte. The check is the other way, and every case makes
it: cpmtools reads each image the driver wrote, on the OO-2 and so on the host (the two are the same bytes).

**The gate:** below, under "The gate".

S6's `test_oo2_fs.cpp` shares its rig with this test now (`fs_rig.h`: the boot, FSTEST's run, the log, the card's
FAT root, unchanged); `test_oo2_call` and `test_oo2_shell` expect build 10, group `$03`'s interface 2 and the
shell's version 3.

## A Break timed from its press (the kernel) ##

S8's test of two Breaks at the prompt (`test_oo2_shell`, "twice leaves to the monitor") presses the second 200 ms
after the first, while the shell is being loaded again. The kernel noted a Break's time when it acted on it
(`brk_note` read the clock), and a Break that comes during a load is acted on only at the new shell's first call, so
the pair measured the load (about 975 ms on main), not the 200 ms between the presses. S9's shell is 1.2 KB larger,
its load about 35 ms longer, and the pair came out over the second. The test was right; the kernel now times a
Break from its press: `nmi_k` reads the clock as the NMI comes (`k_brk_at`), unless a Break is pending already
(`irq_disp` brings a pending one back to `nmi_k` after every interrupt), and `brk_note` uses that time
(`oodos2/kernel/oscall.s`). No interface changes (P21).

## Choices (PROPOSED) ##

1. **P1. The driver runs inside `OOFS.BIN`,** linked beside liboofs and the file group, not in an image of its own.
   It needs liboofs's types table and date helpers and the same block entries; a second image would need its own
   load, its own shim and a second dispatch in the kernel. `OOFS.BIN`'s header and imports are unchanged, so its
   version isn't raised; the group's interface is (2). *Recommendation:* keep; split it out only if `OOFS.BIN`
   outgrows its banks.
2. **P2. The file group dispatches by volume:** a pointer to the instance in `struct vol`, two dispatchers for the
   walk (`vget`, `vlookup`), and a branch in each call. *Recommendation:* keep; a table of operations a volume kind
   is the shape when a third kind (the RP2350's offload driver, fs.md) comes.
3. **P3. No CP/M image inside an OOFS volume for 2.0.** The block layer serves only the card and its FAT files as
   units; serving an OOFS file as one is a new block driver (an OOFS file's extents as sectors). *Recommendation:*
   wait: add it after 2.0 as a block unit, when wanted; neither cpm.c nor `FS_MOUNT` changes for it (`MTB_PATH` would
   take an OOFS path).
4. **P4. `FS_MOUNT` and `FS_VOLINFO` grow at their ends:** `FSM_CPM`, `MTB_USER` (+12), `MTB_FORMAT` (+14), 18
   bytes; `FSV_CPM`, `VIB_USER` (+128), `VIB_FORMAT` (+130), 144 bytes; group `$03`'s interface 2. A 12-byte
   `FS_MOUNT` and a 128-byte `FS_VOLINFO` work as before. *Recommendation:* keep.
5. **P5. One new error, `E_UNSUPP` (23), "the volume can't do that":** `FS_MKDIR`, an item but `CPMF`, a type,
   creator or Finder info, `FSF_HIDDEN`, `FSF_BUNDLE` or `FSF_CUSTOMICON`, a date the disk doesn't keep, and running a
   program. A long name is `E_BADNAME`, a full disk or directory `E_NOSPACE`, as on OOFS. *Recommendation:* keep:
   one error says "this volume, not your arguments".
6. **P6. The shell's `MOUNT` tries OOFS, then CP/M's user 0;** `/U:` or `/F:` goes straight to CP/M. `FS_MOUNT`
   doesn't guess. The decision's `MOUNT WORK: /disks/work.cpm` mounts user 0 this way. *Recommendation:* keep.
7. **P7. A format by the exact size; `/F:` an image at least the format's size,** any case; an unknown name
   `E_BADARG`. *Recommendation:* keep: an image a little long (a transfer's padding) mounts with `/F:`, one short of
   the format never does.
8. **P8. With no name given, a CP/M volume is named by its directory label,** as an OOFS volume by its own;
   without a label, `E_BADNAME`. *Recommendation:* keep; the shell always gives a name.
9. **P9. The whole directory in memory,** read at the first mount, written by the 512 bytes that changed at
   the shell's prompt and `FS_SYNC`, and at the last unmount; the files' blocks are written at once. 64 KB for
   oodos-32m, 32 KB for oodos-8m. A crash between syncs leaves the directory as it was at the last one: files
   written since are shorter or gone. A block freed since then (a delete, a truncation) is **held**, not taken
   again, because the directory on the card still names it for its old file; only when no other block is free is
   the directory written and the held ones taken. So a crash never leaves one file's entry pointing at another's new
   bytes. *Recommendation:* keep; the shell syncs at every prompt.
10. **P10. Blocks first fit; a part-written block zeroed; a write past the end fills with zeros** (no holes are made;
    a CP/M 3 file with holes reads them as zeros). *Recommendation:* keep.
11. **P11. A mount checks every block pointer:** out of range or used twice is `E_DAMAGED`; no repair (cpmtools's
    `fsck.cpm` is the tool). *Recommendation:* keep.
12. **P12. Stamps as the label asks, only with the time;** `FS_SETINFO` sets a date the disk has a stamp for, else
    `E_UNSUPP`, the creation and access stamps one slot as CP/M 3 has them. *Recommendation:* keep.
13. **P13. R/O is `FSF_LOCKED`, with S6's rules** (no write, truncate, rename or delete of a locked file; only the
    flag itself changed); **a write clears ARC,** as CP/M 3 does. *Recommendation:* keep.
14. **P14. An XFCB goes with its file** at a delete or a rename, its password unread. *Recommendation:* keep: an XFCB
    left behind would protect the next file of that name.
15. **P15. f1'-f4' are the item `CPMF`,** one byte, bits 0-3, there while one is set; `FS_ADEL` clears them.
    *Recommendation:* keep.
16. **P16. Names:** 8 + 3, made in capitals, found in any case; CP/M's refused characters refused; listed in the
    directory's order. *Recommendation:* keep.
17. **P17. A file's ID is its first entry's index + 2;** a file with no extent 0 entry (written at random records
    past its start by a CP/M program, never by OODOS or cpmtools) isn't listed. *Recommendation:* keep; list such a
    file by its lowest extent later if one turns up.
18. **P18. One user area mounted once, an image CP/M's or OOFS's, read-write not after read-only.** *Recommendation:*
    keep.
19. **P19. The tests run cpmtools in Docker at test time,** as the build already runs vbcc. *Recommendation:* keep;
    the same container makes the images.
20. **P20. The shell's word for `E_BADFS` is "not an OOFS or CP/M volume OODOS reads";** `E_UNSUPP` is "the volume
    can't do that"; the shell's version is 3. *Recommendation:* keep.

21. **P21. A Break's time is its press's,** read in `nmi_k` (above): a fix to S8's kernel this stage needed, not a
    change to anything a program sees. *Recommendation:* keep.

## The gate ##

`OOE_6502_BUILD=~/workspace/ooe-6502.worktrees/oo2-kit-0.8/build/fast tools/check.sh` (2026-12-04), every step
run, nothing skipped:

```
== oo1: ok          == build: ok        == sys: ok          == gwbasic: ok      == gwlocale: ok
== model: ok        == docs: ok         == clock: ok        == oo2: ok          == os-names: ok
== mk816: ok        == oo2-tests: ok    (12 of 12: monitor, boot, irq, mem, call, blk, kbd, rtc, run, fs,
                                         cpm 228 s, shell)
check: all passed
```

The seeded case passed on seeds 3801293606 and 3781696061; a fresh `cmake --build -j 8` from an empty tree builds
with no warning.

## What remains for 2.0 ##

- **S12, the device groups:** video surfaces, sound with 82's records, input events and timing for native programs;
  then **2.0's freeze** (D13), which freezes group `$03`'s interface 2 with this stage's additions.
- After 2.0: raw CP/M partitions (`SD0:P2`) with the partition map (the owner, 2026-12-04); a CP/M image inside an
  OOFS volume (P3).
