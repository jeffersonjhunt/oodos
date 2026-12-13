/* deflate.c: DEFLATE compression (zcodec.h; OODOS 2.8: hw/future/shell-programs.md, section 5). Our own code, MIT,
 * from what RFC 1951 says the format is.
 *
 * The input is read into a 64 KB ring, up to 16 KB ahead of where the parse is. Each position's three bytes are hashed
 * (12 bits), and the positions with one hash chained (zd_insert: zd_head, zd_prev), so that a search (zd_match; both
 * zdef.s's on the OO-2) looks back along them, up to 8 KB, for the longest match. The parse is lazy: a match found at one position is
 * kept back a step, and if the next position has a longer one the first byte goes as a literal instead. Each block of
 * up to 4,096 symbols is then written in whichever of three forms is smallest: stored, the fixed codes, or codes
 * made for it (each symbol's length from its count, as a Huffman code limited to 15 bits) and described in its header.
 * Its bits go out through zd_emit, also zdef.s's. */
#include "zcodec.h"

uint8_t *zd_win;
uint16_t zd_head[ZD_HSIZE];
uint16_t zd_prev[ZD_WSIZE];
uint16_t zd_chain, zd_nice, zd_dist;
uint8_t zd_sl[ZD_NSYM];
uint16_t zd_sd[ZD_NSYM];
uint16_t zd_ns, zd_ei;
uint16_t zd_lcode[288];
uint8_t zd_llen[288];
uint16_t zd_dcode[32];
uint8_t zd_dlen[32];
uint8_t zd_lsym[256];
uint8_t zd_dsym[512];
uint8_t zd_out[ZD_OUTBUF];
uint16_t zd_op;
uint32_t zd_bb;
uint16_t zd_bc;

#define CHAIN   32u                     /* candidates a search looks at */
#define GOOD    8u                      /* a match kept back this long: a quarter of them */
#define NICE    64u                     /* a match this long ends a search, and isn't looked past */
#define AHEAD   262u                    /* read more when fewer than this are ahead (a match, and its 3 hashed) */
#define READ    16384u                  /* read at a time */

static zread_fn rd;
static zwrite_fn wr;
static uint16_t eof, err;
static uint32_t crc, total, outn;
static uint16_t cur, ahead;             /* the parse's position in the ring, and the bytes read past it */
static uint16_t bs;                     /* the block's first byte in the ring */
static uint32_t blen;                   /*   and its bytes so far (a block of matches may cover more than 64 KB) */
static uint16_t pend, plen, pdist;      /* a position kept back: its match's length (2: none) and distance */
static uint16_t flit[286], fdist[30];   /* the block's symbols, counted */

/* ---- reading ---- */

/* The ring topped up from rd, up to READ more. */
static void fill(void)
{
    uint16_t at, want, got, room;

    want = READ;
    while (!eof && want) {
        at = (uint16_t)(cur + ahead);
        room = (uint16_t)(0u - at);     /* to the ring's end (0: all of it) */
        got = want;
        if (room && got > room)
            got = room;
        got = (uint16_t)rd(zd_win + at, got);
        if (!got) {
            eof = 1;
            break;
        }
        crc = crc_add(crc, zd_win + at, got);
        total += got;
        ahead += got;
        want -= got;
    }
}

/* ---- the parse ---- */

static void literal(uint8_t c)
{
    zd_sl[zd_ns] = c;
    zd_sd[zd_ns++] = 0;
    flit[c]++;
    blen++;
}

static void match(uint16_t len, uint16_t dist)
{
    uint16_t d = dist - 1u;

    zd_sl[zd_ns] = (uint8_t)(len - 3u);
    zd_sd[zd_ns++] = dist;
    flit[257u + zd_lsym[len - 3u]]++;
    fdist[d < 256u ? zd_dsym[d] : zd_dsym[256u + (d >> 7)]]++;
    blen += len;
}

