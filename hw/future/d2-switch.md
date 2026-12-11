# D2-switch: OODOS 2.x's C from vbcc to oocc #

**Status: approved (the owner, 2026-12-07: "as recommended, merge the plan and start DS1 after P4"); the answers are at the end. DS1 is merged (`3312e1f`), DS2 is merged (`4e8888e`), DS2b, a stage the owner added on 2026-12-07, is merged (`08d7638`); DS3 is merged (`6fef7c9`); DS2c, the pin moved to oocc `abff4c2a` (ask 6 fixed), is merged (`82e58e4`);
DS2d, the pin moved to oocc `225b0ca4` (ask 4, the lean start; H1 and H2 fixed), is merged; DS4 was OODOS 2.3,
released on oocc ([release-2.3.md](release-2.3.md)); DS5, vbcc removed, is built on `chore/ds5-drop-vbcc`: "DS1, as
built" to "DS5, as built", at the end.** The owner ruled on 2026-12-07:
"switch D2 to oocc and plan D2-switch". [D2](oodos2.md#d2-the-c-compiler-and-the-c-abi) had been "keep vbcc for now,
and revisit after oocc programs run under OODOS"; oocc's C6 did that (oocc's suites run as `.816` programs on the
published card). This record is the switch: what uses vbcc today, which of oocc's data models the kernel's C takes
(measured first), how oocc's calling convention meets the kernel's assembly, the build and where oocc's binaries come
from, the checks, how long vbcc's build is kept, the stages, what oocc is asked for, and the questions.

