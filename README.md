One Off DOS (OODOS)
===================

OODOS is the One Off computers' operating system, in two lines. **OODOS 1.x** (tag `v1.0`) is the OO-1's: a CP/M 3
of our own for the OO-1's W65C02S, with OOLIB (the services for games and devices: the screen, sound, timing,
input, DMA), OOUI (windows and controls) and the books that describe them, the OODOS Programmer's Guide and User's
Guide. **OODOS 2.x**, on main, is the OO-2's: a preemptive system for its W65C816S, with its shell, its commands,
EDIT, the OOFS file system and the 2.x Programmer's and User's Guides.

Writing a program for it? Read [AGENTS.md](AGENTS.md) first; the books are in [docs/](docs/README.md).

## What's here

| Path | What |
|---|---|
| [`oodos/sys/`](oodos/sys/) | OODOS.SYS: common memory, the BDOS, the CCP, the BIOS |
| [`oodos/ldr/`](oodos/ldr/) | OOLDR, the loader (`/BOOT.BIN` on the card) |
| [`oodos/utils/`](oodos/utils/), [`oodos/rsx/`](oodos/rsx/) | the transient utilities (`DIR`, `PIP`, `SYSINFO`, ...) and the RSXs |
| [`oodos/lib/`](oodos/lib/) | OOLIB's linked library |
| [`oodos/ui/`](oodos/ui/), [`oodos/uiprog/`](oodos/uiprog/) | OOUI: `OOUI.BNK` and its program part |
| [`oodos/include/`](oodos/include/), [`oodos/cfg/`](oodos/cfg/), [`oodos/tools/`](oodos/tools/) | what a program builds with: `oodos.inc`, the link configs, the 65C816 rules gate, `make_card.sh` |
| [`oodos/test/`](oodos/test/) | the tools' tests and the BDOS's model test |
| [`oo1/`](oo1/MANIFEST) | the OO-1's register map: a frozen copy of oo-1 v1.0's `backplane.inc` and `oohw/` |
| [`oo2/`](oo2/MANIFEST) | the OO-2's register map for OODOS 2.x: copies of oo-2's `backplane.inc` and its ROM's `bios.inc` (the boot record's names), refreshed by `tools/oo2_refresh.py` |
| [`oodos2/kernel/`](oodos2/kernel/) | OODOS 2.x's kernel, `BOOT.BIN` for the OO-2's ROM to boot, and (2.11) `TERM.BIN`, the screen's terminal its link makes too, which the kernel loads into bank 3 (stages S2, [hw/future/s2-boot.md](https://github.com/jeffersonjhunt/oodos/blob/2ca339765b8b4c90b0650880a84f21a685e61eef/hw/future/s2-boot.md), and S3, interrupts, time and memory, [hw/future/s3-irq-mem.md](https://github.com/jeffersonjhunt/oodos/blob/881afe3b31eb5caff1716a2d7788f705164f5136/hw/future/s3-irq-mem.md)); `tools/mkcard.py` puts it on a test card |
| [`oodos2/shell/`](oodos2/shell/), [`oodos2/Makefile`](oodos2/Makefile) | OODOS 2.x's shell, `SHELL.816` (stage S8, [hw/future/s8-shell.md](https://github.com/jeffersonjhunt/oodos/blob/a6404e9b7d788962a1b49dbe3af94ade737aaff6/hw/future/s8-shell.md)); `make -C oodos2 card` builds a bootable card (`tools/mksyscard.py`); its book is the [2.x User's Guide](docs/oodos2-users-guide/README.md) |
| [`oodos2/cmds/`](oodos2/cmds/) | the shell's commands that are programs (`DIR.816`, `COPY.816`, `FONT.816`, ...), in `/System/Commands` on the card |
| [`oodos2/edit/`](oodos2/edit/), [`oodos2/dflat/`](oodos2/dflat/) | `EDIT.APP`, the editor (GPL v2, below), and D-Flat, the text-mode window library it and Basic are built on |
| [`oodos2/fs/`](oodos2/fs/) | `OOFS.BIN`: the file calls, oofs's liboofs (at `OOFS_PIN`), the CP/M driver and the `.816` loader, built by oocc |
| [`oodos2/include/`](oodos2/include/), [`oodos2/lib/`](oodos2/lib/) | what a 2.x program builds with: `os.inc` (ca65) and `os.h` (C), and `os.lib`, the C wrappers |
| [`oodos2/fonts/`](oodos2/fonts/README.md), [`oodos2/card/`](oodos2/card/) | the console's font and the card's fonts, each family with its licence; the card's notice and OOBASIC's licence text |
| [`test/`](test/) | the 1.x emulator rig (`oodos_rig.h`), the books' examples suite, and the test cards (`test/sd/`) |
| [`test/oo2/`](test/oo2/) | OODOS 2.x's tests on the emulator, built against ooe-6502's test API; the kernel's allocator run on the host in the API's 65816 core |
| [`docs/`](docs/README.md) | the [Programmer's Guide](docs/oodos-programmers-guide/README.md) and the [User's Guide](docs/oodos-users-guide/README.md) for 1.x, the [2.x Programmer's Guide](docs/oodos2-programmers-guide/README.md) and the [2.x User's Guide](docs/oodos2-users-guide/README.md), [OODOS 2.0's freeze](docs/oodos2-freeze.md), their examples and their check |
| [`hw/`](https://github.com/jeffersonjhunt/oodos/tree/95825e29242bea3655b0fb0892f8e4cfeeef03b0/hw) | the design record, out of the tree since 2026-12-13 (planning moved to Gitea) and kept in git history: [oodos.md](https://github.com/jeffersonjhunt/oodos/blob/36bb1093899a2d28f4acb20d1d5f072784475411/hw/oodos.md), [oolib.md](https://github.com/jeffersonjhunt/oodos/blob/1f5fadd927106409034f85832c47425d6c7a916b/hw/oolib.md), [ooui.md](https://github.com/jeffersonjhunt/oodos/blob/150b955dab62f3a60d903e0b618132c74bcc095c/hw/ooui.md), the memory map, the file system's design; OODOS 2.0's freeze is now [docs/oodos2-freeze.md](docs/oodos2-freeze.md), and GW-BASIC's pass against IBM's manual [test/gwbasic-ibm-pass.md](test/gwbasic-ibm-pass.md) |
| [`CHANGELOG.md`](CHANGELOG.md) | each release, newest first |

The BASIC on the cards is the oobasic repository's: OOBASIC, an altered version of Microsoft's GW-BASIC, and on the OO-2's
card its IDE, `BASIC.APP`, built on this repository's D-Flat. The OO-2's card takes them at the commit `OOBASIC_PIN`
names ([test/oo2/CMakeLists.txt](test/oo2/CMakeLists.txt)), the OO-1's at its tag `oobasic-1.0`
([make_card.sh](oodos/tools/make_card.sh)), by `git archive` from `OOBASIC_REPO`, `~/workspace/oobasic` by default.

## Building

Needs oocc's ca65, ld65 and ar65, at `OOCC_PIN` ([tools/toolchain/oocc.sh](tools/toolchain/oocc.sh) builds them the
first time, from the forge: a C compiler and make), and Python 3. OODOS 1.x's programs were built by the stock cc65
until oodos issue 279 (1.0 by ca65 V2.18), and oocc's tools make the same bytes; OODOS 2.x's build, the kernel among
it, is oocc's too ([below](#the-oo-2s-tests)). A C program for OODOS 1.x alone still needs a stock cc65
([oodos/README.md](oodos/README.md#building-a-program)): no check builds one.

```sh
make -C oodos all utils     # the utilities, the RSXs, OOLIB, OOUI and the examples, through the 65C816 rules gate
make -C oodos/sys           # oodos/sys/build/OODOS.SYS and the system's test programs
make -C oodos/ldr           # oodos/ldr/build/BOOT.BIN
```

Each takes `BUILD=dir`. Any ld65 warning fails the build, and so does a program that breaks the 65C816 rules.
`oodos/tools/make_card.sh` builds a bootable card (it needs Docker and cpmtools in its container); a program of
your own builds as [AGENTS.md](AGENTS.md#building-and-testing-a-program) says.

## Checking it

```sh
tools/check.sh changed      # a branch, once, at its end: what its changes choose (tools/test-map.txt)
tools/check.sh NAME...      # the quick steps and the steps and suites named (what `changed --list` prints)
tools/check.sh              # a release: everything
```

`changed` picks the steps and the OO-2 suites from the paths the branch changed; a path with no rule in
[`tools/test-map.txt`](tools/test-map.txt) fails it. The whole check runs the checks that need nothing but oocc and Python, and fails if any fails: the builds above
and OODOS 2.x's kernel, `make -C oodos/sys check`, the BDOS model's own tests with its RAM card
(`oodos/test/test_model.py`), the Guides' check (`make -C docs check`), `tools/clock_literals.py`, `oo2/` held to its
MANIFEST, and the tools' own checks and tests (the test map, os.inc's names and layouts, the `.816` reader, the font
tool and the rest); [tools/check.sh](tools/check.sh)'s header lists every step. It runs the OO-2's tests too
(below), on the ooe-6502 build `OOE_6502_BUILD` names or, without it, on ooe-6502 at the commit
[tools/toolchain/ooe-6502.pin](tools/toolchain/ooe-6502.pin) names, which it fetches and builds once per pin. The
other repositories it reads (oocc, oofs, oobasic, ooap) it fetches the same way, each at its pin, from the forge
this checkout came from ([tools/toolchain/sibling.sh](tools/toolchain/sibling.sh)); one that `OOCC_REPO`,
`OOFS_REPO`, `OOBASIC_REPO` or `OOAP_REPO` names is taken as it is. The same script is the gate on the fleet's
Actions runner ([tools/builder/README.md](tools/builder/README.md)), with the names given to it.

The books' examples run on the emulator too, from OODOS 1.x's CCP on the OO-1 (`test/test_docs_examples.cpp`, with
`test/oodos_rig.h`; [test/CMakeLists.txt](test/CMakeLists.txt)): built against ooe-6502's test API as the OO-2's tests
are (below), on the OO-1 1.0 kit (`oo1/1.0` in that build's source tree, or `OO1_KIT`), and run by `tools/check.sh`
(its step 13). One check needs the emulator's sources and isn't run here yet: `make -C oodos
check` (its `run6502` case).

## The OO-2's tests

OODOS 2.x's tests ([test/oo2/](test/oo2/); [hw/future/oodos2.md](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md), D11 and S0) run on the
emulator's OO-2 kit through ooe-6502's test API, which they take as a package from an ooe-6502 build tree. They want
the API at **0.14.0 or later** (`OODOS_TEST_API_PIN` in [test/oo2/CMakeLists.txt](test/oo2/CMakeLists.txt); 0.14.0's
`set_ooap()` fits the OO-AP, which the kit leaves out by default; the API's versions only add, so a later one is taken), and boot the kit `oo2/0.14` from that build's source tree (or
`OO2_KIT`). They need CMake 3.18, a C++17 compiler and Python 3: the build makes the kernel's `BOOT.BIN` (by oocc's ca65 and
ld65, below) and the card it boots from (`tools/mkcard.py`). Their programs, in C (the shell among them) and in ca65, are built by oocc
(below), whose ld65 writes each `.816`. S6's file tests
take oofs (liboofs, mkfs.oofs, fsck.oofs and its golden images) from its git repository at the commit `OOFS_PIN`
names (OOFS format version 1, oofs's tag `format-1`, the format OODOS 2.0 reads and writes), by `git archive` into the build tree, and build `OOFS.BIN` from it (by oocc, below): `OOFS_REPO` (a CMake
cache entry, or the environment's) names the repository, `~/workspace/oofs` by default. S7's loader tests build
oofs's `oofs` command from the same tree to put their `.816` programs on a volume, and S8's shell tests boot cards
`tools/mksyscard.py` makes with it. Nothing of oofs is copied into this repository. (OODOS 2.16) The OO-AP's tests
take ooap's test vectors the same way, at the commit [oodos2/ooap.pin](oodos2/ooap.pin) names: `OOAP_REPO`,
`~/workspace/ooap` by default; `tools/check.sh` clones it at the pin's release to check the pin and the headers
vendored in [oodos2/ooap/](oodos2/ooap/). S9's CP/M tests make their
images with cpmtools and read back what the OO-2 wrote with it, in a container, `oodos-cpmtools:dev`
(`tools/toolchain/cpmtools.Dockerfile`, Debian's cpmtools and mtools; `tools/toolchain/build.sh cpmtools-image`
builds it, and the first run builds it if it isn't there, its apt the only network used). OODOS 2.x's kernel (by
oocc's ca65 and ld65, since 2026-12-09) and its C (the cards' `OOFS.BIN`, the shell and the C test programs) are
built by oocc
([hw/future/d2-switch.md](https://github.com/jeffersonjhunt/oodos/blob/435b8e614f2558bd55cc0f9f60e6b3da73b7de9a/hw/future/d2-switch.md)), at the commit `OOCC_PIN` names, built natively from `OOCC_REPO`
(default `~/workspace/oocc`, read by `git archive` only) into `~/.cache/oodos/oocc-<pin>` once per machine by
`tools/toolchain/oocc.sh`; its tools are called by full path, never put on `PATH`.

(OODOS 2.18) Two suites, `oo2_syscard_layout` and `oo2_shell`, read the system card itself, as `make -C oodos2 card`
makes it (`oo2_realcard`), and that card's sample MP3 is encoded by LAME: a desk running them, or making the card,
needs `lame` (Debian's package; the gate's image, [tools/builder/Dockerfile](tools/builder/Dockerfile), has it), and
the card's build needs GNU make 4.3 or later (its music rule makes three files at once, a grouped target, `&:`; an
older make, as macOS's 3.81, could run that rule twice under `-j`).

OOBASIC comes likewise, at `OOBASIC_PIN`, with its IDE, and one quick suite (`oo2_basic`) runs both. The rest of their
tests are oobasic's (`make test-oo2` there), on this rig: `-DOODOS_OUTSIDE=<a CMake file>` adds another repository's
tests to this build, and `-DOOBASIC_SRC=<a working tree>` builds that instead of the pin.

`tools/check.sh` makes its own ooe-6502 build, at the pin (`sh tools/toolchain/ooe.sh` prints its folder). Another
to point at, made from a commit of its main without touching a checkout (only the test API's library is built):

```sh
mkdir ooe-src && git -C ~/workspace/ooe-6502 archive main | tar -x -C ooe-src
cmake -S ooe-src -B ooe-build -DCMAKE_BUILD_TYPE=Release -DEMU_SANITIZE=OFF
cmake --build ooe-build --target emu_test_api
```

Then the tests, by themselves or in the check:

```sh
cmake -S test/oo2 -B build/oo2 -Dooe-6502_DIR=$PWD/ooe-build    # or CMAKE_PREFIX_PATH=...
cmake --build build/oo2 -j 8 && ctest --test-dir build/oo2 -j 8 --output-on-failure
OOE_6502_BUILD=$PWD/ooe-build tools/check.sh changed
```

`oo2/` is refreshed from an oo-2 commit, and checked, by `python3 -I tools/oo2_refresh.py ~/workspace/oo-2 main`
(any commit git names); `--check` alone is what the check runs. The diff a refresh leaves is reviewed like any
other: the OO-2 is still being designed.

## Status

OODOS 1.0, tagged `v1.0` (and `oodos-1.0`, the release as it was made in the 6502 repository), runs on the OO-1: the
interfaces programs use are frozen, and from 1.0 they only grow ([AGENTS.md](AGENTS.md)). OODOS 2.x, for the OO-2,
is developed on main and released from it, each release tagged `oodos-2.N` and listed in
[CHANGELOG.md](CHANGELOG.md); 2.16 is the current one (2.15 was not released; its work is in 2.16). Its
interfaces froze at 2.0 and only grow ([docs/oodos2-freeze.md](docs/oodos2-freeze.md)).

## Where the rest lives

Until 2026-12-01 the OO-1 project was one repository, [6502](https://github.com/jeffersonjhunt/6502), now an
archive. It was split four ways, each with the history of its own files:

- **oodos** (here): One Off DOS.
- **[oo-1](https://github.com/jeffersonjhunt/oo-1)**: the One Off One computer: its hardware design, ROM BIOS and
  the OO-1 Technical Reference. `oo1/` here is a frozen copy of its v1.0 register map.
- **[ooe-6502](https://github.com/jeffersonjhunt/ooe-6502)**: the One Off Emulator for 6502: the emulator that runs
  the OO-1 and OODOS, its WebAssembly build and the web app.
- **[oo-2](https://github.com/jeffersonjhunt/oo-2)**: the One Off Two, the next machine.

There are no links between the repositories' builds. A 6502 commit cited in a message here resolves in the
archive; [split/6502-commit-map.txt](split/6502-commit-map.txt) maps each 6502 commit to its counterpart here (or
its nearest kept ancestor).

## Licence

MIT ([LICENSE](LICENSE)). The BASIC the cards carry is derived from Microsoft's GW-BASIC, under Microsoft's MIT licence
too (oobasic's LICENSE; on the cards, `LICENSE.TXT`, and in the IDE's bundle, `BASIC.APP`, with D-Flat's notice as
`DFLAT.TXT`). OODOS 2.x's console fonts ([`oodos2/fonts/`](oodos2/fonts/README.md)) are not MIT. From OODOS 2.8 it is
OO Term 8x16, [`oodos2/fonts/ooterm/ooterm16.bin`](oodos2/fonts/), derived from Terminus Font 4.48 by Dimitar Toshkov Zhekov,
under the SIL Open Font License 1.1 ([OFL.TXT](oodos2/fonts/ooterm/OFL.TXT)). The other, a build's choice
(`CONSOLE_FONT=ibmvga`) and the console's to 2.7, [`oo2/font/vga8x16.bin`](oo2/font/), is IBM VGA 8x16 from VileR's
Ultimate Oldschool PC Font Pack, under the Creative Commons Attribution-ShareAlike 4.0 licence
([its credit](oo2/font/README.md) and [licence](oo2/font/LICENSE-CC-BY-SA-4.0.txt), copied from oo-2 with it). The
kernel carries the one chosen in `BOOT.BIN`, and a system card carries both in `/System/Fonts` (`OO Term/` and
`VGA/`), with, from OODOS 2.9, more families beside them (listed in [oodos2/fonts/README.md](oodos2/fonts/README.md)
and [THIRD-PARTY.md](THIRD-PARTY.md)), each with its licence beside it, so anything that redistributes them carries
the fonts under those licences, with those credits.

[`oodos2/edit/`](oodos2/edit/), the editor `EDIT.APP`, is not MIT either: it is Edit 1.0, our fork of FreeDOS Edit, under the GNU
GPL, version 2 ([its NOTICE](oodos2/edit/NOTICE) and [COPYING](oodos2/edit/COPYING)), and is the only GPL code in
oodos. The D-Flat library it links ([`oodos2/dflat/`](oodos2/dflat/), from Al Stevens's public-domain D-Flat) stays
MIT; `EDIT.APP` as a whole, and a system card that carries it, carries it under the GPL v2.

[THIRD-PARTY.md](THIRD-PARTY.md) lists the third-party material here: what, from where, under which licence, in which
folder.

The One Off names and logos (OODOS, OO-2 and the rest) are trademarks of One Off Endeavors, LLC, not under the
licence: [TRADEMARKS.md](TRADEMARKS.md).
