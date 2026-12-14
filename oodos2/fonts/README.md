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
for each family, the licence and our `ABOUT.TXT` beside the font; and, from OODOS 2.9 (the font manager's milestones
1 and 4), the rest of the set, each font from its source here, as it came, with its licence as it came.
[`card.txt`](card.txt) lists every file of `/System/Fonts` and where it comes from; `tools/mkfonts.py` makes them
(each font by `tools/oo2font.py`, each licence made ASCII), for the card's build and for the tests' cards alike, and
refuses a family without its licence or `ABOUT.TXT`. `FONT` lists them (its licence column is each `ABOUT.TXT`'s
`Licence:` line); the kernel's font manager (group `$05`, `kernel/font.s`) loads them onto the video card, and
`FONT family` makes one the console's.

```
SYSTEM:/System/Fonts/
  Cozette/   8x13.PSF                       LICENSE.TXT  ABOUT.TXT   (cozette/: cozette.bdf; LICENSE, MIT)
  Fixed/     4x6.PSF 5x7.PSF 5x8.PSF 6x9.PSF 6x10.PSF 6x12.PSF 6x13.PSF 7x13.PSF 7x14.PSF 8x13.PSF
                                            LICENSE.TXT  ABOUT.TXT   (fixed/: X11's misc-fixed; COPYING, public domain)
  Gohufont/  6x11.PSF  8x14.PSF             LICENSE.TXT  ABOUT.TXT   (gohufont/: gohufont-uni-11, -14; WTFPL)
  OO Term/   6x12.PSF  8x14.PSF  8x16.PSF   OFL.TXT      ABOUT.TXT   (ooterm/: Terminus's ter-u12n, ter-u14n, and
                                                                      ooterm16.bin, BOOT.BIN's; OFL.TXT)
  Spleen/    8x16.PSF                       LICENSE.TXT  ABOUT.TXT   (spleen/: spleen-8x16.bdf; BSD 2-Clause)
  Unifont/   8x16.PSF                       LICENSE.TXT  ABOUT.TXT   (unifont/: unifont-15.1.01-cp437.bdf; OFL-1.1.txt)
  VGA/       8x16.PSF                       LICENSE.TXT  ABOUT.TXT   (oo2/font/vga8x16.bin and its licence)
```

### How the set was chosen

The owner's set is 13 families of bitmap fonts in BDF, 310 files with their licences, kept privately. OODOS loads a
cell 8 pixels wide or narrower and 16 high or shorter, in code page 437; so a font of the set is on the card if it
converts to such a cell with nearly all of code page 437's characters (none lacks more than 16), and a licence that
lets the card carry it with no condition but its notice. One face of each size: a family's folder holds one font a
cell, so the regular (medium) face is taken, and the bold, italic, oblique and other variants are left for later.
What came in, and what each lacks (blank on the card):

| Family | Sizes | Source | Lacks | Licence |
|---|---|---|---|---|
| OO Term | 6x12, 8x14, 8x16 | Terminus Font 4.48 (`ter-u12n`, `ter-u14n`, `ter-u16n`) | nothing | OFL 1.1, Reserved Font Name "Terminus Font": hence OO Term |
| Fixed | 4x6, 5x7, 5x8, 6x9, 6x10, 6x12, 6x13, 7x13, 7x14, 8x13 | X11's misc-fixed | 4x6: 01, 02, 08-0C, 0F, 10, 11, 13, 16, 17, 1E, 1F and 7F (pictures); the rest nothing | public domain |
| Gohufont | 6x11, 8x14 | `gohufont-uni-11`, `-14` | 8x14: 10 and 11 (two pointers) | WTFPL |
| Spleen | 8x16 | Spleen 2.3.0 | 10, 11 and 1C (two pointers and a right angle) | BSD 2-Clause |
| Cozette | 8x13 | Cozette 1.300 | nothing | MIT |
| Unifont | 8x16 | GNU Unifont 15.1.01 | nothing | OFL 1.1 (offered under the OFL or the GPL; no reserved name) |

