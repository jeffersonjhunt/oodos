# S12b: the video group, and the kernel's own start of the card #

What part b of [stage S12](oodos2.md) built, on branch `feat/s12b-video` (2026-12-04; the owner approved the plan
that day). It has two parts. **The first is S2's P3** ([s2-boot.md](s2-boot.md)): the kernel starts the OO-2's video
card itself, from `FREEALL`, with its own palette, font and text surface. **The second is group `$10`, video:** the
calls a native program makes to draw, in the card's own terms, with the display held by one program at a time and
the console's screen given back however the program ends. It keeps the rules every device group shares, S12a's:
[D10, "The device groups' common rules"](oodos2.md#the-device-groups-common-rules), and the Programmer's Guide's
[chapter 7](../../docs/oodos2-programmers-guide/07-devices.md#the-rules-every-device-group-shares); this record gives
only what is video's own (merged with S12a's main, build 12: below).
Each choice D1-D14 and the plan didn't settle is marked **PROPOSED**, with a recommendation; they are gathered at the
end.

**The short version.**

- **`oodos2/kernel/video.s`**, the video card's class driver: the command ring (moved from `console.s`, its buffers
  out of the kernel's direct page), the start at boot, the program's end (`vid_end`), and the group's 13 calls.
- **The start:** the card found and checked, READY, CTRL's RESET, READY, **`FREEALL`**, then the kernel's three
  handles: the console's **palette** (`$40`, 16 colours, held through the aperture), its **font** (`$41`, copied in
  through the aperture and let go) and its **text** (`$42`, 80 x 30 cells, held: `console.s` writes it), then the
  registers, CTRL last. The banner and the console are on the screen and COM1 as before.
- **The font** is oo-2's `backplane/bios/font/vga8x16.bin`, the ROM's: IBM VGA 8x16 from VileR's Ultimate Oldschool
  PC Font Pack v2.2, **CC BY-SA 4.0**. `tools/oo2_refresh.py` copies it into `oo2/font/` with its README (the credit)
  and its licence; `oo2/MANIFEST` holds the three by sha256; `video.s` `.incbin`s it, so `BOOT.BIN` carries it. The
  repository's README says so under "Licence".
- **Group `$10`:** `VID_INFO`, `VID_OPEN`, `VID_CLOSE`, `VID_ALLOC`, `VID_FREE`, `VID_MAP`, `VID_UNMAP`,
  `VID_PALSET`, `VID_PALGET`, `VID_LAYER`, `VID_DISPLAY`, `VID_SPRITES`, `VID_DRAW` (`$1000`-`$100C`), interface
  version 1 (`OS_IFACE_VID`), whether or not the card is there; `OS_GROUPS` S12a's `$15`, with `$10` filled. One
  new error, **`E_APERTURE` (`$19`, 25)**. C: `vid_*` in `os.h`, with `vid_fill` and `vid_vsync`.
