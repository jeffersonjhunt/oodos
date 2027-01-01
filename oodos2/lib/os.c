/* os.c: OODOS 2.x's C wrappers (stage S4; os.h; hw/future/s4-oscall.md), each over os_call (oscall.s). Built by
 * oocc's large model at -O into os.lib (Makefile; hw/future/d2-switch.md, DS3), like all of OODOS's C.
 *
 * One function an object (OODOS 2.8: hw/future/shell-programs.md, section 4): the Makefile cuts this file into one
 * file a function (split.awk), each beginning with what is above the line "the functions", so that a program links
 * only the wrappers it calls. So every function ends with a "}" alone on its line, nothing but functions and comments
 * follows that line, and what several share is a function of its own, declared here, its name osl_ (os.lib's own). */
#include "os.h"

unsigned osl_ptr(unsigned fn, const void *p, unsigned *ra);
unsigned osl_rw(unsigned fn, unsigned handle, const void *buf, unsigned count, unsigned *done);
unsigned osl_a(unsigned fn, unsigned a, unsigned *out);
unsigned osl_a2(unsigned fn, unsigned a, unsigned y, unsigned *out);
unsigned osl_range(unsigned fn, unsigned first, unsigned count, const void *buf);
unsigned osl_sio(unsigned fn, unsigned port, const void *buf, unsigned count, unsigned flags, unsigned *done);
unsigned osl_rect(unsigned fn, unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, void *buf);
unsigned osl_lockw(struct th_lock *l, unsigned ms, unsigned timed);
unsigned osl_tsb(volatile void *b, unsigned mask);  /* (thlock.s) the locked TSB: 1 if any of mask's bits was set */

/* ---- the functions ---- */

unsigned os_version(struct os_version *v)
{
    unsigned long p = (unsigned long)v;

    return os_call(OS_VERSION, (unsigned)p, (unsigned)(p >> 16), 0);
}

void os_exit(unsigned code)
{
    os_call(OS_EXIT, code, 0, 0);
    for (;;)
        ;
}

/* ---- the clock, group $00 (s-rtc.md) ---- */

unsigned os_time_get(struct os_time *t)
{
    unsigned long p = (unsigned long)t;

    t->len = sizeof *t;
    return os_call(OS_TIME_GET, (unsigned)p, (unsigned)(p >> 16), 0);
}

unsigned os_time_set(const struct os_time *t)
{
    unsigned long p = (unsigned long)t;

    return os_call(OS_TIME_SET, (unsigned)p, (unsigned)(p >> 16), 0);
}

/* ---- S8's: the status, the notices, the monitor; build 9's reboot ---- */

unsigned os_status(struct os_status *st)
{
    unsigned long p = (unsigned long)st;

    st->len = sizeof *st;
    return os_call(OS_STATUS, (unsigned)p, (unsigned)(p >> 16), 0);
}

void os_notice(void)
{
    os_call(OS_NOTICE, 0, 0, 0);
}

unsigned os_monitor(void)
{
    return os_call(OS_MONITOR, 0, 0, 0);
}

void os_reboot(void)
{
    os_call(OS_REBOOT, 0, 0, 0);
}

unsigned os_cards(struct os_cards *b, unsigned *n)
{
    b->len = sizeof *b;
    b->esize = sizeof b->e[0];
    return osl_ptr(OS_CARDS, b, n);
}

void con_putc(int c)
{
    os_call(CON_OUT, (unsigned)c & 0xFFu, 0, 0);
}

int con_getc(void)
{
    struct os_regs r;

    os_call(CON_IN, 0, 0, &r);
    return (int)r.a;
}

int con_status(void)
{
    struct os_regs r;

    os_call(CON_STATUS, 0, 0, &r);
    return (int)r.a;
}

unsigned con_puts(const char *s)
{
    unsigned long p = (unsigned long)s;
    struct os_regs r;

    if (os_call(CON_WRITE, (unsigned)p, (unsigned)(p >> 16), &r))
        return 0;
    return r.a;
}

unsigned con_fg(void)
{
    return os_call(CON_FG, 0, 0, 0);
}

unsigned con_eputs(const char *s)
{
    unsigned long p = (unsigned long)s;
    struct os_regs r;

    if (os_call(CON_EWRITE, (unsigned)p, (unsigned)(p >> 16), &r))
        return 0;
    return r.a;
}

unsigned con_clear(void)
{
    return os_call(CON_CLEAR, 0, 0, 0);
}

unsigned con_forget(void)
{
    return os_call(CON_FORGET, 0, 0, 0);
}

unsigned con_size(struct con_size *b)
{
    b->len = sizeof *b;
    b->flags = 0;
    return osl_ptr(CON_SIZE, b, 0);
}