/* Symbols for the block, until it is full or the input ends. */
static void parse(void)
{
    uint16_t cand, len, max, n;

    while (zd_ns < ZD_NSYM - 2u) {
        if (ahead < AHEAD && !eof)
            fill();
        if (!ahead)
            break;
        len = 2;
        if (ahead >= 3u) {
            cand = zd_insert(cur, 1);
            if (plen < NICE) {
                max = ahead < 258u ? ahead : 258u;
                zd_chain = plen >= GOOD ? CHAIN / 4u : CHAIN;
                if (max > plen && max > 2u)
                    len = zd_match(cur, cand, plen > 2u ? plen : 2u, max);
            }
        }
        if (pend && plen >= 3u && len <= plen) {
            match(plen, pdist);         /* the match kept back, from the position before */
            n = ahead > 3u ? ahead - 3u : 0;    /* (its positions after this one chained, those with 3 bytes */
            if (n > plen - 2u)                  /*  read) */
                n = plen - 2u;
            if (n)
                zd_insert(cur + 1u, n);
            cur += plen - 1u;
            ahead -= plen - 1u;
            pend = 0;
            plen = 2;
            continue;
        }
        if (pend)
            literal(zd_win[(uint16_t)(cur - 1u)]);
        pend = 1;
        plen = len;
        pdist = zd_dist;
        cur++;
        ahead--;
    }
    if (!ahead && pend) {
        literal(zd_win[(uint16_t)(cur - 1u)]);   /* (the last byte: nothing after it to match) */
        pend = 0;
        plen = 2;
    }
}

/* ---- codes ---- */

static uint16_t sorted[288], wt[576], par[576], dep[576];

/* Lengths for the n symbols counted in f, none longer than maxl, into len: a complete code. */
static void lengths(const uint16_t *f, uint16_t n, uint16_t maxl, uint8_t *len)
{
    uint16_t m = 0, i, j, g, s, a, b, k, x, best, top = 0;
    uint32_t kraft, full = (uint32_t)1 << maxl;

    for (i = 0; i < n; i++) {
        len[i] = 0;
        if (f[i])
            sorted[m++] = i;
    }
    if (m < 2u) {                       /* one symbol, or none: two codes of one bit, as every reader takes */
        s = m ? sorted[0] : 0;
        len[s] = 1;
        len[s ? 0 : 1] = 1;
        return;
    }
    for (g = m / 2u; g; g /= 2u)        /* by count, the fewest first (a Shell sort) */
        for (i = g; i < m; i++)
            for (j = i; j >= g && f[sorted[j - g]] > f[sorted[j]]; j -= g) {
                s = sorted[j];
                sorted[j] = sorted[j - g];
                sorted[j - g] = s;
            }
    for (i = 0; i < m; i++)
        wt[i] = f[sorted[i]];
    a = 0;                              /* the next leaf */
    b = m;                              /* the next node made, not yet joined */
    for (k = m; k < 2u * m - 1u; k++) { /* the two lightest of the leaves and nodes joined, a node at a time */
        x = a < m && (b >= k || wt[a] <= wt[b]) ? a++ : b++;
        s = a < m && (b >= k || wt[a] <= wt[b]) ? a++ : b++;
        wt[k] = wt[x] + wt[s];
        par[x] = par[s] = k;
    }
    dep[2u * m - 2u] = 0;
    for (k = 2u * m - 2u; k--;)
        dep[k] = dep[par[k]] + 1u;
    kraft = 0;
    for (i = 0; i < m; i++) {
        if (dep[i] > maxl)
            dep[i] = maxl;
        kraft += (uint32_t)1 << (maxl - dep[i]);
    }
    while (kraft > full) {              /* too many short codes: the lightest of the longest under maxl made longer */
        best = 0;
        for (i = 0; i < m; i++)
            if (dep[i] < maxl && dep[i] > best)
                best = dep[i];
        for (i = 0; dep[i] != best; i++)
            ;
        dep[i]++;
        kraft -= (uint32_t)1 << (maxl - dep[i]);
    }
    while (kraft < full) {              /* room left: the heaviest of the longest that fits made shorter */
        for (i = m; i--;) {
            if (dep[i] > 1u && kraft + ((uint32_t)1 << (maxl - dep[i])) <= full && dep[i] > top) {
                top = dep[i];
                best = i;
            }
        }
        if (!top)
            break;
        kraft += (uint32_t)1 << (maxl - dep[best]);
        dep[best]--;
        top = 0;
    }
    for (i = 0; i < m; i++)
        len[sorted[i]] = (uint8_t)dep[i];
}

