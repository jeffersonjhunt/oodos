/* zcodec.h: DEFLATE, compressed (deflate.c) and expanded (inflate.c), and CRC-32, for ZIP and UNZIP (OODOS 2.8:
 * hw/future/shell-programs.md, section 5). Our own code, MIT, written from what the DEFLATE format's published
 * description (RFC 1951) says the format is; no code or text of zlib's or anyone else's.
 *
 * Built two ways: by oocc for the OO-2 (int 16 bits, the large data model), where the hot loops are zcore.s's, in
 * assembly; and by the host's C compiler for the tests (test/oo2/host/zhost.c), where they are zcore.c's, in C. The two
 * are the same functions over the same globals, below.
 *
 * Memory: each side's 64 KB ring (the window) is given by the caller, the first byte of a bank on the OO-2 (MEM_ALLOC's
 * MAF_BANK), so that a 16-bit position wraps round it by itself; everything else is static (in the program's data
 * bank). The two never run in one program: ZIP compresses, UNZIP expands. */
#ifndef OODOS2_ZCODEC_H
#define OODOS2_ZCODEC_H

#include <stdint.h>

/* The caller's input and output: read fills buf with up to n bytes, the count back (0 at the end, or on an error the
 * caller keeps to itself); write takes all n, 0 back if it can't (a full volume, say), else n. */
typedef unsigned (*zread_fn)(uint8_t *buf, unsigned n);
typedef unsigned (*zwrite_fn)(const uint8_t *buf, unsigned n);

#define Z_OK    0u      /* done */
#define Z_BAD   1u      /* not DEFLATE data (or damaged) */
#define Z_SHORT 2u      /* the data ended before its last block did */
#define Z_WRITE 3u      /* write failed */

/* ---- CRC-32 (the one ZIP uses: the polynomial 0xEDB88320, reflected, started and ended with all ones) ---- */
void crc_init(void);                                    /* its table, once */
uint32_t crc_add(uint32_t crc, const uint8_t *p, unsigned n);  /* crc of what came before (0 at the start), then p's */

/* ---- inflate.c ---- */
/* The DEFLATE stream that rd gives expanded to wr; *crc and *len the CRC-32 and length of what was written. win: 64 KB.
 * Z_OK, Z_BAD, Z_SHORT or Z_WRITE. */
unsigned inflate(uint8_t *win, zread_fn rd, zwrite_fn wr, uint32_t *crc, uint32_t *len);

/* ---- deflate.c ---- */
/* What rd gives compressed to wr as a DEFLATE stream; *crc and *len the CRC-32 and length of what was read, *out the
 * bytes written. win: 64 KB. Z_OK or Z_WRITE. */
unsigned deflate(uint8_t *win, zread_fn rd, zwrite_fn wr, uint32_t *crc, uint32_t *len, uint32_t *out);

/* ---- what inflate.c and its hot loop share (zcore.c's C, or zcore.s's assembly) ---- */
#define ZI_INBUF 2048u                  /* the input buffer; 8 bytes more after it for the end's padding */
struct zhuff {                          /* a Huffman code, for decoding */
    uint16_t tab[512];                  /* the next 9 bits (first in the low bit): symbol | length << 9; 0 longer */
    uint16_t lim[16];                   /* a length's codes end before this (canonical, the first bit high) */
    uint16_t dlt[16];                   /* a code of that length + dlt is its index in sym */
    uint16_t sym[288];                  /* the symbols, by length then value */
};
extern struct zhuff zi_lh, zi_dh;       /* literals and lengths; distances */
extern uint8_t zi_in[ZI_INBUF + 8];
extern uint16_t zi_ip, zi_lim;          /* the next byte; the codes loop wants more input at zi_lim */
extern uint16_t zi_bb, zi_bc;           /* bits not yet used, the first in bit 0, and how many (0-16) */
extern uint8_t *zi_win;                 /* the window */
extern uint16_t zi_wp, zi_fp;           /* the window's next byte, and the first not yet written out */
extern uint16_t zi_full;                /* 1 once 32 KB have been written: any distance is then in the window */
unsigned zi_codes(void);                /* a block's codes: ZC_ below */
#define ZC_END   0u                     /* its end-of-block code */
#define ZC_INPUT 1u                     /* zi_ip reached zi_lim: more input wanted */
#define ZC_FLUSH 2u                     /* 32 KB in the window not written out */
#define ZC_BAD   3u                     /* a code no table has, or a distance before the start */

/* ---- what deflate.c and its hot loops share ---- */
#define ZD_WBITS 13u
#define ZD_WSIZE (1u << ZD_WBITS)       /* the farthest back a match reaches (8 KB, less one) */
#define ZD_HBITS 12u
#define ZD_HSIZE (1u << ZD_HBITS)
#define ZD_NSYM  4096u                  /* symbols a block (8,192 made blocks under 0.5% smaller, measured) */
#define ZD_OUTBUF 4096u                /* zd_out's room; it is given to wr once past half of it */
extern uint8_t *zd_win;                 /* the ring: the input, read ahead */
extern uint16_t zd_head[ZD_HSIZE];      /* each hash's last position */
extern uint16_t zd_prev[ZD_WSIZE];      /* each position's last with the same hash, by its low ZD_WBITS bits */
extern uint16_t zd_chain;               /* candidates a search looks at, at most */
extern uint16_t zd_nice;                /* a match this long ends the search */
uint16_t zd_match(uint16_t cur, uint16_t cand, uint16_t best, uint16_t max);
                                        /* the longest match for cur among cand's chain, longer than best, at most
                                           max: its length (best if none longer), its distance in zd_dist */
extern uint16_t zd_dist;
uint16_t zd_insert(uint16_t p, uint16_t n);
                                        /* the n positions from p chained under their hashes (each with its three
                                           bytes read): the position the last was chained to */
extern uint8_t zd_sl[ZD_NSYM];          /* a block's symbols: a literal, or a match's length less 3 */
extern uint16_t zd_sd[ZD_NSYM];         /*   and its distance (0 for a literal) */
extern uint16_t zd_ns;                  /*   how many */
/* the bit writer: codes (their bits reversed, first bit low) and lengths, for the block's symbols */
extern uint16_t zd_lcode[288];
extern uint8_t zd_llen[288];
extern uint16_t zd_dcode[32];
extern uint8_t zd_dlen[32];
extern uint8_t zd_lsym[256];            /* a match's length less 3: its length code less 257 */
extern uint8_t zd_dsym[512];            /* a distance less 1: below 256 its code; else (d - 1) >> 7, at 256 on */
extern uint8_t zd_out[ZD_OUTBUF];       /* bytes written, not yet given to wr */
extern uint16_t zd_op;                  /*   how many */
extern uint32_t zd_bb;                  /* bits not yet in zd_out, the first in bit 0 */
extern uint16_t zd_bc;                  /*   how many (0-7 between calls) */
void zd_bits(uint16_t code, uint16_t n);   /* n bits (0-16) of code put out, the first bit low */
extern uint16_t zd_ei;                  /* the next of the block's symbols to put out */
void zd_emit(void);                     /* the block's symbols from zd_ei put out by the codes above, until the last
                                           or zd_out is past half full */

/* ---- the length and distance codes' bases and extra bits (RFC 1951's tables, as numbers) ---- */
extern const uint16_t z_lbase[29];
extern const uint8_t z_lext[29];
extern const uint16_t z_dbase[30];
extern const uint8_t z_dext[30];

#endif
