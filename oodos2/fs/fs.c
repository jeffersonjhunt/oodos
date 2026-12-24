/* fs.c: OODOS 2.x's file group, $03, over liboofs (stage S6; hw/future/s6-oofs.md; D1, D6; fs.md).
 *
 * Volumes: an OOFS volume on a block unit, the whole card (unit 0) or an image file on the card's FAT volume (units
 * 1-7, mounted by the card), named as D6 has them ("WORK:"). Each mounted volume has a liboofs context and its two
 * node buffers in a run of pages the kernel gives (kp_alloc), and a struct oofs_dev whose callbacks are the block
 * layer's far entries (S5), so every sector goes through the sector cache and OOFS's barrier is the cache's.
 *
 * Paths (D6): "VOL:/a/b" from the volume's root; "VOL:a/b" from the program's current folder if VOL is its current
 * volume, else from the root; "/a/b" from the current volume's root; "a/b" from the current folder; "." and ".."
 * as Linux reads them; "VOL:" alone the volume's root or current folder, as before. The current volume and folder
 * are the process record's (PR_VOLUME, PR_FOLDER), set by FS_CHDIR.
 *
 * Handles: FS_HANDLES of them for every program together, each tagged with the processes that use it (a bit for each
 * ID): the one that opened it and, (P8: hw/future/sched.md, section 7) when it is a stream of a process that starts
 * another (PROC_RUN, PROC_START), the one started. Each is done with it at its FS_CLOSE or its end (fs_end), and the
 * last closes it. A handle holds a file's ID, never a pointer into the volume, so a
 * rename or move between calls changes nothing for it (liboofs finds the record by ID each call).
 *
 * Streams (hw/future/redir-buffer.md): console output to a file gathers in its handle's buffer, written by one
 * oofs_write when it is full and before anything else uses the file (hflush, settle).
 *
 * Errors: liboofs's codes mapped once into D1's set (fs_err), the block layer's K_E_ codes too (kerr_map), since a
 * callback can only say OOFS_EIO: it keeps the kernel's code in the volume, and a card change (K_E_CHANGED, or no
 * card at all) drops the volume, its handles answering E_CHANGED from then on.
 *
 * CP/M volumes (stage S9, hw/future/s9-cpm.md): a CP/M image file mounted one user area at a time (FSM_CPM), by
 * cpm.c's driver. Mounts of one image share one instance (struct cinst: its unit, its struct cpm, its directory),
 * made by the first mount and dropped by the last unmount. The calls dispatch by the volume: vl->ci is the instance
 * on a CP/M volume, 0 on an OOFS one; what a CP/M volume can't do (a folder, an attribute item but CPMF) is
 * E_UNSUPP, the one error for it. The walk is the same for both: vget and vlookup give a CP/M file as liboofs's
 * entry, in a root folder that holds every file of the user.
 *
 * int is 16 bits on the OO-2 (D2). */
#include <string.h>
#include "oofs.h"
#include "fs.h"
#include "cpm.h"

#define PATH_MAX_       511u            /* a path's bytes at most */
#define WRITER          "OOD2"          /* the header's writer field: OODOS 2.x */
#define NODE_BYTES      OOFS_NODE_MAX   /* each node buffer: any volume's nodes fit */
#define FORMAT_MAX      15u             /* a CP/M format's name, as FS_MOUNT takes it */

/* A block unit as the device callbacks reach it: its number, the K_E_ code a callback last met (0 none), and the
 * request they fill. An OOFS volume has its own; a CP/M image's instance has one for all its mounts. */
struct kdev {
    uint8_t unit, pad;
    uint16_t kerr;
    struct kio_req req;
};

/* A CP/M image's instance (S9): one for all its mounts. */
struct cinst {
    uint8_t used, refs, fmt, ro;        /* refs: the volumes on it; ro: its unit mounted read-only */
    char path[64];                      /* the image file's path on the card */
    struct kdev kd;
    struct oofs_dev dev;
    struct cpm *c;                      /* kp_alloc's run */
    uint8_t *dir;                       /* another: the directory, within one bank */
};

struct vol {
    uint8_t used, unit, flags, gen;     /* flags: FSV_ */
    uint8_t slot, user;                 /* its own index; a CP/M volume's user area */
    struct kdev *kp;                    /* &kd, or a CP/M volume's instance's */
    struct cinst *ci;                   /* a CP/M volume's instance, 0 for OOFS */
    char name[FS_VOLNAME_MAX + 1];
    char path[64];                      /* the image file's path on the card ("" for the card) */
    struct oofs *v;                     /* in mem, after the node buffers */
    uint8_t *mem;                       /* the run kp_alloc gave */
    struct oofs_dev dev;
    struct kdev kd;
};

struct handle {
    uint8_t used, vol, gen;             /* vol: the slot; gen: the volume's generation at the open */
    uint8_t users[FS_PROCS / 8];        /* the processes that use it: ID n is bit (n - 1) & 7 of byte (n - 1) >> 3 */
    uint8_t mode, kind, lost, begun;    /* kind: FSK_; lost: its volume was dropped (a card change); begun: readdir */
    struct oofs_file f;                 /* a file's ID, its stream's length, the fork */
    uint32_t id;                        /* the file's or folder's ID */
    uint32_t pos;
    uint8_t last_len;                   /* readdir: the last name given */
    uint8_t last[OOFS_NAME_MAX];
    uint8_t *buf;                       /* a stream's buffer, kp_alloc's; 0 none */
    uint16_t cap, unit;                 /*   its bytes; what a full one's write ends on a multiple of in the file */
    uint16_t n, lim;                    /*   the bytes waiting, for the file at pos; and when they are written */
    uint16_t bad;                       /* a stream's bytes were lost or refused, by this error: it takes no more */
};

static struct vol vols[FS_VOLUMES];
static struct handle hs[FS_HANDLES];
static struct cinst cis[FS_VOLUMES];

#define OUTBUF_DEF      4096u           /* the buffer's size until PROC_OUTBUF sets it */
static uint16_t outbuf;                 /* the size buffers are made with, 0 none */
static uint8_t pend[FS_HANDLES];        /* the handles (from 0) with bytes waiting, */
static uint8_t npend;                   /*   this many */

/* The call's state: one call at a time (the kernel is single-threaded), so these are static, not on the stack. */
static struct fs_args *ca;              /* the call */
static uint8_t pbuf[PATH_MAX_ + 1];     /* a path, copied from the caller */
static uint8_t pbuf2[PATH_MAX_ + 1];
static uint8_t fmtbuf[FORMAT_MAX + 1];  /* FS_MOUNT's CP/M format name */
static struct oofs_entry ent, ent2;
static union {
    struct fs_mount mt;
    struct fs_volinfo vi;
    struct fs_open op;
    struct fs_rw rw;
    struct fs_seek sk;
    struct fs_trunc tr;
    struct fs_info fi;
    struct fs_rename rn;
    struct fs_attr at;
    struct proc_stdio si;
    struct proc_path pp;
} blk;

/* A path walked: its volume, the folder its last name is in, that name, and the entry if it is there. */
struct walk {
    struct vol *vl;
    uint8_t slot;
    uint32_t folder;                    /* the last name's folder (or the entry's own parent) */
    const uint8_t *leaf;                /* the last name, 0 if the path names a folder by itself ("VOL:", "/", "..") */
    uint16_t leaf_len;
    int found;                          /* 1: e is the entry the path names */
};
static struct walk w1, w2;

/* ---- errors ---- */

static unsigned kerr_map(unsigned k)
{
    switch (k) {
    case K_E_NOMEM:    return E_NOMEM;
    case K_E_NOTFOUND: return E_NOTFOUND;
    case K_E_NOMEDIA:  return E_NOMEDIA;
    case K_E_WPROT:    return E_WPROT;
    case K_E_CHANGED:  return E_CHANGED;
    default:           return E_IO;
    }
}

static void vol_drop(struct vol *vl);
static void settle_vol(const struct vol *vl);

/* liboofs's error on volume vl, in D1's set; a card change (or the card gone) drops the volume. */
static unsigned fs_err(struct vol *vl, int err)
{
    unsigned k;

    switch (err) {
    case OOFS_OK:        return 0;
    case OOFS_EIO:
        k = vl ? vl->kp->kerr : 0;
        if (k == K_E_CHANGED || k == K_E_NOMEDIA)
            vol_drop(vl);
        return k ? kerr_map(k) : E_IO;
    case OOFS_ENOTOOFS:
    case OOFS_EVERSION:  return E_BADFS;
    case OOFS_ECORRUPT:
    case OOFS_EDAMAGED:  return E_DAMAGED;
    case OOFS_ENOSPC:    return E_NOSPACE;
    case OOFS_EROFS:     return E_WPROT;
    case OOFS_EBUSY:
    case OOFS_EAGAIN:    return E_BUSY;
    case OOFS_ENAME:     return E_BADNAME;
    case OOFS_ENOENT:    return E_NOTFOUND;
    case OOFS_EEXIST:    return E_EXISTS;
    case OOFS_ENOTEMPTY: return E_NOTEMPTY;
    case OOFS_ENOTDIR:   return E_NOTDIR;
    case OOFS_EISDIR:    return E_ISDIR;
    case CPM_EUNSUPP:    return E_UNSUPP;
    default:             return E_BADARG;  /* OOFS_EINVAL, OOFS_ERANGE, OOFS_EFBIG */
    }
}

/* ---- the block device: liboofs's (and cpm.c's) callbacks over the kernel's far entries ---- */

static int dev_io(struct kdev *kd, unsigned (*fn)(struct kio_req *), uint32_t lba, uint32_t count, void *buf)
{
    struct kio_req *r = &kd->req;
    unsigned n, k;

    while (count) {
        n = count > KIO_MAX ? KIO_MAX : (unsigned)count;
        memset(r, 0, sizeof *r);
        r->unit = kd->unit;
        r->lba = lba;
        r->count = (uint16_t)n;
        r->buf = buf;
        k = fn(r);
        if (k) {
            kd->kerr = (uint16_t)k;
            return OOFS_EIO;
        }
        lba += n;
        count -= n;
        buf = (uint8_t *)buf + (uint32_t)n * OOFS_SECTOR;
    }
    return OOFS_OK;
}

static int dev_read(void *user, uint32_t lba, uint32_t count, void *buf)
{
    return dev_io((struct kdev *)user, kb_read, lba, count, buf);
}

static int dev_write(void *user, uint32_t lba, uint32_t count, const void *buf)
{
    return dev_io((struct kdev *)user, kb_write, lba, count, (void *)buf);
}

