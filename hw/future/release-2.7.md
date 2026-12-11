# OODOS 2.7: Basic 1.0, Undo and Redo, an idle CPU, and the `/` switches removed #

**Prepared, not released.** Prepared 2026-12-10 on branch `release/2.7`, off main 2a9d899, on the owner's word that
day, as [release-2.6.md](release-2.6.md) was for a minor release; the first candidate's two findings were fixed on
main and merged here on 2026-12-11, and the second candidate, 971714d, is the one below. Not merged, not tagged, not uploaded; the owner's try of the candidate (oocs `docs/releases.md`, step 7) and
the release wait on the owner's word.

**OODOS 2.7, build 48.** `OS_TITLE` "OODOS 2.7", `OS_MINOR` 7, `OS_PATCH` 0, `OS_BUILD` 48 (the next after 2.6.1's
47; `feat/input-wait` changed the kernel and left the build to the release, so 48 is the one raise): the banner's
first line reads "OODOS 2.7 build 48", `OS_VERSION` returns A `$0207` and `OSV_PATCH` 0, and `VER` says "OODOS 2.7
build 48; ROM BIOS 0.12; the shell 7" and `$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14 1`: the
input group's interface 4, where 2.6.1's was 3.

## The base: main as it is

2.7 is a minor release of main as it is. Since `oodos-2.6.1` (tagged at the release branch's head bb4d1fe, merged into
main as 3c31f49), main has gained, by its first-parent merges:

