# OODOS 2.4: jobs that wait for FG, and OOBASIC's own files #

Prepared 2026-12-09 on branch `release/2.4`, off main 926ce20 (build 42), on the owner's word that day, as
[release-2.3.1.md](release-2.3.1.md) was. **Released 2026-12-09** on the owner's word
("release 2.4"): merged as oodos main 396d6ab, tagged `oodos-2.4`, the card uploaded.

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

Both at 2bb5819, the candidate, 2026-12-09, in fresh build folders, under the gate lock, on ooe-6502 `f8e5ff4` (the test
API 0.12.0) and kit `oo2/0.11`. What follows 2bb5819 on this branch is this record alone.

- **`tools/check.sh` in full,** once: all passed, test/oo2's 22 suites among them (`OODOS_SEED=1104027030`, 4 min 23 s).
- **oobasic's `make test-oo2`,** once, from its main `c7f6fd0`, with `OOCC` from `tools/toolchain/oocc.sh`: 16 of 16
  (`OODOS_SEED=95976972`, 3 min 2 s).

## The card

`make -C oodos2 card OUT=<dir>` from 2bb5819, in a fresh folder, copied as `oodos2-2.4.img` (17,237,504 bytes) and
compressed by `gzip -9 -k`; `oodos2-2.4.sha256` holds both lines. The card isn't byte-reproducible, so these belong to
the one image built for this record, the one to upload:

- the image, `oodos2-2.4.img`: `7ac44033816a31baa1160c5315c9c48ba5de54487ba1b1f17d54469bfd2df1de`;
- the gzip, `oodos2-2.4.img.gz` (207,420 bytes): `ed8b3f458835372631c8e1540aa2b262df21e37fc21768770ad349d212ebd7d3`.

**Booted** through the test API on kit `oo2/0.12`, with ooe-6502 `f8e5ff4`'s emulator. The banner's first line "OODOS
2.4 build 43", and `VER` as above. `/SYSTEM/SHELL.816 &` was listed by `JOBS` and ended by `KILL 3`, and `DIR > LIST.TXT`
was read back by `TYPE`. **`OOBASIC` went from Return to "Bytes free" in 295 ms**, with 60,671 bytes free. In it,
`/Demos/FIB` ran to its 20th term, a line was `SAVE`d and `LOAD`ed back, and with a folder made by `MKDIR`,
`OPEN ... FOR OUTPUT` and `SAVE` of its name were each Path/File access error; `FILES` and then the shell's `DIR` showed
the folder still there. Then `SYSTEM`. `OOBASIC &` showed nothing, and `JOBS` listed it `waiting ... (until FG)`; `FG`
brought it up, and `SYSTEM` ended it.

**With 2.3.1's card:** 2.3.1, booted from a copy of its card, wrote a file. 2.4 was booted from its own card and that copy
put in its place: it read the file the same, added a line to it and wrote a second. 2.3.1, booted from the copy again,
read both as 2.4 had. The sha256s of both cards checked after it all.

**Published** 2026-12-09, in https://assets.oneoffendeavors.com/oo-2/oodos/2.4/: `oodos2-2.4.img.gz`, `oodos2-2.4.img`
and `oodos2-2.4.sha256`, fetched back and checked; the tag `oodos-2.4` on the merge.
