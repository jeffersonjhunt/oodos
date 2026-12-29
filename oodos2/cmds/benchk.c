/* benchk.c: BENCH's kernels (benchk.h). Portable C: every 16-bit result is cut back to 16 bits as it is made and
 * every product of two 16-bit values is taken in 32, so the OO-2 (int 16 bits) and the host (int 32) work out the
 * same bits. */
#include <string.h>
#include "benchk.h"

/* ---- a small random source: xorshift on 16 bits (7, 9, 8), never 0 ---- */
static uint16_t rnd;

static uint16_t next(void)
{
    uint16_t x = rnd;

    x = (uint16_t)(x ^ (uint16_t)((unsigned)x << 7));
    x = (uint16_t)(x ^ (uint16_t)(x >> 9));
    x = (uint16_t)(x ^ (uint16_t)((unsigned)x << 8));
    return rnd = x;
}

/* sum * 33 + v: how the kernels fold what they worked out into their checksum */
static uint32_t fold(uint32_t sum, uint32_t v)
{
    return (sum << 5) + sum + v;
}

/* ---- int: a small interpreter (a stack machine on 16-bit words) running a program of loops, calls and branches ---- */

enum { HALT, SKIP, LIT, LD, ST, ADD, SUB, XOR, AND, OR, SHL, SHR, MUL, DUP, DROP, JNZ, JMP, CALL, RET, DEC };

/* Its variables: a, b, c and i. Per run: a += $1234; then 200 times f(); f: a = (a + b) ^ (i << 1); b = (b + (a >> 3))
 * * 5 + 1; c ^= a + b; if a is odd, c += 7. */
#define V_A 0
#define V_B 1
#define V_C 2
#define V_I 3
#define P_LOOP 23
#define P_F 32
#define P_ODD 81
#ifndef BK_INT_COPY
#define BK_INT_COPY '1'                 /* the marker's last byte: benchk2.c's copy is '2' */
#endif
static const uint8_t prog[] = {
    /*  0 */ SKIP, 8, 'B', 'n', 'c', 'h', 'I', 'n', 't', BK_INT_COPY, /* BK_INT_MARK, BK_INT_MARK2 */
    /* 10 */ LIT, 0x34, 0x12, LD, V_A, ADD, ST, V_A,
    /* 18 */ LIT, 200, 0, ST, V_I,
    /* 23 */ CALL, P_F, 0, DEC, V_I, JNZ, P_LOOP, 0,
    /* 31 */ HALT,
    /* 32 */ LD, V_A, LD, V_B, ADD, LD, V_I, SHL, 1, XOR, ST, V_A,
    /* 44 */ LD, V_B, LD, V_A, SHR, 3, ADD, LIT, 5, 0, MUL, LIT, 1, 0, ADD, ST, V_B,
    /* 61 */ LD, V_C, LD, V_A, LD, V_B, ADD, XOR, ST, V_C,
    /* 71 */ LD, V_A, LIT, 1, 0, AND, JNZ, P_ODD, 0,
    /* 80 */ RET,
    /* 81 */ LD, V_C, LIT, 7, 0, ADD, ST, V_C, RET,
};

static uint16_t var[4];

