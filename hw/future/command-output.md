# Tidier output from the system's commands #

A design for OODOS 2.9: what `VER`, `INFO` and `STATUS` print, laid out the way the owner sketched on 2026-12-12
(a label, a colon and a value on each line; details indented two spaces; a blank line between groups), and the rules
that the rest of the commands follow when they are tidied the same way afterwards. The owner's rule for anything a
user sees is **mockups first**: the owner picks from the finished screens below before anything is built. So this
note is mostly those screens, exact to the character, 80 columns wide. **Decided** (the owner, 2026-12-12): every
recommendation in [section 6](#6-questions-for-the-owner) taken; built in 2.9.

Written 2026-12-12 against oodos `main` at `6065e7c` (2.8 beta build 53, the shell 9), with `feat/cmds-rest` at
`f6533da` (2.8's shell-programs milestone 3, not merged: INFO becomes a program there) and ooe-6502 at `cb8fd0e28`
(the gate's build, the kit `oo2/0.11`, whose ROM BIOS is 0.11; the owner's card in the Mac app has 0.12). What
"today" quotes was measured headless on the emulator by a scratch test on the oo2 rig, nothing committed
([how](#how-today-was-measured)). Sizes and times for the work are estimates and say so.

**The short version.**

- **The shell is named OOShell** (the owner, 2026-12-12). `VER` says `OOShell 11` where it says `the shell 9` today;
  [section 2](#2-the-name-ooshell) lists every place the name appears and which of them change.
- **VER** prints OODOS's version, the ROM BIOS's and OOShell's on three lines, then the interface groups by number,
  **name** and version, **in two columns** (core groups left, device groups right): 9 lines in all.
- **INFO** prints the entry's name, then one `Label: value` line each for kind, size (or entries), type, creator,
  flags and dates. **Attributes** (the attribute stream: named items of extra data kept beside a file) appear only
  when there are any, one line an item with its tag, what OOFS calls it, and its size. A pattern gives each match's
  block, a blank line between.
- **STATUS** prints uptime (`up 1 day, 13:14`), programs and memory. **`STATUS -v`** adds the seconds, the
  interrupts and the keys lost. ^T at the prompt says the plain three lines.
- **Values line up in one column per command** (recommended over a single space after each label), dates stay
  `yyyy-mm-dd hh:mm:ss`, and every line is plain ASCII under 80 columns, so the screen, COM1 and a file redirected
  with `>` get the very same bytes.
- **VER's form is one of 2.0's frozen version reports.** Changing it is a change, not growth; the owner's yes of
  2026-12-12 is the word for it, and freeze-2.0.md records it ([section 4](#4-the-freeze)). Programs read the
  versions from `OS_VERSION`, which doesn't change.
- **One milestone, one candidate card** for the owner to try in the Mac app: about 2 days' work (estimate), about
  0.7 KB more in the shell and 0.4 KB more in `INFO.816` (estimates).

## Today ##

Each command's output now, quoted exactly from COM1 (every line ends CR LF; the screen shows the same text). The
emulator's kit has ROM BIOS 0.11; a real card or the Mac app says 0.12.

**VER** is built into the shell (`oodos2/shell/cmds.c`, `c_ver`), and stays built in: it reports the shell's own
version ([shell-programs.md, section 3](shell-programs.md#3-which-commands-stay-built-in)).

```
SYSTEM:/> VER
OODOS 2.8 beta build 53; ROM BIOS 0.11; the shell 9
Interfaces: $00 5, $01 4, $02 2, $03 2, $04 3, $10 2, $11 2, $12 4, $13 1, $14 1
```

**STATUS** is built in too (`cmds.c`'s `c_status`, which calls `shell.c`'s `sh_status`, the same lines ^T says at
the prompt). It takes no switch: `STATUS -v` today prints the same three lines and ignores the `-v`.

```
SYSTEM:/> STATUS
Status: up 6332 ms, 120 ticks; IRQs: 0 spurious, 0 unclaimed
Keys: 0 lost to a full queue; programs: 1 running
Memory: 14834 KB free; bank 0's pool 57088 bytes free
```

**INFO** is built in on `main` (`cmds.c`'s `c_info`). On `feat/cmds-rest`, 2.8's milestone 3, it becomes a program,
`SYSTEM:/System/Commands/INFO.816` from `oodos2/cmds/info.c`, with the same lines, and it takes a pattern there
(each match in the folder's order). That branch is another builder's and isn't touched here: **the 2.9 work lands
wherever INFO lives then** (the program, if milestone 3 is merged by then, as planned).

```
SYSTEM:/> INFO WORK/NOTICE.TXT
NOTICE.TXT: a file, 196 bytes; type TEXT, creator none
  flags: none
  created 2026-12-12 13:55:34; modified 2026-12-12 13:55:34
  attributes: 0 bytes
SYSTEM:/> INFO WORK
WORK: a folder, 1 entry
  flags: none
  created 2026-12-12 13:59:30; modified 2026-12-12 13:59:32
  attributes: 0 bytes
SYSTEM:/> INFO /System/Commands/TOOL.APP
TOOL.APP: a bundle, 1 entry
  flags: bundle
  created 2026-12-12 13:55:34; modified 2026-12-12 13:55:34
  attributes: 0 bytes
SYSTEM:/> INFO /
(the root): a folder, 2 entries
  flags: none
  created 2026-12-04 12:00:00; modified 2026-12-12 13:59:30
  attributes: 0 bytes
SYSTEM:/> INFO /System/Commands/*.816
INFO: /System/Commands/*.816: not found
```

(The last is `main`'s built-in, which takes no pattern; `feat/cmds-rest`'s program lists each match.)

**Redirected,** the output is the same bytes: `VER > WORK/V.TXT`, then `TYPE WORK/V.TXT`, gives back the two lines
above, CR LF and all.

What today's forms get wrong, against the owner's sketches:

- **Everything on a line or two.** VER's interfaces are ten numbers on one line with nothing to say what `$03` is;
  STATUS mixes uptime, interrupts, keys and programs across lines in no order a reader would look for them.
- **Uptime in milliseconds and ticks,** which nobody reads as a time. (They also disagree: 6,332 ms against 120 ticks
  of 10 ms just after boot, as the ticks start some 5 seconds after the millisecond counter; measured, and harmless,
  but a reason not to show both.)
- **INFO's flags are separated by spaces,** and one flag, `custom icon`, has a space in it: `flags: locked custom
  icon` can't be read back unambiguously.
- **INFO's `attributes: 0 bytes`** is on every entry, though almost none have any, and when one has, it says how many
  bytes the stream takes, not what is in it.

### The owner's two notes ###

**"What are these interfaces?"** Each is a group of system calls, and its number is the group's interface version:
it goes up each time the group gains a call, a flag or a field, so a program can check for what it needs
([the Programmer's Guide, chapter 1](../../docs/oodos2-programmers-guide/01-the-system-call.md#function-numbers)).
The names, from that chapter's table: `$00` the system (versions, time, status, exit), `$01` the console, `$02`
memory, `$03` files, `$04` processes, `$10` video, `$11` sound, `$12` input (keyboard, mouse, gamepads, game port),
`$13` timing, `$14` serial (COM2). `$05`-`$0F` and `$15` on are reserved; a group with version 0 isn't there and isn't
listed.

**"What is the difference between Flags and Attributes?"** **Flags** are six on/off switches in the file's catalog
record: `locked`, `hidden`, `system`, `bundle`, `custom icon`, `archived`. **Attributes** are the file's *attribute
stream*: a separate, usually empty, store of named items of extra data beside the file's contents, each a four-letter
tag and a value. OOFS names some tags itself (`ICON` a custom icon, `CMNT` a comment, `PREV` a preview, `BKUP` the
backup date; OODOS adds `CPMF` for a CP/M file's f1'-f4' bits); any other tag is an application's own. Programs
read and write them with `FS_AGET`, `FS_ASET`, `FS_ADEL` and `FS_ANEXT`
([chapter 5](../../docs/oodos2-programmers-guide/05-files.md)). So INFO shows the items' names and sizes, as the
owner decided, and leaves the line out when there are none.

## 1. The mockups ##

Each block is the finished output, exact to the character, as it appears on the screen, on COM1 and in a file. The
figures in them (builds, sizes, dates) are examples; the forms are what is proposed. Where there is a real choice,
both are shown and one is recommended. No line passes column 79.

### VER ###

**Recommended: two columns,** core groups (`$00`-`$04`) on the left and device groups (`$10`-`$14`) on the right,
each group's number, name and version. 9 lines; the interfaces take 6.

```
OODOS 2.9 build 58
ROM BIOS 0.12
OOShell 11

Interfaces:
  $00 System     5      $10 Video      2
  $01 Console    4      $11 Sound      2
  $02 Memory     2      $12 Input      4
  $03 Files      2      $13 Timing     1
  $04 Processes  3      $14 Serial     1
```

**The other choice: one column,** 14 lines. Easier to read down, but a quarter of the screen for ten numbers.

```
OODOS 2.9 build 58
ROM BIOS 0.12
OOShell 11

Interfaces:
  $00 System     5
  $01 Console    4
  $02 Memory     2
  $03 Files      2
  $04 Processes  3
  $10 Video      2
  $11 Sound      2
  $12 Input      4
  $13 Timing     1
  $14 Serial     1
```

How it reads in other builds:

- **A beta:** `OODOS 2.9 beta build 57` on the first line, as today. **A patch release:** `OODOS 2.9.1 build 60`.
- **The first line is the banner's first line,** word for word, as today; so it stays `OODOS 2.9 build 58`, not
  `OODOS: 2.9 ...` with a label.
- **The three version lines aren't aligned** (`OOShell 11`, not `OOShell   11`): they read as names with versions,
  and the first must match the banner.
- **Growth:** a new core group (`$05`) goes at the bottom of the left column and a new device group (`$15`) at the
  bottom of the right; when one column is longer, the other is left short. Names come from a table in the shell; a
  group the table doesn't name yet shows as `$15 (group)` rather than nothing. Versions are right-aligned in two
  characters, ready for 10 and more.

### INFO ###

The order is the owner's: name; kind; size (a file) or entries (a folder or a bundle); type and creator (a file or a
bundle); flags; the dates; then attributes if there are any. Flags are listed with commas; `none` when none is set.

**A file, recommended (values aligned):**

```
NOTICE.TXT:
  Kind:        file
  Size:        388 bytes
  Type:        TEXT
  Creator:     none
  Flags:       none
  Created:     2026-12-11 13:39:56
  Modified:    2026-12-11 13:39:56
```

**The other choice, one space after each label,** as the owner's sketch has most lines (with the colon added to
`Created` and `Modified`, which the sketch left off):

```
NOTICE.TXT:
  Kind: file
  Size: 388 bytes
  Type: TEXT
  Creator: none
  Flags: none
  Created: 2026-12-11 13:39:56
  Modified: 2026-12-11 13:39:56
```

**A file with attributes:** one line an item, its tag, OOFS's name for it when the tag is one of OOFS's (or OODOS's
`CPMF`, "CP/M bits"), and the value's size; an application's own tag (`edit`, here) has no name. The sizes are each
value's bytes, right-aligned; what the whole stream takes on the volume (its header and each item's 8-byte head, 52
bytes more here) isn't shown. Flags here also show the comma list.

```
LETTER.TXT:
  Kind:        file
  Size:        2310 bytes
  Type:        TEXT
  Creator:     OOED
  Flags:       locked, archived
  Created:     2026-12-11 13:39:56
  Modified:    2026-12-12 09:02:14
  Attributes:  BKUP  backup date   4 bytes
               CMNT  comment      31 bytes
               edit                6 bytes
```

**A folder:** no size, type or creator (a plain folder has none), its entries counted.

```
WORK:
  Kind:        folder
  Entries:     3
  Flags:       none
  Created:     2026-12-11 13:40:02
  Modified:    2026-12-12 09:02:14
```

**A bundle:** a folder the system runs as a program; its type and creator shown, as a file's are (the card's bundles
have none set today: `tools/mksyscard.py` only flags them).

```
EDIT.APP:
  Kind:        bundle
  Entries:     4
  Type:        none
  Creator:     none
  Flags:       bundle
  Created:     2026-12-11 13:39:50
  Modified:    2026-12-11 13:39:50
```

**A volume's root:** named as the volume, `SYSTEM:/`, rather than today's `(the root):`.

```
SYSTEM:/
  Kind:        folder
  Entries:     2
  Flags:       none
  Created:     2026-12-04 12:00:00
  Modified:    2026-12-12 13:59:30
```

**A pattern matching several files** (with the prompts, to show where the blank lines fall): each match's block in
the folder's order, one blank line between blocks, none after the last. A size of one says `1 byte`.

```
SYSTEM:/> INFO WORK/*.TXT
LETTER.TXT:
  Kind:        file
  Size:        2310 bytes
  Type:        TEXT
  Creator:     OOED
  Flags:       locked, archived
  Created:     2026-12-11 13:39:56
  Modified:    2026-12-12 09:02:14
  Attributes:  BKUP  backup date   4 bytes
               CMNT  comment      31 bytes
               edit                6 bytes

NOTICE.TXT:
  Kind:        file
  Size:        388 bytes
  Type:        TEXT
  Creator:     none
  Flags:       none
  Created:     2026-12-11 13:39:56
  Modified:    2026-12-11 13:39:56

X.TXT:
  Kind:        file
  Size:        1 byte
  Type:        TEXT
  Creator:     none
  Flags:       none
  Created:     2026-12-12 08:15:00
  Modified:    2026-12-12 08:15:00
SYSTEM:/>
```

**Dates, the other choice:** written out with the weekday. Friendlier to read; but longer, not the form `DATE`
prints, and it doesn't sort as text. **Recommended: keep `yyyy-mm-dd hh:mm:ss`,** as `DATE`, `DIR` and today's INFO
have it. A date that isn't set (a volume made with no clock) says `none`.

```
NOTICE.TXT:
  Kind:        file
  Size:        388 bytes
  Type:        TEXT
  Creator:     none
  Flags:       none
  Created:     Fri 11 Dec 2026 13:39:56
  Modified:    Fri 11 Dec 2026 13:39:56
```

Errors don't change: `INFO: WORK/X.TXT: not found`, `INFO: what? (HELP says how)`.

### STATUS ###

**Plain, recommended (values aligned):** uptime, programs, memory.

```
Status:    up 1 day, 13:14
Programs:  1 running
Memory:    14849 KB free; bank 0's pool 57088 bytes free
```

**The other choice, one space after each label,** the owner's sketch as it is:

```
Status: up 1 day, 13:14
Programs: 1 running
Memory: 14849 KB free; bank 0's pool 57088 bytes free
```

**`STATUS -v`:** the same three lines with the uptime's seconds, then a blank line and the counts a user only needs
when something is wrong. Everything else `OS_STATUS` returns is in these lines; its raw milliseconds and ticks
aren't shown (they are what the uptime is made from, and they disagree by the seconds before the tick starts, which
would only puzzle).

```
Status:    up 1 day, 13:14:07
Programs:  1 running
Memory:    14849 KB free; bank 0's pool 57088 bytes free

IRQs:      0 spurious, 0 unclaimed
Keys:      0 lost to a full queue
```

**The uptime's forms:** under a day `h:mm` (`up 0:00` just after boot, `up 13:14`); from a day, `1 day, 13:14`,
`12 days, 4:05`. `-v` adds `:ss`. Two more examples:

```
Status:    up 0:00
Programs:  1 running
Memory:    14834 KB free; bank 0's pool 57088 bytes free
```

```
Status:    up 12 days, 4:05
Programs:  3 running
Memory:    13210 KB free; bank 0's pool 55808 bytes free
```

**^T** at the prompt says the plain three lines, then the prompt and the line typed so far again, as today.

**Past 49 days.** `OS_STATUS`'s milliseconds are 32 bits and wrap after 49 days, 17:02:47. The ticks, also 32 bits
at 100 a second, last 497 days and stay within seconds of the milliseconds, so the shell can tell how many times the
milliseconds have wrapped and add them back: no change to the kernel, right for 497 days. **Recommended** over adding
a seconds field to `OS_STATUS` (a growth of the system group, which would also do, but isn't needed).

### On COM1, and in a file ###

**Identical.** Every line above is ASCII (`$20`-`$7E`), ends CR LF, and carries no escape sequence, no colour and no
character past column 79; nothing is drawn by moving the cursor. So a terminal on COM1 shows exactly the screen's
text, and `>` writes exactly those bytes:

```
SYSTEM:/> VER > V.TXT
SYSTEM:/> TYPE V.TXT
OODOS 2.9 build 58
ROM BIOS 0.12
OOShell 11

Interfaces:
  $00 System     5      $10 Video      2
  $01 Console    4      $11 Sound      2
  $02 Memory     2      $12 Input      4
  $03 Files      2      $13 Timing     1
  $04 Processes  3      $14 Serial     1
SYSTEM:/>
```

The same holds for `INFO ... > FILE` and `STATUS -v > FILE`.

## 2. The name OOShell ##

The owner's decision (2026-12-12): the shell is **OOShell**. The rule proposed for where the name goes: **OOShell
where the shell is named as a product, with or without its version; "the shell" stays as the ordinary noun in
prose** ("the shell runs Startup"). Every place today's text names it, and what happens:

| Where | Today | 2.9 |
|---|---|---|
| `VER` (`oodos2/shell/cmds.c`, `c_ver`) | `; the shell 9` | `OOShell 11`, its own line |
| User's Guide, chapter 3, `VER`'s entry (output and example) | `the shell 9` | the new form, `OOShell 11` |
| User's Guide, chapter 3, CLS's and CLEAR's "Since" | `OODOS 2.8 (the shell 8)` | `OODOS 2.8 (OOShell 8)` |
| User's Guide, chapter 3, MOUNT's "Since" | `the shell's version 6`, `7` | `OOShell 6`, `OOShell 7` |
| User's Guide, chapter 1 (Tab) and chapter 2 (jobs) | `the shell's version 4`, `5` | `OOShell 4`, `OOShell 5` |
| User's Guide, README and chapter 1's first mention | "the shell" | "OOShell, the shell" once, then "the shell" |
| HELP (`SYSTEM:/System/Help/OODOS.HLP`) | made from the User's Guide | follows it: nothing of its own to change |
| The kernel's banner | doesn't name the shell (measured) | unchanged; its first line is VER's first line |
| The kernel's messages (`OODOS: no shell`, `OODOS: the shell faulted`) | the noun | unchanged |
| The shell's own messages (`shell: SYSTEM.OOF mounted again as SYSTEM:`) | `shell:` | unchanged: the prefix is the program's file name, `SHELL.816`, as `INFO:` is `INFO.816`'s |
| `/System/SHELL.816` | the file | unchanged: a frozen name |
| The default Startup's comment (`tools/mksyscard.py`) | "the commands the shell runs at boot" | unchanged: the noun |
| oodos's tests (`test/oo2/test_oo2_shell.cpp`, VER's case) | `the shell 9` | the new form |
| freeze-2.0.md, "The version reports" | `the shell 3` | the change recorded (section 4) |
| Code comments (`shell.h`'s `SH_VERSION` history and others) | "the shell 8" | left as they are: history |
| ooe-6502's web test (`apps/web/ui/e2e/oo2/keys.spec.ts`) | checks its pinned 2.2 card's `the shell 4` | changes only when that card moves to 2.9, in ooe-6502 |

## 3. The common rules ##

For VER, INFO and STATUS now, and for every command's output when it is tidied later, so each later command needs
only its own mockups for what the rules don't settle.

1. **`Label: value`,** one fact a line. The label is a capitalised word or two (`Kind`, `Created`), then a colon.
   Values are lower-case words (`file`, `none`, `running`) unless they are names, codes or numbers.
2. **One value column per command,** fixed: two spaces past the longest label the command can print (INFO: column 15,
   from `Attributes:`; STATUS: column 11, from `Programs:`), so a block doesn't shift when an optional line appears.
   A value that runs to more lines continues at the same column.
3. **The subject first,** unindented, ending with a colon when lines about it follow (`NOTICE.TXT:`); its lines
   indented two spaces. A command about the system as a whole (STATUS) has no subject line.
4. **A blank line between groups,** none before the first line or after the last (the prompt follows at once).
5. **`none`** for a field that is always there but empty (`Flags: none`, `Creator: none`); **no line at all** for an
   optional extra that isn't there (`Attributes`).
6. **Lists with commas** (`locked, archived`), never spaces, since items may hold spaces.
7. **Units:** a file's size in bytes (`388 bytes`); memory free in KB of 1,024 bytes (`14849 KB`), the pool in
   bytes, as the owner's sketch; no thousands separators. A count's word agrees with it: `1 byte`, `2 bytes`,
   `1 day`, `12 days`, `1 entry` (in sentences; a label's value is the bare number, `Entries: 1`).
8. **Dates and times:** `yyyy-mm-dd hh:mm:ss`, 24-hour; a time span `h:mm` or `N days, h:mm` (`:ss` when asked for
   detail); `none` for a date not set.
9. **Numbers in hex** with `$` and upper-case digits (`$03`), as the books write them.
10. **No line past column 79.** The one exception is a name too long to fit (OOFS allows 255 characters), which runs
    on and wraps rather than being cut.
11. **ASCII only,** `$20`-`$7E`, lines ended CR LF, no escape sequences, no colour, no cursor movement: the screen,
    COM1 and a redirected file get identical bytes.
12. **Plain by default, `-v` for detail:** the plain form is what a user needs day to day; `-v` adds what is for
    finding a fault. No other switch for verbosity.
13. **Errors keep their form,** `COMMAND: what: why` on the errors stream; the rules here are for output.

**Afterwards,** in the order a user meets them (each with its own mockups first, the owner's rule): `DIR` (its size
column isn't aligned today: `ASM.816                         392  X816` above `COPY.816                        16139
X816`, measured), `MOUNT`'s list, `JOBS`, `DATE` and `TIME`, `TREE`, and the kernel's own banner and its console's ^T
status (`oodos2/kernel/boot.s`, in assembly, used when there is no shell).

## 4. The freeze ##

Checked against [freeze-2.0.md](freeze-2.0.md) and AGENTS.md's 2.0 section.

- **VER's form is frozen.** freeze-2.0.md's "The version reports" covers "the shell's `VER`" with its line `OODOS 2.0
  build 16; ROM BIOS m.n; the shell 3` and the interfaces line. The new layout and the name are a **change** to a
  covered report, not growth, so they need the owner's word, named, with why. **What:** VER's two lines become the
  layout above; "the shell" becomes "OOShell". **Why:** VER is for a person to read, and the one-line form doesn't
  say what the groups are. **Who could break:** a program or script that runs `VER > FILE` and reads the file.
  None is known in any of the repos; a program gets the versions from `OS_VERSION`, which doesn't change, and the
  books already say to. The banner's first line, also frozen, doesn't change. The owner said yes on 2026-12-12; the
  build adds the change to freeze-2.0.md's version reports, dated, and to the User's Guide.
- **`STATUS -v` is growth:** a new switch, which the rules allow with the shell's version raised (to 11, or the
  next free number when this lands).
- **INFO's and STATUS's words** are messages, which the freeze doesn't cover ("the shell's sentences, which a program
  doesn't read"); their errors keep their words and numbers. The shell-programs promise of "the same output" was for
  2.8's move into programs and ends with this design.
- **No call, block or error changes.** Uptime past 49 days needs no kernel change (section 1).

## 5. The work ##

### Where it lands ###

- **VER and STATUS:** `oodos2/shell/cmds.c` (`c_ver`, `c_status`) and `shell.c` (`sh_status`, ^T's too), with a
  small helper for a label padded to the command's column. The group names are a table of ten in the shell.
- **INFO:** `oodos2/cmds/info.c` (the program from 2.8's milestone 3, once merged), its `show` rewritten, and a loop
  of `fs_anext` for the attribute items, with OOFS's five tag names.
- **The books:** the User's Guide's entries for VER, INFO and STATUS (Forms gains `STATUS [-v]`; Output and Examples
  rewritten to the mockups), the name changes of section 2, and freeze-2.0.md's record. HELP's pages follow from the
  guide at the card's build.

### Size and time ###

All estimates, to be measured when built:

- **The shell:** about 0.7 KB more (the names table and VER's layout about 0.3 KB, the uptime's arithmetic and `-v`
  about 0.3 KB, the padding helper 0.1 KB): about 3 pages more in use in every shell running, against the 43 pages
  milestone 3 frees.
- **`INFO.816`:** about 0.4 KB more (the attribute loop and names, the new layout): 1 to 2 pages in use, only while
  INFO runs.
- **Speed:** nothing a user would notice. INFO makes one more call a file only when it has attributes (the
  catalog's `attr_length` says whether to look).
- **Work:** about 2 days: half a day for the code, a day for the tests and the books, half a day for the candidate
  card and its run in the Mac app.

### Tests ###

Each compares the output with the agreed text, whole, with only the figures that vary (dates, uptime, memory free,
build and ROM numbers) matched by form rather than value. No size, count or time is pinned.

- **VER** (`test_oo2_shell.cpp`): the 9 lines, with the build's version and the kit's ROM; the existing case changed.
- **STATUS, STATUS -v and ^T:** the 3, 6 and 3 lines, by form.
- **The uptime's forms:** the shell's uptime function compiled for the host, as the editor's undo log is
  (`test/oo2/host/`), given 0 ms, 59:59, a day, 2 days, and milliseconds wrapped once against the ticks: the cases a
  real fault could hide in (plurals, the day boundary, the wrap), which no emulator run reaches.
- **INFO:** a file, a folder, a bundle, the root and a pattern of three; and a file with items, set up by a test
  program on the test card (a small `ATTR.816` in `test/oo2/progs` that sets `BKUP`, `CMNT` and an application's tag
  with `fs_aset`), its lines in the stream's order.
- **COM1, the screen and a file:** VER and `INFO` of one file typed on the USB keyboard and on COM1, and redirected
  to a file read back, all three the same text.
- **The docs check:** the User's Guide's examples.

### Milestones ###

1. **One milestone:** VER, STATUS (with `-v` and ^T), INFO, the name, the books and the tests; the branch's check
   (`tools/check.sh changed`, and oobasic's suites at that commit if anything it types changes); then a candidate
   card the owner tries in the Mac app before it is merged.
2. **Afterwards,** one command at a time from section 3's list, each its own mockups first, then the same steps.

## 6. Questions for the owner ##

1. **VER's interfaces in two columns,** core left and devices right, each with its name? *Recommended: two columns*
   (9 lines against 14).
2. **Values aligned in one column per command,** rather than one space after each label? *Recommended: aligned*:
   INFO's dates, sizes and flags read down a column, and adding an attribute line doesn't shift the rest. (Either
   way `Created:` and `Modified:` gain the colon the sketch left off.)
3. **Dates** as `yyyy-mm-dd hh:mm:ss`, rather than `Fri 11 Dec 2026 13:39:56`? *Recommended: as today*, the form
   DATE and DIR print, and it sorts.
4. **INFO's attributes** as one line an item (tag, OOFS's name for it, the value's bytes), rather than the stream's
   total? *Recommended: one line an item*, as decided; a comment's text isn't shown (a later `-v` could).
5. **INFO of a root** named as the volume (`SYSTEM:/`), and a bundle's type and creator shown as a file's?
   *Recommended: yes to both.*
6. **STATUS -v** adds the seconds, IRQs and keys, and not the raw milliseconds and ticks? *Recommended: yes.*
7. **Uptime past 49 days** worked out in the shell from the ticks, with no kernel change? *Recommended: yes.*
8. **Where "OOShell" goes:** VER, the guides wherever the shell is named as a product or with its version, and
   nowhere the word is the ordinary noun; the shell's message prefix stays `shell:` (its file's name)?
   *Recommended: yes, as section 2's table.*
9. **VER's change to a frozen report:** recorded in freeze-2.0.md as the owner's of 2026-12-12, with programs pointed
   at `OS_VERSION`? *Recommended: yes.*
10. **The common rules** of section 3, for every command tidied after these three? *Recommended: yes.*
11. **One milestone in 2.9,** one candidate card, then the other commands one at a time? *Recommended: yes.*

### How today was measured ###

A scratch test (not committed) on the oo2 rig (`test/oo2`, `test_oo2_shell.cpp`'s fixture), built against the
gate's ooe-6502 build (`cb8fd0e28`, kit `oo2/0.11`) with oodos `main` at `6065e7c`, booting `syscard.img`: each
command typed on the USB keyboard or COM1 and COM1's bytes and the screen's text read until the next prompt. `WORK`
was made and `/System/Startup` copied into it as `NOTICE.TXT` for INFO. DIR's line in section 3 is from the same run.
`feat/cmds-rest`'s INFO was read from its source at `f6533da`, not run.

### The owner's answers (2026-12-12) ###

The owner took every recommendation above: VER's interfaces in two columns with names; values aligned in one column
per command; ISO dates; INFO's attributes one line per item, the line left out when there are none; a root named by
its volume and a bundle's type and creator shown; `STATUS -v` adding the seconds, IRQs and keys; uptime past 49 days
worked out in the shell from the ticks; "OOShell" as in section 2, the `shell:` prefix kept; VER's change recorded in
freeze-2.0.md; the common rules for every command tidied later; one milestone in 2.9 with one candidate card, then the
other commands one at a time, mockups first.
