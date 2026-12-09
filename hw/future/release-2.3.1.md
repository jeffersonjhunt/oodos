# OODOS 2.3.1: programs load faster #

Prepared 2026-12-08 on branch `release/2.3.1`, off main f7fcdfa (build 40), on the owner's word that day, as
[release-2.3.md](release-2.3.md) was. **Released 2026-12-08** on the owner's word
("release 2.3.1"): merged as oodos main 03c334a, tagged `oodos-2.3.1`, the card uploaded. The owner accepted `OSV_PATCH`
in a patch release.

**OODOS 2.3.1, build 41.** `OS_TITLE` "OODOS 2.3.1", `OS_MINOR` 3, `OS_PATCH` 1, `OS_BUILD` 41: the banner's first line
reads "OODOS 2.3.1 build 41", and `VER` says "OODOS 2.3.1 build 41; ROM BIOS 0.12; the shell 5" (the ROM's own version
there) and `$00 5, $01 2, $02 2, $03 2, $04 2, $10 2, $11 2, $12 3, $13 1, $14 1`. `OS_VERSION` returns A `$0203`, as
2.3's does, and the patch in its block (`OSV_PATCH`).

## What 2.3.1 fixes

The owner found OOBASIC slow to start. The loader read a program's relocations 256 bytes at a time, and each small read
of a file was slow in itself. The relocations are now read at once, and liboofs (`OOFS_PIN` 60b4ca5) remembers where in
a file it last read. `fix/load-speed`'s measurements:

| What | 2.3 | 2.3.1 |
|---|---|---|
| OOBASIC loaded | 4.84 s | 0.36 s |
| a small C program loaded | 0.74 s | 0.15 s |
| 200 characters read by `<` | 7.67 s | about 0.5 s |
| 100 small reads of a file | 4.49 s | 0.4 s |

So 2.3's known limit on redirected input is gone. Its other two stay.

Also since 2.3: vbcc's build is removed (DS5), which changes nothing on the card. `OOCC_PIN` and `OOBASIC_PIN` are 2.3's.

## The freeze's check

From `oodos-2.3` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x), every call keeps its
number, registers, results and meaning. The `.816` format and OOFS's format on the card are untouched.

- **One addition:** `OS_VERSION`'s reserved byte +7 is `OSV_PATCH`, announced by `OS_IFACE_SYS`, 4 to 5. It was 0 in
  every release before, which says "no patch". In `os.h` the field `reserved` is named `patch`.
- **The rules say an addition comes with OODOS's minor at its release,** and this one comes with a patch, so that it can
  be told. It is the one exception.

## What a 2.3 user or program notices

- Programs load faster, and small reads are faster.
- `VER` and the banner say 2.3.1.
- **A card changed or taken out** is found at the start of each file call, with the same errors as before. `PROC_CWD` in a
  volume's root can now say `E_CHANGED`, as its entry always had; it used to answer without looking.
- A load takes up to 32 KB more memory while it lasts; with less free, it is slower.
- **The whole card is replaced.**

## The gate

Both at 190792d, the candidate, 2026-12-08, in fresh build folders, under the gate lock, on ooe-6502 `f8e5ff4` (the test
API 0.12.0) and kit `oo2/0.11`. What follows 190792d on this branch is this record alone.

- **`tools/check.sh` in full,** once: all passed, test/oo2's 22 suites among them (`OODOS_SEED=3174436986`, 4 min 46 s).
- **oobasic's `make test-oo2`,** once, from its `9538e52`: 16 of 16 (`OODOS_SEED=2383299231`, 3 min 8 s).

## The card

`make -C oodos2 card OUT=<dir>` from 190792d, in a fresh folder, copied as `oodos2-2.3.1.img` (17,237,504 bytes, as
2.3's) and compressed by `gzip -9 -k`; `oodos2-2.3.1.sha256` holds both lines. The card isn't byte-reproducible, so these
belong to the one image built for this record, the one to upload:

- the image, `oodos2-2.3.1.img`: `fff061b92068d63d1c89873077b8b12355dd5221753f782329460d40caaef1ad`;
- the gzip, `oodos2-2.3.1.img.gz` (215,126 bytes): `5a4dfaf8ba748a50fa16ad6d45b9131ee6e7ca0c9e3163ed651746dfdbf9f235`.

**Booted** through the test API on kit `oo2/0.12`, with ooe-6502 `f8e5ff4`'s emulator. The banner's first line "OODOS
2.3.1 build 41"; `VER` as above; `/SYSTEM/SHELL.816 &` listed by `JOBS` and ended by `KILL 3`; `DIR > LIST.TXT` read back
by `TYPE`; **`OOBASIC` up, from Return to "Bytes free", in 375 ms**; `/Demos/FIB` run to its 20th term, and `SYSTEM` back
to the prompt.

**With 2.3's card:** 2.3, booted from a copy of its card, wrote a file. 2.3.1 was booted from its own card and that copy
put in its place: it read the file the same, added a line to it and wrote a second. 2.3, booted from the copy again, read
both as 2.3.1 had. The sha256s checked after it all.

**Published** 2026-12-08, in https://assets.oneoffendeavors.com/oo-2/oodos/2.3.1/: `oodos2-2.3.1.img.gz`,
`oodos2-2.3.1.img` and `oodos2-2.3.1.sha256`, fetched back and checked; the tag `oodos-2.3.1` on the merge.