unsigned con_ask(struct con_size *b)
{
    b->len = sizeof *b;
    b->flags = CSF_ASK;
    return osl_ptr(CON_SIZE, b, 0);
}

unsigned con_font(unsigned font, unsigned *was)
{
    return osl_a(CON_FONT, font, was);
}

unsigned con_cells(const struct con_cells *b)
{
    return osl_ptr(CON_CELLS, b, 0);
}

unsigned con_screen(unsigned mode, unsigned *was)
{
    return osl_a(CON_SCREEN, mode, was);
}

unsigned con_pointer(unsigned x, unsigned y, unsigned shape)
{
    struct con_pointer b;

    b.len = sizeof b;
    b.x = (uint16_t)x;
    b.y = (uint16_t)y;
    b.shape = (uint16_t)shape;
    return osl_ptr(CON_POINTER, &b, 0);
}

unsigned con_ptrshape(struct con_ptrshape *b)
{
    b->len = sizeof *b;
    return osl_ptr(CON_PTRSHAPE, b, 0);
}

unsigned con_mode(unsigned mode, unsigned *was)
{
    struct os_regs r;
    unsigned e = os_call(CON_MODE, mode, 0, &r);

    if (!e && was)
        *was = r.a;
    return e;
}

/* ---- memory, group $02 (stage S12f; hw/future/s12f-memory.md) ---- */

unsigned mem_alloc(unsigned pages, unsigned flags, unsigned bank, void **addr)
{
    struct mem_block b;
    struct os_regs r;
    unsigned long p = (unsigned long)&b;
    unsigned e;

    b.len = sizeof b;
    b.flags = flags;
    b.pages = pages;
    b.bank = bank;
    e = os_call(MEM_ALLOC, (unsigned)p, (unsigned)(p >> 16), &r);
    if (!e && addr)
        *addr = (void *)((unsigned long)r.x << 16 | r.a);
    return e;
}

unsigned mem_free(void *addr)
{
    unsigned long p = (unsigned long)addr;

    return os_call(MEM_FREE, (unsigned)p, (unsigned)(p >> 16), 0);
}

unsigned mem_info(struct mem_info *b)
{
    unsigned long p = (unsigned long)b;

    return os_call(MEM_INFO, (unsigned)p, (unsigned)(p >> 16), 0);
}

/* ---- files, group $03 (stage S6; hw/future/s6-oofs.md) ---- */

/* A call whose A/Y is a pointer: its result A into *ra if ra isn't 0. */
unsigned osl_ptr(unsigned fn, const void *p, unsigned *ra)
{
    unsigned long a = (unsigned long)p;
    struct os_regs r;
    unsigned e = os_call(fn, (unsigned)a, (unsigned)(a >> 16), &r);

    if (!e && ra)
        *ra = r.a;
    return e;
}

unsigned fs_mount(struct fs_mount *b, unsigned *vol)
{
    b->len = sizeof *b;
    return osl_ptr(FS_MOUNT, b, vol);
}

unsigned fs_unmount(const char *name)
{
    return osl_ptr(FS_UNMOUNT, name, 0);
}

unsigned fs_volinfo(struct fs_volinfo *b)
{
    b->len = sizeof *b;
    return osl_ptr(FS_VOLINFO, b, 0);
}

unsigned fs_sync(void)
{
    return os_call(FS_SYNC, 0, 0, 0);
}

unsigned fs_open(const char *path, unsigned mode, unsigned *handle)
{
    struct fs_open b;

    b.len = sizeof b;
    b.mode = mode;
    b.path = path;
    return osl_ptr(FS_OPEN, &b, handle);
}

unsigned fs_close(unsigned handle)
{
    return os_call(FS_CLOSE, handle, 0, 0);
}

unsigned osl_rw(unsigned fn, unsigned handle, const void *buf, unsigned count, unsigned *done)
{
    struct fs_rw b;
    unsigned e;

    b.len = sizeof b;
    b.handle = handle;
    b.buf = (void *)buf;
    b.count = count;
    b.done = 0;
    e = osl_ptr(fn, &b, 0);
    if (done)
        *done = b.done;
    return e;
}

unsigned fs_read(unsigned handle, void *buf, unsigned count, unsigned *done)
{
    return osl_rw(FS_READ, handle, buf, count, done);
}

unsigned fs_write(unsigned handle, const void *buf, unsigned count, unsigned *done)
{
    return osl_rw(FS_WRITE, handle, buf, count, done);
}