- **Tests:** `test_oo2_video` (six cases, with `progs/vidt.c` run from the shell as `VIDT`); `test_oo2_call` and
  `test_oo2_shell` updated for group `$10`.

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/video.s` | new: the driver (the start, `dp_send`, `dp_reply`, `vid_end`, `vd_close`, the 13 handlers, the card's statuses mapped to D1's errors), the console's registers and palette, the font's `.incbin` |
| `oodos2/kernel/console.s` | the card's start and the ring moved out to `video.s`; the screen's code stays (`scr_putc`, `scr_lf`'s scroll by VSCROLL) |
| `oodos2/kernel/oscall.s`, `dev.s` | the group table's `$10`, `g_vid`; `dev.s`'s `dev_end` (S12a's, from `prog_end`) calls `vid_end` first |
| `oodos2/kernel/kernel.inc`, `Makefile` | the shared names; `video.o`; `--bin-include-dir ../../oo2` and the font as `video.o`'s input |
| `oodos2/include/os.inc`, `os.h`, `oodos2/lib/os.c` | the functions, `OS_IFACE_VID`, `E_APERTURE`, the values (`VFMT_`, `VSF_`, `VLT_`, `VCF_`, `VLW_`, `VLF_`, `VDW_`, `VDF_`, `VIF_`, `VOP_`) and the blocks (`VIN_`, `VSB_`, `VPB_`, `VLB_`, `VDB_`, `VSP_`, `VWB_`; the structs), the wrappers |
| `oodos2/shell/cmds.c` | `VER`'s interfaces: the groups there are (version not 0), numbered in hex (17 groups made the old line wrap and print `$010`); S12a made the same change, and its code was kept at the merge |
| `oo2/font/`, `oo2/MANIFEST`, `tools/oo2_refresh.py` | the font, its credit and licence, copied from oo-2 63bc164 and checked |
| `tools/os_names.py` | the video names compared too |
| `test/oo2/` | `test_oo2_video.cpp`, `progs/vidt.c`, the CMake entries (VIDT on `progcard.img`, the font a dependency of `BOOT.BIN`); `test_oo2_call.cpp`'s and `test_oo2_shell.cpp`'s group lines |
| `docs/oodos2-programmers-guide/` | chapter 8, Video (new); chapter 3's group `$10` entries `os-1000`-`os-100c`; chapter 1's groups and errors; chapter 4's wrappers |
| `docs/oodos2-users-guide/03-commands.md` | `VER`'s line |

## The kernel's own start of the card ##

`vid_init`, at boot where S2's was (after `con_init` and `kbd_init`, before the banner):

1. **Found and checked.** The record's card table gives a protocol card (`RCF_DP`) of the video class; the card
   itself is checked on the bus (its ID byte, `DP_MAGIC`, `DP_CLASS`), the record being advice (D7). `RBF_SCREEN`
   (whether the ROM's console was up) no longer matters: the kernel needs nothing the ROM made.
2. **READY**, 1 s at most; **CTRL's RESET** (the rings emptied, the registers cleared, card memory kept); READY again.
3. **`FREEALL`**: the ROM's palette, font and text (its handles 1-3) freed.
4. **The palette**, handle `$40`, 512 bytes, `MAPPABLE` and `CLEAR`: `MEM_HOST`, then its first 16 entries written
   through the aperture (the PC's text colours, the ROM's values). It stays held: its aperture address is kept
   (`vd_pal`) for `VID_OPEN`'s copy.
5. **The font**, handle `$41`, 4,096 bytes: `MEM_HOST`, the 4,096 bytes copied from `BOOT.BIN` through the aperture,
   then `MEM_UNMAP`: the display reads it by its handle, and its aperture room goes back.
6. **The text**, handle `$42`, 4,800 bytes, `MAPPABLE`: `MEM_HOST`, its address into `sc_cells`; `scr_clear`.
7. **The registers** (`con_regs`, from a table): PAL `$40`, the border 0, SPRTAB, SPRIMG and SPRCTL 0, layer 0 text 80
   over MAP `$42` and TILE `$41`, HSCROLL and PALOFS 0, layer 1 all 0, then VSCROLL (the console's top row), then
   CTRL `VIDEO_ON_L0` (`$03`) last.

A failure at any step says `video: <why>; the console is COM1's alone` on COM1 and leaves the screen off; the
group's version stays 1 (the common rules), and `VID_OPEN` is then `E_NODEV`. What the kernel holds through the aperture is about 5.5 KB (the palette and the text).

**The kernel's handles** are `$40`-`$44` (**PROPOSED, P1**): the console's three, and while a program holds the
display its palette (`$43`) and sprite table (`$44`). They differ from the ROM's 1-3, so a test sees that `FREEALL`
happened. Program surfaces are `$0100`-`$011F`.

## The group's calls ##

