# OODOS 2.5: EDIT, and D-Flat #

Prepared 2026-12-10 on branch `release/2.5`, off main 5e86c16 (build 43), on the owner's word that day ("prepare the
OODOS 2.5 release"), as [release-2.4.md](release-2.4.md) was. **Released 2026-12-10** on the owner's word
("release 2.5"): merged as oodos main 0e24ebc, tagged `oodos-2.5`, the card uploaded.

**Published** 2026-12-10, in https://assets.oneoffendeavors.com/oo-2/oodos/2.5/: `oodos2-2.5.img.gz`, `oodos2-2.5.img`
and `oodos2-2.5.sha256`, fetched back and checked; the tag `oodos-2.5` on the merge; `latest.json` names 2.5.

**OODOS 2.5, build 44.** `OS_TITLE` "OODOS 2.5", `OS_MINOR` 5, `OS_PATCH` 0, `OS_BUILD` 44: the banner's first line reads
"OODOS 2.5 build 44", `OS_VERSION` returns A `$0205` and `OSV_PATCH` 0, and `VER` says "OODOS 2.5 build 44; ROM BIOS
0.12; the shell 5" and `$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 3, $13 1, $14 1`, the same interfaces as
2.4's.

## What 2.5 brings

- **EDIT, a full-screen text editor, on the system card** ([edit.md](edit.md)). `EDIT` at the prompt opens an empty
  window, `EDIT file.txt` a file. It is FreeDOS Edit 0.7d, ported: menus, several windows, Find and Replace, the
  clipboard, the mouse, its help, Save options kept in its bundle, `-R` to view a file read-only and `-B` for
  monochrome colours. A word starting with `/` is a path, never a switch: `EDIT /Docs/notes.txt`. Files are read and
  written with CR LF line endings. It is the bundle `SYSTEM:/System/Commands/EDIT.APP`, under the GNU GPL, version 2,
  with its licence (`COPYING.TXT`) and its notice (`README.TXT`: where it came from, and that its source is in the
  oodos repository) in the bundle. The
  User's Guide has a chapter for it, [6. EDIT](../../docs/oodos2-users-guide/06-edit.md).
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