static void run(const uint8_t *p)
{
    uint16_t st[16], x;
    uint8_t rs[8];
    unsigned sp = 0, rp = 0, pc = 0;

    for (;;) {
        switch (p[pc++]) {
        case SKIP:
            pc += 1u + p[pc];
            break;
        case LIT:
            st[sp++] = (uint16_t)(p[pc] | (unsigned)p[pc + 1] << 8);
            pc += 2;
            break;
        case LD:
            st[sp++] = var[p[pc++]];
            break;
        case ST:
            var[p[pc++]] = st[--sp];
            break;
        case ADD:
            --sp;
            st[sp - 1] = (uint16_t)(st[sp - 1] + st[sp]);
            break;
        case SUB:
            --sp;
            st[sp - 1] = (uint16_t)(st[sp - 1] - st[sp]);
            break;
        case XOR:
            --sp;
            st[sp - 1] = (uint16_t)(st[sp - 1] ^ st[sp]);
            break;
        case AND:
            --sp;
            st[sp - 1] = (uint16_t)(st[sp - 1] & st[sp]);
            break;
        case OR:
            --sp;
            st[sp - 1] = (uint16_t)(st[sp - 1] | st[sp]);
            break;
        case SHL:
            st[sp - 1] = (uint16_t)((unsigned)st[sp - 1] << p[pc++]);
            break;
        case SHR:
            st[sp - 1] = (uint16_t)(st[sp - 1] >> p[pc++]);
            break;
        case MUL:
            --sp;
            st[sp - 1] = (uint16_t)((uint32_t)st[sp - 1] * st[sp]);
            break;
        case DUP:
            x = st[sp - 1];
            st[sp++] = x;
            break;
        case DROP:
            --sp;
            break;
        case JNZ:
            if (st[--sp])
                pc = p[pc] | (unsigned)p[pc + 1] << 8;
            else
                pc += 2;
            break;
        case JMP:
            pc = p[pc] | (unsigned)p[pc + 1] << 8;
            break;
        case CALL:
            rs[rp++] = (uint8_t)(pc + 2);
            pc = p[pc] | (unsigned)p[pc + 1] << 8;
            break;
        case RET:
            pc = rs[--rp];
            break;
        case DEC:
            x = (uint16_t)(var[p[pc++]] - 1u);
            var[p[pc - 1]] = x;
            st[sp++] = x;
            break;
        default:                        /* HALT, and anything it doesn't know */
            return;
        }
    }
}

uint32_t bk_int(void)
{
    uint32_t sum = 0;
    unsigned n;

    var[V_A] = var[V_B] = var[V_C] = var[V_I] = 0;
    for (n = 0; n < BK_INT_PASSES; n++) {
        run(prog);
        sum = fold(sum, ((uint32_t)var[V_A] << 16 | var[V_B]) ^ var[V_C]);
    }
    return sum;
}

/* ---- mem: fills and copies of 4 KB to 32 KB, over two 64 KB areas (A and B, two blocks each) ---- */

/* Every byte of n (even) folded in, a 16-bit word at a time (little-endian, as the 65816 and the host read it) by two
 * running 16-bit sums (Fletcher's, without the modulus): the first the words', the second the first's after each word,
 * so a byte wrong, missing or in the wrong place changes it. The memory is the caller's, read as words: the host's
 * (tools/bench_sums.c) is uint16_t arrays for it. */
static uint32_t every(uint32_t sum, const uint8_t *p, unsigned n)
{
    const uint16_t *w = (const uint16_t *)(const void *)p;
    uint16_t s1 = 0, s2 = 0;

    for (n /= 2u; n; n--) {
        s1 += *w++;
        s2 += s1;
    }
    return fold(sum, (uint32_t)s2 << 16 | s1);
}

static uint32_t block(uint32_t sum, const uint8_t *p)
{
    return every(sum, p, BK_BLOCK);
}

void (*bk_untimed)(int on);

/* The check after a pass, outside the timed work: bk_untimed told before and after */
static uint32_t checked(uint32_t sum, const uint8_t *p, unsigned n)
{
    if (bk_untimed)
        bk_untimed(1);
    sum = every(sum, p, n);
    if (bk_untimed)
        bk_untimed(0);
    return sum;
}