Every call but `VID_INFO` and `VID_OPEN` needs the caller to hold the display (**PROPOSED, P3**): otherwise
`E_NOTFOUND` if no one holds it (with no card, no one does), `E_BUSY` if another program does, as the common rules
have it; `VID_OPEN` with no card is `E_NODEV`. `VID_INFO` is open to any program. A block is checked whole (its `LEN` at least the layout's size, `E_BADARG`) and
every value in it before anything is written, so a refused call changes nothing. The entries are chapter 3's
`os-1000`-`os-100c`; chapter 8 is the guide.

| Number | Name | In | What |
|---|---|---|---|
| `$1000` | `VID_INFO` | A/Y a `VIN_` block (its room) | flags (`VIF_CARD`, `VIF_OPEN`), the holder's ID, the firmware, `MEMSIZE`, the feature bytes, the aperture's address and size, card memory free (`MEM_INFO`) |
| `$1001` | `VID_OPEN` | A 0 | the display the caller's (below); `E_BUSY` if held, the caller's own second open too |
| `$1002` | `VID_CLOSE` | | the console's screen back (below) |
| `$1003` | `VID_ALLOC` | A/Y a `VSB_` block: width, height, format, flags | `SURF_ALLOC` of the next free slot's handle; A the surface; the pitch and size into the block; `E_FULL` past 32 |
| `$1004` | `VID_FREE` | A a surface | `MEM_FREE` |
| `$1005` | `VID_MAP` | A a surface | `MEM_HOST`: A and X its aperture address |
| `$1006` | `VID_UNMAP` | A a surface | `MEM_UNMAP` |
| `$1007` | `VID_PALSET` | A/Y a `VPB_` block: first, count, a buffer | the entries written into the program's palette through the aperture |
| `$1008` | `VID_PALGET` | the same | read back |
| `$1009` | `VID_LAYER` | A/Y a `VLB_` block | what `VLB_WHICH` names of layer 0's or 1's registers: shown or not (CTRL), CONFIG, MAP, TILE, the scrolls, PALOFS |
| `$100A` | `VID_DISPLAY` | A/Y a `VDB_` block | the sprites on or off and FULL (CTRL bit 3, SPRCTL), the border, SPRIMG |
| `$100B` | `VID_SPRITES` | A/Y a `VSP_` block | 8-byte entries into the program's sprite table through the aperture |
| `$100C` | `VID_DRAW` | A/Y a `VWB_` block: op, arglen, args | FILL, COPY, BLIT, DRAWLINE, DRAWTEXT or VSYNC, its arguments as the card takes them, each surface it names checked; the reply waited for |

**Ownership** is S3's owner byte, the process ID: `vs_own[32]` holds each surface's owner, `vd_owner` the display's
holder. A surface named in a block or a draw command must be the caller's (`E_NOTFOUND`): another program's, and the
kernel's handles, are refused, so a program can't free or draw into the console's text or font. `VOP_TEXT`'s font 0
is the console's font (**PROPOSED, P8**).

**The card's statuses** become D1's errors: UNKNOWN `E_UNSUPP`; PARAM, LENGTH, RANGE and FORMAT `E_BADARG`; HANDLE
`E_NOTFOUND`; MEMORY `E_NOMEM`; BUSY `E_BUSY`; APERTURE `E_APERTURE`; anything else, and no reply within 1 s, `E_IO`.

**Replies are polled** (**PROPOSED, P11**): the kernel sends one command with its one tag and reads events until
that command's REPLY, giving each event's room back; another event (none is asked for) is passed over. A reply is
copied no further than its own length, so a read never runs past the event ring into the next card's block.

## The display held, and given back ##

**`VID_OPEN`** allocates and maps the program's palette (`$43`, a copy of the console's) and sprite table (`$44`,
cleared), then writes the registers: CTRL the display alone first (blank, **PROPOSED, P4**), the border, SPRIMG,
SPRCTL and both layers 0, PAL `$43`, SPRTAB `$44`. It keeps `sc_on` and clears it: **the console is COM1's alone
while a program holds the display** (**PROPOSED, P5**).

**`vd_close`**, for `VID_CLOSE` and for a program's end: the console's registers (`con_regs`: its palette, its text
and font, VSCROLL its top row, layer 1, the sprites and the border off, CTRL last), then a **VSYNC**, so that the
registers have latched before anything they named is let go; `sc_on` back; each of the holder's surfaces unmapped
(**PROPOSED, P6**: kept, not freed); `$43` and `$44` freed; `vd_owner` 0. The console's text was never touched, so
the screen comes back exactly as it was.

**A program's end** (`oscall.s`'s `prog_end`, on `OS_EXIT`, `RTL`, Break, `BRK` and `COP` alike) closes its
devices by S12a's `dev_end`, after its files and before its memory, and `dev_end` calls `vid_end(ID)` first: if the ID holds the display, `vd_close`;
then every surface the ID owns is freed (`MEM_FREE`). So the kernel's three handles are all the card holds after
any program's end, which the tests check.

## The aperture's contract ##

The card shows 512 KB of its memory at **`$F00000`-`$F7FFFF`** (banks `$F0`-`$F7`; `VIDEO_APERTURE`). A program
reaches it only as `VID_MAP` gives it:

- **Which addresses:** `VID_MAP` returns the surface's first byte (A the low 16 bits, X the bank). The surface's
  bytes follow, its rows `VSB_PITCH` apart. Nothing else in the aperture is the program's: the kernel's palette and
  text are there too, and a write outside the program's mapped surfaces is its bug.
