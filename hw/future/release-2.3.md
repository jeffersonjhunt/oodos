# OODOS 2.3: programs side by side, redirection and OOBASIC #

Prepared 2026-12-08 on branch `release/2.3`, on the owner's word that day ("prepare 2.3"), as
[release-2.2.md](release-2.2.md) was: first off main 413b3fb, as build 37; then, main 1e5ef26 (build 38) merged in, as
build 39. **Released 2026-12-08** on the owner's word ("release 2.3"):
merged as oodos main 6d3ab8d, tagged `oodos-2.3`, the card uploaded.

**OODOS 2.3, build 39.** `OS_TITLE` "OODOS 2.3", `OS_MINOR` 3, `OS_BUILD` 39, `OSVF_DEV` clear: the banner's first line
reads "OODOS 2.3 build 39", `OS_VERSION` returns A `$0203`, and `VER` says "OODOS 2.3 build 39; ROM BIOS 0.11; the shell
5" (the ROM's own version there) and `$00 4, $01 2, $02 2, $03 2, $04 2, $10 2, $11 2, $12 3, $13 1, $14 1`.

## What 2.3 adds

- **Programs side by side** ([sched.md](sched.md), P1-P6; [p6.md](p6.md)): several programs share the CPU, 10 ms at a
  time. At the prompt, `&` at a line's end runs a program in the background; `JOBS` lists them, `FG` gives one the
  console, `KILL` ends one. For programs, the process calls `$0404`-`$040C`.
- **Waits that use no CPU:** keys, sleeps, the SD card's transfers, serial, and the video and sound cards' replies wait
  by interrupt, so another program runs meanwhile. `PROC_HOLD` keeps the CPU for up to 50 ms where it matters.
- **Redirection** (P8): `>`, `>>`, `<`, `2>`, `2>>` and `2>&1` on a shell line; for programs, the three streams,
  `PROC_STDIO` (`$040D`) and `CON_EWRITE` (`$0104`).
- **Redirected output is gathered** and written 4 KB at a time ([redir-buffer.md](redir-buffer.md)), as one update of
  the file; anything that looks at the file sees all that was printed. `BUFFER` changes the size; for programs,
  `PROC_OUTBUF` (`$040E`). Output that couldn't all be written is said when the command ends (`PWB_OUT`).