unsigned fs_seek(unsigned handle, long offset, unsigned whence, unsigned long *pos)
{
    struct fs_seek b;
    unsigned long a = (unsigned long)&b;
    struct os_regs r;
    unsigned e;

    b.len = sizeof b;
    b.handle = handle;
    b.offset = offset;
    b.whence = whence;
    e = os_call(FS_SEEK, (unsigned)a, (unsigned)(a >> 16), &r);
    if (!e && pos)
        *pos = (unsigned long)r.a | (unsigned long)r.x << 16;
    return e;
}

unsigned fs_truncate(unsigned handle, unsigned long length)
{
    struct fs_trunc b;

    b.len = sizeof b;
    b.handle = handle;
    b.length = length;
    return osl_ptr(FS_TRUNCATE, &b, 0);
}

unsigned fs_info(struct fs_info *b)
{
    return osl_ptr(FS_INFO, b, 0);
}

unsigned fs_setinfo(struct fs_info *b)
{
    return osl_ptr(FS_SETINFO, b, 0);
}

unsigned fs_readdir(struct fs_info *b)
{
    return osl_ptr(FS_READDIR, b, 0);
}

unsigned fs_mkdir(const char *path)
{
    return osl_ptr(FS_MKDIR, path, 0);
}

unsigned fs_delete(const char *path)
{
    return osl_ptr(FS_DELETE, path, 0);
}

unsigned fs_rename(const char *from, const char *to)
{
    struct fs_rename b;

    b.len = sizeof b;
    b.reserved = 0;
    b.from = from;
    b.to = to;
    return osl_ptr(FS_RENAME, &b, 0);
}

unsigned fs_chdir(const char *path)
{
    return osl_ptr(FS_CHDIR, path, 0);
}

unsigned fs_aget(struct fs_attr *b)
{
    return osl_ptr(FS_AGET, b, 0);
}

unsigned fs_aset(struct fs_attr *b)
{
    return osl_ptr(FS_ASET, b, 0);
}

unsigned fs_adel(struct fs_attr *b)
{
    return osl_ptr(FS_ADEL, b, 0);
}

unsigned fs_anext(struct fs_attr *b)
{
    return osl_ptr(FS_ANEXT, b, 0);
}

/* ---- processes, group $04 (stage S7; hw/future/s7-loader.md) ---- */

unsigned proc_run(const char *path, const char *args, unsigned *code, unsigned *how)
{
    struct proc_run b;
    unsigned long a = (unsigned long)&b;
    struct os_regs r;
    unsigned e;

    b.len = sizeof b;
    b.flags = 0;
    b.path = path;
    b.args = args;
    e = os_call(PROC_RUN, (unsigned)a, (unsigned)(a >> 16), &r);
    if (!e) {
        if (code)
            *code = r.a;
        if (how)
            *how = r.x;
    }
    return e;
}

unsigned proc_startb(struct proc_run *b, unsigned *id)
{
    unsigned long a = (unsigned long)b;
    struct os_regs r;
    unsigned e;

    b->len = sizeof *b;
    e = os_call(PROC_START, (unsigned)a, (unsigned)(a >> 16), &r);
    if (!e && id)
        *id = r.a;
    return e;
}

unsigned proc_start(const char *path, const char *args, unsigned *id)
{
    struct proc_run b;

    b.flags = 0;
    b.path = path;
    b.args = args;
    return proc_startb(&b, id);
}

unsigned proc_waitb(struct proc_wait *b)
{
    b->len = sizeof *b;
    return osl_ptr(PROC_WAIT, b, 0);
}

unsigned proc_wait(unsigned id, unsigned flags, unsigned *got, unsigned *code, unsigned *how)
{
    struct proc_wait b;
    unsigned e;

    b.flags = flags;
    b.id = id;
    e = proc_waitb(&b);
    if (!e) {
        if (got)
            *got = b.id;
        if (code)
            *code = b.code;
        if (how)
            *how = b.how;
    }
    return e;
}

unsigned osl_a(unsigned fn, unsigned a, unsigned *out)
{
    struct os_regs r;
    unsigned e = os_call(fn, a, 0, &r);
    if (!e && out)
        *out = r.a;
    return e;
}

unsigned osl_a2(unsigned fn, unsigned a, unsigned y, unsigned *out)
{
    struct os_regs r;
    unsigned e = os_call(fn, a, y, &r);
    if (!e && out)
        *out = r.a;
    return e;
}

unsigned proc_kill(unsigned id)
{
    return osl_a(PROC_KILL, id, 0);
}

unsigned proc_list(struct proc_list *b, unsigned *n)
{
    unsigned long a = (unsigned long)b;
    struct os_regs r;
    unsigned e = os_call(PROC_LIST, (unsigned)a, (unsigned)(a >> 16), &r);
    if (!e && n)
        *n = r.a;
    return e;
}

unsigned proc_yield(void)
{
    return osl_a(PROC_YIELD, 0, 0);
}

