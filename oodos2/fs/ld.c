/* ld.c: OODOS 2.x's loader (stage S7; hw/future/s7-loader.md; D3): a .816 program read from a path, checked, its
 * segments given memory for their owner, read, relocated and their BSS zeroed. The format is the OODOS 2.x
 * Programmer's Guide's chapter 6 (docs/oodos2-programmers-guide/06-the-816-format.md); oocc's ld65 writes it, and
 * tools/read816.py checks a file as this does.
 *
 * It runs in OOFS.BIN, beside the file group whose volumes it reads (fs.c's fs_lopen and fs_lread), entered by the
 * kernel's shim (kernel/run.s, ld_args). The kernel does the rest: the process record, the bank 0 stack, direct page
 * and command line, the start, and at the program's end everything its ID holds freed, these pages too. So a
 * refusal here frees no segment: the kernel frees by the owner. (The relocations' memory is the kernel's own, taken and
 * freed in relocate.)
 *
 * int is 16 bits on the OO-2 (D2). */
#include <string.h>
#include "fs.h"

/* The header, little-endian (the book's chapter 6). */
#define X8_MAGIC0       'O'
#define X8_HDRLEN       4       /* 2: the header's length, X8_HDRSIZE or more */
#define X8_VERSION      6       /* 2: the format's version: 1 to LD_VERSION are read */
#define X8_FLAGS        8       /* 2: none yet: 0 */
#define X8_CPU          10      /* 1: 1, the 65C816 in native mode */
#define X8_NSEG         11      /* 1: segments, 1 to LD_SEGS */
#define X8_ESEG         12      /* 1: the entry's segment */
#define X8_DBR          13      /* 1: the segment whose bank is the data bank at the start */
#define X8_EOFF         14      /* 2: the entry's offset in its segment */
#define X8_STACK        16      /* 2: the stack's bytes, 0 for 4096 */
#define X8_DP           18      /* 2: the direct page's bytes, 0 for 256 */
#define X8_NREL         20      /* 4: relocations */
#define X8_RELOFF       24      /* 4: where they are in the file */
#define X8_RESERVED     28      /* 4: reserved, 0 (a loader refuses one that isn't) */
#define X8_HDRSIZE      32
/* A segment's entry, 16 bytes, from the header's length on. */
#define XS_KIND         0       /* 1: XK_ */
#define XS_FLAGS        1       /* 1: XSF_ONEBANK, which version 1 requires */
#define XS_ALIGN        2       /* 1: log2 of its alignment: 8 (a page) or 16 (a bank) */
#define XS_MSIZE        4       /* 4: its bytes in memory, 1 to 65,536 */
#define XS_FSIZE        8       /* 4: its bytes in the file, the first of them; the rest zeroed */
#define XS_FOFF         12      /* 4: where they are in the file */
#define XS_SIZE         16
#define XK_CODE         1
#define XK_RODATA       2
#define XK_DATA         3
#define XK_BSS          4
#define XSF_ONEBANK     0x01
/* A relocation, 4 bytes: the offset (2) in a segment (1), then its kind (bits 7-6) and its target (bits 5-0). */
#define XR_HIGH         1       /* a byte: + the target's page in its bank (an address's high byte) */
#define XR_BANK         2       /* a byte: + the target's bank */
#define XR_LONG         3       /* 3 bytes, a 24-bit address: + the target's address */

#define LD_VERSION      1
#define LD_SEGS         16
#define LD_STACK_DEF    4096u
#define LD_STACK_MAX    16384u
#define LD_DP_MAX       256u
#define LD_CHUNK        32768u  /* a read or a zeroing at once: within a 16-bit count */
#define LD_RELS         64      /* relocations read at once with no memory to read more into */

static uint8_t head[X8_HDRSIZE + LD_SEGS * XS_SIZE];    /* the file's start: the header, and mostly the segments too */
#define hdr head
static uint8_t segt[LD_SEGS * XS_SIZE];
static uint8_t rels[LD_RELS * 4];
static uint32_t base[LD_SEGS];
static uint32_t fsz[LD_SEGS];

