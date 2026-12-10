# OODOS 2.6: `-` switches, faster writes, room for more programs #

Prepared 2026-12-10 on branch `release/2.6`, off main 1581ed3 (build 45, after 2.5.1), on the owner's word that day,
as [release-2.5.md](release-2.5.md) was. **Status: prepared, not released.** Not merged, not tagged, not uploaded;
`latest.json` still names 2.5.1.

**OODOS 2.6, build 46.** `OS_TITLE` "OODOS 2.6", `OS_MINOR` 6, `OS_PATCH` 0, `OS_BUILD` 46: the banner's first line
reads "OODOS 2.6 build 46", `OS_VERSION` returns A `$0206` and `OSV_PATCH` 0, and `VER` says "OODOS 2.6 build 46; ROM
BIOS 0.12; the shell 6" and `$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 3, $13 1, $14 1`, the same
interfaces as 2.5.1's.

## What 2.6 brings

- **Switches start with `-`** ([freeze-2.0.md, Deprecations](freeze-2.0.md#deprecations)). `MOUNT` takes `-RO`,
  `-U:n`, `-F:format` and `-D`, their letters in either case (the shell 6), and OOBASIC takes `-F:n`, `-S:n`, `-C:n`
  and `-M:n` (`OOBASIC_PIN` at oobasic dd611cb). The `/` forms still work, as their `-` forms do, and are removed in
  2.7. The User's Guide shows the `-` forms (chapters 3 and 5).
- **Files are written faster.** `OOFS.BIN`'s CRC-32 and CRC-32C, which every write of a block and of the intent log
  computes, are hand-written 65C816 (`oodos2/fs/crc.s`), the same values bit for bit as liboofs's C, which oofs keeps as
  the reference (`OOFS_PIN` at oofs f92241b, its `OOFS_CRC_EXTERN`): a `PUT` took 0.134 s of the machine's time, and
  takes 0.086 s.
- **Room for more programs at once.** Bank 0's pool holds each program's stack, direct page and kernel stack. The file
  stack (`OOFS.BIN`'s C's) is 2 KB, from 8 KB, and the shell's stack 1 KB, from 4 KB, each from its measured deepest
  use (843 and 189 bytes) and each still guarded: at the shell's prompt 223 pages are free (57,088 bytes; 187 in 2.5.1),
  room for 12 programs at the default stack beside the shell (10 in 2.5.1). `STATUS` and `OS_STATUS` say it, and the
  Programmer's Guide (chapter 2) says that the pool, not the 64 process IDs, is the limit
  ([sched.md, "The pool for 2.6, as built"](sched.md#the-pool-for-26-as-built-fixkernel-pool-2026-12-10)). P6c's full
  stress, CARDW V and S beside its nine programs, is back in `test_oo2_wait`.
- **D-Flat, and so EDIT** ([dflat.md](dflat.md)):
  - a program that runs another with the console and opens its display again (the BASIC IDE running OOBASIC) shows the
    cursor and the pointer at once, the pointer where it was;
  - a mouse click on a dialog's button (OK, Yes, No) no longer holds the program for ever: D-Flat's wait for the
    buttons to be let go asks the card, not the port's note of them;
  - `DFEDIT`'s File menu has Run ECHO, which runs a program with the console and comes back (a demonstration, tested,
    and not on the release card).
- **`THIRD-PARTY.md`** lists the third-party material in the repository: D-Flat, FreeDOS Edit, the console font and
  GW-BASIC's licence, each with where it came from, its licence and its folder.

`OOCC_PIN` is 2.5's (`a06ad0a2d`).

## The freeze's check

From `oodos-2.5.1` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **the
interfaces only grew.** Compared piece by piece:

- **The system call:** `oodos2/include/os.inc` and `os.h` are byte for byte 2.5.1's. No function, value, block,
  event kind, error code or limit was added or changed, so every group's interface version is 2.5.1's and `VER`'s
  Interfaces line is the same. `OS_VERSION`'s block is the same; A is `$0206` and `OSV_MINOR` 6, as a minor release
  says, and `OSV_PATCH` is 0.
- **The `.816` format:** still version 1. The loader (`oodos2/fs/ld.c`), `tools/read816.py` and chapter 6 are
  unchanged. A program's header may ask for a smaller stack, as it always could; `oodos2/lib`'s Makefile and
  `oocc.sh prog816` gained a way to ask (`STACK`, `-stack`), which the shell uses. A header's stack of 0 is still
  4,096 bytes.
- **OOFS's format:** version 1, untouched. oofs from 60b4ca5 to f92241b adds `OOFS_CRC_EXTERN` (a build may bring its
  own CRCs, to the same values) and builds its tools on macOS; `oofs.h`'s structures and the on-disk layout are as they
  were. 2.6's own CRCs are tested against liboofs's C (`test_oo2_crc`), and cards move both ways with 2.5.1 (below).
- **The shell: one addition, its version 5 to 6.** `MOUNT`'s switches `-RO`, `-U:n`, `-F:format` and `-D`, in either
  case, beside their `/` forms, which keep their meaning (deprecated, below). No other command or switch changed: the
  shell's other commands take no switches. One edge follows from it: a file named `-D` was mounted by
  `MOUNT X: -D` before, and is now given from the card's root, `MOUNT X: /-D`, as the User's Guide says; a file whose
  name starts with `-` otherwise is given as it is.
- **The libraries:** `os.h`'s C wrappers (`oodos2/lib/os.c`, `oscall.s`) are unchanged. D-Flat (MIT, ours, not a
  frozen interface) adds one port call, `dfp_waitmouse`, which `system.h`'s `waitformouse` is under `OODOS2`; every
  call it had keeps its meaning.
- **OOBASIC** (oobasic from bcb3162 to dd611cb): its start-up switches `-F:n`, `-S:n`, `-C:n` and `-M:n` beside the
  `/` forms; nothing else in the program changed (the rest of that range is oobasic's design notes and tests).
- **The kernel's own** (not frozen): the file stack 2 KB (`OS_KSTACK_PAGES` 8), `OOFS.BIN`'s CRCs, the version.

**Additions, all of them:** the shell 6, with `MOUNT`'s four `-` switches; OOBASIC's four `-` switches; D-Flat's
`dfp_waitmouse`; the build's `-stack`. Nothing was removed and no existing meaning changed but the `-D` file name
above.

## The deprecation schedule

On OODOS `-` starts a switch and `/` always starts a path (the owner, 2026-12-10;
[freeze-2.0.md, Deprecations](freeze-2.0.md#deprecations)):

| Release | What changes |
|---|---|
| 2.5 | EDIT, new, takes `-` only; `MOUNT`'s and OOBASIC's `/` switches marked deprecated in the books. |
| **2.6** (this one) | **The `-` forms beside the `/` ones:** `MOUNT` `-RO`, `-U:n`, `-F:format`, `-D` (the shell 6); OOBASIC `-F:n`, `-S:n`, `-C:n`, `-M:n`. The `/` forms work as before. |
| 2.7 | The `/` forms removed: a breaking change the owner chose, with this notice. |

A Startup or script that mounts with `/RO` or `/U:n`, or starts OOBASIC with `/F:n`, should change to the `-` form now.

## What a 2.5.1 user or program notices

- **`MOUNT` and `OOBASIC` take `-` switches;** the `/` ones still work in 2.6, and stop in 2.7. `MOUNT`'s usage and its
  message for a switch it doesn't know name the `-` forms.
- **Writing files is faster,** about a third less time a `PUT`.
- **More programs fit at once:** 12 at the default stack beside the shell, where 10 did. `STATUS` shows more of the pool
  free.
- **In EDIT,** a click on a dialog's button acts at once, and nothing is left waiting.
- **`VER` says "the shell 6".** Programs built for 2.5.1 run unchanged; one that reads `OSV_MINOR` sees 6 and
  `OSV_PATCH` 0.
- **The whole card is replaced.**

## The pins

| Pin | 2.5.1 | 2.6 |
|---|---|---|
| `OOFS_PIN` (oofs) | `60b4ca5` | `f92241b` (oofs main) |
| `OOBASIC_PIN` (oobasic) | `bcb3162` | `dd611cb` (oobasic main) |
| `OOCC_PIN` (oocc) | `a06ad0a2d` | `a06ad0a2d` |
| `OODOS_TEST_API_PIN` (ooe-6502's test API) | 0.12.0 | 0.12.0 |

## The gate

_To come: the full check and oobasic's tests at its pin, at the candidate._

## The card

_To come._
