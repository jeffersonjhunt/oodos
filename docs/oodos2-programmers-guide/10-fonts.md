# 10. Fonts

The font manager, from OODOS 2.9: group `$05`'s calls ([chapter 3](03-function-reference.md#group-05-fonts)), which
load the fonts installed on the system volume into the video card's memory and keep them there, so that a program
can draw in one, show a text layer in one, or make one the console's. The fonts are cell fonts, as the card's text
layers show them: 256 characters in code page 437's order, each 8 pixels wide at most and 16 high at most. The design
record is
[hw/future/font-manager.md](https://github.com/jeffersonjhunt/oodos/blob/94734d96008a114650a921644519bc495936a29f/hw/future/font-manager.md),
sections 4 and 5; the shell's side, `FONT`, is the User's Guide's
([chapter 3](../oodos2-users-guide/03-commands.md#sh-font)).

## The font files

A font is a file in `SYSTEM:/System/Fonts`: a folder for each **family**, named as it is shown (`OO Term`,
`Gohufont`), and in it a file for each **cell size**, `<W>x<H>.PSF` (`8x16.PSF`, `6x11.PSF`), with the family's licence
and an `ABOUT.TXT` beside them. Each file is a **PSF2** font, the form Linux's console reads, made from a font's own
files by the host tool `tools/oo2font.py`:

| Offset | Size | What |
|---|---|---|
| 0 | 4 | the magic: `$72 $B5 $4A $86` |
| 4 | 4 | the version: 0 |
| 8 | 4 | the header's length, 32 or more: the glyphs start there |
| 12 | 4 | flags (a Unicode table after the glyphs, which OODOS doesn't read) |
| 16 | 4 | the glyphs: 256 or more (OODOS uses the first 256) |
| 20 | 4 | a glyph's bytes: the height times a row's bytes, (width + 7) / 8 |
| 24 | 4 | the height in pixels |
| 28 | 4 | the width in pixels |

Each glyph is its rows from the top, each row its bytes from the left, the leftmost pixel in bit 7. A file whose
header breaks these, or whose cell isn't the one its name asks for, or that ends before its 256th glyph, is
`E_BADFONT`. A font wider than 8 or taller than 16 is a font, but not one a text cell holds: `E_UNSUPP`.

The card's copy is always 4,096 bytes, the text layer's form: glyph *n* at *n* x 16, a row a byte, the rows below the
font's height 0. So a font of 8x14 on a text layer, whose cells are always 16 lines, shows with two blank lines under
each row of text.

## Opening and closing

[`FNT_OPEN`](03-function-reference.md#os-0501) names a font by its **family and size** (in either case; a size of 0
is 8 wide and 16 high), or by a **path** to a PSF2 file anywhere (a name with `:` or `/` in it; a size of 0 is the
file's own), and gives back its **number**, `$0200`-`$027F`, which is the card's handle for it. The font is the
caller's to use until it closes it ([`FNT_CLOSE`](03-function-reference.md#os-0502)) or ends, however it ends: OODOS
closes what a program left open. Opening a font the caller has open gives the same number again, and one close
does for both.

```c
unsigned f;

if (fnt_open("Gohufont", 8, 14, &f) == 0) {    /* E_NOFUNC before OODOS 2.9: keep to the console's font */
    /* ... draw with it, or name it as a text layer's tile ... */
    fnt_close(f);
}
```

Before calling, a program may check group `$05`'s version in [`OS_VERSION`](03-function-reference.md#os-0000), 1 or
more, or just call and take `E_NOFUNC` as "not here".

`$0200`, `FNT_BUILTIN`, is the font `BOOT.BIN` carries, OO Term 8x16 (VGA in a build made with the other console
font). It is always on the card; opening `OO Term` at 8x16 gives it, and reads nothing.

## Fonts kept on the card

The first open of a font reads its file and puts it on the card, some 40 ms; the flag `FNF_LOADED` says so. When the
last program that has it open closes it, it **stays on the card, unused**, so the next open of it, by any program,
costs a look in a table. The unused fonts are the **cache**:

- Its **budget**, [`FNT_CACHE`](03-function-reference.md#os-0506), is what the unused fonts may hold, 512 KB at boot
  (128 fonts of 4 KB: every font the table holds). It is never a refusal: a font in use doesn't count.
- When the unused fonts would pass the budget, or the table of 128 is full, the unused font **opened least recently**
  is given up.
- **The cache gives way to programs.** When the card has no room for a program's surface
  ([`VID_ALLOC`](03-function-reference.md#os-1003)), or for a font being loaded, unused fonts are given up, least
  recently opened first, until it has. A program never goes without card memory for the sake of the cache.
- A font in use, the console's and the built-in are never given up.
- The cache is keyed by name, not by what a file holds: after a font's file is replaced,
  [`FNT_FORGET`](03-function-reference.md#os-0505) drops its unused copies, so the next open reads the new one.
- A restart empties the card: every font but the built-in is read again at its first open.

[`FNT_INFO`](03-function-reference.md#os-0500) gives the counts, the budget and the card memory the fonts hold;
[`FNT_HELD`](03-function-reference.md#os-0503) lists the fonts on the card one by one, with their users and flags.

## The console's font

[`FNT_CONSOLE`](03-function-reference.md#os-0504) makes a font the caller has open, 8 wide, the console's: layer 0's
TILE, shown at once, or when the display is given back if a program holds it. The console holds a use of its own,
so the font stays on the card when the caller closes it or ends; the font it replaces loses the console's use. The
choice lasts until it is changed or the machine restarts: `FONT Gohufont 8x14` in `/System/Startup` sets it at each
boot. A program that wants the console's font asks with `$FFFF`.

From OODOS 2.12 the console's font may be of any cell from 4 x 4 to 8 x 16, set by
[`CON_FONT`](03-function-reference.md#os-010a), and the console's size follows it: the screen, 640 x 480 or the console's screen mode if
[`CON_SCREEN`](03-function-reference.md#os-010c) changed it, divided by
the cell (Gohufont 6 x 11 gives 106 columns and 43 rows at 640 x 480). [`CON_SIZE`](03-function-reference.md#os-0109) gives the
size, and [`CON_MODE`](03-function-reference.md#os-0107)'s `CNM_SIZE` tells a program when it changes. `FNT_CONSOLE`
still sets only a font 8 wide, and its `$FFFF` still answers with one, the built-in if the console's is narrower: a
program that draws in the console's font in 8 x 16 cells, as DRAWTEXT's font 0 does, gets a font that fits them.

## Drawing with a font

From OODOS 2.9 the video group is at interface 3, which takes a font the caller has open wherever a font is named:

- **A text layer's TILE** ([`VID_LAYER`](03-function-reference.md#os-1009)): a layer of type `VLT_TEXT80` or
  `VLT_TEXT40` shows its cells in that font. On another type a font is `E_BADARG`: a font isn't a tile layer's
  tiles.
- **`VOP_TEXT`'s font** at +6 ([`VID_DRAW`](03-function-reference.md#os-100c)), with the font's height at +8: the
  card draws each character 8 pixels across and that many lines down, so a narrower font's characters are 8 apart.
  0 there is still the console's font, whichever it is.

Both need the display held, as any video call does; the font calls don't. A font closed, or never opened by the
caller, is `E_NOTFOUND` there, as a surface not its own is.

## In a D-Flat program

From OODOS 2.9 D-Flat's port shows its text layer in a font by its number, and copies no font: the console's, as it
is each time the program takes the display (the port opens it: `FNT_CONSOLE` with `$FFFF`, then `FNT_OPEN` of the
family and cell `FNT_HELD` gives for that number), or one the program chose. Before 2.9 the port drew the console's
font into a surface of its own, some 167 ms of each D-Flat program's first screen, 4 KB of card memory and a surface
while it ran; it still does on an OODOS without group `$05` (`E_NOFUNC`), so a program built now runs there too.

Options, **Display** has a **Font** list: the console's font first, marked `(console)`, then each family in
`/System/Fonts` with an 8x16 font, in name order. Only 8x16 fonts are listed: a shorter font leaves a blank line under
each row of text, since a text layer's cells are 16 lines high. OK shows the font chosen at once; a font whose file
is gone or spoilt is refused with a message, and the screen keeps its font. The console's entry means "follow the
console": `FONT` at the prompt then changes the program's font too.

The port's calls (`oo2port.h`), for a program that keeps the choice:

- `unsigned dfp_font(const char *spec)`: the screen's font, `"Spleen 8x16"` (or `"Spleen"`, its 8x16), or `""` for
  the console's; shown at once if the display is held, else at the next open. 0, or the error (`E_NOTFOUND`,
  `E_BADFONT`, `E_BADARG` for a font not 8 wide, `E_NOFUNC` before 2.9), the font as it was.
- `const char *dfp_fontname(void)`: the one chosen, as `dfp_font` takes it, or `""`.

EDIT keeps it in `OPTIONS.TXT` in its bundle as `FONT=Spleen 8x16` (an empty value for the console's), read at its
start before it takes the display; BASIC keeps it in its own `OPTIONS.TXT` the same way. A saved font that can't be
had (removed, or its file spoilt) is the console's, with no word.

## Errors

| What | Code |
|---|---|
| a family or size not installed, a path with no file; a font number the caller hasn't open | `E_NOTFOUND` |
| not a PSF2 font OODOS loads ([the font files](#the-font-files)) | `E_BADFONT` (26) |
| a cell wider than 8 or taller than 16 | `E_UNSUPP` |
| the console given a font not 8 wide; a budget over 2,048 KB; a block too short | `E_BADARG` |
| a name over 55 characters | `E_BADNAME` |
| 128 fonts on the card, all in use; 256 opens at once | `E_FULL` |
| no card memory, with every unused font given up | `E_NOMEM` |
| a forget of a font in use | `E_BUSY` |
| no video card | `E_NODEV` |

## Not in 2.9

Deferred (an addition, later): fonts larger than a cell, and smooth or proportional fonts (the design's section 9).
`FONT -I` and `-R` install and remove fonts ([the User's Guide](../oodos2-users-guide/03-commands.md#sh-font)).
