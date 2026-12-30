# 5. OOBASIC

The BASIC on the OO-2's card: how to start it, and where it differs from a PC's and from the OO-1's. This chapter isn't
a BASIC manual. It is for a reader with one at hand, the IBM Personal Computer BASIC Reference, third edition (May 1984,
BASIC 3.0): what that manual says, OOBASIC does, but for what this chapter lists. A page number (p. 312, or A-8 for an
appendix's page) is that manual's printed page.

OOBASIC is an altered version of Microsoft's GW-BASIC, whose 1983 source Microsoft released under the MIT licence; it
isn't the original, and Microsoft isn't responsible for it. `SYSTEM:/Applications/BASIC.APP/OOBASIC.TXT` on the card
has its licences (from OODOS 2.18; until then `LICENSE.TXT`, beside it in `SYSTEM:/System/Commands`; from OODOS 2.8
it draws with the console's font and carries none). It came to OODOS 2.x in 2.3. Its source and tests
are the oobasic repository's; the port's design record is [hw/future/gwbasic2.md](https://github.com/jeffersonjhunt/oodos/blob/8029a99b0b9814687c6a024a46f9597677a0aab5/hw/future/gwbasic2.md).

## Starting and leaving it

OOBASIC is one program, `OOBASIC.816`, in `SYSTEM:/System/Commands`, so it runs by name from any folder:

```
SYSTEM:/> OOBASIC
```

It loads in a moment, and then has the screen:

```
OOBASIC for the OO-2, derived from GW-BASIC
(C) Copyright Microsoft 1982
60671 Bytes free
Ok
```

The bytes free are what a program and its variables have, about 60 KB (the OO-1's had about 34 KB); `FRE(0)` says how
much is left. **SYSTEM** (p. 339) closes the files and goes back to the shell, whose screen is as it was.

**Pause (Break) ends OOBASIC,** as it ends any program, **and the BASIC program in memory is lost.** To stop a BASIC
program and keep it, press **^C**, as Ctrl-Break on a PC.

```
OOBASIC [name] [-F:n] [-S:n] [-C:n] [-M:n]
```

- **name** is a program to load and run at once, as `RUN "name"` would; the heading isn't shown then. It may be a path
  ([below](#files-and-folders)), as the shell's Tab completes one: `OOBASIC TUNE`, `OOBASIC /Documents/Demos/TUNE.BAS`,
  `OOBASIC "My program.BAS"`. If it can't be loaded, OOBASIC says why and ends.
- **The switches** follow, in any order. A `-` starts one if it begins a word and a letter and a `:` come after it,
  so a name may hold a `-` (`MY-GAME.BAS`); a `/` is always part of the name or its path.

| Switch | On the OO-2 |
|---|---|
| `-F:n` (p. 220) | Read and ignored. Three files may be open, #1 to #3, as with the PC's default. |
| `-S:n` (p. 221) | The longest record a random file may have, its LEN, 1 to 32,767; 128 without it. An OPEN with no LEN takes the smaller of 128 and n. |
| `-C:n` (pp. 170, 175, C-4) | Read and ignored: the serial port's buffer is OODOS's. |
| `-M:n` (B-5) | The top of BASIC's memory, up to `&HFFFF`, as `CLEAR ,n` sets it ([below](#call-calls-and-usr)). Its second value isn't taken. |

Any other switch with a `:`, or a number out of range, is `Error detected in command line`, and the prompt comes back.

**Since 2.6** the switches start with `-`. **Removed in 2.7:** the older `/F:n`, `/S:n`, `/C:n` and `/M:n`, deprecated
since 2.5 (on OODOS a switch starts with `-`, and `/` starts a path: [oodos2-freeze.md,
Deprecations](../oodos2-freeze.md#deprecations)). A `/F:3` is now part of the name: `OOBASIC GAME.BAS /F:3`
looks for a program called `GAME.BAS /F:3` and says `File not found`, and `OOBASIC /F:3` alone says `Bad file name`.
After a switch, a `/` is `Error detected in command line`.

Started with `&`, OOBASIC waits, with nothing on the screen, until [`FG`](03-commands.md#sh-fg) brings it up
([chapter 2](02-volumes-and-programs.md#jobs)).

## Its own screen, and the console

OOBASIC works in one of two modes, chosen as it starts:

- **Its own screen,** when the display is free: the VGA screen and the USB keyboard, as GW-BASIC on a PC has them, with
  the full-screen editor, the function keys' line, colours, graphics and sound. A terminal on COM1 shows nothing
  meanwhile.
- **The console,** when there is no video card, another program holds the display, or it runs on COM1: OOBASIC
  reads and writes as any program does, on the terminal it was started on. A line is typed and corrected with Backspace, ^U and ^X, and PRINT's
  output is plain text.

In the console, what needs the screen or its keyboard is `Advanced feature`: SCREEN, COLOR, CLS, LOCATE, WIDTH, KEY,
LCOPY, the graphics statements, SOUND, PLAY, STICK and STRIG. POS is Illegal function call; POINT, PMAP, `SCREEN(` and
CSRLIN are Syntax error. Files, COM2:, DEF SEG, CALL, the clock, ON TIMER and BEEP work as on the screen.

## Files and folders

Files are on OODOS's volumes ([chapter 2](02-volumes-and-programs.md#volumes-and-paths)), and a name in BASIC is a
path:

```
LOAD "TUNE"
LOAD "SYSTEM:/Documents/Demos/TUNE"
SAVE "WORK:\Games\My first game"
CHDIR "/Documents/Demos"
FILES "F*.BAS"
```

- **A path** is a volume's name and `:` if it isn't the current volume, then folders and a name, with `/` or `\` between
  them. A single letter before the `:` is a volume of that name, not a drive. OOBASIC starts in the shell's current
  folder; CHDIR moves it.
- **Names** are the volume's: on an OOFS volume of any length, spaces and all, kept in the case given and found in
  either. `.BAS` is added to a last name with no `.` where the manual says so (LOAD, SAVE, RUN, CHAIN, MERGE, BLOAD,
  BSAVE); a `.` at its end keeps it off.
- **A CP/M volume** has the OO-1's names, 8 characters and a type of 3 (a longer one is Bad file name), and no folders.
  A program saved on the OO-1 loads from it as it is.
- **CHDIR, MKDIR and RMDIR** (pp. 23, 189, 301) do what the manual says. A folder that isn't there is Path not found;
  MKDIR of a name that is there, or RMDIR of a folder with something in it, Path/File access error.
- **FILES** (p. 102) prints the folder's name, its entries in columns, a folder's with a `/` after it, then the bytes
  free on the volume. `FILES "folder"` lists that folder, and `*` and `?` match names in either case. Hidden and system
  files aren't listed, and BASIC leaves system files alone.
- **A file being written** gathers up to 2 KB in memory, and is written when that fills, at CLOSE, before a file is
  opened or listed, while the program waits for a line or a key, and at the prompt (OODOS 2.4). Switching off or
  resetting the machine while a program writes can lose that much.
- **OPEN for output, SAVE and BSAVE** of a folder's name are Path/File access error; the folder is kept (OODOS 2.4).
- **KILL** takes `*` and `?` too, and then deletes every file that matches. **NAME** renames within a volume; across
  two it is Rename across disks.
- **Three files** may be open at once, #1 to #3. A fourth number is Bad file number.
- **A program written elsewhere** as text must have each line ended by CR and LF. With LF alone, as Linux and a Mac
  write it, OOBASIC takes the lines as one (a PC's does too).
- **ERDEV and ERDEV$** (pp. 91-93) are OODOS's number for the last disk error
  ([chapter 2](02-volumes-and-programs.md#errors)) and its volume's name, `WORK:`; 0 and "" before any.

## The screen

SCREEN 0, 1 and 2 are the manual's (pp. 312-314): text, 320 x 200 in four colours and 640 x 200 in two. The OO-2 adds,
as the OO-1 does:

- **Thirty rows.** `WIDTH n,m` (n 40 or 80, m 25 or 30) sets the rows too. With 25 the text is in the middle of the
  screen, and the bands above and below are the border, in COLOR's third colour. SCREEN 1 and 2 have 25 only.
- **`CLS n`:** `CLS 0` clears everything, as CLS does, `CLS 1` the graphics alone and `CLS 2` the text alone.
- **SCREEN 10 to 13:**

| SCREEN | Pixels | Colours | Text | `COLOR` | Page, for DEF SEG |
|---|---|---|---|---|---|
| 10 | 256 x 240, each shown as 2 x 2, in the middle | 256, the fixed palette below | 40 x 30 | `COLOR [background]` | 61,440 bytes: 256 a row, a byte a pixel |
| 11 | 512 x 480, in the middle | 16, SCREEN 0's | 80 x 30 | `COLOR [background]` | its first 64 KB: rows 0-255, 256 bytes a row, two pixels a byte |
| 12 | 640 x 480 | 2 | 80 x 30 | none: Illegal function call | 38,400 bytes: 80 a row, eight pixels a byte |
| 13 | 640 x 480 | 256, SCREEN 10's palette | 80 x 30 | `COLOR [background]` | its first 64 KB: 640 bytes a row, so rows 0-101 and part of 102 |

- **The palette of SCREEN 10 and 13** is fixed: colours 0 to 15 are SCREEN 0's, and 16 to 255 are 16 + 40 x r + 5 x g +
  b for red r 0-5, green g 0-7 and blue b 0-4, from black (16) to white (255).
- **In SCREEN 10 to 13** the default colour is the mode's last (255, 15, 1 and 255), the pixels are square, so a
  circle's aspect is 1, and there is one page. WIDTH 80 in SCREEN 10 is SCREEN 11, and WIDTH 40 in SCREEN 11 is SCREEN
  10. `COLOR [background]` sets the colour behind every pixel of colour 0 to one of SCREEN 0's sixteen.
- **Not QBasic's SCREEN 13.** Microsoft's later BASICs used that number for 320 x 200; here it is 640 x 480, so a
  program written for them draws in the top left quarter.

**The text over the graphics** is a layer of its own, not drawn into the picture: PRINT doesn't rub out pixels, POINT
doesn't see the text, and the text scrolls by itself. CLS clears both.

**The function keys' line** is the text's last row. `KEY OFF` takes it away, which a picture in SCREEN 10 to 13
usually wants.

**COLOR in the text mode** (pp. 38-41) takes 0 to 255 for each value and keeps the low bits. A colour past a graphics
mode's last is the last. PALETTE isn't in BASIC 3.0: the word is Syntax error.

### Graphics statements

PSET, PRESET, POINT, LINE, CIRCLE, PAINT, DRAW, GET, PUT, VIEW, WINDOW and PMAP are the manual's (pp. 28-31, 72-77,
115-117, 155-159, 236-245, 256-260, 277-285, 356-361, 370-374), and draw the OO-1's pixels. Where the manual leaves the
detail open:

- A line off the screen is clipped on its own slope. LINE's style starts afresh at each statement, and a B box takes it
  on round its sides.
- CLS in a viewport clears the viewport alone, and leaves the text. RUN, CLEAR, NEW and a change of mode end VIEW and
  WINDOW.
- PAINT's tile with no background given has CHR$(0) as its background. PAINT from a point off the screen paints nothing.
- GET and PUT keep the manual's array format at each mode's bits a pixel: 8, 4, 1 and 8 in SCREEN 10 to 13.
- PEN: there is no light pen. ON PEN never traps, and PEN(n) is Illegal function call unless PEN is ON, then 0.

## Sound

SOUND, PLAY and BEEP play on the sound card's tone generator, one voice, as a PC's speaker (pp. 10, 250-255, 323-325).

- **OOBASIC holds the sound card** from its first SOUND, PLAY or BEEP until SYSTEM. With no sound card, or with
  another program holding it, SOUND and PLAY are Illegal function call, and BEEP rings OODOS's own bell.
- **SOUND's** frequency is 37 to 32,767 Hz; past 20,000 Hz the note is a rest. Its length is in the PC's clock ticks,
  18.2 a second.
- **PLAY** is the manual's language; P0 is Illegal function call. MN and MS shorten a note within its length.
- **In MF** (music foreground) a PLAY or SOUND ends as its last note starts. **In MB** (background) the program goes on
  while up to 32 notes wait. **PLAY(n)** counts the notes waiting with the one sounding, and is 0 in MF; **ON PLAY(n)**
  traps as that count falls from n to n - 1.
- **BEEP,** and PRINT CHR$(7), sound 800 Hz for a quarter of a second, over any music.
- STOP and END leave background music playing, for CONT; ^C, RUN and SYSTEM stop it.

## The keyboard, the joysticks and the clock

On its own screen OOBASIC reads the USB keyboard as a PC's, with a US layout.

- **^C** breaks a program; **^S** pauses its output until a key. **Pause** ends OOBASIC (above).
- **Letters** come as typed: lower case, and capitals with Shift. Caps Lock does nothing in OOBASIC (from 2.14). A key held repeats after half a second, 30 times a second.
- **INKEY$** gives the PC's codes (D-6 to D-7), a character, or CHR$(0) and a scan code for a key with none. The keypad
  always gives digits; Alt with them doesn't type a character by its code.
- **The function keys** F1 to F10 type their texts (pp. 142-147). F6's is still the PC's `,"LPT1:"`, though there is
  no printer.
- **KEY 15 to 20** (E-1) trap the key and shift state they are given; Num Lock is ignored, and ^C is never one.
- **ON KEY, ON TIMER, ON PLAY, ON COM and ON STRIG** are looked for at every eighth statement, a few thousandths of a
  second.
- **STICK** (p. 329) reads the game port's four paddles, 0 to 255, where a PC's joystick reads about 1 to 200.
  **STRIG** (pp. 334-336): joystick A has the port's buttons 1 and 2, and B button 3. USB gamepads aren't joysticks.

**TIMER** (p. 344) is the seconds since midnight, to the millisecond as far as a single precision number holds it. The
first TIMER, and the first after the clock is set, may wait up to a second for the clock's next second. **DATE$**
(p. 57) takes the years 2000 to 2099 alone, in four digits. Setting DATE$ or **TIME$** makes the clock's seconds 0.

## COM2

`COM2:` is the serial card's second port. `COM1:` is the console's, and is Device unavailable.

- **OPEN "COM2:..."** (pp. 226-231, C-1 to C-9) takes the manual's options; a plain `OPEN "COM2:" AS #1` is 300 baud, 7
  data bits, even parity, 1 stop bit. The speeds are 75, 110, 150, 300, 600, 1200, 2400, 4800, 9600 and 19200; any
  other, 1800 among them, is Bad file name. 4 data bits, and 1.5 stop bits with 6 to 8 data bits, are Illegal function
  call. RS is taken but changes nothing. PE is Bad file name.
- **LOC** is the bytes waiting, **LOF** the room left for more, 128 at most.
- **ON COM(2)** traps when bytes arrive, not while they wait.
- **The line's errors:** bytes lost are Communication buffer overflow (69); a framing error or a break, Device I/O
  error (57); DSR or CD lost while reading, Device fault (25); a watched line down at the OPEN or a write past its
  time, Device timeout (24). Parity errors aren't looked for.

## Memory: DEF SEG, PEEK, POKE, BLOAD and BSAVE

OODOS 2.x gives a program only its own memory, so only these segments mean anything; any other is Illegal function
call (pp. 62, 246, 260).

| `DEF SEG=` | Is |
|---|---|
| 0, and `DEF SEG` alone | BASIC's own 64 KB: OOBASIC's variables, your program and its variables. A PEEK of VARPTR's address reads the variable. |
| `&HB800`, `&HB000` | the current screen's page, as on a PC |
| `&H8000` to `&H8FFF` | the same page, as on the OO-1 |

- **The page in SCREEN 0** is the PC's: a cell's character, then its attribute, 160 bytes a row at 80 columns. **In
  SCREEN 1 and 2** it is the PC's 16 KB, the even rows from 0 and the odd rows from `&H2000`. SCREEN 10 to 13's are in
  the table [above](#the-screen). Past the page's end, and in the console, Illegal function call.
- **`PEEK(&H449)`** and the PC's other fixed places are only OOBASIC's own bytes here.
- **BLOAD and BSAVE** (pp. 11, 15) reach the same places, in one run; a run that passes the end is refused whole.
  `DEF SEG=&H8000: BSAVE "PIC",0,&H9600` saves a SCREEN 12 picture. They take disk files only.

## CALL, CALLS and USR

CALL, CALLS and USR (pp. 17, 346-350, Appendix B) run 65816 machine code in BASIC's own 64 KB, under `DEF SEG` alone
or `DEF SEG=0`; under any other segment they are Illegal function call. 8086 code, and the OO-1's routines, don't run.

**Where to put it:** above BASIC's memory, which `CLEAR ,n` ends at n (up to `&HFFFF`); or in an integer array, at
VARPTR of its first element, with every simple variable made first, since a new one moves the arrays.

**How it is called:** by JSL, in native mode with A, X and Y 8 bits, the direct page OOBASIC's and the data bank
BASIC's 64 KB. It returns by **RTL**, where the OO-1's routines returned by RTS.

| | A | X, Y |
|---|---|---|
| CALL, CALLS | the number of variables in the list | the list's address, low and high |
| USR | x's type: 2 an integer, 3 a string, 4 a single, 8 a double | X `$2C`, x's place in the direct page: an integer at `$2C-$2D`, a single at `$2C-$2F`, a double at `$28-$2F`; a string's descriptor's address is at `$00-$01` |

The list has an entry for each variable, in CALL's order: its address as VARPTR gives it, 2 bytes, low first; CALLS's
entries have 2 more, always 0. A USR routine leaves its result where x was, and its type in `$1B` if that isn't x's.

A routine may change A, X, Y, the flags, the direct page's `$00-$0D` and `$28-$30`, and USR's `$1B`. It must keep the
rest of the direct page, the direct page register, the data bank and decimal mode as it found them. It may call OODOS
([the Programmer's Guide, chapter 1](../oodos2-programmers-guide/01-the-system-call.md)).

This puts INC M% and RTL (`$EE`, M%'s address, `$6B`) in A%() and calls it, and prints 1:

```
10 M%=0: Q=VARPTR(M%): DIM A%(3): P=VARPTR(A%(0))
20 POKE P,&HEE: POKE P+1,Q-256*INT(Q/256): POKE P+2,INT(Q/256): POKE P+3,&H6B
30 CALL P: PRINT M%
```

## What differs

**From the OO-1's GW-BASIC** ([OODOS 1.x's User's Guide, chapter 7](../oodos-users-guide/07-gwbasic.md)). A program
saved there loads and runs here, but for these:

| | On the OO-1 | On the OO-2 |
|---|---|---|
| Memory for BASIC | about 34 KB | about 60 KB |
| The program | `GWBASIC.COM` and `GWBASIC.OVL` | `OOBASIC.816` |
| Files | drives, 8.3 names, no directories | volumes, folders, long names |
| ERDEV, ERDEV$ | a code of 1 to 9, the drive | OODOS 2.x's error, the volume |
| Pause (Break) | the ROM's monitor | ends OOBASIC |
| COM1: | the serial card's first port | Device unavailable; COM2: works |
| LPT1:, LPRINT, LLIST | the printer port | Device unavailable |
| The console's mode | by DEVICE, or with no video card | with no video card, or the display held |
| DEF SEG | any of the 1 MB | BASIC's 64 KB and the screen's page; `&HB800` is the screen |
| SCREEN 13's page | 1,024 bytes a row | 640 bytes a row |
| CALL, USR | 6502 code, back by RTS | 65816 code, back by RTL |
| STRIG | each controller's fire button | the game port's buttons 1-2 (A) and 3 (B) |

**From the manual's BASIC,** besides what the sections above say:

| Statement | Page | Here |
|---|---|---|
| CHAIN | 20-22 | without MERGE, keeps OPTION BASE |
| CLEAR | 32-33 | m sets how much of a fixed 512-byte stack is used, and doesn't shorten BASIC's memory |
| DRAW | 72-77 | C past the last colour is the last |
| INP, OUT, WAIT | 129, 234, 362 | Illegal function call: the hardware is OODOS's |
| INPUT #, LINE INPUT #, INPUT$ | 133, 161, 135 | from a file opened for output or append, Input past end (62) |
| LPOS | 178 | always 1 in LPOS(0) and LPOS(1), as nothing prints |
| ON ERROR | 201, A-8, A-13 | traps a division by zero and an overflow (ERR 11 and 6) |
| PUT (graphics) | 281-285 | a comma with no action after it is Syntax error |
| RANDOMIZE, RND | 286-287, 303-305 | a seed gives the same numbers each time, but not those printed on p. 287 |
| STRING$ | 337 | of a null string, Illegal function call |

## What isn't there

- **COM1:** and **LPT1:, LPRINT, LLIST**: Device unavailable, until OODOS lends a program the first serial port and
  has a printer.
- **Pause as Ctrl-Break.** Use ^C.
- **SHELL, ENVIRON, ENVIRON$ and IOCTL$** (pp. 317-321, 81-86, 139-141): Syntax error.
- **IOCTL** (pp. 139-141): Advanced feature, as in the 1983 source.
- **GW-BASIC's `/D` switch** (there's no `-D`), and double-precision ATN, COS, EXP, LOG, SIN, SQR and TAN: they are single precision.
- **`DELETE 100-`,** to the program's end (p. 68): name the last line.
- **`<` and `>`** for OOBASIC's own input and output, and EOF(0) (p. 87).
- `-M:`'s second value; Ctrl-PrtSc; Alt with the keypad's digits; OPEN "COM2:..."'s PE; USB gamepads as joysticks.

Cassette BASIC's statements (MOTOR, CAS1:) aren't there, as they aren't in Advanced BASIC.

## Programs to try

They are on the card, in `SYSTEM:/Documents/Demos` (from OODOS 2.18; `SYSTEM:/Demos` until then). Run one from the
shell, `OOBASIC /Documents/Demos/TUNE`, or go there first:

```
SYSTEM:/> CD /Documents/Demos
SYSTEM:/Documents/Demos> OOBASIC
```

then `FILES`, and `RUN "SUNSET13"`.

| Program | What it does |
|---|---|
| `ADDBIG.BAS` | adds two numbers of any length |
| `FIB.BAS`, `SUPERFIB.BAS` | the Fibonacci numbers, to 255 and to 1,200 terms, as long as they get |
| `FRACTAL.BAS` | the Mandelbrot set in characters |
| `FRACTALGFX.BAS` | the Mandelbrot set in SCREEN 1; it takes over ten minutes, and any key stops it |
| `INTEREST.BAS` | a loan's payments |
| `LIFE.BAS`, `LIFEGFX.BAS` | Conway's Life, in SCREEN 0 and in SCREEN 1, about ten seconds a generation; any key stops it |
| `MONTEPI.BAS` | pi by random points |
| `PI.BAS` | the digits of pi |
| `SUNSET13.BAS` | a sunset in SCREEN 13 |
| `TUNE.BAS` | a short tune, by PLAY |
