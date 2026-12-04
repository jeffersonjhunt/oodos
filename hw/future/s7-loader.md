# Stage S7: the loader and .816 #

What stage S7 of [OODOS 2.x](oodos2.md#the-staged-plan) built, on branch `feat/s7-loader` (2026-12-04; the owner
said to start it that day). It builds on S6's file group and `OOFS.BIN` ([s6-oofs.md](s6-oofs.md)), S4's system call
and program start ([s4-oscall.md](s4-oscall.md)) and S3's allocator ([s3-irq-mem.md](s3-irq-mem.md)), and follows D3
(the format and the loader), D6 (paths, bundles), D8 (single-tasking) and D9 (the loader in C). Each choice D1-D14
didn't settle is marked **PROPOSED**, with a recommendation; they are gathered at the end. Merged with the real-time
clock's branch ([s-rtc.md](s-rtc.md), build 6), S7 is `OS_BUILD` 7, and the book's entries say "Since OODOS 2.0-dev
build 7".

**The short version.**

- **`.816`, version 1** ([the Programmer's Guide, chapter 6](../../docs/oodos2-programmers-guide/06-the-816-format.md)):
  a 32-byte header (magic `O816`, a version that only grows, the entry, the data bank's segment, the stack and
  direct page wanted), up to 16 segments (code, constants, data, BSS; each within one bank, on a page or a bank's
  start), and byte-level relocations of three kinds: an address's high byte, a bank byte, a 24-bit address.
- **`tools/mk816.py`** makes one from any linker's output by linking more than once at chosen bases and comparing
  the bytes (PROPOSED P1). ld65 and vlink both feed it as they are; its own tests are `tools/test_mk816.py`, a
  `check.sh` step.
- **The loader** is C in `OOFS.BIN` (`oodos2/fs/ld.c`, the image's fourth entry), beside the file group whose
  volumes it reads; the kernel's side (`kernel/run.s`) takes the process record, the bank 0 pieces and the start.
- **Group `$04`, processes:** `PROC_RUN` (`$0400`, run a program by path with a command line and wait for its exit
  code and how it ended), `PROC_ARGS`, `PROC_SELF`, `PROC_CWD`. A child nests: its parent waits in the call (P2).
- **^R** runs S4's `OO2P` image at `$020000` if one is there (the tests'), else `/START.816` on the first mounted
  volume (P5).
- **Error 22, `E_BADPROG`**, for a file the loader refuses (21 is the clock's `E_NOTIME`, merged first).
- **A vbcc bug found and worked around:** at `-O0`, `return a[i];` of a far pointer loses its bank (P13).

## What was built ##

| Where | What |
|---|---|
| `tools/mk816.py` | the format tool: `--seg`, `--link`, `--file`, `--syms`, `--entry`, `--dbr`, `--stack`, `--dp`; `--dump`; `read816`, the loader's checks in Python |
| `tools/test_mk816.py` | its tests: real ld65 links (each relocation kind found, its stored value, the refusals) and a stand-in linker for what no assembler emits |
| `oodos2/fs/ld.c` | the loader: `LD_LOAD` (open, check, memory, read, zero, relocate) and `LD_CWD` (`PROC_CWD`'s path) |
| `oodos2/fs/fs.c` | the loader's file access: `fs_lopen` (a path, or a bundle's `COMMAND.816`), `fs_lread`, `fs_firstvol`, `fs_cwd` |
| `oodos2/fs/head.s`, `fs.h` | `OOFS.BIN`'s header version 3 (80 bytes): the entry `ld_call` at +28, the import `kf_own` at +68, beside the clock's `kt_time` at +64 |
| `oodos2/kernel/run.s` | group `$04`'s handlers; `run_load` (a record, the C, the bank 0 pieces); `run_start` (^R's `START.816`) |
| `oodos2/kernel/oscall.s` | `prog_go` and `prog_end` for any record, nesting; `PR_WHY`; group `$04` in the table and `OS_VERSION` |
| `oodos2/kernel/fs.s` | the shim's fourth entry (`oe_load`) and the import `kf_own` (pages for an owner, the allocator's flags) |
| `oodos2/kernel/kernel.inc` | `PR_ARGS`, `PR_WHY`, `PR_DBR` (`PR_SIZE` 52), `PS_LOADING`, `K_PROCS` 8, `LDA_` (the loader's argument) |
| `oodos2/include/os.inc`, `os.h`, `oodos2/lib/os.c` | group `$04`'s numbers, blocks, `PW_`, `E_BADPROG`, `OS_GROUPS` 5; the four wrappers |
| `oodos2/lib/crt816.s`, `prog816.cmd`, `Makefile` | a `.816` in C: the start, vlink's script, `make 816` |
| `tools/toolchain/build.sh` | `prog816`: a `.816` in C, by vbcc in its image, `mk816.py` streamed in |
| `test/oo2/test_oo2_run.cpp`, `progs/` | S7's test: `asm816.s` and `prog816.cfg`, `two.c` and `two_far.c`, `launch.c`, `mkapps.py` |

## The format and the tool ##

The format is the book's chapter 6, which is its reference; D3 chose "ours" and its shape (segments on a page and
within a bank, so relocations are bytes). What S7 added to D3's sketch: the data bank's segment in the header; the
alignment (a page or a bank's start) as a segment's field; a long relocation that carries into its bank byte, so a
`start - 1` (a `PEA` for an `RTL`) is a field like any other; and **every reserved field refused if not 0**, so a
later version can give it a meaning and an older loader refuses rather than misreads (the version rule of D1's
"interfaces only grow", applied to the file).

**How relocations are found (PROPOSED P1).** `mk816.py` links the program once at reference bases (segment *i* at
bank `$10 + 2i`), then once with each segment a page higher and once a bank higher, and compares. A byte that moves by
+1 with a page is a high byte, with a bank a bank byte; a high byte then a bank byte whose 24-bit value moved by
exactly `$100` and `$10000` is a long address. Everything else that moves is refused by name and offset: a byte moving
with two segments (`>(a - b)` across them), by any other amount (`>(a * 2)`), or a link whose sizes change with the
base (a linker relaxing by address). The stored value is the reference's less the target's reference base. The
links are `2n + 1` for `n` segments: for a small program, a second or two.

The alternative was a format a linker writes. vlink's `o65-816` was D3's candidate; at S7 it refuses vbcc's
24-bit pointers in initialised data outright ("Unsupported relocation type R_ABS (size=32, mask=ffffff)") for a
function pointer in data, which every C program with a table of pointers has. ld65 writes its own `o65` too, a
different subset. Reading either would tie `.816` to that linker's object model. Diffing needs from a linker only a
base on its command line and a file per segment, which ld65 (`file = "%O.name"`) and vlink (`-multifile`) already
give, and oocc (cc65's ld65) will. **Recommendation: keep it.** Its limit is honest: what a relocation can't express is
refused at build time, never loaded wrong.

**The segments a C program gets.** vlink's script puts `-far` files' code in a second code segment on a bank of its
own, all other code in the first, constants, initialised data (on a bank's start with `-databank`) and BSS each in
their own. An empty segment is left out of the file (P15). The direct page's pseudo-registers are linked at 0 and in
no file, as S4's are.

## The loader ##

**Where it runs (PROPOSED P6).** In `OOFS.BIN`, in C, as D9 says OODOS's C is: the loader reads its file through
the file group's own volumes (`fs_lopen`, `fs_lread`), so it needs no handle and no path of the caller's beyond the
walk, and it is the same code a module loader will be. The kernel calls it through S6's shim, a fourth entry with
its argument block `ld_args` (`LDA_`: the op, the owner, the path, the caller's and the child's records, and the
entry, stack, direct page and data bank filled back); the C asks the kernel for each segment's pages through a new
import, `kf_own` (an owner, a page count and the allocator's `MF_NOCROSS` and `MF_BANK`). Both made `OOFS.BIN`'s header
version 3, 80 bytes: the clock's branch had made version 2 (68 bytes, its import `kt_time` at +64) as S7's branch made
its own version 2 (the entry and `kf_own`); merged, `kt_time` stays at +64 and `kf_own` is at +68, +72 on reserved.
The kernel loads version 3 only: the image is built with it.

**What it does.** Opens the path (a bundle's `COMMAND.816`, P9); reads the header and the segment table and checks
them all **before taking any memory**; gives each segment its pages for the child's ID; reads each segment's bytes in
pieces of 32 KB or less and zeroes the rest; reads the relocations 64 at a time, checking each (segment, target, kind,
the field within the file bytes) before patching; fills the entry, the data bank, the stack and direct page sizes;
copies the caller's current volume and folder into the child's record (P8). It never frees: a refusal or a failure
part way returns its code, and the kernel frees everything the ID holds.

**The kernel's side** (`run.s`). `run_load` takes a free process record (P3), names it from the path's last name,
calls the C, then takes from bank 0's pool the child's direct page, its stack and a page for its command line (P4),
all owned by its ID, and fills the record. On any failure it frees by the owner and frees the record. `prog_go` (in
`oscall.s`, S4's start made general) starts any record: it pushes the running program's state (`k_ksp`, `k_prog`,
`k_cur`) on the kernel's stack, so `prog_end`, whichever way the program ends, pops it back and returns to whoever
started it: the idle loop, or the parent's `PROC_RUN`. `prog_end` keeps S6's order: the program's files closed
(`ofs_end`) first, then everything its ID holds freed, then the cache flushed.

**The start.** As S4's, plus X/Y the command line and the data bank the data segment's: an `RTL` to the entry, from a
stack whose top holds `prog_ret`'s address. The entry is pushed as `entry - 1`; the 65C816's `RTL` adds 1 to the
16-bit PC without carrying into the bank, so an entry at a segment's offset 0 is right.

## Group $04 ##

| Number | Name | What |
|---|---|---|
| `$0400` | `PROC_RUN` | A/Y a block (`PRB_`: length 12, flags 0, the path, the command line or 0): the program run; carry clear when it has ended, A its exit code and X how (`PW_EXIT` 0, `PW_BREAK` 1, `PW_FAULT` 2); or the error, nothing held |
| `$0401` | `PROC_ARGS` | A/X the running program's command line (as it started with in X/Y) |
| `$0402` | `PROC_SELF` | A its process ID, X its parent's |
| `$0403` | `PROC_CWD` | A/Y a block (`CWB_`: length 8, the buffer's room, the buffer): the current volume and folder as `NAME:/a/b`; A its length |

Interface version 1 (`OS_IFACE_PROC`); 0 without `OOFS.BIN`, when `PROC_RUN` and `PROC_CWD` are `E_NOFUNC`
(`PROC_ARGS` and `PROC_SELF` work either way). `OS_GROUPS` is 5. The current volume itself is still set by S6's
`FS_CHDIR`; `PROC_CWD` reads it as a path, which S6 had no call for and a shell's prompt needs.

## ^R ##

**PROPOSED P5: keep S4's image first, then `START.816`.** S4's tests (and S5's and S6's) write an `OO2P` image at
`$020000` and press ^R; that stays, unchanged, so no earlier stage's test changes. With no `OO2P` header there, ^R
runs `/START.816` on the first mounted volume (`LDF_FIRSTVOL`: the kernel's own record has no current volume, so the
loader gives the program the first one's root), with no command line, and says its end as S4 did. A volume is
mounted by a program and stays mounted; S8's shell will mount the boot volume itself. **Recommendation:** keep it to
S8, then retire S4's `OO2P` path with S4's header when the shell replaces the idle loop (the tests by then run
`.816`s); retiring ^R altogether now would leave no way to start a program from a clean boot until S8.

## The tests ##

`test/oo2/test_oo2_run.cpp`, on kit oo2/0.8, booting `card4.img`: `BOOT.BIN`, `OOFS.BIN` and `APPS.IMG`, an OOFS
volume `progs/mkapps.py` makes with `mkfs.oofs` and oofs's own `oofs` command (`oofs cp`, `mkdir`, `flags +bundle`,
`settype X816`), both built here from oofs at S6's pin. On it: `ASM.816` (`progs/asm816.s`, ca65 and ld65 by
`prog816.cfg`), `TWO.816` (`progs/two.c` and `two_far.c`, vbcc and vlink), each made by `mk816.py`; a bundle; a plain
folder; and five bad files, each first checked by `mk816.read816` to be refused for the reason meant. `LAUNCH.BIN`
(`progs/launch.c`, an S4 program) runs them by a script, as a shell will.

| Case | What it holds |
|---|---|
| an assembly and a C program from a path | two code segments each, data on a bank of its own reached by the data bank, by long addresses and through pointers in initialised data (to constants, and to functions in both code segments), the counter in data, the BSS zero, the command line, the IDs, the current folder, the banks all different, the exit code |
| a program runs another | the child's exit code and how it ended; four deep, each ID and parent right; a relative path from the inherited folder; a bundle's `COMMAND.816` |
| bad files | bad magic, version 2, a segment over 65,536 bytes, a relocation past its segment's bytes, a file cut short: `E_BADPROG`; no file, a plain folder, a command line of 256: their codes; one of 255 runs |
| a fault or Break in a child | `BRK`: code 8 and `PW_FAULT`, Break: code 7 and `PW_BREAK`; the parent goes on; the kernel says nothing for a child |
| ^R | with nothing mounted, why not; then `START.816` runs as program 2 and its end is said |

Every case checks that **no program's ID (2 to 8) holds a page** of the allocator or the pool at the end, and that
^T's memory line is what it was before. S4's programs are `test_oo2_call`'s, which keeps passing with three
expected changes: `PR_SIZE` 52, `OS_VERSION`'s fifth group, and ^R's message with no `OO2P` image on a card without
`OOFS.BIN`. Nothing incidental is pinned: no sizes, addresses or cycles.

## What D1-D14 didn't settle (PROPOSED) ##

- **P1. Relocations by linking and comparing**, not o65 or another linker format: above. **Keep.**
- **P2. A child nests; the parent waits in `PROC_RUN`.** D8 is single-tasking, which allows either a nested child
  (the parent's memory kept while the child runs, its call returning the exit code) or exec (the caller replaced).
  Nesting is what a shell needs to run a command and come back, and costs only the parent's memory meanwhile; exec
  can be added later as its own call. **Recommendation: nest.**
- **P3. Seven programs at once, an ID by its record.** `K_PROCS` 8 records (OODOS's, then seven); a program's ID is
  its record's place plus 1, so 2 is the first program as in S4. `E_FULL` past seven. **Recommendation:** enough for
  2.0 (a shell, a program, its helper); raise `K_PROCS` if S8 finds otherwise.
- **P4. The command line:** at most 255 characters, copied into a page of bank 0's pool the child owns, passed in
  X/Y at the start and by `PROC_ARGS`. No parsing into words: the shell's convention, not the kernel's.
  **Recommendation: keep**; a C runtime's `argv` (S8b or oocc's) splits it.
- **P5. ^R: S4's image first, then `/START.816` on the first mounted volume:** above. **Keep until S8.**
- **P6. The loader in `OOFS.BIN`'s C**, through the file group's internals, the kernel doing records and bank 0:
  above. **Keep**; a module loader shares it.
- **P7. The file's type isn't checked:** `X816` is set on the tests' files and is what a Finder will look for, but
  the header is what the loader trusts, so a file copied without its type still runs. **Recommendation: keep.**
- **P8. A child starts in its parent's current volume and folder** (D6's "current folder" per program), copied at
  load; its `FS_CHDIR` doesn't change its parent's. **Keep.**
- **P9. A bundle runs by its folder's path:** a folder flagged `BUNDLE` runs its `COMMAND.816`; any other folder is
  `E_ISDIR`. Its `INFO` manifest isn't read yet. **Keep**; the manifest is S8's or the Finder's.
- **P10. One error, `E_BADPROG` (22),** for every refusal of the file's contents; what was wrong is for `mk816.py
  --dump` on a host. **Recommendation: keep**; a finer code can be added later without changing a caller.
- **P11. Every reserved field and flag refused if not 0, and every segment entry checked before memory is taken.**
  **Keep.**
- **P12. Only a program the idle loop started has its end said by the kernel;** a child's is its parent's to say.
  **Keep.**
- **P13. vbcc's `-O0` code for `return far_ptrs[i];`** loads the pointer's high word into A, then reloads X for the
  low word, and the bank is lost (`two_far.c` notes it, and goes through a local, which compiles right). It isn't
  the loader's; it is a vbcc 65816 code generator fault like S1's, for the owner to report or to record in
  [s1-toolchain.md](s1-toolchain.md). **Recorded there** with S1's, and in its list for vbcc's author.
- **P14. Bank alignment is the build's choice** (`align=bank` per segment, `-far`, `-databank`), not automatic: a
  segment never crosses a bank whatever its alignment, so a bank's start is only for code that wants a bank to
  itself, and costs a bank start each. **Keep.**
- **P15. An empty segment is left out of the file** (a program with no constants, no far code): nothing can point
  into it. **Keep.**

## oocc ##

oocc (`dd64869d9`, its stage C0) is cc65 forked, with its 65816 back end still to come: it compiles no 65816 C yet,
so S7's C tests use vbcc. Its output will go through ca65 and ld65, so it feeds `mk816.py` exactly as `asm816.s`
does. **The recipe,** once it compiles for the 65816:

1. Compile each file to assembly and assemble with ca65 `--cpu 65816 -g`.
2. A start in ca65: keep X/Y (the command line), set cc65's C stack pointer (`sp`, in the `ZEROPAGE`, which is the
   program's direct page) to the top of a stack area in the BSS, call `main`, and return its value in A by `RTL`.
3. Link with an ld65 config like `test/oo2/progs/prog816.cfg`: a memory area per segment at `B_name`, written to
   `"%O.name"`, the BSS after DATA (`define = yes`), `ZEROPAGE` at 0 in no file; a second code segment for far code
   if the back end emits one.
4. `python3 -I tools/mk816.py -o PROG.816 --seg code=code ... --link 'ld65 -C cfg -D B_code={code} ... -o {dir}/p
   -Ln {dir}/p.lbl' --file '{dir}/p.{seg}' --syms '{dir}/p.lbl' --entry start --dbr data`.

What the back end must keep to for this to work: every cross-segment reference an address's high byte, a bank byte
or a 24-bit address (no `>(a - b)` across segments, which `mk816.py` refuses by name), and code that doesn't change
size with its address.

## Open points ##

- **Fragmentation.** Each `.816` with bank-aligned segments takes a bank start per such segment; a long session of
  nested programs is S3's allocator's open point, unchanged.
- **Modules** (D3: previews, translators, drivers) are the same format with an entry table at the start; the loader
  loads them already, but no call does yet.
- **Exec**, a call that replaces the caller, isn't built (P2).
- **`START.816` on the first mounted volume** is a stand-in until S8's boot volume.

## What S8 needs to know ##

- Run a command with `PROC_RUN`: the path (relative to the shell's current folder, or `VOL:/…`), the rest of the
  line as the command line (255 characters at most), and report the exit code and `PW_` yourself: the kernel says
  nothing for a child. A bundle runs by its folder's path.
- The shell is a `.816` like any program; to start it at boot, the kernel runs `/START.816` on the first mounted
  volume today. S8 decides the boot volume (D6's `SYSTEM:`) and who mounts it, then changes `run_start` to run the
  shell from there, and retires S4's `OO2P` path and the idle loop's ^R (P5).
- `PROC_CWD` gives the prompt's path; `FS_CHDIR` changes it; children inherit it.
- Seven programs at once (`E_FULL` past them): the shell, and six deep beneath it.
- Break and `BRK` end only the running program; the shell goes on with the code and `PW_BREAK` or `PW_FAULT`.
- `mk816.py --dump` explains a refused `.816` on a host; the loader says only `E_BADPROG`.
