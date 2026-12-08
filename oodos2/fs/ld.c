/* ld.c: OODOS 2.x's loader (stage S7; hw/future/s7-loader.md; D3): a .816 program read from a path, checked, its
 * segments given memory for their owner, read, relocated and their BSS zeroed. The format is the OODOS 2.x
 * Programmer's Guide's chapter 6 (docs/oodos2-programmers-guide/06-the-816-format.md); tools/mk816.py writes it,
 * and its read816 checks a file as this does.
 *
 * It runs in OOFS.BIN, beside the file group whose volumes it reads (fs.c's fs_lopen and fs_lread), entered by the
 * kernel's shim (kernel/run.s, ld_args). The kernel does the rest: the process record, the bank 0 stack, direct page
 * and command line, the start, and at the program's end everything its ID holds freed, these pages too. So a
 * refusal here frees nothing itself: the kernel frees by the owner.
 *
 * vbcc's rules (D2, s1-toolchain.md): -O0; int is 16 bits; a 32-bit value is cast to a byte, never masked. */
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
#define LD_RELS         64      /* relocations read at once */

static uint8_t hdr[X8_HDRSIZE];
static uint8_t segt[LD_SEGS * XS_SIZE];
static uint8_t rels[LD_RELS * 4];
static uint32_t base[LD_SEGS];
static uint32_t fsz[LD_SEGS];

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

/* The relocations, in pieces of LD_RELS: each checked, then applied. */
static unsigned relocate(uint8_t nseg, uint32_t nrel, uint32_t roff)
{
    uint32_t done = 0, v, b;
    uint16_t k, i, off;
    uint8_t s, kind, t, *p;
    unsigned e;

    while (done < nrel) {
        k = nrel - done > LD_RELS ? (uint16_t)LD_RELS : (uint16_t)(nrel - done);
        if ((e = fs_lread(roff + done * 4, rels, (uint16_t)(k * 4))) != 0)
            return e;
        for (i = 0; i < k; i++) {
            off = get16(rels + i * 4);
            s = rels[i * 4 + 2];
            kind = (uint8_t)(rels[i * 4 + 3] >> 6);
            t = (uint8_t)(rels[i * 4 + 3] & 0x3F);
            if (s >= nseg || t >= nseg || kind == 0 || (uint32_t)off + (kind == XR_LONG ? 3u : 1u) > fsz[s])
                return E_BADPROG;
            p = (uint8_t *)(base[s] + off);
            b = base[t];
            if (kind == XR_HIGH)
                p[0] = (uint8_t)(p[0] + (uint8_t)(b >> 8));
            else if (kind == XR_BANK)
                p[0] = (uint8_t)(p[0] + (uint8_t)(b >> 16));
            else {
                v = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
                v += b;
                p[0] = (uint8_t)v;
                p[1] = (uint8_t)(v >> 8);
                p[2] = (uint8_t)(v >> 16);
            }
        }
        done += k;
    }
    return 0;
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
    if ((e = fs_lread(0, hdr, X8_HDRSIZE)) != 0)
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
    if ((e = fs_lread(hlen, segt, (uint16_t)(nseg * XS_SIZE))) != 0)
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
    default:
        return E_NOFUNC;
    }
}

#if defined(__VBCC__) || defined(__OOCC_LARGE__)
/* The kernel's LDA_ layout (kernel.inc), byte for byte: vbcc and oocc pack structs (not checked on the host). */
typedef char ld_check_sizes[(sizeof(struct ld_args) == 28 && sizeof(struct proc_cwd) == 8 &&
                             sizeof(struct proc_stdio) == 10) ? 1 : -1];
#endif
