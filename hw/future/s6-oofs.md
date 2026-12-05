# Stage S6: OOFS mounted #

What stage S6 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s6-oofs` (2026-12-04; the owner
said to start it that day). It builds on S5's block layer and cache ([s5-block.md](s5-block.md)), S4's system call
([s4-oscall.md](s4-oscall.md)) and S3's memory ([s3-irq-mem.md](s3-irq-mem.md)), and follows D1 (the call and its
errors), D6 (volume names and paths), D9 (one implementation in C) and [fs.md](fs.md)'s file API. Each choice
D1-D14 didn't settle is marked **PROPOSED**, with a recommendation; they are gathered at the end. `OS_BUILD` stays 4:
the book's entries say "Since OODOS 2.0-dev build 5", for the build that brings them.

**The short version.**

- **OOFS.BIN:** liboofs (oofs at `78042e5`, unchanged; since OODOS 2.0, OOFS format version 1, oofs's tag
  `format-1`) and a C file group (`oodos2/fs/fs.c`), built by vbcc at -O0 in the toolchain's container, linked at
  `$03:0000`, loaded by the kernel at boot from the card's FAT root. Without
  it the kernel says so and runs without files: group `$03` is `E_NOFUNC`, its version 0.
- **The shim** (`kernel/fs.s`): the kernel calls the image's three entries by `JSL` with A/X a pointer to an
  argument block, on its own stack with a direct page of the image's; the image calls the block layer's far entries
  and the page allocator back through an import table the kernel fills.
- **Volumes:** an OOFS image file on the card's FAT volume (block units 1-7) or the whole card (unit 0); named by
  `FS_MOUNT` or by the volume's label; eight at once; the system's, not a program's.
- **The file group `$03`,** 21 calls (`$0300`-`$0314`): mount, unmount, volume info, sync, open, close, read,
  write, seek, truncate, info, set info, read a folder, make a folder, delete, rename, the current folder, and the
  attribute stream's four. Read-only and read-write both, together.
- **Errors 13-20** (`E_EXISTS` to `E_DAMAGED`), OOFS's codes mapped once in `fs.c`.
- **Handles:** 32 for all programs, each its opener's; closed, and every volume synced, at a program's end.
- **Two fixes beneath it:** vbcc's library's `memcpy` and structure copy assumed D = 0, and S4's `os_call` reached
  its pseudo-registers in the data bank, not the direct page ([below](#vbccs-library-and-the-direct-page)); and
  an image unit on a write-protected card is now read-only to the block layer.
- **Tests:** `test_oo2_fs` (eight cases), the same script run by the OO-2 and by liboofs on the host and compared
  line for line and volume for volume, `fsck.oofs` after.

## What was built ##

| Where | What |
|---|---|
| `oodos2/fs/fs.c`, `fs.h` | the file group in C: the volume and handle tables, paths, the 21 calls, the error mapping, the block device liboofs runs on (`dev_read`, `dev_write`, `dev_barrier` over the kernel's `kb_*`) |
| `oodos2/fs/head.s` | OOFS.BIN's header, entries, imports and the thunks from vbcc's convention to the far entries' |
| `oodos2/fs/oofs.cmd`, `Makefile` | the link at `$030000` (each section in a bank by size), the image's page count and BSS page as symbols; liboofs through `dpcall.py` like S1's |
| `oodos2/kernel/fs.s` | `ofs_load`, the shim (`ofs_enter`), group `$03`'s handler (`fs_h`), `ofs_end`, `kf_alloc`/`kf_free` |
| `oodos2/kernel/mem.s` | `mem_take`: pages at a given place (OOFS.BIN's at `$03`), for an owner |
| `oodos2/kernel/oscall.s` | group 3 in the tables; its version 0 without OOFS.BIN; `ofs_end` at a program's end; Break and BRK deferred while the C runs |
| `oodos2/kernel/sd.s` | an image unit read-only when the card's switch is (write-protect refused at the mount, not at a barrier) |
| `oodos2/kernel/boot.s`, `kernel.inc`, `Makefile` | `ofs_load` after the banner; `OFS_`, `OFH_`, `OFE_`, `OFA_` |
| `oodos2/lib/dpfix.s` | `memcpy` and `___fmvn` that work with any D, linked into programs and OOFS.BIN before libvc |
| `oodos2/lib/oscall.s` | its pseudo-registers declared as the direct page's |
| `oodos2/lib/os.c`, `oodos2/include/os.h`, `os.inc`, `tools/os_names.py` | the 21 wrappers, the blocks, `FSO_`, `FSM_`, `FSK_`, `FSA_` and the eight codes |
| `tools/toolchain/build.sh` | `build.sh oofs OOFS OUT`: OOFS.BIN built in the container from oofs's tree (S1's patches, `test/s1/`, applied to a copy) |
| `docs/oodos2-programmers-guide/` | chapter 3's group `$03` entries, chapter 5 (files), the codes in chapter 1, the wrappers in chapter 4 |
| `test/oo2/test_oo2_fs.cpp`, `progs/fstest.c`, `host/` | the tests (below) |

OOFS.BIN is 143,254 bytes; with its BSS it takes 609 pages (152 KB) from `$03:0000`. By module (vlink's map, code
bytes): fs 17,829, btree 11,339, node 11,460, catalog 12,081, walk 11,354, stream 10,381, log 9,028, own 9,240, hdr
7,656, attr 7,131, check 7,033, file 5,800, types 1,770, mount 1,831, dev 1,622, date 1,490, bytes 1,091, bitmap
2,974, name 210; 131,881 in all, 11,098 of constants, 12,404 of zeroed data (most of it fs.c's tables). `check.o`
(liboofs's checker, which the mount's sanity checks call) comes in; mkfs, the manifest and OO-Single don't. Each
mounted volume takes 66 more pages (two 8 KB node buffers and `struct oofs`) from the kernel's allocator. The numbers
are one build's, not a budget.

## OOFS.BIN and the shim ##

**The header** (`head.s`, `kernel.inc`'s `OFH_`): `"OOFS"`, its length (64) and version (1), the page it is linked at
(`$0300`), its pages BSS included, the BSS's first page; three `JML`s at +16 (`fs_init`, `fs_call`, `fs_end`); eight
`JML`s at +32 the kernel fills (the block layer's `bkf_info`, `read`, `write`, `barrier`, `mount`, `unmount`, and
`kf_alloc`, `kf_free`). (Since grown: version 2 on the clock's branch added the import `kt_time` at +64, and S7's
the loader's entry at +28 and the import `kf_own`; merged, they are version 3, 80 bytes, `kt_time` at +64 and
`kf_own` at +68: [s7-loader.md](s7-loader.md#the-loader), [s-rtc.md](s-rtc.md).)

**Loading** (`ofs_load`, at boot after the banner): `OOFS.BIN` mounted read-only as block unit 7, the header read and
checked, its pages taken at `$03:0000` for the kernel (`mem_take`, never freed), the file read 128 sectors a call,
the unit unmounted, the BSS zeroed, the imports filled, a pool page given as its direct page, `fs_init` called (it
must return the group's version). One console line says how it went:
`Files: OOFS.BIN, 152 KB at 03:0000; the file calls ($03) are on`, or why not.

**The ABI at the boundary.**

- *Kernel to image:* `JSL` to an entry, native, A, X and Y 16 bits, decimal clear; D the image's pool page (vbcc's
  pseudo-registers r0-r31 are linked at 0 and reached through it); the data bank `$03`; S the kernel's stack (8 KB).
  A (low) and X (high) a pointer to the kernel's `of_args` (`fs.h`'s `struct fs_args`, 16 bytes: the operation, A
  as the program gave it, its 24-bit pointer, the process record's address, and two result words); the result in A.
  The kernel puts back its own D and data bank after.
- *Image to kernel:* the thunks take vbcc's pointer (A/X) to a `struct kio_req` (S5's request, in the image's BSS)
  and `JSL` the far entry with it in A/Y; `kf_alloc` takes pages in A and gives the first page (0 none), `kf_free`
  the reverse. The far entries keep D and the data bank.
- *A program's call:* `OS_CALL` reaches `fs_h` with the group's operation; it fills `of_args` and calls `fs_call`;
  the C copies the program's block in by long pointer (refusing one that crosses a bank), works, and writes the
  results back. While the C runs, `ofs_busy` is set, and a Break or a BRK is the kernel's: Break is acted on at the
  call's return, so a liboofs transaction is never cut short by it.
- *A program's end:* `ofs_end` calls `fs_end` with its ID: its handles closed, every volume synced.

## Volumes ##

`FS_MOUNT` takes a path on the card's FAT volume (an image, served as the lowest free unit 1-7) or `FSM_CARD` (unit
0, the whole card), and `FSM_RDONLY`. The name is the caller's, or the volume's label when it is a name by D6's
rules (1-31 characters, `!` to `~` but `:` and `/`); names compare without case and are unique. The kernel's block
layer answers `K_E_CHANGED` once per unit after a card change; a mount meets it at once and tries again.

A card change (or no card) met by any call drops each volume on the card: its memory freed, nothing written, its
handles marked lost; they answer `E_CHANGED` until closed, and the program mounts again. A program's current volume
is kept as (slot, generation), so one on a dropped volume is simply none.

## The file group ##

The calls are chapter 3's group `$03` ([the book](../../docs/oodos2-programmers-guide/03-function-reference.md#group-03-files));
chapter 5 says how volumes, paths and handles work. In short: every call but `FS_SYNC` and `FS_CLOSE` takes a block
(a length word first, D1); paths are `VOL:/a/b`, `VOL:rel`, `/abs`, `rel`, with `.` and `..`; a handle is a file's
ID, not a path, so renaming an open file is harmless; an open file can't be deleted; `FS_RENAME` stays within a
volume; `FS_SETINFO` keeps OOFS's LOCKED rule (a locked entry changes only to unlock it).

**Errors** (`fs_err`, once): `ENOENT` `E_NOTFOUND`, `EEXIST` `E_EXISTS`, `ENOTEMPTY` `E_NOTEMPTY`, `ENOTDIR`
`E_NOTDIR`, `EISDIR` `E_ISDIR`, `ENAME` `E_BADNAME`, `ENOSPC` `E_NOSPACE`, `EROFS` `E_WPROT`, `EBUSY` and `EAGAIN`
`E_BUSY`, `ENOTOOFS` and `EVERSION` `E_BADFS`, `ECORRUPT` and `EDAMAGED` `E_DAMAGED`, `EINVAL`, `ERANGE` and `EFBIG`
`E_BADARG`. `EIO` is the block layer's own code, kept by the device callback (`E_IO`, `E_NOMEDIA`, `E_WPROT`,
`E_CHANGED`). The group's own: a table full `E_FULL`, no memory for a volume `E_NOMEM`.

## vbcc's library and the direct page ##

Found by the first file call, which halted at `BRK 11:F000`:

- **libvc's `memcpy` and `___fmvn`** (vbcc's structure copy) store a jump address in the direct page and jump through
  it with `JML [abs]`, which reads bank 0 at the address as linked: right only when D is 0. OOFS.BIN's D is a pool
  page, and so is every S4 program's, so each jumped to whatever bank 0 held. `oodos2/lib/dpfix.s` gives both again,
  D-safe (`memcpy` by a patched `MVN`; `___fmvn` with its `JML [abs]` operand patched to D + `$3C`), linked before
  libvc into programs and OOFS.BIN. libvc's other routines in use (`memmove`, `memset`, `memcmp`, the multiplies
  and divides) use D properly.
- **S4's `os_call`** (`lib/oscall.s`) named r0-r3 without vasm's `zpage`, so they assembled as absolute addresses in
  the data bank, while `sta [r0]` took the pointer from the direct page. It went unseen in S4's tests; the file
  group's handles, which came back as garbage, showed it.
- **vbcc's pointer subtraction** between two pointers to structures (to get an index) emits a `divw` vasm doesn't
  have. `fs.c` keeps the index in the structure instead.

## The tests ##

`test/oo2/test_oo2_fs.cpp`, with `progs/fstest.c`: a script interpreter, built twice. On the OO-2 it is a program
(`FSTEST.BIN`) whose script the test writes into it before `^R` starts it; on the host it is linked with `fs.c`
itself and liboofs, over an in-memory block layer (`host/host_kio.c`) and the same wrappers (`host/host_os.c`). Each
writes a log, one line a command; patterned data is written and checked (`check` counts bad bytes), reads hashed.
The card (`card3.img`, by `tools/mkcard.py`) holds `BOOT.BIN`, `OOFS.BIN`, oofs's golden images (`CAT.IMG`,
`FILES.IMG`, `EMPTY.IMG`) and two made by mkfs.oofs (`WORK.IMG` 512 KB with 2 KB nodes and an intent log;
`SMALL.IMG` 64 KB, 512-byte blocks, no log).

1. **Loading:** the banner's line; on S4's card (no OOFS.BIN) the other line, `E_NOFUNC` and version 0.
2. **The golden images:** listed, every file's contents read and checked, attributes, the OO-2's log equal to the
   host's; a read-only mount's writes refused, the image unchanged.
3. **A read-write script:** folders, paths, seek, truncate, gaps, append, rename and move, attributes, LOCKED,
   hidden, a full volume (`E_NOSPACE`), each error; the logs equal, the images equal byte for byte, fsck clean.
4. **The model test's operations,** seeded (the seed printed; `OODOS_SEED` repeats it): 70 random creates, writes,
   truncates, renames, deletes, folders, attributes and reads; logs and the volume equal to the host's, fsck clean.
   Run on two more fresh seeds before the report (both passed), as was case 8.
5. **Handles at a program's end:** a program ends with 20 open; the next opens all 32 (the 33rd `E_FULL`); a third
   reads what the first wrote; fsck clean.
6. **A card change:** mid-run, the card out and back; `E_CHANGED` on the open handle, the volume gone, mounted again,
   the synced data there; fsck clean.
7. **Write-protect:** the card's switch on: a read-write mount `E_WPROT`, read-only works, writes `E_WPROT`, the
   image unchanged.
8. **A reset during writes** (crash safety, cheap): the card's bytes taken at six random moments of a writing run;
   each mounted by liboofs on the host (replaying its intent log, as the next mount would), unmounted and fsck'd.

Built from oofs's repository at `OOFS_PIN` by `git archive` into the build tree (`OOFS_REPO`, default
`~/workspace/oofs`); nothing of oofs is committed here.

## What D1-D14 didn't settle (PROPOSED) ##

1. **P1. liboofs as a loaded image, not linked into the kernel** (S5's P9). The kernel stays ca65; the C is
   `OOFS.BIN` at `$03:0000`, loaded at boot from the card's FAT root by unit 7. *Recommendation:* as built; when S8
   gives `SYSTEM:/System`, load it from there, and keep the header's version check.
2. **P2. Volumes are the system's,** not the mounting program's: they stay mounted after it ends, until
   `FS_UNMOUNT`. *Recommendation:* as built; S8's shell and `/System/Startup` mount them.
3. **P3. 32 handles and 8 volumes,** fixed tables shared by all programs, each handle its opener's.
   *Recommendation:* as built; a process record's own table if S7's processes need more.
4. **P4. A program's end syncs every volume,** not only those it wrote. *Recommendation:* as built (cheap: a volume
   with nothing dirty writes nothing).
5. **P5. A card change drops the volume** (nothing written, handles lost until closed); no automatic remount.
   *Recommendation:* as built; a remount by the same path is S8's to offer.
6. **P6. No clock:** OOFS's dates are written as 0 until OODOS has one (D8's real-time clock). *Recommendation:* the
   RTC's time in `struct oofs`'s clock callback once the RTC driver exists. **Done** (2026-12-04, branch
   `feat/rtc-wprot`): [s-rtc.md](s-rtc.md).
7. **P7. The header's writer field is `OOD2`.** *Recommendation:* as built.
8. **P8. A rename across volumes is `E_BADARG`** (it is a copy, the shell's). *Recommendation:* as built.
9. **P9. Break waits for the file call to return** (`ofs_busy`). *Recommendation:* as built; a call can't take
   long except on a failing card (S5's 1 s timeouts).
10. **P10. A block may not cross a bank,** nor may a read's or write's buffer (`E_BADARG`). *Recommendation:* as
    built: D1's blocks are small, and a program's buffers are in one segment.
11. **P11. `dpfix.s` replaces libvc's two routines** for every program and OOFS.BIN. *Recommendation:* as built,
    and report it to vbcc's 65816 back end's author (a `JML [abs]` through D needs D = 0).
12. **P12. An image unit read-only when the card's switch is on** (S5's `sd_ident`). Before, a read-write mount on a
    protected card cached OOFS's first writes, failed at the barrier, and left dirty sectors no unmount could clear.
    *Recommendation:* as built; and S5's open point below.

## Open points ##

- **A unit whose dirty sectors can never be written** (the card protected after writes were cached) can't be
  unmounted: `blk_unmount` writes them first and fails. P12 stops the case that tests met; a later S5 change might
  drop them on `K_E_WPROT` (counted as lost, like a card change's). **Done** (2026-12-04, branch `feat/rtc-wprot`):
  [s-rtc.md](s-rtc.md#write-protect-under-cached-writes).
- **liboofs's one warning** at -O0: `catalog.c` line 246, "statement has no effect" (harmless; oofs's to look at).

## What S7 needs to know ##

- **Reading a program:** `FS_OPEN` with `FSO_READ`, `FS_READ` into the program's memory, `FS_CLOSE`; or, from the
  kernel, the same C through `fs_h` with the loader as the caller. A read moves 65,535 bytes at most a call, into a
  buffer within one bank.
- **Paths:** a process record's `PR_VOLUME` (slot + 1 and generation) and `PR_FOLDER` (the folder's ID) are the
  current volume and folder; a child should inherit both (D6).
- **The C:** link `oodos2/lib/dpfix.s` before libvc in anything built by vbcc, and declare pseudo-registers with
  `zpage` in hand-written vasm. OOFS.BIN's link (`oofs.cmd`) shows how to place sections across banks.
- **Memory:** OOFS.BIN holds 609 pages at `$03:0000`, each volume 66 more; `mem_take` places pages at a given page.
- **A program's end** already calls `ofs_end` before freeing its memory; the loader's end should keep that order.