uint32_t bk_mem(const struct bk_mem *m)
{
    uint32_t sum = 0;
    unsigned q, p, k, r;
    uint8_t v;

    for (q = 0; q < BK_MEM_PASSES; q++) {      /* a pass: round r of the 4 of p, each p's offsets */
        p = q >> 2;
        r = q & 3u;
        v = (uint8_t)(p * 37u + r * 5u + 11u);
        memset(m->a0, v, BK_BLOCK);
        memset(m->a1, (uint8_t)(v ^ 0x5Au), BK_BLOCK);
        for (k = 0; k < 8u; k++) {
            m->a0[k * 4096u + (p & 0xFFFu)] = (uint8_t)(k ^ p);
            m->a1[k * 4096u + ((p * 3u) & 0xFFFu)] = (uint8_t)(k + p);
        }
        memcpy(m->b0, m->a0 + 4096u, 4096u);
        memcpy(m->b0 + 8192u, m->a1 + ((p & 0xFFu) << 4), 16384u);
        memcpy(m->b1, m->a0, BK_BLOCK);
        memcpy(m->a0, m->b0 + 4096u, 16384u);
        memcpy(m->a1, m->b1, BK_BLOCK);
        memset(m->b1 + 1024u * r, (uint8_t)(v + 1u), 8192u);
        if (bk_untimed)
            bk_untimed(1);
        sum = block(block(block(block(sum, m->a0), m->a1), m->b0), m->b1);
        if (bk_untimed)
            bk_untimed(0);
    }
    return sum;
}

/* ---- sort: 4,000 records of 16-bit keys, heapsorted by key, then checked in order ---- */

static void sift(struct bk_rec *r, unsigned i, unsigned n)
{
    struct bk_rec t = r[i];
    unsigned c;

    while ((c = 2u * i + 1u) < n) {
        if (c + 1u < n && r[c + 1u].key > r[c].key)
            c++;
        if (r[c].key <= t.key)
            break;
        r[i] = r[c];
        i = c;
    }
    r[i] = t;
}

uint32_t bk_sort(const struct bk_mem *m)
{
    struct bk_rec *r = m->recs, t;
    uint32_t sum = 0;
    unsigned p, i, bad;

    for (p = 0; p < BK_SORT_PASSES; p++) {
        rnd = (uint16_t)(0x2545u + p * 0x0101u);
        for (i = 0; i < BK_RECS; i++) {
            r[i].key = next();
            r[i].val = (uint16_t)i;
        }
        for (i = BK_RECS / 2u; i-- > 0;)
            sift(r, i, BK_RECS);
        for (i = BK_RECS - 1u; i > 0; i--) {
            t = r[0];
            r[0] = r[i];
            r[i] = t;
            sift(r, 0, i);
        }
        bad = 0;
        for (i = 0; i < BK_RECS; i++) {
            if (i && r[i - 1u].key > r[i].key)
                bad++;
            sum = fold(sum, (uint32_t)r[i].key << 16 | r[i].val);
        }
        sum = fold(sum, bad);
    }
    return sum;
}

/* ---- str: a text of made-up words, searched, compared and built from ---- */

static const char *const syl[16] = { "ka", "lo", "mi", "ne", "ru", "sa", "ti", "vo",
                                     "ze", "qu", "ba", "do", "fe", "gi", "hu", "jo" };
static const char *const pat[6] = { "kalo", "mine", "zeba", "tivo", "sa sa", "qujo" };

static unsigned count(const char *t, unsigned n, const char *p)
{
    unsigned i, j, c = 0;

    for (i = 0; t[i] && i < n; i++) {
        for (j = 0; p[j] && t[i + j] == p[j]; j++)
            ;
        if (!p[j])
            c++;
    }
    return c;
}

/* -1, 0 or 1: the words at a and b (each ended by a space or 0), as a dictionary orders them */
static int cmpw(const char *a, const char *b)
{
    while (*a == *b && *a && *a != ' ') {
        a++;
        b++;
    }
    if ((*a == ' ' || !*a) && (*b == ' ' || !*b))
        return 0;
    if (*a == ' ' || !*a)
        return -1;
    if (*b == ' ' || !*b)
        return 1;
    return *a < *b ? -1 : 1;
}

