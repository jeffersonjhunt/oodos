/* zcore.c: the hot loops of DEFLATE and CRC-32 in C (zcodec.h): the tests' build on the host (test/oo2/host/zhost.c),
 * and what zcore.s does in assembly on the OO-2, function for function, over the same globals. Our own code (MIT).
 *
 * The bit reader keeps up to 16 bits in zi_bb, the first in bit 0: a byte is added above the bits there while fewer
 * than a symbol needs, which never takes it past 16 when at most 9 are wanted at once. A Huffman code's next 9 bits
 * index its table; a longer code (rare) is read a bit at a time, canonically: a code of length n is a number, its
 * first bit the highest, and the codes of each length are consecutive from where the shorter ones end, doubled. */
#include "zcodec.h"

/* ---- CRC-32 ---- */

static uint32_t crc_tab[256];

void crc_init(void)
{
    unsigned i, k;
    uint32_t c;

    for (i = 0; i < 256u; i++) {
        c = i;
        for (k = 0; k < 8u; k++)
            c = c & 1u ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
        crc_tab[i] = c;
    }
}

uint32_t crc_add(uint32_t crc, const uint8_t *p, unsigned n)
{
    crc = ~crc;
    while (n--)
        crc = crc_tab[(crc ^ *p++) & 0xFFu] ^ (crc >> 8);
    return ~crc;
}

/* ---- inflate's codes ---- */

#define NEED(n) while (bc < (n)) { bb |= (uint16_t)(zi_in[ip++] << bc); bc += 8; }

/* A symbol of h, or 0xFFFF if no code is there. */
#define DECODE(h, sym) do { \
        NEED(9); \
        e = (h).tab[bb & 511u]; \
        if (e >> 9) { \
            n = e >> 9; bb >>= n; bc -= n; sym = e & 511u; \
        } else { \
            code = 0; sym = 0xFFFFu; \
            for (n = 1; n < 16u; n++) { \
                NEED(1); \
                code = (uint16_t)(code << 1 | (bb & 1u)); bb >>= 1; bc--; \
                if (code < (h).lim[n]) { sym = (h).sym[(uint16_t)(code + (h).dlt[n])]; break; } \
            } \
        } \
    } while (0)

unsigned zi_codes(void)
{
    uint16_t bb = zi_bb, bc = zi_bc, ip = zi_ip, wp = zi_wp;
    uint16_t e, n, code, sym, len, dist, from;
    uint8_t *w = zi_win;
    unsigned r;

    for (;;) {
        if (ip >= zi_lim) {
            r = ZC_INPUT;
            break;
        }
        if ((uint16_t)(wp - zi_fp) >= 32768u) {
            r = ZC_FLUSH;
            break;
        }
        DECODE(zi_lh, sym);
        if (sym < 256u) {
            w[wp++] = (uint8_t)sym;
            continue;
        }
        if (sym == 256u) {
            r = ZC_END;
            break;
        }
        sym -= 257u;
        if (sym >= 29u) {
            r = ZC_BAD;
            break;
        }
        len = z_lbase[sym];
        if ((n = z_lext[sym]) != 0) {
            NEED(n);
            len += bb & ((1u << n) - 1u);
            bb >>= n;
            bc -= n;
        }
        DECODE(zi_dh, sym);
        if (sym >= 30u) {
            r = ZC_BAD;
            break;
        }
        dist = z_dbase[sym];
        n = z_dext[sym];
        if (n > 8u) {
            NEED(8);
            dist += bb & 255u;
            bb >>= 8;
            bc -= 8;
            n -= 8;
            NEED(n);
            dist += (bb & ((1u << n) - 1u)) << 8;
            bb >>= n;
            bc -= n;
        } else if (n) {
            NEED(n);
            dist += bb & ((1u << n) - 1u);
            bb >>= n;
            bc -= n;
        }
        if (!zi_full && dist > wp) {
            r = ZC_BAD;
            break;
        }
        from = (uint16_t)(wp - dist);
        while (len--)
            w[wp++] = w[from++];
    }
    zi_bb = bb;
    zi_bc = bc;
    zi_ip = ip;
    zi_wp = wp;
    return r;
}

/* ---- deflate's match search ---- */


uint16_t zd_match(uint16_t cur, uint16_t cand, uint16_t best, uint16_t max)
{
    const uint8_t *w = zd_win;
    uint16_t steps = zd_chain, d, last = 0, n;

    for (;;) {
        d = (uint16_t)(cur - cand);
        if (d == 0 || d >= ZD_WSIZE || d <= last)
            break;                      /* out of the window, or the chain stale */
        last = d;
        if (w[(uint16_t)(cand + best)] == w[(uint16_t)(cur + best)] &&
            w[(uint16_t)(cand + best - 1u)] == w[(uint16_t)(cur + best - 1u)] && w[cand] == w[cur]) {
            for (n = 1; n < max && w[(uint16_t)(cand + n)] == w[(uint16_t)(cur + n)]; n++)
                ;
            if (n > best) {
                best = n;
                zd_dist = d;
                if (n >= zd_nice || n >= max)
                    break;
            }
        }
        if (!--steps)
            break;
        cand = zd_prev[cand & (ZD_WSIZE - 1u)];
    }
    return best;
}

uint16_t zd_insert(uint16_t p, uint16_t n)
{
    const uint8_t *w = zd_win;
    uint16_t h, c = 0;

    for (; n; n--, p++) {
        h = (uint16_t)(w[p] << 4 ^ w[(uint16_t)(p + 1u)] << 2 ^ w[(uint16_t)(p + 2u)]);   /* (12 bits) */
        c = zd_head[h];
        zd_prev[p & (ZD_WSIZE - 1u)] = c;
        zd_head[h] = p;
    }
    return c;
}

/* ---- deflate's bit writer ---- */

void zd_bits(uint16_t code, uint16_t n)
{
    zd_bb |= (uint32_t)code << zd_bc;
    zd_bc += n;
    while (zd_bc >= 8u) {
        zd_out[zd_op++] = (uint8_t)zd_bb;
        zd_bb >>= 8;
        zd_bc -= 8;
    }
}

void zd_emit(void)
{
    uint16_t i, d, c, n;
    uint8_t l;

    for (i = zd_ei; i < zd_ns && zd_op < ZD_OUTBUF / 2u; i++) {
        l = zd_sl[i];
        d = zd_sd[i];
        if (!d) {
            zd_bits(zd_lcode[l], zd_llen[l]);
            continue;
        }
        c = zd_lsym[l];
        zd_bits(zd_lcode[257u + c], zd_llen[257u + c]);
        if ((n = z_lext[c]) != 0)
            zd_bits((uint16_t)(l + 3u - z_lbase[c]), n);
        d--;
        c = d < 256u ? zd_dsym[d] : zd_dsym[256u + (d >> 7)];
        zd_bits(zd_dcode[c], zd_dlen[c]);
        if ((n = z_dext[c]) != 0)
            zd_bits((uint16_t)(d + 1u - z_dbase[c]), n);
    }
    zd_ei = i;
}
