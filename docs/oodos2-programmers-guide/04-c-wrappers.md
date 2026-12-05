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
| `unsigned os_status(struct os_status *s)` | [`$0004 OS_STATUS`](03-function-reference.md#os-0004) | 0, or the error; `s->len` set for it |
| `void os_notice(void)` | [`$0005 OS_NOTICE`](03-function-reference.md#os-0005) | |
| `unsigned os_monitor(void)` | [`$0006 OS_MONITOR`](03-function-reference.md#os-0006) | never, but `E_NOFUNC` with a ROM older than BIOS 0.8 |
| `void os_reboot(void)` | [`$0007 OS_REBOOT`](03-function-reference.md#os-0007) | never |
| `void con_putc(int c)` | [`$0100 CON_OUT`](03-function-reference.md#os-0100) | |
| `int con_getc(void)` | [`$0101 CON_IN`](03-function-reference.md#os-0101) | the character |
| `int con_status(void)` | [`$0102 CON_STATUS`](03-function-reference.md#os-0102) | 1 if a key is waiting, else 0 |
| `unsigned con_puts(const char *s)` | [`$0103 CON_WRITE`](03-function-reference.md#os-0103) | the characters written |
| `unsigned mem_alloc(unsigned pages, unsigned flags, unsigned bank, void **addr)` | [`$0200 MEM_ALLOC`](03-function-reference.md#os-0200) | 0, and the block's address; `bank` 0 but with `MAF_INBANK` |
| `unsigned mem_free(void *addr)` | [`$0201 MEM_FREE`](03-function-reference.md#os-0201) | 0, or the error |
| `unsigned mem_info(struct mem_info *b)` | [`$0202 MEM_INFO`](03-function-reference.md#os-0202) | 0, or the error; `b->len` set to `sizeof *b` (or less) first |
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
| `unsigned vid_info(struct vid_info *b)` | [`$1000 VID_INFO`](03-function-reference.md#os-1000) | 0, or the error; `b->len` set to `sizeof *b` (or less) first |
| `unsigned vid_open(void)` | [`$1001 VID_OPEN`](03-function-reference.md#os-1001) | 0, or the error |
| `unsigned vid_close(void)` | [`$1002 VID_CLOSE`](03-function-reference.md#os-1002) | 0, or the error |
| `unsigned vid_alloc(struct vid_surface *b, unsigned *surf)` | [`$1003 VID_ALLOC`](03-function-reference.md#os-1003) | 0, and the surface's number; `b->len` set for it |
| `unsigned vid_free(unsigned surf)` | [`$1004 VID_FREE`](03-function-reference.md#os-1004) | 0, or the error |
| `unsigned vid_map(unsigned surf, void **addr)` | [`$1005 VID_MAP`](03-function-reference.md#os-1005) | 0, and the surface's address in the aperture |
| `unsigned vid_unmap(unsigned surf)` | [`$1006 VID_UNMAP`](03-function-reference.md#os-1006) | 0, or the error |
| `unsigned vid_palset(unsigned first, unsigned count, const uint16_t *rgb)` | [`$1007 VID_PALSET`](03-function-reference.md#os-1007) | 0, or the error |
| `unsigned vid_palget(unsigned first, unsigned count, uint16_t *rgb)` | [`$1008 VID_PALGET`](03-function-reference.md#os-1008) | 0, or the error |
| `unsigned vid_layer(struct vid_layer *b)` | [`$1009 VID_LAYER`](03-function-reference.md#os-1009) | 0, or the error; `b->len` set for it |
| `unsigned vid_display(struct vid_display *b)` | [`$100A VID_DISPLAY`](03-function-reference.md#os-100a) | 0, or the error; `b->len` set for it |
| `unsigned vid_sprites(unsigned first, unsigned count, const void *entries)` | [`$100B VID_SPRITES`](03-function-reference.md#os-100b) | 0, or the error |
| `unsigned vid_draw(unsigned op, const void *args, unsigned arglen)` | [`$100C VID_DRAW`](03-function-reference.md#os-100c) | 0, or the error |
| `unsigned vid_fill(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, unsigned value)` | [`$100C VID_DRAW`](03-function-reference.md#os-100c)'s FILL | 0, or the error |
| `unsigned vid_vsync(void)` | [`$100C VID_DRAW`](03-function-reference.md#os-100c)'s VSYNC | 0 at the next vertical blank, or the error |
| `unsigned vid_fload(unsigned surf, unsigned file, unsigned long offset, unsigned long length, unsigned long *loaded)` | [`$100D VID_FLOAD`](03-function-reference.md#os-100d) | 0, and the bytes loaded (if `loaded` isn't 0), or the error |
| `unsigned snd_info(struct snd_info *b)` | [`$1100 SND_INFO`](03-function-reference.md#os-1100) | 0, or the error; `b->len` set to `sizeof *b` (or less) first |
| `unsigned snd_open(void)` | [`$1101 SND_OPEN`](03-function-reference.md#os-1101) | 0, or the error |
| `unsigned snd_close(void)` | [`$1102 SND_CLOSE`](03-function-reference.md#os-1102) | 0, or the error |
| `unsigned snd_load(unsigned op, const void *args, unsigned arglen, const void *data, unsigned long length, unsigned *obj, void *result)` | [`$1103 SND_LOAD`](03-function-reference.md#os-1103) | 0, the new object, and the load's 8 bytes of results (if `result` isn't 0) |
| `unsigned snd_free(unsigned obj)` | [`$1104 SND_FREE`](03-function-reference.md#os-1104) | 0, or the error |
| `unsigned snd_cmd(unsigned op, const void *args, unsigned arglen, void *res, unsigned *reslen)` | [`$1105 SND_CMD`](03-function-reference.md#os-1105) | 0, and the reply's bytes in `res`, `*reslen` of them |
| `unsigned snd_fload(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length, unsigned *obj, void *result, unsigned long *loaded)` | [`$1106 SND_FLOAD`](03-function-reference.md#os-1106) | 0, the new object, the load's 8 bytes of results (if `result` isn't 0) and the bytes loaded (if `loaded` isn't 0) |
| `unsigned in_open(unsigned kinds, unsigned flags)` | [`$1200 IN_OPEN`](03-function-reference.md#os-1200) | 0, or the error; `kinds` `INK_` bits, `flags` `INO_` bits |
| `unsigned in_close(void)` | [`$1201 IN_CLOSE`](03-function-reference.md#os-1201) | 0, or the error |
| `unsigned in_read(struct in_event *buf, unsigned max, unsigned flags, unsigned *done)` | [`$1202 IN_READ`](03-function-reference.md#os-1202) | 0, and the events read in `*done`, or the error |
| `unsigned in_flush(unsigned *thrown)` | [`$1203 IN_FLUSH`](03-function-reference.md#os-1203) | 0, and how many were thrown away (if `thrown` isn't 0), or the error |
| `unsigned in_status(struct in_status *s)` | [`$1204 IN_STATUS`](03-function-reference.md#os-1204) | 0, or the error; `s->len` set to `sizeof *s` (or less) first |
| `unsigned in_enable(unsigned kinds, unsigned *now)` | [`$1205 IN_ENABLE`](03-function-reference.md#os-1205) | 0, and the kinds now (if `now` isn't 0), or the error |
| `unsigned in_config(struct in_config *c)` | [`$1206 IN_CONFIG`](03-function-reference.md#os-1206) | 0, and every field as it is now, or the error; `c->which` and the fields it names set first |
| `unsigned tm_open(unsigned timer)` | [`$1300 TM_OPEN`](03-function-reference.md#os-1300) | 0, or the error; `timer` `TM_T1` |
| `unsigned tm_close(unsigned timer)` | [`$1301 TM_CLOSE`](03-function-reference.md#os-1301) | 0, or the error |
| `unsigned long tm_ms(void)` | [`$1302 TM_MS`](03-function-reference.md#os-1302) | the milliseconds since the machine started |
| `unsigned long tm_ticks(void)` | [`$1303 TM_TICKS`](03-function-reference.md#os-1303) | the kernel's ticks since then |
| `unsigned tm_sleep(unsigned ms)` | [`$1304 TM_SLEEP`](03-function-reference.md#os-1304) | 0 after `ms` milliseconds, or the error |
| `unsigned tm_info(struct tm_info *t)` | [`$1305 TM_INFO`](03-function-reference.md#os-1305) | 0, or the error; `t->len` set to `sizeof *t` (or less) first |
| `unsigned sio_open(unsigned port)` | [`$1400 SIO_OPEN`](03-function-reference.md#os-1400) | 0, or the error; `port` `SIO_COM2` |
| `unsigned sio_close(unsigned port)` | [`$1401 SIO_CLOSE`](03-function-reference.md#os-1401) | 0, or the error |
| `unsigned sio_config(struct sio_config *c)` | [`$1402 SIO_CONFIG`](03-function-reference.md#os-1402) | 0, or the error; `c->len` set to `sizeof *c` first |
| `unsigned sio_read(unsigned port, void *buf, unsigned count, unsigned flags, unsigned *done)` | [`$1403 SIO_READ`](03-function-reference.md#os-1403) | 0, and the bytes read in `*done`, or the error |
| `unsigned sio_write(unsigned port, const void *buf, unsigned count, unsigned *done)` | [`$1404 SIO_WRITE`](03-function-reference.md#os-1404) | 0, and the bytes written in `*done`, or the error |
| `unsigned sio_status(struct sio_status *s)` | [`$1405 SIO_STATUS`](03-function-reference.md#os-1405) | 0, or the error; `s->len` and `s->port` set first |
| `unsigned os_call(unsigned fn, unsigned a, unsigned y, struct os_regs *r)` | any | 0 and `r->a`, `r->x` filled (if `r` isn't 0), or the error |

`os_call` is the raw call, for a function with no wrapper yet and for testing: `os_call(0x7F00u, 0, 0, 0)` returns
`E_NOFUNC`. The function numbers, the error codes and `struct os_version` (the same bytes as `OS_VERSION`'s block)
are in `os.h` with `os.inc`'s values.

A program in C, from S4's test program, which the emulator's tests run (`test/oo2/progs/ctest.c`):

<!-- listing: ../../test/oo2/progs/ctest.c:37-50 -->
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
tools/toolchain/build.sh prog816 OUT NAME a.c ... [-far b.c ...] [-databank]   # OUT/NAME.816
```

The program is a `.816` ([chapter 6](06-the-816-format.md)). The build
([`oodos2/lib/Makefile`](../../oodos2/lib/Makefile)) compiles each C file to assembly, passes it through `dpcall.py`
(below), assembles it with vasm, and links with vlink by `oodos2/lib/prog816.cmd`; then `tools/mk816.py` links it once
a base and makes the `.816` from the links. What is linked:

- **`crt816.s`**, the start, which calls `main` and gives its result to `os_exit` (no BSS loop: the loader has
  zeroed it);
- **`oscall.s`**: `os_call`, the one wrapper in assembly;
- **`os.c`**: the other wrappers, in C over `os_call`;
- **`dpfix.s`**: `memcpy` and `___fmvn`, in place of libvc's, which reach their pointers through a direct page linked
  at 0;
- the program's own files, and vbcc's `libvc` for its integer helpers (a 32-bit multiply, a 16-bit divide).

A compiler warning fails the build. Its segments are its code, a second code segment for the `-far` files' code (on a
bank of its own), its constants, its initialised data (on a bank's start with `-databank`) and its BSS, which the
loader zeroes. The program starts with its command line in X and Y, which `proc_args()` gives too. Nothing in the C
changes for code or data in another bank: vbcc's calls are `JSL`, its pointers 24 bits. (Until build 9 there was an
S4 image too, `build.sh prog`, linked to `$020000` with an `OO2P` header for the debugging kernel's ^R: gone with it.)

## The direct page and calls through a pointer

vbcc keeps its pseudo-registers (`r0`-`r31`, `btmp0`-`btmp3`, 80 bytes) in the direct page, and reaches them
through D, so they are wherever OODOS put the program's direct page; `prog816.cmd` links them at offset 0. One thing
vbcc does reaches them otherwise: **a call through a function pointer** goes by a stub holding `JMP [btmp3]`, an
absolute indirect in bank 0, which reads the pointer at `btmp3`'s link address. OODOS gives each program its direct
page from the pool at run time, so that address is never right.

`oodos2/lib/dpcall.py` rewrites each such stub, in vbcc's assembly before vasm sees it, into one that reads the
pointer through D and jumps by `RTL`, keeping A and X (a call's arguments). The build fails on a `JMP [` it can't
read. The test program calls through a pointer with its direct page away from 0, so the rewrite is tested on every
run.

## Rules for C

The same as OODOS's own C ([D2](../../hw/future/oodos2.md#d2-the-c-compiler-and-the-c-abi)): `-O0`; no `long long`;
an object never crosses a bank (a video surface in the aperture may: reach it by address, as
[chapter 8](08-video.md#the-aperture) shows); no C library but `string.h`'s three and the integer helpers. Avoid masking a 32-bit
value to a byte with `& 0xFF`: vbcc gets that wrong even at `-O0` (S1); cast to `uint8_t` instead.
