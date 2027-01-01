# OODOS 2.x Programmer's Guide

For anyone writing a native program for OODOS 2.x on the OO-2: a 65C816 program, in assembly or in C, that calls
OODOS through its one entry, `OS_CALL`. OODOS 1.x's books, for the OO-1, are beside this one and unchanged
([the 1.x Programmer's Guide](../oodos-programmers-guide/README.md)); the OO-2 runs no OO-1 software, so nothing in
them applies here ([hw/future/oodos2.md, D4](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#d4-the-1x-box)).

**The reference for what OODOS 2.0 froze** ([docs/oodos2-freeze.md](../oodos2-freeze.md)), as the 1.x
books are for 1.0's: the system call and its groups (`$00` the system, `$01` the console, `$02` memory, `$03` files,
`$04` processes, and the devices, `$10` video, `$11` sound, `$12` input, `$13` timing and `$14` serial), the errors,
the blocks, the `.816` format and the C wrappers; and what came after, as each release added it (OODOS 2.9's group
`$05`, fonts; 2.14's `$06`, debug, and `$15`, the OO-AP). From 2.0 they only grow
([chapter 1](01-the-system-call.md#what-20-froze-and-how-it-grows)): where the code and an entry differ, the entry
says what the call does. The shell's book is [the OODOS 2.x User's Guide](../oodos2-users-guide/README.md); the
design record behind both is [hw/future/oodos2.md](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md).

| Chapter | What |
|---|---|
| [1. The system call](01-the-system-call.md) | `OS_CALL`: the registers, the function numbers and groups, results and errors, versions |
| [2. Programs](02-programs.md) | how OODOS starts a program and how it ends: from a path, by the shell; its memory while it runs; programs side by side; threads; the standard streams; debugging a program |
| [3. Function reference](03-function-reference.md) | an entry for each function: group `$00`, the system; `$01`, the console; `$02`, memory; `$03`, files; `$04`, processes; `$05`, fonts; `$06`, debug; `$10`-`$15`, the devices |
| [4. The C wrappers](04-c-wrappers.md) | `os.h`, how a C program is built, and what the wrappers do for it |
| [5. Files](05-files.md) | volumes, paths, handles, when data reaches the card, a card change, the errors |
| [6. The .816 format](06-the-816-format.md) | a program's file: its header, segments and relocations, how it starts, and how one is made from a linker's output |
| [7. Devices](07-devices.md) | the rules every device group shares, and the groups: `$12` input, `$13` timing, `$14` serial, `$15` the OO-AP |
| [8. Video](08-video.md) | the video card from a program (group `$10`): the display held, surfaces, the palette, the layers, the sprites, drawing, the aperture, a surface loaded from a file, and the console's screen given back |
| [9. Sound](09-sound.md) | the sound card from a program (group `$11`): the card held, objects loaded from memory or a file, the card's commands, status records and events, the bell, and the card put back |
| [10. Fonts](10-fonts.md) | the font manager (group `$05`, OODOS 2.9): the font files, opening and closing, the fonts kept on the card, the console's font, and drawing with a font |

The names are [`oodos2/include/os.inc`](../../oodos2/include/os.inc)'s for ca65 and
[`oodos2/include/os.h`](../../oodos2/include/os.h)'s for C; `tools/os_names.py` holds the two to the same values.
[docs/index/functions2.json](../index/functions2.json) lists every function with its anchor. The design record behind
the book is [hw/future/oodos2.md](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md) and each stage's record, S4's
[hw/future/s4-oscall.md](https://github.com/jeffersonjhunt/oodos/blob/0b1c053f2ab60c67aa9040d9a4ba202337044434/hw/future/s4-oscall.md) and S7's [hw/future/s7-loader.md](https://github.com/jeffersonjhunt/oodos/blob/0b51372bc01807cc7f36d6b724ff12d26a3c1387/hw/future/s7-loader.md).

The conventions are the 1.x books' ([docs/README.md](../README.md#conventions)): hex with a `$`, registers by
name, a 24-bit address as `bb:aaaa` where the kernel prints one. A function is named by its number in four hex
digits and os.inc's name: `$0103 CON_WRITE`.
