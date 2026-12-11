# Stage S8: the shell #

What stage S8 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s8-shell` (2026-12-04; the owner said
to start it that day). It builds on S7's loader and processes ([s7-loader.md](s7-loader.md)), S6's file group
([s6-oofs.md](s6-oofs.md)), the clock ([s-rtc.md](s-rtc.md)) and the USB keyboard ([s-usbkbd.md](s-usbkbd.md)), and
follows D6 (the shell, paths, the system volume) with the owner's decision of 2026-12-04 on what `SYSTEM:` is
([D6](oodos2.md#d6-the-shell-the-loader-and-the-users-view)). Each choice D1-D14 and that decision didn't settle is
marked **PROPOSED**, with a recommendation; they are gathered at the end. S8 is `OS_BUILD` 8: the books' entries say
"Since OODOS 2.0-dev build 8". The user's book begins here: the
[OODOS 2.x User's Guide](../../docs/oodos2-users-guide/README.md).

**The short version.**

- **The card** stays FAT: `BOOT.BIN`, `OOFS.BIN` and `SYSTEM.OOF`, an OOFS volume in a file (the owner's decision).
  `make -C oodos2 card` builds one (`tools/mksyscard.py`, by `mkfs.oofs` and `oofs cp`).
- **The boot:** the kernel mounts `SYSTEM.OOF` as `SYSTEM:`, runs `SYSTEM:/System/SHELL.816` with
  `SYSTEM:/System/Startup` as its command line, and runs the shell again whenever it ends. Without a system volume or
  a shell it says why and waits at its **console** (P1).
- **The shell** (`oodos2/shell/`, C, vbcc `-O0`, a `.816` of about 23 KB): a prompt with the current folder; a line
  editor with history; 18 built-ins (`CD COPY DATE DELETE DIR ECHO EXIT HELP INFO MKDIR MONITOR MOUNT RENAME SETTYPE
  STATUS TIME TYPE VER`); programs and bundles by name from the current folder, then `SYSTEM:/System/Commands`; how a
  program ended, said; errors in words. No command needed a file of its own in `/System/Commands` (P13).
- **Startup:** one command a line, `;` comments.
- **Three calls** in group `$00` (its interface version 3): `OS_STATUS` (`$0004`), `OS_NOTICE` (`$0005`),
  `OS_MONITOR` (`$0006`) (P8).
- **^R and the OO2P path** stay only in a **debugging kernel** (`make DEBUG=1`), which S2-S7's tests boot; S7's
  `START.816` is gone (P2). (Build 9 removed both: "S8's follow-up", below.)
- **A bug of S7's link script found and fixed:** vlink placed vbcc's pseudo-registers after the BSS, not at the
  direct page's 0 (below).

## What was built ##

| Where | What |
|---|---|
| `oodos2/kernel/run.s` | `sys_start`: `SYSTEM.OOF` mounted, the shell run and run again, its folder kept; `sys_mount`; the reasons said |
| `oodos2/kernel/boot.s` | step 7 the system, step 8 the kernel's console (`k_console`) |
| `oodos2/kernel/oscall.s` | `OS_STATUS`, `OS_NOTICE`, `OS_MONITOR`; `k_leave` (sync, say, `BIOS_MONITOR`); Break's type-ahead flush and the two-Break timing across the shell's restart (`brk_note`, `k_brk2`); `prog_run` under `K_DEBUG` |
| `oodos2/kernel/kbd.s` | `k_kflush`: the key queue emptied |
| `oodos2/kernel/kernel.inc`, `Makefile` | `OS_BUILD` 8, `PF_SHELL`, `K_DEBUG` (`make DEBUG=1`) |
| `oodos2/fs/ld.c`, `fs.c`, `fs.h` | S7's `LDF_FIRSTVOL` (^R's first volume) removed |
| `oodos2/include/os.inc`, `os.h`, `oodos2/lib/os.c` | the three calls, `struct os_status` (`STB_`), `OS_IFACE_SYS` 3; their wrappers |
| `oodos2/shell/shell.c`, `cmds.c`, `shell.h` | the shell: the prompt, the editor, the search, Startup; the built-ins' table and code (`cmds.c`, the far code segment) |
| `oodos2/lib/prog816.cmd`, `crt816.s` | the pseudo-registers linked at 0; a data segment always there (`--dbr data`) |
| `oodos2/Makefile`, `tools/mksyscard.py` | `make card`; the card builder |
| `tools/toolchain/build.sh` | `prog816` takes a `.h` beside the sources |
| `test/oo2/test_oo2_shell.cpp`, `progs/startup.txt` | S8's test; the earlier tests updated for the debugging kernel and build 8 |
| `docs/oodos2-users-guide/`, `docs/templates/shell-command.md`, `docs/tools/check_docs.py` | the User's Guide; the `sh-` entries, checked against `cmds.c`'s table |

## The boot ##

The ROM loads `BOOT.BIN`; the kernel's steps 1-6 are S2-S7's (the banner, memory, the tick, the cache, the keyboard,
`OOFS.BIN`). Then:

7. **The system** (`sys_start`). Without `OOFS.BIN`: "OODOS: no file calls (no OOFS.BIN): no system volume and no
   shell", and step 8. Otherwise `FS_MOUNT` of `SYSTEM.OOF` (a path on the card's FAT side) as `SYSTEM`, read-write;
   "System: SYSTEM.OOF mounted as SYSTEM:"; the kernel's own current folder `SYSTEM:/`. (Mounted already, as when
   Return at the console tries again, is fine.) Then the shell is loaded as process 2 with the kernel's folder, the
   record marked `PF_SHELL`, its command line the first time `SYSTEM:/System/Startup`, and started. When it ends the
   kernel copies its current volume and folder back to its own record, so the next shell starts where the last one
   was, and:
   - ended by exit (`EXIT`, or `main` returning): run it again, with no command line;
   - ended by Break: "OODOS: Break (another within a second: the ROM's monitor)", or, a second Break within a second
     of the first, to the monitor; else run it again;
   - ended by a fault: "OODOS: the shell faulted", and step 8 (a shell that faults at once would loop);
   - not loaded: "OODOS: SYSTEM:/System/SHELL.816 can't be run: error n", and step 8.
8. **The kernel's console** (`k_console`, P1): "OODOS: no shell. Return tries again, ^T gives the status, Break twice
   the monitor." Keys are echoed; Return runs step 7 again; ^T says the status; Break twice within a second leaves for
   the ROM's monitor. The debugging kernel's line ends "^R runs 02:0000." instead, and ^R starts S4's image there.

The kernel speaks for the shell only when it faults or is stopped by Break (P7). A program the shell runs is its
child: the kernel says nothing for it, the shell does.

## The shell ##

A `.816` like any program: `shell.c` (about 7.7 KB of code) and `cmds.c` (7.4 KB, linked as the second code
segment, a bank of its own), constants 3.2 KB, BSS 13 KB (its buffers are static: a 4 KB file buffer, the script's
4 KB, 8 lines of history). Its command line, if any, names a script it runs before its first prompt: Startup at boot.

**Before each prompt** it calls `OS_NOTICE` (the kernel's kept reports: an unclaimed IRQ, a card change), `FS_SYNC`
(S4's P4, S5's P4: the shell flushes at its prompt), finds its folder (`PROC_CWD`) and, if `SYSTEM` isn't mounted any
more, mounts `SYSTEM.OOF` again (P10); a folder whose volume went is replaced by `SYSTEM:/`.

**The prompt** is the folder's path and `> `: `SYSTEM:/> `, `APPS:/BIN> `.

**The line editor** (P16): printable characters to 255; Backspace or DEL; ^U or ^X the line; ^P and ^N (or a
terminal's ESC [ A and ESC [ B) through the last 8 lines; ^T the status, then the prompt and the line again; ^C drops
the line; CR or LF ends it (an LF straight after CR is dropped). The USB keyboard's Caps Lock is on from power-up, so
its letters come as capitals; names are taken in either case.

**A command** is split at its first space: a `;` at the line's start or after a space ends it (a comment). The name
is looked for among the built-ins first, then: a volume's name alone (`APPS:`) is a `CD`; anything else is a program.

**Programs (P4).** A name with no `:` or `/` is looked for in the current folder, then in
`SYSTEM:/System/Commands/`; in each as it is, then with `.816`, then with `.APP`. What is found is run if it is a
bundle (a folder flagged one), or a file named `.816` or of type `X816`; a folder that isn't a bundle, or a document,
is passed over. A path is tried as it is, with the same three endings, and not searched for. `PROC_RUN` runs it with
the rest of the line; the shell then says, by `PW_`:

- exit code 0: nothing; another: `NAME: exit code n`;
- Break: `NAME: ended by Break`; a fault: `NAME: ended by a fault (BRK or COP)`;
- not run: `NAME: no such command or program`, or the loader's error in words (`not a program OODOS runs`).

**The built-ins** are the User's Guide's chapter 3, one entry each, which `check_docs.py` holds to `cmds.c`'s table.
Everything D6 lists is there (`DIR TYPE COPY RENAME DELETE MKDIR CD MOUNT INFO SETTYPE`), with `DATE` and `TIME` (the
clock's P10, P11), `STATUS` (S3's P12), `VER`, `HELP`, `ECHO` (for Startup's messages), `EXIT [code]` and
`MONITOR`. `REBOOT` isn't (P12; build 9 added it). `MOUNT` takes fs.md's form (P14): alone, the volumes; `MOUNT NAME: FILE [/RO]`;
`MOUNT NAME: /D` to unmount. `COPY` copies a file's bytes, then its type and creator; into a folder it keeps the name.
`TYPE` shows LF-ended lines as lines and stops on ^C, checked between 4 KB pieces.

**Errors** are said in words, one for each `E_` code, after what failed: `TYPE: NOPE: not found`. A code past the
table is said as `error n`. The table is the User's Guide's chapter 2.

**Break** in a built-in, or at the prompt, ends the shell itself; the kernel runs it again (above).

## Startup ##

`SYSTEM:/System/Startup`, a text file the shell reads at boot: **one command a line, as typed at the prompt; a `;`
at a line's start or after a space starts a comment; blank lines ignored; CR, LF or both end a line; 255 characters
a line at most (a longer one is said and skipped); its first 4095 bytes read.** It runs once a boot: a shell started
again after Break or `EXIT` gets no command line. `EXIT` in it ends that shell, and the kernel starts one without it.
The card builder's default is comments only, with a `MOUNT` as the example.

## The card ##

The owner's decision of 2026-12-04 (D6): the card is FAT, `BOOT.BIN`, `OOFS.BIN` and `SYSTEM.OOF`; further OOFS
images on it are further volumes, mounted by Startup; no partition map until after 2.0 (noted in
[fs.md's open questions](fs.md#open-questions)); `SYSTEM.OOF` built on a host by `mkfs.oofs` and `oofs cp`.

`tools/mksyscard.py` makes the card: `SYSTEM.OOF` by `mkfs.oofs` (2 MB, 1 KB blocks, 2 KB nodes, labelled `System`,
its creation time fixed), then `oofs`: `mkdir -p System/Commands`, the shell (`X816`), Startup (`TEXT`), each
`--command` (a file `X816`, a folder copied and flagged a bundle); then `tools/mkcard.py`'s FAT image with the three
files and each `--file`. `oofs cp` dates files as written, so two cards from the same inputs differ in those dates
only. `make -C oodos2 card` builds the release kernel, `OOFS.BIN` and the shell (Docker, the toolchain's image),
`mkfs.oofs` and `oofs` with the host's cc from oofs at the tests' `OOFS_PIN` (by `git archive` from `OOFS_REPO`),
then runs it: `oodos2/build/card/oodos2.img`. The test card (`syscard.img`) adds `ASM.816` and a bundle to
`/System/Commands`, a Startup that mounts `APPS.OOF` (S7's volume) as a second volume, and that file on the card.

## S7's link script ##

`oodos2/lib/prog816.cmd` linked `zpage`, the section with vbcc's pseudo-registers (`r0`-`r31`, `btmp0`-`btmp3`),
with no address, so vlink put it after the BSS: the registers' direct-page offsets were the low byte of the BSS's
end. S7's programs were small enough that they fit below `$100` by luck. The shell's BSS ended at `$..FE`, so `r0` was
`$FE` and `r0+2`, the bank byte of every pointer read through `[r0]`, assembled as `$00`: every string the shell read
through a pointer read as empty. The script now places `zpage` at 0, as its own comment always said it was. A C
program also always gets a data segment now (`crt816.s`'s `crt_dpad`): `mk816.py --dbr data` refused a program, the
shell, whose data was all constants and BSS.

## The tests ##

`test/oo2/test_oo2_shell.cpp` boots the test card on kit `oo2/0.8` and types at the shell. Each case checks what the
shell says, on COM1 and on the screen (`screen_text`), never an address, a size or a cycle count:

| Case | What it shows |
|---|---|
| the boot to the prompt | the kernel mounts `SYSTEM.OOF`, Startup mounts `APPS.OOF` and echoes, the prompt comes; `VER` (build 8, the interfaces) on the screen |
| the default card | `make card`'s card boots to the prompt with nothing more said; `DIR` of `/System` |
| no `SYSTEM.OOF` | the reason, the console's line, on COM1 and the screen; Return tries again; ^T there |
| `DIR`, `CD`, `TYPE`, `MOUNT` on the USB keyboard | the volumes listed, `CD` and the prompt, a volume alone as `CD`, `TYPE` of Startup, unmount, mount read-only and a write refused, errors in words |
| `MKDIR`, `COPY`, `RENAME`, `INFO`, `SETTYPE`, `DELETE` on COM1 | the type kept by `COPY`, `INFO`'s lines (from the screen), a non-empty folder refused, a `;` comment after a space |
| `STATUS`, `HELP`, `ECHO`, ^T | the counts; ^T in the middle of a line, the line redrawn and finished |
| the line editor | Backspace, ^P twice, ^U |
| `DATE` and `TIME` | set and read back, the DS3231's own time checked; a bad date refused |
| a lost clock | `DATE` says the clock isn't set, then sets it |
| programs and bundles by name | from `/System/Commands` (`ASM`, the bundle `TOOL`) and the current folder (`TWO`, its bundle `TOOL` first), exit codes said or not, a path, a program running another, a bad file in words, a plain folder passed over |
| a fault | `ASM b`: said, and the shell goes on |
| Break in a program | ended, said, the keys typed ahead thrown away |
| Break at the prompt | the shell again, in its folder, without Startup; twice within a second, the monitor |
| `EXIT` and `MONITOR` | the shell again; a nested shell's `EXIT 5` said by its parent; `MONITOR` to the ROM's monitor |

**The gate** (2026-12-04, `tools/check.sh` with `OOE_6502_BUILD` the kit `oo2/0.8`'s build, after a fresh
`cmake --build -j 8` of test/oo2 from an empty tree): every step passed (oo1, build, sys, gwbasic, gwlocale, model,
docs, clock, oo2, os-names, mk816, oo2-tests: 11 of 11 suites); none skipped. No mutants, no pinned sizes or cycles.

The earlier stages' tests boot the debugging kernel: their idle line is the console's now, their `TITLE` build 8,
group `$00`'s version 3; test_oo2_run's ^R `START.816` case is gone, and the echo test knows Return tries again.

## Open points of earlier stages, resolved ##

- **S2's P1** (`BOOT.BIN` is the kernel): kept. `SYSTEM.OOF` holds the shell and its commands, not the kernel; the
  owner's decision puts `BOOT.BIN` and `OOFS.BIN` on the FAT side.
- **S3's P12** (^T and the unclaimed IRQ's report are the idle loop's): ^T is the shell's (`STATUS` and ^T at its
  prompt, by `OS_STATUS`); the report is said at the shell's prompt by `OS_NOTICE`, and at the kernel's console.
  **S3's P13** (the timeouts read the mirror) is unchanged, as built.
- **s-usbkbd.md's point on type-ahead, S4's Break:** Break throws away the keys typed ahead (P5).
- **S4's P4, S5's P4:** the shell flushes at its prompt (`FS_SYNC`); S7 already ran programs from others.
- **S5's and S6's P5** (no remount after a card change): the shell mounts `SYSTEM.OOF` again (P10).
- **The clock's P10** (a `DATE` command): `DATE` and `TIME` (P11).

## Choices (PROPOSED) ##

1. **P1. With no system, the kernel's console:** the reason said, then Return tries again, ^T the status, Break twice
   the monitor; keys echoed. *Recommendation:* keep. A "minimal fallback" shell in the kernel would be a second
   shell to keep; the monitor is there for anything more.
2. **P2. ^R and S4's OO2P image stay in a debugging kernel only** (`K_DEBUG`, `make DEBUG=1`), which S2-S7's tests
   boot; the card's kernel has no ^R. S7's `START.816` (^R on the first volume) is gone, with `LDF_FIRSTVOL`.
   *Recommendation:* keep until 2.0; then move S4-S6's tests to `.816` programs run by the shell, and drop OO2P.
   **Done (the owner's approval, 2026-12-04; build 9):** S4-S7's tests run their programs as `.816`s from
   `SYSTEM:/System/Commands`, typed at the shell's prompt; ^R, the OO2P path, `K_DEBUG` and the debugging kernel
   are gone (below, "S8's follow-up").
3. **P3. The shell is an ordinary program, run again by the kernel when it ends,** in the folder it was in; Startup
   is its command line the first time. A shell's command line names a script. *Recommendation:* keep: nothing of the
   shell is resident, as D6 says, and a second shell (or a script runner) is just the shell run with a path.
4. **P4. The search path is the current folder, then `SYSTEM:/System/Commands`,** each as typed, `.816`, `.APP`;
   only bundles and `.816` or `X816` files are run. D6 wrote the search path `SYSTEM:/Commands` but put
   `Commands` in `/System`, as the owner's decision of 2026-12-04 does; S8 follows the decision. *Recommendation:*
   keep; the owner to confirm the path. **Confirmed (the owner, 2026-12-04):** `SYSTEM:/System/Commands`; D6
   corrected to it.
5. **P5. Break throws away the keys typed ahead** (the queue emptied by Break's NMI, in a program or at the prompt).
   *Recommendation:* keep: the keys were typed for what was stopped.
6. **P6. Break at the prompt ends the shell; a second within a second of any Break goes to the monitor,** counted
   across a program's Break and one at the prompt. *Recommendation:* keep: Break always does the same thing, and
   twice is always the way out.
7. **P7. The kernel speaks for the shell only on Break and a fault;** a fault drops to the console rather than
   running the shell again. *Recommendation:* keep.
8. **P8. Three calls in group `$00`:** `OS_STATUS` (a versioned block, its length first), `OS_NOTICE`, `OS_MONITOR`;
   group `$00`'s interface 3. *Recommendation:* keep; they are what any shell needs from the kernel, and a Finder too.
9. **P9. The shell syncs every volume before each prompt.** *Recommendation:* keep: a card taken out at the prompt
   has everything; a program that wants it sooner calls `FS_SYNC`.
10. **P10. After a card change the shell mounts `SYSTEM.OOF` again,** once a prompt, saying so (or its failure once);
    other volumes are mounted again by `MOUNT`. *Recommendation:* keep; run Startup again on a card change later, if
    wanted.
11. **P11. `DATE` and `TIME`** take ISO forms (`yyyy-mm-dd`, `hh:mm[:ss]`); `DATE` shows the day of the week; a date
    alone keeps the time of day. *Recommendation:* keep.
12. **P12. No `REBOOT`:** `BIOS_COLD` isn't documented as safe after OODOS's take-over, as `BIOS_MONITOR` is since BIOS
    0.8. *Recommendation:* ask oo-2 for the same promise for `BIOS_COLD`, then add `REBOOT` (an `OS_` call beside
    `OS_MONITOR`). **Corrected (2026-12-04): the premise was wrong.** oo-2's hw/bios.md (its main, 8bcad9d) already
    says `BIOS_COLD` is safe: it copies the system area afresh, then boots; only `BIOS_MONITOR` needed BIOS 0.8's
    change. **Done (the owner's approval, 2026-12-04; build 9):** `REBOOT`, by `OS_REBOOT` (`$0007`), below.
13. **P13. Every command is a built-in;** `/System/Commands` holds none on the default card. The shell is 23 KB, and
    the largest built-in (`MOUNT`'s list, `DIR`) is under 1 KB. *Recommendation:* keep for 2.0; a command outgrowing
    the shell (a `FIND`, a `FORMAT`) is a program in `/System/Commands`.
14. **P14. `MOUNT` as fs.md proposed:** `MOUNT NAME: FILE [/RO]`, `MOUNT NAME: /D`, alone the list. Only image files
    on the FAT side are mounted (the card itself, `FSM_CARD`, isn't offered: no partition map). *Recommendation:*
    keep.
15. **P15. A bundle runs its `COMMAND.816`;** its manifest's `COMMAND` isn't read (S7's P9). *Recommendation:* as
    S7's.
16. **P16. The line editor:** Backspace, ^U/^X, 8 lines of history by ^P/^N and the arrow keys, ^T, ^C; no cursor
    movement within the line. *Recommendation:* keep for 2.0; in-line editing when OOUI's text fields come.

## S8's follow-up (build 9) ##

The owner approved three things on 2026-12-04, done in build 9 (`OS_BUILD` 9):

- **`REBOOT` (P12).** A built-in (the shell's version 2) that writes what it has and calls `OS_REBOOT` (`$0007`,
  group `$00`'s interface version 4, `os_reboot()` in C): the kernel ends every program's files but the kernel's
  (`ofs_end`, which syncs), unmounts every volume (each `FS_VOLINFO`'s name to `FS_UNMOUNT`, which writes its cache
  back), flushes the block cache, says "OODOS: to the ROM's cold boot", waits for COM1 to send it, and jumps to
  `BIOS_COLD` (`$FF0000`) with interrupts off. The ROM boots the card again from the start. The test
  (test_oo2_shell's `reboot_...`) writes a folder and a file, types `REBOOT`, sees the kernel's line, the ROM's
  boot record called, the banner, Startup and the prompt again, then reads the file back.
- **D6's search path (P4).** The owner confirmed `SYSTEM:/System/Commands`; D6 ([oodos2.md](oodos2.md)) corrected.
  Nothing else in the repository said `SYSTEM:/Commands`.
- **The old tests off OO2P (P2).** Every test that booted the debugging kernel to write an OO2P image at `$020000`
  and type ^R now boots one card, `progcard.img` (by `tools/mksyscard.py`: the shell, the default Startup, and
  `HELLO`, `CTEST`, `KEYS`, `CLK`, `BLKT`, `FSTEST` and `LAUNCH` as `.816`s in `/System/Commands`; `DISK.IMG`, S6's
  five volumes and `APPS.IMG` in the FAT root), and types the program's name at the shell's prompt. A program in
  assembly is linked by `progs/prog1.cfg` (one segment; `BLKT`'s buffer a second, a bank of its own) and made a
  `.816` by `mk816.py`; one in C by `build.sh prog816`. Since the loader puts a program where it likes, each says
  where its mailbox is (`NAME: at go=XXXXXX ...`, `progs/say_at.inc`), and the C ones wait for a key while the
  test writes their script. Endings are the shell's words (`NAME: exit code n`, `ended by Break`, `ended by a
  fault`), the program's ID 3 (the shell's child), `LAUNCH`'s children 4 on. `FSTEST`'s scripts start with
  `umount SYSTEM` on the OO-2, so its volumes are the script's alone, as on the host. Kept: every case's intent.
  **Dropped, as OO2P's own:** test_oo2_call's "no program or a header S4 doesn't run is refused" (^R's refusals;
  the loader's are test_oo2_run's) and its check that the program held bank 2's 256 pages (now: its pages, freed);
  test_oo2_fs's E_NOFUNC run on a card with no `OOFS.BIN` (no program can run without the loader, which is
  `OOFS.BIN`'s; the boot's line is still checked). **Removed:** ^R and `prog_run` (`oscall.s`, `boot.s`),
  `K_DEBUG` and `make DEBUG=1` (`kernel.inc`, the kernel's `Makefile`, `tools/check.sh`), the OO2P header
  (`os.inc`'s `PH_`), `oodos2/lib`'s `crt0.s`, `prog.cmd` and its `.BIN` target, and `build.sh prog`. No hook
  was kept: the kernel's console says "Break twice the monitor" on every card. The kernel's Break and fault
  handlers tell a program's code by its bank (`K_PROGBANK`, 2 or above) as before.

**The gate** (2026-12-04, `tools/check.sh` with `OOE_6502_BUILD` the kit `oo2/0.8`'s build, after a fresh
`cmake --build -j 8` of test/oo2 from an empty tree, and `make -C oodos2 card`): every step passed (oo1, build, sys,
gwbasic, gwlocale, model, docs, clock, oo2, os-names, mk816, oo2-tests: 11 of 11 suites); none skipped.

## What remains for 2.0 ##

- **S9,** the CP/M driver for data exchange (D4): 1.x's disks and card partitions as files.
- **S12,** the device groups (video, sound, input, timing for native programs; D10), then **2.0's freeze** (D13).
- From S8: nothing (P2's move and P12's `REBOOT` are done: "S8's follow-up", above). The partition map waits until
  after 2.0; the Finder after OOUI's 2.x form (D6).

## After 2.7: commands as programs ##

**OODOS 2.8 (designed 2026-12-11, waiting on the owner):** CLS, a history of 10 lines that the USB keyboard's arrows
reach, and most of the built-ins moved into programs in `/System/Commands`, with TREE, MOVE, ZIP and UNZIP:
[shell-programs.md](shell-programs.md).
