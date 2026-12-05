# OODOS 2.x Programmer's Guide

For anyone writing a native program for OODOS 2.x on the OO-2: a 65C816 program, in assembly or in C, that calls
OODOS through its one entry, `OS_CALL`. OODOS 1.x's books, for the OO-1, are beside this one and unchanged
([the 1.x Programmer's Guide](../oodos-programmers-guide/README.md)); the OO-2 runs no OO-1 software, so nothing in
them applies here ([hw/future/oodos2.md, D4](../../hw/future/oodos2.md#d4-the-1x-box)).

**Begun at stage S4** (2026-12-04; [hw/future/oodos2.md, D12](../../hw/future/oodos2.md#d12-versions-branches-and-the-1x-line)):
the system call, its first two groups and the C wrappers; stage S6 added the files (group `$03`), the real-time
clock the date and time (group `$00`'s `OS_TIME_GET` and `OS_TIME_SET`, and the files' dates), and S7 the loader,
the `.816` format and the processes (group `$04`), and S8 the shell, with group `$00`'s status, notices and the way
to the monitor ([the OODOS 2.x User's Guide](../oodos2-users-guide/README.md) is the shell's book), and S12 the
devices (S12a: input, timing and serial; S12b: video; S12c: sound; S12e: the video and sound cards loaded from a
file, and the sound card's events in the input queue), and S12f the memory group (`$02`). **OODOS is in 2.0's
development series** (`2.0-dev`): until 2.0 freezes the interface, every number, code and layout here may change
([D1](../../hw/future/oodos2.md#d1-the-interface-how-a-native-program-calls-oodos)).
From 2.0 the book is the reference for what it freezes, as the 1.x books are for 1.0's.

| Chapter | What |
|---|---|
| [1. The system call](01-the-system-call.md) | `OS_CALL`: the registers, the function numbers and groups, results and errors, versions |
| [2. Programs](02-programs.md) | how OODOS starts a program and how it ends: from a path (S7), by the shell (S8); its memory while it runs (S12f) |
| [3. Function reference](03-function-reference.md) | an entry for each function: group `$00`, the system; `$01`, the console; `$02`, memory; `$03`, files; `$04`, processes; `$10`-`$14`, the devices |
| [4. The C wrappers](04-c-wrappers.md) | `os.h`, how a C program is built with vbcc, and what the wrappers do for it |
| [5. Files](05-files.md) | volumes, paths, handles, when data reaches the card, a card change, the errors (stage S6) |
| [6. The .816 format](06-the-816-format.md) | a program's file: its header, segments and relocations, how it starts, and how one is made from ld65's or vlink's output (stage S7) |
| [7. Devices](07-devices.md) | the rules every device group shares, and the groups: `$12` input, `$13` timing, `$14` serial (stage S12) |
| [8. Video](08-video.md) | the video card from a program (group `$10`): the display held, surfaces, the palette, the layers, the sprites, drawing, the aperture, a surface loaded from a file, and the console's screen given back (stages S12b, S12e) |
| [9. Sound](09-sound.md) | the sound card from a program (group `$11`): the card held, objects loaded from memory or a file, the card's commands, status records and events, the bell, and the card put back (stages S12c, S12e) |

The names are [`oodos2/include/os.inc`](../../oodos2/include/os.inc)'s for ca65 and
[`oodos2/include/os.h`](../../oodos2/include/os.h)'s for C; `tools/os_names.py` holds the two to the same values.
[docs/index/functions2.json](../index/functions2.json) lists every function with its anchor. The design record behind
the book is [hw/future/oodos2.md](../../hw/future/oodos2.md) and each stage's record, S4's
[hw/future/s4-oscall.md](../../hw/future/s4-oscall.md) and S7's [hw/future/s7-loader.md](../../hw/future/s7-loader.md).

The conventions are the 1.x books' ([docs/README.md](../README.md#conventions)): hex with a `$`, registers by
name, a 24-bit address as `bb:aaaa` where the kernel prints one. A function is named by its number in four hex
digits and os.inc's name: `$0103 CON_WRITE`.
