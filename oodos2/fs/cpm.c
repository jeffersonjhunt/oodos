/* cpm.c: OODOS 2.x's CP/M driver (stage S9; cpm.h says what it is; hw/future/s9-cpm.md says why).
 *
 * The image: a CP/M disk as cpmtools's diskdefs describe it, its sectors (512 or 256 bytes) in track order from the
 * image's first byte; apple-do's 256-byte sectors are skewed within each track (CP/M's sector n of a track is the
 * image's skew[n]). Everything here addresses the disk by a logical byte offset L (track x sectrk + sector, times
 * seclen, plus the byte), which phys() turns into the image's byte, and xfer() moves bytes there through the device's
 * 512-byte sectors, a piece of one through c->sec, whole sectors straight to and from the caller's buffer.
 *
 * The directory is read whole at mount into memory the caller gives (64 KB at most, oodos-32m's) and written back,
 * by the 512 bytes that changed, at cpm_sync; the allocation vector is built from it at mount. A file is its
 * entries of one user and one name; its ID is its extent 0 entry's index (+ CPM_ID_FIRST), which no call moves, so
 * a handle survives a rename. An entry holds extents X (S2 x 32 + EX) whose top EXM bits name the entry's place in
 * the file, k = X >> exs; the last entry's X and RC give the records, and its S1 the bytes of the last record (0:
 * all 128), as CP/M 3 and cpmtools keep it.
 *
 * A call touches at most CPM_WIN of a file's entries at once (scan() finds them, in one pass of the directory), so a
 * read or write of n bytes costs a pass for each CPM_WIN entries' worth, and a block pointer is read straight from
 * the entry. Blocks are taken first fit from the directory's end, so the same calls make the same disk on the OO-2
 * and on the host. A block taken for a piece of itself is zeroed first: no file reads another's old bytes. */
#include <string.h>
#include "os.h"
#include "cpm.h"

#define E5              0xE5u   /* a free entry's status */
#define ST_LABEL        0x20u   /* the directory label */
#define ST_SFCB         0x21u   /* date stamps for the three entries before it */

#define XF_READ         0
#define XF_WRITE        1
#define XF_ZERO         2       /* write zeros: no buffer */

#define M_ACCESS        0x40u   /* the label's mode: access stamps (in place of creation) */
#define M_UPDATE        0x20u
#define M_CREATE        0x10u

const struct cpm_format cpm_formats[CPM_FORMATS] = {
    /* name        sectors  seclen sectrk boot  bls  maxdir  dsm  skew os3 */
    { "oodos-8m",  16384u,  512u,  16u,   0u,  4096u, 1024u, 2047u, 0, 1 },
    { "oodos-32m", 65536u,  512u,  16u,   0u,  8192u, 2048u, 4095u, 0, 1 },
    { "oodos-ram", 256u,    512u,  16u,   0u,  2048u, 256u,  63u,   0, 1 },
    { "apple-do",  280u,    256u,  16u,   3u,  1024u, 64u,   127u,  1, 0 },
};

static const uint8_t skew[16] = { 0, 6, 12, 3, 9, 15, 14, 5, 11, 2, 8, 7, 13, 4, 10, 1 };
static const uint8_t mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
static const uint8_t badc[] = "<>.,;:=?*[]%|()/\\";

/* ---- formats ---- */

int cpm_format_by_size(uint32_t sectors)
{
    int i;

    for (i = 0; i < CPM_FORMATS; i++)
        if (cpm_formats[i].sectors == sectors)
            return i;
    return -1;
}

int cpm_format_by_name(const uint8_t *name, uint16_t len)
{
    int i;
    uint16_t j;
    const char *n;
    uint8_t a;

    for (i = 0; i < CPM_FORMATS; i++) {
        n = cpm_formats[i].name;
        for (j = 0; j < len && n[j]; j++) {
            a = name[j];
            if (a >= 'A' && a <= 'Z')
                a = (uint8_t)(a + 32);
            if (a != (uint8_t)n[j])
                break;
        }
        if (j == len && !n[j])
            return i;
    }
    return -1;
}

uint32_t cpm_dir_bytes(int i)
{
    return (uint32_t)cpm_formats[i].maxdir * 32u;
}

static uint8_t log2_of(uint32_t v)
{
    uint8_t s = 0;

    while (v > 1u) {
        v >>= 1;
        s++;
    }
    return s;
}

/* ---- the image ---- */

/* The image's byte for the disk's logical byte L. */
static uint32_t phys(struct cpm *c, uint32_t L)
{
    uint32_t s, t;

    if (!c->f->skew)
        return L;
    s = L >> 8;                         /* apple-do: 256-byte sectors, 16 a track */
    t = s >> 4;
    return ((t << 4) + skew[(uint8_t)s & 15u]) << 8 | (uint32_t)((uint8_t)L);
}

