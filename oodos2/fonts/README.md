# The console's fonts

OODOS 2.x's console font is carried in `BOOT.BIN` (`oodos2/kernel/video.s`): 256 characters of code page 437, 8 x 16
pixels, 16 bytes each, the leftmost pixel in bit 7, as the video card's text layer reads it. Which font is a build
choice, `CONSOLE_FONT` (`oodos2/kernel/Makefile`, passed down by `make -C oodos2 card`):

| `CONSOLE_FONT` | Font | Data | Licence |
|---|---|---|---|
| `ooterm` (the default, from OODOS 2.8) | **OO Term 8x16** | [`ooterm/ooterm16.bin`](ooterm/ooterm16.bin), here | SIL Open Font License 1.1 ([OFL.TXT](ooterm/OFL.TXT)) |
| `ibmvga` (the console's to OODOS 2.7) | **IBM VGA 8x16**, the ROM's | [`oo2/font/vga8x16.bin`](../../oo2/font/), oo-2's | CC BY-SA 4.0 ([its credit](../../oo2/font/README.md)) |

`make -C oodos2 card` also puts both on the card as PC Screen Fonts (PSF2, with a Unicode table), as the font
manager's design lays them out ([hw/future/font-manager.md](https://github.com/jeffersonjhunt/oodos/blob/94734d96008a114650a921644519bc495936a29f/hw/future/font-manager.md), section 3): a folder
for each family, the licence and our `ABOUT.TXT` beside the font; and, from OODOS 2.9 (the font manager's milestone
1), three more families, each from its BDF here, as it came, with its licence as it came. `FONT` lists them (its
licence column is each `ABOUT.TXT`'s `Licence:` line); from milestone 2 the kernel's font manager (group `$05`,
`kernel/font.s`) loads them onto the video card, and `FONT family` makes one the console's.

```
SYSTEM:/System/Fonts/
  OO Term/   8x16.PSF  OFL.TXT      ABOUT.TXT   (from ooterm/: ooterm16.bin as PSF2, OFL.TXT, ABOUT.TXT)
  VGA/       8x16.PSF  LICENSE.TXT  ABOUT.TXT   (oo2/font/vga8x16.bin as PSF2 and its licence; vga/ABOUT.TXT)
  Spleen/    8x16.PSF  LICENSE.TXT  ABOUT.TXT   (spleen/: spleen-8x16.bdf; LICENSE, BSD 2-Clause)
  Gohufont/  6x11.PSF  8x14.PSF  LICENSE.TXT  ABOUT.TXT   (gohufont/: gohufont-uni-11.bdf, -14.bdf; COPYING-LICENSE, WTFPL)
  Fixed/     8x13.PSF  LICENSE.TXT  ABOUT.TXT   (fixed/: X11's misc-fixed 8x13.bdf; COPYING, public domain)
```

The three were chosen from the owner's set (13 families, kept privately) for an 8-pixel-wide cell, nearly all of
code page 437's characters, and a licence that lets the card carry them with no condition but their notice: Spleen
(BSD 2-Clause; it lacks codes 10, 11 and 1C, two pointers and a right angle), Gohufont (WTFPL; its 8x14 lacks 10 and
11) and Fixed (public domain; complete). None reserves its name. Their glyphs are unchanged, cut to code page 437,
each `ABOUT.TXT` says so; the rest of the set comes with milestone 4.

## OO Term 8x16

OO Term is derived from **Terminus Font** 4.48 by **Dimitar Toshkov Zhekov**
(<https://terminus-font.sourceforge.net/>), its 8 x 16 medium face, [`ooterm/ter-u16n.bdf`](ooterm/), kept here as it
came. It is a Modified Version under the SIL Open Font License 1.1, which reserves the name "Terminus Font" to the
original, so it has a name of its own (a working name). Its glyphs are Terminus's, unchanged, cut to code page 437's
256 characters: each code's character found in the BDF by Unicode (codes 1-31 and 127 as the PC's graphic symbols,
code 0 blank). It was made by [`tools/oo2font.py`](../../tools/oo2font.py), our own converter (MIT):

```sh
python3 -I tools/oo2font.py --format raw oodos2/fonts/ooterm/ter-u16n.bdf oodos2/fonts/ooterm/ooterm16.bin
```

and `tools/test_oo2font.py` (`tools/check.sh`'s `fonts` step) checks that `ooterm16.bin` is still what that gives.

## Licence

Unlike the rest of this repository (MIT), the fonts in `ooterm/`, `ter-u16n.bdf` and `ooterm16.bin`, and OO Term
wherever it goes (`BOOT.BIN`, `OO Term/8x16.PSF`), are under the **SIL Open Font License 1.1**,
[`ooterm/OFL.TXT`](ooterm/OFL.TXT), Terminus Font's licence file as it came, with its copyright notice: anything that
passes them on passes that file on with them. [`ooterm/ABOUT.TXT`](ooterm/ABOUT.TXT) and
[`vga/ABOUT.TXT`](vga/ABOUT.TXT) are the credits that go on the card beside each font. The other families keep
their own licences in their folders (`spleen/LICENSE`, `gohufont/COPYING-LICENSE`, `fixed/COPYING`), and
[THIRD-PARTY.md](../../THIRD-PARTY.md) lists each. `oo2font.py` is MIT, like the rest.
