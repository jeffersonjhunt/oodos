# D-Flat on the OO-2 #

Phase 1 of the plan for developing on the OO-2 itself: D-Flat, Al Stevens's text-mode window library from Dr. Dobb's
Journal, as a C library for OODOS 2.x programs, built by oocc. This first slice has the library, its port layer, a
demo (`DFDEMO`) and a headless test (`test_oo2_dflat`). Branch `feat/dflat`, 2026-12-09.

**The short version.**

- **`oodos2/dflat/`**: D-Flat version 20 (February 1995, public domain), 59 of its files. Its `Makefile` builds
  `dflat.lib` and `DFDEMO.816` with oocc. `NOTICE` gives the credit, the public-domain statement and the source.
- **`oodos2/dflat/port/`**: the port layer. It does what D-Flat's `console.c` and `mouse.c` did through the PC's BIOS
  (int 10h, int 16h, int 33h), and what `message.c` did with the timer interrupt, by OODOS's video, input and timing
  groups. About 6.5 KB of code.
- **`DFDEMO`**: an application window with a menu bar, File and Help menus, an About dialog with an OK button, and
  the mouse. It ends by File, Exit (keys or mouse) or Alt+X, and gives the console back.
- **`test_oo2_dflat`**: two cases. The demo is started from the shell; menus and the dialog are opened and closed by
  keys and by the mouse; a few cells are checked at each step; then the end of the demo and the console are checked.
- **Nothing in the kernel or in a frozen interface changed.** What OODOS or oocc lack is listed below.

## The source ##

