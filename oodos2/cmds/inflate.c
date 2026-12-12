/* inflate.c: a DEFLATE stream expanded (zcodec.h; OODOS 2.8: hw/future/shell-programs.md, section 5). Our own code,
 * MIT, from what RFC 1951 says the format is: blocks stored, or coded with the fixed Huffman codes or with codes the
 * block describes first; a match reaching back up to 32 KB. The blocks' headers are read here; their codes by
 * zi_codes() (zcore.s on the OO-2, zcore.c on the host), through a 64 KB window that is written out 32 KB at a time. */
#include "zcodec.h"

struct zhuff zi_lh, zi_dh;
uint8_t zi_in[ZI_INBUF + 8];
uint16_t zi_ip, zi_lim;
uint16_t zi_bb, zi_bc;
uint8_t *zi_win;
uint16_t zi_wp, zi_fp;
uint16_t zi_full;

static zread_fn rd;
static zwrite_fn wr;
static uint16_t iend;                   /* the input's end in zi_in */
static uint16_t eof;                    /* 1: rd has no more (zi_in padded with 0s past iend) */
static uint32_t crc, total;
static uint8_t lens[288 + 32];          /* a dynamic block's code lengths */
static uint16_t count[16], next[16];
static const uint8_t order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

/* zi_in topped up: what is left moved to its start, then rd's bytes after it; at the end, 8 bytes of 0 after them. */
static void refill(void)
{
    uint16_t left = (uint16_t)(iend - zi_ip), got, i;

    for (i = 0; i < left; i++)
        zi_in[i] = zi_in[zi_ip + i];
    zi_ip = 0;
    iend = left;
    while (!eof && iend < ZI_INBUF) {
        got = (uint16_t)rd(zi_in + iend, ZI_INBUF - iend);
        if (!got)
            eof = 1;
        iend += got;
    }
    if (eof) {
        for (i = 0; i < 8u; i++)
            zi_in[iend + i] = 0;
        zi_lim = (uint16_t)(iend + 2u); /* (bits read ahead: a symbol reads 6 bytes at most, within the 8) */
    } else
        zi_lim = (uint16_t)(iend - 8u);
}

/* n bits (0-16), the first in bit 0. */
static uint16_t bits(uint16_t n)
{
    uint32_t v = zi_bb;
    uint16_t c = zi_bc;

    while (c < n) {
        if (zi_ip >= zi_lim) {
            if (eof) {
                zi_ip = (uint16_t)(iend + 8u);  /* past its end: inflate() says Z_SHORT */
                v &= (1UL << c) - 1u;
                c += 8;
                continue;
            }
            refill();
        }
        v |= (uint32_t)zi_in[zi_ip++] << c;
        c += 8;
    }
    zi_bb = (uint16_t)(v >> n);
    zi_bc = c - n;
    return (uint16_t)(v & ((1UL << n) - 1u));
}

/* The window's bytes since zi_fp written out: 0, or Z_WRITE. */
static unsigned flush(void)
{
    uint16_t n;
    const uint8_t *p;

    while (zi_fp != zi_wp) {
        p = zi_win + zi_fp;
        n = zi_wp > zi_fp ? (uint16_t)(zi_wp - zi_fp) : (uint16_t)(0u - zi_fp);   /* to the ring's end, then on */
        if (wr(p, n) != n)
            return Z_WRITE;
        crc = crc_add(crc, p, n);
        total += n;
        zi_fp += n;
    }
    if (total >= 32768UL)
        zi_full = 1;
    return 0;
}

/* A code from its symbols' lengths: 0, or 1 if the lengths are more than a code can have. */
static unsigned build(struct zhuff *h, const uint8_t *len, uint16_t n)
{
    uint16_t i, l, code, r, k, c;
    int16_t left = 1;

    for (l = 0; l < 16u; l++)
        count[l] = 0;
    for (i = 0; i < n; i++)
        count[len[i]]++;
    count[0] = 0;
    for (l = 1; l < 16u; l++) {
        left = (int16_t)(left * 2 - (int16_t)count[l]);
        if (left < 0)
            return 1;
    }
    for (i = 0; i < 512u; i++)
        h->tab[i] = 0;
    next[1] = 0;                        /* each length's first index in sym */
    for (l = 1; l < 15u; l++)
        next[l + 1] = next[l] + count[l];
    code = 0;
    for (l = 1; l < 16u; l++) {         /* each length's codes: from code, consecutive */
        h->lim[l] = code + count[l];
        h->dlt[l] = (uint16_t)(next[l] - code);
        code = (uint16_t)((code + count[l]) << 1);
    }
    for (i = 0; i < n; i++) {
        if ((l = len[i]) == 0)
            continue;
        k = next[l]++;
        h->sym[k] = i;
        if (l > 9u)
            continue;
        c = (uint16_t)(k - h->dlt[l]);  /* its code, the first bit high */
        for (r = 0, k = 0; k < l; k++)  /* reversed: the first bit is read first, into bit 0 */
            r = (uint16_t)(r << 1 | (c >> k & 1u));
        for (k = r; k < 512u; k += 1u << l)
            h->tab[k] = (uint16_t)(i | l << 9);
    }
    return 0;
}

