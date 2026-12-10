# OODOS 2.5.1: Edit 1.0, with the mouse, the cursor and a busy pointer #

Prepared 2026-12-10 on branch `release/2.5.1`, off main c99f99b (tag `oodos-2.5`, build 44), on the owner's word that
day ("yes, prepare 2.5.1"), as [release-2.3.1.md](release-2.3.1.md) was for a patch release. **Released 2026-12-10**
on the owner's word ("release 2.5.1"): merged as oodos main 33e54cc, tagged `oodos-2.5.1`, the card uploaded.

**Published** 2026-12-10, in https://assets.oneoffendeavors.com/oo-2/oodos/2.5.1/: `oodos2-2.5.1.img.gz`,
`oodos2-2.5.1.img` and `oodos2-2.5.1.sha256`, fetched back and checked; the tag `oodos-2.5.1` on the merge;
`latest.json` names 2.5.1.

**OODOS 2.5.1, build 45.** `OS_TITLE` "OODOS 2.5.1", `OS_MINOR` 5, `OS_PATCH` 1, `OS_BUILD` 45: the banner's first
line reads "OODOS 2.5.1 build 45", and `VER` says "OODOS 2.5.1 build 45; ROM BIOS 0.12; the shell 5" and
`$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 3, $13 1, $14 1`, the same interfaces as 2.5's. `OS_VERSION`
returns A `$0205`, as 2.5's does, and `OSV_PATCH` 1 in its block, as 2.3.1 set it.

## What 2.5.1 fixes

EDIT, new in 2.5, was hard to use from the Mac app and the web page. Its problems were found on 2.5's card, each
reproduced headless, and all five changes are in EDIT and in D-Flat's OO-2 port; nothing in the kernel changed but its
version.

