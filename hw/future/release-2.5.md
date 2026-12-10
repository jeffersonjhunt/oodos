# OODOS 2.5: EDIT, and D-Flat #

Prepared 2026-12-10 on branch `release/2.5`, off main 5e86c16 (build 43), on the owner's word that day ("prepare the
OODOS 2.5 release"), as [release-2.4.md](release-2.4.md) was. Not yet released: merging, the tag `oodos-2.5` and the
upload wait for the owner's word.

**OODOS 2.5, build 44.** `OS_TITLE` "OODOS 2.5", `OS_MINOR` 5, `OS_PATCH` 0, `OS_BUILD` 44: the banner's first line reads
"OODOS 2.5 build 44", `OS_VERSION` returns A `$0205` and `OSV_PATCH` 0, and `VER` says "OODOS 2.5 build 44; ROM BIOS
0.12; the shell 5" and `$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 3, $13 1, $14 1`, the same interfaces as
2.4's.

## What 2.5 brings

- **EDIT, a full-screen text editor, on the system card** ([edit.md](edit.md)). `EDIT` at the prompt opens an empty
  window, `EDIT file.txt` a file. It is FreeDOS Edit 0.7d, ported: menus, several windows, Find and Replace, the
  clipboard, the mouse, its help, Save options kept in its bundle, `/R` to view a file read-only and `/B` for
  monochrome colours. Files are read and written with CR LF line endings. It is the bundle
  `SYSTEM:/System/Commands/EDIT.APP`, under the GNU GPL, version 2, with its licence (`COPYING.TXT`) and its notice
  (`README.TXT`) in the bundle.
- **D-Flat 20 for OODOS 2.x programs** ([dflat.md](dflat.md)): Al Stevens's text-mode window library from Dr. Dobb's
  Journal (public domain; oodos's port is MIT), in `oodos2/dflat/`, built by oocc: windows, menus, dialogs, an edit
  box, help, the mouse, and its Open and Save As dialogs on OODOS's folders and volumes. Two demonstrations are built
  with it, `DFDEMO` and the small editor `DFEDIT`; they are tested, and aren't on the system card.
- **The C compiler is oocc at `a06ad0a2d`** (`OOCC_PIN`, oocc's main after 1.0.0; [d2-switch.md](d2-switch.md),
  "The pin after oocc 1.0.0"): `malloc` and `free` in about constant time, faster `fgetc`, `getc` and `fread`, and
  more of POSIX for a C program (`getcwd`, `chdir`, `stat`, `access`, `isatty`, `utime`, `getpid`, `realpath`,
  `spawnv`). `BOOT.BIN`, `OOFS.BIN`, the shell and OOBASIC are byte for byte as they were under 1.0.0.
- **Building OODOS 2.x needs no system cc65:** the kernel is assembled and linked by oocc's ca65 and ld65, with the same
  bytes, and oocc's ld65 writes every `.816` (`tools/mk816.py` is retired; `tools/read816.py` keeps its reader).
- **OOBASIC is 2.4's** (`OOBASIC_PIN` `bcb3162`).

## The freeze's check

From `oodos-2.4` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **nothing in the
interface was added or changed.** `oodos2/include/os.inc` and `os.h` are byte for byte 2.4's, so every group's
interface version is 2.4's, and `VER`'s Interfaces line is the same. The `.816` format is still version 1 (its chapter
now says oocc's ld65 writes it, where it named `mk816.py`), OOFS's format is untouched, no error code, shell command or
switch was added, and the shell is still 5. EDIT and D-Flat are programs and a library built on the frozen calls; the
kernel's changes since 2.4 are the build's (oocc's ca65 and ld65, the same bytes) and the version. `OSV_PATCH` is 0.

## What a 2.4 user or program notices

- **`EDIT` is a command.** A program of one's own named `EDIT` is still found first in the current folder, as before;
  the search reaches `/System/Commands` after it.
- **The card carries GPL v2 code:** `EDIT.APP`, with the GPL's text and a notice of where it came from, beside the
  MIT-licensed system and OOBASIC (whose `LICENSE.TXT` is unchanged). Its source is `oodos2/edit/` in the oodos
  repository, at the tag `oodos-2.5`; D-Flat, which it links, is MIT.
- **Programs built for 2.4 run unchanged;** a C program rebuilt at the new pin is a little different only where it uses
  `malloc` and `free`, or the C library's new functions.
- **The whole card is replaced.**

## The gate

Both at c046c4c, the candidate, 2026-12-10, in fresh build folders, under the gate lock, on ooe-6502 `87880625a` (its
main; the test API 0.12.0, as `OODOS_TEST_API_PIN` asks) and kit `oo2/0.11`. What follows c046c4c on this branch is this
record alone.

- **`tools/check.sh` in full,** once: all passed, test/oo2's 23 suites among them (`OODOS_SEED=485116530`, 4 min 31 s).
- **oobasic's `make test-oo2`,** once, from its main `c7f6fd0` (the same tree as `OOBASIC_PIN` `bcb3162`), with `OOCC`
  from `tools/toolchain/oocc.sh`: 16 of 16 (`OODOS_SEED=2026475109`, 3 min 1 s).

## The card

`make -C oodos2 card OUT=<dir>` from c046c4c, in a fresh folder, copied as `oodos2-2.5.img` (17,237,504 bytes) and
compressed by `gzip -9 -k`; `oodos2-2.5.sha256` holds both lines. The card isn't byte-reproducible, so these belong to
the one image built for this record, the one to upload:

- the image, `oodos2-2.5.img`: `141614d934585728b00022f4689fc70adc76166a0e6eb81cb24d8414e6d7b7f4`;
- the gzip, `oodos2-2.5.img.gz` (334,150 bytes): `6f5189bd409b0663a0dd70101a6a9320938155a7eb814b01d966e20422b92fc2`.

`/System/Commands` holds `EDIT.APP/` (`COMMAND.816` 305,593 bytes, `COPYING.TXT`, `EDIT.HLP`, `README.TXT`: 354,936
bytes), `OOBASIC.816` and the two licence files.

**Booted** through the test API on kit `oo2/0.12`, with ooe-6502 `87880625a`'s emulator, from a copy. The banner's first
line "OODOS 2.5 build 44", and `VER` as above. A file made by `ECHO ... > /REL.TXT` was opened by `EDIT SYSTEM:/REL.TXT`
(its screen up in 850 ms), a line typed at its end, File, Save, and Alt+X: `TYPE` showed both lines, and `oofs` read
them from the card's `SYSTEM.OOF` with CR LF. **`OOBASIC`** came up with 60,671 bytes free, `PRINT 6*7` gave 42, and
`SYSTEM` went back to the shell. **`DFDEMO`**, which isn't on the release card, was put on a second card made from the
same build's files (`mksyscard.py`, with `--command DFDEMO.816`): its screen came up in 944 ms and Alt+X ended it, the
console given back.

**With 2.4's card:** fetched from the assets site, its sha256s checked. 2.4, booted from a copy of its card, wrote a
file. 2.5 was booted from its own card and that copy put in its place: the first `TYPE` said the card was changed and
the shell mounted `SYSTEM.OOF` again; then 2.5 read the file the same, added a line to it and wrote a second. 2.4,
booted from the copy again, read both as 2.5 had. The sha256s of both cards checked after it all.
