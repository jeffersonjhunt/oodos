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
for each family, the licence and our `ABOUT.TXT` beside the font. Nothing reads them yet (OODOS 2.9).

```
SYSTEM:/System/Fonts/
  OO Term/   8x16.PSF  OFL.TXT      ABOUT.TXT   (from ooterm/: ooterm16.bin as PSF2, OFL.TXT, ABOUT.TXT)
  VGA/       8x16.PSF  LICENSE.TXT  ABOUT.TXT   (oo2/font/vga8x16.bin as PSF2 and its licence; vga/ABOUT.TXT)
```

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
[`vga/ABOUT.TXT`](vga/ABOUT.TXT) are the credits that go on the card beside each font. `oo2font.py` is MIT, like the
rest.