The ruling is recorded where D2 is written: [oodos2.md](oodos2.md#d2-the-c-compiler-and-the-c-abi),
[freeze-2.0.md](freeze-2.0.md)'s D2 row and [oocc-programs.md](oocc-programs.md#order).

**The sources read:** this repository at `origin/main` `277095b` (P1-P3 merged, build 24): `oodos2/fs/`, `oodos2/lib/`,
`oodos2/shell/`, `oodos2/kernel/fs.s`, `sysarea.s` and `kernel.inc`, `oodos2/Makefile`, `tools/toolchain/`,
`tools/mk816.py`, `tools/check.sh`, `test/oo2/` (its CMakeLists, the rigs and the C programs), `test/s1/`, the 2.x
Programmer's Guide's chapters 2, 4, 6 and 8, [s1-toolchain.md](s1-toolchain.md), [oocc-programs.md](oocc-programs.md),
[sched.md](sched.md) and [freeze-2.0.md](freeze-2.0.md); oocc `main` `3b32b0427` (C6(b) merged): `BRIEF.md`,
`spec/abi-65816.md`, `doc/oodos.md`, `plans/c4-large-data.md`, `plans/c4e-large-speed.md`,
`plans/c6-oodos-programs.md`, `cfg/oodos.cfg`, `src/ld65/o816.c`, `libsrc/native816/oodos/crt0.s`, and
`plans/code-split.md` on `feat/code-split` (`0375782eb`); oofs at the tests' pin `2e75c89` (`include/oofs.h`). The
branches being built now, P4 (`feat/p4-jobs`) and GW3 (`feat/gw3-screen`), were only listed by the files they change.

## The short version ##

- **The large model, measured.** The kernel's C can't keep its data in bank 0 (oocc's small model): each mounted OOFS
  volume takes 21,899 bytes of node buffers and context, a CP/M image's directory up to 64 KB, and every call crosses
  banks (the kernel's records, the program's buffers, the loader's segments). oocc has no `far` qualifier. In the
  large model OOFS's static data is 25,328 bytes, one data bank with room to spare, and every struct the kernel
  shares keeps its layout byte for byte.
- **What it costs:** OOFS.BIN's code grows 26.3% (164,593 bytes to 207,849), the image 746 pages to 916 (+170
  pages, 43.5 KB), banks 3-5 to banks 3-6. Bank 0 is unchanged. The shell grows from 170 pages a run to 253, most of
  it the C library's start and exit, which oocc's `crt0` pulls in.
- **The ABI fits with one kernel change:** oocc's large model passes and returns exactly as vbcc does at every
  crossing (a pointer in A and X, the second argument at `4,s`, the result in A or A and X). What differs is the
  data bank: oocc's C needs DBR to be its data bank, which vbcc never used. So `OOFS.BIN`'s header gains the data
  bank (header version 4) and the shim sets DBR from it. The thunks are the same instructions in ca65's syntax;
  `dpcall.py` and `dpfix.s` go, since oocc's calls through a pointer already read it through D.
- **Two silent traps found:** the bank-crossing check on a caller's buffer (`fs.c`'s `crosses()`) and the
  compile-time layout checks are `#ifdef __VBCC__`, so under oocc they would vanish without a word. The first stage
  widens them.
- **The build:** oocc's `cc65`, `ca65`, `ld65` and libraries, built natively (no Docker) from a pinned oocc commit
  into a cache, in about 3 seconds; always called by full path, never put on `PATH`, so 1.x and the kernel keep the
  system's cc65 2.19.
- **Five stages after this one,** DS1-DS5, between P4 and P5: the pin and the traps, OOFS.BIN, the programs, a release
  on oocc with vbcc's build beside it, then vbcc removed.
- **Nothing frozen at 2.0 changes.** `os.h` compiles unchanged under oocc; programs built by vbcc keep running.

## 1. The inventory ##

Everything in the repository that vbcc builds, or that exists because of vbcc. Lines are `wc -l` at `277095b`.

**The kernel's C: OOFS.BIN** (liboofs, the file group, the CP/M driver and the loader, loaded at `$030000`):

| What | Size | What happens to it |
|---|---|---|
| `oodos2/fs/fs.c`, `fs.h` | 1,659 + 96 lines | compiled by oocc; the `__VBCC__` guards widened (section 3) |
| `oodos2/fs/cpm.c`, `cpm.h` | 1,164 + 128 | compiled by oocc unchanged |
| `oodos2/fs/ld.c` | 227 | compiled by oocc; its layout check's guard widened |
| liboofs (oofs's `lib/`, 19 modules linked) | from oofs at `OOFS_PIN` | compiled by oocc **without** `test/s1/oofs-vbcc.patch` |
| `oodos2/fs/head.s` | 172 (vasm) | rewritten in ca65; the pseudo-registers' section goes |
| `oodos2/fs/Makefile` | 58 | rewritten for oocc; vbcc's kept as `Makefile.vbcc` until DS5 |
| `oodos2/fs/oofs.cmd` (vlink's script) | 27 | replaced by an ld65 config, `oofs.cfg`; kept until DS5 |
| `oodos2/lib/dpcall.py` | 57 | not used by oocc; removed at DS5 |
| `oodos2/lib/dpfix.s` (`memcpy`, `___fmvn`) | 69 | not used by oocc (its `memcpy` works with any D); removed at DS5 |

**The programs in C** (a `.816` each, with `os.h`'s wrappers):

| What | Size | What happens to it |
|---|---|---|
| `oodos2/shell/` (`shell.c`, `cmds.c`, `tab.c`, `shell.h`) | 652 + 854 + 267 + 55 | `cl65 -t oodos`; P4 adds about 400 lines first |
| `oodos2/lib/os.c` (the wrappers) | 771 | compiled by oocc unchanged |
| `oodos2/lib/oscall.s` (`os_call`) | 41 (vasm) | rewritten in ca65 for oocc's direct page (`r0` and `r1` are 4 bytes each) |
| `oodos2/lib/crt816.s`, `prog816.cmd`, `Makefile` | 68, 18, 73 | replaced by oocc's `crt0` and `oodos.cfg`; kept until DS5 |
| `oodos2/include/os.h` | 810 | unchanged (frozen as a source API) |
| `test/oo2/progs/*.c`: CTEST, FSTEST, LAUNCH, VIDT, SNDT, TWO (with `two_far.c`), DEVT, MEMT, LETTER, STRESS | 106-719 each, 3,183 in all | `cl65 -t oodos`; five need a pointer cast changed (section 4) |

**The tools and the build:**

| What | Size | What happens to it |
|---|---|---|
| `tools/toolchain/vbcc.Dockerfile`, `fetch.sh` (its vbcc part) | 39, 48 | removed at DS5 |
| `tools/toolchain/build.sh` (`images`, `vbcc`, `prog816`, `oofs`) | 191 | the vbcc parts removed at DS5; `cpmtools` stays |
| `oodos2/Makefile` (the card: `OOFS.BIN` and `SHELL.816` by `build.sh`) | 63 | oocc's rules from DS2-DS3 |
| `test/oo2/CMakeLists.txt` (`oo2_c816`, OOFS.BIN's rule) | 530 | `OODOS_CC` (vbcc or oocc) from DS1; vbcc's removed at DS5 |
| `tools/check.sh` (step 10's Docker image) | 105 | the oocc pin in place of `oodos-s1-vbcc:dev` |
| `tools/mk816.py`, `tools/test_mk816.py` | 368, 212 | **stay**: ca65's programs and GW-BASIC still use it (section 4) |
| `test/oo2/fs_rig.h` (vlink's symbol file) | 202 | also reads ld65's label file (`test_oo2_fs`'s `imp_read`) |
| `test/s1/vbcc/`, `test/s1/oofs-vbcc.patch` | 188, 11 | removed at DS5; `test/s1`'s shared sources stay (section 6) |

**The words:** the Programmer's Guide's chapter 4 (how a C program is built, the pseudo-registers, `dpcall.py`), its
README's row, chapter 2's line 53, chapter 6's lines 10-11 and 146-151, chapter 8's line 152; README.md lines 71-72;
16 records in `hw/future/` name vbcc as history, and stay as they are.

The C itself is portable. Under oocc's large model at `-O`, all 22 of OOFS.BIN's C files compile with **no errors and
no warnings** (vbcc gives one, in liboofs's `catalog.c`). The shell compiles and links, with five warnings for
unused parameters in `cmds.c`; five of the ten test programs compile cleanly, and the other five need one line each.

## 2. The model, measured first ##

oocc has two data models (oocc's `spec/abi-65816.md`, sections 2 and 9): the **small**,
16-bit data pointers with every C object in bank 0 and DBR 0; and the **large**, 24-bit data pointers, static data in
one data bank of the program's own, DBR that bank. **oocc has no `far` qualifier:** C4 chose the large model and left
a qualifier "possibly later", and oocc refuses `__far__` ("Invalid '__far__' qualifier", measured).

**Where the kernel's C keeps things today** (measured from vbcc's `OOFS.map` and by `sizeof` under oocc):

| What | Where | Bytes |
|---|---|---|
| Static data: `fs.c`'s tables (handles 8,992, volumes 1,264, CP/M instances 928, two path buffers 1,024, two entries 736, the call's block 350, the rest 96) and `ld.c`'s 672 | OOFS.BIN's BSS, bank 5 today | 14,062 |
| Constants (liboofs's tables and strings) | OOFS.BIN's image, bank 5 | 11,447 (vbcc), 11,266 (oocc) |
| Initialised data | | 0 |
| Each mounted OOFS volume: two node buffers of `OOFS_NODE_MAX` (8,192) and `struct oofs` (5,515) | `kp_alloc`'s pages, any bank, within one | 21,899 (86 pages); 8 volumes at most |
| Each CP/M image: `struct cpm` (1,617) and its directory (`maxdir` x 32) | two `kp_alloc` runs | 1,617 + up to 65,536 (`oodos-32m`'s 2,048 entries) |
| A loaded program's segments | `kp_own`'s pages, the program's, any bank | the program's |
| The call: `of_args` / `ld_args` | the kernel's bank (`OS_BANK`) | 16 / 28 |
| The caller's process record (`PR_`) | `k_procs`'s bank | read and written by offset |
| A program's buffer and blocks (`FS_READ`, `FS_WRITE`, every block at A/Y) | the program's banks | any |
| The C's stack | the file stack, bank 0 | 8 KB; deepest on S1's trial 581 (vbcc), 531 (oocc large) |
| The C's direct page | a pool page, bank 0 | vbcc uses 80 bytes, oocc 64 |

**Which pointers cross banks:** all but the statics. liboofs takes its node buffers in `oofs_init`, reads and writes
straight into the caller's buffer (`oofs_read(..., b->buf, ...)` in `fs.c`), and hands its device callbacks buffers
in any bank; `fs.c` reads the kernel's records and the caller's blocks; `ld.c` writes the program's segments.

**The small model doesn't fit,** for three reasons, each enough alone:

1. **Bank 0 can't hold the buffers.** The pool is `$0000-$F7FF`, 63,488 bytes, shared by up to 64 processes' kernel
   stacks (512 bytes each), every program's stack and direct page, and the 8 KB file stack. One OOFS volume's 21,899
   bytes is a third of it; eight are 175 KB; one `oodos-32m` CP/M directory is 64 KB by itself. OOFS's 25,328 bytes
   of static data would take 40% before any volume.
2. **Every crossing would need a far pointer, and there is none.** The program's buffer goes into liboofs's own API,
   so liboofs would need far pointers too (or `fs.c` a bounce buffer and a copy for every read and write), and oocc
   has no qualifier to give them.
3. **The structs the kernel shares change size.** Compiled small, `struct fs_args` is 12 bytes (the kernel's
   `OFA_` is 16), `struct kio_req` 14 (`BR_` is 16), `struct ld_args` 22 (`LDA_` is 28): `fs.c`'s own compile-time
   check fails ("Size of array 'fs_check_sizes' is invalid").

**So the kernel's C uses the large model,** as oocc's OODOS programs do. Its static data is one data bank: RODATA
11,266 + BSS 14,062 = **25,328 bytes of the 65,535 allowed**. Its layouts hold: with the checks forced on, `fs.c`'s
and `ld.c`'s compile-time size checks pass under oocc's large model (`fs_args` 16, `kio_req` 16, `ld_args` 28, the
nine blocks of `fs_check_sizes`, `proc_cwd` 8), as does the shell's (`os_status` 28).

**What the large model costs in bank space** (oocc `3b32b0427`, `-O`; vbcc `-O0` from today's build):

| | vbcc `-O0` | oocc large `-O` | oocc / vbcc |
|---|---|---|---|
| liboofs's 19 modules, code | 113,539 | 145,478 | 1.281 |
| `fs.c`, `cpm.c`, `ld.c`, code | 50,416 | 61,468 | 1.219 |
| all code, the library's and the thunks' with it | 164,593 | 207,849 | 1.263 |
| constants | 11,447 | 11,266 | 0.984 |
| BSS | 14,062 | 14,062 | 1.000 |
| `OOFS.BIN`'s file | 176,805 | 220,162 | 1.245 |
| its pages (the BSS's with them) | 746 | 916 | 1.228 |
| its banks | 3-5 | 3-6 | |

liboofs's growth, 28.1%, is S1's trial's 28.3% again (158,766 against 123,749). For scale: oocc's small model at `-O`
is 153,360 bytes for the same C files (6.5% under vbcc), and oocc unoptimised is 247,376 (50.9% over).

The linked layout (scratch, below) puts `fs`, `cpm`, `file`, `name` and `order` with the header in bank 3 (540 bytes
free); `catalog`, `btree`, `walk`, `node`, `ld` and `types` in bank 4 (90 free); `stream`, `own`, `log`, `attr`,
`check` and `hdr` in bank 5 (83 free); and the rest (11,230 bytes), the library (`memcpy`, `memmove`, `memset`,
`memcmp`, `strcpy`, `strlen` and oocc's runtime, 804 bytes) and the data bank in bank 6, the BSS last, page-aligned, so the kernel's
`of_zero` is unchanged. **The packing is tight:** a few hundred bytes more in banks 4 or 5 and a file moves (section 4).
The largest file is `fs.c` at 32,841 bytes, so no file needs oocc's code split. The 170 extra pages are 43.5 KB of
the machine's 15 MB. The kernel takes the pages the header asks for at boot; vbcc's link script allowed `$50000`
from `$030000`, 1,280 pages.

**Speed** isn't measured on the real kernel here (DS2 measures it). S1's trial, oocc's C4(e) figures, large model
against vbcc `-O0`: a 4 KB create +8.0% (5,866,458 cycles against 5,431,967), mkfs −1.3%, a lookup +10.5%, the whole
run +8.8%, the stack 531 bytes against 581.

**How the figures were taken** (in the session's scratch directory, not committed): vbcc's `OOFS.BIN` built by
`tools/toolchain/build.sh oofs` from oofs at `2e75c89`, its map summed by section and module; oocc built from
`git archive 3b32b0427` (`make bin`, `make -C libsrc native816`); each C file compiled with `cc65 --native816
--data-model large -O --standard c99` and sized by `od65 --dump-segsize`, then all linked by ld65 with a scratch
ca65 header (the same thunks) and a four-bank config, against `oo2-large.lib`; the struct sizes from a probe file
compiled in both models; the shell built both ways (`build.sh prog816`; `cl65 -t oodos -O` with a scratch ca65
`os_call`) and its `.816` headers read.

## 3. The ABI: where oocc's C meets the kernel ##

oocc's large model (oocc's `spec/abi-65816.md`, sections 1-10) against vbcc's ABI
as S1 recorded it ([s1-toolchain.md](s1-toolchain.md#the-abi-in-practice-vbcc)):

| | vbcc (today) | oocc large | Effect |
|---|---|---|---|
| Calls | `JSL`/`RTL` | the same | none |
| First argument | A, or A and X for 32 bits | the same (a 4-byte pointer: A the low 16, X the bank) | none |
| Other arguments | stack, from `4,s` | the same, pushed right to left, the caller pops | none |
| Result | A, or A and X | the same | none |
| Registers' widths at a boundary | 16-bit A and index, decimal clear | the same; M and X set back before a return | none |
| Y | scratch | scratch | none |
| Direct page | 80 bytes, `r0`-`r31` and `btmp0-3`, linked at offset 0 | 64 bytes at D (`r0`-`r3` scratch, `r4`-`r7` kept, the rest reserved), no symbols linked | `head.s`'s and `crt816.s`'s pseudo-register sections go; `oscall.s` is rewritten |
| Calls through a pointer | a stub's `JMP [btmp3]`, bank 0 absolute, mended by `dpcall.py` | `__callr0`, the pointer read through D | `dpcall.py` and `dpfix.s` go |
| `memcpy` across banks | `dpfix.s`'s, `MVN` patched in RAM | oocc's: `MVN` from a stub built on the stack each call | none |
| **DBR** | never used (`-near-threshold=0`: every static by long address) | **the data bank at every boundary**, kept by every callee | **the shim must set it** |
| Stack | the file stack | the same; a local must be within 255 bytes of S (none is: everything compiled) | none |
| Model mark | none | each object imports `__oocc_model_large`, exported by `crt0` only | the image has no `crt0` (section 8) |

**The crossings, one by one:**

1. **The kernel calls the C: four entries** (`fs_init`, `fs_call`, `fs_end`, `ld_call`), through `ofs_enter` and the
   header's `JML` table at `OFH_ENTRY`. The shim sets 16-bit registers and decimal clear (`REP #$38`), D to `ofs_dp`
   (a pool page), S to the file stack's top, and the pointer to `of_args` or `ld_args` in A and X; the result comes
   back in A. All of this is oocc's convention already. **What changes:** the shim sets DBR with
   `pea ^OFS_BASE * $0101; plb; plb`, bank 3. Under oocc the data bank is wherever the link puts the data, bank 6 in
   the measured layout. So `OOFS.BIN`'s header gives its data bank at `+14` (reserved today), the header's version
   goes from 3 to 4, `ofs_load` keeps the bank in a new `ofs_dbr`, and `ofs_enter` loads DBR from it. vbcc's head
   writes 3 there (its code never reads DBR), so one kernel loads both builds while both exist. The alternative, the
   data in bank 3 beside the header, would put the BSS in the middle of the image and change `of_zero`; the header
   field is smaller.
2. **The C calls the kernel: ten imports** (`bkf_info`, `bkf_read`, `bkf_write`, `bkf_barrier`, `bkf_mount`,
   `bkf_unmount`, `kf_alloc`, `kf_free`, `ktf_time`, `kf_own`), through `head.s`'s thunks and the `JML`s the kernel
   patches at load. The thunks turn the C's pointer (A and X) into the far entries' A and Y, and back for
   `kp_alloc`'s and `kp_own`'s results; `kp_own` takes its second argument from `4,s`. **oocc's large model puts every
   argument and result in the same place**, so the thunks are the same instructions, in ca65's syntax. The far
   entries push and pull P, D and DBR (`kf_alloc`, `kf_own`, `kf_free` in `fs.s`, the block layer's `bkf_`, the
   clock's `ktf_time`), so they return with oocc's DBR and widths intact; they change Y, which oocc allows.
3. **Memory both sides read:** `struct fs_args` (`OFA_`), `struct ld_args` (`LDA_`), `struct kio_req` (`BR_`), the
   process record by byte offset (`FS_PR_ID`, `FS_PR_VOLUME`, `FS_PR_FOLDER` and `ld.c`'s), `struct os_time`,
   `struct proc_cwd`, and os.inc's blocks. oocc packs structs with no alignment and makes a data pointer 4 bytes,
   as vbcc does; the compile-time checks pass under oocc (section 2). **But they are `#ifdef __VBCC__`**, so under
   oocc they would be skipped: DS1 makes them `#if defined(__VBCC__) || defined(__OOCC_LARGE__)`.
4. **`crosses()` in `fs.c`** refuses a caller's buffer or string that crosses a bank (the book's "a block may not
   cross a bank", frozen at 2.0). It too is `#ifdef __VBCC__`; on anything else it returns 0, for the host build.
   **Under oocc it would compile to "never crosses" and the refusal would be gone, silently**, and no test today
   would notice: no OO-2 case passes a crossing buffer. DS1 widens the guard as in 3; DS2 adds the case.
5. **Calls through a pointer inside the C:** liboofs's device callbacks (`read`, `write`, `barrier`) and its clock,
   and `cpm.c`'s. oocc's `__callr0` reads the pointer through D, so it works on `ofs_dp` as on any page.
6. **Interrupts while the C runs:** the dispatcher (`sysarea.s`'s `irq_disp`) pushes DBR and D, sets the handler's
   own (`IH_DBR`, `IH_DP`), and pulls both before `RTI`. A break or `BRK` while `ofs_busy` is set is the kernel's
   (`nmi_k`, `trap_k`), acted on at the call's return. Nothing to change. **Note for P5:** vbcc's C never read DBR,
   so a path that lost DBR across a wait inside the C would have gone unseen. P5's waits inside the block layer,
   called from the C, must keep it; since P5 comes after the switch, its tests run on oocc and catch it.
7. **The loader's output** (`ld.c` into `kp_own`'s pages, its relocations by byte) is plain large-model C: no change.

**The programs' side** (the shell and the test programs): OODOS starts a program as oocc's `crt0` expects (A the
process ID, X and Y the command line, D its page, DBR its data segment's bank); oocc's `crt0` keeps the command line
for `argv` without changing it, so `proc_args()` still reads it. `os_call(fn, a, y, r)` takes `fn` in A and the rest
at `4,s`, `6,s` and `8,s` under both compilers; only its use of the pseudo-registers changes (oocc's `r1` is at
offset 4, not 2). `main`'s result reaches `OS_EXIT` through oocc's `exit()` instead of `crt816.s`'s `os_exit`, with
the same code.

**On the assembly side, then:** `OFH_VERSION` 4 and `+14`, `ofs_dbr`, `ofs_enter`'s DBR (DS1); `head.s` in ca65
(DS2); `oscall.s` in ca65 (DS3). Nothing else in the kernel.

## 4. The build ##

**OOFS.BIN** (`oodos2/fs/Makefile`): each C file by `cc65 --native816 --data-model large -O --standard c99`, the
`--code-name` its bank's (`CODE`, `CODE2`, `CODE3`, `CODE4`) from a table in the Makefile; `ca65`; `ld65` with
`oofs.cfg` (four memory areas from `$030000`, `fill = yes` between the code banks, the last bank holding the last
code, the library, then RODATA, DATA and BSS page-aligned; at most `$FFFF` in it, as spec 9.3 asks), linked with
oocc's freestanding large-model library (section 8). A warning in `fs.c`, `cpm.c` or `ld.c` fails the build, as
today; liboofs's go to `warnings.txt` (there are none). **The bank table** is checked by ld65 itself: a bank that
overflows is a link error naming it, and the table is rebalanced then. If oocc gives ld65 packing across banks
(code-split's second unit), the table goes.

**The programs:** `cl65 -t oodos -O` with `oodos2/include`, `os.c` and the ca65 `oscall.s` (built once into
`oodos2/lib/os.lib`), linked by oocc's `oodos.cfg`; ld65 writes the `.816` itself (its `o816` format, version 1 of
chapter 6). No `mk816.py` for C programs. The shell's two code segments (`-far`) aren't needed: its code is 27,121
bytes. **TWO.816's `-databank`** (its data on a bank's start) has no equivalent in `o816`, which bank-aligns only a
segment of a whole bank; TWO is built without it, and ASM.816 (ca65, `mk816.py`) keeps testing a bank-aligned data
segment.

**`mk816.py` stays** for ca65's programs (HELLO, KEYS, CLK, BLKT, SPIN, ASM) and GW-BASIC's `GWBASIC.816`, which the
system's ca65 2.19 builds. ld65's `o816` can't yet express their usual layout: **measured on HELLO**, prog1.cfg's one
segment that is both the code and the data bank is refused ("The entry ... isn't in a code segment's bytes" as `rw`;
"Cannot place r/w segment 'DATA' in r/o memory area" as `ro`). Retiring `mk816.py` is its own later unit (question 8).

**Where oocc comes from** (as the OO-2 release builds take ooe-6502 at a pin, from its source):

- **The pin:** `set(OOCC_PIN <commit>)` in `test/oo2/CMakeLists.txt`, beside `OOFS_PIN`, read by `oodos2/Makefile`
  as it reads `OOFS_PIN`. First `3b32b0427`, or the commit with section 8's asks.
- **Built by** a new `tools/toolchain/oocc.sh BUILD-DIR`: `git archive $OOCC_PIN` from `OOCC_REPO` (default
  `~/workspace/oocc`, as `OOFS_REPO`) into `${XDG_CACHE_HOME:-~/.cache}/oodos/oocc-$OOCC_PIN`, then `make bin` and
  `make -C libsrc native816` there (which makes the freestanding library too, from oocc `6be65386`: DS2b), a stamp
  file when both pass and the libraries are there; it prints the directory. Once per pin per machine,
  shared by every worktree and the gate. **About 3 seconds** on this 16-CPU arm64 machine (2.4 s the tools, 0.4 s
  the libraries). Native on arm64 and x86-64 (oocc's own gate runs on both); no Docker, no network.
- **Called by full path, never put on `PATH`.** oocc's tools keep cc65's names (`cc65`, `ca65`, `ld65`), and OODOS
  1.x, its C, GW-BASIC and the 2.x kernel are built by the system's cc65 2.19 from `/usr/bin`. The kernel stays on
  it (question 9).
- **The gate:** `tools/check.sh` step 10 builds the pin first (it needs `OOCC_REPO` instead of the
  `oodos-s1-vbcc:dev` image; Docker remains for cpmtools). The release record names the pin.

**How the pin moves:** by a branch of its own (`chore/oocc-pin-<short>`), never inside a feature, when oocc lands
something OODOS needs or before a release candidate. It runs the whole oo2 suite: `test_oo2_fs`'s volumes compared
byte for byte with the host library's, `fsck.oofs` on each, the loader and shell suites. OOFS.BIN's pages and a
create's cycles are reported beside the last pin's, never asserted. It moves only to a commit on oocc's `main`,
whose own gate (the S1 trial in both models, the suites under OODOS) has passed. This replaces D2's three vbcc
conditions (question 3).

## 5. Verification ##

- **oodos's full gate on the oocc build:** `tools/check.sh changed main` per stage, and the **whole** oo2 suite at DS2
  and DS3, since OOFS.BIN is under every file call and the shell under every typed command.
- **S1's figures on the real kernel:** a 4 KB create, a lookup and a 64 KB read through `FS_` calls, timed by the rig
  on the same card with each build (DS2), reported in the stage record beside the trial's; not asserted.
- **fsck on volumes the oocc build writes:** `test_oo2_fs` and `test_oo2_cpm` already compare every volume they write
  with the host library's, byte for byte, and run `fsck.oofs` (and cpmtools' `fsck.cpm`) on them. A miscompile in
  liboofs shows as a difference there, as it did in S1.
- **OOFS.BIN's size and bank use:** the stage record gives its file bytes, pages and banks, and the data bank's bytes,
  beside vbcc's (section 2's table, then measured on the real link). **Bank 0:** unchanged for OOFS (`ofs_dp` and the
  8 KB file stack); for programs, each one's stack and direct page are its header's as before (4 KB and 256 bytes by
  default under both).
- **The 1.x side unaffected:** check.sh's steps 1-9 and 11 run unchanged, with the system's cc65; GW-BASIC 1.x's
  images stay byte-identical (step 4's own check); oocc's directory never on `PATH`.
- **The new must-fail case (DS2):** an `FS_READ` whose buffer crosses a bank (a `MEM_ALLOC`'d block, the buffer
  pointing 16 bytes before its bank's end, 32 bytes asked) gets `E_BADARG` and writes nothing; it fails on a build
  whose `crosses()` returns 0.

## 6. vbcc's build, kept and then removed ##

From DS1 to DS5 both builds exist, chosen by `OODOS_CC=oocc|vbcc` (CMake `-DOODOS_CC`, and `oodos2/Makefile`'s
`CC816`), oocc the default from DS2. The kernel is the same binary for both (header version 4). vbcc's build is run
in full (the whole oo2 suite) at DS2's and DS3's merges and once at the release candidate (DS4), not in every gate.

**DS5 removes it,** after a release has passed on oocc and on the owner's word: `vbcc.Dockerfile`, `fetch.sh`'s vbcc
part, `build.sh`'s `images`, `vbcc`, `prog816` and `oofs`, `oodos2/fs/Makefile.vbcc`, `oofs.cmd` and vbcc's head,
`oodos2/lib/crt816.s`, `prog816.cmd`, `dpcall.py`, `dpfix.s` and its vbcc Makefile, `test/s1/vbcc/` and
`oofs-vbcc.patch`, `OODOS_CC`, and the `__VBCC__` branches (the guards become oocc's alone).

**What DS5 must not remove:** `test/s1`'s shared sources (`smoke.c`, `trial.c`, `print.c`, `host_ref.c`, `s1.h`,
`oofs-int16.patch`). oocc's S1 trial reads them from oodos at the commit its `util/run816/oodos.pin` names
(`ci/fetch-pin.sh oodos`), and it is the guard on every oocc change. Calypsi's harness (`test/s1/calypsi/`,
`calypsi.Dockerfile`) is S1's history, unrelated to vbcc (question 7).

## 7. The stages ##

Each stage is a branch, builds, and is tested on ooe-6502's OO-2 kit through the rig (`test/oo2`), with a raised
`OS_BUILD`. Proportional testing: no mutants, no cycle counts or sizes pinned. Each stage runs the suites its change
touches, then the branch gate (`tools/check.sh changed main`). Names: DS, to stay clear of S (2.x's stages), P (the
scheduler's), GW (GW-BASIC's) and C (oocc's).

**Order:** after P4 (`feat/p4-jobs`, which changes the shell's C and the CMakeLists) merges, and **before P5** (which
changes OOFS's path: the SD card and DMA as real waits) and P8 (redirection, the shell again). P5 is then built and
tested on oocc only, and its waits inside the C are checked with a C that needs DBR kept. GW3 and the GW stages are
ca65 and independent.

| Stage | What | Tested by | What it could break, and how it's caught |
|---|---|---|---|
| **DS0** (`docs/d2-switch`) | This plan; D2's ruling recorded | `make -C docs check` | |
| **DS1. The pin and the traps** (`feat/ds1-oocc-pin`) | `OOCC_PIN`, `tools/toolchain/oocc.sh`, check.sh's step 10 needs; `OODOS_CC` (vbcc still the default); the `__VBCC__` guards widened (`crosses()`, `fs.c`'s and `ld.c`'s checks); `OFH_VERSION` 4 with the data bank at `+14`, `ofs_dbr`, `ofs_enter`'s DBR; vbcc's head writing 3; an oocc build of OOFS.BIN and the shell in the gate, linked but not run. **No behaviour changes.** | the whole oo2 suite on vbcc; `test_oo2_fs`'s header cases (a version 3 header refused, "isn't an image this kernel loads"); the oocc build links | a header mismatch: OOFS.BIN refused at boot, so every file test fails at once (`test_oo2_boot`, `test_oo2_fs`); the widened guard wrong on the host build: `test_oo2_fs`'s host runs |
| **DS2. OOFS.BIN by oocc** (`feat/ds2-oofs-oocc`) | `head.s` in ca65; `oofs.cfg`; the Makefile and its bank table; `build.sh oofs`'s oocc path (or `oocc.sh`); OOFS.BIN by oocc by default; `fs_rig.h` reading ld65's labels; the crossing case | the whole oo2 suite; `test_oo2_fs` (volumes against the host's, `fsck.oofs`), `test_oo2_cpm`, `test_oo2_run` (the loader), `test_oo2_shell`; the new case; vbcc's OOFS.BIN through the whole suite once; the figures (section 5) | DBR wrong: every static read goes astray, so `fs_init` fails and the boot says "OOFS.BIN didn't start"; a layout drift: the compile-time checks; a miscompile: a volume unlike the host's; a lost callback: the block tests; a bank overflow: ld65's error; the file stack: P2's guard word (if it covers the file stack; else DS2 adds it) |
| **DS2b. The pin moved; OOFS.BIN on oocc's freestanding library** (`feat/ds2b-oocc-free`; added by the owner, 2026-12-07) | `OOCC_PIN` to oocc `6be65386` (section 8's asks 1 and 3 delivered); `oocc.sh` checks the freestanding library is built; `OOFS.BIN` linked with `native816-free-large.lib` instead of `oo2-large.lib`, `head.s` no longer exporting the model's mark, and saying which of the kernel's steps meet each duty oocc's doc gives an entry | the whole oo2 suite (as a pin move, the owner's answer 3); the figures beside DS2's, reported | a duty of the entry's unmet: the suite's file tests (DS2b's must-fail); a library module that reaches outside the library: ld65's unresolved external |
| **DS3. The programs by oocc** (`feat/ds3-progs-oocc`) | `oscall.s` in ca65 and `os.lib`; the shell and the C test programs by `cl65 -t oodos`; VIDT's, SNDT's, DEVT's and MEMT's call of a `BRK` in data, and TWO's banks of `main`, through an integer (oocc refuses a cast between a data and a function pointer, and taking `main`'s address); `cmds.c`'s five unused parameters (oocc warns, and a warning fails the build); `oodos2/Makefile`'s card; README; the Guide's chapter 4 (building with oocc, the 64-byte direct page, no `dpcall.py`) and the vbcc lines of chapters 2, 6 and 8 made compiler-neutral; an `os.h` probe in step 9: every block's `sizeof` and offsets under oocc against os.inc's | the whole oo2 suite: `test_oo2_shell`, P4's `test_oo2_jobs`, `test_oo2_sched` (LETTER, STRESS), `test_oo2_run` (TWO, LAUNCH), `test_oo2_call` (CTEST, its direct page case), `test_oo2_dev`, `_video`, `_sound`, `_memory`; `make -C docs check`; vbcc's programs through the whole suite once | the shell's start (its command line, Startup's): `test_oo2_shell`; an exit code: `test_oo2_run`; a block's layout: the probe and each group's suite; the shell's stack: the guard word at its foot ends it as a fault |
| **DS2c. The pin moved: ask 6 fixed, `-O`'s `r4`-`r7`** (`feat/ds2c-oocc-pin`; the owner relayed oocc's go-ahead, 2026-12-07) | `OOCC_PIN` to oocc `abff4c2a` (section 8's ask 6 fixed; oocc's step 3: `-O` keeps values in `r4`-`r7`, `$10`-`$1F` of the C's direct page, callee-saved); FSTEST's nested conditional back; CTEST's regression for ask 6; the assembly at a C direct page audited | the whole oo2 suite (as a pin move); `test_oo2_call`'s CTEST lines; `test_oo2_fs` (volumes against the host's, fsck, the direct-page guard); the figures beside DS2b's, reported | ask 6 back: CTEST's lines and FSTEST's mounts (the must-fail at `6be65386`); assembly that changes `$10`-`$1F` of a C page: values lost across a call, a volume unlike the host's |
| **DS2d. The pin moved: the lean start, H1 and H2 fixed** (`feat/ds2d-oocc-pin`; approved by the owner, 2026-12-07) | `OOCC_PIN` to oocc `225b0ca4` (section 8's ask 4, and H1 and H2); FSTEST's `aget` as it was before DS2c | the whole oo2 suite (as a pin move); the programs' link maps; the figures beside DS2c's, reported | a start or an end changed: the command line (`test_oo2_shell`), an exit code (`test_oo2_run`, `test_oo2_call`) |
| **DS4. A release on oocc** (2.3's, prepared 2026-12-08: [release-2.3.md](release-2.3.md); vbcc's build not run, as DS2c's notes say) | The release built and gated on oocc; vbcc's build through the whole oo2 suite once beside it; the release record gives both builds' OOFS.BIN and shell sizes and the pin | the release's own steps | a difference between the builds: the two runs' results, compared |
| **DS5. vbcc removed** (`chore/ds5-drop-vbcc`) | Section 6's list, on the owner's word after DS4 | the gate; `make -C docs check`; `grep -ri vbcc` leaves only records and history | something still reached vbcc's files: the gate's builds |

**What the owner sees first: DS2.** The emulated OO-2 boots with OOFS.BIN built by oocc ("OOFS.BIN, 229 KB at
03:0000"), and every file test passes on it, its volumes the host's byte for byte.

## 8. What oocc is asked for ##

Asks for oocc's agent, relayed by the owner. **None blocks DS1;** the first is wanted before DS2. **Asks 1 and 3 are
delivered** (oocc `main` `6be65386`, "oodos's asks 1 and 2" in oocc's numbering; taken by DS2b, below); **ask 6 is
fixed** (oocc `main` `abff4c2a`; taken by DS2c, below); **ask 4 is delivered** (oocc `main` `225b0ca4`; taken by
DS2d, below); 2 and 5 are open.

1. **A freestanding large-model start for an image with no `crt0`.** OOFS.BIN is entered by the kernel, not by a
   program's start: it needs `string.h`'s functions and the runtime helpers, no system layer, no heap, no `crt0`,
   and a sanctioned way to satisfy `__oocc_model_large` (a `crt0` that exports the mark and nothing else, or a
   library for it). **Measured:** linking `oo2-large.lib` with a header that exports the mark itself works, and
   pulls only `strcpy`, `strlen`, `rt816`, `memcpy`, `memmove`, `memset` and `memcmp`; but it leans on the library's
   insides. With it, a stated guarantee: those routines never assume DBR 0, a fixed D or a `crt0` variable, and
   `memcpy`'s stack stub is safe in an interrupt (spec 9.7 says so; a test that holds it). **Delivered** (DS2b):
   `lib/native816-free-large.lib`, oocc's `doc/oodos.md` ("The freestanding library, for an image with no crt0") and
   spec 9.7 ("The freestanding library"), held by oocc's `test/oocc/free/` (D and DBR moved, an interrupted `memcpy`).
2. **ld65 packing code across banks** (code-split's second unit, its question 1 (b)): OOFS.BIN's measured layout
   leaves 90 and 83 bytes free in two banks, so a fixed `--code-name` table will need rebalancing as the code grows.
   Wanted, not needed.
3. **`<oodos.h>` and oodos's `os.h` together.** Both define 68 of the function numbers (`OS_EXIT` among them), and
   oocc's spell them differently (`0x0001` against `0x0001u`), so a program that includes both fails to compile
   ("Macro redefinition is not identical"). `os.h` is frozen as a source API, so the fix is oocc's: spell them as
   `os.h` does, or leave them to `os.h` when it is included. OODOS's own C includes `os.h` alone, so it isn't
   blocking. **Delivered** (DS2b): `<oodos.h>`'s 68 spelled as `os.h` spells them, either order clean.
4. **A lean start for programs that use no `stdio`.** oocc's `crt0` ends through `exit()`, which closes PDCLib's
   streams and so pulls in its stream set-up, oocc's OODOS system layer and the heap: 10,713 bytes of library code
   (the system layer 3,847, the heap 4,771, PDCLib's streams 1,402, the runtime and `mem*` 671, `os_call`'s stub 22)
   and about 4.7 KB of data, in a program, the shell, that calls only `os.h`. The shell is 253 pages a run against vbcc's 170. Wanted, not needed (question 6). **Delivered** (DS2d): automatic
   for every program (oocc's `plans/lean-start.md`, spec 9.7): the streams are linked only if the program uses them,
   argv only if its `main` takes parameters. The shell went from 293 pages a run to 229.
5. **For `mk816.py`'s later retirement, not for this switch:** `o816` able to make an `rw` memory area a code
   segment (a ca65 program's one segment that is both its code and its data bank), and to bank-align a data segment
   smaller than a bank (TWO's `-databank`, ASM's `align=bank`).
6. **(DS3) A miscompile to fix:** a conditional whose first arm is an integer constant widened to a pointer (or a
   `long`), and whose second arm is another conditional, `c ? 0 : o ? p : q`: at `6be65386`, with `-O` or without, the
   inner conditional's first arm jumps into the constant's widening, so its result's high word (a pointer's bank) is
   replaced (`ldx #$0000`; for a `long`, the 0's sign extension). Found by FSTEST (DS3, below); a cast on the 0, or
   the inner conditional on its own, compiles right. Wanted before the next pin move: OODOS's C has no other case of
   it today (DS3's scan), but nothing stops a new one. **Fixed** (DS2c): oocc `54ea18434` ("a nested ?:'s end stays
   off the outer true arm's conversion"), merged at `abff4c2a`, in both models, plain and `-O`. FSTEST has its
   nested conditional back, and CTEST holds the shape (DS2c, below).

**H1 and H2, fixed at `225b0ca4`** (DS2d). Two miscompiles in `abff4c2a` and every earlier oocc, reported by oocc
during DS2c (2026-12-07); vbcc's builds weren't affected. Not asks: oocc found and fixed them.

- **H1:** a conditional used as the address of a store, in a statement of its own: `*(c ? &a : &b) = x;`, and the
  variants `(c ? p : q)->field = x;`, `*(c ? p : q) += x;`. An array index that is a conditional, `a[c ? i : j] = x`,
  was never affected.
- **H2:** indexing an array member of a small struct that is a value, returned by a function or by a conditional:
  `f().arr[i]`, `(c ? s : t).arr[i]`.

**The rule against them is lifted.** From DS2c to DS2d, OODOS's C was to have no conditional in a store's address
"(its pointer or its index)" and no member of a struct value; the index was never at fault, so the one rewrite the
rule caused, FSTEST's `aget`, wasn't needed, and is undone. Both shapes may be written.

**Not asked:** the code split itself (no file is near 60 KB); the large model's pointer kept in `r0` across accesses
(C4(e)'s untried candidate) or any speed work (question 2); a missing library function (none: everything the link
needs is in oocc's library).

## 9. The interfaces ##

**Nothing frozen at 2.0 changes, and programs are unaffected.**

- `OS_CALL`, the functions, the blocks, the error codes, the start state and the `.816` format are the kernel's and
  the loader's, which the switch doesn't touch. ld65's `o816` writes format version 1 as `mk816.py` does.
- **`os.h` as a source API:** it compiles unchanged under oocc, with oocc's standard headers too; every wrapper's name,
  arguments and return stay; its structs keep their sizes (compiled and checked: `os_status` 28 and the file
  group's nine blocks; DS3's probe checks all of them).
- **Programs built by vbcc** keep running: their binary contract is `OS_CALL` (D1), not the compiler's.
- **Not frozen, and changing:** `OOFS.BIN`'s header (version 4), the toolchain, `build.sh`, the Guide's chapter 4's
  build section (freeze-2.0.md: "nor how `tools/toolchain/build.sh` builds") and the wording of chapters 2, 6 and 8
  that names vbcc (the rules they state, a block within one bank and pointer arithmetic that wraps in its bank, are
  oocc's as well: spec 9.3 and 9.5).

**Nothing would change** that has to go to the owner as a break.

## 10. Questions for the owner ##

1. **What switches.** (a) All of OODOS's own C: OOFS.BIN, the shell and the C test programs; (b) OOFS.BIN only.
   **Recommended: (a).** One compiler in the gate and the release; the shell needs only its five unused
   parameters marked, and its cost is question 6's.
2. **Optimised or not, and speed.** (a) `-O` now, accepting the large model's figures (a create about 8% slower than
   vbcc `-O0` on S1's trial); (b) unoptimised; (c) wait for oocc's next speed work. **Recommended: (a).** oocc's
   suites and S1's trial pass at both; the figures are `-O`'s; vbcc's `-O0` rule was about vbcc's optimiser.
3. **The guard on a compiler update** (vbcc's three conditions replaced). (a) A pin moves on its own branch, only to a
   commit on oocc's `main` whose gate has passed, and runs oodos's whole oo2 suite (volumes against the host's,
   fsck); figures reported, never asserted; (b) (a) plus S1's trial run in oodos too. **Recommended: (a).** oocc's
   gate already runs S1's trial in both models on every change, and `test_oo2_fs` makes the same byte-for-byte
   comparison on the real kernel.
4. **Where oocc's binaries come from.** (a) Built from the pin's source on each machine, cached per pin (about 3 s);
   (b) prebuilt binaries in S3 per pin. **Recommended: (a).** Nothing to publish or keep, native on both
   architectures, and the pin alone says what was used.
5. **OOFS.BIN's bank layout.** (a) A fixed table of files to banks now, ld65's overflow error the guard; (b) wait
   for ld65's packing. **Recommended: (a),** moving to (b) when oocc has it.
6. **The shell's size.** (a) Accept 253 pages a run against 170 now, and ask oocc for a lean start (section 8, ask 4);
   (b) keep the shell on its own start file without oocc's `crt0`. **Recommended: (a).** 21 KB is small beside 15 MB,
   and (b) would be a second start to keep.
7. **When vbcc goes, and with it what.** (a) DS5 after the first release that passes on oocc, removing vbcc's
   build, keeping `test/s1`'s shared sources for oocc's trial and Calypsi's harness as S1's record; (b) the same,
   Calypsi's harness removed too. **Recommended: (a).** Calypsi's files cost nothing and record S1; removing them is a
   separate tidy-up if wanted.
8. **`mk816.py`.** (a) Kept for ca65's programs and GW-BASIC; retired in a later unit after oocc's `o816` can express
   their layouts (ask 5) and they move to oocc's ld65; (b) kept for good; (c) retired in this plan. **Recommended:
   (a).** It works and is tested; (c) would move the ca65 programs and GW-BASIC onto oocc's ld65 within a C-compiler
   switch, and today's `o816` can't build them.
9. **The kernel's and 1.x's assembler.** (a) The system's cc65 2.19 for BOOT.BIN, 1.x and GW-BASIC, oocc's tools for
   the C only; (b) everything 2.x on oocc's ca65 and ld65. **Recommended: (a)** for this plan: the 1.x side stays
   untouched, as the brief asks. (b) can follow with mk816's retirement, if wanted.
10. **Hand-off:** the owner passes section 8 to oocc's agent. **Recommended: yes,** ask 1 before DS2.

Say "as recommended", or answer by number. The answers are recorded below before any stage starts.

## The owner's answers (2026-12-07) ##

All ten as recommended ("as recommended, merge the plan and start DS1 after P4"): 1, all of OODOS's own C; 2, `-O`,
the speed accepted; 3, a pin move on its own branch, from oocc's `main`, the whole oo2 suite, figures reported
not asserted; 4, oocc built from the pin's source on each machine, cached per pin; 5, a fixed file-to-bank table
with ld65's overflow error as the guard; 6, the shell's size accepted, the lean start asked of oocc; 7, vbcc removed
after the first release that passes on oocc; 8, `mk816.py` kept for now; 9, the kernel, 1.x and GW-BASIC on the
system's cc65 2.19; 10, the asks passed to oocc's agent (by the owner), ask 1 before DS2. DS1 starts after P4 merges.

(2026-12-09) Answer 9, for the kernel: the owner moved BOOT.BIN to oocc's ca65 and ld65 at `OOCC_PIN`
(`chore/kernel-oocc`; the same bytes as cc65 2.19's). 1.x stays on the system's cc65 2.19.

## DS1, as built (`feat/ds1-oocc-pin`, 2026-12-07) ##

- **The pin:** `OOCC_PIN` `3b32b042706015b0f76065e6b67258169a314e7d` (oocc `main`, C6(b) merged), beside `OOFS_PIN`.
  `tools/toolchain/oocc.sh` builds it into `~/.cache/oodos/oocc-<pin>` (about 3 seconds), prints the directory, and
  links `OOFS.BIN` (`oocc.sh oofs`) and a program (`oocc.sh prog816`); check.sh's step 10 builds the pin first.
- **The header:** the kernel loads version 4 only. "vbcc's head writes 3" means its data bank at `+14` is bank 3, the
  bank the shim always set, under header version 4, so one kernel loads both builds; a version 3 header (the old
  one, `+14` reserved) is refused, which is what `test_oo2_fs`'s header case checks, with a later version and a data
  bank outside the image's pages (`fs.s`'s `of_dbank`). Build 25.
- **What the link needed that the row didn't name:** a ca65 head and an ld65 configuration for `OOFS.BIN`
  (`oodos2/fs/oocc/`), and a ca65 `os_call` for the shell (`oodos2/lib/oocc/`): DS2 and DS3 take them over. The bank
  table is section 2's, with `fs`, `cpm`, `file`, `name` and `order` named for bank 3 and the rest to bank 6.
  `OOFS.BIN` by oocc: 219,908 bytes, 915 pages, banks 3-6, the data bank 6 (RODATA 11,266, BSS 14,062). The shell:
  code 30,985 bytes, library 10,713, data segment 29,628 (RODATA 6,579, DATA 1,935, BSS 21,114).
- **The shell warns six times under oocc, not five:** P4 added a sixth unused parameter in `cmds.c`. DS3's to mark.
- **The host build's guard:** with `crosses()`'s guard wrongly on for the host, `test_oo2_fs`'s host runs still pass
  (a host buffer is never near a 64 KB line); the cast is a warning. `oo2_fs_host` now builds with `-Werror`, so
  that guard wrong fails the build. The layout checks' guard wrong fails it anyway (their sizes are the OO-2's).

## DS2, as built (`feat/ds2-oofs-oocc`, 2026-12-07) ##

- **The files:** oocc's head, link and Makefile are `oodos2/fs`'s own now (`head.s`, `oofs.cfg`, `Makefile`, the bank
  table unchanged from DS1); vbcc's are kept beside them until DS5 as `head-vbcc.s`, `Makefile.vbcc` and `oofs.cmd`,
  which `build.sh oofs` runs. `oocc.sh oofs` runs `oodos2/fs`'s `Makefile`. `head.s` says what it leans on in oocc's
  library, as ask 1 isn't delivered: it exports `__oocc_model_large` itself, it takes `string.h`'s six functions and
  `rt816` (the multiplies, divides and `__callr0`) from `oo2-large.lib`, which import nothing but the model's mark,
  and it relies on the library's code being in `LIBCODE`, which `oofs.cfg` places.
- **The default:** `OODOS_CC` (CMake) and `CC816` (`oodos2/Makefile`) are `oocc` by default and choose the cards'
  `OOFS.BIN` only; vbcc's is made only when chosen. **The shell stays vbcc's under either until DS3** (DS1 had
  `OODOS_CC` choose the shell too; oocc's shell is still linked in every build, not run).
- **`fs_rig.h`** reads ld65's label file (`al 030024 .imp_read`) as well as vlink's symbols.
- **The crossing case:** FSTEST's `xread S` (the OO-2 only) takes a block of 257 pages from a bank's start
  (`MAF_CROSS | MAF_BANK`), fills 16 bytes each side of the bank's end, and reads 32 from 16 before it;
  `test_oo2_fs`'s `a_read_into_a_buffer_that_crosses_a_bank_is_e_badarg_and_writes_nothing` wants `E_BADARG`, none of
  the 32 changed and the handle's position unmoved. With `crosses()` saying "never" the read succeeds and writes 16
  bytes past the bank's end into the block's first 16 (the pointer wraps in its bank): the case fails.
- **The file stack's guard:** P2's guard word covers the programs' stacks and the kernel stacks, not the file stack.
  DS2 adds one: `K_GUARD` in the file stack's lowest word at boot, checked at each return from the C in
  `ofs_enter`; changed, the kernel says "OODOS: OOFS.BIN overran the file stack's guard at bb:aaaa; halted" (a new
  fault kind, `FK_FSTK`, the kernel's own). The deepest the C went on the figures' script below: 589 bytes (oocc),
  630 (vbcc), of 8,192.
- **The figures** (section 5; reported, not asserted). The same card and script, `TM_MS` around each part, the CPU at
  10,227,272 Hz, two runs after a first (the first, which loads and mounts cold, aside):

  | | vbcc `-O0` | oocc large `-O` | oocc / vbcc |
  |---|---|---|---|
  | a 4 KB create (open `wc`, a 4,096-byte write, close) | 438-439 ms | 450 ms | 1.026 |
  | a lookup (`FS_INFO` of `CAT:/Documents/Apple`, 100 of them) | 47.8 ms each | 53.0 ms each | 1.109 |
  | a 64 KB read | 4,047-4,048 ms | 4,073 ms | 1.006 |
  | the whole script (mounts, the above, unmounts), cycles | 112,729,892-112,730,030 | 118,933,216-118,933,331 | 1.055 |
  | `OOFS.BIN`'s file | 176,805 bytes | 219,908 bytes | 1.244 |
  | its pages (the BSS's with them) | 746 | 915 | 1.227 |
  | its banks; the data bank | 3-5; 3 (`+14`, never read) | 3-6; 6 | |
  | the data bank's bytes | | RODATA 11,266, BSS 14,062 (bank 6 holds 37,614 with the last code) | |
  | bank 0 | `ofs_dp` (a pool page) and the 8 KB file stack | the same | |

  The lookup's +10.9% is S1's trial's +10.5% again; the create's +2.6% is under the trial's +8.0%, and the read is
  the SD card's time more than the C's. Banks 3-5 have 471, 90 and 83 bytes free.
- **Where the plan was wrong, by measurement:** (1) a wrong DBR doesn't stop `fs_init` ("OOFS.BIN didn't start"):
  `fs_init` returns 0 with its tables zeroed in the wrong bank, and the boot says "SYSTEM.OOF can't be mounted as
  SYSTEM:: error 20" and comes to the kernel's console, so every file test fails at once all the same; (2) a lost
  callback in the head's thunks shows in `test_oo2_fs`'s logs and volumes against the host's, not in the block tests
  (`test_oo2_blk` drives the kernel's block calls from a ca65 program, not through `OOFS.BIN`).
- **Build 26.**


## DS2b, as built (`feat/ds2b-oocc-free`, 2026-12-07) ##

A stage the owner added between DS2 and DS3 (2026-12-07): the pin moved, on its own branch as the owner's answer 3
asks, and `OOFS.BIN` switched to oocc's freestanding library.

- **The pin:** `OOCC_PIN` `6be65386864c6f705d852ff350d0c5aa553e6dbf`, oocc `main`'s merge of "oodos's asks 1 and 2"
  (section 8's asks 1 and 3 here: oocc numbered them by what it was sent), checked an ancestor of oocc's
  `origin/main`. `oocc.sh`'s `make -C libsrc native816` makes the freestanding library with the rest; the script now
  checks that `lib/oodos.lib` and `lib/native816-free-large.lib` are there before it stamps a build, so a pin before
  `6be65386` is refused by name. The pin brings oocc's code split (`edd50e1`, one file's code across banks) too:
  **no effect on `OOFS.BIN`**, which, linked with DS2's head and `oo2-large.lib` under the new pin, is byte-identical
  to DS2's (no file is near the 60 KB limit, and `oofs.cfg` fills its banks itself). The shell, still linked and not
  run, has the same segments as DS1 recorded.
- **Ask 1, delivered:** `lib/native816-free-large.lib` (oocc's `doc/oodos.md`, "The freestanding library, for an
  image with no crt0"; spec 9.7, "The freestanding library"): `string.h`'s twenty functions that need nothing else,
  `rt816`, `mem*`'s stub built on the stack, and the model's mark. **Left out until oodos asks:** `strtok` and the
  Annex K `_s` functions (PDCLib's constraint handler, and from it `abort()` and stdio; `strtok`'s static state),
  `strerror` (PDCLib's locale and stdio data) and cc65's extras (`strdup`, `stricmp`, `strnlen`, `bzero` and the
  rest: `malloc` and `toupper`). `OOFS.BIN` calls none of them; one called is ld65's "Unresolved external".
- **Ask 3, delivered:** `<oodos.h>`'s 68 macros shared with `os.h` are spelled as `os.h` spells them. oocc's gate
  checks 62 of them against the oodos its own pin names (`util/run816/oodos.pin`, before S12f). **Six (`MEM_ALLOC`,
  `MEM_FREE`, `MEM_INFO`, `MAF_CROSS`, `MAF_BANK`, `MAF_INBANK`) aren't machine-checked by oocc until that pin moves
  past our memory group;** that is oocc's side. Probed here against today's `os.h`: a file including both, in either
  order, compiles clean under the new pin, the six included; under `3b32b042` it fails ("Macro redefinition is not
  identical").
- **The head, before:** it exported `__oocc_model_large` itself, linked `oo2-large.lib` (the OO-2 ROM monitor's
  library) for `string.h`'s six and `rt816`, leaning on those modules importing nothing else, and relied on the
  library's code being in `LIBCODE`. **After:** it links `native816-free-large.lib`, whose `model.o` gives the mark,
  so the head exports nothing of the library's; `LIBCODE` is now the doc's own instruction to the config ("places
  `LIBCODE` ... beside the image's code"), which `oofs.cfg` follows. The head's comment cites the doc and spec 9.7 and
  says which kernel step meets each duty the doc gives an entry. No kernel code changed for them:
  - `RODATA` and `DATA` in place, `BSS` zeroed: `ofs_load` reads the image to `OFS_BASE`, where it is linked, and
    zeroes the BSS;
  - D a direct page of 64 bytes or more: `ofs_enter` sets D to `ofs_dp`, a pool page;
  - DBR the data bank: `ofs_enter`, from `+14`;
  - native mode, A, X and Y 16 bits, decimal clear: `ofs_enter`'s `REP #$38`;
  - the stack in bank 0 and executable: the file stack, 8 KB of bank 0's pool.
- **The link:** the same seven modules (`memcmp`, `memcpy`, `memmove`, `memset`, `strcpy`, `strlen`, `rt816`) and the
  mark's, the same sizes (`LIBCODE` 804 bytes). Only their order in `LIBCODE` differs, so the bytes that differ are
  call and stub addresses: 630 before `LIBCODE` and 32 within it (`JSR`, `JML` and `PEA` operands).
- **The figures** (section 5; reported, not asserted; DS2's harness, the same card and script, two runs after the
  first):

  | | DS2 (oocc `3b32b042`, `oo2-large.lib`) | DS2b (oocc `6be65386`, the freestanding library) |
  |---|---|---|
  | a 4 KB create | 450 ms | 450 ms |
  | a lookup (100 `FS_INFO`s) | 53.0 ms each | 53.0 ms each |
  | a 64 KB read | 4,073 ms | 4,073 ms |
  | the whole script, cycles | 118,933,216-118,933,331 | 118,933,217-118,933,380 |
  | `OOFS.BIN`'s file | 219,908 bytes | 219,908 bytes |
  | its pages | 915 | 915 |
  | banks 3-5 free | 471, 90, 83 bytes | 471, 90, 83 bytes |
  | the file stack, deepest | 589 bytes of 8,192 | 589 bytes |

- **The must-fail:** with `ofs_enter` not setting DBR to the data bank (the doc's "DBR to the data bank"; scratch,
  reverted), the boot says "SYSTEM.OOF can't be mounted as SYSTEM:: error 5" and `test_oo2_fs` fails 11 of its 12
  cases (the header case, which needs no mount, passes). **A duty no test holds:** with `ofs_enter` leaving D the
  kernel's (`OS_DP`), the whole oo2 suite still passes. The C uses only `r0`-`r3` (`D+$00`-`$0F`, all scratch),
  and those bytes of the kernel's page are its own scratch (`kr_ptr`, `kp_str`, `k_tmp`, `k_t0`, `k_num`), loaded
  before each use, so that break is harmless today by layout. It would show once the C keeps `r4`-`r7`, where
  `r7` meets the console's `sc_on` at `$1E`.
- **Build 27.**

## DS3, as built (`feat/ds3-progs-oocc`, 2026-12-07) ##

- **The library:** `oodos2/lib`'s `Makefile` and `oscall.s` are oocc's now (DS1's `oodos2/lib/oocc/` moved up);
  vbcc's are kept beside them until DS5 as `Makefile.vbcc` and `oscall-vbcc.s`, which `build.sh prog816` runs.
  `os.lib` is an `ar65` archive of `os.c` and `oscall.s` (`oocc.sh oslib OUT`), built once in test/oo2's build and
  linked by every program; `oocc.sh prog816` builds one into its `OUT` when the environment gives no `OSLIB`.
- **The programs:** `OODOS_CC` (CMake) and `CC816` (`oodos2/Makefile`) choose OOFS.BIN, the shell and the C test
  programs together, `oocc` by default; vbcc's are built only when chosen. `oocc.sh prog816`'s `-far` files go in
  `CODE2` (`--code-name`), a second code segment (TWO's far half); `-databank` is ignored, as section 4 says. The
  shell is one code segment under oocc (no `-far`); vbcc's keeps its two. The build target `oo2_oocc` holds only
  OOFS.BIN now: the shell is `oo2_progs`'s, run by every suite.
- **The casts:** VIDT's, SNDT's, DEVT's and MEMT's call of a `BRK` in data go through `unsigned long`. **TWO can't
  take `main`'s address under oocc at all**, through an integer or not, so its banks line compares `near_twice`,
  another function of `two.c`'s code segment.
- **`cmds.c`'s six unused parameters:** `a = a;`, not `(void)a;`, which vbcc warns of ("statement has no effect",
  warning 153), and a warning fails vbcc's build too.
- **The probe:** `tools/os_layout.py`, check.sh's step 9 (`os-layout`), so step 9 now needs `OOCC_REPO` too. It
  compiles one file by `cl65 -t oodos -O -S`, every struct's `sizeof` and each field's `offsetof` as a table of
  `.dword`s, reads them back from the assembly and compares each with os.inc's: 38 structs, 311 sizes and offsets
  (`os_regs`, `os_call`'s result, has no layout in os.inc). A struct or field it doesn't know fails it.
- **The words:** README's lines; the Guide's chapter 4 ("How a C program is built": oocc, `oocc.sh`, `os.lib`, the
  start; "The direct page": 64 bytes, `r0`-`r3` and `r4`-`r7`, no rewriting; "Rules for C": no cast between a data
  and a function pointer, `main`'s address, the library's cost), its README's two rows, and chapter 2's, 6's ("C, by
  oocc": ld65's `o816`) and 8's lines made compiler-neutral.
- **The direct-page guard** (the owner's addition): `test_oo2_fs`'s
  `oofs_bin_is_entered_on_its_own_direct_page_not_the_kernels`. In `test_oo2_fs` because it alone is given
  OOFS.BIN's link labels (`fs_rig.h`), and the guard is on OOFS.BIN's entry, not on a program's call. It types `dir
  SYSTEM:/` at the shell, stops at `_fs_call`'s first instruction (`break_at_long`, no timing), and wants D to be
  the word at the kernel's `ofs_dp` and not `OS_DP`. With `ofs_enter`'s `tcd` taken out (scratch, reverted): "D F900
  at fs_call, ofs_dp 2200", both checks fail; restored, it passes.
- **Where the plan was wrong:**
  1. **TWO's banks:** `test_oo2_run` checked "code/code2 differ, code/data differ, code2/data differ", which held
     only by vbcc's `align=bank`. Under oocc the loader put the data in the code's bank ("code/data SAME"). The
     line is now said and found, not compared (section 4 accepted losing `-databank`; ASM.816 keeps a bank-aligned
     code and data segment). Section 8's ask 5 would give the check back.
  2. **A miscompile** (section 8, ask 6): FSTEST's `fm.path = card ? 0 : own ? w[1] : w[2]` came out with bank 0 for
     `mountown`, so `test_oo2_fs` failed four of its cases on E_BADNAME. Worked round in `fstest.c` (the two
     conditionals apart), with a comment. A scan of every statement with two conditionals in OODOS's C (OOFS.BIN's
     `fs.c`, `cpm.c`, `ld.c` and liboofs at its pin, the shell, `os.c`, the programs) found no other: the rest are
     16-bit values throughout, or have the nested conditional first.
- **The sizes** (reported, not pinned; vbcc `-O0` against oocc `-O`, the same sources; pages: each segment's, and a
  run's with the 4 KB stack and the direct page). About 20 KB more each, nearly all oocc's start and exit pulling in
  `stdio`'s streams and the heap (ask 4):

  | program | vbcc file | oocc file | change | vbcc pages (segments; a run) | oocc pages (segments; a run) |
  |---|---|---|---|---|---|
  | SHELL | 37,660 | 60,210 | +22,550 (1.60x) | 194; 211 | 280; 297 |
  | CTEST | 7,894 | 26,906 | +19,012 (3.41x) | 30; 47 | 104; 121 |
  | FSTEST | 27,531 | 48,167 | +20,636 (1.75x) | 177; 194 | 257; 274 |
  | LAUNCH | 13,527 | 33,494 | +19,967 (2.48x) | 51; 68 | 127; 144 |
  | TWO | 9,327 | 28,508 | +19,181 (3.06x) | 35; 52 | 110; 127 |
  | VIDT | 13,659 | 34,239 | +20,580 (2.51x) | 63; 80 | 143; 160 |
  | SNDT | 22,018 | 44,862 | +22,844 (2.04x) | 97; 114 | 185; 202 |
  | DEVT | 14,293 | 34,916 | +20,623 (2.44x) | 54; 71 | 134; 151 |
  | MEMT | 12,335 | 32,339 | +20,004 (2.62x) | 55; 72 | 133; 150 |
  | LETTER | 6,895 | 26,063 | +19,168 (3.78x) | 28; 45 | 102; 119 |
  | STRESS | 8,878 | 28,059 | +19,181 (3.16x) | 34; 51 | 108; 125 |

  Section 2's 170 and 253 pages were the shell before P4; P4's jobs took vbcc's to 194 segment pages. The oocc
  shell: code 31,079, library 10,713, data 29,628 (8,514 in the file). Its stack: the whole of `test_oo2_shell`
  passes with the shell linked at 256 bytes, oocc's least.
- **The must-fails** (scratch, reverted; none committed):
  - the shell's start: `os_call`'s `r1` at vbcc's offset 2: `proc_args()` gives a wrong pointer, Startup never runs,
    `test_oo2_shell` fails ("Startup ran" not said, no prompt);
  - an exit code: oocc's `crt0` (a scratch copy of the pin's cache) giving `exit()` 0 in place of `main`'s result:
    `test_oo2_run` fails three cases ("run: code 0" for 9, 6 and 7);
  - a block's layout: `struct mem_info`'s `free` and `largest` swapped: the probe names both, `test_oo2_memory`
    fails 19 checks;
  - the shell's stack: linked at 256 bytes with HELP made to recurse 60 deep: "OODOS: program 2 ended by a stack
    overrun (its guard changed)", `test_oo2_shell` fails.
- **The runs:** the whole oo2 suite on oocc's build, 20 of 20; on vbcc's (`-DOODOS_CC=vbcc`: OOFS.BIN, the shell and
  the programs by vbcc), 20 of 20; `make -C docs check`; the gate (`tools/check.sh`, `OODOS_SEED=3209379640`), all
  passed, step 9's probe among them.
- **Build 29.** P5 merged first as build 28 (`6863c21`), so DS3, merged with it, is 29. P5's `COPYT.816` is built by
  oocc with the rest; oocc warned of an unused variable in `copyt.c` (vbcc hadn't), dropped.

## DS2c, as built (`feat/ds2c-oocc-pin`, 2026-12-07) ##

The pin moved on its own branch (the owner's answer 3), on oocc's go-ahead relayed by the owner (2026-12-07).

- **The pin:** `OOCC_PIN` `abff4c2a2da83969ae217483109154490ca05a93`, oocc `main`'s merge of "oodos's ask 6, the
  wrapped constant index, strnlen_s, the struct ?:", checked an ancestor of oocc's `origin/main`; built by `oocc.sh`
  into a fresh `~/.cache/oodos/oocc-abff4c2a…` (about 2 seconds). It brings, besides ask 6's fix: oocc's r0 stages
  (RegTrack, constant subscripts by Y, and step 3, `-O` keeping a loop's values in `r4`-`r7`); `jmp_buf` from 8 bytes
  to 24; a constant index past its array folded modulo 2^16 rather than failing to build; a struct-valued `?:` over 4
  bytes no longer crashing the compiler; `strnlen_s`, in the freestanding library too. **No source change was needed
  for it** beyond the two below.
- **Warnings: none new.** OOFS.BIN's `fs.c`, `cpm.c` and `ld.c` (a warning fails them), liboofs at `OOFS_PIN`
  (`warnings.txt` empty), `os.lib`, the shell and every C test program built clean. The warning oocc's note expected
  for an unused initialised local isn't in this pin: a probe (`int y = 2;` never read) is silent under `3b32b042`,
  `6be65386` and `abff4c2a` alike; only an uninitialised one warns ("defined but never used"), as before.
- **The direct page: `$10`-`$1F` now the C's.** `-O` keeps values in `r4`-`r7` in 18 of OOFS.BIN's C files (`cpm.c`,
  liboofs's `log.c`, `stream.c` and `btree.c` the most). The audit, on `origin/main` `11434a0` (P5, P6a and GW4
  merged since `fb60b5c`), and again after P6b merged (`8750461`: the file lock a sleep lock, the console and serial
  asleep; no new entry into or out of the C, its serial handler on `k_idp` as the others):
  - **The kernel's entries into C:** `ofs_enter` (and its `oe_load`) sets D to `ofs_dp`, a page only the C uses,
    after `phd`, and puts the kernel's back by `pld`; it touches nothing at D meanwhile. No other code in the kernel
    calls OOFS.BIN's entries. A program's start is oocc's `crt0`.
  - **The far entries C calls:** `bkf_*` (blk.s, P5's waits under them), `kf_alloc`, `kf_own`, `kf_free` (fs.s) and
    `ktf_time` (rtc.s) each `phd`, `pea OS_DP`, `pld` before any direct-page access, and `pld` back; OS_CALL's
    `os_entry` uses D (the caller's A) only for `tdc` while it takes the lock (`tsb k_lock`, an absolute address)
    and moves to `OS_DP` before any variable. None writes the C's page.
  - **The thunks:** `head.s`'s `_kb_*`, `_kt_time` and `_kp_*` touch no direct page. **`os.lib`'s `oscall.s`** uses
    `r0` and `r1` (`$00`-`$07`) only.
  - **What runs at a C page uninvited:** the interrupt dispatcher (`sysarea.s`'s `irq_disp`) pushes D and runs each
    handler on its own (`IH_DP`); `nmi_k` reads only long or absolute addresses (`K_BRKP`, `k_lock`, `k_brk_at` in
    the BSS; `k_ms_read`'s `t_flags`, a BSS byte) before it moves; `trap_k`, `fault` and `k_iexit` load `OS_DP`
    first. A switch saves D in the frame and gives it back.
  - **`setjmp`, `longjmp`, `jmp_buf`:** none, in oodos's C, the shell, the programs or liboofs at its pin.
  - **vbcc and oocc objects:** never in one link. OOFS.BIN's map holds `head.o` (ca65) and oocc's objects and
    `native816-free-large.lib`'s only; the programs link `os.lib` (oocc's) by `cl65`; vbcc's builds are only
    `OODOS_CC=vbcc`'s, whole.
  - **No GW-BASIC boundary:** it is assembly only.
- **Ask 6:** FSTEST's mount line is `card ? 0 : own ? w[1] : w[2]` again, DS3's if/else gone. CTEST (`test_oo2_call`)
  takes the shape twice, `zero ? 0 : one ? lp : lq` for a `long` (`0x12345678`) and `zero ? 0 : one ? pa : pb` for
  a pointer, the conditions `volatile`, and says "nested ?:, a long's high word: 4660" and "nested ?:, the pointer
  chosen: 1". **The must-fail**, the same sources under `6be65386` (scratch): CTEST says "a long's high word: 0" and
  "the pointer chosen: 0", `test_oo2_call` fails its C program's case; and `test_oo2_fs` fails two cases (the golden
  images and the read-write script: `mountown ... e=17`, E_BADNAME, the path's bank lost). Under `abff4c2a` both pass.
- **H1 and H2** (oocc's, reported during DS2c; section 8, after ask 6). **The scan:** every C file oocc builds
  (OOFS.BIN's `fs.c`, `cpm.c`, `ld.c` and their headers, liboofs's `lib/` and `include/` at `OOFS_PIN`, the shell,
  `os.c` and `os.h`, and every program in `test/oo2/progs`, P6b's `lines.c` and `echo.c` among them), by a script (scratch) that blanks comments and literals,
  splits statements at `;`, `{` and `}`, and lists (H1) each statement with a `?` before its top-level assignment
  operator or with `++`/`--`, and (H2) each `.` member straight after a `)`; each hit read. 268 statements held a
  conditional before P6b's merge, 269 after; 13 H1 candidates each time, all but one with the conditional on the
  right of the store or in an `if`'s condition (liboofs's `btree.c`; after the merge, `lines.c`'s `l = *p ? *p++ : '?'`
  in its place among them), and **one a store whose index is a conditional**: FSTEST's `aget`,
  `buf[fa.vlen < sizeof buf ? (unsigned)fa.vlen : sizeof buf - 1] = 0`, not H1's exact shape but its address made by
  a conditional, so rewritten with a temporary (a comment names H1). **H2: none** (no member of a call's or a
  parenthesised conditional's value).
- **The figures** (section 5; reported, not asserted; DS2's harness, a figures case and FSTEST's `ms` in a scratch
  copy, the same card and script, two runs after the first). Today's main isn't DS2b's (P5's waits by interrupts
  among the changes since), so both pins are measured on today's sources; DS2b's record is beside them:

  | | DS2b (recorded) | today, oocc `6be65386` | today, oocc `abff4c2a` | `abff4c2a` / `6be65386` |
  |---|---|---|---|---|
  | a 4 KB create | 450 ms | 366-367 ms | 310-311 ms | 0.85 |
  | a lookup (100 `FS_INFO`s) | 53.0 ms each | 53.3 ms each | 48.6 ms each | 0.91 |
  | a 64 KB read | 4,073 ms | 2,356 ms | 2,327-2,328 ms | 0.99 |
  | the whole script, cycles | 118,933,217-118,933,380 | 103,830,969-103,831,864 | 95,712,760-95,713,218 | 0.92 |
  | `OOFS.BIN`'s file | 219,908 bytes | 219,908 | 219,294 | |
  | its pages | 915 | 915 | 912 | |
  | its code (four banks) | | 207,015 bytes | 195,500 | 0.94 |
  | `LIBCODE` | 804 bytes | 804 | 812 (`strcpy` +2, `strlen` +6) | |
  | banks 3-5 free | 471, 90, 83 bytes | 471, 90, 83 | 3,432, 3,647, 4,458 | |
  | the file stack, deepest | 589 bytes of 8,192 | 589 | 677 (`r4`-`r7` saved) | |

  The file is little smaller because bank 6 holds what moved little (the last code, the library and the data);
  the code shrank 11.5 KB. vbcc `-O0`'s create and lookup (oocc's target for step 3) weren't measured on today's
  main: vbcc's build isn't run (DS5 removes it).

  The programs' files, the same sources under each pin (CTEST with the regression, FSTEST with the nested `?:`):

  | program | `6be65386` | `abff4c2a` | change |
  |---|---|---|---|
  | SHELL | 60,210 | 58,828 | -1,382 |
  | CTEST | 27,225 | 26,360 | -865 |
  | FSTEST | 48,153 | 47,086 | -1,067 |
  | LAUNCH | 33,641 | 32,502 | -1,139 |
  | TWO | 28,508 | 27,606 | -902 |
  | VIDT | 34,239 | 33,206 | -1,033 |
  | SNDT | 44,862 | 43,196 | -1,666 |
  | DEVT | 34,916 | 33,915 | -1,001 |
  | MEMT | 32,339 | 31,341 | -998 |
  | LETTER | 26,063 | 25,175 | -888 |
  | STRESS | 28,059 | 27,181 | -878 |
  | COPYT | 31,362 | 30,335 | -1,027 |

- **The runs:** the whole oo2 suite on oocc `abff4c2a`, 22 of 22 (before the build number moved); the gate after P6b's merge
  (`tools/check.sh`, `OODOS_SEED=1959748354`): every step passed (the oo2 suite 23 of 23, GW-BASIC's tests) but
  `docs`, whose one failure was the Programmer's Guide's listing of `ctest.c`'s `main`, moved down 9 lines by the
  regression (chapter 4's marker now `46-59`); `make -C docs check` passes with it.
- **Build 32.** Taken as 31 off main (P6a's 30); P6b merged first as 31 (`8750461`), so DS2c, merged with it, is
  32: `kernel.inc`'s history entry "DS2c, oocc abff4c2a", the User's Guide's `VER` line, `kernel_rig.h`'s title and
  `test_oo2_call`'s and `test_oo2_shell`'s banners.

## DS2d, as built (`feat/ds2d-oocc-pin`, 2026-12-07) ##

The pin moved on its own branch (the owner's answer 3), approved by the owner (2026-12-07).

- **The pin:** `OOCC_PIN` `225b0ca420504d938b4593a0f8f16d813a09bfae`, oocc `main`'s merge of `fix/heapmaxavail`, an
  ancestor of oocc's `origin/main`. It brings the lean start (ask 4), H1's and H2's fixes, the "set but never read"
  warning, stores through a `?:`'s or a comma's result refused, and fixes to a long bit-field, `sizeof (x, arr)`,
  `posix_memalign` and `_heapmaxavail` (OODOS's C uses neither of the last two). **No source change was needed for
  it.**
- **Warnings and refusals: none.** OOFS.BIN, liboofs at `OOFS_PIN` (`warnings.txt` empty), `os.lib`, the shell and
  every C test program built clean. The new warning is in the pin: a probe (a local set twice and never read) gives
  "Variable 'y' is set but never read".
- **What it changed in our code: nothing but the start.** `OOFS.BIN` is byte-identical under the two pins. Each
  program's own code and the wrappers' are the same size; the start (`crt0`) is 3 bytes longer.
- **The lean start, by the link maps:** the shell and all 14 C test programs link `crt0`, `exit`, `_Exit`,
  `_PDCLIB_Exit` and `rt816` from `oodos.lib`, and the shell `memcpy`, `memset` and `memcmp` too. None links `fclose`,
  the streams (`_PDCLIB_stdinit`), the heap, `sys` or the argv parser; nothing of ours needed changing. The library's
  code is 503 bytes (the shell's 667) against 10,224 (10,280), and the data is 6,715 bytes less.
- **argv:** no C program of OODOS's has a `main` that takes parameters; each reads its command line by `proc_args()`,
  which the start leaves alone. A probe with `main(argc, argv)` links the parser (`args.o`, `mainargs.o`), as it
  should; it wasn't run (oocc's `test/oodos` runs one).
- **Workarounds for the old start:** none found. The Programmer's Guide's chapter 4 said what `stdio` costs and that
  `argv` is always split; both corrected, the cost measured (an empty program 726 bytes in memory, one `puts` 12,184,
  one `printf` 24,140).
- **H1 and H2** (section 8): the rule lifted, its wording corrected, and FSTEST's `aget` put back. H1 was looked at
  in the compiler's output: `*(c ? &a : &b) = x` loads neither address under `abff4c2a` and the right one under
  `225b0ca4`. Nothing of ours has either shape, so no test was added; oocc's `questaddr.c` and `rvarray.c` hold them.
- **The direct page,** for what changed since DS2c's audit: **P6c** adds no entry into or out of the C, and no
  `phd`, `pld` or `tcd`. Its new handler (`vd_irq`) and its additions to `snd_irq` and `sd_dirq` run on `k_idp`; its
  sleeps (`dp_zz`, `dm_wait`, `fl_feed`'s `k_yield`) run on the kernel's page, outside the C, and the C it reaches
  (`fl_feed`'s reads) is through `ofs_enter`, unchanged. **oocc's start:** `crt0` and `mainargs.s` touch no direct
  page; `crt0`'s new call (`TM_MS`, the clock's start) is made before any C runs, and OS_CALL keeps D. `rt816` and
  the `mem*` routines are unchanged.
- **The figures** (section 5; reported, not asserted; DS2c's harness, both pins on their own tree, two runs after the
  first):

  | | DS2c (recorded) | today, oocc `abff4c2a` | today, oocc `225b0ca4` |
  |---|---|---|---|
  | a 4 KB create | 310-311 ms | 310-311 ms | 310 ms |
  | a lookup (100 `FS_INFO`s) | 48.6 ms each | 48.6 ms each | 48.6 ms each |
  | a 64 KB read | 2,327-2,328 ms | 2,328 ms | 2,328 ms |
  | the whole script, cycles | 95,712,760-95,713,218 | 95,929,711-95,929,837 | 93,148,863-93,296,782 |
  | `OOFS.BIN`'s file; its pages | 219,294 bytes; 912 | the same | the same, byte for byte |
  | the file stack, deepest | 677 bytes of 8,192 | 677 | 677 |

  The script takes less because each run loads FSTEST, 16 KB smaller; `OOFS.BIN` is the same.

  The programs (pages: each segment's; a run's with the 4 KB stack and the direct page):

  | program | `abff4c2a` file | `225b0ca4` file | change | `abff4c2a` pages (segments; a run) | `225b0ca4` pages |
  |---|---|---|---|---|---|
  | SHELL | 58,828 | 42,610 | -16,218 | 276; 293 | 212; 229 |
  | CTEST | 26,360 | 10,026 | -16,334 | 101; 118 | 37; 54 |
  | FSTEST | 47,088 | 30,752 | -16,336 | 253; 270 | 188; 205 |
  | LAUNCH | 32,502 | 16,168 | -16,334 | 123; 140 | 59; 76 |
  | TWO | 27,606 | 11,272 | -16,334 | 106; 123 | 42; 59 |
  | VIDT | 33,206 | 16,872 | -16,334 | 137; 154 | 73; 90 |
  | SNDT | 43,196 | 26,862 | -16,334 | 179; 196 | 115; 132 |
  | DEVT | 34,258 | 17,924 | -16,334 | 147; 164 | 83; 100 |
  | MEMT | 31,341 | 15,007 | -16,334 | 128; 145 | 64; 81 |
  | LETTER | 25,175 | 8,841 | -16,334 | 98; 115 | 33; 50 |
  | STRESS | 27,667 | 11,333 | -16,334 | 107; 124 | 42; 59 |
  | COPYT | 30,335 | 14,001 | -16,334 | 130; 147 | 66; 83 |
  | LINES | 25,573 | 9,239 | -16,334 | 140; 157 | 76; 93 |
  | ECHO | 24,381 | 8,047 | -16,334 | 95; 112 | 30; 47 |
  | CARDW | 30,115 | 13,781 | -16,334 | 131; 148 | 66; 83 |
- **The run:** the gate (`tools/check.sh`, `OODOS_SEED=2850548540`), all passed: the oo2 suite 24 of 24 on oocc
  `225b0ca4`, and GW-BASIC's tests.
- **Build 34:** `kernel.inc`'s history entry "DS2d, oocc 225b0ca4", the User's Guide's `VER` line, `kernel_rig.h`'s
  title and `test_oo2_call`'s and `test_oo2_shell`'s banners.

## DS5, as built (`chore/ds5-drop-vbcc`, 2026-12-08) ##

OODOS 2.3 shipped on oocc, and the owner said to start. vbcc is gone; everything above that speaks of its build is
history.

- **Removed, 14 files:** `tools/toolchain/vbcc.Dockerfile`; `oodos2/fs/`'s `Makefile.vbcc`, `head-vbcc.s` and
  `oofs.cmd`; `oodos2/lib/`'s `Makefile.vbcc`, `crt816.s`, `prog816.cmd`, `dpcall.py`, `dpfix.s` and
  `oscall-vbcc.s`; `test/s1/vbcc/`; `test/s1/oofs-vbcc.patch`.
- **The choice removed:** `OODOS_CC` (test/oo2), `CC816` (oodos2/Makefile), the `__VBCC__` guards, `-databank` (which
  oocc ignored), vlink's symbols in `fs_rig.h`, vbcc's half of `test/s1/sizes.py`, and `build.sh`'s and `fetch.sh`'s
  vbcc parts. test/oo2's target `oo2_oocc` is folded into `oo2_oofsbin`. `build.sh images`, which made both compilers'
  images, is `build.sh calypsi-image`.
- **Kept:** `test/s1`'s shared sources (oocc's trial reads them) and Calypsi's harness (answer 7); `build.sh cpmtools`
  and its image; `tools/mk816.py` (answer 8), which still reads vlink's symbol file as the Programmer's Guide says.
- **The C is as it was:** only comments and the guards changed, so no build number moved. `BOOT.BIN`, `OOFS.BIN`,
  `SHELL.816` and the card are main's byte for byte, the card built for both with the clock fixed (its files are dated
  as they are written, so no two builds' images match otherwise). `os.lib` isn't byte-reproducible (its objects hold
  their sources' sizes and dates); its code and exports are main's.

## The pin at oocc 1.0.0 (`feat/oocc-1.0`, 2026-12-08; for OODOS 2.4) ##

- **The pin:** `OOCC_PIN` `9cd17a761489639318ea8634a59dcb0d71995a0e`, the tag `oocc-1.0.0`, with the names 1.0 changed
  (oocc's `doc/release/1.0.0.md`) in `oocc.sh`, `oodos2/fs/Makefile` and `head.s`. No source change. Above, the names
  are those of their time.
- **What it changed in our code: nothing.** `OOFS.BIN`, the shell and every C test program are byte-identical under
  `225b0ca4` and 1.0.0, so the build number isn't raised.
- **OOBASIC is given oocc:** `oocc.sh oobasic` runs its Makefile with `OOCC`. The OOBASIC at `OOBASIC_PIN` is still
  cc65's and `mk816.py`'s; oobasic's branch `feat/oocc-ld65` assembles and links by `OOCC`.

## The pin after oocc 1.0.0 (`release/2.5`, 2026-12-10; for OODOS 2.5) ##

- **The pin:** `OOCC_PIN` `a06ad0a2db8228cc2cfb0fad3dab2151f0140835`, oocc `main`'s merge of `fix/oodosrun-hang`, moved
  by a commit of its own on the release branch (so that it can be dropped from the release alone). Since 1.0.0 it
  brings OODOS's `malloc` and `free` in about constant time however big the heap, with `posix_memalign`'s seed-7 heap
  corruption fixed; `fgetc`, `getc` and `fread` reading from the buffer in place; `getcwd`, `chdir`, `stat`, `access`,
  `isatty`, `utime`, `getpid`, `realpath` and `spawnv`/`spawnvp`; code segments `CODE5` to `CODE14`; `sizeof (*p)` in
  `p`'s own initialiser; tools that no longer loop when `PATH` lacks their name; and its test runner's hang fixed.
- **What it changed in our code:** `BOOT.BIN`, `OOFS.BIN`, the shell, `OOBASIC.816` and every C test program are
  byte-identical under 1.0.0 and this pin, so the build number isn't raised for it. The three programs on D-Flat,
  which take `malloc` and `free`, are each 984 bytes longer: `EDIT.APP`'s `COMMAND.816` 304,609 to 305,593 bytes,
  `DFDEMO.816` 270,629 to 271,613, `DFEDIT.816` 281,816 to 282,800. `test_oo2_dflat` (EDIT's suite among them),
  `test_oo2_call`, `test_oo2_run` and `test_oo2_memory` pass, and os.h's layouts under it (`tools/os_layout.py`).
- **Nothing in os.h or os.inc is asked for by it.** oocc's `<oodos.h>` holds `PROC_STDIO`, `SIF_IN`, `SIF_OUT`,
  `SIF_ERR` and `PROC_CONSOLE` "pending" until its own pin of oodos (older than OODOS 2.3) moves; os.h has had them,
  spelled token for token the same, since 2.3.

## The pin for files fully buffered (`chore/oocc-pin-stdio`, 2026-12-11; for OODOS 2.7) ##

- **The pin:** `OOCC_PIN` `6a497e263d7cf4f86f58464f03d097bef2ea54f2`, oocc `main`'s merge of `fix/stdio-full-buffer`
  (the owner, 2026-12-11). OOCLib's streams on files are fully buffered, with a 2 KB buffer from the heap, as C has a
  stream known not to be an interactive device; `stdin`, `stdout` and `stderr` are as they were (line-buffered,
  `stderr` unbuffered). A program writing a file a line at a time made one `FS_WRITE` a line, each costing about the
  same whatever its size: 200 lines took about 40 s on the emulated OO-2, and take about 2 s. `fflush` after a read
  no longer writes what was read ahead back to the file, and an update stream may be read after `fflush`. Each open
  file takes about 1.8 KB more of the heap, and Break or a fault loses what is still in a file's buffer (up to 2 KB),
  where it lost at most a line before.
- **What it changed in our code:** `BASIC.APP`'s and `EDIT.APP`'s `COMMAND.816`, which use C's files, are each 81
  bytes longer (343,156 to 343,237; 328,326 to 328,407, on main at `ec1ecfe`), and Basic 1.0's Save writes a program
  in a few writes, not one a line. `BOOT.BIN`, `OOFS.BIN`, the shell and `OOBASIC.816` are byte-identical.
