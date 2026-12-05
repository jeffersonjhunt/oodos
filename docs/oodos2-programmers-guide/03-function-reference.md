# 3. Function reference

An entry for each function, in number order, from [the template](../templates/os-function.md). Every entry's
registers are as [chapter 1](01-the-system-call.md#how-to-call) has them: the function in X, A (and Y for a
pointer's bank) in, carry and A (and X) out, Y not kept, D, the data bank and the other flags kept.

## Group $00: the system

The versions, a program's end, the date and time, the system's status, its notices, and the ways out to the ROM:
its monitor and its cold boot. Interface version 4 (2 added `OS_TIME_GET` and `OS_TIME_SET`; 3, stage S8's,
`OS_STATUS`, `OS_NOTICE` and `OS_MONITOR`; 4, build 9's, `OS_REBOOT`).

<a id="os-0000"></a>
### $0000 OS_VERSION: OODOS's version, and each group's

#### Entry

X `$0000`. A/Y a pointer to a block whose first word, `OSV_LEN`, is the room the caller made for it, 2 bytes at
least.

#### Exit

Carry clear. A OODOS's version, its major in the high byte and its minor in the low: `$0200` for 2.0. The block
filled with as much of the record below as its room holds, and its `OSV_LEN` set to the bytes filled (at most
`OSV_SIZE`, 24 bytes for five groups):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `OSV_LEN` | in: the room; out: the bytes filled |
| 2 | 1 | `OSV_MAJOR` | OODOS's major version: 2 |
| 3 | 1 | `OSV_MINOR` | its minor: 0 |
| 4 | 2 | `OSV_BUILD` | the build number, as the banner says it |
| 6 | 1 | `OSV_FLAGS` | bit 0, `OSVF_DEV`: a development build, its interface not yet frozen; 7 reserved, 0 |
| 8 | 1 | `OSV_ROMMAJ` | the ROM BIOS's major version |
| 9 | 1 | `OSV_ROMMIN` | its minor |
| 10 | 2 | `OSV_RECVER` | the boot record's version |
| 12 | 2 | `OSV_NGROUPS` | the groups in the table that follows: `OS_GROUPS` |
| 14 | 2 each | `OSV_GROUPS` | each group's interface version, from group `$00`: `OS_IFACE_SYS`, `OS_IFACE_CON`, 0 (group `$02` has no calls yet), `OS_IFACE_FS` (0 without `OOFS.BIN`), `OS_IFACE_PROC` (0 without `OOFS.BIN`); 0 for a group that isn't there |

A later OODOS may add to the end of the record, never otherwise: a program sizes its block for what it reads, and
reads `OSV_NGROUPS` before the table.

#### Errors

`E_BADARG`: the block's `OSV_LEN` is less than 2. Nothing is written.

#### Side effects

None.

#### C

`unsigned os_version(struct os_version *v)`: `v->len` set to the room first; 0, or the error.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0001"></a>
### $0001 OS_EXIT: end the program

#### Entry

X `$0001`. A the exit code, any 16-bit value.

#### Exit

Doesn't return to the program. The program ends as [chapter 2](02-programs.md#how-a-program-ends) says: everything
its ID holds is freed, the kernel says "OODOS: program 2 ended, exit code n", and its process record keeps the code.

#### Errors

`E_BADARG`, when no program is running (OODOS's own call). A program never sees it.

#### Side effects

The program's memory freed; the console's report of its end.

#### C

`void os_exit(unsigned code)`: never returns. A C program's `main` returning has the same effect: the C runtime's
start gives `main`'s value to `os_exit`.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0002"></a>
### $0002 OS_TIME_GET: the date and time now

#### Entry

X `$0002`. A/Y a pointer to a block, `struct os_time`, whose first word, `TMB_LEN`, is the room the caller made for
it: `TMB_SIZE`, 12 bytes, at least.

#### Exit

Carry clear, A 0. The block filled with the date and time, local, as the real-time clock keeps it, and its
`TMB_LEN` set to the bytes filled (12):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `TMB_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `TMB_YEAR` | 2000-2199 |
| 4 | 1 | `TMB_MONTH` | 1-12 |
| 5 | 1 | `TMB_DAY` | 1-31 |
| 6 | 1 | `TMB_HOUR` | 0-23 |
| 7 | 1 | `TMB_MINUTE` | 0-59 |
| 8 | 1 | `TMB_SECOND` | 0-59 |
| 9 | 1 | `TMB_WEEKDAY` | the day of the week, 1-7, 1 for Sunday |
| 10 | 2 | `TMB_MS` | the milliseconds into the second, 0-999 |

The time is the DS3231's, the clock on the CPU card, which OODOS reads at boot and after every
[`OS_TIME_SET`](#os-0003), and keeps between reads by its own millisecond count, reading the clock again at least
once a minute. Every fourth year is a leap year, as the clock counts them (2100's 29 February included). A later
OODOS may add to the end of the block, never otherwise.

#### Errors

`E_BADARG`: the block's `TMB_LEN` is less than 12. `E_NOTIME`: the clock has no time: it was never set, or its
battery failed (the banner says "Clock: not set"), until [`OS_TIME_SET`](#os-0003) sets it; or the clock doesn't
answer. Nothing is written.

#### Side effects

None.

#### C

`unsigned os_time_get(struct os_time *t)`: 0, or the error; `t->len` set to `sizeof *t` for the call.

#### Since

OODOS 2.0-dev build 6

#### Status

**built**

<a id="os-0003"></a>
### $0003 OS_TIME_SET: set the real-time clock

#### Entry

X `$0003`. A/Y a pointer to a block, `struct os_time`, as [`OS_TIME_GET`](#os-0002) fills it: `TMB_LEN` 12 or
more, then the year (2000-2199), month, day, hour (0-23), minute and second, local time. `TMB_WEEKDAY` and `TMB_MS`
aren't read.

#### Exit

Carry clear, A 0. The DS3231 has the time: its second starts at the call, and the day of the week is worked out
from the date. A clock that had lost its time has it again, and files written from then on are dated.

#### Errors

`E_BADARG`: `TMB_LEN` less than 12, or a field out of range (a month past 12, a day past the month's last, a 29
February in a year that doesn't divide by 4, an hour past 23, a minute or second past 59, a year outside 2000-2199).
The clock is left alone. `E_IO`: the clock didn't take it (the north bridge never finished, or the clock still says
it has lost its time).

#### Side effects

The clock's time, for every program and for the files' dates. Its milliseconds start again from 0.

#### C

`unsigned os_time_set(const struct os_time *t)`: 0, or the error; `t->len` set to `sizeof *t` first.

#### Since

OODOS 2.0-dev build 6

#### Status

**built**

<a id="os-0004"></a>
### $0004 OS_STATUS: what the kernel counts

#### Entry

X `$0004`. A/Y a pointer to a block, `struct os_status`, whose first word, `STB_LEN`, is its room in bytes: 2 or
more.

#### Exit

Carry clear, A 0. The block filled, as far as its room goes (`STB_SIZE`, 28 bytes, in this build), and `STB_LEN` set
to the bytes filled:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `STB_LEN` | in: the block's room; out: the bytes filled |
| 2 | 2 | `STB_FLAGS` | reserved, 0 |
| 4 | 4 | `STB_MS` | milliseconds since the kernel started its timebase |
| 8 | 4 | `STB_TICKS` | the kernel's ticks since then (every 10 ms) |
| 12 | 2 | `STB_SPURIOUS` | spurious interrupts: an `/IRQ` no card owned up to |
| 14 | 2 | `STB_UNCLAIMED` | interrupts from a card no driver claims, each card silenced |
| 16 | 2 | `STB_KLOST` | keys from the USB keyboard lost to a full queue (it stops at 65,535) |
| 18 | 2 | `STB_PROCS` | programs running: the caller, and each program waiting in `PROC_RUN` for its child (the shell among them) |
| 20 | 4 | `STB_FREE` | the memory free, in bytes: the page allocator's free pages times 256 |
| 24 | 4 | `STB_POOL` | bank 0's pool free, in bytes (programs' stacks and direct pages come from it) |

A later OODOS may add to the end of the block, never otherwise.

#### Errors

`E_BADARG`: `STB_LEN` less than 2. Nothing is written.

#### Side effects

None. The counts are a moment's: the ticks and the interrupts go on counting.

#### C

`unsigned os_status(struct os_status *st)`: 0, or the error; `st->len` set to `sizeof *st` for the call. The shell's
`STATUS` and ^T say it ([the User's Guide](../oodos2-users-guide/03-commands.md#sh-status)).

#### Since

OODOS 2.0-dev build 8

#### Status

**built**

<a id="os-0005"></a>
### $0005 OS_NOTICE: say what the kernel has kept to say

#### Entry

X `$0005`.

#### Exit

Carry clear, A 0. What the kernel noticed while programs ran and kept for a quiet moment is said on the console now,
and forgotten: an interrupt from a card no driver claims ("OODOS: an IRQ with no driver, from module n; its card
silenced"), and a card change in the SD slot (the cache dropped, and what it lost). With nothing kept, nothing is
said.

#### Errors

None.

#### Side effects

The console's lines; after a card change, the cache's sectors for the old card dropped, as the change itself
already did to the volumes on it ([chapter 5](05-files.md)).

#### C

`void os_notice(void)`. The shell calls it before each prompt.

#### Since

OODOS 2.0-dev build 8

#### Status

**built**

<a id="os-0006"></a>
### $0006 OS_MONITOR: leave OODOS for the ROM's monitor

#### Entry

X `$0006`.

#### Exit

With a ROM of BIOS 0.8 or later, doesn't return: OODOS syncs its volumes, says "OODOS: to the ROM's monitor", lets the
console's output finish, and enters the ROM's monitor by its entry `BIOS_MONITOR`. Nothing of OODOS runs after: a
reset or a power cycle boots the card again. With an older ROM, carry set and `E_NOFUNC`, and OODOS says the ROM
can't be left to safely.

#### Errors

`E_NOFUNC`: the ROM is older than BIOS 0.8.

#### Side effects

The volumes synced; OODOS left, every program with it.

#### C

`unsigned os_monitor(void)`: returns only with the error. The shell's `MONITOR`.

#### Since

OODOS 2.0-dev build 8

#### Status

**built**

<a id="os-0007"></a>
### $0007 OS_REBOOT: start the machine again

#### Entry

X `$0007`.

#### Exit

Doesn't return. OODOS closes every running program's files, syncs every volume, unmounts each (a volume that won't
unmount, a card taken out say, is left as it is), writes its sector cache to the card, says "OODOS: to the ROM's
cold boot", lets the console's output finish, and enters the ROM by its entry `BIOS_COLD`, which is safe to call
whatever OODOS has done with the machine (oo-2's `hw/bios.md`, "Leaving to the ROM"). The ROM then starts as at a
reset and boots the card again: OODOS's banner, `SYSTEM.OOF` mounted, the shell and its Startup.

#### Errors

None.

#### Side effects

Every file closed, every volume written to the card and unmounted; OODOS left, every program with it.

#### C

`void os_reboot(void)`: never returns. The shell's `REBOOT`.

#### Since

OODOS 2.0-dev build 9

#### Status

**built**

## Group $01: the console

The console is COM1 and, when the video card's text layer is up, the screen, as the kernel's own messages are.
Output goes to both. Input comes from COM1 and the USB keyboard, into one queue in the order the keys came; a
program reads it with [`CON_IN`](#os-0101) and [`CON_STATUS`](#os-0102) and can't tell the two apart. Interface
version 1.

**Input:** COM1 gives its bytes as they come. The USB keyboard gives the card's cooked characters, `$00-$7F` (the
card's layout, its key repeat and Caps Lock, which is on from power-up, so letters come as capitals unless Shift is
held; Ctrl with a letter gives `$01-$1A`). Neither source's control characters are acted on by OODOS while a program
runs: ^C, ^T and ^R are keys like any other (the shell reads ^C and ^T at its prompt itself). **Pause/Break** is never a key: it is Break
([chapter 2](02-programs.md#how-a-program-ends)). The queue holds 128 keys in this build (a program doesn't rely on
the number); a key from the USB keyboard that finds it full is lost (and counted: [`OS_STATUS`](#os-0004) says how
many, as ^T at the shell's prompt shows), while COM1's wait in its UART until there is room. Break throws away the
keys in the queue ([chapter 2](02-programs.md#how-a-program-ends)).

**Control characters:** COM1 is sent every byte as it is. On the screen, CR moves to the line's start, LF down a line
(the screen scrolls at its foot), backspace back one column (not past the first). The other control characters,
`$00-$1F` but those three (tab and BEL among them), show nothing and don't move the cursor. A line past the 80th
column goes on at the next.

<a id="os-0100"></a>
### $0100 CON_OUT: a character to the console

#### Entry

X `$0100`. A's low byte the character; its high byte isn't read.

#### Exit

Carry clear. A 0.

#### Errors

None.

#### Side effects

The character on COM1, and on the screen when it is up. It waits while COM1's transmitter is full.

#### C

`void con_putc(int c)`: c's low 8 bits.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0101"></a>
### $0101 CON_IN: wait for a key

#### Entry

X `$0101`.

#### Exit

Carry clear. A the character, `$0000-$00FF`, the next in the console's input queue, from COM1 or the USB keyboard:
not echoed, not translated.

#### Errors

None.

#### Side effects

Takes the key from the queue. Waits with interrupts on until a key comes; they are back as the caller had them when
it returns. Break while it waits ends the program ([chapter 2](02-programs.md#how-a-program-ends)).

#### C

`int con_getc(void)`: the character.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0102"></a>
### $0102 CON_STATUS: is a key waiting?

#### Entry

X `$0102`.

#### Exit

Carry clear. A 1 if a key is waiting in the queue, from COM1 or the USB keyboard (the next [`CON_IN`](#os-0101)
returns at once), else 0.

#### Errors

None.

#### Side effects

None: it doesn't wait or take the key. Called with interrupts off, it reads COM1 and the USB card itself, so a key
typed meanwhile is still seen.

#### C

`int con_status(void)`: 1 or 0.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0103"></a>
### $0103 CON_WRITE: a string to the console

#### Entry

X `$0103`. A/Y a pointer to a string ended by a 0 byte. It may cross a bank; at most 65,535 characters are written.

#### Exit

Carry clear. A the characters written (the 0 not counted).

#### Errors

None.

#### Side effects

Each character as [`CON_OUT`](#os-0100) writes it.

#### C

`unsigned con_puts(const char *s)`: the characters written.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

## Group $03: files

Volumes and the files on them: OOFS, and CP/M images by user area, through `OOFS.BIN`, which the kernel loads from
the card at boot. Interface version 2 (2: CP/M volumes, build 10); 0, and every call `E_NOFUNC`, if the card had no
`OOFS.BIN` ([chapter 5](05-files.md) says how volumes, paths and handles work, and
[what each call does on a CP/M volume](05-files.md#cpm-volumes): what it can't hold is `E_UNSUPP`). Every block below starts with its length word ([parameter blocks](01-the-system-call.md#parameter-blocks));
os.inc names each block's offsets (`MTB_`, `VIB_`, `OPB_`, `RWB_`, `SKB_`, `TRB_`, `FIB_`, `RNB_`, `ATB_`) and
os.h has each as a struct. A pointer in a block is 4 bytes, a 24-bit address and a 0. Any call may also return
`E_IO`, `E_NOMEDIA` or `E_CHANGED` when the card fails, is out or was changed ([chapter 5](05-files.md#a-card-change)),
and `E_DAMAGED` when the volume breaks the format's rules.

<a id="os-0300"></a>
### $0300 FS_MOUNT: mount a volume

#### Entry

X `$0300`. A/Y a pointer to a block, `struct fs_mount`, 18 bytes (12 before interface 2: a shorter block's missing
fields are 0):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `MTB_LEN` | 18 (4 at least) |
| 2 | 2 | `MTB_FLAGS` | bit 0 `FSM_RDONLY`, read-only; bit 1 `FSM_CARD`, the whole card, not an image file on it; bit 2 `FSM_CPM` (interface 2), a CP/M image's user area, not OOFS ([chapter 5](05-files.md#cpm-volumes)); the rest 0 |
| 4 | 4 | `MTB_PATH` | the image file's path on the card's FAT volume, 0-ended, 63 characters at most (not read with `FSM_CARD`) |
| 8 | 4 | `MTB_NAME` | the name to mount it as, 0-ended, without the `:`; 0 for the volume's own name (a CP/M image's: its directory label's) |
| 12 | 2 | `MTB_USER` | with `FSM_CPM`: the user area, 0-15 (interface 2) |
| 14 | 4 | `MTB_FORMAT` | with `FSM_CPM`: the format's name, 0-ended (`oodos-8m`, `oodos-32m`, `oodos-ram`, `apple-do`, in any case); 0 to find it by the image's size (interface 2) |

#### Exit

Carry clear. A the volume's number, 0-7 (`FS_VOLUMES` at once). X not kept.

#### Errors

`E_BADARG` (a flag not known, `FSM_CARD` with `FSM_CPM`, a user over 15, a format OODOS doesn't know, or the block
short); `E_BADNAME` (no path, or the name isn't a volume name: 1-31 characters from `!` to `~`, neither `:` nor `/`;
with no name given, the volume's own isn't one); `E_EXISTS` (a mounted volume has that name, in any case); `E_BUSY`
(that image, or the card, is mounted already: for `FSM_CPM`, the image mounted as OOFS, that user area of it
mounted, or the image mounted in another format); `E_FULL` (8 volumes mounted, or 7 image files); `E_NOTFOUND` (no
such file on the card); `E_WPROT` (the card's switch is on and `FSM_RDONLY` isn't given; or, for `FSM_CPM`, the
image is mounted read-only already and `FSM_RDONLY` isn't given); `E_NOMEM`; `E_BADFS` (no OOFS volume there, or a
format version OODOS doesn't read; for `FSM_CPM`, no format the image's size, or an image smaller than the format
named); `E_DAMAGED` (for `FSM_CPM`, a block pointer out of range or a block in two files); `E_IO`, `E_NOMEDIA`.

#### Side effects

The volume is the system's until [`FS_UNMOUNT`](#os-0301), whichever program mounted it: it stays mounted when that
program ends. An image file is mounted on the card as one of its units 1-7; an OOFS volume's context and two node
buffers take about 22 KB of memory. The mounts of one CP/M image share one unit and one copy of its directory: the
first takes about 1.3 KB and the directory (2 KB for apple-do, 8 KB for oodos-ram, 32 KB for oodos-8m, 64 KB for
oodos-32m, within one bank), the last unmount frees them.

#### C

`unsigned fs_mount(struct fs_mount *b, unsigned *vol)`: 0 and `*vol`, or the error; `b->len` set for it.

#### Since

OODOS 2.0-dev build 5; `FSM_CPM`, `MTB_USER` and `MTB_FORMAT` build 10 (interface 2)

#### Status

**built**

<a id="os-0301"></a>
### $0301 FS_UNMOUNT: unmount a volume

#### Entry

X `$0301`. A/Y a pointer to the volume's name, 0-ended, with or without its `:`.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_BADNAME`; `E_NOTFOUND` (no volume of that name); `E_BUSY` (a handle is open on it); `E_IO`, `E_NOMEDIA`,
`E_CHANGED` (the volume is dropped, as after any card change); `E_WPROT` (the card's write-protect switch was
turned on while changes were cached: they are lost, and the volume is dropped all the same, its image unmounted
from the card).

#### Side effects

Its changes written and barriered on the card, and the image file unmounted from the card. A program whose current
volume it was has none until [`FS_CHDIR`](#os-0310).

#### C

`unsigned fs_unmount(const char *name)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0302"></a>
### $0302 FS_VOLINFO: a mounted volume's description

#### Entry

X `$0302`. A/Y a pointer to a block, `struct fs_volinfo`, 144 bytes (128 before interface 2); in it `VIB_INDEX`,
which volume: the nth mounted, from 0.

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VIB_LEN` | in: the room (4 at least); out: the bytes filled |
| 2 | 2 | `VIB_INDEX` | in: n |
| 4 | 2 | `VIB_FLAGS` | bit 0 `FSV_RDONLY`, mounted read-only; bit 1 `FSV_CARD`, the whole card; bit 2 `FSV_CPM`, a CP/M image's user area (interface 2) |
| 6 | 2 | `VIB_UNIT` | its block unit: 0 the card, 1-7 an image file |
| 8 | 4 | `VIB_BLOCKS` | its blocks |
| 12 | 4 | `VIB_FREE` | those free |
| 16 | 4 | `VIB_BSIZE` | a block's bytes |
| 20 | 4 | `VIB_FILES` | its files |
| 24 | 4 | `VIB_FOLDERS` | its folders, the root not counted |
| 28 | 4 | `VIB_CHANGE` | the volume's change counter |
| 32 | 32 | `VIB_NAME` | the name it is mounted as, 0-ended |
| 64 | 64 | `VIB_LABEL` | the volume's own name, 0-ended (a CP/M image's directory label, "" without one) |
| 128 | 2 | `VIB_USER` | with `FSV_CPM`: the user area (interface 2) |
| 130 | 14 | `VIB_FORMAT` | with `FSV_CPM`: the format's name, 0-ended (interface 2) |

On a CP/M volume the blocks, those free and the change counter are the image's, every user's together; the files
are the user area's; the folders 0.

#### Exit

Carry clear. A the volume's number. The block filled, as far as its length allows. X not kept.

#### Errors

`E_BADARG`; `E_NOTFOUND` (fewer than n + 1 volumes are mounted: a program counts them up from 0 until this).

#### Side effects

None.

#### C

`unsigned fs_volinfo(struct fs_volinfo *b)`: `b->len` set for it; `b->index` first.

#### Since

OODOS 2.0-dev build 5; `FSV_CPM`, `VIB_USER` and `VIB_FORMAT` build 10 (interface 2)

#### Status

**built**

<a id="os-0303"></a>
### $0303 FS_SYNC: every volume's changes on the card

#### Entry

X `$0303`.

#### Exit

Carry clear. A and X not kept.

#### Errors

The first volume's failure: `E_IO`, `E_NOMEDIA`, `E_CHANGED`.

#### Side effects

Every read-write volume's changes in the sector cache, then a barrier on its unit: on the card when the call
returns. A program's end does the same for it.

#### C

`unsigned fs_sync(void)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0304"></a>
### $0304 FS_OPEN: open a file or a folder

#### Entry

X `$0304`. A/Y a pointer to a block, `struct fs_open`, 8 bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `OPB_LEN` | 8 |
| 2 | 2 | `OPB_MODE` | `FSO_READ` 1, `FSO_WRITE` 2 (one or both); `FSO_CREATE` 4, a file made if the name isn't there; `FSO_TRUNC` 8, its length set to 0 (with `FSO_WRITE`); `FSO_EXCL` `$10`, with `FSO_CREATE`, `E_EXISTS` if it is there; `FSO_APPEND` `$20`, each write at the end (with `FSO_WRITE`) |
| 4 | 4 | `OPB_PATH` | the path, 0-ended, 511 bytes at most |

#### Exit

Carry clear. A the handle, 1-32. The position 0. X not kept.

#### Errors

`E_BADARG` (a mode that breaks the rules above); `E_FULL` (32 handles open, every program's together);
`E_NOTFOUND` (no such volume, folder on the way, or file without `FSO_CREATE`); `E_NOTDIR` (a file on the way);
`E_ISDIR` (a folder with `FSO_WRITE`); `E_EXISTS` (`FSO_EXCL`); `E_BADNAME` (a path too long, or a name the format
refuses, made by `FSO_CREATE`); `E_WPROT` (`FSO_WRITE` or `FSO_CREATE` on a volume mounted read-only, or
`FSO_WRITE` on a file marked LOCKED); `E_NOSPACE`.

#### Side effects

A file made is typed from its name's extension by the volume's type table (OOFS's). A folder opened read-only gives
a handle for [`FS_READDIR`](#os-030c). The handle is the program's, and closed at its end.

#### C

`unsigned fs_open(const char *path, unsigned mode, unsigned *handle)`: 0 and `*handle`, or the error.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0305"></a>
### $0305 FS_CLOSE: close a handle

#### Entry

X `$0305`. A the handle.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND` (not an open handle of this program's).

#### Side effects

None on the volume: every write is in the cache from its call on, and on the card at the next barrier
([`FS_SYNC`](#os-0303), the program's end, or OOFS's own). A handle answering `E_CHANGED` is closed without error.

#### C

`unsigned fs_close(unsigned handle)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0306"></a>
### $0306 FS_READ: read from a file

#### Entry

X `$0306`. A/Y a pointer to a block, `struct fs_rw`, 12 bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `RWB_LEN` | 12 (10 at least) |
| 2 | 2 | `RWB_HANDLE` | the handle, opened with `FSO_READ` |
| 4 | 4 | `RWB_BUF` | where the bytes go; it may not cross a bank |
| 8 | 2 | `RWB_COUNT` | how many, 0-65,535 |
| 10 | 2 | `RWB_DONE` | out: how many were read |

#### Exit

Carry clear. A the bytes read: fewer than asked at the file's end, 0 there. The position moved on by as many. X not
kept.

#### Errors

`E_NOTFOUND` (no such handle); `E_ISDIR` (a folder's); `E_BADARG` (not opened for reading, or the buffer crosses a
bank); `E_CHANGED`. On an error `RWB_DONE` says how much was read before it.

#### Side effects

None.

#### C

`unsigned fs_read(unsigned handle, void *buf, unsigned count, unsigned *done)`: 0 or the error; `*done` either way.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0307"></a>
### $0307 FS_WRITE: write to a file

#### Entry

X `$0307`. A/Y a pointer to a `struct fs_rw` as [`FS_READ`](#os-0306)'s, `RWB_BUF` the bytes to write and the handle
opened with `FSO_WRITE`.

#### Exit

Carry clear. A the bytes written, all of them. The position moved on by as many. X not kept.

#### Errors

As `FS_READ`'s, and `E_NOSPACE` (the volume filled: `RWB_DONE` says how much went in); `E_BADARG` (not opened for
writing).

#### Side effects

The file grows past its end as needed; writing past the end after a seek leaves a gap that reads as zeros. With
`FSO_APPEND` each write goes at the file's end, wherever the position was. The data is in the sector cache when the
call returns ([`FS_SYNC`](#os-0303)).

#### C

`unsigned fs_write(unsigned handle, const void *buf, unsigned count, unsigned *done)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0308"></a>
### $0308 FS_SEEK: a handle's position

#### Entry

X `$0308`. A/Y a pointer to a block, `struct fs_seek`, 10 bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SKB_LEN` | 10 |
| 2 | 2 | `SKB_HANDLE` | the handle, a file's |
| 4 | 4 | `SKB_OFFSET` | the offset, signed |
| 8 | 2 | `SKB_WHENCE` | `FSS_SET` 0, from the start (the offset not negative); `FSS_CUR` 1, from the position; `FSS_END` 2, from the end |

#### Exit

Carry clear. A and X the new position, low word in A. An offset of 0 from `FSS_CUR` asks the position.

#### Errors

`E_NOTFOUND`; `E_ISDIR`; `E_BADARG` (a position before 0 or past 4 GB, or a whence not known); `E_CHANGED`.

#### Side effects

None: a position past the end is allowed, and a write there makes the gap.

#### C

`unsigned fs_seek(unsigned handle, long offset, unsigned whence, unsigned long *pos)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0309"></a>
### $0309 FS_TRUNCATE: a file's length

#### Entry

X `$0309`. A/Y a pointer to a block, `struct fs_trunc`, 8 bytes: `TRB_LEN` 8, `TRB_HANDLE` (+2, opened with
`FSO_WRITE`), `TRB_LENGTH` (+4, 4 bytes) the new length.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND`; `E_ISDIR`; `E_BADARG` (not opened for writing); `E_NOSPACE` (made longer, and no room); `E_CHANGED`.

#### Side effects

Shorter: the bytes past it freed. Longer: zeros. The position doesn't move.

#### C

`unsigned fs_truncate(unsigned handle, unsigned long length)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-030a"></a>
### $030A FS_INFO: an entry's description

#### Entry

X `$030A`. A/Y a pointer to a block, `struct fs_info`, 350 bytes; in it `FIB_PATH`, or (`FIB_PATH` 0)
`FIB_HANDLE`:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `FIB_LEN` | in: the room (12 at least); out: the bytes filled |
| 2 | 2 | `FIB_HANDLE` | in: a handle, when `FIB_PATH` is 0 |
| 4 | 4 | `FIB_PATH` | in: a path, or 0 |
| 8 | 2 | `FIB_WHICH` | in: [`FS_SETINFO`](#os-030b)'s fields |
| 10 | 2 | | reserved, 0 |
| 12 | 4 | `FIB_ID` | the entry's ID on its volume (the root's is 1) |
| 16 | 4 | `FIB_PARENT` | its folder's ID |
| 20 | 2 | `FIB_KIND` | `FSK_FOLDER` 1, `FSK_FILE` 2 |
| 22 | 2 | `FIB_FLAGS` | `FSF_LOCKED` 1, `FSF_HIDDEN` 2, `FSF_SYSTEM` 4, `FSF_BUNDLE` 8, `FSF_CUSTOMICON` `$10`, `FSF_ARCHIVED` `$20` |
| 24 | 4 | `FIB_TYPE` | a file's type, four characters |
| 28 | 4 | `FIB_CREATOR` | its creator |
| 32 | 4 | `FIB_CREATED` | the times, FAT's packed date and time (date high); 0 none |
| 36 | 4 | `FIB_MODIFIED` | |
| 40 | 4 | `FIB_ACCESSED` | |
| 44 | 4 | `FIB_LENGTH` | a file's bytes; 0 for a folder |
| 48 | 4 | `FIB_ALENGTH` | its attribute stream's bytes |
| 52 | 4 | `FIB_ENTRIES` | a folder's entries |
| 56 | 4 | `FIB_CHANGE` | a folder's change counter |
| 60 | 32 | `FIB_FINDER` | the Finder's bytes, OOFS's own |
| 92 | 2 | `FIB_NAMELEN` | the name's bytes |
| 94 | 256 | `FIB_NAME` | the name, Latin-1, 0-ended; the root's is empty |

#### Exit

Carry clear. The block filled as far as its length allows. A and X not kept.

#### Errors

`E_BADARG`; `E_NOTFOUND` (no such entry or handle); `E_NOTDIR`; `E_BADNAME`; `E_CHANGED`.

#### Side effects

None.

#### C

`unsigned fs_info(struct fs_info *b)`: `b->len`, and `b->path` or `b->handle`, set first.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-030b"></a>
### $030B FS_SETINFO: change an entry's description

#### Entry

X `$030B`. A/Y a pointer to a `struct fs_info` as [`FS_INFO`](#os-030a)'s, the entry named the same way, and
`FIB_WHICH` the fields to set from the block: `FSW_FLAGS` 1, `FSW_CREATED` 2, `FSW_MODIFIED` 4, `FSW_ACCESSED` 8,
`FSW_TYPE` `$10`, `FSW_CREATOR` `$20`, `FSW_FINDER` `$40`.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_BADARG` (a bit of `FIB_WHICH` not known); `E_NOTFOUND`; `E_WPROT` (the volume read-only, or the entry LOCKED
and anything asked but the LOCKED flag itself and the access time); `E_CHANGED`.

#### Side effects

The fields set. Setting LOCKED makes the entry unchangeable: no write, truncation, rename, move, delete or
description change but LOCKED and the access time, until it is cleared.

#### C

`unsigned fs_setinfo(struct fs_info *b)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-030c"></a>
### $030C FS_READDIR: a folder's next entry

#### Entry

X `$030C`. A/Y a pointer to a `struct fs_info`, `FIB_HANDLE` a folder's handle ([`FS_OPEN`](#os-0304) read-only).

#### Exit

Carry clear. The block filled as [`FS_INFO`](#os-030a) fills it, for the folder's next entry, in the volume's name
order. A and X not kept.

#### Errors

`E_NOTFOUND` past the last entry (or no such handle); `E_NOTDIR` (a file's handle); `E_CHANGED`.

#### Side effects

The handle's place in the folder moves on, by the last name given: entries made or removed meanwhile are seen or
not as their names fall before or after it.

#### C

`unsigned fs_readdir(struct fs_info *b)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-030d"></a>
### $030D FS_MKDIR: make a folder

#### Entry

X `$030D`. A/Y a pointer to the new folder's path, 0-ended.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_EXISTS`; `E_NOTFOUND` (a folder on the way isn't there); `E_NOTDIR`; `E_BADNAME`; `E_WPROT`; `E_NOSPACE`;
`E_CHANGED`.

#### Side effects

None else.

#### C

`unsigned fs_mkdir(const char *path)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-030e"></a>
### $030E FS_DELETE: delete a file or an empty folder

#### Entry

X `$030E`. A/Y a pointer to the path, 0-ended.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND`; `E_NOTEMPTY` (a folder with entries); `E_BUSY` (a handle is open on it); `E_WPROT` (read-only, or
LOCKED); `E_BADARG` (a volume's root); `E_CHANGED`.

#### Side effects

Its blocks freed.

#### C

`unsigned fs_delete(const char *path)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-030f"></a>
### $030F FS_RENAME: rename or move an entry

#### Entry

X `$030F`. A/Y a pointer to a block, `struct fs_rename`, 12 bytes: `RNB_LEN` 12, 2 bytes reserved (0),
`RNB_FROM` (+4) the entry's path and `RNB_TO` (+8) its new one, both 0-ended, on the same volume.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND`; `E_EXISTS` (another entry has the new name); `E_BADARG` (two volumes, a root, or a folder moved
into itself); `E_WPROT` (read-only, or LOCKED); `E_BADNAME`; `E_CHANGED`.

#### Side effects

A file's type is set again from its new name, as when it was made. An open handle on it keeps working: a handle
holds the entry, not its path. A rename that changes only the case of a name is allowed.

#### C

`unsigned fs_rename(const char *from, const char *to)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0310"></a>
### $0310 FS_CHDIR: the current volume and folder

#### Entry

X `$0310`. A/Y a pointer to a folder's path, 0-ended.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND`; `E_NOTDIR`; `E_BADNAME`; `E_CHANGED`.

#### Side effects

The program's current volume and folder are that folder's: a path with no volume starts there, and so does
`VOL:path` on the same volume ([chapter 5](05-files.md#paths)). A program starts with none.

#### C

`unsigned fs_chdir(const char *path)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0311"></a>
### $0311 FS_AGET: an attribute item's value

#### Entry

X `$0311`. A/Y a pointer to a block, `struct fs_attr`, 24 bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `ATB_LEN` | in: 24 (12 at least); out: the bytes filled |
| 2 | 2 | `ATB_HANDLE` | a handle, when `ATB_PATH` is 0 |
| 4 | 4 | `ATB_PATH` | the entry's path, or 0 |
| 8 | 4 | `ATB_TAG` | the item's tag, four characters |
| 12 | 4 | `ATB_BUF` | where its value goes (`FS_ASET`: the value); it may not cross a bank |
| 16 | 4 | `ATB_CAP` | the buffer's room (`FS_ASET`: the value's bytes) |
| 20 | 4 | `ATB_VLEN` | out: the value's bytes |

#### Exit

Carry clear. As much of the value as fits in the buffer, and `ATB_VLEN` its whole length. A and X not kept.

#### Errors

`E_NOTFOUND` (no such entry, or no item with that tag); `E_BADARG` (the buffer crosses a bank, or is too small:
`ATB_VLEN` is filled even then); `E_CHANGED`.

#### Side effects

None.

#### C

`unsigned fs_aget(struct fs_attr *b)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0312"></a>
### $0312 FS_ASET: set an attribute item

#### Entry

X `$0312`. A/Y a pointer to a `struct fs_attr` as [`FS_AGET`](#os-0311)'s: `ATB_TAG`, and the value at `ATB_BUF`,
`ATB_CAP` bytes.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND`; `E_WPROT` (read-only, or LOCKED); `E_NOSPACE`; `E_BADARG`; `E_CHANGED`.

#### Side effects

The item replaced if the entry has one with that tag, else added: the entry's attribute stream (OOFS's
"OOAT" items).

#### C

`unsigned fs_aset(struct fs_attr *b)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0313"></a>
### $0313 FS_ADEL: remove an attribute item

#### Entry

X `$0313`. A/Y a pointer to a `struct fs_attr`, the entry and `ATB_TAG`.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND` (no such entry or item); `E_WPROT`; `E_CHANGED`.

#### Side effects

None else.

#### C

`unsigned fs_adel(struct fs_attr *b)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

<a id="os-0314"></a>
### $0314 FS_ANEXT: the next attribute item

#### Entry

X `$0314`. A/Y a pointer to a `struct fs_attr`, the entry, and `ATB_TAG` the tag before (four zeros for the
first).

#### Exit

Carry clear. `ATB_TAG` the next item's tag, in the stream's order, and `ATB_VLEN` its value's bytes. A and X not
kept.

#### Errors

`E_NOTFOUND` past the last item (or no such entry); `E_CHANGED`.

#### Side effects

None.

#### C

`unsigned fs_anext(struct fs_attr *b)`.

#### Since

OODOS 2.0-dev build 5

#### Status

**built**

## Group $04: processes

Programs run from a path, in the `.816` format ([chapter 6](06-the-816-format.md)), by the loader in `OOFS.BIN`.
**One program runs at a time**: a program that runs another waits in [`PROC_RUN`](#os-0400) until it ends, then goes
on, so programs nest, up to seven deep. Each has a **process ID**, which owns everything it is given: 1 is OODOS's
own, 2 the first program, and a program's child the next free one. Interface version 1; 0 without `OOFS.BIN`, when
`PROC_RUN` and `PROC_CWD` return `E_NOFUNC`.

<a id="os-0400"></a>
### $0400 PROC_RUN: run a program and wait for its end

#### Entry

X `$0400`. A/Y a pointer to a block, little-endian (`os.inc`'s `PRB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `PRB_LEN` | the block's length: `PRB_SIZE` (12) or more |
| 2 | 2 | `PRB_FLAGS` | reserved, 0 |
| 4 | 4 | `PRB_PATH` | the program's path, 0-ended: a `.816` file, or a bundle (a folder flagged as one), whose `COMMAND.816` runs |
| 8 | 4 | `PRB_ARGS` | its command line, 0-ended, at most `PROC_ARGMAX` (255) characters; 0 for none |

#### Exit

Carry clear once the program has ended: **A its exit code**, and **X how it ended**:

| X | Name | How |
|---|---|---|
| 0 | `PW_EXIT` | [`OS_EXIT`](#os-0001), or `RTL` from its entry: A the code it gave |
| 1 | `PW_BREAK` | Break: A `E_BREAK` |
| 2 | `PW_FAULT` | `BRK` or `COP`: A `E_FAULT` |

A program's end is its caller's to report: OODOS says nothing on the console for a program another ran.

#### Errors

The program didn't start, and nothing it was given is still held: `E_NOFUNC` without `OOFS.BIN`; `E_BADARG` (the
block's length or flags, a command line over 255 characters); `E_FULL` (seven programs running already);
`E_NOTFOUND`; `E_ISDIR` (a folder that isn't a bundle, or a bundle with no `COMMAND.816`); `E_BADPROG` (a header,
segment or relocation [chapter 6](06-the-816-format.md) refuses); `E_UNSUPP` (a file on a CP/M volume: OODOS runs
no CP/M program, build 10); `E_NOMEM`; the file group's errors for the path and the read (`E_BADNAME`, `E_NOTDIR`,
`E_CHANGED`, `E_IO`).

#### Side effects

The program runs, as [chapter 6](06-the-816-format.md#how-a-program-starts) says, with the caller's current volume
and folder as its own, and owns what it is given. At its end its files are closed and everything its ID holds is
freed. The caller's own state (its stack, its direct page, its handles) is as it was.

#### C

`unsigned proc_run(const char *path, const char *args, unsigned *code, unsigned *how)`: 0, and the exit code and
how it ended (either pointer may be 0), or the error.

#### Since

OODOS 2.0-dev build 7

#### Status

**built**

<a id="os-0401"></a>
### $0401 PROC_ARGS: the program's command line

#### Entry

X `$0401`.

#### Exit

Carry clear. A the address and X the bank of the running program's command line, 0-ended (an empty one if it was
given none). It is the same pointer the program started with in X and Y, in a page of its own.

#### Errors

`E_BADARG` when no program is running (OODOS's own call).

#### Side effects

None.

#### C

`const char *proc_args(void)`: the command line, `""` on an error.

#### Since

OODOS 2.0-dev build 7

#### Status

**built**

<a id="os-0402"></a>
### $0402 PROC_SELF: the program's process ID, and its parent's

#### Entry

X `$0402`.

#### Exit

Carry clear. A the running program's process ID, X its parent's: the program that ran it, or 1 (OODOS) for the shell. From OODOS's own call: 1 and 0.

#### Errors

None.

#### Side effects

None.

#### C

`unsigned proc_self(unsigned *id, unsigned *parent)`: 0, and the two (either pointer may be 0).

#### Since

OODOS 2.0-dev build 7

#### Status

**built**

<a id="os-0403"></a>
### $0403 PROC_CWD: the current volume and folder, as a path

#### Entry

X `$0403`. A/Y a pointer to a block (`os.inc`'s `CWB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `CWB_LEN` | the block's length: `CWB_SIZE` (8) or more |
| 2 | 2 | `CWB_CAP` | the buffer's room, its 0 included |
| 4 | 4 | `CWB_BUF` | the buffer, within one bank |

#### Exit

Carry clear. The buffer holds the running program's current volume and folder as a full path, `NAME:/a/b` (`NAME:/`
for a volume's root), 0-ended; A its length, the 0 not counted.

#### Errors

`E_NOFUNC` without `OOFS.BIN`; `E_NOTFOUND` with no current volume (a program starts with its caller's; OODOS's own
call and an S4 program with none); `E_BADARG` (the block's length, or a buffer too small or crossing a bank);
`E_CHANGED`.

#### Side effects

None.

#### C

`unsigned proc_cwd(char *buf, unsigned cap, unsigned *len)`: 0 and the path's length (`len` may be 0), or the
error.

#### Since

OODOS 2.0-dev build 7

#### Status

**built**