/* n bytes at the disk's logical byte L to or from buf (mode XF_): whole sectors straight, a piece through c->sec. */
static int xfer(struct cpm *c, uint32_t L, uint8_t *buf, uint32_t n, int mode)
{
    uint32_t p, lba, cnt;
    uint16_t off, piece, room;
    int err;

    while (n) {
        p = phys(c, L);
        lba = p >> 9;
        off = (uint16_t)p & 511u;
        if (!c->f->skew && off == 0 && n >= 512u && mode != XF_ZERO) {
            cnt = n >> 9;
            if (cnt > 128u)
                cnt = 128u;
            err = mode == XF_WRITE ? c->dev->write(c->dev->user, lba, cnt, buf)
                                   : c->dev->read(c->dev->user, lba, cnt, buf);
            if (err)
                return err;
            L += cnt << 9;
            buf += cnt << 9;
            n -= cnt << 9;
            continue;
        }
        room = (uint16_t)(512u - off);
        if (c->f->skew)
            room = (uint16_t)(256u - (off & 255u));    /* a 256-byte sector is the most that is together */
        piece = n < room ? (uint16_t)n : room;
        if (mode != XF_READ && piece == 512u)
            memset(c->sec, 0, 512);
        else {
            err = c->dev->read(c->dev->user, lba, 1, c->sec);
            if (err)
                return err;
        }
        if (mode == XF_READ)
            memcpy(buf, c->sec + off, piece);
        else {
            if (mode == XF_WRITE)
                memcpy(c->sec + off, buf, piece);
            else
                memset(c->sec + off, 0, piece);
            err = c->dev->write(c->dev->user, lba, 1, c->sec);
            if (err)
                return err;
        }
        L += piece;
        if (buf)
            buf += piece;
        n -= piece;
    }
    return OOFS_OK;
}

/* ---- the directory ---- */

static uint8_t *ent(struct cpm *c, uint16_t i)
{
    return c->dir + (uint16_t)(i << 5);
}

static void touch(struct cpm *c, uint16_t i)
{
    uint16_t chunk = (uint16_t)(i >> 4);        /* 16 entries a 512 bytes */

    c->dirty[chunk >> 3] = (uint8_t)(c->dirty[chunk >> 3] | 1u << (chunk & 7u));
}

static uint16_t xof(const uint8_t *d)
{
    return (uint16_t)((uint16_t)(d[14] & 0x3Fu) << 5 | (d[12] & 0x1Fu));
}

static void setx(uint8_t *d, uint16_t x)
{
    d[12] = (uint8_t)(x & 0x1Fu);
    d[14] = (uint8_t)((x >> 5) & 0x3Fu);
}

/* (Each value through a local: vbcc mustn't return an element through a pointer straight, s1-toolchain.md.) */
static uint16_t bptr(struct cpm *c, const uint8_t *d, uint16_t s)
{
    uint16_t b;

    if (c->ptr16)
        b = (uint16_t)(d[16 + 2 * s] | (uint16_t)d[17 + 2 * s] << 8);
    else
        b = d[16 + s];
    return b;
}

static void setptr(struct cpm *c, uint8_t *d, uint16_t s, uint16_t b)
{
    if (c->ptr16) {
        d[16 + 2 * s] = (uint8_t)b;
        d[17 + 2 * s] = (uint8_t)(b >> 8);
    } else
        d[16 + s] = (uint8_t)b;
}

static uint16_t slots(struct cpm *c)
{
    return c->ptr16 ? 8u : 16u;
}

static int used(struct cpm *c, uint16_t b)
{
    uint8_t x = c->alv[b >> 3];

    return (x >> (b & 7u)) & 1u;
}

static void mark(struct cpm *c, uint16_t b, int on)
{
    if (on)
        c->alv[b >> 3] = (uint8_t)(c->alv[b >> 3] | 1u << (b & 7u));
    else
        c->alv[b >> 3] = (uint8_t)(c->alv[b >> 3] & ~(1u << (b & 7u)));
}

/* A file's entries: status u (0-15) or a file entry at all (a format without XFCBs keeps 16-31 as users too). */
static int is_file(struct cpm *c, uint8_t st)
{
    return st < (c->f->os3 ? 16u : 32u);
}

/* The two entries name the same file (their names, the attribute bits aside). */
static int same_name(const uint8_t *a, const uint8_t *b)
{
    uint8_t j;

    for (j = 1; j < 12; j++)
        if ((a[j] ^ b[j]) & 0x7Fu)
            return 0;
    return 1;
}

/* An entry's name, the attribute bits aside and folded to capitals, is nm (11 bytes, as parse() makes it). */
static int name_is(const uint8_t *d, const uint8_t *nm)
{
    uint8_t j, x;

    for (j = 0; j < 11; j++) {
        x = (uint8_t)(d[1 + j] & 0x7Fu);
        if (x >= 'a' && x <= 'z')
            x = (uint8_t)(x - 32);
        if (x != nm[j])
            return 0;
    }
    return 1;
}

/* A name as typed into CP/M's 8 + 3, capitals, spaces after: OOFS_ENAME for one that isn't 8.3 or has a character
 * CP/M doesn't take in a name. */
static int parse(const uint8_t *s, uint16_t len, uint8_t *nm)
{
    uint16_t i = 0, n = 0, j;
    uint8_t x;

    memset(nm, ' ', 11);
    for (; i < len && s[i] != '.'; i++) {
        x = s[i];
        if (n == 8 || x <= 0x20u || x >= 0x7Fu)
            return OOFS_ENAME;
        for (j = 0; badc[j]; j++)
            if (x == badc[j])
                return OOFS_ENAME;
        if (x >= 'a' && x <= 'z')
            x = (uint8_t)(x - 32);
        nm[n++] = x;
    }
    if (n == 0)
        return OOFS_ENAME;
    if (i < len) {
        for (i++, n = 8; i < len; i++) {
            x = s[i];
            if (n == 11 || x <= 0x20u || x >= 0x7Fu)
                return OOFS_ENAME;
            for (j = 0; badc[j]; j++)
                if (x == badc[j])
                    return OOFS_ENAME;
            if (x >= 'a' && x <= 'z')
                x = (uint8_t)(x - 32);
            nm[n++] = x;
        }
    }
    return OOFS_OK;
}