unsigned proc_fg(unsigned id, unsigned *had)
{
    return osl_a(PROC_FG, id, had);
}

unsigned proc_hold(unsigned ms, unsigned *granted)
{
    return osl_a(PROC_HOLD, ms, granted);
}

unsigned proc_adopt(unsigned on, unsigned *was)
{
    return osl_a(PROC_ADOPT, on, was);
}

unsigned proc_killtree(unsigned id, unsigned *n)
{
    return osl_a(PROC_KILLTREE, id, n);
}

unsigned proc_stdio(struct proc_stdio *b)
{
    b->len = sizeof *b;
    return osl_ptr(PROC_STDIO, b, 0);
}

unsigned proc_outbuf(unsigned size, unsigned *was)
{
    return osl_a(PROC_OUTBUF, size, was);
}

const char *proc_args(void)
{
    struct os_regs r;

    if (os_call(PROC_ARGS, 0, 0, &r))
        return "";
    return (const char *)((unsigned long)r.a | (unsigned long)r.x << 16);
}

unsigned proc_self(unsigned *id, unsigned *parent)
{
    struct os_regs r;
    unsigned e = os_call(PROC_SELF, 0, 0, &r);

    if (!e) {
        if (id)
            *id = r.a;
        if (parent)
            *parent = r.x;
    }
    return e;
}

unsigned proc_cwd(char *buf, unsigned cap, unsigned *len)
{
    struct proc_cwd b;

    b.len = sizeof b;
    b.cap = cap;
    b.buf = buf;
    return osl_ptr(PROC_CWD, &b, len);
}

/* (interface 4, OODOS 2.14) a program's path and its environment */
unsigned proc_path(unsigned id, char *buf, unsigned cap, unsigned *len)
{
    struct proc_path b;

    b.len = sizeof b;
    b.cap = cap;
    b.buf = buf;
    b.id = id;
    return osl_ptr(PROC_PATH, &b, len);
}

unsigned proc_envget(const char *name, char *buf, unsigned cap, unsigned *len)
{
    struct proc_env b;

    b.len = sizeof b;
    b.cap = cap;
    b.name = name;
    b.buf = buf;
    return osl_ptr(PROC_ENVGET, &b, len);
}

unsigned proc_envset(const char *name, const char *value)
{
    struct proc_env b;

    b.len = sizeof b;
    b.cap = 0;
    b.name = name;
    b.buf = (char *)value;
    return osl_ptr(PROC_ENVSET, &b, 0);
}

unsigned proc_envlist(char *buf, unsigned cap, unsigned *len)
{
    struct proc_cwd b;

    b.len = sizeof b;
    b.cap = cap;
    b.buf = buf;
    return osl_ptr(PROC_ENVLIST, &b, len);
}

/* ---- (OODOS 2.17, interface 5: oodos issue 264) threads ---- */

unsigned th_startb(struct th_start *b, unsigned *id)
{
    b->len = sizeof *b;
    return osl_ptr(TH_START, b, id);
}

unsigned th_start(unsigned (*fn)(void *), void *arg, unsigned stack, unsigned *id)
{
    struct th_start b;

    b.flags = 0;
    b.entry = (unsigned long)fn;
    b.arg = (unsigned long)arg;
    b.stack = stack;
    b.dp = 0;
    return th_startb(&b, id);
}

void th_exit(unsigned code)
{
    os_call(TH_EXIT, code, 0, 0);
}

unsigned th_join(unsigned id, unsigned flags, unsigned *code)
{
    return osl_a2(TH_JOIN, id, flags, code);
}

unsigned th_self(unsigned *id, unsigned *count)
{
    struct os_regs r;
    unsigned e = os_call(TH_SELF, 0, 0, &r);

    if (!e) {
        if (id)
            *id = r.a;
        if (count)
            *count = r.x;
    }
    return e;
}

/* (step T3) TH_WAIT: the block built here; how the wait ended in *how (TWH_). */
unsigned th_wait(volatile void *addr, unsigned value, unsigned flags, unsigned ms, unsigned *how)
{
    struct th_wait b;

    b.len = sizeof b;
    b.flags = flags;
    b.addr = (unsigned long)addr;
    b.value = value;
    b.ms = ms;
    return osl_ptr(TH_WAIT, &b, how);
}

/* TH_WAKE: A the address's low 16 bits, Y its bank and the most to wake. */
unsigned th_wake(volatile void *addr, unsigned count, unsigned *n)
{
    unsigned long a = (unsigned long)addr;

    if (count > 255u)                   /* (Y's high byte: 255 the most a count can say) */
        count = 255u;
    return osl_a2(TH_WAKE, (unsigned)a, (unsigned)(a >> 16) | (count << 8), n);
}