/* Each symbol's code from the lengths, canonically, its bits reversed (the first bit low). */
static void codes(const uint8_t *len, uint16_t n, uint16_t *code)
{
    static uint16_t cnt[16], nxt[16];
    uint16_t i, l, c, r, k;

    for (l = 0; l < 16u; l++)
        cnt[l] = 0;
    for (i = 0; i < n; i++)
        cnt[len[i]]++;
    cnt[0] = 0;
    for (c = 0, l = 1; l < 16u; l++) {
        c = (uint16_t)((c + cnt[l - 1]) << 1);
        nxt[l] = c;
    }
    for (i = 0; i < n; i++) {
        if ((l = len[i]) == 0)
            continue;
        c = nxt[l]++;
        for (r = 0, k = 0; k < l; k++)
            r = (uint16_t)(r << 1 | (c >> k & 1u));
        code[i] = r;
    }
}

/* ---- writing ---- */

static void drain(void)
{
    if (zd_op && !err) {
        if (wr(zd_out, zd_op) != zd_op)
            err = Z_WRITE;
        outn += zd_op;
    }
    zd_op = 0;
}

static const uint8_t order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
static uint8_t all[316];                /* the lengths of a block's codes, one after the other */
static uint8_t rsym[316], rext[316];    /* them run-length coded: a length or 16-18, and its extra bits' value */
static uint16_t nr, fcl[19], ccl[19];
static uint8_t lcl[19];

/* The lengths in all (n of them) run-length coded into rsym and rext, the codes counted in fcl. */
static void runs(uint16_t n)
{
    uint16_t i = 0, r, k;
    uint8_t v;

    nr = 0;
    for (k = 0; k < 19u; k++)
        fcl[k] = 0;
    while (i < n) {
        v = all[i];
        for (r = 1; i + r < n && all[i + r] == v; r++)
            ;
        i += r;
        if (!v) {
            while (r >= 11u) {
                k = r > 138u ? 138u : r;
                rsym[nr] = 18;
                rext[nr++] = (uint8_t)(k - 11u);
                fcl[18]++;
                r -= k;
            }
            if (r >= 3u) {
                rsym[nr] = 17;
                rext[nr++] = (uint8_t)(r - 3u);
                fcl[17]++;
                r = 0;
            }
        } else {
            rsym[nr++] = v;
            fcl[v]++;
            r--;
            while (r >= 3u) {
                k = r > 6u ? 6u : r;
                rsym[nr] = 16;
                rext[nr++] = (uint8_t)(k - 3u);
                fcl[16]++;
                r -= k;
            }
        }
        while (r--) {
            rsym[nr++] = v;
            fcl[v]++;
        }
    }
}