/* ld_apply's (ldrel.s): the segments there are, and of each where it is (the address in its bank, the bank) and what a
 * relocation may change: rl_fit 0 nothing (no bytes in the file), 1 a byte, 2 a byte or three; and the last offset of a
 * byte, and of three. */
uint16_t rl_nseg, rl_lo[LD_SEGS], rl_bank[LD_SEGS], rl_fit[LD_SEGS], rl_last1[LD_SEGS], rl_last3[LD_SEGS];

/* The n (1 or more) relocations at p, within a bank: each checked, then applied. 0, or 1 at the first that is bad. */
unsigned ld_apply(const uint8_t *p, uint16_t n);

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* n bytes zeroed at address a (within one bank). */
static void zero(uint32_t a, uint32_t n)
{
    uint16_t k;

    while (n) {
        k = n > LD_CHUNK ? (uint16_t)LD_CHUNK : (uint16_t)n;
        memset((uint8_t *)a, 0, k);
        a += k;
        n -= k;
    }
}

/* The relocations: read into memory taken for them, LD_CHUNK bytes of them at most and as many pages as there are, or
 * with no memory for that, half, and so on down to rels; and applied. */
static unsigned relocate(uint8_t nseg, uint32_t nrel, uint32_t roff)
{
    uint8_t *mem = 0, *p = rels;
    uint32_t left;
    uint16_t k, cap = LD_RELS;
    unsigned e = 0;
    uint8_t i;

    if (!nrel)
        return 0;
    rl_nseg = nseg;
    for (i = 0; i < nseg; i++) {
        rl_lo[i] = (uint16_t)base[i];
        rl_bank[i] = (uint16_t)(base[i] >> 16);
        rl_fit[i] = fsz[i] == 0 ? 0 : fsz[i] < 3 ? 1 : 2;
        rl_last1[i] = (uint16_t)(fsz[i] - 1);
        rl_last3[i] = (uint16_t)(fsz[i] - 3);
    }
    if (nrel > LD_RELS) {
        k = nrel > LD_CHUNK / 4 ? (uint16_t)LD_CHUNK : (uint16_t)(nrel * 4);
        for (k = (uint16_t)((k + 255u) >> 8); k > 1 && (mem = (uint8_t *)kp_alloc(k)) == 0; k >>= 1)
            ;
        if (mem) {
            p = mem;
            cap = (uint16_t)(k << 6);
        }
    }
    for (left = nrel; left && !e; left -= k, roff += (uint32_t)k * 4) {
        k = left > cap ? cap : (uint16_t)left;
        e = fs_lread(roff, p, (uint16_t)(k * 4));
        if (!e && ld_apply(p, k))
            e = E_BADPROG;
    }
    if (mem)
        kp_free(mem);
    return e;
}

