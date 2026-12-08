# OODOS 2.3: programs side by side, redirection and OOBASIC #

Prepared 2026-12-08 on branch `release/2.3`, off main 413b3fb (build 36), on the owner's word that day ("prepare 2.3"),
as [release-2.2.md](release-2.2.md) was. **Not released:** the merge, the tag `oodos-2.3` and the upload wait for the
owner's word, and for an answer to [the one fault found](#found-ino_take).

**OODOS 2.3, build 37.** `OS_TITLE` "OODOS 2.3", `OS_MINOR` 3, `OS_BUILD` 37, `OSVF_DEV` clear: the banner's first line
reads "OODOS 2.3 build 37", `OS_VERSION` returns A `$0203`, and `VER` says "OODOS 2.3 build 37; ROM BIOS 0.11; the shell
5" and `$00 4, $01 2, $02 2, $03 2, $04 2, $10 2, $11 2, $12 3, $13 1, $14 1`.

## What 2.3 adds

- **Programs side by side** ([sched.md](sched.md), P1-P6; [p6.md](p6.md)): several programs share the CPU, 10 ms at a
  time. At the prompt, `&` at a line's end runs a program in the background; `JOBS` lists them, `FG` gives one the
  console, `KILL` ends one. For programs, the process calls `$0404`-`$040C`.
- **Waits that use no CPU:** keys, sleeps, the SD card's transfers, serial, and the video and sound cards' replies wait
  by interrupt, so another program runs meanwhile. `PROC_HOLD` keeps the CPU for up to 50 ms where it matters.
- **Redirection** (P8): `>`, `>>`, `<`, `2>`, `2>>` and `2>&1` on a shell line; for programs, the three streams,
  `PROC_STDIO` (`$040D`) and `CON_EWRITE` (`$0104`).