uint32_t bk_str(const struct bk_mem *m)
{
    static char b[256];                 /* (static: a command's stack is 1 KB) */
    char *t = m->text;
    uint32_t sum = 0, h;
    unsigned p, n, k, s, w, i, bn, less, more;
    const char *prev, *q;

    for (p = 0; p < BK_STR_PASSES; p++) {
        rnd = (uint16_t)(0x1D87u + p * 0x0203u);
        n = 0;
        while (n < BK_TEXT - 16u) {     /* words of 1-4 syllables, a space after each */
            s = 1u + (next() & 3u);
            for (k = 0; k < s; k++) {
                q = syl[next() & 15u];
                t[n++] = q[0];
                t[n++] = q[1];
            }
            t[n++] = ' ';
        }
        t[n] = 0;
        for (k = 0; k < 6u; k++)
            sum = fold(sum, count(t, n, pat[k]));
        less = more = w = 0;
        bn = 0;
        prev = t;
        for (i = 0; i < n; i++)
            if (t[i] == ' ' && t[i + 1u]) {
                q = t + i + 1u;
                k = (unsigned)cmpw(prev, q) + 1u;
                if (k == 0)
                    less++;
                else if (k == 2)
                    more++;
                if (++w % 50u == 0 && bn < sizeof b - 8u) {     /* every 50th word's start built onto b */
                    for (k = 0; k < 6u && q[k] != ' '; k++)
                        b[bn++] = q[k];
                    b[bn++] = '-';
                }
                prev = q;
            }
        b[bn] = 0;
        for (h = 5381u, i = 0; b[i]; i++)
            h = fold(h, (uint8_t)b[i]);
        sum = fold(fold(fold(sum, less), more), h);
    }
    return sum;
}

/* ---- fixed point: FixedMul in software, a sine table, and transforms with a reciprocal table ---- */

/* Bits 16-47 of the 64-bit product a * b, signed: DOOM's FixedMul. The unsigned product from 16-bit halves, then
 * the two's complement's corrections (b << 32 less for a negative a, a << 32 for a negative b). */
static int32_t fxmul(int32_t a, int32_t b)
{
    uint32_t ua = (uint32_t)a, ub = (uint32_t)b;
    uint32_t al = ua & 0xFFFFu, ah = ua >> 16, bl = ub & 0xFFFFu, bh = ub >> 16;
    uint32_t p0 = al * bl, p1 = al * bh, p2 = ah * bl, p3 = ah * bh, t, u;

    t = (p0 >> 16) + (p1 & 0xFFFFu) + (p2 & 0xFFFFu);
    u = (p1 >> 16) + (p2 >> 16) + (p3 & 0xFFFFu) + (t >> 16);
    t = (u << 16) | (t & 0xFFFFu);
    if (a < 0)
        t -= ub << 16;
    if (b < 0)
        t -= ua << 16;
    return (int32_t)t;
}

/* v's whole part, rounded down (v >> 16 as an arithmetic shift, which C leaves to the compiler) */
static int32_t whole(int32_t v)
{
    return v >= 0 ? (int32_t)((uint32_t)v >> 16) : -(int32_t)(~(uint32_t)v >> 16) - 1;
}

#define ANGLES  1024u
static int32_t sine[ANGLES];            /* 16.16, sin(2 pi i / 1024) */
static int32_t recip[1024];             /* 16.16, 256 / i (i 0: 0) */

static void tables(int32_t (*mul)(int32_t, int32_t))
{
    int32_t c = 65536L, s = 0, n;       /* cos and sin, 16.16 */
    unsigned i;

    for (i = 0; i < ANGLES; i++) {      /* a rotation by 2 pi / 1024 at a time: cos 65535.4, sin 402.1 */
        sine[i] = s;
        n = mul(c, 65535L) - mul(s, 402L);
        s = mul(s, 65535L) + mul(c, 402L);
        c = n;
    }
    recip[0] = 0;
    for (i = 1; i < 1024u; i++)
        recip[i] = (int32_t)(0x01000000UL / i);
}

#define POINTS 256u
static int32_t px[POINTS], py[POINTS], pz[POINTS];

static void points(void)
{
    unsigned i;

    rnd = 0x3A5Cu;
    for (i = 0; i < POINTS; i++) {
        px[i] = (int32_t)((int16_t)next() / 4) * 256L;         /* -32 to 32, in 16.16 */
        py[i] = (int32_t)((int16_t)next() / 4) * 256L;
        pz[i] = (int32_t)((int16_t)next() / 4) * 256L;
    }
}