/* th_lock's and th_timedlock's wait (the design's section 4, steps 2 and 3), once the take has failed: on two CPUs,
 * up to TH_SPIN plain reads while it is held, then a take; then the waiting bit set and a take, and if that fails
 * TH_WAIT while the byte is 3 (held, waiting), again after each wake. A woken waiter always sets the bit and tries
 * before it looks at the time, so one that gives up leaves the bit for the next drop to wake the next. 1 taken, 0 the
 * milliseconds passed (timed). The CPUs are read once (OS_STATUS's cpus). A TH_WAIT refused (a lock outside the
 * program's memory) gives way (PROC_YIELD) instead, so the lock is still only ever taken. */
#define TH_SPIN 200u
unsigned osl_lockw(struct th_lock *l, unsigned ms, unsigned timed)
{
    static unsigned cpus;
    unsigned long end = 0;
    unsigned i, how;
    long left;

    if (!cpus) {
        struct os_status st;

        cpus = os_status(&st) == 0 && st.len >= sizeof st && st.cpus > 1 ? 2 : 1;
    }
    if (cpus > 1)
        for (i = 0; i < TH_SPIN; ++i)
            if (!(l->state & 1) && !osl_tsb(l, 1))
                return 1;
    if (timed)
        end = tm_ms() + ms;
    for (;;) {
        osl_tsb(l, 2);
        if (!osl_tsb(l, 1))
            return 1;
        if (timed) {
            left = (long)(end - tm_ms());
            if (left <= 0)
                return 0;
            ms = left > 0xFFFFL ? 0xFFFFu : (unsigned)left;
        } else
            ms = 0;
        if (th_wait(&l->state, 3, TWF_BYTE, ms, &how))
            proc_yield();
    }
}

/* th_timedlock: taken at once if free; else the wait, with ms milliseconds at most. */
unsigned th_timedlock(struct th_lock *l, unsigned ms)
{
    if (!osl_tsb(l, 1))
        return 1;
    return osl_lockw(l, ms, 1);
}

/* ---- video, group $10 (S12b, hw/future/s12b-video.md) ---- */

unsigned fnt_info(struct fnt_info *b)
{
    return osl_ptr(FNT_INFO, b, 0);
}

unsigned fnt_openb(struct fnt_open *b)
{
    b->len = sizeof *b;
    return osl_ptr(FNT_OPEN, b, 0);
}

unsigned fnt_open(const char *name, unsigned w, unsigned h, unsigned *font)
{
    struct fnt_open b;
    unsigned e;

    b.name = name;
    b.width = (uint8_t)w;
    b.height = (uint8_t)h;
    e = fnt_openb(&b);
    if (!e && font)
        *font = b.font;
    return e;
}

unsigned fnt_close(unsigned font)
{
    return os_call(FNT_CLOSE, font, 0, 0);
}

unsigned fnt_held(struct fnt_held *b)
{
    return osl_ptr(FNT_HELD, b, 0);
}

unsigned fnt_console(unsigned font, unsigned *was)
{
    return osl_a(FNT_CONSOLE, font, was);
}

unsigned fnt_forget(const char *name)
{
    return osl_ptr(FNT_FORGET, name, 0);
}

unsigned fnt_cache(unsigned kb, unsigned *was)
{
    return osl_a(FNT_CACHE, kb, was);
}

/* ---- group $06, debug (OODOS 2.14, the debug channel) ---- */

/* DBG_WRITE's A; DBG_FILTERED for an error (a level out of range, or no group $06: E_NOFUNC), as nothing was sent. */
unsigned dbg_write(unsigned level, const char *s)
{
    unsigned long p = (unsigned long)s;
    struct os_regs r;

    if (os_call(DBG_WRITE, (unsigned)p, ((unsigned)(p >> 16) & 0xFFu) | ((level & 0xFFu) << 8), &r))
        return DBG_FILTERED;
    return r.a;
}

unsigned dbg_level(void)
{
    struct os_regs r;

    if (os_call(DBG_LEVEL, 0, 0, &r))
        return 0;
    return r.a;
}

/* Formatted only if the level passes the filter: a line filtered out costs one call. The line in a buffer of its own,
 * not on the stack (a program's stack is small): DBG_LINE characters and one for the ~ DBG_WRITE puts at a cut; (2.17)
 * under a lock of its own, so threads take turns with it. */
#include <stdarg.h>
#include <stdio.h>
void dbg_printf(unsigned level, const char *fmt, ...)
{
    static char line[DBG_LINE + 2];
    static struct th_lock lock;             /* (2.17, step T3) the line is one thread's at a time */
    va_list ap;

    if (level == 0 || level > dbg_level())
        return;
    th_lock(&lock);
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    dbg_write(level, line);
    th_unlock(&lock);
}

