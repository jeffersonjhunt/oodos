# D-Flat on the OO-2 #

Phase 1 of the plan for developing on the OO-2 itself: D-Flat, Al Stevens's text-mode window library from Dr. Dobb's
Journal, as a C library for OODOS 2.x programs, built by oocc. The first slice (branch `feat/dflat`, merged
2026-12-09) has the library, its port layer, a demo (`DFDEMO`) and a headless test (`test_oo2_dflat`). The second
(branch `feat/dflat-files`, 2026-12-09) ports D-Flat's Open and Save As dialogs to OODOS's folders and volumes, and
adds a small editor, `DFEDIT`, on D-Flat's edit box: [below](#the-second-slice-files-and-an-editor).

**The short version.**

- **`oodos2/dflat/`**: D-Flat version 20 (February 1995, public domain), 59 of its files. Its `Makefile` builds
  `dflat.lib`, `DFDEMO.816` and `DFEDIT.816` with oocc. `NOTICE` gives the credit, the public-domain statement and
  the source.
- **`oodos2/dflat/port/`**: the port layer. It does what D-Flat's `console.c` and `mouse.c` did through the PC's BIOS
  (int 10h, int 16h, int 33h), and what `message.c` did with the timer interrupt, by OODOS's video, input and timing
  groups. About 6.5 KB of code.
- **`DFDEMO`**: an application window with a menu bar, File and Help menus, an About dialog with an OK button, and
  the mouse. It ends by File, Exit (keys or mouse) or Alt+X, and gives the console back.
- **`DFEDIT`**: one document in an edit box; File, New, Open, Save, Save As and Exit; changed text offered for saving
  first. The dialogs list a folder's files and folders and the mounted volumes, and move between them.
- **`test_oo2_dflat`**: four cases. The demo is started from the shell; menus and the dialog are opened and closed by
  keys and by the mouse; a few cells are checked at each step; then the end of the demo and the console are checked.
  The editor opens a file through folders and volumes, a line is typed, it is saved as another name, reopened, and
  the saved file's bytes are read back from the card by `oofs`; and its question about changed text is checked.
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
| `fileopen.c` | the Open and Save As dialogs: built, with the port's changes (the second slice) |
| `direct.c` | DOS's side of the dialogs: kept, not built; `port/oo2dir.c` does its work on OODOS |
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
| int 10h cursor (position, shape, hide) | sprite 1, an 8 x 16 image redrawn from the cursor's shape, in the colour of the text under it, blinking | `cursor`, `set_cursor_type` and the rest; `dfp_sync` |
| the console's font | a copy, drawn by `VOP_TEXT` with font 0 and turned into a font surface (below) | `font()` |
| int 16h (`getkey`, `keyhit`, `getshift`) | the input group's key events, taken by `INO_TAKE`, mapped to BIOS codes | `oo2input.c` |
| int 33h | the mouse's absolute events (the card's place in pixels), given in cells; the pointer is sprite 0 | `oo2input.c` |
| the timer interrupt (int 8, 18.2 Hz) | `tm_ms()` counted into 55 ms ticks on each pass of the message loop | `dfp_ticks`, `message.c`'s `counttimers` |
| the keyboard interrupt (int 9), the critical-error handler (int 24h) | not needed: events are polled | `message.c` |
| `getdisk`/`setdisk`, `getcwd`/`chdir` | no drive letters (a volume is named in a path); `PROC_CWD` and `FS_CHDIR` | `oo2dos.c` |
| `findfirst`/`findnext`, `fnsplit`/`fnmerge`, the drive letters (`direct.c`) | `FS_OPEN` on a folder and `FS_READDIR`; OODOS's paths split and joined; the volumes by `FS_VOLINFO` | `oo2dir.c` |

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

Three keys have codes of the port's own (`keys.h`, OODOS 2.6.1). By D-Flat's rule (the scan code with bit 7 set),
the BIOS's Ctrl+Down (`0x91`) and Ctrl+Del (`0x93`) were Alt+W's and Alt+R's codes, so Ctrl+Down opened EDIT's Window
menu and the keypad's Ctrl+Del the IDE's Run menu; they are `CTRL_DN` and `CTRL_DEL` now, which nothing acts on yet.
Shift+Alt+Backspace, which the BIOS gave no code, is `SHIFT_ALT_BS`: Redo, with Ctrl+Y, since the edit box's undo of
many steps (OODOS 2.7, below). (Ctrl with the Delete key itself is the USB card's Ctrl-Reset and never
reaches a program.)

The USB modifiers become the BIOS's shift flags (right Shift 1, left Shift 2, Ctrl 4, Alt 8). F11 and F12 give
nothing, because D-Flat has no codes for them. Pause is OODOS's Break, as everywhere.