/* The point i turned by angle a about y, 200 units ahead, and projected (160 + 256x / z, 100 + 256y / z): x into *sx,
 * y into *sy, the depth's whole part returned */
static unsigned project(unsigned i, unsigned a, int32_t (*mul)(int32_t, int32_t), int32_t *sx, int32_t *sy)
{
    int32_t s = sine[a & (ANGLES - 1u)], c = sine[(a + ANGLES / 4u) & (ANGLES - 1u)], x, z, r;
    unsigned d;

    x = mul(px[i], c) - mul(pz[i], s);
    z = mul(px[i], s) + mul(pz[i], c) + (200L << 16);
    d = (unsigned)whole(z) & 1023u;
    r = recip[d];
    *sx = 160L + whole(mul(x, r));
    *sy = 100L + whole(mul(py[i], r));
    return d;
}

uint32_t bk_fix(void)
{
    uint32_t sum = 0;
    unsigned p, i;
    int32_t sx, sy;

    tables(fxmul);
    points();
    for (p = 0; p < BK_FIX_PASSES; p++)
        for (i = 0; i < POINTS; i++) {
            sum = fold(sum, project(i, p * 61u + i, fxmul, &sx, &sy));
            sum = fold(sum, (uint32_t)sx ^ ((uint32_t)sy << 16));
        }
    return sum;
}

/* ---- float: IEEE single in software, rounded to nearest-even, as the OO-AP's C mode is: no infinities, NaNs or
 * denormals (a result too small is 0, one too large the largest value) ---- */

#define F_SIGN  0x80000000UL
#define F_MAX   0x7F7FFFFFUL

static uint32_t pack(uint32_t s, int e, uint32_t m)    /* m 24 bits, its top one set */
{
    if (e <= 0)
        return s;
    if (e >= 255)
        return s | F_MAX;
    return s | (uint32_t)e << 23 | (m & 0x7FFFFFUL);
}

/* m (its top bit at bit `top`, more below for rounding, `sticky` for any lower) rounded to 24 bits and packed */
static uint32_t round_pack(uint32_t s, int e, uint32_t m, unsigned top, unsigned sticky)
{
    unsigned sh = top - 23u;
    uint32_t half = 1UL << (sh - 1u), rem = m & ((1UL << sh) - 1u);

    m >>= sh;
    if (rem > half || (rem == half && (sticky || (m & 1u))))
        m++;
    if (m & 0x1000000UL) {
        m >>= 1;
        e++;
    }
    return pack(s, e, m);
}

static uint32_t s_add(uint32_t a, uint32_t b)
{
    uint32_t t, ma, mb, s, m;
    int ea, eb, d;
    unsigned sticky = 0;

    if ((a & ~F_SIGN) < (b & ~F_SIGN)) {
        t = a;
        a = b;
        b = t;
    }
    if (!(b & ~F_SIGN))
        return (a & ~F_SIGN) ? a : 0;
    ea = (int)(a >> 23 & 0xFFu);
    eb = (int)(b >> 23 & 0xFFu);
    ma = ((a & 0x7FFFFFUL) | 0x800000UL) << 7;
    mb = ((b & 0x7FFFFFUL) | 0x800000UL) << 7;
    s = a & F_SIGN;
    d = ea - eb;
    if (d >= 31) {
        mb = 1;
    } else if (d) {
        sticky = (mb & ((1UL << d) - 1u)) != 0;
        mb = (mb >> d) | sticky;
    }
    if ((a ^ b) & F_SIGN) {
        m = ma - mb;
        if (!m)
            return 0;
        while (!(m & 0x40000000UL)) {
            m <<= 1;
            ea--;
        }
    } else {
        m = ma + mb;
        if (m & 0x80000000UL) {
            m = (m >> 1) | (m & 1u);
            ea++;
        }
    }
    return round_pack(s, ea, m, 30, 0);
}

static uint32_t s_sub(uint32_t a, uint32_t b)
{
    return s_add(a, b ^ F_SIGN);
}

