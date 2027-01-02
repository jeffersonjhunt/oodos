# 8. Video

The OO-2's video card from a program: group `$10`'s calls ([chapter 3](03-function-reference.md#group-10-video)),
which hand the card to the program in the card's own terms. OODOS adds no graphics library: a surface is the card's
surface, a layer's settings are its registers, a sprite is its 8-byte entry, and drawing is its commands. What OODOS
adds is ownership: one program holds the display at a time, everything it made is its own, and the console's
screen comes back when it is done, however it ends. The card's book is oo-2's `hw/design.md`, "Video"; this chapter
gives what a program needs of it. The design records are
[hw/future/s12b-video.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/future/s12b-video.md) and, for loading a surface from a file,
[hw/future/s12e-loads-events.md](https://github.com/jeffersonjhunt/oodos/blob/059d8b4818349e99e9167eca4d20e20c40bb4d3f/hw/future/s12e-loads-events.md). The video group keeps the rules every device group shares
([chapter 7](07-devices.md#the-rules-every-device-group-shares)): what follows is what is its own.

## The card at boot

OODOS starts the video card itself (the ROM's start is undone: everything the ROM left in card memory is freed).
It makes three things of its own: the **console's palette** (its first 16 entries the PC's text colours, the rest
black), the **console's font** (carried in `BOOT.BIN`: from OODOS 2.8 OO Term 8x16, derived from Terminus Font,
under the SIL Open Font License 1.1, and before it IBM VGA 8x16, the ROM's font, under CC BY-SA 4.0, which a build
may still choose: [oodos2/fonts/README.md](../../oodos2/fonts/README.md); from OODOS 2.9 the font manager's `$0200`, and the console may take
another installed font, [chapter 10](10-fonts.md)) and the **console's text**, 80 by 30 cells (from OODOS 2.12 as many as its font gives: [`CON_SIZE`](03-function-reference.md#os-0109)), on layer 0. The screen
is the main screen's terminal (from OODOS 2.13 there are four, each with its own cells); COM1 is a terminal of its
own, and the kernel's own messages go to both. With no video card, or one that doesn't answer, OODOS says so on COM1 and the
console is COM1's alone; the video group's version stays as it is (6) (a device group's is there whether or not its card is),
`VID_OPEN` and (from OODOS 2.12) `VID_MODE` return `E_NODEV`, and the other calls but `VID_INFO` `E_NOTFOUND`.

[`VID_INFO`](03-function-reference.md#os-1000) says what there is: whether the card is up, who holds the display,
the card's firmware, its memory, its feature bytes, the aperture's place and size, and the card memory free.

## Holding the display

[`VID_OPEN`](03-function-reference.md#os-1001) takes the display. It is **exclusive**: while one program holds it,
any other's `VID_OPEN` (and the holder's own second one) is `E_BUSY`; a program run by the holder (`PROC_RUN`)
can't take it either. Every call but `VID_INFO`, `VID_OPEN` and (from OODOS 2.12) `VID_MODE` needs the caller to hold the display, and is
`E_NOTFOUND` if no one holds it, `E_BUSY` if another program does.

At the open the screen goes to the program blank: both layers off and naming nothing, the sprites off, the border
entry 0, the display on, so the screen shows palette entry 0. The program has a **palette of its own**, a copy of
the console's to start with, and a **sprite table of its own**, every entry off. **The console's lines go on
into the cells** of the program's terminal while it holds the display, and show when the display comes back; only
the kernel's own messages also reach COM1, as they always do. Output a program needs to see *while* it holds the
display goes to the debug channel ([`DBG_WRITE`](03-function-reference.md#os-0600), from OODOS 2.14: [Debugging a
program](02-programs.md#debugging-a-program)), which COM1, COM2 or a file shows at once.

[`VID_CLOSE`](03-function-reference.md#os-1002) gives it back: the console's palette, text and font, scrolled where
they were, the border, layer 1 and the sprites off; the console's output is on the screen again. A program that
ends holding the display gets the same, **however it ends**: `OS_EXIT`, `RTL` from its start, Break, a `BRK` or a
`COP`. Its program's palette and sprite table are freed then.

## Screen modes

From OODOS 2.12 (the video group's interface 4) a program chooses the **screen mode** it draws in. The card lists its
own modes, and OODOS assumes none of them: a program reads the list and picks by size.

- [`VID_MODE`](03-function-reference.md#os-100e) gives one entry of the list: how many there are, which is shown now,
  and the entry itself, the card's: its width and height, its refresh in hundredths of a hertz, its timing, and the
  limits the card keeps in it (direct 640 layers at once, sprites a line). Any program may ask, holding the display
  or not.
- [`VID_OPEN`](03-function-reference.md#os-1001)'s A is the mode: an index into the list, or `VSM_CURRENT` for the
  one shown now. **Entry 0 is the card's default, 640 x 480,** so a program that passes 0, as every program before
  2.12 did, sees no change. The OO-2's card also lists 800 x 600, at 60.32 Hz; the order of the rest is the card's.
- [`VID_SCREEN`](03-function-reference.md#os-100f) changes the mode while the program holds the display. The card
  takes it at the next vertical blank, with the layers' surfaces and scrolls set before it, so a program changes mode
  and sets its layers for the new size together. Nothing else changes.
- [`VID_CLOSE`](03-function-reference.md#os-1002), or the program's end, puts the **console's own mode** back with
  its text, at one vertical blank.

```c
struct vid_mode m;
unsigned i, n = 1, want = 0;

for (i = 0; i < n; i++) {                   /* the list: the 800 x 600 entry, if the card has one */
    vid_mode(i, &m);
    n = m.count;
    if (m.width == 800 && m.height == 600)
        want = i;
}
vid_openm(want);                            /* else entry 0, the card's default */
vid_mode(VSM_CURRENT, &m);                  /* the size to draw for: m.width x m.height */
```

In a mode W x H the layers follow the screen: a text layer shows as many cells as fit, a tile layer W/2 x H/2
doubled, mono, bitmap 640 and direct 640 cover W x H and need a surface at least that size (a smaller one shows
nothing), and bitmap 256 and 512 keep their size, centred with the border round them. Sprites take the mode's units,
and their positions wrap at 2 to the entry's `VMB_SPRWRAP` (1,024 in both of the OO-2's modes). A surface of the
screen's size at 8 bits a pixel is 480,000 bytes at 800 x 600; it fits in card memory, but draw it by commands
rather than through the aperture, which the console shares.

## Surfaces

A **surface** is a block of card memory with a width, a height and a format, made by
[`VID_ALLOC`](03-function-reference.md#os-1003): 1-4,096 pixels each way, in one of

| Format | Name | A pixel |
|---|---|---|
| 1 | `VFMT_I1` | 1 bit, a palette index 0 or 1, the leftmost pixel in a byte's bit 7 |
| 2 | `VFMT_I4` | 4 bits, the left pixel in the high half |
| 3 | `VFMT_I8` | a byte, a palette index |
| 4 | `VFMT_RGB444` | a word, `$0RGB`, no palette (bit 15 transparent) |

**The pitch is promised:** a row is exactly the width times the format's bits, rounded up to 16 bits, and never
padded, so a 320-wide I8 surface's rows are 320 bytes apart and its bytes are its rows with nothing between them
(pitch times height). The card promises it too (oo-2's video card, from firmware 1.1), so a program may count on it
without asking; `VID_ALLOC` still gives it back (`VSB_PITCH`), with the size. `VSF_CLEAR` makes it zeroed. A surface is named by its number, `$0100`-`$011F`, which is the card's handle
for it; there are 32 at once, every program's together (`E_FULL`). A surface is **the program's that made it**: it
names its own surfaces only, and another's (or one of OODOS's) is `E_NOTFOUND`. It is freed by
[`VID_FREE`](03-function-reference.md#os-1004) or at the program's end; `VID_CLOSE` keeps it, unmapped, for the
program to show again after another `VID_OPEN`.

## The palette

256 entries of 12-bit colour, `$0RGB`. [`VID_PALSET`](03-function-reference.md#os-1007) sets a run of them and
[`VID_PALGET`](03-function-reference.md#os-1008) reads them back. A change shows from the next line the card draws.
Entry 0 is transparent in layers and sprites, and shows wherever nothing else does. The program's palette is its
own: the console's comes back at the close untouched.

## Layers

Two background layers, 0 behind 1, each set by [`VID_LAYER`](03-function-reference.md#os-1009): shown or not, its
**CONFIG** byte (a type in bits 2-0 and the `VCF_` bits), the surfaces it reads (**MAP** and **TILE**, surfaces of
the program's or 0; from OODOS 2.9 a text layer's TILE may be a font the program has open, [chapter 10](10-fonts.md)), its scroll (**HSCROLL** and **VSCROLL**, 0-1,023 pixels) and **PALOFS**. `VLB_WHICH` says which of
these a call changes, so a program can scroll without restating the rest. A call checks everything before it writes
anything.

| Type | `VLT_` | MAP | TILE | Shown |
|---|---|---|---|---|
| 0 | `VLT_TEXT80` | the cells: a character, then an attribute (foreground low 4 bits, background high 4), 80 a row | a font, 16 bytes a character | 640 x 480, 8 x 16 cells |
| 1 | `VLT_TEXT40` | the same, 40 a row | a font | doubled across |
| 2 | `VLT_TILE` | the map: a 2-byte entry for each tile | the tiles, 4 or 8 bits a pixel | 320 x 240, doubled |
| 3 | `VLT_BITMAP256` | an I8 surface, at least 256 x 240; with `VCF_WIDE`, at least 320 x 240 | | doubled, centred; with `VCF_WIDE`, 320 x 240 doubled to the whole 640 x 480 |
| 4 | `VLT_BITMAP512` | an I4 surface, at least 512 x 480 | | centred |
| 5 | `VLT_MONO` | an I1 surface, at least 640 x 480 | | 640 x 480 |
| 6 | `VLT_BITMAP640` | an I8 surface, at least 640 x 480 | | 640 x 480 |
| 7 | `VLT_DIRECT640` | an RGB444 surface, at least 640 x 480 | | 640 x 480 |

**Bitmap 256's WIDE** (from OODOS 2.14, on a card whose `VIN_FEATURES` video byte has `VFE_WIDE256`, the OO-2 video
card's firmware 1.1): `VCF_WIDE` (`$08`, the bit that is `VCF_TILE16` on a tile layer) in a bitmap 256 layer's CONFIG
shows 320 pixels across, each doubled, so a 320 x 200 or 320 x 240 picture at a byte a pixel fills the screen across;
everything else is bitmap 256's. Without the feature the bit is ignored, as before. DOOM's screen, in one bank of the
aperture with `VSF_BANK` ([The aperture](#the-aperture)):

```c
struct vid_surface b = { 0, 320, 240, VFMT_I8, VSF_BANK };
struct vid_layer l = { 0, 0, VLW_ON | VLW_CONFIG | VLW_MAP, VLF_ON, VLT_BITMAP256 | VCF_WIDE };
unsigned s;
void *ap;
unsigned char *screen;

vid_alloc(&b, &s);                       /* b.pitch is 320 */
l.map = s;
vid_layer(&l);
vid_map(s, &ap);
screen = ap;                             /* rows 0-199, 64,000 bytes, in one bank */
screen[y * 320u + x] = colour;
```

A bitmap reads its surface row by row at the surface's pitch, and its scroll wraps at the surface's width and
height, so a surface wider or taller than the screen scrolls across it. The surfaces and the scrolls take effect at
the next vertical blank, CONFIG and PALOFS from the next line. Where every layer is transparent the screen shows
palette entry 0; outside a layer's area, the border's colour. The sizes in the table are 640 x 480's; in another
screen mode the layers follow the screen ([Screen modes](#screen-modes)).

## Sprites

64 sprites, each 8, 16, 32 or 64 pixels a side, at 4 or 8 bits a pixel, drawn from a surface of images.
[`VID_DISPLAY`](03-function-reference.md#os-100a) turns them on or off, says whether their FULL bit counts, names
the **image surface** (`VDB_SPRIMG`) and sets the border's colour. [`VID_SPRITES`](03-function-reference.md#os-100b)
writes entries into the program's sprite table, 8 bytes each in the card's layout:

| Byte | What |
|---|---|
| 0-1 | bits 14-0 the image's offset into the image surface, in 256-byte units; bit 15 8 bits a pixel (else 4) |
| 2-3 | X, 10 bits; byte 3 bit 7 FULL: 1 x 1 pixels in 640 x 480 (with `VDF_FULL`), else 2 x 2 in 320 x 240 |
| 4-5 | Y, 10 bits |
| 6 | bits 0-1 the flips; bits 2-3 the depth (0 off, 1 behind both layers, 2 between them, 3 in front); bits 4-7 the collision groups |
| 7 | bits 0-3 the palette offset (4 bits a pixel); bits 4-5 the width (8, 16, 32, 64); bits 6-7 the height |

An image's rows follow one another, the left pixel first. A lower-numbered sprite is in front of a higher one.

## Drawing

[`VID_DRAW`](03-function-reference.md#os-100c) sends one of the card's draw commands with its arguments exactly as
the card takes them, and comes back when the card has done it. The commands, their arguments little-endian:

| `VOP_` | Arguments |
|---|---|
| `VOP_FILL` `$40` | +0 a surface; +2 x; +4 y; +6 the width; +8 the height; +10 the pixel value |
| `VOP_COPY` `$41` | +0 the source surface; +2 x; +4 y; +6 the destination surface; +8 x; +10 y; +12 the width; +14 the height |
| `VOP_BLIT` `$42` | COPY's, then +16 the flags (the operation, a colour key, an I1 source expanded), +17 reserved, +18 the key, +20 the foreground, +22 the background |
| `VOP_LINE` `$43` | +0 a surface; +2 x0; +4 y0; +6 x1; +8 y1; +10 the pixel value |
| `VOP_TEXT` `$44` | +0 a surface; +2 x; +4 y; +6 a font surface, or (OODOS 2.9) a font the program has open (0: the console's font); +8 the font's height; +9 flags; +10 the foreground; +12 the background; +14 the characters' count; +15 the characters |
| `VOP_VSYNC` `$50` | none: it comes back at the start of the next vertical blank |

Each surface a command names must be the program's, but a `VOP_TEXT` font of 0, which OODOS makes the console's
font, and (OODOS 2.9, interface 3) a `VOP_TEXT` font the program has open by
[`FNT_OPEN`](03-function-reference.md#os-0501). The card draws each character 8 pixels wide and the height given
at +8 high: a font's own height ([chapter 10](10-fonts.md#drawing-with-a-font)). A command the card refuses comes back as an error ([errors](#errors)). C has two helpers over it,
`vid_fill()` and `vid_vsync()`:

```c
vid_fill(s, 0, 0, 640, 480, 1);        /* the whole surface entry 1 */
vid_vsync();                           /* the frame after it */
```

## The aperture

The card shows part of its memory in the CPU's address space, **512 KB at `$F00000`-`$F7FFFF`** (banks `$F0`-`$F7`),
the **aperture**. [`VID_MAP`](03-function-reference.md#os-1005) gives the program the address of one of its
surfaces there; the program then reads and writes the surface's bytes as memory, row after row at its pitch. The
contract:

- **Only while the program holds the display**, and only inside the surfaces it mapped: a write anywhere else in the
  aperture is the program's bug, whatever it happens to do.
- **The address holds until the card takes the surface back:** [`VID_UNMAP`](03-function-reference.md#os-1006), a
  draw command that names the surface (the card draws it, then the program maps it again to go on), `VID_CLOSE`, or
  the program's end. A program keeps no address past those: the next `VID_MAP` may give another.
- **The program's stores come before its next command:** the card applies every aperture write before a command sent
  after it, so a program writes pixels and then asks the card to copy them, with nothing between.
- **Room:** OODOS's console holds about 5.5 KB of the aperture (its palette and text). A 640 x 480 I8 screen (300 KB)
  fits; a direct 640 screen (600 KB) doesn't, and is drawn by commands. `VID_MAP` with no room left is `E_APERTURE`:
  unmap a surface first. `VSF_MAPPABLE` places a surface where the aperture reaches from the start; the card moves
  another there at its first `VID_MAP`.
- **One bank: `VSF_BANK`** (from OODOS 2.14, the video group's interface 5, on a card whose `VIN_FEATURES` video byte
  has `VFE_BANK`, the OO-2 video card's firmware 1.1). A surface made with it is mapped at the start of a 64 KB bank of
  the aperture, `$F00000`, `$F10000` ... `$F70000`, whenever the program holds it, so one of 64 KB or less lies wholly
  in that bank and a C pointer reaches all of it by its own arithmetic. It implies `VSF_MAPPABLE`. `VID_MAP` keeps it
  at a bank's start or moves it to one; if no bank's start has room it is `E_APERTURE`, and the surface is never
  placed anywhere else (unmap another surface to make room). On a card without the feature, `VID_ALLOC` with
  `VSF_BANK` is `E_UNSUPP` and makes nothing. A surface larger than 64 KB starts at a bank's start and goes on into
  the next.
- **In C,** a surface without `VSF_BANK` may cross a bank, and a pointer's arithmetic doesn't carry into the bank (it
  wraps within it): reach a byte by its address as an `unsigned long`, then a pointer.

```c
void *ap;
unsigned long row;

vid_map(s, &ap);
row = (unsigned long)ap + 300ul * 640u;                 /* row 300 of a 640-wide I8 surface */
for (i = 0; i < 640; i++)
    *(unsigned char *)(row + i) = 3;
```

## Loading from a file

[`VID_FLOAD`](03-function-reference.md#os-100d) puts a file's bytes into one of the program's surfaces,
at an offset in bytes from its start: an image saved in the surface's format, row after row at its pitch, loads
without passing through the program. The file is one the program has open ([chapter 5](05-files.md)), on any
volume, OOFS or CP/M; the length counts from its position, 0 meaning the rest of the file. OODOS reads it a piece at
a time into a buffer of its own and moves each piece to the card by DMA (the card's MEM_WRITE), so a full screen
(300 KB at 640 x 480, 8 bits a pixel) needs no room in the program. On success the block's `VFB_LENGTH` is the bytes
loaded and the file's position is past them; the surface is taken back from the aperture, as a draw command takes
it.

```c
/* A 640 x 480 I8 picture, saved row by row, into surface s. */
unsigned fh;
unsigned long n;

if (!fs_open("PICS:TITLE.I8", FSO_READ, &fh)) {
    vid_fload(s, fh, 0, 0, &n);        /* offset 0, the whole file; n the bytes */
    fs_close(fh);
}
```

A handle not open, no bytes from the position, a length past the file's end, or a range past the surface are
refused before any byte moves. A read error part way leaves the bytes that came in the surface.

## Rectangles from memory

From OODOS 2.14 (the video group's interface 6) a program moves a rectangle of one of its surfaces to or from its own
memory, the bytes moved by the machine's DMA through the card's data port, not by the CPU:
[`VID_WRITE`](03-function-reference.md#os-1010) writes the rectangle from memory (the card's RECT_WRITE) and
[`VID_READ`](03-function-reference.md#os-1011) reads it into memory (RECT_READ). In memory the rectangle's rows lie one
after another, top first, with nothing between them, each its width in the surface's format: a 320 x 200 frame at a
byte a pixel is 64,000 bytes, and a program that draws a frame in a buffer of its own (DOOM's way) sends it whole with
one call. On the OO-2 that takes about 4 ms, the DMA moving words; through the aperture the CPU stores each byte
itself.

The memory must be the program's own (its segments, a [`MEM_ALLOC`](03-function-reference.md#os-0200) block, its
stack) and below `$F00000`; it may cross banks. The rectangle must lie inside the surface, and on an I1 or I4 surface
start and end on whole bytes. The program waits until every byte has moved; meanwhile other programs run. The surface
is taken back from the aperture, as a draw command takes it.

```c
/* A 320 x 200 frame drawn in the program's own memory, then shown: surface s, 320 x 200 I8. */
static unsigned char frame[64000];

draw(frame);                            /* the program's renderer */
vid_write(s, 0, 0, 320, 200, frame);
vid_vsync();
```

A refusal (a rectangle past the surface's edge, an empty one, memory not the program's) moves no byte.

## Errors

The video group's: `E_APERTURE` (no room in the aperture), `E_NODEV` (no video card, at `VID_OPEN`),
`E_NOTFOUND` (no one holds the display), `E_BUSY` (another holds it), `E_FULL` (32 surfaces), `E_NOTFOUND` (a surface
not the caller's), `E_BADARG` (a block's length or a value out of range). The card's own refusals become:

| The card's status | The error |
|---|---|
| unknown command | `E_UNSUPP` |
| a parameter, a length, a range, a format (not a surface, or the wrong one) | `E_BADARG` |
| no such handle | `E_NOTFOUND` |
| no card memory | `E_NOMEM` |
| busy | `E_BUSY` |
| no aperture room | `E_APERTURE` |
| no answer within a second, or anything else | `E_IO` |

## Not in 2.0

Deferred (after 2.0, an addition): text on a program's own surface beyond what the card draws itself (`VOP_TEXT`);
the video card's interrupts (vertical blank, the line, collisions); and the card's Apple II mode. (Transfers of a
rectangle between a program's memory and a surface by DMA came in OODOS 2.14: [Rectangles from
memory](#rectangles-from-memory).)