/* A symbol of h, read by bits() (a block's header). 0xFFFF if none. */
static uint16_t decode(const struct zhuff *h)
{
    uint16_t code = 0, n;

    for (n = 1; n < 16u; n++) {
        code = (uint16_t)(code << 1 | bits(1));
        if (code < h->lim[n])
            return h->sym[(uint16_t)(code + h->dlt[n])];
    }
    return 0xFFFFu;
}

static void fixed(void)
{
    uint16_t i;

    for (i = 0; i < 288u; i++)
        lens[i] = i < 144u ? 8 : i < 256u ? 9 : i < 280u ? 7 : 8;
    build(&zi_lh, lens, 288);
    for (i = 0; i < 30u; i++)
        lens[i] = 5;
    build(&zi_dh, lens, 30);
}

/* A dynamic block's codes, as its header describes them: 0, or Z_BAD. */
static unsigned dynamic(void)
{
    uint16_t nl, nd, nc, i, s, rep;
    uint8_t v;

    nl = bits(5) + 257u;
    nd = bits(5) + 1u;
    nc = bits(4) + 4u;
    if (nl > 286u || nd > 30u)
        return Z_BAD;
    for (i = 0; i < 19u; i++)
        lens[order[i]] = 0;
    for (i = 0; i < nc; i++)
        lens[order[i]] = (uint8_t)bits(3);
    if (build(&zi_lh, lens, 19))        /* (the code lengths' code, for now) */
        return Z_BAD;
    for (i = 0; i < nl + nd;) {
        if ((s = decode(&zi_lh)) > 18u)
            return Z_BAD;
        if (s < 16u) {
            lens[i++] = (uint8_t)s;
            continue;
        }
        v = 0;
        if (s == 16u) {
            if (!i)
                return Z_BAD;
            v = lens[i - 1];
            rep = 3u + bits(2);
        } else if (s == 17u)
            rep = 3u + bits(3);
        else
            rep = 11u + bits(7);
        if (i + rep > nl + nd)
            return Z_BAD;
        while (rep--)
            lens[i++] = v;
    }
    if (!lens[256])
        return Z_BAD;                   /* (no end to the block) */
    if (build(&zi_lh, lens, nl) || build(&zi_dh, lens + nl, nd))
        return Z_BAD;
    return 0;
}

/* A stored block's bytes into the window. */
static unsigned stored(void)
{
    uint16_t n, x, e;

    zi_bb >>= zi_bc & 7u;               /* to a byte's start */
    zi_bc &= ~7u;
    n = bits(16);
    x = bits(16);
    if ((uint16_t)~x != n)
        return Z_BAD;
    while (n) {
        if ((uint16_t)(zi_wp - zi_fp) >= 32768u && (e = flush()) != 0)
            return e;
        if (zi_bc)
            zi_win[zi_wp++] = (uint8_t)bits(8);    /* (a byte or two still in zi_bb) */
        else {
            if (zi_ip >= iend) {
                if (eof)
                    return Z_SHORT;
                refill();
                continue;
            }
            zi_win[zi_wp++] = zi_in[zi_ip++];
        }
        n--;
    }
    return 0;
}

unsigned inflate(uint8_t *win, zread_fn r, zwrite_fn w, uint32_t *crcp, uint32_t *len)
{
    unsigned e = 0, last;
    uint16_t type;

    rd = r;
    wr = w;
    zi_win = win;
    zi_wp = zi_fp = 0;
    zi_full = 0;
    zi_bb = zi_bc = 0;
    zi_ip = iend = 0;
    eof = 0;
    crc = total = 0;
    refill();
    do {
        last = bits(1);
        type = bits(2);
        if (type == 0)
            e = stored();
        else if (type == 3)
            e = Z_BAD;
        else {
            if (type == 1)
                fixed();
            else
                e = dynamic();
            while (!e) {
                switch (zi_codes()) {
                case ZC_END:
                    goto block;
                case ZC_INPUT:
                    if (eof) {
                        e = Z_SHORT;
                        break;
                    }
                    refill();
                    break;
                case ZC_FLUSH:
                    e = flush();
                    break;
                default:
                    e = Z_BAD;
                }
            }
        }
    block:
        if (!e && eof && (uint16_t)(zi_ip - (zi_bc >> 3)) > iend)
            e = Z_SHORT;                /* (it used the padding's bits: the data ended early) */
    } while (!e && !last);
    if (!e)
        e = flush();
    *crcp = crc;
    *len = total;
    return e;
}
