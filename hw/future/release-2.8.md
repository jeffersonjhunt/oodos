# OODOS 2.8: the shell's line editing, commands as programs, ZIP, HELP as text, Compare in EDIT, and Basic 2.0 #

**Released and published, 2026-12-13, on the owner's word.** The owner accepted 2.8 beta build 55 and the merges
after it (main 723cde4) on 2026-12-12 and asked for the release to be prepared ("prepare the 2.8 release"). Prepared
on branch `release/2.8`, off main 723cde4, as oocs `docs/releases.md` step 1 says: "beta" dropped, `OSVF_DEV` cleared,
the next build.

- **Tagged** `oodos-2.8` at the branch's head `813e7b1`, whose tree is the card's (with this record). Merged into
  `main` as `899ec48`.
- **On the assets site:** `oo-2/oodos/2.8/` (`oodos2-2.8.img`, `.img.gz`, `.sha256`), fetched back and checked: the
  `.img.gz` `1c20e5a68b15a78224fb169198c506089fca2a6cf534277508d02a911f0633af`, the `.img`
  `44ca905cfc045ed295f979ad5950c6f670f61b5e7d2068d302a9a3fdca38c562`.
- **The latest pointer:** `latest.json` names 2.8, with `oodos-v2-latest.img.gz` the 2.8 card; the pointer put up
  last, both paths invalidated on the assets site's CDN, then fetched back and checked.
- **The Mac app 1.4 accompanies it,** released with it (`ooe/mac/1.4/`; ooe-6502 `release/mac-1.4`), its built-in
  card 2.8: the Command and Option arrows for the shell's line editing, and their choice in Settings, are 1.4's.
- **The website** has 2.8 in production, 2026-12-13, on the owner's word: the OO-2 page and its emulator on the
  2.8 card, the Mac page on 1.4, and the OOCS page; checked on staging first, then smoke-tested in production.
- **After the release,** `main` moved to 2.9 beta, build 57 (oocs `docs/releases.md` step 0).

