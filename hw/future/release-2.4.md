# OODOS 2.4: jobs that wait for FG, and OOBASIC's own files #

Prepared 2026-12-09 on branch `release/2.4`, off main 926ce20 (build 42), on the owner's word that day, as
[release-2.3.1.md](release-2.3.1.md) was. **Not released:** the merge, the tag `oodos-2.4` and the upload wait for the
owner's word.

**OODOS 2.4, build 43.** `OS_TITLE` "OODOS 2.4", `OS_MINOR` 4, `OS_PATCH` 0, `OS_BUILD` 43: the banner's first line reads
"OODOS 2.4 build 43", `OS_VERSION` returns A `$0204` and `OSV_PATCH` 0, and `VER` says "OODOS 2.4 build 43; ROM BIOS
0.12; the shell 5" and `$00 5, $01 3, $02 2, $03 2, $04 3, $10 2, $11 2, $12 3, $13 1, $14 1`.

## What 2.4 brings

- **A job that needs you waits for `FG`** ([sched.md](sched.md), "Jobs that park"). `OOBASIC &`, or any program started
  with `&` that reads a key, uses the mouse or a gamepad, or takes the screen, stops there, using no CPU and leaving the
  screen and keys alone; `JOBS` marks it `(until FG)`, and `FG` brings it up as if it had just been run. A program that
  only prints runs on.
- **OOBASIC writes files 3 to 6 times faster:** it uses OODOS's own file calls, 2 KB at a time
  (`OOBASIC_PIN` `bcb3162`, oobasic main c7f6fd0). It starts in about 0.27 s, linked by oocc's ld65 with 1,041
  relocations where it had 5,817.
- **Fixed in OOBASIC:** `OPEN` for output, `SAVE` and `BSAVE` of an empty folder's name replaced the folder with a file,
  silently. 2.3.1's OOBASIC has the fault. Now they are Path/File access error, and the folder is kept.
- **The C compiler is oocc 1.0.0** (`OOCC_PIN` 9cd17a761); the programs it makes are byte for byte the same.

## The freeze's check

From `oodos-2.3.1` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): `os.inc` and
`os.h` only grow, and every call keeps its number, registers, results and meaning. Each addition has its interface
raised and its entry:

| Addition | Announced by | 2.3.1 | 2.4 |
|---|---|---|---|
| `CON_FG` `$0105`, wait to have the console | `OS_IFACE_CON` | 2 | 3 |
| `PRF_PARK`, a bit of `PROC_START`'s flags reserved before; `PLF_PARKED` in `PROC_LIST` | `OS_IFACE_PROC` | 2 | 3 |

`proc_startb` is a C wrapper added with them. The `.816` format and OOFS's format are untouched, and no error code was
added. `OSV_PATCH` is 0 again, as it is in a release with no patch.

## What a 2.3.1 user or program notices

- **A `&` job that wants the screen or the keys waits for `FG`;** in 2.3.1 it took the screen while the shell kept the
  keyboard. Only what the shell starts with `&` parks: a program that starts another itself (`PROC_START` without
  `PRF_PARK`) gets 2.3.1's behaviour.
- **OOBASIC holds up to 2 KB of a sequential file being written in memory,** until the buffer fills, `CLOSE`, the
  prompt, or an input wait. A power cut or reset while it writes can lose that much.
- OOBASIC has 60,671 bytes free where it had 60,441.
- **The whole card is replaced.**

## The gate

To come.

## The card

To come.
