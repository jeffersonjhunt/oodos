# 4. The C wrappers

A C program never calls `OS_CALL` itself. It includes [`os.h`](../../oodos2/include/os.h) and calls its wrappers,
which make the call and turn the carry into a return value. So the compiler's own calling convention never becomes
OODOS's interface: a program in C and one in assembly meet OODOS the same way, and a change of compiler changes no
program's contract with OODOS ([hw/future/oodos2.md, D1](../../hw/future/oodos2.md#d1-the-interface-how-a-native-program-calls-oodos)).

## What os.h gives

| Wrapper | Function | Returns |
|---|---|---|
| `unsigned os_version(struct os_version *v)` | [`$0000 OS_VERSION`](03-function-reference.md#os-0000) | 0, or the error; `v->len` set to `sizeof *v` (or less) first |
| `void os_exit(unsigned code)` | [`$0001 OS_EXIT`](03-function-reference.md#os-0001) | never |
| `unsigned os_time_get(struct os_time *t)` | [`$0002 OS_TIME_GET`](03-function-reference.md#os-0002) | 0, or the error; `t->len` set for it |
| `unsigned os_time_set(const struct os_time *t)` | [`$0003 OS_TIME_SET`](03-function-reference.md#os-0003) | 0, or the error; `t->len` set to `sizeof *t` first |
| `void con_putc(int c)` | [`$0100 CON_OUT`](03-function-reference.md#os-0100) | |
| `int con_getc(void)` | [`$0101 CON_IN`](03-function-reference.md#os-0101) | the character |
| `int con_status(void)` | [`$0102 CON_STATUS`](03-function-reference.md#os-0102) | 1 if a key is waiting, else 0 |
| `unsigned con_puts(const char *s)` | [`$0103 CON_WRITE`](03-function-reference.md#os-0103) | the characters written |
| `unsigned fs_mount(struct fs_mount *b, unsigned *vol)` | [`$0300 FS_MOUNT`](03-function-reference.md#os-0300) | 0, and the volume's number; `b->len` set for it |
| `unsigned fs_unmount(const char *name)` | [`$0301 FS_UNMOUNT`](03-function-reference.md#os-0301) | 0, or the error |
| `unsigned fs_volinfo(struct fs_volinfo *b)` | [`$0302 FS_VOLINFO`](03-function-reference.md#os-0302) | 0, or the error; `b->len` set for it, `b->index` first |
| `unsigned fs_sync(void)` | [`$0303 FS_SYNC`](03-function-reference.md#os-0303) | 0, or the error |
| `unsigned fs_open(const char *path, unsigned mode, unsigned *handle)` | [`$0304 FS_OPEN`](03-function-reference.md#os-0304) | 0, and the handle |
| `unsigned fs_close(unsigned handle)` | [`$0305 FS_CLOSE`](03-function-reference.md#os-0305) | 0, or the error |
| `unsigned fs_read(unsigned handle, void *buf, unsigned count, unsigned *done)` | [`$0306 FS_READ`](03-function-reference.md#os-0306) | 0, or the error; `*done` either way |
| `unsigned fs_write(unsigned handle, const void *buf, unsigned count, unsigned *done)` | [`$0307 FS_WRITE`](03-function-reference.md#os-0307) | 0, or the error; `*done` either way |
| `unsigned fs_seek(unsigned handle, long offset, unsigned whence, unsigned long *pos)` | [`$0308 FS_SEEK`](03-function-reference.md#os-0308) | 0, and the new position |
| `unsigned fs_truncate(unsigned handle, unsigned long length)` | [`$0309 FS_TRUNCATE`](03-function-reference.md#os-0309) | 0, or the error |
| `unsigned fs_info(struct fs_info *b)` | [`$030A FS_INFO`](03-function-reference.md#os-030a) | 0, or the error; `b->len`, and `b->path` or `b->handle`, set first |
| `unsigned fs_setinfo(struct fs_info *b)` | [`$030B FS_SETINFO`](03-function-reference.md#os-030b) | 0, or the error; `b->which` too |
| `unsigned fs_readdir(struct fs_info *b)` | [`$030C FS_READDIR`](03-function-reference.md#os-030c) | 0, or the error (`E_NOTFOUND` past the last) |
| `unsigned fs_mkdir(const char *path)` | [`$030D FS_MKDIR`](03-function-reference.md#os-030d) | 0, or the error |
| `unsigned fs_delete(const char *path)` | [`$030E FS_DELETE`](03-function-reference.md#os-030e) | 0, or the error |
| `unsigned fs_rename(const char *from, const char *to)` | [`$030F FS_RENAME`](03-function-reference.md#os-030f) | 0, or the error |
| `unsigned fs_chdir(const char *path)` | [`$0310 FS_CHDIR`](03-function-reference.md#os-0310) | 0, or the error |
| `unsigned fs_aget(struct fs_attr *b)` | [`$0311 FS_AGET`](03-function-reference.md#os-0311) | 0, or the error; `b->vlen` the value's length |
| `unsigned fs_aset(struct fs_attr *b)` | [`$0312 FS_ASET`](03-function-reference.md#os-0312) | 0, or the error |
| `unsigned fs_adel(struct fs_attr *b)` | [`$0313 FS_ADEL`](03-function-reference.md#os-0313) | 0, or the error |
| `unsigned fs_anext(struct fs_attr *b)` | [`$0314 FS_ANEXT`](03-function-reference.md#os-0314) | 0, or the error; `b->tag` the next |
| `unsigned proc_run(const char *path, const char *args, unsigned *code, unsigned *how)` | [`$0400 PROC_RUN`](03-function-reference.md#os-0400) | 0, and the exit code and how it ended, or the error |
| `const char *proc_args(void)` | [`$0401 PROC_ARGS`](03-function-reference.md#os-0401) | the command line (`""` for none) |
| `unsigned proc_self(unsigned *id, unsigned *parent)` | [`$0402 PROC_SELF`](03-function-reference.md#os-0402) | 0, and the two IDs |
| `unsigned proc_cwd(char *buf, unsigned cap, unsigned *len)` | [`$0403 PROC_CWD`](03-function-reference.md#os-0403) | 0, and the path's length, or the error |
| `unsigned os_call(unsigned fn, unsigned a, unsigned y, struct os_regs *r)` | any | 0 and `r->a`, `r->x` filled (if `r` isn't 0), or the error |

`os_call` is the raw call, for a function with no wrapper yet and for testing: `os_call(0x7F00u, 0, 0, 0)` returns
`E_NOFUNC`. The function numbers, the error codes and `struct os_version` (the same bytes as `OS_VERSION`'s block)
are in `os.h` with `os.inc`'s values.

A program in C, from the test program S4 runs on the emulator (`test/oo2/progs/ctest.c`):

<!-- listing: ../../test/oo2/progs/ctest.c:36-49 -->
```
int main(void)
{
    struct os_version v, small;
    unsigned e, i;
    int c1, c2;

    con_puts("Hello from C\r\n");

    v.len = sizeof v;
    e = os_version(&v);
    if (e) {
        say("os_version: error ", e);
        return 1;
    }
```

Its `main` returns its exit code: the C runtime's start gives it to `os_exit`.

## How a C program is built

OODOS's C is built by vbcc for the 65C816 at `-O0` only, the optimiser being wrong at higher levels
([D2](../../hw/future/oodos2.md#d2-the-c-compiler-and-the-c-abi); [hw/future/s1-toolchain.md](../../hw/future/s1-toolchain.md)).
vbcc isn't part of this repository: it runs in a Docker image built from its author's distribution
(`tools/toolchain/build.sh images`), and a program is built there:

```sh
tools/toolchain/build.sh prog OUT NAME a.c b.c ...    # OUT/NAME.BIN, to load at $020000, with OUT/NAME.map
```

The build ([`oodos2/lib/Makefile`](../../oodos2/lib/Makefile)) compiles each C file to assembly, passes it through
`dpcall.py` (below), assembles it with vasm, and links with vlink by `oodos2/lib/prog.cmd`:

- **`crt0.s`** first: the [program header](02-programs.md#s4s-program-header) (all 256 pages of bank `$02`, the
  default stack, the entry just after the header), then the start, which zeroes the BSS, calls `main` and gives its
  result to `os_exit`;
- **`oscall.s`**: `os_call`, the one wrapper in assembly;
- **`os.c`**: the other wrappers, in C over `os_call`;
- the program's own files, and vbcc's `libvc` for its integer helpers (a 32-bit multiply, a 16-bit divide).

A compiler warning fails the build. The image is a raw binary of bank `$02`: code, constants and initialised data
as the file holds them, the BSS after them in the same bank.

**A `.816` program** (stage S7, [chapter 6](06-the-816-format.md)) is built the same way to its link, with
`crt816.s` for `crt0.s` and `prog816.cmd` for `prog.cmd`; then `tools/mk816.py` links it once a base and makes the
`.816` from the links:

```sh
tools/toolchain/build.sh prog816 OUT NAME a.c ... [-far b.c ...] [-databank]   # OUT/NAME.816
```

Its segments are its code, a second code segment for the `-far` files' code (on a bank of its own), its constants,
its initialised data (on a bank's start with `-databank`) and its BSS, which the loader zeroes; `crt816.s` has no
header and no BSS loop. The program starts with its command line in X and Y, which `proc_args()` gives too. Nothing
in the C changes for code or data in another bank: vbcc's calls are `JSL`, its pointers 24 bits.

## The direct page and calls through a pointer

vbcc keeps its pseudo-registers (`r0`-`r31`, `btmp0`-`btmp3`, 80 bytes) in the direct page, and reaches them
through D, so they are wherever OODOS put the program's direct page; `prog.cmd` links them at offset 0. One thing
vbcc does reaches them otherwise: **a call through a function pointer** goes by a stub holding `JMP [btmp3]`, an
absolute indirect in bank 0, which reads the pointer at `btmp3`'s link address. OODOS gives each program its direct
page from the pool at run time, so that address is never right.

`oodos2/lib/dpcall.py` rewrites each such stub, in vbcc's assembly before vasm sees it, into one that reads the
pointer through D and jumps by `RTL`, keeping A and X (a call's arguments). The build fails on a `JMP [` it can't
read. The test program calls through a pointer with its direct page away from 0, so the rewrite is tested on every
run.

## Rules for C

The same as OODOS's own C ([D2](../../hw/future/oodos2.md#d2-the-c-compiler-and-the-c-abi)): `-O0`; no `long long`;
an object never crosses a bank; no C library but `string.h`'s three and the integer helpers. Avoid masking a 32-bit
value to a byte with `& 0xFF`: vbcc gets that wrong even at `-O0` (S1); cast to `uint8_t` instead.
