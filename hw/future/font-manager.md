# The font manager #

A design for OODOS 2.9's font manager: fonts installed on the system volume, loaded into the video card's memory
when a program first asks for one, and shared by a number, so that a program never copies a font into memory of its
own. The owner decided its shape on 2026-12-11 (oocs `docs/roadmap.md`, "OODOS 2.9: the font manager"): **PSF2** on
the machine, **BDF** as the source, a **host tool** in Python 3's standard library that also reads PCF and OTB, a
**curated set** of free fonts the owner chooses. The owner then supplied the set (13 families, 310 BDF files, each
with its licence, kept in the private bucket under `Fonts/BDF/`) and chose **Terminus 8x16 as the console's font**,
shipped under a name of ours, **OO Term** (working name), since Terminus reserves its name
([section 10](#10-licences)); a separate branch puts it in `BOOT.BIN` now, and this note takes it as the built-in
font. The owner also asked for **smooth fonts** as a later milestone ([section 9](#9-smooth-larger-and-proportional-fonts-later)).
This note works out the rest. **Proposed;** for OODOS 2.9. Each section gives its recommendation first; the questions are at the end
([section 12](#12-questions-for-the-owner)).

Written 2026-12-11 against oodos `main` at `d69b08b` (the kernel's video driver in `oodos2/kernel/video.s`, D-Flat's
port in `oodos2/dflat/port`), oo-2 `main` at `a4ad68c` (`hw/design.md`, "Video"; `hw/video-card-hw.md`;
`hw/future/text-render-path.md`, decided as (c2) on 2026-12-10), ooe-6502 `main` at `df1e86f`, oobasic `main` at
`0426ba8` (`docs/basic-ide-2.8.md`) and oocc at the test pin `6a497e2`. The times and sizes marked as measured were
measured on the emulator and by builds in a scratch place, not committed ([section 11](#how-the-figures-were-measured));
what is an estimate says so. Memory is given as **added** (bytes a change puts in) and **in use** (what is held
while it runs), and card memory apart from the CPU's.

**The short version.**

- **On the machine, a font is a PSF2 file** in `SYSTEM:/System/Fonts/<Family>/<W>x<H>.PSF`, its licence beside it in
  the family's folder. Its glyphs are in code order (glyph *n* is code *n* of code page 437, the console's), so the
  kernel never maps codes. **An 8x16 PSF2's glyphs are a text layer's font byte for byte**: measured, the VGA font
  made into PSF2 by a prototype of the tool has, from its header's end, the 4,096 bytes `BOOT.BIN` carries. 2.9 loads
  **cell fonts**, 1-8 pixels wide and 1-16 high, which the card's text layers and its DRAWTEXT draw; each takes 4 KB
  of card memory. Wider and taller fonts (9x16, 16x32) are written by the tool but not loaded until a graphics
  toolkit draws them ([section 1](#1-the-format-on-the-machine)).
- **The host tool, `oo2font`,** in oodos's `tools/` and shipped in the SDK, reads BDF, PCF, OTB and the raw 8xN
  fonts the ROM uses, checks the cell size and the 256 codes, and writes PSF2 and a PNG preview. Ours, MIT.
- **The manager is in the kernel, beside the video driver,** as a new group, **`$05` fonts** (`FNT_`, interface 1):
  open by family and size, close, the fonts on the card, the console's font, forget, the cache's size, and its
  information. A font's number is its card handle, `$0200`-`$027F` (room to `$02FF` if the table grows);
  `$0200` is always the built-in console font, OO Term 8x16 (Terminus).
  `VID_LAYER`'s TILE and `VOP_TEXT`'s font take a font the caller has open (the video group's interface 3).
- **Loaded on demand and kept:** a font nobody uses stays on the card until its room is wanted, least recently used
  first; never one in use, never the console's, never `$0200`. **The cache's budget is 512 KB** (6.3% of the card's
  8 MB): **128 cell fonts**, more than the curated set is likely to hold, so after its first load a font never goes
  back to the disk until the machine is restarted. The budget gives way: a program's `VID_ALLOC` that the card
  refuses for room first has unused fonts freed, so the cache never costs a program memory.
- **A disk trip, measured: 43 ms** on the emulator for a 4 KB font (30 ms of it opening the file by its path and
  reading the header); a font already on the card, under 1 ms (estimate). **D-Flat's copy of the console font,
  measured: 167 ms** of each D-Flat program's first screen (EDIT, Basic, DFDEMO), and 4 KB of card memory and one
  of the 32 surfaces while it runs. Both go: D-Flat shows the console's font, or the one its Display dialog chose,
  by number.
- **`FONT`**, a program in `/System/Commands` as the shell's design has it: lists the installed fonts, sets the
  console's (`FONT Gohufont 8x14`, or a line in `/System/Startup` to keep it), installs and removes fonts, shows
  what is on the card.
- **The emulator needs nothing:** ooe-6502 already draws a text layer and DRAWTEXT from any handle in card memory.
- **Licences:** each font keeps its licence file beside it on the card and in the repository, and a line in
  `THIRD-PARTY.md`. **One thing to know about OFL fonts:** the OFL's own FAQ counts a change of format as a
  modified version, and a modified version may not carry a Reserved Font Name; so an OFL font with one
  is shipped under another name: Terminus becomes OO Term, with its OFL credit and licence beside it. None of the
  set's other families reserves its name ([section 10](#10-licences)).
- **Smooth fonts, a later milestone:** 4 bits a pixel (our own PSF2 variant, 16 KB for 256 glyphs of 8x16), made on
  the host from outline fonts with FreeType's hinting done once there, blended by the card where it makes text's
  pixels. Bitmap fonts like the curated set stay 1-bit. **No subpixel (ClearType) rendering:** the card drives VGA
  and DVI at 640 x 480 to monitors whose subpixel order can't be known.
- **Kernel cost (estimate):** about 2.5 KB of code added to `BOOT.BIN` (bank 1 has about 9 KB free, measured) and
  5 KB of the kernel's far bank for the tables (about 50 KB free there, measured). **Four milestones** for 2.9,
  each ending with a candidate the owner tries in the Mac app, and smooth fonts as a fifth, later.

## Today ##

- **The console's font** on `main` is IBM VGA 8x16 from VileR's Ultimate Oldschool PC Font Pack (CC BY-SA 4.0),
  4,096 bytes carried in `BOOT.BIN` (`video.s`'s `font`, from `oo2/font/vga8x16.bin`). The owner chose Terminus 8x16
  in its place (2026-12-11), as OO Term; a separate branch makes that change, in the same 4,096 bytes and the same
  place, so nothing below depends on which font it is. At boot the kernel allocates it as its
  own handle `$0041` (`K_H_FONT`), copies it in through the aperture and names it as layer 0's TILE, under the
  console's text (`$0042`).
- **A program can't name the console's font.** `VID_LAYER`'s MAP and TILE take a surface of the caller's or 0, and
  surfaces are `$0100`-`$011F`, 32 at once, every program's together. Only `VOP_TEXT` may name it, as font 0. So
  D-Flat's port (`oo2screen.c`'s `font()`) draws all 256 characters with `VOP_TEXT` into a 1-bit surface 2,048
  pixels wide, then moves them byte by byte through the aperture into a 4 KB surface of its own laid out as a text
  layer's font. **Measured: 167 ms** each time ([section 11](#how-the-figures-were-measured)). Since 2.7 the port
  keeps that surface across a child program (`dflat.md`, "Closed and opened again"), so a return doesn't pay it
  again; every D-Flat program's first open still does, and each running one holds a copy.
- **The card** (oo-2's `hw/design.md`, "Card memory and surfaces"): 8 MB of card memory, everything in it a handle
  the host names (1-65,535), allocated in 256-byte units. A text layer's TILE is read as **256 characters of 16
  bytes** (4,096), a character's rows top first, a byte each, the leftmost pixel in bit 7. DRAWTEXT (`VOP_TEXT`)
  draws 8-pixel-wide glyphs from any handle laid out that way, **1-16 rows high**, at any place on any surface.
  Text layers' cells are 8x16, 80 or 40 a row by 30 rows; nothing on the card draws a glyph wider than 8.
- **How the card shows text** (oo-2's `hw/future/text-render-path.md`, decided (c2), 2026-12-10): the scan-out
  reads each text row's cells and their glyphs once, from card memory by handle, into a row buffer in block RAM. The
  block RAM doesn't grow with the number of fonts, so **any number of fonts may sit in card memory at no cost while
  they aren't shown**, and two text layers may show two fonts. The 4 KB font shadow is gone from the design.
- **The kernel's room** (measured on the scratch build's map): bank 1's `KERN` holds 63,484 bytes, of which code
  30,949, read-only data 8,746 (the console's font among them) and BSS 14,786: **about 9 KB free**. The far bank
  (`FARBSS`, 64 KB) uses 14,145: **about 50 KB free**. The direct page has 28 bytes free. The kernel's buffer for
  loads from files (`fload.s`'s `fl_buf`) is 4 KB.

## 1. The format on the machine ##

**Recommended: PSF2, as Linux's console uses it, with OODOS's rules on top: a cell font is 1-8 pixels wide and 1-16
high, has at least 256 glyphs in code page 437's order, and carries a Unicode table. The kernel reads the header,
checks it, and loads the glyphs into a 4 KB handle; an 8x16 font goes in as the file holds it.**

### PSF2, in our words ###

A PSF2 file is a fixed header, then the glyphs, then (if a flag says so) a table saying which characters each glyph
draws. Every number in the header is 32 bits, low byte first:

| Offset | What | OODOS |
|---|---|---|
| 0 | the magic number: the bytes `72 B5 4A 86` | checked |
| 4 | the format's version: 0 | checked: 0 |
| 8 | the header's length, where the glyphs start (32 today) | used as the glyphs' offset, so a longer header is read |
| 12 | flags: bit 0, a Unicode table follows the glyphs | not needed to load; the tool always sets it |
| 16 | the glyphs' count | at least 256; the first 256 are loaded |
| 20 | the bytes a glyph: its height times its row's bytes | checked: height × ⌈width / 8⌉ |
| 24 | the height in pixels | 1-16 for a cell font |
| 28 | the width in pixels | 1-8 for a cell font |

Each glyph is its rows, top first; a row is ⌈width / 8⌉ bytes, the leftmost pixel in the first byte's top bit, the
unused low bits 0. Glyphs follow one another with nothing between. The Unicode table, if there is one, has an entry
for each glyph in order: the characters it draws as UTF-8, then optionally sequences (each begun by the byte `FE`)
that it draws as one, then the byte `FF` to end the entry. There is no field for a name, a code page or a licence:
the name is the file's, the code page OODOS's rule, the licence the file beside it.

**Why PSF2:** it is the bitmap layout the card already reads, so the kernel's work is a header check and a copy; it
is simple enough to write in a page of code and read in a few dozen instructions; it holds any cell size and any
count of glyphs, so a later OODOS with more than 256 characters, or a toolkit with bigger glyphs, reads the same
files; and it is well known (Linux's `setfont` and many tools read it), so a font made for the OO-2 can be looked at
anywhere. PSF1, its predecessor, holds only 8-pixel widths and 256 or 512 glyphs; the tool can read it as an input,
but never writes it.

### How a PSF2 maps onto the card ###

- **An 8x16 font:** each glyph is 16 rows of one byte, glyph *n* at *n* × 16: exactly a text layer's TILE. The
  kernel allocates 4,096 bytes and loads the 4,096 bytes from the header's end straight in by `VID_FLOAD`'s path
  (`fload.s`: the file read a piece at a time into the kernel's buffer, then moved to the card by DMA). **Checked:**
  the prototype's PSF2 of the VGA font holds, from offset 32, the 4,096 bytes of `vga8x16.bin`, unchanged.
- **Shorter cells (8x8, 8x14, 8x12):** the card reads a glyph at *n* × 16 whatever its height (DRAWTEXT's height
  only says how many rows to draw), so the kernel spreads the glyphs to 16-byte steps as it loads: the file's
  *h* × 256 bytes (at most 3,840) are read into its 4 KB buffer, moved up to their places from the last glyph back,
  the rows below *h* made 0, and written whole. On a text layer such a font shows in the top *h* rows of each 16-row
  cell (an 8x8 font as double-spaced lines); by `VOP_TEXT` with its height, as tight lines.
- **Narrower cells (5x8, 6x12, 7x14):** each row is still one byte, the glyph in its left pixels: loaded as they are.
  On a text layer each still takes an 8-pixel cell; `VOP_TEXT` steps 8 pixels too. (Drawing them closer is a
  toolkit's job, [section 9](#9-smooth-larger-and-proportional-fonts-later).)
- **Every cell font takes 4,096 bytes of card memory,** 16 of the card's 256-byte units, whatever its height.

### Sizes allowed ###

| Cell | Rows of | On a text layer | By `VOP_TEXT` | In 2.9 |
|---|---|---|---|---|
| 8x16 (and 8x15, 7x16...) | 1 byte | as meant | yes, height 16 | **loaded** |
| 8x14, 8x12, 8x10 | 1 byte | in a 16-row cell, a gap below | yes, at its height | **loaded** |
| 8x8, 6x8, 5x8 | 1 byte | double-spaced | yes, 60 lines on a 640 x 480 bitmap | **loaded** |
| 9x16 (the VGA's 9-dot) | 2 bytes | no: cells are 8 wide | no | the tool makes 8x16 of it ([section 2](#2-the-host-tool)) |
| 12x24, 16x16, 16x32, 32x32 | 2-4 bytes | no | no | written by the tool, listed, refused by `FNT_OPEN` (`E_UNSUPP`); [section 9](#9-smooth-larger-and-proportional-fonts-later) |
| taller than 16 at 8 wide | 1 byte | no | no | the same |

A 9x16 font is mostly an 8x16 one: the VGA's ninth column is blank but for the line-drawing characters `C0`-`DF`,
where it repeats the eighth. The tool drops it when that holds and says so, and refuses a font whose ninth column
holds anything else.

### Codes and glyphs ###

**Recommended: a font on the card is in code order.** Glyph *n* draws code *n* of **code page 437**, the IBM PC's,
which the console's font is and which D-Flat's frames and EDIT's box characters assume (`dflat.md`, "Code pages").
The kernel never maps a code to a glyph: a cell's character byte is the glyph's number, as now. The tool puts each
glyph in its place from the source's encoding, and writes the Unicode table so that the file says which character
each glyph is: a later OODOS that speaks Unicode, or another code page, reads the same files and maps by the table.

- **Codes 32-126** are ASCII; **128-255** code page 437's (Python's `cp437` codec has the mapping); **0-31 and 127**
  the PC's pictures (☺, ♥, ↑, ⌂ and the rest), a 33-entry table in the tool, since the codec gives control codes
  there.
- **A font with more than 256 glyphs** (many BDF fonts have thousands) is cut to the 256 code page 437 needs. A font
  that lacks some of them is the usual case for X11 fonts, which often have no box drawing: [section 2](#checks).
- **Other code pages** (850, 1252) are a later addition: a name's suffix (`8x16-850.PSF`) and a parameter to
  `FNT_OPEN`, not built in 2.9 ([question 3](#12-questions-for-the-owner)).

### Why PCF and OTB are converted on the host ###

- **PCF** (X11's compiled bitmap fonts) is a table of contents and typed tables (properties, metrics, bitmaps,
  encodings, accelerators), each table with its own word saying its byte order, bit order, row padding and how glyph
  sizes are stored, and with each glyph's own bounding box: the reader has to handle every combination and place
  each glyph in the cell.
- **OTB** is an OpenType file with only bitmap tables: an index of strikes (one per size) and glyph data in any of
  several image formats, byte- or bit-aligned, with metrics per glyph or per range, found through the font's
  character map (`cmap`), itself in several sub-formats.
- **BDF** is text, one glyph at a time with its bounding box.

All three describe glyphs of any size placed anywhere in a cell, the work of fitting them to a fixed cell is the
same, and none of it gains anything from being done on the 65816 at each load: on the host it is a moment's work,
with Python's dictionaries and big integers, once. On the machine there is one format, so the kernel holds one
reader of 32 bytes' worth of checks, and a font loads in one transfer.

## 2. The host tool ##

**Recommended: `oo2font`, one Python 3 script with the standard library only (3.9 or later, as the SDK asks), MIT,
in oodos's `tools/oo2font.py`, with its tests beside it; the card's build uses it to make `/System/Fonts` from the
sources in `fonts/`, and the SDK ships it as `bin/oo2-font`, as it ships `mkcard.py` as `oo2-mkcard`.**

```
oo2-font [options] INPUT OUTPUT.PSF
  INPUT                  a .bdf, .pcf (or .pcf.gz), .otb, .psf (1 or 2), or a raw font with --raw WxH
  --size WxH             the cell (default: the font's bounding box); an OTB's strike to take
  --name FAMILY          the family's name, for the preview and the report (default: the font's own)
  --preview FILE.PNG     the 256 glyphs in a 16 x 16 grid, each cell outlined, codes along the edges
  --fill-boxes           draw the box-drawing and block characters (B0-DF, DB-DF) the font lacks
  --strict               refuse a font that lacks any of code page 437's characters
```

### Inputs ###

- **BDF:** read line by line: the font's bounding box, then each glyph's encoding, bounding box and rows. The
  encoding is read under the font's `CHARSET_REGISTRY` and `CHARSET_ENCODING`: `ISO10646-1` as Unicode,
  `ISO8859-1` as Latin-1, `IBM-437` (or `CP437`) as code page 437 itself; another is refused with its name.
  **Measured:** the prototype's BDF reader and PSF2 writer are 105 lines; it converts a 256-glyph 8x16 BDF in
  under a tenth of a second.
- **PCF**, gzipped or not (`gzip` is in the standard library), and **OTB** (its `EBLC`/`EBDT` strikes and its
  `cmap`), each read into the same glyph records as BDF's. Estimated 200-300 lines each.
- **PSF1 and PSF2**, so a font from a Linux console can be taken in (and a PSF2 rechecked), and **raw** bytes of
  256 glyphs in code page 437's order (`--raw 8x16`), the form `oo2/font/vga8x16.bin` and the ROM use: the
  built-in font's PSF2 (`OO Term/8x16.PSF`) is made from the very bytes `BOOT.BIN` carries, so the two can't differ.
- About 800-1,000 lines in all, with the tests (estimate).

### Checks ###

- **A fixed cell:** every glyph is placed in the cell by its bounding box and offsets; a glyph that falls outside the
  cell, or a font whose glyphs advance by different widths (a proportional font), is refused, with the codes named.
- **The cell:** 1-8 wide and 1-16 high is a cell font. 9 wide is cut to 8 if its ninth column is blank, or (in
  `C0`-`DF`) repeats the eighth; otherwise refused. Larger is written as it is, with a warning that 2.9 won't
  load it.
- **The 256 codes:** each of code page 437's characters looked for by its Unicode value. One missing is reported by
  code and name (`B3 box light vertical`), and its glyph left blank; `--strict` refuses instead. Space (32) and
  code 0 may be missing: they are blank anyway.
- **`--fill-boxes`:** the box-drawing and block characters are made from the cell's geometry (lines through the
  cell's middle, the shades as dot patterns, the halves as blocks), by code of ours, so a font without them still
  draws D-Flat's frames. The added glyphs are under the font's own licence in the file it ends up in
  ([section 10](#10-licences)); the tool says which it drew.
- **A report:** the family, the cell, the source's glyph count, what was cut, dropped or drawn.

### Outputs ###

- **The PSF2:** header version 0, 32 bytes, the Unicode flag set, 256 glyphs in code order, the Unicode table.
  **Measured:** the VGA font as PSF2 is 4,892 bytes: 32 of header, 4,096 of glyphs and 764 of Unicode table (4,128
  without the table). On `SYSTEM.OOF` each font takes about 5 KB.
- **The preview PNG**, written with `zlib` and `struct` (no imaging library): what the owner looks at to choose,
  and what the card's build can keep beside each font's source for review.
- **Never the card:** the tool writes a file. The card's build (`tools/mksyscard.py`) puts each family's folder,
  PSF2 files and licence, on `SYSTEM.OOF`; a user's own fonts go on by `oo2-mkcard`'s `--text`/`--file` or by
  `FONT -I` on the machine.

## 3. Where fonts live ##

**Recommended: a folder for each family in `SYSTEM:/System/Fonts`, a file for each cell size, the family's licence
and an `ABOUT.TXT` beside them.**

```
SYSTEM:/System/Fonts/
  OO Term/      8x14.PSF  8x16.PSF  ...  OFL.TXT  ABOUT.TXT        (Terminus, renamed)
  Gohufont/     6x11.PSF  8x14.PSF  LICENSE.TXT  ABOUT.TXT
  VGA/          8x16.PSF  LICENSE.TXT  ABOUT.TXT
  ...
```

- **The family is the folder's name** (1-31 characters of a file name, spaces allowed, so it fits the kernel's
  table and `FONT`'s columns); **the size is the file's**, `<W>x<H>.PSF`, the cell in decimal. OOFS compares names
  without regard to case, so `gohufont` finds `Gohufont`.
- **`LICENSE.TXT`** (or the licence's own file name, `OFL.TXT`)
  is the font's licence as its authors give it; **`ABOUT.TXT`** a few lines of ours: the font's
  name and version, its authors, where it came from, the licence's name, and what was changed (converted to PSF2,
  cut to code page 437, a ninth column dropped, box characters drawn). That is the credit CC BY and the OFL ask for,
  next to the font itself.
- **How a program finds one:** `FNT_OPEN` with a family and a size makes the path
  `SYSTEM:/System/Fonts/<family>/<W>x<H>.PSF` and opens it: one open, no folder search, and the 30 ms of an open
  by path (measured) is all the finding costs. A name that holds `:` or `/` is a path instead, so a program can
  bring a font in its own bundle (`SYSTEM:/System/Commands/GAME.APP/Title.PSF`); such a font is cached under its
  path. Listing what is installed is `FONT`'s, by reading the folders (`FS_READDIR`) and each file's header; the
  kernel lists only what it holds.
- **`OO Term/8x16.PSF`** is made from the same bytes as the built-in copy in `BOOT.BIN`, so it can be listed and
  looked at like the rest; `FNT_OPEN` of it gives `$0200`, the built-in copy, without reading the file. **VGA**
  stays installed as a family like the others, for anyone who wants the IBM look back (`FONT VGA`).

## 4. The manager ##

### Where it runs ###

**Recommended: in the kernel, a new file `font.s` beside `video.s`, sharing its lock and its card commands.** The
video driver owns the card's handles and its ring, and the fonts are handles; the console's layer, which `FNT_CONSOLE`
changes, is the driver's; and every process's end already passes through `vid_end`, where its fonts are given back.
A program or a resident process instead would need a way for programs to name another's handles and to find out
about each other's ends: more interface for no gain. The calls go in a group of their own
([section 5](#5-the-calls)), since none of them needs the display held and the video group's rule says its calls but
two do.

### The table ###

In the far bank (`FARBSS`), so bank 1's 9 KB stays for code:

- **The fonts held: 128 entries of 32 bytes** (4 KB): the family or path's last 23 characters and its length (24),
  the width and height (2), the font's number, which is its card handle (2), the processes using it (1), flags
  (built-in, console's, from a path) (1), and the last time it was opened, in seconds of `TM_MS` (2). `FNT_MAX`, 128,
  is a limit in `os.inc` that may rise. A path is matched by its whole text, kept in a small string pool (512 bytes)
  when it is longer than 23.
- **The opens: 256 pairs** of an entry and a process ID (512 bytes). A process that opens a font it has open gets the
  same number and no second pair. A process's end (`vid_end`) drops its pairs, as it frees its surfaces.
- **The numbers:** `$0200`-`$027F` for the 128 entries, the card's handles, so a font's number goes into a layer or
  a draw command as a surface's does. `$0200` is the built-in font; the kernel's `K_H_FONT` (`$0041`) becomes
  `$0200` (an internal name, not under the freeze).

### Loading and keeping ###

- **On demand.** `FNT_OPEN` looks in the table first: a hit costs the search and a pair, well under a millisecond
  (estimate: 128 entries compared by length and then by name, at 10.23 MHz). A miss opens the file, reads and checks
  its 32 bytes, allocates 4,096 bytes on the card (`MEM_ALLOC`, a plain handle, not mappable: no program writes a
  font), loads the glyphs (straight, or spread, [section 1](#how-a-psf2-maps-onto-the-card)) and closes the file.
  **Measured, the same steps from a program: 43 ms** (50 the first time).
- **At boot,** only the built-in font, as now. A `FONT` line in `/System/Startup` sets the console's font, loading
  it then; `FONT -P family size` there preloads another (a game that wants its fonts at once). No list of fonts is
  loaded by default: the cache fills with what is used.
- **Kept when closed.** A font whose last user closes it stays on the card, unused, for the next open.
- **Given up, least recently used first, when** a load would take the unused fonts past the budget, the table is
  full, or the card refuses an allocation for room. **Never** a font in use (a process holds it), the console's, or
  `$0200`.
- **The cache gives way to programs.** When the card answers a program's `VID_ALLOC` with `E_MEMORY`, the driver
  frees unused fonts (oldest first) and asks again before it answers `E_NOMEM`. Card memory spent on the cache is
  never memory a program goes without.
- **A changed file:** the cache is keyed by name, not by the file's contents. `FONT -I` and `FONT -R` call
  `FNT_FORGET`, which drops the unused copies of a family so the next open reads the new file; one in use is
  `E_BUSY` and stays.

### The budget in card memory ###

**Recommended: 512 KB for unused fonts, set by `FONT -C kilobytes` (0 to 2,048), most usefully in
`/System/Startup`.** Fonts in use don't count against it: the budget is what the cache may keep, never a refusal.

What uses the card's 8 MB (oo-2's `hw/design.md` and `video-card-hw.md`; the programs' figures are the formats'
arithmetic):

| What | Card memory | Note |
|---|---|---|
| The card's own: the Apple II modes' copy and character set | about 140 KB | `video-card-hw.md`; scan-out's own buffers are block RAM |
| OODOS's console: palette, font, text | 9.5 KB | 512, 4,096 and 4,864 (4,800 in 256-byte units) |
| A program holding the display: its palette and sprite table | 1 KB | |
| A 640 x 480 screen, 8 bits a pixel (bitmap 640) | 300 KB | |
| A 640 x 480 screen at 12 bits (direct 640) | 600 KB; 1.2 MB double-buffered | |
| A tile layer's tiles: 1,024 tiles of 16 x 16 at 8 bits | 256 KB at most | |
| 64 sprites of 64 x 64 at 8 bits | 256 KB at most | |
| A D-Flat program (EDIT, Basic): cells, font, images | 9.6 KB today; 5.6 KB without its font | `dflat.md` |
| **A heavy program** (double-buffered direct 640, full tiles and sprites) | **about 1.7 MB** | the worst the layers can show at once |
| **The font cache, recommended** | **512 KB** | 6.3% of 8 MB |

Even a heavy program running under EDIT and Basic, with the cache full, leaves more than 5 MB free, and the cache
gives way before a program is refused. So the budget isn't about room; it bounds how many fonts the kernel's table
must hold, and 512 KB of cell fonts is exactly its 128 entries.

### How many fonts the card can keep ###

The owner's question: how many fonts can stay on the card so that none goes back to the disk. Each font holds its
glyphs in 256-byte units:

| Budget | Of 8 MB | Cell fonts (any of 8x8-8x16), 4 KB each | Smooth 8x16, 16 KB (later) | 16x16, 8 KB (later) | 12x24, 12 KB (later) | 16x32, 16 KB (later) |
|---|---|---|---|---|---|---|
| 128 KB | 1.6% | 32 | 8 | 16 | 10 | 8 |
| 256 KB | 3.1% | 64 | 16 | 32 | 21 | 16 |
| **512 KB** | **6.3%** | **128** | 32 | 64 | 42 | 32 |
| 1 MB | 12.5% | 256 (the table holds 128) | 64 | 128 | 85 | 64 |
| 2 MB | 25% | 512 (the table holds 128) | 128 | 256 | 170 | 128 |

The owner's set is 13 families; in code page 437's cells of 8 wide and up to 16 high, perhaps 30-40 fonts,
120-160 KB (an estimate: the 310 files include sizes larger than a cell and other encodings): **at 512 KB every font of the
set, and of a user's own, stays on the card from its first use until the machine is restarted.** A disk trip then
happens once per font per session, 43 ms; every later open is a lookup. (The cache doesn't outlive a cold boot:
the kernel's `FREEALL` empties the card, as it must.)

## 5. The calls ##

**Recommended: group `$05`, fonts (`FNT_`), interface 1, the first of the system groups 2.0 left reserved
(`$05`-`$0F`; device groups take `$15` on). `OS_VERSION`'s table already has its place (group 5's version, 0
today).** Fonts are a service of OODOS, not a device a program holds, so none of these needs the display.

| Number | Name | In | Out |
|---|---|---|---|
| `$0500` | `FNT_INFO` | A/Y a block (`FNI_`): +0 its room | +2 the interface (1), +4 fonts held, +6 fonts in use, +8 the console's font, +10 the budget in bytes (4), +14 card memory the fonts hold (4), +18 `FNT_MAX` |
| `$0501` | `FNT_OPEN` | A/Y a block (`FOB_`): +0 its room, +2 the family or a path (a pointer, 3 bytes, +5 0), +6 the width (0: 8), +7 the height (0: 16) | A the font's number; in the block +8 the number, +10 the width, +11 the height, +12 flags (`FNF_LOADED`: read from the file by this call) |
| `$0502` | `FNT_CLOSE` | A a font's number | |
| `$0503` | `FNT_HELD` | A/Y a block (`FHB_`): +0 its room, +2 an index from 0 | +4 the number, +6 the width, +7 the height, +8 the users, +9 flags (built-in, the console's, a path), +10 the name (32 bytes, 0-ended); `E_NOTFOUND` past the last |
| `$0504` | `FNT_CONSOLE` | A a font's number the caller has open, or `$FFFF` to ask | A the console's font before; the console takes a use of its own |
| `$0505` | `FNT_FORGET` | A/Y a family or path | the unused copies dropped; `E_BUSY` if one is in use (it stays) |
| `$0506` | `FNT_CACHE` | A the budget in KB, or `$FFFF` to ask | A the budget before |

- **Errors:** a family or size not installed, `E_NOTFOUND`; a file that isn't a PSF2 OODOS loads (its magic,
  version or glyph size wrong, fewer than 256 glyphs), **a new code, `E_BADFONT` (26)**, since none of the 25 says
  it ([question 6](#12-questions-for-the-owner)); a font larger than a cell, `E_UNSUPP`; the table full of fonts in
  use, `E_FULL`; no room on the card even with the cache emptied, `E_NOMEM`; no video card, `E_NODEV`. A number the
  caller hasn't open (to `FNT_CLOSE`, `FNT_CONSOLE`), `E_NOTFOUND`.
- **The video group, interface 2 to 3:** `VID_LAYER`'s TILE, and `VOP_TEXT`'s font at +6, also take a font's number
  the caller has open (`$0200`-`$027F`). `VOP_TEXT`'s 0 stays the console's font, whichever that is. Before 2.9 a
  number there was `E_NOTFOUND`; it is a value given a meaning, as the freeze allows, found by the video group's
  version 3. A layer must still be a text layer to show a font; on a tile layer a font's number is `E_BADARG`.
- **`FNT_CONSOLE`** names the console's text layer's TILE: at once when no program holds the display, otherwise at
  `VID_CLOSE` (which puts back the console's font as it is then). The console's font stays loaded while it is the
  console's, whoever opened it. Setting `$0200` puts the built-in back. Only a font 8 wide is taken for the console
  (`E_BADARG`): a narrower one would leave gaps between letters.
- **C wrappers in `os.h`:** `fnt_info(struct fnt_info *)`, `fnt_open(const char *family, unsigned w, unsigned h,
  unsigned *font)`, `fnt_close(unsigned font)`, `fnt_held(struct fnt_held *)`, `fnt_console(unsigned font,
  unsigned *was)`, `fnt_forget(const char *family)`, `fnt_cache(unsigned kb, unsigned *was)`, with their structs
  checked against `os.inc` by `tools/os_layout.py` as the others are.
- **What a program does:**

  ```c
  unsigned f;
  if (fnt_open("Gohufont", 8, 14, &f) == 0) {   /* E_NOFUNC before 2.9: keep to font 0 */
      l.tile = f;                               /* a text layer in that font, or VOP_TEXT's +6 */
      ...
      fnt_close(f);                             /* or let the program's end close it */
  }
  ```

## 6. D-Flat, EDIT and Basic ##

**Recommended: D-Flat's port shows the console's font by its number, and copies nothing; Options, Display gains a
Font list; EDIT and Basic save the choice in their text options files.**

- **The port** (`oo2screen.c`): `font()` and its 4 KB surface go. `dfp_open` asks `FNT_CONSOLE` for the console's
  font (or opens the one chosen) and names it as layer 0's TILE. On an OODOS before 2.9 (`E_NOFUNC`) it makes its
  copy as today, so a D-Flat program built for 2.9 still runs on 2.8.
- **What it saves, measured:** 167 ms from every D-Flat program's first screen (EDIT's, Basic's, DFDEMO's 0.9 s
  start), and while each runs, 4 KB of card memory and one of the 32 surfaces. EDIT running Basic running EDIT held
  three copies; now none. **The return from a child** stays as 2.7 made it (some 3 ms to show the kept surfaces):
  the win is at the start, and in a font chosen in one program costing nothing in the next.
- **Display's Font list:** the families and sizes installed (8 wide, any height; read by the port from
  `/System/Fonts` with each header, about 30 ms a font, so a few hundred ms for a large set when the dialog opens:
  estimate), the console's font first and marked; choosing one opens it and shows it at once on layer 0. A font
  shorter than 16 shows in 16-row cells, so the dialog shows only 8x16 fonts unless the owner wants the rest too
  ([question 8](#12-questions-for-the-owner)).
- **Saved:** Basic 2.0 already plans `OPTIONS.TXT` of `NAME=value` lines (oobasic's `docs/basic-ide-2.8.md`,
  section 3), which grows by `FONT=Gohufont 8x14`; a name it doesn't know is ignored and a missing one is the
  default, the console's font. **EDIT** keeps D-Flat's `Edit.cfg`, a byte-for-byte copy of D-Flat's `CONFIG`
  structure, which can't grow without misreading old files; so EDIT gains an `OPTIONS.TXT` of the same form in
  `EDIT.APP` for the font, its other settings staying where they are. With no choice saved, both follow the console's
  font, so `FONT` at the prompt changes them too.
- **Code:** in the port about 400 bytes less (`font()`) and 150 more for the calls (estimate); the Font list about
  1.5 KB in D-Flat's `CODE5` segment beside the Display dialog (estimate; 41 KB free there after Compare, per
  `dflat-compare.md`); the options line about 100 bytes each in EDIT and Basic.

## 7. The shell: `FONT` ##

**Recommended: `FONT`, a program in `SYSTEM:/System/Commands` (it changes no state of the shell's, so it isn't
built in: the shell design's rule), built with the other commands in `oodos2/cmds/`.**

```
FONT                       the installed fonts: family, sizes, which is the console's, which are on the card
FONT family [WxH]          the console's font (WxH 8x16 by default); "FONT OO Term" the built-in again
FONT -L                    the fonts on the card: number, family, size, users, card memory, and the budget
FONT -P family [WxH]       load one now (for /System/Startup)
FONT -C kilobytes          the cache's budget
FONT -I file.PSF family [licence-file]   install: the file as /System/Fonts/family/WxH.PSF, the licence beside it
FONT -R family [WxH]       remove a size, or the family with its folder; not the console's or OO Term's 8x16
```

- **A family's name may hold spaces** (`OO Term`): the last word, if it has the form `WxH`, is the size, and the
  words before it the family, so `FONT OO Term 8x14` needs no quotes.
- **To keep a console font** across restarts, the line `FONT Gohufont 8x14` goes in `/System/Startup`, which the
  shell runs at boot. Nothing else is saved, so there is one place to look.
- **Install** checks the file's header as the kernel would (the size, 256 glyphs) and refuses a family with no
  licence file unless `-I` is given one, so a font never goes on the card without its terms.
- **Output** (an example):

  ```
  SYSTEM:/> FONT
  Family      Sizes                 Licence
  Gohufont    6x11  8x14*           WTFPL
  OO Term     8x14  8x16 (console)* OFL-1.1 (Terminus)
  VGA         8x16                  CC-BY-SA-4.0
  3 families, 5 fonts; * on the card
  ```

- **Size:** about 6 KB of the card's system volume with the shared `cmd.c` and a per-function `os.lib`
  (estimate, from the shell design's figures for DIR).

## 8. The emulator and the web page ##

**Recommended: nothing to change in ooe-6502.** Checked at `df1e86f`: `video_raster.cpp` draws a text layer from its
own TILE handle in card memory (`l.tile + row`, glyph *n* at *n* × 16), and `dp_video.cpp`'s DRAWTEXT reads any
handle's bytes at *n* × 16 for 1-16 rows. Fonts at `$0200` up are plain handles, which the card model already
allocates in 256-byte units and frees; two text layers in two fonts already show correctly there, as
`text-render-path.md` notes. The emulator remains the card's reference for (c2).

- **The Mac app and the web page** run the same card: they gain the fonts as files on `SYSTEM.OOF`, about 5 KB
  each, with no code of their own. The web page's card is the released one, so it carries the curated set's
  licences on its system volume like the Mac app's. Its page's licence footer, which credits the console's font, gains a
  line pointing at `/System/Fonts` for the rest ([section 10](#10-licences)).
- **The SDK** gains `bin/oo2-font` (oocs `sdk/`: a wrapper, the script in `share/oo2/tools/`, as `oo2-mkcard`).

## 9. Smooth, larger and proportional fonts, later ##

**Out of scope for 2.9.** PSF2 has fixed cells only: no width per glyph, no kerning, no grey levels, and the card
draws nothing wider than 8 pixels from a font. Three later steps, in the order the owner is likely to want them.

### Smooth fonts (a later milestone) ###

**Recommended (the owner's direction, 2026-12-11): glyphs at 4 bits a pixel, made on the host from outline fonts
(TrueType, OpenType) with the hinting done there once by FreeType, kept in our own variant of PSF2, and blended
between the foreground and the background by the card where it makes text's pixels. The bitmap fonts, the curated set
among them, stay 1-bit: smoothing a font drawn pixel by pixel only blurs it. No subpixel rendering.**

- **What a glyph is:** 16 levels of coverage a pixel, 0 the background, 15 the foreground, two pixels a byte, the
  left one in the high half (the card's I4 order). A 256-glyph 8x16 font is 64 bytes a glyph, **16 KB** (16 KB on
  the card too: 64 of its 256-byte units); 8x14, 14 KB on disk but 16 KB on the card at 16-row steps, as now.
- **The file:** PSF2's header unchanged in layout, the magic and version 0, with a flag of ours (bit 8, `GREY4`) and
  the bytes-a-glyph field saying height × ⌈width / 2⌉, so the file describes itself and a standard reader that
  checks the glyph size refuses it instead of drawing noise; named `<W>x<H>-4.PSF` beside the 1-bit sizes, with the
  Unicode table as before. `FNT_OPEN` gains a flag asking for a smooth font, and falls back to the 1-bit one.
- **Made on the host, hinted once:** the outline is drawn at the cell's size by FreeType, with the font's own hints
  or FreeType's automatic hinter, its coverage cut to 16 levels, each glyph placed in the cell by its advance and the
  font's ascent; the tool's checks as for bitmap fonts (one advance for every glyph, the 256 codes). The machine
  never sees an outline, and every glyph is drawn exactly once, on the host. FreeType is not in Python's standard
  library, so this is a small C helper, `oo2-smooth`, linked with FreeType and built into the SDK beside the other C
  tools; FreeType's licence (its own BSD-style one, chosen over its GPL option) asks only for a credit, which goes in
  the SDK's `LICENSES/` and oodos's `THIRD-PARTY.md` ([question 14](#12-questions-for-the-owner)). The bitmap path
  stays standard library only.
- **Blended by the card:** text's pixels are made in two places, and each blends where it already works.
  - **A text layer (c2):** the scan-out fetches each text row's glyphs once into its row buffer; with 4-bit glyphs it
    mixes the cell's two colours by the coverage, after the palette has turned them into RGB, three small
    multiplications a pixel in logic. Card memory read for glyphs is four times today's (about 21 fetches a line
    for an 80 x 30 layer instead of about 6, of 335), and the row buffers grow from about 1.5 KB to about 5.3 KB
    each, so about 21 KB of block RAM for two text layers instead of about 6 (estimates from
    `text-render-path.md`'s figures). A text layer then needs a way to say its TILE is 4-bit: a CONFIG bit, a card
    change for oo-2 to decide.
  - **`VOP_TEXT` onto a surface:** the draw engine blends once, when the text is drawn, so the cost falls only when
    text changes. Onto an RGB444 surface it is exact. Onto an I4 or I8 surface the result must be a palette index,
    which is the open question below.
- **The question for the video card:** how a blend lands in a palette picture. The choices: (a) blend after the
  palette, in RGB, where the card makes RGB (a text layer's scan-out; RGB444 surfaces); (b) on an I8 surface, a
  **ramp of palette entries** the program reserves between a foreground and a background (`VOP_TEXT` given the
  ramp's first entry and its length, 4 to 16, and picking the nearest step), which suits a program that draws text
  in a few colour pairs; (c) on an I4 surface, nothing better than the nearest of the 16 colours, so no smooth text
  there. *Recommended: (a) for text layers and RGB444, (b) for I8, (c) refused for I4;* each is the card's design
  (oo-2), raised as [question 15](#12-questions-for-the-owner).
- **No subpixel (ClearType) rendering.** Drawing each of a pixel's red, green and blue parts separately needs to know
  the order and layout of the screen's subpixels. The card drives VGA and DVI at 640 x 480 into monitors no one can
  know: CRTs, which have no fixed subpixels, and LCDs that rescale 640 x 480 to their own grid, which smears any
  subpixel pattern. Grey blending looks right on all of them; subpixel rendering would show coloured fringes on
  most. The owner has ruled it out.
- **The cache** counts a smooth 8x16 font as 16 KB: 32 of them in the 512 KB budget, alongside the 1-bit fonts
  ([the table](#how-many-fonts-the-card-can-keep)).

### Larger fixed fonts ###

9x16 as it is, 12x24, 16x32 (for a 40-column screen in big letters) can be drawn by the card's `VOP_BLIT` with its
`EXPAND` flag, from a 1-bit surface holding the glyphs, a glyph a blit. The files are already PSF2 and the tool writes
them; what is missing is a load into a 1-bit surface laid out for blits (the glyphs in columns, since a surface is at
most 4,096 rows: a 16x32 font is 32 x 4,096 pixels, two columns of 128 glyphs) and a drawing helper. A small
addition to `FNT_OPEN` (a flag asking for that layout) when a program wants it.

### Proportional fonts ###

These belong to a graphics toolkit. If it is LVGL (oo-2's parked `hw/future/gpu-lvgl.md` names `font_load`), LVGL's
own binary font format holds glyphs of any width at 1, 2, 4 or 8 bits a pixel, with advances and kerning, made on
the host by its converter; a toolkit of ours could use a similar layout, glyphs as 1- or 4-bit images with a table of
widths, made by the same host tools from the same sources and blended as smooth fonts are. Either is a format beside
PSF2, kept in the same `/System/Fonts` folders. The manager's table and its cache don't change: such a font is one
more handle with a size.

## 10. Licences ##

**Recommended: each font keeps its licence in its own folder, in the repository and on the card; each is a line in
oodos's `THIRD-PARTY.md`; the card's `NOTICE.TXT` keeps the products' one statement; Terminus goes on the card as
**OO Term**, with its OFL credit and licence beside it; each family's licence checked once when it is taken in.**

**The owner's set** (supplied 2026-12-11): 13 families, 310 BDF files, each with its licence, kept as the durable copy
in the private bucket under `Fonts/BDF/`. The licences, as the coordinator checked them: Terminus, OFL 1.1 with the
Reserved Font Name "Terminus Font"; Neep, GPL 2.0 or later; GNU Unifont, GPL or OFL at the taker's choice, taken
under the OFL; Gohufont, WTFPL; **none of the families but Terminus reserves its name.** The fonts themselves come
into the repository in milestone 1 and 4's branches, not this note's.

- **In the repository:** `fonts/<Family>/` holds the source of each family that goes on the card, as found (BDF,
  PCF or OTB; the bucket's copy is the same bytes), its licence file as found,
  and our `ABOUT.TXT` ([section 3](#3-where-fonts-live)). That is oocs `docs/licensing.md`'s
  rule: third-party things keep their licence where they live. `THIRD-PARTY.md` gains a row a family: what, from
  where (the URL and version), the licence, the folder.
- **On the card:** `/System/Fonts/<Family>/` holds the PSF2 files, `LICENSE.TXT` and `ABOUT.TXT`. No source goes on
  the card (licensing.md: no copying of source onto cards); the repository on GitHub is the source.
- **The tool and the kernel's code** are ours, MIT. A converted font is not ours: it stays under its own licence.

What the licences ask, in plain words:

- **CC BY-SA 4.0** (the VGA font, from the Ultimate Oldschool PC Font Pack): credit the author, name the licence and
  link to it, and say what was changed; anything made *from* the work and shared goes out under the same licence.
  Changing only the file's format, as a medium needs, is allowed by the licence and doesn't count as making a new
  work from it; cutting to 256 glyphs is a selection, which `ABOUT.TXT` says. The credit `oo2/font/README.md` and
  `THIRD-PARTY.md` give it today, for `BOOT.BIN`'s copy, goes with it into the `VGA/` folder on the card once OO Term
  is the built-in.
- **SIL Open Font License 1.1:** a font may be used, changed, bundled and passed on freely, but not sold by itself
  (a card with an operating system on it is a bundle, which is allowed); its copyright notice and licence go with
  every copy; a changed version stays under the OFL. **Reserved Font Names:** a font may reserve its name, and a
  changed version may not then use it without the author's written permission. The OFL's own FAQ says a change of
  format normally counts as a change, and that putting a font into firmware in a new format means choosing a name of
  one's own. **So converting to PSF2 does raise the reserved-name question:** an OFL font that reserves its name is
  shipped under another (the folder's name, and the name in `ABOUT.TXT`), with the original named as its source,
  or with the author's written leave to keep it. Each font's licence says whether it reserves a name (its first
  lines, "with Reserved Font Name ..."); the check is part of taking it in, font by font.
- **Terminus, as OO Term:** Terminus reserves "Terminus Font", and our PSF2 is a Modified Version, so on the card,
  in `FONT`'s list, in EDIT's and Basic's Font lists and in the books it is **OO Term** (the working name;
  [question 10](#12-questions-for-the-owner)). Its folder holds Terminus's `OFL.TXT` unchanged, with its copyright
  line, and an `ABOUT.TXT` saying that OO Term is a modified version of Terminus Font by Dimitar Zhekov, converted to
  PSF2 and cut to code page 437, under the OFL 1.1. The same holds for `BOOT.BIN`'s built-in copy: its credit, in
  `THIRD-PARTY.md` and the font's README, names it the same way. OO Term is an OFL font, not ours: it is never sold
  alone and keeps the OFL.
- **Smooth fonts** made from outline fonts ([section 9](#smooth-fonts-a-later-milestone)) are Modified Versions too
  (drawn, hinted and cut to 16 levels), so the same check applies to each outline font chosen for them.
- **MIT, BSD, X11, WTFPL and public domain** (Gohufont's WTFPL among them): keep the notice with the copy; nothing
  else.
- **GPL 2.0 or later** (Neep): allowed in its own folder by licensing.md's rule. A changed font (our PSF2) goes out
  under the GPL, with the GPL's text beside it on the card (`COPYING`), and its source available: the source is the
  BDF in the public repository, which is what licensing.md already makes the source, so nothing more is done. A
  document or screen drawn with it is not bound by the GPL.
- **GNU Unifont** is offered under the GPL (with its font exception) or the OFL; we take it under the **OFL**, which
  reserves no name for it, and its folder carries the OFL's text.
- **Mixing:** `--fill-boxes` adds glyphs of ours to a font; the result is that font's changed version, under its
  licence (our glyphs given under it). Glyphs are never copied from one third-party font into another, which could
  mix licences that don't agree (CC BY-SA and OFL, say).
- **The products' statement** (licensing.md, "What a product carries") already says third-party components are
  under their own licences, as stated in their source; it doesn't change.

## 11. Tests, milestones and sizes ##

### Tests ###

- **The tool, on the host** (`tools/test_oo2font.py`, a rule in `tools/test-map.txt`): the built-in font from its raw
  bytes to PSF2 and back, byte for byte; a small test font of our own drawn for the purpose, as BDF, and as PCF and
  OTB made from it once and committed as fixtures, all three giving the same PSF2; a glyph outside the cell, a
  proportional font and an unknown registry refused; a 9x16 font cut to 8 and one that can't be; missing glyphs
  reported, `--strict` refusing; `--fill-boxes`' glyphs; the preview PNG read back by its own decoder (zlib).
- **The manager, on the emulator** (`test_oo2_font`, booting a card with a few fonts): open, a second open by the same
  process (the same number, one use), close; a font on a text layer and by `VOP_TEXT`, its glyphs checked in the
  frame; an 8x8 font spread to 16-byte steps (the rows below blank in the frame); the console's font set, kept while
  a program holds the display and shown at its close, `$0200` put back; a process ending with fonts open (`OS_EXIT`,
  Break) leaves them unused; with the budget small, the least recently used unused font given up and a font in use
  or the console's never; a program's large `VID_ALLOC` emptying the cache rather than failing; a file not PSF2
  (`E_BADFONT`), too large a cell (`E_UNSUPP`), a missing family (`E_NOTFOUND`), the table full (`E_FULL`);
  `FNT_FORGET` of a font in use (`E_BUSY`). The video suite's cases that count the kernel's handles count `$0200`.
- **D-Flat:** `test_oo2_dflat`'s cases run unchanged; a new one checks no font surface is made (the handles
  counted) and that Display's Font list changes layer 0's TILE. Basic's suites, in oobasic, at the same commit (the
  cross-repo rule).
- **`FONT`:** its forms, install with and without a licence, remove refusing the console's font, `-L`'s columns.
- **The docs check** holds the group's entries in chapter 3, `os.inc`, `os.h` and the User's Guide's `FONT` together.
- **The Mac app:** each candidate is run in the real app before the owner has it.

### Milestones ###

Each ends with a candidate card the owner tries (oocs `docs/releases.md`, step 0: a card on the assets site's
candidates folder with what to try, run first in the real Mac app).

| # | Branch | What | Candidate: what to try |
|---|---|---|---|
| 1 | `feat/font-tool` | `tools/oo2font.py` (BDF, PCF, OTB, PSF, raw; PSF2 and PNG out) and its tests; `fonts/` with the VGA font and two or three of the owner's first choices, licences and `THIRD-PARTY.md`; `/System/Fonts` on the card; `FONT` listing only | the previews on the Mac; `FONT` on the OO-2 listing them; nothing changes on screen yet |
| 2 | `feat/font-manager` | `font.s`, group `$05`, the video group's interface 3, `E_BADFONT`, `os.inc` and `os.h`, the Programmer's Guide's chapter and entries; `FONT family`, `-L`, `-P`, `-C`; a small demo, `FONTS`, that draws every installed font by `VOP_TEXT` | `FONT Gohufont 8x14` at the prompt, a `FONT` line in Startup, `FONTS`; the console's font back after a program |
| 3 | `feat/font-dflat` | the port without `font()`; Display's Font list; EDIT's `OPTIONS.TXT`; Basic's `FONT=` (in oobasic, its Basic 2.0 milestone 2 or after); `FONT -I` and `-R` | EDIT and Basic in another font, saved and restarted; their start time; install a font made on the Mac with `oo2-font` |
| 4 | `feat/font-set` | the owner's curated set, each licence checked and listed, OO Term's name and credit; the SDK's `oo2-font` (in oocs) | every font of the set in EDIT's list and at the prompt |
| 5 (later) | `feat/font-smooth` | `oo2-smooth` with FreeType (in the SDK); 4-bit fonts in the manager and `FNT_OPEN`'s flag; on the card (oo-2's design first): the 4-bit TILE and the blend in the scan-out and in `VOP_TEXT`; the emulator's model of the same | a smooth font beside its bitmap one, at the prompt and in EDIT, on a CRT-like and an LCD-like window in the Mac app |

The owner's set is in hand, so milestone 1 can start now with two or three of its families; milestone 4 takes the
rest. Milestone 5 waits on the card's answer to [question 15](#12-questions-for-the-owner): it changes oo-2's design,
ooe-6502's model and the card's RTL, not OODOS alone.

### Sizes ###

| Where | Added | In use |
|---|---|---|
| `BOOT.BIN`, code (`font.s`, and `video.s`'s changes) | about 2.5 KB (estimate) of bank 1's 9 KB free | the same, always |
| The kernel's far bank: the table, the opens, the path pool | 5 KB (4,096 + 512 + 512) of about 50 KB free | the same, always |
| The built-in font in `BOOT.BIN` (OO Term 8x16) | 0 (it stays, for a card without `/System/Fonts`) | 4 KB of card memory, as now |
| Card memory, a font | | 4 KB each while held; up to 512 KB of unused fonts by default |
| Card memory, each D-Flat program running | | 4 KB less than today, and one surface less |
| D-Flat's port and the Font list | about 1.25 KB (estimate) | in EDIT's and Basic's banks |
| `FONT.816` | about 6 KB of `SYSTEM.OOF` (estimate) | a program's pages only while it runs |
| A font on `SYSTEM.OOF` | about 5 KB (4,892 measured for 8x16), plus its licence | |
| `oo2font.py` | about 800-1,000 lines (estimate; the BDF core measured at 105) | host only |
| Later: a smooth 8x16 font | about 17 KB of `SYSTEM.OOF` (estimate) | 16 KB of card memory while held or cached |
| Later: the card's 4-bit text path | about 15 KB more block RAM for two text layers (estimate) | the card's own |

### How the figures were measured ###

- **The format:** `psfproto.py`, a scratch prototype of the tool's BDF reader and PSF2 writer (105 lines, not
  committed), wrote a BDF of `oo2/font/vga8x16.bin` (Unicode encodings, by Python's `cp437` codec and the table of
  the PC's pictures), read it back and wrote PSF2: the glyphs from offset 32 are `vga8x16.bin` byte for byte; the
  file is 4,892 bytes with the Unicode table, 4,128 without. Python 3.14 on the host.
- **The times:** a scratch C program (FNTT, in a bundle with the PSF2 beside it) on the oo2 rig's `progcard.img`,
  built by oocc at the test pin from oodos `d69b08b` and run on ooe-6502 `df1e86f` (`ooe-gate.sh`'s build, the kit
  the rig names), timed by `TM_MS`. **Copy:** D-Flat's `font()` as `oo2screen.c` has it, after `VID_OPEN`: 166, 167,
  167 ms. **Load:** `FS_OPEN` of `SYSTEM:/System/Commands/FNT.APP/VGA16.PSF`, a 32-byte read and the header's
  check, `VID_ALLOC` of 4,096 bytes, `VID_FLOAD` of 4,096, `FS_CLOSE`, `VID_FREE`, 8 times: 50 ms the first, then
  42-44; of that, the open and the header 30-36 ms. The emulator's SD card isn't timed as a real one is, so these are
  the emulator's times; the kernel doing the same steps itself would take about as long (estimate).
- **The kernel's room:** the scratch build's `BOOT.map`, its segment list.

A measurement, reported, not pinned.

## 12. Questions for the owner ##

1. **The format:** PSF2 in code page 437's order with its Unicode table; cell fonts 1-8 wide and 1-16 high loaded in
   2.9, each 4 KB on the card; larger ones written by the tool but not loaded until a toolkit draws them?
   *Recommended: yes.*
2. **The tool:** `oo2font` in oodos's `tools/`, MIT, Python's standard library only, reading BDF, PCF, OTB, PSF and
   raw fonts, writing PSF2 and a PNG preview, shipped in the SDK as `oo2-font`? *Recommended: yes.*
3. **Code pages:** code page 437 only in 2.9, others (by a name's suffix and a parameter) later?
   *Recommended: yes.*
4. **Where fonts live:** `SYSTEM:/System/Fonts/<Family>/<W>x<H>.PSF`, `LICENSE.TXT` and `ABOUT.TXT` beside them, a
   family name up to 31 characters, a path for a program's own font? *Recommended: yes.*
5. **The manager and its calls:** in the kernel beside the video driver; group `$05`, `FNT_INFO` to `FNT_CACHE`; a
   font's number its card handle, `$0200` the built-in (OO Term 8x16); `VID_LAYER`'s TILE and `VOP_TEXT` taking an open font (video
   interface 3)? Or the seven calls as video group operations `$100E`-`$1014` instead? *Recommended: group `$05`,
   since none of them needs the display.*
6. **A new error code, `E_BADFONT` (26),** for a file that isn't a font OODOS loads? `E_BADARG` would serve but tells
   a user nothing. *Recommended: yes, the new code.*
7. **The cache:** 512 KB by default, set by `FONT -C` in Startup, least recently used first, giving way to a
   program's allocation, never the console's or one in use? *Recommended: yes.*
8. **D-Flat's Font list:** only 8x16 fonts (shorter ones leave a gap under each line on a text layer), or every
   cell font? *Recommended: 8x16 only; the gap looks like a fault.*
9. **EDIT's choice saved** in a new `OPTIONS.TXT` in `EDIT.APP` (its `Edit.cfg` can't grow), Basic's in its
   planned `OPTIONS.TXT`; with none saved, both follow the console's font? *Recommended: yes.*
10. **Terminus's name:** the converted font is a Modified Version and Terminus reserves "Terminus Font", so it ships
    as a name of ours. Is **OO Term** the name (in `FONT`, the Font lists, the books and the built-in's credit), with
    "a modified version of Terminus Font" in its `ABOUT.TXT`? (Asking its author for written leave to keep the name
    is the other way.) *Recommended: OO Term, and no request; a name of ours is never in doubt.*
11. **Missing box characters:** draw them with `--fill-boxes` (our glyphs, under the font's licence), or keep to
    fonts that have all of code page 437? *Recommended: draw them; many good X11 fonts lack only those, and
    D-Flat's frames need them.*
12. **Milestones:** the four of [section 11](#milestones) for 2.9, each with a candidate you try in the Mac app, and
    smooth fonts as a fifth, later? *Recommended: yes.*
13. **Smooth fonts' form:** 4 bits a pixel, 16 levels, our PSF2 variant (PSF2's header with our `GREY4` flag, files
    `<W>x<H>-4.PSF`), 16 KB a 256-glyph 8x16 font on disk and on the card, only for fonts made from outlines, the
    bitmap fonts staying 1-bit? *Recommended: yes.*
14. **FreeType on the host:** smooth fonts need FreeType, which Python's standard library lacks. A small C helper,
    `oo2-smooth`, linked with FreeType (under its BSD-style licence, credited) and built into the SDK, with the bitmap
    tool staying standard library only? Or Python's `freetype-py`, installed by pip, which the SDK's guide promises
    never to need? *Recommended: the C helper.*
15. **The card's blending** (for oo-2): smooth glyphs mixed after the palette, in RGB, on text layers (the scan-out,
    a CONFIG bit saying the TILE is 4-bit; about 21 KB of block RAM for two text layers instead of about 6, and about
    21 fetches a line instead of 6, estimated) and by `VOP_TEXT` onto RGB444 surfaces; onto I8 surfaces through a
    ramp of palette entries the program reserves and names in the command; refused onto I4? *Recommended: yes;
    the card's design to settle it when its RTL is planned, with the emulator modelling the same.*
16. **No subpixel rendering:** grey blending only, since the monitor's subpixel order behind VGA or DVI at 640 x 480
    can't be known (CRTs have none; rescaling LCDs smear it)? *Recommended: yes, as you said.*
17. **The set's sources:** the 310 BDF files stay in the private bucket as the durable copy, and the families that
    go on the card come into oodos's `fonts/` with their licences (the public repository being their source, as
    licensing.md and the GPL for Neep want), in milestones 1 and 4? *Recommended: yes.*

### The owner's answers (2026-12-11) ###

The owner read the note and took every recommendation: questions 1-17 as recommended. The font manager is built in
OODOS 2.9 by milestones 1-4, each ending with a candidate the owner tries; smooth fonts (milestone 5) follow later,
once the video card's blending is designed.
