# OODOS 1.0.1: GW-BASIC's two overflow signs #

Prepared 2026-12-07 on branch `release/1.0.1`, off `v1.0` (9d5ee62), on the owner's word that day ("release oodos
1.0.1"); held since 2026-12-06 with GW-BASIC 1.x's two fixes. **Not yet released:** the owner merges, tags and
uploads.

**OODOS 1.0.1 is OODOS 1.0 with GW-BASIC's two fixes, and nothing else.** OODOS.SYS, OOLDR (`/BOOT.BIN`), the
utilities, OOUI and the books are 1.0's, byte for byte; `GWBASIC.COM` and `GWBASIC.OVL` are the only files on the
card that change. No version report changes (below).

## What 1.0.1 fixes

Both found by GW1b's oracle (`oodos/gwbasic/test/oracle322`, on main): real GW-BASIC 3.22, measured under DOSBox,
signs these overflows where the port didn't, or doesn't where it did. An overflow still prints `Overflow` and goes
on with the largest number; only that number's sign was wrong.

- **A single-precision multiply's late overflow takes the product's sign** (6b7db2d, merged on main as 793b7cf; here
  5c4d9ce). At FMS30's normalising overflow, and an overflow in `$ROUNS` reached from FMS37, the 8086 has the
  product's top byte in BH, which isn't 0, so DOINF signs the infinity; the port left `RBH` cleared and gave +max.
  `-1.5*2^126 * 1.5` now gives `FF FF FF FF` (-max), as 3.22 does, not `FF FF 7F FF`. `res/math2.s`: `RBH` takes
  `T2` at both exits, 4 bytes in the resident core.
- **A double-precision divide's normalising overflow reads BH** (7660ab9, merged on main as a0ed8ca; here 6ff4505).
  At DINCEX DOINF signs the infinity only if BH, the quotient's bits 47-40, isn't 0; the port read bits 31-24
  (`DBUFF+3`) where BH is `DBUFF+5`. `-2^126*(1+2^-35) / .5` now gives +max and `-2^126*(1+2^-20) / .5` -max, as 3.22
  does (the port had them the other way round). `p1/dmath.s`: one operand byte.

With them, the model (`test/mbf.py`) and the tokeniser (`test/basic.py`: CVS, MKS$, CVD, MKD$) as on main, and two
programs, `ovfsign` (FMUL's five cases) and `ovfsignd` (twelve double overflows), whose `.differ` is 3.22's measured
output: GW-BASIC's programs go from 42 to 44. **Free for BASIC 34,773 → 34,769** (the gate's floor 32,768).

Both are fixes by AGENTS.md's freeze: GW-BASIC is a program, the 1.0 freeze's interfaces are OODOS's, and the change
makes the port do what the IBM manual's BASIC (and real 3.22) does. No interface of the freeze's list is touched.

## What 1.0.1 adds

Nothing: no function, operation, flag, field, record or name. oodos.inc, oolib.inc, ooui.inc, system.inc, sys.inc
and the books are untouched.

## The versions

**None changes,** by the freeze's rules on what a version report may say:

- **Function 12** gives CP/M's `$31`, never OODOS's version: unchanged.
- **Function 72** gives OODOS's major and minor (+0, +1) in a 10-byte block. There is no byte for a third number,
  and the block can't grow ("never read or written past its 1.0 length"). The minor can't become 1: a minor is
  raised by an addition, and programs detect additions by it (`>=`), so 1.1 would claim one that isn't there. It
  stays 1, 0. Its +2-3, the BIOS interface, stays 1.0 (no BIOS function added).
- **The banners** (the cold boot's `OODOS 1.0`, OOLDR's `OOLDR 1.0`, PIP's `OODOS PIP 1.0`) print
  `SYS_VERSION_TEXT`, system.inc's major and minor, the version's one source; OODOS.SYS's header (+4) carries the
  same two bytes for OOLDR. 1.0's versioning has no third number to print, so they stay `1.0`, and OODOS.SYS, BOOT.BIN
  and PIP.COM stay 1.0's bytes. (ooe-6502's OODOS 1.0 compatibility suites read `OOLDR 1.0` from a 1.0.1 card
  unchanged.)
- **SYSINFO** prints function 72's: `OODOS 1.0, its BIOS 1.0; OOLIB interface 24`. **OOLIB's `FT_INFO`** stays 24,
  **`UI_IFACE`** 3, **function 77** is the ROM's.
- **GW-BASIC** has no version of its own: its heading is "GW-BASIC for the OO-1" and Microsoft's copyright line.

