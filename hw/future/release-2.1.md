# OODOS 2.1: Caps Lock by the USB card's firmware, and every card at its revision or later #

Prepared 2026-12-05, first on branch `feat/caps-lock` (build 18), then reshaped the same day on branch `feat/usb-fw`
(build 19), when the owner withdrew the USB card's revision 3 and decided oo-2's `hw/plans/firmware-versions.md` as
recommended ("as recommended, build the redo"). **Released 2026-12-05** on the owner's word ("as recommended, merge
in order"): merged as oodos main 4435726, tagged `oodos-2.1`, the card uploaded.

**OODOS 2.1, build 19.** `OS_TITLE` "OODOS 2.1", `OS_MINOR` 1, `OS_BUILD` 19, `OSVF_DEV` clear: the banner's first
line reads "OODOS 2.1 build 19", `OS_VERSION` returns A `$0201`, and `VER` says "OODOS 2.1 build 19; ROM BIOS 0.11;
the shell 3". Build 18 (Caps Lock on the card's revision 3, kit `oo2/0.10`) was merged but never tagged or released;
it is withdrawn, and 2.1 is build 19.

## What 2.1 adds

- **Caps Lock**, the input group's interface **3** ([caps-lock.md](caps-lock.md)): `IN_CONFIG`'s block grows at its
  end to 14 bytes, `ICB_CAPS` and a reserved byte; `ICW_CAPS` sets Caps Lock, the fill reads it (`ICC_ON`), and
  `ICC_NONE` says the card can't (where `ICW_CAPS` is `E_NODEV`). The open saves it and the close, or the owner's end,
  puts it back, with the rest of the keyboard's settings. A program finds it by the input group's version, `>= 3`.
  OODOS offers it when the USB card's firmware says it has it: `USB_FWMAJ` not `$FF` and `USB_FWFEAT`'s bit 0,
  `USB_FW_CAPS` (firmware 1.1, oo-2's BIOS 0.11, ooe-6502's kit `oo2/0.11`); Caps Lock is read and set in the card's
  `LOCKS` register (`$08`), never through `KBCFG`.
- **Every card at its revision or later** (oo-2's `hw/design.md`: a board revision only adds): USB `$B2`-`$BF`, sound
  `$A3`-`$AF`, SD `$72`-`$7F`, serial `$61`-`$6F`. A card newer than OODOS knows is still driven as the revision it
  knows.
- **The boot says what is newer than this OODOS,** once, after the banners: a later board revision ("USB card
  revision 4: this OODOS drives revision 2"), firmware features it doesn't know ("USB card firmware 1.2: features $02
  need a later OODOS", by `IO_FWFEAT` on a register card and by `DP_FEATURES` on a protocol card), and a later
  device-protocol version. On the cards this OODOS knows it says nothing.

## What 2.1 fixes

Nothing in 2.0 is wrong on the machines it was released for, and the redo keeps it so: the USB card stays `$B2` with
firmware 1.1, so **OODOS 2.0 drives its keyboard as before**, and Caps Lock lives in `LOCKS`, where 2.0's whole-byte
writes of `KBCFG` can't reach it. On a card without the firmware feature (the kits `oo2/0.1` to `oo2/0.9`, or
firmware 1.0) 2.0 and 2.1 behave alike, but for the addition (`ICW_CAPS` is `E_NODEV`, the fill gives `ICC_NONE`).
Nobody has to move to 2.1.

## The freeze's check (2.0's growth rules)

From `oodos-2.0` to this branch, nothing existing changed meaning:

- os.inc and os.h only grew: `OS_IFACE_IN` 2 to 3; `ICB_CAPS`, `ICW_CAPS`, `ICC_ON`, `ICC_NONE` added; `ICB_SIZE`
  12 to 14 (a named size that may rise), `struct in_config` grown at its end. No number, register, field offset or
  error code moved.
- A 12-byte `IN_CONFIG` block (2.0's length) is read and filled as 2.0 did, 12 bytes; `ICB_LEDS` keeps its meaning
  (what was last set, given back as set). `ICW_CAPS`, a bit 2.0 refused with `E_BADARG`, now has a meaning; in a
  12-byte block it is still `E_BADARG`. `ICB_CAPS` is checked only when `ICW_CAPS` names it, so a 2.0 C source
  rebuilt with the longer struct isn't refused. A program's 2.0-shaped settings leave Caps Lock as it was (a test).
- Every other function, block, error code and the `.816` format: untouched. The shell is still version 3. The boot's
  new lines appear only on a card newer than this OODOS.
- 2.1's suites (test/oo2, all 16) pass on kit `oo2/0.11` and on kit `oo2/0.9` (the unversioned card, where Caps
  Lock is `ICC_NONE` and `E_NODEV`).

## OODOS 2.0 on the new card (kit `oo2/0.11`), once

2.0's own suites (a checkout of `oodos-2.0`, test/oo2) were run once against kit `oo2/0.11` (ooe-6502 `feat/usb-fw`):
12 of 16 pass, among them `oo2_dev` and `oo2_kbd` (the keyboard, the input group, the USB card). The four that fail
(`oo2_monitor`, `oo2_boot`, `oo2_call`, `oo2_shell`) each fail only where the test names the ROM's version, "BIOS
0.8", which the kit's ROM gives as 0.11: the monitor's banner, the boot's "ROM: BIOS" line, a C program's version
line and `VER`'s. No behaviour failed: OODOS 2.0 drives the card with firmware 1.1 as it drove `$B2` before.

## The card

`make -C oodos2 card OUT=<dir>` from the branch's head makes `<dir>/oodos2.img`; the one built for this record has
sha256 `ffa408b945669e21139b498b0ca471a27c320a9466c13ed89dbbd44e06d6f271`. A second build from the same tree gave
different bytes, so the sha256 belongs to that one image, and the image to upload is hashed when it is built.

**Published:** the card built from main 4435726, https://assets.oneoffendeavors.com/oo-2/oodos/2.1/oodos2-2.1.img.gz,
with `oodos2-2.1.sha256` beside it: the image `100935318adabbaf02b866ce83a593a206472af5883aa1ab839fc7a2d4a3850d`, the
gzip `1f42c9c2e34eb2969257885205cbca24b8678a2cf93c7fe774280195570d5099`.

## Done

All merged in order (oo-2 b5e8f56; ooe-6502 78d0d62, then 2b6c14e; oodos 4435726), tagged `oodos-2.1`, the card
uploaded (above), 2026-12-05.
