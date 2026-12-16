# Changelog

OODOS's releases, newest first. 2.x is for the OO-2, 1.x for the OO-1. Each release's full notes are on its tag's
release in Gitea; the cards are on the assets site.

## Unreleased

- **Shift with a cursor key goes on with the mark** (oodos#84): in EDIT, Basic and any D-Flat text box, Shift with an
  arrow, Home, End, Page Up or Page Down (or Ctrl+Shift with Left or Right) at either end of the marked text makes it
  longer or shorter, Shift let go between presses or not; it started a new mark at the cursor. So after Find, Shift
  with a cursor key changes the found text's mark instead of starting a new one.
- **Ctrl and Alt with Up and Down do nothing at the prompt** (oodos#27): they stepped through the last lines typed as
  Up and Down alone do; Up, Down, ^P and ^N are unchanged.
- **Keys typed as a dialog opens are kept** (oodos#47): in EDIT and Basic, a key typed while a D-Flat dialog opens
  reaches it once its list is filled, in order, and a key typed while EDIT loads a file goes to what follows (Enter for
  its message box, say), where both were lost.
- **Looking back** (oodos#28): the screen keeps the last 1,000 lines that scrolled off it, on the video card, and
  Shift+Page Up, Shift+Page Down, Shift+Up and Shift+Down on the USB keyboard look back at them, with a bar at the top
  saying how far back; Esc, or any other key, goes back to the end. Output meanwhile doesn't move the view. The
  console's only: EDIT, Basic and any program with the screen get those keys as before. `CLS` keeps the lines;
  `CLEAR` and ^L throw them away too. For programs: `CON_FORGET` (`$0108`), the console group's interface 5.
- **The mouse's wheel looks back too** (oodos#74), a line a step, up to go back and down to come forward, by the same
  rule as the keys: at the console only. A program that holds the display or took the keys gets the wheel as before,
  and a program that reads the mouse's events gets it in `IE_Z` as before, wherever it is.
- **`CARDS`** (oodos#32): the cards fitted, a line each, with each board's revision, its firmware's version (`none`
  for a card with none) and the features OODOS knows by name (a protocol card's memory and protocol version, the USB
  card's Caps Lock); `CARDS -v` adds each card's ID, its firmware's build and its feature bits as they are, an
  unknown one shown by its number. The shell is **OOShell 14**. For programs: `OS_CARDS` (`$0008`), the system
  group's interface 6.
- **A change to 2.8's freeze, the owner's** (2026-12-15, recorded in
  [docs/oodos2-freeze.md](docs/oodos2-freeze.md#deprecations)): at the console, a program that asked for `CON_MODE`'s
  `CNM_KEYS` no longer receives Shift with Page Up, Page Down, Up or Down (Shift alone held): the console keeps them for
  looking back, as a terminal window keeps Shift+Page Up. Every other key and modifier comes as before, and a program
  that holds the display or took the keys gets all of them.
- **Soft wrap's marks show** (oodos#70): with Options, Wrap, Soft in EDIT, a row that goes on in the next ends with a
  `»` in the window's last column, just inside the scroll bar, on every such row. In 2.9 the mark was drawn in the
  scroll bar's own column, where the bar's arrows and box hid it, so a folded row looked like an ordinary one. Each row
  now holds one character fewer, to leave the mark its column.

- **A program waiting for a card is no longer passed over** (oodos#75): a status call such as `VID_INFO` or
  `SND_INFO` from one program, made while another uses the video or sound card call after call, was answered only
  once the other stopped or closed the card; now it is answered at the end of the other's call it waited behind.
  The kernel's other waits of the same kind (the file lock, the console's lines, the FLOAD lock) are served in the
  order they came, too. What every call returns is unchanged.

- **FONT's family names** (oodos#64, oodos#66, oodos#71): a family's name is 1-31 characters everywhere in FONT
  (choosing, `-P`, `-I`, `-R` and the list), where 2.9's FONT took up to 38 when choosing; a longer one is refused on
  two lines that fit in 80 columns, its name shown to its 31st character and `...`. The list's Licence column is never
  blank: the family's ABOUT.TXT line as before, else `see` and the licence's file beside the fonts (as FONT -I leaves
  it), else `none given`.
- **Basic ends quietly** (oobasic#15): leaving the IDE no longer prints `basic: done`; the shell's prompt comes back.

## 2.9 (2026-12-15, tag `oodos-2.9`, build 61)

The font manager, with FONT, FONTS and 19 fonts on the card; fonts in EDIT and Basic; EDIT's soft wrap; HELP on the
whole screen; VER, INFO and STATUS tidied, and the shell named OOShell.

- **The font manager** (oodos#4, #5, #6): the kernel keeps installed fonts on the video card, so a font used once
  costs nothing the next time, and gives their room up to a program that needs it. `FONT` lists, chooses (`FONT
  Gohufont 8x14`), preloads, installs (`-I`) and removes (`-R`) fonts; `FONTS` shows them all. The card holds 19 fonts
  in 7 families (OO Term, VGA, Spleen, Gohufont, Fixed, Cozette, Unifont), each with its licence. For programs: group
  `$05` (interface 1, the Programmer's Guide's chapter 10), error `E_BADFONT` (26), and the video group's interface 3,
  where a text layer and `VOP_TEXT` take an open font.
- **Fonts in EDIT and Basic:** Options, Display's **Font** list, saved in the bundle's `OPTIONS.TXT`. Every D-Flat
  program draws in the font manager's font: some 165 ms off its first screen, and 4 KB of card memory less.
- **Wrap in EDIT:** Options, Wrap: Off, Soft or Hard. Soft folds long lines on the screen only (the file keeps them
  whole), a `»` meant to mark each row that goes on (drawn in the scroll bar's column, which hid it: shown from 2.10,
  above), and Compare keeps soft-wrapped windows level; Hard is Word wrap renamed. Off is the default; a saved
  Word wrap reads as Hard.
- **HELP on the whole screen** (oodos#8): the index of every book, links, Back, Prev and Next, definitions, a find line
  and the mouse; its contents laid out as the index (oodos#45). `-T`, a file, a job or no video card keep the text.
  EDIT's and Basic's help boxes show a page a tenth to a sixth sooner and follow a link some five times sooner, and
  EDIT's Help menu gains **All help...** (oodos#9). EDIT's help for Copy says the text stays (oodos#36).
- **Tidier output** from `VER`, `INFO` and `STATUS`: a label and its value a line, within 80 columns; `VER` names the
  interface groups in two columns, and `STATUS -v` adds detail. The shell is **OOShell 12**. `VER`'s new layout is the
  owner's change to a frozen report (2026-12-12), recorded in [docs/oodos2-freeze.md](docs/oodos2-freeze.md).
- **EDIT answers a key as quickly whenever it comes:** the status bar's clock takes about 4 ms a second, not 12, so
  a key's cursor shows in some 14-17 ms, where it was up to 25.
- `tools/oo2font.py`, the font tool, reads BDF, PCF, OTB, PSF and raw fonts and writes PSF2 and a PNG preview.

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