/* LD_LOAD: the program at a->ptr, for a->owner. */
static unsigned load(struct ld_args *a)
{
    uint8_t *proc = a->proc, *se;
    uint32_t len, ms, fo, at, n;
    uint16_t hlen, ver, stack, dp, eoff, k;
    uint8_t nseg, eseg, dbr, i;
    unsigned e;

    if ((e = fs_lopen(proc, (const char *)a->ptr, &len)) != 0)
        return e;
    if (len < X8_HDRSIZE)
        return E_BADPROG;
    k = len > sizeof head ? (uint16_t)sizeof head : (uint16_t)len;
    if ((e = fs_lread(0, head, k)) != 0)
        return e;
    hlen = get16(hdr + X8_HDRLEN);
    ver = get16(hdr + X8_VERSION);
    nseg = hdr[X8_NSEG];
    eseg = hdr[X8_ESEG];
    dbr = hdr[X8_DBR];
    eoff = get16(hdr + X8_EOFF);
    stack = get16(hdr + X8_STACK);
    dp = get16(hdr + X8_DP);
    if (memcmp(hdr, "O816", 4) || hlen < X8_HDRSIZE || ver < 1 || ver > LD_VERSION || get16(hdr + X8_FLAGS)
        || hdr[X8_CPU] != 1 || nseg < 1 || nseg > LD_SEGS || eseg >= nseg || dbr >= nseg || stack > LD_STACK_MAX
        || dp > LD_DP_MAX || get32(hdr + X8_RESERVED) || (uint32_t)hlen + (uint32_t)nseg * XS_SIZE > len)
        return E_BADPROG;
    if (get32(hdr + X8_NREL) && (get32(hdr + X8_NREL) > (len >> 2) || get32(hdr + X8_RELOFF) > len
                                 || get32(hdr + X8_RELOFF) + get32(hdr + X8_NREL) * 4 > len))
        return E_BADPROG;
    if ((uint32_t)hlen + (uint32_t)nseg * XS_SIZE <= k)
        memcpy(segt, head + hlen, (uint16_t)(nseg * XS_SIZE));
    else if ((e = fs_lread(hlen, segt, (uint16_t)(nseg * XS_SIZE))) != 0)
        return e;
    /* Every segment checked before any memory is taken. */
    for (i = 0; i < nseg; i++) {
        se = segt + i * XS_SIZE;
        ms = get32(se + XS_MSIZE);
        fsz[i] = get32(se + XS_FSIZE);
        fo = get32(se + XS_FOFF);
        if (se[XS_KIND] < XK_CODE || se[XS_KIND] > XK_BSS || se[XS_FLAGS] != XSF_ONEBANK
            || (se[XS_ALIGN] != 8 && se[XS_ALIGN] != 16) || se[3] || ms < 1 || ms > 0x10000UL || fsz[i] > ms
            || (se[XS_KIND] == XK_BSS && fsz[i]) || (fsz[i] && (fo > len || fsz[i] > len - fo)))
            return E_BADPROG;
    }
    if (segt[eseg * XS_SIZE + XS_KIND] != XK_CODE || eoff >= fsz[eseg])
        return E_BADPROG;
    /* Memory, each segment a run of pages within one bank (from a bank's start if it asks), the owner's. */
    for (i = 0; i < nseg; i++) {
        se = segt + i * XS_SIZE;
        ms = get32(se + XS_MSIZE);
        base[i] = kp_own((unsigned)((ms + 255) >> 8),
                         a->owner | KP_NOCROSS | (se[XS_ALIGN] == 16 ? KP_BANK : 0u));
        if (!base[i])
            return E_NOMEM;
    }
    /* Its bytes read, the rest of it zeroed. */
    for (i = 0; i < nseg; i++) {
        se = segt + i * XS_SIZE;
        fo = get32(se + XS_FOFF);
        at = 0;
        while (at < fsz[i]) {
            n = fsz[i] - at;
            k = n > LD_CHUNK ? (uint16_t)LD_CHUNK : (uint16_t)n;
            if ((e = fs_lread(fo + at, (uint8_t *)(base[i] + at), k)) != 0)
                return e;
            at += k;
        }
        zero(base[i] + fsz[i], get32(se + XS_MSIZE) - fsz[i]);
    }
    if ((e = relocate(nseg, get32(hdr + X8_NREL), get32(hdr + X8_RELOFF))) != 0)
        return e;
    a->entry = base[eseg] + eoff;
    a->dbr = (uint8_t)(base[dbr] >> 16);
    a->stack = stack ? stack : (uint16_t)LD_STACK_DEF;
    a->dp = dp ? dp : (uint16_t)LD_DP_MAX;
    /* The child's current volume and folder: its caller's (D6). */
    memcpy(a->child + FS_PR_VOLUME, proc + FS_PR_VOLUME, 6);
    /* (2.14, oodos issue 40) Its file, for PROC_PATH. */
    fs_lwhere(a->child);
    return 0;
}

/* ---- (2.14, oodos issue 40) the environment: PROC_ENVGET, PROC_ENVSET and PROC_ENVLIST ----
 *
 * A process's variables are a run of pages its ID owns, within a bank: its record's FS_PR_ENV, the first page, and
 * FS_PR_ENVN, how many (0 for none). The kernel copies its parent's into new pages at its load (kernel/run.s's
 * run_env), and frees them with all else it holds at its end. In them, in the order they were first set, each
 * variable as NAME=VALUE and a 0; then a 0, unless they fill the pages to the last byte. The format is the kernel's
 * own: programs reach it only through the calls. A set that changes how many pages it needs builds it afresh in a new
 * run and then gives the old one up, so on an error it is as it was. */