static int dev_barrier(void *user)
{
    struct kdev *kd = (struct kdev *)user;
    unsigned k;

    memset(&kd->req, 0, sizeof kd->req);
    kd->req.unit = kd->unit;
    k = kb_barrier(&kd->req);
    if (k) {
        kd->kerr = (uint16_t)k;
        return OOFS_EIO;
    }
    return OOFS_OK;
}

/* A call on an OOFS volume begins: 0, or the error if its card was changed or taken out. liboofs may answer a call from
 * what it remembers (oofs.h) without a read, which is what would have found that out. */
static unsigned vol_here(struct vol *vl)
{
    struct kdev *kd = vl->kp;
    unsigned k;

    kd->kerr = 0;
    if (vl->ci)
        return 0;
    memset(&kd->req, 0, sizeof kd->req);
    kd->req.unit = kd->unit;
    k = kb_info(&kd->req);
    if (!k)
        return 0;
    kd->kerr = (uint16_t)k;
    return fs_err(vl, OOFS_EIO);
}

static void dev_setup(struct oofs_dev *dev, struct kdev *kd, uint32_t sectors)
{
    dev->user = kd;
    dev->read = dev_read;
    dev->write = dev_write;
    dev->barrier = dev_barrier;
    dev->sectors = sectors;
}

/* ---- the caller's memory ---- */

/* 1 if n bytes at p would cross a bank: the 65C816's pointers wrap within one (D2). On the 65C816 only
 * (oocc's large model: hw/future/d2-switch.md, section 3); the host build's pointers aren't the OO-2's, so there it
 * never crosses. */
static int crosses(const void *p, uint32_t n)
{
#if defined(__OOCC_LARGE__)
    uint32_t a = (uint32_t)p;
    return n != 0 && (uint32_t)(uint16_t)a + n > 0x10000UL;
#else
    (void)p;
    (void)n;
    return 0;
#endif
}

/* The caller's block at ca->ptr into dst (size bytes): its length word first, at least min; the bytes it doesn't
 * have are 0. 0 or E_BADARG. */
static unsigned get_block(void *dst, uint16_t size, uint16_t min)
{
    const uint8_t *p = (const uint8_t *)ca->ptr;
    uint16_t len;

    memset(dst, 0, size);
    if (!p || crosses(p, 2))
        return E_BADARG;
    len = (uint16_t)(p[0] | p[1] << 8);
    if (len < min || len < 2)
        return E_BADARG;
    if (len > size)
        len = size;
    if (crosses(p, len))
        return E_BADARG;
    memcpy(dst, p, len);
    return 0;
}

/* src (size bytes) back into the caller's block, as much as its length word allows; that word set to the bytes
 * filled. */
static void put_block(void *src, uint16_t size)
{
    uint8_t *p = (uint8_t *)ca->ptr;
    uint16_t len = (uint16_t)(p[0] | p[1] << 8);

    if (len > size)
        len = size;
    memcpy(p + 2, (uint8_t *)src + 2, len - 2);
    p[0] = (uint8_t)len;
    p[1] = (uint8_t)(len >> 8);
}

/* The caller's 0-ended string at s into buf (max bytes at most). Its length, or -1 if longer, or crossing a bank. */
static int get_str(const char *s, uint8_t *buf, uint16_t max)
{
    const uint8_t *p = (const uint8_t *)s;
    uint16_t i;

    if (!p)
        return -1;
    for (i = 0; i <= max; i++) {
        if (crosses(p, (uint32_t)i + 1))
            return -1;
        buf[i] = p[i];
        if (!p[i])
            return (int)i;
    }
    return -1;
}

/* ---- volumes ---- */

static int ascii_eq(const char *a, const uint8_t *b, uint16_t n)
{
    uint16_t i;
    uint8_t x, y;

    for (i = 0; i < n; i++) {
        x = (uint8_t)a[i];
        y = b[i];
        if (x >= 'a' && x <= 'z')
            x = (uint8_t)(x - 32);
        if (y >= 'a' && y <= 'z')
            y = (uint8_t)(y - 32);
        if (x != y || !x)
            return 0;
    }
    return a[n] == 0;
}

/* A volume's name: 1 to FS_VOLNAME_MAX characters, each $21-$7E but ':' and '/'. */
static int volname_ok(const uint8_t *s, uint16_t n)
{
    uint16_t i;

    if (n < 1 || n > FS_VOLNAME_MAX)
        return 0;
    for (i = 0; i < n; i++)
        if (s[i] < 0x21 || s[i] > 0x7E || s[i] == ':' || s[i] == '/')
            return 0;
    return 1;
}

static struct vol *vol_named(const uint8_t *s, uint16_t n, uint8_t *slot)
{
    uint8_t i;

    for (i = 0; i < FS_VOLUMES; i++)
        if (vols[i].used && ascii_eq(vols[i].name, s, n)) {
            if (slot)
                *slot = i;
            return &vols[i];
        }
    return 0;
}

static unsigned vol_pages(void)
{
    return (unsigned)((2UL * NODE_BYTES + sizeof(struct oofs) + 255u) / 256u);
}

/* The unit's image unmounted, after a mount that went wrong. */
static void unit_release(uint8_t unit)
{
    struct kio_req r;

    if (unit == 0)
        return;
    memset(&r, 0, sizeof r);
    r.unit = unit;
    kb_unmount(&r);
}

/* A CP/M instance's memory freed, and the instance with it; its unit unmounted too unless the card forgot it. */
static void inst_free(struct cinst *ci, int release)
{
    if (ci->dir)
        kp_free(ci->dir);
    if (ci->c)
        kp_free(ci->c);
    if (release)
        unit_release(ci->kd.unit);
    memset(ci, 0, sizeof *ci);
}

/* hd's waiting bytes no longer waiting, whatever becomes of them: how many. */
static uint16_t unpend(struct handle *hd)
{
    uint16_t n = hd->n;
    uint8_t i;

    hd->n = 0;
    for (i = 0; n && i < npend; i++)
        if (&hs[pend[i]] == hd) {
            pend[i] = pend[--npend];
            break;
        }
    return n;
}

/* Volume vl gone: its handles lost, its memory freed, its instance's count down (the instance itself is the
 * caller's). */
static void vol_forget(struct vol *vl)
{
    uint8_t i, slot = vl->slot;

    for (i = 0; i < FS_HANDLES; i++)
        if (hs[i].used && hs[i].vol == slot && hs[i].gen == vl->gen) {
            hs[i].lost = 1;
            if (unpend(&hs[i]))
                hs[i].bad = E_CHANGED;
        }
    if (vl->mem)
        kp_free(vl->mem);
    if (vl->ci)
        vl->ci->refs--;
    vl->mem = 0;
    vl->v = 0;
    vl->ci = 0;
    vl->used = 0;
    vl->gen++;
}

/* Forget volume vl without writing it (a card change: what was cached is gone). On a CP/M image, every mount of it
 * goes too: they shared what was cached. The card forgot its image units itself. */
static void vol_drop(struct vol *vl)
{
    struct cinst *ci = vl->ci;
    uint8_t i;

    if (!ci) {
        vol_forget(vl);
        return;
    }
    for (i = 0; i < FS_VOLUMES; i++)
        if (vols[i].used && vols[i].ci == ci)
            vol_forget(&vols[i]);
    inst_free(ci, 0);
}

/* liboofs's clock (s-rtc.md): the kernel's time of day, local, as the real-time clock keeps it; user is clk, the
 * record it comes in. No time (the clock LOST, or not answering): an error, and liboofs writes the dates as 0, as
 * before the clock (S6's P6). */
static struct os_time clk;

static int fs_clock(void *user, struct oofs_tm *tm)
{
    struct os_time *t = (struct os_time *)user;

    memset(t, 0, sizeof *t);
    t->len = sizeof *t;
    if (kt_time(t))
        return OOFS_EIO;
    tm->year = t->year;
    tm->month = t->month;
    tm->day = t->day;
    tm->hour = t->hour;
    tm->minute = t->minute;
    tm->second = t->second;
    return 0;
}

/* A CP/M image's instance, or a new one (S9): the image at pbuf (n bytes) mounted as a unit, its format found
 * (fmtname, fl bytes, or by the image's size), its directory read. *ci it; 0 or the error. A mount of an image
 * already mounted shares its instance: a different format named is E_BUSY, read-write on one whose unit is
 * read-only E_WPROT. */
static unsigned inst_get(uint16_t n, const uint8_t *fmtname, int fl, uint16_t flags, uint8_t used_units,
                         struct cinst **out)
{
    struct cinst *ci = 0;
    struct kio_req r;
    uint8_t i, unit;
    int fmt = -1, err;
    unsigned k, e;

    if (fl >= 0) {
        fmt = cpm_format_by_name(fmtname, (uint16_t)fl);
        if (fmt < 0)
            return E_BADARG;
    }
    for (i = 0; i < FS_VOLUMES; i++)
        if (cis[i].used && ascii_eq(cis[i].path, pbuf, n)) {
            ci = &cis[i];
            if (fmt >= 0 && fmt != ci->fmt)
                return E_BUSY;
            if (ci->ro && !(flags & FSM_RDONLY))
                return E_WPROT;
            *out = ci;
            return 0;
        }
    for (i = 0; i < FS_VOLUMES && cis[i].used; i++)
        ;
    if (i == FS_VOLUMES)
        return E_FULL;
    ci = &cis[i];
    for (unit = 1; unit < 8 && (used_units & 1u << unit); unit++)
        ;
    if (unit == 8)
        return E_FULL;
    memset(&r, 0, sizeof r);
    r.unit = unit;
    r.flags = (uint8_t)((flags & FSM_RDONLY) ? KIO_RO : 0);
    r.buf = pbuf;
    k = kb_mount(&r);
    if (k == K_E_CHANGED)
        k = kb_mount(&r);
    if (k)
        return kerr_map(k);
    memset(&r, 0, sizeof r);
    r.unit = unit;
    k = kb_info(&r);
    if (k == K_E_CHANGED)
        k = kb_info(&r);
    if (k) {
        unit_release(unit);
        return kerr_map(k);
    }
    if ((r.flags & KIO_RO) && !(flags & FSM_RDONLY)) {
        unit_release(unit);
        return E_WPROT;
    }
    if (fmt < 0)
        fmt = cpm_format_by_size(r.lba);
    if (fmt < 0 || r.lba < cpm_formats[fmt].sectors) {     /* no format that size, or an image short of the named */
        unit_release(unit);
        return E_BADFS;
    }
    memset(ci, 0, sizeof *ci);
    ci->kd.unit = unit;
    ci->fmt = (uint8_t)fmt;
    ci->ro = (uint8_t)((flags & FSM_RDONLY) != 0);
    memcpy(ci->path, pbuf, (size_t)n + 1);
    dev_setup(&ci->dev, &ci->kd, r.lba);
    ci->c = (struct cpm *)kp_alloc((unsigned)((sizeof(struct cpm) + 255u) / 256u));
    ci->dir = (uint8_t *)kp_alloc((unsigned)((cpm_dir_bytes(fmt) + 255u) / 256u));
    if (!ci->c || !ci->dir) {
        inst_free(ci, 1);
        return E_NOMEM;
    }
    err = cpm_mount(ci->c, fmt, &ci->dev, ci->dir, fs_clock, &clk, ci->ro);
    if (err) {
        e = err == OOFS_EIO && ci->kd.kerr ? kerr_map(ci->kd.kerr) : fs_err(0, err);
        inst_free(ci, 1);
        return e;
    }
    ci->used = 1;
    *out = ci;
    return 0;
}

