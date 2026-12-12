# OODOS 2.7: Basic 1.0, Undo and Redo, an idle CPU, and the `/` switches removed #

**Released and published, 2026-12-11, on the owner's word.** The owner accepted 2.7 beta build 48 that day ("looks
good"), with the Mac app 1.3.1 beta, and the release was prepared on branch `release/2.7`, as oocs `docs/releases.md`
step 1 says: main (e865f25, the beta as accepted) merged in, "beta" dropped, `OSVF_DEV` cleared, the next build.

- **Tagged** `oodos-2.7` at the branch's head `209dffc`, whose tree is the card's (with this record). Merged into
  `main` as `c6edbf6`.
- **On the assets site:** `oo-2/oodos/2.7/` (`oodos2-2.7.img`, `.img.gz`, `.sha256`), fetched back and checked: the
  `.img.gz` `d0a8da3f78d0a5ba6cfa72161e730b88820bf71e9f41ede6fa5cbdf163bc33ae`, the `.img`
  `12b122036d8b556e9046bf3dfbdca949c8f8a21cd9a0a87dcdd4bbf5b2e53b99`. The final candidates stay in
  `oo-2/oodos/candidates/2.7-final/`.
- **The latest pointer:** `latest.json` names 2.7, with `oodos-v2-latest.img.gz` the 2.7 card; the pointer put up
  last, then fetched back and checked.
- **The Mac app 1.3.1 accompanies it,** released with it (`ooe/mac/1.3.1/`; ooe-6502 `release/mac-1.3.1`): 2.7's
  Basic turns the card's Caps Lock on as it starts, which 1.3 left out of step with the Mac's.
