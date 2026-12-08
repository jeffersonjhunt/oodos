# Redirected output buffered #

The owner, 2026-12-08: "Redirection should go to a buffer and then flush as one update as an atomic write to the file
and only cause 1 oofs update." OODOS 2.3 (build 38). Redirection itself is [sched.md](sched.md), section 7 and "P8, as
built".

**Why.** A write that lengthens a file is one OOFS transaction, about 0.17 s whatever its size, and every redirected
`CON_OUT` or `CON_WRITE` was one.

## The buffer ##

- **It belongs to the handle** (`fs.c`'s `struct handle`), so a program, the children that inherit the stream, and
  `2>&1` share it, in call order. Nothing else is buffered: `FS_WRITE` is as it was.
- **Made by `PROC_STDIO`**, when a handle is first set as an output or errors stream; freed with the handle. It is pages
  of the kernel's from the page allocator, within one bank. If there are none, half the size is tried, down to 512 bytes;
  then that handle has no buffer, and works as before. At most one for each of the 32 handles.
- **The size** is the setting (`PROC_OUTBUF`, the shell's `BUFFER`): 4,096 bytes at the boot, 512 to 16,384, or 0 for
  off. It is one setting for the whole system, taken when a buffer is made. It is rounded up to whole blocks of the
  file's volume. Blocks over 16 KB are larger than any buffer: there the size is rounded to 512 bytes, the sector.
- **Alignment:** a full buffer's write ends on a block boundary of the file, so output that starts mid-block (`>>`) is in
  step from its first flush.
- `console.s`'s `cf_put` calls a kernel-only operation of the file group (`FSK_STREAM`) under the file lock it already
  took. No new lock, and the console lock still isn't taken.

## When it is written ##

Each flush is one `oofs_write` (or `cpm_write`). `pend[]` lists the handles with bytes waiting, so a call with none
pays one test.

| What happens | What is flushed |
|---|---|
| the buffer is full | it |
| `FS_CLOSE`, and any end of a process using the handle | that handle's |
| `PROC_STDIO` takes the stream elsewhere | that handle's |
| `FS_READ`, `FS_WRITE`, `FS_SEEK`, `FS_TRUNCATE`, and `VID_`/`SND_FLOAD`, by any handle | that file's |
| a path or handle naming the file (`FS_OPEN`, `FS_INFO`, `FS_SETINFO`, `FS_DELETE`, `FS_RENAME`, the attribute calls), or loading it | that file's |
| `FS_READDIR` reaching the file | that file's |
| console output by another handle on the same file | that file's other buffers, first |
| `FS_VOLINFO` | that volume's |
| `FS_SYNC` (the shell's, before each prompt), leaving to the monitor | all |
| `REBOOT` | all, as each process's handles are closed |

`FS_UNMOUNT` needs none: it refuses while a handle is open. Reading keys, or a different file, flushes nothing.

**A process's death.** Every end (exit, Break, kill, fault) goes through `prog_end`, on the process's own fresh kernel
stack, with the kernel lock held, interrupts on and no sleep lock held (it halts if one is). It already calls `ofs_end`
there, which waits for the file lock, closes the handles and syncs; the flush is part of that close.

## When a write fails ##

- The bytes of a flush that fails are dropped, its handle is marked with the error (`bad`), and every later console
  write to it is refused (a count of 0). So a file never has a hole in the middle, and a full volume isn't tried again
  for every character. A full OOFS volume takes the blocks that fit first.
- A pulled card drops the volume, as before; its handles are lost for good, so nothing reaches a card put in its place.
- **The last one to let go of the handle is told:** `FS_CLOSE` returns the error (the handle is closed all the same); at
  a process's end it is kept in its record for `PROC_WAIT` (`PWB_OUT`). The shell says it for a command, a program or a
  job: `NAME: not all of its output was written: the volume is full`. Where no program is left to tell, the kernel says
  it on the console.
- A call that only made the flush happen (another program's `FS_READ`, say) isn't given the error. `FS_SYNC` gives it to
  a process that uses the handle.

**A power cut** loses what is in the buffer. What was flushed is whole or absent, by OOFS's promise; a CP/M volume has no
such promise.

## Interfaces ##

`PROC_OUTBUF` (`$040E`) and `PWB_OUT` join group `$04`'s interface 2, and `BUFFER` the shell's version 5, all unreleased.
`FS_CLOSE` and `FS_SYNC` can return a write's error only for a handle that was a stream, which 2.2 hasn't got. No 2.2
call changes.