/* FS_MOUNT: a volume mounted; A its number. */
static unsigned op_mount(void)
{
    struct fs_mount *b = &blk.mt;
    struct vol *vl;
    struct cinst *ci = 0;
    struct kio_req r;
    uint8_t slot, unit, i, used_units = 0;
    int n = 0, nn = -1, fl = -1, err;
    unsigned k, e;

    if ((e = get_block(b, sizeof *b, 4)) != 0)
        return e;
    if ((b->flags & ~(FSM_RDONLY | FSM_CARD | FSM_CPM)) || (b->flags & (FSM_CARD | FSM_CPM)) == (FSM_CARD | FSM_CPM))
        return E_BADARG;
    if (b->flags & FSM_CPM) {
        if (b->user > 15u)
            return E_BADARG;
        if (b->format) {
            fl = get_str(b->format, fmtbuf, FORMAT_MAX);
            if (fl < 1)
                return E_BADARG;
        }
    }
    if (b->name) {
        nn = get_str(b->name, pbuf2, FS_VOLNAME_MAX);
        if (nn < 0 || !volname_ok(pbuf2, (uint16_t)nn))
            return E_BADNAME;
        if (vol_named(pbuf2, (uint16_t)nn, 0))
            return E_EXISTS;
    }
    for (slot = 0; slot < FS_VOLUMES && vols[slot].used; slot++)
        ;
    if (slot == FS_VOLUMES)
        return E_FULL;
    for (i = 0; i < FS_VOLUMES; i++)
        if (vols[i].used)
            used_units = (uint8_t)(used_units | 1u << vols[i].unit);
    vl = &vols[slot];
    vl->slot = slot;
    if (b->flags & FSM_CARD) {
        if (used_units & 1u)
            return E_BUSY;
        unit = 0;
        pbuf[0] = 0;
    } else {
        n = get_str(b->path, pbuf, sizeof vl->path - 1);
        if (n < 1)
            return E_BADNAME;
        for (i = 0; i < FS_VOLUMES; i++)       /* an image is OOFS's or CP/M's, and a user area mounted once */
            if (vols[i].used && vols[i].unit && ascii_eq(vols[i].path, pbuf, (uint16_t)n)
                && (!(b->flags & FSM_CPM) || !vols[i].ci || vols[i].user == b->user))
                return E_BUSY;
        if (b->flags & FSM_CPM) {
            if ((e = inst_get((uint16_t)n, fmtbuf, fl, b->flags, used_units, &ci)) != 0)
                return e;
            if (nn < 0) {               /* no name given: the label's, if it is one D6's rules take */
                cpm_label(ci->c, (char *)pbuf2);
                nn = (int)strlen((char *)pbuf2);
                e = !volname_ok(pbuf2, (uint16_t)nn) ? E_BADNAME : vol_named(pbuf2, (uint16_t)nn, 0) ? E_EXISTS : 0;
                if (e) {
                    if (!ci->refs)
                        inst_free(ci, 1);
                    return e;
                }
            }
            ci->refs++;
            vl->ci = ci;
            vl->kp = &ci->kd;
            vl->unit = ci->kd.unit;
            vl->user = (uint8_t)b->user;
            vl->mem = 0;
            vl->v = 0;
            vl->flags = (uint8_t)(((b->flags & FSM_RDONLY) ? FSV_RDONLY : 0) | FSV_CPM);
            memcpy(vl->path, pbuf, (size_t)n + 1);
            memcpy(vl->name, pbuf2, (size_t)nn);
            vl->name[nn] = 0;
            vl->used = 1;
            vl->gen++;
            ca->ra = slot;
            return 0;
        }
        for (unit = 1; unit < 8 && (used_units & 1u << unit); unit++)
            ;
        if (unit == 8)
            return E_FULL;
        memset(&r, 0, sizeof r);
        r.unit = unit;
        r.flags = (uint8_t)((b->flags & FSM_RDONLY) ? KIO_RO : 0);
        r.buf = pbuf;
        k = kb_mount(&r);
        if (k == K_E_CHANGED)               /* a card change not yet seen by this unit: spent, so again */
            k = kb_mount(&r);
        if (k)
            return kerr_map(k);
    }
    memset(&r, 0, sizeof r);
    r.unit = unit;
    k = kb_info(&r);
    if (k == K_E_CHANGED)
        k = kb_info(&r);
    if (k) {
        unit_release(unit);
        return kerr_map(k);
    }
    if ((r.flags & KIO_RO) && !(b->flags & FSM_RDONLY)) {
        unit_release(unit);
        return E_WPROT;
    }
    vl->mem = (uint8_t *)kp_alloc(vol_pages());
    if (!vl->mem) {
        unit_release(unit);
        return E_NOMEM;
    }
    vl->v = (struct oofs *)(vl->mem + 2UL * NODE_BYTES);
    vl->unit = unit;
    vl->ci = 0;
    vl->user = 0;
    vl->kp = &vl->kd;
    vl->kd.unit = unit;
    vl->kd.kerr = 0;
    vl->flags = (uint8_t)(((b->flags & FSM_RDONLY) ? FSV_RDONLY : 0) | (unit ? 0 : FSV_CARD));
    memcpy(vl->path, pbuf, (size_t)n + 1);
    dev_setup(&vl->dev, &vl->kd, r.lba);
    oofs_init(vl->v, &vl->dev, fs_clock, &clk, vl->mem, NODE_BYTES);
    memcpy(vl->v->writer, WRITER, 4);
    err = oofs_mount(vl->v, (uint8_t)((b->flags & FSM_RDONLY) ? OOFS_MOUNT_RDONLY : 0));
    if (err) {
        e = fs_err(0, err);
        if (err == OOFS_EIO && vl->kd.kerr)
            e = kerr_map(vl->kd.kerr);
        kp_free(vl->mem);
        vl->mem = 0;
        vl->v = 0;
        unit_release(unit);
        return e;
    }
    if (nn < 0) {                       /* no name given: the volume's own, if it is one D6's rules take */
        nn = vl->v->hdr.name_length;
        memcpy(pbuf2, vl->v->hdr.name, (size_t)nn);
        e = !volname_ok(pbuf2, (uint16_t)nn) ? E_BADNAME : vol_named(pbuf2, (uint16_t)nn, 0) ? E_EXISTS : 0;
        if (e) {
            oofs_unmount(vl->v);
            kp_free(vl->mem);
            vl->mem = 0;
            vl->v = 0;
            unit_release(unit);
            return e;
        }
    }
    memcpy(vl->name, pbuf2, (size_t)nn);
    vl->name[nn] = 0;
    vl->used = 1;
    vl->gen++;
    ca->ra = slot;
    return 0;
}

/* FS_UNMOUNT: the volume named at A/Y ("WORK" or "WORK:"), written and detached. */
static unsigned op_unmount(void)
{
    struct vol *vl;
    struct cinst *ci;
    uint8_t slot, i;
    int n = get_str((const char *)ca->ptr, pbuf, FS_VOLNAME_MAX + 1);
    int err;

    if (n > 0 && pbuf[n - 1] == ':')
        n--;
    if (n < 1)
        return E_BADNAME;
    vl = vol_named(pbuf, (uint16_t)n, &slot);
    if (!vl)
        return E_NOTFOUND;
    for (i = 0; i < FS_HANDLES; i++)
        if (hs[i].used && !hs[i].lost && hs[i].vol == slot && hs[i].gen == vl->gen)
            return E_BUSY;
    vl->kp->kerr = 0;
    if (vl->ci) {                       /* a CP/M volume: the instance written; it goes with its last mount */
        err = vl->ci->ro ? OOFS_OK : cpm_sync(vl->ci->c);
        if (err == OOFS_EIO && vl->kp->kerr == K_E_WPROT) {
            vol_drop(vl);               /* the image's every mount, as an OOFS volume's below */
            return E_WPROT;
        }
        if (err)
            return fs_err(vl, err);
        ci = vl->ci;
        vol_forget(vl);
        if (!ci->refs)
            inst_free(ci, 1);
        return 0;
    }
    err = oofs_unmount(vl->v);
    if (err == OOFS_EIO && vl->kp->kerr == K_E_WPROT) {
        /* The card was write-protected under cached writes (s-rtc.md, S5's open point): the block layer dropped them
         * and made the unit read-only, so nothing more of the volume can be written. It goes as after a card change,
         * its image unmounted from the card; E_WPROT says what was lost. */
        unit_release(vl->unit);
        vol_drop(vl);
        return E_WPROT;
    }
    if (err)                            /* still mounted, unless the error was a card change (dropped) */
        return fs_err(vl, err);
    unit_release(vl->unit);
    kp_free(vl->mem);
    vl->mem = 0;
    vl->v = 0;
    vl->used = 0;
    vl->gen++;
    return 0;
}

/* FS_VOLINFO: the nth mounted volume. */
static unsigned op_volinfo(void)
{
    struct fs_volinfo *b = &blk.vi;
    struct vol *vl = 0;
    struct cpm *c;
    uint8_t i, n;
    unsigned e;

    if ((e = get_block(b, sizeof *b, 4)) != 0)
        return e;
    for (i = 0, n = 0; i < FS_VOLUMES; i++)
        if (vols[i].used && n++ == b->index) {
            vl = &vols[i];
            break;
        }
    if (vl && npend)
        settle_vol(vl);
    if (!vl || !vl->used)
        return E_NOTFOUND;
    b->flags = vl->flags;
    b->unit = vl->unit;
    memcpy(b->name, vl->name, sizeof b->name);
    if (vl->ci) {
        c = vl->ci->c;
        b->blocks = (uint32_t)c->f->dsm + 1u;
        b->free = c->nfree;
        b->block_size = c->f->bls;
        b->files = cpm_files(c, vl->user);
        b->change = c->change;
        cpm_label(c, b->label);
        b->user = vl->user;
        strcpy(b->format, c->f->name);
        put_block(b, sizeof *b);
        ca->ra = i;
        return 0;
    }
    b->blocks = vl->v->hdr.total_blocks;
    b->free = vl->v->hdr.free_blocks;
    b->block_size = (uint32_t)1 << vl->v->hdr.block_shift;
    b->files = vl->v->hdr.file_count;
    b->folders = vl->v->hdr.folder_count;
    b->change = vl->v->hdr.change;
    memcpy(b->name, vl->name, sizeof b->name);
    memset(b->label, 0, sizeof b->label);
    memcpy(b->label, vl->v->hdr.name, vl->v->hdr.name_length);
    put_block(b, sizeof *b);
    ca->ra = i;
    return 0;
}

