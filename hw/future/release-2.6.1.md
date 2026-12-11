# OODOS 2.6.1: EDIT about four times faster a key #

**A candidate, not released.** Prepared 2026-12-10 on branch `release/2.6.1`, on the owner's word that day (a
candidate), as [release-2.5.1.md](release-2.5.1.md) was for a patch release. Not merged, not tagged, not uploaded.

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

(To be filled in from the candidate's checks.)

## The card

(To be filled in.)