- **OOBASIC on the card:** `OOBASIC` at the prompt, twelve demos in `SYSTEM:/Demos`, and the licences; from the oobasic
  repository at `OOBASIC_PIN`, `fddefde`. Its book is [the User's Guide, chapter 5](../../docs/oodos2-users-guide/05-oobasic.md).
- **A program that overruns its stack ends as a fault** where that is found (the guard).
- `MAF_SHARED`, a mark on a block of memory that changes nothing on today's machine.

**The C is built by oocc** for the first time ([d2-switch.md](d2-switch.md), DS4), at `OOCC_PIN` `225b0ca4`. Both pins
stay. In bytes, 2.2's (vbcc) and 2.3's, the growth being P5's and P8's code as well as the compiler's:

| File | 2.2 | 2.3 |
|---|---|---|
| `OOFS.BIN` | 176,805 | 219,294 |
| `SHELL.816` | 32,280 | 46,667 |

DS4 also asked for vbcc's build through the suites beside oocc's. **That wasn't done:** vbcc's build isn't run any more
(DS2c's notes), and DS5 removes it. So no sizes of 2.3 under vbcc are given.

Pipes (P9) and the OO-AP are 2.4's.

## What 2.3 fixes

Nothing in 2.2 was reported broken.

## The freeze's check (2.0's growth rules)

From `oodos-2.2` (ba43354) to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x). **One
existing call doesn't do what its entry says:** [`INO_TAKE`](#found-ino_take). Otherwise every function keeps its number,
registers, results and blocks: `os.inc` and `os.h` only grow, no error code or `PW_` value was added, and the `.816`
format (version 1) is untouched.

| Addition | Announced by | 2.2 | 2.3 |
|---|---|---|---|
| `CON_EWRITE` `$0104`, the console calls on streams | `OS_IFACE_CON` | 1 | 2 |
| `MAF_SHARED` `$0008`, a bit refused before | `OS_IFACE_MEM` | 1 | 2 |
| `PROC_START` to `PROC_STDIO`, `$0404`-`$040D` | `OS_IFACE_PROC` | 1 | 2 |
| `&`, `JOBS`, `FG`, `KILL`, redirection | `SH_VERSION` | 4 | 5 |

P8 left `OS_IFACE_PROC` at 2 and `SH_VERSION` at 5, raised by P3 and P4, as neither was in 2.2: right. The other
groups add nothing and keep their versions.

## Found: INO_TAKE

**An existing 2.2 program can now leave typed keys for the shell.** `IN_OPEN`'s `INO_TAKE` promises that keys typed while
its owner runs come to it alone. `input.s`'s `in_char` decides by the process on the CPU when the key arrives. Until
2.3 that was the owner even while it waited; now a process asleep in `IN_READ` or `TM_SLEEP` isn't on the CPU, so the
key goes to its events **and** to the console, and the shell reads it when the program ends, as if typed at the prompt.

Seen on the emulator with the same test program (`DEVT io 1 256;sl 8000;cs;ic;cs`, "qwe" typed while it slept): with
2.2's files nothing reached the console; with main's, the prompt came back with `QWE` on it. The same with the keys
typed while it waited in `IN_READ`. `test_oo2_dev`'s case for `INO_TAKE` passes because its program spins. **OOBASIC
doesn't show it:** it throws the extra keys away as it ends.

[sched.md](sched.md) meant "the running program" to become "the foreground"; the code was never changed. The likely fix
is in `in_char`: compare the owner with the foreground (`k_fg`) rather than with the process on the CPU. It isn't made
here, being a change to the kernel and not a release slip; the books' wording of `INO_TAKE` is left as 2.2's.

## What changes for a 2.2 user

- **`<` and `>` on a line** redirect, in Startup too: `ECHO a > b` makes a file `b`. A word starting `2>` likewise.
  Quote them to keep them as text.
- **`&` as a line's last word** runs the program in the background; it was an argument.
- **`FG`, `JOBS` and `KILL` are built-in:** a program of that name runs only by its path.
- **Break ends the foreground only;** jobs go on, through a Break at the prompt and `EXIT` too. A job's output mixes with
  the screen, and a program's children outlive it. `MONITOR` and `REBOOT` still end everything.
- **The shell's errors** go to the errors stream: the same place, unless redirected.
- **The whole card is replaced:** `BOOT.BIN`, `OOFS.BIN` and `SHELL.816` go together. OODOS keeps 64 KB more (bank 2),
  and `OOFS.BIN` is bigger.

## What changes for a 2.2 program

The owner has already approved those marked *.

- **`SIO_WRITE`*** returns when its bytes are queued, not sent; `SIO_CONFIG`, `SIO_CLOSE` and the program's end wait for
  them. `CON_OUT` and `CON_WRITE` likewise, for COM1.
- **The stack's lowest word is OODOS's*:** a program that used its whole stack and got away with it now ends as a fault.
- **The command line is outside bank 0*:** a program that ignored Y, its bank, reads the wrong memory. The entry always
  said a 24-bit pointer. `MIB_POOL` is a page less for it.
- **Bank 2 is OODOS's*:** `MAF_INBANK` naming it is `E_NOMEM`.
- **Other programs may run*:** a timing loop can be put aside; files, memory and the cards may be busy (`E_BUSY`,
  `E_NOMEM`, `E_FULL`) because of another program; a file or card call waits for another's. Alone, nothing differs.
- **In the background,** `CON_STATUS` is 0 and `CON_IN` waits. **Redirected,** `CON_IN` gives `$1A` at the file's end, and
  `CON_WRITE` may write less than asked on a full volume.
- **`PROC_RUN`'s `E_FULL`** comes at 64 processes, not 7; in practice `E_NOMEM` comes first. `STB_PROCS` counts
  background programs.
- **`TM_SLEEP`** may end up to about a tick late when other programs run.

## Who has to move

Nobody at once. A user who wants 2.3 writes the new card. ooe-6502's Mac app, the site's OO-2 page and oocc's suites pin a
card, and can move with changes of their own.
