# Stage S1: the toolchain trial #

The check on [D2](oodos2.md#d2-the-c-compiler-and-the-c-abi) (vbcc, with Calypsi as the fallback), run 2026-12-04
on branch `feat/s1-toolchain`. It reports; it doesn't change D2. The decision stays the owner's.

**The short version.** vbcc builds liboofs for the 65C816 with no changes to the library's logic, and the trial runs
correctly on the emulated OO-2 **at `-O0` only**. At `-O0` the RAM device's image after mkfs, 120 creates and their
lookups is the host library's byte for byte. Getting there took two things. One is a fix to oofs's own code, where
it assumes a 32-bit `int`. The other is a one-line workaround for a code generator bug that `-O0` also has. vbcc's
optimiser makes wrong code at `-O1` and `-O2`. Calypsi was trialled too. Its licence forbids publishing a comparison
with another product, so its figures went to the owner privately and aren't recorded here.

## What was built and how ##

| | vbcc | Calypsi |
|---|---|---|
| What | the compiler from source, `vbcc V0.9i pre`, snapshot of 2026-01-10 (65816 code generator V0.2); vasm 2.0d and vlink 0.18a from "Release 2" of 2025-10-22 | Calypsi 5.18 for the 65816, released 2026-07-17 |
| Where from | <http://www.ibaug.de/vbcc/vbcc.tar.gz> (Last-Modified 2026-01-11); <http://www.ibaug.de/vbcc/vbcc65816_r2.zip> | <https://github.com/hth313/Calypsi-tool-chains/releases/download/5.18/calypsi-65816-5.18.deb> |
| sha256 | `67e221062b50fb590613487ec2948a00db80552e061bbe348e6eaed5b33f0af8` (source); `e8950454d55327e50f6a5f98dc22ac020ee3d6084a17c92d37e088d3c63a922c` (release) | `5ce2ac1b99e7cdf9a9edd6de10ec7685507706d71b7edd5756ab40486acb8462` |
| How it ran | `tools/toolchain/vbcc.Dockerfile`: the compiler built natively on arm64; vasm and vlink are the release's x86-64 static binaries, run under the host's binfmt emulation | `tools/toolchain/calypsi.Dockerfile`, built and run as `linux/amd64` under emulation (there is no arm64 Linux package) |

Nothing third-party is in the repo. `tools/toolchain/fetch.sh` downloads each file and checks its sum. The images
hold the tools. `tools/toolchain/build.sh` builds the images and streams the trial's sources into a container as a
tar. The container has no network and no bind mounts.

**The trial** (`test/s1/`):

- `smoke.c` covers 32-bit arithmetic, shifts, compares, a switch, function pointers, bank-crossing copies, and an
  assembly routine that calls back into C.
- `trial.c` runs on a 1 MiB RAM device at `$100000`. It does OOFS's own mkfs (4 KB nodes), then a folder, then 120
  creates, then their lookups, then a read-only remount.
- `crt0.s` gives C a direct page at `$3F00` and a stack from `$7FFF` down.
- `run816.cpp` loads the image at `$010000` with `write_physical` on kit oo2/0.5 (ooe-6502 main `f9c5f42e`, test
  API 0.9.0) and starts it with the monitor's `C`. COM1 carries the output. The harness stops at a marker routine
  to time each create and lookup.
- The checks: COM1's lines must match `host_ref.c`'s on the host, and the RAM device must match the host's image
  byte for byte.

## Licences, in our words ##

These summaries are ours. The exact terms are in each tool's own manual or licence file.

- **vbcc** (Volker Barthelmann):
  - The archive may be redistributed only unmodified, and used only non-commercially.
  - The commercial exceptions are for AmigaOS/68k and the MEGA65 only.
  - Anything else needs his written consent. That includes distributing a modified compiler, or one ported to
    run on the OO-2 (D14).
  - Binaries made with it carry no restriction.
- **vasm** (Volker Barthelmann) and **vlink** (Frank Wille): the same terms in substance. Each says what is free,
  and each needs written consent for anything else.
  - **Neither one's source can be downloaded now.** vlink's page says it is sent by e-mail on request. Its author
    stopped offering it publicly because AI companies take source in disregard of its licence. vasm's site refused
    our client.
  - So the trial runs their x86-64 release binaries.
- **vbcc's C library** (`libvc`): mostly public domain. Linking it puts no restriction on the program. The trial
  links only `memcpy`, `memset`, `memcmp`, `memmove`, `strlen` and the integer helpers from it.
- **Calypsi** (Håkan Thörngren): closed source.
  - Personal, non-commercial use only: hobby, education, and software for vintage and retro machines.
  - No modifying, disassembling or redistributing it.
  - **No publishing benchmarks or comparisons with other products.**
  - Its C library is Apache 2.0, from NuttX.

## vbcc: the results ##

**Sizes:**

- Code for liboofs's 22 modules: 123,749 bytes at `-O0`, the correct build. At `-O2`, which isn't correct, it is
  105,429. For scale, F6c measured 79,175 bytes on x86-64 at `-Os`.
- Constants: 11,183 bytes. No initialised or zeroed data.
- The whole trial image is 140,991 bytes.
- `test/s1/sizes.py` gives the figure per module. The largest at `-O0`:

| module | btree | catalog | node | walk | stream | own | log | hdr | attr | check | file | mkfs |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| bytes of code | 11,339 | 12,081 | 11,460 | 11,354 | 10,381 | 9,240 | 9,006 | 7,656 | 7,131 | 6,989 | 5,800 | 5,576 |

**On the emulator at `-O0`** (10.227 MHz):

| | cycles | time |
|---|---|---|
| mkfs (1 MiB, 4 KB nodes) | 2,987,480 | 292 ms |
| a create, a 4 KB node insert and its log transaction (median of 120) | 5,431,967 | 531 ms |
| the same, min and max | 3,182,530 to 8,287,657 | |
| a lookup (median of 120) | 184,967 | 18 ms |

- The stack reached 581 bytes deep, interrupt frames included.
- The direct page used 30 bytes, up to offset `$4F` (the pseudo-registers take 80 bytes).
- **The image is byte-identical to the host's.**

**Warnings:** one, catalog.c line 246, `(void)len;` "statement has no effect". It is harmless.

**What the compiler forced** (both are patches in `test/s1/`, applied to a copy, not to oofs):

1. **`oofs-int16.patch` fixes oofs's own code, and is needed for any 65C816 compiler.**
   - `oofs_nd_insert` and `oofs_nd_move` (node.c) count down with `for (j = n; j >= i; j--)`. There `j` is an
     `int` and `i` a `uint16_t`.
   - With a 16-bit `int`, `uint16_t` is `unsigned int`. So the compare is unsigned, `j >= 0` is always true, and
     inserting at slot 0 never ends.
   - Comparing against `(int)i` fixes it. This is a portability bug for oofs to fix itself: the owner's call. A
     host build with a 16-bit-int check would have caught it.
2. **`oofs-vbcc.patch` works around a vbcc bug.**
   - CRC-32C's `crcc_table[(crc ^ *p++) & 0xFF]` (bytes.c) masks a 32-bit value with `0xFF`.
   - vbcc clears the low word instead of the high one: `lda #$FF00 / trb r2 / stz r2`. The index is then always 0,
     and every intent-log CRC came out `FFFFFFFF`.
   - Writing the index as `(uint8_t)(crc ^ *p++)` avoids it.
3. **A second `-O0` code generator bug, found at S7** ([s7-loader.md](s7-loader.md), P13).
   - `return far_ptrs[i];`, a 24-bit pointer read from a table by index and returned in A/X, compiles to
     `lda >2+tbl,x / ldx r31 / lda >0+tbl,x`. The high word (the bank) is loaded into A, then X is reloaded with
     the index and A with the low word, so the bank is lost: X, the result's high word, holds
     the scaled index.
   - Reading the element into a local first (`const char *p = far_ptrs[i]; return p;`) compiles right
     (`test/oo2/progs/two_far.c` does that, and says why).

**The optimiser is wrong at `-O1` and `-O2`,** in the snapshot built from source and in Release 2's binary alike:

- `~x` on a 32-bit value returned in A/X keeps only the high word. In the KOMPLEMENT case the low half goes to A
  and the high half then overwrites it.
- Negating a 32-bit value negates the low word only.
- It needs optimisation bits 1, 2 and 16 together; `-O=1` alone is correct on those cases.
- The results: at `-O2` mkfs returns `EINVAL` and nothing after it works. At `-O=1` mkfs and the creates run, but
  B-tree splits go wrong and the lookups fail.

**`long long`:** the library has 64-bit helpers, and the compiler calls them for arithmetic. Converting `long long`
to `int`, or to a pointer, stops the compiler with an internal error at machine.c line 3294.

## The ABI in practice (vbcc) ##

- **Calls:** large code, so `JSL`/`RTL`.
  - The first argument is in A, or A (low word) and X (high word) for 32 bits.
  - The rest are on the stack: at `4,s` and `6,s` on entry, as the JSL leaves them.
  - The result is in A, or A and X.
  - r16-r27 are kept across a call; the other pseudo-registers are scratch.
- **Data:** large model.
  - A pointer is 32 bits wide, with 24 used.
  - Pointer arithmetic is 16-bit, so an object must not cross a bank. That is D2's rule already.
  - `-near-threshold=0` keeps vbcc from using the data bank for "near" data.
- **Direct page:** 80 bytes of pseudo-registers (r0-r31, btmp0-3), set once in crt0.
  - **A call through a function pointer goes through a library helper's `JMP [r0]`.** That is an absolute indirect
    in bank 0, not a direct-page one.
  - So the pseudo-registers must be linked at the address they really have, and D must equal that address.
  - For OODOS this means code that runs with different direct pages (the kernel, its interrupt handlers, a
    program) can't share one copy of anything that calls through a pointer. OOFS calls through pointers for the
    block device and the clock.
  - The fix is a different helper. One that reads r0 through D and builds an `RTL`-style jump on the stack needs
    no fixed address. It is a small change to `libvc` and our own code. Otherwise, each context links its own copy
    at its own direct page.
- **Assembly:** written in vasm (oldstyle syntax, `-816`), linked by vlink with the C objects. `s1_asm_sum`, called
  from C, calls back into C and returns. It is correct on the emulator.
- **D3's relocatable format:**
  - vlink's `o65-816` output takes the trial's code relocations: every 24-bit operand.
  - It refuses four relocations: 24-bit addresses stored in 32-bit words, the pointers in initialised data.
  - So a loader built on o65 needs that one case added, or pointers in data built at run time.

## D14: vbcc compiling itself for the 65C816 ##

The check was kept short.

- The compiler's sources were compiled with `vc +s816`, using a `dt.h` whose host types were each moved up one
  size (the 65C816's `int` is 16 bits).
- **First stop:** supp.h refuses a host whose `int` can't hold the type flags (`#error "need host with larger int
  size"`).
  - vbcc keeps a type's qualifiers as bits of an `int` above bit 15.
  - Widening that type, `typfl`, to `long` is one line plus its check. Whether the rest of the code then copes
    (flags passed through `int` parameters) wasn't followed.
- **With that changed,** 11 of the 26 objects compile: main, vars, statements, alias and the preprocessor's seven.
  Their code is 132 KB, constants 33 KB and data 38 KB.
- The other 15 (the parser, the optimiser and the 65816 back end itself) stop at **internal error 0, machine.c
  line 3294.**
  - This is the back end's conversion code. It has no case for converting a 64-bit integer to a pointer or to a
    smaller type.
  - vbcc's constant arithmetic runs in its widest type (`zmax`), which is `long long` on such a host. So
    **constant arithmetic does need 64-bit integers that the back end lacks.**
  - cse.c and cp.c also hit a second gap at line 1250, taking the bank byte of a static's address in one case.
- **A fix:** add the 64-bit conversions to the back end's CONVERT, plus the line-1250 case, then rerun.
- **Size:** the 11 objects that compiled come to 132 KB of code, and they leave out the parser, the optimiser and
  the back end, the largest parts. The whole compiler would be several hundred KB, across many banks: an estimate,
  not a measurement.
- **The bigger obstacle is the licence.** A port can't be distributed without the author's written consent. vasm's
  and vlink's sources must be asked for, as must the right to distribute them.

## The verdict ##

- **vbcc works for OODOS 2.x's C today only at `-O0`,** with oofs's 16-bit `int` fix and one source workaround.
  - Its code is 56% larger than x86-64's: 124 KB against 79 KB.
  - A 4 KB node insert takes about half a second at 10 MHz.
  - It has a code generator bug at every level we tried, and an optimiser that can't be trusted.
- **vbcc is still the compiler to recommend, provided the owner accepts three conditions:**
  1. Builds use `-O0`.
  2. The bugs found here are sent to the author.
  3. The trial runs on every compiler update. It is the guard, since a byte-for-byte image catches a
     miscompilation.
- Its advantages hold: the source is distributed, it builds on arm64, and its direct page is fixed. Its o65 output
  is close to D3's needs.
- **Calypsi as the fallback:** its findings are in the owner's private report, under its licence. Its licence
  forbids publishing benchmarks, so it can't be the compiler of a project whose figures are published.

## Open points ##

1. **For the owner:** confirm or change D2 on this evidence (vbcc at `-O0`, with the conditions above).
2. **For oofs:** the 16-bit `int` loops in node.c, and a 16-bit-int build on the host to catch the next one. This is
   oofs's change to make; S1 kept it out.
3. **For vbcc's author** (needs the owner's go-ahead to write):
   - the `& 0xFF` bug at `-O0`;
   - the 32-bit `~` and negation bugs;
   - the returned far-pointer element's lost bank at `-O0` (S7);
   - the 64-bit conversion internal error;
   - the source and terms for vasm and vlink (D14).
4. **The pointer-call helper's `JMP [abs]`:** decide between one copy of the code per direct page and a helper that
   reads through D.
5. **o65 relocations of pointers stored in data (D3).** Answered at S7: vlink's `o65-816` refuses them ("Unsupported relocation type
   R_ABS"), and `.816` is made by linking and comparing instead ([s7-loader.md](s7-loader.md), P1).
6. **Speed:** a create costs about 0.5 s, mostly in copies and CRCs over 4 KB nodes through 32-bit pointers at
   `-O0`. The first candidates for assembly (D9) are memcpy, memset and CRC-32C.
7. **The harness folds into S0's rig** (`feat/s0-rig`) when that lands.
