# 6. The .816 format

A **`.816` file** is a native program on an OOFS volume: what [`$0400 PROC_RUN`](03-function-reference.md#os-0400)
runs by its path, as the shell does for a name typed at its prompt ([chapter 2](02-programs.md)). It holds the
program's **segments**, each a run of bytes that goes within one bank wherever OODOS puts it, and the
**relocations** that patch the addresses in them once OODOS has chosen. So a program's code, constants and data can
each have a bank, its code more than one, and none of it assumes where it was linked. The design record is
[hw/future/s7-loader.md](../../hw/future/s7-loader.md).

`.816` isn't tied to a compiler or a linker. [`tools/mk816.py`](../../tools/mk816.py) makes one from any linker that
can put each segment at a base it is given and write each to a file of its own (ld65, ca65's, does), and a linker
may write one itself, as oocc's ld65 does for C: [how a .816 is made](#how-a-816-is-made) says how. Everything is little-endian. Nothing in the file is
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

`tools/mk816.py` (Python 3) makes a `.816` from **any linker's output**, by linking the program more than once at
bases it chooses and comparing the results byte for byte. Nothing is read from an object format, so the tool needs
nothing from the linker but two things it already does: put each segment at a base given on its command line, and
write each segment's bytes to a file of its own.

1. **The reference link**: segment *i* at bank `$10 + 2i`, `$000000` in it.
2. For each segment, **a link with it a page higher**, and **one with it a bank higher**.
3. A byte that differs from the reference's by +1 when its target moves a page is an address's **high byte**; by +1
   when it moves a bank, a **bank** byte; a high byte with a bank byte after it, which together moved by exactly
   `$000100` and `$010000`, is a **long** address, its low byte the one before. Anything else that moves (a byte
   moving with two segments, by 2, or with a segment's size changing between links) is refused, by name and
   offset, as something no relocation can express.
4. Each relocated field is written as the reference's value less its target's reference base.

```sh
python3 -I tools/mk816.py -o PROG.816 \
    --seg code=code --seg code2=code,align=bank --seg rodata=rodata --seg data=data,align=bank,bss=__BSS_SIZE__ \
    --entry start --dbr data \
    --link 'ld65 -C prog816.cfg -D B_code={code} -D B_code2={code2} -D B_rodata={rodata} -D B_data={data} prog.o -o {dir}/p -Ln {dir}/p.lbl' \
    --file '{dir}/p.{seg}' --syms '{dir}/p.lbl'
```

`--seg NAME=KIND` names each segment, in order, with `bss=` its BSS bytes after its file bytes (a number, a symbol,
or one symbol less another) and `align=bank` to start on a bank. `--link` is the linker's command, run once a link
with `{NAME}` each segment's base and `{dir}` a directory of its own; `--file` names the file a segment's bytes are
in after it; `--syms` the linker's symbol file, in ld65's `-Ln` form (or vlink's `-symfile`), for `--entry` (a symbol,
or `SEG+N`) and `bss=`. `--stack` and `--dp` set the header's; `--dump FILE` prints a `.816` as the loader reads it.

**ca65 and ld65:** a config with a memory area for each segment, at `B_name` and written to `"%O.name"`; BSS after
DATA in the same area (`define = yes` gives `__BSS_SIZE__`); the direct page's variables in a `ZEROPAGE` at 0 and in
no file. [`test/oo2/progs/prog816.cfg`](../../test/oo2/progs/prog816.cfg) is one.

**C, by oocc:** oocc's ld65 writes the `.816` itself (its `o816` output format), by oocc's `oodos.cfg`: each memory
area a segment, the entry, the data bank's segment and the stack named in its `FORMATS`, and the relocations found as
`mk816.py` finds them, by linking again with the segments moved. `tools/toolchain/oocc.sh prog816 OUT NAME a.c ...
[-far b.c ...]` builds one ([chapter 4](04-c-wrappers.md#how-a-c-program-is-built)): `-far` files' code goes to a
second code segment. By `oodos.cfg` no segment is bank-aligned, so a C program's segments go where the loader places
them. A config of your own can bank-align one, by `align = $10000` on its memory area's first segment, and ld65 then
writes no relocation for a 16-bit address into it.

A program in C reaches across banks with nothing special: its pointers are 24 bits, its calls `JSL`, its data
reached by long addresses. Initialised data holding pointers, to constants, to data or to functions in either code
segment, is relocated as any other field.
