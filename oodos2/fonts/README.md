# The console's fonts

OODOS 2.x's console font is carried in `BOOT.BIN` (`oodos2/kernel/video.s`): 256 characters of code page 437, 8 x 16
pixels, 16 bytes each, the leftmost pixel in bit 7, as the video card's text layer reads it. Which font is a build
choice, `CONSOLE_FONT` (`oodos2/kernel/Makefile`, passed down by `make -C oodos2 card`):

| `CONSOLE_FONT` | Font | Data | Licence |
|---|---|---|---|
| `ooterm` (the default, from OODOS 2.8) | **OO Term 8x16** | [`ooterm16.bin`](ooterm16.bin), here | SIL Open Font License 1.1 ([OFL.TXT](OFL.TXT)) |
| `ibmvga` (the console's to OODOS 2.7) | **IBM VGA 8x16**, the ROM's | [`oo2/font/vga8x16.bin`](../../oo2/font/), oo-2's | CC BY-SA 4.0 ([its credit](../../oo2/font/README.md)) |

`make -C oodos2 card` also puts both on the card as PC Screen Fonts (PSF2, with a Unicode table), each with its licence
beside it, for the font manager (OODOS 2.9): `SYSTEM:/System/Fonts/OOTERM16.PSF` and `OOTERM16.TXT`,
`IBMVGA16.PSF` and `IBMVGA16.TXT`. Nothing reads them yet.

## OO Term 8x16

OO Term is derived from **Terminus Font** 4.48 by **Dimitar Toshkov Zhekov**
(<https://terminus-font.sourceforge.net/>), its 8 x 16 medium face, `ter-u16n.bdf`, kept here as it came. It is a
Modified Version under the SIL Open Font License 1.1, which reserves the name "Terminus Font" to the original, so it
has a name of its own. Its glyphs are Terminus's, unchanged, chosen and ordered as code page 437: each code's
character found in the BDF by Unicode (codes 1-31 and 127 as the PC's graphic symbols, code 0 blank). It was made by
[`tools/fontconv.py`](../../tools/fontconv.py), our own converter (MIT):

```sh
python3 -I tools/fontconv.py oodos2/fonts/ter-u16n.bdf oodos2/fonts/ooterm16.bin
```

and `tools/test_fontconv.py` (`tools/check.sh`'s `fonts` step) checks that `ooterm16.bin` is still what that gives.

## Licence

Unlike the rest of this repository (MIT), the fonts here, `ter-u16n.bdf` and `ooterm16.bin`, and OO Term wherever it
goes (`BOOT.BIN`, `OOTERM16.PSF`), are under the **SIL Open Font License 1.1**, [OFL.TXT](OFL.TXT), Terminus Font's
licence file as it came, with its copyright notice: anything that passes them on passes that file on with them.
`fontconv.py` is MIT, like the rest.
