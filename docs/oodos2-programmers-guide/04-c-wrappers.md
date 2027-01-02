# 4. The C wrappers

A C program never calls `OS_CALL` itself. It includes [`os.h`](../../oodos2/include/os.h) and calls its wrappers,
which make the call and turn the carry into a return value. So the compiler's own calling convention never becomes
OODOS's interface: a program in C and one in assembly meet OODOS the same way, and a change of compiler changes no
program's contract with OODOS ([hw/future/oodos2.md, D1](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#d1-the-interface-how-a-native-program-calls-oodos)).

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
| `unsigned os_cards(struct os_cards *b, unsigned *n)` | [`$0008 OS_CARDS`](03-function-reference.md#os-0008) | 0, and the cards there are in `*n`; `b->len` and `b->esize` set for it (OODOS 2.10) |
| `void con_putc(int c)` | [`$0100 CON_OUT`](03-function-reference.md#os-0100) | |
| `int con_getc(void)` | [`$0101 CON_IN`](03-function-reference.md#os-0101) | the character |
| `int con_status(void)` | [`$0102 CON_STATUS`](03-function-reference.md#os-0102) | 1 if a key is waiting, else 0 |
| `unsigned con_puts(const char *s)` | [`$0103 CON_WRITE`](03-function-reference.md#os-0103) | the characters written |
| `unsigned con_eputs(const char *s)` | [`$0104 CON_EWRITE`](03-function-reference.md#os-0104) | the characters written, to the errors stream |
| `unsigned con_fg(void)` | [`$0105 CON_FG`](03-function-reference.md#os-0105) | 0, once the caller has the console (OODOS 2.4) |
| `unsigned con_clear(void)` | [`$0106 CON_CLEAR`](03-function-reference.md#os-0106) | 0 (OODOS 2.8) |
| `unsigned con_mode(unsigned mode, unsigned *was)` | [`$0107 CON_MODE`](03-function-reference.md#os-0107) | 0, and the mode as it was in `*was`; `mode` `0xFFFF` only asks (OODOS 2.8) |
| `unsigned con_forget(void)` | [`$0108 CON_FORGET`](03-function-reference.md#os-0108) | 0 (OODOS 2.10) |
| `unsigned con_size(struct con_size *b)` | [`$0109 CON_SIZE`](03-function-reference.md#os-0109) | 0, or the error; `b->len` set for you (OODOS 2.12), and (OODOS 2.14) `b->flags` 0 |
| `unsigned con_ask(struct con_size *b)` | [`$0109 CON_SIZE`](03-function-reference.md#os-0109) | 0, or the error; `con_size` with `CSF_ASK`: `b->len` and `b->flags` set for you (OODOS 2.14) |
| `unsigned con_font(unsigned font, unsigned *was)` | [`$010A CON_FONT`](03-function-reference.md#os-010a) | 0, and the font before in `*was`; `font` `0xFFFF` only asks (OODOS 2.12) |
| `unsigned con_cells(const struct con_cells *b)` | [`$010B CON_CELLS`](03-function-reference.md#os-010b) | 0, or the error (OODOS 2.12) |
| `unsigned con_screen(unsigned mode, unsigned *was)` | [`$010C CON_SCREEN`](03-function-reference.md#os-010c) | 0 and the mode before (`was` may be 0), or the error (OODOS 2.12) |
| `unsigned con_pointer(unsigned x, unsigned y, unsigned shape)` | [`$010D CON_POINTER`](03-function-reference.md#os-010d) | 0, or the error; `shape` `CPS_NONE`, `CPS_ARROW` or `CPS_BUSY` (OODOS 2.12) |
| `unsigned con_ptrshape(struct con_ptrshape *b)` | [`$010E CON_PTRSHAPE`](03-function-reference.md#os-010e) | 0, or the error; `b->len` set for you (OODOS 2.13) |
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
| `unsigned proc_start(const char *path, const char *args, unsigned *id)` | [`$0404 PROC_START`](03-function-reference.md#os-0404) | 0, and the new process's ID, or the error |
| `unsigned proc_startb(struct proc_run *b, unsigned *id)` | [`$0404 PROC_START`](03-function-reference.md#os-0404) | the same, `b->flags`, `b->path` and `b->args` set first (OODOS 2.4) |
| `unsigned proc_wait(unsigned id, unsigned flags, unsigned *got, unsigned *code, unsigned *how)` | [`$0405 PROC_WAIT`](03-function-reference.md#os-0405) | 0, and which ended, its exit code and how, or the error |
| `unsigned proc_waitb(struct proc_wait *b)` | [`$0405 PROC_WAIT`](03-function-reference.md#os-0405) | the same, by the block: `b->flags` and `b->id` set first; `b->out` too |
| `unsigned proc_kill(unsigned id)` | [`$0406 PROC_KILL`](03-function-reference.md#os-0406) | 0, or the error |
| `unsigned proc_list(struct proc_list *b, unsigned *n)` | [`$0407 PROC_LIST`](03-function-reference.md#os-0407) | 0, and the count in `*n`, or the error |
| `unsigned proc_yield(void)` | [`$0408 PROC_YIELD`](03-function-reference.md#os-0408) | 0 |
| `unsigned proc_fg(unsigned id, unsigned *had)` | [`$0409 PROC_FG`](03-function-reference.md#os-0409) | 0, and which process had the console, or the error |
| `unsigned proc_hold(unsigned ms, unsigned *granted)` | [`$040A PROC_HOLD`](03-function-reference.md#os-040a) | 0, and the milliseconds granted, or the error |
| `unsigned proc_adopt(unsigned on, unsigned *was)` | [`$040B PROC_ADOPT`](03-function-reference.md#os-040b) | 0, and the setting as it was, or the error |
| `unsigned proc_killtree(unsigned id, unsigned *n)` | [`$040C PROC_KILLTREE`](03-function-reference.md#os-040c) | 0, and how many were ended, or the error |
| `unsigned proc_stdio(struct proc_stdio *b)` | [`$040D PROC_STDIO`](03-function-reference.md#os-040d) | 0, and the streams as they were, or the error; `b->flags` the streams to set |
| `unsigned proc_outbuf(unsigned size, unsigned *was)` | [`$040E PROC_OUTBUF`](03-function-reference.md#os-040e) | 0, and the size as it was, or the error |
| `unsigned proc_path(unsigned id, char *buf, unsigned cap, unsigned *len)` | [`$040F PROC_PATH`](03-function-reference.md#os-040f) | 0, and the path's length, or the error; `id` 0 for the caller (OODOS 2.14) |
| `unsigned proc_envget(const char *name, char *buf, unsigned cap, unsigned *len)` | [`$0410 PROC_ENVGET`](03-function-reference.md#os-0410) | 0, and the value's length, or the error (OODOS 2.14) |
| `unsigned proc_envset(const char *name, const char *value)` | [`$0411 PROC_ENVSET`](03-function-reference.md#os-0411) | 0, or the error; `value` 0 removes the variable (OODOS 2.14) |
| `unsigned proc_envlist(char *buf, unsigned cap, unsigned *len)` | [`$0412 PROC_ENVLIST`](03-function-reference.md#os-0412) | 0, and the length, the final 0 not counted, or the error (OODOS 2.14) |
| `unsigned th_start(unsigned (*fn)(void *), void *arg, unsigned stack, unsigned *id)` | [`$0413 TH_START`](03-function-reference.md#os-0413) | 0 and the thread's ID (`id` may be 0); `stack` 0 for 1 KB (OODOS 2.17) |
| `unsigned th_startb(struct th_start *b, unsigned *id)` | [`$0413 TH_START`](03-function-reference.md#os-0413) | the same by its block, `b->len` set for you, the flags, entry, argument and sizes set first (OODOS 2.17) |
| `void th_exit(unsigned code)` | [`$0414 TH_EXIT`](03-function-reference.md#os-0414) | never back from a thread; from the main thread it returns (OODOS 2.17) |
| `unsigned th_join(unsigned id, unsigned flags, unsigned *code)` | [`$0415 TH_JOIN`](03-function-reference.md#os-0415) | 0 and its exit code, or the error; `id` 0 (the main thread only) until no other thread is alive; `flags` `TJF_NOHANG`, `TJF_DETACH` or 0 (OODOS 2.17) |
| `unsigned th_self(unsigned *id, unsigned *count)` | [`$0416 TH_SELF`](03-function-reference.md#os-0416) | 0, the caller's ID and the program's threads, the main one counted (OODOS 2.17) |
| `unsigned th_wait(volatile void *addr, unsigned value, unsigned flags, unsigned ms, unsigned *how)` | [`$0417 TH_WAIT`](03-function-reference.md#os-0417) | 0, and `TWH_WOKEN`, `TWH_CHANGED` or `TWH_TIME` (`how` may be 0), or the error; `flags` `TWF_BYTE` or 0, `ms` 0 for no limit (OODOS 2.17) |
| `unsigned th_wake(volatile void *addr, unsigned count, unsigned *n)` | [`$0418 TH_WAKE`](03-function-reference.md#os-0418) | 0, and the threads woken, or the error; `count` 0 for all (OODOS 2.17) |
| `void th_lock(struct th_lock *l)` | no call unless it must sleep ([`TH_WAIT`](03-function-reference.md#os-0417)) | once the caller holds the lock (OODOS 2.17) |
| `unsigned th_trylock(struct th_lock *l)` | no call | 1 if taken, else 0 (OODOS 2.17) |
| `unsigned th_timedlock(struct th_lock *l, unsigned ms)` | as `th_lock`, each `TH_WAIT` given what is left of `ms` | 1 if taken, 0 if `ms` milliseconds passed first (OODOS 2.17) |
| `void th_unlock(struct th_lock *l)` | no call unless a thread may wait ([`TH_WAKE`](03-function-reference.md#os-0418)) | (OODOS 2.17) |
| `unsigned th_claim(volatile unsigned char *flag)` | no call | 1 for the one caller that set the flag (OODOS 2.17) |
| `unsigned th_count_down(volatile unsigned char *n)` | no call | 1 for the one caller that brought the count to 0 (OODOS 2.17) |
| `unsigned fnt_info(struct fnt_info *b)` | [`$0500 FNT_INFO`](03-function-reference.md#os-0500) | 0, or the error; `b->len` set first (OODOS 2.9) |
| `unsigned fnt_open(const char *name, unsigned w, unsigned h, unsigned *font)` | [`$0501 FNT_OPEN`](03-function-reference.md#os-0501) | 0, and the font in `*font` (if `font` isn't 0), or the error; `w` and `h` 0: 8 and 16 (a path: its own) (OODOS 2.9) |
| `unsigned fnt_openb(struct fnt_open *b)` | [`$0501 FNT_OPEN`](03-function-reference.md#os-0501) | the same by its block: 0, or the error; `b->name`, `b->width` and `b->height` set first, `b->len` set for you (OODOS 2.9) |
| `unsigned fnt_close(unsigned font)` | [`$0502 FNT_CLOSE`](03-function-reference.md#os-0502) | 0, or the error (OODOS 2.9) |
| `unsigned fnt_held(struct fnt_held *b)` | [`$0503 FNT_HELD`](03-function-reference.md#os-0503) | 0, or the error; `b->len` and `b->index` set first (OODOS 2.9) |
| `unsigned fnt_console(unsigned font, unsigned *was)` | [`$0504 FNT_CONSOLE`](03-function-reference.md#os-0504) | 0 and the font before (`was` may be 0), or the error; `font` `0xFFFF` only asks (OODOS 2.9) |
| `unsigned fnt_forget(const char *name)` | [`$0505 FNT_FORGET`](03-function-reference.md#os-0505) | 0, or the error (OODOS 2.9) |
| `unsigned fnt_cache(unsigned kb, unsigned *was)` | [`$0506 FNT_CACHE`](03-function-reference.md#os-0506) | 0 and the size before (`was` may be 0), or the error; `kb` `0xFFFF` only asks (OODOS 2.9) |
| `unsigned dbg_write(unsigned level, const char *s)` | [`$0600 DBG_WRITE`](03-function-reference.md#os-0600) | `DBG_SENT`, `DBG_FILTERED` or `DBG_DROPPED`; `DBG_FILTERED` for an error too (OODOS 2.14) |
| `unsigned dbg_level(void)` | [`$0601 DBG_LEVEL`](03-function-reference.md#os-0601) | the highest level sent, or 0: the channel off (or the call refused) (OODOS 2.14) |
| `void dbg_printf(unsigned level, const char *fmt, ...)` | [`$0600 DBG_WRITE`](03-function-reference.md#os-0600) | nothing; formats into a static buffer of `DBG_LINE` + 2 bytes, as `vsnprintf` does, only if `level` passes `dbg_level()` (OODOS 2.14); one thread at a time, under a lock of its own (OODOS 2.17) |
| `unsigned dbg_config(struct dbg_config *b)` | [`$0602 DBG_CONFIG`](03-function-reference.md#os-0602) | 0, or the error; `b->len` set for you (OODOS 2.14) |
| `unsigned vid_info(struct vid_info *b)` | [`$1000 VID_INFO`](03-function-reference.md#os-1000) | 0, or the error; `b->len` set to `sizeof *b` (or less) first |
| `unsigned vid_open(void)` | [`$1001 VID_OPEN`](03-function-reference.md#os-1001) | 0, or the error; the card's first screen mode |
| `unsigned vid_openm(unsigned mode)` | [`$1001 VID_OPEN`](03-function-reference.md#os-1001) | 0, or the error; `mode` an index into the card's list, or `VSM_CURRENT` (OODOS 2.12) |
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
| `unsigned vid_mode(unsigned index, struct vid_mode *b)` | [`$100E VID_MODE`](03-function-reference.md#os-100e) | 0, or the error; `b->len` and `b->index` set for you (OODOS 2.12) |
| `unsigned vid_screen(unsigned mode, unsigned *was)` | [`$100F VID_SCREEN`](03-function-reference.md#os-100f) | 0, and the mode before in `*was`; `mode` `VSM_CURRENT` only asks (OODOS 2.12) |
| `unsigned vid_write(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, const void *buf)` | [`$1010 VID_WRITE`](03-function-reference.md#os-1010) | 0, or the error; the rectangle from `buf`, its rows one after another (OODOS 2.14) |
| `unsigned vid_read(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, void *buf)` | [`$1011 VID_READ`](03-function-reference.md#os-1011) | 0, or the error; the rectangle into `buf`, the same (OODOS 2.14) |
| `unsigned snd_info(struct snd_info *b)` | [`$1100 SND_INFO`](03-function-reference.md#os-1100) | 0, or the error; `b->len` set to `sizeof *b` (or less) first |
| `unsigned snd_open(void)` | [`$1101 SND_OPEN`](03-function-reference.md#os-1101) | 0, or the error |
| `unsigned snd_close(void)` | [`$1102 SND_CLOSE`](03-function-reference.md#os-1102) | 0, or the error |
| `unsigned snd_load(unsigned op, const void *args, unsigned arglen, const void *data, unsigned long length, unsigned *obj, void *result)` | [`$1103 SND_LOAD`](03-function-reference.md#os-1103) | 0, the new object, and the load's 8 bytes of results (if `result` isn't 0) |
| `unsigned snd_free(unsigned obj)` | [`$1104 SND_FREE`](03-function-reference.md#os-1104) | 0, or the error |
| `unsigned snd_cmd(unsigned op, const void *args, unsigned arglen, void *res, unsigned *reslen)` | [`$1105 SND_CMD`](03-function-reference.md#os-1105) | 0, and the reply's bytes in `res`, `*reslen` of them |
| `unsigned snd_fload(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length, unsigned *obj, void *result, unsigned long *loaded)` | [`$1106 SND_FLOAD`](03-function-reference.md#os-1106) | 0, the new object, the load's 8 bytes of results (if `result` isn't 0) and the bytes loaded (if `loaded` isn't 0) |
| `unsigned snd_fstart(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length, unsigned *obj, unsigned long *bytes)` | [`$1106 SND_FLOAD`](03-function-reference.md#os-1106) with `SLF_NOWAIT` (2.18) | 0, the new object and the bytes it will load (if `bytes` isn't 0); its end a `SEV_LOADED` event |
| `unsigned snd_stream_open(const void *args, unsigned arglen, unsigned *stream)` | [`$1105 SND_CMD`](03-function-reference.md#os-1105)'s `SOP_STREAM_OPEN` (2.18) | 0, and the new stream's handle in `*stream` |
| `unsigned in_open(unsigned kinds, unsigned flags)` | [`$1200 IN_OPEN`](03-function-reference.md#os-1200) | 0, or the error; `kinds` `INK_` bits, `flags` `INO_` bits |
| `unsigned in_close(void)` | [`$1201 IN_CLOSE`](03-function-reference.md#os-1201) | 0, or the error |
| `unsigned in_read(struct in_event *buf, unsigned max, unsigned flags, unsigned *done)` | [`$1202 IN_READ`](03-function-reference.md#os-1202) | 0, and the events read in `*done`, or the error |
| `unsigned in_flush(unsigned *thrown)` | [`$1203 IN_FLUSH`](03-function-reference.md#os-1203) | 0, and how many were thrown away (if `thrown` isn't 0), or the error |
| `unsigned in_status(struct in_status *s)` | [`$1204 IN_STATUS`](03-function-reference.md#os-1204) | 0, or the error; `s->len` set to `sizeof *s` (or less) first |
| `unsigned in_enable(unsigned kinds, unsigned *now)` | [`$1205 IN_ENABLE`](03-function-reference.md#os-1205) | 0, and the kinds now (if `now` isn't 0), or the error |
| `unsigned in_config(struct in_config *c)` | [`$1206 IN_CONFIG`](03-function-reference.md#os-1206) | 0, and every field as it is now, or the error; `c->which` and the fields it names set first |
| `unsigned in_wait(unsigned ms, unsigned *waiting)` | [`$1207 IN_WAIT`](03-function-reference.md#os-1207) | 0, and the events waiting in `*waiting` (0 if the time passed), or the error (interface 4) |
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
| `unsigned ap_info(struct ap_info *b)` | [`$1500 AP_INFO`](03-function-reference.md#os-1500) | 0, or the error; `b->len` set to `sizeof *b` (or less) first |
| `unsigned ap_open(unsigned mode, volatile unsigned char **regs)` | [`$1501 AP_OPEN`](03-function-reference.md#os-1501) | 0, and the card's registers in `*regs` (0 on an error), or the error; `mode` `APM_` |
| `unsigned ap_close(void)` | [`$1502 AP_CLOSE`](03-function-reference.md#os-1502) | 0, or the error |
| `unsigned ap_alloc(struct ap_alloc *b, unsigned *handle)` | [`$1503 AP_ALLOC`](03-function-reference.md#os-1503) | 0 and the handle in `*handle`, or the error; `b->len` set to `sizeof *b` first |
| `unsigned ap_free(unsigned handle)` | [`$1504 AP_FREE`](03-function-reference.md#os-1504) | 0, or the error |
| `unsigned ap_write(const struct ap_xfer *b)` | [`$1505 AP_WRITE`](03-function-reference.md#os-1505) | 0, or the error; `b->len` set to `sizeof *b` first |
| `unsigned ap_read(const struct ap_xfer *b)` | [`$1506 AP_READ`](03-function-reference.md#os-1506) | 0, or the error; `b->len` set to `sizeof *b` first |
| `unsigned ap_ucload(struct ap_ucload *b)` | [`$1507 AP_UCLOAD`](03-function-reference.md#os-1507) | 0, or the error, the card's status and reason in `*b`; `b->len` set first |
| `unsigned ap_ucfload(struct ap_ucload *b)` | [`$1508 AP_UCFLOAD`](03-function-reference.md#os-1508) | as `ap_ucload`, `b->data` a file handle |
| `unsigned ap_job(struct ap_job *b, unsigned *running)` | [`$1509 AP_JOB`](03-function-reference.md#os-1509) | 0 and `*running` (1 while a poll finds it running), or the error; the results in `*b` |
| `unsigned ap_batch(struct ap_batch *b, unsigned *running)` | [`$150A AP_BATCH`](03-function-reference.md#os-150a) | as `ap_job` |
| `unsigned ap_fload(struct ap_fload *b)` | [`$150B AP_FLOAD`](03-function-reference.md#os-150b) | 0, or the error; `b->length` the bytes loaded |
| `unsigned ap_prog(struct ap_prog *b)` | [`$150C AP_PROG`](03-function-reference.md#os-150c) | 0, or the error; `b->status` the card's |
| `unsigned ap_direct(volatile unsigned char **regs)` | [`$150D AP_DIRECT`](03-function-reference.md#os-150d) | 0, and the card's registers in `*regs` (0 on an error), or the error |
| `unsigned os_call(unsigned fn, unsigned a, unsigned y, struct os_regs *r)` | any | 0 and `r->a`, `r->x` filled (if `r` isn't 0), or the error |

`os_call` is the raw call, for a function with no wrapper yet and for testing: `os_call(0x7F00u, 0, 0, 0)` returns
`E_NOFUNC`. The function numbers, the error codes and `struct os_version` (the same bytes as `OS_VERSION`'s block)
are in `os.h` with `os.inc`'s values.

A program in C, from S4's test program, which the emulator's tests run (`test/oo2/progs/ctest.c`):

<!-- listing: ../../test/oo2/progs/ctest.c:135-148 -->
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

Its `main` returns its exit code: the C runtime's start gives it to `exit()`, which ends the program by `OS_EXIT`
with it.

## Locks between threads

A program's threads ([chapter 2](02-programs.md#threads)) take turns with what they share by the locks `os.h` gives
(OODOS 2.17). They are in the program's own code, in `os.lib`, and use the card's locked `TSB`, `TRB` and `DEC`,
which no other CPU can come between, so a lock that is free costs no call to OODOS:

- **`struct th_lock`**, 2 bytes, 0 to start. `th_lock` takes it, `th_unlock` drops it, `th_trylock` takes it only if
  it is free, and `th_timedlock` waits for it at most so many milliseconds. A thread that finds it held tries again
  for a moment on two CPUs (not on one, where the holder can't run meanwhile), then sleeps in
  [`TH_WAIT`](03-function-reference.md#os-0417) until the holder's `th_unlock` wakes it by
  [`TH_WAKE`](03-function-reference.md#os-0418). A lock is not a count: take it once, and drop it from the thread
  that took it.
- **`th_claim(&flag)`** sets a byte's top bit and is 1 for exactly one of the threads that call it: a part of the work
  taken by one.
- **`th_count_down(&n)`** takes 1 from a byte and is 1 for exactly the caller that brought it to 0: the last part
  done.

A lock, a flag or a count may be anywhere in the program's memory, a global or one from `malloc`, or a local on one
of its threads' stacks, in bank 0. A value that one thread reads while another writes it should be a byte, or be
read and written only under a lock: a 16-bit store can be read half done from the other CPU.

```c
static struct th_lock lock;
static unsigned long total;

static unsigned add(void *arg)
{
    unsigned i;

    for (i = 0; i < 1000; i++) {
        th_lock(&lock);
        total = total + 1;
        th_unlock(&lock);
    }
    return 0;
}
```

`dbg_printf` is under a lock of its own, so threads may call it; the rest of `os.h` keeps no state between calls.

## How a C program is built

OODOS's C is built by **oocc**, a C compiler for the 65C816 derived from cc65, in its large data model at `-O`
([D2](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#d2-the-c-compiler-and-the-c-abi),
[hw/future/d2-switch.md](https://github.com/jeffersonjhunt/oodos/blob/435b8e614f2558bd55cc0f9f60e6b3da73b7de9a/hw/future/d2-switch.md)). oocc isn't part of this repository:
[`tools/toolchain/oocc.sh`](../../tools/toolchain/oocc.sh) builds it from its source, at the commit
`test/oo2/CMakeLists.txt`'s `OOCC_PIN` names, once per machine, and says where. Its tools keep cc65's names, so they
are called by that full path, never from `PATH`, where a system's cc65 may have the same names. A program:

```sh
tools/toolchain/oocc.sh prog816 OUT NAME a.c ... [-far b.c ...] [-stack BYTES]     # OUT/NAME.816
```

The program is a `.816` ([chapter 6](06-the-816-format.md)). The build
([`oodos2/lib/Makefile`](../../oodos2/lib/Makefile)) compiles each C file with `cl65 -t oodos -O` and links it by
oocc's `oodos.cfg`; ld65 writes the `.816` itself. What is linked:

- **oocc's start** (`crt0`), which keeps the process ID and the command line, calls `main` (with `argc` and `argv`
  split from the command line, if `main` takes them; the command line stays as it was for `proc_args()`), and gives
  its result to `exit()`;
- **`os.lib`**: [`oscall.s`](../../oodos2/lib/oscall.s), `os_call`, in assembly, (from OODOS 2.17)
  [`thlock.s`](../../oodos2/lib/thlock.s), `th_trylock`, `th_claim`, `th_lock`, `th_unlock` and `th_count_down`, in
  assembly too, and [`os.c`](../../oodos2/lib/os.c), the other wrappers, in C over `os_call`;
- the program's own files, and oocc's library for what they call: its runtime helpers (the multiplies, divides and
  calls through a pointer), `string.h` and the rest of C's library.

A compiler warning fails the build. A program's segments are its code (up to a bank; a file with more is split by
the compiler into further code segments), the library's code, a second code segment for the `-far` files' code, and
its data segment: constants, initialised data and BSS together, at most 65,535 bytes, the data bank from the start.
The loader places each segment and zeroes the BSS. The stack is 4 KB unless `-stack BYTES` asks otherwise (it
gives the link `cl65 --stack-size`). Nothing in the C changes for code or data in another bank: calls are `JSL`,
data pointers 24 bits, and the data bank is the data segment's whenever C runs.

## The direct page

The compiled C keeps its pseudo-registers in the direct page: 64 bytes at D, `r0`-`r3` free for any routine to
change and `r4`-`r7` kept across a call, the rest reserved. It reaches them only through D, a call through a function
pointer included, so they work wherever OODOS put the program's direct page (256 bytes by default), and nothing in
the build is rewritten for them. An assembly routine called from C, as `os_call` is, may use `r0`-`r3` and keeps D,
the data bank and `r4`-`r7`. The test program calls through a pointer with its direct page away from 0, so that is
tested on every run.

## Rules for C

The same as OODOS's own C ([D2](https://github.com/jeffersonjhunt/oodos/blob/4ac36893d4b4126351bb2aa6983ad13de7eb2b10/hw/future/oodos2.md#d2-the-c-compiler-and-the-c-abi)): the large data model,
`-O`; no `long long`; an object never crosses a bank (a video surface in the aperture may: reach it by address, as
[chapter 8](08-video.md#the-aperture) shows). A data pointer and a function pointer don't convert to each other: to
run code in data, go through an integer, `(void (*)(void))(unsigned long)p`. `main`'s address can't be taken. C's
library is there, and a program carries only what it uses: `stdio.h`'s streams, and with them the heap, add about
11 KB, `printf` about 23 KB. Most of OODOS's own programs call `os.h` and `string.h` only (VIEW, for one, uses `stdio.h` and `stdlib.h`).