**The mouse** is absolute (the owner's decision, 2026-12-10, a design change in OODOS 2.5.1). The port opens it with
`IN_CONFIG`'s `ICB_MOUSE` bit 0 set and the limits 639 and 479, so the card keeps the pointer's place in the screen's
640 x 480 pixels, and each event's `IE_X` and `IE_Y` are that place. A USB mouse's own movement moves it, and so does
the host: the Mac app and the web page give the card points on the screen (the emulator's `mouse_to`). The port holds
the place inside the travel D-Flat sets and gives D-Flat cells (8 x 16 pixels). The pointer is sprite 0, an 8 x 16
white arrow with a black edge, drawn `VDF_FULL` over the text, its tip at the place. Show and hide count the way int
33h's do.

Until 2.5.1 the mouse was relative, its place kept by the port, with limits of 0: points from the host were held at
0 by the card, so nothing moved, and the pointer stayed at the screen's middle. EDIT's tests moved the mouse by
relative steps, so they passed.

D-Flat moves the pointer itself in two places: `resetmouse` (to the screen's middle, at the start) and
`set_mouseposition` (moving or sizing a window by keys). A program can't set the card's place, so such a move lasts
until the next mouse event, which brings the card's place back. Until the mouse first moves, the pointer is shown at
the screen's middle.

**Buttons and clicks** (OODOS 2.6). Each mouse event carries the buttons as the card had them when the kernel read it
(`IE_CODE`), not a press or a release: the USB card keeps only the buttons' state (`MBTN`), and its mouse interrupt says
something changed. The port takes the events in order and stops a pass at each change of the buttons, so a press and
its release that come in one `IN_READ` (a quick click, inside one pass) reach D-Flat as the press, then the release.
A press and its release given to the card back to back, with no machine time between, are seen too: the web page on a
slow host does that when the browser's press and release both come between two of its runs of the machine. Until
ooe-6502 456d258 the card then made the release before the kernel's handler had read the press (about 30-60 µs of the
machine's time at 10 MHz), and the click was gone below OODOS. The emulator's USB card now paces button changes as a
real mouse's reports are paced: it makes a change once the machine has read the last one and 1 ms has passed, holding
the rest in order, as it already paced queued keys. Nothing in OODOS or the port changed for it; `test_oo2_dflat` has a
click given back to back opening EDIT's File menu.

D-Flat's push button, pressed by the mouse, waits for the buttons to be let go (`WAITMOUSE`, `waitformouse`). It asked
`mousebuttons()`, which on the OO-2 is the port's note of the buttons, brought up to date only by a pass, so a click
on a dialog's button (OK, Yes, No) held the program for ever. Under `OODOS2`, `system.h`'s `waitformouse` is the
port's `dfp_waitmouse`, which asks the card's buttons now (`IN_STATUS`) and gives way until they are up; the release
stays queued and comes to D-Flat at the next pass, as the mouse driver's count of releases gave it (OODOS 2.6).

**Closed and opened again** (OODOS 2.6). A program that runs another with the console (the BASIC IDE running OOBASIC,
`DFEDIT`'s File, Run ECHO) calls `dfp_close`, `PROC_RUN`, then `dfp_open`. The display it opens again is new: its
sprites off, its palette the console's. `dfp_open` forgets what the last display's sprites showed, so the next pass
sends the cursor (its image in its cell's colour) and the pointer, the cursor's blink starting shown. From 2.7 the
port's surfaces (the font, the cells, the sprites' images: some 9.6 KB of the card's 8 MB, and 3 of its 32 surfaces)
are made at the first open and kept across `dfp_close` until the program ends, as `VID_CLOSE` allows: the cells come
back as they were left, and `dfp_open` again is some 3 ms (the calls that show them, the palette entry and the input).
Making the font again from the console's glyphs a byte at a time, the images, and every cell set blank had been some
300 ms of each return; `DFEDIT`'s return, from `VID_OPEN` to its repaint done, went from 462 ms to 159, now nearly
all the program's own repaint. The pointer keeps its
place, D-Flat's travel and its shown-or-hidden count across the two: only the first open puts it at the screen's
middle, hidden (`resetmouse`), and if the mouse moved meanwhile, the card's next event brings its place. The program
draws its windows again (`SHOW_WINDOW` on the application window). Until 2.6 the port's note of the sprites outlived
the display, so the cursor and the pointer weren't drawn until they moved, the pointer came back at the screen's
middle, and the IDE hid and showed both itself to bring them back.

**The text cursor** (OODOS 2.5.1) is drawn in the foreground colour of the cell under it (`attr & 0x0F`; black as
the port's black palette entry, 16, since entry 0 is clear in a sprite), its image redrawn when the cursor's cell,
that cell's attribute or the shape changes. It blinks: every 270 ms of `TM_MS`'s time `dfp_sync` switches sprite 1's
depth between in front and off, so the character under a block cursor shows half the time; a move, a new shape or
the cursor shown again starts a blink shown. Until 2.5.1 it was always light grey, which on EDIT's black on light grey
couldn't be seen, and as an opaque block in insert mode it hid the character under it.

**Busy** (OODOS 2.5.1, the owner's design, 2026-12-10). D-Flat's `WatchIcon()` drew a small box at the mouse's place
whose hand turned on each clock tick, written straight to the screen, over a dialog if one was open (EDIT's "Tabs
detected" question lost its No button to it). On the OO-2 `watch.c` keeps D-Flat's interface, `WatchIcon()` to start
being busy and closing the window it returns to end it, and does instead:
- the pointer, sprite 0, is a 16 x 16 hourglass (our own drawing, in the arrow's black and white), and the arrow again
  when done (the port's `dfp_busy`);
- the application's status bar says "Busy..." (or what `WatchIconMessage` is given: EDIT says "Loading..."); what the
  program gives the status bar meanwhile is kept and shown when done, else it is cleared. This works with no mouse;
- its window is never shown, so nothing is drawn over a window or a dialog; it holds the keyboard and the mouse, as
  D-Flat's watch did, so what is typed meanwhile goes nowhere;
- a modal dialog opened while busy (`DialogBox`, so `YesNoBox`, `MessageBox` and the rest) shows the arrow while it
  is up, and the hourglass comes back after it. This is done in the library, not in each program.

**Speed** (OODOS 2.6.1). EDIT took 45-61 ms of the machine's time from a key going down to its status line changing,
37 ms for a cursor move and about 100 ms for a move that scrolls, all of it D-Flat's and EDIT's own code as oocc
compiles it. The port now does the same work more cheaply, every screen cell the same (EDIT's sessions of random keys,
menus and marked blocks compared cell by cell, before and after):
- `wputs` (`video.c`) clipped a line written "clipped" (`ClipString`: the status bar, frames, a window without the
  focus) one character at a time, each `CharInView` walking the windows above and their parents' rectangles. Now
  `RunInView` finds the row's visible runs once, and each run is written in one move.
- `wputs` builds its cells, and `window.c`'s `LineLength` counts a line, in `port/oo2str.s`'s loops; `strlen` and
  `strncpy` are `port/oo2str.s`'s too (`oo2port.h` names them so), about a third of the library's time a byte.
- The edit box (`editbox.c`'s `KeyTyped` and `DelKey`) found the rest of its text's length from the cursor on each key;
  now from the last line's start, which `TextPointers` keeps, so typing near the top of a long file doesn't scan it all.
- `dfp_scroll` moves the rows by `memcpy` when the surface is in one bank, not a cell at a time.
- The cursor's blink does its 32-bit division only once past its second phase.
- EDIT's status line (`ShowPosition`) is made without `sprintf`, which took some 6 ms of each key.

Typed in LIFE.BAS (2,263 bytes) a character now takes about 15 ms, a cursor move 8 and a scroll 26. What is left grows
with the file only by `memmove`'s 7 cycles a byte for the text after the cursor.

**A key held** (OODOS 2.6.1). The card repeats a held key every 33 ms. A key that took EDIT longer than that queued its
repeats, which went on acting after the key was let go (holding Down 2 s, the cursor went on 1.6 s). The PC's BIOS
buffer was emptied after each such key (`message.c`'s `clearBIOSbuffer`, which does nothing here). The port now drops
a repeat that comes while D-Flat hasn't taken the key before it, so a held key stops within a repeat of being let go.

**The focus after sizing** (OODOS 2.6.1). A click on the application window's resize corner gives it the focus and
starts sizing it, which hides and shows it; hidden, it left the focus with no window (`ApplicationProc`'s HIDE_WINDOW,
as D-Flat has it), so every key went nowhere. Shown again with the focus nowhere, the application window gives it to
its top document window (`applicat.c`, the port's change).

**Idle.** When D-Flat's queue is empty, `dispatch_message` calls `dfp_idle`. Until OODOS 2.7 that was `proc_yield`: the
program gave way to other programs on each pass but never slept, so EDIT kept the CPU busy with nothing to do. From
2.7 it sleeps in `IN_WAIT` (the input group's interface 4, [input-wait.md](input-wait.md)) until an event, D-Flat's
soonest timer (`message.c`'s `dfp_timer_ticks`, in the port's part of it) or the cursor's next blink
(`oo2screen.c`'s `dfp_blink_ms`), a second at most; it only yields while the port holds events or keys D-Flat hasn't
taken, or on an OODOS without the call. EDIT left alone now leaves the CPU idle 98% of the time (0% before), with no
change in the time a key takes.

## What doesn't fit ##

**OODOS:**

- **The console's font can't be used as a layer's font.** A program can't name the kernel's font handle (`$41`). So
  the port draws all 256 characters with `VOP_TEXT` (font 0) into a 1-bit surface and rearranges them into its own
  4 KB font surface. This works, but it costs card memory, and part of the demo's start, which takes about 0.9 s of
  the machine's time from typing `DFDEMO` to its screen. A way to name the console's font as a tile (a handle, or a
  `VID_LAYER` flag) would remove this. That is an interface change, for the owner. OODOS 2.9's font manager is the
  plan for it: [font-manager.md](font-manager.md).
- **No blocking wait for input with a timeout** was used: D-Flat's timers need the loop to keep running, so the port
  polled with `proc_yield`. OODOS 2.7's `IN_WAIT` is that wait, and the port sleeps in it (above, "Idle").
- **Files.** Ported in the second slice (below). What remains: the dialogs' list boxes are as wide as DOS's 8.3
  names wanted (14, 13 and 10 columns), so a longer OODOS name is cut off on the screen, though it is opened whole;
  and the dialogs' paths are 128 bytes (`MAXPATH`), not OODOS's 511.
- **Help files.** `helpbox.c` is built, but D-Flat's help comes from a Huffman-compressed `.HLP` file, made by
  `huffc` and `fixhelp`, which are DOS tools. They would need building as host tools (or loading a plain text help
  file instead). The demo has no help file.
- **The clock.** The status bar's clock (`statbar.c`, from `message.c`'s `time_string`) uses `time()`. It isn't
  tried. (`watch.c` is the busy pointer, above.)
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

`DFEDIT.816` is 270,924 bytes: `CODE` 24,186 (the port, `fileopen.c` 2,616, `oo2dir.c` 3,434, the editor 4,369),
`LIBCODE` 28,819, the data segment 34,571; `CODE2`-`CODE4` as `DFDEMO`'s. So the second slice used only `CODE`'s
room, and about 41 KB of it is left: EDIT's own code would go there. The banks D-Flat fills (`CODE3` with 6 KB
free) are the limit for anything more of D-Flat itself.

## The test ##

`test_oo2_dflat` boots `dflatcard.img`, which holds the shell and `DFDEMO.816` in `/System/Commands`, and types
`DFDEMO`. The demo says `dfdemo: at text=N` on COM1, where N is its text surface. The test then reads that surface's
cells through the test API.

1. The title, the menu bar's "File" (black on grey), and the application's texture (`$B0`, grey on blue).
2. Alt+F: "Exit" in the pull-down. Esc: it goes.
3. Alt+H, then Enter on "About...": the dialog's title, its two lines and its OK button. Enter: it goes, and the
   texture is back.
4. The mouse moved to "File" as the host moves it (points on the screen): the pointer's pixels are in the frame,
   white inside a black edge. A click opens the menu. The mouse moved on to "Exit" by its own (relative) movement,
   from where the host left it, and a click there ends the demo.
5. `dfdemo: done`, the prompt, only the kernel's three handles left, and layer 0 showing the kernel's text and font
   again.

A second case ends the demo with Alt+X. Times are printed, not checked.

The card also holds `DFEDIT.816`, `SYSTEM:/Docs/hello.txt`, `SYSTEM:/Docs/Notes/inner.txt`, and `WORK.OOF` (a volume
with `away.txt`), which the editor's case mounts as `WORK:` first. That case:

1. Starts `DFEDIT`: its title, the menu bar, "Untitled".
2. File, Open: the dialog's path line `SYSTEM:/`, the folders `Docs` and `System`, the volumes `SYSTEM:` and `WORK:`.
3. "Docs" typed and Enter: into it, `hello.txt` listed. Alt+D, "n", Enter: into `Notes`, `inner.txt` listed. ".."
   typed: back in `Docs`. Alt+V, "w", Enter: `WORK:/`, `away.txt` listed.
4. `SYSTEM:/Docs/hello.txt` typed: opened (its line on COM1 with its length), its two lines on the screen.
5. Ctrl+End, Enter and a line typed; File, Save As, `saved.txt`: saved (its line on COM1 with its length), the title
   the new name.
6. File, New: empty and untitled, no question (nothing changed since the save). File, Open, `saved.txt`: the three
   lines back.
7. Alt+X: the editor ends with no question, the prompt, the kernel's handles alone.
8. The card's bytes, as the OO-2 left them: `SYSTEM.OOF` taken from the FAT root and `Docs/saved.txt` copied out of
   it by `oofs`: the two lines and the typed one, each ended by CR LF.

A fourth case types into an untitled document and presses Alt+X: the question "The text has changed. Save it?", No,
and the editor ends with nothing saved.

Three cases from OODOS 2.6 guard the mouse and reopening:
- a click on the About dialog's OK button, by the mouse, closes it (`WAITMOUSE`);
- `DFEDIT`'s File, Run ECHO: "hi." typed to `ECHO.816`, then, with nothing moved, the pointer (sprite 0) and the
  cursor (sprite 1) shown where they were, within 200 ms, the pointer's pixels in the frame and the cursor's image in
  its cell's colour;
- EDIT's File opened by a click whose press and release are 100 µs apart (inside one of the port's passes, both in
  one `IN_READ`).

## The second slice: files and an editor ##

**The dialogs.** `fileopen.c` is built (in `CODE`) with these changes, each marked as the port's:
- the dialog's names are 256 bytes, not DOS's 15, and the two list buffers it fills are static (a local over 255
  bytes from the stack pointer is beyond oocc);
- a volume chosen from the list is moved to by `chdir("NAME:")`, not `setdisk`;
- a name typed that is a folder is moved into, as a name ending in `/` is (on DOS a folder had to be typed with its
  `\`);
- a name ending in `/` counts as no name yet, as one ending in `\` or `:` did.

`dialogs.c`'s Open and Save As dialogs call their third list "Volumes" (Alt+V) under `OODOS2`.

`direct.c` isn't built: `port/oo2dir.c` gives its five functions (`CreatePath`, `BuildFileList`,
`BuildDirectoryList`, `BuildDriveList`, `BuildPathDisplay`) and `fnsplit`/`fnmerge` by OODOS's rules.
- A path is `VOLUME:/folder/name`. `fnsplit` gives `VOLUME:` as the drive, the folders as the directory, and a name's
  last `.` part as its extension, which is only so that `fileopen.c` can join them again.
- The file list is the current folder's files that the pattern matches (`*` and `?`, case aside; `*.*` is all). The
  folder list is its folders, with `..` first except at a volume's root. Both are in the volume's name order, from
  `FS_READDIR`.
- The volume list is `FS_VOLINFO`'s mounted volumes, each as `NAME:`.
- The dialogs move the program's own current folder (`FS_CHDIR`), as they moved DOS's.

**`DFEDIT`** (`demo/dfedit.c`) follows MemoPad's file handling, D-Flat 20's example, with one document:
- A file is read whole, CR LF (or LF, or a lone CR) taken as D-Flat's `\n`. It is written with every line ended by
  CR LF, the last one too: the edit box keeps no break after the last line. OODOS's text files (the shell's, those
  `mksyscard.py` writes) are CR LF.
- The file's whole path is kept, from the folder the dialog left and the name it gave, so Save writes where the file
  came from wherever the dialogs have moved since.
- New, Open and Exit ask "The text has changed. Save it?" first when it has. Yes saves (by Save As if untitled), and
  a cancelled Save As keeps the text and stays.
- `DFEDIT path` opens a file at the start.
- File, Run ECHO (OODOS 2.6) gives the screen and the keyboard back, runs `ECHO.816` (keys echoed until a `.`) as a
  child, and takes them again ([closed and opened again](#the-port-layer)).
- On COM1 it says `dfedit: opened PATH (N bytes)` and `dfedit: saved PATH (N bytes)`, and `dfedit: run` and
  `dfedit: back N` (`PROC_RUN`'s error, 0 if it ran) around the child.

The mouse works in the dialogs as anywhere in D-Flat, but the test drives them by keys only.

## The next step toward EDIT ##

*Done in the third slice: [edit.md](edit.md) says how EDIT was ported, what works, and its sizes. What follows is the
plan as it was written.*

EDIT (to be ported under its own GPL v2, by the owner's answer) is FreeDOS's editor on D-Flat. On top of this slice
it needs:
- several documents in windows (MemoPad's way), and the Window menu;
- the Edit menu over D-Flat's clipboard, and Search and Replace with their dialogs (`search.c`, already built);
- the status bar with the line and column (`statbar.c`, already built);
- help, which needs `huffc` and `fixhelp` built as host tools;
- printing, which can be left out.

**Space** is what to watch. EDIT's own code fits in `CODE` (about 41 KB free). D-Flat's banks are nearly full,
though: `CODE3` has 6 KB free, `CODE4` 11 KB and `CODE2` 18 KB. If EDIT's own changes to D-Flat grow them, oocc's
oodos target would need a fifth code segment (a `CODE5` bank in its linker configuration), or `CODE`'s room would have
to be shared with D-Flat. That is oocc's change, for the owner.

## Undo and redo (OODOS 2.7) ##

The edit box undoes and redoes many steps, as [undo.md](undo.md) designs it. `undo.c`, in a code segment of its own
(`CODE5`), keeps a log of changes for each multi-line edit box: what each change took out and put in, with the
cursor and the marked block as they were. The edit box's changes call it (typing, Del and Backspace, Enter, Clear,
Delete, Paragraph), as do Paste (`clipbord.c`) and Replace (`search.c`); `message.c` numbers each event, so that one
event's changes are one step. Typing is grouped by word. Ctrl+Z and Alt+Backspace undo, Ctrl+Y and
Shift+Alt+Backspace redo; the edit box takes them before a menu sees them. A log is 64 KB and 1,000 steps at most,
the oldest dropped in batches. One-line boxes keep none.

For a program, besides the keys:
- `ID_UNDO` and `ID_REDO` are commands to the edit box; `CanUndo(wnd)` and `CanRedo(wnd)` say whether there is
  anything to undo or redo, for a menu's prepare function. `ID_REDO` is `ID_INPUTTEXT + 64`, clear of the commands
  EDIT and the IDE number from `ID_INPUTTEXT + 1`.
- `UndoSetText(wnd, text)` puts new text in the box as one step (the difference from the old text is recorded), for a
  program that rewrites the text itself; `SETTEXT` clears the log.
- `TextChanged` follows the log: undone back to the text last saved (the program clearing `TextChanged`), the text is
  unchanged again.

In EDIT, `CODE5` is about 11.8 KB; the hooks added about 1 KB to `CODE3`, and some tens of bytes to `CODE`, `CODE2`
and the data segment. The log itself is heap memory, grown as it is used. The test is on the host (the log, with
seeded random edits undone and redone byte for byte) and in EDIT (`test_oo2_dflat`).

## Search and Replace that wrap around (OODOS 2.7) ##

D-Flat's search went from the cursor to the end of the text and stopped there. The Search Text and Replace Text
dialogs now have a "Wrap around" box (`ID_WRAPAROUND`, after `ID_REDO`, for the same reason), on at first and kept for
the session, as Match case is. With it on, `search.c`'s search goes on from the top after the end, as far as where it
began: the wrapped part takes only a match that begins before that place, so one that spans it is found once. When
what it found is in the wrapped part, it sends "Search wrapped to the top" to the application's status bar
(`ADDSTATUS`). Find, Next (F3) and Replace, asking, each go round at most once. Replace of every match changes every
match in the text, from the cursor round to it again, under Undo's hold (`UndoHold`, `UndoHeld`), so one step: a
replacement's text is stepped over, and in the wrapped part a match must also end before the first replacement made
below it, so no replacement's text is searched again ("a" by "aa" changes each "a" once). With the box off the search
is D-Flat's. In EDIT, `CODE3` grows by 720 bytes (3,874 free), `RODATA` by 54 and the data by 2.

The IDE (oobasic's `BASIC.APP`) opens these dialogs from D-Flat, so it has the box when its `OODOS_PIN` moves to an
oodos with it, with no change of its own. The status bar's words, though, are the IDE's: it paints its own line and
column over what D-Flat says there a moment later, so "Search wrapped to the top" shows only if the IDE takes it into
its message, a change in oobasic.

## Arranging windows (OODOS 2.8) ##

[dflat-compare.md](dflat-compare.md) designs, and the owner decided (2026-12-11), Window menu commands to arrange the
document windows and a line-by-line Compare. Its milestone A is built: Tile side by side, Tile stacked and Cascade, in
D-Flat (`arrange.c`, in `CODE5`, new and ours), so a program gets them with a few lines of its menu. Compare is
milestones B and C: B is built ([below](#comparing-two-windows-oodos-28)), C (copying across) is not yet.

- **The commands** `ID_TILESIDE`, `ID_TILESTACK` and `ID_CASCADE` (after `ID_WRAPAROUND`) reach the application
  window's procedure (`applicat.c`), which calls `ArrangeWindows`. They place the windows once: tiles in a grid that
  never makes a window's text smaller than 24 x 4 cells (at most 12 tiles), the active window first, then the others
  from front to back; Cascade each a row down and two columns right of the one behind, the active one in front, the
  series starting again past 8. A maximized window is restored first and its tile becomes its restored place
  (`RestoredRC`); tiles lose their shadow, cascaded windows have one. Everything is moved while the application window
  is hidden, then it is shown once: about a quarter of a second for three windows (a measurement, said by the test).
- **Shift+F4** tiles side by side, and pressed again while the windows are so, stacked. `applicat.c` takes it when the
  program's menu has `ID_TILESIDE`, so a program without the items (Basic until its milestone D) is unchanged. The
  edit box now passes Shift+F2-F10 up, as it does F1-F10 (`keys.h` names them under `OODOS2`; `keys.c` labels
  Shift+F4): before, one of them went on to its typing, which **deleted a marked block** (dflat-compare.md, section 8;
  seen on the emulator, and now a test).
- **The Window menu's slots by command.** `PrepWindowMenu` finds Close all, the first `ID_WINDOW` and More Windows by
  their commands (`WindowMenuSlots`), and `ChooseWindow` counts from that first slot, so a program puts items above
  them. Tile and Cascade are dim with fewer than two windows, and with none the separator above Close all goes with it
  (`PrepArrangeItems`). Basic fills its own Window menu by command already (oobasic's `docs/basic-ide-2.8.md`, section
  11), and its `ob_ide` suite passes against this D-Flat.
- **The icon row.** Minimized windows' icons line up along the bottom of the client area, right to left, as many to a
  row as fit (seven at 78 columns); the tiles go above them. A window minimized takes the first place no other icon
  covers (`IconPlace`, from `normal.c`'s `PositionIcon`): D-Flat's own search moved past the first icon in its way and
  stopped looking, so **a third icon lay on the second** (dflat-compare.md, section 8; seen on the emulator, and now a
  test).

**Sizes** (EDIT's `EDIT.map`, against `main` at `4bdd254`): `arrange.c` is 6,722 bytes of `CODE5` (the design guessed
1,500: oocc's code for the RECTs and window walks is larger than its 14-17 bytes a line); `applicat.c` grew by 403
bytes and `normal.c` by 40 (`CODE2`, 443 in all), `editbox.c` by 57 (`CODE3`); the data segment by 97 (the menu items,
the key's label). In use after it, in EDIT: `CODE2` 59,727 (5,809 free), `CODE3` 61,719 (3,817 free), `CODE5` 18,906
(46,630 free). Basic's IDE (oobasic `main` at `2223aff`, built on this) links the same D-Flat modules, so the same
bytes in the same banks, and the same room left (its `CODE2`-`CODE5` are EDIT's to the byte); its data segment grows by
19, and its `COMMAND.816` by 7,857 bytes, EDIT's by 7,963.

**Tested** in `test_oo2_dflat`, in EDIT: three windows tiled side by side and stacked by the menu and by Shift+F4 (each
window's frame corners), Maximize then Restore back to the tile, a key typed into the active window, a window chosen
from the Window menu below the new items; two windows each way and four (2 x 2), and four cascaded (71 x 23 each); a
minimized window left an icon with the tiles above it; the items dim with one window and Shift+F4 then changing
nothing, their help page; and the two mends above. In the Mac app: three files tiled each way and cascaded.

## Comparing two windows (OODOS 2.8) ##

Milestone B of [dflat-compare.md](dflat-compare.md) (section 2; section 11 lists the choices made in the building):
Window, Compare... in D-Flat (`compare.c`, in `CODE5`, new and ours), so a program gets it with five lines of its menu.
EDIT has them; Basic's is milestone D.

- **The commands** `ID_COMPARE`, `ID_NEXTDIFF`, `ID_PREVDIFF` and `ID_ENDCOMPARE` (after `ID_CASCADE`) reach the
  application window's procedure, which calls `CompareCommand`. `PrepArrangeItems` calls `PrepCompareItems`, which
  names the first "Compare again..." while comparing, enables it with one window or more (its dialog's File... opens a
  second), and the other three only while comparing. `MAXSELECTIONS` is 24 under `OODOS2` (it was 20): the Window
  menu's items above its nine windows now take 12, and milestone C adds two.
- **The dialog** (`CompareDB`): the other document windows in a list, the one being compared with (while comparing)
  or the next window chosen at first; File..., which sends the application `ID_OPEN` and compares with the window that opens;
  Ignore blanks and Ignore case (kept for the session, as D-Flat keeps a dialog's boxes). On OK the hourglass and
  "Comparing...", the texts matched, the two windows restored and placed side by side by `ArrangePair` (`arrange.c`,
  the chosen-from window on the left, the area above any icons), the others left behind.
- **The matching**, as section 2 designs it: each line's 16-bit hash (`dfp_linehash`, in the port's `oo2str.s`,
  `h * 33 + c`, blanks and case left out if asked) kept per side; a chained table numbering the region's lines,
  confirming an equal hash by `dfp_lineeq`; the common head and tail; Myers forward to 128 differing lines, keeping
  each step's diagonals for the way back (16.8 KB while it runs; simpler than the linear-space form, and exact within
  its reach); past that the unique lines as anchors, by patience sorting, and each gap again; a gap with no anchor
  one changed block; a one-line-against-one gap a changed line without Myers's setting up. 8,000 lines a side at
  most: past that it says so and doesn't compare.
- **Shown** by three hooks: `textbox.c`'s `WriteTextLine` asks `CompareLineColor` (cyan changed, green only on this
  side; monochrome, bright text; reverse, a bright ground), `window.c`'s `RepaintBorder` asks `CompareFrame` for the
  left frame's `*`, `+` and `^` (the current difference's reversed), and `applicat.c`'s `ADDSTATUS` asks
  `CompareStatus` to add "Difference 2 of 5", "5 differences" or "No differences" to the program's status text (EDIT's
  line and column are sent there already, so the count follows the cursor).
- **After each event** (`message.c`, after each dispatched event and each posted message), `CompareAfter`: the texts
  matched again where they changed; the other window scrolled so the line matching the leader's cursor line is on the
  same row, from the same column, its cursor on that line; the marks and the count redrawn when the current difference
  changes. **Changes** come from `undo.c`, which every change already passes (`UndoChange`, the typing fast path,
  Undo, Redo; a whole new text, `UndoSetText` or `UndoClear`, is matched again whole): `CompareTouched` keeps the
  first line touched and the bytes after the change that weren't; the region between them is hashed again and matched
  against the other side's lines there, and the differences below it moved.
- **Keys**: the port gives Alt with each arrow a code of its own (`ALT_UP`, `ALT_DN`, `ALT_LEFT`, `ALT_RIGHT`, from
  values no key gave); the edit box passes Alt keys up already, and the menu's accelerators take Alt+Down and Alt+Up.
  Left and Right wait for milestone C.
- **The end**: End compare, closing either window (`normal.c`'s `CloseWindowMsg` calls `CompareGone`), or Compare
  again; the colours and marks go, the windows stay.

**Sizes** (EDIT's `EDIT.map`, against `main` at `a38424b`): `compare.c` is 20,757 bytes of `CODE5` (the design
guessed some 9,000-10,000: its matching alone was 3,549 in the bench; the dialog, the region re-matching and the
window hooks are the rest), its data 919 bytes (the dialog), read-only 384, BSS 909. The hooks: `CODE2` 138 bytes
(`applicat.c` 80, `window.c` 43, `normal.c` 17, `message.c` 2 fewer), `CODE3` 33 (`textbox.c`), `CODE` 330 (the hash
and compare in `oo2str.s` 278, the Alt+arrow codes 52); the menus' data 896 more (`MAXSELECTIONS`, the items). In use
after it, in EDIT: `CODE2` 59,865 (5,671 free), `CODE3` 61,752 (3,784 free), `CODE5` 40,716 (24,820 free), the data
bank 46,695 (18,841 free). `COMMAND.816` grows by 30,142 bytes (331,189 to 361,331).

**Memory while comparing** (by reading the code; the heap's objects, freed at the end): kept, each line's hash (2
bytes a line a side) and the differences (8 bytes each); while a region is matched, its lines' numbers (2 bytes a
line), the table (at most 8,192 heads of 2 bytes, and 4 bytes a line), Myers's trace (16.8 KB), the anchors' arrays
(about 11 bytes a line), the gaps' stack (8 bytes a line) and the differences found (8 bytes each): for two
2,000-line texts about 9 KB kept and some 125 KB more for the moment of a whole compare. Re-matching after an edit uses the same for the region's lines only.

**Times** (the machine's, said by `test_oo2_dflat`, from Enter on OK to the count on the status bar, the two windows
tiled and drawn; not pinned): two 2,000-line texts (38,000 bytes each) with 10 lines changed, 1.5 s; with 100, 3.0 s;
with every other line, 2.7 s; two of 61,440 bytes with 96 changed, 3.3 s. Of the 1.5 s, the matching is about 0.6 s,
the tiling and drawing the rest (sampled by the program counter). Next difference, the two windows level, 0.2 s. The
first build took 6.9 s on every other line: Myers's array was set up whole for each of the 1,000 one-line gaps;
now only the two diagonals a step adds are.

**Tested** in `test_oo2_dflat`: on the host, `compare.c`'s matching (`COMPARE_HOST`, with `undo.c`): a changed, an
inserted and a deleted line, two lines with the same hash told apart, the choices; seeded random texts against a
host table of the fewest differing lines (every result valid; within Myers's reach, the fewest); seeded random edits
to either side, with Undo, Redo and new texts, matched again after each event and checked valid; 2,000 lines with
every other changed. In EDIT: the marks and colours where they belong; Alt+Down and Alt+Up through every difference,
none skipped, the two windows level, the current one's mark reversed, the end staying; Page Down followed; a line typed
into and taken back by Undo, the line put in deleted, and Ignore blanks with Ignore case; End compare and closing
either window; File... with one window, and the dialog's help; the times above.


## Copying a difference across (OODOS 2.8) ##

Milestone C of [dflat-compare.md](dflat-compare.md) (section 2; section 12 lists the choices made in the building):
Copy to the right and Copy to the left, which make the current difference alike by putting one side's lines in place
of the other's.

- **The commands** `ID_COPYTORIGHT` and `ID_COPYTOLEFT` (after `ID_IGNORECASE`) reach `CompareCommand` as the other
  compare commands do; `PrepCompareItems` enables them only while comparing. `MAXSELECTIONS` is 26 under `OODOS2`.
- **The copy** (`compare.c`'s `copyacross`): the source and receiving windows by their places on the screen (right,
  or lower), the difference by `atdiff`; the bytes of the receiving window's lines replaced by the source's in one
  `UndoChange` (`UK_OTHER`), the text grown with `DFrealloc` as `PasteText` does, the line table built again, the
  block let go. `CompareAfter` matches the region again after the event, as after any edit.
- **Keys:** the port gives Alt and Shift with Left and Right `ALT_SHIFT_LEFT` and `ALT_SHIFT_RIGHT`; `keys.c` labels
  them for the menus. `message.c` notes Alt as pressed only when it goes down, and `applicat.c` no longer notes it at
  every shift change, so Shift let go before Alt after Alt+Shift+Right isn't taken for a tap of Alt (the menu bar).

**Sizes** (EDIT's `EDIT.map`, against `main` at `6065e7c`): `compare.c` 23,137 bytes of `CODE5` (2,380 more); `CODE2`
34 more (`message.c` 21, `applicat.c` 13); `CODE` 28 more (`oo2input.c`); `CODE3` unchanged; the data bank 1,005 more
(the menus' two more slots, the items, `keys.c`'s labels). In use after it, in EDIT: `CODE2` 59,899 (5,637 free),
`CODE3` 61,752 (3,784 free), `CODE5` 43,096 (22,440 free), the data bank 47,832 (17,704 free). `COMMAND.816` 366,196
bytes (3,659 more).

**Tested** in `test_oo2_dflat`: a changed line copied to the right, the two alike and the count one less; Undo in the
window copied from takes nothing back, in the receiving one the whole copy; Copy to the left with no lines on the right
deletes the left's line put in, and with lines only on the right puts them in on the left; stacked, Right copies from
the upper window to the lower; into EDIT `-R` nothing is copied, by the key or the menu. In the Mac app: two files
merged by the Window menu and, with Settings ▸ Keyboard's Option-arrows off, by Option+Shift with the arrows; Ctrl+Z
in the receiving window.

## Comparing by a program's key (OODOS 2.8) ##

For milestone D of [dflat-compare.md](dflat-compare.md) (Basic's compare; section 13 there): section 2's "In Basic: by
line number or by text", the part of the matching a program supplies. D-Flat knows nothing of BASIC; EDIT gives no
key and is as before.

- **`CompareKeyed(key, label)`** (`dflat.h`), called once by the program: `key(line, &skip)` gives a line's key, or
  `CK_NONE`, and in `skip` the characters it takes at the line's start; `label` is the dialog's check box for it
  (Basic's "Match lines by ~number:").
- **The dialog** has the box (`ID_COMPAREKEY`, after `ID_COPYTOLEFT`) only with a key: its two controls are
  `CompareDB`'s last, and without a key the first is made the controls' end (class 0), the dialog a row shorter.
  On at first, then kept for the session as the other boxes are. On gives `CF_KEY`, off `CF_SKIPKEY`.
- **`CF_KEY`** (`compare.c`'s `bykey`, from `region`): the region's lines whose key is once on each side are paired,
  the longest chain of pairs in order on both kept (patience sorting, as the anchors), and in order each gap before
  a pair is matched by text (the head and tail, Myers, the anchors), then the pair itself: alike, the same; else one
  line changed against one. A re-match after an edit goes through `region` too, so it pairs by key the same way.
- **`CF_SKIPKEY`**: a line is hashed and confirmed from past its key's characters (`cmpline`), so two programs that
  differ only by their numbers match line for line.
- **The count for the program:** `CompareWhere(wnd, &count)` gives the difference at `wnd`'s cursor (-1 none, -2 if
  `wnd` isn't one of the two) and the count; with `CompareOwnStatus` set, `CompareStatus` leaves the program's status
  text alone, for a program that lays out its own status line (Basic's line and column are at its right).
- **What the marks can show:** a difference is a block with an alike line on each side of it, so a changed line next
  to a line only on one side is one block, marked changed on both sides (`*`), as in any compare.

**Sizes** (EDIT's `EDIT.map`, against `main` at `fb7d0b9`): `CODE5` 2,630 bytes more (45,726 in use, 19,810 free),
the data bank 28 more (the box's two controls, the switches), `COMMAND.816` 369,376 bytes (3,180 more). The rest
unchanged.

**Tested** in `test_oo2_dflat`, on the host: by number, line 120 edited one changed line against 120, a line put in
only on its side, a line with another number's text not paired with it, unnumbered lines and a number twice matched by
text between pairs; by text with the numbers set aside, a renumbered copy matched line for line with only the moved
`GOTO` marked, by number every line changed, and without a key `CF_SKIPKEY` doing nothing; seeded random tidy
programs, edited a line at a time and matched again by region, then whole: every number on both sides with the same
statement unmarked and paired with its number, with another statement marked on both. EDIT's compare cases as they
were. Basic's dialog and status are oobasic's `ob_ide`.