- `feat/basic-app` (67be201): `BASIC.APP` (Basic 1.0, OOBASIC's IDE) on the card, the User's Guide's chapter 7, the
  card's copyright and trademark notice, and `OOBASIC_PIN` at oobasic 0189d4c (OOBASIC's `-I:address` switch, the
  IDE's hook, and the GO SUB / GO TO fix).
- `perf/dflat-edit` (2bdea97): EDIT's and D-Flat's speed, as 2.6.1 took them by cherry-pick; main's own merge.
- `feat/undo` (721e863): Undo and Redo of many steps in D-Flat's edit box, for EDIT ([undo.md](undo.md)).
- `feat/search-wrap` (c3ded81): Search and Replace wrap around, a Wrap around box on by default; Replace All over the
  whole text as one Undo step.
- `chore/oobasic-pin-2.7` (5de1c99): `OOBASIC_PIN` at oobasic 0d62366: Basic's Undo and Redo, its "Search wrapped"
  status message.
- `feat/input-wait` (147d845): `IN_WAIT` (`$1207`), the input group's interface 3 to 4, and D-Flat sleeping in it
  when idle ([input-wait.md](input-wait.md)).
- `chore/drop-slash-switches` (2a9d899): `MOUNT`'s and OOBASIC's `/` switches removed (the shell 7; `OOBASIC_PIN` at
  oobasic 9bd535f).

and documents: `docs/trademarks` (de59b52, also in 2.6.1), `docs/undo-design` (bc3d896, also in 2.6.1) and the
licence wording. This branch adds the version (cd6b61c) and this record, and on 2026-12-11 took main again (971714d,
a merge) for the first candidate's two fixes:

- `fix/idle-cursor` (7bcbf9c): D-Flat's `dfp_idle` shows the screen's pending changes (`dfp_sync`) before it sleeps
  in `IN_WAIT`, so the text cursor no longer lags typing; a cursor-timing case in `test_oo2_dflat`.
- `chore/oobasic-pin-test-ro` (5bbede1): `OOBASIC_PIN` at oobasic 94acad2, whose `ob_console` mounts with `-RO`
  (a test and oobasic's own `OODOS_PIN` only; OOBASIC itself is 9bd535f's).

## What 2.7 brings

- **Basic 1.0 on the card** (User's Guide, chapter 7): `BASIC` at any prompt opens a full-screen editor for OOBASIC
  programs, with menus, the keyboard and the mouse as in EDIT; F5 runs the program in OOBASIC and comes back, and on
  an error the cursor goes to the line that failed. It is `BASIC.APP` in `/System/Commands`, built from oobasic at
  `OOBASIC_PIN` with OODOS's D-Flat.
- **Undo and Redo of many steps,** in EDIT and Basic: Ctrl+Z (or Alt+Backspace) takes back the last change and the
  ones before it, Ctrl+Y (or Shift+Alt+Backspace) makes it again; typing goes back a word at a time, a cut, a paste or
  a Replace of every match in one step. Each window keeps up to 1,000 changes or about 64 KB. In the Mac app, ⌘Z and
  ⇧⌘Z (or ⌘Y). User's Guide, chapters 6 and 7.
- **Search wraps around:** Find and Replace have a Wrap around box, on at first; a search that reaches the end goes on
  from the top, and the status bar says so. Replace every match, with it on, changes the whole text, as one Undo.
- **An idle EDIT or Basic leaves the CPU idle.** D-Flat waited for input by yielding in a loop, keeping the CPU 100%
  busy; it now sleeps in `IN_WAIT` until an event, its next timer or the cursor's next blink. EDIT left alone: the CPU
  idle 98% of the time (0% in 2.6.1); typing is as quick as 2.6.1's.
- **`IN_WAIT` (`$1207`),** for programs: wait until an input event is queued or A milliseconds pass; the events stay
  queued for `IN_READ`. Programmer's Guide, chapter 3, and `in_wait` in `os.h` (chapter 4).
- **The `/` switches are gone,** as announced in 2.5 and 2.6 ([freeze-2.0.md, Deprecations](freeze-2.0.md#deprecations)):
  `MOUNT` takes `-RO`, `-U:n`, `-F:format` and `-D` only, and OOBASIC `-F:n`, `-S:n`, `-C:n` and `-M:n` only.

## The freeze's check

From `oodos-2.6.1` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **the
interfaces grew by one function, and the owner's announced removal took the `/` switches.** Piece by piece:

- **The system call:** `os.inc` and `os.h` add `IN_WAIT` (`$1207`, the input group's next number) and raise
  `OS_IFACE_IN` from 3 to 4; `os.h` adds `in_wait`, `oodos2/lib/os.c` its wrapper. Its entry is in the Programmer's
  Guide (chapter 3, `os-1207`; chapter 4's wrappers; `docs/index/functions2.json`). No other function, value, block,
  event kind, error code or limit was added or changed; every other group's interface version is 2.6.1's.
  `OS_VERSION`'s block is the same; A is `$0207`, `OSV_MINOR` 7 and `OSV_PATCH` 0.
- **The shell: its version 6 to 7, a removal.** `MOUNT`'s `/RO`, `/U:n`, `/F:format` and `/D` are removed: a word
  starting with `/` is never a switch. After `FILE` it is refused as an unknown word (`MOUNT: /RO? (-RO, -U:n,
  -F:format, or -D alone)`, nothing mounted); in `FILE`'s place it is a path (`MOUNT X: /D` mounts the file `/D`, or
  says it is not found, or that the name is taken). **This is the breaking change the owner chose and announced**
  (2026-12-10, freeze-2.0.md's deprecation table: marked in 2.5, the `-` forms beside them in 2.6, removed in 2.7), an
  exception to "only grow". The `-` forms are as 2.6's. No other command or switch changed.
- **OOBASIC** (oobasic from dd611cb, 2.6.1's, to 94acad2; its program as at 9bd535f): its `/F:n`, `/S:n`, `/C:n` and `/M:n` removed, by the same
  decision (before the first switch a `/` is part of the program's name; after one, "Error detected in command
  line"); its `-I:address` switch added for the IDE; GO SUB / GO TO fixed. The IDE, Basic 1.0, is new.
- **The `.816` format:** version 1, unchanged. **OOFS's format:** version 1, untouched (the same `OOFS_PIN`).
- **D-Flat** (ours, MIT, not a frozen interface): the undo module (`undo.c`), Search's wrap, and the port's
  `dfp_idle` sleeping in `IN_WAIT` (yielding as before on an OODOS without it, by its `E_NOFUNC`); nothing it had was
  removed.
- **The kernel's own** (not frozen): `in_wait`, the input queue waking its owner directly, the version.

**Additions:** `IN_WAIT` and `in_wait`, the input group's interface 4; OOBASIC's `-I:address`; `BASIC.APP`; D-Flat's
undo and wrap. **Removals:** the `/` switches of `MOUNT` and OOBASIC, as announced. Nothing else was removed and no
other meaning changed.

## What a 2.6.1 user or program notices

- **`BASIC` is a new command,** and `/System/Commands` holds `BASIC.APP`.
- **EDIT has Undo and Redo of many steps,** and Find and Replace a Wrap around box, on at first.
- **An idle EDIT or Basic no longer keeps the CPU busy:** other programs side by side get the time.
- **`MOUNT X: A.IMG /RO` no longer works:** it says `MOUNT: /RO? (-RO, -U:n, -F:format, or -D alone)` and mounts
  nothing; `MOUNT X: /D` no longer unmounts. **`OOBASIC /F:3` no longer works.** A Startup or script must use the `-`
  forms, which 2.6 brought.
- **`VER` says "OODOS 2.7 build 48; ROM BIOS 0.12; the shell 7"** and `$12 4`. Programs built for 2.6.1 run unchanged;
  one that reads `OSV_MINOR` sees 7 and `OSV_PATCH` 0.
- **The whole card is replaced.**

## The pins

| Pin | 2.6.1 | 2.7 |
|---|---|---|
| `OOFS_PIN` (oofs) | `f92241b` | `f92241b` |
| `OOBASIC_PIN` (oobasic) | `dd611cb` | `94acad2` (oobasic main) |
| `OOCC_PIN` (oocc) | `a06ad0a2d` | `a06ad0a2d` |
| `OODOS_TEST_API_PIN` (ooe-6502's test API) | 0.12.0 | 0.12.0 |

Each pin is a commit on its repository's main (checked 2026-12-10, and `OOBASIC_PIN` again 2026-12-11).
`OOBASIC_PIN` is oobasic's main itself. oofs's
main has two commits past `OOFS_PIN` and oocc's six past `OOCC_PIN`, all documents (`TRADEMARKS.md`, the README's
line, oocc's `THIRD-PARTY.md` and its doc Makefile): nothing a card or a test builds changes, so 2.7 keeps 2.6.1's
pins for both. The tests ran on ooe-6502 main `ed50831cb` (the Mac app 1.3's release), whose test API is 0.12.0, as
`OODOS_TEST_API_PIN` asks.

## The gate

At 971714d, the second candidate (what follows it on this branch is this record alone), 2026-12-11, in fresh build
folders, under the gate lock, on ooe-6502 `ed50831cb` and the tests' kit `oo2/0.11`.

- **`tools/check.sh` in full,** once: "check: all passed", every step ok (test-map, oo1, build, sys, model, docs,
  clock, oo2, os-names, os-layout, read816, oo2-tests); test/oo2's 24 suites "100% tests passed, 0 tests failed out of
  24", none skipped, `test_oo2_dflat`'s new cursor-timing case among them; each seeded suite drew a fresh seed
  (`OODOS_SEED` unset).
- **oobasic's `make test-oo2`,** once, at `OOBASIC_PIN` `94acad2` (a detached checkout), against this candidate
  (`OODOS_PIN=971714d`), with `OOCC` from `tools/toolchain/oocc.sh`: "100% tests passed, 0 tests failed out of 17".

## The card

`make -C oodos2 card OUT=<dir>` from 971714d, in a fresh folder, copied as `oodos2-2.7.img` (17,237,504 bytes, as
2.6.1's) and compressed by `gzip -9 -k`; `oodos2-2.7.sha256` holds both lines. The gzip unpacks to the image byte for
byte, and `fsck.oofs` (oofs at `OOFS_PIN`) finds the card's `SYSTEM.OOF` clean (936 of 2,048 blocks free; 1,399 in
2.6.1: mostly `BASIC.APP`'s 454 KB). The card isn't byte-reproducible, so these belong to the one image built for
this record:

- the image, `oodos2-2.7.img`: `d2fcd078cef1c59de9c33fdf1f39cd155ce0f56866fd8c5829211ac325741e1d`;
- the gzip, `oodos2-2.7.img.gz` (534,173 bytes): `249f1de3825f2871a969c33126798cf85cbe20d19311a698ab7464bb35f8812f`.

The FAT root holds `BOOT.BIN` (41,747 bytes), `OOFS.BIN` (229,266) and `SYSTEM.OOF` (2 MB). `SYSTEM:/` holds `Demos/`
(12 programs), `System/` and `NOTICE.TXT` (388 bytes, as 2.6.1's); `/System/SHELL.816` is 47,725 bytes (47,789 in
2.6.1) and `/System/Commands` holds:

| File | Bytes |
|---|---|
| `BASIC.APP/COMMAND.816` | 342,961 |
| `BASIC.APP/BASIC.HLP` | 103,983 |
| `BASIC.APP/DFLAT.TXT`, `LICENSE.TXT` | 4,326, 2,931 |
| `EDIT.APP/COMMAND.816` | 327,752 (311,438 in 2.6.1) |
| `EDIT.APP/EDIT.HLP`, `COPYING.TXT`, `README.TXT` | 29,954, 17,982, 2,759 |
| `OOBASIC.816` | 96,500 (95,793 in 2.6.1) |
| `LICENSE.TXT`, `LICENSE-FONT.TXT` | 3,360, 20,557 |

`MOUNT` says "SYSTEM: 2048 KB, 936 KB free; 26 files, 5 folders".

## The boot check

Through the test API on kit `oo2/0.12`, with ooe-6502 `ed50831cb`'s emulator, from copies of the image (for `MOUNT`, a
copy with the same three files and a small OOFS image, `T.OOF`, beside them in the FAT root):

- **The versions:** the banner's first line "OODOS 2.7 build 48"; `VER` "OODOS 2.7 build 48; ROM BIOS 0.12; the shell 7"
  and "Interfaces: $00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14 1"; `STATUS` "bank 0's pool
  57088 bytes free", as 2.6.1's. `TYPE /NOTICE.TXT` gives the owner's copyright line and the trademark sentence.
- **`MOUNT`:** `MOUNT T: T.OOF -RO` said "T: mounted (T.OOF, read-only)", `TYPE` read its file, `MKDIR` there "write-protected
  or read-only", `-D` unmounted it. **`MOUNT T: T.OOF /RO` said "MOUNT: /RO? (-RO, -U:n, -F:format, or -D alone)"** and
  `MOUNT` listed `SYSTEM:` alone. With `T:` mounted, `MOUNT T: /D` said "MOUNT: /D: the name is taken" and `T:` stayed;
  `MOUNT T: -D` unmounted it.
- **`OOBASIC`:** `-F:3` came up with 60,671 bytes free, `PRINT 6*7` gave 42, `SYSTEM` went back to the shell;
  `OOBASIC /F:3` said "Bad file name", and `OOBASIC -F:3 /F:3` "Error detected in command line".
- **EDIT** on `/Demos/LIFE.BAS`, title "Edit 1.0". At the end, `REM one two three` typed; Ctrl+Z took back "three",
  again "two"; Ctrl+Y twice gave them back. From there Search, Find: the Wrap around box `[X]`; "LIFE" found on line 1,
  the status line "Search wrapped to the top". Left alone 2 s, the CPU idle **98.6%** of the time. Alt+X, No.
- **Basic** (`BASIC`), title "Basic 1.0": `10 PRINT "LIFE";6*7` and `20 REM one two three` typed; Ctrl+Z took back
  "three", Ctrl+Y gave it back; from the end, Find "PRINT" wrapped to line 10, "Search wrapped to the top". Left alone 2
  s, the CPU idle **97.8%**. F5 ran it: "LIFE 42" and "Press any key to return to the IDE"; a key, and Basic back,
  "Ended" on its status line; Alt+X, No.
- **With 2.6.1's card** (its sha256s checked against [release-2.6.1.md](release-2.6.1.md)), each on a copy: 2.6.1 wrote
  `/W261.TXT`. 2.7, booted from its own card, wrote `/W27.TXT`; the 2.6.1 copy put in its place, `TYPE` said "the card
  was changed" and the shell mounted `SYSTEM.OOF` again; then 2.7 read 2.6.1's file, added a line to it and wrote
  `/S27.TXT`. 2.6.1, booted from that copy again, read both as 2.7 had written them; the 2.7 card put in its place
  (the same "card was changed"), 2.6.1 read 2.7's file and added a line. 2.7, booted from its card again, read both
  lines. Both cards' sha256s checked after it all.

## The cursor after a key

The machine's time from a key going down in an empty window to the character on the screen, and to the text cursor
(sprite 1) on the cell after it; ten keys, each at a different point of the blink, the key let go after 30 ms and
after 150 ms (the same figures both ways):

| | 2.6.1, EDIT | first candidate, EDIT | 2.7, EDIT | 2.7, Basic |
|---|---|---|---|---|
| The character shown | 6-8 ms | 7-9 ms | 7-9 ms | 7-10 ms |
| The cursor on the next cell, key let go after 30 ms | 13-15 ms | 31-32 ms | 13-16 ms | 8-11 ms |
| The cursor on the next cell, key let go after 150 ms | 13-15 ms | 29-152 ms | 13-16 ms | 8-11 ms |

The first candidate's cursor waited for the next event or blink; with `fix/idle-cursor` it follows the character as
2.6.1's did. A measurement, reported, not pinned.

## The real Mac app

oocs `docs/releases.md`, step 6, on the build Mac, 2026-12-11: the OODOSCard UI tests (ooe-6502's
`OOEOO2CardUITests`, a Release build, at `test/mac-ui-oodos-2.7` 4ecc65a: main's tests and check 8) on this card's
gzip, its sha256 checked, driving **the Mac app 1.3 as released** (the DMG from the assets site, its sha256 checked;
the Mac's process list showed that bundle running) with the Mac's own pointer and keys.

**6 of 6 passed**, none skipped; Basic's test (check 6) ran, as the card has `BASIC.APP`:

- **VER** in the app's terminal: "OODOS 2.7 build 48; ROM BIOS 0.12; the shell 7", `$12 4`; `EDIT.APP` and `BASIC.APP`
  on the card.
- **1, the pointer:** hovered over three cells in EDIT and in Basic, the OO-2's pointer drawn at each, nothing
  changed elsewhere.
- **2, clicks:** a click on File opened it (249 cells in EDIT, 204 in Basic); a click in the text put the cursor there,
  the next key landing at that cell.
- **3, the shortcuts after the mouse:** Alt+F, Escape and a typed key worked after the moves and after the click.
- **4, no redraw:** after a click in the text, the menu bar and the status line changed in no screenshot for 2.5 s.
- **5, a key's time to the screen** (EDIT, the tests' own clock, including XCUITest's sending): typed keys
  0.57-0.75 s, cursor moves 0.71-0.76 s, against the 2.5 s limit. Reported, not pinned.
- **6, Basic:** two lines typed, F5 ran them on OOBASIC's screen, a key brought the IDE back as it was, then 1 to 4
  there.
- **7:** ⌘F opened EDIT's Find, Escape closed it.
- **8, Undo, Redo and the wrap:** in EDIT and in Basic, after ⌘Z twice no cell differed from before the two words;
  after ⇧⌘Z twice at most one (the cursor's blink) from them typed; ⌘F, the word, Return: "Search wrapped to the top"
  on the status line (25 cells changed in EDIT, 29 in Basic).

The CPU idle is not measured there (the tests see the picture only; the headless check above measured it). The tests
stopped the app at their end; the temporary checkout and the copies of the DMG, the app and the card were removed from
the build Mac afterwards, its own clone left as it was.

## The first candidate

cd6b61c, 2026-12-10: the full check passed, and so did the boot check, the files with 2.6.1's card and the UI tests
in both the app built from main and the released 1.3 (6 of 6 each). Two things stopped it, both fixed on main and
merged here (971714d):

1. **The text cursor lagged a cell behind typing** in EDIT and Basic, from `feat/input-wait`: D-Flat slept in
   `IN_WAIT` before the cursor's move was shown, so it caught up only at the next event or blink. oobasic's `ob_ide`
   caught it (it passed at 5de1c99, before `feat/input-wait`, and failed from 147d845). **Fixed by `fix/idle-cursor`**
   (7bcbf9c): figures above.
2. **oobasic's `ob_console` mounted with `/RO`,** which 2.7 removed: a stale test in oobasic (it passed until 2a9d899,
   the shell 7). **Fixed by oobasic 94acad2**, `-RO`, and `OOBASIC_PIN` there (5bbede1).

Its card (sha256 `14610ad4...`) is withdrawn; the one above replaces it.