- **Valid while held:** from `VID_MAP` until `VID_UNMAP`, a draw command naming the surface (the card's rule: naming
  a handle hands it back), `VID_CLOSE`, or the program's end; the next `VID_MAP` may give another address. Only the
  display's holder can map, so the aperture is the holder's alone (but for the kernel's two handles).
- **Unmapped at close:** `vd_close` unmaps each of the holder's surfaces, so none is left in the aperture when the
  display goes back to the console or to another program.
- **Room:** 512 KB less the kernel's ~5.5 KB; `E_APERTURE` when full. `VSF_MAPPABLE` places a surface in the
  aperture's run at allocation; the card moves another there at `MEM_HOST` (the card's book: MAPPABLE is placement,
  not permission; the emulator agrees).
- **Order:** the card applies the program's aperture writes before any command sent after them (the card's rule),
  so no fence is needed between stores and a command.
- **In C:** a surface larger than 64 KB crosses banks, and vbcc's pointer arithmetic stays in a bank (D2's rule, "an
  object never crosses a bank"); `vidt.c` reaches the pixels by `unsigned long` addresses, and chapter 8 says so.

## The tests ##

`test_oo2_video` boots `card.img` (the kernel alone) for the first case and `progcard.img` (the shell; `VIDT.816` in
`/System/Commands`) for the rest, the program run by name. Pixels are read from `Session::video_frame()` after three
frames have passed (a state shows in a frame drawn after the vertical blank that latched it).

| Case | What it checks |
|---|---|
| `the_kernel_starts_the_card_from_freeall_with_its_own_font_and_the_screen_works` | after boot: no `video:` line; the card holds three handles, none of the ROM's 1-3; the font handle's bytes are `oo2/font/vga8x16.bin`'s; the banner's title on `screen_text`, and its 'O' drawn on the frame pixel for pixel from the font (light grey on black) |
| `a_program_draws_a_fill_a_palette_change_the_aperture_a_scroll_and_a_sprite` | `VIDT draw`: a FILL and a rectangle (red, green); entry 1 changed (magenta); row 300 written through the aperture (blue, both ends); HSCROLL 100 (the rectangle 100 to the left); a 16 x 16 full-resolution sprite (yellow inside, not past its edge); the console's lines went to COM1 alone while held; at the close the console back (registers, handles, the prompt on `screen_text`) |
| `the_display_is_exclusive_and_the_calls_refuse_what_they_should` | `VIDT checks`: `E_NOTFOUND` before the open and after the close; a second open `E_BUSY`; a child's open (`PROC_RUN`) `E_BUSY`, and its `VID_ALLOC` `E_BUSY`; `VID_INFO`'s flags closed and open; a palette range, layer 2, an unknown op and a short FILL `E_BADARG`; another's surface, the kernel's text and a freed surface `E_NOTFOUND`; a plain surface mapped |
| `a_program_that_ends_without_closing_gives_the_screen_back_and_its_surfaces_are_freed` | `VIDT exit`: its surface shown, then its end with code 5 and no close: the console back, three handles |
| `a_program_that_faults_holding_the_display_gives_it_back` | `VIDT fault`: `BRK` while holding it: the same |
| `break_in_a_program_holding_the_display_gives_it_back` | `VIDT spin`: Break while holding it: the same |