Two need a word on their cells. **Cozette**'s letters are 6 pixels wide, but some of its pictures (codes 01-1F) are
wider, so it is set in an 8 x 13 cell (`--size 8x13`), its letters a pixel in from the left. **Unifont** is a
16 x 16 font for the world's scripts, whose code page 437 characters are all 8 x 16: it is taken at that cell
(`--size 8x16`). Its source here is Unifont's BDF cut to the glyphs of code page 437's characters (and U+FFFD), by Unicode,
the glyphs unchanged, the one font here not kept whole: the whole is 9 MB, of which the card takes 4 KB. The PSF2 is
the same either way. The whole font is at <https://unifoundry.com/unifont/>.

Left out, and why:

| Family | Why |
|---|---|
| Neep (and its Modd and Alt faces) | its ISO 8859-1 faces lack 105 of code page 437's characters, the box drawing and the pictures among them (its licence, GPL 2.0 or later, would have been no bar); its ISO 8859-2, -9 and -15 faces are in encodings the tool doesn't read, and hold no more |
| Tamzen (and its Powerline faces) | lacks 116 of code page 437's characters (the Powerline faces 254) |
| ProggyFonts | Latin-1 only: lacks 105; WebbyCaps and WebbySmall are proportional |
| Kakwafont | Latin-1 only: lacks 105 |
| M+ bitmap | its fixed faces (`mplus_f`) and Gothic 5x11 Latin-1 only (lack 105); the rest proportional or JIS X 0208 |
| Shinonome | its Latin faces lack 105 or more; the rest JIS X 0201 or 0208; 9x18 and wider too large |
| Scientifica | proportional (its pictures and box characters are wider than its letters) |
| Spleen 5x8 and 6x12 | each lacks 92 (Spleen's 8x16 is on the card) |
| Gohufont's Latin-1 faces (`gohufont-11`, `-14`) and its 22- and 28-pixel faces | Latin-1 only (lack 105), the `-uni` faces on the card being their fuller form; 12x22 and 16x28 too large |
| Fixed's bold and oblique faces (6x13B, 7x13O and others) | variants (one face a size); each also lacks 70 or more |
| Terminus's bold and VGA-like faces (`b`, `v`) | variants (one face a size) |
| Every font wider than 8 or taller than 16 (Terminus 10x18 to 16x32, Spleen 12x24 and up, Fixed 9x15 and up, Cozette's HiDPI face, Unifont's Japanese and sample faces, and the rest) | OODOS 2.9 doesn't load them |

Drawing the box characters a font lacks (`oo2font --fill-boxes`) would leave each Latin-1 family still lacking 57
(the pictures, the Greek letters, the mathematics), so none is filled in. Their glyphs are unchanged, cut to code
page 437, each `ABOUT.TXT` says so.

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

Unlike the rest of this repository (MIT), the fonts in `ooterm/`, the Terminus BDFs and `ooterm16.bin`, and OO
Term wherever it goes (`BOOT.BIN`, `OO Term/*.PSF`), are under the **SIL Open Font License 1.1**,
[`ooterm/OFL.TXT`](ooterm/OFL.TXT), Terminus Font's licence file as it came, with its copyright notice: anything that
passes them on passes that file on with them. [`ooterm/ABOUT.TXT`](ooterm/ABOUT.TXT) and
[`vga/ABOUT.TXT`](vga/ABOUT.TXT) are the credits that go on the card beside each font. The other families keep
their own licences in their folders (`spleen/LICENSE`, `gohufont/COPYING-LICENSE`, `fixed/COPYING`,
`cozette/LICENSE`, `unifont/OFL-1.1.txt`, with Unifont's `COPYING` saying it is offered under either licence), and
[THIRD-PARTY.md](../../THIRD-PARTY.md) lists each. `oo2font.py` is MIT, like the rest.
