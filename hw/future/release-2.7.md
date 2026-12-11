# OODOS 2.7: Basic 1.0, Undo and Redo, an idle CPU, and the `/` switches removed #

**Prepared, not released.** Prepared 2026-12-10 on branch `release/2.7`, off main 2a9d899, on the owner's word that
day, as [release-2.6.md](release-2.6.md) was for a minor release. Not merged, not tagged, not uploaded; the owner's
try of the candidate (oocs `docs/releases.md`, step 7) and the release wait on the owner's word.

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
licence wording. This branch adds the version and this record, nothing else.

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
- **OOBASIC** (oobasic from dd611cb, 2.6.1's, to 9bd535f): its `/F:n`, `/S:n`, `/C:n` and `/M:n` removed, by the same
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
| `OOBASIC_PIN` (oobasic) | `dd611cb` | `9bd535f` (oobasic main) |
| `OOCC_PIN` (oocc) | `a06ad0a2d` | `a06ad0a2d` |
| `OODOS_TEST_API_PIN` (ooe-6502's test API) | 0.12.0 | 0.12.0 |

Each pin is a commit on its repository's main. (To be completed with what each main has since.)

## The gate

(To be filled in from the candidate's checks.)

## The card

(To be filled in.)

## The real Mac app

(To be filled in: oocs `docs/releases.md`, step 6.)
