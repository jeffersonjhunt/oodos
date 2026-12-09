# OODOS 2.3.1: programs load faster #

Prepared 2026-12-08 on branch `release/2.3.1`, off main f7fcdfa (build 40), on the owner's word that day, as
[release-2.3.md](release-2.3.md) was. **Not released:** the merge, the tag `oodos-2.3.1` and the upload wait for the
owner's word.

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

To come.

## The card

To come.
