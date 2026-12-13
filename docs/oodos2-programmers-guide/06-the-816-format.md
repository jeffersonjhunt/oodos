# 6. The .816 format

A **`.816` file** is a native program on an OOFS volume: what [`$0400 PROC_RUN`](03-function-reference.md#os-0400)
runs by its path, as the shell does for a name typed at its prompt ([chapter 2](02-programs.md)). It holds the
program's **segments**, each a run of bytes that goes within one bank wherever OODOS puts it, and the
**relocations** that patch the addresses in them once OODOS has chosen. So a program's code, constants and data can
each have a bank, its code more than one, and none of it assumes where it was linked. The design record is
[hw/future/s7-loader.md](https://github.com/jeffersonjhunt/oodos/blob/0b51372bc01807cc7f36d6b724ff12d26a3c1387/hw/future/s7-loader.md).

`.816` isn't tied to a compiler or a linker: any linker may write one. oocc's ld65 does, for C and for assembly
alike: [how a .816 is made](#how-a-816-is-made) says how. Everything is little-endian. Nothing in the file is
padding: a reserved field is 0, and a loader refuses one that isn't.

## The header

32 bytes at the file's start:

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 4 | magic | `O816` |
| 4 | 2 | header length | 32 or more: the segment table starts here |
| 6 | 2 | format version | 1. A later format raises it; a loader refuses a version it doesn't know, and a file never needs more than the version it says |
| 8 | 2 | flags | none in version 1: 0 |
| 10 | 1 | CPU | 1, the 65C816 in native mode |
| 11 | 1 | segments | 1 to 16 |
| 12 | 1 | entry segment | the segment the program starts in: a code segment |
| 13 | 1 | data bank segment | the segment whose bank is the data bank at the start |
| 14 | 2 | entry offset | where in its segment the program starts: within the segment's bytes in the file |
| 16 | 2 | stack | the stack's bytes, 0 for the default 4096; at most 16384 |
| 18 | 2 | direct page | the direct page's bytes, 0 for the default 256; at most 256 |
| 20 | 4 | relocations | how many |
| 24 | 4 | relocation offset | where they start in the file (anything when there are none) |
| 28 | 4 | | reserved, 0 |

**The version only grows** (as OODOS's interfaces do): a later version may give a reserved field or a flag a
meaning, add a segment kind or a relocation kind, or lengthen the header (its length says by how much), and raises
the version number for it. A loader reads every version up to its own and refuses a later one with `E_BADPROG`. So
a program made for version 1 runs on every OODOS that reads `.816`.

## Segments

From the header's length on, one 16-byte entry a segment, in the order the relocations number them from 0:

| Offset | Size | What |
|---|---|---|
| 0 | 1 | kind: 1 code, 2 constants (rodata), 3 data, 4 BSS |
| 1 | 1 | flags: bit 0 **one bank**, which version 1 requires (a segment never crosses a bank); 1-7 reserved, 0 |
| 2 | 1 | alignment, as a power of 2: 8, a page (the least), or 16, a bank's start |
| 3 | 1 | reserved, 0 |
| 4 | 4 | its bytes in memory: 1 to 65,536 |
| 8 | 4 | its bytes in the file, the first of those: at most the bytes in memory (0 for a BSS segment) |
| 12 | 4 | where they are in the file |

OODOS gives each segment its bytes in memory as whole pages, within one bank, at a page's start or a bank's as its
alignment asks; reads its bytes from the file, and **zeroes the rest**: a data segment's BSS can follow it in the
same segment, or have a segment of its own. The kind says what a segment holds; version 1's loader treats them
alike but for the entry, which must be in a code segment.

Each segment is a separate piece of memory, so **code in one segment reaches another's only with long
addresses**: `JSL` and `JML` between code segments, a 24-bit pointer or the data bank to reach data in another bank.
A segment's own code may use 16-bit addresses within it (`JSR`, `JMP`, a branch), as within any bank.

## Relocations

4 bytes each, from the relocation offset:

| Offset | Size | What |
|---|---|---|
| 0 | 2 | the offset of the field to patch, in its segment |
| 2 | 1 | the segment it is in |
| 3 | 1 | bits 7-6 the kind (below); bits 5-0 the target segment, the one whose address it holds |

| Kind | The field | OODOS adds |
|---|---|---|
| 1, high | one byte: an address's high byte (an `LDA abs` or a `PEA`'s, a 16-bit pointer's) | the target's page in its bank: its address's bits 8-15 |
| 2, bank | one byte: an address's bank (an `LDY #^x`, a `.bankbyte`) | the target's bank |
| 3, long | three bytes: a 24-bit address (a `JSL`'s, a `.faraddr`, a C pointer's first three) | the target's address, the carry going up into the bank |

The field holds **the address less its target segment's base**, an offset in the target as if it were at 0; OODOS
adds the base it chose. A high byte's sum keeps 8 bits (the page wraps in its bank: a 16-bit `start - 1` holds
`$FFFF`), and a long's carries into its bank byte (a 24-bit `start - 1` holds `$FFFFFF`). **A low byte never needs
one**: every segment starts on a page, so an address's low byte is the same wherever it goes. Every field is within
its segment's bytes in the file; a segment and a target name a segment in the table, and no kind is 0.

## How a program starts

[`PROC_RUN`](03-function-reference.md#os-0400) opens the file by its path, which may name a **bundle**, a
folder flagged as one, to run its `COMMAND.816`. The file's type isn't read: what OODOS checks is the header.
Then, **before taking any memory**, it checks the header and every segment entry as above, and refuses a file that
breaks a rule with `E_BADPROG`, as it does a relocation out of range when it comes to it. The program's process ID
owns everything it is given:

1. each segment's pages, read and zeroed as above, then the relocations made;
2. from bank 0's pool, its direct page and its stack, each rounded up to pages; and a page for its command line (from OODOS 2.3 from the page allocator, outside bank 0).

It starts at its entry with:

- native mode, **A, X and Y 16 bits**, decimal clear, **interrupts on**;
- **A** its process ID;
- **X and Y its command line**: a 24-bit pointer, X the address and Y the bank, to the line its caller gave
  (0-ended, at most 255 characters; an empty one for none). [`$0401 PROC_ARGS`](03-function-reference.md#os-0401)
  gives the same pointer later;
- **D** its direct page, wherever the pool put it;
- **S** its stack's top, with a return address on it: `RTL` ends the program, A its exit code;
- **the data bank** the data bank segment's bank.

It ends as [chapter 2](02-programs.md#how-a-program-ends) says; everything its ID holds is freed, these pages too,
after its files are closed. A refused file, or a load that fails part way (`E_NOMEM`, a read error), takes nothing:
what it was given is freed before `PROC_RUN` returns.

## How a .816 is made

oocc's ld65 writes a `.816` itself, as its `o816` output format, from any config whose output file has
`format = o816`. Each memory area of that file holding bytes is a segment; one of type `ro` is code, one of type
`rw` data (or BSS, if none of it is in the file), and **the area holding the entry is code whatever its type**, so
code and data can share one area and one bank. The config's `FORMATS` names the entry, the data bank's segment and
the stack. ld65 finds the relocations from the expressions themselves: it works out each field with every segment
at 0, then with each segment moved a page and a bank, and writes a relocation for a field that moves with one
segment as a high byte, a bank byte or a long address does, refusing anything else by its module and line. A
segment is page-aligned unless its area is a whole bank, or the area's first segment has `align = $10000` (in the
config) or `.align $10000` (in the source); then it is bank-aligned, and a 16-bit address into it, or its high
byte, needs no relocation, since the loader puts it at a bank's start. Any other alignment above a page is refused,
since the loader wouldn't keep it. oocc's own guide (its `doc/oodos.md`, "Layouts of your own") has the rules in
full.

**Assembly, by oocc's ca65:** [`test/oo2/progs/prog816.cfg`](../../test/oo2/progs/prog816.cfg) is a layout of
four segments, code, a second bank-aligned code segment, constants, and data with its BSS after it, bank-aligned;
[`test/oo2/progs/prog1.cfg`](../../test/oo2/progs/prog1.cfg) one of a single bank holding code, constants, data and
BSS, which is the data bank too. The direct page's variables go in a `ZEROPAGE` at 0 and in no file.
`tools/toolchain/oocc.sh asm816 PROG.816 CFG prog.s [ca65 options]` assembles and links one; by hand it is:

```sh
ca65 --cpu 65816 -I oodos2/include -o prog.o prog.s
ld65 -C prog816.cfg -o PROG.816 prog.o
```

**C, by oocc:** oocc's `oodos.cfg` is the layout (`cl65 -t oodos`). `tools/toolchain/oocc.sh prog816 OUT NAME a.c ...
[-far b.c ...]` builds one ([chapter 4](04-c-wrappers.md#how-a-c-program-is-built)): `-far` files' code goes to a
second code segment. By `oodos.cfg` no segment is bank-aligned, so a C program's segments go where the loader places
them; a config of your own can bank-align one as above.

`python3 -I tools/read816.py PROG.816` reads a `.816` and checks it as the loader does, and lists its header,
segments and relocations, or says what the loader would refuse it for (the loader itself says only `E_BADPROG`).

A program in C reaches across banks with nothing special: its pointers are 24 bits, its calls `JSL`, its data
reached by long addresses. Initialised data holding pointers, to constants, to data or to functions in either code
segment, is relocated as any other field.