The D-Flat files are version 20's, from https://github.com/ercanersoy/D-Flat at commit
`70a7485b53da35089313077a95f99dae6cd621b9` ("Add original D-Flat version 20 code"). Its `readme.doc` is version
20's, with the public-domain statement, and no file carries any other copyright or licence. That repository's later
commits, and a later Watcom/DOS4GW version (Simtel's `dflat_4g.zip`, changed in 21 files, its terms not stated), are
not taken. FreeDOS EDIT's copy (GPL v2) is not used. `NOTICE` has the details.

Every file was made LF and had its ^Z removed. The rest of each file is as published, except for the changes below.
Characters above 127 stay as published: they are code page 437, which the console's font is.

| Kept | Why |
|---|---|
| the window classes, messages, menus, dialogs, controls, edit box, help box, clipboard, search (34 files built) | the library |
| `direct.c`, `fileopen.c` | the file-open dialog: kept, not built yet (below) |
| `barchart.c`, `calendar.c`, `pictbox.c` | the picture box: kept, not built (`INCLUDE_PICTUREBOX` is off) |

| Not taken | Why |
|---|---|
| `console.c`, `mouse.c` | the PC's BIOS and mouse driver: `port/` replaces them |
| `memopad.c`, its help text, `memopad.lnk`, `makefile.bcc` | the example application and the Borland build |
| `huffc.c`, `fixhelp.c`, `htree.c` | DOS tools that build a compressed help file (below) |
| `dflat.doc`, `readme.doc` | the documents: their statement is quoted in `NOTICE` |

## The port layer ##

`dflat.h` takes `port/oo2port.h` in place of the DOS headers when `OODOS2` is defined. That header defines `far` and
the like away, makes `MK_FP` and the others work on 24-bit pointers, and declares the port's calls.

| D-Flat used | On the OO-2 | Where |
|---|---|---|
| video memory at B800:0 by `peek`/`poke`/`movedata` | the program's own text surface (I8, 160 x 30 bytes: 80 x 30 cells), mapped through the aperture and shown on layer 0 as `VLT_TEXT80` | `oo2screen.c`'s `dfp_getcell`, `dfp_putcell`, `dfp_toscreen`, `dfp_fromscreen` |
| int 10h scroll | the same move done in the cells | `dfp_scroll` |
| int 10h cursor (position, shape, hide) | sprite 1, an 8 x 16 image redrawn from the cursor's shape | `cursor`, `set_cursor_type` and the rest |
| the console's font | a copy, drawn by `VOP_TEXT` with font 0 and turned into a font surface (below) | `font()` |
| int 16h (`getkey`, `keyhit`, `getshift`) | the input group's key events, taken by `INO_TAKE`, mapped to BIOS codes | `oo2input.c` |
| int 33h | the mouse's relative events, kept in pixels, given in cells; the pointer is sprite 0 | `oo2input.c` |
| the timer interrupt (int 8, 18.2 Hz) | `tm_ms()` counted into 55 ms ticks on each pass of the message loop | `dfp_ticks`, `message.c`'s `counttimers` |
| the keyboard interrupt (int 9), the critical-error handler (int 24h) | not needed: events are polled | `message.c` |
| `getdisk`/`setdisk`, `getcwd`/`chdir` | no drive letters (a volume is named in a path); `PROC_CWD` and `FS_CHDIR` | `oo2dos.c` |

`init_messages` opens the port (`VID_OPEN`, the surfaces, the input), and `StopMsg` closes it. If a program ends
without closing it, the kernel takes back the display and the input in any case.

**The screen is 80 x 30.** `SCREENHEIGHT` is 30 under `OODOS2`, and `cfg.ScreenLines` follows it. D-Flat lays its
windows out from those values, so nothing else changed. `Set25`, `Set43` and `Set50` do nothing, and `isEGA` and
`isVGA` say no, so D-Flat's own menu for changing the screen's lines doesn't show.

**Keys.** A key that makes a character gives that character. For keys that make none, the port gives what the PC BIOS
would: `0x1000 | (scan | 0x80)`, `keys.h`'s codes. These cover:
- F1-F10, plain and with Shift, Ctrl and Alt;
- the cursor keys, Home, End, PgUp, PgDn, Ins and Del, with Ctrl too, and the keypad's when Num Lock is off;
- Alt with a letter, a digit or minus;
- Shift+Tab, and D-Flat's own Alt+Backspace, Alt+Del and Ctrl+Ins.

The USB modifiers become the BIOS's shift flags (right Shift 1, left Shift 2, Ctrl 4, Alt 8). F11 and F12 give
nothing, because D-Flat has no codes for them. Pause is OODOS's Break, as everywhere.

**The mouse** is relative. The port keeps the pointer's place in the 640 x 480 pixels, inside the travel D-Flat
sets, and gives D-Flat cells (8 x 16 pixels). The pointer is sprite 0, an 8 x 16 white arrow with a black edge, drawn
`VDF_FULL` over the text. Show and hide count the way int 33h's do.

**Idle.** When D-Flat's queue is empty, `dispatch_message` calls `dfp_idle`, which is `proc_yield`. The program still
polls: it gives way to other programs on each pass, but it never sleeps.

## What doesn't fit ##

**OODOS:**

- **The console's font can't be used as a layer's font.** A program can't name the kernel's font handle (`$41`). So
  the port draws all 256 characters with `VOP_TEXT` (font 0) into a 1-bit surface and rearranges them into its own
  4 KB font surface. This works, but it costs card memory, and part of the demo's start, which takes about 0.9 s of
  the machine's time from typing `DFDEMO` to its screen. A way to name the console's font as a tile (a handle, or a
  `VID_LAYER` flag) would remove this. That is an interface change, for the owner.
- **No blocking wait for input with a timeout** is used. D-Flat's timers need the loop to keep running, so the port
  polls with `proc_yield`. An `in_read` that waits up to the next timer's due time would let it sleep.
- **Files.** `fileopen.c` and `direct.c` (the Open and Save As dialogs) use DOS's `findfirst`/`findnext`, drive
  letters and `int86`. They are kept and not built. They need porting to `FS_OPEN` on a folder with `FS_READDIR`,
  and to volume names in place of drives. This is the next piece an editor needs.
- **Help files.** `helpbox.c` is built, but D-Flat's help comes from a Huffman-compressed `.HLP` file, made by
  `huffc` and `fixhelp`, which are DOS tools. They would need building as host tools (or loading a plain text help
  file instead). The demo has no help file.
- **The clock.** `watch.c` (the clock in the status bar) uses `time()`. It isn't linked by the demo and not tried.
- **Code pages.** Box-drawing and the other characters above 127 are code page 437, the console's font, so they show
  as D-Flat meant.

**oocc** (cc65-based). Each of these was worked around in the port, as noted:

| Limit | The error | Work-around |
|---|---|---|
| a struct of more than 4 bytes can't be passed or returned by value | "can't compile an argument of more than 4 bytes"; "Function return type … size 8 is unsupported" | `RECT` is 4 `signed char`s under `OODOS2` (`rect.h`): screen coordinates fit |
| mixed declarations and code; a struct auto initialised from an expression | "Mixed declarations and code are not supported in cc65"; "'{' expected" | declaration and assignment split (`message.c`, `video.c`, `window.c`, `editbox.c`, `listbox.c`) |
| a local more than 255 bytes from the stack pointer | "can't compile a local more than 255 bytes from the stack pointer" | `wputs`'s `int ln[200]` is static |
| enums are unsigned char when their values fit | `isDerivedFrom`'s `tclass != -1` always true, so a loop never ends | the enums' existing Watcom fix (a `-1` member) applies under `OODOS2` too (`system.h`) |
| `0xfe+OFFSET` is one invalid pp-number | invalid number | spaced (`keys.h`) |
| `char` and `unsigned char` pointers don't mix in comparisons and ternaries | incompatible pointer types | casts (`editbox.c`, `search.c`, `helpbox.c`, `slidebox.c`, `textbox.c`) |
| the C library has no `getcwd` or `chdir` for oodos, though `unistd.h` declares them | unresolved externals at link | `port/oo2dos.c` gives both |

The D-Flat files are compiled with warnings about pointer signedness, unused names and unreachable code turned off,
since they are D-Flat's style. The port and the demo are compiled with only the pointer-signedness warning off. Any
remaining warning fails the build.

## Memory and size ##

`DFDEMO.816` is 259,736 bytes. Its segments, from `DFDEMO.map`:

| Segment | Size | What |
|---|---|---|
| `CODE` | 14,599 | the port, the demo |
| `LIBCODE` | 28,651 | the C library, `os.lib` |
| `CODE2` | 47,850 | window, message, video, applicat, menus, normal and others |
| `CODE3` | 59,652 | textbox, listbox, editbox, editor, search, clipboard, combobox |
| `CODE4` | 54,524 | menubar, popdown, dialogs, controls, helpbox |
| `RODATA`+`DATA`+`BSS` | 32,712 | of the 64 KB data segment |

By part: D-Flat linked in (34 modules) is 162,026 bytes of code and 22,481 of data. The port is 6,662 and 1,286. The
demo is 832 and 6,074 (its menu and dialog tables). The C library and `os.lib` are 35,799 and 2,871. `dflat.lib`
compiles at `-O`; the demo links all of D-Flat's classes because `classes.h` builds one table of them.

D-Flat fits OODOS's program model, but with not much room:
- code is in four 64 KB banks plus the C library's;
- `CODE3` has about 6 KB free, `CODE2` about 18 KB, `CODE4` about 11 KB and `CODE` about 51 KB;
- the data segment is half used.

Window contents (the cells under each window) and text buffers come from the heap, which is OODOS memory outside the
data segment.

An editor built on this (EDIT's size) would need its own code in `CODE` and less of D-Flat moved around. A fifth code
bank, if oocc's target gave one, would help.

## The test ##

`test_oo2_dflat` boots `dflatcard.img`, which holds the shell and `DFDEMO.816` in `/System/Commands`, and types
`DFDEMO`. The demo says `dfdemo: at text=N` on COM1, where N is its text surface. The test then reads that surface's
cells through the test API.

1. The title, the menu bar's "File" (black on grey), and the application's texture (`$B0`, grey on blue).
2. Alt+F: "Exit" in the pull-down. Esc: it goes.
3. Alt+H, then Enter on "About...": the dialog's title, its two lines and its OK button. Enter: it goes, and the
   texture is back.
4. The mouse moved to "File": the pointer's pixels are in the frame, white inside a black edge. A click opens the
   menu. A click on "Exit" ends the demo.
5. `dfdemo: done`, the prompt, only the kernel's three handles left, and layer 0 showing the kernel's text and font
   again.

A second case ends the demo with Alt+X. Times are printed, not checked.

## The next slice ##

Port `fileopen.c` and `direct.c` to OODOS's folder calls, then build a small editor window on `EDITBOX` with Open,
Save and Save As. That is the base for porting EDIT, or for an IDE.