- **After the release,** `main` moved to 2.8 beta, build 50 (oocs `docs/releases.md` step 0).
- **Found after release** (2026-12-12, by Compare's work): EDIT cuts a file of 61,441 to 64,000 bytes to its first
  61,440 bytes when it opens it, saying nothing, and a save writes it so. It is fixed in 2.8 ([edit.md](edit.md),
  "What the port changed"); there is no 2.7.1.

**OODOS 2.7, build 49.** `OS_TITLE` "OODOS 2.7", `OS_MINOR` 7, `OS_PATCH` 0 (2.7.0), `OS_DEV` 0, `OS_BUILD` 49 (the next
after the accepted beta's 48): the banner's first line reads "OODOS 2.7 build 49", `OS_VERSION` returns A `$0207`,
`OSV_PATCH` 0 and `OSV_FLAGS` 0 (`OSVF_DEV` clear), and `VER` says "OODOS 2.7 build 49; ROM BIOS 0.12; the shell 7"
and `$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14 1`: the input group's interface 4, where
2.6.1's was 3.

## The base: main as it was accepted

2.7 is a minor release of main as the owner accepted it. Since `oodos-2.6.1` (tagged at its release branch's head
bb4d1fe, merged into main as 3c31f49), main has gained, by its first-parent merges:

- `feat/basic-app` (67be201): `BASIC.APP` (Basic 1.0, OOBASIC's IDE) on the card, the User's Guide's chapter 7, the
  card's copyright and trademark notice, and `OOBASIC_PIN` at oobasic 0189d4c.
- `perf/dflat-edit` (2bdea97): EDIT's and D-Flat's speed, as 2.6.1 took them by cherry-pick; main's own merge.
- `feat/undo` (721e863): Undo and Redo of many steps in D-Flat's edit box ([undo.md](undo.md)).
- `feat/search-wrap` (c3ded81): Search and Replace wrap around.
- `chore/oobasic-pin-2.7` (5de1c99): `OOBASIC_PIN` at oobasic 0d62366, Basic's Undo, Redo and wrap.
- `feat/input-wait` (147d845): `IN_WAIT` (`$1207`), the input group's interface 4, and D-Flat sleeping in it when
  idle ([input-wait.md](input-wait.md)).
- `chore/drop-slash-switches` (2a9d899): `MOUNT`'s and OOBASIC's `/` switches removed (the shell 7; `OOBASIC_PIN` at
  oobasic 9bd535f).
- `fix/idle-cursor` (7bcbf9c): D-Flat shows the cursor's move before it sleeps, so it no longer lags typing (a
  regression of the first candidate's, from `IN_WAIT`).
- `chore/oobasic-pin-test-ro` (5bbede1): `OOBASIC_PIN` at oobasic 94acad2 (its `ob_console` mounts with `-RO`).
- `perf/save-and-return` (ec1ecfe): EDIT saves in one write (200 lines: 25.8 s to 0.43 s), and D-Flat keeps its
  surfaces across a child program, so the return after a run is about 160 ms, not 460.
- `chore/oocc-pin-stdio` (b8ab296): `OOCC_PIN` at oocc 6a497e2, whose C library buffers a file fully (2 KB pieces,
  not a line at a time).
- `chore/oobasic-pin-uat2` (51425ba): `OOBASIC_PIN` at oobasic 4427bb9: Basic's one-write save and run, EDIT's window
  frame, both scroll bars, Ins, and the "Press any key" fix.
- `chore/2.7-beta` (5965138): the pre-release version, 2.7 beta build 48 (`OS_DEV`, `OSVF_DEV` set).
- `chore/oobasic-pin-b48` (e865f25): `OOBASIC_PIN` at oobasic 0426ba8: Basic's F5 and Save never change the program
  unasked.

and documents: `docs/trademarks` (de59b52) and `docs/undo-design` (bc3d896), both also in 2.6.1. oobasic, from
2.6.1's pin dd611cb to 0426ba8, by its first-parent merges: the IDE's four milestones (`feat/ide-hook`,
`feat/basic-ide`, `feat/ide-lines`, `feat/ide-help`), `fix/go-to-go-sub`, `feat/ide-1.0`, `feat/ide-undo`,
`feat/ide-search-wrap`, `chore/drop-slash-switches`, `fix/test-mount-ro`, `fix/ide-hscrollbar`, `perf/load-append`,
`fix/ide-run-speed` and `fix/ide-no-silent-tidy`; and documents (`docs/third-party`, `docs/trademarks`, and
`docs/ide-2.8`, the design of Basic 2.0 for 2.8, nothing built).

This branch was made for the first candidate on 2026-12-10, before the owner's rule that nothing is prepared before
it is accepted; it is kept, and took main again on 2026-12-11 (067df00, a merge), whose resolution is main's code
with the release's version. The earlier candidates are summarised at the end.

## What 2.7 brings

- **Basic 1.0 on the card** (User's Guide, chapter 7): `BASIC` at any prompt opens a full-screen editor for OOBASIC
  programs, with menus, the keyboard and the mouse as in EDIT; F5 runs the program in OOBASIC and comes back, and on
  an error the cursor goes to the line that failed. Its window has EDIT's frame (the system menu, maximize and
  restore, moving and sizing), a scroll bar at the right and one at the bottom; a long line stays one line and
  scrolls sideways; **Ins** switches to typing over (`OVER` on the status bar). F1 opens a help page on the word at
  the cursor (288 pages in our own words).
- **Basic saves and runs in one write.** A 200-line program's F5 took 26 s in the second candidate and takes about
  2 s; a second run of an unchanged program skips writing `RUN.BAS` (about 1.6 s). A key pressed as "Press any key to
  return to the IDE" shows always counts.
- **Basic never changes the program unasked.** F5 and Save of a program with blank lines, lines holding only a number
  or lines out of order ask once whether to tidy it in the window: Yes tidies it, No saves the text as it is (or runs a
  tidy copy) and isn't asked again until the program changes, Cancel does neither.
- **Undo and Redo of many steps,** in EDIT and Basic: Ctrl+Z (or Alt+Backspace) and Ctrl+Y (or Shift+Alt+Backspace);
  typing goes back a word at a time, a cut, a paste or a Replace of every match in one step; up to 1,000 changes or
  about 64 KB a window. In the Mac app, ⌘Z and ⇧⌘Z (or ⌘Y).
- **Search wraps around:** Find and Replace have a Wrap around box, on at first; the status bar says "Search wrapped to
  the top".
- **EDIT saves in one write** (a 200-line file 25.8 s to 0.43 s), and EDIT or Basic is back about 160 ms after a
  program it ran ends (460 ms before).
- **An idle EDIT or Basic leaves the CPU idle:** D-Flat sleeps in `IN_WAIT` until an event, its next timer or the
  cursor's blink (98% idle, 0% in 2.6.1), and the cursor follows typing as quickly as 2.6.1's.
- **OOBASIC loads a program faster:** a line numbered past the last goes at the end without a search from the first
  (`FNDEND`, an OO-2 difference from Microsoft's source), and its start-up drops two repeated page fills. **GO SUB and
  GO TO** keep the character after them, as the released GW-BASIC does.
- **C programs write files fully buffered** (oocc 6a497e2): 2 KB at a time, not a line at a time, for the shell's
  redirection and every C program on the card.
- **`IN_WAIT` (`$1207`),** for programs: wait until an input event is queued or A milliseconds pass; the events stay
  queued for `IN_READ`. Programmer's Guide, chapters 3, 4 (`in_wait`) and 7.
- **The `/` switches are gone,** as announced in 2.5 and 2.6 ([freeze-2.0.md, Deprecations](freeze-2.0.md#deprecations)):
  `MOUNT` takes `-RO`, `-U:n`, `-F:format` and `-D` only, and OOBASIC `-F:n`, `-S:n`, `-C:n` and `-M:n` only.
- **The notices:** `/NOTICE.TXT` on the card gives the owner's copyright, the MIT licence and the trademark sentence;
  `BASIC.APP` carries oobasic's `LICENSE.TXT` and D-Flat's `DFLAT.TXT`; the repository has `TRADEMARKS.md`.

## The freeze's check

From `oodos-2.6.1` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **the
interfaces grew by one function, and the owner's announced removal took the `/` switches.** Piece by piece:

- **The system call:** `os.inc` and `os.h` add `IN_WAIT` (`$1207`, the input group's next number) and raise
  `OS_IFACE_IN` from 3 to 4; `os.h` adds `in_wait`, `oodos2/lib/os.c` its wrapper. Its entries: the Programmer's
  Guide's chapter 3 (`os-1207`), chapter 4's wrappers, chapter 7's input section, chapter 1's table and
  `docs/index/functions2.json`. No other function, value, block, event kind, error code or limit was added or
  changed; every other group's interface version is 2.6.1's.
- **`OS_VERSION`:** its block is the same; A is `$0207`, `OSV_MINOR` 7, `OSV_PATCH` 0, and `OSV_FLAGS` 0 in the release.
  `OSVF_DEV` (bit 0, "a development build", there since 2.0) is now set in a beta, a build made for trying before its
  release, and its entry says so: a meaning made plainer, not a new one, and no release sets it.
- **The version reports:** the banner's first line and `VER` keep their form, "OODOS 2.7 build 49". A beta puts
  " beta" after the version (`VER` said "-dev" for `OSVF_DEV`, which no release ever showed); the release shows
  neither.
- **The shell: its version 6 to 7, a removal.** `MOUNT`'s `/RO`, `/U:n`, `/F:format` and `/D` are removed: a word
  starting with `/` is never a switch. After `FILE` it is refused as an unknown word (`MOUNT: /RO? (-RO, -U:n,
  -F:format, or -D alone)`, nothing mounted); in `FILE`'s place it is a path. **This is the breaking change the owner
  chose and announced** (2026-12-10, freeze-2.0.md's deprecation table: marked in 2.5, the `-` forms beside them in
  2.6, removed in 2.7), an exception to "only grow". No other command or switch changed; `BASIC` is a program on the
  card (`/System/Commands/BASIC.APP`), not a built-in.
- **OOBASIC** (oobasic dd611cb to 0426ba8): its `/F:n`, `/S:n`, `/C:n` and `/M:n` removed by the same decision;
  its `-I:address` switch added for the IDE; GO SUB / GO TO fixed; `FNDEND`. The IDE, Basic 1.0, is new.
- **The `.816` format:** version 1, unchanged. **OOFS's format:** version 1, untouched (the same `OOFS_PIN`).
- **`os.h`'s C wrappers** (a source API): `in_wait` added, nothing else. The buffering is oocc's C library's, not
  `os.h`'s.
- **D-Flat** (ours, MIT, not a frozen interface): the undo module, Search's wrap, the port's `dfp_idle` sleeping in
  `IN_WAIT` (yielding as before on an OODOS without it, by its `E_NOFUNC`), the kept surfaces, EDIT's one write.
- **The kernel's own** (not frozen): `in_wait`, the input queue waking its owner directly, the version.

**Additions:** `IN_WAIT` and `in_wait`, the input group's interface 4, each with its book entries; OOBASIC's
`-I:address`; `BASIC.APP`; D-Flat's undo and wrap. **Removals:** the `/` switches of `MOUNT` and OOBASIC, as
announced. Nothing else was removed and no other meaning changed.

## What a 2.6.1 user or program notices

- **`BASIC` is a new command,** and `/System/Commands` holds `BASIC.APP`.
- **EDIT has Undo and Redo of many steps,** and Find and Replace a Wrap around box, on at first. **EDIT saves much
  faster,** and comes back sooner from a program it ran.
- **An idle EDIT or Basic no longer keeps the CPU busy:** other programs side by side get the time.
- **`MOUNT X: A.IMG /RO` no longer works:** it says `MOUNT: /RO? (-RO, -U:n, -F:format, or -D alone)` and mounts
  nothing; `MOUNT X: /D` no longer unmounts. **`OOBASIC /F:3` no longer works.** A Startup or script must use the `-`
  forms, which 2.6 brought.
- **A C program's file is written 2 KB at a time:** what it wrote reaches the card at `fclose`, `fflush` or when 2 KB
  fill, not at each line's end.
- **`VER` says "OODOS 2.7 build 49; ROM BIOS 0.12; the shell 7"** and `$12 4`. Programs built for 2.6.1 run unchanged;
  one that reads `OSV_MINOR` sees 7 and `OSV_PATCH` 0.
- **The whole card is replaced.** Files on it are read and written both ways with 2.6.1's (below).

## The pins

| Pin | 2.6.1 | 2.7 |
|---|---|---|
| `OOFS_PIN` (oofs) | `f92241b` | `f92241b` |
| `OOBASIC_PIN` (oobasic) | `dd611cb` | `0426ba8` (oobasic main) |
| `OOCC_PIN` (oocc) | `a06ad0a2d` | `6a497e263` (oocc main) |
| `OODOS_TEST_API_PIN` (ooe-6502's test API) | 0.12.0 | 0.12.0 |

Each pin is a commit on its repository's main (checked 2026-12-11): `OOBASIC_PIN` and `OOCC_PIN` are those mains
themselves; oofs's main has two commits past `OOFS_PIN`, documents only (`TRADEMARKS.md` and the README's line). The
tests ran on ooe-6502 main `4c32199bf` (the Mac app's pre-release label merged; its test API 0.12.0, as
`OODOS_TEST_API_PIN` asks).

## The gate

At 067df00 (what follows it on this branch is this record alone), 2026-12-11, under the gate lock, on ooe-6502
`4c32199bf`.

- **`tools/check.sh` in full,** once, in a fresh build folder (its own `mktemp`): "check: all passed", every step ok
  (test-map, oo1, build, sys, model, docs, clock, oo2, os-names, os-layout, read816, oo2-tests); test/oo2's 24 suites
  "100% tests passed, 0 tests failed out of 24", none skipped; each seeded suite drew a fresh seed (`OODOS_SEED`
  unset). Log: `release-2.7-check.log`.
- **oobasic's `make test-oo2`,** once, at `OOBASIC_PIN` `0426ba8` (a fresh clone, detached), against this candidate
  (`OODOS_PIN=067df00`), with `OOCC` from `tools/toolchain/oocc.sh` (oocc 6a497e263): "100% tests passed, 0 tests failed out of 17". Log:
  `release-2.7-oobasic.log`.

## The card

`make -C oodos2 card OUT=<dir>` from 067df00, in a fresh folder, copied as `oodos2-2.7.img` (17,237,504 bytes, as
2.6.1's) and compressed by `gzip -9 -k`; `oodos2-2.7.sha256` holds both lines. The gzip unpacks to the image byte for
byte, and `fsck.oofs` (oofs at `OOFS_PIN`) finds the card's `SYSTEM.OOF` clean (927 of 2,048 blocks free; 1,399 in
2.6.1: mostly `BASIC.APP`'s 462 KB). The card isn't byte-reproducible, so these belong to the one image built for
this record:

- the image, `oodos2-2.7.img`: `12b122036d8b556e9046bf3dfbdca949c8f8a21cd9a0a87dcdd4bbf5b2e53b99`;
- the gzip, `oodos2-2.7.img.gz` (538,630 bytes): `d0a8da3f78d0a5ba6cfa72161e730b88820bf71e9f41ede6fa5cbdf163bc33ae`.

The FAT root holds `BOOT.BIN` (41,747 bytes), `OOFS.BIN` (229,266) and `SYSTEM.OOF` (2 MB). `SYSTEM:/` holds `Demos/`
(12 programs), `System/` and `NOTICE.TXT` (388 bytes, as 2.6.1's); `/System/SHELL.816` is 47,726 bytes (47,789 in
2.6.1) and `/System/Commands` holds:

| File | Bytes |
|---|---|
| `BASIC.APP/COMMAND.816` | 350,674 |
| `BASIC.APP/BASIC.HLP` | 104,857 |
| `BASIC.APP/DFLAT.TXT`, `LICENSE.TXT` | 4,326, 2,931 |
| `EDIT.APP/COMMAND.816` | 328,407 (311,438 in 2.6.1) |
| `EDIT.APP/EDIT.HLP`, `COPYING.TXT`, `README.TXT` | 29,954, 17,982, 2,759 |
| `OOBASIC.816` | 96,714 (95,793 in 2.6.1) |
| `LICENSE.TXT`, `LICENSE-FONT.TXT` | 3,360, 20,557 |

`MOUNT` says "SYSTEM: 2048 KB, 927 KB free; 26 files, 5 folders".

## The boot check

Through the test API on kit `oo2/0.12`, with ooe-6502 `4c32199bf`'s emulator, each boot from a copy of the image in
memory (the files never written); for the 200-line run, a copy of the card with `/LONG.BAS` (200 lines) added:

- **The versions:** the banner's first line "OODOS 2.7 build 49", no "beta" in it or in `VER`; `VER` "OODOS 2.7 build
  49; ROM BIOS 0.12; the shell 7" and "Interfaces: $00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14
  1"; `STATUS` "bank 0's pool 57088 bytes free", as 2.6.1's. `TYPE /NOTICE.TXT` gives the owner's copyright line and
  the trademark sentence.
- **EDIT** on `/Demos/LIFE.BAS`: its screen up in 890 ms of the machine's time; a line added at the end, Ctrl+S, and
  the file read back from the card with it (2,286 bytes).
- **Basic, FIB.BAS's tidy question:** `BASIC /Demos/FIB.BAS` (a blank line between 100 and 999); F5 asked "This
  program has blank lines. OOBASIC runs it without them. Tidy the program in the editor too?"; N ran it: 12 terms, to
  "12 : 144", and "Press any key to return to the IDE"; a key, and Basic back with no row of its screen changed,
  `FIB.BAS` on the card byte for byte as before (993 bytes).
- **Basic, a 200-line F5:** `BASIC /LONG.BAS`, F5 to OOBASIC's `DONE` in 2,252 ms of the machine's time; back,
  "Ended"; a second F5, unchanged, 1,580 ms.
- **With 2.6.1's card** (its image's sha256 checked against [release-2.6.1.md](release-2.6.1.md)), each on a copy:
  2.6.1 wrote `/W261.TXT`. 2.7, booted from its own card, wrote `/W27.TXT`; the 2.6.1 copy put in its place, `TYPE`
  said "the card was changed" and the shell mounted `SYSTEM.OOF` again; then 2.7 read 2.6.1's file, added a line to it
  and wrote `/S27.TXT`. 2.6.1, booted from that copy again, read both as 2.7 had written them; the 2.7 card put in its
  place (the same "card was changed"), 2.6.1 read 2.7's file and added a line. 2.7, booted from its card again, read
  both lines. Both cards' image files unchanged after it all (their sha256s checked).

## The real Mac app

oocs `docs/releases.md`, step 6, on the build Mac, 2026-12-11: the OODOSCard UI tests (ooe-6502's
`OOEOO2CardUITests` at `test/mac-ui-oodos-2.7` 4ecc65a, main's tests and check 8, in a scratch copy of
`release/mac-1.3.1` 1a87984, with two scratch cases beside them: the About panel, the window's title and `VER`; and
FIB.BAS's tidy question) on this card's gzip, its sha256 checked, driving each app as people have it, with the Mac's
own pointer and keys: **the Mac app 1.3 as released** (build 202612110355, its DMG's sha256 checked) and **the 1.3.1
release build** (build 202612111936, signed, notarized and stapled, from its DMG). Then the Caps Lock test
(`OOEOO2UITests`, its launch given the same app) in each.

- **1.3.1:** 7 of 8 cases passed in the first run; Basic's (check 1, the OO-2's pointer after F5's return) failed
  once, as it has before (1 in 5 at uat2), and passed in 3 of 3 runs of it alone after. The About panel "Version 1.3.1
  (202612111936)", no "beta"; the window "One Off Emulator — OO-2"; `VER` "OODOS 2.7 build 49; ROM BIOS 0.12; the
  shell 7", `$12 4`. FIB.BAS: F5 asked the tidy question (407 cells), No ran it in OOBASIC, a key back to Basic with
  no cell of the text and no title or menu cell changed. **Caps Lock passed.**
- **1.3:** all 8 cases passed; About "Version 1.3 (202612110355)". **Caps Lock failed** (a program's Caps Lock not put
  back to the Mac's), as expected: the fault 1.3.1 fixes, why 1.3.1 accompanies 2.7.

The tests stopped the app at their end; the scratch checkout and the copies of the DMGs, the apps and the card were
removed from the build Mac afterwards, its own clone left as it was.

The owner's final look: the card at `https://assets.oneoffendeavors.com/oo-2/oodos/candidates/2.7-final/` and the
Mac app 1.3.1 at `https://assets.oneoffendeavors.com/ooe/mac/candidates/1.3.1-final/`, each with its `.sha256`,
fetched back and checked; not in `latest.json`.

## Acceptance

- **The first candidate,** cd6b61c (2026-12-10, build 48, prepared before the owner's acceptance rule): the full check
  and step 6 passed; withdrawn for the text cursor's lag behind typing (from `IN_WAIT`; fixed by `fix/idle-cursor`)
  and a stale `/RO` in oobasic's `ob_console` (fixed at oobasic 94acad2). Card `14610ad4...`.
- **The second candidate,** 971714d (2026-12-11, build 48, card `d2fcd078...`): the owner tried it in the Mac app 1.3
  and found Basic missing EDIT's frame and bottom scroll bar, RUN slow to start and F5 marking the file changed, and
  the Mac's Caps Lock out of step after Basic started. The owner's rule followed: nothing is prepared or closed before
  it is accepted (oocs `docs/releases.md`, step 0).
- **uat2,** from main 51425ba (2026-12-11, `candidates/2.7-uat2/`, with the Mac app 1.3.1's first acceptance build):
  the speed "excellent"; F5 and Save tidied the program in the window silently (FIB.BAS's blank line). Fixed by
  oobasic's `fix/ide-no-silent-tidy` (the tidy question).
- **2.7 beta build 48,** from main e865f25 (2026-12-11, `candidates/2.7-beta-b48/`, gzip `e6277a8f...`, image
  `9528c6dc...`), with the Mac app 1.3.1 beta (build 202612111911): **accepted by the owner, 2026-12-11, "looks
  good".** This release is that card's code with the version made the release's.