/* Entry i is the head (extent 0) of a file of user u. (A name that starts with a space or a control character is
 * no file's: a directory of zeros, say, read as a format it isn't.) */
static int is_head(struct cpm *c, uint16_t i, uint8_t u)
{
    const uint8_t *d = ent(c, i);

    return d[0] == u && (d[1] & 0x7Fu) > 0x20u && (xof(d) >> c->exs) == 0;
}

/* The head entry an ID names, for user u: 0 and *h, or OOFS_ENOENT. */
static int head_of(struct cpm *c, uint8_t u, uint32_t id, uint16_t *h)
{
    if (id < CPM_ID_FIRST || id - CPM_ID_FIRST >= c->f->maxdir)
        return OOFS_ENOENT;
    *h = (uint16_t)(id - CPM_ID_FIRST);
    return is_head(c, *h, u) ? OOFS_OK : OOFS_ENOENT;
}

/* One pass of the directory for the file whose head is h: its entries k0 to k0 + CPM_WIN - 1 into c->win (0xFFFF
 * none), and its last entry (the highest X) into *last. */
static void scan(struct cpm *c, uint16_t h, uint16_t k0, uint16_t *last)
{
    const uint8_t *hd = ent(c, h), *d;
    uint16_t i, k, x, best = 0xFFFFu, bx = 0;

    for (i = 0; i < CPM_WIN; i++)
        c->win[i] = 0xFFFFu;
    c->k0 = k0;
    for (i = 0; i < c->f->maxdir; i++) {
        d = ent(c, i);
        if (d[0] != hd[0] || !same_name(d, hd))
            continue;
        x = xof(d);
        k = (uint16_t)(x >> c->exs);
        if (k >= k0 && (uint16_t)(k - k0) < CPM_WIN && c->win[k - k0] == 0xFFFFu)
            c->win[k - k0] = i;
        if (best == 0xFFFFu || x > bx) {
            best = i;
            bx = x;
        }
    }
    *last = best;
}

/* The file's length in bytes, from its last entry. */
static uint32_t length_of(struct cpm *c, uint16_t last)
{
    const uint8_t *d = ent(c, last);
    uint32_t recs = (uint32_t)xof(d) * 128u + (d[15] > 128u ? 128u : d[15]);

    if (!recs)
        return 0;
    if (d[13] > 0 && d[13] < 128u)
        return (recs - 1u) * 128u + d[13];
    return recs * 128u;
}

/* ---- dates: a stamp is 2 bytes of days (1 is 1978-01-01), the hour and the minute in BCD ---- */

static int leap(uint16_t y)
{
    return (y % 4u) == 0 && ((y % 100u) != 0 || (y % 400u) == 0);
}

static int bcd(uint8_t b, uint8_t max, uint8_t *v)
{
    if ((b >> 4) > 9u || (b & 15u) > 9u)
        return 0;
    *v = (uint8_t)((b >> 4) * 10u + (b & 15u));
    return *v < max;
}

/* A stamp as FAT's packed date (oofs_date_pack's), 0 for none or one FAT can't hold. */
static uint32_t stamp_date(const uint8_t *s)
{
    uint16_t n = (uint16_t)(s[0] | (uint16_t)s[1] << 8), y = 1978, dy;
    uint8_t m = 0, dm;
    struct oofs_tm tm;
    uint32_t d;

    if (n == 0 || !bcd(s[2], 24, &tm.hour) || !bcd(s[3], 60, &tm.minute))
        return 0;
    n--;
    for (;;) {
        dy = leap(y) ? 366u : 365u;
        if (n < dy)
            break;
        n = (uint16_t)(n - dy);
        y++;
    }
    for (;;) {
        dm = (uint8_t)(mdays[m] + (m == 1 && leap(y) ? 1 : 0));
        if (n < dm)
            break;
        n = (uint16_t)(n - dm);
        m++;
    }
    tm.year = y;
    tm.month = (uint8_t)(m + 1);
    tm.day = (uint8_t)(n + 1);
    tm.second = 0;
    if (y < 1980u || y > 2107u || oofs_date_pack(&tm, &d))
        return 0;
    return d;
}

static void stamp_of(const struct oofs_tm *tm, uint8_t *s)
{
    uint16_t n = 1, y;
    uint8_t m;

    for (y = 1978; y < tm->year; y++)
        n = (uint16_t)(n + (leap(y) ? 366u : 365u));
    for (m = 1; m < tm->month; m++)
        n = (uint16_t)(n + mdays[m - 1] + (m == 2 && leap(tm->year) ? 1 : 0));
    n = (uint16_t)(n + tm->day - 1);
    s[0] = (uint8_t)n;
    s[1] = (uint8_t)(n >> 8);
    s[2] = (uint8_t)((tm->hour / 10u) << 4 | (tm->hour % 10u));
    s[3] = (uint8_t)((tm->minute / 10u) << 4 | (tm->minute % 10u));
}