**A deprecation, the first:** the owner decided on 2026-12-10 that on OODOS `-` starts a switch and `/` is always a
path ([freeze-2.0.md, Deprecations](freeze-2.0.md#deprecations)). 2.5 changes nothing that was there before: it marks
the `/` switches deprecated in the books, 2.6 adds their `-` forms, and 2.7 removes the `/` forms, a breaking change
the owner chose with that notice. EDIT, new in 2.5, takes `-` only.

## What a 2.4 user or program notices

- **`EDIT` is a command.** A program of one's own named `EDIT` is still found first in the current folder, as before;
  the search reaches `/System/Commands` after it.
- **The card carries GPL v2 code:** `EDIT.APP`, with the GPL's text (`COPYING.TXT`) and its notice (`README.TXT`),
  beside the MIT-licensed system and OOBASIC (whose `LICENSE.TXT` is unchanged). Its source is in the oodos
  repository, https://github.com/jeffersonjhunt/oodos, as its notice says; D-Flat, which it links, is MIT. The public
  repositories are the source (the owner, 2026-12-10), and no source is copied onto the card.
- **`SYSTEM:/NOTICE.TXT`,** new on the card's root: third-party components are under their own licences, as their
  source says; everything else is the repository's (its LICENSE: "Copyright (c) 2024 Jefferson J. Hunt", MIT); and
  where the source is.
- **`MOUNT`'s switches `/RO`, `/U:n`, `/F:format` and `/D`, and OOBASIC's `/F:n`, `/S:n`, `/C:n` and `/M:n`, are
  deprecated:** they work in 2.5 and 2.6, which adds their `-` forms, and are removed in 2.7. A Startup that mounts
  with one should change to the `-` form once 2.6 has it.
- **Programs built for 2.4 run unchanged;** a C program rebuilt at the new pin is a little different only where it uses
  `malloc` and `free`, or the C library's new functions.
- **The whole card is replaced.**

## The gate

Both at 5c43c41, the third candidate, 2026-12-10, in fresh build folders, under the gate lock, on ooe-6502 `87880625a`
(its main; the test API 0.12.0, as `OODOS_TEST_API_PIN` asks) and kit `oo2/0.11`. What follows 5c43c41 on this branch
is this record alone.

- **`tools/check.sh` in full,** once: all passed, test/oo2's 23 suites among them (`OODOS_SEED=1842868504`, 4 min 27 s).
  `test_oo2_dflat` has EDIT's case from `SYSTEM:/Docs`: a plain name, a path from the root, `-R` with a file, and `/R`
  as a file EDIT makes and saves.
- **oobasic's `make test-oo2`,** once, from its main `c7f6fd0` (the same tree as `OOBASIC_PIN` `bcb3162`), with `OOCC`
  from `tools/toolchain/oocc.sh`: 16 of 16 (`OODOS_SEED=3619394248`, 2 min 58 s).

**Earlier candidates,** each set aside, their cards not to be uploaded:

- **The first, c046c4c,** passed both (`tools/check.sh` in full, 23 suites, `OODOS_SEED=485116530`, 4 min 31 s;
  oobasic's `make test-oo2`, 16 of 16, `OODOS_SEED=2026475109`, 3 min 1 s), and its card was built and booted. Its boot
  check found that EDIT took a path from the root for a DOS switch (`EDIT /REL.TXT` opened an empty viewer), and the
  owner's decisions of 2026-12-10 followed: EDIT's `-` switches, the deprecations, and the User's Guide's chapter.
- **The second, 270cce8,** with those, passed both (`OODOS_SEED=1708909611`, 4 min 31 s; 16 of 16,
  `OODOS_SEED=1395783242`, 2 min 59 s), and its card was built and booted. Its EDIT notice named a tag and
  folders; the owner then decided that the public repositories are the source, and that the card carries one
  `NOTICE.TXT` at its root.

## The card

`make -C oodos2 card OUT=<dir>` from 5c43c41, in a fresh folder, copied as `oodos2-2.5.img` (17,237,504 bytes) and
compressed by `gzip -9 -k`; `oodos2-2.5.sha256` holds both lines. The card isn't byte-reproducible, so these belong to
the one image built for this record, the one to upload:

- the image, `oodos2-2.5.img`: `1d605cd521f490ab5bd53c43a61baccefdd15299731cefe475552861a40f326c`;
- the gzip, `oodos2-2.5.img.gz` (334,375 bytes): `9d80c543bc6ec8787bfc450ed69e1090ae7eab6d69e77e27b3917c712f7eba7a`.

`SYSTEM:/` holds `Demos/`, `System/` and `NOTICE.TXT` (221 bytes). `/System/Commands` holds `EDIT.APP/`
(`COMMAND.816` 305,668 bytes, `COPYING.TXT`, `EDIT.HLP`, `README.TXT`: 355,220 bytes), `OOBASIC.816` and the two
licence files.

**Booted** through the test API on kit `oo2/0.12`, with ooe-6502 `87880625a`'s emulator, from a copy. The banner's first
line "OODOS 2.5 build 44", and `VER` as above. `TYPE /NOTICE.TXT` showed its three lines, and `TYPE` of EDIT's
`README.TXT` its "Source" paragraph, naming the oodos repository and no tag or folder. In a folder made by
`MKDIR /Notes`, a file made by `ECHO ... > note.txt`: `EDIT note.txt` opened it (its screen up in 880 ms), a line was
typed at its end, File, Save, Alt+X; `EDIT /Notes/note.txt`, from the same folder, showed both lines, not in viewer
mode; `EDIT -R note.txt` was the viewer, its title "(viewer mode)", its status line's flag `R`, and a key typed changed
nothing. `TYPE` showed both lines, and `oofs` read them from the card's `SYSTEM.OOF` with CR LF. **`OOBASIC`** came up
with 60,671 bytes free, `PRINT 6*7` gave 42, and `SYSTEM` went back to the shell.

**With 2.4's card:** fetched from the assets site, its sha256s checked. 2.4, booted from a copy of its card, wrote a
file. 2.5 was booted from its own card and that copy put in its place: the first `TYPE` said the card was changed and
the shell mounted `SYSTEM.OOF` again; then 2.5 read the file the same, added a line to it and wrote a second. 2.4,
booted from the copy again, read both as 2.5 had. The sha256s of both cards checked after it all.