static uint8_t nm[ENV_NAME_MAX + 1];    /* the call's name */
static uint8_t val[ENV_VALUE_MAX + 1];  /* PROC_ENVSET's value */

/* 1 if n bytes at p would cross a bank (fs.c's). */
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

/* The caller's block at p: 1 if it is there, of min bytes at least by its length word, within a bank. */
static int block_ok(const void *p, uint16_t min)
{
    return p && !crosses(p, min) && get16((const uint8_t *)p) >= min;
}

static uint8_t upper(uint8_t c)
{
    return c >= 'a' && c <= 'z' ? (uint8_t)(c - 32) : c;
}

/* The caller's name at s into nm: its length, 1 to ENV_NAME_MAX; 0 if it isn't a name (letters, digits and '_', not
 * starting with a digit). */
static uint16_t env_name(const char *s)
{
    const uint8_t *p = (const uint8_t *)s;
    uint16_t i;
    uint8_t c;

    if (!p)
        return 0;
    for (i = 0; ; i++) {
        if (crosses(p, (uint32_t)i + 1))
            return 0;
        c = p[i];
        if (!c)
            return i;
        if (i >= ENV_NAME_MAX)
            return 0;
        if (!((upper(c) >= 'A' && upper(c) <= 'Z') || c == '_' || (i && c >= '0' && c <= '9')))
            return 0;
        nm[i] = c;
    }
}

/* proc's variables: their first byte, 0 for none; *room the pages' bytes and *used those before the end. */
static uint8_t *env_of(const uint8_t *proc, uint16_t *room, uint16_t *used)
{
    uint8_t *e;
    uint16_t i = 0, n = proc[FS_PR_ENVN];

    *room = (uint16_t)(n << 8);
    *used = 0;
    if (!n)
        return 0;
    e = (uint8_t *)((uint32_t)get16(proc + FS_PR_ENV) << 8);
    while (i < *room && e[i]) {
        while (e[i])
            i++;
        i++;
    }
    *used = i;
    return e;
}

/* The variable named nm (n characters, compared without case) among e's used bytes: its offset, and *elen its bytes
 * with its 0; or used, *elen 0, if it isn't set. */
static uint16_t env_find(const uint8_t *e, uint16_t used, uint16_t n, uint16_t *elen)
{
    uint16_t at = 0, k, i;

    while (at < used) {
        for (k = at; e[k]; k++)
            ;
        if (k - at > n && e[at + n] == '=') {
            for (i = 0; i < n && upper(e[at + i]) == upper(nm[i]); i++)
                ;
            if (i == n) {
                *elen = (uint16_t)(k + 1 - at);
                return at;
            }
        }
        at = (uint16_t)(k + 1);
    }
    *elen = 0;
    return used;
}

/* PROC_ENVSET's change made: the variable at at (elen bytes, 0 if it isn't set) replaced by NAME=VALUE (nlen bytes;
 * 0 to remove it), from e (used bytes) into d, which may be e. The name keeps the case it was first set in. */
static void env_put(uint8_t *d, const uint8_t *e, uint16_t used, uint16_t at, uint16_t elen, uint16_t n,
                    uint16_t nlen, uint16_t vlen)
{
    if (d != e && at)
        memcpy(d, e, at);
    if (used > at + elen)
        memmove(d + at + nlen, e + at + elen, (size_t)(used - at - elen));
    if (!nlen)
        return;
    if (elen) {
        if (d != e)
            memcpy(d + at, e + at, n);
    } else
        memcpy(d + at, nm, n);
    d[at + n] = '=';
    memcpy(d + at + n + 1, val, vlen);
    d[at + n + 1 + vlen] = 0;
}

