# 3. Function reference

An entry for each function, in number order, from [the template](../templates/os-function.md). Every entry's
registers are as [chapter 1](01-the-system-call.md#how-to-call) has them: the function in X, A (and Y for a
pointer's bank) in, carry and A (and X) out, Y not kept, D, the data bank and the other flags kept.

## Group $00: the system

The versions, and a program's end. Interface version 1.

<a id="os-0000"></a>
### $0000 OS_VERSION: OODOS's version, and each group's

#### Entry

X `$0000`. A/Y a pointer to a block whose first word, `OSV_LEN`, is the room the caller made for it, 2 bytes at
least.

#### Exit

Carry clear. A OODOS's version, its major in the high byte and its minor in the low: `$0200` for 2.0. The block
filled with as much of the record below as its room holds, and its `OSV_LEN` set to the bytes filled (at most
`OSV_SIZE`, 18 bytes for two groups):

| Offset | Size | Name | What |
|---|---|---|---|
| 0 | 2 | `OSV_LEN` | in: the room; out: the bytes filled |
| 2 | 1 | `OSV_MAJOR` | OODOS's major version: 2 |
| 3 | 1 | `OSV_MINOR` | its minor: 0 |
| 4 | 2 | `OSV_BUILD` | the build number, as the banner says it |
| 6 | 1 | `OSV_FLAGS` | bit 0, `OSVF_DEV`: a development build, its interface not yet frozen; 7 reserved, 0 |
| 8 | 1 | `OSV_ROMMAJ` | the ROM BIOS's major version |
| 9 | 1 | `OSV_ROMMIN` | its minor |
| 10 | 2 | `OSV_RECVER` | the boot record's version |
| 12 | 2 | `OSV_NGROUPS` | the groups in the table that follows: `OS_GROUPS` |
| 14 | 2 each | `OSV_GROUPS` | each group's interface version, from group `$00`: `OS_IFACE_SYS`, `OS_IFACE_CON`; 0 for a group that isn't there |

A later OODOS may add to the end of the record, never otherwise: a program sizes its block for what it reads, and
reads `OSV_NGROUPS` before the table.

#### Errors

`E_BADARG`: the block's `OSV_LEN` is less than 2. Nothing is written.

#### Side effects

None.

#### C

`unsigned os_version(struct os_version *v)`: `v->len` set to the room first; 0, or the error.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0001"></a>
### $0001 OS_EXIT: end the program

#### Entry

X `$0001`. A the exit code, any 16-bit value.

#### Exit

Doesn't return to the program. The program ends as [chapter 2](02-programs.md#how-a-program-ends) says: everything
its ID holds is freed, the kernel says "OODOS: program 2 ended, exit code n", and its process record keeps the code.

#### Errors

`E_BADARG`, when no program is running (OODOS's own call). A program never sees it.

#### Side effects

The program's memory freed; the console's report of its end.

#### C

`void os_exit(unsigned code)`: never returns. A C program's `main` returning has the same effect: the C runtime's
start gives `main`'s value to `os_exit`.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

## Group $01: the console

The console is COM1 and, when the video card's text layer is up, the screen, as the kernel's own messages are.
Output goes to both. Input comes from COM1 and the USB keyboard, into one queue in the order the keys came; a
program reads it with [`CON_IN`](#os-0101) and [`CON_STATUS`](#os-0102) and can't tell the two apart. Interface
version 1.

**Input:** COM1 gives its bytes as they come. The USB keyboard gives the card's cooked characters, `$00-$7F` (the
card's layout, its key repeat and Caps Lock, which is on from power-up, so letters come as capitals unless Shift is
held; Ctrl with a letter gives `$01-$1A`). Neither source's control characters are acted on by OODOS while a program
runs: ^C, ^T and ^R are keys like any other. **Pause/Break** is never a key: it is Break
([chapter 2](02-programs.md#how-a-program-ends)). The queue holds 128 keys in this build (a program doesn't rely on
the number); a key from the USB keyboard that finds it full is lost (and counted: ^T at the kernel's idle loop says
how many), while COM1's wait in its UART until there is room.

**Control characters:** COM1 is sent every byte as it is. On the screen, CR moves to the line's start, LF down a line
(the screen scrolls at its foot), backspace back one column (not past the first). The other control characters,
`$00-$1F` but those three (tab and BEL among them), show nothing and don't move the cursor. A line past the 80th
column goes on at the next.

<a id="os-0100"></a>
### $0100 CON_OUT: a character to the console

#### Entry

X `$0100`. A's low byte the character; its high byte isn't read.

#### Exit

Carry clear. A 0.

#### Errors

None.

#### Side effects

The character on COM1, and on the screen when it is up. It waits while COM1's transmitter is full.

#### C

`void con_putc(int c)`: c's low 8 bits.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0101"></a>
### $0101 CON_IN: wait for a key

#### Entry

X `$0101`.

#### Exit

Carry clear. A the character, `$0000-$00FF`, the next in the console's input queue, from COM1 or the USB keyboard:
not echoed, not translated.

#### Errors

None.

#### Side effects

Takes the key from the queue. Waits with interrupts on until a key comes; they are back as the caller had them when
it returns. Break while it waits ends the program ([chapter 2](02-programs.md#how-a-program-ends)).

#### C

`int con_getc(void)`: the character.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0102"></a>
### $0102 CON_STATUS: is a key waiting?

#### Entry

X `$0102`.

#### Exit

Carry clear. A 1 if a key is waiting in the queue, from COM1 or the USB keyboard (the next [`CON_IN`](#os-0101)
returns at once), else 0.

#### Errors

None.

#### Side effects

None: it doesn't wait or take the key. Called with interrupts off, it reads COM1 and the USB card itself, so a key
typed meanwhile is still seen.

#### C

`int con_status(void)`: 1 or 0.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**

<a id="os-0103"></a>
### $0103 CON_WRITE: a string to the console

#### Entry

X `$0103`. A/Y a pointer to a string ended by a 0 byte. It may cross a bank; at most 65,535 characters are written.

#### Exit

Carry clear. A the characters written (the 0 not counted).

#### Errors

None.

#### Side effects

Each character as [`CON_OUT`](#os-0100) writes it.

#### C

`unsigned con_puts(const char *s)`: the characters written.

#### Since

OODOS 2.0-dev build 3

#### Status

**built**