**OODOS 2.8, build 56.** `OS_TITLE` "OODOS 2.8", `OS_MINOR` 8, `OS_PATCH` 0 (2.8.0), `OS_DEV` 0, `OS_BUILD` 56 (the
next after the accepted beta's 55): the banner's first line reads "OODOS 2.8 build 56", `OS_VERSION` returns A
`$0208`, `OSV_PATCH` 0 and `OSV_FLAGS` 0 (`OSVF_DEV` clear), and `VER` says "OODOS 2.8 build 56; ROM BIOS 0.12; the
shell 11" and `$00 5, $01 4, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14 1`: the console group's interface
4, where 2.7's was 3.

## The base: main as it was accepted

2.8 is a minor release of main as the owner accepted it. Since `oodos-2.7` (tagged at its release branch's head
209dffc, merged into main as c6edbf6), main has gained, by its first-parent merges:

- `chore/2.8-beta` (457ac2e): 2.7 recorded as released, and main at 2.8 beta build 50.
- `feat/console-terminus` (f7ee2c5): OO Term 8x16, a modified Terminus Font 4.48 under the SIL OFL, the console's
  font; IBM VGA 8x16 kept as `CONSOLE_FONT=ibmvga`; both on the card in `/System/Fonts` as PSF2 (`tools/oo2font.py`).
- `chore/gate-origin-main` (0861b88): the gate's changed mode compares with origin's main (tools only).
- `feat/shell-keys` (8233a8f): the shell 8: line editing, a history of 10, `CLS`, `CLEAR`, Ctrl+L and Esc, the USB
  keyboard's arrows on the OO-2's screen; `CON_CLEAR` and `CON_MODE`, the console group's interface 4
  ([shell-programs.md](shell-programs.md), milestone 1).
- `chore/oobasic-pin-2223aff` (af65078): `OOBASIC_PIN` at Basic 2.0's first milestone (several windows) and
  OOBASIC drawing with the console's font; the card drops `LICENSE-FONT.TXT`.
- `chore/os-build-51` (4bdd254), `chore/os-build-52` (c6a2ea5), `chore/beta-b53` (6065e7c), `chore/beta-b54`
  (fb7d0b9), `chore/beta-b55` (5f23403): the beta's cards for the owner's tries, builds 51 to 55, with the
  `OOBASIC_PIN`s of Basic 2.0's milestones (d909a41, a68c4ad, 3ea98ae).
- `feat/dflat-arrange` (5a3731e): D-Flat's Tile side by side, Tile stacked and Cascade, Shift+F4
  ([dflat-compare.md](dflat-compare.md), milestone A).
- `feat/shell-programs-2` (3112ef8): the shell 9: `DIR`, `COPY`, `DELETE`, `MOVE` (`RENAME`) and `MKDIR` as programs
  in `/System/Commands`, with patterns, whole folders and `DIR`'s switches (milestone 2).
- `feat/commands-first` (a3acf1b): those programs looked for in `SYSTEM:/System/Commands` first.
- `chore/oobasic-pin-cba9da4` (578c334): Basic 2.0's Options.
- `docs/help-system` (a38424b) and `feat/help-text` (b131835): the help's design, and its milestone 1: one `.HLP`
  format with its extension block (version 1), `OODOS.HLP` made from the User's Guide, `HELP` as a program, in text
  with the pager ([help-system.md](help-system.md)).
- `feat/dflat-compare` (59c8fa1): Compare in D-Flat, for EDIT (milestone B).
- `fix/edit-load-64k` (6de607e): EDIT loads every file it accepts, up to 64,000 bytes, whole, and refuses with a
  message what it can't hold (2.7 cut a file of 61,441 to 64,000 bytes to 61,440, saying nothing); D-Flat lowers only
  characters, not key codes.
- `feat/dflat-merge` (ff0a75f): Compare's Copy to the right and to the left (milestone C).
- `feat/cmds-rest` (a0ec6c7): the shell 10: `DATE`, `TIME`, `MOUNT`, `TYPE`, `INFO`, `SETTYPE` and `KILL` as
  programs, `TYPE` and `INFO` with patterns, and `TREE` (milestone 3).
- `feat/dflat-compare-key` (2669d16): D-Flat's compare by a program's line number, for Basic's Compare (milestone D);
  EDIT unchanged.
- `fix/edit-more-windows-letter` (70485e8): EDIT's More Windows by O, as Compare takes M.
- `feat/zip` (7a9d24c): the shell 11: `ZIP` and `UNZIP`, our own DEFLATE (MIT, its hot loops in 65C816 assembly),
  the OO extra field (`$4F4F`) for type, creator and flags, UTF-8 names, unsafe paths refused (milestone 4).
- `docs/basic-2.0` (723cde4): `OOBASIC_PIN` at a354876, Basic 2.0, and the User's Guide's chapter 7 for it.

and documents: `docs/dflat-compare` (e657cf5), `docs/shell-programs` (d69b08b), `docs/font-manager` (23b7628, 2.9's
font manager) and `docs/command-output` (9e7b695, 2.9's `VER`, `INFO` and `STATUS` layout). oobasic, from 2.7's pin
0426ba8 to a354876, by its first-parent merges: `feat/ide-windows` (a5fc954), `feat/console-font` (2223aff),
`feat/ide-options` (cba9da4), `feat/ide-shell` (d909a41), `feat/ide-utilities` (a68c4ad), `feat/ide-compare`
(3ea98ae) and `feat/basic-2.0` (a354876).

This branch adds the version (b86b074) and this record.

## What 2.8 brings

- **The shell's line is edited in place** (User's Guide, chapter 1, "Typing a line"): Left and Right, Home and End,
  Ctrl+Left and Ctrl+Right a word, Delete, Insert to type over; Up and Down (or ^P and ^N) through the last 10 lines,
  Page Up and Page Down to the oldest and newest; Esc takes back the line; on the OO-2's own keyboard and from a
  terminal on COM1 alike. In the Mac app, ⌘ with the arrows gives Home, End, Page Up and Page Down, ⌥ with Left and
  Right a word.
- **`CLS`** (and `CLEAR`, and Ctrl+L at the prompt) clears the screen.
- **Most commands are programs** in `SYSTEM:/System/Commands`: `COPY`, `DATE`, `DELETE`, `DIR`, `HELP`, `INFO`,
  `KILL`, `MKDIR`, `MOUNT`, `MOVE` (and `RENAME`), `SETTYPE`, `TIME`, `TREE` and `TYPE`. They can run in the
  background with `&`, and Break ends one of them, not the shell. They do more:
  - **patterns:** `*` and `?` in the last name for `COPY`, `DELETE`, `DIR`, `INFO`, `MOVE` and `TYPE`;
  - **whole folders:** `COPY` and `MOVE` take a folder with everything in it, `DELETE` asks before a folder with
    anything in it (`-Y` doesn't ask); `COPY` keeps a file's flags, dates, Finder information and attribute stream;
  - **`MOVE`** (new; `RENAME` is its second name) moves across volumes and into a folder;
  - **`DIR`'s switches:** `-W` wide, `-O:N|S|D|T` the order, `-D` folders only, `-S` below too, `-P` a page at a time;
  - **`TREE`** (new) draws the folders below a folder, `-F` with their files.
- **`ZIP` and `UNZIP`** (new): archives of files and folders that a Mac or a PC opens, and theirs opened here (a Mac's
  `__MACOSX` left out); a bundle zipped and unzipped is a bundle again; type, creator and flags kept in an extra
  field of our own; names in UTF-8; `/`, `SYSTEM:` and `..` paths refused. `-0` stores without compressing.
- **`HELP` is a program, in text with a pager:** `HELP` alone gives the system book's contents and the books found;
  `HELP word` the page for a command, a topic, a Basic keyword or a book; `HELP book/word` one book's page. The
  system's book, `/System/Help/OODOS.HLP`, is made from the User's Guide's chapters 1-4 when the card is made, so the
  two never differ. It stops at each screenful; it no longer runs off the screen.
- **EDIT arranges and compares windows** (User's Guide, chapter 6): Window, Tile side by side (Shift+F4), Tile stacked
  and Cascade; **Compare** two windows or a window and a file, the differences coloured and marked, Alt+Down and
  Alt+Up between them, matched again after each edit; **Copy to the right** (Alt+Shift+Right) and **to the left**
  (Alt+Shift+Left), each one Undo step in the window that receives it, to merge two versions. More Windows is now O.
- **EDIT opens a file of up to 64,000 bytes whole,** and refuses with a message what it can't hold; 2.7 cut a file
  of 61,441 to 64,000 bytes to 61,440, saying nothing, and saved it so.
- **Basic 2.0** (User's Guide, chapter 7): several programs open at once, F5 running the active window's in its own
  folder, each window with its own F8, Undo, changed mark and tidy answer; **Options** (Display, Tabs, saved to
  `OPTIONS.TXT`); **File, OODOS shell** (and a question for each open file changed outside Basic meanwhile);
  **Utilities**, the ASCII table (inserts `CHR$(n)`), Edit's Upcase (code only) and Statistics; the Window menu's
  Tile, Cascade and **Compare** by line number or by text, with Copy to the right and left; the Help menu's Using help
  and The IDE. Its title and About say Basic 2.0.
- **OO Term 8x16 is the console's font,** in OODOS, EDIT, Basic and OOBASIC (which carries no font of its own now):
  from Terminus Font, under the SIL Open Font License; IBM VGA 8x16 stays a build's choice. Both are on the card in
  `/System/Fonts`, for the font manager to come.
- **For programs: `CON_CLEAR` (`$0106`) and `CON_MODE` (`$0107`),** the console group's interface 4: clear the screen
  (and a terminal on COM1); ask for the USB keyboard's editing keys as a terminal's sequences (`CNM_KEYS`).
  Programmer's Guide, chapters 1, 3 and 4 (`con_clear`, `con_mode`).

## The freeze's check

From `oodos-2.7` to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **the interfaces
grew by two functions and by the shell's additions; nothing was removed and no meaning changed.** Piece by piece:

- **The system call:** `os.inc` and `os.h` add `CON_CLEAR` (`$0106`) and `CON_MODE` (`$0107`), the console group's
  next numbers, and `CNM_KEYS` (`$0001`), and raise `OS_IFACE_CON` from 3 to 4; `os.h` adds `con_clear` and
  `con_mode`, `oodos2/lib` their wrappers. Their entries: the Programmer's Guide's chapter 3 (`os-0106`, `os-0107`),
  chapter 4's wrappers, chapter 1's table (interface 4) and `docs/index/functions2.json`. `CON_IN` is unchanged for a
  process that doesn't ask for the mode: a child program still gets `$0B` for the up arrow. No other function,
  value, block, event kind, error code or limit was added or changed; every other group's interface version is 2.7's.
- **`OS_VERSION`:** its block is the same; A is `$0208`, `OSV_MINOR` 8, `OSV_PATCH` 0, `OSV_FLAGS` 0 in the release.
- **The version reports:** the banner's first line and `VER` keep their form, "OODOS 2.8 build 56". `VER`'s new
  layout ([command-output.md](command-output.md)), approved by the owner on 2026-12-12 and written in
  [freeze-2.0.md](freeze-2.0.md) as a change for 2.9, isn't in 2.8.
- **The shell: its version 7 to 11, additions only.** The commands that moved into programs keep their names, forms,
  switches and output (the shell's suite runs against them; its changed expectations are `VER`'s shell number,
  `DELETE` of a folder with anything in it asking where it said "the folder isn't empty", `HELP`'s output, and `HELP
  PATTERNS`'s first line); what each adds is an addition: `CLS` and `CLEAR`, Ctrl+L, Esc and the editing keys on the
  line, the history from 8 lines to 10 (a limit that rises), patterns, folders, `DIR`'s `-W`, `-O`, `-D`, `-S` and
  `-P`, `DELETE`'s `-Y`, `MOVE`, `TREE`, `ZIP`, `UNZIP`, and `HELP word`, `HELP book/word` and `-T`. `RENAME` stays,
  as `MOVE`'s second name; nothing is deprecated. The search path, Startup's format and Break are as they were; a
  name in the table of commands that are programs is looked for in `/System/Commands` first, so it is the system's
  command whatever the current folder holds, as when it was built in.
- **The card:** `/System/Commands` holds the commands' programs, `/System/Help` and `/System/Fonts` are new; the
  freeze names `/System/Commands`, not its contents. `LICENSE-FONT.TXT` is gone from `/System/Commands` with
  OOBASIC's font.
- **The `.HLP` format** (help-system milestone 1): the owner decided (2026-12-12, [help-system.md](help-system.md),
  question 10) that it is frozen, with its extension block at version 1, in the release that ships milestone 1: this
  one. Its layout is written in `oodos2/dflat/mkhelp.py` and help-system.md; it isn't yet in the Programmer's Guide or
  freeze-2.0.md's list of what is covered. **For the owner:** add it there before or with the release, or record
  that the freeze starts with the book entry.
- **The ZIP extra field `$4F4F`** (version 1: the type, the creator and the flags) is `ZIP`'s and `UNZIP`'s, not a
  frozen interface; the ID isn't registered with PKWARE (the owner's to decide).
- **OOBASIC** (oobasic 0426ba8 to a354876): no switch or statement changed; it draws with OODOS's console font and
  carries none. The IDE is Basic 2.0.
- **The `.816` format:** version 1, unchanged. **OOFS's format:** version 1, untouched (the same `OOFS_PIN`).
- **`os.h`'s C wrappers** (a source API): `con_clear` and `con_mode` added, nothing else. `os.lib` is now a function
  an object (`oodos2/lib/split.awk`), so a program links only the wrappers it calls; the API is the same.
- **D-Flat** (ours, MIT, not a frozen interface): arranging windows, Compare and its copying, the keyed compare, the
  load fix, `tolower` only of characters.
- **The kernel's own** (not frozen): `CON_CLEAR`, `CON_MODE`, the key tracking for the editing keys, the console font,
  the version.

**Additions:** `CON_CLEAR`, `CON_MODE`, `CNM_KEYS`, `con_clear` and `con_mode`, the console group's interface 4, each
with its book entries; the shell's commands, keys and switches above (the shell 11), each in the User's Guide's
chapters 1-3; the `.HLP` format's extension block. **Removals:** none. No meaning changed.

## What a 2.7 user or program notices

- **The prompt's line can be edited** with the arrows, Home, End, Delete and Insert; Up and Down go through the last
  10 lines, not 8. On the OO-2's own keyboard, Down no longer runs the line and Right no longer erases. **Esc** takes
  back the line, **Ctrl+L** and **`CLS`** clear the screen.
- **The commands that are programs start a little slower:** about 100-190 ms more each than the built-in was (`DIR`
  about 180 ms, `COPY` of a small file about 730 ms; [shell-programs.md](shell-programs.md)); a Startup's `MOUNT`
  lines the same. Each takes memory while it runs, so a program short of memory that runs one by `PROC_RUN` could
  fail where the built-in didn't. They need `SYSTEM:` mounted (without it, `DIR: no such command or program (SYSTEM:
  isn't mounted)`, until the shell mounts it again by itself). They can run with `&`, and Break ends one of them, not
  the shell. **With an older card in the slot** (2.7's put in a running 2.8, its `SYSTEM.OOF` mounted again as
  `SYSTEM:`), they are that card's `/System/Commands`', which hasn't them: `TYPE: no such command or program`; the
  built-ins and that card's own programs still run (the boot check, below).
- **`DELETE` of a folder with anything in it asks** (Y deletes it all); with its input from a file and no `-Y`, it
  refuses and says how `-Y` does it. **`COPY` keeps** a file's flags, dates, Finder information and attribute
  stream, not only its type and creator. **`RENAME` moves** to another volume and into a folder `to` names, where it
  said "an argument is out of range" or "the name is taken".
- **`HELP` shows the help book's contents,** a screenful at a time, not the list of commands; `HELP DIR` shows `DIR`'s
  page.
- **The screen's letters are OO Term's,** not IBM VGA's; a name's `é` (Latin-1) shows as code page 437's glyph for
  that byte, as before.
- **EDIT's More Windows is O** (M is Compare's). EDIT opens a file of 61,441 to 64,000 bytes whole, where 2.7 cut it.
- **Basic 2.0** holds several programs; F5 runs the program in the window you are in, in its own folder.
- **The `/` switches** were removed in 2.7 already; nothing more is removed.
- **`VER` says "OODOS 2.8 build 56; ROM BIOS 0.12; the shell 11"** and `$01 4`. Programs built for 2.7 run unchanged;
  one that reads `OSV_MINOR` sees 8 and `OSV_PATCH` 0.
- **The whole card is replaced.** Files on it are read and written both ways with 2.7's (below).

## The pins

| Pin | 2.7 | 2.8 |
|---|---|---|
| `OOFS_PIN` (oofs) | `f92241b` | `f92241b` |
| `OOBASIC_PIN` (oobasic) | `0426ba8` | `a354876` (oobasic main) |
| `OOCC_PIN` (oocc) | `6a497e263` | `6a497e263` |
| `OODOS_TEST_API_PIN` (ooe-6502's test API) | 0.12.0 | 0.12.0 |

Each pin is a commit on its repository's main (checked 2026-12-12): `OOBASIC_PIN` is oobasic's main itself; oofs's
main has two commits past `OOFS_PIN`, documents only (`TRADEMARKS.md`), and oocc's two, its gate's tooling only
(`ci/check.sh changed`); nothing a card or a test builds changes. The tests ran on ooe-6502 `7fe583e4e`'s test API
(0.12.0, as `OODOS_TEST_API_PIN` asks), the build the 2.8 beta's gates used.

## The gate

At b86b074 (what follows it on this branch is this record alone), 2026-12-12, under the gate lock, on ooe-6502
`7fe583e4e`'s test API.

- **`tools/check.sh` in full,** once, in a fresh build folder (its own `mktemp`): "check: all passed", every step ok
  (test-map, oo1, build, sys, model, docs, clock, oo2, os-names, os-layout, read816, fonts, help, oo2-tests); test/oo2's
  25 suites "100% tests passed, 0 tests failed out of 25", none skipped; `OODOS_SEED` unset, so each seeded suite drew
  a fresh seed. Log: `release-2.8-full.log`.
- **oobasic's `make test-oo2`,** once, at `OOBASIC_PIN` `a354876` (a fresh clone, detached), against this candidate
  (`OODOS_PIN=b86b074`), oocc 6a497e263 from `tools/toolchain/oocc.sh`: "100% tests passed, 0 tests failed out of 17".
  Log: `release-2.8-oobasic.log`.

## The card

`make -C oodos2 card OUT=<dir>` from b86b074 (a `git archive` of it, in a fresh folder; OOBASIC by `git archive` at
`OOBASIC_PIN`), copied as `oodos2-2.8.img` (17,237,504 bytes, as 2.7's) and compressed by `gzip -9 -n -k`;
`oodos2-2.8.sha256` holds both lines. The gzip unpacks to the image byte for byte, and `fsck.oofs` (oofs at
`OOFS_PIN`) finds the card's `SYSTEM.OOF` clean (490 of 2,048 blocks free; 927 in 2.7). The card isn't
byte-reproducible, so these belong to the one image built for this record:

- the image, `oodos2-2.8.img`: `44ca905cfc045ed295f979ad5950c6f670f61b5e7d2068d302a9a3fdca38c562`;
- the gzip, `oodos2-2.8.img.gz` (695,090 bytes): `1c20e5a68b15a78224fb169198c506089fca2a6cf534277508d02a911f0633af`.

`SYSTEM:/System/Commands` holds `BASIC.APP` (`COMMAND.816` 422,499 bytes, `BASIC.HLP` 134,607), `EDIT.APP`
(`COMMAND.816` 369,376, `EDIT.HLP` 42,093), `OOBASIC.816` (93,019), the commands' programs (`COPY`, `DATE`, `DELETE`,
`DIR`, `HELP`, `INFO`, `KILL`, `MKDIR`, `MOUNT`, `MOVE`, `RENAME`, `SETTYPE`, `TIME`, `TREE`, `TYPE`, `UNZIP` and
`ZIP`, 4,725 to 33,092 bytes each) and `LICENSE.TXT`; `/System/Fonts` OO Term's and VGA's `8x16.PSF` with their
licences, `/System/Help` `OODOS.HLP`. `MOUNT` says "SYSTEM: 2048 KB, 490 KB free; 49 files, 9 folders".

## The boot check

Through the test API on kit `oo2/0.12`, with ooe-6502 `7fe583e4e`'s emulator, each boot from a copy of the image in
memory (the files never written), typed on COM1 and, for full-screen programs, the USB keyboard (a scratch program,
not kept):

- **The versions:** the banner's first line "OODOS 2.8 build 56", no "beta" in it or in `VER`; `VER` "OODOS 2.8 build
  56; ROM BIOS 0.12; the shell 11" and "Interfaces: $00 5, $01 4, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14
  1"; `STATUS` "bank 0's pool 57088 bytes free", as 2.7's. `TYPE /NOTICE.TXT` gives the trademark sentence.
- **The shell:** `ECHO wrld`, Left three times (`ESC [ D`), `o`, Return: "world"; Up twice and Return ran that line
  again; `CLS` sent `ESC [ H ESC [ 2 J` to COM1; `DIR /Demos/*.BAS`, `TREE /System -F`, `HELP VER` (its page);
  `COPY /Demos/*.BAS` into a folder, `MOVE` of the folder, `DELETE` of it asked "Delete 12 files in /D2? (Y/N)", Y
  deleted it.
- **`ZIP` and `UNZIP`:** `ZIP /T.ZIP /Demos -Y`: "12 files, 14294 bytes, zipped into /T.ZIP (9505 bytes)"; `UNZIP
  /T.ZIP /U -Y`: "12 files, 14294 bytes unzipped", `FIB.BAS` as it was.
- **EDIT** on `/Demos/FIB.BAS`, title "Edit 1.0"; Alt+W: the Window menu with Tile side by side, Tile stacked,
  Cascade and Compare; Alt+X back to the prompt. **Basic:** title "Basic 2.0", its menus File, Edit, Search, Run,
  Utilities, Options, Window and Help; Alt+X back.
- **With 2.7's card** (fetched from the assets site, its sha256s checked against [release-2.7.md](release-2.7.md)),
  each on a copy: 2.7 wrote `/W27.TXT`; 2.8, booted from its own card, wrote `/W28.TXT`; 2.7's copy put in its place,
  the shell mounted `SYSTEM.OOF` again. **There `TYPE` said "no such command or program": 2.7's card has no
  `/System/Commands/TYPE.816`,** so in a running 2.8 with an older card in the slot only the built-ins and that card's
  programs are there (as the User's Guide says: the commands that are programs need `SYSTEM:`, and it is that card's).
  So 2.8 read 2.7's file and wrote `/S28.TXT` (its line and one more) by the OOBASIC on 2.7's card, through 2.8's
  kernel and `OOFS.BIN`. 2.7, booted from that copy again, read both as 2.8 had written them; 2.8's card put in its
  place, 2.7 read 2.8's file (its `TYPE` a built-in) and added a line. 2.8, booted from its card again, read both
  lines. Both cards' image files unchanged after it all (their sha256s checked).

## The real Mac app

oocs `docs/releases.md`, step 6, on the build Mac, 2026-12-12: the OODOSCard UI tests (ooe-6502's
`OOEOO2CardUITests` at `release/mac-1.4` 61e3b75, checks 1-11, with one scratch case beside them: the About panel,
`VER` and a ZIP of `/Demos`) on this card's gzip, its sha256 checked, driving each app as people have it: **the Mac app
1.3.1 as released** (build 202612111936) and **the 1.4 release build** (build 202612130245, signed, notarized and
stapled, from its DMG).

- **1.4:** 12 of 12 cases passed, no reruns. The About panel "Version 1.4 (202612130245)", no "beta"; `VER` "OODOS 2.8
  build 56; ROM BIOS 0.12; the shell 11"; each key and cursor move 0.68-0.79 s against the 2.5 s limit; EDIT's Compare
  "Difference 1 of 1", and Option+Shift+Right copied it across.
- **1.3.1:** 9 of 12 passed. The three that failed are checks 9 and 11 (the Command and Option arrows, and the
  Option+Shift choice in Settings), 1.4's own features, as expected: why 1.4 accompanies 2.8.
- **1.4's own tests** (the app's scheme): 86 passed, 2 skipped (the screenshots for the record), 5 failed, every one
  fetching the app's own fallback card (`OO2CardTests`' real card, and four `OOEOO2UITests` cases waiting for the
  prompt): 1.4's `oo2-card.json` names `oo-2/oodos/2.8/`, which holds nothing until this release's upload. To run
  again after the upload.