/* PROC_ENVGET (op LD_ENVGET), PROC_ENVSET and PROC_ENVLIST, for proc, its block at ptr. *len: A. */
static unsigned env_call(uint16_t op, uint8_t *proc, void *ptr, uint16_t *len)
{
    struct proc_env *b = (struct proc_env *)ptr;
    struct proc_cwd *l = (struct proc_cwd *)ptr;
    uint8_t *e, *d;
    uint16_t room, used, n, at, elen, vlen = 0, nlen = 0, size, pages;
    uint32_t got;
    const uint8_t *v;

    e = env_of(proc, &room, &used);
    if (op == LD_ENVLIST) {
        if (!block_ok(ptr, sizeof *l) || !l->buf || used + 1u > l->cap || crosses(l->buf, (uint32_t)used + 1))
            return E_BADARG;
        if (used)
            memcpy(l->buf, e, used);
        l->buf[used] = 0;
        *len = used;
        return 0;
    }
    if (!block_ok(ptr, sizeof *b) || (n = env_name(b->name)) == 0)
        return E_BADARG;
    at = env_find(e, used, n, &elen);
    if (op == LD_ENVGET) {
        if (!elen)
            return E_NOTFOUND;
        vlen = (uint16_t)(elen - n - 2);
        if (!b->buf || vlen + 1u > b->cap || crosses(b->buf, (uint32_t)vlen + 1))
            return E_BADARG;
        memcpy(b->buf, e + at + n + 1, (size_t)vlen + 1);
        *len = vlen;
        return 0;
    }
    /* PROC_ENVSET */
    *len = 0;
    if (b->buf) {
        v = (const uint8_t *)b->buf;
        for (vlen = 0; ; vlen++) {
            if (vlen > ENV_VALUE_MAX || crosses(v, (uint32_t)vlen + 1))
                return E_BADARG;
            if ((val[vlen] = v[vlen]) == 0)
                break;
        }
        nlen = (uint16_t)(n + vlen + 2);
    } else if (!elen)
        return 0;                       /* removing a name that isn't set */
    size = (uint16_t)(used - elen + nlen);
    if (size > ENV_MAX)
        return E_FULL;
    pages = (uint16_t)((size + 255u) >> 8);
    d = e;
    if (pages != room >> 8) {
        got = pages ? kp_own(pages, proc[FS_PR_ID] | KP_NOCROSS) : 0;
        if (!got && pages > room >> 8)
            return E_NOMEM;
        if (got || !pages)
            d = (uint8_t *)got;         /* (a smaller run that can't be had: the change made where it is) */
    }
    if (d)
        env_put(d, e, used, at, elen, n, nlen, vlen);
    if (d != e) {
        if (e)
            kp_ofree(e, proc[FS_PR_ID]);
        proc[FS_PR_ENVN] = (uint8_t)pages;
        proc[FS_PR_ENV] = (uint8_t)(got >> 8);
        proc[FS_PR_ENV + 1] = (uint8_t)(got >> 16);
        room = (uint16_t)(pages << 8);
    }
    if (size < room)
        d[size] = 0;
    return 0;
}

unsigned ld_call(struct ld_args *a)
{
    struct proc_cwd *b;
    uint16_t len = 0;
    unsigned e;

    switch (a->op) {
    case LD_LOAD:
        return load(a);
    case LD_CWD:
        b = (struct proc_cwd *)a->ptr;
        if (!b || get16((const uint8_t *)b) < sizeof *b)
            return E_BADARG;
        e = fs_cwd(a->proc, b->buf, b->cap, &len);
        a->ra = len;
        return e;
    case LD_STDIO:
        return fs_stdio(a->proc, a->ptr);
    case LD_OUTBUF:
        e = fs_outbuf((uint16_t)(uint32_t)a->ptr, &len);
        a->ra = len;
        return e;
    case LD_INHERIT:
        fs_inherit(a->proc, a->child);
        return 0;
    case LD_PATH:
        e = fs_path(a->proc, a->ptr, &len);
        a->ra = len;
        return e;
    case LD_ENVGET:
    case LD_ENVSET:
    case LD_ENVLIST:
        e = env_call(a->op, a->proc, a->ptr, &len);
        a->ra = len;
        return e;
    default:
        return E_NOFUNC;
    }
}

#if defined(__OOCC_LARGE__)
/* The kernel's LDA_ layout (kernel.inc), byte for byte: oocc packs structs (not checked on the host). */
typedef char ld_check_sizes[(sizeof(struct ld_args) == 28 && sizeof(struct proc_cwd) == 8 &&
                             sizeof(struct proc_stdio) == 10 && sizeof(struct proc_env) == 12 &&
                             sizeof(struct proc_path) == 10) ? 1 : -1];
#endif