/* A FAT date as a stamp: 0 none (all four bytes 0). */
static int date_stamp(uint32_t d, uint8_t *s)
{
    struct oofs_tm tm;

    memset(s, 0, 4);
    if (!d)
        return OOFS_OK;
    if (oofs_date_unpack(d, &tm))
        return OOFS_ERANGE;
    stamp_of(&tm, s);
    return OOFS_OK;
}

/* The time now as a stamp: 0, or not 0 when there is no clock (nothing is then stamped). */
static int now(struct cpm *c, uint8_t *s)
{
    struct oofs_tm tm;

    if (!c->clock || c->clock(c->clock_user, &tm))
        return -1;
    stamp_of(&tm, s);
    return 0;
}

/* Entry i's slot in its SFCB (10 bytes: the creation or access stamp, the update stamp, the password mode and a
 * reserved byte), or 0 if the directory has none. */
static uint8_t *sfcb(struct cpm *c, uint16_t i)
{
    uint8_t *d;

    if (!c->stamps || (i & 3u) == 3u)
        return 0;
    d = ent(c, (uint16_t)(i | 3u));
    if (d[0] != ST_SFCB)
        return 0;
    return d + 1 + (i & 3u) * 10u;
}

/* The stamps the label's mode asks for at an event (M_ bits) set to now in head h's slot. */
static void stamp(struct cpm *c, uint16_t h, uint8_t what)
{
    uint8_t *s = sfcb(c, h), t[4];

    if (!s || !(c->mode & what) || now(c, t))
        return;
    if ((what & M_CREATE) && (c->mode & M_CREATE) && !(c->mode & M_ACCESS))
        memcpy(s, t, 4);                /* the first stamp: creation, */
    if ((what & M_ACCESS) && (c->mode & M_ACCESS))
        memcpy(s, t, 4);                /* or access, where the label asks for those instead */
    if (what & c->mode & M_UPDATE)
        memcpy(s + 4, t, 4);
    touch(c, (uint16_t)(h | 3u));
}

/* ---- mount, sync ---- */

int cpm_mount(struct cpm *c, int fmt, struct oofs_dev *dev, uint8_t *dir, oofs_clock_fn clock, void *clock_user,
              int rdonly)
{
    const struct cpm_format *f = &cpm_formats[fmt];
    const uint8_t *d;
    uint16_t i, s, b, n, top;
    uint8_t bsh;
    int err;

    memset(c, 0, sizeof *c);
    c->f = f;
    c->dev = dev;
    c->dir = dir;
    c->clock = clock;
    c->clock_user = clock_user;
    c->rdonly = (uint8_t)(rdonly != 0);
    c->boot = (uint32_t)f->boottrk * f->sectrk * f->seclen;
    c->ptr16 = (uint8_t)(f->dsm > 255u);
    bsh = log2_of(f->bls);
    c->exs = (uint8_t)(log2_of((uint32_t)f->bls * slots(c)) - 14);   /* EXM + 1 = 16 KB extents an entry */
    c->ebytes = (uint32_t)16384u << c->exs;
    c->dirblocks = (uint16_t)((cpm_dir_bytes(fmt) + f->bls - 1u) >> bsh);
    c->label = 0xFFFFu;
    err = xfer(c, c->boot, dir, cpm_dir_bytes(fmt), XF_READ);
    if (err)
        return err;
    for (b = 0; b < c->dirblocks; b++)
        mark(c, b, 1);
    top = f->dsm;
    for (i = 0; i < f->maxdir; i++) {
        d = ent(c, i);
        if (d[0] == ST_LABEL && c->label == 0xFFFFu) {
            c->label = i;
            c->mode = d[12];
        }
        if (!is_file(c, d[0]))
            continue;
        for (s = 0; s < slots(c); s++) {
            b = bptr(c, d, s);
            if (!b)
                continue;
            if (b > top || b < c->dirblocks || used(c, b))
                return OOFS_ECORRUPT;       /* out of range, in the directory, or in two places */
            mark(c, b, 1);
        }
    }
    c->stamps = (uint8_t)(f->os3 && f->maxdir >= 4u && ent(c, 3)[0] == ST_SFCB);
    for (n = 0, b = 0; b <= top; b++)
        if (!used(c, b))
            n++;
    c->nfree = n;
    return OOFS_OK;
}

int cpm_sync(struct cpm *c)
{
    uint16_t chunk, n = (uint16_t)(c->f->maxdir >> 4);    /* 16 entries a 512 bytes */
    int err;

    if (c->rdonly)
        return OOFS_OK;
    for (chunk = 0; chunk < n; chunk++)
        if ((c->dirty[chunk >> 3] >> (chunk & 7u)) & 1u) {
            err = xfer(c, c->boot + ((uint32_t)chunk << 9), c->dir + (uint16_t)(chunk << 9), 512, XF_WRITE);
            if (err)
                return err;
            c->dirty[chunk >> 3] = (uint8_t)(c->dirty[chunk >> 3] & ~(1u << (chunk & 7u)));
        }
    err = c->dev->barrier(c->dev->user);
    if (!err && c->nheld) {
        memset(c->held, 0, sizeof c->held);
        c->nheld = 0;
    }
    return err;
}

/* ---- entries ---- */