/* Every read-write volume synced: a barrier after each one's last change. The first error. */
static unsigned sync_all(void)
{
    unsigned e, first = 0;
    uint8_t i;

    for (i = 0; i < FS_VOLUMES; i++)
        if (vols[i].used && !(vols[i].flags & FSV_RDONLY)) {
            vols[i].kp->kerr = 0;
            e = fs_err(&vols[i], vols[i].ci ? (vols[i].ci->ro ? OOFS_OK : cpm_sync(vols[i].ci->c))
                                            : oofs_sync(vols[i].v));
            if (e && !first)
                first = e;
        }
    return first;
}

/* ---- the calls on a volume, OOFS's or CP/M's (S9) ---- */

static int vget(struct vol *vl, uint32_t id, struct oofs_entry *e)
{
    return vl->ci ? cpm_get(vl->ci->c, vl->user, id, e) : oofs_get(vl->v, id, e);
}

static int vlookup(struct vol *vl, uint32_t folder, const uint8_t *name, uint16_t len, struct oofs_entry *e)
{
    if (!vl->ci)
        return oofs_lookup(vl->v, folder, name, len, e);
    return folder == OOFS_ID_ROOT ? cpm_lookup(vl->ci->c, vl->user, name, len, e) : OOFS_ENOTDIR;
}

/* n bytes at buf to hd's file at its position, which moves past those written (*done). */
static int vwrite(struct vol *vl, struct handle *hd, const void *buf, uint16_t n, uint32_t *done)
{
    int err;

    *done = 0;
    if (vl->ci)
        err = cpm_write(vl->ci->c, vl->user, hd->id, hd->pos, buf, n, done);
    else
        err = oofs_write(vl->v, &hd->f, hd->pos, buf, n, done);
    hd->pos += *done;
    return err;
}

/* ---- the streams' buffers (hw/future/redir-buffer.md) ---- */

/* hd's waiting bytes written, by one write. If it fails they are dropped and hd is bad. It uses none of a call's
 * state, so any call may do it on its way; but a card change found by it drops the volume. */
static void hflush(struct handle *hd)
{
    struct vol *vl = &vols[hd->vol];
    uint16_t n = unpend(hd);
    uint32_t done;
    unsigned e;
    int err;

    if (!n)
        return;
    vl->kp->kerr = 0;                   /* (its volume is there: vol_forget leaves nothing waiting) */
    err = vwrite(vl, hd, hd->buf, n, &done);
    e = fs_err(vl, err);
    if (e || done != n)
        hd->bad = (uint16_t)(e ? e : E_NOSPACE);
}

/* What waits for file id of volume slot written, by every handle's buffer but `but`'s (0: every one's). 1 if any was. */
static int settle(uint8_t slot, uint32_t id, const struct handle *but)
{
    struct handle *hd;
    uint8_t i;
    int any = 0;

    for (i = npend; i-- > 0; ) {
        if (i >= npend)                 /* (a volume dropped meanwhile: fewer wait) */
            continue;
        hd = &hs[pend[i]];
        if (hd->vol == slot && hd->id == id && hd != but) {
            hflush(hd);
            any = 1;
        }
    }
    return any;
}

/* A file's entry e on volume vl, as it is once what waits for it is written. 0, or the error. */
static unsigned settled(struct vol *vl, struct oofs_entry *e)
{
    uint8_t gen = vl->gen;

    if (e->kind != OOFS_KIND_FILE || !npend || !settle(vl->slot, e->id, 0))
        return 0;
    if (!vl->used || vl->gen != gen)
        return E_CHANGED;
    vl->kp->kerr = 0;
    return fs_err(vl, vget(vl, e->id, e));
}

/* Everything waiting for volume vl (and a CP/M image's other mounts) written; vl 0, for every volume. */
static void settle_vol(const struct vol *vl)
{
    struct vol *hv;
    uint8_t i;

    for (i = npend; i-- > 0; ) {
        if (i >= npend)
            continue;
        hv = &vols[hs[pend[i]].vol];
        if (!vl || hv == vl || (vl->ci && hv->ci == vl->ci))
            hflush(&hs[pend[i]]);
    }
}

/* hd, now a stream, given its buffer: the size set, rounded up to the volume's blocks (but blocks larger than any
 * buffer, to sectors); with no memory for it, half, and so on down to a sector; then none. */
static void buf_make(struct handle *hd)
{
    struct vol *vl = &vols[hd->vol];
    uint32_t bs;
    uint16_t cap, unit = OOFS_SECTOR;

    if (hd->buf || !outbuf || hd->lost)
        return;
    bs = vl->ci ? vl->ci->c->f->bls : (uint32_t)1 << vl->v->hdr.block_shift;
    if (bs <= PROC_OUTBUF_MAX && bs > OOFS_SECTOR)
        unit = (uint16_t)bs;
    cap = (uint16_t)((outbuf + unit - 1u) & ~(unit - 1u));
    while ((hd->buf = (uint8_t *)kp_alloc(cap >> 8)) == 0) {
        cap = (uint16_t)((cap >> 1) & ~(OOFS_SECTOR - 1u));
        if (!cap)
            return;
        if (cap & (unit - 1u))
            unit = OOFS_SECTOR;
    }
    hd->cap = cap;
    hd->unit = unit;
}

/* ---- paths ---- */

static uint8_t *proc_volume(void)
{
    return ca->proc + FS_PR_VOLUME;
}

/* The process's current volume, if it is still mounted (its generation the same), and its folder. */
static struct vol *cur_vol(uint8_t *slot, uint32_t *folder)
{
    uint8_t *p = proc_volume();
    uint8_t s = p[0];
    uint8_t *f = ca->proc + FS_PR_FOLDER;

    if (s == 0 || s > FS_VOLUMES || !vols[s - 1].used || vols[s - 1].gen != p[1])
        return 0;
    *slot = (uint8_t)(s - 1);
    *folder = (uint32_t)f[0] | (uint32_t)f[1] << 8 | (uint32_t)f[2] << 16 | (uint32_t)f[3] << 24;
    if (*folder == 0)
        *folder = OOFS_ID_ROOT;
    return &vols[s - 1];
}

/* Walk the path in buf (n bytes) into w, the entry (if found) into e. 0, or the error: E_NOTFOUND for a volume
 * that isn't mounted or a folder on the way that isn't there, E_NOTDIR for a file on the way. A last name that
 * isn't there is w->found 0, not an error. */
static unsigned walk(uint8_t *buf, uint16_t n, struct walk *w, struct oofs_entry *e)
{
    uint16_t i = 0, j, start;
    uint8_t cslot;
    uint32_t cfolder = 0;
    struct vol *cv = cur_vol(&cslot, &cfolder);
    unsigned ue;
    int err;

    memset(w, 0, sizeof *w);
    for (j = 0; j < n && buf[j] != '/' && buf[j] != ':'; j++)
        ;
    if (j < n && buf[j] == ':') {               /* "VOL:" */
        w->vl = vol_named(buf, j, &w->slot);
        if (!w->vl)
            return E_NOTFOUND;
        i = (uint16_t)(j + 1);
        w->folder = (cv == w->vl && (i >= n || buf[i] != '/')) ? cfolder : OOFS_ID_ROOT;
    } else {
        if (!cv)
            return E_NOTFOUND;
        w->vl = cv;
        w->slot = cslot;
        w->folder = (n > 0 && buf[0] == '/') ? OOFS_ID_ROOT : cfolder;
    }
    if ((ue = vol_here(w->vl)) != 0)
        return ue;
    err = vget(w->vl, w->folder, e);
    if (err)
        return fs_err(w->vl, err);
    w->found = 1;                               /* so far, the folder itself */
    while (i < n) {
        while (i < n && buf[i] == '/')
            i++;
        if (i >= n)
            break;
        start = i;
        while (i < n && buf[i] != '/')
            i++;
        if (!w->found)                          /* a name after one that wasn't there */
            return E_NOTFOUND;
        if (e->kind != OOFS_KIND_FOLDER)
            return E_NOTDIR;
        if (i - start == 1 && buf[start] == '.') {
            w->leaf = 0;
            continue;
        }
        if (i - start == 2 && buf[start] == '.' && buf[start + 1] == '.') {
            w->leaf = 0;
            if (e->id != OOFS_ID_ROOT) {
                err = vget(w->vl, e->parent, e);
                if (err)
                    return fs_err(w->vl, err);
            }
            w->folder = e->parent ? e->parent : OOFS_ID_ROOT;
            continue;
        }
        w->folder = e->id;
        w->leaf = buf + start;
        w->leaf_len = (uint16_t)(i - start);
        err = vlookup(w->vl, w->folder, w->leaf, w->leaf_len, e);
        if (err == OOFS_ENOENT)
            w->found = 0;
        else if (err)
            return fs_err(w->vl, err);
    }
    if (w->found && !w->leaf)                   /* the path names a folder by itself: its own parent and name */
        w->folder = e->parent;
    return w->found ? settled(w->vl, e) : 0;
}

/* The path at p (a caller's string) walked: 0 or the error. */
static unsigned walk_path(const char *p, uint8_t *buf, struct walk *w, struct oofs_entry *e)
{
    int n = get_str(p, buf, PATH_MAX_);

    if (n < 0)
        return E_BADNAME;
    return walk(buf, (uint16_t)n, w, e);
}

/* ---- handles ---- */

/* Process id's use of hd: 1 if it has it. */
static int uses(const struct handle *hd, uint8_t id)
{
    id--;
    return id < FS_PROCS && (hd->users[id >> 3] & (uint8_t)(1u << (id & 7u))) != 0;
}

static void use(struct handle *hd, uint8_t id)
{
    id--;
    if (id < FS_PROCS)
        hd->users[id >> 3] |= (uint8_t)(1u << (id & 7u));
}

/* Process id done with hd, which it uses: its buffer written, and if no other process uses it, closed. Then, if it was
 * a stream whose bytes weren't all written, the error; else 0. */
