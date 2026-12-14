# Changelog

OODOS's releases, newest first. 2.x is for the OO-2, 1.x for the OO-1. Each release's full notes are on its tag's
release in Gitea; the cards are on the assets site.

## Unreleased

- **Tidier output** from `VER`, `INFO` and `STATUS`: a label and its value a line, the values lined up, within 80
  columns, the same on the screen, on COM1 and in a file. `VER` names the interface groups, in two columns; `INFO`
  lists an entry's attribute items by name and size; `STATUS` says the uptime as a time, and `STATUS -v` adds its
  seconds, the interrupts and the keys lost. The shell is named **OOShell**, version 12. `VER`'s change to a frozen
  report is the owner's (2026-12-12), recorded in [docs/oodos2-freeze.md](docs/oodos2-freeze.md).
- **Wrap in EDIT:** Options, Wrap: Off, Soft or Hard. Soft folds a long line on the screen and leaves the file as it
  is, with `»` in the right frame on each row that goes on; Compare keeps two soft-wrapped windows' lines level. Hard
  is Word wrap, renamed. Off is the default (it was Word wrap); an `Edit.cfg` saved with Word wrap on reads as Hard.
- HELP on the whole screen: the index of every book, pages with links, Back, Prev and Next, definitions, a find line
  and the mouse; EDIT's and Basic's books in it. `-T`, a file, a job or no video card keep the text (oodos#8).
- EDIT's help for Copy says the text stays where it is (oodos#36).
- **Fonts on the card, and `FONT`** (the font manager's first step): `SYSTEM:/System/Fonts` gains three families
  beside OO Term and VGA, Spleen 8x16, Gohufont 6x11 and 8x14, and Fixed 8x13, each with its licence, and `FONT`
  lists the installed fonts, their sizes and licences. `tools/oo2font.py`, the font tool, now reads BDF, PCF, OTB,
  PSF and raw fonts, checks the cell and code page 437's characters, and writes PSF2 and a PNG preview.
- **The font manager** (oodos#4): the kernel loads installed fonts onto the video card and keeps them there, so a
  font used once costs nothing the next time, and gives their room up to a program that needs the card's memory.
  `FONT Gohufont 8x14` makes it the console's font, at once (`FONT OO Term` the built-in again); `FONT -L` lists the
  fonts on the card, `FONT -P` loads one ahead, and `FONT -C` sets the cache (512 KB). `FONTS` shows every installed
  font on the screen. For programs: a new group, `$05` (`FNT_OPEN`, `FNT_CLOSE`, `FNT_CONSOLE` and four more,
  interface 1; the Programmer's Guide's chapter 10), a new error, `E_BADFONT` (26), and the video group's interface
  3, where a text layer's tile and `VOP_TEXT`'s font take a font the program has open. `VER` lists group `$05`.
- **Fonts in EDIT, and installing fonts** (oodos#5): EDIT's Options, Display has a **Font** list, the console's font
  first, then each installed family with an 8x16 font; OK shows it at once, and Save options keeps it in a new
  `OPTIONS.TXT` in EDIT's bundle (`FONT=Spleen 8x16`), so EDIT starts in it next time. With none chosen, EDIT follows
  the console's font, as `FONT` sets it; a saved font removed or spoilt since is the console's, with no message.
  Every D-Flat program (EDIT, BASIC, HELP, the demos) shows its screen in the font manager's font by its number
  instead of drawing its own copy: some 165 ms off each one's first screen (DFDEMO's, from its `VID_OPEN` to its
  layer set, 306 ms to 141 ms on the emulator), and 4 KB of card memory and a surface less while it runs. `FONT -I
  file family [licence]` installs a font file (checked, refused if the system wouldn't load it) and `FONT -R family
  [WxH]` removes a size or a family; neither touches the console's font, one in use or the built-in.
- **The whole font set** (oodos#6): every font of the owner's set that OODOS loads (8 wide or narrower, 16 high or
  shorter, nearly all of code page 437) is on the card, 19 fonts in 7 families: OO Term gains 6x12 and 8x14 (from
  Terminus), Fixed nine more sizes from 4x6 to 7x14, and two new families, Cozette 8x13 (MIT) and Unifont 8x16 (GNU
  Unifont, under the OFL), each with its licence and credit. EDIT's and Basic's Font lists gain Unifont. `FONT`'s list
  keeps within 79 columns, a family's sizes going on over the next line when they don't fit; `FONTS` shows the fonts a
  page at a time, a key for the next. `oodos2/fonts/card.txt` lists the card's fonts, for the card and the tests alike.
- **HELP's contents, laid out as its index:** the system's book's first page lists the topics by chapter, as links,
  then every command's name in four columns, as text, so the commands no longer count against a page's 50 links (21
  now, where there were 50); `HELP -T` writes it on one screen, then the books on one line. The index's Topics no
  longer lists Contents. Chapter 1's "The prompt" is a topic of its own again (oodos#45).
- **EDIT's help, faster, and All help:** the help box in EDIT and Basic sets a page's text once, not a line at a
  time: a page shows a tenth to a sixth sooner, and a link followed some five times sooner; a link to another book's
  page shows as plain text there, where it once led nowhere. EDIT's Help menu gains **All help...**, which runs HELP
  at its index and comes back to EDIT as it was; `HELP UNDO`, `HELP TILE` and the like find EDIT's pages, and EDIT's
  book starts at its index (oodos#9).
- **EDIT answers a key as quickly whenever it comes:** the status bar's clock, updated each second, took some 12 ms
  of the machine's, and a key typed during it waited that much longer to show; now it takes about 4. A key's cursor
  shows in some 14-17 ms wherever in the second it is pressed, where it was up to 25. If the clock can't be read the
  status bar leaves its place blank.

## 2.8 (2026-12-13, tag `oodos-2.8`, build 56)

The shell's line editing and history; most commands as programs on the card, with patterns; TREE, MOVE, ZIP and
UNZIP; HELP as text, from the User's Guide; EDIT's Tile, Cascade and Compare; Basic 2.0; the OO Term console font.

## 2.7 (2026-12-11, tag `oodos-2.7`, build 49)

Basic 1.0 on the card; Undo and Redo in EDIT and Basic; Search's wrap-around; IN_WAIT and an idle CPU; MOUNT's and
OOBASIC's `/` switches removed.

## 2.6.1 (2026-12-10, tag `oodos-2.6.1`, build 47)

EDIT and D-Flat about four times faster a key; held keys that stop when let go.

## 2.6 (2026-12-10, tag `oodos-2.6`, build 46)

`-` switches for MOUNT and OOBASIC; faster file writes; room for 12 programs; D-Flat's fixes.

## 2.5.1 (2026-12-10, tag `oodos-2.5.1`, build 45)

Edit 1.0, with the mouse, the cursor and a busy pointer.

## 2.5 (2026-12-10, tag `oodos-2.5`, build 44)

EDIT, the text editor, on D-Flat.

## 2.4 (2026-12-09, tag `oodos-2.4`, build 43)

Jobs that wait for FG; OOBASIC's own (native) files.

## 2.3.1 (2026-12-08, tag `oodos-2.3.1`, build 41)

2.3 with programs that load faster.

## 2.3 (2026-12-08, tag `oodos-2.3`, build 39)

Programs side by side, redirection, and OOBASIC.

## 2.2 (2026-12-06, tag `oodos-2.2`, build 21)

Tab completion in the shell.

## 2.1 (2026-12-05, tag `oodos-2.1`, build 19)

Caps Lock by the USB card's firmware (1.1), and every card taken at its revision or later.

## 2.0 (2026-12-05, tag `oodos-2.0`, build 16)

The first OODOS for the OO-2, with its interfaces frozen ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)).

## 1.0.1 (2026-12-07, tag `oodos-1.0.1`)

OODOS 1.0 with GW-BASIC's two overflow fixes, and nothing else: only `GWBASIC.COM` and `GWBASIC.OVL` change.

## 1.0 (2026-12-01, tags `oodos-1.0` and `v1.0`)

OODOS for the OO-1, its interfaces frozen: OODOS 1.0, BIOS interface 1.0, OOLIB interface 24, UI_IFACE 3, on ROM
BIOS 0.26; the GW-BASIC demo card.