static uint32_t s_mul(uint32_t a, uint32_t b)
{
    uint32_t ma, mb, al, ah, bl, bh, lo, mid, hi, s = (a ^ b) & F_SIGN;
    int e;

    if (!(a & ~F_SIGN) || !(b & ~F_SIGN))
        return 0;
    e = (int)(a >> 23 & 0xFFu) + (int)(b >> 23 & 0xFFu) - 127;
    ma = (a & 0x7FFFFFUL) | 0x800000UL;
    mb = (b & 0x7FFFFFUL) | 0x800000UL;
    al = ma & 0xFFFFu;
    ah = ma >> 16;
    bl = mb & 0xFFFFu;
    bh = mb >> 16;
    lo = al * bl;                       /* the 48-bit product: hi (its top 32 bits, from bit 16) and lo's low 16 */
    mid = al * bh + ah * bl;            /* (each under 2^24, so the sum fits) */
    hi = ah * bh;
    hi = (hi << 16) + mid + (lo >> 16);
    lo &= 0xFFFFu;
    if (hi & 0x80000000UL) {            /* the product's top bit at 47 */
        e++;
        return round_pack(s, e, hi, 31, lo != 0);
    }
    return round_pack(s, e, hi << 1 | lo >> 15, 31, (lo & 0x7FFFu) != 0);   /* at 46 */
}

static uint32_t s_sqrt(uint32_t x)
{
    uint32_t m, rem = 0, root = 0, trial, pair;
    int k, sh;
    unsigned i, lsb;

    if (!(x & ~F_SIGN) || (x & F_SIGN))
        return 0;
    m = (x & 0x7FFFFFUL) | 0x800000UL;
    k = (int)(x >> 23 & 0xFFu) - 150;  /* x = m * 2^k */
    if (k & 1) {
        m <<= 1;
        k--;
        sh = 24;
    } else
        sh = 26;
    for (i = 25; i-- > 0;) {            /* the root of m << sh, 25 bits, a bit for each two of the radicand */
        pair = (int)(2u * i) >= sh ? (m >> (2u * i - (unsigned)sh)) & 3u : 0;
        rem = rem << 2 | pair;
        trial = root << 2 | 1u;
        if (rem >= trial) {
            rem -= trial;
            root = root << 1 | 1u;
        } else
            root <<= 1;
    }
    lsb = (unsigned)(root & 1u);        /* the round bit */
    root >>= 1;
    if (lsb && (rem || (root & 1u)))
        root++;
    k = (k - sh) / 2 + 1 + 23 + 127;
    if (root & 0x1000000UL) {
        root >>= 1;
        k++;
    }
    return pack(0, k, root);
}

#define F_PI    0x40490FDBUL
#define F_PI2   0x3FC90FDBUL
#define F_ONE   0x3F800000UL

/* sin x, x in [0, pi]: x folded to [0, pi / 2], then its series to x^11, by Horner in x^2 */
static uint32_t s_sin(uint32_t x)
{
    static const uint32_t c[5] = { 0xB2D7322BUL, 0x3638EF1DUL, 0xB9500D01UL, 0x3C088889UL, 0xBE2AAAABUL };
    uint32_t x2, r;
    unsigned i;

    if ((x & ~F_SIGN) > F_PI2)
        x = s_sub(F_PI, x);
    x2 = s_mul(x, x);
    r = c[0];
    for (i = 1; i < 5u; i++)
        r = s_add(s_mul(r, x2), c[i]);
    return s_mul(x, s_add(s_mul(r, x2), F_ONE));
}

static uint32_t s_from(uint16_t n)
{
    uint32_t m = n;
    int e = 150;

    if (!n)
        return 0;
    while (!(m & 0x800000UL)) {
        m <<= 1;
        e--;
    }
    return pack(0, e, m);
}

const struct bk_ops bk_soft = { s_add, s_sub, s_mul, s_sqrt, s_sin, s_from, fxmul };

