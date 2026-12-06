# OODOS 2.2: Tab completion in the shell #

Prepared 2026-12-06 on branch `release/2.2`, off main 9971790 (the merge of `feat/tab-complete`, build 20), on the
owner's word that day ("prepare 2.2"), as [s-tab.md](s-tab.md#the-22-release-proposed) proposed and
[release-2.1.md](release-2.1.md) did. **Released 2026-12-06** on the owner's word ("release 2.2: merge, tag and upload"):
merged as oodos main ba43354, tagged `oodos-2.2`, the card uploaded.

**OODOS 2.2, build 21.** `OS_TITLE` "OODOS 2.2", `OS_MINOR` 2, `OS_BUILD` 21, `OSVF_DEV` clear (as it has been since
2.0; a release, 2.1's builds included, has never set it): the banner's first line reads "OODOS 2.2 build 21",
`OS_VERSION` returns A `$0202`, and `VER` says "OODOS 2.2 build 21; ROM BIOS 0.11; the shell 4", with the interfaces
line as 2.1's (`$00 4, $01 1, $02 1, $03 2, $04 1, $10 2, $11 2, $12 3, $13 1, $14 1`). 2.0 and 2.1 each took a build
of their own for the release; 2.2 takes 21, after Tab's 20.

## What 2.2 adds

- **Tab completes the line's last word,** the shell's version **4** ([s-tab.md](s-tab.md)): the first word as a
  command (the built-ins, the volumes' names, and the programs the search would run, without `.816` or `.APP`), a
  later word as a path (the volumes, and the entries of the folder named so far); one match whole, then `/`, a space
  or nothing; several, what they share, and a second Tab lists them; none, BEL. Names matched in any case and filled
  in as stored; a name with a space quoted as the parser reads it back. It works on CP/M volumes too.
- The User's Guide's "Typing a line" says Tab came in OODOS 2.2.

## What 2.2 fixes

Nothing: 2.1 is right on the machines it was released for. The kernel's code is unchanged from 2.1 (only its title,
minor and build); `SHELL.816` and the books are what is new.

## The freeze's check (2.0's growth rules)

From `oodos-2.1` (4435726) to this branch, nothing existing changed meaning
([freeze-2.0.md, the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x)):

- **An addition to the shell,** which raises the shell's version (`SH_VERSION` 3 to 4) and, at its release, OODOS's
  minor (2.1 to 2.2). No group's interface version moves: `OS_VERSION`'s table is 2.1's.
- os.inc and os.h are untouched: no function, number, register, block, field offset or error code; the `.816` format
  and the loader likewise.
- Every key the line editor had keeps its meaning. Tab (`$09`), which the editor dropped like any control character
  before the shell 4, is now a key (s-tab.md's P8): a line pasted on COM1 with tabs in it completes at each one
  instead of losing them. Startup is read from its file, not through the editor, and is unchanged.
- OODOS 2.1's cards and programs are unaffected.

## Who has to move

Nobody. `VER` shows the shell's version, 4, for a user who wants to know Tab is there. These can move
to 2.2's card with changes of their own, when they choose: ooe-6502's Mac app, the site's OO-2 page, and oocc's suites,
which pin 2.1's card by its sha256 ([oocc-programs.md](oocc-programs.md), its answer 3).

## The gate

`tools/check.sh` in full (2026-12-06, under the gate lock) at d81028a, `OOE_6502_BUILD` an ooe-6502 build of its main
(`f8e5ff4`, the test API 0.12.0, the pin) booting kit `oo2/0.11`: every step ok (oo1, build, sys, gwbasic, gwlocale,
model, docs, clock, oo2, os-names, mk816, oo2-tests), test/oo2's 16 suites passed.

## The card

`make -C oodos2 card OUT=<dir>` from the branch makes `<dir>/oodos2.img` (17,237,504 bytes, as 2.1's), copied as
`oodos2-2.2.img` and compressed by `gzip -9 -k` (the name kept in the header, as 2.1's gzip has it); `oodos2-2.2.sha256`
holds both lines, `sha256sum`'s format, as 2.1's. The card isn't byte-reproducible (SYSTEM.OOF holds timestamps), so
the sha256 belongs to the one image built for this record, the one to upload:

- the image, `oodos2-2.2.img`: `8ec37b30a699aceac8bc430d7eaf122d27c7805313d179341e240a60bfc94671`;
- the gzip, `oodos2-2.2.img.gz` (118,016 bytes): `3de91a5466f1a61a31a741e6db248a927e1eaf14762f97ce70a413510c2ff63e`.

**Booted** on kit `oo2/0.11` through the test API (a one-off outside the repo, with `kernel_rig.h`'s `Boot`): the
banner's first line "OODOS 2.2 build 21", SYSTEM.OOF mounted, the prompt; `VER` on COM1 said "OODOS 2.2 build 21;
ROM BIOS 0.11; the shell 4" and the interfaces line as above. The sha256s checked after it.

**Published** 2026-12-06: https://assets.oneoffendeavors.com/oo-2/oodos/2.2/oodos2-2.2.img.gz, with
`oodos2-2.2.sha256` beside it; the tag `oodos-2.2` on the merge.