static unsigned unuse(struct handle *hd, uint8_t id)
{
    uint8_t i;

    id--;
    hd->users[id >> 3] &= (uint8_t)~(1u << (id & 7u));
    for (i = 0; i < sizeof hd->users; i++)
        if (hd->users[i])
            break;
    hflush(hd);
    if (i < sizeof hd->users)
        return 0;
    if (hd->buf)
        kp_free(hd->buf);
    hd->buf = 0;
    hd->used = 0;
    return hd->bad;
}

/* The caller's handle h (1-FS_HANDLES), open and one it uses. 0 if not. */
static struct handle *handle_of(uint16_t h)
{
    struct handle *hd;

    if (h < 1 || h > FS_HANDLES)
        return 0;
    hd = &hs[h - 1];
    if (!hd->used || !uses(hd, ca->proc[FS_PR_ID]))
        return 0;
    return hd;
}

/* The handle's volume: 0 and E_CHANGED in *e if it was dropped. */
static struct vol *handle_vol(struct handle *hd, unsigned *e)
{
    struct vol *vl = &vols[hd->vol];

    if (hd->lost || !vl->used || vl->gen != hd->gen) {
        *e = E_CHANGED;
        return 0;
    }
    *e = vol_here(vl);
    return *e ? 0 : vl;
}

static int locked(const struct oofs_entry *e)
{
    return (e->flags & OOFS_FL_LOCKED) != 0;
}

/* FS_OPEN: a file or a folder; A the handle. */
static unsigned op_open(void)
{
    struct fs_open *b = &blk.op;
    struct handle *hd = 0;
    struct vol *vl;
    uint16_t m;
    uint8_t i, hi = 0;
    unsigned e;
    int err;

    if ((e = get_block(b, sizeof *b, sizeof *b)) != 0)
        return e;
    m = b->mode;
    if ((m & ~(FSO_READ | FSO_WRITE | FSO_CREATE | FSO_TRUNC | FSO_EXCL | FSO_APPEND)) || !(m & (FSO_READ | FSO_WRITE))
        || ((m & (FSO_TRUNC | FSO_APPEND)) && !(m & FSO_WRITE)) || ((m & FSO_EXCL) && !(m & FSO_CREATE)))
        return E_BADARG;
    for (i = 0; i < FS_HANDLES; i++)
        if (!hs[i].used) {
            hd = &hs[i];
            hi = i;
            break;
        }
    if (!hd)
        return E_FULL;
    if ((e = walk_path(b->path, pbuf, &w1, &ent)) != 0)
        return e;
    vl = w1.vl;
    if (w1.found && (m & FSO_EXCL))
        return E_EXISTS;
    if ((m & (FSO_WRITE | FSO_CREATE)) && (vl->flags & FSV_RDONLY) && (w1.found ? (m & FSO_WRITE) != 0 : 1))
        return E_WPROT;
    if (!w1.found) {
        if (!(m & FSO_CREATE) || !w1.leaf)
            return E_NOTFOUND;
        if (vl->ci)
            err = cpm_create(vl->ci->c, vl->user, w1.leaf, w1.leaf_len, &ent);
        else {
            err = oofs_begin(vl->v);
            if (!err) {
                err = oofs_create(vl->v, w1.folder, w1.leaf, w1.leaf_len, OOFS_KIND_FILE, &ent);
                if (!err)
                    err = oofs_type_arrived(vl->v, ent.id);
                err = oofs_end(vl->v, err);
            }
        }
        if (err)
            return fs_err(vl, err);
    } else if (ent.kind == OOFS_KIND_FOLDER) {
        if (m & FSO_WRITE)
            return E_ISDIR;
    } else if ((m & FSO_WRITE) && locked(&ent))
        return E_WPROT;
    memset(hd, 0, sizeof *hd);
    hd->id = ent.id;
    if (ent.kind == OOFS_KIND_FILE && vl->ci) {
        err = OOFS_OK;
        if ((m & FSO_TRUNC) && ent.data_length)
            err = cpm_truncate(vl->ci->c, vl->user, ent.id, 0);
        if (!err && !(vl->flags & FSV_RDONLY))
            err = cpm_opened(vl->ci->c, vl->user, ent.id);
        if (err)
            return fs_err(vl, err);
        hd->kind = FSK_FILE;
    } else if (ent.kind == OOFS_KIND_FILE) {
        err = oofs_open(vl->v, ent.id, &hd->f);
        if (!err && (m & FSO_TRUNC) && hd->f.length)
            err = oofs_truncate(vl->v, &hd->f, 0);
        if (err)
            return fs_err(vl, err);
        hd->kind = FSK_FILE;
    } else
        hd->kind = FSK_FOLDER;
    hd->used = 1;
    use(hd, ca->proc[FS_PR_ID]);
    hd->vol = w1.slot;
    hd->gen = vl->gen;
    hd->mode = (uint8_t)m;
    ca->ra = (uint16_t)(hi + 1);
    return 0;
}

/* A process's stream s (0 input, 1 output, 2 errors): its handle, 0 the console. */
static uint16_t stream(const uint8_t *proc, unsigned s)
{
    const uint8_t *p = proc + FS_PR_STDIO + 2u * s;

    return (uint16_t)(p[0] | p[1] << 8);
}

static void set_stream(uint8_t *proc, unsigned s, uint16_t h)
{
    uint8_t *p = proc + FS_PR_STDIO + 2u * s;

    p[0] = (uint8_t)h;
    p[1] = (uint8_t)(h >> 8);
}

/* FS_CLOSE: the handle in A. (P8) A stream of the caller's that was it is the console again; another process that
 * uses it has it still. A stream's bytes that couldn't be written are the error of its last close. */
static unsigned op_close(void)
{
    struct handle *hd = handle_of(ca->a);
    unsigned s;

    if (!hd)
        return E_NOTFOUND;
    for (s = 0; s < 3; s++)
        if (stream(ca->proc, s) == ca->a)
            set_stream(ca->proc, s, 0);
    return unuse(hd, ca->proc[FS_PR_ID]);
}

/* Before a write: a handle that appends (FSO_APPEND) moved to its file's end. */
static int at_end(struct vol *vl, struct handle *hd)
{
    int err;

    if (!(hd->mode & FSO_APPEND))
        return OOFS_OK;
    if (vl->ci) {
        err = cpm_get(vl->ci->c, vl->user, hd->id, &ent);
        if (!err)
            hd->pos = ent.data_length;
    } else {
        err = oofs_open(vl->v, hd->id, &hd->f);
        if (!err)
            hd->pos = hd->f.length;
    }
    return err;
}

/* FS_READ and FS_WRITE. */
static unsigned op_rw(int write)
{
    struct fs_rw *b = &blk.rw;
    struct handle *hd;
    struct vol *vl;
    uint32_t done = 0;
    unsigned e;
    int err;

    if ((e = get_block(b, sizeof *b, 10)) != 0)
        return e;
    hd = handle_of(b->handle);
    if (!hd)
        return E_NOTFOUND;
    if (hd->kind != FSK_FILE)
        return E_ISDIR;
    if (!(hd->mode & (write ? FSO_WRITE : FSO_READ)) || (b->count && (!b->buf || crosses(b->buf, b->count))))
        return E_BADARG;
    if (npend)
        settle(hd->vol, hd->id, 0);
    if ((vl = handle_vol(hd, &e)) == 0)
        return e;
    if (write) {
        if ((err = at_end(vl, hd)) == 0)
            err = vwrite(vl, hd, b->buf, b->count, &done);
        else
            return fs_err(vl, err);
    } else {
        if (vl->ci)
            err = cpm_read(vl->ci->c, vl->user, hd->id, hd->pos, b->buf, b->count, &done);
        else
            err = oofs_read(vl->v, &hd->f, hd->pos, b->buf, b->count, &done);
        hd->pos += done;
    }
    b->done = (uint16_t)done;
    put_block(b, sizeof *b);
    ca->ra = (uint16_t)done;
    return fs_err(vl, err);
}

/* FSK_STREAM: console output to the file that is the caller's stream, FS_WRITE's block: into the handle's buffer, or,
 * with none, the file. The bytes taken in the block's done: all, or on an error, which the handle keeps (bad), fewer. */
static unsigned op_stream(void)
{
    struct fs_rw *b = &blk.rw;
    const uint8_t *p;
    struct handle *hd;
    struct vol *vl;
    uint32_t done = 0;
    uint16_t left, k;
    unsigned e;
    int err;

    if ((e = get_block(b, sizeof *b, 10)) != 0)
        return e;
    hd = handle_of(b->handle);
    if (!hd)
        return E_NOTFOUND;
    if (npend)
        settle(hd->vol, hd->id, hd);
    if (hd->bad)
        return hd->bad;
    if ((vl = handle_vol(hd, &e)) == 0) {
        hd->bad = (uint16_t)e;
        return e;
    }
    p = (const uint8_t *)b->buf;
    for (left = b->count; left; left -= k, p += k) {
        if (!hd->n && (err = at_end(vl, hd)) != 0) {
            hd->bad = (uint16_t)fs_err(vl, err);
            return hd->bad;
        }
        k = left;
        if (!hd->buf) {
            e = fs_err(vl, vwrite(vl, hd, p, k, &done));
            if (e || done != k) {
                hd->bad = (uint16_t)(e ? e : E_NOSPACE);
                break;
            }
            continue;
        }
        if (!hd->n) {
            hd->lim = (uint16_t)(hd->cap - ((uint16_t)hd->pos & (hd->unit - 1u)));
            pend[npend++] = (uint8_t)(b->handle - 1u);
        }
        if (k > hd->lim - hd->n)
            k = (uint16_t)(hd->lim - hd->n);
        memcpy(hd->buf + hd->n, p, k);
        hd->n += k;
        if (hd->n == hd->lim) {
            hflush(hd);
            if (hd->bad)
                return hd->bad;
        }
    }
    b->done = left ? (uint16_t)done : b->count;
    put_block(b, sizeof *b);
    ca->ra = b->done;
    return hd->bad;
}