#define F_SIXTEENTH 0x3D800000UL
#define VALUES 64u

uint32_t bk_float(const struct bk_ops *o)
{
    static uint32_t x[VALUES];          /* (static: a command's stack is 1 KB) */
    uint32_t dot, sum = 0, y;
    unsigned p, i;

    for (p = 0; p < BK_FLOAT_PASSES; p++) {
        for (i = 0; i < VALUES; i++)    /* (3i + 1 + p) mod 48, in sixteenths: 0 to 3 */
            x[i] = o->mul(o->from((uint16_t)((3u * i + 1u + p) % 48u)), F_SIXTEENTH);
        dot = 0;
        for (i = 0; i + 1u < VALUES; i++)
            dot = o->add(dot, o->mul(x[i], x[i + 1u]));
        sum = fold(sum, dot);
        for (i = 0; i < VALUES; i++) {
            y = o->sqrt(x[i]);
            sum = fold(sum, y);
            y = o->sin(x[i]);
            sum = fold(sum, y);
            sum = fold(sum, o->sub(y, o->mul(x[i], x[i])));
        }
    }
    return sum;
}

/* ---- frame: a game's frame. Walls turned and projected in fixed point (the arithmetic's FixedMul), their spans
 * sorted by depth and drawn far to near into a 320 x 200 bitmap, a row of a span at a time ---- */

#define WALLS 48u
struct span {
    int16_t x0, x1, h;
    uint16_t depth;
    uint8_t colour;
};
static struct span spans[WALLS];

uint32_t bk_frame(const struct bk_mem *m, const struct bk_ops *o)
{
    uint8_t *fb = m->fb;
    uint32_t sum = 0;
    unsigned p, w, i, y, n, a;
    int32_t x0, y0, x1, y1;
    struct span t;
    int j;

    tables(o->fxmul);
    points();
    for (p = 0; p < BK_FRAME_PASSES; p++) {
        a = p * 23u;
        n = 0;
        for (w = 0; w < WALLS; w++) {   /* a wall: from point 2w to 2w + 1, its height from its depth */
            spans[n].depth = (uint16_t)(project(2u * w, a, o->fxmul, &x0, &y0)
                                        + project(2u * w + 1u, a, o->fxmul, &x1, &y1));
            if (x0 > x1) {
                int32_t s = x0;
                x0 = x1;
                x1 = s;
            }
            if (x1 < 0 || x0 >= (int32_t)BK_FB_W)
                continue;
            spans[n].x0 = (int16_t)(x0 < 0 ? 0 : x0);
            spans[n].x1 = (int16_t)(x1 >= (int32_t)BK_FB_W ? (int32_t)BK_FB_W - 1 : x1);
            spans[n].h = (int16_t)whole(o->fxmul(recip[spans[n].depth >> 1 & 1023u], 40L * 65536L));
            if (spans[n].h > 99)
                spans[n].h = 99;
            spans[n].colour = (uint8_t)(w * 5u + 1u);
            n++;
        }
        for (i = 1; i < n; i++) {       /* far to near: by depth, the largest first (an insertion sort) */
            t = spans[i];
            for (j = (int)i - 1; j >= 0 && spans[j].depth < t.depth; j--)
                spans[j + 1] = spans[j];
            spans[j + 1] = t;
        }
        memset(fb, 0x10, BK_FB_W * (BK_FB_H / 2u));                     /* the ceiling */
        memset(fb + BK_FB_W * (BK_FB_H / 2u), 0x20, BK_FB_W * (BK_FB_H / 2u));  /* the floor */
        for (i = 0; i < n; i++)
            for (y = 100u - (unsigned)spans[i].h; y <= 100u + (unsigned)spans[i].h; y++)
                memset(fb + y * BK_FB_W + (unsigned)spans[i].x0, (uint8_t)(spans[i].colour + (y & 3u)),
                       (unsigned)(spans[i].x1 - spans[i].x0) + 1u);
        sum = checked(sum, fb, BK_FB_W * BK_FB_H);
        sum = fold(sum, n);
    }
    return sum;
}