- **OOBASIC on the card:** `OOBASIC` at the prompt, twelve demos in `SYSTEM:/Demos`, and the licences; from the oobasic
  repository at `OOBASIC_PIN`, `fddefde`. Its book is [the User's Guide, chapter 5](../../docs/oodos2-users-guide/05-oobasic.md).
- **A program that overruns its stack ends as a fault** where that is found (the guard).
- `MAF_SHARED`, a mark on a block of memory that changes nothing on today's machine.

**The C is built by oocc** for the first time ([d2-switch.md](d2-switch.md), DS4), at `OOCC_PIN` `225b0ca4`. Both pins
stay. In bytes, 2.2's (vbcc) and 2.3's, the growth being the code added since as well as the compiler's:

| File | 2.2 | 2.3 |
|---|---|---|
| `OOFS.BIN` | 176,805 | 226,387 |
| `SHELL.816` | 32,280 | 47,381 |

DS4 also asked for vbcc's build through the suites beside oocc's. **That wasn't done:** vbcc's build isn't run any more
(DS2c's notes), and DS5 removes it. So no sizes of 2.3 under vbcc are given.

Pipes (P9) and the OO-AP are 2.4's.

## What 2.3 fixes

**A byte arriving on COM1 at the wrong moment** could be reported as "an IRQ with no driver, from module 6; its card
silenced", and a second could halt the machine. Found by reading, after the report was seen once while 2.3 was being
prepared; 2.2 has the same weakness. Nothing else in 2.2 was reported broken.

Two more faults were found in 2.3 itself and fixed before its release ([sched.md](sched.md), "The keys' and the serial
card's fixes"): a program that takes the keyboard (`INO_TAKE`) left its keys for the shell if it was asleep when they
were typed, and COM1's or COM2's output could stop.

## Known limits

- **Redirected input read a character at a time is slow,** about 37 ms each. 2.4's.
- **Redirected output isn't written on a timer:** what is in the buffer waits for it to fill, for the program's end, for
  something to use the file, or for a sync (the shell's, before each prompt). A power cut or a reset loses it.
- **After a failed write** (a full volume, the card taken out) a file takes no more output through that handle, though
  room is made.

## The freeze's check (2.0's growth rules)

From `oodos-2.2` (ba43354) to this branch, under [the growth rules](freeze-2.0.md#c-the-growth-rules-for-2x): **every 2.2
function keeps its number, registers and blocks, and its meaning**, but for the widenings listed under
[what changes for a 2.2 program](#what-changes-for-a-22-program). `os.inc` and `os.h` only grow: no name is gone, and no
value moved but the interface versions below. No error code or `PW_` value was added, and the `.816` format (version 1)
is untouched.

| Addition | Announced by | 2.2 | 2.3 |
|---|---|---|---|
| `CON_EWRITE` `$0104`, the console calls on streams | `OS_IFACE_CON` | 1 | 2 |
| `MAF_SHARED` `$0008`, a bit refused before | `OS_IFACE_MEM` | 1 | 2 |
| `PROC_START` to `PROC_OUTBUF`, `$0404`-`$040E` | `OS_IFACE_PROC` | 1 | 2 |
| `&`, `JOBS`, `FG`, `KILL`, redirection, `BUFFER` | `SH_VERSION` | 4 | 5 |

None of these versions was in 2.2, so the later additions (redirection, `PROC_OUTBUF`, `PWB_OUT`, `BUFFER`) raise none
again. `PROC_WAIT`'s block, 10 bytes until build 38, is 10 or 12, and no release had it at 10 alone. The other groups add
nothing and keep their versions.

Checked again for what main gained:

- **`FS_CLOSE`** returns a new error (`E_NOSPACE`, say) only for the last close of a handle that was an output or errors
  stream. A 2.2 program makes no handle a stream, so closing what it opened is as it was.
- **`FS_SYNC`** returns that error to any program that *uses* such a handle, and a program run with `>` does, 2.2's
  included. So a 2.2 program whose redirected output has failed may be told `E_NOSPACE` by a sync of its own files that
  worked. Not redirected, nothing differs.
- **`FS_WRITE`** isn't buffered. `FS_READ`, `FS_SEEK`, `FS_INFO`, `FS_READDIR`, `FS_VOLINFO` and the rest write a file's
  waiting output first, so they answer as if each character had been written as it was printed; a failure there isn't
  theirs to report.
- **`INO_TAKE`** does what 2.2's did for a 2.2 program: "the running program" became "the foreground" in its entry.

## What changes for a 2.2 user

- **`<` and `>` on a line** redirect, in Startup too: `ECHO a > b` makes a file `b`. A word starting `2>` likewise.
  Quote them to keep them as text.
- **`&` as a line's last word** runs the program in the background; it was an argument.
- **`BUFFER`, `FG`, `JOBS` and `KILL` are built-in:** a program of that name runs only by its path.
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
  `CON_WRITE` may count fewer characters than asked once a write has failed, a full count doesn't promise they reached
  the file, and `FS_SYNC` may return the failure's error ([above](#the-freezes-check-20s-growth-rules)).
- **`PROC_RUN`'s `E_FULL`** comes at 64 processes, not 7; in practice `E_NOMEM` comes first. `STB_PROCS` counts
  background programs.
- **`TM_SLEEP`** may end up to about a tick late when other programs run.

## Who has to move

Nobody at once. A user who wants 2.3 writes the new card. ooe-6502's Mac app, the site's OO-2 page and oocc's suites pin a
card, and can move with changes of their own.

## The gate

Both at 6d70eb2, the candidate, 2026-12-08, under the gate lock, on ooe-6502 `f8e5ff4` (the test API 0.12.0) and kit
`oo2/0.11`. What follows 6d70eb2 on this branch is this record alone.

- **`tools/check.sh` in full,** once: all passed, test/oo2's 22 suites among them (`OODOS_SEED=2470094620`, 5 min 12 s).
- **oobasic's `make test-oo2`,** once: 16 of 16 (`OODOS_SEED=3330899146`, 3 min 45 s). Run from oobasic's `9538e52`, since
  `OOBASIC_PIN`, `fddefde`, hasn't the target; OOBASIC's own source and its demos are the same at both.

## The card

`make -C oodos2 card OUT=<dir>` from 6d70eb2, copied as `oodos2-2.3.img` (17,237,504 bytes, as 2.2's) and compressed by
`gzip -9 -k`; `oodos2-2.3.sha256` holds both lines. The card isn't byte-reproducible, so these belong to the one image
built for this record, the one to upload:

- the image, `oodos2-2.3.img`: `63221d30df7c76528bf6e40bbeea60318c5cfa86a691c7049730b0d425402e85`;
- the gzip, `oodos2-2.3.img.gz` (213,876 bytes): `3e7ffe53c5ee652968b599dd2d100826d2e5b3245d91ff29cdfa936b2f2ff6ac`.

An image of the same name built from build 37 (its sha256 beginning `963a6c27`) is superseded, and isn't to be released.

**Booted** through the test API (a one-off outside the repo, with `kernel_rig.h`'s `Boot`) on kit `oo2/0.12`, with
ooe-6502 `f8e5ff4`'s emulator, typed on the USB keyboard. The banner's first line "OODOS 2.3 build 39", SYSTEM.OOF
mounted, the prompt; `VER` as above, with ROM BIOS 0.12; `/SYSTEM/SHELL.816 &` listed by `JOBS` as process 3 and ended by
`KILL 3`; `DIR > LIST.TXT` read back by `TYPE`; `BUFFER` saying 4096, and 16384 once set; `OOBASIC` up with 60,441 bytes
free, `/Demos/FIB` run to its 20th term, and `SYSTEM` back to the prompt. The sha256s checked after it.

**Published** 2026-12-08, in https://assets.oneoffendeavors.com/oo-2/oodos/2.3/: `oodos2-2.3.img.gz`, `oodos2-2.3.img`
and `oodos2-2.3.sha256`, fetched back and checked; the tag `oodos-2.3` on the merge.