unsigned dbg_config(struct dbg_config *b)
{
    b->len = sizeof *b;
    return osl_ptr(DBG_CONFIG, b, 0);
}

unsigned vid_info(struct vid_info *b)
{
    return osl_ptr(VID_INFO, b, 0);
}

unsigned vid_open(void)
{
    return os_call(VID_OPEN, 0, 0, 0);
}

unsigned vid_openm(unsigned mode)
{
    return os_call(VID_OPEN, mode, 0, 0);
}

unsigned vid_mode(unsigned index, struct vid_mode *b)
{
    b->len = sizeof *b;
    b->index = index;
    return osl_ptr(VID_MODE, b, 0);
}

unsigned vid_screen(unsigned mode, unsigned *was)
{
    return osl_a(VID_SCREEN, mode, was);
}

unsigned vid_close(void)
{
    return os_call(VID_CLOSE, 0, 0, 0);
}

unsigned vid_alloc(struct vid_surface *b, unsigned *surf)
{
    b->len = sizeof *b;
    return osl_ptr(VID_ALLOC, b, surf);
}

unsigned vid_free(unsigned surf)
{
    return os_call(VID_FREE, surf, 0, 0);
}

unsigned vid_map(unsigned surf, void **addr)
{
    struct os_regs r;
    unsigned e = os_call(VID_MAP, surf, 0, &r);

    if (!e && addr)
        *addr = (void *)((unsigned long)r.x << 16 | r.a);
    return e;
}

unsigned vid_unmap(unsigned surf)
{
    return os_call(VID_UNMAP, surf, 0, 0);
}

unsigned osl_range(unsigned fn, unsigned first, unsigned count, const void *buf)
{
    struct vid_range b;

    b.len = sizeof b;
    b.first = first;
    b.count = count;
    b.buf = (void *)buf;
    return osl_ptr(fn, &b, 0);
}

unsigned vid_palset(unsigned first, unsigned count, const uint16_t *rgb)
{
    return osl_range(VID_PALSET, first, count, rgb);
}

unsigned vid_palget(unsigned first, unsigned count, uint16_t *rgb)
{
    return osl_range(VID_PALGET, first, count, rgb);
}

unsigned vid_sprites(unsigned first, unsigned count, const void *entries)
{
    return osl_range(VID_SPRITES, first, count, entries);
}

unsigned vid_layer(struct vid_layer *b)
{
    b->len = sizeof *b;
    return osl_ptr(VID_LAYER, b, 0);
}

unsigned vid_display(struct vid_display *b)
{
    b->len = sizeof *b;
    return osl_ptr(VID_DISPLAY, b, 0);
}

unsigned vid_draw(unsigned op, const void *args, unsigned arglen)
{
    struct vid_draw b;

    b.len = sizeof b;
    b.op = op;
    b.arglen = arglen;
    b.args = args;
    return osl_ptr(VID_DRAW, &b, 0);
}

unsigned vid_fill(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, unsigned value)
{
    uint16_t a[6];

    a[0] = surf;
    a[1] = x;
    a[2] = y;
    a[3] = w;
    a[4] = h;
    a[5] = value;
    return vid_draw(VOP_FILL, a, sizeof a);
}

unsigned vid_vsync(void)
{
    return vid_draw(VOP_VSYNC, 0, 0);
}

/* (S12e) VID_FLOAD: the surface's bytes from offset on, from the file's position. */
unsigned vid_fload(unsigned surf, unsigned file, unsigned long offset, unsigned long length, unsigned long *loaded)
{
    struct vid_fload b;
    unsigned e;

    b.len = sizeof b;
    b.surf = surf;
    b.file = file;
    b.flags = 0;
    b.offset = offset;
    b.length = length;
    e = osl_ptr(VID_FLOAD, &b, 0);
    if (!e && loaded)
        *loaded = b.length;
    return e;
}

/* (2.14, interface 6) VID_WRITE and VID_READ: a rectangle of a surface and the caller's memory, by DMA. */
unsigned osl_rect(unsigned fn, unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, void *buf)
{
    struct vid_rect b;

    b.len = sizeof b;
    b.surf = surf;
    b.flags = 0;
    b.x = x;
    b.y = y;
    b.width = w;
    b.height = h;
    b.buf = buf;
    return osl_ptr(fn, &b, 0);
}

unsigned vid_write(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, const void *buf)
{
    return osl_rect(VID_WRITE, surf, x, y, w, h, (void *)buf);
}

unsigned vid_read(unsigned surf, unsigned x, unsigned y, unsigned w, unsigned h, void *buf)
{
    return osl_rect(VID_READ, surf, x, y, w, h, buf);
}

