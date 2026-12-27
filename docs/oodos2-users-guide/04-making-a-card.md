# 4. Making a card

A card for OODOS 2.x is an SD card formatted FAT, as a PC formats it, holding `BOOT.BIN`, `TERM.BIN` (from 2.11),
`OOFS.BIN` and `SYSTEM.OOF` ([chapter 1](01-starting.md#the-card)). `SYSTEM.OOF` is an OOFS volume made on a host by oofs's own
tools, `mkfs.oofs` and `oofs`; the decision is the owner's of 2026-12-04
([hw/future/oodos2.md, D6](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#d6-the-shell-the-loader-and-the-users-view)).

## What SYSTEM.OOF holds

| Path | What |
|---|---|
| `/System/SHELL.816` | the shell, which OODOS runs at boot (type `X816`) |
| `/System/Startup` | the shell's commands at boot ([chapter 2](02-volumes-and-programs.md#startup); type `TEXT`) |
| `/System/Environment` | from OODOS 2.15, the variables every shell OODOS starts sets ([chapter 2](02-volumes-and-programs.md#environment); type `TEXT`): comments and `PATH=.;SYSTEM:/System/Commands`, the folders the shell looks in for a program ([chapter 2](02-volumes-and-programs.md#path)), unless `--environment` gives another |
| `/System/Commands/` | programs and bundles beyond the built-ins, found by name from anywhere (the card's `PATH` names it): from OODOS 2.8, the shell's commands that are programs (`COPY.816`, `DATE.816`, `DELETE.816`, `DIR.816`, `HELP.816`, `INFO.816`, `KILL.816`, `MKDIR.816`, `MOUNT.816`, `MOVE.816`, `RENAME.816` (`MOVE.816` again), `SETTYPE.816`, `TIME.816` (`DATE.816` again), `TREE.816`, `TYPE.816`, `UNZIP.816` and `ZIP.816`; from 2.9, `FONT.816`, and `FONTS.816`, which shows every installed font on the screen, a page at a time; from 2.10, `CARDS.816`); from OODOS 2.3, [OOBASIC](05-oobasic.md), `OOBASIC.816`, with its licences, `LICENSE.TXT` (and to 2.7 its font's, `LICENSE-FONT.TXT`: from 2.8 it draws with the console's font and carries none); from 2.5, [EDIT](06-edit.md), the bundle `EDIT.APP`; from 2.7, [BASIC](07-basic.md), the IDE, the bundle `BASIC.APP` |
| `/System/Help/` | from OODOS 2.8, the help that isn't in a bundle, for [`HELP`](03-commands.md#sh-help): `OODOS.HLP`, the system's, made from this book's chapters 1-4 when the card is made (`tools/ug2help.py`, then `oodos2/dflat/mkhelp.py`); a program that isn't a bundle may put its own `NAME.HLP` here |
| `/System/Fonts/` | from OODOS 2.8, the console's two fonts as PC Screen Fonts (PSF2), a folder for each family, each with its licence and an `ABOUT.TXT` beside it: `OO Term/8x16.PSF`, OO Term 8x16, the console's (`OFL.TXT`), and `VGA/8x16.PSF`, IBM VGA 8x16, the ROM's (`LICENSE.TXT`); from 2.9, OO Term's `6x12.PSF` and `8x14.PSF` too, and five more families, `Spleen/8x16.PSF`, `Unifont/8x16.PSF`, `Gohufont/6x11.PSF` and `8x14.PSF`, `Cozette/8x13.PSF`, and `Fixed/` with ten sizes from `4x6.PSF` to `8x13.PSF` (each with `LICENSE.TXT`), which [`FONT`](03-commands.md#sh-font) lists and makes the console's ([below](#adding-commands-and-volumes)) |
| `/Demos/` | BASIC programs to try ([chapter 5](05-oobasic.md#programs-to-try); OODOS 2.3) |

## Building one

From a checkout of the oodos repository, with oocc's repository (`OOCC_REPO`, `~/workspace/oocc`; the build makes
the C compiler and assembler from it the first time), make and a host C compiler:

```
make -C oodos2 card
```

builds each piece and writes **`oodos2/build/card/oodos2.img`**, the whole card, with `SYSTEM.OOF` beside it. It
takes oofs from its git repository (`OOFS_REPO`, `~/workspace/oofs` unless given) at the version the tests use:
OOFS format version 1, oofs's tag `format-1`, the format OODOS 2.0 reads and writes (a volume of version 0 is
refused). It takes OOBASIC the same way, from `OOBASIC_REPO` (`~/workspace/oobasic`); `OOBASIC_SRC=dir` builds a working
tree of it instead. `CONSOLE_FONT=ibmvga` gives the console the ROM's font, IBM VGA 8x16, as before OODOS 2.8,
in place of OO Term 8x16.
`STARTUP=file` puts that file as `/System/Startup` (the default, `oodos2/card/startup.txt`, from OODOS 2.13 sets the console to 800x600 with `MODE 1` and the VGA font with `FONT VGA`; delete or change those lines to keep 640x480 and OO Term); `SIZE=32M` makes `SYSTEM.OOF`
bigger than its 16 MB (2 MB before OODOS 2.16); `OUT=dir` writes elsewhere.

Write the image to a card with any raw writer (on Linux, `dd if=oodos2.img of=/dev/sdX bs=1M`, the card's device),
or give it to the emulator's SD slot. The card is then an ordinary FAT card: a PC can add files to it. The image is
at least 128 MB (from OODOS 2.15), FAT16 with 4 KB clusters, most of it free, so write it to a card of 128 MB or
more; a card larger than the image keeps only the image's 128 MB for its FAT volume.

## Adding commands and volumes

`tools/mksyscard.py` is what `make card` runs, and takes more:

```
python3 -I tools/mksyscard.py --mkfs mkfs.oofs --oofs oofs --boot BOOT.BIN [--term TERM.BIN] --oofsbin OOFS.BIN \
    --shell SHELL.816 [--startup FILE] [--environment FILE] [--command NAME=PATH ...] [--text TO=PATH ...] [--file NAME=PATH ...] \
    [--data TO=PATH ...] [--fonts DIR] [--size SIZE] [--sysoof OUT.OOF] OUT.IMG
```

- `--term TERM.BIN` names the screen's terminal (OODOS 2.11); without it, the `TERM.BIN` beside `--boot`'s
  `BOOT.BIN` goes on the card, as the kernel's build makes the two together. A `TERM.BIN` from another build is
  refused at boot.
- `--environment FILE` puts that file as `/System/Environment` (OODOS 2.15); without it, the file has comments and
  the line `PATH=.;SYSTEM:/System/Commands`. A file given should set `PATH` too, or the shell finds no program by
  name.
- `--command NAME=PATH` puts a program in `/System/Commands` as `NAME`: a `.816` file (given the type `X816`), or a
  folder, which goes in as a bundle with everything in it (`--command TOOL.APP=dir`, run as `TOOL`).
- `--text TO=PATH` puts an ASCII text file on `SYSTEM.OOF` at `TO` (`--text Demos/TUNE.BAS=tune.bas`), its folders made
  and its lines ended by CR and LF, as OOBASIC wants a program's.
- `--data TO=PATH` puts any file on `SYSTEM.OOF` at `TO`, byte for byte, its folders made (a font, say, as below).
- `--fonts DIR` puts `DIR`'s folders in `/System/Fonts`, a font family each, as `tools/mkfonts.py` makes them (what
  `make card` gives it).
- `--file NAME=PATH` puts a file on the card's FAT side: another OOFS volume, say, for Startup to mount. Make one
  with `mkfs.oofs -s 1M -L Work WORK.OOF`, fill it with `oofs WORK.OOF cp file :name`, then give it as
  `--file WORK.OOF=WORK.OOF` and add `MOUNT WORK: WORK.OOF` to Startup.
- `--sysoof OUT.OOF` keeps a copy of the card's `SYSTEM.OOF` there too.

A volume's files can also be changed later, on a PC, with the card's `SYSTEM.OOF` copied off and back:
`oofs SYSTEM.OOF cp prog.816 :System/Commands/prog.816`, then `oofs SYSTEM.OOF settype System/Commands/prog.816
X816`.

**Fonts.** A font on the card is a PC Screen Font, version 2 (PSF2), as Linux's console uses: a 32-byte header, then
256 glyphs in code page 437's order (glyph *n* draws code *n*), then a table saying which Unicode character each
glyph is. It goes in `SYSTEM:/System/Fonts/<Family>/<W>x<H>.PSF`, the family's licence and an `ABOUT.TXT` beside it,
whose `Licence:` line [`FONT`](03-commands.md#sh-font) shows. OODOS 2.9 uses fonts of cells up to 8 pixels wide and
16 high.

**`tools/oo2font.py`** makes one, on any computer with Python 3.9 or later (macOS's and Linux's own; nothing to
install). It reads BDF, PCF, OTB and PSF fonts (gzipped too), or raw glyphs (`--raw 8x16`), takes the 256
characters of code page 437 by their Unicode values, checks that each fits the cell, and writes the PSF2 and, with
`--preview`, a picture of the 256 to look at:

```
python3 -I tools/oo2font.py --preview spleen.png spleen-8x16.bdf 8x16.PSF
```

It says what it did: the characters the font lacks (left blank, or refused with `--strict`), what it cut, and a
cell too large for OODOS 2.9. `--fill-boxes` draws the box and block characters a font lacks, so that EDIT's and
Basic's frames still show. A 9-pixel-wide font (the VGA's) is made 8 wide when its ninth column holds nothing of
its own. `--size WxH` chooses the cell, or an OTB's size; `--name` the name in the picture. Put the file on the card
with `mksyscard.py`'s `--data "System/Fonts/My Font/8x16.PSF=8x16.PSF"`, with its licence beside it. The tool's
own text, `python3 tools/oo2font.py --help`, says the rest.

**Partitions** aren't used: the card is one FAT file system, and OODOS's volumes are files in it. A partition map, so
that an OOFS volume could have a partition of its own, waits until after 2.0 (the owner, 2026-12-04;
[hw/future/fs.md](https://github.com/jeffersonjhunt/oodos/blob/dd33f9813d166f236aaac80e2c6134e8dec27a6b/hw/future/fs.md#open-questions)).