/* FS_SEEK: A and X the new position. */
static unsigned op_seek(void)
{
    struct fs_seek *b = &blk.sk;
    struct handle *hd;
    struct vol *vl;
    uint32_t base, to;
    unsigned e;
    int err;

    if ((e = get_block(b, sizeof *b, sizeof *b)) != 0)
        return e;
    hd = handle_of(b->handle);
    if (!hd)
        return E_NOTFOUND;
    if (hd->kind != FSK_FILE)
        return E_ISDIR;
    if (npend)
        settle(hd->vol, hd->id, 0);
    if (b->whence == FSS_SET) {
        if (b->offset < 0)
            return E_BADARG;
        to = (uint32_t)b->offset;
    } else if (b->whence == FSS_CUR || b->whence == FSS_END) {
        if (b->whence == FSS_END) {
            if ((vl = handle_vol(hd, &e)) == 0)
                return e;
            if (vl->ci) {
                err = cpm_get(vl->ci->c, vl->user, hd->id, &ent);
                hd->f.length = ent.data_length;
            } else
                err = oofs_open(vl->v, hd->id, &hd->f);
            if (err)
                return fs_err(vl, err);
            base = hd->f.length;
        } else
            base = hd->pos;
        if (b->offset < 0) {
            if ((uint32_t)-(b->offset + 1) + 1 > base)
                return E_BADARG;
            to = base - ((uint32_t)-(b->offset + 1) + 1);
        } else {
            to = base + (uint32_t)b->offset;
            if (to < base)
                return E_BADARG;
        }
    } else
        return E_BADARG;
    hd->pos = to;
    ca->ra = (uint16_t)to;
    ca->rx = (uint16_t)(to >> 16);
    return 0;
}

/* FS_TRUNCATE. */
static unsigned op_truncate(void)
{
    struct fs_trunc *b = &blk.tr;
    struct handle *hd;
    struct vol *vl;
    unsigned e;

    if ((e = get_block(b, sizeof *b, sizeof *b)) != 0)
        return e;
    hd = handle_of(b->handle);
    if (!hd)
        return E_NOTFOUND;
    if (hd->kind != FSK_FILE)
        return E_ISDIR;
    if (!(hd->mode & FSO_WRITE))
        return E_BADARG;
    if (npend)
        settle(hd->vol, hd->id, 0);
    if ((vl = handle_vol(hd, &e)) == 0)
        return e;
    if (vl->ci)
        return fs_err(vl, cpm_truncate(vl->ci->c, vl->user, hd->id, b->length));
    return fs_err(vl, oofs_truncate(vl->v, &hd->f, b->length));
}

/* The entry a block names: by its path, or (path 0) by its handle. 0, or the error. */
static unsigned target(const char *path, uint16_t handle, struct walk *w, struct oofs_entry *e)
{
    struct handle *hd;
    unsigned err;

    if (path) {
        if ((err = walk_path(path, pbuf, w, e)) != 0)
            return err;
        return w->found ? 0 : E_NOTFOUND;
    }
    hd = handle_of(handle);
    if (!hd)
        return E_NOTFOUND;
    memset(w, 0, sizeof *w);
    if ((w->vl = handle_vol(hd, &err)) == 0)
        return err;
    w->slot = hd->vol;
    w->found = 1;
    if ((err = fs_err(w->vl, vget(w->vl, hd->id, e))) != 0)
        return err;
    return settled(w->vl, e);
}

static void info_fill(struct fs_info *b, const struct oofs_entry *e)
{
    b->id = e->id;
    b->parent = e->parent;
    b->kind = e->kind;
    b->flags = e->flags;
    memcpy(b->type, e->type, 4);
    memcpy(b->creator, e->creator, 4);
    b->created = e->created;
    b->modified = e->modified;
    b->accessed = e->accessed;
    b->length = e->kind == OOFS_KIND_FILE ? e->data_length : 0;
    b->attr_length = e->attr_length;
    b->entries = e->kind == OOFS_KIND_FOLDER ? e->entries : 0;
    b->change = e->kind == OOFS_KIND_FOLDER ? e->change : 0;
    memcpy(b->finder, e->finder, 32);
    b->name_length = e->name_length;
    memcpy(b->name, e->name, e->name_length);
    b->name[e->name_length] = 0;
}

/* FS_INFO. */
static unsigned op_info(void)
{
    struct fs_info *b = &blk.fi;
    unsigned e;

    if ((e = get_block(b, sizeof *b, 12)) != 0)
        return e;
    if ((e = target(b->path, b->handle, &w1, &ent)) != 0)
        return e;
    info_fill(b, &ent);
    put_block(b, sizeof *b);
    return 0;
}

/* FS_SETINFO: the fields FIB_WHICH names, from the block. */
static unsigned op_setinfo(void)
{
    struct fs_info *b = &blk.fi;
    unsigned e;
    uint16_t which;

    if ((e = get_block(b, sizeof *b, 12)) != 0)
        return e;
    which = b->which;
    if (which & ~(FSW_FLAGS | FSW_CREATED | FSW_MODIFIED | FSW_ACCESSED | FSW_TYPE | FSW_CREATOR | FSW_FINDER))
        return E_BADARG;
    if ((e = target(b->path, b->handle, &w1, &ent)) != 0)
        return e;
    if (w1.vl->flags & FSV_RDONLY)
        return E_WPROT;
    if (locked(&ent) && ((which & ~(FSW_FLAGS | FSW_ACCESSED))
                         || ((which & FSW_FLAGS) && ((b->flags ^ ent.flags) & ~OOFS_FL_LOCKED))))
        return E_WPROT;
    ent2 = ent;
    ent2.flags = b->flags;
    ent2.created = b->created;
    ent2.modified = b->modified;
    ent2.accessed = b->accessed;
    memcpy(ent2.type, b->type, 4);
    memcpy(ent2.creator, b->creator, 4);
    memcpy(ent2.finder, b->finder, 32);
    if (w1.vl->ci)
        return fs_err(w1.vl, ent.id == OOFS_ID_ROOT ? CPM_EUNSUPP
                                                    : cpm_set(w1.vl->ci->c, w1.vl->user, ent.id, which, &ent2));
    return fs_err(w1.vl, oofs_set(w1.vl->v, ent.id, (uint8_t)which, &ent2));
}

/* FS_READDIR: the folder handle's next entry; E_NOTFOUND past its last. */
static unsigned op_readdir(void)
{
    struct fs_info *b = &blk.fi;
    struct handle *hd;
    struct vol *vl;
    uint16_t cur;
    unsigned e;
    int err;

    if ((e = get_block(b, sizeof *b, 12)) != 0)
        return e;
    hd = handle_of(b->handle);
    if (!hd)
        return E_NOTFOUND;
    if (hd->kind != FSK_FOLDER)
        return E_NOTDIR;
    if ((vl = handle_vol(hd, &e)) == 0)
        return e;
    if (vl->ci) {                       /* CP/M: the directory's order, the next entry's index in pos */
        cur = hd->begun ? (uint16_t)hd->pos : 0;
        err = cpm_readdir(vl->ci->c, vl->user, &cur, &ent);
        hd->pos = cur;
        hd->begun = 1;
        if (err)
            return fs_err(vl, err);
        if ((e = settled(vl, &ent)) != 0)
            return e;
        info_fill(b, &ent);
        put_block(b, sizeof *b);
        return 0;
    }
    if (hd->begun) {
        ent2.name_length = hd->last_len;
        memcpy(ent2.name, hd->last, hd->last_len);
    }
    err = oofs_readdir(vl->v, hd->id, hd->begun ? &ent2 : 0, &ent);
    if (err)
        return fs_err(vl, err);
    hd->begun = 1;
    hd->last_len = ent.name_length;
    memcpy(hd->last, ent.name, ent.name_length);
    if ((e = settled(vl, &ent)) != 0)
        return e;
    info_fill(b, &ent);
    put_block(b, sizeof *b);
    return 0;
}

/* (OODOS 2.15, oodos issue 228) The length of folder id's whole path as path_of says it, "NAME:/a/b" ("NAME:/" the
 * root), in *len: counted from the folder up, by each one's parent, into ent2. It stops counting once past PATH_MAX_,
 * since any length past it is too long. liboofs's error for an entry that isn't there. */
static unsigned path_len(struct vol *vl, uint32_t id, uint16_t *len)
{
    uint16_t n = (uint16_t)(strlen(vl->name) + 1u);         /* "NAME:" */
    int err;

    if (id == OOFS_ID_ROOT)
        n++;                                                /* "/" */
    while (id != OOFS_ID_ROOT && n <= PATH_MAX_) {
        vl->kp->kerr = 0;
        err = vget(vl, id, &ent2);
        if (err)
            return fs_err(vl, err);
        n = (uint16_t)(n + 1u + ent2.name_length);          /* "/name" */
        id = ent2.parent;
    }
    *len = n;
    return 0;
}

/* (OODOS 2.15, oodos issue 228) E_BADNAME if a folder of a leaf_len-byte name in folder `in` of volume vl would have a
 * whole path past OODOS's limit, PATH_MAX_ (FS_OPEN's OPB_PATH): a folder no path could name, nor PROC_CWD say. */
static unsigned folder_fits(struct vol *vl, uint32_t in, uint16_t leaf_len)
{
    uint16_t n;
    unsigned e;

    if ((e = path_len(vl, in, &n)) != 0)
        return e;
    if (in != OOFS_ID_ROOT)
        n++;                                                /* the "/" before the name */
    return (uint32_t)n + leaf_len > PATH_MAX_ ? E_BADNAME : 0;
}

/* FS_MKDIR: the folder at the path at A/Y. (2.15, oodos issue 228) E_BADNAME if its whole path would pass 511. */
static unsigned op_mkdir(void)
{
    unsigned e;

    if ((e = walk_path((const char *)ca->ptr, pbuf, &w1, &ent)) != 0)
        return e;
    if (w1.vl->ci)                      /* a CP/M volume is one flat folder */
        return E_UNSUPP;
    if (w1.found)
        return E_EXISTS;
    if (!w1.leaf)
        return E_BADNAME;
    if (w1.vl->flags & FSV_RDONLY)
        return E_WPROT;
    if ((e = folder_fits(w1.vl, w1.folder, w1.leaf_len)) != 0)
        return e;
    return fs_err(w1.vl, oofs_create(w1.vl->v, w1.folder, w1.leaf, w1.leaf_len, OOFS_KIND_FOLDER, 0));
}

/* 1 if a handle is open on entry id of volume slot. */
static int open_on(uint8_t slot, uint32_t id)
{
    uint8_t i;

    for (i = 0; i < FS_HANDLES; i++)
        if (hs[i].used && !hs[i].lost && hs[i].vol == slot && hs[i].gen == vols[slot].gen && hs[i].id == id)
            return 1;
    return 0;
}

/* FS_DELETE: the file or empty folder at the path at A/Y. */
static unsigned op_delete(void)
{
    unsigned e;

    if ((e = walk_path((const char *)ca->ptr, pbuf, &w1, &ent)) != 0)
        return e;
    if (!w1.found)
        return E_NOTFOUND;
    if (ent.id == OOFS_ID_ROOT)
        return E_BADARG;
    if ((w1.vl->flags & FSV_RDONLY) || locked(&ent))
        return E_WPROT;
    if (open_on(w1.slot, ent.id))
        return E_BUSY;
    if (w1.vl->ci)
        return fs_err(w1.vl, cpm_remove(w1.vl->ci->c, w1.vl->user, ent.id));
    return fs_err(w1.vl, oofs_remove(w1.vl->v, ent.parent, ent.name, ent.name_length));
}