- **The mouse works from the Mac app and the web page.** They give the machine the pointer as a point on the screen,
  and D-Flat's port took the mouse as relative movement with no limits, so the pointer never left the middle of the
  screen. The port now asks for the mouse in absolute mode (the owner's decision, 2026-12-10): a point given by the
  host, or a USB mouse's own movement, puts the pointer there, and a click acts where it is
  ([dflat.md, "The port layer"](dflat.md#the-port-layer)).
- **The text cursor can be seen.** It was always light grey, which on EDIT's black on light grey text was invisible,
  and as a block in insert mode it hid the character under it. It is now drawn in the colour of the text under it, and
  it blinks, so the character under a block shows half the time.
- **No box is drawn over EDIT's questions.** While loading a file EDIT showed D-Flat's "watch", a small box at the
  pointer whose hand turned on each clock tick, written over whatever was there: the "Tabs detected" question lost its
  No button to it. Busy is now shown as the owner designed it: the pointer becomes an hourglass, the status bar says
  "Loading..." (or "Busy..."), and nothing is drawn over a window or a dialog. A question asked while busy shows the
  arrow, and the hourglass returns after it.
- **Files load faster.** `COPYING.TXT` (18 KB) took 2.9 s of the machine's time from the tabs question's Yes to its
  text; it takes 1.3 s. The whole load, from the command to the text less the question's wait, went from 4.6 s to
  3.2 s ([edit.md, "Loading"](edit.md#in-editc-and-menusc-gpl)).
- **EDIT is Edit 1.0** (the owner's decision, 2026-12-10: it is our fork). Its title bar, its usage and its About box
  say so; the About box says it was forked from FreeDOS Edit 0.7d, names its authors, and says it is built on Al
  Stevens's D-Flat, under the GNU GPL v2. Its `README.TXT` is headed "Edit 1.0", and the User's Guide's
  [chapter 6](../../docs/oodos2-users-guide/06-edit.md) calls it so. The command is still `EDIT`, the bundle still
  `EDIT.APP`.

`OOCC_PIN` and `OOBASIC_PIN` are 2.5's.

## The freeze's check

From `oodos-2.5` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **nothing in the
interface was added or changed.** `oodos2/include/os.inc` and `os.h` are byte for byte 2.5's, so every group's interface
version is 2.5's, and `VER`'s Interfaces line is the same. The kernel's only change is its version in `kernel.inc`;
`OSV_PATCH`, given its meaning in 2.3.1 (group `$00`'s interface 5), says 1 again. The `.816` format is still version 1,
OOFS's format is untouched, and no error code, shell command or switch was added; the shell is still 5.

D-Flat's library (MIT, ours, not a frozen interface) grows by one call, `WatchIconMessage`, beside `WatchIcon`, which
keeps its meaning (busy until its window is closed). The port's mouse is a program's own use of `IN_CONFIG`'s absolute
mode, which 2.0 froze.

## What a 2.5 user or program notices

- **The mouse moves the pointer** in EDIT (and any D-Flat program) from the Mac app and the web page, and clicks land
  where it is.
- **The text cursor shows,** blinking, in the text's colour.
- **While EDIT loads a file** the pointer is an hourglass and the status bar says "Loading...", and nothing covers the
  "Tabs detected" question. Loading is about twice as fast.
- **EDIT's name is Edit 1.0:** its title bar says "Edit 1.0" (or "Edit 1.0 (viewer mode)"), and Help, About says where
  it came from. It is started as before, with the same switches, and its `Edit.cfg` is read as before.
- **Programs built for 2.5 run unchanged.** A program that reads `OSV_PATCH` sees 1.
- **The whole card is replaced.**

## The gate

Both at 3929a3c, the candidate, 2026-12-10, in fresh build folders, under the gate lock, on ooe-6502 `87880625a` (its
main; the test API 0.12.0, as `OODOS_TEST_API_PIN` asks) and kit `oo2/0.11`. What follows 3929a3c on this branch is this
record alone.

- **`tools/check.sh` in full,** once: all passed, test/oo2's 23 suites among them (`OODOS_SEED=3706633768`, 4 min 37 s).
  `test_oo2_dflat` has 14 cases, two of them new: EDIT busy loading a file of tabs (its question untouched for 2.5 s,
  then the hourglass and "Loading...", then the arrow), and the cursor seen and blinking. EDIT's mouse case gives the
  pointer as one point first, as the host does.
- **oobasic's `make test-oo2`,** once, at `OOBASIC_PIN` `bcb3162`, with `OOCC` from `tools/toolchain/oocc.sh`: 16 of 16
  (`OODOS_SEED=2256713417`, 3 min 0 s).

## The card

`make -C oodos2 card OUT=<dir>` from 3929a3c, in a fresh folder, copied as `oodos2-2.5.1.img` (17,237,504 bytes, as
2.5's) and compressed by `gzip -9 -k`; `oodos2-2.5.1.sha256` holds both lines. The card isn't byte-reproducible, so these
belong to the one image built for this record, the one to upload:

- the image, `oodos2-2.5.1.img`: `a6f17ec7758448f6d2c173cab9bfd7b6569c93ece3d3c5df27713119ebd4437b`;
- the gzip, `oodos2-2.5.1.img.gz` (334,545 bytes): `2806505d40e5287638de56f5e910022b31c56e8f6192cb96786c7f03ee10e66b`.

`EDIT.APP` holds `COMMAND.816` (306,745 bytes), `COPYING.TXT`, `EDIT.HLP` and `README.TXT` (headed "Edit 1.0").

**Booted** through the test API on kit `oo2/0.12`, with ooe-6502 `87880625a`'s emulator, from a copy. The banner's first
line "OODOS 2.5.1 build 45", and `VER` as above. `EDIT /System/Commands/EDIT.APP/COPYING.TXT`: the "Tabs detected"
question with the arrow and "Loading..." in the status bar, and no cell above the status bar changed in 2.4 s; after
Yes, the hourglass and "Loading...", then the text in 1.2 s of the machine's time (from the command to the text, less
the question's wait, 3.1 s), the arrow, and the status bar's line and column. The title "Edit 1.0". The cursor moved:
a block in black over grey text in one frame, the character under it in the next. One point given by `mouse_to` on
File: the pointer there, and a click opened the File menu. Help, About: "About Edit", with the fork's history and the
GPL. Alt+X back to the shell. **`OOBASIC`** came up with 60,671 bytes free, `PRINT 6*7` gave 42, and `SYSTEM` went back
to the shell.

**With 2.5's card:** fetched from the assets site, its sha256s checked. 2.5, booted from a copy of its card, wrote a
file. 2.5.1 was booted from its own card and that copy put in its place: the first `TYPE` said the card was changed and
the shell mounted `SYSTEM.OOF` again; then 2.5.1 read the file the same, added a line to it and wrote a second. 2.5,
booted from the copy again, read both as 2.5.1 had. The sha256s of both cards checked after it all.
