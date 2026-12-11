# Third-party material

Everything not listed here is the project's own, under [LICENSE](LICENSE) (MIT). Each entry keeps its licence and
notes in its folder.

| What | From | Licence | Folder |
|---|---|---|---|
| D-Flat 20, Al Stevens's text-mode window library, ported to the OO-2 | Dr. Dobb's Journal (1991-1995), by way of [ercanersoy/D-Flat](https://github.com/ercanersoy/D-Flat) `70a7485` | Public domain; kept here under oodos's MIT licence, with credit to Al Stevens and Dr. Dobb's Journal ([NOTICE](oodos2/dflat/NOTICE)) | [`oodos2/dflat/`](oodos2/dflat/) |
| FreeDOS Edit 0.7d, the editor `EDIT.APP` | [FDOS/edit](https://github.com/FDOS/edit) `4ed5d50` | GNU GPL v2 ([COPYING](oodos2/edit/COPYING), [NOTICE](oodos2/edit/NOTICE)); `EDIT.APP` as a whole is GPL v2 | [`oodos2/edit/`](oodos2/edit/) |
| Terminus Font 4.48's 8x16 medium face (`ter-u16n.bdf`), as **OO Term 8x16**, the console font from OODOS 2.8, in `BOOT.BIN` and the card's `/System/Fonts/OO Term/8x16.PSF`: a Modified Version, its glyphs chosen and ordered as code page 437 and converted by `tools/oo2font.py`, so not called Terminus | Terminus Font by Dimitar Toshkov Zhekov, <https://terminus-font.sourceforge.net/> | SIL Open Font License 1.1 ([OFL.TXT](oodos2/fonts/ooterm/OFL.TXT), [notes](oodos2/fonts/README.md)) | [`oodos2/fonts/ooterm/`](oodos2/fonts/ooterm/) |
| IBM VGA 8x16, the ROM's font, the console font to OODOS 2.7 and `CONSOLE_FONT=ibmvga`'s, and the card's `/System/Fonts/VGA/8x16.PSF` (with its credit in `oodos2/fonts/vga/ABOUT.TXT`) | The Ultimate Oldschool PC Font Pack v2.2 by VileR (<https://int10h.org/oldschool-pc-fonts/>), by way of oo-2 | CC BY-SA 4.0 ([LICENSE-CC-BY-SA-4.0.txt](oo2/font/LICENSE-CC-BY-SA-4.0.txt), [credit](oo2/font/README.md)) | [`oo2/font/`](oo2/font/) |
| GW-BASIC's licence, for the OO-1 card's `GWBASIC.COM` (built in the oobasic repository, which holds the code) | Microsoft GW-BASIC (1983), <https://github.com/microsoft/GW-BASIC> | MIT, Microsoft's notice ([GWBASIC.LICENSE](oodos/card/GWBASIC.LICENSE)) | [`oodos/card/`](oodos/card/) |

OODOS 2.x's card takes OOBASIC and its IDE, `BASIC.APP`, from the oobasic repository at a pin (oobasic's own
THIRD-PARTY.md lists what they hold); OOBASIC's licence goes on the card as `LICENSE.TXT`
([`oodos2/card/license.txt`](oodos2/card/license.txt)), and `BASIC.APP`'s bundle carries oobasic's `LICENSE` as
`LICENSE.TXT` and D-Flat's NOTICE, with this repository's LICENSE, as `DFLAT.TXT`.