/* The block written: stored, fixed or dynamic, whichever is smallest; last: 1 for the stream's last. */
static void block(uint16_t last)
{
    uint16_t i, nl, nd, nc, c, n;
    uint32_t extra = 0, dyn, fix, sto;
    uint16_t at;

    flit[256] = 1;
    lengths(flit, 286, 15, zd_llen);
    zd_llen[286] = zd_llen[287] = 0;    /* (a fixed block's, before) */
    lengths(fdist, 30, 15, zd_dlen);
    for (nl = 286; nl > 257u && !zd_llen[nl - 1u]; nl--)
        ;
    for (nd = 30; nd > 1u && !zd_dlen[nd - 1u]; nd--)
        ;
    for (i = 0; i < nl; i++)
        all[i] = zd_llen[i];
    for (i = 0; i < nd; i++)
        all[nl + i] = zd_dlen[i];
    runs(nl + nd);
    lengths(fcl, 19, 7, lcl);
    codes(lcl, 19, ccl);
    for (nc = 19; nc > 4u && !lcl[order[nc - 1u]]; nc--)
        ;
    /* the three sizes, in bits */
    for (i = 0; i < 29u; i++)
        extra += (uint32_t)flit[257u + i] * z_lext[i];
    for (i = 0; i < 30u; i++)
        extra += (uint32_t)fdist[i] * z_dext[i];
    dyn = 3u + 14u + 3u * nc + extra;
    for (i = 0; i < nr; i++)
        dyn += lcl[rsym[i]] + (rsym[i] == 16u ? 2u : rsym[i] == 17u ? 3u : rsym[i] == 18u ? 7u : 0u);
    fix = 3u + extra;
    for (i = 0; i < 286u; i++) {
        dyn += (uint32_t)flit[i] * zd_llen[i];
        fix += (uint32_t)flit[i] * (i < 144u ? 8u : i < 256u ? 9u : i < 280u ? 7u : 8u);
    }
    for (i = 0; i < 30u; i++) {
        dyn += (uint32_t)fdist[i] * zd_dlen[i];
        fix += (uint32_t)fdist[i] * 5u;
    }
    sto = blen <= 32768u ? 3u + 7u + 32u + 8UL * blen : 0xFFFFFFFFUL;

    if (zd_op >= ZD_OUTBUF / 2u)
        drain();
    if (sto <= dyn && sto <= fix) {
        zd_bits(last, 3);               /* (type 0) */
        if (zd_bc)
            zd_bits(0, 8u - zd_bc);
        zd_bits((uint16_t)blen, 16);
        zd_bits((uint16_t)~blen, 16);
        drain();
        for (at = bs, n = (uint16_t)blen; n && !err; n -= c) {
            c = (uint16_t)(0u - at);    /* to the ring's end */
            if (!c || c > n)
                c = n;
            if (wr(zd_win + at, c) != c)
                err = Z_WRITE;
            outn += c;
            at += c;
        }
    } else {
        if (fix <= dyn) {
            zd_bits((uint16_t)(last | 2u), 3);
            for (i = 0; i < 288u; i++)
                zd_llen[i] = i < 144u ? 8 : i < 256u ? 9 : i < 280u ? 7 : 8;
            for (i = 0; i < 30u; i++)
                zd_dlen[i] = 5;
        } else {
            zd_bits((uint16_t)(last | 4u), 3);
            zd_bits(nl - 257u, 5);
            zd_bits(nd - 1u, 5);
            zd_bits(nc - 4u, 4);
            for (i = 0; i < nc; i++)
                zd_bits(lcl[order[i]], 3);
            for (i = 0; i < nr; i++) {
                c = rsym[i];
                zd_bits(ccl[c], lcl[c]);
                if (c >= 16u)
                    zd_bits(rext[i], c == 16u ? 2u : c == 17u ? 3u : 7u);
            }
        }
        codes(zd_llen, 288, zd_lcode);
        codes(zd_dlen, 30, zd_dcode);
        for (zd_ei = 0; zd_ei < zd_ns;) {
            zd_emit();
            if (zd_op >= ZD_OUTBUF / 2u)
                drain();
        }
        zd_bits(zd_lcode[256], zd_llen[256]);
    }
    for (i = 0; i < 286u; i++)
        flit[i] = 0;
    for (i = 0; i < 30u; i++)
        fdist[i] = 0;
    zd_ns = 0;
    bs += (uint16_t)blen;
    blen = 0;
}

unsigned deflate(uint8_t *win, zread_fn r, zwrite_fn w, uint32_t *crcp, uint32_t *len, uint32_t *out)
{
    uint16_t i, c;

    rd = r;
    wr = w;
    zd_win = win;
    for (i = 0; i < ZD_HSIZE; i++)
        zd_head[i] = 0;
    for (i = 0; i < ZD_WSIZE; i++)
        zd_prev[i] = 0;
    for (c = 0, i = 0; i < 29u; i++)    /* each length and distance's code */
        for (; c < 256u && (i == 28u ? c == 255u : c + 3u < z_lbase[i + 1u]); c++)
            zd_lsym[c] = (uint8_t)i;
    zd_lsym[255] = 28;
    for (i = 0; i < 30u; i++)
        for (c = z_dbase[i] - 1u; c < (i < 29u ? z_dbase[i + 1u] - 1u : 32768u); c++) {
            if (c < 256u)
                zd_dsym[c] = (uint8_t)i;
            else if (!(c & 127u))
                zd_dsym[256u + (c >> 7)] = (uint8_t)i;
        }
    zd_nice = NICE;
    eof = err = 0;
    crc = total = outn = 0;
    cur = ahead = bs = blen = 0;
    pend = 0;
    plen = 2;
    zd_ns = 0;
    zd_op = zd_bc = 0;
    zd_bb = 0;
    for (i = 0; i < 286u; i++)
        flit[i] = 0;
    for (i = 0; i < 30u; i++)
        fdist[i] = 0;
    do {
        parse();
        block(!ahead && eof && !pend);
    } while (!err && !(eof && !ahead && !pend));
    if (zd_bc)
        zd_bits(0, 8u - zd_bc);
    drain();
    *crcp = crc;
    *len = total;
    *out = outn;
    return err;
}
