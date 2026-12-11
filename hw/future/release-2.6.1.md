# OODOS 2.6.1: EDIT about four times faster a key #

**Released and published, 2026-12-10, on the owner's word** (after the owner tried the candidate in Mac app 1.3's
candidate: "Speed it much better, mouse works."). Prepared that day on branch `release/2.6.1`, as
[release-2.5.1.md](release-2.5.1.md) was for a patch release.

- **Tagged** `oodos-2.6.1` at the branch's head `bb4d1fe`, not at its merge into `main`: the branch's tree is the
  card's (with this record), while `main` also carries Basic 1.0 (`BASIC.APP`, OOBASIC at `0189d4c`), which waits for
  2.7. Merged into `main` as `3c31f49`.
- **On the assets site:** `oo-2/oodos/2.6.1/` (`oodos2-2.6.1.img`, `.img.gz`, `.sha256`), fetched back and checked
  (both sums, each file identical to the one built). The candidate copies stay in `oo-2/oodos/candidates/2.6.1/`.
- **The latest pointer:** `latest.json` names 2.6.1 (kit `oo2/0.12`, both sums), with `oodos-v2-latest.img.gz` the
  2.6.1 card; both put up with a five-minute cache, the pointer last, then fetched back and checked.
- **Step 6** (the real Mac app, oocs `docs/releases.md`): the OODOSCard UI tests on this card passed in Mac app 1.3's
  candidate, and failed the mouse checks (1, 2, 4) in the released 1.2, as expected: 1.3 fixes the app's OO-2 mouse.
  **Step 7:** the owner tried the candidates.

**OODOS 2.6.1, build 47.** `OS_TITLE` "OODOS 2.6.1", `OS_MINOR` 6, `OS_PATCH` 1, `OS_BUILD` 47: the banner's first
line reads "OODOS 2.6.1 build 47", and `VER` says "OODOS 2.6.1 build 47; ROM BIOS 0.12; the shell 6" and
`$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 3, $13 1, $14 1`, the same interfaces as 2.6's. `OS_VERSION`
returns A `$0206`, as 2.6's does, and `OSV_PATCH` 1 in its block.

## The base: 2.6 and EDIT's fixes, not main

Since `oodos-2.6`, oodos main has gained, by its first-parent merges:

- `feat/basic-app` (67be201): `BASIC.APP` (Basic 1.0, OOBASIC's IDE) on the card, the User's Guide's chapter 7, and
  `OOBASIC_PIN` from dd611cb to 0189d4c, which brings OOBASIC's `-I:address` switch (the IDE's hook) and the GO SUB /
  GO TO fix beside the IDE. The merge says "for OODOS 2.7".
- `docs/trademarks` (de59b52): `TRADEMARKS.md` and the README's line.
- `docs/undo-design` (bc3d896): [undo.md](undo.md), a design.
- `perf/dflat-edit` (2bdea97): EDIT and D-Flat's speed, held keys, the focus after sizing and three keys' codes.

The CRC routines and the smaller stacks are 2.6's own (before the tag). A new program and a new OOBASIC switch are
features, not fixes, so a patch release doesn't take main as it is. `perf/dflat-edit` was branched from main after
`feat/basic-app`, so merging it would bring BASIC.APP too. This branch is therefore main at 63fd921 (`oodos-2.6`
and the record's "released and published", nothing else), with:

- `perf/dflat-edit`'s two commits, b6be15c and f674930, cherry-picked (`-x`); D-Flat, EDIT, `test_oo2_dflat` and
  [dflat.md](dflat.md) are then byte for byte main's;
- `docs/trademarks` and `docs/undo-design` merged, documents only (dflat.md names undo.md);
- the card's `NOTICE.TXT` in the owner's wording, as main's, with the trademark sentence;
- the version.

`OOBASIC_PIN` stays at dd611cb and `OOFS_PIN`, `OOCC_PIN` and `OODOS_TEST_API_PIN` at 2.6's. BASIC.APP waits for 2.7.

## What 2.6.1 fixes

All in EDIT and D-Flat's OO-2 port ([dflat.md](dflat.md), "Speed", "A key held", "The focus after sizing"); nothing
in the kernel, the shell, OOFS.BIN or OOBASIC changed but the kernel's version.

- **EDIT acts on a key about four times sooner.** A typed character took 45-61 ms of the machine's time to show in the
  status line, a cursor move 37 ms and a move that scrolls about 100 ms; the port's drawing, its string loops and the
  edit box's length count are quicker, every screen cell the same. The figures measured on this card are below.
- **A held key stops when it is let go.** The card repeats a held key every 33 ms; repeats EDIT couldn't keep up with
  queued, and went on acting for over a second after the key came up. The port drops a repeat that comes before the
  key before it was taken.
- **The keys work after the resize corner is clicked.** A click there left the focus on no window; the application
  window gives it back to its top document window.
- **Ctrl+Down no longer opens the Window menu.** By D-Flat's scan-code rule Ctrl+Down's code was Alt+W's (and the
  keypad's Ctrl+Del Alt+R's); they and Shift+Alt+Backspace have codes of their own, which nothing acts on yet.

