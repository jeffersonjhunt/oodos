/* host_os.c: os.h's file calls on the host (stage S6's tests): each fills the kernel's struct fs_args as kernel/fs.s's
 * fs_h does, with one program's record (its ID 2, as S4's program's), and calls fs.c's fs_call. */
#include <string.h>
#include "fs.h"
#include "host_kio.h"

static uint8_t proc[82];        /* kernel.inc's PR_SIZE */
static struct fs_args args;

void hk_begin(void)
{
    memset(proc, 0, sizeof proc);
    proc[FS_PR_ID] = 2;
    fs_init();
}

void hk_end(void)
{
    memset(&args, 0, sizeof args);
    args.a = 2;
    args.proc = proc;
    fs_end(&args);
}

static unsigned call(unsigned fn, const void *p, unsigned a, uint16_t *ra, uint16_t *rx)
{
    unsigned e;

    memset(&args, 0, sizeof args);
    args.op = (uint16_t)(fn & 0xFFu);
    args.a = (uint16_t)a;
    args.ptr = (void *)p;
    args.proc = proc;
    e = fs_call(&args);
    if (!e) {
        if (ra)
            *ra = args.ra;
        if (rx)
            *rx = args.rx;
    }
    return e;
}

static unsigned ptr_a(unsigned fn, const void *p, unsigned *out)
{
    uint16_t ra = 0;
    unsigned e = call(fn, p, 0, &ra, 0);

    if (!e && out)
        *out = ra;
    return e;
}

unsigned fs_mount(struct fs_mount *b, unsigned *vol)
{
    b->len = sizeof *b;
    return ptr_a(FS_MOUNT, b, vol);
}

unsigned fs_unmount(const char *name) { return ptr_a(FS_UNMOUNT, name, 0); }

unsigned fs_volinfo(struct fs_volinfo *b)
{
    b->len = sizeof *b;
    return ptr_a(FS_VOLINFO, b, 0);
}

unsigned fs_sync(void) { return call(FS_SYNC, 0, 0, 0, 0); }

unsigned fs_open(const char *path, unsigned mode, unsigned *handle)
{
    struct fs_open b;

    b.len = sizeof b;
    b.mode = (uint16_t)mode;
    b.path = path;
    return ptr_a(FS_OPEN, &b, handle);
}

unsigned fs_close(unsigned handle) { return call(FS_CLOSE, 0, handle, 0, 0); }

static unsigned rw(unsigned fn, unsigned handle, const void *buf, unsigned count, unsigned *done)
{
    struct fs_rw b;
    unsigned e;

    b.len = sizeof b;
    b.handle = (uint16_t)handle;
    b.buf = (void *)buf;
    b.count = (uint16_t)count;
    b.done = 0;
    e = ptr_a(fn, &b, 0);
    if (done)
        *done = b.done;
    return e;
}

unsigned fs_read(unsigned handle, void *buf, unsigned count, unsigned *done)
{
    return rw(FS_READ, handle, buf, count, done);
}

unsigned fs_write(unsigned handle, const void *buf, unsigned count, unsigned *done)
{
    return rw(FS_WRITE, handle, buf, count, done);
}

unsigned fs_seek(unsigned handle, long offset, unsigned whence, unsigned long *pos)
{
    struct fs_seek b;
    uint16_t ra = 0, rx = 0;
    unsigned e;

    b.len = sizeof b;
    b.handle = (uint16_t)handle;
    b.offset = (int32_t)offset;
    b.whence = (uint16_t)whence;
    e = call(FS_SEEK, &b, 0, &ra, &rx);
    if (!e && pos)
        *pos = (unsigned long)ra | (unsigned long)rx << 16;
    return e;
}

unsigned fs_truncate(unsigned handle, unsigned long length)
{
    struct fs_trunc b;

    b.len = sizeof b;
    b.handle = (uint16_t)handle;
    b.length = (uint32_t)length;
    return ptr_a(FS_TRUNCATE, &b, 0);
}

unsigned fs_info(struct fs_info *b) { return ptr_a(FS_INFO, b, 0); }
unsigned fs_setinfo(struct fs_info *b) { return ptr_a(FS_SETINFO, b, 0); }
unsigned fs_readdir(struct fs_info *b) { return ptr_a(FS_READDIR, b, 0); }
unsigned fs_mkdir(const char *path) { return ptr_a(FS_MKDIR, path, 0); }
unsigned fs_delete(const char *path) { return ptr_a(FS_DELETE, path, 0); }

unsigned fs_rename(const char *from, const char *to)
{
    struct fs_rename b;

    b.len = sizeof b;
    b.reserved = 0;
    b.from = from;
    b.to = to;
    return ptr_a(FS_RENAME, &b, 0);
}

unsigned fs_chdir(const char *path) { return ptr_a(FS_CHDIR, path, 0); }
unsigned fs_aget(struct fs_attr *b) { return ptr_a(FS_AGET, b, 0); }
unsigned fs_aset(struct fs_attr *b) { return ptr_a(FS_ASET, b, 0); }
unsigned fs_adel(struct fs_attr *b) { return ptr_a(FS_ADEL, b, 0); }
unsigned fs_anext(struct fs_attr *b) { return ptr_a(FS_ANEXT, b, 0); }