`vidt.c` also fails to compile if `os.h`'s structs aren't `os.inc`'s sizes. No pinned sizes or cycle counts; no
mutants (proportional testing). Two faults the cases caught while this was built show they look at real things: the
aperture row stayed unwritten (vbcc's pointer sum, above) and the sprite didn't show (a handler's scratch word
clobbered by its surface check).

## Merged with S12a ##

S12a merged first (oodos main `eaee7b4`, build 11) with the device groups' common rules; this branch merged it and
became build 12 (2026-12-04). The rules are D10's and chapter 7's, not restated here. Where this stage had differed
from them, it now follows them:

- **A call on the display the caller doesn't hold:** was `E_NOTOPEN` (a new code, 24); now `E_NOTFOUND` if no one
  holds it, `E_BUSY` if another program does. `E_NOTOPEN` is gone: the rules add a code only when none fits.
- **No video card:** was `E_NOMEDIA` on every call but `VID_INFO`, and the group's version 0; now `VID_OPEN` is
  `E_NODEV` (S12a's 24), the other calls `E_NOTFOUND` (no one holds the display), and the version is 1 whether or not
  the card is there.
- **The owner's end:** was `prog_end` calling `vid_end` itself; now `dev_end`, S12a's, calls it with the other
  devices', in the rules' order (files, devices, memory).
- **`VID_INFO`** reads shared state and is open to any program, as the rules allow; its entry now says so.
- **The error's number:** `E_APERTURE`, the one code this stage adds, is 25 (`$19`), after S12a's `E_NODEV`.

The group table is S12a's 21 groups (`OS_GROUPS` `$15`) with `$10` filled; `VER`'s line, and `test_oo2_call`'s and
`test_oo2_shell`'s, list `$10` with S12a's three.

## For ooe-6502 ##

Nothing was missing for these tests. Two notes for the kit's owner:

- The emulator's `MEM_HOST` maps a handle made without MAPPABLE (moving it into the run), as the card's book allows;
  the book could say outright that MAPPABLE is placement, not permission, since it reads either way.
- A test API to read a protocol card's command ring and event ring by name (rather than by `peek` offsets) would
  have made the one ring fault here quicker to find. Not needed.

## The PROPOSED choices ##

1. **P1. The kernel's handles `$40`-`$44`,** apart from the ROM's 1-3 and the programs' `$0100` up.
   *Recommendation:* as built.
2. **P2. A surface's number is the card's handle** (`$0100`-`$011F`, 32 in all, every program's together).
   *Recommendation:* as built: no translation table, and the number a program sees is the one the card's book and the
   emulator name. Raise the 32 if a real program needs more.
3. **P3. Every call but `VID_INFO` and `VID_OPEN` needs the display held,** `VID_ALLOC` included. *Recommendation:*
   as built: a program that draws off-screen still holds the display, and nothing is left for a program that never
   opened it to clean up. A later interface may let a program prepare surfaces without the display, as an addition.
4. **P4. The open blanks the screen** (layers and sprites off, entry 0 showing) with the program's palette a copy
   of the console's. *Recommendation:* as built.
5. **P5. The console is COM1's alone while a program holds the display,** its text untouched, back on the screen at
   the close. *Alternative:* keep writing the hidden text surface, so that what was said while held shows at the
   close. *Recommendation:* as built: the screen comes back as the program found it, and nothing a program prints
   while it draws is lost (it is on COM1). A program that wants text on its screen draws it (`VOP_TEXT`).
6. **P6. `VID_CLOSE` keeps the program's surfaces, unmapped;** its end frees them. *Recommendation:* as built: a
   program can give the display up and take it back without making its surfaces again.
7. **P7. One new error, `E_APERTURE` (25), for a full aperture.** No other code fits it. (Before the merge with
   S12a this was two, with `E_NOTOPEN`, and `E_NOMEDIA` for no card: the common rules replaced both, above.)
   *Recommendation:* as built.
8. **P8. `VOP_TEXT`'s font 0 is the console's.** *Recommendation:* as built: a program has text without carrying a
   font, and the console's font stays the kernel's.
9. **P9. No `RECT_WRITE`/`RECT_READ` transfers, and no `MEM_WRITE`/`MEM_FILL`, in 2.0's group.** The aperture and
   the draw commands cover drawing; DMA transfers need the DMA channel's ownership rules (S12a's). *Recommendation:*
   add them as operations after 2.0 if a program needs a direct 640 screen (which doesn't fit the aperture).
   **`MEM_WRITE` brought forward into S12e (the owner, 2026-12-05):** `VID_FLOAD` fills a surface from a file by the
   card's `MEM_WRITE` and DMA channel 1 ([s12e-loads-events.md](s12e-loads-events.md)); `RECT_WRITE`, `RECT_READ`
   and `MEM_FILL` stay deferred (after 2.0, an addition).
10. **P10. The font carried as `oo2/font/` by `oo2_refresh.py`,** with oo-2's README (the credit) and its licence,
    checked by sha256 like the register map. *Recommendation:* as built: one source of the font, refreshed with the
    register map, its licence beside it.
11. **P11. Replies polled, one command at a time,** with no use of the card's interrupt. *Recommendation:* as built
    for 2.0 (single-tasking, D8); the card's events (vertical blank, collisions) as a program's events come with
    S12a's input-event group. **Brought forward into S12e (the owner, 2026-12-05) for the sound card:** its events
    come by its interrupt into the input queue ([s12e-loads-events.md](s12e-loads-events.md)); video's replies stay
    polled, and its events (vertical blank, collisions) stay deferred (after 2.0, an addition).
12. **P12. `VER` lists the groups there are, in hex,** leaving out version-0 groups (`$02` among them).
    *Recommendation:* as built: 17 groups in one line wrapped the screen. (S12a's merge made the same change.)