/* The head entry h's file, as liboofs's entry. */
static void fill(struct cpm *c, uint16_t h, struct oofs_entry *e)
{
    const uint8_t *d = ent(c, h), *s = sfcb(c, h);
    uint16_t last;
    uint8_t j, n = 0, x;

    memset(e, 0, sizeof *e);
    e->id = (uint32_t)h + CPM_ID_FIRST;
    e->parent = OOFS_ID_ROOT;
    e->kind = OOFS_KIND_FILE;
    e->flags = (uint16_t)((d[9] & 0x80u ? OOFS_FL_LOCKED : 0) | (d[10] & 0x80u ? OOFS_FL_SYSTEM : 0) |
                          (d[11] & 0x80u ? OOFS_FL_ARCHIVED : 0));
    for (j = 1; j < 9; j++) {
        x = (uint8_t)(d[j] & 0x7Fu);
        e->name[n++] = x;
    }
    while (n && e->name[n - 1] == ' ')
        n--;
    if ((d[9] & 0x7Fu) != ' ' || (d[10] & 0x7Fu) != ' ' || (d[11] & 0x7Fu) != ' ') {
        e->name[n++] = '.';
        for (j = 9; j < 12; j++)
            e->name[n++] = (uint8_t)(d[j] & 0x7Fu);
        while (e->name[n - 1] == ' ')
            n--;
    }
    e->name_length = n;
    oofs_type_by_ext(e->name, n, e->type, e->creator);
    if (s) {
        if (c->mode & M_ACCESS)
            e->accessed = stamp_date(s);
        else
            e->created = stamp_date(s);
        e->modified = stamp_date(s + 4);
    }
    e->attr_length = (d[1] | d[2] | d[3] | d[4]) & 0x80u ? 1u : 0u;
    scan(c, h, 0, &last);
    e->data_length = length_of(c, last);
}

uint16_t cpm_files(struct cpm *c, uint8_t u)
{
    uint16_t i, n = 0;

    for (i = 0; i < c->f->maxdir; i++)
        if (is_head(c, i, u))
            n++;
    return n;
}

void cpm_label(struct cpm *c, char *out)
{
    const uint8_t *d;
    uint8_t j, n = 0;

    out[0] = 0;
    if (c->label == 0xFFFFu)
        return;
    d = ent(c, c->label);
    for (j = 1; j < 9; j++)
        out[n++] = (char)(d[j] & 0x7Fu);
    while (n && out[n - 1] == ' ')
        n--;
    if ((d[9] & 0x7Fu) != ' ' || (d[10] & 0x7Fu) != ' ' || (d[11] & 0x7Fu) != ' ') {
        out[n++] = '.';
        for (j = 9; j < 12; j++)
            out[n++] = (char)(d[j] & 0x7Fu);
        while (out[n - 1] == ' ')
            n--;
    }
    out[n] = 0;
}

int cpm_get(struct cpm *c, uint8_t u, uint32_t id, struct oofs_entry *e)
{
    uint16_t h;

    if (id == OOFS_ID_ROOT) {
        memset(e, 0, sizeof *e);
        e->id = OOFS_ID_ROOT;
        e->kind = OOFS_KIND_FOLDER;
        e->entries = cpm_files(c, u);
        e->change = c->change;
        return OOFS_OK;
    }
    if (head_of(c, u, id, &h))
        return OOFS_ENOENT;
    fill(c, h, e);
    return OOFS_OK;
}

/* The head of user u's file named nm: its index, or 0xFFFF. */
static uint16_t find(struct cpm *c, uint8_t u, const uint8_t *nm)
{
    uint16_t i;

    for (i = 0; i < c->f->maxdir; i++)
        if (is_head(c, i, u) && name_is(ent(c, i), nm))
            return i;
    return 0xFFFFu;
}

int cpm_lookup(struct cpm *c, uint8_t u, const uint8_t *name, uint16_t len, struct oofs_entry *e)
{
    uint8_t nm[11];
    uint16_t h;

    if (parse(name, len, nm))
        return OOFS_ENOENT;             /* a name CP/M can't hold names nothing here */
    h = find(c, u, nm);
    if (h == 0xFFFFu)
        return OOFS_ENOENT;
    fill(c, h, e);
    return OOFS_OK;
}

int cpm_readdir(struct cpm *c, uint8_t u, uint16_t *cursor, struct oofs_entry *e)
{
    uint16_t i;

    for (i = *cursor; i < c->f->maxdir; i++)
        if (is_head(c, i, u)) {
            *cursor = (uint16_t)(i + 1);
            fill(c, i, e);
            return OOFS_OK;
        }
    *cursor = c->f->maxdir;
    return OOFS_ENOENT;
}

/* A free entry (not an SFCB's place): its index, or OOFS_ENOSPC: the directory is full. */
static int efree(struct cpm *c, uint16_t *idx)
{
    uint16_t i;

    for (i = 0; i < c->f->maxdir; i++) {
        if (c->stamps && (i & 3u) == 3u)
            continue;
        if (ent(c, i)[0] == E5) {
            *idx = i;
            return OOFS_OK;
        }
    }
    return OOFS_ENOSPC;
}