## The freeze's check

From `oodos-2.6` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **the interfaces
are unchanged.** `oodos2/include`, `oodos2/lib`, `oodos2/shell`, `oodos2/fs` and the loader are byte for byte 2.6's;
the kernel differs only in `kernel.inc`'s version. No function, value, block, event kind, error code or limit was added
or changed, so every group's interface version and `VER`'s Interfaces line are 2.6's, and the shell is still 6. The
`.816` format and OOFS's format are untouched (the same `OOFS_PIN`). D-Flat (ours, MIT, not a frozen interface) gains
`keys.h`'s `CTRL_DN`, `CTRL_DEL` and `SHIFT_ALT_BS` and the port's `dfp_strlen`, `dfp_strncpy`, `dfp_linelength` and
`dfp_cells`; nothing it had was removed.

## What a 2.6 user or program notices

- **EDIT is quicker,** and a held arrow or letter stops when it is let go.
- **Ctrl+Down does nothing in EDIT,** where it opened the Window menu, and **Shift+Alt+Backspace does nothing,** where
  it undid as Alt+Backspace does; it is kept for Redo ([undo.md](undo.md)).
- **`NOTICE.TXT`** names the trademarks and says "2024-2026".
- **`VER` says "OODOS 2.6.1 build 47".** Programs built for 2.6 run unchanged; one that reads `OSV_PATCH` sees 1.
- **The whole card is replaced.**

## The pins

| Pin | 2.6 | 2.6.1 |
|---|---|---|
| `OOFS_PIN` (oofs) | `f92241b` | `f92241b` |
| `OOBASIC_PIN` (oobasic) | `dd611cb` | `dd611cb` |
| `OOCC_PIN` (oocc) | `a06ad0a2d` | `a06ad0a2d` |
| `OODOS_TEST_API_PIN` (ooe-6502's test API) | 0.12.0 | 0.12.0 |

## The gate

Both at d596945, the candidate, 2026-12-10, in fresh build folders, under the gate lock, on ooe-6502 `3723decca` (its
main; the test API 0.12.0, as `OODOS_TEST_API_PIN` asks) and the tests' kit `oo2/0.11`. What follows d596945 on this
branch is this record alone.

- **`tools/check.sh` in full,** once: "check: all passed", every step ok (test-map, oo1, build, sys, model, docs,
  clock, oo2, os-names, os-layout, read816, oo2-tests); test/oo2's 24 suites "100% tests passed, 0 tests failed out of
  24", none skipped, `test_oo2_dflat`'s new cases (the resize corner, the held key, Ctrl+Down) among them; each
  seeded suite drew a fresh seed.
- **oobasic's `make test-oo2`,** once, at `OOBASIC_PIN` `dd611cb` (a detached checkout), against this candidate
  (`OODOS_PIN=d596945`), with `OOCC` from `tools/toolchain/oocc.sh`: "100% tests passed, 0 tests failed out of 16".

## The card

`make -C oodos2 card OUT=<dir>` from d596945, in a fresh folder, copied as `oodos2-2.6.1.img` (17,237,504 bytes, as
2.6's) and compressed by `gzip -9 -k`; `oodos2-2.6.1.sha256` holds both lines. The gzip unpacks to the image byte for
byte, and `fsck.oofs` (oofs at `OOFS_PIN`) finds the card's `SYSTEM.OOF` clean (1,399 of 2,048 blocks free). The card
isn't byte-reproducible, so these belong to the one image built for this record:

- the image, `oodos2-2.6.1.img`: `35b49c7afa8f326953529f831252e69617e9bd48cf92de0ed7dad86729553978`;
- the gzip, `oodos2-2.6.1.img.gz` (337,567 bytes): `0d1629e845e055c8a87f3a7a6d312251b342969f9131f78004bcde15224ce899`.

`SYSTEM:/` holds `Demos/`, `System/` and `NOTICE.TXT` (388 bytes), as 2.6's; `/System/SHELL.816` is 47,789 bytes, as
2.6's, and `/System/Commands` holds `EDIT.APP/` (`COMMAND.816` 311,438 bytes), `OOBASIC.816` (95,793 bytes, as 2.6's)
and the two licence files. No `BASIC.APP`.

**Booted** through the test API on kit `oo2/0.12`, with ooe-6502 `3723decca`'s emulator, from copies of the image (one
with a small OOFS image, `T.OOF`, added to its FAT root for `MOUNT`):