/* Group $11, sound (S12c: hw/future/s12c-sound.md). */
unsigned snd_info(struct snd_info *b)
{
    return osl_ptr(SND_INFO, b, 0);
}

unsigned snd_open(void)
{
    return os_call(SND_OPEN, 0, 0, 0);
}

unsigned snd_close(void)
{
    return os_call(SND_CLOSE, 0, 0, 0);
}

unsigned snd_load(unsigned op, const void *args, unsigned arglen, const void *data, unsigned long length,
                  unsigned *obj, void *result)
{
    struct snd_load b;
    unsigned e, i;

    b.len = sizeof b;
    b.op = op;
    b.arglen = arglen;
    b.args = args;
    b.data = data;
    b.length = length;
    e = osl_ptr(SND_LOAD, &b, obj);
    if (!e && result)
        for (i = 0; i < sizeof b.result; i++)
            ((uint8_t *)result)[i] = b.result[i];
    return e;
}

unsigned snd_free(unsigned obj)
{
    return os_call(SND_FREE, obj, 0, 0);
}

unsigned snd_cmd(unsigned op, const void *args, unsigned arglen, void *res, unsigned *reslen)
{
    struct snd_cmd b;
    unsigned e;

    b.len = sizeof b;
    b.op = op;
    b.arglen = arglen;
    b.args = args;
    b.res = res;
    b.reslen = (res && reslen) ? *reslen : 0;
    e = osl_ptr(SND_CMD, &b, 0);
    if (!e && reslen)
        *reslen = b.reslen;
    return e;
}

/* (S12e) SND_FLOAD: SND_LOAD's block, its data the file's handle. */
unsigned snd_fload(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length,
                   unsigned *obj, void *result, unsigned long *loaded)
{
    struct snd_load b;
    unsigned e, i;

    b.len = sizeof b;
    b.op = op;
    b.arglen = arglen;
    b.args = args;
    b.data = (const void *)(unsigned long)file;
    b.length = length;
    e = osl_ptr(SND_FLOAD, &b, obj);
    if (!e && result)
        for (i = 0; i < sizeof b.result; i++)
            ((uint8_t *)result)[i] = b.result[i];
    if (!e && loaded)
        *loaded = b.length;
    return e;
}

/* (interface 4, 2.18, oodos issue 285) SND_FLOAD with SLF_NOWAIT: back once the load has begun; its end SEV_LOADED. */
unsigned snd_fstart(unsigned op, const void *args, unsigned arglen, unsigned file, unsigned long length,
                    unsigned *obj, unsigned long *bytes)
{
    struct snd_load b;
    unsigned e;

    b.len = sizeof b;
    b.op = op;
    b.arglen = arglen;
    b.args = args;
    b.data = (const void *)((unsigned long)file | (unsigned long)SLF_NOWAIT << 16);
    b.length = length;
    e = osl_ptr(SND_FLOAD, &b, obj);
    if (!e && bytes)
        *bytes = b.length;
    return e;
}

/* (2.18, oodos issue 284) SND_CMD's STREAM_OPEN, its new stream (A) given back. */
unsigned snd_stream_open(const void *args, unsigned arglen, unsigned *stream)
{
    struct snd_cmd b;

    b.len = sizeof b;
    b.op = SOP_STREAM_OPEN;
    b.arglen = arglen;
    b.args = args;
    b.res = 0;
    b.reslen = 0;
    return osl_ptr(SND_CMD, &b, stream);
}

/* ---- the device groups (S12a: hw/future/s12a-devices.md) ---- */

/* Group $12, input. */
unsigned in_open(unsigned kinds, unsigned flags)
{
    return os_call(IN_OPEN, (kinds & 0xFFu) | (flags & 0xFF00u), 0, 0);
}

unsigned in_close(void)
{
    return os_call(IN_CLOSE, 0, 0, 0);
}

unsigned in_read(struct in_event *buf, unsigned max, unsigned flags, unsigned *done)
{
    struct in_read b;

    b.len = sizeof b;
    b.flags = flags;
    b.buf = buf;
    b.max = max;
    b.done = 0;
    return osl_ptr(IN_READ, &b, done);
}

unsigned in_flush(unsigned *thrown)
{
    struct os_regs r;
    unsigned e = os_call(IN_FLUSH, 0, 0, &r);

    if (!e && thrown)
        *thrown = r.a;
    return e;
}

unsigned in_status(struct in_status *s)
{
    return osl_ptr(IN_STATUS, s, 0);
}

unsigned in_enable(unsigned kinds, unsigned *now)
{
    struct os_regs r;
    unsigned e = os_call(IN_ENABLE, kinds, 0, &r);

    if (!e && now)
        *now = r.a;
    return e;
}

unsigned in_config(struct in_config *c)
{
    c->len = sizeof *c;
    return osl_ptr(IN_CONFIG, c, 0);
}

