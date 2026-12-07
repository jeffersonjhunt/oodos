# oocc programs under OODOS 2.x: the hosted C library #

**Status: decided by the owner, 2026-12-06 (the answers at the end).** Nothing here is built; oocc builds it after C4.

## Why this plan ##

The owner approved a hosted C library for OODOS 2.x programs on 2026-12-04: stdio, `malloc`, `argv`, `exit` and
time. On 2026-12-06 the owner pointed at oocc, and this plan follows from what oocc already has.

**What oocc has** (oocc main `fb6ee22e9`; its C4 branch):

- **Its own C library,** in `libsrc/native816/`, compiled by oocc:
  - PDCLib (CC0), with its `long long` and floating-point parts switched off. It gives full stdio (the `printf` and
    `scanf` families included), `string`, `ctype`, `stdlib`, `errno` and `assert`.
  - `time.h`.
  - A heap of oocc's own.
  - `setjmp`, a crt0 that gives `argv`, and `memcpy`, `memmove`, `memset` and `memcmp` in assembly.
- **A system layer** that all of the library's I/O goes through (`sys/sys.c`). It has two back ends: run816's host
  mailbox, and the OO-2 under the ROM monitor.
- **Checked against gcc:** cc65's `test/val` and `test/ref` pass natively, `test/ref`'s output compared with gcc's.
- **Against vbcc `-O0`, on S1's trial** (oocc's figures, 2026-12-06):
  - **The small model:** every figure now under vbcc's (a 4 KB create 5,321,742 cycles against 5,431,967).
  - **The large model,** the one OODOS programs use (C4's): 33% behind vbcc on the create and 34% on the whole
    run. oocc's speed work is aimed at it.
  - After C3 (2026-12-05) it had been about level: liboofs's code 3.5% smaller, the create 6.7% and the whole trial 8%
    slower.

So OODOS's hosted library is **oocc's library with an OODOS back end**, not a second library written in oodos. What
oocc can't yet do is run under OODOS:

- **Far data.** OODOS gives a program a data bank of its own, never bank 0. oocc's stage C4, the large data model,
  gives it that: static data in one data bank with DBR pointing at it, as OODOS's loader already sets DBR. C4's
  convention was agreed on 2026-12-05.
- **The rest,** which C4 leaves out on purpose (its answer 6): the system layer over `OS_CALL`, the heap over
  `MEM_ALLOC`, and `.816` files. This plan is that work.

## What OODOS already gives, frozen at 2.0 ##

**None of the following changes for this plan.** If it turns out to need an addition, the addition comes with its
version raised and its entry in the book.

- **The system call** ([chapter 1](../../docs/oodos2-programmers-guide/01-the-system-call.md)):
  - `JSL $00F800`, the function in X, an argument in A (a pointer's bank in Y's low byte);
  - carry clear for done, with the result in A (A and X for 32 bits); carry set for not done, with the error in A;
  - D, the data bank, the stack and the flags but the carry are kept; Y isn't kept, nor X unless it holds a result.
- **The start** ([chapter 2](../../docs/oodos2-programmers-guide/02-programs.md)): an `RTL` into the entry with A,
  X and Y 16 bits:
  - A the process ID; X and Y the command line (a 24-bit pointer);
  - D the program's own direct page (up to 256 bytes) and S its stack (4 KB unless the header asks, at most 16 KB),
    both from bank 0's pool;
  - the data bank its data segment's;
  - an `RTL` from the entry ends the program, with A the exit code.
- **The `.816` format** ([chapter 6](../../docs/oodos2-programmers-guide/06-the-816-format.md)):
  - segments within one bank each, with byte-level relocations;
  - `tools/mk816.py` makes one from **ld65's** output by linking at several bases and comparing;
  - oocc's linker is ld65, so this needs nothing new: a link config with a file per segment, as the chapter says.
- **The functions the system layer needs:**
  - console: `CON_OUT`, `CON_IN`, `CON_STATUS` and `CON_WRITE`;
  - files: `FS_OPEN`, `FS_CLOSE`, `FS_READ`, `FS_WRITE`, `FS_SEEK`, `FS_TRUNCATE`, `FS_INFO`, `FS_DELETE` and
    `FS_RENAME`;
  - memory: `MEM_ALLOC` and `MEM_FREE`;
  - the rest: `OS_EXIT`, `OS_TIME_GET`, `PROC_ARGS` and `TM_MS`.

## The work ##

**oocc's side**, built in oocc after C4 and named by oocc's own plan. Its agent builds it against this section.

| Part | What |
|---|---|
| 1. crt0 for OODOS | The large model's start under OODOS's start state: keep A (the process ID) and the command line, set up the C runtime in the direct page OODOS gave, and build `argc`/`argv` (below). `main`'s return goes to `exit`. |
| 2. The system layer | `libsrc/native816/oodos/sys.c` (beside `oo2/`), over one `OS_CALL` stub in assembly. Each operation mapped as the table below says. |
| 3. The heap | Over `MEM_ALLOC`. Arenas of 16 pages (4 KB) within one bank (`MAF_INBANK`, the data segment's bank first, any bank after), grown as needed. A request too big for an arena gets a block of its own, up to a bank. An empty arena is kept, not freed: OODOS frees everything at the program's end. |
| 4. The link | `oodos.cfg` and a `cl65 -t oodos` (or oocc's chosen name) that links with a file per segment and runs `mk816.py` from a pinned oodos. |
| 5. The suites under OODOS | `test/val` and `test/ref` built as `.816` programs, run under a published OODOS card on the emulated OO-2, with output compared as today. |

**The mapping:**

| The library asks | OODOS |
|---|---|
| open | `FS_OPEN`, with the modes below |
| read, write | `FS_READ`, `FS_WRITE`; a count over 65,535 is split |
| seek, tell | `FS_SEEK` (32-bit position) |
| close | `FS_CLOSE` |
| remove, rename | `FS_DELETE`, `FS_RENAME` (within one volume; across volumes, `EXDEV`) |
| `stdin`, `stdout`, `stderr` | the console: `CON_IN`, `CON_OUT` (or `CON_WRITE` for a run) |
| time | `OS_TIME_GET`, made a `time_t`; `E_NOTIME` gives `(time_t)-1` |
| `clock()` | `TM_MS`, with `CLOCKS_PER_SEC` 1000 |
| the heap | `MEM_ALLOC`, `MEM_FREE` |
| exit | flush and close the streams, run `atexit`'s functions (in C's order), then `OS_EXIT` with the code |
| `tmpfile()` | a file in the current folder with a unique name, deleted when closed |

**`fopen`'s modes:**

| Mode | `FSO_` flags |
|---|---|
| `r` | `READ` |
| `w` | `WRITE`, `CREATE`, `TRUNC` |
| `a` | `WRITE`, `CREATE`, `APPEND` |
| `r+` | `READ`, `WRITE` |
| `w+` | `READ`, `WRITE`, `CREATE`, `TRUNC` |
| `a+` | `READ`, `WRITE`, `CREATE`, `APPEND` |
| `x` with `w` (C11) | adds `EXCL` |

`b` changes nothing: files are bytes, with no text translation.

**The console's line ends.** The kernel's console moves the cursor down on LF and to the line's start on CR: it
doesn't turn one into the other (`kernel/console.s`). So:

- **writing:** the console's streams write `\n` as CR LF;
- **reading:** a CR from the console reads as `\n`, and the console's input is echoed by the library, line at a
  time (as a terminal's cooked mode);
- **files:** files are untouched.

**`errno` from OODOS's errors:**

| OODOS's error | `errno` |
|---|---|
| `E_NOTFOUND` | `ENOENT` |
| `E_EXISTS` | `EEXIST` |
| `E_NOTDIR` | `ENOTDIR` |
| `E_ISDIR` | `EISDIR` |
| `E_NOTEMPTY` | `ENOTEMPTY` |
| `E_NOSPACE` | `ENOSPC` |
| `E_WPROT` | `EROFS` |
| `E_NOMEM` | `ENOMEM` |
| `E_BADNAME` | `EINVAL` |
| `E_BADARG` | `EINVAL` |
| `E_BUSY` | `EBUSY` |
| `E_FULL` | `EMFILE` |
| anything else | `EIO` |

PDCLib's `strerror` is given words for each.

**OODOS's side.** Nothing new in the kernel or the format, if the questions below are answered as recommended:

- **A test in oodos's own gate:** one oocc-built `.816` from a pinned oocc commit, run by oodos's rig on the card,
  output compared with gcc's. It covers files, the heap across banks, `argv`, time and exit codes. It holds the
  frozen interfaces to what oocc's library relies on. It's added when D2 is revisited, not before.
- **The Programmer's Guide's chapter 4** (the C wrappers, now vbcc's) gains oocc and the C library when D2 changes
  compiler. Until then it is unchanged.

## Tests ##

Proportional, no mutants.

- **oocc's suites under OODOS (part 5):** the strongest check. About 380 programs, output compared with gcc's, on a
  real OODOS card. **The card** is the published one from S3, pinned by its sha256 (question 3).
- **The system layer, through `test/ref`'s file programs:** each operation's error path too (a missing file, a full
  volume, a read-only volume), `errno` checked.
- **The heap:** a program that allocates and frees in a pattern across banks ends holding what it started with, by
  `MEM_INFO`.
- **The volume:** `fsck.oofs` on the card's image after the file programs.
- **Sizes and cycles:** reported beside vbcc's, never asserted. They are D2's revisit's evidence.

## Order ##

1. **oocc's C4** (far data), as planned in oocc.
2. **This plan's parts 1-5,** in oocc. Two branches: parts 1-4 with a first program run under OODOS, then part 5.
3. **D2 revisited by the owner,** with C4's figures and the suites passing under OODOS. **Done (the owner,
   2026-12-07): D2 changed to oocc;** vbcc's build kept until a release passes on oocc; the switch planned in
   [d2-switch.md](d2-switch.md).
4. **If oocc replaces vbcc:**
   - OODOS's own C (OOFS, the shell, the CP/M driver) moves to oocc as its own stage, built and compared byte for
     byte as S1's trial was;
   - the oodos test and chapter 4's change follow.

   If vbcc stays, vbcc programs keep what they have today, `os.h` and five functions from vbcc's library, and the
   hosted library is oocc's alone.

## Questions for the owner (2026-12-06) ##

1. **`argv[0]`.** OODOS's command line is the rest of the typed line. It doesn't hold the program's name, and no
   function gives it.
   - (a) `argv[0]` is `""`, which C allows. An addition that gives the name can come later if a program needs it.
   - (b) An addition now: `PROC_SELF` or a new `PROC_NAME` gives the path the program was run from. OODOS 2.2, group
     `$04` at interface 2.

   **Recommended: (a).** No program needs the name yet, and (b) can follow without breaking anything.
2. **How the command line splits into `argv`.**
   - (a) Spaces separate words. Double quotes keep spaces in a word, and are removed. There are no escapes.
   - (b) Spaces only.

   **Recommended: (a).** Paths with spaces are legal in OOFS, and the quotes cost a few lines.
3. **Which OODOS oocc's suites run on.**
   - (a) The published card from S3, pinned by its sha256, as the website's OO-2 page does: today
     `oo-2/oodos/2.2/oodos2-2.2.img.gz` on kit `oo2/0.11`. Moved by a change of its own when a new OODOS is
     published.
   - (b) An OODOS built from a pinned oodos commit.

   **Recommended: (a).** It tests what users run, and needs no OODOS build in oocc's gate.
4. **Where the system layer lives.**
   - (a) In oocc (`libsrc/native816/oodos/`), with the rest of its library.
   - (b) In oodos, as OODOS's C runtime, which oocc pins.

   **Recommended: (a).** The library and its layer are compiled and tested together, and OODOS's interface is
   frozen, so the layer only follows it.
5. **Hand-off.** The owner passes this plan to oocc's agent, to plan as an oocc stage after C4.

   **Recommended: yes,** once the answers above are in this file.

## The owner's answers (2026-12-06) ##

"As recommended."

1. (a): `argv[0]` is `""`. An addition that gives the program's name comes later, only if a program needs it.
2. (a): spaces separate words; double quotes keep spaces in a word and are removed; no escapes.
3. (a): oocc's suites run on the published card from S3, pinned by its sha256: today
   `oo-2/oodos/2.2/oodos2-2.2.img.gz` (the gzip's sha256 `3de91a5466f1a61a31a741e6db248a927e1eaf14762f97ce70a413510c2ff63e`)
   on kit `oo2/0.11`. (2.1's card when this was written; 2.2, released 2026-12-06, adds only the shell's Tab, so
   programs see no difference.)
4. (a): the system layer lives in oocc, in `libsrc/native816/oodos/`.
5. Yes: the owner passes this plan to oocc's agent, to plan as an oocc stage after C4.