- The banner's first line "OODOS 2.6.1 build 47", and `VER` as above; `STATUS` at the prompt: "bank 0's pool 57088
  bytes free", as 2.6's. `TYPE /NOTICE.TXT` gives the owner's copyright line and the trademark sentence.
- **`MOUNT`:** `MOUNT T: T.OOF -RO` and the deprecated `/RO` each said "T: mounted (T.OOF, read-only)", and `TYPE` read
  its file; `-D` and `/D` unmounted it.
- **`OOBASIC`:** with `-F:3` and with `/F:3`, 60,671 bytes free, `PRINT 6*7` gave 42, `SYSTEM` back to the shell;
  `OOBASIC -Q:3` said "Error detected in command line".
- **EDIT:** `EDIT /System/Commands/EDIT.APP/COPYING.TXT`, its screen up in 850 ms of the machine's time: the "Tabs
  detected" question with "Loading..." in the status bar. The pointer moved onto Yes and a click answered it: the
  hourglass, the question gone, and the text in 980 ms, with the arrow back, the status bar's line and column and the
  title "Edit 1.0". Down moved the cursor a row (8.1 ms), and the cursor blinks there in the text's colour. A click on
  File opened the File menu; Ctrl+Down opened no menu; Help, About showed "Edit 1.0 for OODOS". Alt+X back to the shell.
- **EDIT on `/Demos/LIFE.BAS`:** X held 1,300 ms and let go, the typing stopped within 10 ms (one character in hand); a
  click on the resize corner, then a typed character went into the text.
- **With 2.6's card:** fetched from the assets site, its sha256s checked against [release-2.6.md](release-2.6.md). 2.6,
  booted from a copy of its card, wrote a file. 2.6.1 was booted from its own card, wrote a file there, and the 2.6 copy
  was put in its place: after the card-changed remount, 2.6.1 read the file, added a line to it and wrote a second.
  2.6, booted from that copy again, read both as 2.6.1 had; then the 2.6.1 card was put in its place, and 2.6 read
  2.6.1's file and added a line to it. 2.6.1, booted from its card again, read both lines.

## EDIT's time a key

The machine's time from a key going down to EDIT's status line changing, the median of 15 keys, measured headless as
the Mac app 1.2 gives keys (ooe-6502 `8ed374b9d`'s C API), on 2.6's released card and on this one:

| | 2.6 | 2.6.1 |
|---|---|---|
| A character typed, an empty file | 44.7 ms | 12.5 ms |
| A character typed, `LIFE.BAS` (2,263 bytes) | 61.3 ms | 14.9 ms |
| Down, `LIFE.BAS` | 36.2 ms | 8.0 ms |
| Right, `LIFE.BAS` | 35.9 ms | 7.7 ms |
| Down that scrolls, `LIFE.BAS` | 98.5 ms | 26.3 ms |
| Down held 2 s, then let go: the last move after | 1,638 ms | 10 ms |
| A letter held 2 s, then let go: the last character after | 1,437 ms | 1 ms |

A measurement, reported, not pinned. The real Mac app's run (step 6 of oocs `docs/releases.md`) and the owner's try
(step 7) come next, from the coordinator.