int cpm_create(struct cpm *c, uint8_t u, const uint8_t *name, uint16_t len, struct oofs_entry *e)
{
    uint8_t nm[11], *d, *s;
    uint16_t i;
    int err;

    if (c->rdonly)
        return OOFS_EROFS;
    if ((err = parse(name, len, nm)) != 0)
        return err;
    if (find(c, u, nm) != 0xFFFFu)
        return OOFS_EEXIST;
    if ((err = efree(c, &i)) != 0)
        return err;
    d = ent(c, i);
    memset(d, 0, 32);
    d[0] = u;
    memcpy(d + 1, nm, 11);
    touch(c, i);
    if ((s = sfcb(c, i)) != 0) {
        memset(s, 0, 10);
        touch(c, (uint16_t)(i | 3u));
    }
    stamp(c, i, (uint8_t)(M_CREATE | M_ACCESS | M_UPDATE));
    c->change++;
    if (e)
        fill(c, i, e);
    return OOFS_OK;
}

/* ---- data ---- */

/* A free block, first fit. One freed since the directory was last written is held: the directory on the card still
 * names it for the file it was freed from, and new bytes in it would be that file's after a crash. Only when no
 * other is free is the directory written (cpm_sync), and the held ones taken. */
static int balloc(struct cpm *c, uint16_t *b)
{
    uint16_t i;
    uint8_t h;
    int err;

    for (;;) {
        for (i = c->dirblocks; i <= c->f->dsm; i++) {
            h = c->held[i >> 3];
            if (!used(c, i) && !((h >> (i & 7u)) & 1u)) {
                mark(c, i, 1);
                c->nfree--;
                *b = i;
                return OOFS_OK;
            }
        }
        if (!c->nheld)
            return OOFS_ENOSPC;
        if ((err = cpm_sync(c)) != 0)
            return err;
    }
}

static void bfree(struct cpm *c, uint16_t b)
{
    if (b && b <= c->f->dsm && used(c, b)) {
        mark(c, b, 0);
        c->held[b >> 3] = (uint8_t)(c->held[b >> 3] | 1u << (b & 7u));
        c->nheld = 1;
        c->nfree++;
    }
}

/* The disk's logical byte of a file's byte p in block b. */
static uint32_t at(struct cpm *c, uint16_t b, uint32_t p)
{
    return c->boot + (uint32_t)b * c->f->bls + ((uint16_t)p & (uint16_t)(c->f->bls - 1u));
}

static uint16_t slot_of(struct cpm *c, uint32_t p)
{
    return (uint16_t)((uint16_t)(p / c->f->bls) & (uint16_t)(slots(c) - 1u));
}

/* The window entry for the file's byte p (scan()ing again if p is past it); 0xFFFF none. */
static uint16_t win_for(struct cpm *c, uint16_t h, uint32_t p)
{
    uint16_t k = (uint16_t)(p / c->ebytes), last, idx;

    if (k < c->k0 || (uint16_t)(k - c->k0) >= CPM_WIN)
        scan(c, h, k, &last);
    idx = c->win[k - c->k0];
    return idx;
}

/* Bytes [p, p + n) of head h's file from src (or zeros, src 0), entries and blocks made as needed; *done counts what
 * was written. Entries' X and RC aren't set here: set_len()'s. */
static int put(struct cpm *c, uint16_t h, uint32_t p, const uint8_t *src, uint32_t n, uint32_t *done)
{
    uint32_t end = p + n, blk0;
    uint16_t idx, s, b, piece, off, k, last;
    uint8_t *d;
    int err;

    *done = 0;
    scan(c, h, (uint16_t)(p / c->ebytes), &last);
    while (p < end) {
        idx = win_for(c, h, p);
        k = (uint16_t)(p / c->ebytes);
        if (idx == 0xFFFFu) {           /* a new entry for this part of the file: the head's name and attributes */
            if ((err = efree(c, &idx)) != 0)
                return err;
            d = ent(c, idx);
            memcpy(d, ent(c, h), 12);
            memset(d + 12, 0, 20);
            setx(d, (uint16_t)(k << c->exs));
            touch(c, idx);
            c->win[k - c->k0] = idx;
        }
        d = ent(c, idx);
        s = slot_of(c, p);
        b = bptr(c, d, s);
        off = (uint16_t)((uint16_t)p & (uint16_t)(c->f->bls - 1u));
        piece = (uint16_t)(c->f->bls - off);
        if (piece > end - p)
            piece = (uint16_t)(end - p);
        if (!b) {
            if ((err = balloc(c, &b)) != 0)
                return err;
            setptr(c, d, s, b);
            touch(c, idx);
            blk0 = c->boot + (uint32_t)b * c->f->bls;
            if (!src || piece < c->f->bls) {
                if ((err = xfer(c, blk0, 0, c->f->bls, XF_ZERO)) != 0)
                    return err;
            }
            if (!src) {
                p += piece;
                *done += piece;
                continue;
            }
        }
        err = xfer(c, at(c, b, p), src ? (uint8_t *)src + *done : 0, piece, src ? XF_WRITE : XF_ZERO);
        if (err)
            return err;
        p += piece;
        *done += piece;
    }
    return OOFS_OK;
}

/* Head h's file made len bytes long in its entries: each before the last full (X its last extent, RC 128), the last's
 * X, RC and S1 as len says, its blocks past len freed, and every entry past it freed. The head stays. */