/* FS_RENAME: within one volume; a file or folder renamed, moved, or both. (2.15, oodos issue 228) A folder whose own
 * whole path would pass 511 is E_BADNAME, as FS_MKDIR's. The folders inside one aren't walked for theirs: finding the
 * deepest would mean reading the whole subtree within the call, and a volume mounted under a longer name lengthens
 * every path on it the same way. A folder left past 511 so is still reached by a relative path; FS_CHDIR refuses it
 * and PROC_CWD is E_BADARG in one. */
static unsigned op_rename(void)
{
    struct fs_rename *b = &blk.rn;
    unsigned e;
    int err;

    if ((e = get_block(b, sizeof *b, sizeof *b)) != 0)
        return e;
    if ((e = walk_path(b->from, pbuf, &w1, &ent)) != 0)
        return e;
    if (!w1.found)
        return E_NOTFOUND;
    if ((e = walk_path(b->to, pbuf2, &w2, &ent2)) != 0)
        return e;
    if (w1.vl != w2.vl || ent.id == OOFS_ID_ROOT || !w2.leaf)
        return E_BADARG;
    if ((w1.vl->flags & FSV_RDONLY) || locked(&ent))
        return E_WPROT;
    if (w2.found && ent2.id != ent.id)
        return E_EXISTS;
    if (!w1.vl->ci && ent.kind == OOFS_KIND_FOLDER && (e = folder_fits(w1.vl, w2.folder, w2.leaf_len)) != 0)
        return e;
    if (w1.vl->ci)
        return fs_err(w1.vl, cpm_rename(w1.vl->ci->c, w1.vl->user, ent.id, w2.leaf, w2.leaf_len));
    err = oofs_begin(w1.vl->v);
    if (!err) {
        err = oofs_rename(w1.vl->v, ent.parent, ent.name, ent.name_length, w2.folder, w2.leaf, w2.leaf_len);
        if (!err && ent.kind == OOFS_KIND_FILE)
            err = oofs_type_renamed(w1.vl->v, ent.id, ent.name, ent.name_length);
        err = oofs_end(w1.vl->v, err);
    }
    return fs_err(w1.vl, err);
}

/* FS_CHDIR: the program's current volume and folder, the folder at the path at A/Y. (2.15, oodos issue 228) E_BADNAME,
 * the current folder kept, if the folder's whole path passes 511. */
static unsigned op_chdir(void)
{
    uint8_t *p = proc_volume(), *f = ca->proc + FS_PR_FOLDER;
    uint16_t n;
    unsigned e;

    if ((e = walk_path((const char *)ca->ptr, pbuf, &w1, &ent)) != 0)
        return e;
    if (!w1.found)
        return E_NOTFOUND;
    if (ent.kind != OOFS_KIND_FOLDER)
        return E_NOTDIR;
    if ((e = path_len(w1.vl, ent.id, &n)) != 0)
        return e;
    if (n > PATH_MAX_)
        return E_BADNAME;
    p[0] = (uint8_t)(w1.slot + 1);
    p[1] = w1.vl->gen;
    f[0] = (uint8_t)ent.id;
    f[1] = (uint8_t)(ent.id >> 8);
    f[2] = (uint8_t)(ent.id >> 16);
    f[3] = (uint8_t)(ent.id >> 24);
    return 0;
}

/* The attribute calls on a CP/M volume: one item, CPMF, f1'-f4' as bits 0-3 of its one byte; there while any is
 * set. Setting another is E_UNSUPP; reading one, E_NOTFOUND. */
static unsigned cpm_attr(uint16_t op, struct fs_attr *b, struct vol *vl)
{
    static const uint8_t none[4] = { 0, 0, 0, 0 };
    struct cpm *c = vl->ci->c;
    int mine = !memcmp(b->tag, CPM_ATTR_TAG, 4), err;
    uint8_t bits = 0;

    if (ent.id == OOFS_ID_ROOT)
        return op == (FS_ASET & 0xFFu) ? E_UNSUPP : E_NOTFOUND;
    if ((err = cpm_fattr_get(c, vl->user, ent.id, &bits)) != 0)
        return fs_err(vl, err);
    b->vlen = 0;
    switch (op) {
    case FS_AGET & 0xFFu:
        if (!mine || !bits)
            return E_NOTFOUND;
        if (b->cap && (!b->buf || crosses(b->buf, b->cap)))
            return E_BADARG;
        b->vlen = 1;
        put_block(b, sizeof *b);
        if (!b->cap)
            return 0;
        *(uint8_t *)b->buf = bits;
        return 0;
    case FS_ASET & 0xFFu:
        if (!mine)
            return E_UNSUPP;
        if ((vl->flags & FSV_RDONLY) || locked(&ent))
            return E_WPROT;
        if (b->cap != 1 || !b->buf)
            return E_BADARG;
        err = cpm_fattr_set(c, vl->user, ent.id, *(const uint8_t *)b->buf);
        if (!err) {
            b->vlen = 1;
            put_block(b, sizeof *b);
        }
        return fs_err(vl, err);
    case FS_ADEL & 0xFFu:
        if (!mine || !bits)
            return E_NOTFOUND;
        if ((vl->flags & FSV_RDONLY) || locked(&ent))
            return E_WPROT;
        return fs_err(vl, cpm_fattr_set(c, vl->user, ent.id, 0));
    default:
        if (memcmp(b->tag, none, 4) || !bits)
            return E_NOTFOUND;
        memcpy(b->tag, CPM_ATTR_TAG, 4);
        b->vlen = 1;
        put_block(b, sizeof *b);
        return 0;
    }
}

/* FS_AGET, FS_ASET, FS_ADEL, FS_ANEXT: the attribute stream's items. */
static unsigned op_attr(uint16_t op)
{
    struct fs_attr *b = &blk.at;
    struct vol *vl;
    uint32_t len = 0;
    unsigned e;
    int err;
    static const uint8_t none[4] = { 0, 0, 0, 0 };

    if ((e = get_block(b, sizeof *b, 12)) != 0)
        return e;
    if ((e = target(b->path, b->handle, &w1, &ent)) != 0)
        return e;
    vl = w1.vl;
    if (vl->ci)
        return cpm_attr(op, b, vl);
    switch (op) {
    case FS_AGET & 0xFFu:
        if (b->cap && (!b->buf || crosses(b->buf, b->cap)))
            return E_BADARG;
        err = oofs_attr_get(vl->v, ent.id, b->tag, b->cap ? b->buf : 0, b->cap, &len);
        break;
    case FS_ASET & 0xFFu:
        if ((vl->flags & FSV_RDONLY) || locked(&ent))
            return E_WPROT;
        if (b->cap && (!b->buf || crosses(b->buf, b->cap)))
            return E_BADARG;
        err = oofs_attr_set(vl->v, ent.id, b->tag, b->buf, b->cap);
        len = b->cap;
        break;
    case FS_ADEL & 0xFFu:
        if ((vl->flags & FSV_RDONLY) || locked(&ent))
            return E_WPROT;
        err = oofs_attr_remove(vl->v, ent.id, b->tag);
        break;
    default:
        err = oofs_attr_next(vl->v, ent.id, memcmp(b->tag, none, 4) ? b->tag : 0, b->tag, &len);
        break;
    }
    b->vlen = len;
    if (!err || err == OOFS_ERANGE)
        put_block(b, sizeof *b);
    return fs_err(vl, err);
}

/* ---- the loader's (S7): its file, and the current folder as a path ---- */

static struct fs_args lca;              /* the loader's calls: the caller's record for its paths */
static struct vol *lvol;                /* the program's file: its volume, generation and stream */
static uint8_t lgen;
static uint32_t lid;                    /* (2.14, oodos issue 40) the file's ID, for fs_lwhere */
static struct oofs_file lfile;
static const uint8_t command816[] = "COMMAND.816";

/* The program at path, for the process whose record is proc: a .816 file, or a bundle (a folder flagged BUNDLE),
 * whose COMMAND.816 it is. 0 and its length, or the error. */
unsigned fs_lopen(uint8_t *proc, const char *path, uint32_t *length)
{
    unsigned e;
    int err;

    lca.proc = proc;
    ca = &lca;
    lvol = 0;
    if ((e = walk_path(path, pbuf, &w1, &ent)) != 0)
        return e;
    if (!w1.found)
        return E_NOTFOUND;
    if (w1.vl->ci)                      /* a CP/M volume's programs aren't run (D4) */
        return E_UNSUPP;
    if (ent.kind == OOFS_KIND_FOLDER) {
        if (!(ent.flags & OOFS_FL_BUNDLE))
            return E_ISDIR;
        err = oofs_lookup(w1.vl->v, ent.id, command816, (uint16_t)(sizeof command816 - 1), &ent);
        if (err)
            return fs_err(w1.vl, err);
        if (ent.kind != OOFS_KIND_FILE)
            return E_ISDIR;
        if ((e = settled(w1.vl, &ent)) != 0)
            return e;
    }
    err = oofs_open(w1.vl->v, ent.id, &lfile);
    if (err)
        return fs_err(w1.vl, err);
    lvol = w1.vl;
    lgen = w1.vl->gen;
    lid = ent.id;
    *length = lfile.length;
    return 0;
}

/* (2.14, oodos issue 40) The file fs_lopen opened (a bundle's COMMAND.816) recorded in child's record for PROC_PATH:
 * its volume as FS_PR_VOLUME encodes it (the slot + 1, the generation), and its ID. OOFS never gives an ID again, and
 * the generation changes when the volume is unmounted, so the record never names another file. */
void fs_lwhere(uint8_t *child)
{
    uint8_t *p = child + FS_PR_PVOL;

    p[0] = (uint8_t)(lvol->slot + 1u);
    p[1] = lgen;
    p[2] = (uint8_t)lid;
    p[3] = (uint8_t)(lid >> 8);
    p[4] = (uint8_t)(lid >> 16);
    p[5] = (uint8_t)(lid >> 24);
}

/* n bytes of the program's file at pos into buf (one bank): 0, or E_BADPROG if the file ends first. */
unsigned fs_lread(uint32_t pos, void *buf, uint16_t n)
{
    uint32_t got = 0;
    int err;

    if (!lvol || !lvol->used || lvol->gen != lgen)
        return E_CHANGED;
    lvol->kp->kerr = 0;
    err = oofs_read(lvol->v, &lfile, pos, buf, n, &got);
    if (err)
        return fs_err(lvol, err);
    return got == n ? 0 : E_BADPROG;
}