/* (interface 4) Until an event is queued or ms milliseconds pass: the events waiting, 0 if the time passed. */
unsigned in_wait(unsigned ms, unsigned *waiting)
{
    struct os_regs r;
    unsigned e = os_call(IN_WAIT, ms, 0, &r);

    if (!e && waiting)
        *waiting = r.a;
    return e;
}

/* Group $13, timing. */
unsigned tm_open(unsigned timer)
{
    return os_call(TM_OPEN, timer, 0, 0);
}

unsigned tm_close(unsigned timer)
{
    return os_call(TM_CLOSE, timer, 0, 0);
}

unsigned long tm_ms(void)
{
    struct os_regs r;

    os_call(TM_MS, 0, 0, &r);
    return (unsigned long)r.a | (unsigned long)r.x << 16;
}

unsigned long tm_ticks(void)
{
    struct os_regs r;

    os_call(TM_TICKS, 0, 0, &r);
    return (unsigned long)r.a | (unsigned long)r.x << 16;
}

unsigned tm_sleep(unsigned ms)
{
    return os_call(TM_SLEEP, ms, 0, 0);
}

unsigned tm_info(struct tm_info *t)
{
    return osl_ptr(TM_INFO, t, 0);
}

/* Group $14, serial. */
unsigned sio_open(unsigned port)
{
    return os_call(SIO_OPEN, port, 0, 0);
}

unsigned sio_close(unsigned port)
{
    return os_call(SIO_CLOSE, port, 0, 0);
}

unsigned sio_config(struct sio_config *c)
{
    return osl_ptr(SIO_CONFIG, c, 0);
}

unsigned osl_sio(unsigned fn, unsigned port, const void *buf, unsigned count, unsigned flags, unsigned *done)
{
    struct sio_rw b;

    b.len = sizeof b;
    b.port = port;
    b.flags = flags;
    b.buf = (void *)buf;
    b.count = count;
    b.done = 0;
    return osl_ptr(fn, &b, done);
}

unsigned sio_read(unsigned port, void *buf, unsigned count, unsigned flags, unsigned *done)
{
    return osl_sio(SIO_READ, port, buf, count, flags, done);
}

unsigned sio_write(unsigned port, const void *buf, unsigned count, unsigned *done)
{
    return osl_sio(SIO_WRITE, port, buf, count, 0, done);
}

unsigned sio_status(struct sio_status *s)
{
    return osl_ptr(SIO_STATUS, s, 0);
}

/* ---- the OO-AP, group $15 (OODOS 2.14, oodos issue 13) ---- */

unsigned ap_info(struct ap_info *b)
{
    return osl_ptr(AP_INFO, b, 0);
}

unsigned ap_open(unsigned mode, volatile unsigned char **regs)
{
    struct os_regs r;
    unsigned e = os_call(AP_OPEN, mode, 0, &r);

    if (regs)
        *regs = e ? 0 : (volatile unsigned char *)((unsigned long)r.x << 16 | r.a);
    return e;
}

unsigned ap_close(void)
{
    return os_call(AP_CLOSE, 0, 0, 0);
}

unsigned ap_alloc(struct ap_alloc *b, unsigned *handle)
{
    return osl_ptr(AP_ALLOC, b, handle);
}

unsigned ap_free(unsigned handle)
{
    return os_call(AP_FREE, handle, 0, 0);
}

unsigned ap_write(struct ap_xfer *b)
{
    return osl_ptr(AP_WRITE, b, 0);
}

unsigned ap_read(struct ap_xfer *b)
{
    return osl_ptr(AP_READ, b, 0);
}

unsigned ap_ucload(struct ap_ucload *b)
{
    return osl_ptr(AP_UCLOAD, b, 0);
}

unsigned ap_ucfload(struct ap_ucload *b)
{
    return osl_ptr(AP_UCFLOAD, b, 0);
}

unsigned ap_job(struct ap_job *b, unsigned *running)
{
    return osl_ptr(AP_JOB, b, running);
}

unsigned ap_batch(struct ap_batch *b, unsigned *running)
{
    return osl_ptr(AP_BATCH, b, running);
}

unsigned ap_fload(struct ap_fload *b)
{
    return osl_ptr(AP_FLOAD, b, 0);
}

unsigned ap_prog(struct ap_prog *b)
{
    return osl_ptr(AP_PROG, b, 0);
}

unsigned ap_direct(volatile unsigned char **regs)
{
    struct os_regs r;
    unsigned e = os_call(AP_DIRECT, 0, 0, &r);

    if (regs)
        *regs = e ? 0 : (volatile unsigned char *)((unsigned long)r.x << 16 | r.a);
    return e;
}
