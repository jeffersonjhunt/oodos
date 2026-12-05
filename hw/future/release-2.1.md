# OODOS 2.1: Caps Lock, and the USB card's later revisions #

Prepared 2026-12-05 on branch `feat/caps-lock` (the owner, that day: "as recommended, merge the Caps Lock change and
prepare 2.1"). Not merged, not tagged, the card not uploaded: those wait for the owner.

**OODOS 2.1, build 18.** `OS_TITLE` "OODOS 2.1", `OS_MINOR` 1, `OS_BUILD` 18, `OSVF_DEV` clear: the banner's first
line reads "OODOS 2.1 build 18", `OS_VERSION` returns A `$0201`, and `VER` says "OODOS 2.1 build 18; ROM BIOS 0.10;
the shell 3". The build follows 2.0's precedent: the change merged as a development build takes its number (Caps
Lock: 17), and the release is the next one (2.0 was 16 after S12f's 15, [freeze-2.0.md](freeze-2.0.md)).

## What 2.1 adds

- **Caps Lock**, the input group's interface **3** ([caps-lock.md](caps-lock.md)): `IN_CONFIG`'s block grows at its
  end to 14 bytes, `ICB_CAPS` and a reserved byte; `ICW_CAPS` sets Caps Lock, the fill reads it (`ICC_ON`), and
  `ICC_NONE` says the card can't (its revision 2, where `ICW_CAPS` is `E_NODEV`). The open saves it and the close, or
  the owner's end, puts it back, with the rest of the keyboard's settings. A program finds it by the input group's
  version, `>= 3`.
- **The USB card's revisions 2 and later**: OODOS drives the card at revision 2 (`$B2`) or any later one (`$B3` to
  `$BF`), and offers what a revision added from that revision on (Caps Lock from 3). A card's revision keeps its
  registers' meanings and only adds (oo-2's `hw/design.md`, the owner, 2026-12-05), so a later revision that only
  adds needs no new OODOS.

## What 2.1 fixes

**OODOS 2.0 finds no USB keyboard on a revision 3 card.** 2.0 (build 16) drives the USB card at `$B2` alone; on the
OO-2 with the card's revision 3 (`$B3`, oo-2's BIOS 0.10, ooe-6502's kit `oo2/0.10`) it says "no USB card" at boot,
reads keys from COM1 only, and the input group's open is `E_NODEV`. 2.1 drives it.

**2.0 stays right for revision 2 machines**: on a USB card of revision 2 (the kits `oo2/0.1` to `oo2/0.9`), 2.0
and 2.1 behave alike, but for the addition (`ICW_CAPS` is `E_NODEV` there, and the fill gives `ICC_NONE`). Nobody
with a revision 2 card has to move to 2.1.

## The freeze's check (2.0's growth rules)

From `oodos-2.0` to this branch, nothing existing changed meaning:

- os.inc and os.h only grew: `OS_IFACE_IN` 2 to 3; `ICB_CAPS`, `ICW_CAPS`, `ICC_ON`, `ICC_NONE` added; `ICB_SIZE`
  12 to 14 (a named size that may rise), `struct in_config` grown at its end. No number, register, field offset or
  error code moved.
- A 12-byte `IN_CONFIG` block (2.0's length) is read and filled as 2.0 did, 12 bytes; `ICB_LEDS` keeps its meaning
  (what was last set, given back as set). `ICW_CAPS`, a bit 2.0 refused with `E_BADARG`, now has a meaning; in a
  12-byte block it is still `E_BADARG`. `ICB_CAPS` is checked only when `ICW_CAPS` names it, so a 2.0 C source
  rebuilt with the longer struct isn't refused.
- Every other function, block, error code and the `.816` format: untouched. The shell is still version 3; the only
  words that changed are the boot's "no USB card" line, which names the range.
- The tests that held 2.0's behaviour still pass on 2.1 (all suites, kit `oo2/0.10`), and on kit `oo2/0.9` (the
  revision 2 card) too.

## The card

`make -C oodos2 card OUT=build/card-2.1` makes `build/card-2.1/oodos2.img`, sha256
`a02703cfadfca98b30f8e67d6fd31ad85cce2c29dc8c991b3602848fab5fd0d7`. Not uploaded; like 2.0's, it goes to S3 as `oo-2/oodos/2.1/oodos2-2.1.img.gz` with its
`oodos2-2.1.sha256`, on the owner's word.

## Left for the owner

- The merge of `feat/caps-lock` (after oo-2's `feat/usb-caps`, merged, and ooe-6502's `feat/usb-caps`, which brings
  the kit `oo2/0.10`).
- The tag `oodos-2.1` on the merge commit, as 2.0's.
- The card's upload.
- Whether the kernel's other cards' checks take later revisions too (they match one revision today: sound `$A3`, SD
  `$72`, serial `$61`); not changed in 2.1, since it would change what 2.0 does on those cards.