static void set_len(struct cpm *c, uint16_t h, uint32_t len)
{
    uint8_t hn[12], *d;
    uint32_t recs = (len + 127u) >> 7, inlast;
    uint16_t i, k, s, lastx = 0, klast = 0, nb = 0, rc = 0, exm = (uint16_t)((1u << c->exs) - 1u);

    if (recs) {
        lastx = (uint16_t)((recs - 1u) >> 7);
        klast = (uint16_t)(lastx >> c->exs);
        inlast = len - (uint32_t)klast * c->ebytes;
        nb = (uint16_t)((inlast + c->f->bls - 1u) / c->f->bls);
        rc = (uint16_t)(recs - (uint32_t)lastx * 128u);
    }
    memcpy(hn, ent(c, h), 12);
    for (i = 0; i < c->f->maxdir; i++) {
        d = ent(c, i);
        if (d[0] != hn[0] || !same_name(d, hn))
            continue;
        k = (uint16_t)(xof(d) >> c->exs);
        if (k > klast && i != h) {
            for (s = 0; s < slots(c); s++)
                bfree(c, bptr(c, d, s));
            memset(d, E5, 32);
            touch(c, i);
            continue;
        }
        if (k > klast)
            k = klast;                  /* (the head, should it say otherwise) */
        if (k == klast) {
            for (s = nb; s < slots(c); s++) {
                bfree(c, bptr(c, d, s));
                setptr(c, d, s, 0);
            }
            setx(d, lastx);
            d[13] = (uint8_t)((uint16_t)len & 127u);
            d[15] = (uint8_t)rc;
        } else {
            setx(d, (uint16_t)((k << c->exs) + exm));
            d[13] = 0;
            d[15] = 128u;
        }
        touch(c, i);
    }
}

/* A write's changes: the archive flag (t3') cleared in every entry, the update stamp. */
static void changed(struct cpm *c, uint16_t h)
{
    uint8_t hn[12], *d;
    uint16_t i;

    memcpy(hn, ent(c, h), 12);
    for (i = 0; i < c->f->maxdir; i++) {
        d = ent(c, i);
        if (d[0] == hn[0] && same_name(d, hn) && (d[11] & 0x80u)) {
            d[11] = (uint8_t)(d[11] & 0x7Fu);
            touch(c, i);
        }
    }
    stamp(c, h, M_UPDATE);
    c->change++;
}

#define CPM_MAX_LENGTH  0x2000000UL     /* 2,048 extents of 16 KB: S2's 6 bits and EX's 5 */

int cpm_read(struct cpm *c, uint8_t u, uint32_t id, uint32_t pos, void *buf, uint32_t n, uint32_t *done)
{
    uint8_t *out = (uint8_t *)buf;
    uint32_t len, end;
    uint16_t h, last, idx, b, piece, off;
    int err;

    *done = 0;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    scan(c, h, (uint16_t)(pos / c->ebytes), &last);
    len = length_of(c, last);
    if (pos >= len)
        return OOFS_OK;
    end = n > len - pos ? len : pos + n;
    while (pos < end) {
        idx = win_for(c, h, pos);
        off = (uint16_t)((uint16_t)pos & (uint16_t)(c->f->bls - 1u));
        piece = (uint16_t)(c->f->bls - off);
        if (piece > end - pos)
            piece = (uint16_t)(end - pos);
        b = idx == 0xFFFFu ? 0 : bptr(c, ent(c, idx), slot_of(c, pos));
        if (!b)
            memset(out + *done, 0, piece);      /* a hole (a sparse file of CP/M 3's): zeros */
        else if ((err = xfer(c, at(c, b, pos), out + *done, piece, XF_READ)) != 0)
            return err;
        pos += piece;
        *done += piece;
    }
    return OOFS_OK;
}

int cpm_write(struct cpm *c, uint8_t u, uint32_t id, uint32_t pos, const void *buf, uint32_t n, uint32_t *done)
{
    uint32_t len, got = 0;
    uint16_t h, last;
    int err;

    *done = 0;
    if (c->rdonly)
        return OOFS_EROFS;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    if (pos > CPM_MAX_LENGTH || n > CPM_MAX_LENGTH - pos)
        return OOFS_EFBIG;
    if (!n)
        return OOFS_OK;
    scan(c, h, 0, &last);
    len = length_of(c, last);
    err = OOFS_OK;
    if (pos > len) {                    /* the gap: zeros */
        err = put(c, h, len, 0, pos - len, &got);
        if (err) {
            if (got)
                set_len(c, h, len + got);
            changed(c, h);
            return err;
        }
    }
    err = put(c, h, pos, (const uint8_t *)buf, n, done);
    if (pos + *done > len || got)
        set_len(c, h, pos + *done > len ? pos + *done : len + got);
    else if (err)
        set_len(c, h, len);             /* a block taken past the end and not written: freed */
    changed(c, h);
    return err;
}

int cpm_truncate(struct cpm *c, uint8_t u, uint32_t id, uint32_t len)
{
    uint32_t cur, got = 0;
    uint16_t h, last;
    int err = OOFS_OK;

    if (c->rdonly)
        return OOFS_EROFS;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    if (len > CPM_MAX_LENGTH)
        return OOFS_EFBIG;
    scan(c, h, 0, &last);
    cur = length_of(c, last);
    if (len > cur) {
        err = put(c, h, cur, 0, len - cur, &got);
        set_len(c, h, cur + got);
    } else
        set_len(c, h, len);
    changed(c, h);
    return err;
}

