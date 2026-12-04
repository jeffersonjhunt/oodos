# 1. The system call

A program reaches OODOS by one long call to a fixed address in bank 0. Everything OODOS offers a program goes
through it; nothing else of OODOS's (its memory, its variables, the kernel's code) is an interface.

## How to call

`JSL OS_CALL`, with:

- the CPU in **native mode**, **A, X and Y 16 bits** (`REP #$30`);
- **the function in X**: its group in the high byte, its operation in the low (below);
- **an argument in A**: a 16-bit value, or the low 16 bits of a 24-bit pointer whose bank is in **Y's low byte**;
- any direct page, any data bank, any stack in bank 0, interrupts on or off.

`OS_CALL` is `$00F800`, the first bytes of bank 0's system area. It holds a `JML` into OODOS, so the call costs a
`JSL`, a `JML` and an `RTL` beside the work.

It comes back with A, X and Y 16 bits and:

- **carry clear:** done; the result in A, or in A (low) and X (high) for a 32-bit one;
- **carry set:** not done; the error in A ([errors](#errors)).

**Kept:** D, the data bank, the stack and every flag but the carry. **Not kept:** Y, and X when the function
gives no 32-bit result. Test the carry, then A.

**Interrupts** stay as the caller had them, but across a wait: a call that waits (`$0101 CON_IN`) turns them on
while it waits. They come back as the caller had them when the call returns.

```asm
        lda     #.loword(greeting)      ; a pointer: its low 16 bits in A,
        ldy     #^greeting              ;   its bank in Y
        ldx     #CON_WRITE              ; the function: group $01, operation $03
        jsl     OS_CALL
        bcs     failed                  ; carry set: A is the error
```

OODOS's own state is never on the caller's stack. The call pushes the caller's P under the `JSL`'s return
address, keeps the caller's S, D and data bank in its process record, and runs on its own stack; the program's stack
needs room for the `JSL`'s three bytes, that P, three bytes the entry uses for a moment, and an interrupt's frame.

## Function numbers

A function is a 16-bit number: **a group in the high byte and an operation in the low.** A group is a set of related
functions with an interface version of its own ([versions](#versions)), so a group can grow without the others
changing.

| Group | What | Functions | Interface version |
|---|---|---|---|
| `$00` | the system | [`$0000 OS_VERSION`](03-function-reference.md#os-0000), [`$0001 OS_EXIT`](03-function-reference.md#os-0001) | 1 |
| `$01` | the console | [`$0100 CON_OUT`](03-function-reference.md#os-0100), [`$0101 CON_IN`](03-function-reference.md#os-0101), [`$0102 CON_STATUS`](03-function-reference.md#os-0102), [`$0103 CON_WRITE`](03-function-reference.md#os-0103) | 1 |
| `$02` on | not yet: memory, files, devices and the rest come with their stages | | |

**A number with no function**, whether its group is unknown or its operation past the group's last, returns carry
set and `E_NOFUNC`. That is never a fault: a program may try a function and fall back.

## Parameter blocks

A call that needs more than A and Y takes a pointer to a **parameter block** in A and Y. A block is little-endian,
with **a length word first**: the caller says how many bytes it has made room for, and OODOS reads or fills no more.
So a block can grow at its end in a later OODOS without breaking a program built for the shorter one.
[`$0000 OS_VERSION`](03-function-reference.md#os-0000) is the first: it fills as much of its record as the
caller's length allows and says how much it filled.

## Errors

One set of 16-bit codes for every group, returned in A with carry set. 0 is never an error.

| Code | Name | What |
|---|---|---|
| `$0001` | `E_NOFUNC` | no function has that number |
| `$0002` | `E_BADARG` | an argument is out of range |
| `$0003` | `E_NOMEM` | not enough memory |
| `$0004` | `E_NOTFOUND` | no such thing: an allocation, a handle |
| `$0005` | `E_FULL` | a table OODOS keeps is full |
| `$0006` | `E_BUSY` | in use by another |
| `$0007` | `E_BREAK` | an exit code, not a call's error: Break ended the program ([chapter 2](02-programs.md#how-a-program-ends)) |
| `$0008` | `E_FAULT` | an exit code: the program ran `BRK` or `COP` |
| `$0009` | `E_IO` | a device failed: a read or write error, or no answer in time |
| `$000A` | `E_NOMEDIA` | no card in the slot |
| `$000B` | `E_WPROT` | write-protected, or mounted read-only |
| `$000C` | `E_CHANGED` | the card was changed since the last call: what OODOS had cached of it is gone |

The kernel's own routines have codes of their own inside OODOS; a call that wraps one maps them into this set, so a
program only ever sees these. The file group's codes (OOFS's) will be mapped into the same set when it comes; the
device codes, 9 to 12, are the block devices' (OODOS 2.0-dev build 4), which no call returns yet: the file group
will.

## Versions

[`$0000 OS_VERSION`](03-function-reference.md#os-0000) gives OODOS's version (2.0, with a build number and a flag
for a development build), the ROM BIOS's, the boot record's, and **each group's interface version**. A program that
needs a function a later version added tests that group's version with **`>=`, never `=`**: an interface version
only goes up, and a later OODOS keeps every earlier function. A group that isn't there has version 0.

## What may change

OODOS 2.x is in 2.0's development series. Until 2.0 the interface is free: numbers, codes and layouts may change
from one build to the next, and the build number in `OS_VERSION` says which a program met. From 2.0 it is frozen in
1.0's words, "interfaces only grow": every function keeps its number, registers and meaning, a block grows only at
its end, by its length word, and a reserved byte or bit is 0 until it is given a meaning.