/* Entry id of volume vl as a full path, "NAME:/a/b" ("NAME:/" for the root), into the caller's buf (cap bytes, its 0
 * included); its length in *len. Built from the entry up, by each one's parent, into pbuf2 from its end. E_BADARG if
 * it doesn't fit; liboofs's error for an entry that isn't there (E_NOTFOUND). */
static unsigned path_of(struct vol *vl, uint32_t id, char *buf, uint16_t cap, uint16_t *len)
{
    uint16_t at = PATH_MAX_, n, k;
    int err;

    pbuf2[at] = 0;
    while (id != OOFS_ID_ROOT) {
        vl->kp->kerr = 0;
        err = vget(vl, id, &ent);
        if (err)
            return fs_err(vl, err);
        if (ent.name_length + 1u > at)
            return E_BADARG;
        at = (uint16_t)(at - ent.name_length);
        memcpy(pbuf2 + at, ent.name, ent.name_length);
        pbuf2[--at] = '/';
        id = ent.parent;
    }
    if (at == PATH_MAX_)
        pbuf2[--at] = '/';
    n = (uint16_t)strlen(vl->name);
    if (n + 1u > at)
        return E_BADARG;
    pbuf2[--at] = ':';
    at = (uint16_t)(at - n);
    memcpy(pbuf2 + at, vl->name, n);
    k = (uint16_t)(PATH_MAX_ - at);
    if (!buf || k + 1u > cap || crosses(buf, (uint32_t)k + 1))
        return E_BADARG;
    memcpy(buf, pbuf2 + at, (size_t)k + 1);
    *len = k;
    return 0;
}

/* PROC_CWD: proc's current volume and folder as "NAME:/a/b" into the caller's buf (cap bytes, its 0 included); its
 * length in *len. E_NOTFOUND with no current volume, E_BADARG if it doesn't fit. */
unsigned fs_cwd(uint8_t *proc, char *buf, uint16_t cap, uint16_t *len)
{
    uint8_t slot;
    uint32_t id = 0;
    struct vol *vl;
    unsigned e;

    lca.proc = proc;
    ca = &lca;
    vl = cur_vol(&slot, &id);
    if (!vl)
        return E_NOTFOUND;
    if ((e = vol_here(vl)) != 0)
        return e;
    return path_of(vl, id, buf, cap, len);
}

/* PROC_PATH: (2.14, oodos issue 40) the program file of the process the caller's block (PPB_) names, 0 the caller, as
 * "NAME:/a/b/PROG.816" into its buffer; its length in *len. A process's ID is its record's place in the kernel's
 * table, so its record is found from the caller's. E_NOTFOUND: no such process (an ID not taken, or one loading), the
 * kernel's own (no file), or its file deleted or its volume unmounted since (the generation another's); E_BADARG: the
 * block, or a buffer too small or crossing a bank. */
unsigned fs_path(uint8_t *proc, void *block, uint16_t *len)
{
    struct proc_path *b = &blk.pp;
    uint8_t *r = proc, *p;
    uint8_t s;
    uint32_t id;
    unsigned e;

    memset(&lca, 0, sizeof lca);
    lca.proc = proc;
    lca.ptr = block;
    ca = &lca;
    if ((e = get_block(b, sizeof *b, sizeof *b)) != 0)
        return e;
    if (b->id) {
        if (b->id > FS_PROCS)
            return E_NOTFOUND;
        r = proc - (unsigned)(proc[FS_PR_ID] - 1u) * FS_PR_SIZE;
        r += (unsigned)(b->id - 1u) * FS_PR_SIZE;
        if (r[FS_PR_STATE] == FS_PS_FREE || r[FS_PR_STATE] == FS_PS_LOADING)
            return E_NOTFOUND;
    }
    p = r + FS_PR_PVOL;
    s = p[0];
    if (s == 0 || s > FS_VOLUMES || !vols[s - 1].used || vols[s - 1].gen != p[1])
        return E_NOTFOUND;
    id = (uint32_t)p[2] | (uint32_t)p[3] << 8 | (uint32_t)p[4] << 16 | (uint32_t)p[5] << 24;
    if ((e = vol_here(&vols[s - 1])) != 0)
        return e;
    return path_of(&vols[s - 1], id, b->buf, b->cap, len);
}

/* ---- the streams (P8: hw/future/sched.md, section 7) ---- */

/* PROC_STDIO: the caller's streams told, as they are before the call, and those the flags name set; on an error none
 * is. An output's handle gets its buffer; one the stream leaves has its bytes written. */
unsigned fs_stdio(uint8_t *proc, void *block)
{
    struct proc_stdio *b = &blk.si;
    struct handle *hd;
    uint16_t *h, was;
    unsigned e, s;

    memset(&lca, 0, sizeof lca);
    lca.proc = proc;
    lca.ptr = block;
    ca = &lca;
    if ((e = get_block(b, sizeof *b, sizeof *b)) != 0)
        return e;
    if (b->flags & ~(SIF_IN | SIF_OUT | SIF_ERR))
        return E_BADARG;
    for (s = 0, h = &b->in; s < 3; s++, h++) {
        if (!(b->flags & (SIF_IN << s)) || *h == PROC_CONSOLE)
            continue;
        if ((hd = handle_of(*h)) == 0)
            return E_NOTFOUND;
        if (hd->kind != FSK_FILE)
            return E_ISDIR;
        if (!(hd->mode & (s ? FSO_WRITE : FSO_READ)))
            return E_BADARG;
    }
    for (s = 0, h = &b->in; s < 3; s++, h++) {
        was = stream(proc, s);
        if (b->flags & (SIF_IN << s)) {
            if (was)
                hflush(&hs[was - 1]);
            set_stream(proc, s, *h == PROC_CONSOLE ? 0 : *h);
            if (s && *h != PROC_CONSOLE)
                buf_make(&hs[*h - 1]);
        }
        *h = was ? was : PROC_CONSOLE;
    }
    put_block(b, sizeof *b);
    return 0;
}

/* PROC_OUTBUF: the size a redirected output's buffer is made with; $FFFF, only told. *was: as it was. */
unsigned fs_outbuf(uint16_t size, uint16_t *was)
{
    *was = outbuf;
    if (size == 0xFFFFu)
        return 0;
    if (size && (size < PROC_OUTBUF_MIN || size > PROC_OUTBUF_MAX))
        return E_BADARG;
    outbuf = size;
    return 0;
}

/* A program loaded for proc: proc's streams its too, and it a user of each one's handle. */
void fs_inherit(const uint8_t *proc, uint8_t *child)
{
    uint16_t h;
    unsigned s;

    for (s = 0; s < 3; s++) {
        h = stream(proc, s);
        set_stream(child, s, h);
        if (h)
            use(&hs[h - 1], child[FS_PR_ID]);
    }
}

/* ---- the entries ---- */

/* FS_SYNC: what waits in the streams' buffers written, and every volume synced. A stream's bytes that couldn't be
 * written are the caller's error too if it uses the handle. FSK_SYNC (every), the kernel's: never an error, but A that
 * of any stream. */
static unsigned op_sync(int every)
{
    uint8_t i;
    unsigned e, bad = 0;

    settle_vol(0);
    e = sync_all();
    for (i = 0; i < FS_HANDLES; i++)
        if (hs[i].used && hs[i].bad && (every || uses(&hs[i], ca->proc[FS_PR_ID])))
            bad = hs[i].bad;
    if (!every)
        return e ? e : bad;
    ca->ra = (uint16_t)bad;
    return 0;
}

unsigned fs_init(void)
{
    memset(vols, 0, sizeof vols);
    memset(hs, 0, sizeof hs);
    npend = 0;
    outbuf = OUTBUF_DEF;
    return OS_IFACE_FS;
}

unsigned fs_call(struct fs_args *a)
{
    ca = a;
    a->ra = a->rx = 0;
    switch (a->op) {
    case FS_MOUNT & 0xFFu:    return op_mount();
    case FS_UNMOUNT & 0xFFu:  return op_unmount();
    case FS_VOLINFO & 0xFFu:  return op_volinfo();
    case FS_SYNC & 0xFFu:     return op_sync(0);
    case FSK_SYNC:            return op_sync(1);
    case FSK_STREAM:          return op_stream();
    case FS_OPEN & 0xFFu:     return op_open();
    case FS_CLOSE & 0xFFu:    return op_close();
    case FS_READ & 0xFFu:     return op_rw(0);
    case FS_WRITE & 0xFFu:    return op_rw(1);
    case FS_SEEK & 0xFFu:     return op_seek();
    case FS_TRUNCATE & 0xFFu: return op_truncate();
    case FS_INFO & 0xFFu:     return op_info();
    case FS_SETINFO & 0xFFu:  return op_setinfo();
    case FS_READDIR & 0xFFu:  return op_readdir();
    case FS_MKDIR & 0xFFu:    return op_mkdir();
    case FS_DELETE & 0xFFu:   return op_delete();
    case FS_RENAME & 0xFFu:   return op_rename();
    case FS_CHDIR & 0xFFu:    return op_chdir();
    case FS_AGET & 0xFFu:
    case FS_ASET & 0xFFu:
    case FS_ADEL & 0xFFu:
    case FS_ANEXT & 0xFFu:    return op_attr(a->op);
    default:                  return E_NOFUNC;
    }
}

unsigned fs_end(struct fs_args *a)
{
    uint8_t i;
    unsigned e;

    ca = a;
    a->ra = 0;
    for (i = 0; i < FS_HANDLES; i++)
        if (hs[i].used && uses(&hs[i], (uint8_t)a->a)) {
            e = unuse(&hs[i], (uint8_t)a->a);
            if (!a->ra)
                a->ra = (uint16_t)e;
        }
    return sync_all();
}

#if defined(__OOCC_LARGE__)
/* The blocks' layouts are os.inc's, byte for byte (oocc packs structs, a data pointer 4 bytes): each size
 * checked here, at compile time (not on the host, whose pointers are 8 bytes). */
typedef char fs_check_sizes[(sizeof(struct fs_mount) == 18 && sizeof(struct fs_volinfo) == 144 &&
                             sizeof(struct fs_open) == 8 && sizeof(struct fs_rw) == 12 && sizeof(struct fs_seek) == 10 &&
                             sizeof(struct fs_trunc) == 8 && sizeof(struct fs_info) == 350 &&
                             sizeof(struct fs_rename) == 12 && sizeof(struct fs_attr) == 24 &&
                             sizeof(struct fs_args) == 16 && sizeof(struct kio_req) == 16) ? 1 : -1];
#endif
