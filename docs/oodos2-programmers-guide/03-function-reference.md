# 3. Function reference

An entry for each function, in number order, from [the template](../templates/os-function.md). Every entry's
registers are as [chapter 1](01-the-system-call.md#how-to-call) has them: the function in X, A (and Y for a
pointer's bank) in, carry and A (and X) out, Y not kept, D, the data bank and the other flags kept.

## Group $00: the system

The versions, a program's end, the date and time, the system's status, its notices, the ways out to the ROM (its
monitor and its cold boot), and (OODOS 2.10) the cards fitted. Interface version 7 (4 before OODOS 2.3.1: no
`OSV_PATCH`; 5 before OODOS 2.10: no [`OS_CARDS`](#os-0008); 6 before OODOS 2.14: no `STB_CPUS` in
[`OS_STATUS`](#os-0004)'s block).

<a id="os-0000"></a>
### $0000 OS_VERSION: OODOS's version, and each group's

#### Entry

X `$0000`. A/Y a pointer to a block whose first word, `OSV_LEN`, is the room the caller made for it, 2 bytes at
least.

#### Exit

Carry clear. A OODOS's version, its major in the high byte and its minor in the low, each a binary number, not decimal digits: `$0213` for 2.19 and its betas (not `$0219`; `$0212` for 2.18, `$0211` for 2.17, `$0210` for 2.16, `$020F` for 2.15's betas, `$020E` for 2.14 and 2.14.1, `$020D` for 2.13, `$020C` for 2.12, `$020B` for 2.11, `$020A` for 2.10, `$0209` for 2.9, `$0208` for 2.8, `$0207` for 2.7, `$0206` for 2.6 and 2.6.1, `$0205` for 2.5 and 2.5.1, `$0204` for 2.4, `$0203` for 2.3 and 2.3.1). The block
filled with as much of the record below as its room holds, and its `OSV_LEN` set to the bytes filled (at most
`OSV_SIZE`, 58 bytes for the 22 groups `$00`-`$15`; 56 for `$00`-`$14` before OODOS 2.14):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `OSV_LEN` | in: the room; out: the bytes filled |
| 2 | 1 | `OSV_MAJOR` | OODOS's major version: 2 |
| 3 | 1 | `OSV_MINOR` | its minor: 19 in 2.19 |
| 4 | 2 | `OSV_BUILD` | the build number, as the banner says it |
| 6 | 1 | `OSV_FLAGS` | bit 0, `OSVF_DEV`: a development build, its interface not yet frozen; set in a beta, a build of the next version made for trying before it is released, whose banner and `VER` say "beta" (2.19 beta build 120). Clear in a release |
| 7 | 1 | `OSV_PATCH` | its patch, from interface 5: 1 in 2.3.1, 2.5.1, 2.6.1 and 2.14.1. 0 in a release with none: 2.4, 2.5, 2.6, 2.7, 2.8, 2.9, 2.10, 2.11, 2.12, 2.13, 2.14, 2.16, 2.17, 2.18, and every one before 2.3.1 |
| 8 | 1 | `OSV_ROMMAJ` | the ROM BIOS's major version |
| 9 | 1 | `OSV_ROMMIN` | its minor |
| 10 | 2 | `OSV_RECVER` | the boot record's version |
| 12 | 2 | `OSV_NGROUPS` | the groups in the table that follows: `OS_GROUPS` |
| 14 | 2 each | `OSV_GROUPS` | each group's interface version, from group `$00`: `OS_IFACE_SYS`, `OS_IFACE_CON`, `OS_IFACE_MEM`, `OS_IFACE_FS` (0 without `OOFS.BIN`), `OS_IFACE_PROC` (0 without `OOFS.BIN`), (OODOS 2.9) `OS_IFACE_FNT` for `$05`, (OODOS 2.14) `OS_IFACE_DBG` for `$06`, 0 for `$07`-`$0F`, then `OS_IFACE_VID`, `OS_IFACE_SND`, `OS_IFACE_IN`, `OS_IFACE_TM` and `OS_IFACE_SIO` for `$10`-`$14`, and (OODOS 2.14) `OS_IFACE_AP` for `$15`; 0 for a group that isn't there |

A later OODOS may add to the end of the record, never otherwise: a program sizes its block for what it reads, and
reads `OSV_NGROUPS` before the table.

#### Errors

`E_BADARG`: the block's `OSV_LEN` is less than 2. Nothing is written.

#### Side effects

None.

#### C

`unsigned os_version(struct os_version *v)`: `v->len` set to the room first; 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0001"></a>
### $0001 OS_EXIT: end the program

#### Entry

X `$0001`. A the exit code, any 16-bit value.

#### Exit

Doesn't return to the program. The program ends as [chapter 2](02-programs.md#how-a-program-ends) says: everything
its ID holds is freed, its process record keeps the code, and its parent's [`PROC_RUN`](#os-0400) or
[`PROC_WAIT`](#os-0405) returns the code
with `PW_EXIT` (the shell says how it ended; the kernel says nothing).

#### Errors

`E_BADARG`, when no program is running (OODOS's own call). A program never sees it.

#### Side effects

The program's files closed, its devices put back, then its memory freed.

#### C

`void os_exit(unsigned code)`: never returns. A C program's `main` returning has the same effect: the C runtime's
start gives `main`'s value to `os_exit`.

#### Since

OODOS 2.0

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

OODOS 2.0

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

OODOS 2.0

#### Status

**built**

<a id="os-0004"></a>
### $0004 OS_STATUS: what the kernel counts

#### Entry

X `$0004`. A/Y a pointer to a block, `struct os_status`, whose first word, `STB_LEN`, is its room in bytes: 2 or
more.

#### Exit

Carry clear, A 0. The block filled, as far as its room goes (`STB_SIZE`, 30 bytes, in this build), and `STB_LEN` set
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
| 18 | 2 | `STB_PROCS` | programs there are: the caller, each program waiting for a child (the shell among them) and, from OODOS 2.3, those in the background and any ended that its parent has not collected |
| 20 | 4 | `STB_FREE` | the memory free, in bytes: the page allocator's free pages times 256 |
| 24 | 4 | `STB_POOL` | bank 0's pool free, in bytes (programs' stacks and direct pages come from it) |
| 28 | 2 | `STB_CPUS` | (OODOS 2.14, group `$00`'s interface 7) the CPUs OODOS brought up (from OODOS 2.16, 2 when the boot starts the second CPU); the boot's first line says it too, and the shell draws a plate for each at the boot |

A later OODOS may add to the end of the block, never otherwise.

#### Errors

`E_BADARG`: `STB_LEN` less than 2. Nothing is written.

#### Side effects

None. The counts are a moment's: the ticks and the interrupts go on counting.

#### C

`unsigned os_status(struct os_status *st)`: 0, or the error; `st->len` set to `sizeof *st` for the call. The shell's
`STATUS` and ^T say it ([the User's Guide](../oodos2-users-guide/03-commands.md#sh-status)).

#### Since

OODOS 2.0; `STB_CPUS`, OODOS 2.14 (group `$00`'s interface 7)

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

OODOS 2.0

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

OODOS 2.0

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

OODOS 2.0

#### Status

**built**

<a id="os-0008"></a>
### $0008 OS_CARDS: the cards fitted, and their firmware

#### Entry

X `$0008`. A/Y a pointer to a block, `struct os_cards`, whose first word, `CDB_LEN`, is its room in bytes (4 or
more), and whose `CDB_ESIZE` is the size of an entry the caller reads: `CDE_SIZE` (56) for the whole entry as this
book has it, or 0 for whatever OODOS's whole entry is.

#### Exit

Carry clear, A the cards there are. The block's header, then an entry for each card, in module order, as many whole
entries as its room holds (a card that doesn't fit is left out, not cut short), each `CDB_ESIZE` bytes: the size
asked for, or OODOS's whole entry if that is shorter (larger than OODOS's, or 0, is OODOS's).

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `CDB_LEN` | in: the block's room; out: the bytes filled, the header's 4 and the entries' |
| 2 | 1 | `CDB_COUNT` | out: the entries filled |
| 3 | 1 | `CDB_ESIZE` | in: the entry's size the caller reads (0: OODOS's whole entry); out: each entry's size in the block, the step from one to the next |
| 4 | | `CDB_ENTRY` | the entries, from here |

An entry, `struct os_card`:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 1 | `CDE_MODULE` | the card's module, `$0`-`$E`: its registers are at `$F8m000` |
| 1 | 1 | `CDE_ID` | its ID byte: its type in the high four bits, its board's revision in the low four |
| 2 | 1 | `CDE_FLAGS` | `CDF_DP` (`$01`): a protocol card, whose `CDE_CLASS`, `CDE_PROTO`, `CDE_FWBUILD`, `CDE_MEM`, `CDE_HWREV` and `CDE_FEATURES` are its registers'. `CDF_FW` (`$02`): `CDE_FWMAJ` and `CDE_FWMIN` are its running firmware's version. `CDF_FWREG` (`$04`): a register card's version registers, which give the version and `CDE_FEATURES`' first byte. `CDF_IDENT` (`$08`): the version is the SD card's, from its IDENTIFY sector, as its firmware has no version registers yet. The other bits are 0 |
| 3 | 1 | `CDE_CLASS` | a protocol card's class (1 video, 2 sound, 3 network, 4 the coprocessor); 0 for another card |
| 4 | 1 | `CDE_BOARD` | the board's revision: the ID's low four bits |
| 5 | 1 | `CDE_PROTO` | a protocol card's protocol version; 0 for another card |
| 6 | 1 | `CDE_FWMAJ` | with `CDF_FW`, the firmware's major version; `$FF` without |
| 7 | 1 | `CDE_FWMIN` | with `CDF_FW`, its minor version; `$FF` without |
| 8 | 2 | `CDE_FWBUILD` | a protocol card's firmware build; 0 for another card |
| 10 | 2 | `CDE_MEM` | a protocol card's memory, in units of 64 KB (128 for 8 MB); 0 for another card |
| 12 | 1 | `CDE_HWREV` | a protocol card's board revision as it reports it; 0 for another card |
| 13 | 3 | | reserved, 0 |
| 16 | 8 | `CDE_FEATURES` | the firmware's feature bits, 1 for each feature it has: a protocol card's 64, bytes 0-1 the protocol's and 2-7 its class's; a register card's seven in byte 0 (with `CDF_FWREG`), each card type numbering its own (the USB card's bit 0 is Caps Lock); 0 for a card with none |
| 24 | 32 | `CDE_NAME` | the ROM's name for the card, ASCII, 0-padded |

The module, the ID and the name are the ROM's card table's, from the boot; the rest is read from the card at the
call. The CPU card's own blocks, the DMA controller (`$8`) and the north bridge (`$D`), have no firmware. **Show a
version; never decide by it**: a program uses a feature only when its bit is set, and a later firmware keeps every
bit it had. A later OODOS may make the entry longer at its end, never otherwise: a program that asks for the size it
knows gets that size, and one that asks for 0 steps by `CDB_ESIZE`.

#### Errors

`E_BADARG`: `CDB_LEN` less than 4. Nothing is written.

#### Side effects

None. The cards' identity registers are read, which changes nothing on them.

#### C

`unsigned os_cards(struct os_cards *b, unsigned *n)`: 0, or the error; `b->len` and `b->esize` set for it, room for
`OS_CARDS_MAX` (15) cards; `*n`, if `n` isn't 0, the cards there are. `E_NOFUNC` before OODOS 2.10. The shell's
`CARDS` says it ([the User's Guide](../oodos2-users-guide/03-commands.md#sh-cards)).

#### Since

OODOS 2.10 (group `$00`'s interface 6)

#### Status

**built**

## Group $01: the console

**Terminals** (from OODOS 2.13): the console is a program's terminal, the one it was started on (its parent's).
Terminal 0 is the main screen, when the video card's text layer is up, with the USB keyboard; COM1 is a terminal of
its own, with the keys and the text of whatever terminal is on the other end. The main screen has four terminals
(from OODOS 2.13), shown one at a time and switched by Ctrl+Alt+F1 to F4 on the USB keyboard, whose keys go to the
one shown: terminal 0 is always open, and the other three open when first shown and close when their shell ends.
Each has its own shell, which OODOS
starts for it and (terminal 0's and COM1's) starts again if it ends, its own foreground program, its own input queue and its own output: a
program's output goes to its terminal alone, and it reads its terminal's keys alone. The kernel's own messages (the
boot's lines, a fault's report) go to COM1 and to the main screen's terminal shown at the time. To OODOS 2.12 the console was COM1 and the screen together: output went
to both and the keys of both came into one queue. A program that needs the screen itself (the display:
[`VID_OPEN`](#os-1001), the input device: [`IN_OPEN`](#os-1200)) is refused on COM1's terminal with `E_UNSUPP`, and
says so. From OODOS 2.14 a full-screen program runs there too: [`CON_CELLS`](#os-010b) sends its cells to the terminal
at the other end as escape codes, and [`CON_SIZE`](#os-0109) asks that terminal its size. Interface version 11 (10
before OODOS 2.14's sixel images: no `CSF_SIXEL`; 9
before OODOS 2.14: `CON_CELLS` refused on COM1, and no `CSB_FLAGS`; 8 before OODOS 2.13's terminals: COM1 an echo
of the screen, and no answers to the escape codes; 1 before OODOS 2.3: no [`CON_EWRITE`](#os-0104), and no streams; 2 before OODOS 2.4: no
[`CON_FG`](#os-0105); 3 before OODOS 2.8: no [`CON_CLEAR`](#os-0106) or [`CON_MODE`](#os-0107); 4 before OODOS
2.10: no [`CON_FORGET`](#os-0108); 5 before OODOS 2.12: no [`CON_SIZE`](#os-0109) to [`CON_SCREEN`](#os-010c); 6
and 7 in OODOS 2.12, 7 with [`CON_POINTER`](#os-010d); 7 before OODOS 2.13: no [`CON_PTRSHAPE`](#os-010e)).

**Looking back** (OODOS 2.10): the lines that scroll off the screen's top are kept on the video card, the last 1,000,
and the user looks back at them with Shift and Page Up, Page Down, Up or Down on the USB keyboard (the User's Guide,
chapter 1, "Looking back"). The kernel does it itself, only while the screen is the console's and no program that
opened the input device with `INO_TAKE` ([`IN_OPEN`](#os-1200)) is the foreground: then those four keys, and Esc
while looking back, never reach a program; any other key ends the looking back and comes to the program as ever. A
program that holds the display ([`VID_OPEN`](#os-1001)) or takes the keys gets every key as before. The mouse's wheel
looks back too, a line a step, by the same rule; it takes nothing from a program: one that reads the mouse's events
gets the wheel in `IE_Z` as ever, whether or not the console moves too. Output while the user looks back goes on the
screen out of sight; the view doesn't move.

**The streams** (OODOS 2.3): a program's output, errors and input are each the console unless redirected to a file,
by [`PROC_STDIO`](#os-040d) or by the program that ran it ([chapter 2](02-programs.md#standard-streams)). The entries
below say what each call does on the console, and then on a file.

**Input:** COM1's terminal gives its bytes as they come. The USB keyboard, the main screen's, gives the card's cooked characters, `$00-$7F` (the
card's layout and its key repeat; letters come as typed, capitals with Shift, as the USB card's firmware 1.2 keeps no
Caps Lock (an earlier card's own Caps Lock, on from power-up, made them capitals until its key, or on firmware 1.1 a
program by [`IN_CONFIG`](#os-1206), turned it off); Ctrl
with a letter gives `$01-$1A`; the arrows give the Apple's codes, up `$0B`, down `$0A`, right `$15`, left `$08`, and
Home, End, Insert and the page keys nothing, unless the program asks for them as a terminal sends them, by
[`CON_MODE`](#os-0107)). Neither source's control characters are acted on by OODOS while a program
runs: ^C, ^T and ^R are keys like any other (the shell reads ^C and ^T at its prompt itself). Ctrl+Alt+F1 to F4
(from OODOS 2.13) switch the main screen's terminal and reach no program, as a character or as an event, unless a
program holds the display ([`VID_OPEN`](#os-1001)). **Pause/Break** is never a key: it is Break
([chapter 2](02-programs.md#how-a-program-ends)). The queue holds 128 keys in this build (a program doesn't rely on
the number); a key from the USB keyboard that finds it full is lost (and counted: [`OS_STATUS`](#os-0004) says how
many, as ^T at the shell's prompt shows), while COM1's wait in its UART until there is room. Each terminal has its
own queue (from OODOS 2.13). Break, the USB keyboard's, throws away the keys in the queue of the main screen's terminal shown; (from OODOS 2.14) a break on COM1's line that ends a program throws away COM1's keys typed ahead ([chapter 2](02-programs.md#how-a-program-ends)).

**Control characters:** a program on COM1's terminal has every byte sent as it is, and its terminal acts on them;
BEL there rings that terminal's bell, not the card's. On the screen, CR moves to the line's start, LF down a line
(the screen scrolls at its foot), backspace back one column (not past the first), and (from OODOS 2.11) a tab, `$09`,
on to the next column that is a multiple of 8 (columns counted from 0), or to the last column if there is none, never
to the next line; the cells it passes keep what they show. BEL rings the bell. CAN (`$18`) and SUB (`$1A`) end an
unfinished escape code, and ESC (`$1B`) starts one (below). The other control characters, `$00-$1F`, show nothing
and don't move the cursor. `$20-$FF` are characters of code page 437: `$80-$9F` are never controls. From OODOS 2.8
the screen shows its cursor, the cell where the next character goes, in the colours swapped; from 2.12 a program may
give it a shape instead (`ESC [` *n* ` q`, below).

**The last column** (from OODOS 2.11): a character written in the 80th column leaves the cursor there, and the next
character goes to the start of the next line first, as on a VT220 or xterm. So a line of exactly 80 characters
followed by CR and LF takes one row, not two. CR, LF, backspace, the tab and the escape codes that move the cursor act
from where it is: backspace there goes back to the 79th column. To 2.10 the cursor went on to the next line at once.

<a id="escape-codes"></a>
**Escape codes** (from OODOS 2.11): the screen acts on these, in the forms VT220 and xterm use; on COM1's terminal
they are sent as they are, so the terminal there does the same. `ESC` is `$1B`; *n* is a number in decimal; rows and columns count from
1, the top left being row 1, column 1. A number left out counts as 0, and where 0 would mean nothing (a move, a place)
as 1.

| Sequence | What it does |
|---|---|
| `ESC [` *n* `A`, `B`, `C`, `D` | the cursor up, down, right or left *n* places (1 if none), stopping at the screen's edges |
| `ESC [` *row* `;` *col* `H`, or `f` | the cursor to a place; 1 for either left out; held to the screen |
| `ESC [` *n* `G` | the cursor to column *n* of its row |
| `ESC [` *n* `d` | the cursor to row *n*, in its column |
| `ESC [` *n* `J` | erase in the screen: 0 or none from the cursor to the end, 1 from the start to the cursor, 2 all of it, 3 the lines kept for looking back |
| `ESC [` *n* `K` | erase in the line: 0 or none from the cursor to its end, 1 from its start to the cursor, 2 all of it |
| `ESC [` *n* `;` ... `m` | the colours, below |
| `ESC 7`, `ESC 8` | keep the cursor's place and the colours; put them back (the top left and the default colours if none were kept) |
| `ESC [ ? 25 h`, `l` | show the cursor; hide it |
| `ESC c` | reset: the default colours, the cursor shown, and the screen cleared with the cursor at the top left; (2.12) the first screen back, the whole screen scrolling again, the cursor's default shape, and what `ESC 7` kept forgotten |
| `ESC [` *top* `;` *bottom* `r` | (2.12) the scrolling region: rows *top* to *bottom* (the whole screen if left out); the cursor to the top left. If *bottom* isn't below *top* the sequence is refused, as on a VT220: the region and the cursor stay as they were. LF at the region's foot scrolls the region alone |
| `ESC D`, `ESC M` | (2.12) the cursor down a row, the region scrolling up at its foot (as LF); up a row, the region scrolling down at its top |
| `ESC [` *n* `L`, `M` | (2.12) *n* blank rows put in at the cursor's row, those below moved down; *n* rows taken out there, those below moved up; within the region, and only when the cursor is in it; the cursor to its row's start |
| `ESC [` *n* `@`, `P` | (2.12) *n* blanks put in at the cursor, the rest of the row moved right; *n* characters taken out there, the rest moved left |
| `ESC [` *n* `X` | (2.12) *n* characters erased from the cursor on, in its row; nothing moves |
| `ESC [` *n* ` q` | (2.12) the cursor's shape (a space before the `q`): 0 or none the cell's colours swapped, as at the start; 1 or 2 a block, 3 or 4 an underline, 5 or 6 a bar; others are dropped. (2.13) On a video card that draws the cursor itself (its `VIDEO_F_CURSOR`), the card draws it in the cell's colours swapped, the whole cell for 0, 1 and 2 and the cell's last two lines for 3 and 4, and blinks it for 0 and the odd numbers (some 0.27 s shown, as long hidden) and not for the even ones; a change of font or screen mode keeps it, at the new cell's size. The bar, and every shape on a card without the feature, is drawn as before: a sprite over the cell, in the colour of the text under it, that doesn't blink by itself (a program blinks it with `ESC [ ? 25 l` and `h`). `ESC c` and the program's end give the default back |
| `ESC [ ? 1049 h`, `l` | (2.12) the second screen: kept in place of the first (the cursor's place and the colours kept), blank, the lines it shows never kept for looking back; back to the first as it was |
| `ESC [ 5 n` | (2.13) the answer `ESC [ 0 n`: all is well |
| `ESC [ 6 n` | (2.13) the answer `ESC [` *row* `;` *col* `R`: the cursor's place, from 1 |
| `ESC [ c`, `ESC [ 0 c` | (2.13) the answer `ESC [ ? 62 ; 22 c`: a VT220 with colour; (2.14) on a video card that draws (its `VIDEO_F_DRAW`), `ESC [ ? 62 ; 4 ; 22 c`, the 4 saying the screen draws sixel images |
| `ESC P` *p1* `;` *p2* `q` ... `ESC \` | (2.14) a sixel image, [below](#sixel-images) |
| `ESC [ 18 t` | (2.13) the answer `ESC [ 8 ;` *rows* `;` *cols* `t`: the screen's size |

**The answers** (from OODOS 2.13): the screen puts an answer among its terminal's keys whole (or, with no room in
the queue for all of it, not at all, counted as one key lost), as a terminal sends it
back, for the foreground program to read with [`CON_IN`](#os-0101), after any keys typed before it. A program that
asks reads keys until the answer's last byte, and keeps the keys it read before it: the shell does so at each prompt,
with `ESC [ 6 n`, to start the prompt on a line of its own. A program on COM1's terminal is answered by the terminal
there, if it answers.

Erased cells are spaces in the background colour set (and the foreground set, neither brightened nor swapped), and
so is a row that comes in at the foot when the screen scrolls. `ESC [ 2 J` leaves the cursor where it is, and, as
[`CON_CLEAR`](#os-0106) does, keeps the screen's lines down to the cursor's for looking back first; `ESC c` does the
same and moves the cursor to the top left. The cursor's moves, the erases and `ESC 8` end the last column's wait.

<a id="sixel-images"></a>
**Sixel images** (from OODOS 2.14): a sixel string, `ESC P` *p1* `;` *p2* `q`, the image's data, then `ESC \`, as
standard tools write it (libsixel's `img2sixel`, for one), is drawn on the main screen's terminals when the video card
draws (`ESC [ c`'s answer has the 4, and [`CON_SIZE`](#os-0109)'s `CSB_FLAGS` has `CSF_SIXEL`). The image starts at
the cursor's cell, one screen pixel for each of its pixels, and is cut at the screen's right edge; rows that go past
the foot scroll the screen up (with a scrolling region set, they are cut at the screen's foot). After it the cursor is at the
start of the row below the image. Its colours are taken as 4 bits each of red, green and blue; (2.14) a colour given in HLS
(`#` *n* `; 1 ;` *hue* `;` *lightness* `;` *saturation*, the hue 0-360 with 0 blue, 120 red and 240 green, the others
0-100) is taken to the same 4 bits as the red, green and blue it names. *p2* 1 leaves the pixels the image doesn't set showing the text below; otherwise they are
the background colour. The image scrolls with the text, rows put in or taken out (`ESC [ L`, `M`) move it, and text
written over a cell, or a cell erased, clears the image there. Clearing the screen (`ESC [ 2 J`, `ESC c`, [`CON_CLEAR`](#os-0106))
removes it, and so does a change of font or screen mode; (from OODOS 2.14.1) so do leaving the second screen
(`ESC [ ? 1049 l`) and the display given back after a program held it ([`VID_CLOSE`](#os-1002)). One image is drawn
at a time: a sixel string another program begins while one is still open is read and dropped. Each terminal keeps its own image while another is shown;
the second screen shows none, and a sixel string written there, or while a program holds the display, is read and
dropped. The card memory for a terminal's images (an RGB444 surface the screen's size) is taken at its first image
and given back when its screen is cleared. On COM1's terminal the string is sent to the terminal there when that
terminal said it draws sixel images (its answer to `ESC [ c` has 4), and left out otherwise; if nothing has asked it
since the start, OODOS asks it once (250 ms at most) before the first. Other strings that start `ESC P` are read and
dropped.

**The second screen** (from OODOS 2.12) is for a program that draws on the whole screen, as EDIT and HELP do: it
writes `ESC [ ? 1049 h` as it starts and `ESC [ ? 1049 l` as it ends, and the lines at the prompt are there again as
they were. The second screen is the terminal's size; a size that changes while it is shown changes it at once, and the
first is laid out again at the new size when it comes back. There is no looking back from the second
screen: Shift+Page Up does nothing while it is shown. A program that ends with the second shown gets the first back, as with the colours.
An `ESC _` string, which neither screen shows, is sent to COM1 as well, from either screen: a program's word for a
terminal there (to OODOS 2.13 D-Flat's `dfp_say` used it to say what it does, for a test or a person to read; from 2.14 it writes to the debug channel, [`DBG_WRITE`](#os-0600)). From OODOS 2.13
nothing else a program on the screen writes reaches COM1.

**The colours** (`m`), one or more numbers, each acting in turn:

| Number | Sets |
|---|---|
| 0, or none | the default: light grey on black, not bright, not swapped |
| 1, 22 | the foreground bright; not bright |
| 7, 27 | the foreground and background swapped; not swapped |
| 30-37, 39 | the foreground; its default |
| 40-47, 49 | the background; its default |
| 90-97, 100-107 | a bright foreground; a bright background |
| 38, 48 | 256 colours (`5;`*n*) and direct colour (`2;`*r*`;`*g*`;`*b*): the numbers after them are read past, and nothing changes |
| any other | nothing |

The colours are numbered as ANSI numbers them: 0 black, 1 red, 2 green, 3 yellow (brown, not bright), 4 blue, 5
magenta, 6 cyan, 7 white (light grey, not bright). The screen's palette numbers them as the PC does (1 blue, 4 red), so
OODOS swaps them: a program uses ANSI's numbers.

**Read and dropped:** any other `ESC [` sequence, to its final byte (`$40-$7E`), including those with a mark other
than `?` after the `[` or with bytes from `$20-$2F` before the final; `ESC P`, `ESC ]`, `ESC ^` and `ESC _`, to
`ESC \` (`ESC ]` ends at BEL too, which then doesn't ring); `ESC (`, `ESC )`, `ESC *` and `ESC +` with the byte after
them; `ESC` and another byte from `$20-$2F`, with the bytes after it to one of `$30` or more (so `ESC # 8` shows nothing); and `ESC` with any other byte. A sequence keeps at most 16 numbers, each held to 9,999; the rest are read past.

**What a program can rely on:** a sequence written in one [`CON_WRITE`](#os-0103), with no LF in it and within 256
characters, is never split by another program's output on the screen. A sequence may be split across writes. The
colours and an unfinished sequence belong to the console, not the program: when the foreground program ends they are
reset (the default colours, no sequence under way, and the cursor shown if the program hid it), so the shell, or the
program that ran it, starts plain. From OODOS 2.12 the end resets the scrolling region and the second screen too,
and hides the pointer ([`CON_POINTER`](#os-010d)). Escape codes and text written while a program holds the display
([`VID_OPEN`](#os-1001)) act on the screen's cells (from OODOS 2.13), which show when the display is given back; to
OODOS 2.12 they reached COM1 alone.

<a id="os-0100"></a>
### $0100 CON_OUT: a character to the console

#### Entry

X `$0100`. A's low byte the character; its high byte isn't read.

#### Exit

Carry clear. A 0.

#### Errors

None.

#### Side effects

The character on the caller's terminal (OODOS 2.13): the screen, when it is up, or COM1, where it waits while COM1's
transmitter is full. To OODOS 2.12 it went to COM1 and the screen both. With the output
stream a file (OODOS 2.3), the character goes to the file instead, through the handle's buffer
([chapter 2](02-programs.md#standard-streams)); a failure isn't told (A is 0 still).

#### C

`void con_putc(int c)`: c's low 8 bits.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0101"></a>
### $0101 CON_IN: wait for a key

#### Entry

X `$0101`.

#### Exit

Carry clear. A the character, `$0000-$00FF`, the next in the console's input queue, the caller's terminal's (OODOS 2.13: COM1's, or the USB keyboard's):
not echoed, not translated (but for a program that asked for the USB keyboard's editing keys as sequences:
[`CON_MODE`](#os-0107)). With the input stream a file (OODOS 2.3), the file's next byte; at its end, or if it
can't be read, `$1A` (^Z), on every call.

#### Errors

None.

#### Side effects

Takes the key from the queue. Waits with interrupts on until a key comes; they are back as the caller had them when
it returns. Break while it waits ends the program ([chapter 2](02-programs.md#how-a-program-ends)). The keys are the
foreground's: from OODOS 2.3 a program in the background waits here until it is given the console
([`PROC_FG`](#os-0409)), and any program waits using no CPU ([chapter 2](02-programs.md#programs-side-by-side)). From
a file it doesn't wait for the foreground.

#### C

`int con_getc(void)`: the character.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0102"></a>
### $0102 CON_STATUS: is a key waiting?

#### Entry

X `$0102`.

#### Exit

Carry clear. A 1 if a key is waiting in the queue, the caller's terminal's (the next [`CON_IN`](#os-0101)
returns at once), else 0. From OODOS 2.3, always 0 for a program in the background: the keys are the foreground's;
and always 1 when the input stream is a file, at its end too.

#### Errors

None.

#### Side effects

None: it doesn't wait or take the key. Called with interrupts off, it reads COM1 and the USB card itself, so a key
typed meanwhile is still seen.

#### C

`int con_status(void)`: 1 or 0.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0103"></a>
### $0103 CON_WRITE: a string to the console

#### Entry

X `$0103`. A/Y a pointer to a string ended by a 0 byte. It may cross a bank; at most 65,535 characters are written.

#### Exit

Carry clear. A the characters written (the 0 not counted). With the output stream a file (OODOS 2.3), the characters
its buffer or the file took: fewer than the string has once a write to the file has failed, its volume full or its card
gone. They may have been taken and fail to be written later
([chapter 2](02-programs.md#standard-streams)).

#### Errors

None.

#### Side effects

Each character as [`CON_OUT`](#os-0100) writes it. To a file, in pieces of 4,096 characters at most: another program
writing the same file may come between them.

#### C

`unsigned con_puts(const char *s)`: the characters written.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0104"></a>
### $0104 CON_EWRITE: a string to the errors stream

#### Entry

X `$0104`. A/Y a pointer to a string ended by a 0 byte, as [`CON_WRITE`](#os-0103)'s.

#### Exit

As `CON_WRITE`'s: carry clear, A the characters written.

#### Errors

None.

#### Side effects

As `CON_WRITE`'s, to the errors stream: the console, unless it is redirected, whatever the output stream is. So what a
program says by it is seen when its output goes to a file.

#### C

`unsigned con_eputs(const char *s)`: the characters written.

#### Since

OODOS 2.3 (group `$01`'s interface 2)

#### Status

**built**

<a id="os-0105"></a>
### $0105 CON_FG: wait to have the console

#### Entry

X `$0105`.

#### Exit

Carry clear, A 0, once the caller is the foreground: at once if it is already, or if its input stream is a file.

#### Errors

None.

#### Side effects

Waits using no CPU, as [`CON_IN`](#os-0101) does from the background, but takes no key. Break or
[`PROC_KILL`](#os-0406) while it waits ends the program. For a program that says something before it reads a key: what
it says after this call is seen when the person can answer. The shell calls it before each prompt.

#### C

`unsigned con_fg(void)`: 0, or `E_NOFUNC` before OODOS 2.4.

#### Since

OODOS 2.4 (group `$01`'s interface 3)

#### Status

**built**

<a id="os-0106"></a>
### $0106 CON_CLEAR: clear the screen

#### Entry

X `$0106`.

#### Exit

Carry clear, A 0.

#### Errors

None.

#### Side effects

The caller's terminal cleared (OODOS 2.13): on the screen, every row blank in the console's colours, and its cursor
at the top left; on COM1's terminal, `ESC [ H ESC [ 2 J` (`$1B $5B $48 $1B $5B $32 $4A`) is sent, which a terminal
takes as "home" and "clear". It goes as a line written by [`CON_WRITE`](#os-0103) does, whole, never inside another
program's line. While a program holds the display ([`VID_OPEN`](#os-1001)) the screen's cells are cleared, and show
so when the display comes back. To OODOS 2.12 the screen was cleared and COM1 sent the sequence both. With the output
stream a file it does nothing: a file can't be cleared. `CON_OUT` of a form feed (`$0C`) still shows nothing. The
rows the screen showed are kept with the lines to look back at (OODOS 2.10), and the view, if the user was looking
back, goes back to the end; [`CON_FORGET`](#os-0108) throws them away. The shell's `CLS` and `CLEAR`, and ^L at its
prompt.

#### C

`unsigned con_clear(void)`: 0, or `E_NOFUNC` before OODOS 2.8.

#### Since

OODOS 2.8 (group `$01`'s interface 4)

#### Status

**built**

<a id="os-0107"></a>
### $0107 CON_MODE: the caller's console mode

#### Entry

X `$0107`. A the mode's bits, which become the caller's mode, or `$FFFF` only to ask:

| Bit | Name | Meaning |
|---|---|---|
| 0 | `CNM_KEYS` (`$0001`) | the USB keyboard's editing keys come to the caller's [`CON_IN`](#os-0101) as a terminal's sequences |
| 1 | `CNM_SIZE` (`$0002`) | (OODOS 2.12) a change of the terminal's size comes to the caller's `CON_IN` as a report |
| 2-15 | | reserved, 0 |

#### Exit

Carry clear. A the mode as it was before the call.

#### Errors

`E_BADARG`: a reserved bit set (and A not `$FFFF`): nothing changed.

#### Side effects

The mode is the calling process's own: 0 when it starts, and never passed to a program it runs, so a program that
doesn't ask gets the USB card's characters as before. **`CNM_KEYS`:** while the caller is the foreground and has the
console's keys (no program that opened the input device with `INO_TAKE`, [`IN_OPEN`](#os-1200), is the foreground),
a press of one of these keys on the USB keyboard puts the sequence the VT220 and xterm send into the key queue,
instead of the card's character:

| Key | Sequence | Key | Sequence |
|---|---|---|---|
| Up | `ESC [ A` | Home | `ESC [ H` |
| Down | `ESC [ B` | End | `ESC [ F` |
| Right | `ESC [ C` | Insert | `ESC [ 2 ~` |
| Left | `ESC [ D` | Delete | `ESC [ 3 ~` |
| Page Up | `ESC [ 5 ~` | Page Down | `ESC [ 6 ~` |

With Shift, Alt, Ctrl or the GUI key held, xterm's form with the modifiers as a number, 1 plus Shift 1, Alt 2, Ctrl 4
and GUI 8: Ctrl with Left is `ESC [ 1 ; 5 D`, Ctrl with Page Up `ESC [ 5 ; 5 ~`. Ctrl with Delete is the card's Reset
and sends nothing. The card's repeat of a held arrow or Delete sends the sequence again. A sequence goes into the queue
whole, or, if the queue hasn't room for all of it, not at all, counted as one key lost ([`OS_STATUS`](#os-0004)).
COM1's bytes are never changed: a terminal on it sends the same sequences itself. A program reads a sequence's bytes
from `CON_IN` one at a time; they are in the queue together, so it may wait a few milliseconds after an `ESC` to tell
the Escape key alone from a sequence, as the shell does.

**From OODOS 2.10, the console keeps four of these keys** (the owner's change to 2.8's freeze, 2026-12-15,
[the freeze's record](../oodos2-freeze.md#deprecations)): Shift alone (no Ctrl, Alt or GUI with it) with Page Up, Page
Down, Up or Down is the kernel's, for looking back ([the group's text](#group-01-the-console)), and sends nothing,
neither its sequence nor the card's character, while the screen is the console's: no program holds the display
([`VID_OPEN`](#os-1001)) and no foreground program took the input device with `INO_TAKE`. So a console program with
`CNM_KEYS` no longer receives `ESC [ 5 ; 2 ~`, `ESC [ 6 ; 2 ~`, `ESC [ 1 ; 2 A` or `ESC [ 1 ; 2 B` there, as a program
in a terminal window doesn't get the Shift+Page Up the window keeps. Every other key and modifier comes as before:
Shift with any other key, and these four with Ctrl, Alt or GUI, held with Shift or not. Esc pressed while the user is
looking back is taken too, to go back to the end. A program that holds the display or took the keys gets all of them
as in 2.8.

**`CNM_SIZE`** (OODOS 2.12, group `$01`'s interface 6): when the size of the caller's terminal changes (its font
changed, by [`CON_FONT`](#os-010a), [`FNT_CONSOLE`](#os-0504) or the shell's `FONT`), `ESC [ 8 ; rows ; cols t` comes
to its `CON_IN` ahead of its next key: xterm's report of a size in cells, rows first, each number in decimal. Until it
is read, [`CON_STATUS`](#os-0102) says a key is waiting. Any number of changes before it is read give one report, its
numbers the size when its first byte is read, as [`CON_SIZE`](#os-0109) gives them. A program whose input is a file
doesn't get it. A program that draws a full screen asks for it, then reads `CON_SIZE` and draws again at the new size.

#### C

`unsigned con_mode(unsigned mode, unsigned *was)`: 0 and the mode as it was in `*was` (if `was` isn't 0), or the
error: `E_BADARG`, or `E_NOFUNC` before OODOS 2.8.

#### Since

OODOS 2.8 (group `$01`'s interface 4)

#### Status

**built**

<a id="os-0108"></a>
### $0108 CON_FORGET: throw away the lines kept to look back at

#### Entry

X `$0108`.

#### Exit

Carry clear, A 0.

#### Errors

None.

#### Side effects

The lines kept from the screen's scroll, to look back at, are thrown away: Shift+Page Up then has nothing to show
until more lines scroll off. If the user was looking back, the view goes back to the end. The screen itself and COM1
are untouched; with no video card, or none kept, it does nothing. Any process may call it; the output stream's being a
file makes no difference. The shell's `CLEAR` and ^L call it after [`CON_CLEAR`](#os-0106).

#### C

`unsigned con_forget(void)`: 0, or `E_NOFUNC` before OODOS 2.10.

#### Since

OODOS 2.10 (group `$01`'s interface 5)

#### Status

**built**

<a id="os-0109"></a>
### $0109 CON_SIZE: the terminal's size

#### Entry

X `$0109`. A/Y a block, its `CSB_LEN` set to the room it has (2 at least; `CSB_SIZE` for all of it):

| Offset | Name | Bytes | Meaning |
|---|---|---|---|
| 0 | `CSB_LEN` | 2 | in, the block's room; out, the bytes filled |
| 2 | `CSB_COLS` | 2 | the columns |
| 4 | `CSB_ROWS` | 2 | the rows |
| 6 | `CSB_CELLW` | 1 | a cell's width in pixels; 0 if the terminal has no screen |
| 7 | `CSB_CELLH` | 1 | a cell's height |
| 8 | `CSB_FONT` | 2 | the font the terminal draws in, a font number, of any cell; 0 for none |
| 10 | `CSB_FLAGS` | 2 | (OODOS 2.14) in, `CSF_ASK` ($0001): a remote terminal asked first; out, what the terminal is: `CSF_REMOTE` ($0002), a terminal at the other end of a line (COM1's), which draws the cells itself; `CSF_UTF8` ($0004), it read the last ask's character as UTF-8; `CSF_SIXEL` ($0008), it said it draws sixel images (from OODOS 2.14, interface 11, also the main screen's terminals when the video card draws them, [above](#sixel-images)); `CSF_ANSWERED` ($0010), it answered the last ask |
| 12 | `CSB_SIZE` | | (10 before OODOS 2.14) |

#### Exit

Carry clear, A 0; the block filled with as much as fits. A block of 10 bytes, a program's built before OODOS 2.14,
gets what it got then.

#### Errors

`E_BADARG`: `CSB_LEN` under 2.

#### Side effects

None. The console's terminal is the screen (its screen mode's size, from the card's list: 640 x 480, the card's
entry 0, on the OO-2's card, at the start), divided by its font's cell, rounded down: 80 x 30 in the
built-in 8 x 16 font, 106 x 43 in Gohufont 6 x 11, 80 x 36 in Fixed 8 x 13. Its size follows its font
([`CON_FONT`](#os-010a)) and its screen mode ([`CON_SCREEN`](#os-010c): 100 x 37 in 800 x 600 and the built-in
font); in 640 x 480 it is never under 80 x 30, as the font manager's fonts are 8 x 16 at most. Without a video
card it is 80 x 30, the cell and the font 0. While a program holds the display it is the size the console has when the
display comes back. The main screen's `CSB_FLAGS` are `CSF_SIXEL` when its terminals draw sixel images (OODOS 2.14), and 0 otherwise.

On COM1's terminal (OODOS 2.13) the cell and the font are 0 and `CSB_FLAGS` has `CSF_REMOTE`; the size is the one
last known, 80 x 24 (a VT220's) from the boot until the terminal is asked. With `CSF_ASK` in `CSB_FLAGS` (OODOS 2.14)
it is asked first: OODOS sends `ESC [ 18 t` (xterm's size report), the cursor far down and right and `ESC [ 6 n`, its
place asked again before and after one box-drawing character in UTF-8 at the line's start (one column apart: UTF-8),
and `ESC [ c` (the device attributes, which nearly every terminal answers) last, then waits at most 250 ms of
[`TM_MS`](#os-1302) for the answers, counted from when its bytes have gone out. The answers are taken out of COM1's
input as they come; keys typed meanwhile stay in it in their order. The size is the one `18 t` gives, else the
cursor's place at the bottom right, at most 200 x 100; it is kept as COM1's for every program. A terminal that answers
nothing keeps the size known before, and `CSF_ANSWERED` clear. The ask writes nothing that stays on the terminal's
screen: the line the cursor is on is cleared from its start, and the cursor put back. On the main screen `CSF_ASK` is
ignored. Ask when the terminal is quiet (as a program starts, or when the user says the window changed): the
terminal's answers come in the keys' way.

#### C

`unsigned con_size(struct con_size *b)`: 0, or the error; `b->len` set to `sizeof *b` for you.
`unsigned con_ask(struct con_size *b)` (OODOS 2.14): the same, with `CSF_ASK`.

#### Since

OODOS 2.12 (group `$01`'s interface 6); `CSB_FLAGS` and the ask, OODOS 2.14 (interface 10); `CSF_SIXEL` on the main screen, OODOS 2.14 (interface 11)

#### Status

**built**

<a id="os-010a"></a>
### $010A CON_FONT: the terminal's font, of any cell

#### Entry

X `$010A`. A a font's number the caller has open ([`FNT_OPEN`](#os-0501)), 4 to 8 pixels wide and 4 to 16 high; or
`$FFFF`, only to ask.

#### Exit

Carry clear. A the terminal's font as it was before the call, of any cell.

#### Errors

`E_NODEV` (no video card); `E_NOTFOUND` (not a font the caller has open); `E_BADARG` (a cell under 4 x 4); `E_NOMEM`
(the card hadn't the memory for the new size: nothing changed); `E_UNSUPP` (OODOS 2.13: the caller is on COM1's
terminal, whose font is its own).

#### Side effects

The font becomes the console's, as with [`FNT_CONSOLE`](#os-0504) (the console holds a use of its own; shown at once if
no program holds the display, else when it is given back), and the terminal's size follows its cell
([`CON_SIZE`](#os-0109)). The screen is laid out again at the new size: its lines kept from the bottom up, as many as
fit, the ones that no longer fit going to the lines kept to look back at; each line keeps its first columns, and a
line longer than the new width is cut off, not wrapped. The cursor keeps its place, moved in if it would fall outside.
A program that asked with [`CON_MODE`](#os-0107)'s `CNM_SIZE` is told. The lines kept to look back at are kept at
their width: a narrower one shows blank to the right.

#### C

`unsigned con_font(unsigned font, unsigned *was)`: 0 and the font before (`was` may be 0), or the error.

#### Since

OODOS 2.12 (group `$01`'s interface 6)

#### Status

**built**

<a id="os-010b"></a>
### $010B CON_CELLS: a rectangle of cells written to the terminal

#### Entry

X `$010B`. A/Y a block:

| Offset | Name | Bytes | Meaning |
|---|---|---|---|
| 0 | `CCB_LEN` | 2 | 16 |
| 2 | `CCB_COL` | 2 | the rectangle's left column, from 0 |
| 4 | `CCB_ROW` | 2 | its top row, from 0 |
| 6 | `CCB_W` | 2 | its width, in cells |
| 8 | `CCB_H` | 2 | its height |
| 10 | `CCB_BUF` | 4 | the cells' address: 2 bytes each, the character (code page 437), then its attribute (the foreground in the low 4 bits, the background in the high 4, the palette's order) |
| 14 | `CCB_PITCH` | 2 | the bytes from a row's first cell to the next row's; 0 for the width x 2 |
| 16 | `CCB_SIZE` | | |

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG` (`CCB_LEN` under 16); `E_UNSUPP` (the terminal has no screen to write to: the caller's output stream is a
file, there is no video card, or a program holds the display; in OODOS 2.13, the caller on COM1's terminal).

#### Side effects

The cells are written to the screen as they are, no character read as a control. What falls past the terminal's
right or bottom edge isn't written. The cursor doesn't move. Only the screen is written, not COM1. The call waits for
the console, as [`CON_WRITE`](#os-0103) does, so it never lands inside another program's line. If the user is looking
back, the view goes back to the end first.

On COM1's terminal (OODOS 2.14) the cells go to the terminal at the other end, which draws them: OODOS keeps a copy of
what it has sent there and sends only the cells that differ, as escape codes (the cursor moved, the colours as ANSI's
16, each character as UTF-8 if the last ask found `CSF_UTF8`, else as the nearest ASCII: a frame's lines as `+ - |`).
What it sends leaves the terminal's cursor where the last cell was written, and its colours set: a program shows its
cursor afterwards with escape codes of its own. The call returns once the bytes are in COM1's transmit buffer; a large
rectangle waits for room there, asleep. After an ask, every cell is sent again. When the program that last wrote cells
there ends, however it ends, OODOS sends `ESC [ ? 1006 l ESC [ ? 1002 l ESC [ 0 m ESC [ 0 SP q ESC [ ? 25 h
ESC [ ? 1049 l`: the mouse's reports off, the colours, the cursor shown in its own shape, the first screen.

The far end is told which program has COM1 (from OODOS 2.14, oodos#189) by an xterm title, `ESC ] 2 ; NAME BEL`:
before the first cells of a program other than the one that last wrote cells there, its name; and when the program
that wrote them ends, after the screen is given back, its parent's (the shell's, for a program the shell ran; none
for one OODOS ran itself). NAME is the program's name as `PROC_LIST` gives it, to its first `.`, at most 8 characters,
each that isn't a character from `!` to `~`, or is a `;`, as `_`: as the debug channel's markers name it. A terminal
shows it as its window's title, or ignores it.

#### C

`unsigned con_cells(const struct con_cells *b)`: 0, or the error.

#### Since

OODOS 2.12 (group `$01`'s interface 6); on COM1's terminal, OODOS 2.14 (interface 10)

#### Status

**built**

<a id="os-010c"></a>
### $010C CON_SCREEN: the terminal's screen mode

#### Entry

X `$010C`. A a screen mode, an index into the video card's list of modes, 0 to its count less 1
([`VID_MODE`](#os-100e) reads the list); or `VSM_CURRENT` (`$FFFF`), only to ask.

#### Exit

Carry clear. A the terminal's screen mode as it was before the call.

#### Errors

`E_NODEV` (no video card); `E_BADARG` (an index past the card's list); `E_UNSUPP` (the system has no screen terminal:
`TERM.BIN` isn't loaded; or, OODOS 2.13, the caller is on COM1's terminal); `E_NOMEM` (the card hadn't the memory for the new size: nothing changed).

#### Side effects

The console's screen, terminal 0's, is shown in that mode from now on, and the terminal's size follows the mode and
its font ([`CON_SIZE`](#os-0109)): the mode's width and height divided by the font's cell, so the built-in 8 x 16 font
gives 80 x 30 in 640 x 480 and 100 x 37 in 800 x 600. The screen is laid out again as [`CON_FONT`](#os-010a) lays it
out: its lines kept from the bottom up, as many as fit, a line longer than the new width cut off, the cursor kept in
its place; a program that asked with [`CON_MODE`](#os-0107)'s `CNM_SIZE` is told. If a program holds the display, the
mode is the console's when the display comes back; the program's own mode ([`VID_SCREEN`](#os-100f)) is its own. The
mode lasts until the machine restarts, when the console starts in the card's entry 0. The shell's
[`MODE`](../oodos2-users-guide/03-commands.md#sh-mode) makes this call.

#### C

`unsigned con_screen(unsigned mode, unsigned *was)`: 0 and the mode before (`was` may be 0), or the error.

#### Since

OODOS 2.12 (group `$01`'s interface 6)

#### Status

**built**

<a id="os-010d"></a>
### $010D CON_POINTER: the mouse's pointer, drawn by the terminal

#### Entry

X `$010D`. A/Y a block:

| Offset | Name | Bytes | Meaning |
|---|---|---|---|
| 0 | `CPB_LEN` | 2 | 8 |
| 2 | `CPB_X` | 2 | the place, in the screen's pixels, from the left |
| 4 | `CPB_Y` | 2 | from the top |
| 6 | `CPB_SHAPE` | 2 | `CPS_NONE` (0) hidden; `CPS_ARROW` (1) the arrow, its tip at the place; `CPS_BUSY` (2) the hourglass, its middle at the place |
| 8 | `CPB_SIZE` | | |

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG` (`CPB_LEN` under 8, or a shape past `CPS_BUSY`); `E_UNSUPP` (the terminal has no screen: the caller's
output stream is a file, there is no video card, a program holds the display ([`VID_OPEN`](#os-1001)), or (OODOS 2.13) the caller is on COM1's terminal).

#### Side effects

The terminal shows the pointer, in front of its text, where the program says, in the shape it says, until it says
otherwise. A program that reads the mouse ([`IN_OPEN`](#os-1200), its place in pixels) and draws its screen with
[`CON_CELLS`](#os-010b) moves it there. The pointer is the terminal's, not the program's: the end of the foreground
program hides it and frees the card memory its images took (some 1.3 KB), made again by the next call that shows it.

From OODOS 2.13, on a video card that draws the mouse's pointer itself (its `VIDEO_F_POINTER`), the card draws it, in
front of everything on the screen, and the terminal only tells it the place and the shape: the arrow is the card's
own, black and white whatever the palette, and takes no card memory; the hourglass is a surface of 256 bytes, made at
its first showing and freed at the foreground program's end, and its middle reaches the screen's very edges. A program
that takes the display ([`VID_OPEN`](#os-1001)) doesn't see it; it comes back, as it was, when the display is given
back. A card with the feature draws the terminal's text cursor too (`ESC [` *n* ` q`, above), so on the OO-2's card
the terminal uses no sprite for either but the bar-shaped cursor.

#### C

`unsigned con_pointer(unsigned x, unsigned y, unsigned shape)`: 0, or the error.

#### Since

OODOS 2.12 (group `$01`'s interface 7)

#### Status

**built**

<a id="os-010e"></a>
### $010E CON_PTRSHAPE: the program's own arrow for the pointer

#### Entry

X `$010E`. A/Y a block:

| Offset | Name | Bytes | Meaning |
|---|---|---|---|
| 0 | `PSB_LEN` | 2 | 16 |
| 2 | `PSB_W` | 2 | the shape's width in pixels, 1-64; 0: the card's own arrow again, and the rest of the block isn't read |
| 4 | `PSB_H` | 2 | its height, 1-64 |
| 6 | `PSB_FMT` | 2 | its pixels' format: `VFMT_I4` (2), `VFMT_I8` (3) or `VFMT_RGB444` (4), as the video group's surfaces |
| 8 | `PSB_HOTX` | 1 | the hotspot, the shape's pixel that is at the pointer's place: across, from its left |
| 9 | `PSB_HOTY` | 1 | down, from its top |
| 10 | `PSB_PAL` | 2 | for `VFMT_I4`, the palette's slice, 0-15: a pixel's colour is the slice x 16 + the pixel; else 0 |
| 12 | `PSB_BUF` | 4 | the pixels, rows top first, each row the width x the format's bits rounded up to a whole 16 bits |
| 16 | `PSB_SIZE` | | |

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG` (`PSB_LEN` under 16, a width past 64, a height of 0 or past 64, another format, or a slice past 15);
`E_UNSUPP` (for a shape, the video card doesn't draw the pointer itself: `PSB_W` 0, the card's arrow back, is not refused for that; or the terminal has no screen: the caller's output stream
is a file, there is no video card, a program holds the display ([`VID_OPEN`](#os-1001)), or (OODOS 2.13) the caller is on COM1's terminal); `E_NOMEM` (the card's memory refused the shape); `E_BUSY` (the card was
another's at that moment: try again).

#### Side effects

On a video card that draws the mouse's pointer itself (its `VIDEO_F_POINTER`), the shape is copied to the card and is
the pointer from then on wherever [`CON_POINTER`](#os-010d) shows the arrow (`CPS_ARROW`), its hotspot at the place;
the hourglass (`CPS_BUSY`) stays the terminal's. A pixel of 0 (in `VFMT_I4` and `VFMT_I8`) or with bit 15 set (in
`VFMT_RGB444`) is clear; the palette's colours are the console's. A width of 0 gives the card's own arrow back. A
later call replaces the shape. The shape is the program's: when the foreground program ends, the card's arrow comes
back and the shape's card memory is freed. Pixels the program changes after the call aren't seen: it calls again.

#### C

`unsigned con_ptrshape(struct con_ptrshape *b)`: `b->len` set for you; 0, or the error.

#### Since

OODOS 2.13 (group `$01`'s interface 8)

#### Status

**built**

## Group $02: memory

Blocks of the CPU's RAM for the running program, beyond its segments, in whole **pages of 256 bytes**
([chapter 2](02-programs.md#memory-while-it-runs) says how a program uses them). Each block is owned by the caller's
process ID, as its segments are: it stays the program's until it frees it with [`MEM_FREE`](#os-0201), and whatever
it hasn't freed is freed when it ends, however it ends. A child's blocks are its own. Every block is in the CPU's
RAM below `$F00000`, so DMA reaches it too, and never in banks 0 and 1, which are OODOS's, nor (OODOS 2.3) in bank 2,
which holds OODOS's buffers: `MAF_INBANK` naming it gets `E_NOMEM`. Interface version 2 (1 before OODOS 2.3: no
`MAF_SHARED`).

<a id="os-0200"></a>
### $0200 MEM_ALLOC: a block of pages

#### Entry

X `$0200`. A/Y a pointer to a block, little-endian (`os.inc`'s `MAB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `MAB_LEN` | the block's length: `MAB_SIZE` (8) or more |
| 2 | 2 | `MAB_FLAGS` | `MAF_CROSS` (`$0001`): the block may cross banks; `MAF_BANK` (`$0002`): it starts on a bank's start; `MAF_INBANK` (`$0004`): it is in the bank `MAB_BANK` names; `MAF_SHARED` (`$0008`, interface 2): the block is shared with another process running beside the caller. The other bits reserved, 0 |
| 4 | 2 | `MAB_PAGES` | the pages, 1 or more; at most `MEM_BANK` (256, a whole bank) without `MAF_CROSS` |
| 6 | 2 | `MAB_BANK` | with `MAF_INBANK`, the bank: 2 or more, in the RAM; otherwise reserved, 0 |

#### Exit

Carry clear. A the block's address's low 16 bits and X its bank: the block starts on a page (A's low byte 0).
**Without `MAF_CROSS` the block is within one bank**, so 16-bit addresses (and a C object) reach all of it from its
bank; with `MAF_BANK` it starts at `$0000` in its bank, and 256 pages are a whole bank. With `MAF_CROSS` it is one run
of pages that may go on into the next bank: reach it by 24-bit addresses. The block's bytes are as the last owner
left them: OODOS doesn't clear it.

#### Errors

`E_BADARG`: `MAB_LEN` under 8; a flag bit not listed; 0 pages; more than 256 without `MAF_CROSS`; `MAF_INBANK` with
`MAF_CROSS`, or with bank 0 or 1 or a bank past the RAM; `MAB_BANK` not 0 without `MAF_INBANK`. `E_NOMEM`: no free
run that long (in that bank, with `MAF_INBANK`; from a bank's start, with `MAF_BANK`). `E_FULL`: the table OODOS
keeps of the RAM's runs is full (every program's segments and blocks and OODOS's own share it): free a block first.

#### Side effects

The pages are the caller's process ID's until it frees them or ends. With `MAF_SHARED` they are marked as shared:
on the OO-2 nothing else changes, with one CPU or (from OODOS 2.16) two, but a program that hands a block to another running beside it marks it
so, for a machine where it will matter.

#### C

`unsigned mem_alloc(unsigned pages, unsigned flags, unsigned bank, void **addr)`: 0 and the block's address in
`*addr` (if `addr` isn't 0), or the error. `bank` is `MAB_BANK`: 0 but with `MAF_INBANK`.

#### Since

OODOS 2.0; `MAF_SHARED` OODOS 2.3

#### Status

**built**

<a id="os-0201"></a>
### $0201 MEM_FREE: free a block

#### Entry

X `$0201`. A/Y the block's address, as [`MEM_ALLOC`](#os-0200) gave it: A its low 16 bits, Y's low byte its bank.

#### Exit

Carry clear, A 0. The block's pages are free; the caller must not use them again.

#### Errors

`E_BADARG`: an address no block can have (not on a page's start, in bank 0 or 1, or past the RAM's end).
`E_NOTFOUND`: no block of the caller's starts there: another program's, OODOS's, one of the caller's own segments
(which only its end frees), a block already freed, or an address inside a block rather than at its start. Nothing is
freed.

#### Side effects

None but the block's. (OODOS 2.18) A block that another of the caller's threads is reading or writing at the time
(in any group `$15` call that reads or writes the caller's memory, [`VID_WRITE`](#os-1010), [`VID_READ`](#os-1011)
and [`SND_LOAD`](#os-1103) from memory) is freed when that call ends, not at once: until then no program is given
its pages, and the caller's own calls take it as freed.

#### C

`unsigned mem_free(void *addr)`: 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0202"></a>
### $0202 MEM_INFO: the memory free, and what the caller holds

#### Entry

X `$0202`. A/Y a pointer to a block whose first word, `MIB_LEN`, is its room in bytes: 2 or more.

#### Exit

Carry clear, A 0. The block filled, as far as its room goes (`MIB_SIZE`, 18 bytes, in this build), and `MIB_LEN` set
to the bytes filled. Every figure is in pages of 256 bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `MIB_LEN` | in: the block's room; out: the bytes filled |
| 2 | 2 | `MIB_TOTAL` | the CPU's RAM, banks 0 and 1 among it |
| 4 | 2 | `MIB_FREE` | the pages free, in runs of any length (what [`OS_STATUS`](#os-0004)'s `STB_FREE` says in bytes) |
| 6 | 2 | `MIB_LARGEST` | the longest free run: the most a block with `MAF_CROSS` can have now |
| 8 | 2 | `MIB_LARGEST1` | the longest free run within one bank: the most a block without it can have now (256: a whole bank is free) |
| 10 | 2 | `MIB_HELD` | the pages the caller holds: its segments and its blocks |
| 12 | 2 | `MIB_BLOCKS` | its blocks, from `MEM_ALLOC` |
| 14 | 2 | `MIB_BPAGES` | their pages |
| 16 | 2 | `MIB_POOL` | bank 0's pages it holds: its direct page and its stack (before OODOS 2.3 its command line too) |

A later OODOS may add to the end of the block, never otherwise. The figures are a moment's: another program's
allocation, or a child's end, changes them.

#### Errors

`E_BADARG`: `MIB_LEN` less than 2. Nothing is written.

#### Side effects

None.

#### C

`unsigned mem_info(struct mem_info *b)`: 0, or the error; `b->len` set to the room (`sizeof *b`) first.

#### Since

OODOS 2.0

#### Status

**built**

## Group $03: files

Volumes and the files on them: OOFS, and CP/M images by user area, through `OOFS.BIN`, which the kernel loads from
the card at boot. Interface version 2; 0, and every call `E_NOFUNC`, if the card had no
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
short); `E_BADNAME` (no path, a path over 63 characters, or the name isn't a volume name: 1-31 characters from `!` to `~`, neither `:` nor `/`;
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

OODOS 2.0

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

OODOS 2.0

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
| 16 | 4 | `VIB_BLKSIZE` | a block's bytes |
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

OODOS 2.0

#### Status

**built**

<a id="os-0303"></a>
### $0303 FS_SYNC: every volume's changes on the card

#### Entry

X `$0303`.

#### Exit

Carry clear. A and X not kept.

#### Errors

The first volume's failure: `E_IO`, `E_NOMEDIA`, `E_CHANGED`. From OODOS 2.3, the error of console output redirected to
a file that couldn't be written (`E_NOSPACE`, say), if the caller uses that file's handle.

#### Side effects

Every read-write volume's changes in the sector cache, then a barrier on its unit: on the card when the call
returns. A program's end does the same for it. From OODOS 2.3, console output waiting in buffers for files
([chapter 2](02-programs.md#standard-streams)) is written first, every program's.

#### C

`unsigned fs_sync(void)`.

#### Since

OODOS 2.0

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

OODOS 2.0

#### Status

**built**

<a id="os-0305"></a>
### $0305 FS_CLOSE: close a handle

#### Entry

X `$0305`. A the handle.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND` (not an open handle of this program's). From OODOS 2.3, a handle that has been an output or errors
[stream](02-programs.md#standard-streams) and is closed for the last time here: the error, `E_NOSPACE` say, if what was
printed to it didn't all reach the file. It is closed all the same.

#### Side effects

From OODOS 2.3, a stream of the caller's that was the handle is the console again, and another program that uses the
handle ([a child that inherited it](05-files.md#handles)) has it still: it closes when the last is done with it. What
was printed to it and waits in its buffer is written.

None else on the volume: every write is in the cache from its call on, and on the card at the next barrier
([`FS_SYNC`](#os-0303), the program's end, or OOFS's own). A handle answering `E_CHANGED` is closed without error, unless
printed output was lost with it.

(OODOS 2.18) The handle of a sound load that returned at once ([`SND_FLOAD`](#os-1106)'s `SLF_NOWAIT`) is closed
when the load has ended: the call waits for it.

#### C

`unsigned fs_close(unsigned handle)`.

#### Since

OODOS 2.0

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
kept. The bytes come by DMA, from the card through the sector cache into the buffer; the CPU copies only a sector the
read starts or ends part way into ([chapter 5](05-files.md#how-a-read-and-a-write-move)).

#### Errors

`E_NOTFOUND` (no such handle); `E_ISDIR` (a folder's); `E_BADARG` (not opened for reading, or the buffer crosses a
bank); `E_CHANGED`. On an error `RWB_DONE` says how much was read before it.

#### Side effects

None.

#### C

`unsigned fs_read(unsigned handle, void *buf, unsigned count, unsigned *done)`: 0 or the error; `*done` either way.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0307"></a>
### $0307 FS_WRITE: write to a file

#### Entry

X `$0307`. A/Y a pointer to a `struct fs_rw` as [`FS_READ`](#os-0306)'s, `RWB_BUF` the bytes to write and the handle
opened with `FSO_WRITE`.

#### Exit

Carry clear. A the bytes written, all of them. The position moved on by as many. X not kept. The bytes go by DMA,
from the buffer into the sector cache and from there to the card; the CPU copies only a sector the write starts or
ends part way into ([chapter 5](05-files.md#how-a-read-and-a-write-move)).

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

OODOS 2.0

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

OODOS 2.0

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

OODOS 2.0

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
| 48 | 4 | `FIB_ATTRLEN` | its attribute stream's bytes |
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

OODOS 2.0

#### Status

**built**

<a id="os-030b"></a>
### $030B FS_SETINFO: change an entry's description

#### Entry

X `$030B`. A/Y a pointer to a `struct fs_info` as [`FS_INFO`](#os-030a)'s, the entry named the same way, and
`FIB_WHICH` the fields to set from the block: `FSW_FLAGS` 1, `FSW_CREATED` 2, `FSW_MODIFIED` 4, `FSW_ACCESSED` 8,
`FSW_TYPE` `$10`, `FSW_CREATOR` `$20`, `FSW_FINDER` `$40`. Of the description's fields, only those `FIB_WHICH`
names are read and set; any other is ignored, whatever it holds, and the call still succeeds: a field filled in but
not named leaves the entry's as it was.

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

OODOS 2.0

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

OODOS 2.0

#### Status

**built**

<a id="os-030d"></a>
### $030D FS_MKDIR: make a folder

#### Entry

X `$030D`. A/Y a pointer to the new folder's path, 0-ended.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_EXISTS`; `E_NOTFOUND` (a folder on the way isn't there); `E_NOTDIR`; `E_BADNAME` (a name the rules refuse, or,
from 2.16, a folder whose whole path, `NAME:/a/b`, would be longer than 511 characters, as a relative path from a deep
current folder can make it); `E_WPROT`; `E_NOSPACE`; `E_CHANGED`.

#### Side effects

None else.

#### C

`unsigned fs_mkdir(const char *path)`.

#### Since

OODOS 2.0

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

OODOS 2.0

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
into itself); `E_WPROT` (read-only, or LOCKED); `E_BADNAME` (a name the rules refuse, or, from 2.16, a folder whose
own whole path would be longer than 511 characters, as `FS_MKDIR`'s); `E_CHANGED`.

#### Side effects

A file's type is set again from its new name, as when it was made. An open handle on it keeps working: a handle
holds the entry, not its path. A rename that changes only the case of a name is allowed. The folders inside a folder
renamed or moved aren't checked: one of them may then have a whole path longer than 511 characters, reached only by
a relative path; `FS_CHDIR` refuses it, and [`PROC_CWD`](#os-0403) is `E_BADARG` in it. (Mounting a volume under a
longer name lengthens its paths the same way.)

#### C

`unsigned fs_rename(const char *from, const char *to)`.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0310"></a>
### $0310 FS_CHDIR: the current volume and folder

#### Entry

X `$0310`. A/Y a pointer to a folder's path, 0-ended.

#### Exit

Carry clear. A and X not kept.

#### Errors

`E_NOTFOUND`; `E_NOTDIR`; `E_BADNAME` (a name the rules refuse, or, from 2.16, a folder whose whole path,
`NAME:/a/b`, is longer than 511 characters: the current folder is kept); `E_CHANGED`.

#### Side effects

The program's current volume and folder are that folder's: a path with no volume starts there, and so does
`VOL:path` on the same volume ([chapter 5](05-files.md#paths)). A program starts with those of the program that ran it
([chapter 2](02-programs.md)).

#### C

`unsigned fs_chdir(const char *path)`.

#### Since

OODOS 2.0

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

OODOS 2.0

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

OODOS 2.0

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

OODOS 2.0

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

OODOS 2.0

#### Status

**built**

## Group $04: processes

Programs run from a path, in the `.816` format ([chapter 6](06-the-816-format.md)), by the loader in `OOFS.BIN`.
A program that runs another by [`PROC_RUN`](#os-0400) waits until it ends, then goes on, so programs nest. From
OODOS 2.3 a program can also **start another beside it** ([`PROC_START`](#os-0404)) and collect its end later
([`PROC_WAIT`](#os-0405)): the programs running share the CPU, each given it for a slice of ticks in turn
([chapter 2](02-programs.md#programs-side-by-side)). Each has a **process ID**, which owns everything it is given: 1
is OODOS's own, 2 the first program, and a new one the lowest ID free, up to 64. Interface version 5 (1 before OODOS
2.3: `PROC_RUN` to `PROC_CWD`; 2 before OODOS 2.4: no `PRF_PARK` or `PLF_PARKED`; 3 before OODOS 2.14: no
`PROC_PATH` or environment; 4 before OODOS 2.17: no threads); 0 without `OOFS.BIN`, when `PROC_RUN`, `PROC_START`,
`PROC_CWD`, `PROC_STDIO`, `PROC_OUTBUF` and the calls from `PROC_PATH` to `PROC_ENVLIST` return `E_NOFUNC`.

**Threads** (OODOS 2.17, [`TH_START`](#os-0413) to [`TH_WAKE`](#os-0418); [chapter 2](02-programs.md#threads) is the guide): a program can run up to 8 threads of
control, its main one counted (`TH_MAX`), side by side on either CPU. They share everything the program has: its
memory, files, devices, current folder, environment, streams and console; each has only its own registers, stack and
direct page, in bank 0. A thread is not a process: it has no process ID of its own (its calls are its program's, and
what it allocates is the program's), `PROC_LIST`, `STATUS` and `OS_STATUS` don't count it, and `PROC_KILL` and
`PROC_FG` don't know its ID. Its **thread ID** is its place in the process table, so the next program's ID may skip
it; the main thread's is the program's ID. The program ends as a whole: `OS_EXIT` from any thread, the main thread's
return from its entry, a fault in any thread, Break or a kill ends every thread first, then frees the program's
memory. A thread ends alone only by returning from its entry or by [`TH_EXIT`](#os-0414). The **foreground** is the
program's, never one thread's: while the program has the console, each of its threads is the foreground (its
`CON_OUT` doesn't park, `CON_IN` reads the keys, `PROC_FG` and `PROC_HOLD` are allowed it), and a thread's
`VID_OPEN`, or its `PROC_RUN`'s return of the console, makes the program the foreground. Break ends the program
whichever of its threads runs, in its own code or in a call. A thread spinning with interrupts off on CPU 1 doesn't
keep the program from ending: OODOS resets that CPU and starts it again, as it does for a program. Threads take
turns with what they share by locks in their own code (`os.h`'s `th_lock` and the rest, [chapter
4](04-c-wrappers.md)), which call OODOS only to sleep, by [`TH_WAIT`](#os-0417), and to wake a sleeper, by
[`TH_WAKE`](#os-0418).

**A program's environment** (OODOS 2.14) is a list of variables, each a name and a value, that it gets as a copy of its
caller's when it starts, by `PROC_RUN` or `PROC_START` alike, as it gets its current folder. A program changes only its
own ([`PROC_ENVSET`](#os-0411)); a program it starts later gets a copy of them as they are then, and nothing it changes
reaches its caller. A name is letters, digits and `_`, not starting with a digit, at most `ENV_NAME_MAX` (31)
characters, and names are compared without case: `oocc_home` and `OOCC_HOME` are one variable, which keeps the case it
was first set in. A value is at most `ENV_VALUE_MAX` (511) characters, any but 0, and may be empty. The whole
environment, each variable as `NAME=VALUE` and a 0, is at most `ENV_MAX` (4,096) bytes. The limits may rise. The
variables are kept in the program's own memory, from the system's free memory: a program whose caller has none takes
none, and they are freed at its end.

**The console belongs to one process at a time, the foreground**: it gets the keys ([`CON_IN`](#os-0101)), and Break
ends it. A program run by `PROC_RUN` from the foreground is the foreground until it ends; one started by
`PROC_START` is in the background until [`PROC_FG`](#os-0409) gives it the console. A background program's output
still goes to the console.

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
| 2 | `PW_FAULT` | `BRK` or `COP`, or (OODOS 2.3) its [stack's guard](02-programs.md#how-a-program-ends) changed: A `E_FAULT` |

A program's end is its caller's to report: OODOS says nothing on the console for a program another ran.

#### Errors

The program didn't start, and nothing it was given is still held: `E_NOFUNC` without `OOFS.BIN`; `E_BADARG` (the
block's length or flags, a command line over 255 characters); `E_FULL` (64 processes already);
`E_NOTFOUND`; `E_ISDIR` (a folder that isn't a bundle, or a bundle whose `COMMAND.816` isn't a file); `E_NOTFOUND` too for a bundle with no `COMMAND.816`; `E_BADPROG` (a header,
segment or relocation [chapter 6](06-the-816-format.md) refuses); `E_UNSUPP` (a file on a CP/M volume: OODOS runs
no CP/M program); `E_NOMEM`; the file group's errors for the path and the read (`E_BADNAME`, `E_NOTDIR`,
`E_CHANGED`, `E_IO`).

#### Side effects

The program runs, as [chapter 6](06-the-816-format.md#how-a-program-starts) says, with the caller's current volume
and folder as its own, and owns what it is given. If the caller has the console, the child has it until it ends (and
then the caller again). At its end its files are closed and everything its ID holds is freed. The caller's own state
(its stack, its direct page, its handles) is as it was. If the caller is itself ended while it waits (Break, or
[`PROC_KILL`](#os-0406)), it ends there, and the child goes on, given to the caller's nearest adopting ancestor as
[`PROC_ADOPT`](#os-040b) says.

#### C

`unsigned proc_run(const char *path, const char *args, unsigned *code, unsigned *how)`: 0, and the exit code and
how it ended (either pointer may be 0), or the error.

#### Since

OODOS 2.0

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

OODOS 2.0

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

OODOS 2.0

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
call); `E_BADARG` (the block's length, or a buffer too small or crossing a bank, or a current folder whose path is
longer than 511 characters, as a folder above it renamed longer leaves it); `E_CHANGED`.

#### Side effects

None.

#### C

`unsigned proc_cwd(char *buf, unsigned cap, unsigned *len)`: 0 and the path's length (`len` may be 0), or the
error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-0404"></a>
### $0404 PROC_START: start a program beside the caller

#### Entry

X `$0404`. A/Y a pointer to a block as [`PROC_RUN`](#os-0400)'s (`os.inc`'s `PRB_`): its length, its flags,
the program's path and its command line. The flags (`PRB_FLAGS`): `PRF_PARK` (`$0001`, interface 3), the program parks
before it takes the display or the input, until it is the foreground
([chapter 2](02-programs.md#programs-side-by-side)), as the shell's `&` does; the others reserved, 0.

#### Exit

Carry clear once the program is loaded and ready to run: **A its process ID**. The caller goes on at once; the
program runs beside it, sharing the CPU.

#### Errors

As `PROC_RUN`'s, and nothing it was given is still held: `E_NOFUNC` without `OOFS.BIN`; `E_BADARG`; `E_FULL` (64
processes already); `E_NOTFOUND`; `E_ISDIR`; `E_BADPROG`; `E_UNSUPP`; `E_NOMEM`; the file group's errors. `E_BREAK`:
the caller is being ended ([`PROC_KILLTREE`](#os-040c)), and starts nothing.

#### Side effects

The program is the caller's child, with the caller's current volume and folder, in the **background**: the console
stays with whoever had it ([`PROC_FG`](#os-0409) gives it). Its end is the caller's to collect with
[`PROC_WAIT`](#os-0405); until then its ID and its exit code are kept, and nothing else it held. If the caller ends
first, the child goes to the caller's nearest ancestor that asked for orphans ([`PROC_ADOPT`](#os-040b)), or to OODOS,
which collects it when it ends.

#### C

`unsigned proc_start(const char *path, const char *args, unsigned *id)`: 0 and the ID (`id` may be 0), or the error.
`unsigned proc_startb(struct proc_run *b, unsigned *id)`: the same by its block, `b->flags`, `b->path` and `b->args` set
first.

#### Since

OODOS 2.3; `PRF_PARK` OODOS 2.4

#### Status

**built**

<a id="os-0405"></a>
### $0405 PROC_WAIT: collect a child's end

#### Entry

X `$0405`. A/Y a pointer to a block, little-endian (`os.inc`'s `PWB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `PWB_LEN` | the block's length: 10 or more; `PWB_SIZE` is 12 |
| 2 | 2 | `PWB_FLAGS` | `PWF_NOHANG` (`$0001`): don't wait. The other bits reserved, 0 |
| 4 | 2 | `PWB_ID` | in: the child's process ID, or 0 for any child; out: the child collected |
| 6 | 2 | `PWB_EXIT` | out: its exit code |
| 8 | 2 | `PWB_HOW` | out: how it ended, a `PW_` value as `PROC_RUN`'s X |
| 10 | 2 | `PWB_OUT` | out, if the length is 12 or more: 0; or the error, `E_NOSPACE` say, if what was printed to a file redirected to didn't all reach it, and the child was the last to use that file's handle |

#### Exit

Carry clear once a child of the caller's (the one `PWB_ID` names, or any) has ended: **A its ID**, and the block's
`PWB_ID`, `PWB_EXIT`, `PWB_HOW` and `PWB_OUT` filled. Until one has, the caller waits, using no CPU.

#### Errors

`E_NOTFOUND`: no such child (the ID isn't a child of the caller's, or for 0, the caller has none), or it was collected
already. `E_BUSY`: with `PWF_NOHANG`, the child (or every child) is still running. `E_BADARG`: the block's length, or
a flag bit not listed. Break or [`PROC_KILL`](#os-0406) while it waits ends the caller.

(OODOS 2.17) A child is the program's, so any of its threads may collect it, except a child that a thread's
[`PROC_RUN`](#os-0400) is waiting for: that one is the runner's alone, and to the others it is no such child
(`E_NOTFOUND` by its ID, and not counted for 0).

#### Side effects

The child's ID is free again.

#### C

`unsigned proc_wait(unsigned id, unsigned flags, unsigned *got, unsigned *code, unsigned *how)`: 0 and the ID
collected, its exit code and how it ended (each pointer may be 0), or the error. `unsigned proc_waitb(struct proc_wait
*b)`: the same by the block, `b->flags` and `b->id` set first, for `b->out`.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-0406"></a>
### $0406 PROC_KILL: end a process

#### Entry

X `$0406`. A a process ID.

#### Exit

Carry clear, A 0. The process ends as Break would end it, at the next point where it can safely stop (its own code,
a call's wait or a call's return): its exit code `E_BREAK`, how it ended `PW_BREAK`. The caller doesn't wait for it.

#### Errors

`E_BADARG`: ID 1 (OODOS's own), or the caller's own ([`OS_EXIT`](#os-0001) is that). `E_NOTFOUND`: no such process
running (an ID not taken, or one that has ended).

#### Side effects

As at any end: its files closed, everything its ID holds freed, the console given back if it had it, its children
given to its nearest adopting ancestor. Any process may end any other but OODOS's.

#### C

`unsigned proc_kill(unsigned id)`: 0 or the error.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-0407"></a>
### $0407 PROC_LIST: the processes

#### Entry

X `$0407`. A/Y a pointer to a block, little-endian (`os.inc`'s `PLB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `PLB_LEN` | in: the block's room in bytes, `PLB_ENTRY` (4) or more; out: the bytes filled |
| 2 | 2 | `PLB_COUNT` | out: the entries filled |
| 4 | `PLE_SIZE` each | `PLB_ENTRY` | the entries, one for each process, in ID order, as many as fit |

Each entry (`PLE_`, 24 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 1 | `PLE_ID` | the process ID |
| 1 | 1 | `PLE_PARENT` | its parent's (0 for OODOS's own) |
| 2 | 1 | `PLE_STATE` | `PLS_READY` (1) waiting for the CPU; `PLS_RUNNING` (2) on it; `PLS_WAITING` (3) waiting for something (a key, a time, a child); `PLS_ENDED` (4) ended, its end not yet collected |
| 3 | 1 | `PLE_FLAGS` | `PLF_FG` (`$01`) it has the console; `PLF_HOLD` (`$02`) it is in a hold ([`PROC_HOLD`](#os-040a)); `PLF_KERNEL` (`$04`) OODOS's own; `PLF_ADOPT` (`$08`) it takes orphans; `PLF_PARKED` (`$10`, interface 3) it waits until it is the foreground. The others reserved, 0 |
| 4 | 16 | `PLE_NAME` | its name, 0-padded |
| 20 | 4 | `PLE_TICKS` | the ticks it has run |

#### Exit

Carry clear. **A the processes there are** (more than `PLB_COUNT` if the room ran out); `PLB_LEN` and `PLB_COUNT`
filled.

#### Errors

`E_BADARG`: `PLB_LEN` under 4.

#### Side effects

None. The list is a moment's: processes may start and end as soon as it is made.

#### C

`unsigned proc_list(struct proc_list *b, unsigned *n)`: `b->len` set to its room first; 0 and the processes there
are (`n` may be 0), or the error.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-0408"></a>
### $0408 PROC_YIELD: give up the rest of the slice

#### Entry

X `$0408`.

#### Exit

Carry clear, A 0, once the caller has the CPU again: at once if no other process is ready to run.

#### Errors

None.

#### Side effects

Every process ready to run before the caller runs first. A program that polls (for a key, a time, a device) yields
between looks, so the others have the CPU meanwhile.

#### C

`unsigned proc_yield(void)`: 0.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-0409"></a>
### $0409 PROC_FG: give the console to a process

#### Entry

X `$0409`. A a process ID.

#### Exit

Carry clear. A the ID that had the console: the caller's. The process named is the foreground: it gets the keys, and
Break ends it. A background program waiting in [`CON_IN`](#os-0101) goes on, and (OODOS 2.4) one
[parked](02-programs.md#programs-side-by-side). A process started with `PRF_PARK` that is waiting in `PROC_RUN` passes
the console on to the program it runs.

#### Errors

`E_BUSY`: the caller isn't the foreground (only the foreground gives the console), or (OODOS 2.13) the process named
is on another terminal than the caller's. `E_NOTFOUND`: no such process
running. `E_BADARG`: ID 1 (OODOS's own).

#### Side effects

When the foreground ends, the console goes back to its parent (or, if that is OODOS, to the shell). (OODOS 2.17) Any
thread of the foreground program may give the console, and the console given is the program's (a thread ID is
`E_NOTFOUND`).

#### C

`unsigned proc_fg(unsigned id, unsigned *had)`: 0 and the ID that had it (`had` may be 0), or the error.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-040a"></a>
### $040A PROC_HOLD: keep the CPU for a while

#### Entry

X `$040A`. A milliseconds, 0 to end a hold.

#### Exit

Carry clear. **A the milliseconds granted**: A, or `PROC_HOLD_MAX` (50 in OODOS 2.3) if A was more; 0 if A was 0.

#### Errors

`E_BUSY`: the caller isn't the foreground and holds neither the display ([`VID_OPEN`](#os-1001)) nor the sound card
([`SND_OPEN`](#os-1101)). A 0 is never refused.

#### Side effects

For the time granted, OODOS doesn't give the caller's CPU to another process. Interrupts are served as always (keys,
the clock, the cards), and Break still ends the caller. The hold ends at the first tick at or after its time (OODOS
ticks every 10 ms), when the caller waits (any call that waits: a key, a sleep, a file read from the card, a vertical
blank, a child) or yields, or by `PROC_HOLD` 0. A hold asked for during another, or after it, begins only after every
other program ready to run has had its turn; but one asked for after it begins at once if the caller has spent at
least as long waiting since as the last hold lasted. So a program that holds 5 ms of each frame and waits for the
next vertical blank gets each hold at once. (Both times are reckoned to the millisecond, the hold's up and each
wait's down; the last 10 ms of a [`TM_SLEEP`](#os-1304), when OODOS watches the clock, aren't counted as waiting.) A hold never means that nothing else runs: on a machine with two CPUs
the other runs other programs meanwhile. It is for a stretch timed to the cycle (a raster effect by timer 1, a sample
fed by hand); a program that turns interrupts off stops the clock and the keys, and a hold is the better way.

#### C

`unsigned proc_hold(unsigned ms, unsigned *granted)`: 0 and the milliseconds granted (`granted` may be 0), or the
error.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-040b"></a>
### $040B PROC_ADOPT: take the orphans below the caller

#### Entry

X `$040B`. A 1: the caller takes the orphans of its descendants; A 0: it stops.

#### Exit

Carry clear. A the setting it had, 0 or 1.

#### Errors

`E_BADARG`: A over 1.

#### Side effects

When a process ends while children of its are still running (or ended and not collected), each goes to its nearest
living ancestor that has asked, which can collect it with [`PROC_WAIT`](#os-0405); with none, to OODOS, which
collects it when it ends.

#### C

`unsigned proc_adopt(unsigned on, unsigned *was)`: 0 and the setting it had (`was` may be 0), or the error.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-040c"></a>
### $040C PROC_KILLTREE: end a process and all below it

#### Entry

X `$040C`. A a process ID; or 0, for the caller's descendants (not the caller).

#### Exit

Carry clear. A how many processes were marked to end. Each ends as [`PROC_KILL`](#os-0406) ends one, at its next
safe point. They are all marked at once, and a marked process starts nothing more, so none escapes by starting a
child meanwhile.

#### Errors

`E_BADARG`: ID 1 (OODOS's own), or a tree the caller is in (0 ends all below it). `E_NOTFOUND`: no such process
running.

#### Side effects

As `PROC_KILL`'s, for each.

#### C

`unsigned proc_killtree(unsigned id, unsigned *n)`: 0 and how many (`n` may be 0), or the error.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-040d"></a>
### $040D PROC_STDIO: the caller's standard streams

#### Entry

X `$040D`. A/Y a pointer to a block:

| Offset | Name | Size | What |
|---|---|---|---|
| 0 | `SIB_LEN` | 2 | its length, 10 |
| 2 | `SIB_FLAGS` | 2 | the streams to set: `SIF_IN` (`$0001`), `SIF_OUT` (`$0002`), `SIF_ERR` (`$0004`); 0 to set none; the others reserved, 0 |
| 4 | `SIB_IN` | 2 | the input stream: an open handle of the caller's, or `PROC_CONSOLE` (`$FFFF`), the console |
| 6 | `SIB_OUT` | 2 | the output stream, likewise |
| 8 | `SIB_ERR` | 2 | the errors stream, likewise |

A field whose flag isn't set isn't read.

#### Exit

Carry clear, A 0. `SIB_IN`, `SIB_OUT` and `SIB_ERR` are all three streams **as they were before the call**, so the
same block, passed again, puts them back.

#### Errors

`E_BADARG`: a wrong length, a reserved flag, a handle not open for reading (the input) or writing (the others), or a
block that crosses a bank. `E_NOTFOUND`: not an open handle of the caller's. `E_ISDIR`: a folder's. `E_NOFUNC`:
without `OOFS.BIN`. On an error no stream is set.

#### Side effects

The console calls ([group $01](#group-01-the-console)) follow the streams set, and so do those of the programs the
caller runs or starts from then on ([chapter 2](02-programs.md#standard-streams)). The handle stays the caller's to
close; closing it makes the stream the console again. A handle set as the output or errors gets its buffer
([`PROC_OUTBUF`](#os-040e)); one a stream leaves has what waits in its buffer written.

#### C

`unsigned proc_stdio(struct proc_stdio *b)`: 0, or the error; `b->len` is set for it, `b->flags` first.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-040e"></a>
### $040E PROC_OUTBUF: the size of a redirected output's buffer

#### Entry

X `$040E`. A the size in bytes: 512 to 16,384 (`PROC_OUTBUF_MIN`, `PROC_OUTBUF_MAX`); 0 for no buffer; or `$FFFF`, to ask
and change nothing.

#### Exit

Carry clear. A the size as it was before the call.

#### Errors

`E_BADARG`: a size out of range. `E_NOFUNC`: without `OOFS.BIN`.

#### Side effects

The size is the whole system's, 4,096 at the boot. It is what a handle's buffer is made with when the handle first
becomes an output or errors [stream](02-programs.md#standard-streams); a buffer already made stays as it is. Each buffer
is rounded up to whole blocks of its file's volume, and a full one's write ends where a block of the file does; on a
volume whose blocks are over 16 KB, sectors of 512 bytes are used instead. The buffers are the system's memory: when
there isn't enough, a handle gets a smaller one, or none. With no buffer each call prints straight to the file, which is
slow.

#### C

`unsigned proc_outbuf(unsigned size, unsigned *was)`: 0 and the size as it was (`was` may be 0), or the error.

#### Since

OODOS 2.3

#### Status

**built**

<a id="os-040f"></a>
### $040F PROC_PATH: a program's file, as a full path

#### Entry

X `$040F`. A/Y a pointer to a block (`os.inc`'s `PPB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `PPB_LEN` | the block's length: `PPB_SIZE` (10) or more |
| 2 | 2 | `PPB_CAP` | the buffer's room, its 0 included |
| 4 | 4 | `PPB_BUF` | the buffer, within one bank |
| 8 | 2 | `PPB_ID` | the process: 0 for the caller |

#### Exit

Carry clear. The buffer holds the file the process was loaded from as a full path, `NAME:/a/b/PROG.816`, 0-ended; A
its length, the 0 not counted. However the program was named when it was run (a bare name the shell found, a relative
path, a path from another folder), the path is the same: the volume's and the folders' names as they are on the volume.
A bundle's is its `COMMAND.816`'s (`SYSTEM:/Applications/EDIT.APP/COMMAND.816`), so a program's own files are
always in its path's folder. If the file has been moved since, the path is where it is now. 512 bytes of buffer always
hold it.

#### Errors

`E_NOFUNC` without `OOFS.BIN`; `E_NOTFOUND`: no such process (an ID not taken), OODOS's own (1, which has no file),
or the file deleted, or its volume unmounted, since the program was loaded (another volume mounted in its place
doesn't count as the same); `E_BADARG` (the block's length, or a buffer too small or crossing a bank); `E_CHANGED`.

#### Side effects

None.

#### C

`unsigned proc_path(unsigned id, char *buf, unsigned cap, unsigned *len)`: 0 and the path's length (`len` may be 0),
or the error.

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-0410"></a>
### $0410 PROC_ENVGET: a variable of the program's environment

#### Entry

X `$0410`. A/Y a pointer to a block (`os.inc`'s `EVB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `EVB_LEN` | the block's length: `EVB_SIZE` (12) or more |
| 2 | 2 | `EVB_CAP` | the buffer's room, its 0 included |
| 4 | 4 | `EVB_NAME` | the variable's name, 0-ended, in any case |
| 8 | 4 | `EVB_BUF` | the buffer, within one bank |

#### Exit

Carry clear. The buffer holds the variable's value, 0-ended; A its length, the 0 not counted. 512 bytes of buffer
always hold it.

#### Errors

`E_NOFUNC` without `OOFS.BIN`; `E_NOTFOUND`: the variable isn't set; `E_BADARG`: the block's length, a name that isn't
one (empty, too long, or a character other than letters, digits and `_`, or a digit first), or a buffer too small or
crossing a bank.

#### Side effects

None.

#### C

`unsigned proc_envget(const char *name, char *buf, unsigned cap, unsigned *len)`: 0 and the value's length (`len` may
be 0), or the error.

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-0411"></a>
### $0411 PROC_ENVSET: set a variable of the program's environment, or remove it

#### Entry

X `$0411`. A/Y a pointer to a block (`os.inc`'s `EVB_`), as [`PROC_ENVGET`](#os-0410)'s:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `EVB_LEN` | the block's length: `EVB_SIZE` (12) or more |
| 2 | 2 | `EVB_CAP` | not used: 0 |
| 4 | 4 | `EVB_NAME` | the variable's name, 0-ended |
| 8 | 4 | `EVB_BUF` | its value, 0-ended (it may be empty); or 0, to remove the variable |

#### Exit

Carry clear, A 0. The caller's variable is set, or removed. A variable set again keeps its place in the list and the
case its name was first set in. Removing one that isn't set is not an error.

#### Errors

`E_NOFUNC` without `OOFS.BIN`; `E_BADARG`: the block's length, a name that isn't one, or a value over
`ENV_VALUE_MAX` (511) characters or crossing a bank; `E_FULL`: the environment would pass `ENV_MAX` (4,096 bytes, each
variable counted as `NAME=VALUE` and a 0); `E_NOMEM`: no memory for it. On an error the environment is as it was.

#### Side effects

Only the caller's environment changes: the programs it starts from then on get a copy of it, and its caller's is as it
was. The variables take memory from the system's free memory, a page of 256 bytes at a time, given back as they
shrink and at the program's end.

#### C

`unsigned proc_envset(const char *name, const char *value)`: 0, or the error; `value` 0 removes the variable.

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-0412"></a>
### $0412 PROC_ENVLIST: the program's whole environment

#### Entry

X `$0412`. A/Y a pointer to a block, as [`PROC_CWD`](#os-0403)'s (`os.inc`'s `CWB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `CWB_LEN` | the block's length: `CWB_SIZE` (8) or more |
| 2 | 2 | `CWB_CAP` | the buffer's room, the final 0 included |
| 4 | 4 | `CWB_BUF` | the buffer, within one bank |

#### Exit

Carry clear. The buffer holds each variable as `NAME=VALUE` and a 0, in the order they were first set, then a final 0
(so with none, a 0 alone); A their length, the final 0 not counted. `ENV_MAX` + 1 bytes of buffer always hold it.

#### Errors

`E_NOFUNC` without `OOFS.BIN`; `E_BADARG`: the block's length, or a buffer too small or crossing a bank.

#### Side effects

None.

#### C

`unsigned proc_envlist(char *buf, unsigned cap, unsigned *len)`: 0 and the length (`len` may be 0), or the error.

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-0413"></a>
### $0413 TH_START: start a thread in the program

#### Entry

X `$0413`. A/Y a pointer to a block (`os.inc`'s `THB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `THB_LEN` | the block's length: `THB_SIZE` (16) or more |
| 2 | 2 | `THB_FLAGS` | `THF_DETACH` (`$0001`): nobody joins it, and it is freed after its end. The other bits reserved, 0 |
| 4 | 4 | `THB_ENTRY` | where it starts, 24 bits, in the program's code (bank 2 or above) |
| 8 | 4 | `THB_ARG` | its argument: A the low word and X the high at its entry |
| 12 | 2 | `THB_STACK` | its stack's bytes: 0 for 1,024; 256 to 16,384, rounded up to pages |
| 14 | 2 | `THB_DP` | its direct page's bytes: 0 for 256; 64 to 256 (a page either way) |

#### Exit

Carry clear, A the thread's ID. It runs beside the caller from now, on either CPU. At its entry A and X are its
argument, D its own direct page (cleared), S its stack's top with a return address on it, the data bank the
program's, interrupts on, and A, X and Y 16 bits. An `RTL` from its entry ends it as [`TH_EXIT`](#os-0414) does, A its
exit code.

#### Errors

`E_BADARG`: the block's length, a flag bit not listed, a size out of range, an entry in bank 0 or 1; `E_FULL`: the program has 8 threads (the main one and ended ones not yet joined counted; (OODOS 2.18) a [`SND_FLOAD`](#os-1106) load begun with `SLF_NOWAIT` counts as one while it moves), or the process
table is full (its last place is kept for COM1's shell); `E_NOMEM`: bank 0's pool can't give its stacks; `E_BREAK`:
the program is being ended. The thread calls never return `E_NOFUNC`: without `OOFS.BIN` no program is loaded to make
them, and `OS_VERSION` gives group `$04`'s version as 0.

#### Side effects

Its stack and direct page are the program's, and its kernel stack the kernel's, in bank 0's pool, given back when it
is joined (or, detached, at its end). Its thread ID takes a place in the process table. A detached thread's ended
records are collected at the program's next `TH_START`, `TH_JOIN` or `TH_SELF`, or at its end.

#### C

`unsigned th_start(unsigned (*fn)(void *), void *arg, unsigned stack, unsigned *id)`: 0 and the thread's ID (`id` may
be 0), `stack` 0 for 1 KB. `unsigned th_startb(struct th_start *b, unsigned *id)`: the same by its block, the flags,
entry, argument and sizes set first.

#### Since

OODOS 2.17

#### Status

**built**

<a id="os-0414"></a>
### $0414 TH_EXIT: end the calling thread

#### Entry

X `$0414`. A the thread's exit code.

#### Exit

None: the thread ends, and its code is kept for [`TH_JOIN`](#os-0415). From the main thread, carry set and
`E_BADARG`: [`OS_EXIT`](#os-0001) ends the program, from any thread.

#### Errors

`E_BADARG`: called from the main thread.

#### Side effects

The thread's stack and direct page stay until it is joined, unless it is detached, when they are freed now.

#### C

`void th_exit(unsigned code)`: never back from a thread; from the main thread it returns.

#### Since

OODOS 2.17

#### Status

**built**

<a id="os-0415"></a>
### $0415 TH_JOIN: wait for a thread's end and collect it

#### Entry

X `$0415`. A a thread ID of the caller's program, or 0. Y the flags: `TJF_NOHANG` (`$0001`), don't wait;
`TJF_DETACH` (`$0002`), don't wait or collect but mark it detached. The other bits reserved, 0.

#### Exit

Carry clear. With an ID: once the thread has ended, it is collected (its stacks, direct page and place given back),
A its exit code and X how it ended (`PW_EXIT`; `PW_BREAK` when its program's end ended it). With `TJF_DETACH`, A 0:
the thread is freed after its end, or now if it has ended. With 0, from the main thread only: once no other thread
of the program is alive, A 0; only detached threads are collected, so a thread that can be joined stays for a join
by its ID. The caller sleeps until then.

#### Errors

`E_NOTFOUND`: not a thread of the program, detached, or collected already;
`E_BADARG`: the caller's own ID or the main thread's, 0 from a thread other than the main one, or a flag bit not
listed; `E_BUSY`: with `TJF_NOHANG`, it hasn't ended. The program's end meanwhile ends the caller.

Two threads that join one ID: the first collects the thread. If a `TH_START` of the program then takes the same place,
the second joiner, whose wait looks the ID up again each time it is woken, waits for and collects that new thread. As
in C11, join each thread once.

#### Side effects

The thread's ticks are added to its program's (`PROC_LIST`'s `PLE_TICKS` never goes down).

#### C

`unsigned th_join(unsigned id, unsigned flags, unsigned *code)`: 0 and its exit code, or the error.

#### Since

OODOS 2.17

#### Status

**built**

<a id="os-0416"></a>
### $0416 TH_SELF: the caller's thread

#### Entry

X `$0416`.

#### Exit

Carry clear. A the caller's thread ID (the main thread's is the program's ID), X the program's threads, the main one
counted ((OODOS 2.18) and a [`SND_FLOAD`](#os-1106) load begun with `SLF_NOWAIT`, while it moves). Detached threads that have ended are collected first.

#### Errors

None.

#### Side effects

None but the collection.

#### C

`unsigned th_self(unsigned *id, unsigned *count)`: 0, the caller's ID and the program's threads.

#### Since

OODOS 2.17

#### Status

**built**

<a id="os-0417"></a>
### $0417 TH_WAIT: wait while a value is unchanged

#### Entry

X `$0417`. A/Y a pointer to a block (`os.inc`'s `TWB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `TWB_LEN` | the block's length: `TWB_SIZE` (12) or more |
| 2 | 2 | `TWB_FLAGS` | `TWF_BYTE` (`$0001`): compare the byte at the address, not the word. The other bits reserved, 0 |
| 4 | 4 | `TWB_ADDR` | the address, 24 bits (+7 0): the program's memory in bank 2 or above, or its own pages of bank 0's pool (a local on one of its threads' stacks) |
| 8 | 2 | `TWB_VALUE` | the value it waits while it stays (its low byte, with `TWF_BYTE`) |
| 10 | 2 | `TWB_MS` | the most milliseconds to wait; 0 for no limit |

#### Exit

Carry clear, A how the wait ended (`os.inc`'s `TWH_`):

- `TWH_WOKEN` (0): a [`TH_WAKE`](#os-0418) on the address woke it;
- `TWH_CHANGED` (1): the value differed when OODOS looked, so it didn't sleep;
- `TWH_TIME` (2): the milliseconds passed.

OODOS looks at the value and puts the caller to sleep in one step, so a `TH_WAKE` that comes after the caller's own
look, and before its call, is never lost: the call sees the change and comes back `TWH_CHANGED`. The call comes back
once, after one wake; a woken caller looks again at what it waits for, since another thread may have come first.

#### Errors

`E_BADARG`: the block's length, a flag bit not listed, or an address that isn't the program's (a word must be the
program's in both its bytes). Break, a kill or the program's end meanwhile ends the caller, as it ends the program.

#### Side effects

None: the value isn't read again or changed.

#### C

`unsigned th_wait(volatile void *addr, unsigned value, unsigned flags, unsigned ms, unsigned *how)`: 0 and how it ended
(`how` may be 0), or the error.

#### Since

OODOS 2.17

#### Status

**built**

<a id="os-0418"></a>
### $0418 TH_WAKE: wake the threads waiting on an address

#### Entry

X `$0418`. A the address's low 16 bits; Y's low byte its bank, and Y's high byte the most threads to wake (0 for all).

#### Exit

Carry clear, A the threads woken: those of the caller's program asleep in [`TH_WAIT`](#os-0417) on that address, the
longest asleep first, up to the count. 0 if none waited. A thread of another program is never woken: an address
means nothing across programs.

#### Errors

`E_BADARG`: an address that isn't the program's, as for `TH_WAIT`.

#### Side effects

None but the wakes: the value isn't read or changed.

#### C

`unsigned th_wake(volatile void *addr, unsigned count, unsigned *n)`: 0 and the threads woken (`n` may be 0), or the
error; `count` 0 for all.

#### Since

OODOS 2.17

#### Status

**built**

## Group $05: fonts

The font manager (OODOS 2.9; [chapter 10](10-fonts.md) is the guide). Fonts are installed in
`SYSTEM:/System/Fonts`, a folder for each family and a PSF2 file for each cell size, `<W>x<H>.PSF`. The first open
of a font loads it into the video card's memory; it stays there when it is closed, unused, so the next open of it,
by any program, is a look in a table, not a trip to the card. A font is named by its **number**, `$0200`-`$027F`
(`FNT_FIRST` up), the card's handle for it: [`VID_LAYER`](#os-1009)'s TILE and [`VID_DRAW`](#os-100c)'s DRAWTEXT take
it while the caller has it open. `$0200`, `FNT_BUILTIN`, is the console's font that `BOOT.BIN` carries (OO Term 8x16),
always there. A program's opens are its own, closed at its end, however it ends; a second open of a font it has open
gives the same number and needs one close. None of these calls needs the display held. Interface version 1;
`OS_VERSION`'s version for the group is 0 before OODOS 2.9, when every call here is `E_NOFUNC`. With no video card
the group is there all the same: [`FNT_INFO`](#os-0500) says no fonts held, and the calls that need the card return
`E_NODEV`.

The cell a font has, 1-8 pixels wide and 1-16 high, is what a text layer can show; a font taller than 16 or wider than
8 is `E_UNSUPP`. A font shorter than 16 rows is kept with its rows from the top and the rest 0, so a text layer,
whose rows are always 16 lines, shows it with a gap below.

<a id="os-0500"></a>
### $0500 FNT_INFO: the font manager's state

#### Entry

X `$0500`. A/Y a pointer to a block, `FNI_LEN` its room (2 at least, `FNI_SIZE` 20 for all of it); OODOS fills as much
as fits:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `FNI_LEN` | in, the room; out, the bytes filled |
| 2 | 2 | `FNI_IFACE` | the group's interface version, `OS_IFACE_FNT` (1) |
| 4 | 2 | `FNI_HELD` | fonts on the card, the built-in among them; 0 with no video card |
| 6 | 2 | `FNI_INUSE` | those open by a program, or the console's |
| 8 | 2 | `FNI_CONSOLE` | the console's font's number |
| 10 | 4 | `FNI_BUDGET` | the cache's budget, in bytes: what unused fonts may hold ([`FNT_CACHE`](#os-0506)) |
| 14 | 4 | `FNI_BYTES` | card memory the fonts on the card hold, in bytes (4,096 each) |
| 18 | 2 | `FNI_MAX` | `FNT_MAX`, the fonts the card holds at once (128) |

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG`: a room under 2.

#### Side effects

None.

#### C

`unsigned fnt_info(struct fnt_info *b)`: 0 or the error; `b->len` set first.

#### Since

OODOS 2.9

#### Status

**built**

<a id="os-0501"></a>
### $0501 FNT_OPEN: open a font by family and size, or by path

#### Entry

X `$0501`. A/Y a pointer to a block, `FOB_SIZE` (14) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `FOB_LEN` | 14 |
| 2 | 4 | `FOB_NAME` | a pointer to the 0-ended family (`Gohufont`, in either case), or a path to a PSF2 file (a name holding `:` or `/`); 55 characters at most (`FNT_NAME_MAX`) |
| 6 | 1 | `FOB_WIDTH` | the cell's width, 1-8; 0 means 8 for a family, the file's for a path |
| 7 | 1 | `FOB_HEIGHT` | its height, 1-16; 0 means 16 for a family, the file's for a path |
| 8 | 2 | `FOB_FONT` | out: the font's number |
| 10 | 1 | `FOB_FWIDTH` | out: its width |
| 11 | 1 | `FOB_FHEIGHT` | out: its height |
| 12 | 2 | `FOB_FLAGS` | out: `FNF_LOADED` (1) if this call read it from its file; 0 if it was on the card |

A family's font is the file `SYSTEM:/System/Fonts/<family>/<W>x<H>.PSF`.

#### Exit

Carry clear. A the font's number, and the block's out fields filled. The caller has it open until
[`FNT_CLOSE`](#os-0502) or its end.

#### Errors

`E_BADARG` (the block's length, an empty name); `E_BADNAME` (a name over 55 characters); `E_NODEV` (no video card);
`E_NOTFOUND` (a family or size not installed, a path with no file); `E_BADFONT` (not a PSF2 font OODOS loads: its
magic, version, header or glyph size wrong, fewer than 256 glyphs, the cell not the one asked, the file ending
before its glyphs); `E_UNSUPP` (a cell wider than 8 or taller than 16); `E_FULL` (128 fonts on the card all in use,
or 256 opens at once); `E_NOMEM` (no room on the card even with every unused font given up); the file group's
errors reading the file (`E_IO`, `E_NOTDIR`).

#### Side effects

A font not on the card is loaded: its file read (some 40 ms) and 4,096 bytes of card memory taken. To make room, the
unused font opened least recently may be given up first. A font is found on the card by its name, in either case,
and cell: a path's by its whole text, so a family and a path to the same file are two fonts.

#### C

`unsigned fnt_open(const char *name, unsigned w, unsigned h, unsigned *font)`: 0 and the number (`font` may be 0),
or the error. `unsigned fnt_openb(struct fnt_open *b)`, the same by its block, for its out fields: `b->name`, `width`
and `height` set first; the wrapper sets `b->len`.

#### Since

OODOS 2.9

#### Status

**built**

<a id="os-0502"></a>
### $0502 FNT_CLOSE: close a font

#### Entry

X `$0502`. A a font's number the caller has open.

#### Exit

Carry clear, A 0.

#### Errors

`E_NOTFOUND`: not a font the caller has open (or closed already).

#### Side effects

The font stays on the card. If no program has it open and it isn't the console's, it is unused: kept for the next
open while the cache's budget allows ([`FNT_CACHE`](#os-0506)); past it, the unused fonts opened least recently are
given up.

#### C

`unsigned fnt_close(unsigned font)`: 0 or the error.

#### Since

OODOS 2.9

#### Status

**built**

<a id="os-0503"></a>
### $0503 FNT_HELD: a font on the card

#### Entry

X `$0503`. A/Y a pointer to a block, `FHB_LEN` its room (6 at least, `FHB_SIZE` 42 for all of it); OODOS fills as
much as fits:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `FHB_LEN` | in, the room; out, the bytes filled |
| 2 | 2 | `FHB_INDEX` | in: which, from 0 |
| 4 | 2 | `FHB_FONT` | out: its number |
| 6 | 1 | `FHB_WIDTH` | out: its width |
| 7 | 1 | `FHB_HEIGHT` | out: its height |
| 8 | 1 | `FHB_USERS` | out: the programs that have it open |
| 9 | 1 | `FHB_FLAGS` | out: `FHF_BUILTIN` (1) the built-in font; `FHF_CONSOLE` (2) the console's; `FHF_PATH` (4) opened by a path |
| 10 | 32 | `FHB_NAME` | out: its family or path as first opened, 0-ended, cut to 31 characters |

#### Exit

Carry clear, A 0. The fonts come in number order; the index counts only those on the card.

#### Errors

`E_BADARG`: a room under 6. `E_NOTFOUND`: past the last (with no video card, at once).

#### Side effects

None.

#### C

`unsigned fnt_held(struct fnt_held *b)`: 0 or the error; `b->len` and `b->index` set first.

#### Since

OODOS 2.9

#### Status

**built**

<a id="os-0504"></a>
### $0504 FNT_CONSOLE: the console's font

#### Entry

X `$0504`. A a font's number the caller has open, 8 pixels wide; or `$FFFF`, only to ask.

#### Exit

Carry clear. A the console's font as it was before the call. (OODOS 2.12) If the console's font isn't 8 wide (set by
[`CON_FONT`](#os-010a)), A is `FNT_BUILTIN`: this call's answer is always a font that fits an 8 x 16 cell.

#### Errors

`E_NODEV` (no video card); `E_NOTFOUND` (not a font the caller has open); `E_BADARG` (a font not 8 wide: a narrower
one would leave gaps between the letters); (OODOS 2.12) `E_NOMEM` (the card hadn't the memory for the terminal's new
size: nothing changed).

#### Side effects

The font is the console's text layer's: shown at once if no program holds the display, otherwise when it is given
back ([`VID_CLOSE`](#os-1002), or the holder's end). The console holds a use of its own, so the font stays on the card
after the caller closes it or ends; the font it replaces loses that use, and may become unused. DRAWTEXT's font 0
is the console's font from then on. `$0200` puts the built-in back. Nothing is saved: a restart starts with the
built-in (a `FONT` line in `/System/Startup` sets it at each boot). (OODOS 2.12) The terminal's rows follow the font's
height, as with [`CON_FONT`](#os-010a): OO Term 8 x 14 gives 80 x 34. DRAWTEXT's font 0 is this call's answer.

#### C

`unsigned fnt_console(unsigned font, unsigned *was)`: 0 and the font before (`was` may be 0), or the error.

#### Since

OODOS 2.9

#### Status

**built**

<a id="os-0505"></a>
### $0505 FNT_FORGET: drop a family's unused copies

#### Entry

X `$0505`. A/Y a pointer to a 0-ended family or path, as [`FNT_OPEN`](#os-0501) takes it.

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG` (an empty name); `E_BADNAME` (over 55 characters); `E_BUSY` (a copy of it, of some size, is in use or the
console's: it stays, and the unused ones are dropped all the same).

#### Side effects

Every unused font on the card of that name, of any cell, is given up, so that the next open reads its file again: for
a font whose file was replaced. The built-in font is never dropped.

#### C

`unsigned fnt_forget(const char *name)`: 0 or the error.

#### Since

OODOS 2.9

#### Status

**built**

<a id="os-0506"></a>
### $0506 FNT_CACHE: the cache's budget

#### Entry

X `$0506`. A the budget in KB, 0-2,048 (`FNT_CACHE_TOP`); or `$FFFF`, only to ask.

#### Exit

Carry clear. A the budget as it was before the call.

#### Errors

`E_BADARG`: a budget over 2,048.

#### Side effects

The budget is what unused fonts may hold of the card's memory, 4 KB each; 512 KB (`FNT_CACHE_DEF`) at boot, so all
128 fonts the card holds may stay. It is never a refusal: fonts in use don't count. A lower budget gives up the
unused fonts opened least recently at once; 0 keeps none. The budget is the whole system's, and lasts until the
next restart.

#### C

`unsigned fnt_cache(unsigned kb, unsigned *was)`: 0 and the budget before (`was` may be 0), or the error.

#### Since

OODOS 2.9

#### Status

**built**

## Group $06: debug

The debug channel (OODOS 2.14; [chapter 2](02-programs.md#debugging-a-program) is the guide): a line a program sends
for its developer, apart from its console. OODOS sends it **at once, wherever the program runs**, on any terminal,
shown or not, while it holds the display, in the background, to one place the user chooses with the shell's
[`DEBUG`](../oodos2-users-guide/03-commands.md#sh-debug): **COM1** (the start), **COM2**, a **file**, or nowhere. Each
line has a **level**, and a filter sends only those at or above the level set (`DBG_INFO` at the start):

| Level | Name | Letter | On COM1 or COM2 |
|---|---|---|---|
| 1 | `DBG_ERROR` | E | red (`ESC [ 31 m`) |
| 2 | `DBG_WARN` | W | yellow (`ESC [ 33 m`) |
| 3 | `DBG_INFO` | I | as it is, no colour set |
| 4 | `DBG_DEBUG` | D | cyan (`ESC [ 36 m`) |
| 5 | `DBG_TRACE` | T | dim (`ESC [ 2 m`) |

**On COM1 and COM2** a line is a **marker**, `ESC _ d ; L ; pid ; name ESC \` (an application program command: L the
level's letter, pid the writer's process ID in decimal, name its name), which a terminal drops, then what a terminal
shows: the letter and a
space, the level's colour, the text, `ESC [ 0 m` (but for `I`), and CR LF. The marker lets a program that reads
COM1 (the emulator's Debug pane) take the debug lines out of the shell's. On COM1 a debug line goes between COM1's own
lines, never inside one; one that would start part way along a line COM1 is writing starts on the next. While a
full-screen program has COM1's terminal, a line goes **inside** the APC string, `ESC _ d ; L ; pid ; name ; text ESC
\` (the text everything after the fourth `;`), with its escape codes and control characters but a tab taken out, so the program's screen is untouched. **In a
file** a line is the letter, a space and the text, CR LF, with the same taken out (the program's own colour too);
each line is appended. An escape code taken out is ESC and the character after it, or all of an `ESC [` sequence to
its final character. A program's own escape codes otherwise go through as they are.

The **name** is the program's as [`PROC_LIST`](#os-0407) gives it, its extension left out (from its first `.`), at
most 8 characters: `EDIT.816` is `EDIT`, and OODOS's own lines (process 1) are `OODOS`'s. A space, a control
character, a `;` or a byte above `~` in it is sent as `_`, so it never holds a `;` or an `ESC`; it may be empty.
**The setting** goes to COM1 too, whatever the destination, as one more APC string, `ESC _ s ; dest ; L ESC \`: dest
`OFF`, `COM1`, `COM2` or `FILE`, L the level filter's letter (for `OFF`, the level kept). OODOS sends it once as it
starts, and again each time the setting is made: a [`DBG_CONFIG`](#os-0602) that sets (the shell's `DEBUG`; not one
that only asks), and a file that can't be written sending the lines to COM1. It is made from the setting when it is
sent, so the last one received is the setting now. It never comes inside a debug line; it may come part way along
one of COM1's own lines, where a terminal drops it too. A program that reads the markers takes each APC string
whole, by its first field: `d` a debug line, `s` the setting, anything else not the debug channel's. In an `s`
marker, and a `d` marker of the first form, it skips any field after those it knows.

The lines wait in a ring of 2,048 bytes for their place (COM1 at 19,200 baud sends about 1,900 bytes a second). **A
line that doesn't fit is dropped, whole, and counted;** the program never waits. Before the next line that fits,
OODOS sends a warning line of its own (process 1), `W -- N debug lines dropped`, and [`DBG_CONFIG`](#os-0602) gives
the count since the setting was last made. A file is written by OODOS's own thread, a little after the line: if a
write fails (the volume is full, write-protected, or the card was taken out), OODOS says so on the console,
`Debug file: the volume is full; debug lines go to COM1`, the lines waiting are dropped and counted, and the channel
goes to COM1 (`DCB_WHY` keeps the error). `DEBUG COM2` holds COM2, at 115,200 baud 8-N-1, until the setting
changes: meanwhile [`SIO_OPEN`](#os-1400) of COM2 is `E_BUSY`. The setting is the whole system's, and lasts until
the next restart. Interface version 1; `OS_VERSION`'s version for the group is 0 before OODOS 2.14, when every call
here is `E_NOFUNC`. The channel is `TERM.BIN`'s (OODOS 2.14): with no video card, or no `TERM.BIN` on the card, no
debug line goes anywhere, COM1 included; [`DBG_WRITE`](#os-0600) returns `DBG_FILTERED` whatever it is given,
[`DBG_LEVEL`](#os-0601) 0, and [`DBG_CONFIG`](#os-0602) `E_NODEV` for any block, one that only asks too.

<a id="os-0600"></a>
### $0600 DBG_WRITE: send a debug line

#### Entry

X `$0600`. A/Y's low byte a pointer to a 0-ended string; **Y's high byte the level**, 1-5 (`DBG_ERROR` to
`DBG_TRACE`).

#### Exit

Carry clear. A `DBG_SENT` (0): sent, or waiting its turn; `DBG_FILTERED` (1): its level is above the filter, or the
channel is off, and nothing was done; `DBG_DROPPED` (2): no room, and it was counted (for a string of more than one
line, if any of them was).

#### Errors

`E_BADARG`: a level of 0 or over 5.

#### Side effects

The string is a line for each LF in it (its CRs are left out; a last line with no LF is a line too, and an empty
string none). A line longer than `DBG_LINE` (160) characters is cut to 159 and a `~`. A line filtered out costs
the call and nothing more: it isn't read past its level. Any program may call it, from any terminal, holding the
display or not; it never waits.

#### C

`unsigned dbg_write(unsigned level, const char *s)`: A, or `DBG_FILTERED` for an error. `void dbg_printf(unsigned
level, const char *fmt, ...)` formats a line, `vsnprintf`'s way, and sends it, but first asks
[`DBG_LEVEL`](#os-0601) and returns at once for a level filtered out, so such a call never formats.

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-0601"></a>
### $0601 DBG_LEVEL: the level sent

#### Entry

X `$0601`.

#### Exit

Carry clear. A the highest level sent, 1-5, or 0 if the channel is off: a line at a level above it isn't sent.

#### Errors

None.

#### Side effects

None.

#### C

`unsigned dbg_level(void)`: the level, or 0 (for an error too).

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-0602"></a>
### $0602 DBG_CONFIG: where the lines go, and the level

#### Entry

X `$0602`. A/Y a pointer to a block, `DCB_SIZE` (16) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `DCB_LEN` | `DCB_SIZE` |
| 2 | 2 | `DCB_DEST` | in, where the lines go: `DBG_OFF` (0), `DBG_COM1` (1), `DBG_COM2` (2), `DBG_FILE` (3), or `DBG_ASK` (`$FFFF`) to change nothing; out, where they go |
| 4 | 2 | `DCB_LEVEL` | in, the highest level sent, 1-5 (not read for `DBG_OFF` and `DBG_ASK`); out, the level set (kept while the channel is off) |
| 6 | 4 | `DCB_PATH` | in, for `DBG_FILE`, a pointer to the file's full path, 0-ended, `DBG_PATH_MAX` (255) characters at most, or 0 to keep the last one; with `DBG_ASK`, a buffer of `DBG_PATH_MAX` + 1 bytes for the path in use (0 for none) |
| 10 | 2 | `DCB_DROPPED` | out, the lines dropped since the setting was made (to `$FFFF`) |
| 12 | 2 | `DCB_WHY` | out, the error that last stopped a file, 0 for none |
| 14 | 2 | `DCB_RES` | reserved, 0 |

#### Exit

Carry clear, A 0, and the block's out fields filled.

#### Errors

`E_BADARG`: a length under `DCB_SIZE`, a destination or level out of range, a path too long, or `DBG_FILE` with no
path given and none before. `E_BUSY`: `DBG_COM2` while a program has COM2 open ([`SIO_OPEN`](#os-1400)). `E_NODEV`:
`DBG_COM2` with no serial card; any call when `TERM.BIN` isn't loaded (no video card, or no `TERM.BIN` on the card).

#### Side effects

A setting (any but `DBG_ASK`) sets the count of dropped lines and `DCB_WHY` to 0; the lines still waiting go where
they were going, but a change from COM2 drops those COM2 has not sent. `DBG_COM2` sets COM2 to 115,200 baud 8-N-1 and
keeps it until the setting changes. `DBG_FILE` doesn't open the file: OODOS appends to it, making it if need be, when
there are lines for it, from no folder of its own, so the path must be a full one (`VOLUME:/...`); the shell's
`DEBUG FILE` makes a full path from the name typed and opens the file once first, so a name it can't write is said
then. Lines meant for one destination never go to another, but for the fall back to COM1 when a file fails.

#### C

`unsigned dbg_config(struct dbg_config *b)`: 0 or the error; `b->len` set for you.

#### Since

OODOS 2.14

#### Status

**built**

## Group $10: video

The OO-2's video card, in its own terms ([chapter 8](08-video.md) is the guide; the card's book is oo-2's
`hw/design.md`, "Video"). **The display is exclusive:** one program at a time holds it, from
[`VID_OPEN`](#os-1001) to [`VID_CLOSE`](#os-1002) or its end, however it ends; OODOS then puts the console's screen
back. Every call but [`VID_INFO`](#os-1000), [`VID_OPEN`](#os-1001) and [`VID_MODE`](#os-100e) needs the display held by the caller, and
returns `E_NOTFOUND` if no one holds it or `E_BUSY` if another program does
([the shared rules](07-devices.md#the-rules-every-device-group-shares)). A **surface** is named by its number, `$0100`-`$011F` (the card's handle), and is the
program's that made it: another's, or one of OODOS's, is `E_NOTFOUND`. From OODOS 2.9 a **font** the caller has open
([group $05](#group-05-fonts)) may also stand where a layer's TILE or DRAWTEXT's font is named. From OODOS 2.12 the
**screen mode** is the program's to choose: the card lists its own modes ([`VID_MODE`](#os-100e)), and a program opens
the display in any of them and changes between them while it holds it ([`VID_SCREEN`](#os-100f)); nothing in OODOS
assumes a size. From OODOS 2.14 a program moves a **rectangle** of a surface to or from its own memory by DMA
([`VID_WRITE`](#os-1010), [`VID_READ`](#os-1011)). Interface version 6 (5 before OODOS 2.14's `VID_WRITE` and
`VID_READ`; 4 before 2.14's `VSF_BANK`; 3 before OODOS 2.12: no screen modes; 2 before OODOS 2.9: no fonts; 1 before
S12e: no `VID_FLOAD`),
whether or not the card is there: with no video card (OODOS didn't start one at boot), `VID_OPEN` and (OODOS 2.12) [`VID_MODE`](#os-100e) return `E_NODEV`, and every other call
but `VID_INFO` `E_NOTFOUND`, since no one holds the display. The card's own refusals come
back as D1's errors: an unknown command `E_UNSUPP`; a parameter, length, range or format `E_BADARG`; a handle
`E_NOTFOUND`; card memory `E_NOMEM`; busy `E_BUSY`; the aperture full `E_APERTURE`; no answer in time, or anything
else, `E_IO`.

<a id="os-1000"></a>
### $1000 VID_INFO: the card, and who holds the display

#### Entry

X `$1000`. A/Y a pointer to a block whose first word, `VIN_LEN`, is the room the caller made for it, 2 bytes at
least.

#### Exit

Carry clear, A 0. The block filled with as much of the record below as its room holds, and `VIN_LEN` set to the
bytes filled (at most `VIN_SIZE`, 24). With no video card, everything after `VIN_LEN` is 0. Any program may ask:
the caller needn't hold the display.

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VIN_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `VIN_FLAGS` | `VIF_CARD` (1) the card is up; `VIF_OPEN` (2) a program holds the display |
| 4 | 2 | `VIN_OWNER` | the process ID holding the display, 0 none |
| 6 | 2 | `VIN_FWVER` | the card's firmware: its major, then its minor |
| 8 | 2 | `VIN_MEMSIZE` | card memory, in 64 KB units |
| 10 | 2 | `VIN_FEATURES` | the card's feature bytes: the protocol's, then the video class's (from OODOS 2.14 named in it: `VFE_WIDE256` `$40`, bitmap 256's `VCF_WIDE`; `VFE_BANK` `$80`, `VSF_BANK`) |
| 12 | 4 | `VIN_APERTURE` | the aperture's address: `$F00000` |
| 16 | 4 | `VIN_APSIZE` | its bytes: 512 KB |
| 20 | 4 | `VIN_FREE` | card memory free, in bytes |

#### Errors

`E_BADARG` (a room under 2).

#### Side effects

None.

#### C

`unsigned vid_info(struct vid_info *b)`: 0 or the error; `b->len` set to its room first.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1001"></a>
### $1001 VID_OPEN: take the display

#### Entry

X `$1001`. A the screen mode (OODOS 2.12; reserved, 0, before): an index into the card's list of modes
([`VID_MODE`](#os-100e)), 0 its first, the card's default (640 x 480 on the OO-2's card), or `VSM_CURRENT` (`$FFFF`)
for the mode shown now, the console's, with no switch.

#### Exit

Carry clear, A 0. The display is the caller's, in that mode: a palette of its own (the console's colours to start
with), a sprite table of its own (every entry off), both layers off and naming nothing, the sprites off, the border
entry 0, the display on: the screen shows palette entry 0. The keys are the caller's too (OODOS 2.13): if it was
in the background it is made terminal 0's foreground until it gives the display back or ends, and the foreground
before it has the keys back then. (OODOS 2.17) From a thread, its program is made the foreground, and a thread of the
program that is the foreground already changes nothing. A program that passes 0, as every program before OODOS 2.12 did, gets the card's first mode, 640 x 480.

#### Errors

`E_NODEV` (no video card); `E_UNSUPP` (OODOS 2.13: the caller is on COM1's terminal); `E_BUSY` (a program holds the display, the caller included); `E_BADARG` (A not a mode in
the card's list, nor `VSM_CURRENT`: nothing is taken); `E_NOMEM` (card memory for the palette and the sprite table);
`E_APERTURE` (no room in the aperture for them); `E_IO`.

#### Side effects

The console's text stays as it was. From OODOS 2.13 the main screen's output while the display is held is written
into its cells, out of sight, and shows when the display comes back at [`VID_CLOSE`](#os-1002) or the program's end;
to OODOS 2.12 it went to COM1 only. From OODOS 2.4 a program started
by the shell's `&` (`PRF_PARK`) waits here, whatever the result will be, until it is first the foreground
([chapter 2](02-programs.md#programs-side-by-side)).

#### C

`unsigned vid_open(void)`: 0 or the error; the card's first mode. `unsigned vid_openm(unsigned mode)` (OODOS 2.12):
the same in the mode given.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1002"></a>
### $1002 VID_CLOSE: give the display back

#### Entry

X `$1002`.

#### Exit

Carry clear, A 0. The console's screen is back as it was at the open: (OODOS 2.12) its screen mode, its palette, its
text and where it had scrolled to, the border, layer 1 and the sprites off, all at the same vertical blank. The caller's surfaces are unmapped from the aperture but kept
(until [`VID_FREE`](#os-1004) or its end); its palette and sprite table are freed.

#### Errors

`E_NOTFOUND` (no one holds the display); `E_BUSY` (another program does).

#### Side effects

The console's output is on the screen again. A program that ends holding the display (`OS_EXIT`, `RTL`, Break, a
fault) gets the same, then has its surfaces freed.

#### C

`unsigned vid_close(void)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1003"></a>
### $1003 VID_ALLOC: a surface

#### Entry

X `$1003`. A/Y a pointer to a block, `VSB_BLOCK` (16) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VSB_LEN` | 16 |
| 2 | 2 | `VSB_WIDTH` | 1-4,096 pixels |
| 4 | 2 | `VSB_HEIGHT` | 1-4,096 |
| 6 | 2 | `VSB_FORMAT` | `VFMT_I1` (1), `VFMT_I4` (2), `VFMT_I8` (3) or `VFMT_RGB444` (4) |
| 8 | 2 | `VSB_FLAGS` | `VSF_CLEAR` (1) zeroed; `VSF_MAPPABLE` (2) placed where the aperture reaches from the start, so [`VID_MAP`](#os-1005) needn't move it; (OODOS 2.14, interface 5) `VSF_BANK` (4) mapped at a 64 KB bank's start of the aperture, so one of 64 KB or less is in one bank (it implies `VSF_MAPPABLE`; [chapter 8](08-video.md#the-aperture)) |
| 10 | 2 | `VSB_PITCH` | out: a row's bytes |
| 12 | 4 | `VSB_BYTES` | out: its bytes |

#### Exit

Carry clear. A the surface's number, `$0100`-`$011F`; the block's pitch and size filled. A row's bytes are its
width times the format's bits, rounded up to 16 bits, exactly: never padded, a promise (so a 320-wide I8 surface's
rows are 320 bytes apart), and its size is the pitch times its height.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG` (the block's length, a flag OODOS doesn't know, a size or format the card refuses);
`E_UNSUPP` (`VSF_BANK` on a card without BANK, the OO-2 video card's firmware 1.0: no surface is made);
`E_FULL` (32 surfaces are made, every program's together); `E_NOMEM` (card memory); `E_IO`.

#### Side effects

The surface is the caller's: freed by [`VID_FREE`](#os-1004) or at its end, however it ends. (OODOS 2.9) If the card
has no room for it, fonts the font manager keeps on the card unused ([group $05](#group-05-fonts)) are given up,
those opened least recently first, until it has; `E_NOMEM` only when none is left to give.

#### C

`unsigned vid_alloc(struct vid_surface *b, unsigned *surf)`: 0 and the surface's number, or the error; the wrapper
sets `b->len`.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1004"></a>
### $1004 VID_FREE: free a surface

#### Entry

X `$1004`. A a surface of the caller's.

#### Exit

Carry clear, A 0.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_NOTFOUND` (not a surface of the caller's); `E_IO`.

#### Side effects

A layer or `SPRIMG` that names it shows nothing from then on, as the card does for a handle that is gone.

#### C

`unsigned vid_free(unsigned surf)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1005"></a>
### $1005 VID_MAP: a surface into the aperture

#### Entry

X `$1005`. A a surface of the caller's. One made with `VSF_MAPPABLE` is already where the aperture reaches; the
card moves another there first. (OODOS 2.14) One made with `VSF_BANK` is mapped at a 64 KB bank's start (its address's
low 16 bits 0), kept there or moved to one, and never elsewhere.

#### Exit

Carry clear. A and X the surface's first byte in the aperture (A the address's low 16 bits, X its bank,
`$F0`-`$F7`): its rows one after another, `VSB_PITCH` bytes each, read and written by the CPU as memory. The address
holds while the surface stays mapped: until [`VID_UNMAP`](#os-1006), until a draw command names the surface (the card
takes it back: map it again after one), until [`VID_CLOSE`](#os-1002) or the program's end.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_NOTFOUND`; `E_APERTURE` (no room left in the aperture's 512 KB, or for a `VSF_BANK` surface no bank's start with room: unmap a surface first); `E_IO`.

#### Side effects

None.

#### C

`unsigned vid_map(unsigned surf, void **addr)`: 0 and the address (`addr` may be 0), or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1006"></a>
### $1006 VID_UNMAP: a surface out of the aperture

#### Entry

X `$1006`. A a surface of the caller's.

#### Exit

Carry clear, A 0. Its aperture addresses no longer reach it.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_NOTFOUND`; `E_BADARG` (it isn't mapped); `E_IO`.

#### Side effects

None.

#### C

`unsigned vid_unmap(unsigned surf)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1007"></a>
### $1007 VID_PALSET: set palette entries

#### Entry

X `$1007`. A/Y a pointer to a block, `VPB_SIZE` (10) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VPB_LEN` | 10 |
| 2 | 2 | `VPB_FIRST` | the first entry, 0-255 |
| 4 | 2 | `VPB_COUNT` | entries, 1-256; `VPB_FIRST` + `VPB_COUNT` 256 at most |
| 6 | 4 | `VPB_BUF` | `VPB_COUNT` words, `$0RGB` (12-bit colour), within one bank |

#### Exit

Carry clear, A 0. The display's palette holds them.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG` (the block's length, the range).

#### Side effects

A change shows from the next line the card draws. Entry 0 is transparent in layers and sprites, and shows where
nothing else does. The console's palette isn't changed.

#### C

`unsigned vid_palset(unsigned first, unsigned count, const uint16_t *rgb)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1008"></a>
### $1008 VID_PALGET: read palette entries

#### Entry

X `$1008`. A/Y a pointer to a block as [`VID_PALSET`](#os-1007)'s.

#### Exit

Carry clear, A 0. The buffer holds the entries.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG`.

#### Side effects

None.

#### C

`unsigned vid_palget(unsigned first, unsigned count, uint16_t *rgb)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1009"></a>
### $1009 VID_LAYER: a layer's surfaces, type, scroll and visibility

#### Entry

X `$1009`. A/Y a pointer to a block, `VLB_SIZE` (20) bytes; only what `VLB_WHICH` names is changed. A field it
doesn't name is ignored, whatever it holds (though `VLB_CONFIG`, the scrolls and `VLB_PALOFS` must be in range, named
or not), and the call still returns 0: a map filled in without `VLW_MAP` leaves the layer's map as it was.

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VLB_LEN` | 20 |
| 2 | 2 | `VLB_LAYER` | 0 or 1 |
| 4 | 2 | `VLB_WHICH` | `VLW_ON` (1), `VLW_CONFIG` (2), `VLW_MAP` (4), `VLW_TILE` (8), `VLW_SCROLL` (`$10`), `VLW_PALOFS` (`$20`) |
| 6 | 2 | `VLB_FLAGS` | `VLF_ON` (1): the layer shown |
| 8 | 2 | `VLB_CONFIG` | the card's CONFIG byte: a type `VLT_` (bits 2-0) and the `VCF_` bits |
| 10 | 2 | `VLB_MAP` | a surface of the caller's, or 0 for none |
| 12 | 2 | `VLB_TILE` | a surface of the caller's, a font it has open ([`FNT_OPEN`](#os-0501), OODOS 2.9), or 0 for none |
| 14 | 2 | `VLB_HSCROLL` | 0-1,023 |
| 16 | 2 | `VLB_VSCROLL` | 0-1,023 |
| 18 | 2 | `VLB_PALOFS` | 0-255 |

The types: `VLT_TEXT80` 0, `VLT_TEXT40` 1, `VLT_TILE` 2, `VLT_BITMAP256` 3, `VLT_BITMAP512` 4, `VLT_MONO` 5,
`VLT_BITMAP640` 6, `VLT_DIRECT640` 7. The bits: `VCF_TILE16` `$08`, `VCF_TILE8BPP` `$10`, `VCF_MAPW64` `$20`,
`VCF_MAPH64` `$40`, `VCF_BLINK` `$80`, and (OODOS 2.14) on bitmap 256 `VCF_WIDE` `$08`, 320 across doubled to 640, where
the card has `VFE_WIDE256`. What MAP and TILE must name for each type is the card's
([chapter 8](08-video.md#layers)).

#### Exit

Carry clear, A 0. Everything is checked before anything is written, so a refused call changes nothing.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG` (the block's length, the layer, a value out of its range; (OODOS 2.9) TILE a font on a layer whose type isn't `VLT_TEXT80` or `VLT_TEXT40`); `E_NOTFOUND` (MAP or TILE not 0
and not a surface of the caller's; TILE not a font it has open either).

#### Side effects

The surfaces and the scrolls take effect at the next vertical blank; CONFIG, PALOFS and the layer shown or not from
the next line drawn.

#### C

`unsigned vid_layer(struct vid_layer *b)`: 0 or the error; the wrapper sets `b->len`.

#### Since

OODOS 2.0; a font as TILE OODOS 2.9 (interface 3)

#### Status

**built**

<a id="os-100a"></a>
### $100A VID_DISPLAY: the sprites, the border, the sprites' images

#### Entry

X `$100A`. A/Y a pointer to a block, `VDB_SIZE` (10) bytes; only what `VDB_WHICH` names is changed. A field it
doesn't name is ignored, whatever it holds (though `VDB_BORDER` must be in range, named or not), and the call still
returns 0: `VDB_SPRIMG` filled in with `VDB_WHICH` `VDW_SPRITES` alone sets no image surface, so the sprites are
turned on with none to show. Name `VDW_SPRIMG` too.

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VDB_LEN` | 10 |
| 2 | 2 | `VDB_WHICH` | `VDW_SPRITES` (1), `VDW_BORDER` (2), `VDW_SPRIMG` (4) |
| 4 | 2 | `VDB_FLAGS` | `VDF_SPRITES` (1) the sprites shown; `VDF_FULL` (2) an entry's FULL bit counts (full-resolution sprites) |
| 6 | 2 | `VDB_BORDER` | a palette entry, 0-255 |
| 8 | 2 | `VDB_SPRIMG` | a surface of the caller's holding the sprites' images, or 0 for none |

#### Exit

Carry clear, A 0.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG`; `E_NOTFOUND` (`VDB_SPRIMG`).

#### Side effects

`SPRIMG` takes effect at the next vertical blank; the rest from the next line.

#### C

`unsigned vid_display(struct vid_display *b)`: 0 or the error; the wrapper sets `b->len`.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-100b"></a>
### $100B VID_SPRITES: set sprite entries

#### Entry

X `$100B`. A/Y a pointer to a block, `VSP_SIZE` (10) bytes: `VSP_LEN` 10, `VSP_FIRST` the first entry (0-63),
`VSP_COUNT` entries (1-64, `VSP_FIRST` + `VSP_COUNT` 64 at most), `VSP_BUF` (4 bytes) a pointer to that many
8-byte entries in the card's layout ([chapter 8](08-video.md#sprites)), within one bank.

#### Exit

Carry clear, A 0. The display's sprite table holds them.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG`.

#### Side effects

The card reads the table as it draws: an entry shows from the next line.

#### C

`unsigned vid_sprites(unsigned first, unsigned count, const void *entries)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-100c"></a>
### $100C VID_DRAW: one of the card's draw commands

#### Entry

X `$100C`. A/Y a pointer to a block, `VWB_SIZE` (10) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VWB_LEN` | 10 |
| 2 | 2 | `VWB_OP` | `VOP_FILL` `$40`, `VOP_COPY` `$41`, `VOP_BLIT` `$42`, `VOP_LINE` `$43`, `VOP_TEXT` `$44` or `VOP_VSYNC` `$50` |
| 4 | 2 | `VWB_ARGLEN` | the arguments' bytes, 0-252 |
| 6 | 4 | `VWB_ARGS` | the arguments, exactly as the card's command takes them, within one bank |

The arguments are the card's ([chapter 8](08-video.md#drawing)). Each surface they name must be the caller's:
FILL's and DRAWLINE's at +0, COPY's and BLIT's at +0 and +6, DRAWTEXT's at +0 and its font at +6, where 0 means the
console's font (from OODOS 2.9, the one [`FNT_CONSOLE`](#os-0504) chose), and (OODOS 2.9) a font the caller has open
([`FNT_OPEN`](#os-0501)) is taken as well as a surface of its own.

#### Exit

Carry clear, A 0, once the card has done it (VSYNC: at the start of the next vertical blank).

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG` (the block's length, an operation not listed, arguments too long or too short to hold the
surfaces, or the card's refusal of a value); `E_NOTFOUND` (a surface not the caller's, or DRAWTEXT's font neither
that nor a font it has open); `E_IO`.

#### Side effects

A surface a command names is taken back from the aperture: [`VID_MAP`](#os-1005) it again to reach it.

#### C

`unsigned vid_draw(unsigned op, const void *args, unsigned arglen)`: 0 or the error. Two helpers over it:
`vid_fill(surf, x, y, w, h, value)` and `vid_vsync()`.

#### Since

OODOS 2.0; DRAWTEXT's font a font the caller has open OODOS 2.9 (interface 3)

#### Status

**built**

<a id="os-100d"></a>
### $100D VID_FLOAD: a surface's bytes from a file

#### Entry

X `$100D`. A/Y a pointer to a block, `VFB_SIZE` (16) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VFB_LEN` | 16 |
| 2 | 2 | `VFB_SURF` | the surface, the caller's |
| 4 | 2 | `VFB_FILE` | a file handle of the caller's, open for reading ([`FS_OPEN`](#os-0304)) |
| 6 | 2 | `VFB_FLAGS` | 0 (reserved) |
| 8 | 4 | `VFB_OFFSET` | where in the surface the bytes go, in bytes from its start |
| 12 | 4 | `VFB_LENGTH` | in: how many bytes, from the file's position, or 0 for the rest of the file; out: the bytes loaded |

The surface's bytes are the card's, row by row in its format ([chapter 8](08-video.md#loading-from-a-file)). The
file may be on any volume, OOFS or CP/M, and as large as the surface: OODOS reads it a piece at a time into a buffer
of its own and moves each piece to the card by DMA, so the program needs no room for it.

#### Exit

Carry clear, A 0, once the card has every byte. `VFB_LENGTH` the bytes loaded; the file's position past them.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG` (the block's length, `VFB_FLAGS` not 0, no
bytes from the file's position, a length past the file's end, or the card's refusal: a range past the surface);
`E_NOTFOUND` (a surface not the caller's, or a handle not open by the caller); `E_ISDIR` (a folder's handle); the
file group's errors for a read (`E_IO` for a read error); `E_IO` (the card stopped taking the bytes, or no answer).

#### Side effects

The surface is taken back from the aperture: [`VID_MAP`](#os-1005) it again to reach it. A failure part way leaves
the surface with the bytes that came, and the file's position wherever the reads stopped; a refusal before any
byte moves leaves both as they were.

#### C

`unsigned vid_fload(unsigned surf, unsigned file, unsigned long offset, unsigned long length, unsigned long
*loaded)`: 0 or the error; `*loaded` (may be 0) the bytes loaded.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-100e"></a>
### $100E VID_MODE: an entry of the card's list of screen modes

#### Entry

X `$100E`. A/Y a pointer to a block whose first word, `VMB_LEN`, is the room the caller made for it, 8 bytes at
least, and whose second, `VMB_INDEX`, is the entry wanted: 0 up to the list's entries less 1, or `VSM_CURRENT`
(`$FFFF`) for the mode shown now.

#### Exit

Carry clear, A 0. The block filled with as much of the record below as its room holds, and `VMB_LEN` set to the
bytes filled (at most `VMB_SIZE`, 40). After the first 8 bytes the record is the card's own entry, byte for byte
(oo-2's `hw/design.md`, "Screen modes"). Any program may ask: the caller needn't hold the display.

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VMB_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `VMB_INDEX` | in: the entry, or `VSM_CURRENT`; out: the entry's index |
| 4 | 2 | `VMB_COUNT` | the entries in the card's list, 1 at least |
| 6 | 2 | `VMB_SCREEN` | the mode shown now: the holder's while a program holds the display, else the console's |
| 8 | 2 | `VMB_WIDTH` | the pixels a line shows |
| 10 | 2 | `VMB_HEIGHT` | the lines a frame shows |
| 12 | 2 | `VMB_REFRESH` | frames a second, in hundredths (5,994 is 59.94) |
| 14 | 2 | `VMB_HTOTAL` | the pixels a line takes, blanking included |
| 16 | 2 | `VMB_VTOTAL` | the lines a frame takes, blanking included |
| 18 | 4 | `VMB_PCLK` | the pixel clock, in kHz |
| 22 | 1 | `VMB_FLAGS` | `VMF_HPOS` (1) the horizontal sync positive; `VMF_VPOS` (2) the vertical |
| 23 | 1 | `VMB_SPRWRAP` | sprite positions wrap at 2 to this power |
| 24 | 1 | `VMB_DIRECT` | the most direct 640 layers (`VLT_DIRECT640`) the card shows at once in this mode |
| 25 | 1 | `VMB_SPRITES` | the sprites the card draws on a line |
| 26 | 1 | `VMB_SPRDIRECT` | the sprites it draws on a line while a direct 640 layer is shown |
| 27 | 1 | | reserved, 0 |
| 28 | 2 | `VMB_FETCHES` | about how many 16-byte fetches a line the card's scan-out has: a figure, not a promise |
| 30 | 10 | | reserved, 0: a later card's fields |

Entry 0 is the card's default, the mode it starts in: 640 x 480 on the OO-2's card, whose list also has 800 x 600.
The order of the rest is the card's: a program reads the sizes, and never assumes what an index means beyond 0. A
card with no list has one mode, 640 x 480 at 59.94 Hz, and OODOS reports it so. The limits (`VMB_DIRECT`,
`VMB_SPRITES`, `VMB_SPRDIRECT`) are the card's to enforce: what is past them doesn't show.

#### Errors

`E_NODEV` (no video card); `E_BADARG` (a room under 8, or `VMB_INDEX` past the list and not `VSM_CURRENT`).

#### Side effects

None.

#### C

`unsigned vid_mode(unsigned index, struct vid_mode *b)`: 0 or the error; `b->len` and `b->index` set for you.

#### Since

OODOS 2.12 (group `$10`'s interface 4)

#### Status

**built**

<a id="os-100f"></a>
### $100F VID_SCREEN: change the screen mode

#### Entry

X `$100F`. A the screen mode: an index into the card's list ([`VID_MODE`](#os-100e)), or `VSM_CURRENT` (`$FFFF`)
only to ask. The caller holds the display.

#### Exit

Carry clear, A the mode before. The card takes the new mode at the next vertical blank, with the layers' surfaces and
scrolls set before it, so a program changes mode and sets its layers for the new size together;
[`VID_DRAW`](#os-100c)'s `VOP_VSYNC` waits for that blank.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG` (A not a mode in the list, nor `VSM_CURRENT`).

#### Side effects

Nothing else changes: the layers, their surfaces and scrolls, the sprites and the palette stay as the program set
them, and what they show follows the new size ([chapter 8](08-video.md#screen-modes)). Fitting them to it is the
program's. At [`VID_CLOSE`](#os-1002), or the program's end, the console's own mode comes back.

#### C

`unsigned vid_screen(unsigned mode, unsigned *was)`: 0 or the error; `*was` (may be 0) the mode before.

#### Since

OODOS 2.12 (group `$10`'s interface 4)

#### Status

**built**

<a id="os-1010"></a>
### $1010 VID_WRITE: a rectangle of a surface from the program's memory

#### Entry

X `$1010`. A/Y a pointer to a block, `VRB_SIZE` (18) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `VRB_LEN` | 18 |
| 2 | 2 | `VRB_SURF` | the surface, the caller's |
| 4 | 2 | `VRB_FLAGS` | 0 (reserved) |
| 6 | 2 | `VRB_X` | the rectangle's left, in pixels; on an I1 surface a multiple of 8, on an I4 one of 2 |
| 8 | 2 | `VRB_Y` | its top |
| 10 | 2 | `VRB_WIDTH` | its width, 1 or more; on I1 a multiple of 8, on I4 of 2 |
| 12 | 2 | `VRB_HEIGHT` | its height, 1 or more |
| 14 | 4 | `VRB_BUF` | the caller's memory: the rectangle's rows, top first, one after another with nothing between them, each its width in the surface's format (a byte a pixel for I8, two for RGB444) |

The rectangle must lie inside the surface. The memory is the caller's own, every byte of it below `$F00000`: its
segments, the blocks [`MEM_ALLOC`](#os-0200) gave it, or its stack; it may cross banks. OODOS opens the card's
RECT_WRITE and moves the bytes by DMA through the card's data port, the program's memory read as the card takes it,
in words where the card takes them ([chapter 8](08-video.md#rectangles-from-memory)).

#### Exit

Carry clear, A 0, once the card has every byte: the caller waits until then.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the display not the caller's); `E_BADARG` (the block's length, `VRB_FLAGS` not 0, the
memory not all the caller's or reaching `$F00000`, or the card's refusal: the rectangle past the surface, empty, or
not whole bytes on I1 and I4); `E_NOTFOUND` (a surface not the caller's); `E_UNSUPP` (a card that has no rectangle
transfers); `E_IO` (the card stopped taking the bytes, or no answer).

#### Side effects

The surface is taken back from the aperture: [`VID_MAP`](#os-1005) it again to reach it. A refusal moves no byte. A
failure part way ends the transfer and leaves the surface with the bytes that came.

#### C

`unsigned vid_write(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, const void *buf)`: 0 or the
error.

#### Since

OODOS 2.14 (group `$10`'s interface 6)

#### Status

**built**

<a id="os-1011"></a>
### $1011 VID_READ: a rectangle of a surface into the program's memory

#### Entry

X `$1011`. A/Y a pointer to a block, `VRB_SIZE` (18) bytes, [`VID_WRITE`](#os-1010)'s: the rectangle of the
caller's surface, and the caller's memory it goes into, its rows one after another as `VID_WRITE` takes them.

#### Exit

Carry clear, A 0, once every byte is in the caller's memory: the caller waits until then. The card's RECT_READ,
moved by DMA as `VID_WRITE`'s bytes are.

#### Errors

`VID_WRITE`'s.

#### Side effects

The surface is taken back from the aperture, as `VID_WRITE` takes it. A refusal writes no byte of the caller's
memory, and nothing outside the rectangle's bytes is ever written. A failure part way leaves the memory with the bytes
that came.

#### C

`unsigned vid_read(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, void *buf)`: 0 or the error.

#### Since

OODOS 2.14 (group `$10`'s interface 6)

#### Status

**built**

## Group $11: sound

The OO-2's sound card, revision 3, in its own terms ([chapter 9](09-sound.md) is the guide; the card's book is
oo-2's `hw/design.md`, "Sound"). **The card is exclusive:** one program at a time holds it, from
[`SND_OPEN`](#os-1101) to [`SND_CLOSE`](#os-1102) or its end, however it ends; OODOS then stops every sound, puts the
volumes, the mix and the EQ back as its start left them, and frees the holder's objects. [`SND_INFO`](#os-1100), and
the [`SND_CMD`](#os-1105) commands that only read the card's state, are open to any program; every other call needs
the card held by the caller, and returns `E_NOTFOUND` if no one holds it or `E_BUSY` if another program does
([the shared rules](07-devices.md#the-rules-every-device-group-shares)). An **object** (a load, a stream) is named by
its handle, `$0100`-`$01FF` (`$0100`-`$011F` before OODOS 2.13), which OODOS chooses, and is the program's that made it. Interface version 4
(2 before OODOS 2.13: 32 objects, not 256; 3 before OODOS 2.18: no `SLF_NOWAIT` or `SEV_LOADED`),
whether or not the card is there: with no sound card (OODOS didn't start one at boot), `SND_OPEN` and the commands that read the
card's state return `E_NODEV`, and every other call but `SND_INFO` `E_NOTFOUND`, since no one holds the card. The
card's own refusals come back as D1's errors: an unknown command `E_UNSUPP`; a parameter, length, range, state, kind
or data that doesn't parse `E_BADARG`; a handle `E_NOTFOUND`; its store full `E_NOMEM`; busy `E_BUSY`; no answer in
time, or anything else, `E_IO`.

<a id="os-1100"></a>
### $1100 SND_INFO: the card, and who holds it

#### Entry

X `$1100`. A/Y a pointer to a block whose first word, `SNI_LEN`, is the room the caller made for it, 2 bytes at
least.

#### Exit

Carry clear, A 0. The block filled with as much of the record below as its room holds, and `SNI_LEN` set to the
bytes filled (at most `SNI_SIZE`, 32). With no sound card, everything after `SNI_LEN` is 0. Any program may ask: the
caller needn't hold the card. The record is 1.x's `SN_IDENTIFY` (function 82), its fields word-aligned, with the
holder.

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SNI_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `SNI_FLAGS` | `SNF_CARD` (1) the card is up; `SNF_OPEN` (2) a program holds it |
| 4 | 2 | `SNI_OWNER` | the process ID holding the card, 0 none |
| 6 | 1 | `SNI_ID` | the card's ID byte: `$A3`, revision 3 |
| 7 | 1 | `SNI_FWSLOT` | its flash image running (bit 0: B) |
| 8 | 2 | `SNI_FWVER` | its firmware: its major, then its minor |
| 10 | 2 | `SNI_FWBUILD` | the firmware's build |
| 12 | 2 | `SNI_MEMSIZE` | the store, in 64 KB units |
| 14 | 1 | `SNI_FEATURES` | revision 3's FEATURES byte |
| 15 | 1 | `SNI_FEATURES2` | its FEATURES2 (MOD among them) |
| 16 | 4 | `SNI_FREE` | the store's bytes free |
| 20 | 4 | `SNI_STORE` | the store's bytes in all |
| 24 | 8 | `SNI_CLASS` | the card's report (`SOP_INFO`'s +0-7): the effects less 1, the streams at once, the music blocks queued, the SID voices, the oscillators, SID A's model, SID B's, the MOD channels |

#### Errors

`E_BADARG` (a room under 2).

#### Side effects

None.

#### C

`unsigned snd_info(struct snd_info *b)`: 0 or the error; `b->len` set to its room first.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1101"></a>
### $1101 SND_OPEN: take the card

#### Entry

X `$1101`. A 0 (reserved).

#### Exit

Carry clear, A 0. The card is the caller's, as OODOS's start left it: nothing playing, the volumes and every
source's level at unity, the EQ off and flat, no objects.

#### Errors

`E_NODEV` (no sound card); `E_BUSY` (a program holds it, the caller included).

#### Side effects

None. The console's bell (BEL) still rings, and takes the place of a beep the holder has sounding.

#### C

`unsigned snd_open(void)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1102"></a>
### $1102 SND_CLOSE: give the card back

#### Entry

X `$1102`.

#### Exit

Carry clear, A 0. Every sound stopped, the master volumes and every source's level at unity, the EQ off and flat, a
load under way abandoned, and each of the caller's objects freed.

#### Errors

`E_NOTFOUND` (no one holds the card); `E_BUSY` (another program does).

#### Side effects

A program that ends holding the card (`OS_EXIT`, `RTL`, Break, a fault) gets the same.

#### C

`unsigned snd_close(void)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1103"></a>
### $1103 SND_LOAD: one of the card's loads, from memory

#### Entry

X `$1103`. A/Y a pointer to a block, `SNL_SIZE` (26) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SNL_LEN` | 26 |
| 2 | 2 | `SNL_OP` | `SOP_TUNE_LOAD` `$20`, `SOP_SAMPLE_LOAD` `$30`, `SOP_EFFECT_LOAD` `$32`, `SOP_MUSIC_LOAD` `$40`, `SOP_STREAM_DATA` `$51` or `SOP_MOD_LOAD` `$80` |
| 4 | 2 | `SNL_ARGLEN` | the arguments' bytes, 0-252 |
| 6 | 4 | `SNL_ARGS` | the arguments, as the card's load takes them, within one bank |
| 10 | 4 | `SNL_DATA` | the bytes to load, the caller's own memory below `$F00000` (they may cross banks) |
| 14 | 4 | `SNL_LENGTH` | how many, 1 on |
| 18 | 8 | `SNL_RESULT` | out: the card's results of the load, 0 past them |

The arguments are the card's ([chapter 9](09-sound.md#loading)), but for two fields OODOS fills: a new object's
handle at +0 (every load but `SOP_EFFECT_LOAD` and `SOP_STREAM_DATA`) and the length (at +2, `SOP_EFFECT_LOAD`'s at
+1). Arguments shorter than those fields may be given: the rest are 0. `SOP_STREAM_DATA`'s +0-1 is the caller's
stream (2 bytes of arguments at least).

#### Exit

Carry clear, A the new object's handle (0 for `SOP_EFFECT_LOAD` and `SOP_STREAM_DATA`), once the card has every byte
and has checked them. `SNL_RESULT` holds the card's report of the load: a tune's +0-1 songs, +2-3 start song, +4
clock, +5 SIDs and +6 flags; a MOD's +0 samples, +1 positions, +2 patterns and +3 restart position; a note block's
+0-3 entries; an effect table's +0 definitions taken.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the card not the caller's); `E_BADARG` (the block's length, an operation not listed,
arguments too long, a length of 0, bytes reaching `$F00000`, (OODOS 2.18) bytes not all the caller's own memory, or
the card's refusal: data that doesn't parse, a value out of range); `E_FULL` (256 objects); `E_NOMEM` (the store full, or a stream's ring); `E_NOTFOUND` (a stream not the
card's); `E_IO` (the bytes stopped moving, or no answer).

#### Side effects

A new object is the caller's, freed by [`SND_FREE`](#os-1104), the close or its end. On a refusal none is made.

#### C

`unsigned snd_load(unsigned op, const void *args, unsigned arglen, const void *data, unsigned long length,
unsigned *obj, void *result)`: 0 or the error; `*obj` the new object, `result` 8 bytes or 0.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1104"></a>
### $1104 SND_FREE: free an object

#### Entry

X `$1104`. A the object's handle.

#### Exit

Carry clear, A 0. The object freed (stopped first if it plays). An object the card had freed itself (`SOP_BANK_FREE`,
`SOP_MUSIC_PLAY`'s free at the end) is given back all the same.

#### Errors

`E_NOTFOUND` or `E_BUSY` (the card not the caller's); `E_NOTFOUND` (not one of the caller's objects).

#### Side effects

None.

#### C

`unsigned snd_free(unsigned obj)`: 0 or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1105"></a>
### $1105 SND_CMD: one of the card's commands

#### Entry

X `$1105`. A/Y a pointer to a block, `SNC_SIZE` (16) bytes:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SNC_LEN` | 16 |
| 2 | 2 | `SNC_OP` | the card's opcode: one of [chapter 9's](09-sound.md#commands) (`SOP_`) |
| 4 | 2 | `SNC_ARGLEN` | the arguments' bytes, 0-252 |
| 6 | 4 | `SNC_ARGS` | the arguments, exactly as the card's command takes them, within one bank |
| 10 | 4 | `SNC_RES` | room for the reply's results, or 0 for none, within one bank |
| 14 | 2 | `SNC_RESLEN` | in: `SNC_RES`'s room; out: the results' bytes written |

`SOP_STREAM_OPEN`'s +0-1, the stream's handle, is OODOS's: whatever is given there is replaced.

#### Exit

Carry clear, A 0 (`SOP_STREAM_OPEN`: the new stream's handle), once the card has done it. The reply's results (a
status record, `SNR_` bytes) in `SNC_RES`, as many as its room holds.

#### Errors

`E_BADARG` (the block's length, an operation not listed, arguments too long, fewer than 2 bytes of arguments for
`SOP_STREAM_OPEN` or `SOP_STREAM_CLOSE`, or the card's refusal of a value, a
state or a handle's kind); `E_NODEV` (no sound card, for a command that reads the card's state); `E_NOTFOUND` or
`E_BUSY` (the card not the caller's, for the rest); `E_NOTFOUND` (a handle not the card's); `E_FULL` (256 objects, at
`SOP_STREAM_OPEN`); `E_NOMEM`; `E_BUSY` (the chips a tune needs held by music); `E_UNSUPP`; `E_IO`.

#### Side effects

`SOP_STREAM_OPEN` makes an object, the caller's; `SOP_STREAM_CLOSE` frees one.

#### C

`unsigned snd_cmd(unsigned op, const void *args, unsigned arglen, void *res, unsigned *reslen)`: 0 or the error;
`*reslen` `res`'s room in, the bytes written out. (OODOS 2.18) `unsigned snd_stream_open(const void *args, unsigned
arglen, unsigned *stream)`: `SOP_STREAM_OPEN`, 0 or the error, `*stream` the new stream's handle (A), which
`snd_cmd` doesn't give back; before 2.18 it needed `os_call` itself.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1106"></a>
### $1106 SND_FLOAD: one of the card's loads, from a file

#### Entry

X `$1106`. A/Y a pointer to a block, `SNL_SIZE` (26) bytes, [`SND_LOAD`](#os-1103)'s but for its +10-13 and
+14-17:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SNL_LEN` | 26 |
| 2 | 2 | `SNL_OP` | `SOP_TUNE_LOAD` `$20`, `SOP_SAMPLE_LOAD` `$30`, `SOP_EFFECT_LOAD` `$32`, `SOP_MUSIC_LOAD` `$40`, `SOP_STREAM_DATA` `$51` or `SOP_MOD_LOAD` `$80` |
| 4 | 2 | `SNL_ARGLEN` | the arguments' bytes, 0-252 |
| 6 | 4 | `SNL_ARGS` | the arguments, as the card's load takes them, within one bank |
| 10 | 2 | `SNL_FILE` | a file handle of the caller's, open for reading ([`FS_OPEN`](#os-0304)) |
| 12 | 2 | `SNL_FLAGS` | (OODOS 2.18, the group's interface 4) `SLF_NOWAIT` (`$0001`): return once the load has begun, its end an event (below); else 0 (to 2.17, reserved: 0) |
| 14 | 4 | `SNL_LENGTH` | in: how many bytes, from the file's position, or 0 for the rest of the file; out: the bytes loaded (with `SLF_NOWAIT`, those it will load) |
| 18 | 8 | `SNL_RESULT` | out: the card's results of the load, 0 past them |

The arguments, and the fields OODOS fills in them, are `SND_LOAD`'s. The file may be on any volume, OOFS or CP/M,
and as large as the card's store takes: OODOS reads it a piece at a time into a buffer of its own and moves each
piece to the card by DMA, so a sample, a MOD or a stream's chunk larger than the program's memory loads all the same
([chapter 9](09-sound.md#loading-from-a-file)).

#### Exit

As `SND_LOAD`'s: carry clear, A the new object's handle (0 for `SOP_EFFECT_LOAD` and `SOP_STREAM_DATA`), once the
card has every byte and has checked them; `SNL_RESULT` the card's report. `SNL_LENGTH` the bytes loaded; the file's
position past them.

(OODOS 2.18) **With `SLF_NOWAIT`**, the call returns once the card has taken the load's command and its transfer is
open: carry clear, A the object as above, `SNL_LENGTH` the bytes it will load; `SNL_RESULT` isn't written. OODOS
then moves the bytes itself while the program runs, and the load's end comes to the holder's input queue as a
`SEV_LOADED` event: its status 0 or the error this call would have given, +0-1 the object, +2-5 the bytes loaded,
+6-7 the first two bytes of the card's results ([chapter 9](09-sound.md#a-load-that-returns-at-once)). The block and
the arguments are the program's again at once. Meanwhile the program's calls of the group run, but for those that
would meet the load, which wait for its end: another load (`SND_LOAD`, `SND_FLOAD`), `SND_FREE` of the object,
`SND_CMD` naming it, `SOP_PLAY` while a sample loads, `SND_CLOSE` (which stops the load first) and
[`FS_CLOSE`](#os-0305) of the file. The load keeps its own place in the file and the handle's position stays the
program's: its reads and seeks of the file meanwhile are its own and don't change what is loaded, and when the load
has ended the position is where the program left it (where the load began, if it didn't move it), not past the
bytes loaded.

#### Errors

`SND_LOAD`'s, but for its length and address checks; and `E_BADARG` (`SNL_FLAGS` with a bit but `SLF_NOWAIT`, no
bytes from the file's position, or a length past the file's end: all refused before the card is asked, so nothing
is made); (2.18, `SLF_NOWAIT`) `E_BUSY` (a load of the caller's that returned at once still moving), `E_FULL` (the
program's threads at `TH_MAX`: the load counts as one while it moves), and [`TH_START`](#os-0413)'s `E_NOMEM` (bank 0's pool can't give the load's stack) and `E_BREAK` (the program is being ended);
`E_NOTFOUND` (a handle not open by the caller); `E_ISDIR` (a folder's handle); the file group's errors for a read
(`E_IO` for a read error).

#### Side effects

A new object is the caller's, as `SND_LOAD`'s. A failure part way (a read error, the card's refusal of what came)
frees the object the load would have made, and leaves the file's position wherever the reads stopped. (2.18) With
`SLF_NOWAIT` the same, before its `SEV_LOADED`; a program's end, or `SND_CLOSE`, stops a load still moving within a
piece of the file and frees its object, with no event.

#### C

`unsigned snd_fload(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length, unsigned
*obj, void *result, unsigned long *loaded)`: 0 or the error; `*obj` the new object, `result` 8 bytes or 0,
`*loaded` (may be 0) the bytes loaded. (OODOS 2.18) `unsigned snd_fstart(unsigned op, const void *args, unsigned
arglen, unsigned file, unsigned long length, unsigned *obj, unsigned long *bytes)`: the same with `SLF_NOWAIT`;
`*bytes` (may be 0) the bytes it will load.

#### Since

OODOS 2.0; `SLF_NOWAIT` 2.18

#### Status

**built**

## Group $12: input

The USB card's keyboard, mouse and gamepads and the game port, as events in a queue of the program's own, apart from
the console's keys ([chapter 7](07-devices.md#input)). One owner at a time (from OODOS 2.13, one on each of the main
screen's four terminals: each has its own owner, kinds, queue and count of events lost, a call acts on the caller's
terminal's, the card serves the owner on the terminal shown, and [`IN_OPEN`](#os-1200) and [`IN_CONFIG`](#os-1206)
from a terminal that isn't shown wait until it is); the device is put back at its close or
the owner's end ([the shared rules](07-devices.md#the-rules-every-device-group-shares)). Interface version 4 (2:
`INK_SOUND`; 3, OODOS 2.1: Caps Lock in [`IN_CONFIG`](#os-1206); 4, OODOS 2.7: [`IN_WAIT`](#os-1207)). The
queue also carries the sound card's events, for an
owner that holds the sound card too and asks for them ([chapter 9](09-sound.md#events)).

<a id="os-1200"></a>
### $1200 IN_OPEN: own the input device

#### Entry

X `$1200`. A's low byte the kinds of event wanted (`INK_KEY` `$01`, `INK_MOUSE` `$02`, `INK_GAME` `$04`, `INK_DEVICE` `$08`, `INK_PAD` `$10`, and `INK_SOUND` `$20`, the sound card's events; any of them, or none), its high byte flags: `INO_TAKE` (`$0100`), the USB keyboard's characters kept from the console while the owner is the foreground ([chapter 2](02-programs.md#programs-side-by-side); before OODOS 2.3, the running program).

#### Exit

Carry clear, A 0. The caller owns the device: its queue empty, the kinds asked for enabled, each kind's state taken as it is now so that its first event is a change.

#### Errors

`E_UNSUPP` (OODOS 2.13): the caller is on COM1's terminal; the input device is the main screen's. `E_BADARG`: a bit outside `INK_ALL` and `INO_TAKE`. `E_NODEV`: no USB card of a revision OODOS drives: 2 (`$B2`) or, from OODOS 2.1, any later one (`$B3` to `$BF`; OODOS 2.0 drives `$B2` alone). `E_BUSY`: a program has it open, the caller included (from OODOS 2.13, a program on the caller's terminal).

#### Side effects

The card's repeat, layout, lights and mouse settings are saved, to be put back at the close (from interface 3, on a card whose firmware has Caps Lock, Caps Lock too). Events the card had before the open are thrown away. Without `INO_TAKE` the console still has every character typed; with it, the characters typed while the owner is the foreground, waiting in a call or not, are in its events only (a program it runs has the console as usual). From OODOS 2.4 a program started by the shell's `&` (`PRF_PARK`) that asks for any of `INK_KEY`, `INK_MOUSE`, `INK_GAME`, `INK_PAD` and `INO_TAKE` waits here until it is first the foreground ([chapter 2](02-programs.md#programs-side-by-side)).

#### C

`unsigned in_open(unsigned kinds, unsigned flags)`: 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1201"></a>
### $1201 IN_CLOSE: give the input device back

#### Entry

X `$1201`.

#### Exit

Carry clear, A 0. No program owns the device.

#### Errors

`E_NOTFOUND`: no program has the device open; `E_BUSY`: another program has.

#### Side effects

The card's repeat, layout, lights, mouse mode and limits (and, on a card whose firmware has Caps Lock, Caps Lock) put back as the open found them, its interrupts the keyboard's alone; the events waiting thrown away; the console has every key again. OODOS does the same when the owner ends, however it ends.

#### C

`unsigned in_close(void)`: 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1202"></a>
### $1202 IN_READ: events from the queue

#### Entry

X `$1202`. A/Y a pointer to a block (`IRB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `IRB_LEN` | the block's length: `IRB_SIZE` (12) or more |
| 2 | 2 | `IRB_FLAGS` | `IRF_WAIT` (`$0001`): wait until there is an event; other bits 0 |
| 4 | 4 | `IRB_BUF` | room for `IRB_MAX` events of 16 bytes, within one bank |
| 8 | 2 | `IRB_MAX` | the events the buffer holds, 1 or more |
| 10 | 2 | `IRB_DONE` | out: the events read |

An event (`IE_`, 16 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 1 | `IE_KIND` | `IEK_KEY` 1, `IEK_MOUSE` 2, `IEK_GAME` 3, `IEK_DEVICE` 4, `IEK_PAD` 5, `IEK_SOUND` 6; a program ignores a kind it doesn't know |
| 1 | 1 | `IE_FLAGS` | `IEF_UP` `$01` a key's release (else its press); `IEF_REPEAT` `$02` the keyboard's repeat of the key held; `IEF_CHAR` `$04` `IE_CHAR` holds a character; `IEF_LOST` `$80` events were lost to a full queue before this one |
| 2 | 1 | `IE_UNIT` | a gamepad's number, 0-3; else 0 |
| 3 | 1 | `IE_MODS` | the keyboard's modifiers after the event, USB HID's order: bit 0 left Ctrl, 1 left Shift, 2 left Alt, 3 left GUI, 4-7 the right ones |
| 4 | 4 | `IE_TIME` | when, in milliseconds since the machine started (`TM_MS`'s count) |
| 8 | 2 | `IE_CODE` | a key: its USB HID usage; the mouse: its buttons; the game port: its buttons (bits 0-2); a gamepad: its buttons; a device: the card's `DEVICES` (low byte) and `PADS` (high) |
| 10 | 2 | `IE_X` | the mouse: its movement (signed), or its position in absolute mode; the game port: paddles 0 (low byte) and 1; a gamepad: the buttons that changed |
| 12 | 2 | `IE_Y` | the mouse: likewise; the game port: paddles 2 and 3 |
| 14 | 1 | `IE_Z` | the mouse: the wheel's movement (signed) |
| 15 | 1 | `IE_CHAR` | a key: the character it made, with `IEF_CHAR` |

An `IEK_SOUND` event is the sound card's, laid out as its own (`IES_`): `IE_KIND`, `IE_FLAGS` (`IEF_LOST`)
and `IE_TIME` as above, and

| Offset | Size | Name | What |
|---|---|---|---|
| 2 | 1 | `IES_EVENT` | the card's event kind (`SEV_`: [chapter 9](09-sound.md#events)) |
| 3 | 1 | `IES_STATUS` | its status: 0, or the card's error |
| 4 | 4 | `IE_TIME` | when the card had it, on `TM_MS`'s clock |
| 8 | 8 | `IES_DATA` | its payload's first 8 bytes, 0 past it; a payload of 10 bytes or more has its +6-9 at +6-7, `$FFFF` if larger |

#### Exit

Carry clear. Up to `IRB_MAX` events in the buffer, the oldest first; A and `IRB_DONE` the events read (0 if none were waiting and `IRF_WAIT` wasn't asked for). The sound card's events are in the same queue, in the order they came.

#### Errors

`E_BADARG`: the block's length, a flag other than `IRF_WAIT`, or `IRB_MAX` 0. `E_NOTFOUND`: no program has the device open; `E_BUSY`: another program has.

#### Side effects

The events read leave the queue. With `IRF_WAIT` the call waits with interrupts on; Break ends the program, as it does in `CON_IN`.

#### C

`unsigned in_read(struct in_event *buf, unsigned max, unsigned flags, unsigned *done)`: 0 and the events read (`done` may be 0), or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1203"></a>
### $1203 IN_FLUSH: throw away the events waiting

#### Entry

X `$1203`.

#### Exit

Carry clear. A the events thrown away.

#### Errors

`E_NOTFOUND`: no program has the device open; `E_BUSY`: another program has.

#### Side effects

The queue is empty. The count of lost events (`ISB_LOST`) is kept.

#### C

`unsigned in_flush(unsigned *thrown)`: 0 and how many (`thrown` may be 0), or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1204"></a>
### $1204 IN_STATUS: the input device's state

#### Entry

X `$1204`. A/Y a pointer to a block (`ISB_`) whose first word is its room, 2 bytes at least:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `ISB_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `ISB_OWNER` | the owner's process ID, 0 for none |
| 4 | 2 | `ISB_KINDS` | the kinds enabled (`INK_`), 0 when no one has it open |
| 6 | 2 | `ISB_WAITING` | events waiting |
| 8 | 2 | `ISB_LOST` | events lost to a full queue since the open (it stops at 65,535) |
| 10 | 1 | `ISB_DEVICES` | the card's `DEVICES`: bit 0 a keyboard, 1 a mouse, 2 a gamepad |
| 11 | 1 | `ISB_PADS` | the card's `PADS`: bit n, gamepad n connected |
| 12 | 1 | `ISB_MODS` | the modifiers held now |
| 13 | 1 | `ISB_MBUTTONS` | the mouse's buttons now |
| 14 | 1 | `ISB_GAME` | the game port's buttons now (bits 0-2) |
| 15 | 1 | `ISB_FLAGS` | `ISF_TAKEN` `$01`: the owner opened with `INO_TAKE` |
| 16 | 4 | `ISB_PADDLES` | the four paddles now, 0-255 each |

#### Exit

Carry clear, A 0. The block filled with as much as its room holds (at most `ISB_SIZE`, 20 bytes), `ISB_LEN` the bytes filled.

#### Errors

`E_BADARG`: a room under 2.

#### Side effects

None. Any program may ask, whether or not it, or anyone, has the device open. (OODOS 2.13) The owner, the kinds, the
events waiting and lost and `ISF_TAKEN` are those of the caller's terminal; from COM1's terminal they are 0.

#### C

`unsigned in_status(struct in_status *s)`: `s->len` set to the room first; 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1205"></a>
### $1205 IN_ENABLE: the kinds of event wanted

#### Entry

X `$1205`. A the kinds (`INK_` bits).

#### Exit

Carry clear. A the kinds now enabled.

#### Errors

`E_BADARG`: a bit outside `INK_ALL`. `E_NOTFOUND`: no program has the device open; `E_BUSY`: another program has.

#### Side effects

A kind turned on has its state taken as it is now, so that its first event is a change; a kind turned off makes no more events (those already queued stay). The console's keys are untouched: they come whether or not `INK_KEY` is on. `INK_SOUND` brings the sound card's events only while the owner also holds the sound card; turned on, the card's events from before are thrown away. A program started by the shell's `&` waits here as at [`IN_OPEN`](#os-1200), if it asks for one of those kinds (OODOS 2.4).

#### C

`unsigned in_enable(unsigned kinds, unsigned *now)`: 0 and the kinds now (`now` may be 0), or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1206"></a>
### $1206 IN_CONFIG: the keyboard's repeat, layout, lights and Caps Lock, the mouse's mode

#### Entry

X `$1206`. A/Y a pointer to a block (`ICB_`): `ICB_WHICH` says which settings to set; a field it doesn't name is not set, whatever it holds, though every field must be in range, named or not (0 is always in range):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `ICB_LEN` | the block's length: 12 or more; 14 (`ICB_SIZE`, interface 3) to set or read Caps Lock |
| 2 | 2 | `ICB_WHICH` | `ICW_REPEAT` `$01`, `ICW_LAYOUT` `$02`, `ICW_LEDS` `$04`, `ICW_MOUSE` `$08` (the mode and both limits), and from interface 3 `ICW_CAPS` `$10` (Caps Lock, `ICB_CAPS`); 0 to read the settings only |
| 4 | 1 | `ICB_REPEAT` | bits 0-3 the rate, a repeat every (n + 1) x 33 ms; 4-5 the delay before it, (n + 1) x 250 ms |
| 5 | 1 | `ICB_LAYOUT` | the keyboard's layout, 0-15 (0 US English): the card's numbering |
| 6 | 1 | `ICB_LEDS` | the keyboard's lights: bit 0 Num Lock, 1 Caps Lock, 2 Scroll Lock (on a USB card whose firmware has Caps Lock, Caps Lock's light is the card's: bit 1 is kept and given back, but lights nothing) |
| 7 | 1 | `ICB_MOUSE` | bit 0: absolute, `IE_X` and `IE_Y` the position within the limits; else relative |
| 8 | 2 | `ICB_MAXX` | absolute mode's limits |
| 10 | 2 | `ICB_MAXY` |  |
| 12 | 1 | `ICB_CAPS` | (interface 3; a block of 14 bytes) Caps Lock: `ICC_ON` `$01` on, 0 off. Filled with `ICC_NONE` `$80` when the card can neither read nor set it (its firmware has no Caps Lock). Checked only when `ICW_CAPS` names it (bits 0 and 7 only), so a 2.0 program rebuilt with the longer struct, which never set it, isn't refused |
| 13 | 1 | | reserved, 0 |

#### Exit

Carry clear, A 0. What `ICB_WHICH` named is set, then every field filled with the setting now: 12 bytes, or 14 with `ICB_CAPS` if the block has them (an OODOS before interface 3 fills 12 and leaves `ICB_CAPS` as it was).

#### Errors

`E_BADARG`: the block's length, a bit outside the `ICW_` ones, `ICW_CAPS` in a block shorter than 14, or a field out of range (`ICB_CAPS`, when `ICW_CAPS` names it, with a bit but 0 and 7): nothing is set. `E_NODEV` (interface 3): `ICW_CAPS` on a USB card whose firmware has no Caps Lock (firmware 1.2, the current card's, among them): nothing is set. `E_NOTFOUND`: no program has the device open; `E_BUSY`: another program has.

#### Side effects

The settings last until the close or the owner's end, when the open's are put back, Caps Lock among them. Caps Lock, where there is one, is the card's own, toggled by its key. On a USB card whose firmware has Caps Lock (firmware 1.1, its feature bit 0; the card is `$B2`, kits `oo2/0.11` to `oo2/0.13`) the card drives Caps Lock's light from that state, and `ICW_CAPS` sets it (letters then come as capitals or not, to the console and in `IEF_CHAR`); on a card whose firmware hasn't (an unversioned card, firmware 1.0, or firmware 1.2, the current card's, kit `oo2/0.14`, which keeps no Caps Lock: letters come as typed) the lights are only lights, nothing sets it, and `ICW_CAPS` answers `E_NODEV`. A program finds the call by the input group's interface version, 3 or more in `OS_VERSION`'s table (`>=`), and the card's Caps Lock by `ICB_CAPS` read back (`ICC_NONE`: the firmware has none). Pause stays Break, its NMI untouched.

#### C

`unsigned in_config(struct in_config *c)`: `c->which` and the fields it names set first; 0 and the settings in `*c`, or the error. From interface 3 the struct has `caps` (and a reserved byte), and the wrapper passes its 14 bytes.

#### Since

OODOS 2.0

Caps Lock (`ICW_CAPS`, `ICB_CAPS`, `ICC_ON`, `ICC_NONE`): OODOS 2.1, the input group's interface 3.

#### Status

**built**

<a id="os-1207"></a>
### $1207 IN_WAIT: wait for an event, or a time

#### Entry

X `$1207`. A the most milliseconds to wait, 0 to 65,535; 0 doesn't wait.

#### Exit

Carry clear. A the events waiting in the queue, 1 or more, as soon as one is there; or 0 if the time passed first. The
events stay in the queue: [`IN_READ`](#os-1202) takes them, and says what came.

#### Errors

`E_NOTFOUND`: no program has the device open; `E_BUSY`: another has.

#### Side effects

The call waits with interrupts on, asleep: the program uses no CPU until the USB card's interrupt puts an event in
the queue (a key, a move of the mouse, its buttons or wheel, the game port, a gamepad, a device; the sound card's
events too, for an owner that asked for them) or the time passes. It comes back within a tick (10 ms) of the time.
Break ends the program, as it does in `IN_READ`.

For a program that has other work at set times as well as input to wait for: an editor's blinking cursor, a clock,
an animation's next frame. One that waits for nothing but input reads with `IN_READ`'s `IRF_WAIT`; one that waits
for nothing but the time, with [`TM_SLEEP`](#os-1304). A program detects the call by `OS_IFACE_IN` 4 or more in
`OS_VERSION`'s table, or by its `E_NOFUNC` on an earlier OODOS.

#### C

`unsigned in_wait(unsigned ms, unsigned *waiting)`: 0 and the events waiting, 0 if the time passed (`waiting` may be
0), or the error.

#### Since

OODOS 2.7

#### Status

**built**

## Group $13: timing

The milliseconds and the ticks since the machine started, a sleep, and the serial card's VIA's timer 1 for a program
to drive itself ([chapter 7](07-devices.md#timing)). The date and time are group `$00`'s (`OS_TIME_GET`). Interface
version 1.

<a id="os-1300"></a>
### $1300 TM_OPEN: own the VIA's timer 1

#### Entry

X `$1300`. A `TM_T1` (1).

#### Exit

Carry clear, A 0. Timer 1 is the caller's: it may write the VIA's `T1CL`, `T1CH`, `T1LL` and `T1LH` and `ACR`'s bits 7-6 (the rest of `ACR` kept as it reads it), and poll `IFR`'s timer 1 flag (bit 6), at `$F86040` on.

#### Errors

`E_BADARG`: another timer. `E_NODEV`: no serial card. `E_BUSY`: a program has it, the caller included.

#### Side effects

`ACR`'s bits 7-6 and the latches are saved, to be put back; timer 1's interrupt is turned off. A program never writes `IER`: timer 1 is polled.

#### C

`unsigned tm_open(unsigned timer)`: 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1301"></a>
### $1301 TM_CLOSE: give timer 1 back

#### Entry

X `$1301`. A `TM_T1`.

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG`: another timer. `E_NOTFOUND`: no program has it; `E_BUSY`: another has.

#### Side effects

`ACR`'s bits 7-6 and the latches put back as the open found them, the flag cleared, the interrupt off. OODOS does the same when the owner ends.

#### C

`unsigned tm_close(unsigned timer)`: 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1302"></a>
### $1302 TM_MS: the milliseconds since the machine started

#### Entry

X `$1302`.

#### Exit

Carry clear. A the count's low word, X its high: the north bridge's millisecond counter, as the kernel's mirror has it (the clock of every event's `IE_TIME`).

#### Errors

None.

#### Side effects

None. No open is needed.

#### C

`unsigned long tm_ms(void)`.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1303"></a>
### $1303 TM_TICKS: the kernel's ticks since the machine started

#### Entry

X `$1303`.

#### Exit

Carry clear. A the count's low word, X its high. A tick is `TIB_TICKMS` milliseconds (`TM_INFO`).

#### Errors

None.

#### Side effects

None. No open is needed.

#### C

`unsigned long tm_ticks(void)`.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1304"></a>
### $1304 TM_SLEEP: wait

#### Entry

X `$1304`. A the milliseconds to wait, 0-65,535.

#### Exit

Carry clear, A 0, when at least that long has passed by `TM_MS`.

#### Errors

None.

#### Side effects

The program waits with interrupts on; Break ends it, as in `CON_IN`. No open is needed. From OODOS 2.3 the wait
uses no CPU until the tick before its end, so other programs run meanwhile; with none ready it ends within about a
millisecond of its time, and with others running, within about a tick.

#### C

`unsigned tm_sleep(unsigned ms)`: 0.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1305"></a>
### $1305 TM_INFO: the clocks' rates and timer 1's owner

#### Entry

X `$1305`. A/Y a pointer to a block (`TIB_`) whose first word is its room, 2 bytes at least:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `TIB_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `TIB_TICKMS` | the kernel's tick, in milliseconds |
| 4 | 4 | `TIB_VIAHZ` | the VIA's clock, in Hz: what its timers count |
| 8 | 2 | `TIB_T1OWNER` | timer 1's owner's process ID, 0 for none |

#### Exit

Carry clear, A 0. The block filled with as much as its room holds (at most `TIB_SIZE`, 10 bytes).

#### Errors

`E_BADARG`: a room under 2.

#### Side effects

None.

#### C

`unsigned tm_info(struct tm_info *t)`: `t->len` set to the room first; 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

## Group $14: serial

COM2, the serial card's second port, for a program to own ([chapter 7](07-devices.md#serial)); COM1 is the
console's. Interface version 1.

<a id="os-1400"></a>
### $1400 SIO_OPEN: own a serial port

#### Entry

X `$1400`. A the port: `SIO_COM2` (2).

#### Exit

Carry clear, A 0. The port is the caller's, at 9,600 baud, 8 data bits, no parity, 1 stop bit, no flow control; DTR and RTS asserted; its buffer empty.

#### Errors

`E_BUSY`: `SIO_COM1` (the console's), or COM2 a program has, the caller included, or (OODOS 2.14) the debug channel holds ([`DBG_CONFIG`](#os-0602)'s `DBG_COM2`). `E_BADARG`: any other number. `E_NODEV`: no serial card.

#### Side effects

The UART's format, divisor and modem lines are saved, to be put back. Bytes are received by COM2's interrupt into OODOS's buffer from here.

#### C

`unsigned sio_open(unsigned port)`: 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1401"></a>
### $1401 SIO_CLOSE: give a serial port back

#### Entry

X `$1401`. A the port.

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG`: a port that isn't one; `E_BUSY`: COM1 (the console's), or COM2 another program has or (OODOS 2.14) the debug channel holds; `E_NOTFOUND`: COM2, which no program has open.

#### Side effects

First the bytes `SIO_WRITE` queued go (the call waits for them, and with `SIO_FLOW_RTS` for CTS; Break meanwhile ends the program, which closes the port). Then the port's interrupt off, its FIFOs emptied, its format, divisor and modem lines as the open found them; the bytes received and waiting thrown away. OODOS does the same when the owner ends, giving what was queued up to a second without progress to go.

#### C

`unsigned sio_close(unsigned port)`: 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1402"></a>
### $1402 SIO_CONFIG: a port's speed, format and flow control

#### Entry

X `$1402`. A/Y a pointer to a block (`SCB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SCB_LEN` | the block's length: `SCB_SIZE` (12) or more |
| 2 | 2 | `SCB_PORT` | `SIO_COM2` |
| 4 | 4 | `SCB_BAUD` | 50, 75, 110, 150, 300, 600, 1,200, 2,400, 4,800, 9,600, 19,200, 38,400, 57,600 or 115,200 |
| 8 | 1 | `SCB_BITS` | data bits, 5-8 |
| 9 | 1 | `SCB_PARITY` | `SIO_PAR_NONE` 0, `ODD` 1, `EVEN` 2, `MARK` 3, `SPACE` 4 |
| 10 | 1 | `SCB_STOP` | stop bits, 1 or 2 (2 with 5 data bits is 1.5) |
| 11 | 1 | `SCB_FLOW` | `SIO_FLOW_NONE` 0; `SIO_FLOW_RTS` 1: OODOS drops RTS while its buffer is full, and sends only while CTS is asserted |

#### Exit

Carry clear, A 0. The port set so.

#### Errors

`E_BADARG`: the block's length, or any field out of range: nothing is set. `E_BADARG`: a port that isn't one; `E_BUSY`: COM1 (the console's), or COM2 another program has or (OODOS 2.14) the debug channel holds; `E_NOTFOUND`: COM2, which no program has open.

#### Side effects

Bytes already received stay in the buffer.

#### C

`unsigned sio_config(struct sio_config *c)`: `c->len` set first; 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1403"></a>
### $1403 SIO_READ: bytes received

#### Entry

X `$1403`. A/Y a pointer to a block (`SRB_`):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SRB_LEN` | the block's length: `SRB_SIZE` (14) or more |
| 2 | 2 | `SRB_PORT` | `SIO_COM2` |
| 4 | 2 | `SRB_FLAGS` | `SIO_READ`: `SRF_WAIT` (`$0001`), wait until there is a byte; `SIO_WRITE`: 0 |
| 6 | 4 | `SRB_BUF` | the bytes, within one bank |
| 10 | 2 | `SRB_COUNT` | the bytes to move |
| 12 | 2 | `SRB_DONE` | out: the bytes moved |

#### Exit

Carry clear. Up to `SRB_COUNT` bytes in the buffer, the oldest first; A and `SRB_DONE` the bytes read (0 if none had come and `SRF_WAIT` wasn't asked for).

#### Errors

`E_BADARG`: the block's length, or a flag other than `SRF_WAIT`. `E_BADARG`: a port that isn't one; `E_BUSY`: COM1 (the console's), or COM2 another program has or (OODOS 2.14) the debug channel holds; `E_NOTFOUND`: COM2, which no program has open.

#### Side effects

With `SRF_WAIT` the call waits with interrupts on; Break ends the program. A buffer that was full takes bytes from the UART again (and RTS is asserted again, with flow control).

#### C

`unsigned sio_read(unsigned port, void *buf, unsigned count, unsigned flags, unsigned *done)`: 0 and the bytes read (`done` may be 0), or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1404"></a>
### $1404 SIO_WRITE: bytes sent

#### Entry

X `$1404`. A/Y a pointer to a block (`SRB_`), its flags 0:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SRB_LEN` | the block's length: `SRB_SIZE` (14) or more |
| 2 | 2 | `SRB_PORT` | `SIO_COM2` |
| 4 | 2 | `SRB_FLAGS` | `SIO_READ`: `SRF_WAIT` (`$0001`), wait until there is a byte; `SIO_WRITE`: 0 |
| 6 | 4 | `SRB_BUF` | the bytes, within one bank |
| 10 | 2 | `SRB_COUNT` | the bytes to move |
| 12 | 2 | `SRB_DONE` | out: the bytes moved |

#### Exit

Carry clear. A and `SRB_DONE` the bytes written: all of them. They are queued for sending when the call returns; `SIO_CONFIG`, `SIO_CLOSE` and the program's end wait for them to go first.

#### Errors

`E_BADARG`: the block's length, or flags not 0. `E_BADARG`: a port that isn't one; `E_BUSY`: COM1 (the console's), or COM2 another program has or (OODOS 2.14) the debug channel holds; `E_NOTFOUND`: COM2, which no program has open.

#### Side effects

While OODOS's transmit buffer is full (and with `SIO_FLOW_RTS` while CTS holds the bytes back), the call waits for room, using no CPU; Break ends the program.

#### C

`unsigned sio_write(unsigned port, const void *buf, unsigned count, unsigned *done)`: 0 and the bytes written (`done` may be 0), or the error.

#### Since

OODOS 2.0

#### Status

**built**

<a id="os-1405"></a>
### $1405 SIO_STATUS: a port's bytes waiting, line errors and modem lines

#### Entry

X `$1405`. A/Y a pointer to a block (`SSB_`) whose first word is its room, 4 bytes at least:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `SSB_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `SSB_PORT` | in: `SIO_COM2` |
| 4 | 2 | `SSB_WAITING` | bytes received, waiting to be read |
| 6 | 1 | `SSB_ERRORS` | line errors since the last `SIO_STATUS`: `SSE_OVERRUN` `$02` a byte lost in the UART, `SSE_PARITY` `$04`, `SSE_FRAMING` `$08`, `SSE_BREAK` `$10` |
| 7 | 1 | `SSB_MSR` | the modem lines now: the UART's MSR (bit 4 CTS, 5 DSR, 6 RI, 7 DCD) |
| 8 | 1 | `SSB_LSR` | the line now: the UART's LSR |
| 9 | 1 | `SSB_FLAGS` | `SSF_HELD` `$01`: OODOS's buffer is full, the UART holding the rest until the program reads |

#### Exit

Carry clear, A 0. The block filled with as much as its room holds (at most `SSB_SIZE`, 10 bytes).

#### Errors

`E_BADARG`: a room under 4. `E_BADARG`: a port that isn't one; `E_BUSY`: COM1 (the console's), or COM2 another program has or (OODOS 2.14) the debug channel holds; `E_NOTFOUND`: COM2, which no program has open.

#### Side effects

The line errors are cleared: each is reported once.

#### C

`unsigned sio_status(struct sio_status *s)`: `s->len` and `s->port` set first; 0, or the error.

#### Since

OODOS 2.0

#### Status

**built**

## Group $15: the OO-AP

The OO-AP, the OO-2's math card, for one program at a time ([chapter 7](07-devices.md#the-oo-ap)). There is no call
per operation: the program that holds the card drives its scalar registers itself, at the address `AP_OPEN` gives.
Interface version 1 (OODOS 2.14); 2 (OODOS 2.18) adds `AP_ALLOC` to `AP_DIRECT`, the card's jobs and its direct mode
([chapter 7](07-devices.md#the-oo-aps-jobs-and-direct-mode)).

Every call from `AP_ALLOC` on is the holder's alone: from a program that doesn't hold the card, `E_NOTFOUND` if no
one does, `E_BUSY` if another does. A block too short for its call (its first word, its length) is `E_BADARG`. A
program's threads take turns in these calls: one waits while another's runs. A refusal of the card's (a status in
its reply) is `E_BADARG` unless the entry says otherwise, with the card's status in the block where it has a place;
the card's memory full is `E_NOMEM`, and the card not answering, or its protocol failing, `E_IO`. Memory the caller
names (a buffer, records, an overlay) must be its own and below `$F00000`, else `E_BADARG`.

<a id="os-1500"></a>
### $1500 AP_INFO: the card, its firmware and who holds it

#### Entry

X `$1500`. A/Y a pointer to a block (`APB_`) whose first word is its room, 2 bytes at least:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APB_LEN` | in: the room; out: the bytes filled |
| 2 | 2 | `APB_FLAGS` | `APF_CARD` `$0001`: an OO-AP whose firmware this OODOS drives is fitted; `APF_HELD` `$0002`: a program holds it; `APF_MINE` `$0004`: the caller does |
| 4 | 2 | `APB_OWNER` | the process ID of the program holding it, 0 none |
| 6 | 1 | `APB_ID` | module 5's ID byte: `$51` for the OO-AP, `$FF` with no card |
| 7 | 1 | `APB_STATUS` | the card's `STATUS` register now (0 with no OO-AP) |
| 8 | 2 | `APB_FWVER` | its firmware's version, the host contract it implements: major, then minor (`DP_FWVER`; 0 with no OO-AP) |
| 10 | 2 | `APB_FWBUILD` | its build (`DP_FWBUILD`) |
| 12 | 8 | `APB_FEATURES` | `DP_FEATURES`: bytes 0-1 the protocol's, 2-7 the card's |
| 20 | 4 | `APB_REGS` | its registers' address, as `AP_OPEN` gives it; 0 without `APF_CARD` |
| 24 | 2 | `APB_HOST` | the host contract this OODOS drives, major then minor, card or none |

#### Exit

Carry clear, A 0. The block filled with as much as its room holds (at most `APB_SIZE`, 26 bytes). With an OO-AP
fitted whose firmware OODOS doesn't drive, `APB_STATUS`, `APB_FWVER`, `APB_FWBUILD` and `APB_FEATURES` are filled and
`APF_CARD` is clear.

#### Errors

`E_BADARG`: a room under 2.

#### Side effects

None. Any program may call it; no open is needed.

#### C

`unsigned ap_info(struct ap_info *b)`: `b->len` set first; 0, or the error.

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-1501"></a>
### $1501 AP_OPEN: take the card

#### Entry

X `$1501`. A the mode: `APM_ROUND` `$10` for nearest-even rounding (clear: MBF's, GW-BASIC's arithmetic), and
`APM_SINGLE` `$80` for every result rounded to 24 bits; the other bits 0.

#### Exit

Carry clear. A the low word of the card's registers' address, X its high byte (`$F85000`). The card is the caller's:
its scalar unit reset, R0-R7, `OPBUF` and `TEXT` zero, `FMT` and `REGSEL` 0, `CONTROL` RUN and the mode.

#### Errors

`E_BADARG`: a bit that isn't a mode's. `E_BUSY`: a program holds the card, the caller included. `E_NODEV`: no OO-AP,
or firmware whose `DP_FWVER` major isn't the host contract's this OODOS drives, or whose minor is less. `E_IO`: the
card failed its check: its firmware never ready, its microcode not up, `OPBUF` not holding what was written, a known
sum or divide by zero answered wrong, or a command that never finished.

#### Side effects

The card is checked and cleared before it is given. It stays the caller's until `AP_CLOSE` or its end.

#### C

`unsigned ap_open(unsigned mode, volatile unsigned char **regs)`: `*regs` the registers, or 0; 0, or the error.

#### Since

OODOS 2.14

#### Status

**built**

<a id="os-1502"></a>
### $1502 AP_CLOSE: give the card back

#### Entry

X `$1502`. A 0.

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG`: A not 0. `E_NOTFOUND`: no program holds the card. `E_BUSY`: another does.

#### Side effects

The scalar unit reset, R0-R7, `OPBUF` and `TEXT` zeroed, `CONTROL` `$02` (RUN alone): nothing the program left
reaches the next. (OODOS 2.18) Before that a transfer's DMA is stopped, the card's rings are emptied and a direct run
stopped, every direct-mode program is freed with the vector registers cleared, every handle is freed, the overlay bank
is emptied, and no batch is kept for a poll. OODOS does the same when the holder ends, however it ends.

#### C

`unsigned ap_close(void)`: 0, or the error.

#### Since

OODOS 2.14

#### Status

**built**
<a id="os-1503"></a>
### $1503 AP_ALLOC: vector memory for a handle

#### Entry

X `$1503`. A/Y a pointer to a block (`APA_`, 8 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APA_LEN` | 8 |
| 2 | 4 | `APA_BYTES` | in: the bytes wanted, 1 on; out: the bytes given, rounded up to the card's slot (8 bytes) |
| 6 | 2 | `APA_FLAGS` | reserved, 0 |

#### Exit

Carry clear. A the handle, 1-255: the card's own number for it, as a job's record names it. Its bytes are zero.

#### Errors

`E_BADARG`: a flag set, 0 bytes, or the card's refusal. `E_FULL`: the holder has `AP_HANDLES` (255) already.
`E_NOMEM`: the card's memory hasn't the room.

#### Side effects

The handle is the holder's until `AP_FREE`, `AP_CLOSE` or its end.

#### C

`unsigned ap_alloc(struct ap_alloc *b, unsigned *handle)`: `b->len` 8; 0 and the handle, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-1504"></a>
### $1504 AP_FREE: free a handle

#### Entry

X `$1504`. A a handle of the holder's.

#### Exit

Carry clear, A 0.

#### Errors

`E_BADARG`: not a handle of the holder's. `E_BUSY`: a direct-mode program names it (free the program first).

#### Side effects

Its memory is the card's again.

#### C

`unsigned ap_free(unsigned handle)`: 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-1505"></a>
### $1505 AP_WRITE: bytes into a handle

#### Entry

X `$1505`. A/Y a pointer to a block (`APX_`, 16 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APX_LEN` | 16 |
| 2 | 2 | `APX_HANDLE` | a handle of the holder's |
| 4 | 4 | `APX_BUF` | the caller's memory (24 bits; +7 0) |
| 8 | 4 | `APX_OFFSET` | where in the handle, in bytes |
| 12 | 4 | `APX_LENGTH` | how many bytes, 1 on |

#### Exit

Carry clear, A 0: the bytes are in the handle.

#### Errors

`E_BADARG`: not a handle of the holder's, memory not the caller's, 0 bytes, or past the handle's end (the card's
refusal). `E_IO`: the transfer stalled or the card failed it.

#### Side effects

By DMA on channel 4, in pieces of up to 64 KB; the caller waits, and other programs run meanwhile.

#### C

`unsigned ap_write(const struct ap_xfer *b)`: `b->len` 16; 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-1506"></a>
### $1506 AP_READ: a handle's bytes into memory

#### Entry

X `$1506`. A/Y a pointer to an `APX_` block, as [`AP_WRITE`](#os-1505)'s: `APX_BUF` where the bytes go.

#### Exit

Carry clear, A 0: the bytes are in the caller's memory.

#### Errors

As `AP_WRITE`'s.

#### Side effects

As `AP_WRITE`'s.

#### C

`unsigned ap_read(const struct ap_xfer *b)`: `b->len` 16; 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-1507"></a>
### $1507 AP_UCLOAD: a microcode overlay from memory

#### Entry

X `$1507`. A/Y a pointer to a block (`APU_`, 16 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APU_LEN` | 16 |
| 2 | 2 | `APU_FLAGS` | `APU_EMPTY` `$0001`: no file, the overlay bank emptied; the rest 0 |
| 4 | 4 | `APU_DATA` | the `.MC` file in the caller's memory (24 bits; +7 0); `AP_UCFLOAD`: a file handle |
| 8 | 4 | `APU_LENGTH` | in: its bytes (`AP_UCFLOAD`: 0 to the file's end); out: the bytes the transfer moved |
| 12 | 1 | `APU_STATUS` | out: the card's status, 0 or why it refused the overlay |
| 13 | 1 | `APU_REASON` | out: the card's reason with `E_DATA` or `E_UCNEED` (the host contract's `OOAP_UR_`), else 0 |
| 14 | 2 | `APU_RES` | reserved, 0 |

#### Exit

Carry clear, A 0: the overlay is the card's, its operations (`$80` on) ready for jobs; `APU_STATUS` and `APU_REASON`
0.

#### Errors

`E_BADARG`: a flag not `APU_EMPTY`, memory not the caller's, or the card refused the overlay, its status and reason
in the block (a damaged file is `E_DATA` with its reason, a CRC's 5). `E_IO`: the transfer stalled.

#### Side effects

The overlay bank is emptied first, and stays empty if the overlay is refused. It is the holder's until `AP_CLOSE`
or its end, or the next load.

#### C

`unsigned ap_ucload(struct ap_ucload *b)`: `b->len` 16; 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-1508"></a>
### $1508 AP_UCFLOAD: a microcode overlay from a file

#### Entry

X `$1508`. A/Y a pointer to an `APU_` block, as [`AP_UCLOAD`](#os-1507)'s but `APU_FLAGS` 0 (`APU_EMPTY` too is `E_BADARG` here), `APU_DATA` a file handle of the caller's
open for reading: its bytes from its position, `APU_LENGTH` of them (0: to its end). The file may be one inside the
program's own bundle (`NAME.APP/OVERLAY.MC`).

#### Exit

As `AP_UCLOAD`'s. The file's position is after the bytes read.

#### Errors

As `AP_UCLOAD`'s; and the file's: not a handle the caller has open (`E_NOTFOUND`), a folder's handle (`E_ISDIR`), not
open for reading, no bytes from its position or fewer than `APU_LENGTH` there
(`E_BADARG`), a read error (`E_IO`).

#### Side effects

As `AP_UCLOAD`'s. The file's bytes go straight to the card, through no buffer of the caller's.

#### C

`unsigned ap_ucfload(struct ap_ucload *b)`: `b->len` 16; 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-1509"></a>
### $1509 AP_JOB: one job

#### Entry

X `$1509`. A/Y a pointer to a block (`APJ_`, 60 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APJ_LEN` | 60 |
| 2 | 2 | `APJ_FLAGS` | `APJF_NOWAIT` `$0001`: back once it is sent; `APJF_POLL` `$0002`: send nothing, the results of the job or batch sent with `APJF_NOWAIT`, if it is done |
| 4 | 2 | `APJ_STATUS` | out: the card's status: 0, an exception (`OOAP_E_OVF` to `OOAP_E_OPERR`), or a refusal (`OOAP_E_BADJOB`, `OOAP_E_NOUCODE`, `DP_E_HANDLE`, `DP_E_RANGE`) |
| 6 | 2 | `APJ_DONE` | out: the elements done |
| 8 | 2 | `APJ_FIRST` | out: the first exception's element, `$FFFF` none |
| 10 | 2 | `APJ_INDEX` | out: the record the results are from; `AP_JOB`'s 0 |
| 12 | 4 | `APJ_RES` | reserved, 0 |
| 16 | 44 | `APJ_REC` | the `JOB` record (the host contract's, `AP_JOBLEN` bytes), its handles the holder's |

#### Exit

Carry clear. A 0: the job is done and its results are in the block. With `APJF_NOWAIT`, A 0 and nothing filled yet.
With `APJF_POLL`, A 1 while it still runs; 0 and the results once it is done.

#### Errors

`E_BADARG`: without `APJF_POLL`, a flag other than `APJF_NOWAIT` (with `APJF_POLL` the others are not looked at).
`E_NOJOB`: `APJF_POLL` with nothing sent, or its results already taken. `E_IO`: no reply in 10
seconds (`APJ_STATUS` `$FF`); the card is then reset (its rings emptied, its memory, handles, programs and overlay
kept), so nothing late of the job's counts as the next call's. A job the card refuses is not an error: its status says why.

#### Side effects

A job or batch still running from `APJF_NOWAIT` is waited for first (any call but a poll does so). Its results are
kept for `APJF_POLL` until a poll takes them, the next `AP_JOB` or `AP_BATCH` that isn't a poll, or `AP_CLOSE`.

#### C

`unsigned ap_job(struct ap_job *b, unsigned *running)`: `b->len` 60; 0 and `*running` (1 while a poll finds it
running), or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-150a"></a>
### $150A AP_BATCH: jobs in order, with a write before and a read after

#### Entry

X `$150A`. A/Y a pointer to a block (`APQ_`, 52 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APQ_LEN` | 52 |
| 2 | 2 | `APQ_FLAGS` | `APJF_NOWAIT`, `APJF_POLL`, as `AP_JOB`'s |
| 4 | 8 | `APQ_STATUS`, `APQ_DONE`, `APQ_FIRST`, `APQ_INDEX` | out: as `AP_JOB`'s, from the first record whose status isn't 0, or the last; `APQ_INDEX` which (0 on) |
| 12 | 2 | `APQ_N` | the records, 1-`AP_BATCH_MAX` (16) |
| 14 | 2 | `APQ_RES` | reserved, 0 |
| 16 | 4 | `APQ_RECS` | the records, `AP_JOBLEN` (44) bytes each, in the caller's memory (24 bits; +19 0) |
| 20 | 16 | `APQ_IN` | an `APX_` block, written before the jobs (its `APX_LEN` 0: none; else 16, any other `E_BADARG`) |
| 36 | 16 | `APQ_OUT` | an `APX_` block, read after the last (its `APX_LEN` 0: none; else 16, any other `E_BADARG`) |

#### Exit

As `AP_JOB`'s. The jobs run in order, each seeing the one before; the read is done after the last has replied.

#### Errors

As `AP_JOB`'s; and `E_BADARG` for `APQ_N` 0 or over 16, or records not the caller's memory. A write or read refused
is its error, as `AP_WRITE`'s and `AP_READ`'s, with the jobs' results in the block.

#### Side effects

As `AP_JOB`'s.

#### C

`unsigned ap_batch(struct ap_batch *b, unsigned *running)`: `b->len` 52; as `ap_job`.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-150b"></a>
### $150B AP_FLOAD: a file's bytes into a handle

#### Entry

X `$150B`. A/Y a pointer to a block (`APL_`, 16 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APL_LEN` | 16 |
| 2 | 2 | `APL_HANDLE` | a handle of the holder's |
| 4 | 2 | `APL_FILE` | a file handle of the caller's, open for reading: its bytes from its position |
| 6 | 2 | `APL_FLAGS` | reserved, 0 |
| 8 | 4 | `APL_OFFSET` | where in the handle, in bytes |
| 12 | 4 | `APL_LENGTH` | in: how many bytes (0: to the file's end); out: the bytes loaded |

#### Exit

Carry clear, A 0: the bytes are in the handle. The file's position is after them.

#### Errors

`E_BADARG`: a flag set, not a handle of the holder's, past the handle's end, or no bytes from the file's position or
fewer than asked. The file's other checks are as [`VID_FLOAD`](#os-100d)'s: `E_NOTFOUND` (not a handle the caller has
open), `E_ISDIR` (a folder's handle). `E_IO`: a read error, or the transfer stalled.

#### Side effects

The file's bytes go straight to the card by DMA, through no buffer of the caller's.

#### C

`unsigned ap_fload(struct ap_fload *b)`: `b->len` 16; 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-150c"></a>
### $150C AP_PROG: define or free a direct-mode program

#### Entry

X `$150C`. A/Y a pointer to a block (`APP_`, 14 bytes):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `APP_LEN` | 14 |
| 2 | 2 | `APP_FLAGS` | `APPF_FREE` `$0001`: free `APP_PROG`, not define; the rest 0 |
| 4 | 2 | `APP_PROG` | with `APPF_FREE`: the program, 1-31, or 0 for all |
| 6 | 4 | `APP_REC` | a definition: the card's `PROG_DEF` arguments (its program at +0, its steps from +4), in the caller's memory (24 bits; +9 0) |
| 10 | 2 | `APP_RECLEN` | their bytes, 4-252 |
| 12 | 2 | `APP_STATUS` | out: the card's status, 0 or why it refused |

#### Exit

Carry clear, A 0: the program is the card's, for `DRUN` (or gone, with `APPF_FREE`).

#### Errors

`E_BADARG`: a flag not `APPF_FREE`, a length out of range, memory not the caller's, or the card's refusal, its status
in `APP_STATUS`.

#### Side effects

The holder's programs are freed by `AP_CLOSE` and its end.

#### C

`unsigned ap_prog(struct ap_prog *b)`: `b->len` 14; 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**

<a id="os-150d"></a>
### $150D AP_DIRECT: the direct registers the holder's

#### Entry

X `$150D`. A 0.

#### Exit

Carry clear. A the low word of the card's registers' address, X its high byte (`$F85000`, as `AP_OPEN` gives). The
direct mode's registers (`DWIN`, `+$30`-`+$3F`, and `DIN` to `DCTL`, `+$60`-`+$7A`; `+$40`-`+$5F` between them is `TEXT`, the scalar unit's) are the holder's to drive until `AP_CLOSE`.

#### Errors

`E_BADARG`: A not 0.

#### Side effects

None on the card. Its threads take turns on the registers ([chapter 7](07-devices.md#the-oo-aps-jobs-and-direct-mode)).

#### C

`unsigned ap_direct(volatile unsigned char **regs)`: `*regs` the registers, or 0; 0, or the error.

#### Since

OODOS 2.18

#### Status

**built**