int cpm_remove(struct cpm *c, uint8_t u, uint32_t id)
{
    uint8_t hn[12], *d;
    uint16_t h, i, s;
    int err;

    if (c->rdonly)
        return OOFS_EROFS;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    memcpy(hn, ent(c, h), 12);
    for (i = 0; i < c->f->maxdir; i++) {
        d = ent(c, i);
        if (!same_name(d, hn))
            continue;
        if (d[0] == u) {
            for (s = 0; s < slots(c); s++)
                bfree(c, bptr(c, d, s));
        } else if (!(c->f->os3 && d[0] == u + 16u))     /* and its XFCB (its password), as CP/M 3 deletes it */
            continue;
        memset(d, E5, 32);
        touch(c, i);
    }
    c->change++;
    return OOFS_OK;
}

int cpm_rename(struct cpm *c, uint8_t u, uint32_t id, const uint8_t *name, uint16_t len)
{
    uint8_t nm[11], hn[12], *d, j;
    uint16_t h, i, other;
    int err;

    if (c->rdonly)
        return OOFS_EROFS;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    if ((err = parse(name, len, nm)) != 0)
        return err;
    other = find(c, u, nm);
    if (other != 0xFFFFu && other != h)
        return OOFS_EEXIST;
    memcpy(hn, ent(c, h), 12);
    for (i = 0; i < c->f->maxdir; i++) {
        d = ent(c, i);
        if (!same_name(d, hn) || !(d[0] == u || (c->f->os3 && d[0] == u + 16u)))
            continue;
        for (j = 0; j < 11; j++)
            d[1 + j] = (uint8_t)((d[1 + j] & 0x80u) | nm[j]);
        touch(c, i);
    }
    c->change++;
    return OOFS_OK;
}

/* Bits of every entry of head h's file: byte at, bit 7, set to on. */
static void every(struct cpm *c, uint16_t h, uint8_t at_, int on)
{
    uint8_t hn[12], *d;
    uint16_t i;

    memcpy(hn, ent(c, h), 12);
    for (i = 0; i < c->f->maxdir; i++) {
        d = ent(c, i);
        if (d[0] == hn[0] && same_name(d, hn)) {
            d[at_] = (uint8_t)(on ? d[at_] | 0x80u : d[at_] & 0x7Fu);
            touch(c, i);
        }
    }
}

int cpm_set(struct cpm *c, uint8_t u, uint32_t id, uint16_t which, const struct oofs_entry *e)
{
    uint8_t *s, t[8];
    uint16_t h;
    int err;

    if (c->rdonly)
        return OOFS_EROFS;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    s = sfcb(c, h);
    /* Everything checked first, so that a refusal changes nothing. */
    if (which & (FSW_TYPE | FSW_CREATOR | FSW_FINDER))
        return CPM_EUNSUPP;
    if ((which & FSW_FLAGS) && (e->flags & ~(OOFS_FL_LOCKED | OOFS_FL_SYSTEM | OOFS_FL_ARCHIVED)))
        return CPM_EUNSUPP;
    if (which & (FSW_CREATED | FSW_MODIFIED | FSW_ACCESSED)) {
        if (!s)
            return CPM_EUNSUPP;
        if ((which & FSW_CREATED) && (c->mode & M_ACCESS))
            return CPM_EUNSUPP;
        if ((which & FSW_ACCESSED) && !(c->mode & M_ACCESS))
            return CPM_EUNSUPP;
        if (((which & (FSW_CREATED | FSW_ACCESSED)) &&
             date_stamp((which & FSW_ACCESSED) ? e->accessed : e->created, t)) ||
            ((which & FSW_MODIFIED) && date_stamp(e->modified, t + 4)))
            return OOFS_ERANGE;
    }
    if (which & FSW_FLAGS) {
        every(c, h, 9, (e->flags & OOFS_FL_LOCKED) != 0);
        every(c, h, 10, (e->flags & OOFS_FL_SYSTEM) != 0);
        every(c, h, 11, (e->flags & OOFS_FL_ARCHIVED) != 0);
    }
    if (which & (FSW_CREATED | FSW_ACCESSED))
        memcpy(s, t, 4);
    if (which & FSW_MODIFIED)
        memcpy(s + 4, t + 4, 4);
    if (s)
        touch(c, (uint16_t)(h | 3u));
    c->change++;
    return OOFS_OK;
}

int cpm_opened(struct cpm *c, uint8_t u, uint32_t id)
{
    uint16_t h;
    int err;

    if (c->rdonly || !(c->mode & M_ACCESS))
        return OOFS_OK;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    stamp(c, h, M_ACCESS);
    return OOFS_OK;
}

int cpm_fattr_get(struct cpm *c, uint8_t u, uint32_t id, uint8_t *bits)
{
    const uint8_t *d;
    uint16_t h;
    int err;

    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    d = ent(c, h);
    *bits = (uint8_t)((d[1] >> 7) | (d[2] >> 7) << 1 | (d[3] >> 7) << 2 | (d[4] >> 7) << 3);
    return OOFS_OK;
}

int cpm_fattr_set(struct cpm *c, uint8_t u, uint32_t id, uint8_t bits)
{
    uint16_t h;
    uint8_t j;
    int err;

    if (c->rdonly)
        return OOFS_EROFS;
    if ((err = head_of(c, u, id, &h)) != 0)
        return err;
    if (bits & 0xF0u)
        return OOFS_ERANGE;
    for (j = 0; j < 4; j++)
        every(c, h, (uint8_t)(1 + j), (bits >> j) & 1u);
    c->change++;
    return OOFS_OK;
}