So 1.0.1 is told from 1.0 by the release (the tag `oodos-1.0.1`, the card's name and sha256s), by the build's
figure for GW-BASIC, 34,769 bytes free for BASIC (1.0: 34,773), and by the card's stamps:
2026-12-07 16:35:42 UTC, the last commit to what goes on the card (1.0's: 2026-12-01 14:12).

**For the owner:** if the banners should say `1.0.1`, that is a new third number in system.inc (`SYS_PATCH`, say),
printed by `SYS_VERSION_TEXT` only; function 72 and the header keep 1.0. It costs OODOS.SYS, BOOT.BIN and PIP.COM
changing with no fix in them, the system's code moving (1.0's version raise moved a GW-BASIC timing figure,
hw/oodos.md "OODOS 1.0"), and ooe-6502's `OOLDR 1.0` checks. Not done.

## What changed since 1.0, and what 1.0.1 takes

`git log oodos-1.0..origin/main` at main 6863c21: 141 commits and 60 merges. The tag `oodos-1.0` is 6502's 836e0a05
(here c49d41c), so it already holds SUNSET13's `KEY OFF`/`KEY ON` (f4da5be, merged as c49d41c, the tag itself): it
is in 1.0, not new.

| Commits | What | Class |
|---|---|---|
| 5a72d60 ... 9d5ee62 (11) | the split from 6502: the commit map, README, AGENTS.md, .gitignore, `oo1/` (the register map, frozen at oo-1 v1.0), the Makefiles pointed at it, the test cards in `test/sd`, the Guides' check cut to the two books, links as URLs, clock_literals, `tools/check.sh` | **build only**, and already `v1.0`: OODOS.SYS byte for byte 6502's (the tag's message); a card built from `v1.0` holds the same 41 files as 1.0's card, byte for byte (checked: only the stamps differ) |
| 6b7db2d (793b7cf) | FMUL's late overflow takes the product's sign | **ships** (a fix) |
| 7660ab9 (a0ed8ca) | DDIV's normalising overflow reads BH | **ships** (a fix) |
| c77879a, afdd5a2, 84807f1, 12f7bf5, bde3d07, 3df8897 (31592fe, GW1) | GW-BASIC's sources assemble as 65816 code under `CPU816`; the 65816 build, `native.py`, `gw816.py`, its size gate and ledger; T1 on the 65816 core; check.sh's step 11; OOLIB's `gxmem.s`, `gxmode.s`, `mu.s` and `physof.s` guarded the same way | **build only** for 1.x (all `.ifdef CPU816`): built from main, `GWBASIC.COM`, `GWBASIC.OVL`, OODOS.SYS, BOOT.BIN, every utility, OOUI.BNK and the examples are this branch's, byte for byte. Doesn't belong in 1.0.1 (2.x work) |
| 6bd63d9, 46603a5 (d1074c5, GW1b) | 3.22's oracle harness under DOSBox (`test/oracle322`), its findings, and a `# why` line in `e_dd.differ`, `e_dd2.differ` | **build only** (test tooling and a test's comment; found the two fixes); not taken |
| 8cea9b6, 4ec6b57, dcff540, 91d0142 (4ffcb2f GW2, 3ee2291 GW3) | `GWBASIC.816` on OODOS 2.x: console mode, files on OOFS and CP/M volumes, ERDEV, its own screen and keyboard | **doesn't belong** (2.x). The shared sources' changes are guarded and leave the 1.x images byte-identical (above), but GW3 adds 7 lines to `oodos/gwbasic/LICENSE` about GWBASIC.816's font, which is the card's `LICENSE.TXT`: a 1.x card built from main would carry them |
| everything else (S0-S12, P1-P5, DS1-DS2, 2.0-2.2, the books' 2.x, `oodos2/`, `oo2/`, `test/oo2/`, `docs/oodos2-*`, `hw/future/`, `tools/` for 2.x) | OODOS 2.x | **doesn't belong** |

Nothing in the list is an addition to a 1.0 interface: the GW1 guards in OOLIB's linked library (a frozen source API)
change nothing for a 65C02 build, and nothing of it is in 1.0.1.

## The base, and why

`v1.0` (9d5ee62): oodos's 1.0 as split, the tree that builds 1.0's card (`oodos-1.0`, c49d41c, is 6502's layout and
doesn't build here). The two fixes were applied to it with `git cherry-pick -n` and committed with their own
messages, which cite the originals (5c4d9ce, 6ff4505); `oodos/gwbasic`'s diff from `v1.0` is exactly main's from
793b7cf^ to a0ed8ca.

- **Not a merge:** the fix branches start from main after OODOS 2.2 (ad352d7), so merging them would bring all of
  2.x with them.
- **Not off main:** main's 1.x images are this branch's byte for byte, but its tree is 2.x's (build 28), and its
  1.x card would differ in `LICENSE.TXT` (GW3's lines). A tag on main would name a 2.x development state as 1.0.1.

Merging `release/1.0.1` into main is clean (`git merge-tree`: only this file is new there, as main has the fixes).

## The deliverables

Built at the branch head from a clean tree (cc65 2.19-1, ca65 V2.18, in make_card.sh's pinned debian:bookworm, under
faketime): `oodos/tools/make_card.sh --out <dir>`. The demo card is the release's card, as at 1.0; the test card
(`oodos.sparse`) is 1.0's byte for byte (b0a4b67c...) and isn't published.

- `oodos-1.0.1-card.img` (33,554,432 bytes): `d3cf1bd7897e3387b954f334a47b338518afaf7411f58f6cf35f0374285b2999`
- `oodos-1.0.1-card.img.gz` (264,102 bytes, `gzip -9 -k`, the name kept):
  `a3157e77aae141316134db06cefd762d9603e221e0512d8f007ca7086f6b6a30`
- `oodos-1.0.1-card.sha256`: both lines, `sha256sum`'s format.
- `demo.sparse` (892,068 bytes, the form ooe-6502's kit holds): `246ca3825ad36f988d8fbf9409d6073d1c743027add56e2d5ef250601f24462d`

The card is reproducible: the stamps are the last commit's to its sources (6ff4505, 2026-12-07 16:35:42 UTC), so the
same commit makes the same image (a rebuild of `v1.0` gave 1.0's files exactly, and the test card byte for byte).
Built from the tag, it is this image; built from a later main, it isn't (stamps, `LICENSE.TXT`).

On A:, the two that change (the rest below are 1.0's):

| File | 1.0 | 1.0.1 |
|---|---|---|
| `GWBASIC.COM` | 14,828, `e3be6060...` | 14,832, `dd70244809f120bcc43564af428433b40635b45295e6cd376ba653e3de5b5fc1` |
| `GWBASIC.OVL` | 74,368, `c2d5c571...` | 74,368, `fb261aed6088c433170b8c3f467894a5a90a9cc81cfb52437ffc9b06b7371c71` |

Unchanged: `OODOS.SYS` (49,664, `93a1abd7...`), `/BOOT.BIN` (4,837, `619919af...`), the 20 utilities, `HELLO.COM`,
`OOUI.BNK`, `UIDEMO.COM`, `README.TXT`, `LICENSE.TXT` and the 13 programs.

## The diff against 1.0

Against 1.0's card as published (`oo-1/catalogs/sd/oodos-1.0-card.img.gz`, `6980622f...`, the same image as
ooe-6502's kit `test/host/sd/demo.sparse`, `be2e9e9d...`), each unpacked (mtools, cpmtools):

- **The FAT volume:** `/BOOT.BIN` and `/OODOS/DRIVES.TXT` the same; every entry's stamp 2026-12-07 16:35 (was
  2026-12-01 14:12).
- **`/OODOS/A.IMG`:** 41 files in user 0, the same names, sizes in records and attributes; 39 byte for byte the
  same; the directory's stamps; and:
  - `GWBASIC.COM`, 4 bytes longer: the two `STA RBH` (`85 03`) of FMUL's fix, and 535 address words after them, each
    raised by 2 (between the two) or 4 (after both). Nothing else.
  - `GWBASIC.OVL`, the same length, 829 bytes in the eight overlays: every one a byte of an address of the resident
    core's past the change, raised by 4, but one in P1, DINCEX's operand, `$3D` to `$3F` (`DBUFF+3` to `DBUFF+5`).
- **`/OODOS/B.IMG`:** empty as before; 6 bytes, its label's stamps.

## The checks

- **The gate**, `tools/check.sh` (v1.0's: steps oo1, build, sys, gwbasic, gwlocale, model, docs, clock) under the
  gate lock at 723dcdc, `OODOS_SEED=1296061327` and `OOE_6502_BUILD` set as the 2.x releases ran it (`v1.0`'s check.sh doesn't
  read them): all passed. The gwbasic step's figures: 34,769 bytes free for BASIC.
- **GW-BASIC 1.x's tests**, `make -C oodos/gwbasic test EMU=<ooe-6502>/components` (main's check.sh step 11, 1.x's
  half; ooe-6502 main 1d769e8's W65C02S core): the math vectors 22,976, 0 mismatched; **44 programs, 0 failed**.
  Must fail: `ovfsign` and `ovfsignd` on 1.0's image fail (`FF FF 7F FF` for `FF FF FF FF`; the double divide's line
  22).
- **`make -C docs check`**: OK (89 function numbers, 140 entries, 0 unwritten; the check's own 101 cases).
- **On the emulator** (a one-off outside the repos: ooe-6502 main 1d769e8, its `test/host/sd/demo.sparse` replaced by
  1.0.1's): OODOS 1.0's three compatibility suites, `test_oodos_e2e` (the demo card at power-on, README, DIR, HELLO,
  B:), `test_oodos_boot` and `test_oodos_card`, pass on it. And the 1.0.1 card, with a program on B:, boots to `A>`
  and runs `GWBASIC B:OVF` from it (read off the video card's text layer): FMUL's case, MKS$'s third byte, `FF`
  (1.0's card: `7F`), the double divide's, MKD$'s seventh, `7F` (1.0's: `FF`), each after `Overflow`; FIB 10946;
  `Ok`.

## Publishing (the owner's)

1. **Tag** `oodos-1.0.1` (annotated) on `release/1.0.1`'s head, the 1.x line (`v1.0` plus the fixes and this record),
   and push it. Not on the merge into main: main's tree is 2.x's, and its card isn't this one.
2. **Merge** `release/1.0.1` into main (no conflicts: it adds this file), then record the release here as
   release-2.2.md does.
3. **Upload** to s3://assets.oneoffendeavors.com, then fetch each back over HTTPS and check its sha256:
   - **The release copy,** a plain path as the 2.x cards have (`oo-2/oodos/2.2/`):
     `oo-1/oodos/1.0.1/oodos-1.0.1-card.img.gz` and `oo-1/oodos/1.0.1/oodos-1.0.1-card.sha256`.
   - **The catalog,** because the site's emulator can use the card (the catalog's rule):
     `oo-1/catalogs/sd/oodos-1.0.1-card.img.gz` with its `oodos-1.0.1-card.img.gz.json` (the Lambda lists a file
     only with it; `"draft": true` first, then false on the owner's word), title "OODOS 1.0.1 card", the 1.0 card's
     description with 1.0.1 and its fixes. Then either the 1.0 card stays listed (while the page still boots 1.0's
     demo card, whose copy it is) or it goes (once the page moves, below). Invalidate the assets CloudFront
     (`/oo-1/catalogs/sd/*`).
4. **The site's OO-1 emulator** (optional; its version.txt says "kit oo-1 v1.0 6fc7fdc, oodos 1.0 (6502 836e0a05)"):
   recommended, so the page's demo card has the fixes. It takes:
   - **ooe-6502:** `test/host/sd/demo.sparse` replaced by 1.0.1's (`246ca382...`), and `oo1/1.0/MANIFEST` amended
     with the owner's word, as it was on 2026-12-01 for `backplane.machine`: the sum, and the card's source line
     naming oodos `oodos-1.0.1` (6ff4505 or the tag's commit). Every other kit file stays (the ROM, `diskdefs`,
     `ooldr.lbl`: BOOT.BIN is 1.0's). `tools/check_kit.py`, the three OODOS suites (they pass on the card, above),
     the web app's e2e (`demo.spec.ts` reads "GW-BASIC for the OO-1" and "Bytes free", no figure), and the text that
     names "OODOS 1.0's demo card" (README.md, apps/web/ui/README.md, `scripts/copy-core.mjs`, the card's size in
     docs/plans/oo2-web.md). The Mac app takes its card from a file, not the kit.
   - **ooe-site:** `scripts/vendor-emulator.sh` reads the card's source from the MANIFEST by the pattern
     `6502 <sha> (tag oodos-X;`, so a line naming oodos's repository needs the pattern widened (or the line kept in
     that shape); then `make emulator` from the ooe-6502 commit, the ROM scan, staging, e2e, rollback drill, prod, as
     every emulator release. The project page's "OODOS 1.0" lines (`002-oo-1.mdx`: the spec row, the Catalog
     paragraph) say 1.0.1 if the page moves.

## Released (2026-12-07) ##

- **Tag:** `oodos-1.0.1` (annotated) on `release/1.0.1`'s head, `89daff7`, pushed to Gitea.
- **Main:** the branch merged for this record; the 1.x card is built from the tag, not from main.
- **The card:** `https://assets.oneoffendeavors.com/oo-1/oodos/1.0.1/oodos-1.0.1-card.img.gz` (264,102 bytes) and
  `oodos-1.0.1-card.sha256` beside it; fetched back over HTTPS, both sums check (the image
  `d3cf1bd7897e3387b954f334a47b338518afaf7411f58f6cf35f0374285b2999`).
- **Not done (each on the owner's word):** the catalog's listing, and the site's OO-1 emulator moved to the 1.0.1 card
  (step 4); the page still boots 1.0's demo card.
