# Caps Lock: the input group's interface 3 (an addition after 2.0)

## Redone (2026-12-05)

**The card is `$B2`, and Caps Lock is its firmware's feature.** The same day this was built, the owner withdrew the
USB card's revision 3: Caps Lock is in the card's controller firmware and nothing on the board changed, so it
shouldn't spend an ID revision ("a firmware feature shouldn't spend an ID revision"); and it had left the released
OODOS 2.0, which takes `$B2` alone, without its keyboard on the new card. oo-2's `hw/plans/firmware-versions.md`
redoes it, decided as recommended (the owner, 2026-12-05: "as recommended, build the redo"):

- the ID byte is the hardware; a register card with firmware reports its version and feature bits under it
  (`+$07C` FWMAJ, `+$07D` FWMIN, `+$07E` FWFEAT; `$FF` none);
- the USB card stays `$B2`; its **firmware 1.1** sets **feature bit 0, `USB_FW_CAPS`**, and Caps Lock is read and
  set through a new register, **LOCKS at `$08`** (bit 0), not `KBCFG`'s bit 6, so older software that writes
  `KBCFG` whole (BIOS 0.9, OODOS 2.0's input group) can't change it; BIOS 0.11, kit `oo2/0.11`.

What OODOS 2.1 does now (build 19, branch `feat/usb-fw`):

- **`kb_usbcaps`** (kbd.s): Z set when the card is one OODOS drives and its `USB_FWMAJ` isn't `$FF` and
  `USB_FWFEAT` has `USB_FW_CAPS`. It replaces input.s's two `cmp #USB_ID_V3`. `kb_usbid` still takes `$B2`-`$BF`.
- **input.s:** Caps Lock read and set through `USB_LOCKS`. The open saves LOCKS when the feature is there and the
  close, or the owner's end, puts it back, so a program's Caps Lock still goes back with the rest; `KBCFG` is saved
  and put back as 2.0 does.
- **The input group's interface stays 3**, its API unchanged (`ICB_CAPS`, `ICW_CAPS`, `ICC_ON`, `ICC_NONE`); only
  which cards offer it moved, from "revision 3 or later" to "a USB firmware with Caps Lock".
- `oo2/` refreshed from oo-2's `feat/usb-fw` (`6b3c438`).

The text below is the record as built on revision 3 (build 18), kept as it was written but for choice 1, which now
reads as decided under the redo.

Built 2026-12-05 on branch `feat/caps-lock` (build 17), released as **OODOS 2.1, build 18** on the same branch
([release-2.1.md](release-2.1.md)), not merged. The owner approved the change that day ("as recommended"); the choices below that the approval didn't spell out are marked **PROPOSED**, each with its
recommendation, for the owner's word.

## Why

[S12a's P13](s12a-devices.md) left Caps Lock unsettable, and [freeze-2.0.md](freeze-2.0.md) deferred it, blocked by
the card: the USB card (revision 2, `$B2`) kept Caps Lock as its own state, on from power-up and toggled by its key,
but never readable, and its light was `LEDS`'s bit 1, software's, dark after /RESET. So the light disagreed with the
state from power-up and no program could know or set it.

oo-2 (branch `feat/usb-caps`, its `hw/plans/usb-caps.md`, the owner's of 2026-12-05) made the card **revision 3,
`$B3`**: the card drives Caps Lock's light from its own state; **`KBCFG`'s bit 6** reads Caps Lock and, written,
sets it; `LEDS` keeps Num Lock and Scroll Lock, its bit 1 ignored. BIOS 0.10 drives `$B3` and writes `KBCFG`
read-modify-write; the kit is `oo2/0.10` (ooe-6502's `feat/usb-caps`). This repository's `oo2/` is refreshed from
oo-2's `8ef90f8` for `USB_KB_CAPS` and `USB_ID_V3`.

## What OODOS does (under the 2.0 freeze's growth rules)

- **The input group's interface version 2 to 3**, `OS_IFACE_IN` in os.inc and os.h; `OS_BUILD` 17. `VER` shows
  `$12 3`. Nothing existing changes: every call keeps its number, registers, block layout and meaning.
- **`IN_CONFIG` grows at its end:** `ICB_CAPS` (offset 12, one byte) and a reserved byte; `ICB_SIZE` 14; `ICW_CAPS`
  `$0010` names it; `ICC_ON` `$01`, `ICC_NONE` `$80`. A 12-byte block (2.0's) is read and filled as before, 12 bytes;
  a 14-byte one also gets `ICB_CAPS`. os.h's `struct in_config` gains `caps` and `reserved`, so the wrapper passes
  14 bytes; os_names.py checks the `ICC_` names too.
- **Open and close:** the open already saves `KBCFG` whole and the close (or the owner's end) puts it back whole; on
  revision 3 that is Caps Lock too, so a program's Caps Lock goes back with the rest. Nothing new was needed there.
- **The card's revisions:** OODOS drives the USB card at revision 2 or any later one, `$B2` to `$BF` (kbd.s's
  `kb_usbid`, for the console's keyboard and the input group alike), and offers Caps Lock from revision 3 on (`>=`):
  a card's revision keeps its registers' meanings and only adds (oo-2's hw/design.md, the owner, 2026-12-05), so a
  revision that only adds needs no new OODOS. (Build 17 took `$B2` and `$B3` alone; 2.1 widened it, the owner,
  2026-12-05.)

## The PROPOSED choices

1. **An unversioned card, or firmware 1.0, stays driven** (the keyboard, the input group, everything as 2.0 does it;
   as first written, "revision 2 stays driven"). *Recommended:* the rule
   "no support for a replaced revision" ended at 1.0 (AGENTS.md: a later revision is supported as an addition), and
   kits `oo2/0.1`-`0.9` and the harnesses that boot them (oocc's among them) keep revision 2's card. Dropping it would
   leave OODOS without a keyboard on them.
2. **On revision 2, `ICW_CAPS` is refused with `E_NODEV`, nothing set; the fill gives `ICC_NONE`.** *Recommended*
   over ignoring it with a flag: the call fails plainly, as `E_NODEV` already means "not this hardware", and a program
   that only reads learns it from `ICC_NONE`. A filled block passed back isn't refused for it (point 3).
3. **`ICW_CAPS` in a block shorter than 14 is `E_BADARG`,** as a short block is; a 2.0 program never sets the bit.
   **`ICB_CAPS` is checked only when `ICW_CAPS` names it** (2.0's rule checks every field, named or not): a C program
   written for 2.0 and rebuilt with the new os.h passes 14 bytes and never set `caps`, and must not be refused for
   it (found by test_oo2_dev's 2.0 case, whose `ik` leaves it unset). *Recommended.*
4. **`ICB_LEDS` keeps its 2.0 meaning exactly:** what was last set, given back as set. On revision 3 its bit 1 still
   goes to `LEDS`, where the card ignores it (the light is Caps Lock's own), and it isn't replaced by the light's
   state in the fill. *Recommended:* a 2.0 program that sets and reads back the lights sees what it saw; Caps Lock's
   state is `ICB_CAPS`'s. (Considered and not recommended: filling bit 1 with the light, which changes what a 2.0
   program reads back.)
5. **A program detects it by the input group's version, `>= 3`,** in `OS_VERSION`'s table; on OODOS 2.0, `ICW_CAPS`
   is `E_BADARG` and a 14-byte block's `ICB_CAPS` is left as the caller wrote it. *Recommended.*
6. **No `IN_STATUS` field:** Caps Lock is a setting, read by `IN_CONFIG` with `ICB_WHICH` 0. *Recommended.*
7. **The reserved byte after `ICB_CAPS`** is written 0 by OODOS and not checked on the way in. *Recommended*, as the
   growth rule's "0 both ways" asks of callers.

## The tests

`test/oo2` boots kit `oo2/0.10`. test_oo2_dev: a program (DEVT's `kc`) sets Caps Lock off: the card's state and light
off, `KBCFG`'s other bits kept; an unshifted key then reads as lower case on the console; read back off; `ICW_CAPS` in
a 12-byte block and `ICB_CAPS` out of range refused with nothing set; the close puts Caps Lock back on, and so does the
program's end without a close; on the kit's machine with the card at revision 2, `ICC_NONE` and `E_NODEV`.
test_oo2_shell's `VER` line shows `$12 3`; the boot's, the monitor's and the call's version lines read 2.1 build 18 and
ROM BIOS 0.10. A later revision (`$B4`, `$BF`) is driven with Caps Lock, `$B2` without, `$B1` and `$C2` not at all:
the ID patched in the kernel's `kb_usbid`, since the emulator's card stops at revision 3.

## Release

**Prepared as OODOS 2.1** (the owner, 2026-12-05: "merge the Caps Lock change and prepare 2.1"):
[release-2.1.md](release-2.1.md). What was proposed here: release it as
**OODOS 2.1** once oo-2's and ooe-6502's branches are merged (the kit `oo2/0.10` on main), with any other additions
then ready: the 2.0 card can't drive a revision 3 card (it looks for `$B2` alone, so on `oo2/0.10` it has no USB
keyboard), so a machine with the new card needs a card built from this branch. Not done here: no tag, no card.
